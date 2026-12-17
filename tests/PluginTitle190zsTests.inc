// Round 190zs (issues #521 / #522): a hosted plugin's window title (core/PluginTitle.h): LYNX's "<plugin> - <insert>
// (slot N)" for a Mixer slot, never empty, and the plugin's format after its name while the LYNX extra is on.

TEST (pluginTitle190zs_format_tags)
{
    using namespace lynx::plugintitle;
    CHECK (formatTag ("VST3") == "VST3");
    CHECK (formatTag ("VST") == "VST2");
    CHECK (formatTag ("CLAP") == "CLAP");
    CHECK (formatTag ("LV2") == "LV2");
    CHECK (formatTag ("AudioUnit") == "AU");
    CHECK (formatTag ("VST", true) == "VST2 32-bit");
    CHECK (formatTag ("").empty());          // (LYNX's own effects: no format)
    CHECK (formatTag ("Internal").empty());
    CHECK (formatTag ("", true).empty());
}

TEST (pluginTitle190zs_slot_title_as_lynx_effects)
{
    using namespace lynx::plugintitle;
    // #521: the reporter's ZL Equalizer 2 on insert "Kick rock", slot 1, as LYNX's own "Fruity Reeverb 2 - SP_VERB (slot 1)"
    CHECK (forSlot ("ZL Equalizer 2", "VST3", false, "Kick rock", "slot 1") == "ZL Equalizer 2 - Kick rock (slot 1)");
    // #522: with the extra on, the format after the name ("Compressor [VST3]")
    CHECK (forSlot ("ZL Equalizer 2", "VST3", true, "Kick rock", "slot 1") == "ZL Equalizer 2 [VST3] - Kick rock (slot 1)");
    CHECK (forSlot ("Fruity Reeverb 2", "", true, "SP_VERB", "slot 1") == "Fruity Reeverb 2 - SP_VERB (slot 1)"); // (no format: none)
    CHECK (nameWithFormat ("Compressor", "VST3", true) == "Compressor [VST3]");
    CHECK (nameWithFormat ("Compressor", "VST3", false) == "Compressor");
    CHECK (nameWithFormat ("Serum", "", true) == "Serum");
    // the docked frame draws "<name> - <insert>" bright and " (slot N)" dim: the title still ends with the slot part
    const auto t = forSlot ("A (B)", "CLAP", true, "Insert 3", "slot 10");
    CHECK (t == "A (B) [CLAP] - Insert 3 (slot 10)");
    CHECK (t.substr (t.rfind (" (")) == " (slot 10)");
}

TEST (pluginTitle190zs_extra_listed_on_by_default_off_in_fl_exact)
{
    bool listed = false;
    for (const auto& item : lynx::extras::items)
        listed = listed || (item.id == "plugins.formatInTitle" && item.settingsKey == "ui-options.txt:pluginFormatInTitle");
    CHECK (listed);
    CHECK (lynx::plugintitle::showFormat); // (on by default: visual only)
    bool inFlExact = false;
    for (const auto id : lynx::extras::onInFlExact)
        inFlExact = inFlExact || id == "plugins.formatInTitle";
    CHECK (! inFlExact);
}
