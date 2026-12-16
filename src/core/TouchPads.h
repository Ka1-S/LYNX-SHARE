#pragma once

// Round 190zp-c (ledger C-touchKeyboard 1c6fde; 190zg decision D2): FL Studio 2026's Touch controller beyond the
// keyboard LYNX had: the Touch pads mode, the keyboard's rows box, Key size, Keyboard height and Root note. No JUCE.
//
// Evidence (clean-room notes /home/kauan/lynx-scratch190zp/c/rea/touchkeybform-dfm.txt, from FLEngine_x64.dll's
// TTouchKeybForm DFM and its handlers; captures ux3035_190zg/raw/fl19-fl24; FL manual "Touch Controllers"):
// - pads grid: columns 2..16 x rows 1..8 (ColumnsSelect / RowsSelect), 4 x 4 shown; 128 pads exist, the grid shows the
//   middle ones: first = (128 - columns * rows) / 2 (0xf0dd90), bottom-left first, row by row upwards; a pad plays its
//   own note (default = its index: 4 x 4 shows G#4 .. B5, capture fl19-touch-pads.png)
// - "Half height row" / "Half width column" (PadMenu) toggle the selected pad's row / column between 1 and 1/2 (0xf0e960)
// - velocity from where a pad is touched: x = 2.0527 * y / height, v = ln (1 + min (10 x, 20.527)) / ln (21.527) (0xf0e550;
//   off: x = 1, v = 0.78 = FL's 100 of 128)
// - keyboard rows box 1..2 (KeyboardSelect); Key size Extra small .. Extra large (tags 1..5, white key 13 / 21 / 42 / 84 /
//   120 units, black = white / 1.4; 0xf0dab0); Keyboard height Full / Half / Quarter (tags 1 / 2 / 4) shown only with two
//   rows (KeyboardMenuPopup 0xf0d080); Root note C0 .. B7, default C5 (manual: "this will transpose the keyboard ... Right-
//   click a note to set it as the root note")

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace lynx::touchpads
{
inline constexpr int padCount = 128;
inline constexpr int minColumns = 2, maxColumns = 16, minRows = 1, maxRows = 8;

// The first pad index the grid shows (FL: the middle of the 128)
inline int firstPad (int columns, int rows) noexcept
{
    const auto shown = std::clamp (columns, minColumns, maxColumns) * std::clamp (rows, minRows, maxRows);
    return (padCount - shown) / 2;
}

// The pad index at grid `row` (0 = bottom) and `column` (0 = left)
inline int padAt (int columns, int rows, int row, int column) noexcept
{
    return firstPad (columns, rows) + row * std::clamp (columns, minColumns, maxColumns) + column;
}

struct Rect
{
    float x = 0, y = 0, w = 0, h = 0;
    bool contains (float px, float py) const noexcept { return px >= x && px < x + w && py >= y && py < y + h; }
};

// The pads' geometry in a `width` x `height` area: FL's 16 px border and 8 px gaps (capture fl19-touch-pads.png: 110 px
// pads 8 px apart, 16 px from the window's edge); a row / column marked half takes half the room of a full one.
struct Grid
{
    int columns = 4, rows = 4;
    float width = 480.0f, height = 360.0f;
    float margin = 16.0f, gap = 8.0f;
    std::array<std::uint8_t, maxRows> rowDiv {};    // 1 or 2 (0 = 1)
    std::array<std::uint8_t, maxColumns> colDiv {}; // 1 or 2 (0 = 1)

    int cols() const noexcept { return std::clamp (columns, minColumns, maxColumns); }
    int rws() const noexcept { return std::clamp (rows, minRows, maxRows); }
    float rowWeight (int r) const noexcept { return rowDiv[(std::size_t) r] == 2 ? 0.5f : 1.0f; }
    float colWeight (int c) const noexcept { return colDiv[(std::size_t) c] == 2 ? 0.5f : 1.0f; }

    // pad cell of grid row `r` (0 = bottom) and column `c`
    Rect cell (int r, int c) const noexcept
    {
        float totalW = 0, totalH = 0;
        for (int i = 0; i < cols(); ++i)
            totalW += colWeight (i);
        for (int i = 0; i < rws(); ++i)
            totalH += rowWeight (i);
        const auto unitW = std::max (0.0f, width - 2 * margin - gap * (float) (cols() - 1)) / std::max (0.5f, totalW);
        const auto unitH = std::max (0.0f, height - 2 * margin - gap * (float) (rws() - 1)) / std::max (0.5f, totalH);
        float x = margin;
        for (int i = 0; i < c; ++i)
            x += colWeight (i) * unitW + gap;
        float y = height - margin; // rows count upwards from the bottom
        for (int i = 0; i <= r; ++i)
            y -= rowWeight (i) * unitH + (i > 0 ? gap : 0.0f);
        return { x, y, colWeight (c) * unitW, rowWeight (r) * unitH };
    }

    // {row, column} under a point (-1, -1 outside every pad)
    std::pair<int, int> hit (float px, float py) const noexcept
    {
        for (int r = 0; r < rws(); ++r)
            for (int c = 0; c < cols(); ++c)
                if (cell (r, c).contains (px, py))
                    return { r, c };
        return { -1, -1 };
    }
};

// Velocity of a touch `y` px down a pad (or key) `height` px tall, FL's curve; `byPosition` false: FL's fixed 100
inline float velocity (float y, float height, bool byPosition) noexcept
{
    const auto x = byPosition && height > 0.0f ? 2.0526957512f * std::clamp (y / height, 0.0f, 1.0f) : 1.0f;
    if (x <= 0.0f)
        return 0.0f;
    return std::clamp ((float) (std::log (1.0 + std::min (10.0 * x, 20.526958465576172)) / std::log (21.526958465576172)), 0.0f, 1.0f);
}

// FL's default pad colours (capture fl19-touch-pads.png, 4 rows): a pad's edge tone runs from violet (#6462BE, the
// bottom row) to teal (#67B3C3, the top row); its middle is 61 levels lighter on each channel. Returned as 0xRRGGBB.
inline std::uint32_t defaultEdge (int row, int rows) noexcept
{
    const auto t = rows > 1 ? (float) std::clamp (row, 0, rows - 1) / (float) (rows - 1) : 0.0f;
    const auto mix = [t] (int a, int b) { return (std::uint32_t) std::lround ((float) a + ((float) b - (float) a) * t); };
    return mix (0x64, 0x67) << 16 | mix (0x62, 0xb3) << 8 | mix (0xbe, 0xc3);
}
inline std::uint32_t lighter (std::uint32_t rgb, int by = 61) noexcept
{
    const auto ch = [&] (int shift) { return (std::uint32_t) std::min (255, (int) ((rgb >> shift) & 0xff) + by) << shift; };
    return ch (16) | ch (8) | ch (0);
}

// Key size (FL's tags 1..5): the white key's width at 100 % before the window's scale. FL's table is 13 / 21 / 42 / 84 /
// 120; FL 2026 draws its Medium default 33 px wide on a 100 % screen (fl21-touch-keyboard.png), so LYNX scales the table
// by 33 / 42 to match what FL shows.
enum class KeySize : int { extraSmall = 1, small, medium, large, extraLarge };
inline float whiteKeyWidth (int size) noexcept
{
    static constexpr float table[] = { 13.0f, 21.0f, 42.0f, 84.0f, 120.0f };
    return table[std::clamp (size, 1, 5) - 1] * (33.0f / 42.0f);
}
inline const char* keySizeName (int size) noexcept
{
    static constexpr const char* names[] = { "Extra small", "Small", "Medium", "Large", "Extra large" };
    return names[std::clamp (size, 1, 5) - 1];
}

// Root note: the key that plays the channel's C5 (60). A key `pressed` plays pressed + 60 - root (FL's default C5: as
// pressed). Root note menu: C0 .. B7 (0..95).
inline constexpr int defaultRoot = 60, rootMenuLast = 95;
inline int played (int pressed, int root) noexcept { return pressed + defaultRoot - root; }

// The window's settings, kept per user (not in the project): touch-controller.json in the settings folder
struct Settings
{
    bool pads = false;     // FL's "Show pads" (else "Show keyboard")
    int keyRows = 1;       // 1..2
    std::array<int, 2> keySize { 3, 3 };    // per keyboard row
    std::array<int, 2> keyHeight { 1, 1 };  // 1 Full, 2 Half, 4 Quarter (two rows only)
    std::array<int, 2> root { defaultRoot, defaultRoot };
    int columns = 4, rows = 4;
    std::array<int, padCount> padNote {};          // -1 = the pad's index
    std::array<std::uint32_t, padCount> padColour {}; // 0 = FL's default, else 0xffRRGGBB
    std::array<std::uint8_t, maxRows> rowDiv {};
    std::array<std::uint8_t, maxColumns> colDiv {};
    std::string preset = "Current";

    Settings() { padNote.fill (-1); }
    int noteOfPad (int pad) const noexcept
    {
        if (pad < 0 || pad >= padCount)
            return -1;
        const auto n = padNote[(std::size_t) pad];
        return n >= 0 && n <= 127 ? n : pad;
    }
    bool operator== (const Settings& o) const noexcept
    {
        return pads == o.pads && keyRows == o.keyRows && keySize == o.keySize && keyHeight == o.keyHeight && root == o.root
               && columns == o.columns && rows == o.rows && padNote == o.padNote && padColour == o.padColour && rowDiv == o.rowDiv
               && colDiv == o.colDiv && preset == o.preset;
    }
};

// Keyboard rows' heights (two rows: each takes its share 1 / height; one row: the whole)
inline std::pair<float, float> rowHeights (const Settings& s, float total) noexcept
{
    if (s.keyRows < 2)
        return { total, 0.0f };
    const auto w0 = 1.0f / (float) std::max (1, s.keyHeight[0]), w1 = 1.0f / (float) std::max (1, s.keyHeight[1]);
    const auto bottom = total * w0 / (w0 + w1);
    return { bottom, total - bottom };
}
} // namespace lynx::touchpads
