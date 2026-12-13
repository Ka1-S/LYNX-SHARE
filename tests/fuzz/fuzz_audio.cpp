// libFuzzer: LYNX's own audio decoders, round 190yb: WAV (with its loop / marker / property chunks), WavPack, MP3 and
// Ogg Vorbis, as samples, SFZ zones and plug-in states (Edison, Convolver, Harmor...) use them. The first byte picks the
// decoder. See FuzzCommon.h.
#include "FuzzCommon.h"

#include "core/AudioEdit.h"
#include "core/Mp3Decoder.h"
#include "core/OggVorbis.h"
#include "core/WavPack.h"

LYNX_FUZZ_INIT

extern "C" int LLVMFuzzerTestOneInput (const std::uint8_t* data, std::size_t size)
{
    using namespace lynx;
    if (size < 1)
        return 0;
    const auto kind = data[0] % 4;
    ++data, --size;
    try
    {
        switch (kind)
        {
            case 0:
            {
                audioedit::Document doc;
                if (audioedit::decodeWav (data, size, doc))
                    (void) audioedit::decodeWavExtras (data, size, (std::int64_t) doc.audio.frames());
                audioedit::Document marks;
                (void) audioedit::decodeWavMarkers (data, size, marks);
                (void) audioedit::decodeWavProps (data, size, marks);
                break;
            }
            case 1:
            {
                DecodedAudio out;
                (void) decodeWavPack (data, size, out);
                break;
            }
            case 2:
            {
                mp3::Decoded out;
                if (mp3::looksLikeMp3 (data, size))
                    (void) mp3::decode (data, size, out);
                break;
            }
            default:
            {
                oggvorbis::Decoded out;
                (void) oggvorbis::isOggWav (data, size);
                (void) oggvorbis::decode (data, size, out);
                break;
            }
        }
    }
    catch (const std::exception&)
    {
    }
    return 0;
}
