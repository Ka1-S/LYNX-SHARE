#pragma once

// Online Sessions, phase 2 (round 169j): the live session's chat window (with "Follow the host's transport" for
// guests) and the host's "People and permissions" dialog. engine/LiveSessions.h does the work.
// Round 190zz-C (audit I-liveChat c5fa7c / 676e6d, I-onlineSessions 83cbad): the chat window also shows who is in the
// session (here / away since when, playing, recording, typing), "Sending..." / "Read by ..." under your lines, who is
// typing, and "Keep this chat on this computer" (off by default; core/LiveChatLog.h); File › Online session › "Saved
// chats..." shows the kept ones after the session.

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace lynx
{
class LiveSessionManager;

namespace liveui
{
// Opens (or brings to the front) the session's chat window.
void showChat (LiveSessionManager& live);
// Closes it (the session ended, the app quits).
void closeChat();
// Whether it is open and in front (new lines are then read at once).
bool chatVisible();
// The host: each guest's role and what they keep at the end, changed during the session.
void showPermissions (LiveSessionManager& live);
// Round 190zz-C: the kept chats of this computer (any time, also after the session): read them, delete one.
void showSavedChats();
bool hasSavedChats();

// (the shot / check routes) The chat panel on a live session; and on a made-up session (Ana hosts, Rui is "you", Lia is
// away; history, a line sending, one read, Ana typing), for pictures without a relay.
std::unique_ptr<juce::Component> makeChatPanel (LiveSessionManager& live);
std::unique_ptr<juce::Component> makeChatPanelForShot();
std::unique_ptr<juce::Component> makeSavedChatsPanel (const juce::File& folder);
} // namespace liveui
} // namespace lynx
