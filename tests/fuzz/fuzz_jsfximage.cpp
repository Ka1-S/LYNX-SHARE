// libFuzzer: the pictures of JSFX displays (gfx_loadimg, "filename:" lines), issue #568: PNG, JPEG, BMP and GIF through ysfx's
// loaders (LICE, stb_image) as a script opens them, then drawn once. The first byte picks the file's extension. The loaders
// open files by name: the input goes to a file in memory (/dev/shm) first. See FuzzCommon.h.
#include "FuzzCommon.h"

#include <cstdio>
#include <unistd.h>

#include <ysfx.h>

LYNX_FUZZ_INIT

namespace
{
struct Display
{
    std::string folder = "/dev/shm/lynx-fuzz-" + std::to_string ((long) ::getpid());
    ysfx_config_t* config = ysfx_config_new();
    ysfx_t* fx = ysfx_new (config);
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t> (64 * 64 * 4);

    Display()
    {
        const auto script = folder + ".jsfx";
        if (auto* f = std::fopen (script.c_str(), "wb"))
        {
            std::fputs (("desc:fuzz\nslider1:kind=0<0,3,1>-kind\n@gfx 64 64\nimg = gfx_loadimg(0, kind == 0 ? \"" + folder + ".png\" : kind == 1 ? \"" + folder
                         + ".jpg\" : kind == 2 ? \"" + folder + ".bmp\" : \"" + folder + ".gif\");\nimg >= 0 ? (gfx_blit(0, 1, 0, 0, 0, 1024, 1024, 0, 0, 64, 64); gfx_setimgdim(0, 0, 0));\n").c_str(), f);
            std::fclose (f);
        }
        const auto ready = ysfx_load_file (fx, script.c_str(), 0) && ysfx_compile (fx, 0);
        ::unlink (script.c_str());
        if (! ready)
            std::abort();
        ysfx_init (fx);
        ysfx_gfx_config_t gfx {};
        gfx.pixel_width = gfx.pixel_height = 64;
        gfx.pixels = pixels.data();
        gfx.scale_factor = 1;
        ysfx_gfx_setup (fx, &gfx);
    }
};
} // namespace

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    static Display display;
    if (size < 2)
        return 0;
    static const char* const kinds[] = { ".png", ".jpg", ".bmp", ".gif" };
    const auto kind = data[0] & 3;
    const auto file = display.folder + kinds[kind];
    if (auto* f = std::fopen (file.c_str(), "wb"))
    {
        std::fwrite (data + 1, 1, size - 1, f);
        std::fclose (f);
    }
    ysfx_slider_set_value (display.fx, 0, kind, false);
    ysfx_gfx_run (display.fx);
    ::unlink (file.c_str());
    return 0;
}
