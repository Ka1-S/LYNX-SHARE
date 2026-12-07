// Round 190vk (issue #398): Diptych, LYNX's stereo dimension chorus — the Effect around core/Diptych.h. Included by
// core/MixSuite.cpp at namespace mixsuite level, after LiveFxSuite.inc (it uses `fmt`).

namespace
{
class DiptychFx final : public Effect
{
public:
    void prepare (double rate) noexcept override { engine.prepare (rate); }
    void reset() noexcept override { engine.reset(); }
    int tailSamples() const noexcept override { return engine.tailSamples(); }
    // the editor's meters: 2 / 3 the input peak after the Input gain and the output peak (the "iometer"), 5 line A's
    // compander gain in dB (+ = the compressor lifts a quiet input, − = it holds a loud one back), 6 the level reaching
    // the BBD's charge limit (1 = the knee: above it the line saturates), 7 the LFO's phase (0 … 1)
    float controlOutput (int k) const noexcept override
    {
        switch (k)
        {
            case 2: return inPeak.load (std::memory_order_relaxed);
            case 3: return outPeak.load (std::memory_order_relaxed);
            case 5: return compDb.load (std::memory_order_relaxed);
            case 6: return lineLevel.load (std::memory_order_relaxed);
            case 7: return lfo.load (std::memory_order_relaxed);
            default: return 0.0f;
        }
    }
    void process (float* l, float* r, int n, const EffectParams& p, double) noexcept override
    {
        engine.process (l, r, n, p.data());
        inPeak.store (engine.inputPeak(), std::memory_order_relaxed);
        outPeak.store (engine.outputPeak(), std::memory_order_relaxed);
        compDb.store (engine.companderDb(), std::memory_order_relaxed);
        lineLevel.store (engine.linePeak() / (float) diptych::clipHeadroom, std::memory_order_relaxed);
        lfo.store ((float) engine.lfoPhase(), std::memory_order_relaxed);
    }

private:
    diptych::Engine engine;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, compDb { 0.0f }, lineLevel { 0.0f }, lfo { 0.0f };
};
} // namespace

std::unique_ptr<Effect> makeDiptych() { return std::make_unique<DiptychFx>(); }

const EffectInfo& diptychInfo()
{
    namespace d = diptych;
    // a fresh device: button 2, unity Input, dry and wet both full, the full cross-mix (the mono sum is the dry signal),
    // a little line hiss, stereo input
    static const EffectInfo info { "Diptych",
                                   { { "Mode", d::modeValue (1) }, { "Input", d::inputValue (0.0) }, { "Mix", 0.5f }, { "Cross-mix", 1.0f },
                                     { "Noise", 0.2f }, { "Input mode", 0.0f }, { "Output", d::outputValue (0.0) } } };
    static_assert (d::count == 7);
    return info;
}

std::string diptychParamText (int param, float v)
{
    namespace d = diptych;
    switch (param)
    {
        case d::mode: return d::modes[d::modeOf (v)].name;
        case d::input: return fmt ("%+.1f dB", d::inputDb (v));
        case d::output: return fmt ("%+.1f dB", d::outputDb (v));
        case d::inputMode: return d::monoInput (v) ? "Mono" : "Stereo";
        default: return fmt ("%.0f%%", v * 100.0);
    }
}
