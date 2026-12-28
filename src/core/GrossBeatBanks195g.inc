// Round 195g: LYNX SHARE's themed Gross Beat banks. Each bank is a whole set of 36 time and 36 volume slots (slot 1 of
// each kind stays empty: it plays the sound as it comes), chosen from the preset box's "Slot banks" folder. Every shape
// is LYNX's own, built below from steps and lines; nothing comes from FL Studio's preset files. Included by GrossBeat.cpp
// after factoryState(), so it uses the same Shape, delayLevel, gate and pattern helpers.
//
// Time slots are written as a delay d (beats behind the present, 0…8): level = 1 − d/8. A step jumps to another place in
// the past, a line moves through it at another speed: d rising by k per beat plays at speed 1 − k (k = 2: backwards).

#ifndef TR_NOOP
 #define TR_NOOP(text) text // marks a literal for translation (tools/i18n_keys.py scans core too)
#endif

namespace
{
namespace bank195g
{
constexpr double tiny = 1.0e-9;

// a time slot drawn in delays
struct Tm
{
    Shape s { 1.0f };
    Tm& at (double x, double delay) { s.step (x, delayLevel (delay)); return *this; }                       // jump
    Tm& to (double x, double delay, float tension = 0.0f) { s.line (x, delayLevel (delay), tension); return *this; } // move
    Shape done() { at (barBeats, 0.0); return s; }
};

// a volume slot
struct Vol
{
    float first;
    Shape s;
    explicit Vol (float y0 = 1.0f) : first (y0), s (y0) {}
    Vol& at (double x, float y) { s.step (x, y); return *this; }
    Vol& to (double x, float y, float tension = 0.0f) { s.line (x, y, tension); return *this; }
    Shape done() { s.step (barBeats, first); return s; }
};

// ---- time families --------------------------------------------------------------------------------------------------
// from a to b: every `period` beats the first `cell` beats of the period play again
void repeat (Tm& t, double a, double b, double period, double cell)
{
    for (double p = a; p < b - tiny; p += period)
    {
        for (double c = cell; c < std::min (period, b - p) - tiny; c += cell)
            t.at (p + c, c);
        t.at (std::min (p + period, b), 0.0);
    }
}

Shape repeatShape (double a, double b, double period, double cell)
{
    Tm t;
    repeat (t, a, b, period, cell);
    return t.done();
}

// from a to b the moment at a plays again every `cell` beats (one hit rolled)
void hitRoll (Tm& t, double a, double b, double cell)
{
    for (double c = cell; c < b - a - tiny; c += cell)
        t.at (a + c, c);
    t.at (b, 0.0);
}

// a roll whose cells shrink, each part repeating its own start (a build-up roll)
void buildRoll (Tm& t, double a, double b, std::initializer_list<double> cells)
{
    const auto part = (b - a) / (double) cells.size();
    auto x0 = a;
    for (const auto cell : cells)
    {
        repeat (t, x0, x0 + part, part, cell);
        x0 += part;
    }
}

// from a to b at a steady speed r (0.5 half speed, −1 backwards); back to the present at b
void speed (Tm& t, double a, double b, double r)
{
    t.at (a, 0.0).to (b, (1.0 - r) * (b - a)).at (b, 0.0);
}

// in every cell of a…b at speed r
void speedCells (Tm& t, double a, double b, double cell, double r)
{
    for (double p = a; p < b - tiny; p += cell)
        speed (t, p, std::min (p + cell, b), r);
}

// the speed glides from s0 to s1 between a and b (16 pieces); `back`: return to the present at b
void glide (Tm& t, double a, double b, double s0, double s1, bool back = true, double d0 = 0.0)
{
    const auto len = b - a;
    t.at (a, d0);
    for (int i = 1; i <= 16; ++i)
    {
        const auto u = len * i / 16.0;
        // d' = 1 − s(u), s(u) = s0 + (s1 − s0) u / len
        t.to (a + u, d0 + (1.0 - s0) * u - (s1 - s0) * u * u / (2.0 * len));
    }
    if (back)
        t.at (b, 0.0);
}

// a tape stop between a and b (speed 1 → 0)
void stop (Tm& t, double a, double b) { glide (t, a, b, 1.0, 0.0); }
// a tape start (speed 0 → 1); `keep`: the bar goes on that late
void start (Tm& t, double a, double b, bool keep) { glide (t, a, b, 0.0, 1.0, ! keep); }

// a slow pitch wobble: d swings between 0 and `depth` beats every `period` beats (worn tape, vibrato)
void wobble (Tm& t, double a, double b, double period, double depth, double depth2 = 0.0, double period2 = 1.0)
{
    const auto stepLen = std::max (std::min (period, period2) / 16.0, 1.0 / 64.0);
    t.at (a, 0.0);
    for (double x = a + stepLen; x < b + tiny; x += stepLen)
    {
        const auto u = x - a;
        auto d = depth * 0.5 * (1.0 - std::cos (6.283185307179586 * u / period));
        if (depth2 > 0.0)
            d += depth2 * 0.5 * (1.0 - std::cos (6.283185307179586 * u / period2));
        t.to (std::min (x, b), d);
    }
    t.at (b, 0.0);
}

// a pitch shift by grains: every `grain` beats the sound starts again, read at speed `ratio` (0.5 one octave down, 2 up)
void grains (Tm& t, double a, double b, double grain, double ratio)
{
    for (double p = a; p < b - tiny; p += grain)
    {
        const auto e = std::min (p + grain, b);
        if (ratio < 1.0)
            t.at (p, 0.0).to (e, (1.0 - ratio) * (e - p));
        else
            t.at (p, (ratio - 1.0) * (e - p)).to (e, 0.0);
    }
    t.at (b, 0.0);
}

// every cell of a…b plays the cell before it backwards
void reverseCells (Tm& t, double a, double b, double cell, double rate = 1.0)
{
    for (double p = a; p < b - tiny; p += cell)
    {
        const auto e = std::min (p + cell, b);
        t.at (p, 0.0).to (e, (1.0 + rate) * (e - p));
    }
    t.at (b, 0.0);
}

// a scratch: in every period the record goes back (to `depth` of the period behind) and forward again
void scratch (Tm& t, double a, double b, double period, double depth, float bend = 0.25f)
{
    for (double p = a; p < b - tiny; p += period)
        t.at (p, 0.0).to (p + period * 0.5, depth * period, bend).to (std::min (p + period, b), 0.0, -bend);
    t.at (b, 0.0);
}

// cells of `cell` beats; cell i plays cell src[i] (a digit, never later than i): a beat juggle
Shape juggle (const char* src, double cell)
{
    Tm t;
    for (int i = 0; src[i] != 0 && i * cell < barBeats - tiny; ++i)
    {
        const auto from = src[i] >= 'a' ? 10 + (src[i] - 'a') : src[i] - '0';
        t.at (i * cell, (double) std::max (0, i - from) * cell);
    }
    return t.done();
}

// swing: the second of every two grid cells starts `amount` of a cell late
Shape swing (double grid, double amount)
{
    Tm t;
    for (double p = 0.0; p < barBeats - tiny; p += 2.0 * grid)
        t.at (p + grid, amount * grid).at (p + 2.0 * grid, 0.0);
    return t.done();
}

// a fixed table of small delays (beats) per 16th: a played-by-hand looseness
Shape loose (const double* d16)
{
    Tm t;
    for (int i = 0; i < 16; ++i)
        t.at (i * 0.25, d16[i]);
    return t.done();
}

// ---- volume families ------------------------------------------------------------------------------------------------
// a gate: in every period the sound plays during `open` of it (from the period's start, or after `shift`). As the factory
// bank's gate(), but the period starts are counted (i × bar / n), not summed: 1/6, 1/12 or 1/48 of a beat summed 24 to 192
// times end a hair off the bar's end, which setPoints had to clamp (the shape check below)
Shape gate (double period, double open, double shift = 0.0)
{
    const auto n = (int) std::lround (barBeats / period);
    const auto len = barBeats / n;
    Vol v (shift > 0.0 ? 0.0f : 1.0f);
    for (int i = 0; i < n; ++i)
    {
        const auto start = i * len;
        if (shift > 0.0)
        {
            v.at (start + shift, 1.0f);
            if (shift + open < len - tiny)
                v.at (start + shift + open, 0.0f);
            v.at (i + 1 < n ? (i + 1) * len : barBeats, 0.0f);
        }
        else
        {
            v.at (start + open, 0.0f);
            v.at (i + 1 < n ? (i + 1) * len : barBeats, 1.0f);
        }
    }
    return v.s; // (ends at the bar's end with the starting level already)
}

// `n` equal steps over the bar, '1' open, '0' closed
Shape steps (const char* bits)
{
    const auto n = (int) std::strlen (bits);
    const auto len = barBeats / n;
    Vol v (bits[0] == '1' ? 1.0f : 0.0f);
    for (int i = 1; i < n; ++i)
        if (bits[i] != bits[i - 1])
            v.at (i * len, bits[i] == '1' ? 1.0f : 0.0f);
    return v.done();
}

// a Euclidean rhythm: k hits spread over n steps (each hit open for `open` of its step)
Shape euclid (int k, int n, double open = 0.75)
{
    const auto len = barBeats / n;
    Vol v (1.0f); // (step 0 is always a hit: the bar starts open)
    for (int i = 0; i < n; ++i)
        if ((i * k) % n < k)
        {
            if (i > 0)
                v.at (i * len, 1.0f);
            v.at (i * len + open * len, 0.0f);
        }
    return v.done();
}

// a gate only between a and b (open the rest of the bar)
Shape gateIn (double a, double b, double period, double open)
{
    Vol v;
    for (double p = a; p < b - tiny; p += period)
        v.at (p, 1.0f).at (std::min (p + open, b), 0.0f);
    v.at (b, 1.0f);
    return v.done();
}

// a gate that gets faster: periods[i] in the i-th of equal parts of the bar
Shape gateRamp (std::initializer_list<double> periods, double open = 0.5)
{
    Vol v;
    const auto part = barBeats / (double) periods.size();
    auto x0 = 0.0;
    for (const auto period : periods)
    {
        for (double p = x0; p < x0 + part - tiny; p += period)
            v.at (p, 1.0f).at (p + period * open, 0.0f);
        x0 += part;
    }
    return v.done();
}

// a sidechain-style pump: down to 1 − depth at every period's start, back up over `rel` of the period
Shape pump (double period, float depth, double rel, float bend = 0.35f, double shift = 0.0)
{
    Vol v (shift > 0.0 ? 1.0f : 1.0f - depth); // (with a shift the bar starts in the last pump's open part)
    for (double p = shift; p < barBeats - tiny; p += period)
    {
        if (p > 0.0)
            v.at (p, 1.0f - depth);
        v.to (std::min (p + rel * period, barBeats), 1.0f, bend);
    }
    return v.done();
}

// a volume swing between 1 and 1 − depth every period
Shape tremolo (double period, float depth)
{
    const auto n = (int) std::lround (barBeats / period);
    const auto len = barBeats / n;
    Vol v;
    for (int i = 0; i < n; ++i)
        v.to (i * len + len * 0.5, 1.0f - depth, 0.4f).to (i + 1 < n ? (i + 1) * len : barBeats, 1.0f, -0.4f);
    return v.s; // (the last point is the bar's end at full level)
}

// a rise from `floor` to full in every period (a reversed hit)
Shape swells (double period, float floor, float bend = -0.45f, double a = 0.0, double b = barBeats)
{
    Vol v (a > 0.0 ? 1.0f : floor);
    for (double p = a; p < b - tiny; p += period)
        v.at (p, floor).to (p + period, 1.0f, bend);
    if (b < barBeats)
        v.at (b, 1.0f);
    return v.done();
}

// a fade from y0 to y1 between a and b, full level outside
Shape fade (double a, double b, float y0, float y1, float bend = 0.0f)
{
    Vol v (a > 0.0 ? 1.0f : y0);
    if (a > 0.0)
        v.at (a, y0);
    v.to (b, y1, bend);
    if (b < barBeats - tiny)
        v.at (b, 1.0f);
    return v.done();
}

// silence between a and b
Shape mute (double a, double b) { return fade (a, b, 0.0f, 0.0f); }

// short soft-edged gates: open `open` of every period, edges `edge` of a period long
Shape softGate (double period, double open, double edge)
{
    Vol v (0.0f);
    for (double p = 0.0; p < barBeats - tiny; p += period)
        v.at (p, 0.0f).to (p + edge, 1.0f).to (p + open, 1.0f).to (p + open + edge, 0.0f);
    return v.done();
}

// fixed short dropouts (start, length in beats; depth 0 = silent)
Shape dropouts (std::initializer_list<std::pair<double, double>> where, float depth = 0.0f)
{
    Vol v;
    for (const auto& [x, len] : where)
        v.at (x, depth).at (x + len, 1.0f);
    return v.done();
}

struct Entry
{
    const char* name;
    Shape shape;
};

// what a shape needs before setPoints (which clamps without telling): levels in 0…1 (a delay of 0…8 beats), x from 0 and
// never going back, inside the bar, tensions in −1…1, at most maxEditPoints points (192d: the test sees the raw shapes)
std::vector<std::string>& shapeFaults()
{
    static std::vector<std::string> faults;
    return faults;
}

void checkShape (const char* bank, int kind, const Entry& e)
{
    const auto& pts = e.shape.pts;
    std::string why;
    if (pts.size() < 2 || pts.size() > (std::size_t) maxEditPoints)
        why = "points " + std::to_string (pts.size());
    else if (pts.front().x != 0.0 || pts.back().x != barBeats)
        why = "starts or ends off the bar";
    for (std::size_t i = 0; i < pts.size() && why.empty(); ++i)
    {
        const auto& p = pts[i];
        if (! (p.y >= 0.0f && p.y <= 1.0f))
            why = "level " + std::to_string (p.y) + " at " + std::to_string (p.x);
        else if (! (p.x >= 0.0 && p.x <= barBeats) || (i > 0 && p.x < pts[i - 1].x))
            why = "x " + std::to_string (p.x) + " out of order";
        else if (! (p.tension >= -1.0f && p.tension <= 1.0f))
            why = "tension";
    }
    if (! why.empty())
        shapeFaults().push_back (std::string (bank) + (kind == 0 ? " time " : " volume ") + e.name + ": " + why);
}

State makeBank (const char* bank, std::vector<Entry> time, std::vector<Entry> volume)
{
    for (int k = 0; k < 2; ++k)
        for (const auto& e : k == 0 ? time : volume)
            checkShape (bank, k, e);
    auto s = emptyState();
    s.version = 8;
    s.midiTrigger = true; // (as LYNX's factory bank: FL's presets read with "Trigger slots from MIDI notes" on)
    for (int k = 0; k < 2; ++k)
    {
        const auto& list = k == 0 ? time : volume;
        for (int i = 0; i < (int) list.size() && i + 1 < slotsPerKind; ++i)
            fill (s.slots[(std::size_t) (k * slotsPerKind + i + 1)], list[(std::size_t) i].name, list[(std::size_t) i].shape);
    }
    return s;
}

// ---- the banks --------------------------------------------------------------------------------------------------------
State stutters()
{
    std::vector<Entry> t {
        { "Stutter 1/2", repeatShape (0, 4, 1, 0.5) },
        { "Stutter 1/3", repeatShape (0, 4, 1, 1.0 / 3.0) },
        { "Stutter 1/4", repeatShape (0, 4, 1, 0.25) },
        { "Stutter 1/6", repeatShape (0, 4, 1, 1.0 / 6.0) },
        { "Stutter 1/8", repeatShape (0, 4, 1, 0.125) },
        { "Stutter 1/12", repeatShape (0, 4, 1, 1.0 / 12.0) },
        { "Stutter 1/16", repeatShape (0, 4, 1, 0.0625) },
        { "Stutter 1/24", repeatShape (0, 4, 1, 1.0 / 24.0) },
        { "Stutter 1/32", repeatShape (0, 4, 1, 0.03125) },
        { "Repeat 1/4 x2", repeatShape (0, 4, 0.5, 0.25) },
        { "Repeat 1/8 x4", repeatShape (0, 4, 0.5, 0.125) },
        { "Repeat 1/16 x4", repeatShape (0, 4, 0.25, 0.0625) },
        { "Doubles 1/16", repeatShape (0, 4, 0.125, 0.0625) },
        { "Repeat beat 1", repeatShape (0, 4, 4, 1) },
        { "Repeat 2 beats", repeatShape (0, 4, 4, 2) },
        { "Repeat beat 1+3", repeatShape (0, 4, 2, 1) },
        { "Beat 2 on 4", Tm().at (3, 2).done() },
        { "Beat 4: 1/8", repeatShape (3, 4, 1, 0.125) },
        { "Beat 4: 1/12", repeatShape (3, 4, 1, 1.0 / 12.0) },
        { "Beat 4: 1/16", repeatShape (3, 4, 1, 0.0625) },
        { "Beat 4: 1/32", repeatShape (3, 4, 1, 0.03125) },
        { "Beats 3-4: 1/8", repeatShape (2, 4, 1, 0.125) },
        { "Beats 3-4: 1/16", repeatShape (2, 4, 1, 0.0625) },
        { "Last 1/2: 1/16", repeatShape (3.5, 4, 0.5, 0.0625) },
        { "Last 1/2: 1/32", repeatShape (3.5, 4, 0.5, 0.03125) },
        { "Repeat 3-3-2", [] {
              Tm t; // groups of 3, 3 and 2 sixteenth notes, each playing the half bar's start again
              for (double h = 0.0; h < 4.0 - tiny; h += 2.0)
                  for (const auto at : { 0.0, 0.75, 1.5 })
                      t.at (h + at, at);
              return t.done();
          }() },
        { "Repeat 3-3-3-3-4", [] {
              Tm t;
              for (const auto at : { 0.75, 1.5, 2.25, 3.0 })
                  t.at (at, at);
              return t.done();
          }() },
        { "Echo on 2+4", Tm().at (1, 1).at (2, 0).at (3, 1).done() },
        { "Second half 1/8", repeatShape (2, 4, 0.5, 0.125) },
        { "Speed-up roll", [] {
              Tm t;
              buildRoll (t, 0, 4, { 0.5, 0.25, 0.125, 0.0625 });
              return t.done();
          }() },
        { "Slow-down roll", [] {
              Tm t;
              buildRoll (t, 0, 4, { 0.0625, 0.125, 0.25, 0.5 });
              return t.done();
          }() },
        { "Odd beats 1/8", [] {
              Tm t;
              repeat (t, 0, 1, 1, 0.125);
              repeat (t, 2, 3, 1, 0.125);
              return t.done();
          }() },
        { "Even beats 1/16", [] {
              Tm t;
              repeat (t, 1, 2, 1, 0.0625);
              repeat (t, 3, 4, 1, 0.0625);
              return t.done();
          }() },
        { "Buzz 1/64", repeatShape (0, 4, 1, 1.0 / 64.0) },
        { "Buzz beat 4", repeatShape (3, 4, 1, 1.0 / 64.0) },
    };
    std::vector<Entry> v {
        { "Gate 1/2", gate (0.5, 0.25) },
        { "Gate 1/3", gate (1.0 / 3.0, 1.0 / 6.0) },
        { "Gate 1/4", gate (0.25, 0.125) },
        { "Gate 1/6", gate (1.0 / 6.0, 1.0 / 12.0) },
        { "Gate 1/8", gate (0.125, 0.0625) },
        { "Gate 1/12", gate (1.0 / 12.0, 1.0 / 24.0) },
        { "Gate 1/16", gate (0.0625, 0.03125) },
        { "Gate 1/32", gate (0.03125, 0.015625) },
        { "Gate 1/4 short", gate (0.25, 0.0625) },
        { "Gate 1/4 long", gate (0.25, 0.1875) },
        { "Gate 1/8 short", gate (0.125, 0.03125) },
        { "Gate 1/8 long", gate (0.125, 0.09375) },
        { "Gate 1/16 short", gate (0.0625, 0.015625) },
        { "Beat 4: gate 1/8", gateIn (3, 4, 0.125, 0.0625) },
        { "Beat 4: gate 1/16", gateIn (3, 4, 0.0625, 0.03125) },
        { "Beat 4: gate 1/32", gateIn (3, 4, 0.03125, 0.015625) },
        { "Beats 3-4: 1/8", gateIn (2, 4, 0.125, 0.0625) },
        { "Beats 3-4: 1/16", gateIn (2, 4, 0.0625, 0.03125) },
        { "Last 1/2: 1/32", gateIn (3.5, 4, 0.03125, 0.015625) },
        { "Gate speed-up", gateRamp ({ 0.5, 0.25, 0.125, 0.0625 }) },
        { "Gate slow-down", gateRamp ({ 0.0625, 0.125, 0.25, 0.5 }) },
        { "Cut beats 2+4", steps ("1010") },
        { "Cut beats 1+3", steps ("0101") },
        { "Chop 3-3-2", steps ("1001001010010010") },
        { "Chop 3-3-3-3-4", steps ("1001001001001000") },
        { "Off-beat 1/8", gate (0.5, 0.25, 0.25) },
        { "Off-beat 1/16", gate (0.25, 0.125, 0.125) },
        { "Stabs 1/8", gate (1.0, 0.125) },
        { "Stabs 1/16", gate (0.5, 0.0625) },
        { "Odd beats 1/8", [] {
              Vol v; // beats 1 and 3 chopped in eighths of a beat, beats 2 and 4 open
              for (int b = 0; b < 4; ++b)
              {
                  if (b % 2 != 0)
                  {
                      v.at (b, 1.0f);
                      continue;
                  }
                  for (double p = b; p < b + 1.0 - tiny; p += 0.125)
                      v.at (p, 1.0f).at (p + 0.0625, 0.0f);
              }
              return v.done();
          }() },
        { "Triplet chop", steps ("110110110110") },
        { "Dotted chop", steps ("1001001001001001") },
        { "Buzz 1/48", gate (1.0 / 48.0, 1.0 / 96.0) },
        { "Gate 1/8 swing", [] {
              Vol v;
              for (double p = 0.0; p < 4.0 - tiny; p += 0.25)
                  v.at (p, 1.0f).at (p + 0.08, 0.0f).at (p + 0.1667, 1.0f).at (p + 0.21, 0.0f);
              return v.done();
          }() },
        { "Cut last 1/2", mute (3.5, 4) },
    };
    return makeBank ("Stutters", std::move (t), std::move (v));
}

State tapeAndVinyl()
{
    auto T = [] (auto&& draw) {
        Tm t;
        draw (t);
        return t.done();
    };
    std::vector<Entry> t {
        { "Stop 1/4 beat", T ([] (Tm& t) { stop (t, 3.75, 4); }) },
        { "Stop 1/2 beat", T ([] (Tm& t) { stop (t, 3.5, 4); }) },
        { "Stop 1 beat", T ([] (Tm& t) { stop (t, 3, 4); }) },
        { "Stop 2 beats", T ([] (Tm& t) { stop (t, 2, 4); }) },
        { "Stop 1 bar", T ([] (Tm& t) { stop (t, 0, 4); }) },
        { "Stop beats 2+4", T ([] (Tm& t) { stop (t, 1, 2); stop (t, 3, 4); }) },
        { "Stop every beat", T ([] (Tm& t) { for (int b = 0; b < 4; ++b) stop (t, b, b + 1); }) },
        { "Stop every 1/2", T ([] (Tm& t) { for (int h = 0; h < 8; ++h) stop (t, h * 0.5, h * 0.5 + 0.5); }) },
        { "Start 1/2 beat", T ([] (Tm& t) { start (t, 0, 0.5, false); }) },
        { "Start 1 beat", T ([] (Tm& t) { start (t, 0, 1, true); }) },
        { "Start 2 beats", T ([] (Tm& t) { start (t, 0, 2, true); }) },
        { "Start 1 bar", T ([] (Tm& t) { start (t, 0, 4, true); }) },
        { "Start every beat", T ([] (Tm& t) { for (int b = 0; b < 4; ++b) start (t, b, b + 1, false); }) },
        { "Stop and start", T ([] (Tm& t) { glide (t, 0, 2, 1.0, 0.0, false); glide (t, 2, 4, 0.0, 1.0, true, 1.0); }) },
        { "Brake 2 beats", T ([] (Tm& t) { glide (t, 2, 4, 1.0, 0.5); }) },
        { "Brake bar", T ([] (Tm& t) { glide (t, 0, 4, 1.0, 0.5); }) },
        { "Power down", T ([] (Tm& t) { glide (t, 2, 4, 1.0, 0.0); }) },
        { "Slow to half", T ([] (Tm& t) { glide (t, 0, 4, 1.0, 0.5); }) },
        { "Half to full", T ([] (Tm& t) { glide (t, 0, 4, 0.5, 1.0); }) },
        { "Half speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.5); }) },
        { "Half speed 2 beats", T ([] (Tm& t) { speedCells (t, 0, 4, 2, 0.5); }) },
        { "Half speed beat 4", T ([] (Tm& t) { speed (t, 3, 4, 0.5); }) },
        { "3/4 speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.75); }) },
        { "1/4 speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.25); }) },
        { "Wow slow", T ([] (Tm& t) { wobble (t, 0, 4, 2.0, 0.04); }) },
        { "Wow deep", T ([] (Tm& t) { wobble (t, 0, 4, 2.0, 0.1); }) },
        { "Warble", T ([] (Tm& t) { wobble (t, 0, 4, 1.0, 0.025); }) },
        { "Flutter", T ([] (Tm& t) { wobble (t, 0, 4, 0.125, 0.0025); }) },
        { "Wow and flutter", T ([] (Tm& t) { wobble (t, 0, 4, 2.0, 0.03, 0.002, 0.125); }) },
        { "Drunk tape", T ([] (Tm& t) { wobble (t, 0, 4, 4.0, 0.12, 0.03, 1.0 / 1.5); }) },
        { "Wobble 1/2 beat", T ([] (Tm& t) { wobble (t, 0, 4, 0.5, 0.012); }) },
        { "Spin back beat 4", T ([] (Tm& t) { t.at (3, 0).to (4, 4, 0.2f); }) },
        { "Rewind 2 beats", T ([] (Tm& t) { t.at (2, 0).to (4, 6, 0.2f); }) },
        { "Turntable off", T ([] (Tm& t) { glide (t, 1, 4, 1.0, 0.0); }) },
        { "Tape start late", T ([] (Tm& t) { start (t, 0, 1, false); start (t, 2, 3, false); }) },
    };
    std::vector<Entry> v {
        { "Fade out 1/2", fade (3.5, 4, 1.0f, 0.0f) },
        { "Fade out 1 beat", fade (3, 4, 1.0f, 0.0f) },
        { "Fade out 2 beats", fade (2, 4, 1.0f, 0.0f) },
        { "Fade out bar", fade (0, 4, 1.0f, 0.0f) },
        { "Curve out 1/2", fade (3.5, 4, 1.0f, 0.0f, 0.5f) },
        { "Curve out 1 beat", fade (3, 4, 1.0f, 0.0f, 0.5f) },
        { "Curve out 2 beats", fade (2, 4, 1.0f, 0.0f, 0.5f) },
        { "Curve out bar", fade (0, 4, 1.0f, 0.0f, 0.5f) },
        { "Fade in 1/2", fade (0, 0.5, 0.0f, 1.0f) },
        { "Fade in 1 beat", fade (0, 1, 0.0f, 1.0f) },
        { "Fade in 2 beats", fade (0, 2, 0.0f, 1.0f) },
        { "Fade in bar", fade (0, 4, 0.0f, 1.0f) },
        { "Curve in 1/2", fade (0, 0.5, 0.0f, 1.0f, -0.5f) },
        { "Curve in 1 beat", fade (0, 1, 0.0f, 1.0f, -0.5f) },
        { "Curve in 2 beats", fade (0, 2, 0.0f, 1.0f, -0.5f) },
        { "Curve in bar", fade (0, 4, 0.0f, 1.0f, -0.5f) },
        { "Swell 1/4", swells (0.25, 0.0f) },
        { "Swell 1/2", swells (0.5, 0.0f) },
        { "Swell 1 beat", swells (1.0, 0.0f) },
        { "Swell 2 beats", swells (2.0, 0.0f) },
        { "Dip beat 2", fade (1, 2, 0.2f, 1.0f, -0.3f) },
        { "Dip beat 4", fade (3, 4, 0.2f, 1.0f, -0.3f) },
        { "Dip mid-bar", Vol().to (2, 0.15f).to (4, 1.0f).done() },
        { "Dip every beat", swells (1.0, 0.5f, -0.3f) },
        { "Soft gate 1/2", softGate (0.5, 0.3, 0.05) },
        { "Soft gate 1/4", softGate (0.25, 0.15, 0.03) },
        { "Soft gate 1/8", softGate (0.125, 0.07, 0.015) },
        { "Tremolo 2 beats", tremolo (2.0, 0.5f) },
        { "Tremolo 1 beat", tremolo (1.0, 0.5f) },
        { "Tremolo 1/2", tremolo (0.5, 0.5f) },
        { "Tremolo 1/4", tremolo (0.25, 0.5f) },
        { "Mute beat 4", mute (3, 4) },
        { "Mute last 1/2", mute (3.5, 4) },
        { "Mute last 1/4", mute (3.75, 4) },
        { "Fade out and in", Vol().to (2, 0.0f, 0.3f).to (4, 1.0f, -0.3f).done() },
    };
    return makeBank ("Tape and vinyl", std::move (t), std::move (v));
}

State reverseAndScratch()
{
    auto T = [] (auto&& draw) {
        Tm t;
        draw (t);
        return t.done();
    };
    std::vector<Entry> t {
        { "Reverse 1/8", T ([] (Tm& t) { reverseCells (t, 0, 4, 0.125); }) },
        { "Reverse 1/4", T ([] (Tm& t) { reverseCells (t, 0, 4, 0.25); }) },
        { "Reverse 1/2", T ([] (Tm& t) { reverseCells (t, 0, 4, 0.5); }) },
        { "Reverse 1 beat", T ([] (Tm& t) { reverseCells (t, 0, 4, 1); }) },
        { "Reverse 2 beats", T ([] (Tm& t) { reverseCells (t, 0, 4, 2); }) },
        { "Reverse bar", T ([] (Tm& t) { reverseCells (t, 0, 4, 4); }) },
        { "Reverse beat 4", T ([] (Tm& t) { reverseCells (t, 3, 4, 1); }) },
        { "Reverse 2+4", T ([] (Tm& t) { reverseCells (t, 1, 2, 1); reverseCells (t, 3, 4, 1); }) },
        { "Reverse last 1/2", T ([] (Tm& t) { reverseCells (t, 3.5, 4, 0.5); }) },
        { "Reverse last 1/4", T ([] (Tm& t) { reverseCells (t, 3.75, 4, 0.25); }) },
        { "Beat 4: rev 1/8", T ([] (Tm& t) { reverseCells (t, 3, 4, 0.125); }) },
        { "Reverse off-beats", T ([] (Tm& t) { for (double p = 0.5; p < 4.0; p += 1.0) reverseCells (t, p, p + 0.5, 0.5); }) },
        { "Reverse 1/4 alt", T ([] (Tm& t) { for (double p = 0.25; p < 4.0; p += 0.5) reverseCells (t, p, p + 0.25, 0.25); }) },
        { "Reverse slow", T ([] (Tm& t) { reverseCells (t, 0, 4, 1, 0.5); }) },
        { "Reverse fast b4", T ([] (Tm& t) { reverseCells (t, 3, 4, 1, 3.0); }) },
        { "Back and forth 1", T ([] (Tm& t) { scratch (t, 0, 4, 1, 1.0); }) },
        { "Baby scratch 1/2", T ([] (Tm& t) { scratch (t, 0, 4, 0.5, 1.0); }) },
        { "Baby scratch 1/4", T ([] (Tm& t) { scratch (t, 0, 4, 0.25, 1.0); }) },
        { "Baby scratch 1/8", T ([] (Tm& t) { scratch (t, 0, 4, 0.125, 1.0); }) },
        { "Scratch beat 4", T ([] (Tm& t) { scratch (t, 3, 4, 0.25, 1.0); }) },
        { "Scratch 2+4", T ([] (Tm& t) { scratch (t, 1, 2, 0.5, 1.0); scratch (t, 3, 4, 0.5, 1.0); }) },
        { "Drag", T ([] (Tm& t) { scratch (t, 0, 4, 1, 0.5, 0.0f); }) },
        { "Drag 1/2", T ([] (Tm& t) { scratch (t, 0, 4, 0.5, 0.5, 0.0f); }) },
        { "Scribble", T ([] (Tm& t) { scratch (t, 0, 4, 0.0625, 0.5, 0.0f); }) },
        { "Scribble beat 4", T ([] (Tm& t) { scratch (t, 3, 4, 0.0625, 0.5, 0.0f); }) },
        { "Chirp", T ([] (Tm& t) { for (double p = 0; p < 4.0; p += 0.5) t.at (p, 0).to (p + 0.125, 0.25).to (p + 0.25, 0.0).at (p + 0.5, 0); }) },
        { "Tear", T ([] (Tm& t) { for (double p = 0; p < 4.0; p += 1.0) t.at (p, 0).to (p + 0.25, 0.5).to (p + 0.375, 0.5).to (p + 0.5, 1.0).to (p + 1.0, 0.0); }) },
        { "Scratch 3-3-2", T ([] (Tm& t) { for (double h = 0; h < 4.0; h += 2.0) { scratch (t, h, h + 0.75, 0.75, 1.0); scratch (t, h + 0.75, h + 1.5, 0.75, 1.0); scratch (t, h + 1.5, h + 2.0, 0.5, 1.0); } }) },
        { "Spin back beat 4", T ([] (Tm& t) { t.at (3, 0).to (4, 4, 0.2f); }) },
        { "Spin back 1/2", T ([] (Tm& t) { t.at (3.5, 0).to (4, 2.5, 0.2f); }) },
        { "Rewind 2 beats", T ([] (Tm& t) { t.at (2, 0).to (4, 6, 0.2f); }) },
        { "Forward-back 1/2", T ([] (Tm& t) { for (double p = 0; p < 4.0; p += 1.0) reverseCells (t, p + 0.5, p + 1.0, 0.5); }) },
        { "Rev and repeat", T ([] (Tm& t) { reverseCells (t, 2, 3, 1); t.at (3, 2); }) },
        { "Reverse 1/8 b2+4", T ([] (Tm& t) { reverseCells (t, 1, 2, 0.125); reverseCells (t, 3, 4, 0.125); }) },
        { "Back-spin bar", T ([] (Tm& t) { t.at (0, 0).to (4, 8, 0.35f); }) },
    };
    std::vector<Entry> v {
        { "Transform 1/8", gate (0.125, 0.0625) },
        { "Transform 1/16", gate (0.0625, 0.03125) },
        { "Transform 1/32", gate (0.03125, 0.015625) },
        { "Transform 1/4", gate (0.25, 0.125) },
        { "Transform beat 4", gateIn (3, 4, 0.0625, 0.03125) },
        { "Flare", [] {
              Vol v;
              for (double p = 0; p < 4.0 - tiny; p += 0.5)
                  v.at (p, 1.0f).at (p + 0.15, 0.0f).at (p + 0.2, 1.0f).at (p + 0.35, 0.0f).at (p + 0.4, 1.0f);
              return v.done();
          }() },
        { "Crab", [] {
              Vol v;
              for (double p = 0; p < 4.0 - tiny; p += 1.0)
              {
                  for (int k = 0; k < 4; ++k)
                      v.at (p + k * 0.0625, 1.0f).at (p + k * 0.0625 + 0.03125, 0.0f);
                  v.at (p + 0.25, 1.0f);
              }
              return v.done();
          }() },
        { "Orbit", steps ("1101110111011101") },
        { "Chirp cut", [] {
              Vol v;
              for (double p = 0; p < 4.0 - tiny; p += 0.5)
                  v.at (p, 1.0f).to (p + 0.25, 0.0f, 0.4f).at (p + 0.5, 1.0f);
              return v.done();
          }() },
        { "Rev swell 1/4", swells (0.25, 0.0f) },
        { "Rev swell 1/2", swells (0.5, 0.0f) },
        { "Rev swell 1 beat", swells (1.0, 0.0f) },
        { "Rev swell 2 beats", swells (2.0, 0.0f) },
        { "Rev swell bar", swells (4.0, 0.0f) },
        { "Rev swell beat 4", swells (1.0, 0.0f, -0.45f, 3.0, 4.0) },
        { "Rev swell 2+4", [] {
              Vol v;
              v.at (1, 0.0f).to (2, 1.0f, -0.45f).at (3, 0.0f).to (4, 1.0f, -0.45f);
              return v.done();
          }() },
        { "Cuts 1/8 + 1/16", steps ("1010101011011011") },
        { "Cuts beat 4", steps ("1111111111110101") },
        { "Cut 2nd half", steps ("1110111011101110") },
        { "Cut 1st 1/16", steps ("0111011101110111") },
        { "Stab 1/16", gate (1.0, 0.0625) },
        { "Stab 1/8 off", gate (1.0, 0.125, 0.5) },
        { "Cut 3-3-2", steps ("1011011010110110") },
        { "Scratch gate", steps ("11011010110110101101101011011010") },
        { "Hits 1+3 only", gate (2.0, 0.5) },
        { "Hits 2+4 only", gate (2.0, 0.5, 1.0) },
        { "Fade out beat 4", fade (3, 4, 1.0f, 0.0f) },
        { "Fade in beat 1", fade (0, 1, 0.0f, 1.0f) },
        { "Duck beat 4", fade (3, 4, 0.3f, 1.0f, -0.3f) },
        { "Gate 1/12", gate (1.0 / 12.0, 1.0 / 24.0) },
        { "Gate 1/6", gate (1.0 / 6.0, 1.0 / 12.0) },
        { "Mute last 1/4", mute (3.75, 4) },
        { "Mute beat 4", mute (3, 4) },
        { "Mute 2+4", steps ("1010") },
        { "Tremolo 1/8", tremolo (0.125, 0.8f) },
    };
    return makeBank ("Reverse and scratch", std::move (t), std::move (v));
}

State groovesAndGates()
{
    static const double looseA[16] { 0, 0.008, 0.004, 0.012, 0, 0.01, 0.002, 0.014, 0, 0.006, 0.004, 0.012, 0, 0.012, 0.003, 0.01 };
    static const double looseB[16] { 0, 0.02, 0.01, 0.025, 0.005, 0.018, 0.008, 0.03, 0, 0.022, 0.012, 0.028, 0.004, 0.02, 0.01, 0.03 };
    static const double layBack[16] { 0, 0, 0, 0, 0.03, 0.03, 0.03, 0.03, 0, 0, 0, 0, 0.03, 0.03, 0.03, 0.03 };
    std::vector<Entry> t {
        { "Swing 1/8 10%", swing (0.5, 0.1) },
        { "Swing 1/8 20%", swing (0.5, 0.2) },
        { "Swing 1/8 33%", swing (0.5, 1.0 / 3.0) },
        { "Swing 1/8 50%", swing (0.5, 0.5) },
        { "Swing 1/16 10%", swing (0.25, 0.1) },
        { "Swing 1/16 20%", swing (0.25, 0.2) },
        { "Swing 1/16 33%", swing (0.25, 1.0 / 3.0) },
        { "Swing 1/16 50%", swing (0.25, 0.5) },
        { "Laid-back 2+4", loose (layBack) },
        { "Late snare 1/32", Tm().at (1, 0.125).at (2, 0).at (3, 0.125).done() },
        { "Drag beat 4", Tm().at (3, 0.0625).done() },
        { "Loose hands", loose (looseA) },
        { "Sloppy hands", loose (looseB) },
        { "Half time", [] {
              Tm t;
              speedCells (t, 0, 4, 2, 0.5);
              return t.done();
          }() },
        { "Echo 1/8", swing (0.5, 1.0) },
        { "Echo 1/4", swing (1.0, 1.0) },
        { "Juggle 1-2-1-2", juggle ("01014545", 0.5) },
        { "Juggle 1-1-3-3", juggle ("00224466", 0.5) },
        { "Juggle 1-2-3-1", juggle ("01204560", 0.5) },
        { "Juggle 1-2-2-4", juggle ("01114567", 0.5) },
        { "Juggle hold 1", juggle ("01010101", 0.5) },
        { "Juggle end", juggle ("01234545", 0.5) },
        { "Juggle 3-3-2", juggle ("01201267", 0.5) },
        { "Juggle 1/4 A", juggle ("0101454589898d8d", 0.25) },
        { "Juggle 1/4 B", juggle ("0120456089a0cde0", 0.25) },
        { "Juggle 1/4 C", juggle ("0011445588cc8ccf", 0.25) },
        { "Juggle 1/4 D", juggle ("012301230123cdef", 0.25) },
        { "Juggle 1/4 E", juggle ("0000444488889999", 0.25) },
        { "Juggle 1/8", juggle ("0101010189898989ghghghghopqrstuv", 0.125) }, // (beats 1-3 rock on their first two eighths)
        { "Beat 2 twice", juggle ("0112", 1.0) },
        { "Beat 3 twice", juggle ("0122", 1.0) },
        { "Beat 4 half x2", juggle ("01234565", 0.5) },
        { "Swing 1/8 66%", swing (0.5, 2.0 / 3.0) },
        { "Swing 1/16 66%", swing (0.25, 2.0 / 3.0) },
        { "Push-pull", [] {
              Tm t; // every second half beat a little late
              for (int i = 1; i < 8; i += 2)
                  t.at (i * 0.5, 0.04).at (i * 0.5 + 0.5, 0.0);
              return t.done();
          }() },
    };
    std::vector<Entry> v {
        { "Trance 1", steps ("1101101101101011") },
        { "Trance 2", steps ("1011011010110110") },
        { "Trance 3", steps ("1110111011101010") },
        { "Trance 4", steps ("1101011011010110") },
        { "Trance 5", steps ("1011101110111010") },
        { "Trance 6", steps ("1100110011001101") },
        { "Trance 7", steps ("1111011011110110") },
        { "Trance 8", steps ("1010111010101110") },
        { "Trance 9", steps ("10110110101101101011011010110111") },
        { "Trance 10", steps ("11011011011011011101101101101010") },
        { "Trance 11", steps ("1001101110011011") },
        { "Trance 12", steps ("1110110111101101") },
        { "Euclid 3/8", euclid (3, 8) },
        { "Euclid 5/8", euclid (5, 8) },
        { "Euclid 3/16", euclid (3, 16) },
        { "Euclid 5/16", euclid (5, 16) },
        { "Euclid 7/16", euclid (7, 16) },
        { "Euclid 9/16", euclid (9, 16) },
        { "Euclid 11/16", euclid (11, 16) },
        { "Euclid 13/16", euclid (13, 16) },
        { "Son clave 3-2", steps ("1001001000101000") },
        { "Son clave 2-3", steps ("0010100010010010") },
        { "Rumba clave", steps ("1001000100101000") },
        { "Tresillo", steps ("1001001010010010") },
        { "Bossa", steps ("1001001000100100") },
        { "Shiko", steps ("1000101000101000") },
        { "Off-beat 1/8", gate (0.5, 0.25, 0.25) },
        { "Off-beat 1/16", gate (0.25, 0.125, 0.125) },
        { "2+4 only", gate (2.0, 1.0, 1.0) },
        { "Gallop", steps ("1011101110111011") },
        { "Reverse gallop", steps ("1101110111011101") },
        { "Skip 1/16", steps ("1011101011101010") },
        { "Pulse 1/8 short", gate (0.5, 0.0625) },
        { "Pulse 1/4 short", gate (1.0, 0.125) },
        { "Gate 7/8", steps ("11111110") },
    };
    return makeBank ("Grooves and gates", std::move (t), std::move (v));
}

State pumpsAndHalfTime()
{
    auto T = [] (auto&& draw) {
        Tm t;
        draw (t);
        return t.done();
    };
    std::vector<Entry> t {
        { "Half speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.5); }) },
        { "Half 2 beats", T ([] (Tm& t) { speedCells (t, 0, 4, 2, 0.5); }) },
        { "Half 1 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 1, 0.5); }) },
        { "Half 1/2 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 0.5, 0.5); }) },
        { "Half beat 4", T ([] (Tm& t) { speed (t, 3, 4, 0.5); }) },
        { "Half beats 3-4", T ([] (Tm& t) { speed (t, 2, 4, 0.5); }) },
        { "Half beats 2+4", T ([] (Tm& t) { speed (t, 1, 2, 0.5); speed (t, 3, 4, 0.5); }) },
        { "1/4 speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.25); }) },
        { "1/4 speed 2 beats", T ([] (Tm& t) { speedCells (t, 0, 4, 2, 0.25); }) },
        { "1/4 speed 1 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 1, 0.25); }) },
        { "3/4 speed bar", T ([] (Tm& t) { speed (t, 0, 4, 0.75); }) },
        { "3/4 speed 2 beats", T ([] (Tm& t) { speedCells (t, 0, 4, 2, 0.75); }) },
        { "2/3 speed bar", T ([] (Tm& t) { speed (t, 0, 4, 2.0 / 3.0); }) },
        { "2/3 speed 1 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 1, 2.0 / 3.0); }) },
        { "Slow-mo beat 4", T ([] (Tm& t) { speed (t, 3, 4, 0.25); }) },
        { "Ramp down bar", T ([] (Tm& t) { glide (t, 0, 4, 1.0, 0.5); }) },
        { "Ramp down 2 beats", T ([] (Tm& t) { glide (t, 0, 2, 1.0, 0.5); glide (t, 2, 4, 1.0, 0.5); }) },
        { "Ramp up bar", T ([] (Tm& t) { glide (t, 0, 4, 0.5, 1.0); }) },
        { "Ramp up 2 beats", T ([] (Tm& t) { glide (t, 0, 2, 0.5, 1.0); glide (t, 2, 4, 0.5, 1.0); }) },
        { "Late 1/2 beat", T ([] (Tm& t) { t.at (0, 0.5); }) },
        { "Late 1 beat", T ([] (Tm& t) { t.at (0, 1.0); }) },
        { "Late 2 beats", T ([] (Tm& t) { t.at (0, 2.0); }) },
        { "Echo bar", T ([] (Tm& t) { t.at (0, 4.0); }) },
        { "Half + catch-up", T ([] (Tm& t) { t.at (0, 0).to (2, 1.0).to (4, 0.0); }) },
        { "Lazy 1/2", T ([] (Tm& t) { for (double p = 0; p < 4.0; p += 1.0) t.at (p, 0).to (p + 0.5, 0.25).to (p + 1.0, 0.0); }) },
        { "Lazy beat", T ([] (Tm& t) { for (double p = 0; p < 4.0; p += 2.0) t.at (p, 0).to (p + 1.0, 0.5).to (p + 2.0, 0.0); }) },
        { "Half 1/4 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 0.25, 0.5); }) },
        { "Half 1/8 beat", T ([] (Tm& t) { speedCells (t, 0, 4, 0.125, 0.5); }) },
        { "Half off-beats", T ([] (Tm& t) { for (double p = 0.5; p < 4.0; p += 1.0) speed (t, p, p + 0.5, 0.5); }) },
        { "Half 3-3-2", T ([] (Tm& t) { for (double h = 0; h < 4.0; h += 2.0) { speed (t, h, h + 0.75, 0.5); speed (t, h + 0.75, h + 1.5, 0.5); speed (t, h + 1.5, h + 2.0, 0.5); } }) },
        { "Swing pump", swing (0.5, 0.25) },
        { "Wobble beat", T ([] (Tm& t) { wobble (t, 0, 4, 1.0, 0.03); }) },
        { "Wobble 1/2", T ([] (Tm& t) { wobble (t, 0, 4, 0.5, 0.015); }) },
        { "Half last 1/2", T ([] (Tm& t) { speed (t, 3.5, 4, 0.5); }) },
        { "Quarter last 1/2", T ([] (Tm& t) { speed (t, 3.5, 4, 0.25); }) },
    };
    std::vector<Entry> v {
        { "Pump 2 beats", pump (2.0, 1.0f, 0.5) },
        { "Pump 1 beat", pump (1.0, 1.0f, 0.75) },
        { "Pump 1/2", pump (0.5, 1.0f, 0.75) },
        { "Pump 1/4", pump (0.25, 1.0f, 0.75) },
        { "Pump 1 beat fast", pump (1.0, 1.0f, 0.3, 0.45f) },
        { "Pump 1/2 fast", pump (0.5, 1.0f, 0.3, 0.45f) },
        { "Pump 1 beat slow", pump (1.0, 1.0f, 0.95, 0.2f) },
        { "Pump 1/2 slow", pump (0.5, 1.0f, 0.95, 0.2f) },
        { "Pump 1 beat 75%", pump (1.0, 0.75f, 0.7) },
        { "Pump 1 beat 50%", pump (1.0, 0.5f, 0.7) },
        { "Pump 1 beat 25%", pump (1.0, 0.25f, 0.7) },
        { "Pump 1/2 75%", pump (0.5, 0.75f, 0.7) },
        { "Pump 1/2 50%", pump (0.5, 0.5f, 0.7) },
        { "Pump 1/2 25%", pump (0.5, 0.25f, 0.7) },
        { "Pump 2 beats 50%", pump (2.0, 0.5f, 0.5) },
        { "Pump 1/4 50%", pump (0.25, 0.5f, 0.75) },
        { "Pump off-beat", pump (1.0, 1.0f, 0.75, 0.35f, 0.5) },
        { "Pump off-beat 1/2", pump (0.5, 1.0f, 0.75, 0.35f, 0.25) },
        { "Pump off-beat 50%", pump (1.0, 0.5f, 0.75, 0.35f, 0.5) },
        { "Pump triplet", pump (1.0 / 3.0, 1.0f, 0.75) },
        { "Pump dotted", [] {
              Vol v (0.0f); // pumps at 0, 3/4, 1.5, 2.25, 3, 3.5 (a dotted pattern that lines up with the bar)
              for (const auto [p, len] : { std::pair { 0.0, 0.75 }, std::pair { 0.75, 0.75 }, std::pair { 1.5, 0.75 }, std::pair { 2.25, 0.75 }, std::pair { 3.0, 0.5 }, std::pair { 3.5, 0.5 } })
                  (p > 0.0 ? v.at (p, 0.0f) : v).to (p + len * 0.75, 1.0f, 0.35f);
              return v.done();
          }() },
        { "Pump 3-3-2", [] {
              Vol v (0.0f);
              for (double h = 0; h < 4.0; h += 2.0)
                  for (const auto [p, len] : { std::pair { 0.0, 0.75 }, std::pair { 0.75, 0.75 }, std::pair { 1.5, 0.5 } })
                      (h + p > 0.0 ? v.at (h + p, 0.0f) : v).to (h + p + len * 0.75, 1.0f, 0.35f);
              return v.done();
          }() },
        { "Duck beat 1", fade (0, 1.5, 0.0f, 1.0f, 0.3f) },
        { "Duck 1+3", pump (2.0, 1.0f, 0.6) },
        { "Duck 2+4", pump (2.0, 1.0f, 0.6, 0.35f, 1.0) },
        { "Kick + snare duck", [] {
              Vol v (0.0f);
              for (const auto [p, depth] : { std::pair { 0.0, 1.0f }, std::pair { 1.0, 0.5f }, std::pair { 2.0, 1.0f }, std::pair { 3.0, 0.5f } })
                  v.at (p, 1.0f - depth).to (p + 0.7, 1.0f, 0.35f);
              return v.done();
          }() },
        { "Pump linear 1", pump (1.0, 1.0f, 0.75, 0.0f) },
        { "Pump linear 1/2", pump (0.5, 1.0f, 0.75, 0.0f) },
        { "Pump curve 1", pump (1.0, 1.0f, 0.75, 0.6f) },
        { "Pump curve 1/2", pump (0.5, 1.0f, 0.75, 0.6f) },
        { "Breathing", pump (2.0, 0.6f, 0.9, 0.1f) },
        { "Pump 1/8", pump (0.125, 0.6f, 0.75) },
        { "Pump b4 1/4", [] {
              Vol v;
              for (double p = 3.0; p < 4.0 - tiny; p += 0.25)
                  v.at (p, 0.0f).to (p + 0.2, 1.0f, 0.35f);
              return v.done();
          }() },
        { "Pump 1 + gate b4", [] {
              Vol v (0.0f);
              for (double p = 0; p < 3.0; p += 1.0)
                  v.at (p, 0.0f).to (p + 0.75, 1.0f, 0.35f);
              for (double p = 3.0; p < 4.0 - tiny; p += 0.125)
                  v.at (p, 1.0f).at (p + 0.0625, 0.0f);
              return v.done();
          }() },
        { "Pump 2 + swell", [] {
              Vol v (0.0f);
              v.to (1.5, 1.0f, 0.35f).at (2.0, 0.0f).to (4.0, 1.0f, -0.45f);
              return v.done();
          }() },
    };
    return makeBank ("Pumps and half time", std::move (t), std::move (v));
}

State pitchAndLoFi()
{
    auto T = [] (auto&& draw) {
        Tm t;
        draw (t);
        return t.done();
    };
    const auto st = [] (double semitones) { return std::pow (2.0, semitones / 12.0); };
    // a vibrato of ±cents at a period in beats: the delay swing that bends the pitch by that much
    const auto vib = [] (double cents, double period) { return (std::pow (2.0, cents / 1200.0) - 1.0) * period / 3.141592653589793; };
    std::vector<Entry> t {
        { "Octave down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-12)); }) },
        { "Octave up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (12)); }) },
        { "Fifth down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-7)); }) },
        { "Fifth up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (7)); }) },
        { "Fourth down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-5)); }) },
        { "Fourth up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (5)); }) },
        { "Minor 3rd down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-3)); }) },
        { "Minor 3rd up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (3)); }) },
        { "Tone down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-2)); }) },
        { "Tone up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (2)); }) },
        { "Semitone down", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (-1)); }) },
        { "Semitone up", T ([&] (Tm& t) { grains (t, 0, 4, 0.125, st (1)); }) },
        { "Octave down fine", T ([&] (Tm& t) { grains (t, 0, 4, 0.0625, st (-12)); }) },
        { "Octave up fine", T ([&] (Tm& t) { grains (t, 0, 4, 0.0625, st (12)); }) },
        { "Detune", T ([&] (Tm& t) { grains (t, 0, 4, 0.25, st (-0.15)); }) },
        { "Octave down b4", T ([&] (Tm& t) { grains (t, 3, 4, 0.125, st (-12)); }) },
        { "Octave up b4", T ([&] (Tm& t) { grains (t, 3, 4, 0.125, st (12)); }) },
        { "Arp 0-12", T ([&] (Tm& t) { for (double p = 0.5; p < 4.0; p += 1.0) grains (t, p, p + 0.5, 0.125, st (12)); }) },
        { "Arp 0-7-12", T ([&] (Tm& t) {
              for (double p = 0; p < 4.0; p += 1.5)
              {
                  grains (t, p + 0.5, std::min (p + 1.0, 4.0), 0.125, st (7));
                  if (p + 1.0 < 4.0)
                      grains (t, p + 1.0, std::min (p + 1.5, 4.0), 0.125, st (12));
              }
          }) },
        { "Arp 0-5-7", T ([&] (Tm& t) {
              for (double p = 0; p < 4.0; p += 1.5)
              {
                  grains (t, p + 0.5, std::min (p + 1.0, 4.0), 0.125, st (5));
                  if (p + 1.0 < 4.0)
                      grains (t, p + 1.0, std::min (p + 1.5, 4.0), 0.125, st (7));
              }
          }) },
        { "Arp 0 -12", T ([&] (Tm& t) { for (double p = 0.5; p < 4.0; p += 1.0) grains (t, p, p + 0.5, 0.125, st (-12)); }) },
        { "Trill 0-2", T ([&] (Tm& t) { for (double p = 0.125; p < 4.0; p += 0.25) grains (t, p, p + 0.125, 0.125, st (2)); }) },
        { "Vibrato light", T ([&] (Tm& t) { wobble (t, 0, 4, 0.5, 2.0 * vib (15, 0.5)); }) },
        { "Vibrato", T ([&] (Tm& t) { wobble (t, 0, 4, 0.5, 2.0 * vib (35, 0.5)); }) },
        { "Vibrato deep", T ([&] (Tm& t) { wobble (t, 0, 4, 0.5, 2.0 * vib (80, 0.5)); }) },
        { "Vibrato fast", T ([&] (Tm& t) { wobble (t, 0, 4, 0.25, 2.0 * vib (35, 0.25)); }) },
        { "Vibrato slow", T ([&] (Tm& t) { wobble (t, 0, 4, 1.0, 2.0 * vib (35, 1.0)); }) },
        { "Vibrato late", T ([&] (Tm& t) { wobble (t, 2, 4, 0.5, 2.0 * vib (35, 0.5)); }) },
        { "Wow", T ([] (Tm& t) { wobble (t, 0, 4, 2.0, 0.05); }) },
        { "Flutter", T ([] (Tm& t) { wobble (t, 0, 4, 0.125, 0.003); }) },
        { "Warped record", T ([] (Tm& t) { wobble (t, 0, 4, 4.0, 0.08, 0.004, 0.25); }) },
        { "Pitch drop b4", T ([] (Tm& t) { glide (t, 3, 4, 1.0, 0.25); }) },
        { "Dive bar", T ([] (Tm& t) { glide (t, 0, 4, 1.0, 0.2); }) },
        { "Chorus", T ([] (Tm& t) { wobble (t, 0, 4, 1.0 / 3.0, 0.01); }) },
        { "Seasick", T ([] (Tm& t) { wobble (t, 0, 4, 1.0, 0.06, 0.01, 0.25); }) },
    };
    std::vector<Entry> v {
        { "Tremolo 2 beats", tremolo (2.0, 0.5f) },
        { "Tremolo 1 beat", tremolo (1.0, 0.5f) },
        { "Tremolo 1/2", tremolo (0.5, 0.5f) },
        { "Tremolo 1/4", tremolo (0.25, 0.5f) },
        { "Tremolo 1/8", tremolo (0.125, 0.5f) },
        { "Tremolo 1/16", tremolo (0.0625, 0.5f) },
        { "Deep trem 2 beats", tremolo (2.0, 1.0f) },
        { "Deep trem 1 beat", tremolo (1.0, 1.0f) },
        { "Deep trem 1/2", tremolo (0.5, 1.0f) },
        { "Deep trem 1/4", tremolo (0.25, 1.0f) },
        { "Deep trem 1/8", tremolo (0.125, 1.0f) },
        { "Deep trem 1/16", tremolo (0.0625, 1.0f) },
        { "Trem triplet", tremolo (1.0 / 3.0, 0.7f) },
        { "Trem 1/6", tremolo (1.0 / 6.0, 0.7f) },
        { "Buzz 1/32", gate (0.03125, 0.015625) },
        { "Buzz 1/48", gate (1.0 / 48.0, 1.0 / 96.0) },
        { "Ring 1/48", tremolo (1.0 / 48.0, 1.0f) },
        { "Dropouts A", dropouts ({ { 0.6, 0.05 }, { 1.7, 0.03 }, { 2.4, 0.08 }, { 3.55, 0.04 } }) },
        { "Dropouts B", dropouts ({ { 0.3, 0.02 }, { 0.9, 0.06 }, { 1.4, 0.03 }, { 2.1, 0.02 }, { 2.8, 0.07 }, { 3.3, 0.03 }, { 3.8, 0.05 } }) },
        { "Dropouts soft", dropouts ({ { 0.5, 0.1 }, { 1.6, 0.06 }, { 2.7, 0.12 }, { 3.4, 0.05 } }, 0.4f) },
        { "Vinyl dips", dropouts ({ { 0.0, 0.03 }, { 2.0, 0.03 } }, 0.6f) },
        { "Old radio", tremolo (0.03125, 0.3f) },
        { "Fade bar", fade (0, 4, 1.0f, 0.3f) },
        { "Rise bar", fade (0, 4, 0.3f, 1.0f) },
        { "Level 75%", Vol (0.75f).done() },
        { "Level 50%", Vol (0.5f).done() },
        { "Level 25%", Vol (0.25f).done() },
        { "Gate 1/4 soft", softGate (0.25, 0.15, 0.04) },
        { "Gate 1/8 soft", softGate (0.125, 0.08, 0.02) },
        { "Gate 1/16 soft", softGate (0.0625, 0.04, 0.01) },
        { "Swell 1/2", swells (0.5, 0.2f) },
        { "Swell 1 beat", swells (1.0, 0.2f) },
        { "Swell 2 beats", swells (2.0, 0.2f) },
        { "Wobble level", tremolo (2.0 / 3.0, 0.3f) },
        { "Stutter level", steps ("1111111111110110") },
    };
    return makeBank ("Pitch and lo-fi", std::move (t), std::move (v));
}

State buildUps()
{
    auto T = [] (auto&& draw) {
        Tm t;
        draw (t);
        return t.done();
    };
    std::vector<Entry> t {
        { "Roll bar", T ([] (Tm& t) { buildRoll (t, 0, 4, { 0.5, 0.25, 0.125, 0.0625 }); }) },
        { "Roll 2 beats", T ([] (Tm& t) { buildRoll (t, 2, 4, { 0.25, 0.125, 0.0625, 0.03125 }); }) },
        { "Roll beat 4", T ([] (Tm& t) { buildRoll (t, 3, 4, { 0.125, 0.0625, 0.03125, 0.03125 }); }) },
        { "Roll fast bar", T ([] (Tm& t) { buildRoll (t, 0, 4, { 0.25, 0.125, 0.0625, 0.03125 }); }) },
        { "Roll triplets", T ([] (Tm& t) { buildRoll (t, 0, 4, { 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0, 1.0 / 24.0 }); }) },
        { "Hit roll 1/4", T ([] (Tm& t) { hitRoll (t, 0, 4, 0.25); }) },
        { "Hit roll 1/8", T ([] (Tm& t) { hitRoll (t, 0, 4, 0.125); }) },
        { "Hit roll 1/16", T ([] (Tm& t) { hitRoll (t, 0, 4, 0.0625); }) },
        { "Hit roll 1/32", T ([] (Tm& t) { hitRoll (t, 0, 4, 0.03125); }) },
        { "Hit roll faster", T ([] (Tm& t) {
              // the bar's first moment again and again, in quarter, eighth, sixteenth and 32nd beats
              for (const auto [b, cell] : { std::pair { 0.0, 0.25 }, std::pair { 1.0, 0.125 }, std::pair { 2.0, 0.0625 }, std::pair { 3.0, 0.03125 } })
                  for (double x = b; x < b + 1.0 - tiny; x += cell)
                      if (x > 0.0)
                          t.at (x, x);
          }) },
        { "Beat 4 hit roll", T ([] (Tm& t) { hitRoll (t, 3, 4, 0.0625); }) },
        { "Last 1/2 roll", T ([] (Tm& t) { hitRoll (t, 3.5, 4, 0.03125); }) },
        { "Stop into drop", T ([] (Tm& t) { stop (t, 3, 4); }) },
        { "Long stop to drop", T ([] (Tm& t) { stop (t, 2, 4); }) },
        { "Rewind into drop", T ([] (Tm& t) { t.at (3, 0).to (4, 4, 0.2f); }) },
        { "Half into drop", T ([] (Tm& t) { speed (t, 2, 4, 0.5); }) },
        { "Hold beat 3", T ([] (Tm& t) { t.at (3, 1); }) },
        { "Freeze beat 4", T ([] (Tm& t) { repeat (t, 3, 4, 1, 1.0 / 64.0); }) },
        { "Freeze last 1/2", T ([] (Tm& t) { repeat (t, 3.5, 4, 0.5, 1.0 / 64.0); }) },
        { "Reverse into drop", T ([] (Tm& t) { reverseCells (t, 3, 4, 1); }) },
        { "Rev 2 into drop", T ([] (Tm& t) { reverseCells (t, 2, 4, 2); }) },
        { "Roll + stop", T ([] (Tm& t) { buildRoll (t, 0, 3, { 0.25, 0.125, 0.0625 }); stop (t, 3, 4); }) },
        { "Roll + rewind", T ([] (Tm& t) { buildRoll (t, 0, 3, { 0.25, 0.125, 0.0625 }); t.at (3, 0).to (4, 4, 0.2f); }) },
        { "Gated roll 1/16", T ([] (Tm& t) { repeat (t, 0, 4, 0.5, 0.0625); }) },
        { "Repeat beat 1", T ([] (Tm& t) { repeat (t, 0, 4, 4, 1); }) },
        { "Repeat beat 1 x2", T ([] (Tm& t) { repeat (t, 0, 2, 2, 1); repeat (t, 2, 4, 2, 0.5); }) },
        { "Hit 3-3-2", T ([] (Tm& t) {
              for (const auto x : { 0.75, 1.5, 2.0, 2.75, 3.5 }) // (the bar's first hit in a 3-3-2 rhythm of sixteenth notes)
                  t.at (x, x);
          }) },
        { "Speed-up roll", T ([] (Tm& t) { glide (t, 0, 2, 0.5, 1.0, true); buildRoll (t, 2, 4, { 0.125, 0.0625 }); }) },
        { "Slow-down 2 beats", T ([] (Tm& t) { glide (t, 2, 4, 1.0, 0.3); }) },
        { "Breakdown half", T ([] (Tm& t) { speed (t, 0, 4, 0.5); }) },
        { "Drop delay 1/2", T ([] (Tm& t) { t.at (3.5, 0.5); }) },
        { "Double hit 1/8", T ([] (Tm& t) { repeat (t, 0, 4, 1, 0.125); }) },
        { "Triplet roll b4", T ([] (Tm& t) { repeat (t, 3, 4, 1, 1.0 / 12.0); }) },
        { "Machine gun", T ([] (Tm& t) { hitRoll (t, 2, 4, 1.0 / 48.0); }) },
        { "Echo last beat", T ([] (Tm& t) { t.at (3, 1).at (3.5, 1.5); }) },
    };
    std::vector<Entry> v {
        { "Build gate bar", gateRamp ({ 0.5, 0.25, 0.125, 0.0625 }) },
        { "Build gate fast", gateRamp ({ 0.25, 0.125, 0.0625, 0.03125 }) },
        { "Build gate 2 b", [] {
              Vol v;
              for (const auto [a, period] : { std::pair { 2.0, 0.125 }, std::pair { 2.5, 0.0625 }, std::pair { 3.0, 0.03125 }, std::pair { 3.5, 0.015625 } })
                  for (double p = a; p < a + 0.5 - tiny; p += period)
                      v.at (p, 1.0f).at (p + period * 0.5, 0.0f);
              return v.done();
          }() },
        { "Build gate trip", gateRamp ({ 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0, 1.0 / 24.0 }) },
        { "Riser", fade (0, 4, 0.0f, 1.0f) },
        { "Riser curve", fade (0, 4, 0.0f, 1.0f, -0.5f) },
        { "Riser 2 beats", fade (2, 4, 0.0f, 1.0f, -0.4f) },
        { "Riser gated", [] {
              Vol v (0.0f);
              for (double p = 0; p < 4.0 - tiny; p += 0.125)
                  v.at (p, (float) (p / 4.0)).at (p + 0.0625, 0.0f);
              return v.done();
          }() },
        { "Cut beat 4", mute (3, 4) },
        { "Cut last 1/2", mute (3.5, 4) },
        { "Cut last 1/4", mute (3.75, 4) },
        { "Cut last 1/8", mute (3.875, 4) },
        { "Cut beats 3-4", mute (2, 4) },
        { "Stab beat 1", Vol().at (0.25, 0.0f).at (4, 1.0f).done() },
        { "Stabs 1+3", steps ("1000000010000000") },
        { "Stabs 1, 2&, 4", steps ("1000001000001000") },
        { "Pulse 1/4", gate (1.0, 0.25) },
        { "Pulse 1/8", gate (0.5, 0.125) },
        { "Pulse 1/16", gate (0.25, 0.0625) },
        { "Gate in b4", gateIn (3, 4, 0.0625, 0.03125) },
        { "Gate in 2 beats", gateIn (2, 4, 0.125, 0.0625) },
        { "Gate in last 1/2", gateIn (3.5, 4, 0.03125, 0.015625) },
        { "Swell beat 4", swells (1.0, 0.0f, -0.45f, 3.0, 4.0) },
        { "Swell 2 beats", swells (2.0, 0.0f, -0.45f, 2.0, 4.0) },
        { "Fade out bar", fade (0, 4, 1.0f, 0.0f, 0.4f) },
        { "Fade out 2 beats", fade (2, 4, 1.0f, 0.0f, 0.4f) },
        { "Silence", Vol (0.0f).done() },
        { "Fade before drop", fade (3.5, 4, 1.0f, 0.0f, 0.5f) },
        { "Build pump", [] {
              Vol v (0.0f);
              for (const auto [a, period] : { std::pair { 0.0, 1.0 }, std::pair { 1.0, 0.5 }, std::pair { 2.0, 0.25 }, std::pair { 3.0, 0.125 } })
                  for (double p = a; p < a + 1.0 - tiny; p += period)
                      v.at (p, 0.0f).to (p + period * 0.7, 1.0f, 0.35f);
              return v.done();
          }() },
        { "Build tremolo", [] {
              Vol v;
              for (const auto [a, period] : { std::pair { 0.0, 0.5 }, std::pair { 1.0, 0.25 }, std::pair { 2.0, 0.125 }, std::pair { 3.0, 0.0625 } })
                  for (double p = a; p < a + 1.0 - tiny; p += period)
                      v.to (p + period * 0.5, 0.0f, 0.4f).to (p + period, 1.0f, -0.4f);
              return v.done();
          }() },
        { "Trance build", steps ("10101010101010101101101101111111") },
        { "Hits then roll", steps ("10001000100010001010101011111111") },
        { "Quiet build", fade (0, 4, 0.2f, 1.0f, -0.3f) },
        { "Drop cut 1/4", Vol().at (3.75, 0.0f).at (4, 1.0f).done() },
        { "Stutter b4 open", gateIn (3, 4, 0.125, 0.09375) },
    };
    return makeBank ("Build-ups", std::move (t), std::move (v));
}
} // namespace bank195g
} // namespace

const std::vector<FactoryBank>& factoryBanks()
{
    static const auto banks = [] {
        using namespace bank195g;
        std::vector<FactoryBank> b;
        const auto slotOf = [] (const State& s, int kind, const char* name) {
            for (int i = 0; i < slotsPerKind; ++i)
                if (s.slots[(std::size_t) (kind * slotsPerKind + i)].name == name)
                    return i;
            return 0;
        };
        const auto add = [&] (const char* name, State s, const char* time, const char* volume) {
            const auto t = time != nullptr ? slotOf (s, 0, time) : 0;
            const auto v = volume != nullptr ? slotOf (s, 1, volume) : 0;
            b.push_back ({ name, std::move (s), t, v });
        };
        add (TR_NOOP ("Stutters"), stutters(), "Stutter 1/8", nullptr);
        add (TR_NOOP ("Tape and vinyl"), tapeAndVinyl(), "Stop 2 beats", nullptr);
        add (TR_NOOP ("Reverse and scratch"), reverseAndScratch(), "Reverse 1/2", nullptr);
        add (TR_NOOP ("Grooves and gates"), groovesAndGates(), nullptr, "Trance 1");
        add (TR_NOOP ("Pumps and half time"), pumpsAndHalfTime(), nullptr, "Pump 1 beat");
        add (TR_NOOP ("Pitch and lo-fi"), pitchAndLoFi(), "Octave down", nullptr);
        add (TR_NOOP ("Build-ups"), buildUps(), "Roll bar", nullptr);
        return b;
    }();
    return banks;
}

const std::vector<std::string>& factoryBankShapeFaults()
{
    factoryBanks();
    return bank195g::shapeFaults();
}
