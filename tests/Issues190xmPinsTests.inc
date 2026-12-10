// Round 190xm, part "pins" (0.1.35's GitHub issues): the pinned actions' colours (#430), pages (#458) and shortcuts switch
// (#425) in core/ToolbarLayout.h, and the new key-map actions (#424 clip gain, #449 Start page, #453 Manage shortcuts).

TEST (issues190xm_pins_430_458_pin_text_keeps_colour_and_page)
{
    using namespace lynx::toolbarlayout;
    std::vector<Pin> pins { { "view.mixer", "Mixer", false }, { "playlist.splitAtPlayhead", "Cut", true }, { "extra:x", "X", false } };
    // a pin without colour or page is written as before (an older LYNX reads the same line)
    CHECK (pinsToString (pins) == "view.mixer:Mixer:0,playlist.splitAtPlayhead:Cut:1,extra%3Ax:X:0");
    pins[0].colour = 0xff3a7bd5u;
    pins[1].page = 2;
    pins[2].colour = 0xffe5383bu;
    pins[2].page = 1;
    const auto text = pinsToString (pins);
    CHECK (text == "view.mixer:Mixer:0:FF3A7BD5,playlist.splitAtPlayhead:Cut:1::2,extra%3Ax:X:0:FFE5383B:1");
    CHECK (pinsFromString (text) == pins);
    // damaged colours / pages read as none / the first page; pages past the last possible one are clamped
    const auto bad = pinsFromString ("a:A:0:XYZ:q,b:B:0:123456789:99");
    CHECK (bad.size() == 2 && bad[0].colour == 0 && bad[0].page == 0 && bad[1].colour == 0 && bad[1].page == maxPinPages - 1);
}

TEST (issues190xm_pins_458_pages_and_options_round_trip)
{
    using namespace lynx::toolbarlayout;
    auto l = Layout::makeDefault();
    CHECK (l.pinPageCount() == 1 && l.shownPinPage() == 0 && l.pinKeys);
    CHECK (pinOptionsToString (l).empty());
    // a layout without pages or options is written exactly as before (no 10th part)
    l.pins = { { "a", "A", false }, { "b", "B", false } };
    const auto plain = toString (l);
    CHECK (std::count (plain.begin(), plain.end(), '|') == 8);
    CHECK (fromString (plain).pinPageCount() == 1);

    CHECK (l.addPinPage() && l.pinPageCount() == 2 && l.shownPinPage() == 1);
    l.pins.push_back ({ "c", "C", false });
    l.pins.back().page = 1;
    l.setPinPageName (1, "Mixing, | stems: 2");
    l.pinKeys = false;
    CHECK (l.pinsOnPage (0) == std::vector<int> ({ 0, 1 }) && l.pinsOnPage (1) == std::vector<int> ({ 2 }));
    const auto text = toString (l);
    const auto back = fromString (text);
    CHECK (back.pinPageCount() == 2 && back.shownPinPage() == 1 && ! back.pinKeys && back.pinPageName (1) == "Mixing, | stems: 2" && back.pinPageName (0).empty());
    CHECK (back.pins == l.pins);
    CHECK (sameLook (back, l));
    // the shown page is not part of the look (a user preset stays ticked while the pages turn)
    auto turned = back;
    turned.stepPinPage (1);
    CHECK (turned.shownPinPage() == 0 && sameLook (turned, l));
    turned.stepPinPage (-1);
    CHECK (turned.shownPinPage() == 1);
    // an empty page counts
    auto empty = Layout::makeDefault();
    empty.addPinPage();
    empty.addPinPage();
    CHECK (fromString (toString (empty)).pinPageCount() == 3);
    // damaged options keep the defaults
    pinOptionsFromString (empty, "pages:x,page:,keys,name99:zz,zzz:1");
    CHECK (empty.pinPages == 1 && empty.pinPage == 0 && empty.pinKeys && empty.pinPageNames.empty());
    // the pages and options go with the pins where a preset or Reset keeps them
    auto reset = Layout::makeDefault();
    reset.keepPinsOf (l);
    CHECK (reset.pins == l.pins && reset.pinPageCount() == 2 && reset.pinPageName (1) == l.pinPageName (1) && ! reset.pinKeys);
    CHECK (applyPreset (l, Preset::compact).pinPageCount() == 2);
}

TEST (issues190xm_pins_458_page_edits)
{
    using namespace lynx::toolbarlayout;
    auto l = Layout::makeDefault();
    for (int i = 0; i < 6; ++i)
    {
        l.pins.push_back ({ std::string (1, (char) ('a' + i)), std::string (1, (char) ('A' + i)), false });
        l.pins.back().page = i % 3; // a d on 0, b e on 1, c f on 2
    }
    CHECK (l.pinPageCount() == 3);
    CHECK (l.pinsOnPage (1) == std::vector<int> ({ 1, 4 }));
    // Move left / right: beside it on its own page
    CHECK (l.pinNeighbour (1, 1) == 4 && l.pinNeighbour (1, -1) == -1 && l.pinNeighbour (4, 1) == -1 && l.pinNeighbour (99, 1) == -1);
    // a chip dragged on page 0: the page's pins change places, the others keep theirs
    l.movePinOnPage (0, 1, 0);
    CHECK (l.pins[0].id == "d" && l.pins[3].id == "a" && l.pins[1].id == "b" && l.pins[2].id == "c");
    l.movePinOnPage (0, 5, 0); // (out of range: nothing)
    CHECK (l.pins[0].id == "d");
    // removing the middle page: its pins go to the page before it, the last page moves down
    l.setPinPageName (1, "B page");
    l.setPinPageName (2, "C page");
    l.pinPage = 2;
    CHECK (l.removePinPage (1));
    CHECK (l.pinPageCount() == 2 && l.pinsOnPage (0).size() == 4 && l.pinsOnPage (1).size() == 2 && l.pinPageName (1) == "C page");
    CHECK (l.shownPinPage() == 1);
    // removing the first page: its pins go to the next one, which becomes the first
    CHECK (l.removePinPage (0));
    CHECK (l.pinPageCount() == 1 && l.pinsOnPage (0).size() == 6);
    CHECK (! l.removePinPage (0)); // (the last page stays)
    // at most maxPinPages
    for (int i = 0; i < maxPinPages + 3; ++i)
        l.addPinPage();
    CHECK (l.pinPageCount() == maxPinPages && ! l.addPinPage());
    // a page name of "" is no name; trailing empty names are dropped ("C page" went to the first page's name above)
    CHECK (l.pinPageNames.size() == 1 && l.pinPageName (0) == "C page");
    l.setPinPageName (3, "x");
    CHECK (l.pinPageNames.size() == 4);
    l.setPinPageName (3, "");
    CHECK (l.pinPageNames.size() == 1);
}

TEST (issues190xm_pins_424_449_453_key_map_actions)
{
    using namespace lynx::keys;
    for (const auto* id : { "playlist.clipGainSet", "playlist.clipGainReset", "view.startPage", "view.shortcutManager", "view.pinPageNext", "view.pinPagePrevious" })
    {
        const auto* a = findAction (id);
        CHECK (a != nullptr);
        if (a == nullptr)
            continue;
        const KeyMap fl;
        CHECK (fl.chordsFor (id).empty()); // (no default keys: FL's list stays as it is; the user binds them)
    }
    CHECK (findAction ("playlist.clipGainSet")->context == Context::playlist);
    CHECK (findAction ("view.startPage")->context == Context::global && findAction ("view.shortcutManager")->context == Context::global);
    // bindable: a key given to one of them is kept and found
    KeyMap map;
    const Chord free { 'G', (std::uint8_t) (ctrl | alt | shift) }; // (Ctrl+Alt+G is Merge automation clips)
    CHECK (map.find (free, Context::playlist, false).empty());
    map.setChords ("playlist.clipGainSet", { free });
    CHECK (map.chordsFor ("playlist.clipGainSet").size() == 1);
    CHECK (map.find (free, Context::playlist, false) == "playlist.clipGainSet");
}
