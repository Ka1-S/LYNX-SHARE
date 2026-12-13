// libFuzzer: the containers under the project readers, round 190yb: gzip, zlib / raw DEFLATE, zip archives (.dawproject,
// packages), XML. The first byte picks the reader. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/Gzip.h"
#include "core/Inflate.h"
#include "core/XmlLite.h"
#include "core/ZipLite.h"

LYNX_FUZZ_INIT

namespace
{
std::size_t walk (const lynx::xml::Element& e, int depth)
{
    std::size_t n = e.name().size() + e.text().size() + e.attributes().size();
    if (depth < 64)
        for (const auto& child : e.children())
            n += walk (child, depth + 1);
    return n;
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto kind = data[0] % 5;
    ++data, --size;
    try
    {
        switch (kind)
        {
            case 0: (void) gzip::decompress (data, size, 16u << 20); break;
            case 1: (void) inflateZlib (data, size, true, 16u << 20); break;
            case 2: (void) inflateZlib (data, size, false, 16u << 20); break;
            case 3:
            {
                zip::Reader reader;
                if (reader.open (data, size))
                    for (int i = 0; i < (int) reader.entries().size() && i < 64; ++i)
                        (void) reader.extract (i, nullptr, 16u << 20);
                break;
            }
            default:
            {
                xml::Document document;
                if (document.parse (std::string (reinterpret_cast<const char*> (data), size)))
                    (void) walk (document.root(), 0);
                break;
            }
        }
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
