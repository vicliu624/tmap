#include "binary.h"
#include "tmap/reader.h"
#include <cstring>

#ifndef TMAP_ENABLE_LZ4
#define TMAP_ENABLE_LZ4 1
#endif

namespace tmap
{
Status Reader::rasterStorageHeader(const uint8_t* h)
{
    using namespace detail;
    const auto flags = u64(h + 24);
    const auto allowed = u16(h + 8) == 2 ? UINT64_C(24) : UINT64_C(23);
    if (flags & ~allowed) return Status::Unsupported;
    const bool compressed = (flags & 16) != 0;
    if (u32(h + 180) != (compressed ? 1U : 0U)) return Status::Invalid;
    package_.raster_storage = compressed ? RasterStorage::Lz4 : RasterStorage::Raw;
    bool identity = false;
    for (unsigned i = 0; i < 16; ++i) identity |= h[184 + i] != 0;
    if (compressed && !identity) return Status::Invalid;
    std::memcpy(package_.content_build.data(), identity ? h + 184 : h + 72, 16);
#if !TMAP_ENABLE_LZ4
    if (compressed) return Status::Unsupported;
#endif
    return Status::Ok;
}
} // namespace tmap
