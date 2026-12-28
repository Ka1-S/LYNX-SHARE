#pragma once

// Round 192b: a sample worked on when its channel is built (a sampler's precomputed effects, Fruity Slicer's edited sample) is shared by every instrument that
// plays the same: a real-time export builds each channel's instrument anew, and the copies of a sample-heavy project took its size in memory once more.
// Kept as long as an instrument holds it. Any thread (the stretch worker builds samples too).

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "core/Instruments.h"

namespace lynx::sharedrender
{
// `key`: everything `make` depends on besides `source`
inline std::shared_ptr<const SampleData> of (const std::shared_ptr<const SampleData>& source, const std::string& key,
                                             const std::function<std::shared_ptr<const SampleData>()>& make)
{
    struct Entry
    {
        std::weak_ptr<const SampleData> source, made;
    };
    static std::mutex lock;
    static std::map<std::pair<const SampleData*, std::string>, Entry> known;
    const auto id = std::make_pair (source.get(), key);
    {
        const std::scoped_lock l (lock);
        if (const auto it = known.find (id); it != known.end())
            if (auto made = it->second.made.lock(); made != nullptr && it->second.source.lock() == source) // (not another sample at the same address)
                return made;
    }
    auto made = make();
    if (made != nullptr)
    {
        const std::scoped_lock l (lock);
        std::erase_if (known, [] (const auto& e) { return e.second.made.expired(); });
        known.insert_or_assign (id, Entry { source, made });
    }
    return made;
}
} // namespace lynx::sharedrender
