// Round 190xq: every LYNX source CMakeLists.txt builds is also in scripts/build-windows-zig.sh (the Windows release / CI
// build lists its own sources). Three Windows links failed on a .cpp added to CMake only (190xe AlsDevicesLot7.cpp, 190xf
// LiveSoak.cpp, 190xm). Plain text, as scripts/check-zig-sources.py: `src/....cpp|.c` outside `#` comments; .mm files and
// scripts/zig-sources-skip.txt are left out. The tests run from the repository root.

namespace zigsources190xq
{
inline std::set<std::string> sourcePaths (const std::string& file)
{
    std::set<std::string> found;
    std::ifstream in (file);
    std::string line;
    const auto isPathChar = [] (char c) { return std::isalnum ((unsigned char) c) || c == '_' || c == '/' || c == '.' || c == '-' || c == '+'; };
    while (std::getline (in, line))
    {
        line = line.substr (0, line.find ('#'));
        for (auto at = line.find ("src/"); at != std::string::npos; at = line.find ("src/", at + 1))
        {
            if (at > 0 && (isPathChar (line[at - 1])))
                continue;
            auto end = at;
            while (end < line.size() && isPathChar (line[end]))
                ++end;
            auto path = line.substr (at, end - at);
            while (! path.empty() && path.back() == '.')
                path.pop_back();
            const auto ext = path.substr (path.find_last_of ('.') == std::string::npos ? path.size() : path.find_last_of ('.'));
            if (ext == ".cpp" || ext == ".c")
                found.insert (path);
        }
    }
    return found;
}
} // namespace zigsources190xq

TEST (zigsources190xq_cmake_sources_are_in_the_windows_build)
{
    namespace fs = std::filesystem;
    CHECK (fs::is_regular_file ("CMakeLists.txt") && fs::is_regular_file ("scripts/build-windows-zig.sh"));
    if (! fs::is_regular_file ("CMakeLists.txt") || ! fs::is_regular_file ("scripts/build-windows-zig.sh"))
        return;
    const auto cmake = zigsources190xq::sourcePaths ("CMakeLists.txt");
    const auto zig = zigsources190xq::sourcePaths ("scripts/build-windows-zig.sh");
    std::set<std::string> skip;
    {
        std::ifstream in ("scripts/zig-sources-skip.txt");
        std::string line;
        while (std::getline (in, line))
            if (! line.empty() && line[0] != '#')
                skip.insert (line.substr (0, line.find_first_of (" \t")));
    }
    CHECK (cmake.size() > 400); // (the reader still finds CMake's list)
    int missing = 0;
    for (const auto& path : cmake)
        if (zig.count (path) == 0 && skip.count (path) == 0 && fs::is_regular_file (path))
        {
            std::printf ("  in CMakeLists.txt, not in scripts/build-windows-zig.sh (the Windows link fails): %s\n", path.c_str());
            ++missing;
        }
    CHECK (missing == 0);
}
