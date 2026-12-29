#include "ui/LinuxSystemCheck.h"
#include "engine/SafeText.h"

#include "engine/AudioEngine.h"
#include "engine/PipeWireDevice.h"
#include "platform/LinuxRealtime.h"
#include "platform/Paths.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowHints.h"
#include "ui/WindowOwner.h"
#include "platform/CrashGuard.h"

#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>

#if JUCE_LINUX
 #include <grp.h>
 #include <pwd.h>
 #include <sys/resource.h>
 #include <sys/utsname.h>
 #include <unistd.h>
#endif

namespace lynx
{
namespace
{
std::atomic<int> checksReading { 0 }; // (192d: detached readers still at work; the quit waits for them, waitForLinuxSystemChecks)

#if JUCE_LINUX
std::string fileText (const char* path)
{
    const juce::File f (path);
    return f.existsAsFile() ? syscheck::trimmed (f.loadFileAsString().toStdString()) : std::string();
}

std::int64_t limitValue (rlim_t v) { return v == RLIM_INFINITY ? syscheck::unlimited : (std::int64_t) v; }

bool inGroup (const char* name, bool& exists)
{
    const auto* g = getgrnam (name);
    exists = g != nullptr;
    if (g == nullptr)
        return false;
    if (getgid() == g->gr_gid || getegid() == g->gr_gid)
        return true;
    gid_t groups[256];
    const auto n = getgroups (256, groups);
    for (int i = 0; i < n; ++i)
        if (groups[i] == g->gr_gid)
            return true;
    return false;
}
#endif

// the facts that need no message thread: limits, groups, /proc, /sys and PipeWire's settings
void readSystemPart (syscheck::Facts& f)
{
#if JUCE_LINUX
    using F = syscheck::Facts;
    switch (rt::status())
    {
        case rt::Status::alreadyRealtime:
        case rt::Status::direct:
        case rt::Status::rtkit:
        case rt::Status::portal: f.thread = F::Thread::realtime; break;
        case rt::Status::denied: f.thread = F::Thread::denied; break;
        case rt::Status::unknown: f.thread = F::Thread::unknown; break;
    }
    f.threadDetail = rt::describe().toStdString();
    for (const auto* p : { "/usr/libexec/rtkit-daemon", "/usr/lib/rtkit/rtkit-daemon", "/usr/lib/rtkit-daemon", "/usr/sbin/rtkit-daemon",
                           "/usr/lib/x86_64-linux-gnu/rtkit/rtkit-daemon" })
        f.rtkitInstalled = f.rtkitInstalled || juce::File (p).existsAsFile();

    rlimit l {};
    if (getrlimit (RLIMIT_RTPRIO, &l) == 0)
    {
        f.rtprioSoft = limitValue (l.rlim_cur);
        f.rtprioHard = limitValue (l.rlim_max);
    }
    if (getrlimit (RLIMIT_MEMLOCK, &l) == 0)
        f.memlockSoft = limitValue (l.rlim_cur);
    if (const auto* pw = getpwuid (getuid()))
        f.user = pw->pw_name != nullptr ? pw->pw_name : "";
    f.inAudioGroup = inGroup ("audio", f.audioGroupExists);
    f.inRealtimeGroup = inGroup ("realtime", f.realtimeGroupExists);

    for (int cpu = 0; cpu < 1024; ++cpu)
    {
        const auto base = "/sys/devices/system/cpu/cpu" + std::to_string (cpu);
        if (! juce::File (base).isDirectory())
            break;
        const auto g = fileText ((base + "/cpufreq/scaling_governor").c_str());
        if (! g.empty())
            f.governors.push_back (g);
    }
    f.cpufreqDriver = fileText ("/sys/devices/system/cpu/cpu0/cpufreq/scaling_driver");

    if (const auto s = fileText ("/proc/sys/vm/swappiness"); ! s.empty() && s.find_first_not_of ("0123456789") == std::string::npos)
        f.swappiness = std::atoi (s.c_str());
    utsname u {};
    if (uname (&u) == 0)
        f.kernelVersion = u.version;
    f.realtimeKernel = fileText ("/sys/kernel/realtime") == "1";
    if (const auto p = fileText ("/sys/kernel/debug/sched/preempt"); ! p.empty())
        f.preemptMode = syscheck::selectedPreempt (p);
    syscheck::parseCmdline (fileText ("/proc/cmdline"), f.preemptMode, f.threadirqs);

    const auto graph = readPipeWireGraph();
    f.pipewire = graph.answered;
    f.pwRate = graph.rate;
    f.pwQuantum = graph.quantum;
    f.pwMinQuantum = graph.minQuantum;
    f.pwMaxQuantum = graph.maxQuantum;
    f.pwForceQuantum = graph.forceQuantum;
    f.pwForceRate = graph.forceRate;
    // test only (with LYNX_TEST_MODE=1): a reader that hangs this long after its reading, as one stuck inside libpipewire would
    // (tests/round/syscheck197a.sh: the quit must still end cleanly)
    if (platform::testMode())
        if (const auto hang = juce::SystemStats::getEnvironmentVariable ("LYNX_TEST_SYSCHECK_HANG_MS", {}).getIntValue(); hang > 0)
            juce::Thread::sleep (juce::jmin (hang, 60000));
#else
    juce::ignoreUnused (f);
#endif
}

// the open device (message thread)
void readDevicePart (syscheck::Facts& f, juce::AudioDeviceManager& devices)
{
    if (auto* d = devices.getCurrentAudioDevice())
    {
        f.driver = d->getTypeName().toStdString();
        f.buffer = d->getCurrentBufferSizeSamples();
        f.rate = juce::roundToInt (d->getCurrentSampleRate());
        f.pwRunningQuantum = pipeWireRunningQuantum (d);
    }
}

juce::String levelWord (syscheck::Row::Level level)
{
    switch (level)
    {
        case syscheck::Row::Level::ok: return trc ("@system check: OK");
        case syscheck::Row::Level::advice: return trc ("@system check: Advice");
        case syscheck::Row::Level::info: break;
    }
    return trc ("@system check: Note");
}

juce::Colour levelColour (syscheck::Row::Level level)
{
    switch (level)
    {
        case syscheck::Row::Level::ok: return theme::colour::ledOn;
        case syscheck::Row::Level::advice: return theme::colour::warning;
        case syscheck::Row::Level::info: break;
    }
    return theme::colour::textSecondary;
}

// one finding: its level, title and value, the words, and the commands to copy
class RowView final : public juce::Component
{
public:
    explicit RowView (const syscheck::Row& r)
    {
        juce::StringArray args;
        for (const auto& a : r.args)
            args.add (lynx::utf8text::toJuce (a));
        auto words = tr (r.text);
        for (int i = 0; i < args.size(); ++i)
            words = words.replace ("{" + juce::String (i) + "}", args[i]);
        tag.setText (levelWord (r.level), juce::dontSendNotification);
        tag.setColour (juce::Label::textColourId, levelColour (r.level));
        tag.setFont (theme::font (theme::type::small, true));
        title.setText (tr (r.title) + ":  " + lynx::utf8text::toJuce (r.value), juce::dontSendNotification);
        title.setFont (theme::font (theme::type::body, true));
        title.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        text.setText (words, juce::dontSendNotification);
        text.setFont (theme::font (theme::type::body));
        text.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        text.setJustificationType (juce::Justification::topLeft);
        text.setMinimumHorizontalScale (1.0f);
        for (auto* l : { &tag, &title, &text })
            addAndMakeVisible (*l);
        if (! r.commands.empty())
        {
            commands.setMultiLine (true, false);
            commands.setReadOnly (true);
            commands.setCaretVisible (false);
            commands.setScrollbarsShown (false);
            commands.setFont (theme::monoFont (theme::type::small));
            commands.setColour (juce::TextEditor::backgroundColourId, theme::colour::bg0);
            commands.setColour (juce::TextEditor::textColourId, theme::colour::textPrimary);
            commands.setColour (juce::TextEditor::outlineColourId, theme::colour::border);
            commands.setText (lynx::utf8text::toJuce (r.commands), false);
            lines = juce::StringArray::fromLines (commands.getText()).size();
            addAndMakeVisible (commands);
            copy.setButtonText (tr ("Copy"));
            copy.setTooltip (tr ("Copies these commands. LYNX SHARE never runs them: run them in a terminal if you want this change."));
            copy.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (commands.getText()); };
            addAndMakeVisible (copy);
        }
    }

    int heightFor (int width) const
    {
        const auto textWidth = (float) juce::jmax (100, width - tagWidth);
        juce::AttributedString s;
        s.append (text.getText(), text.getFont());
        juce::TextLayout layout;
        layout.createLayout (s, textWidth);
        auto h = 22 + (int) std::ceil (layout.getHeight()) + 6;
        if (lines > 0)
            h += lines * (int) std::ceil (theme::type::small * 1.45f) + 10 + 6;
        return h + 8;
    }

    void resized() override
    {
        auto r = getLocalBounds();
        tag.setBounds (r.removeFromLeft (tagWidth).removeFromTop (22));
        title.setBounds (r.removeFromTop (22));
        const auto commandHeight = lines > 0 ? lines * (int) std::ceil (theme::type::small * 1.45f) + 10 : 0;
        auto rest = r.withTrimmedBottom (8);
        if (lines > 0)
        {
            auto c = rest.removeFromBottom (commandHeight);
            copy.setBounds (c.removeFromRight (64).removeFromTop (24));
            c.removeFromRight (6);
            commands.setBounds (c);
            rest.removeFromBottom (6);
        }
        text.setBounds (rest);
    }

private:
    static constexpr int tagWidth = 70;
    juce::Label tag, title, text;
    juce::TextEditor commands;
    juce::TextButton copy;
    int lines = 0;
};

class CheckWindow final : public juce::Component
{
public:
    explicit CheckWindow (AudioEngine& e) : engine (e)
    {
        summary.setFont (theme::font (theme::type::title, true));
        summary.setColour (juce::Label::textColourId, theme::colour::textPrimary);
        note.setFont (theme::font (theme::type::small));
        note.setColour (juce::Label::textColourId, theme::colour::textSecondary);
        note.setText (tr ("LYNX SHARE only reads these settings; it changes nothing. Each fix is shown for you to copy and run yourself, if you want it."),
                      juce::dontSendNotification);
        viewport.setViewedComponent (&list, false);
        viewport.setScrollBarsShown (true, false);
        again.setButtonText (tr ("Check again"));
        again.onClick = [this] { start(); };
        copyAll.setButtonText (tr ("Copy report"));
        copyAll.setTooltip (tr ("Copies every finding as plain text (in English), for a forum post or a bug report."));
        copyAll.onClick = [this] { juce::SystemClipboard::copyTextToClipboard (lynx::utf8text::toJuce (reportText)); };
        close.setButtonText (tr ("Close"));
        close.onClick = [this] {
            if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
                w->exitModalState (0);
        };
        for (auto* c : std::initializer_list<juce::Component*> { &summary, &note, &viewport, &again, &copyAll, &close })
            addAndMakeVisible (*c);
        setSize (820, 560); // (round 197a's pictures: the limits.d command lines were cut at 680)
        start();
    }

    ~CheckWindow() override { alive->store (false); }

private:
    void start()
    {
        summary.setText (tr ("Checking..."), juce::dontSendNotification);
        again.setEnabled (false);
        auto facts = std::make_shared<syscheck::Facts>();
        readDevicePart (*facts, engine.getDeviceManager());
        auto flag = alive;
        auto safe = juce::Component::SafePointer<CheckWindow> (this);
        // (PipeWire's settings come over a connection of their own, which may wait up to a few seconds: off the message thread)
        // (detached: closing the window or Check again never waits for a slow PipeWire; the facts are the thread's own, and
        // the result reaches only a window that is still there)
        ++checksReading;
        try
        {
            std::thread ([facts, flag, safe] {
                // (192d: the count drops however the reading ends, an exception included; a failed reading shows what it got.
                // The answer is posted before it drops, so the quit's wait covers that call too)
                struct Done
                {
                    ~Done() { --checksReading; }
                } done;
                try
                {
                    readSystemPart (*facts);
                }
                catch (...)
                {
                }
                if (flag->load())
                    juce::MessageManager::callAsync ([facts, safe] {
                        if (safe != nullptr)
                            safe->show (*facts);
                    });
            }).detach();
        }
        catch (...) // (no thread to be had: nothing reads)
        {
            --checksReading;
            again.setEnabled (true);
        }
    }

    void show (const syscheck::Facts& facts)
    {
        const auto rows = syscheck::evaluate (facts);
        const auto advice = syscheck::adviceCount (rows);
        summary.setText (advice == 0 ? tr ("Nothing to improve was found for audio on this system.")
                                     : advice == 1 ? tr ("1 thing could work better for audio on this system.")
                                                   : tr ("{0} things could work better for audio on this system.", { juce::String (advice) }),
                         juce::dontSendNotification);
        juce::String header;
        header << "LYNX SHARE " << JUCE_APPLICATION_VERSION_STRING << ", Linux system check: " << advice << " advice";
        if (! facts.driver.empty())
            header << ", driver " << juce::String (facts.driver) << " " << facts.buffer << "/" << facts.rate;
        reportText = syscheck::report (rows, header.toStdString());
        views.clear();
        for (const auto& r : rows)
        {
            views.push_back (std::make_unique<RowView> (r));
            list.addAndMakeVisible (*views.back());
        }
        again.setEnabled (true);
        resized();
    }

    void paint (juce::Graphics& g) override { ui::dialog::paintFrameUnderBar (g, getLocalBounds()); }

    void resized() override
    {
        auto r = ui::dialog::bodyUnderBar (getLocalBounds()).reduced (16);
        auto buttons = r.removeFromBottom (30);
        close.setBounds (buttons.removeFromRight (100));
        buttons.removeFromRight (8);
        copyAll.setBounds (buttons.removeFromRight (130));
        buttons.removeFromRight (8);
        again.setBounds (buttons.removeFromRight (130));
        r.removeFromBottom (12);
        summary.setBounds (r.removeFromTop (26));
        note.setBounds (r.removeFromTop (34));
        r.removeFromTop (6);
        viewport.setBounds (r);
        const auto width = r.getWidth() - viewport.getScrollBarThickness() - 4;
        int y = 0;
        for (auto& v : views)
        {
            const auto h = v->heightFor (width);
            v->setBounds (0, y, width, h);
            y += h;
        }
        list.setSize (width, y);
    }

    AudioEngine& engine;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::Label summary, note;
    juce::Viewport viewport;
    juce::Component list;
    std::vector<std::unique_ptr<RowView>> views;
    juce::TextButton again, copyAll, close;
    std::string reportText;
};

juce::Component::SafePointer<juce::DialogWindow>& openWindow()
{
    static juce::Component::SafePointer<juce::DialogWindow> w;
    return w;
}
} // namespace

syscheck::Facts readLinuxSystemFacts (juce::AudioDeviceManager& devices)
{
    syscheck::Facts f;
    readDevicePart (f, devices);
    readSystemPart (f);
    return f;
}

int linuxSystemChecksLeft() { return checksReading.load(); }

void waitForLinuxSystemChecks (int maxMs)
{
    int waited = 0;
    for (; checksReading.load() > 0 && waited < maxMs; waited += 20)
    {
        crashguard::heartbeat(); // (round 192a: this wait has an end, LYNX is not frozen: no "not responding" file)
        juce::Thread::sleep (20);
    }
    if (waited > 0) // (the round's quit row reads this line)
        std::fprintf (stderr, "LYNX: the quit waited %d ms for a Linux system check (%s)\n", waited, checksReading.load() > 0 ? "still reading" : "done");
}

void showLinuxSystemCheck (AudioEngine& engine)
{
#if JUCE_LINUX
    if (auto* open = openWindow().getComponent())
    {
        open->toFront (true);
        return;
    }
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (new CheckWindow (engine));
    options.dialogTitle = tr ("Linux system check");
    options.dialogBackgroundColour = theme::colour::bg2;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.escapeKeyTriggersCloseButton = true;
    if (auto* dialog = windowhints::launchAsync (options))
    {
        openWindow() = dialog;
        keepAboveMainWindow (*dialog);
    }
#else
    juce::ignoreUnused (engine);
#endif
}
} // namespace lynx
