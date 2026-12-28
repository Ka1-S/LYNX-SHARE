// Round 192b: the cache log (core/CacheCheck.h) is shortened in a new file that takes the old one's place. Emptied in place, it was
// empty or cut when LYNX ended in between. Seen through a reader that has the old file open: it still reads all of it.
TEST (cache_log_is_shortened_in_a_new_file_192b)
{
    namespace fs = std::filesystem;
    const auto path = fs::temp_directory_path() / ("lynx-cachelog192b-" + std::to_string (std::chrono::steady_clock::now().time_since_epoch().count()) + ".log");
    std::string old;
    for (int i = 0; old.size() < 70 * 1024; ++i)
        old += "line " + std::to_string (i) + "\n";
    std::ofstream (path, std::ios::binary) << old;
   #if ! defined(_WIN32) // (Windows: a file somebody reads this way cannot be replaced)
    std::ifstream reader (path, std::ios::binary);
    CHECK (reader.get() == 'l');
   #endif
    lynx::cachecheck::setLogFile (path.string());
    lynx::cachecheck::reportRebuilt ("a file", lynx::cachecheck::Verdict::truncated);
    lynx::cachecheck::setLogFile ({});
   #if ! defined(_WIN32)
    reader.seekg (0);
    CHECK (std::string (std::istreambuf_iterator<char> (reader), {}) == old);
    reader.close();
   #endif
    std::string now;
    {
        std::ifstream in (path, std::ios::binary);
        now.assign (std::istreambuf_iterator<char> (in), {});
    }
    const auto last = now.rfind ("cache file a file failed its check");
    CHECK (last != std::string::npos);
    CHECK (now.size() > 30 * 1024);
    CHECK (now.size() < 40 * 1024);
    CHECK (old.size() > last);
    CHECK (old.compare (old.size() - last, last, now, 0, last) == 0); // (the newest half, whole lines)
    CHECK (now.compare (0, 5, "line ") == 0);
    CHECK (! fs::exists (path.string() + ".new"));
    fs::remove (path);
}
