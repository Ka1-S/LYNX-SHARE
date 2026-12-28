// Round 192a: when a plugin's window counts as still opening for the next start (core/UncleanSession.h); the window itself is
// checked with made-up sessions by LYNX --crashwindow192atest.
#include "core/UncleanSession.h"

TEST (uncleansession192a_an_opening_counts_only_until_it_is_finished)
{
    using lynx::uncleansession::openingUnfinished;
    const std::string opening = "opening the editor of A", made = "editor open: A", shown = "editor shown: A", closing = "closing the editor of A";
    CHECK (openingUnfinished ({ opening }, "A") && openingUnfinished ({ opening, made }, "A") && openingUnfinished ({ opening, shown, "making the editor of A" }, "A"));
    CHECK (! openingUnfinished ({ opening, made, shown }, "A") && ! openingUnfinished ({ opening, shown, made }, "A"));
    CHECK (! openingUnfinished ({ opening, made, shown, closing }, "A") && ! openingUnfinished ({ opening, closing }, "A"));
    CHECK (openingUnfinished ({ opening, made, shown, closing, opening }, "A")); // (opened again)
    CHECK (! openingUnfinished ({ made, shown, "later" }, "A") && ! openingUnfinished ({}, "A"));
    // another plugin's steps, and a name that begins as this one's
    CHECK (openingUnfinished ({ opening, "editor open: AB", "editor shown: AB" }, "A") && ! openingUnfinished ({ "opening the editor of AB" }, "A"));
}

TEST (uncleansession192a_only_an_exit_explains_itself)
{
    using lynx::uncleansession::toldByLastStep;
    CHECK (toldByLastStep ({ "exit called (code 1) by libX11.so.6+0x10" }));
    CHECK (! toldByLastStep ({}) && ! toldByLastStep ({ "exit called (code 1) by a", "later" }) && ! toldByLastStep ({ "closing" }));
}

TEST (uncleansession192a_a_driver_is_named_for_the_address_or_the_last_call_only)
{
    using namespace lynx::uncleansession;
    const std::string head = "made up\n--- frames (module+offset)\r\nexception 0xc0000005 (access violation) at ";
    CHECK (driverPart (head + "NVOGLV64.dll+0x10\n0: nvoglv64.dll+0x10\n", "nvoglv64.dll") == DriverPart::address);
    CHECK (driverPart (head + "ntdll.dll+0x1\n0: ntdll.dll+0x1\n1: VCRUNTIME140.dll+0x2\n2: nvoglv64.dll+0x10\n", "nvoglv64.dll") == DriverPart::lastCall);
    CHECK (driverPart (head + "LYNX.exe+0x1\n0: LYNX.exe+0x1\n1: nvoglv64.dll+0x10\n", "nvoglv64.dll") == DriverPart::none); // (it called what crashed)
    CHECK (driverPart (head + "Synth.vst3+0x1\n0: Synth.vst3+0x1\n1: nvoglv64.dll+0x10\n", "nvoglv64.dll") == DriverPart::none);
    CHECK (driverPart ("nothing of frames, nvoglv64.dll", "nvoglv64.dll") == DriverPart::none && driverPart ("", "a.dll") == DriverPart::none);
}
