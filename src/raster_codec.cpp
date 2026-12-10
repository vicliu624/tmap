#include "raster_codec.h"
#include <cstring>

#ifndef TMAP_ENABLE_LZ4
#define TMAP_ENABLE_LZ4 1
#endif

namespace tmap::detail
{
#if TMAP_ENABLE_LZ4
namespace
{
bool length(const uint8_t* input, size_t bytes, size_t& at, size_t& value, size_t limit)
{
    if (value != 15) return value <= limit;
    unsigned extra;
    do
    {
        if (at == bytes) return false;
        extra = input[at++];
        if (value > limit || extra > limit - value) return false;
        value += extra;
    } while (extra == 255);
    return true;
}
} // namespace
#endif
bool decodeRasterLz4(const uint8_t* input, size_t bytes, uint8_t* output, size_t decoded)
{
#if TMAP_ENABLE_LZ4
    size_t at = 0, written = 0;
    while (at < bytes)
    {
        const auto token = input[at++];
        size_t literals = token >> 4;
        if (!length(input, bytes, at, literals, decoded - written) || literals > bytes - at) return false;
        std::memcpy(output + written, input + at, literals);
        at += literals;
        written += literals;
        if (at == bytes) return written == decoded;
        if (bytes - at < 2) return false;
        const size_t distance = size_t(input[at]) | (size_t(input[at + 1]) << 8);
        at += 2;
        if (!distance || distance > written || decoded - written < 4) return false;
        size_t match = token & 15;
        if (!length(input, bytes, at, match, decoded - written - 4)) return false;
        match += 4;
        const size_t start = written - distance;
        // Repeated non-overlapping copies also implement overlapping LZ matches.
        while (match)
        {
            const size_t available = written - start;
            const size_t chunk = match < available ? match : available;
            std::memcpy(output + written, output + start, chunk);
            written += chunk;
            match -= chunk;
        }
    }
    return false;
#else
    (void)input;
    (void)bytes;
    (void)output;
    (void)decoded;
    return false;
#endif
}
} // namespace tmap::detail
