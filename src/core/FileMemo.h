#pragma once

// Round 190zy-B (creation cost): what an engine read from one of FL's data files (a DLL's tables, a sample set), kept for
// the whole process and handed out again while the file is unchanged (same size and modification time).
//
// Before, those loaders kept only a weak reference: the tables lived while an instance held them, so every check
// "is this DLL usable" (the plugin picker, makeChannel, the data report, a channel's data source) and every first
// instance after the last one closed read the whole DLL again and hashed it (Kepler: two reads and SHA-256s per check).
// The data is the same bytes the loader would build again from the same file, so handing out the kept copy is exact.
// A file that changed (an FL update) is read again; a path whose file is not there is never kept.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <istream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex> // (the callers lock their caches)
#include <string>
#include <system_error>
#include <vector>

#include "core/Utf8Path.h"

namespace lynx::filememo
{
struct Stamp
{
    std::int64_t size = -1, mtime = 0;
    bool valid() const noexcept { return size >= 0; }
    bool operator== (const Stamp& o) const noexcept { return size == o.size && mtime == o.mtime; }
};

// size and modification time of `path` (FL-style '\' separators also tried as '/'), or an invalid stamp
inline Stamp stampOf (const std::string& path)
{
    if (path.empty())
        return {};
    auto look = [] (const std::string& p) -> Stamp {
        std::error_code ec;
        const auto fp = upath::fromUtf8 (p);
        const auto size = std::filesystem::file_size (fp, ec);
        if (ec)
            return {};
        const auto time = std::filesystem::last_write_time (fp, ec);
        if (ec)
            return {};
        return { (std::int64_t) size, (std::int64_t) time.time_since_epoch().count() };
    };
    auto s = look (path);
    if (! s.valid() && path.find ('\\') != std::string::npos)
    {
        auto local = path;
        std::replace (local.begin(), local.end(), '\\', '/');
        s = look (local);
    }
    return s;
}

// the whole of an opened file at once (the loaders read it a char at a time through istreambuf_iterator before: the
// same bytes; a stream that cannot tell its size is read that way still)
inline std::vector<std::uint8_t> readAll (std::istream& in)
{
    in.seekg (0, std::ios::end);
    const auto end = (std::streamoff) in.tellg();
    if (! in || end < 0)
    {
        in.clear();
        in.seekg (0, std::ios::beg);
        return std::vector<std::uint8_t> ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
    }
    in.seekg (0, std::ios::beg);
    std::vector<std::uint8_t> b ((std::size_t) end);
    if (end > 0)
    {
        in.read (reinterpret_cast<char*> (b.data()), end);
        b.resize ((std::size_t) in.gcount());
    }
    return b;
}

template <typename T>
struct Kept
{
    Stamp stamp;
    std::shared_ptr<T> data;
    std::int64_t checkedMs = 0; // when the file was last seen with `stamp`
};

inline std::int64_t steadyMs() noexcept
{
    return (std::int64_t) std::chrono::duration_cast<std::chrono::milliseconds> (std::chrono::steady_clock::now().time_since_epoch()).count();
}

// a stamp seen this recently is trusted without looking at the file again (several channels made at once: one look;
// a file system call costs milliseconds on a slow disk such as WSL's /mnt/c)
constexpr std::int64_t recheckMs = 2000;

// The kept data of `path`, or null (then `stamp` holds the file's stamp for keep()). The caller holds its own lock.
// Without a look at the file: while an instance still holds the data (as the weak references answered before) or the
// file was seen unchanged in the last recheckMs.
template <typename T>
std::shared_ptr<T> find (std::map<std::string, Kept<T>>& cache, const std::string& path, Stamp& stamp)
{
    const auto it = cache.find (path);
    if (it != cache.end() && it->second.data != nullptr
        && (it->second.data.use_count() > 1 || steadyMs() - it->second.checkedMs < recheckMs))
    {
        stamp = it->second.stamp;
        return it->second.data;
    }
    stamp = stampOf (path);
    if (it == cache.end() || ! stamp.valid() || ! (it->second.stamp == stamp))
        return nullptr;
    it->second.checkedMs = steadyMs();
    return it->second.data;
}

// keeps `data` (read from the file with `stamp`) for `path`; the caller holds its own lock
template <typename T>
void keep (std::map<std::string, Kept<T>>& cache, const std::string& path, const Stamp& stamp, std::shared_ptr<T> data)
{
    if (stamp.valid() && data != nullptr)
        cache[path] = Kept<T> { stamp, std::move (data), steadyMs() };
    else
        cache.erase (path);
}
} // namespace lynx::filememo
