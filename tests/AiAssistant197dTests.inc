// Round 197d: the AI assistant's key (View > AI assistant): FL Studio's Gopher key, Alt+F1, free in every context of the key
// map; GNOME (the Activities overview) and KDE (the application launcher) keep Alt+F1, so it moves to Shift+Alt+F1 there.

#include "core/SettingsTransfer.h"

TEST (ai197d_assistant_key_alt_f1_moves_where_the_desktop_keeps_it)
{
    using namespace lynx::keys;
    using lynx::oskeys::Desktop;
    using lynx::oskeys::Platform;
    using Os = lynx::modmap::Os;
    const KeyMap fl (Platform::flReference()), plain (Platform { Os::linuxOs, Desktop::other }), gnome (Platform { Os::linuxOs, Desktop::gnome }),
        kde (Platform { Os::linuxOs, Desktop::kde });
    CHECK ((fl.chordsFor ("view.aiAssistant") == std::vector<Chord> { { f1, alt } }));
    CHECK ((plain.chordsFor ("view.aiAssistant") == std::vector<Chord> { { f1, alt } }));
    CHECK ((gnome.chordsFor ("view.aiAssistant") == std::vector<Chord> { { f1, (std::uint8_t) (alt | shift) } }));
    CHECK ((kde.chordsFor ("view.aiAssistant") == std::vector<Chord> { { f1, (std::uint8_t) (alt | shift) } }));
    // nothing else answers Alt+F1 in any context
    for (const auto ctx : { Context::global, Context::pianoRoll, Context::playlist, Context::channelRack, Context::mixer, Context::browser })
    {
        CHECK (fl.find (Chord { f1, alt }, ctx, false) == "view.aiAssistant");
    }
}

TEST (ai197d_settings_export_leaves_the_assistant_files_out)
{
    using lynx::settingstransfer::exportable;
    CHECK (! exportable ("ai-assistant.json", false));
    CHECK (! exportable ("ai-assistant-secret.bin", false));
    CHECK (! exportable ("control", true));
}
