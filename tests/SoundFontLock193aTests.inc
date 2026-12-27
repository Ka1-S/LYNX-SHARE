// Round 193a, issue #586 (the hang log): a preview that waits for a SoundFont or SFZ holds nobody else up.

namespace sfz193a
{
// an SFZ whose one sample takes until open() to decode (a big library on a slow disk)
struct SlowKit
{
    Kit kit { "slow" };
    std::string path;
    std::shared_ptr<std::atomic<bool>> gate = std::make_shared<std::atomic<bool>> (false);
    SlowKit()
    {
        sft::writeFile (kit.dir + "/slow.x193", { 1, 2, 3 });
        path = kit.file ("slow", "<region> sample=slow.x193 key=60\n");
        lynx::sfz::setDecoder ([g = gate] (const std::string&, lynx::sfz::Audio& out) {
            for (int i = 0; i < 1000 && ! *g; ++i) // (at most 10 s: a failed check must not hang the suite)
                std::this_thread::sleep_for (std::chrono::milliseconds (10));
            out.channels = { std::vector<float> (4410, 0.25f) };
            out.sampleRate = 44100.0;
            return true;
        });
    }
    void open() { *gate = true; }
    ~SlowKit()
    {
        open();
        lynx::sfz::setDecoder ({});
    }
};
} // namespace sfz193a

TEST (issue586_loading_a_channel_never_waits_for_a_preview_of_the_same_file)
{
    // the Browser's preview (getNow) of a file somebody else is still loading must not hold the library while it waits:
    // a channel made on the window's thread takes the same handle at once
    using namespace sfz193a;
    using namespace std::chrono;
    SlowKit slow;
    auto& library = lynx::sf::FontLibrary::instance();
    const auto first = library.get (slow.path); // (its load waits in the decoder)
    std::thread preview ([&] { library.getNow (slow.path); });
    std::this_thread::sleep_for (milliseconds (150));
    std::atomic<bool> back { false };
    std::thread window ([&] {
        const auto handle = library.get (slow.path);
        back = handle == first;
    });
    for (int i = 0; i < 100 && ! back; ++i)
        std::this_thread::sleep_for (milliseconds (10));
    CHECK (back);
    CHECK (! first->finished());
    slow.open();
    window.join();
    preview.join();
    CHECK (first->finished() && first->font() != nullptr);
}
