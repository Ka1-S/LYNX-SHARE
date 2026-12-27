// Round 192f (JUCE fix 670, cmake/LynxPatchJuce.cmake): text drawn on several threads while the typeface cache is emptied and
// fonts from memory come and go. Every face belongs to one FreeType library, which wants a lock around opening, sharing and
// closing them, and JUCE's list of known faces wants one too: without the fix this crashes within seconds. Linux / BSD only.
// Usage: lynx_font_thread_tests <OpenSans-Regular.ttf, OpenSans-Bold.ttf beside it> [seconds = 3] [names]
// (names: text by font name only, as the visualizer's thread does it: FreeType's faces without changes to the list)
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI juceUp;
    juce::MemoryBlock data;
    if (argc < 2 || ! juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).loadFileAsData (data) || data.isEmpty())
    {
        std::printf ("usage: lynx_font_thread_tests <a .ttf file> [seconds]\n");
        return 2;
    }
    const auto seconds = argc > 2 ? juce::String (argv[2]).getDoubleValue() : 3.0;
    const auto namesOnly = argc > 3 && juce::String (argv[3]) == "names";
    juce::Typeface::scanFolderForFonts (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getParentDirectory());
    const juce::Span<const std::byte> bytes { static_cast<const std::byte*> (data.getData()), data.getSize() };

    // held for the whole test, so that its name is always in JUCE's list of known faces
    const auto held = juce::Typeface::createSystemTypefaceFor (bytes);
    if (held == nullptr)
    {
        std::printf ("the font could not be read\n");
        return 2;
    }
    const auto family = held->getName();

    std::atomic<bool> stop { false };
    std::atomic<int> drawn { 0 }, blank { 0 }, loaded { 0 }, notLoaded { 0 }, named { 0 }, looked { 0 };
    std::vector<std::thread> threads;
    for (int t = 0; t < 3; ++t) // (plain: the face held above, shared; bold: opened from its file each time)
        threads.emplace_back ([&, t] {
            juce::Image image (juce::Image::ARGB, 160, 48, true, juce::SoftwareImageType());
            for (int k = 0; ! stop.load(); ++k)
            {
                image.clear (image.getBounds());
                {
                    juce::Graphics g (image);
                    g.setColour (juce::Colours::white);
                    g.setFont (juce::Font (juce::FontOptions (family, 14.0f + (float) ((k + t) % 24), ((k + t) & 1) != 0 ? juce::Font::bold : juce::Font::plain)));
                    g.drawSingleLineText ("Lead", 2, 40);
                }
                auto ink = false;
                for (int x = 0; x < image.getWidth() && ! ink; ++x)
                    for (int y = 0; y < image.getHeight() && ! ink; ++y)
                        ink = image.getPixelAt (x, y).getAlpha() > 0;
                ++drawn;
                if (! ink)
                    ++blank;
            }
        });
    // fonts looked up by name and dropped again, as every short-lived juce::Font does. The look-up is under the typeface cache's
    // lock; the last one to let go closes the face, on its own thread and under no lock of JUCE's
    for (int t = 0; t < 3; ++t)
        threads.emplace_back ([&, t] {
            for (int k = t; ! stop.load(); ++k)
            {
                const juce::Font font (juce::FontOptions (family, 20.0f, (k & 1) != 0 ? juce::Font::bold : juce::Font::plain));
                looked += font.getTypefacePtr() != nullptr ? 1 : 0;
            }
        });
    if (! namesOnly)
    {
        threads.emplace_back ([&] { // (a font from memory: opened, put into the list, taken out, closed)
            while (! stop.load())
                ++(juce::Typeface::createSystemTypefaceFor (bytes) != nullptr ? loaded : notLoaded);
        });
        threads.emplace_back ([&] {
            while (! stop.load())
                named += juce::Font::findAllTypefaceStyles (family).contains ("Bold") ? 1 : 0;
        });
    }

    const auto until = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    int cleared = 0;
    while (juce::Time::getMillisecondCounterHiRes() < until)
    {
        juce::Typeface::clearTypefaceCache();
        ++cleared;
        std::this_thread::yield();
    }
    stop = true;
    for (auto& t : threads)
        t.join();

    std::printf ("%d drawings (%d without a glyph), %d fonts from memory (%d not opened), %d lists of styles, %d look-ups, %d times emptied\n", drawn.load(), blank.load(),
                 loaded.load(), notLoaded.load(), named.load(), looked.load(), cleared);
    const auto ok = drawn > 20 && looked > 20 && blank == 0 && notLoaded == 0 && (namesOnly || (loaded > 20 && named > 20));
    std::printf ("font threads: %s\n", ok ? "OK" : "FAILED");
    return ok ? 0 : 1;
}
