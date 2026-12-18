// Round 190zz-C: the "OSC and phone remote" dialog (ui/RemoteOscDialog.h).

#include "ui/RemoteOscDialog.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "engine/RemoteOsc.h"
#include "engine/RemoteWeb.h"
#include "ui/DialogFrame.h"
#include "ui/I18n.h"
#include "ui/RemoteControlSettings.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

namespace lynx::remoteui
{
namespace
{
using namespace theme;

constexpr int panelWidth = 520;

juce::String text (const std::string& s) { return juce::String::fromUTF8 (s.data(), (int) s.size()); }

void styleNote (juce::Label& l, bool secondary = true)
{
    l.setFont (theme::font (type::body));
    l.setColour (juce::Label::textColourId, secondary ? colour::textSecondary : colour::textPrimary);
    l.setJustificationType (juce::Justification::topLeft);
    l.setMinimumHorizontalScale (1.0f);
}

int textHeight (const juce::String& s, float size, int width)
{
    juce::AttributedString a;
    a.append (s, theme::font (size));
    a.setWordWrap (juce::AttributedString::byWord);
    juce::TextLayout l;
    l.createLayout (a, (float) width);
    return (int) std::ceil (l.getHeight()) + 4;
}

class OscPanel final : public juce::Component, private juce::Timer
{
public:
    OscPanel()
    {
        addAndMakeVisible (intro);
        intro.setText (tr ("Control LYNX SHARE from TouchOSC, Lemur or another OSC app, or from a web page on a phone or tablet. "
                           "Both stay off until you turn them on, and a device can change nothing until you allow or pair it here."),
                       juce::dontSendNotification);
        styleNote (intro);
        for (auto* t : { &oscOn, &feedbackOn, &webOn, &lanOn })
        {
            addAndMakeVisible (*t);
            t->setColour (juce::ToggleButton::textColourId, colour::textPrimary);
        }
        oscOn.setButtonText (tr ("OSC control (TouchOSC, Lemur)"));
        feedbackOn.setButtonText (tr ("Send values back to the devices"));
        webOn.setButtonText (tr ("Phone remote (a web page)"));
        lanOn.setButtonText (tr ("Allow devices on this network (otherwise this computer only)"));
        oscOn.setComponentID ("osc.enabled");
        webOn.setComponentID ("osc.web");
        lanOn.setComponentID ("osc.lan");
        for (auto* l : { &portLabel, &replyLabel, &webPortLabel })
        {
            addAndMakeVisible (*l);
            styleNote (*l);
            l->setJustificationType (juce::Justification::centredRight);
        }
        portLabel.setText (tr ("Port"), juce::dontSendNotification);
        replyLabel.setText (tr ("Reply port"), juce::dontSendNotification);
        webPortLabel.setText (tr ("Port"), juce::dontSendNotification);
        for (auto* e : { &port, &replyPort, &webPort })
        {
            addAndMakeVisible (*e);
            e->setInputRestrictions (5, "0123456789");
            e->setJustification (juce::Justification::centred);
            e->setColour (juce::TextEditor::backgroundColourId, colour::bg1);
            e->onReturnKey = [this] { save(); };
            e->onFocusLost = [this] { save(); };
        }
        for (auto* l : { &oscStatus, &webStatus, &devicesTitle, &noDevices })
        {
            addAndMakeVisible (*l);
            styleNote (*l, l != &devicesTitle);
        }
        devicesTitle.setFont (theme::font (type::body, true));
        devicesTitle.setText (tr ("Devices"), juce::dontSendNotification);
        noDevices.setText (tr ("No device has sent anything yet."), juce::dontSendNotification);
        load();
        for (auto* t : { &oscOn, &feedbackOn, &webOn, &lanOn })
            t->onClick = [this] { save(); };
        refresh (true);
        startTimerHz (2);
    }

    std::function<void()> onHeightChanged;

    void resized() override
    {
        auto r = getLocalBounds();
        intro.setBounds (r.removeFromTop (introHeight));
        r.removeFromTop (8);
        oscOn.setBounds (r.removeFromTop (26));
        {
            auto row = r.removeFromTop (28).withTrimmedLeft (26);
            portLabel.setBounds (row.removeFromLeft (60));
            row.removeFromLeft (6);
            port.setBounds (row.removeFromLeft (70).reduced (0, 2));
            row.removeFromLeft (16);
            replyLabel.setBounds (row.removeFromLeft (110));
            row.removeFromLeft (6);
            replyPort.setBounds (row.removeFromLeft (70).reduced (0, 2));
        }
        feedbackOn.setBounds (r.removeFromTop (26).withTrimmedLeft (26));
        oscStatus.setBounds (r.removeFromTop (oscStatusHeight).withTrimmedLeft (26));
        r.removeFromTop (6);
        webOn.setBounds (r.removeFromTop (26));
        {
            auto row = r.removeFromTop (28).withTrimmedLeft (26);
            webPortLabel.setBounds (row.removeFromLeft (60));
            row.removeFromLeft (6);
            webPort.setBounds (row.removeFromLeft (70).reduced (0, 2));
        }
        webStatus.setBounds (r.removeFromTop (webStatusHeight).withTrimmedLeft (26));
        r.removeFromTop (6);
        lanOn.setBounds (r.removeFromTop (26));
        r.removeFromTop (10);
        devicesTitle.setBounds (r.removeFromTop (22));
        noDevices.setBounds (rows.empty() ? r.removeFromTop (22) : juce::Rectangle<int>());
        noDevices.setVisible (rows.empty());
        for (auto& row : rows)
        {
            auto b = r.removeFromTop (30);
            for (int i = (int) row->buttons.size() - 1; i >= 0; --i)
            {
                row->buttons[(std::size_t) i]->setBounds (b.removeFromRight (84).reduced (0, 2));
                b.removeFromRight (6);
            }
            row->label.setBounds (b);
        }
    }

private:
    struct Row
    {
        juce::Label label;
        std::vector<std::unique_ptr<juce::TextButton>> buttons;
    };

    juce::Label intro, portLabel, replyLabel, webPortLabel, oscStatus, webStatus, devicesTitle, noDevices;
    juce::ToggleButton oscOn, feedbackOn, webOn, lanOn;
    juce::TextEditor port, replyPort, webPort;
    std::vector<std::unique_ptr<Row>> rows;
    juce::String rowsKey;
    int introHeight = 40, oscStatusHeight = 22, webStatusHeight = 22;

    void load()
    {
        const auto s = oscSettings();
        oscOn.setToggleState (s.enabled, juce::dontSendNotification);
        feedbackOn.setToggleState (s.feedback, juce::dontSendNotification);
        webOn.setToggleState (s.web, juce::dontSendNotification);
        lanOn.setToggleState (s.lan, juce::dontSendNotification);
        port.setText (juce::String (s.port), false);
        replyPort.setText (juce::String (s.replyPort), false);
        webPort.setText (juce::String (s.webPort), false);
    }

    void save()
    {
        auto s = oscSettings();
        s.enabled = oscOn.getToggleState();
        s.feedback = feedbackOn.getToggleState();
        s.web = webOn.getToggleState();
        s.lan = lanOn.getToggleState();
        const auto portOf = [] (juce::TextEditor& e, int fallback) {
            const auto n = e.getText().getIntValue();
            if (! osc::validPort (n))
            {
                e.setText (juce::String (fallback), false);
                return fallback;
            }
            return n;
        };
        s.port = portOf (port, s.port);
        s.replyPort = portOf (replyPort, s.replyPort);
        s.webPort = portOf (webPort, s.webPort);
        setOscSettings (s);
        refresh (true);
    }

    void timerCallback() override { refresh (false); }

    void refresh (bool force)
    {
        const auto s = oscSettings();
        auto* oscNow = oscServer();
        auto* web = webServer();
        const auto where = s.lan ? tr ("on this network") : tr ("this computer only");
        oscStatus.setText (oscNow != nullptr ? tr ("Listening on port {0} ({1}).", { juce::String (oscNow->port()), where })
                           : s.enabled    ? tr ("Could not start: {0}", { oscError() })
                                          : tr ("Off."),
                           juce::dontSendNotification);
        oscStatus.setColour (juce::Label::textColourId, oscNow != nullptr ? colour::accent : colour::textSecondary);
        webStatus.setText (web != nullptr ? tr ("Open {0} on the phone and type the code {1}.", { web->urls().joinIntoString ("  "), web->pairingCode() })
                           : s.web        ? tr ("Could not start: {0}", { webError() })
                                          : tr ("Off."),
                           juce::dontSendNotification);
        webStatus.setColour (juce::Label::textColourId, web != nullptr ? colour::accent : colour::textSecondary);
        port.setEnabled (! s.enabled);
        replyPort.setEnabled (! s.enabled);
        webPort.setEnabled (! s.web);

        // the device rows: waiting first (Allow / Ignore), then the allowed ones (Forget)
        std::vector<std::pair<std::string, bool>> devices; // (address, allowed)
        if (oscNow != nullptr)
            for (const auto& w : oscNow->waitingDevices())
                devices.push_back ({ w.address, false });
        for (const auto& a : s.allowed)
            devices.push_back ({ a, true });
        juce::String key;
        for (const auto& [a, allowed] : devices)
            key << text (a) << (allowed ? "+" : "?") << ";";
        const auto width = getWidth() > 0 ? getWidth() : panelWidth;
        const auto heights = std::make_tuple (textHeight (intro.getText(), type::body, width), textHeight (oscStatus.getText(), type::body, width - 26),
                                              textHeight (webStatus.getText(), type::body, width - 26));
        const bool sizes = std::get<0> (heights) != introHeight || std::get<1> (heights) != oscStatusHeight || std::get<2> (heights) != webStatusHeight;
        if (! force && key == rowsKey && ! sizes)
            return;
        std::tie (introHeight, oscStatusHeight, webStatusHeight) = heights;
        if (key != rowsKey || force)
        {
            rowsKey = key;
            rows.clear();
            for (const auto& [address, allowed] : devices)
            {
                auto row = std::make_unique<Row>();
                addAndMakeVisible (row->label);
                styleNote (row->label, false);
                row->label.setJustificationType (juce::Justification::centredLeft);
                row->label.setText (allowed ? tr ("{0}: allowed", { text (address) }) : tr ("{0}: waiting", { text (address) }), juce::dontSendNotification);
                const auto add = [&] (const juce::String& caption, std::function<void()> click, bool primary) {
                    auto b = std::make_unique<juce::TextButton> (caption);
                    ui::dialog::styleButton (*b, primary);
                    b->onClick = std::move (click);
                    addAndMakeVisible (*b);
                    row->buttons.push_back (std::move (b));
                };
                const auto a = address;
                if (allowed)
                    add (tr ("Forget"), [this, a] {
                        auto st = oscSettings();
                        st.allowed.erase (std::remove (st.allowed.begin(), st.allowed.end(), a), st.allowed.end());
                        if (auto* o = oscServer())
                            o->forget (a);
                        setOscSettings (st);
                        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OscPanel> (this)] { if (safe) safe->refresh (true); });
                    }, false);
                else
                {
                    add (tr ("Allow"), [this, a] {
                        auto st = oscSettings();
                        if (std::find (st.allowed.begin(), st.allowed.end(), a) == st.allowed.end() && st.allowed.size() < osc::Gate::maxAllowed)
                            st.allowed.push_back (a);
                        if (auto* o = oscServer())
                            o->allow (a);
                        setOscSettings (st);
                        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OscPanel> (this)] { if (safe) safe->refresh (true); });
                    }, false); // (SG-21: Close stays the one accent button)
                    add (tr ("Ignore"), [this, a] {
                        if (auto* o = oscServer())
                            o->ignore (a);
                        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<OscPanel> (this)] { if (safe) safe->refresh (true); });
                    }, false);
                }
                rows.push_back (std::move (row));
            }
        }
        const auto h = introHeight + 8 + 26 + 28 + 26 + oscStatusHeight + 6 + 26 + 28 + webStatusHeight + 6 + 26 + 10 + 22
                       + (rows.empty() ? 22 : 30 * (int) rows.size());
        if (h != getHeight())
        {
            setSize (panelWidth, h);
            if (onHeightChanged)
                onHeightChanged();
        }
        resized();
    }
};

class OscDialog final : public ui::dialog::Dialog
{
public:
    OscDialog() : ui::dialog::Dialog (tr ("OSC and phone remote"), panelWidth + 2 * ui::dialog::padding)
    {
        setComponentID ("osc.dialog");
        addContent (panel);
        panel.onHeightChanged = [this] { layout(); };
        addDialogButton (tr ("Close"), 0, true, true);
    }

private:
    OscPanel panel;
};
} // namespace

std::unique_ptr<juce::AlertWindow> makeOscDialog()
{
    return std::make_unique<OscDialog>();
}

void showOscDialog()
{
    auto* window = makeOscDialog().release();
    window->enterModalState (true, nullptr, true);
    keepAboveMainWindow (*window);
}
} // namespace lynx::remoteui
