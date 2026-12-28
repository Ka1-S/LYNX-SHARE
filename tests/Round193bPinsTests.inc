// Round 193b, part "pins" (issue #553's second wish): a pin's own note is saved with it, and older files still load. The bar
// and its tooltip run in --selftest "round193bPins" (src/Round193bPins.inc).
TEST (round193b_553_a_pins_note_is_saved_with_it)
{
    using namespace lynx::toolbarlayout;
    Pin plain { "file.save", "Save", false }, coloured { "panel.mixer", "Mixer", true }, noted { "edit.redo", "Redo: again", true }, both { "view.notes", "Notes", false };
    coloured.colour = 0xff4aa3a8;
    coloured.page = 1;
    noted.info = "Two lines, 100 %: \xc3\xa9 = |x|\nfirst this, then that";
    both.colour = 0xff102030;
    both.page = 2;
    both.info = "x";
    const std::vector<Pin> pins { plain, coloured, noted, both };
    CHECK (pinsFromString (pinsToString (pins)) == pins);
    // a pin without a note is written as before 0.1.36
    CHECK (pinsToString ({ plain }) == "file.save:Save:0");
    CHECK (pinsToString ({ coloured }) == "panel.mixer:Mixer:1:FF4AA3A8:1");
    // files of 0.1.33 (three parts) and 0.1.35 (five)
    CHECK (pinsFromString ("file.save:Save:0") == std::vector<Pin> { plain });
    CHECK (pinsFromString ("panel.mixer:Mixer:1:FF4AA3A8:1") == std::vector<Pin> { coloured });
    // a note alone keeps the colour's and the page's places
    CHECK (pinsToString ({ noted }).find ("edit.redo:Redo%3A again:1::0:Two lines%2C 100 %25%3A") == 0);
}
