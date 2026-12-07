// Round 190vj (0.1.34 block C, QUEUE-0.1.34 items 20 and 21): the "Analyse sample" panel's logic (core/SampleAnalysis.h)
// and the folder watcher's top-level mode (core/FolderWatcher.h, Recent downloads).

#include "core/ExtrasDefaults.h"
#include "core/FolderWatcher.h"
#include "core/SampleAnalysis.h"
#include "core/SampleFiles.h"

namespace analyse190vj
{
inline bool audioExt (const std::string& ext) { return lynx::isSampleExtension (ext); }
} // namespace analyse190vj

TEST (analyse190vj_camelot_and_relative_keys)
{
    using lynx::keyfollow::LoopKey;
    namespace sa = lynx::sampleanalysis;
    CHECK (sa::camelot (LoopKey { 9, true }) == "8A");   // A minor
    CHECK (sa::camelot (LoopKey { 0, false }) == "8B");  // C major
    CHECK (sa::camelot (LoopKey { 8, true }) == "1A");   // G# / Ab minor
    CHECK (sa::camelot (LoopKey { 11, false }) == "1B"); // B major
    CHECK (sa::camelot (LoopKey { 6, true }) == "11A");  // F# minor
    CHECK (sa::camelot (LoopKey { 4, false }) == "12B"); // E major
    CHECK (sa::camelot (LoopKey { 0, true }) == "5A");   // C minor
    CHECK (sa::camelot (LoopKey { 7, false }) == "9B");  // G major
    std::set<std::string> codes;
    for (int root = 0; root < 12; ++root)
        for (const bool minor : { false, true })
        {
            const LoopKey k { root, minor };
            codes.insert (sa::camelot (k));
            // the relative key shares the number, and going there and back is the same key
            const auto rel = sa::relativeKey (k);
            CHECK (rel.minor != k.minor);
            CHECK (sa::camelot (rel).substr (0, sa::camelot (rel).size() - 1) == sa::camelot (k).substr (0, sa::camelot (k).size() - 1));
            CHECK (sa::relativeKey (rel) == k);
        }
    CHECK (codes.size() == 24);
    CHECK (sa::relativeKey (LoopKey { 9, true }) == (LoopKey { 0, false }));
    CHECK (sa::rootName (LoopKey { 10, false }) == "A#");
    const auto hint = sa::tuneHint (LoopKey { 9, true });
    CHECK (hint.key == "A" && hint.scale == "Minor");
}

TEST (analyse190vj_tempo_helpers)
{
    namespace sa = lynx::sampleanalysis;
    CHECK (std::abs (sa::halfTempo (140.0) - 70.0) < 1e-9);
    CHECK (std::abs (sa::doubleTempo (85.0) - 170.0) < 1e-9);
    CHECK (sa::halfTempo (0.0) == 0.0 && sa::doubleTempo (0.0) == 0.0);
    CHECK (sa::doubleTempo (400.0) <= 522.0 && sa::halfTempo (15.0) >= 10.0);
    CHECK (std::abs (sa::barsAt (16.0, 120.0, 4) - 8.0) < 1e-9);
    CHECK (sa::barsAt (16.0, 0.0, 4) == 0.0);
    CHECK (sa::barsText (8.0) == "8 bars" && sa::barsText (1.0) == "1 bar" && sa::barsText (4.5) == "4.5 bars" && sa::barsText (0.0).empty());
    const auto s = sa::excerptOf (180.0);
    CHECK (s.seconds > lynx::loopanalysis::maxSeconds && std::abs (s.start - 45.0) < 1e-9);
    CHECK (sa::excerptOf (30.0).start == 0.0 && sa::excerptOf (30.0).seconds == 30.0);
}

TEST (analyse190vj_loudness_of_a_sine)
{
    // EBU Tech 3341's reference: a 997 Hz sine at −20 dBFS on both channels reads −20 LUFS (K-weighting is ~0 dB there)
    lynx::SampleData sine;
    sine.sampleRate = 48000.0;
    sine.left.resize (48000 * 10);
    for (std::size_t i = 0; i < sine.left.size(); ++i)
        sine.left[i] = (float) (0.1 * std::sin (2.0 * 3.14159265358979323846 * 997.0 * (double) i / 48000.0));
    sine.right = sine.left;
    const auto l = lynx::sampleanalysis::measureLoudness (sine);
    CHECK (std::abs (l.integratedLufs - (-20.0)) < 0.3);
    CHECK (std::abs (l.samplePeakDb - (-20.0)) < 0.05);
    CHECK (l.truePeakDb >= l.samplePeakDb - 1e-9 && l.truePeakDb < -19.8);
    lynx::SampleData empty;
    CHECK (lynx::sampleanalysis::measureLoudness (empty).integratedLufs <= -119.0);
}

TEST (analyse190vj_a_120_bpm_a_minor_loop)
{
    namespace sa = lynx::sampleanalysis;
    for (const int bars : { 8, 64 }) // a loop (16 s) and a whole "beat" (128 s: the excerpt path)
    {
        lynx::SampleData loop;
        sa::makeTestLoop (loop, 120.0, bars, 44100.0);
        const auto r = sa::analyse (loop, "beat_test.wav"); // (no tempo or key in the name: the audio decides)
        CHECK (r.valid);
        CHECK (r.excerpt == (bars == 64));
        CHECK (std::abs (r.loop.bpm - 120.0) <= 0.5);
        CHECK (r.loop.tempoSource == lynx::loopanalysis::TempoSource::detected);
        CHECK (r.loop.key.has_value() && *r.loop.key == (lynx::keyfollow::LoopKey { 9, true }));
        if (r.loop.key)
            CHECK (sa::camelot (*r.loop.key) == "8A");
        CHECK (std::abs (sa::barsAt (r.seconds, 120.0, 4) - (double) bars) < 0.01);
        CHECK (r.loudness.integratedLufs < -3.0 && r.loudness.integratedLufs > -40.0);
    }
    // a tempo and key in the name win, as in the Browser
    lynx::SampleData loop;
    sa::makeTestLoop (loop, 120.0, 4, 44100.0);
    const auto named = sa::analyse (loop, "Keys_120_Dm.wav"); // (a tempo in the name counts when the loop is whole beats at it)
    CHECK (named.loop.tempoSource == lynx::loopanalysis::TempoSource::name && std::abs (named.loop.bpm - 120.0) < 1e-6);
    CHECK (named.loop.key && *named.loop.key == (lynx::keyfollow::LoopKey { 2, true }));
}

TEST (analyse190vj_report_cache)
{
    namespace sa = lynx::sampleanalysis;
    sa::Report r;
    r.valid = true;
    r.seconds = 3.0;
    const lynx::loopanalysis::Stamp a { "/x/a.wav", 10, 20 }, b { "/x/a.wav", 11, 20 };
    sa::ReportCache::shared().put (a, r);
    CHECK (sa::ReportCache::shared().find (a).has_value());
    CHECK (! sa::ReportCache::shared().find (b).has_value()); // (the file changed)
    sa::ReportCache::shared().put (b, r);
    CHECK (! sa::ReportCache::shared().find (a).has_value()); // (one entry per path)
}

TEST (analyse190vj_recent_downloads)
{
    namespace sa = lynx::sampleanalysis;
    const std::int64_t now = 1'800'000'000'000;
    std::vector<sa::FileInfo> listing {
        { "/d/beat.mp3", "beat.mp3", 5000, now - 60'000 },
        { "/d/new.wav", "new.wav", 5000, now - 1'000 },
        { "/d/half.mp3.part", "half.mp3.part", 5000, now },
        { "/d/chrome.wav.crdownload", "chrome.wav.crdownload", 5000, now },
        { "/d/doc.pdf", "doc.pdf", 5000, now },
        { "/d/old.flac", "old.flac", 5000, now - 40LL * 86'400'000 },
        { "/d/empty.wav", "empty.wav", 0, now },
        { "/d/.hidden.wav", ".hidden.wav", 5000, now },
        { "/d/Loop.OGG", "Loop.OGG", 5000, now - 30'000 },
    };
    const auto recent = sa::recentAudio (listing, now, 30, 10, analyse190vj::audioExt);
    CHECK (recent.size() == 3);
    if (recent.size() == 3)
        CHECK (recent[0].name == "new.wav" && recent[1].name == "Loop.OGG" && recent[2].name == "beat.mp3");
    CHECK (sa::recentAudio (listing, now, 0, 10, analyse190vj::audioExt).size() == 4); // (any age)
    CHECK (sa::recentAudio (listing, now, 30, 1, analyse190vj::audioExt).size() == 1);
    // the LYNX extra: on by default (0.1.34), off in FL-exact
    CHECK (lynx::extras::defaultOn ("browser.recentDownloads") && ! lynx::extras::flExactOn ("browser.recentDownloads"));
    CHECK (sa::isUnfinished ("x.part") && sa::isUnfinished ("y.tmp") && sa::isUnfinished ("z.wav.download") && ! sa::isUnfinished ("song.wav"));

    const std::string dirs = "# written by xdg-user-dirs-update\nXDG_DESKTOP_DIR=\"$HOME/Desktop\"\nXDG_DOWNLOAD_DIR=\"$HOME/Baixados\"\n";
    CHECK (sa::xdgDownloadDir (dirs, "/home/u") == "/home/u/Baixados");
    CHECK (sa::xdgDownloadDir ("XDG_DOWNLOAD_DIR=\"/data/dl/\"\n", "/home/u") == "/data/dl");
    CHECK (sa::xdgDownloadDir ("XDG_DOWNLOAD_DIR=\"$HOME/\"\n", "/home/u").empty()); // (the home folder itself: none)
    CHECK (sa::xdgDownloadDir ("XDG_MUSIC_DIR=\"$HOME/Music\"\n", "/home/u").empty());
}

TEST (analyse190vj_links)
{
    namespace sa = lynx::sampleanalysis;
    using K = sa::LinkKind;
    CHECK (sa::classifyLink ("https://example.com/beats/My%20Beat.wav") == K::directAudio);
    CHECK (sa::classifyLink ("http://127.0.0.1:8765/a.mp3?x=1#y") == K::directAudio);
    CHECK (sa::classifyLink ("https://cdn.example.org/x/track.FLAC") == K::directAudio);
    CHECK (sa::classifyLink ("https://example.com/beat.m4a") == K::directAudio);
    CHECK (sa::classifyLink ("https://example.com/page.html") == K::unsupported);
    CHECK (sa::classifyLink ("https://example.com/watch?v=abc") == K::unsupported);
    CHECK (sa::classifyLink ("ftp://example.com/a.wav") == K::none);
    CHECK (sa::classifyLink ("just text") == K::none);
    CHECK (sa::classifyLink ("https://archive.org/details/some-item_01") == K::archiveItem);
    CHECK (sa::classifyLink ("https://archive.org/details/some-item_01/track.mp3") == K::archiveItem); // (a page in the item)
    CHECK (sa::classifyLink ("https://archive.org/download/some-item_01/disc%201/track%2001.flac") == K::directAudio);
    CHECK (sa::archiveIdentifier ("https://www.archive.org/details/abc.def-1?tab=about") == "abc.def-1");
    CHECK (sa::archiveIdentifier ("https://archive.org/search?q=x").empty());
    CHECK (sa::archiveIdentifier ("https://example.com/details/abc").empty());
    CHECK (sa::archiveFileInLink ("https://archive.org/download/item/disc%201/track%2001.flac") == "disc 1/track 01.flac");
    CHECK (sa::archiveDownloadUrl ("item", "disc 1/track 01.flac") == "https://archive.org/download/item/disc%201/track%2001.flac");

    std::vector<sa::ArchiveFile> files { { "a.mp3", "VBR MP3", "derivative", 10 },  { "a.flac", "Flac", "original", 30 },
                                         { "b.ogg", "Ogg Vorbis", "derivative", 5 }, { "cover.jpg", "JPEG", "original", 1 },
                                         { "c.wav", "WAVE", "original", 50 },        { "../evil.wav", "WAVE", "original", 1 } };
    const auto audio = sa::archiveAudioFiles (files);
    CHECK (audio.size() == 3);
    if (audio.size() == 3)
        CHECK (audio[0].name == "a.flac" && audio[1].name == "c.wav" && audio[2].name == "b.ogg");

    CHECK (sa::fileNameForLink ("https://x.org/My%20Beat%3F.wav?dl=1") == "My Beat_.wav");
    CHECK (sa::fileNameForLink ("https://x.org/") == "download.wav");
    CHECK (sa::fileNameForLink ("https://x.org/get", "mp3") == "get.mp3");
    CHECK (sa::fileNameForLink ("https://x.org/" + std::string (300, 'a') + ".flac").size() <= 120);

    const unsigned char wav[] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E' };
    const unsigned char mp3[] = { 'I', 'D', '3', 4 };
    const unsigned char frame[] = { 0xFF, 0xFB, 0x90 };
    const unsigned char flac[] = { 'f', 'L', 'a', 'C' };
    const unsigned char m4a[] = { 0, 0, 0, 0x20, 'f', 't', 'y', 'p', 'M', '4', 'A' };
    const unsigned char html[] = { '<', '!', 'D', 'O', 'C', 'T', 'Y', 'P', 'E' };
    CHECK (sa::audioSignature (wav, sizeof (wav)) == "wav");
    CHECK (sa::audioSignature (mp3, sizeof (mp3)) == "mp3");
    CHECK (sa::audioSignature (frame, sizeof (frame)) == "mp3");
    CHECK (sa::audioSignature (flac, sizeof (flac)) == "flac");
    CHECK (sa::audioSignature (m4a, sizeof (m4a)) == "m4a");
    CHECK (sa::audioSignature (html, sizeof (html)).empty());
    CHECK (sa::audioSignature (wav, 3).empty());
}

TEST (analyse190vj_folder_watcher_top_level)
{
    // Recent downloads watches a folder's top level only (a Downloads folder can hold big trees)
    namespace fs = std::filesystem;
    const auto base = fs::temp_directory_path() / ("lynx-watch190vj-" + std::to_string ((long long) std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories (base / "deep" / "deeper");
    for (const bool forcePoll : { false, true })
    {
        std::atomic<int> calls { 0 };
        lynx::folderwatch::Options o;
        o.recursive = false;
        o.quietMs = 100;
        o.maxDelayMs = 400;
        o.pollMs = 100;
        o.forcePoll = forcePoll;
        lynx::folderwatch::Watcher w ({ base.string() }, [&calls] { ++calls; }, o);
#if defined(__linux__) || defined(_WIN32) || defined(__APPLE__)
        if (! forcePoll)
            CHECK (w.method() != "poll");
#endif
        std::this_thread::sleep_for (std::chrono::milliseconds (150));
        { std::ofstream (base / "deep" / "deeper" / (forcePoll ? "x2.wav" : "x.wav")) << "x"; } // (below the top: not seen)
        std::this_thread::sleep_for (std::chrono::milliseconds (700));
        CHECK (w.reports() == 0);
        { std::ofstream (base / (forcePoll ? "beat2.wav" : "beat.wav")) << "x"; }
        for (int t = 0; t < 3000 && w.reports() == 0; t += 20)
            std::this_thread::sleep_for (std::chrono::milliseconds (20));
        CHECK (w.reports() >= 1);
    }
    std::error_code ec;
    fs::remove_all (base, ec);
}
