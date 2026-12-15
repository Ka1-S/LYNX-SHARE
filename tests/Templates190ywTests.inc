// Round 190yw (0.1.35 ledger J-templates): templates in subfolders, FL / Live template files, FL's .nfo and FL Studio's
// installed templates (core/Templates.h). FL 2026 keeps its templates as Data/Templates/<Category>/<Template>/<Name>.flp
// with <Name>.nfo beside it ("Description=...\r\nMenuIconIndex=-111"); File › New from template shows the categories as
// submenus, then Empty (REA_rodada186a §1, dock186a/shots/fl-03c.png).
#include "core/Templates.h"

TEST (templates190yw_choice_text_reads_old_values_as_before_and_new_paths)
{
    using namespace lynx;
    using K = TemplateChoice::Kind;
    // the forms saved before this round read exactly as they did
    CHECK (TemplateChoice::parse ("").isLynxDefault());
    CHECK ((TemplateChoice::parse ("builtin:House") == TemplateChoice { K::builtIn, "House" }));
    CHECK ((TemplateChoice::parse ("user:Vocal chain.lynx") == TemplateChoice { K::user, "Vocal chain.lynx" }));
    CHECK ((TemplateChoice::parse ("user:a:b.lynx") == TemplateChoice { K::user, "a:b.lynx" })); // (a file name only: as before)
    for (const char* bad : { "user:../x.lynx", "user:C:\\x.lynx", "user:", "user:..", "user:.", "builtin:Nope", "garbage" })
        CHECK (TemplateChoice::parse (bad).isLynxDefault());

    // a template in a subfolder, and FL Studio's installed ones
    const TemplateChoice drums { K::user, "Drums/Trap kit.lynx" };
    CHECK (drums.toText() == "user:Drums/Trap kit.lynx" && TemplateChoice::parse (drums.toText()) == drums);
    const TemplateChoice basic { K::flStudio, "Minimal/Basic with limiter/Basic with limiter.flp" };
    CHECK (basic.toText() == "fl:Minimal/Basic with limiter/Basic with limiter.flp" && TemplateChoice::parse (basic.toText()) == basic);
    const TemplateChoice flat { K::flStudio, "Empty.flp" };
    CHECK (TemplateChoice::parse (flat.toText()) == flat);
    const TemplateChoice set { K::user, "Live sets/Session.als" };
    CHECK (TemplateChoice::parse (set.toText()) == set);

    // a path that leaves its folder, is absolute or names a drive never reaches the file system
    for (const char* bad : { "user:a/../../x.lynx", "user:/etc/x.lynx", "user:C:/x.lynx", "user:a//b.lynx", "user:a/", "user:./a/b.lynx",
                             "fl:../Templates/x.flp", "fl:a\\b/c.flp", "fl:", "fl:a/.." })
        CHECK (TemplateChoice::parse (bad).isLynxDefault());
}

TEST (templates190yw_template_files_and_names)
{
    using namespace lynx;
    CHECK (isSafeTemplatePath ("Advanced/Electronic/Trap.flp") && isSafeTemplatePath ("Trap kit.lynx"));
    CHECK (! isSafeTemplatePath ("") && ! isSafeTemplatePath ("/x.lynx") && ! isSafeTemplatePath ("a/../x.lynx") && ! isSafeTemplatePath ("a\\x.lynx")
           && ! isSafeTemplatePath ("C:/x.lynx") && ! isSafeTemplatePath ("a//x.lynx") && ! isSafeTemplatePath ("a/x\n.lynx"));

    // .lynx, .flp and .als in any letter case; not other files, hidden ones, Live's own backups or too deep
    CHECK (isTemplateFile ("Trap kit.lynx") && isTemplateFile ("Empty/Empty.flp") && isTemplateFile ("Sets/Session.ALS") && isTemplateFile ("x/Y.Flp"));
    CHECK (! isTemplateFile ("Empty/Empty.nfo") && ! isTemplateFile ("notes.txt") && ! isTemplateFile ("noextension"));
    CHECK (! isTemplateFile (".hidden.lynx") && ! isTemplateFile (".git/x.lynx"));
    CHECK (! isTemplateFile ("Session/Backup/Session [2026-12-01 101010].als") && isTemplateFile ("Backup/Old.lynx"));
    CHECK (isTemplateFile ("a/b/c/d/x.lynx") && ! isTemplateFile ("a/b/c/d/e/x.lynx"));

    // the name: the file's without its extension, or the folder's for a template in a folder named like it (FL's layout)
    CHECK (templateItemName ("Trap kit.lynx") == "Trap kit" && templateItemName ("Trap kit.lynx") == templateDisplayName ("Trap kit.lynx"));
    CHECK (templateItemName ("Minimal/Basic/Basic.flp") == "Basic");
    CHECK (templateItemName ("Utility/Launch loop starter/Launch Loop Starter.flp") == "Launch loop starter");
    CHECK (templateItemName ("Advanced/Electronic/Drum & Bass.flp") == "Drum & Bass");

    CHECK (templateNfoPath ("Minimal/Basic/Basic.flp") == "Minimal/Basic/Basic.nfo");
    CHECK (templateNfoPath ("Trap kit.lynx") == "Trap kit.nfo");
    CHECK (templateNfoPath ("v1.0/Beat") == "v1.0/Beat.nfo");
}

TEST (templates190yw_nfo_reads_fl_files)
{
    using namespace lynx;
    // FL 2026's Data/Templates/Minimal/Basic with limiter/Basic with limiter.nfo, byte for byte
    const auto basic = parseTemplateNfo ("Description=A kick, clap, hi hat and snare, in a minimal 808 style template. Includes a limiter on the master output.\r\n"
                                         "MenuIconIndex=-111\r\n");
    CHECK (basic.title.empty());
    CHECK (basic.description == "A kick, clap, hi hat and snare, in a minimal 808 style template. Includes a limiter on the master output.");
    CHECK (basic.menuIconIndex == -111);

    // Title, keys in any case, LF only, spaces, a UTF-8 BOM, and a value holding '='
    const auto own = parseTemplateNfo ("\xEF\xBB\xBF" "title = My kit \nDESCRIPTION=Kick = 808\nMenuIconIndex=x\n\nnot a line");
    CHECK (own.title == "My kit" && own.description == "Kick = 808" && own.menuIconIndex == 0);

    // ANSI (Latin-1) text becomes UTF-8; UTF-8 stays as it is
    CHECK (parseTemplateNfo ("Title=Caf\xE9").title == "Caf\xC3\xA9");
    CHECK (parseTemplateNfo ("Title=Caf\xC3\xA9").title == "Caf\xC3\xA9");

    // UTF-16LE with its byte order mark
    const std::string utf16 ("\xFF\xFE" "T\0i\0t\0l\0e\0=\0" "\xE9\0" "\r\0\n\0", 20);
    CHECK (parseTemplateNfo (utf16).title == "\xC3\xA9");

    CHECK (parseTemplateNfo ("").title.empty() && parseTemplateNfo ("").description.empty());
}

TEST (templates190yw_tree_is_fls_menu)
{
    using namespace lynx;
    // FL 2026's Data/Templates, in the order the UI sorts them (natural, by path)
    const std::vector<std::string> fl {
        "Advanced/Electronic/Breakbeat.flp",
        "Advanced/Electronic/Trap.flp",
        "Advanced/Instrumental/Funk.flp",
        "Empty/Empty.flp",
        "Minimal/Basic with limiter/Basic with limiter.flp",
        "Minimal/Basic/Basic.flp",
        "Minimal/Delay and reverb/Delay and reverb.flp",
        "Minimal/Empty with 4 sends/Empty with 4 sends.flp",
        "Minimal/Empty/Empty.flp",
        "Other/Blocks/Blocks.flp",
        "Utility/Launch loop starter/Launch Loop Starter.flp",
        "Utility/Launch loop starter/Launch Loop Starter.nfo", // (not a template: left out)
    };
    const auto tree = templateTree (fl);
    CHECK (tree.name.empty());
    // the categories as submenus (Advanced, Minimal, Other, Utility), then Empty, a template in a folder of its own
    CHECK (tree.folders.size() == 4);
    if (tree.folders.size() == 4)
    {
        CHECK (tree.folders[0].name == "Advanced" && tree.folders[1].name == "Minimal" && tree.folders[2].name == "Other" && tree.folders[3].name == "Utility");
        // Advanced holds two folders of several templates: submenus of their own
        const auto& advanced = tree.folders[0];
        CHECK (advanced.templates.empty() && advanced.folders.size() == 2);
        if (advanced.folders.size() == 2)
        {
            CHECK (advanced.folders[0].name == "Electronic" && advanced.folders[1].name == "Instrumental");
            CHECK ((advanced.folders[0].templates == std::vector<std::size_t> { 0, 1 }));
            CHECK ((advanced.folders[1].templates == std::vector<std::size_t> { 2 }));
        }
        // Minimal: five templates, no submenu of one, in FL's order (fl-03c: Basic with limiter, Basic, Delay and reverb,
        // Empty with 4 sends, Empty)
        const auto& minimal = tree.folders[1];
        CHECK (minimal.folders.empty());
        CHECK ((minimal.templates == std::vector<std::size_t> { 4, 5, 6, 7, 8 }));
        // a folder named like its file in another letter case is still the template itself
        CHECK ((tree.folders[3].templates == std::vector<std::size_t> { 10 }) && tree.folders[3].folders.empty());
    }
    CHECK ((tree.templates == std::vector<std::size_t> { 3 }));

    // the user's folder: flat .lynx files stay at the top, a folder of several is a submenu, unsafe paths are left out
    const std::vector<std::string> user { "Beats/Boom bap.lynx", "Beats/Trap.flp", "Mine.lynx", "Solo/Solo.lynx", "Solo2/Other.lynx", "../x.lynx" };
    const auto mine = templateTree (user);
    CHECK (mine.folders.size() == 2);
    if (mine.folders.size() == 2)
    {
        CHECK (mine.folders[0].name == "Beats" && (mine.folders[0].templates == std::vector<std::size_t> { 0, 1 }));
        // (a folder of one template not named like it stays a submenu)
        CHECK (mine.folders[1].name == "Solo2" && (mine.folders[1].templates == std::vector<std::size_t> { 4 }));
    }
    CHECK ((mine.templates == std::vector<std::size_t> { 2, 3 }));

    // only flat files: one level, in the order given (the old flat list)
    const auto flat = templateTree ({ "A.lynx", "B.lynx" });
    CHECK (flat.folders.empty() && (flat.templates == std::vector<std::size_t> { 0, 1 }));
}
