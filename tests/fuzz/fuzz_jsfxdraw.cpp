// libFuzzer: what a JSFX display can call (gfx_line, gfx_blit, gfx_circle ...; issue #568) with any numbers: NaN, infinity,
// far outside the picture, images that do not exist. The input is a list of calls: a byte for the function, a byte or eight
// for each of its ten numbers. See FuzzCommon.h.
#include "FuzzCommon.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <unistd.h>

#include <ysfx.h>

LYNX_FUZZ_INIT

namespace
{
const char* const script = R"(desc:fuzz
@gfx 64 64
op = slider1; a = slider2; b = slider3; c = slider4; d = slider5; e = slider6; f = slider7; g = slider8; h = slider9; i = slider10; j = slider11;
op == 0 ? (gfx_dest = a; gfx_a = b; gfx_mode = c; gfx_x = d; gfx_y = e; gfx_r = f; gfx_g = g; gfx_b = h; gfx_a2 = i; gfx_clear = j);
op == 1 ? gfx_lineto(a, b, c);
op == 2 ? gfx_rectto(a, b);
op == 3 ? gfx_rect(a, b, c, d, e);
op == 4 ? gfx_line(a, b, c, d, e);
op == 5 ? gfx_gradrect(a, b, c, d, e, f, g, h, i, j, a, b, c, d, e, f);
op == 6 ? gfx_muladdrect(a, b, c, d, e, f, g, h, i, j);
op == 7 ? gfx_deltablit(a, b, c, d, e, f, g, h, i, j, a, b, c);
op == 8 ? (k = 0; loop(32, k[] = k % 3 ? e : f; k += 1); gfx_transformblit(a, b, c, d, i, g, h, 0));
op == 9 ? gfx_circle(a, b, c, d, e);
op == 10 ? gfx_triangle(a, b, c, d, e, f);
op == 11 ? gfx_triangle(a, b, c, d, e, f, g, h, i, j);
op == 12 ? gfx_roundrect(a, b, c, d, e, f);
op == 13 ? gfx_arc(a, b, c, d, e, f);
op == 14 ? gfx_blurto(a, b);
op == 15 ? gfx_drawnumber(a, b);
op == 16 ? gfx_drawchar(a);
op == 17 ? gfx_drawstr("fuzz 123\nabc", a, b, c);
op == 18 ? (gfx_measurestr("fuzz", a, b); gfx_measurechar(c, d, e));
op == 19 ? gfx_printf("%d %f %s", a, b, c);
op == 20 ? gfx_setpixel(a, b, c);
op == 21 ? gfx_getpixel(a, b, c);
op == 22 ? gfx_setimgdim(a, b, c);
op == 23 ? gfx_getimgdim(a, b, c);
op == 24 ? gfx_blit(a, b, c);
op == 25 ? gfx_blit(a, b, c, d, e, f, g, h, i, j);
op == 26 ? gfx_blit(a, b, c, d, e, f, g, h, i, j, a, b);
op == 27 ? (k = 0; loop(10, k[] = k == 0 ? a : k == 1 ? b : k == 2 ? c : k == 3 ? d : k == 4 ? e : k == 5 ? f : k == 6 ? g : k == 7 ? h : i; k += 1); gfx_blitext(j, 0, a));
op == 28 ? gfx_setfont(a, "Arial", b, c);
op == 29 ? (gfx_getfont(a); gfx_setcursor(b); gfx_getchar(c); gfx_getdropfile(d, e));
op == 30 ? gfx_set(a, b, c, d, e, f, g);
op == 31 ? gfx_blit(1, 1, 0, a, b, c, d, e, f, g, h);
)";

struct Display
{
    ysfx_config_t* config = ysfx_config_new();
    ysfx_t* fx = ysfx_new (config);
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t> (64 * 64 * 4);

    Display()
    {
        const auto file = "/dev/shm/lynx-fuzz-" + std::to_string ((long) ::getpid()) + ".jsfx";
        if (auto* f = std::fopen (file.c_str(), "wb"))
        {
            for (int n = 1; n <= 11; ++n)
                std::fprintf (f, "%sslider%d:0<-1,1,0>-s%d\n", n == 1 ? "desc:fuzz\n" : "", n, n);
            std::fputs (std::strchr (script, '\n') + 1, f);
            std::fclose (f);
        }
        const auto ready = ysfx_load_file (fx, file.c_str(), 0) && ysfx_compile (fx, 0);
        ::unlink (file.c_str());
        if (! ready)
            std::abort();
        ysfx_init (fx);
        ysfx_gfx_config_t gfx {};
        gfx.pixel_width = gfx.pixel_height = 64;
        gfx.pixels = pixels.data();
        gfx.scale_factor = 1;
        ysfx_gfx_setup (fx, &gfx);
        call (22, { 1, 32, 32 }); // (two pictures to draw from and to)
        call (22, { 2, 100, 7 });
    }
    void call (int op, const std::vector<double>& numbers)
    {
        ysfx_slider_set_value (fx, 0, op, false);
        for (std::uint32_t n = 0; n < 10; ++n)
            ysfx_slider_set_value (fx, n + 1, n < numbers.size() ? numbers[n] : 0.0, false);
        ysfx_gfx_run (fx);
    }
};
} // namespace

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    static Display display;
    static const double known[] = { 0, 1, -1, 2, 0.5, 3, 10, 31, 32, 63, 64, 65, 100, 127, 255, 1000, -10, -64, 8192, 100000, -100000, 2147483647.0, -2147483648.0, 4294967296.0,
                                    1e18, -1e18, 1e300, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), 1e-9, 0.99 };
    std::size_t at = 0;
    const auto byte = [&] { return at < size ? data[at++] : std::uint8_t (0); };
    for (int calls = 0; at < size && calls < 8; ++calls)
    {
        const auto op = byte() & 31;
        std::vector<double> numbers;
        for (int n = 0; n < 10 && at < size; ++n)
        {
            const auto what = byte();
            double v = known[what & 31];
            if (what >= 128)
                v = (double) (std::int8_t) byte();
            else if (what >= 96 && size - at >= 8)
                std::memcpy (&v, data + at, 8), at += 8;
            numbers.push_back (v);
        }
        display.call (op, numbers);
    }
    return 0;
}
