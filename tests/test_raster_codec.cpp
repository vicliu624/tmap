#include "../src/raster_codec.h"
#include <cstdio>
#include <vector>
#define CHECK(x)                                                     \
    do                                                               \
    {                                                                \
        if (!(x))                                                    \
        {                                                            \
            std::fprintf(stderr, "codec check line %d\n", __LINE__); \
            return 1;                                                \
        }                                                            \
    } while (false)
int main()
{
    std::vector<uint8_t> output(262144), literals{0xf0};
    size_t extra = output.size() - 15;
    while (extra >= 255)
    {
        literals.push_back(255);
        extra -= 255;
    }
    literals.push_back(static_cast<uint8_t>(extra));
    for (size_t i = 0; i < output.size(); ++i) literals.push_back(static_cast<uint8_t>(i));
#if TMAP_TEST_LZ4
    CHECK(tmap::detail::decodeRasterLz4(literals.data(), literals.size(), output.data(), output.size()));
    for (size_t i = 0; i < output.size(); ++i) CHECK(output[i] == static_cast<uint8_t>(i));
    for (size_t n = 0; n < literals.size(); n += 997)
        CHECK(!tmap::detail::decodeRasterLz4(literals.data(), n, output.data(), output.size()));
    const uint8_t zero_offset[]{0x10, 1, 0, 0, 0};
    const uint8_t too_far[]{0x10, 1, 2, 0, 0};
    const uint8_t overflow[]{0xff, 255, 255, 255};
    CHECK(!tmap::detail::decodeRasterLz4(zero_offset, sizeof(zero_offset), output.data(), 10));
    CHECK(!tmap::detail::decodeRasterLz4(too_far, sizeof(too_far), output.data(), 10));
    CHECK(!tmap::detail::decodeRasterLz4(overflow, sizeof(overflow), output.data(), 10));
    const uint8_t repeat[]{0x1f, 42, 1, 0, 1, 0x50, 1, 2, 3, 4, 5};
    CHECK(tmap::detail::decodeRasterLz4(repeat, sizeof(repeat), output.data(), 26));
    for (size_t i = 0; i < 21; ++i) CHECK(output[i] == 42);
    CHECK(output[21] == 1 && output[25] == 5);
#else
    CHECK(!tmap::detail::decodeRasterLz4(literals.data(), literals.size(), output.data(), output.size()));
#endif
    return 0;
}
