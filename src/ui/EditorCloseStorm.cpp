#include "ui/EditorCloseStorm.h"

#include "engine/AudioEngine.h"
#include "engine/PluginHost.h"
#include "ui/MainComponent.h"
#include "ui/MixerComponent.h"
#include "ui/PluginWindow.h"
#include "ui/WindowOwner.h"

namespace lynx
{
namespace
{
struct EditorCloseStorm final : juce::Timer
{
    juce::File reportFile;
    std::function<void (bool)> done;
    std::unique_ptr<AudioEngine> engine;
    std::unique_ptr<juce::DocumentWindow> window;
    MainComponent* ui = nullptr;
    int rounds = 0, round = 0, step = 0, plugins = 0, opened = 0;
    bool pinned = false, ok = true;
    juce::Random random { 192 };

    juce::AudioPluginInstance* plugin (int slot) const
    {
        auto* e = dynamic_cast<PluginEffect*> (engine->getEffect (1, slot).get());
        return e != nullptr ? &e->getInstance() : nullptr;
    }
    void line (const juce::String& text) { reportFile.appendText (text + "\n"); }

    // open 0, 1, 2... then close ..., 2, 1, 0
    void timerCallback() override
    {
        if (round >= rounds)
            return finish();
        if (step < plugins)
        {
            ui->getMixerForSnapshot().openSlotEditor (1, step);
            if (auto* p = plugin (step); p != nullptr && pinned)
                PluginWindows::setPinnedOnTop (*p, true);
            startTimer (step == plugins - 1 ? 700 + random.nextInt (900) : 60 + random.nextInt (500));
        }
        else
        {
            const auto slot = 2 * plugins - 1 - step;
            if (auto* p = plugin (slot))
            {
                if (PluginWindows::isOpen (*p) && p->getActiveEditor() != nullptr)
                    ++opened;
                PluginWindows::close (*p);
            }
            startTimer (slot == 0 ? 100 + random.nextInt (300) : 100 + random.nextInt (900));
        }
        if (++step == 2 * plugins)
        {
            step = 0;
            if (++round % 10 == 0)
                line ("round " + juce::String (round) + ", " + juce::String (opened) + " editors opened and closed");
        }
    }

    void finish()
    {
        stopTimer();
        ok = ok && opened >= rounds * plugins * 9 / 10; // (one closed before its editor was there does not count)
        line (juce::String (ok ? "result=OK " : "result=FAILED ") + juce::String (opened) + " of " + juce::String (rounds * plugins));
        juce::MessageManager::callAsync ([this] {
            PluginWindows::closeAll();
            PluginWindows::setDockWorkspace (nullptr);
            setMainWindowForOwnership (nullptr);
            window = nullptr;
            engine = nullptr;
            auto d = std::move (done);
            const auto passed = ok;
            delete this;
            d (passed);
        });
    }

    void start (const juce::String& how, const juce::StringArray& files, juce::LookAndFeel* lookAndFeel)
    {
        engine = std::make_unique<AudioEngine> (false);
        if (lookAndFeel != nullptr)
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel);
        window = std::make_unique<juce::DocumentWindow> ("LYNX editor storm", juce::Colours::darkgrey, 0);
        ui = new MainComponent (*engine, false);
        window->setUsingNativeTitleBar (true);
        window->setContentOwned (ui, false);
        window->setBounds (20, 20, 1240, 760);
        window->setVisible (true);
        setMainWindowForOwnership (window.get());
        pinned = how == "pinned";
        auto& host = engine->getPluginHost();
        std::vector<EffectSlot> slots;
        for (const auto& path : files)
        {
            host.addPluginFile (juce::File (path));
            auto found = false;
            for (const auto& type : host.getKnownPlugins().getTypes())
                if (! found && (type.pluginFormatName == "LV2" ? path.endsWith (".lv2") : juce::File (path) == juce::File (type.fileOrIdentifier.upToFirstOccurrenceOf ("|", false, false))))
                {
                    found = true;
                    EffectSlot slot;
                    slot.kind = EffectKind::plugin;
                    slot.plugin.id = type.createIdentifierString().toStdString();
                    slot.plugin.name = type.name.toStdString();
                    slot.plugin.detached = how != "docked";
                    slot.plugin.separateProcess = how == "separate";
                    slots.push_back (slot);
                    line ("plugin " + type.name + " [" + type.pluginFormatName + "], " + how);
                }
            ok = ok && found;
            if (! found)
                line ("not found: " + path);
        }
        plugins = (int) slots.size();
        while (slots.size() < 8)
        {
            EffectSlot slot;
            slot.kind = EffectKind::eq;
            slots.push_back (slot);
        }
        engine->editSong ([&slots] (Song& song) {
            while (song.mixer.size() < 2)
                song.mixer.emplace_back();
            song.mixer[1].effects = slots;
        });
        rounds = plugins > 0 ? rounds : 0;
        startTimer (500);
    }
};
} // namespace

void runEditorCloseStorm (const juce::String& reportPath, int rounds, const juce::String& how, const juce::StringArray& plugins,
                          juce::LookAndFeel* lookAndFeel, std::function<void (bool)> done)
{
    auto* storm = new EditorCloseStorm();
    storm->reportFile = juce::File (reportPath);
    storm->reportFile.replaceWithText ({});
    storm->rounds = rounds;
    storm->done = std::move (done);
    storm->start (how, plugins, lookAndFeel);
}
} // namespace lynx
