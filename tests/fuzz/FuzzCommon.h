#pragma once

// libFuzzer harnesses of LYNX's file readers (round 190yb): shared pieces. Built only with -DLYNX_BUILD_FUZZERS=ON
// (Clang, -fsanitize=fuzzer + address,undefined); scripts/fuzz-readers.sh builds and runs them.
//
// Policy: a harness calls a reader the way the app does, with the app's own error handling around it. A reader that
// rejects a file by throwing what the app catches (every importer runs inside AudioEngine's catch of std::exception)
// is a clean refusal; anything ASan / UBSan reports, a crash, a hang (-timeout) or one huge allocation (-malloc_limit_mb)
// is a finding. No harness touches the file system or the network: the import options' file callbacks answer "no file".

#include "core/FlpImport.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace lynx::fuzz
{
inline std::vector<std::uint8_t> bytes (const std::uint8_t* data, std::size_t size)
{
    return std::vector<std::uint8_t> (data, data + size);
}

// The importers' options as the app sets them, minus the file system: no sample exists, nothing is read or written.
inline FlpImportOptions noFiles (FlpImportReport* report = nullptr)
{
    FlpImportOptions o;
    o.projectFolder = "/nonexistent-fuzz";
    o.fileExists = [] (const std::string&) { return false; };
    o.readFile = [] (const std::string&) { return std::vector<std::uint8_t> {}; };
    o.sampleFrames = [] (const std::string&) -> std::int64_t { return 0; };
    o.sampleSeconds = [] (const std::string&) { return 0.0; };
    o.saveEmbedded = [] (const std::vector<std::uint8_t>&, const std::string&) { return std::string(); };
    o.report = report;
    return o;
}

// As noFiles, but every sample a project names is there (its bytes stay unread) and an embedded one can be kept: the samplers whose
// readers stop where their sample is missing
inline FlpImportOptions samplesExist (FlpImportReport* report = nullptr)
{
    auto o = noFiles (report);
    o.fileExists = [] (const std::string&) { return true; };
    o.sampleFrames = [] (const std::string&) -> std::int64_t { return 44100; };
    o.sampleSeconds = [] (const std::string&) { return 1.0; };
    o.saveEmbedded = [] (const std::vector<std::uint8_t>&, const std::string&) { return std::string ("/nonexistent-fuzz/a.wav"); };
    return o;
}

inline bool isSampler (const std::string& plugin)
{
    return plugin == "DirectWave" || plugin == "FPC" || plugin == "Fruity Slicer" || plugin == "Fruity Slicer 2" || plugin == "Slicex";
}

// Keeps a harness away from the user's FL Studio, settings and profile (the readers fall back to their built-in data).
inline void isolate()
{
#ifndef _WIN32 // (the fuzzers are Clang on Linux; the core suite takes this header's readers on Windows too)
    ::setenv ("LYNX_NO_FL", "1", 1);
    ::setenv ("LYNX_TEST_MODE", "1", 1);
    ::setenv ("HOME", "/nonexistent-fuzz-home", 1);
    ::setenv ("XDG_CONFIG_HOME", "/nonexistent-fuzz-home/.config", 1);
#endif
}
} // namespace lynx::fuzz

#define LYNX_FUZZ_INIT                                                                                                 \
    extern "C" int LLVMFuzzerInitialize (int*, char***)                                                                \
    {                                                                                                                  \
        lynx::fuzz::isolate();                                                                                         \
        return 0;                                                                                                      \
    }
