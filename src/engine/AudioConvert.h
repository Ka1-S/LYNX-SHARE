#pragma once

// Round 193c (issue #548): the batch converter behind ui/ConvertWindow. Each file goes through in blocks (the memory does
// not grow with its length): read -> channels -> sample rate -> level, trimming, fades -> dither -> the new format. The new
// file is written under a name of its own in the target folder and gets its real name only when it is complete, by a move
// that never replaces a file. The source is opened for reading only.

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <juce_core/juce_core.h>

#include "core/ConvertSettings.h"

namespace lynx::convert
{
enum class State
{
    waiting,
    running,
    done,
    skipped, // the name was taken and the choice is "Skip the file"
    failed,
    cancelled
};

// What a file is, read from its header
struct Facts
{
    int rate = 0, channels = 0, bits = 0; // bits 0: a compressed format, whose samples have no depth of their own
    bool floating = false;
    double seconds = 0.0; // 0: not known without reading all of it
};

struct Row
{
    juce::File source;
    juce::File root;     // the folder it was added with (its subfolders are kept below it), or nothing
    Facts facts;         // (rate 0: not read, or not a file LYNX reads)
    State state = State::waiting;
    float progress = 0.0f; // running: 0..1
    juce::String target;   // the new file's name
    juce::String note;     // why it failed or was skipped; for a finished file, what to know about it
    juce::File written;    // done: the new file
};

bool factsOf (const juce::File& file, Facts& facts); // false: not a file LYNX reads

struct Control
{
    std::atomic<bool>* cancel = nullptr;
    std::function<void (float)> progress; // 0..1, from the converting thread
};

// What the new file of such a source is: its rate, its channels and its bits (0: MP3, Ogg Vorbis, M4A)
Facts shapeOf (const Facts& source, const Settings& settings);

// Where the new file of a row goes and what it is called while that name is free; `index` is its place in the list of `count`
juce::File plannedFile (const Row& row, int index, int count, const Settings& settings, juce::Time now);

// Converts one file. `nextTarget` gives the new file: asked once before the work, and again when another program has taken
// that name meanwhile; no file = the name is taken and the choice is to skip. Any thread but the audio thread.
struct Result
{
    State state = State::failed;
    juce::File written;
    juce::String note; // English, a TR_NOOP text (the window translates it); a system's own error text stays as it is
};
Result convertFile (const juce::File& source, const std::function<juce::File()>& nextTarget, const Settings& settings, const Control& control);

// The new format's extension with its dot
std::string extensionOf (const Settings& settings);

// Moves `from` to `to` in the same folder unless `to` exists. exists: something has that name (nothing was changed).
enum class Move { done, exists, failed };
Move moveWithoutReplacing (const juce::File& from, const juce::File& to, juce::String& error);

// A whole list in the background, a few files at a time, below the priority of the sound and the window
class Batch
{
public:
    Batch (std::vector<Row> rows, Settings settings, int workers = 0 /* 0: from the processor */);
    ~Batch(); // cancels and waits for the workers

    void start();
    void cancel(); // returns at once; unfinished files are deleted by their workers
    bool running() const noexcept { return busy.load() > 0; }
    std::vector<Row> rows() const;
    std::uint64_t changes() const noexcept { return stamp.load(); } // goes up with every change of a row

private:
    void work();
    struct Names;
    mutable std::mutex mutex;
    std::vector<Row> list;
    Settings settings;
    std::unique_ptr<Names> names;
    std::vector<std::thread> threads;
    std::atomic<bool> stop { false };
    std::atomic<int> busy { 0 };
    std::atomic<std::uint64_t> stamp { 0 };
    std::size_t next = 0;
    int workers = 1;
};
} // namespace lynx::convert
