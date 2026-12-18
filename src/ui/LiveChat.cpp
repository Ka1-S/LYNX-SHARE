#include "ui/LiveChat.h"
#include "engine/SafeText.h"

#include <algorithm>
#include <memory>
#include <vector>

#include "engine/LiveSessions.h"
#include "ui/I18n.h"
#include "ui/Theme.h"
#include "ui/WindowOwner.h"

namespace lynx::liveui
{
using namespace theme;

namespace
{
using Line = LiveSessionManager::ChatLine;
using Person = LiveSessionManager::Person;

// What the chat panel shows and does (round 190zz-C): the live session's, or a made-up one for the pictures.
struct ChatModel
{
    virtual ~ChatModel() = default;
    virtual std::vector<Line> lines() = 0;
    virtual std::vector<Line> history() = 0;
    virtual std::vector<Person> people() = 0;
    virtual juce::StringArray typing() = 0;
    virtual juce::StringArray readBy (const Line&) = 0;
    virtual bool keeps() = 0;
    virtual void setKeep (bool) = 0;
    virtual bool isHost() = 0;
    virtual bool following() = 0;
    virtual void setFollowing (bool) = 0;
    virtual bool connected() = 0;
    virtual void send (const juce::String&) = 0;
    virtual void typingNow() = 0;
    virtual void markRead() = 0;
    virtual double barTicks() = 0;
};

struct LiveModel final : ChatModel
{
    explicit LiveModel (LiveSessionManager& l) : live (l) {}
    LiveSessionManager& live;
    std::vector<Line> lines() override { return { live.getChat().begin(), live.getChat().end() }; }
    std::vector<Line> history() override { return { live.getChatHistory().begin(), live.getChatHistory().end() }; }
    std::vector<Person> people() override { return live.getPeople(); }
    juce::StringArray typing() override { return live.typingNames(); }
    juce::StringArray readBy (const Line& l) override { return live.readBy (l); }
    bool keeps() override { return live.keepsChat(); }
    void setKeep (bool on) override { live.setKeepChat (on); }
    bool isHost() override { return live.isHost(); }
    bool following() override { return live.isFollowingTransport(); }
    void setFollowing (bool on) override { live.setFollowTransport (on); }
    bool connected() override { return live.getState() == LiveSessionManager::State::live; }
    void send (const juce::String& t) override { live.sendChat (t); }
    void typingNow() override { live.chatTyping(); }
    void markRead() override { live.markChatRead(); }
    double barTicks() override { return (double) live.barTicksForChat(); }
};

// The made-up session of the pictures (17 Dec 2026, 15:00-15:20): Ana hosts, Rui is this computer, Lia went away.
struct ShotModel final : ChatModel
{
    static juce::int64 at (int h, int m) { return juce::Time (2026, 11, 17, h, m).toMilliseconds(); }
    static Line line (std::uint32_t tag, const char* name, std::uint32_t colour, int h, int m, const char* text, bool mine = false, std::uint32_t id = 0, bool pending = false)
    {
        Line l;
        l.tag = tag;
        l.name = name;
        l.colour = colour;
        l.at = at (h, m);
        l.text = lynx::utf8text::toJuce (text);
        l.mine = mine;
        l.id = id;
        l.pending = pending;
        return l;
    }
    std::vector<Line> lines() override
    {
        return { line (1, "Ana", 0xFFE5484D, 15, 2, "Bass is in, check the drop at bar 33", false, 1),
                 line (2, "Rui", 0xFF3D9BE9, 15, 4, "Nice! I'll do the hats on my rows", true, 2),
                 line (1, "Ana", 0xFFE5484D, 15, 6, "Lia, can you send the vocal take?", false, 3),
                 line (2, "Rui", 0xFF3D9BE9, 15, 9, "Hats done, have a listen", true, 4),
                 line (2, "Rui", 0xFF3D9BE9, 15, 10, "Swing at 56 % feels better", true, 0, true) };
    }
    std::vector<Line> history() override
    {
        auto a = line (1, "Ana", 0xFFE5484D, 21, 40, "Tomorrow at three, same room?"), b = line (2, "Rui", 0xFF3D9BE9, 21, 41, "Yes, see you then", true);
        a.at -= 24 * 3600 * 1000LL; // (the day before)
        b.at -= 24 * 3600 * 1000LL;
        return { a, b };
    }
    std::vector<Person> people() override
    {
        Person ana, rui, lia;
        ana.tag = 1, ana.name = "Ana", ana.colour = 0xFFE5484D, ana.host = true, ana.online = true, ana.playing = true, ana.position = 32 * 384.0, ana.since = at (15, 0);
        rui.tag = 2, rui.name = "Rui", rui.colour = 0xFF3D9BE9, rui.me = true, rui.online = true, rui.since = at (15, 1);
        lia.tag = 3, lia.name = "Lia", lia.colour = 0xFF46C27A, lia.since = at (15, 7);
        return { ana, rui, lia };
    }
    juce::StringArray typing() override { return { "Ana" }; }
    juce::StringArray readBy (const Line& l) override { return l.id == 4 ? juce::StringArray { "Ana" } : juce::StringArray(); }
    bool keeps() override { return true; }
    void setKeep (bool) override {}
    bool isHost() override { return false; }
    bool following() override { return true; }
    void setFollowing (bool) override {}
    bool connected() override { return true; }
    void send (const juce::String&) override {}
    void typingNow() override {}
    void markRead() override {}
    double barTicks() override { return 384.0; }
};

juce::String timeOf (juce::int64 ms)
{
    const juce::Time t (ms);
    const auto today = juce::Time::getCurrentTime();
    const bool sameDay = t.getYear() == today.getYear() && t.getMonth() == today.getMonth() && t.getDayOfMonth() == today.getDayOfMonth();
    return sameDay ? t.toString (false, true, false, true) : t.toString (true, true, false, true);
}

// Round 190zz-C (I-onlineSessions 83cbad): who is in the session — a dot in their colour, the name and what they do
class PeopleStrip final : public juce::Component
{
public:
    static constexpr int rowHeight = 18;
    std::vector<Person> people;
    juce::StringArray typing;
    double barTicks = 384.0;

    int wanted() const { return 6 + rowHeight * (int) std::min<std::size_t> (people.size(), 4); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (colour::bg1);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
        auto r = getLocalBounds().reduced (8, 3);
        g.setFont (font (type::small));
        for (std::size_t i = 0; i < people.size() && i < 4; ++i)
        {
            const auto& p = people[i];
            auto row = r.removeFromTop (rowHeight);
            const bool here = p.online || p.me;
            const auto dot = row.removeFromLeft (14).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
            g.setColour (juce::Colour (p.colour).withMultipliedAlpha (here ? 1.0f : 0.4f));
            if (here)
                g.fillEllipse (dot);
            else
                g.drawEllipse (dot, 1.4f);
            const auto name = p.name + (p.me ? " (" + tr ("you") + ")" : juce::String()) + (p.host ? juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + tr ("host") : juce::String());
            juce::String what;
            if (! here)
                what = tr ("away since {0}", { timeOf (p.since) });
            else if (typing.contains (p.name) && ! p.me)
                what = tr ("typing...");
            else if (p.recording)
                what = tr ("recording");
            else if (p.playing)
                what = tr ("playing, bar {0}", { juce::String (1 + (int) (p.position / std::max (1.0, barTicks))) });
            else
                what = tr ("here since {0}", { timeOf (p.since) });
            g.setColour (here ? colour::textPrimary : colour::textSecondary);
            g.drawText (name, row.removeFromLeft (row.getWidth() / 2), juce::Justification::centredLeft, true);
            g.setColour (p.recording && here ? colour::accent : colour::textSecondary);
            g.drawText (what, row, juce::Justification::centredRight, true);
        }
    }
};

// The chat: who is here, the lines (name in the person's colour; earlier kept lines first), what is typing, a text box
// (Enter sends), "Keep this chat on this computer" and, for guests, "Follow the host's transport".
class ChatPanel final : public juce::Component, private juce::Timer
{
public:
    explicit ChatPanel (std::unique_ptr<ChatModel> m) : model (std::move (m))
    {
        addAndMakeVisible (peopleStrip);
        addAndMakeVisible (log);
        log.setMultiLine (true, true);
        log.setReadOnly (true);
        log.setCaretVisible (false);
        log.setScrollbarsShown (true);
        log.setColour (juce::TextEditor::backgroundColourId, colour::bg0);
        log.setColour (juce::TextEditor::outlineColourId, colour::border);
        addAndMakeVisible (typingLabel);
        typingLabel.setFont (font (type::small));
        typingLabel.setColour (juce::Label::textColourId, colour::textSecondary);
        addAndMakeVisible (input);
        input.setTextToShowWhenEmpty (tr ("Write a message and press Enter"), colour::textDisabled);
        input.setColour (juce::TextEditor::backgroundColourId, colour::bg1);
        input.onReturnKey = [this] { send(); };
        input.onTextChange = [this] {
            if (input.getText().isNotEmpty())
                model->typingNow();
        };
        addAndMakeVisible (sendButton);
        sendButton.setButtonText (tr ("Send"));
        sendButton.onClick = [this] { send(); };
        addAndMakeVisible (keep);
        keep.setButtonText (tr ("Keep this chat on this computer"));
        keep.setTooltip (tr ("Saves this room's chat on this computer only (never on the relay), so you can read it after the session: "
                             "File › Online session › Saved chats. Unticked, the saved copy is deleted."));
        keep.setToggleState (model->keeps(), juce::dontSendNotification);
        keep.onClick = [this] { model->setKeep (keep.getToggleState()); };
        addAndMakeVisible (follow);
        follow.setButtonText (tr ("Follow the host's transport (play, stop and position)"));
        follow.setToggleState (model->following(), juce::dontSendNotification);
        follow.onClick = [this] { model->setFollowing (follow.getToggleState()); };
        follow.setVisible (! model->isHost());
        setSize (440, 460);
        refresh();
        startTimer (250);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        peopleStrip.setBounds (r.removeFromTop (peopleStrip.wanted()));
        r.removeFromTop (6);
        if (follow.isVisible())
            follow.setBounds (r.removeFromBottom (24));
        keep.setBounds (r.removeFromBottom (24));
        auto bottom = r.removeFromBottom (30);
        typingLabel.setBounds (r.removeFromBottom (18));
        r.removeFromBottom (2);
        sendButton.setBounds (bottom.removeFromRight (72));
        bottom.removeFromRight (6);
        input.setBounds (bottom);
        log.setBounds (r);
    }

    void paint (juce::Graphics& g) override { g.fillAll (colour::bg2); }

    void refreshForShot() { refresh(); }

private:
    std::unique_ptr<ChatModel> model;
    PeopleStrip peopleStrip;
    juce::TextEditor log, input;
    juce::Label typingLabel;
    juce::TextButton sendButton;
    juce::ToggleButton keep, follow;
    juce::String shownKey, peopleKey;

    void send()
    {
        const auto text = input.getText().trim();
        if (text.isEmpty())
            return;
        if (! model->connected())
        {
            log.moveCaretToEnd();
            log.insertTextAtCaret (tr ("(Not connected: the message was not sent.)") + "\n");
            return;
        }
        model->send (text);
        input.clear();
    }

    void timerCallback() override { refresh(); }

    void addLine (const Line& line, const juce::String& meta)
    {
        log.setColour (juce::TextEditor::textColourId, juce::Colour (line.colour).withAlpha (1.0f));
        log.setFont (juce::Font (font (theme::px (13.0f), true)));
        log.insertTextAtCaret (line.name + (line.mine ? " (" + tr ("you") + ")" : juce::String()) + "  ");
        log.setColour (juce::TextEditor::textColourId, colour::textSecondary);
        log.setFont (juce::Font (font (theme::px (12.0f))));
        log.insertTextAtCaret (timeOf (line.at) + (meta.isNotEmpty() && line.pending ? juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + meta : juce::String()) + "\n");
        log.setColour (juce::TextEditor::textColourId, colour::textPrimary);
        log.setFont (juce::Font (font (theme::px (13.0f))));
        log.insertTextAtCaret (line.text + "\n");
        if (meta.isNotEmpty() && ! line.pending) // (under your last line: delivered / read by)
        {
            log.setColour (juce::TextEditor::textColourId, colour::textSecondary);
            log.setFont (juce::Font (font (theme::px (12.0f))));
            log.insertTextAtCaret (meta + "\n");
        }
        log.insertTextAtCaret ("\n");
    }

    void refresh()
    {
        const auto lines = model->lines();
        const auto history = model->history();
        // your last line that the host passed on: "Delivered", or who has read it
        int lastMine = -1;
        for (int i = (int) lines.size() - 1; i >= 0; --i)
            if (lines[(std::size_t) i].mine && ! lines[(std::size_t) i].pending)
            {
                lastMine = i;
                break;
            }
        const auto readers = lastMine >= 0 ? model->readBy (lines[(std::size_t) lastMine]) : juce::StringArray();
        juce::String key;
        key << (int) history.size() << "|" << readers.joinIntoString (",") << "|" << lastMine;
        for (const auto& l : lines)
            key << "|" << (juce::int64) l.at << (l.pending ? "p" : "") << (int) l.id << l.text.hashCode();
        if (key != shownKey)
        {
            shownKey = key;
            log.clear();
            if (! history.empty())
            {
                log.setColour (juce::TextEditor::textColourId, colour::textSecondary);
                log.setFont (juce::Font (font (theme::px (12.0f), true)));
                log.insertTextAtCaret (tr ("Earlier in this room (kept on this computer)") + "\n\n");
                for (const auto& l : history)
                    addLine (l, {});
                log.setColour (juce::TextEditor::textColourId, colour::textSecondary);
                log.setFont (juce::Font (font (theme::px (12.0f), true)));
                log.insertTextAtCaret (tr ("This session") + "\n\n");
            }
            for (int i = 0; i < (int) lines.size(); ++i)
            {
                const auto& l = lines[(std::size_t) i];
                juce::String meta;
                if (l.pending)
                    meta = tr ("Sending...");
                else if (i == lastMine)
                    meta = readers.isEmpty() ? tr ("Delivered") : tr ("Read by {0}", { readers.joinIntoString (", ") });
                addLine (l, meta);
            }
            log.moveCaretToEnd();
        }
        // who is here, who is typing
        peopleStrip.people = model->people();
        peopleStrip.typing = model->typing();
        peopleStrip.barTicks = model->barTicks();
        juce::String pk;
        for (const auto& p : peopleStrip.people)
            pk << (int) p.tag << p.name << (p.online ? "o" : "") << (p.playing ? "p" + juce::String ((int) (p.position / std::max (1.0, peopleStrip.barTicks))) : "")
               << (p.recording ? "r" : "") << (juce::int64) p.since << ";";
        pk << peopleStrip.typing.joinIntoString (",");
        if (pk != peopleKey)
        {
            const bool size = peopleKey.isEmpty() || peopleStrip.wanted() != peopleStrip.getHeight();
            peopleKey = pk;
            peopleStrip.repaint();
            if (size)
                resized();
        }
        const auto typing = peopleStrip.typing;
        typingLabel.setText (typing.isEmpty() ? juce::String()
                             : typing.size() == 1 ? tr ("{0} is typing...", { typing[0] })
                                                  : tr ("{0} are typing...", { typing.joinIntoString (", ") }),
                             juce::dontSendNotification);
        if (keep.getToggleState() != model->keeps())
            keep.setToggleState (model->keeps(), juce::dontSendNotification);
        if (follow.getToggleState() != model->following())
            follow.setToggleState (model->following(), juce::dontSendNotification);
        if (isShowing())
            model->markRead();
    }
};

class ChatWindow final : public juce::DocumentWindow
{
public:
    explicit ChatWindow (LiveSessionManager& live) : juce::DocumentWindow (tr ("Session chat"), colour::bg2, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new ChatPanel (std::make_unique<LiveModel> (live)), true);
        setResizable (true, false);
        setResizeLimits (300, 260, 1200, 1400);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        keepAboveMainWindow (*this);
    }
    void closeButtonPressed() override { setVisible (false); }
};

std::unique_ptr<ChatWindow> window;
LiveSessionManager* windowFor = nullptr;

// Round 190zz-C: the kept chats — a list on the left (whose session, when, how many lines), the lines on the right,
// "Delete" for the one picked
class SavedChatsPanel final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit SavedChatsPanel (juce::File f) : folder (std::move (f))
    {
        addAndMakeVisible (list);
        list.setModel (this);
        list.setRowHeight (40);
        list.setColour (juce::ListBox::backgroundColourId, colour::bg1);
        addAndMakeVisible (text);
        text.setMultiLine (true, true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        text.setColour (juce::TextEditor::backgroundColourId, colour::bg0);
        addAndMakeVisible (remove);
        remove.setButtonText (tr ("Delete"));
        remove.onClick = [this] {
            const auto row = list.getSelectedRow();
            if (row >= 0 && row < (int) chats.size())
                chats[(std::size_t) row].file.deleteFile();
            reload();
        };
        addAndMakeVisible (note);
        note.setFont (font (type::small));
        note.setColour (juce::Label::textColourId, colour::textSecondary);
        note.setText (tr ("Kept on this computer only, when \"Keep this chat on this computer\" was ticked in the session chat."), juce::dontSendNotification);
        setSize (640, 420);
        reload();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        note.setBounds (r.removeFromBottom (20));
        auto left = r.removeFromLeft (220);
        remove.setBounds (left.removeFromBottom (28));
        left.removeFromBottom (6);
        list.setBounds (left);
        r.removeFromLeft (8);
        text.setBounds (r);
    }

    void paint (juce::Graphics& g) override { g.fillAll (colour::bg2); }

private:
    juce::File folder;
    std::vector<LiveSessionManager::SavedChat> chats;
    juce::ListBox list;
    juce::TextEditor text;
    juce::TextButton remove;
    juce::Label note;

    void reload()
    {
        chats = LiveSessionManager::savedChats (folder);
        list.updateContent();
        list.selectRow (chats.empty() ? -1 : 0);
        show (chats.empty() ? -1 : 0);
        remove.setEnabled (! chats.empty());
    }

    void show (int row)
    {
        text.clear();
        if (row < 0 || row >= (int) chats.size())
        {
            text.setColour (juce::TextEditor::textColourId, colour::textSecondary);
            text.insertTextAtCaret (tr ("No chat is kept on this computer."));
            return;
        }
        for (const auto& line : LiveSessionManager::readSavedChat (chats[(std::size_t) row].file))
        {
            text.setColour (juce::TextEditor::textColourId, juce::Colour (line.colour).withAlpha (1.0f));
            text.setFont (juce::Font (font (theme::px (13.0f), true)));
            text.insertTextAtCaret (line.name + (line.mine ? " (" + tr ("you") + ")" : juce::String()) + "  ");
            text.setColour (juce::TextEditor::textColourId, colour::textSecondary);
            text.setFont (juce::Font (font (theme::px (12.0f))));
            text.insertTextAtCaret (juce::Time (line.at).toString (true, true, false, true) + "\n");
            text.setColour (juce::TextEditor::textColourId, colour::textPrimary);
            text.setFont (juce::Font (font (theme::px (13.0f))));
            text.insertTextAtCaret (line.text + "\n\n");
        }
        text.moveCaretToTop (false);
    }

    int getNumRows() override { return (int) chats.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) chats.size())
            return;
        const auto& c = chats[(std::size_t) row];
        if (selected)
        {
            g.setColour (colour::accent.withAlpha (0.25f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (colour::textPrimary);
        g.setFont (font (type::body, true));
        g.drawText (tr ("{0}'s session", { c.title.isNotEmpty() ? c.title : tr ("someone else") }), 8, 3, w - 12, 18, juce::Justification::centredLeft, true);
        g.setColour (colour::textSecondary);
        g.setFont (font (type::small));
        g.drawText (c.saved.toString (true, true, false, true) + juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")) + tr ("{0} lines", { juce::String (c.lines) }), 8, 21, w - 12, 16,
                    juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int last) override { show (last); }
};

class SavedChatsWindow final : public juce::DocumentWindow
{
public:
    SavedChatsWindow() : juce::DocumentWindow (tr ("Saved chats"), colour::bg2, DocumentWindow::closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new SavedChatsPanel (LiveSessionManager::defaultChatFolder()), true);
        setResizable (true, false);
        setResizeLimits (420, 260, 1600, 1400);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
        keepAboveMainWindow (*this);
    }
    void closeButtonPressed() override { setVisible (false); }
};
std::unique_ptr<SavedChatsWindow> savedWindow;
} // namespace

void showChat (LiveSessionManager& live)
{
    if (window == nullptr || windowFor != &live)
    {
        window = std::make_unique<ChatWindow> (live);
        windowFor = &live;
    }
    window->setVisible (true);
    window->toFront (true);
    if (auto* panel = window->getContentComponent())
        panel->grabKeyboardFocus();
    live.markChatRead();
}

void closeChat()
{
    window.reset();
    windowFor = nullptr;
    savedWindow.reset();
}

bool chatVisible()
{
    return window != nullptr && window->isVisible();
}

void showSavedChats()
{
    savedWindow = std::make_unique<SavedChatsWindow>(); // (a fresh list each time)
    savedWindow->toFront (true);
}

bool hasSavedChats()
{
    return ! LiveSessionManager::savedChats().empty();
}

std::unique_ptr<juce::Component> makeChatPanel (LiveSessionManager& live)
{
    return std::make_unique<ChatPanel> (std::make_unique<LiveModel> (live));
}

std::unique_ptr<juce::Component> makeChatPanelForShot()
{
    return std::make_unique<ChatPanel> (std::make_unique<ShotModel>());
}

std::unique_ptr<juce::Component> makeSavedChatsPanel (const juce::File& folder)
{
    return std::make_unique<SavedChatsPanel> (folder);
}

void showPermissions (LiveSessionManager& live)
{
    if (! live.isHost() || ! live.isActive())
        return;
    std::vector<LiveSessionManager::Person> guests;
    for (const auto& p : live.getPeople())
        if (! p.host)
            guests.push_back (p);
    if (guests.empty())
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, tr ("People and permissions"),
                                                tr ("Nobody has joined yet. Send the invite code to the people you want in the session."));
        return;
    }
    auto* w = new juce::AlertWindow (tr ("People and permissions"),
                                     tr ("What each person may change, from now on. Turning a permission off never deletes anything."),
                                     juce::MessageBoxIconType::NoIcon);
    // (round 190on: the last choice removes the person; owner decision, recommended: a new invite code for new joins)
    const juce::StringArray roles { tr ("Their own channels, patterns, inserts and rows"), tr ("Their own parts + tempo and project settings"),
                                    tr ("Everything"), tr ("Listen only (no edits)"), tr ("Remove from the session") };
    const juce::StringArray keeps { tr ("Only their own part"), tr ("A full copy of the project") };
    for (const auto& p : guests)
    {
        const auto id = juce::String ((int) p.tag);
        const auto label = p.name + (p.online ? juce::String() : " (" + tr ("offline") + ")");
        w->addComboBox ("role" + id, roles, label);
        const int role = p.permissions.listener ? 3 : p.permissions.editEverything ? 2 : p.permissions.settings ? 1 : 0;
        w->getComboBoxComponent ("role" + id)->setSelectedItemIndex (role, juce::dontSendNotification);
        w->addComboBox ("keep" + id, keeps, tr ("{0} keeps at the end", { p.name }));
        w->getComboBoxComponent ("keep" + id)->setSelectedItemIndex (p.keepFull ? 1 : 0, juce::dontSendNotification);
    }
    w->addComboBox ("code", { tr ("Give the session a new invite code (the people still in it keep going)"), tr ("Keep the same code") },
                    tr ("When someone is removed"));
    w->getComboBoxComponent ("code")->setSelectedItemIndex (0, juce::dontSendNotification);
    w->addButton (tr ("Apply"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (tr ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, guests, &live] (int result) {
                            if (result != 1 || ! live.isActive())
                                return;
                            const auto newCode = w->getComboBoxComponent ("code")->getSelectedItemIndex() != 1;
                            std::vector<std::uint32_t> removing;
                            for (const auto& p : guests)
                            {
                                const auto id = juce::String ((int) p.tag);
                                const int role = w->getComboBoxComponent ("role" + id)->getSelectedItemIndex();
                                if (role == 4)
                                {
                                    removing.push_back (p.tag);
                                    continue;
                                }
                                live::Permissions perms;
                                perms.settings = role == 1;
                                perms.editEverything = role == 2;
                                perms.listener = role == 3;
                                const bool full = w->getComboBoxComponent ("keep" + id)->getSelectedItemIndex() == 1;
                                if (! (perms == p.permissions) || full != p.keepFull)
                                    live.setPermissions (p.tag, perms, full);
                            }
                            // (one new code for all of them: only the last removal changes it)
                            for (std::size_t i = 0; i < removing.size(); ++i)
                                live.removeGuest (removing[i], newCode && i + 1 == removing.size());
                        }),
                        true);
}
} // namespace lynx::liveui
