#pragma once

// Round 192a: a file that is written, and may be deleted while it is still open. JUCE's FileOutputStream opens a file on Windows so that nobody can
// delete it; an export whose plugin never comes back from its block holds its file for good, and LYNX, closed by the user, could not take the
// half file away on its way out (ExportJob::deleteUnfinishedFiles). Windows deletes such a file once LYNX is gone. Elsewhere any open file can be
// deleted: there it is JUCE's stream. As that one: an existing file is written on at its end.
#include <juce_core/juce_core.h>

namespace lynx::platform
{
#if JUCE_WINDOWS
class DeletableFileStream final : public juce::OutputStream
{
public:
    explicit DeletableFileStream (const juce::File& file);
    ~DeletableFileStream() override;
    bool openedOk() const noexcept { return handle != nullptr; }
    const juce::Result& getStatus() const noexcept { return status; }
    void flush() override;
    bool setPosition (juce::int64 position) override;
    juce::int64 getPosition() override { return at + (juce::int64) used; }
    bool write (const void* data, size_t bytes) override;

private:
    bool put (const void* data, size_t bytes); // to the file, whole or not at all
    bool empty();                              // what is in the buffer
    bool stillThere() const;                   // at its place, with everything that was written
    void* handle = nullptr;
    const juce::String path;
    juce::Result status { juce::Result::ok() };
    juce::int64 at = 0, end = 0; // the file's own position, the buffer after it; how long the file has to be
    juce::HeapBlock<char> buffer;
    size_t used = 0;
    static constexpr size_t size = 32768;
    JUCE_DECLARE_NON_COPYABLE (DeletableFileStream)
};
#else
using DeletableFileStream = juce::FileOutputStream;
#endif
} // namespace lynx::platform
