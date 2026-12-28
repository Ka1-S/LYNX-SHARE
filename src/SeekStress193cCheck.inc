// Round 193c: the song position with no audio callback running (AudioEngine::takePositionRequestsWithoutDevice), under
// stress, for a ThreadSanitizer build (tests/round/seektsan193c.sh). A stand-in device whose callback the check drives from a
// thread of its own: it starts and stops at random, and now and then holds a block for 300 to 600 ms (inside the block, after
// it took the position requests), while this thread runs the engine's 30 Hz timer and asks for a new position every 40 to
// 160 ms. At the end of each phase the asks stop and, once the engine is free to take the last one, the position must be the
// last asked: none lost, none overwritten by a block that was running meanwhile. The transport stays stopped, as it is when
// a user steps frames or jumps to a marker; nothing records, so the takes' wraps are not part of it (the timer's path has no
// take code at all).
// (included in the app class of Main.cpp, beside the other checks)
struct SeekStandIn193c final : juce::AudioIODevice
{
    SeekStandIn193c() : juce::AudioIODevice ("193c stand-in", "193c stand-in") {}
    juce::StringArray getOutputChannelNames() override { return { "L", "R" }; }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return { 48000.0 }; }
    juce::Array<int> getAvailableBufferSizes() override { return { 256 }; }
    int getDefaultBufferSize() override { return 256; }
    juce::String open (const juce::BigInteger&, const juce::BigInteger&, double, int) override { return {}; }
    void close() override {}
    bool isOpen() override { return true; }
    void start (juce::AudioIODeviceCallback*) override {} // (the check calls the engine's callback itself)
    void stop() override {}
    bool isPlaying() override { return true; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return 256; }
    double getCurrentSampleRate() override { return 48000.0; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override
    {
        juce::BigInteger b;
        b.setRange (0, 2, true);
        return b;
    }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }
};

struct SeekHold193c
{
    std::atomic<int> ms { 0 }; // the next block waits this long inside (then 0)
    std::atomic<int> held { 0 }; // how many blocks did
};

static juce::String seekStress193cCheck (juce::String& log, int seconds)
{
    using namespace lynx;
    using clock = std::chrono::steady_clock;
    SeekStandIn193c device;
    AudioEngine engine (true, -1, false, true); // (the app's engine, its device not opened: the check is the device)
    {
        Song song;
        song.mixer = Song::defaultMixer (2);
        song.patterns.emplace_back();
        engine.setSong (std::move (song)); // (Pattern mode, as LYNX starts: the callback keeps its pattern pass)
    }
    auto& callback = engine.deviceCallback();
    callback.audioDeviceAboutToStart (&device);

    SeekHold193c hold;
    engine.setInsideBlockHookForTests (+[] (void* context, int where) {
        auto& h = *static_cast<SeekHold193c*> (context);
        if (where != 1)
            return;
        if (const auto ms = h.ms.exchange (0); ms > 0)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (ms));
            h.held.fetch_add (1);
        }
    }, &hold);

    std::atomic<bool> running { false }, quit { false };
    std::atomic<int> blocks { 0 };
    std::thread audio ([&] {
        juce::Random rnd (1931);
        std::vector<float> l (256), r (256);
        float* outs[] = { l.data(), r.data() };
        juce::AudioIODeviceCallbackContext context;
        while (! quit.load())
        {
            if (! running.load())
            {
                std::this_thread::sleep_for (std::chrono::milliseconds (1));
                continue;
            }
            if (rnd.nextInt (40) == 0)
                hold.ms.store (300 + rnd.nextInt (301));
            callback.audioDeviceIOCallbackWithContext (nullptr, 0, outs, 2, 256, context);
            blocks.fetch_add (1);
            std::this_thread::sleep_for (std::chrono::milliseconds (5));
        }
    });

    juce::Random rnd (193);
    auto& transport = engine.getTransport();
    int phases = 0, checks = 0, lost = 0, asks = 0, stoppedPhases = 0;
    auto lastTick = clock::now();
    const auto tick = [&] { // the engine's timer, 30 times a second, and its messages
        if (clock::now() - lastTick >= std::chrono::milliseconds (33))
        {
            lastTick = clock::now();
            engine.timerCallbackForTests();
            engine.dispatchPendingMessages();
        }
        std::this_thread::sleep_for (std::chrono::milliseconds (2));
    };
    const auto end = clock::now() + std::chrono::seconds (seconds);
    while (clock::now() < end)
    {
        const auto on = rnd.nextBool();
        stoppedPhases += on ? 0 : 1;
        running.store (on);
        const auto phaseEnd = clock::now() + std::chrono::milliseconds (200 + rnd.nextInt (1301));
        auto nextAsk = clock::now();
        double last = -1.0;
        while (clock::now() < phaseEnd)
        {
            if (clock::now() >= nextAsk)
            {
                last = (double) (1 + rnd.nextInt (200000));
                engine.seek (last);
                ++asks;
                nextAsk = clock::now() + std::chrono::milliseconds (40 + rnd.nextInt (121));
            }
            tick();
        }
        // the asks stop; a held block ends within 600 ms, the timer takes a request 250 ms after the last block started
        const auto settleEnd = clock::now() + std::chrono::milliseconds (1100);
        while (clock::now() < settleEnd)
            tick();
        ++phases;
        if (last >= 0.0)
        {
            ++checks;
            const auto now = transport.positionTicks.load();
            if (now != last || transport.seekRequest.load() >= 0.0)
            {
                ++lost;
                if (lost <= 20)
                    log << "FAIL phase " << phases << (on ? " (callbacks running)" : " (no callbacks)") << ": the position is " << now
                        << ", the last asked " << last << " (a request still waiting: " << transport.seekRequest.load() << ")\n";
            }
        }
    }
    running.store (false);
    quit.store (true);
    audio.join();
    engine.setInsideBlockHookForTests (nullptr, nullptr);
    callback.audioDeviceStopped();

    log << "phases " << phases << " (" << stoppedPhases << " with no callbacks), position asks " << asks << ", blocks " << blocks.load()
        << ", blocks held 300-600 ms " << hold.held.load() << ", checks " << checks << ", lost or overwritten " << lost << "\n";
    const auto enough = checks >= 10 && stoppedPhases >= 3 && hold.held.load() >= 3;
    if (! enough)
        log << "FAIL too little happened to tell (needs 10 checks, 3 phases with no callbacks, 3 held blocks)\n";
    return lost == 0 && enough ? "OK" : "FAILED";
}
