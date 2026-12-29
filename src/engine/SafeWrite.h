#pragma once

// Round 190rm (0.1.32 import / export sweep): one checked way to write a file.
//
// JUCE's File::replaceWithData and File::replaceWithText write a temporary file, IGNORE whether that write worked, and
// then move it over the target (juce_File.cpp: appendData / appendText's result is dropped). On a full disk, a quota, a
// failing or disconnected drive they return true and leave a truncated file where the good one was: File › Save of a
// 784 KB project on a full disk left 64 KB of broken JSON in its place (0.1.30, 0.1.31, 0.1.31.2 alike), and the .flp,
// FL zip, DAWproject, zipped package and FLAC / MP3 / AIFF exports reported success on cut files.
//
// These functions write a temporary file beside the target, check every write, flush it to the disk (fsync /
// FlushFileBuffers, which is FileOutputStream::flush), check the stream's status and the size on disk, and only then move
// it over the target. On any failure the target is not touched, the temporary file is deleted and `error` says why in
// the user's words ("the disk is full", "the folder can't be written to", or the system's text).
//
// The byte content is what JUCE's calls write (the same writeText line-ending conversion), so files stay identical.

#include <juce_core/juce_core.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "engine/SafeText.h"
#include "platform/DeletableFileStream.h"

#if ! defined(_WIN32)
 #include <fcntl.h>
 #include <unistd.h>
#endif

namespace lynx::safewrite
{
// The reason of a failed write, for a message (English; the UI translates the fixed parts with tr()).
inline juce::String reasonOf (const juce::Result& status)
{
    const auto text = status.getErrorMessage();
    const auto lower = text.toLowerCase();
    if (lower.contains ("no space") || lower.contains ("not enough space") || lower.contains ("disk full") || lower.contains ("disk is full")
        || lower.contains ("too large") || lower.contains ("quota"))
        return "the disk is full";
    if (lower.contains ("permission") || lower.contains ("access is denied") || lower.contains ("read-only") || lower.contains ("read only"))
        return "the folder can't be written to";
    return text.isNotEmpty() ? text : juce::String ("the file could not be written");
}

// A write that stopped short without an error code (a short write(): the disk or the quota ran out mid-buffer): the
// disk is full when the volume has less free space than a few buffers
inline juce::String reasonOfShortWrite (const juce::File& file, const juce::Result& status)
{
    if (status.failed())
        return reasonOf (status);
    const auto free = file.getBytesFreeOnVolume();
    return free >= 0 && free < (juce::int64) 1 << 20 ? juce::String ("the disk is full") : juce::String ("the file could not be written");
}

inline std::atomic<int> syncsForTest { 0 }; // (round 192b: how many writes waited for the disk)

// Writes `target` through `write` (which writes to the stream and returns false on its own failure): temporary file,
// checks, flush, size check, then the move. False with `error` = the reason; the target is then untouched.
// (round 192a: `onTemporaryFile` is told that file, for an end of the process in the middle of the write: LaterWriter)
// (round 192b: `wanted` says false when the user has cancelled: nothing more is waited for, and the target stays as it is even when
// every byte was already written. `sync` false: the same, but nobody waits for the disk; whole after a crash of LYNX, not promised after a
// power cut. In this order a `false` meant for `sync` is no `wanted`, and a lambda no `sync`: a mix-up does not compile)
inline bool writeWith (const juce::File& target, const std::function<bool (juce::OutputStream&)>& write, juce::String& error,
                       const std::function<void (const juce::File&)>& onTemporaryFile = {}, const std::function<bool()>& wanted = {}, bool sync = true)
{
    if (! target.getParentDirectory().isDirectory() && ! target.getParentDirectory().createDirectory())
    {
        error = "the folder can't be written to";
        return false;
    }
    juce::TemporaryFile temp (target, juce::TemporaryFile::useHiddenFile);
    if (onTemporaryFile)
        onTemporaryFile (temp.getFile());
    juce::int64 written = 0;
    {
        juce::FileOutputStream out (temp.getFile());
        if (out.failedToOpen())
        {
            error = reasonOf (out.getStatus());
            return false;
        }
        const auto ok = write (out);
        if (wanted && ! wanted())
        {
            error = "cancelled";
            return false;
        }
        if (sync)
        {
            out.flush();
            ++syncsForTest;
        } // (else the stream's end writes the rest, and the size below tells whether all of it got there)
        if (! ok || out.getStatus().failed())
        {
            error = reasonOfShortWrite (temp.getFile(), out.getStatus());
            return false;
        }
        written = out.getPosition();
    }
    if (temp.getFile().getSize() != written)
    {
        error = "the disk is full";
        return false;
    }
    if (wanted && ! wanted()) // (clicked during the last wait for the drive)
    {
        error = "cancelled";
        return false;
    }
    if (! temp.overwriteTargetFileWithTemporary())
    {
        error = "the file could not be replaced (in use by another program, or the folder can't be written to)";
        return false;
    }
    if (! sync)
        return true;
#if ! defined(_WIN32)
    // the rename itself to the disk (round 190xq, audit J-saveSafety): POSIX keeps a rename in the folder's own entry,
    // which a power cut can lose though the file's bytes were flushed; best effort (some file systems refuse a folder's
    // fsync, and the file is in place either way). Windows' MoveFileEx is written through by NTFS's journal.
    if (const auto dir = ::open (target.getParentDirectory().getFullPathName().toRawUTF8(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); dir >= 0)
    {
        ::fsync (dir);
        ::close (dir);
    }
#endif
    return true;
}

// Round 192b: hears how many bytes are written (-1: it is only asked) and says whether to go on
using Told = std::function<bool (juce::int64)>;

// Round 192b: `out`, and `told` hears about every further megabyte written, on the writer's own thread: a box that shows it is
// seen to be working (ui/WindowOwner.h, watchProgressWindows). A big sample comes in one call, and what the system takes at once
// may be long on its way to a slow drive: so it is handed on in pieces, and now and then it waits for the drive: after 4 MB,
// then after what the drive takes in ten seconds at the speed just seen, 256 MB at most (each wait costs a hard disk some 25 ms:
// 500 MB took 0.2 s longer with a wait for every 64 MB). Not on a drive without room for the `expected` size: there the sooner the
// write fails, the sooner LYNX can say so
class CountedStream final : public juce::OutputStream
{
public:
    CountedStream (juce::OutputStream& out, Told told, juce::int64 expected = 0) : to (out), tell (std::move (told)), size (expected) {}
    void flush() override { to.flush(); }
    bool setPosition (juce::int64 pos) override { return to.setPosition (pos); }
    juce::int64 getPosition() override { return to.getPosition(); }
    bool write (const void* data, size_t n) override
    {
        if (! tell)
            return to.write (data, n);
        constexpr size_t piece = 1 << 18;
        for (size_t at = 0; at < n; at += piece)
        {
            if (! to.write (static_cast<const char*> (data) + at, std::min (piece, n - at)))
                return false;
            const auto now = to.getPosition();
            if (now - synced >= step && roomFor (size - now))
            {
                const auto from = juce::Time::getMillisecondCounterHiRes();
                to.flush();
                if (auto* file = dynamic_cast<juce::FileOutputStream*> (&to); file != nullptr && file->getStatus().failed())
                    return false; // (a drive that went away gets no more; writeWith says why)
                const auto perMs = (double) (now - synced) / std::max (0.1, juce::Time::getMillisecondCounterHiRes() - from);
                step = (juce::int64) std::clamp (perMs * 10000.0, 4.0 * (1 << 20), 256.0 * (1 << 20));
                synced = now;
            }
            if (now - said >= (1 << 20) && ! tell (said = now))
                return false;
        }
        return true;
    }

private:
    bool roomFor (juce::int64 rest) const
    {
        auto* file = dynamic_cast<juce::FileOutputStream*> (&to);
        const auto free = file != nullptr && rest > 0 ? file->getFile().getBytesFreeOnVolume() : 0;
        return free <= 0 || free >= rest; // (0: the system does not say)
    }

    juce::OutputStream& to;
    Told tell;
    juce::int64 size = 0, said = 0, synced = 0, step = 4 << 20;
};

// writeWith for a writer that takes its stream and deletes it (juce::AudioFormatWriter, the zip builder; rollup 0.1.32
// step 6): `write` gets `stream` to hand over (release() it once the writer owns it) and must have destroyed that writer
// before it returns. The furthest byte written is the file's end (a WAV writer seeks back to its header when it closes).
inline bool writeWithHandedStream (const juce::File& target, const std::function<bool (std::unique_ptr<juce::OutputStream>& stream)>& write,
                                   juce::String& error)
{
    return writeWith (target, [&write] (juce::OutputStream& out) {
        struct Borrowed final : juce::OutputStream
        {
            Borrowed (juce::OutputStream& o, juce::int64& e) : to (o), end (e) {}
            void flush() override { to.flush(); }
            bool setPosition (juce::int64 pos) override { return to.setPosition (pos); }
            juce::int64 getPosition() override { return to.getPosition(); }
            bool write (const void* data, size_t n) override
            {
                const auto ok = to.write (data, n);
                end = std::max (end, to.getPosition());
                return ok;
            }
            juce::OutputStream& to;
            juce::int64& end;
        };
        juce::int64 end = out.getPosition();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<Borrowed> (out, end);
        const auto ok = write (stream);
        stream.reset();
        return ok && out.setPosition (end);
    }, error);
}

inline bool writeData (const juce::File& target, const void* data, size_t size, juce::String& error, const Told& told = {})
{
    return writeWith (target, [data, size, &told] (juce::OutputStream& out) { return size == 0 || CountedStream (out, told, (juce::int64) size).write (data, size); }, error, {},
                      told ? [&told] { return told (-1); } : std::function<bool()>());
}

// File::replaceWithText's arguments and bytes (JUCE's defaults: no BOM, "\r\n" line endings; nullptr = as they are)
inline bool writeText (const juce::File& target, const juce::String& text, juce::String& error, bool asUnicode = false, bool writeHeaderBytes = false,
                       const char* lineFeed = "\r\n")
{
    return writeWith (target, [&] (juce::OutputStream& out) { return out.writeText (text, asUnicode, writeHeaderBytes, lineFeed); }, error);
}

// Drop-ins for juce::File::replaceWithText / replaceWithData where only true / false is used (settings files, lists)
inline bool replaceWithText (const juce::File& target, const juce::String& text, bool asUnicode = false, bool writeHeaderBytes = false,
                             const char* lineFeed = "\r\n")
{
    juce::String error;
    return writeText (target, text, error, asUnicode, writeHeaderBytes, lineFeed);
}

inline bool replaceWithData (const juce::File& target, const void* data, size_t size)
{
    juce::String error;
    return writeData (target, data, size, error);
}

// A copy of `source` (File::copyFileTo checks nothing either: it uses replaceWithData on Linux / macOS)
inline bool copyFile (const juce::File& source, const juce::File& target, juce::String& error)
{
    juce::FileInputStream in (source);
    if (in.failedToOpen())
    {
        error = reasonOf (in.getStatus());
        return false;
    }
    // (round 190sa, Q6: JUCE's writeFromInputStream copies 8 KB at a time: the .als export's 572 MB of samples took 17-19 s
    // on Windows. 4 MB blocks go straight to the file, past the stream's 16 KB buffer.)
    return writeWith (target, [&in] (juce::OutputStream& out) {
        const auto total = in.getTotalLength();
        constexpr int block = 4 << 20;
        juce::HeapBlock<char> buffer ((size_t) block);
        juce::int64 copied = 0;
        for (;;)
        {
            const auto n = in.read (buffer.get(), block);
            if (n <= 0)
                break;
            if (! out.write (buffer.get(), (size_t) n))
                return false;
            copied += n;
        }
        return copied == total;
    }, error);
}

// For a writer that owns its stream (juce::AudioFormatWriter, the zip builder...): a file stream that keeps its own
// failure in `state`, which outlives it, so the caller can tell after the writer is gone whether every byte got out.
struct StreamState
{
    std::atomic<bool> failed { false };
    juce::String reason;
};

class CheckedFileStream final : public juce::OutputStream
{
public:
    CheckedFileStream (const juce::File& file, std::shared_ptr<StreamState> s) : out (file), path (file), state (std::move (s))
    {
        if (! out.openedOk())
            fail();
    }
    ~CheckedFileStream() override
    {
        out.flush();
        if (out.getStatus().failed())
            fail();
    }
    bool openedOk() const noexcept { return out.openedOk(); }
    void flush() override
    {
        out.flush();
        if (out.getStatus().failed())
            fail();
    }
    bool setPosition (juce::int64 pos) override { return out.setPosition (pos) || (fail(), false); }
    juce::int64 getPosition() override { return out.getPosition(); }
    bool write (const void* data, size_t n) override { return out.write (data, n) || (fail(), false); }

private:
    void fail()
    {
        if (! state->failed.exchange (true))
            state->reason = reasonOfShortWrite (path, out.getStatus());
    }
    platform::DeletableFileStream out; // (round 192a: an export that hangs holds it, and LYNX has to be able to delete the half file)
    juce::File path;
    std::shared_ptr<StreamState> state;
};

// Round 190wv (W4 P3): a settings / layout file written off the message thread. Every write above flushes the file to the
// disk (FlushFileBuffers on Windows), and on a busy disk that waits: maximising the Mixer saved the workspace layout at
// once (issue #62) and the message thread spent 241 ms of a 367 ms show in FlushFileBuffers (W4 stall sampler). Files the
// user does not wait for (layouts, view settings) go through replaceWithTextLater: one writer thread takes the newest
// text per file ~0.3 s after the last request (a burst of saves is one write) and writes it the checked way above.
// flushPendingWrites() waits until everything asked for is on disk (shut-down, tests). Thread-safe.
class LaterWriter final
{
public:
    static LaterWriter& get()
    {
        static LaterWriter writer; // (its destructor writes what is still pending, then ends the thread)
        return writer;
    }

    // `now`: written as soon as the writer is free, not 0.3 s after the last request. `remove`: the file is deleted instead
    // (in its turn, so a write that still waits can't bring it back)
    void request (const juce::File& target, const juce::String& text, bool asUnicode, bool writeHeaderBytes, const char* lineFeed, bool now = false, bool remove = false, bool sync = true)
    {
        {
            const std::lock_guard<std::mutex> lock (mutex);
            pending[target.getFullPathName().toStdString()] = Job { target, text, asUnicode, writeHeaderBytes, lineFeed, remove, sync };
            latest[target.getFullPathName().toStdString()] = Latest { text, remove }; // (round 190zs-B: readers see it before it is on disk)
            urgent = urgent || now;
            ++requested;
            if (! worker.joinable())
                worker = std::thread ([this] { run(); });
        }
        wake.notify_all();
    }

    // true when every write asked for before this call is done (false: still busy after `timeoutMs`)
    bool flush (int timeoutMs = 10000)
    {
        std::unique_lock<std::mutex> lock (mutex);
        const auto target = requested;
        hurry = true;
        wake.notify_all();
        const auto ok = done.wait_for (lock, std::chrono::milliseconds (timeoutMs), [this, target] { return written >= target; });
        hurry = false;
        return ok;
    }

    // Round 192a: the process ends now without its destructors, with writes this disk did not get done. A file to be removed
    // goes all the same (no sync needed: the mark of a running session stayed, and the next start said that LYNX had not closed
    // properly), and so does the half-written copy beside its file. Each file itself stays whole, as it was before.
    // On a thread of its own, and waited for `mostMs` only: a disk that is gone may not answer that either.
    void leaveUnfinished (int mostMs)
    {
        const auto done = std::make_shared<juce::WaitableEvent>();
        std::thread ([this, done] {
            removeUnfinished();
            done->signal();
        }).detach();
        done->wait (mostMs);
    }

private:
    void removeUnfinished()
    {
        juce::Array<juce::File> gone;
        {
            const std::lock_guard<std::mutex> lock (mutex);
            for (const auto& [path, l] : latest)
                if (l.removed)
                    gone.add (juce::File (lynx::utf8text::toJuce (path)));
            if (writing != juce::File())
                gone.add (writing);
        }
        for (const auto& f : gone)
            f.deleteFile();
    }

public:
    ~LaterWriter()
    {
        {
            const std::lock_guard<std::mutex> lock (mutex);
            quit = true;
        }
        wake.notify_all();
        if (worker.joinable())
            worker.join();
    }

    static constexpr int debounceMs = 300;

    // Round 190zs-B (follow-up 5c): the newest text asked for `target` that is not on the disk yet (pending, or being
    // written): a reader of a file written through here (a view setting read back while its write waits) gets that
    // instead of the older bytes on the disk. False: nothing waiting, the file is as written.
    bool waitingText (const juce::File& target, juce::String& text)
    {
        const std::lock_guard<std::mutex> lock (mutex);
        if (const auto it = latest.find (target.getFullPathName().toStdString()); it != latest.end())
        {
            text = it->second.text;
            return true;
        }
        return false;
    }

    // whether `target` will exist once what waits is done; nullopt: nothing waits for it
    std::optional<bool> waitingExists (const juce::File& target)
    {
        const std::lock_guard<std::mutex> lock (mutex);
        if (const auto it = latest.find (target.getFullPathName().toStdString()); it != latest.end())
            return ! it->second.removed;
        return {};
    }

    // (tests, round 192b: each write takes this much longer, as on a busy disk)
    static inline std::atomic<int> delayMsForTest { 0 };

private:
    struct Latest
    {
        juce::String text;
        bool removed = false;
    };

    struct Job
    {
        juce::File target;
        juce::String text;
        bool asUnicode = false, writeHeaderBytes = false;
        const char* lineFeed = "\r\n";
        bool remove = false, sync = true;
    };

    void run()
    {
        std::unique_lock<std::mutex> lock (mutex);
        for (;;)
        {
            wake.wait (lock, [this] { return quit || ! pending.empty(); });
            if (pending.empty())
                return; // (quit, nothing left)
            // a burst of requests is one write: wait until none came for debounceMs (unless someone waits or we quit)
            for (auto seen = requested; ! quit && ! hurry && ! urgent; seen = requested)
                if (! wake.wait_for (lock, std::chrono::milliseconds (debounceMs), [this, seen] { return quit || hurry || urgent || requested != seen; }))
                    break;
            auto jobs = std::move (pending);
            pending.clear();
            urgent = false;
            const auto upTo = requested;
            lock.unlock();
            for (auto& [path, job] : jobs)
            {
                if (const auto ms = delayMsForTest.load(); ms > 0)
                    std::this_thread::sleep_for (std::chrono::milliseconds (ms));
                juce::String error;
                if (job.remove)
                    job.target.deleteFile();
                else
                    writeWith (job.target, [&job] (juce::OutputStream& out) { return out.writeText (job.text, job.asUnicode, job.writeHeaderBytes, job.lineFeed); }, error,
                               [this] (const juce::File& temporary) {
                                   const std::lock_guard<std::mutex> guard (mutex);
                                   writing = temporary;
                               }, {}, job.sync);
            }
            lock.lock();
            writing = juce::File();
            for (auto& [path, job] : jobs) // (on the disk now, unless a newer text for it waits)
                if (! pending.contains (path))
                    latest.erase (path);
            written = upTo; // (everything asked for up to the jobs taken; newer requests are pending)
            done.notify_all();
        }
    }

    std::mutex mutex;
    std::condition_variable wake, done;
    std::map<std::string, Job> pending;
    std::map<std::string, Latest> latest; // (round 190zs-B: asked for, not yet on the disk)
    juce::File writing; // (round 192a: the temporary file of the write under way)
    std::uint64_t requested = 0, written = 0;
    bool quit = false, hurry = false, urgent = false;
    std::thread worker;
};

// replaceWithText's arguments; returns at once (the write happens on LaterWriter's thread)
inline void replaceWithTextLater (const juce::File& target, const juce::String& text, bool asUnicode = false, bool writeHeaderBytes = false,
                                  const char* lineFeed = "\r\n")
{
    LaterWriter::get().request (target, text, asUnicode, writeHeaderBytes, lineFeed);
}

inline bool flushPendingWrites (int timeoutMs = 10000)
{
    return LaterWriter::get().flush (timeoutMs);
}

// Round 192a: LYNX's end waits for these files once, after its windows are gone (LynxApplication::shutdown), however slow the disk
// is. The main window's and the workspace's destructors waited for them up to 10 s each, with the window frozen on the screen.
inline std::atomic<bool>& waitsAtTheEnd() noexcept
{
    static std::atomic<bool> later { false };
    return later;
}
inline void flushBeforeGoing()
{
    if (! waitsAtTheEnd().load())
        flushPendingWrites();
}

// Round 190zs-B (follow-up 5c): a file written through replaceWithTextLater, read as it will be: the text still waiting
// for the writer thread, else the file on the disk (juce::File::loadFileAsString)
inline juce::String loadTextLatest (const juce::File& file)
{
    juce::String text;
    return LaterWriter::get().waitingText (file, text) ? text : file.loadFileAsString();
}

// Round 192b: the way to write a small settings file from the message thread (File::replaceWithText's bytes). The checked
// write above syncs the file and its folder: on a busy disk the switch to the Simple layout stood still 1 to 5 s for the few
// bytes of simple-tour.txt. The newest text wins, readers use loadTextLatest / existsLatest, and the app's shutdown waits for
// what is left (flushPendingWrites). Not for a file the user saves or exports: its result must be told. `now`: a choice
// that must not be lost in a crash a moment later (consent, offline mode).
inline void saveSetting (const juce::File& target, const juce::String& text, bool now = false)
{
    LaterWriter::get().request (target, text, false, false, "\r\n", now);
}

// Round 192b: as saveSetting, for a file that 0.1.35.1 wrote without waiting for the disk (a log, the main window's place, the
// browser's open folders; not what the user made by hand): each wait is one more that LYNX's end has to sit out on a slow disk (startup.log: 42.2 s instead of
// 36.2 s with 3 s for each). A killed LYNX still leaves the old file or the new one, whole.
inline void saveWithoutSync (const juce::File& target, const juce::String& text)
{
    LaterWriter::get().request (target, text, false, false, "\r\n", false, false, false);
}

inline void removeSetting (const juce::File& target)
{
    LaterWriter::get().request (target, {}, false, false, "\r\n", false, true);
}

inline bool existsLatest (const juce::File& file)
{
    const auto waiting = LaterWriter::get().waitingExists (file);
    return waiting.has_value() ? *waiting : file.existsAsFile();
}
} // namespace lynx::safewrite
