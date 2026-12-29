#include "ui/YabridgeWindow.h"
#include "engine/SafeText.h"

#include "core/Yabridge.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#if JUCE_LINUX
 #include <unistd.h>
#endif

namespace lynx
{
juce::String findYabridgectl()
{
#if JUCE_LINUX
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName().toStdString();
    for (const auto& path : yabridge::candidates (juce::SystemStats::getEnvironmentVariable ("PATH", {}).toStdString(), home))
    {
        const juce::File f (lynx::utf8text::toJuce (path));
        if (f.existsAsFile() && ::access (f.getFullPathName().toRawUTF8(), X_OK) == 0)
            return f.getFullPathName();
    }
#endif
    return {};
}

namespace
{
// one yabridgectl run at a time, off the message thread; closing the window ends a run that is still going
class Runner
{
public:
    ~Runner() { stop(); }

    // `done` gets the exit code and the output on the message thread (not after stop())
    void run (juce::StringArray args, std::function<void (int, juce::String)> done)
    {
        stop();
        alive = std::make_shared<std::atomic<bool>> (true);
        worker = std::thread ([this, args, done, flag = alive] {
            auto process = std::make_shared<juce::ChildProcess>();
            bool started = false;
            {
                // (stored and started under the lock: a stop() that came first finds the flag off and nothing is started)
                const std::scoped_lock l (lock);
                if (! flag->load())
                    return;
                current = process;
                started = process->start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr);
            }
            int code = -1;
            juce::String output;
            if (started)
            {
                output = process->readAllProcessOutput();
                // (192d: JUCE's posix isRunning() reaps the child once; asking it again reads "exited with 0", so the exit code is
                // taken only from the wait that saw it end)
                code = process->waitForProcessToFinish (5000) ? (int) process->getExitCode() : -1;
            }
            else
                output = "could not start " + args[0];
            {
                const std::scoped_lock l (lock);
                current.reset();
            }
            if (flag->load())
                juce::MessageManager::callAsync ([done, flag, code, output] {
                    if (flag->load())
                        done (code, output);
                });
        });
    }

    void stop()
    {
        {
            const std::scoped_lock l (lock);
            if (alive != nullptr)
                alive->store (false);
            if (current != nullptr)
                current->kill();
        }
        if (worker.joinable())
            worker.join();
    }

private:
    std::mutex lock;
    std::shared_ptr<juce::ChildProcess> current;
    std::shared_ptr<std::atomic<bool>> alive;
    std::thread worker;
};

class YabridgePanel final : public juce::Component
{
public:
    YabridgePanel (juce::String tool, std::vector<BridgedPlugin> plugins, std::function<void()> scan)
        : yabridgectl (std::move (tool)), bridged (std::move (plugins)), findNew (std::move (scan))
    {
        title.setFont (theme::font (theme::type::title, true));
        title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        title.setText (tr ("yabridge: Windows plugins on Linux"), juce::dontSendNotification);
        where.setFont (theme::font (theme::type::small));
        where.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        where.setText (tr ("Found {0}. LYNX SHARE runs only the yabridgectl commands you confirm here.", { yabridgectl }), juce::dontSendNotification);
        output.setMultiLine (true, false);
        output.setReadOnly (true);
        output.setCaretVisible (false);
        output.setFont (theme::monoFont (theme::type::small));
        output.setColour (juce::TextEditor::backgroundColourId, theme::colour::bg0);
        output.setColour (juce::TextEditor::textColourId, theme::colour::textPrimary);
        output.setColour (juce::TextEditor::outlineColourId, theme::colour::border);
        output.setComponentID ("yabridge.output");
        sync.setButtonText (tr ("Sync..."));
        sync.setTooltip (tr ("Runs yabridgectl sync after you confirm: it makes a Linux plugin for each Windows plugin in yabridge's folders."));
        sync.setComponentID ("yabridge.sync");
        sync.onClick = [this] { confirmSync(); };
        scanButton.setButtonText (tr ("Find new plugins"));
        scanButton.setTooltip (tr ("Scans the plugin folders, as the Plugin manager's button does, so the plugins the sync made are listed."));
        scanButton.setEnabled (false);
        scanButton.onClick = [this] {
            if (findNew)
                findNew();
        };
        close.setButtonText (tr ("Close"));
        close.onClick = [this] {
            if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                w->exitModalState (0);
        };
        for (auto* c : std::initializer_list<juce::Component*> { &title, &where, &output, &sync, &scanButton, &close })
            addAndMakeVisible (*c);
        setSize (720, 520);
        status();
    }

private:
    juce::String bridgedText() const
    {
        juce::String s;
        s << tr ("Plugins of LYNX SHARE's list that yabridge made: {0}", { juce::String ((int) bridged.size()) }) << "\n";
        for (const auto& p : bridged)
            s << "  " << p.name << "  (" << p.format << ")  " << p.file << "\n";
        return s;
    }

    void status()
    {
        sync.setEnabled (false);
        output.setText ("$ yabridgectl status\n", false);
        runner.run ({ yabridgectl, "status" }, [this] (int code, juce::String text) {
            output.setText (bridgedText() + "\n$ yabridgectl status\n" + text + (code != 0 ? "\n(exit code " + juce::String (code) + ")\n" : juce::String()), false);
            sync.setEnabled (true);
        });
    }

    void confirmSync()
    {
        const auto command = lynx::utf8text::toJuce (yabridge::syncCommandText (yabridgectl.toStdString()));
        auto safe = juce::Component::SafePointer<YabridgePanel> (this);
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, tr ("Run yabridgectl sync?"),
                                            tr ("LYNX SHARE will run this command:") + "\n\n" + command + "\n\n"
                                                + tr ("It sets up the Windows plugins in yabridge's folders for Linux (yabridge's own program does the work)."),
                                            tr ("Run"), tr ("Cancel"), this, juce::ModalCallbackFunction::create ([safe] (int result) {
                                                if (result != 0 && safe != nullptr)
                                                    safe->runSync();
                                            }));
    }

    void runSync()
    {
        sync.setEnabled (false);
        output.setText (output.getText() + "\n$ yabridgectl sync\n", false);
        runner.run ({ yabridgectl, "sync" }, [this] (int code, juce::String text) {
            output.setText (output.getText() + text + "\n"
                                + (code == 0 ? tr ("Sync finished. Press Find new plugins to list what it added.")
                                             : tr ("yabridgectl sync ended with exit code {0}: see its words above.", { juce::String (code) }))
                                + "\n",
                            false);
            output.moveCaretToEnd();
            sync.setEnabled (true);
            scanButton.setEnabled (code == 0);
        });
    }

    void paint (juce::Graphics& g) override { ui::dialog::paintFrameUnderBar (g, getLocalBounds()); }

    void resized() override
    {
        auto r = ui::dialog::bodyUnderBar (getLocalBounds()).reduced (16);
        auto buttons = r.removeFromBottom (30);
        close.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        scanButton.setBounds (buttons.removeFromRight (160));
        buttons.removeFromRight (8);
        sync.setBounds (buttons.removeFromRight (110));
        r.removeFromBottom (12);
        title.setBounds (r.removeFromTop (26));
        where.setBounds (r.removeFromTop (22));
        r.removeFromTop (6);
        output.setBounds (r);
    }

    juce::String yabridgectl;
    std::vector<BridgedPlugin> bridged;
    std::function<void()> findNew;
    juce::Label title, where;
    juce::TextEditor output;
    juce::TextButton sync, scanButton, close;
    Runner runner; // (last: stopped before the controls go)
};

juce::Component::SafePointer<juce::DialogWindow>& openWindow()
{
    static juce::Component::SafePointer<juce::DialogWindow> w;
    return w;
}
} // namespace

void showYabridgeWindow (const juce::String& yabridgectl, std::vector<BridgedPlugin> bridged, std::function<void()> findNew)
{
    if (auto* open = openWindow().getComponent())
    {
        open->toFront (true);
        return;
    }
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new YabridgePanel (yabridgectl, std::move (bridged), std::move (findNew)));
    options.dialogTitle = "yabridge";
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
    {
        openWindow() = dialog;
        keepAboveMainWindow (*dialog);
    }
}
} // namespace lynx
