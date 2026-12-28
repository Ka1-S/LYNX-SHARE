// Round 192b: the ending LYNX adds to a name typed in a save dialog, and when it asks before the file is replaced (core/SaveEnding.h, ui/SaveChooser.h).
#include "core/SaveEnding.h"

TEST (saveending192b_what_a_typed_name_becomes)
{
    using lynx::saveending::withEnding;
    const std::vector<std::string> wav { "wav" }, midi { "mid", "midi" };
    CHECK (withEnding ("Song", wav) == "Song.wav");
    CHECK (withEnding ("Song.wav", wav) == "Song.wav");
    CHECK (withEnding ("Song.WAV", wav) == "Song.WAV");
    CHECK (withEnding ("Song.midi", midi) == "Song.midi"); // (the dialog writes both)
    CHECK (withEnding ("Song", midi) == "Song.mid");
    CHECK (withEnding ("Song.mp3", wav) == "Song.wav"); // (another file type: replaced, as before)
    CHECK (withEnding ("Take v1.2", wav) == "Take v1.2.wav"); // (it was "Take v1.wav")
    CHECK (withEnding ("Mr. Smith", wav) == "Mr. Smith.wav");
    CHECK (withEnding ("Song.", wav) == "Song.wav");
    CHECK (withEnding (".wav", wav) == ".wav.wav"); // (a name that is only an ending)
    CHECK (withEnding ("Canção", wav) == "Canção.wav");
    CHECK (withEnding ("Song", {}) == "Song"); // (a dialog for any file)
}

TEST (saveending192b_asks_only_about_another_file_that_is_there)
{
    using lynx::saveending::asksFirst;
    CHECK (asksFirst ("/a/Song", "/a/Song.wav", true));
    CHECK (! asksFirst ("/a/Song", "/a/Song.wav", false));
    CHECK (! asksFirst ("/a/Song.wav", "/a/Song.wav", true)); // (the dialog asked about it)
}
