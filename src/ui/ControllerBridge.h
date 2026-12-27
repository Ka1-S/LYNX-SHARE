#pragma once

// LYNX as a MIDI controller profile sees it (round 190aw): the app's side of controller::Surface
// (core/ControllerSession.h). Values go through the same path as MIDI links (AudioEngine::applyTargetValues), buttons
// through the main window's actions, so a controller does exactly what the mouse and the shortcuts do.

#include <functional>
#include <string>
#include <tuple>
#include <vector>

#include "core/ControllerSession.h"
#include "core/ValueMath.h"
#include "engine/AudioEngine.h"

namespace lynx
{
class ControllerBridge final : public controller::Surface
{
public:
    // What the bridge needs from the main window.
    struct Window
    {
        std::function<bool (const std::string& action)> runAction;
        std::function<int()> selectedMixerTrack;
        std::function<void (int)> selectMixerTrack;
        std::function<int()> selectedScene; // the clip grid's, for Session Record (round 193a)
        // for a device with a pad grid of its own logic (round 193a, issue #380)
        std::function<bool()> clipGridShown;
        std::function<bool()> browserShown;
        std::function<void()> toggleBrowser;
        std::function<void (const juce::String& text)> sayHint; // the hint line
        std::function<void (int channel)> soloChannel;
        std::function<void (int channel, int setting)> loopChannel; // (ChannelRackComponent::setLoopPoint)
        std::function<void (int direction)> stepWindow;             // the next / previous of the main windows
    };

    ControllerBridge (AudioEngine& engine, Window window);

    void command (controller::Command c) override;
    bool lit (controller::Command c) const override;
    void jog (int steps) override;
    bool busy() const override;
    void locate (double seconds) override;

    int mixerTracks() const override;
    int selectedMixerTrack() const override;
    void selectMixerTrack (int track) override;
    std::string mixerName (int track) const override;
    float mixerValue (int track, controller::Param p) const override;
    void setMixerValue (int track, controller::Param p, float value) override;
    bool mixerSwitch (int track, controller::Switch s) const override;
    void setMixerSwitch (int track, controller::Switch s, bool on) override;

    int channels() const override;
    int selectedChannel() const override;
    void selectChannel (int channel) override;
    std::string channelName (int channel) const override;
    float channelValue (int channel, controller::Param p) const override;
    void setChannelValue (int channel, controller::Param p, float value) override;
    bool channelMuted (int channel) const override;
    void setChannelMuted (int channel, bool muted) override;

    std::string pluginName() const override;
    int pluginParams() const override;
    std::string pluginParamName (int index) const override;
    float pluginParam (int index) const override;
    void setPluginParam (int index, float value) override;

    void playNote (int key, float velocity, bool on) override;
    int steps() const override;
    bool step (int index) const override;
    void setStep (int index, bool on) override;

    int clipTracks() const override;
    int clipScenes() const override;
    controller::ClipState clipState (int track, int scene) const override;
    bool clipTrackPlays (int track) const override;
    void launchClip (int track, int scene, bool pressed) override;
    void stopClipTrack (int track) override;
    void launchScene (int scene) override;

    bool linkedByHand (int cc, int channel) const override;
    bool noteLinkedByHand (int note, int channel) const override;

    void lookAgain() const override { zoneKnown = drumKeysKnown = false; }
    std::uint64_t place() const override;
    PadRow padRow (int channel, int firstStep) const override;
    void setPadStep (int channel, int step, bool on) override;
    void turnStep (int channel, int step, StepValue what, float change) override;
    void loopRow (int channel, int steps) override;
    void burnLoop (int channel) override;
    void soloChannel (int channel) override;
    void routeChannel (int channel, int change) override;
    float tone (Tone what, int index) const override;
    void setTone (Tone what, int index, float value) override;
    int drumNote (int pad) const override;
    void playChannel (int channel, float velocity, bool on) override;
    void extra (Extra e) override;
    bool extraOn (Extra e) const override;
    Clips clips() const override;
    void sayNoClips() override;
    int listTracks() const override;
    int listClips (int track) const override;
    controller::ClipState listClip (int track, int column) const override;
    void playListClip (int track, int column, bool pressed, bool wholeColumn) override;
    void stopListTrack (int track) override;
    void beginBatch() override;
    void endBatch() override;

private:
    // the selected channel's parameter `index` as an automation target (kind none: there is none)
    AutomationTarget paramTarget (int index) const;
    float value (const AutomationTarget& t) const;
    void set (const AutomationTarget& t, float v);
    void flush();

    AudioEngine& engine;
    Window window;
    std::vector<std::pair<AutomationTarget, float>> pending; // values set since beginBatch
    int batch = 0;
    int listClipStarts (int track, std::int64_t* starts, int most) const;
    // looked up once per timer tick at most (lookAgain)
    mutable std::vector<int> zone; // Performance mode's clips
    mutable std::vector<int> drumKeys;
    std::tuple<std::uint64_t, int, int, StepValue> turned { ~0ull, -1, -1, StepValue::velocity }; // turnStep's last
    double turnedAt = 0.0;
    mutable bool zoneKnown = false, drumKeysKnown = false;
    controls::TapTempo taps;
};
} // namespace lynx
