#pragma once
#include <cstddef>
#include <cstdint>

namespace tmap::detail
{
// Independent, dictionary-free LZ4 block. Both buffers have explicit bounds.
bool decodeRasterLz4(const uint8_t* input, size_t bytes, uint8_t* output, size_t decoded);
} // namespace tmap::detail
