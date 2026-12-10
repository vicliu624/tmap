#include "tmap/native_file.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#define CHECK(x)                                                               \
    do                                                                         \
    {                                                                          \
        if (!(x))                                                              \
        {                                                                      \
            std::fprintf(stderr, "storage check line %d: %s\n", __LINE__, #x); \
            return 1;                                                          \
        }                                                                      \
    } while (false)
struct FaultFile final : tmap::RandomAccessFile
{
    tmap::NativeFile& file;
    uint64_t corrupt = UINT64_MAX;
    bool busy = false;
    explicit FaultFile(tmap::NativeFile& source) : file(source) {}
    uint64_t size() const override { return file.size(); }
    tmap::Status readAt(uint64_t offset, uint8_t* output, size_t count) override
    {
        if (busy)
        {
            busy = false;
            return tmap::Status::Busy;
        }
        const auto status = file.readAt(offset, output, count);
        if (status == tmap::Status::Ok && corrupt >= offset && corrupt - offset < count)
            output[corrupt - offset] ^= 0xff;
        return status;
    }
};
int main(int argc, char** argv)
{
    if (argc == 7 && std::string(argv[1]) == "--tile")
    {
        auto workspace = std::make_unique<tmap::Workspace>();
        tmap::Reader reader(*workspace);
        tmap::NativeFile file;
        tmap::Tile tile;
        CHECK(file.open(argv[2]) && reader.open(file) == tmap::Status::Ok);
        CHECK(reader.lookupTile(static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10)),
                                static_cast<uint8_t>(std::strtoul(argv[4], nullptr, 10)),
                                static_cast<uint32_t>(std::strtoul(argv[5], nullptr, 10)),
                                static_cast<uint32_t>(std::strtoul(argv[6], nullptr, 10)), tile) == tmap::Status::Ok);
        std::vector<uint8_t> output(tile.bytes), encoded(tmap::Reader::rasterInputBound(tile.bytes));
        CHECK(reader.readTile(tile, output.data(), output.size(), encoded.data(), encoded.size()) == tmap::Status::Ok);
        std::printf("{\"decoded\":%u,\"stored\":%u,\"crc32c\":\"%08x\",\"storage\":%u}\n",
                    tile.bytes, tile.stored_bytes, tile.crc, unsigned(tile.storage));
        return 0;
    }
    CHECK(argc == 2 || argc == 3);
    const bool disabled = argc == 3;
    const std::string root = argv[1];
    auto aw = std::make_unique<tmap::Workspace>(), bw = std::make_unique<tmap::Workspace>();
    tmap::Reader a(*aw), b(*bw);
    tmap::NativeFile af, bf;
    CHECK(af.open((root + "/raw.tmap").c_str()) && bf.open((root + "/lz4.tmap").c_str()));
    CHECK(a.open(af) == tmap::Status::Ok);
    if (disabled)
    {
        CHECK(b.open(bf) == tmap::Status::Unsupported);
        return 0;
    }
    FaultFile fault(bf);
    CHECK(b.open(fault) == tmap::Status::Ok);
    CHECK(a.package().content_build == b.package().content_build && a.package().build != b.package().build);
    CHECK(b.package().raster_storage == tmap::RasterStorage::Lz4);
    std::vector<uint8_t> raw(262144), decoded(262144), input(tmap::Reader::rasterInputBound(262144));
    for (const auto& key : std::vector<std::pair<unsigned, unsigned>>{{1, 0}, {1, 1}, {1, 2}, {2, 0}, {100, 0}})
    {
        tmap::Tile x, y;
        CHECK(a.lookupTile(key.first, 2, key.second, 0, x) == tmap::Status::Ok);
        CHECK(b.lookupTile(key.first, 2, key.second, 0, y) == tmap::Status::Ok);
        CHECK(a.readTile(x, raw.data(), raw.size()) == tmap::Status::Ok);
        CHECK(b.readTile(y, decoded.data(), decoded.size()) == tmap::Status::BufferTooSmall);
        CHECK(b.readTile(y, decoded.data(), decoded.size(), decoded.data(), decoded.size()) == tmap::Status::Invalid);
        CHECK(b.readTile(y, decoded.data(), decoded.size(), input.data(), input.size()) == tmap::Status::Ok);
        CHECK(x.bytes == y.bytes && x.codec == y.codec && std::memcmp(raw.data(), decoded.data(), x.bytes) == 0);
        fault.busy = true;
        CHECK(b.readTile(y, decoded.data(), decoded.size(), input.data(), input.size()) == tmap::Status::Busy);
        CHECK(b.readTile(y, decoded.data(), decoded.size(), input.data(), input.size()) == tmap::Status::Ok);
        fault.corrupt = y.offset;
        CHECK(b.readTile(y, decoded.data(), decoded.size(), input.data(), input.size()) == tmap::Status::Invalid);
        fault.corrupt = UINT64_MAX;
    }
    unsigned found = 0;
    if (!a.poiCount())
    {
        CHECK(b.poiCount() == 0);
        std::puts("SDK raster-only storage parity passed");
        return 0;
    }
    tmap::SearchCursor cursor;
    CHECK(b.beginSearch("Storage Test", 12, tmap::SearchMode::Exact, cursor) == tmap::Status::Ok);
    tmap::Status status;
    do
    {
        status = b.searchStep(
            cursor, 8, [](void* p, const tmap::Poi&, tmap::SearchMode)
            { ++*static_cast<unsigned*>(p); return true; },
            &found);
    } while (status == tmap::Status::More);
    CHECK(status == tmap::Status::Ok && found == 1);
    std::printf("SDK storage cross-language parity passed; workspace=%zu reader=%zu\n", sizeof(tmap::Workspace), sizeof(tmap::Reader));
    return 0;
}
