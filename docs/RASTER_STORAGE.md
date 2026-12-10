# File-wide raster storage

Raster display sections support two file-wide modes: raw native pixels and
independent, dictionary-free LZ4 blocks. Every raster tile in a compressed file
uses LZ4, including incompressible tiles. No raw fallback or whole-file archive
is involved. Search, annotations and outdoor sections retain their encodings.

## Wire contract

Existing raw v1 and native unified v2 maps remain readable. The 24-byte tile
index value retains `offset:u64`, `stored_length:u32`, `decoded_length:u32`,
`codec:u16`, zero flags:u16 and decoded-pixel CRC32C:u32. Offsets remain 64-bit.
Codecs 1/2 are raw RGB565LE/straight RGBA8888; codecs 3/4 are the same pixels
inside one LZ4 block. Output sizes are exactly 131072/262144 bytes. Compressed
input is bounded by `decoded + decoded/255 + 16` bytes. Stored length must be
positive and raw lengths must match. A codec inconsistent with the file's mode
is invalid, even if that tile could otherwise be decoded.

Required-feature bit 4 (value 16) declares compressed raster storage. Native v2
therefore uses flags 24 instead of 8; v1 may combine 16 with its existing flags.
The u32 at header byte 180 is 0 for Raw and 1 for LZ4 and must agree with the
feature bit. Bytes 184..199 carry a nonzero content-generation ID for compressed
maps. Verified storage conversions preserve this ID (or adopt the input build
ID when the old raw file has none) and generate a distinct physical build ID.
Raw conversions can also retain that ID. Header/directory/page CRCs and physical
offsets must be regenerated. Content-changing composition establishes a new
content generation. These IDs are not a publisher signature or source proof.

Old readers reject the new required feature. New raw-only builds report
`Status::Unsupported` for compressed maps; corrupt known headers remain invalid.

## Bounded SDK interface

`Tile.bytes` and `Tile.codec` continue describing decoded pixels (codec 1/2).
`Tile.stored_bytes` and `Tile.storage` describe the on-file representation.
`Reader::readTile` accepts an optional caller-owned compressed input buffer.
Raw callers need no additional storage. Compressed callers reserve at least
`stored_bytes` input bytes and `bytes` output bytes, without overlap. Insufficient
capacity returns `BufferTooSmall`. The largest input is 263188 bytes; output is
at most 262144 bytes. Core code allocates no heap memory and has no dictionaries.

Busy permits no output consumption: retry the same exact read. Successful output
must have exactly the declared decoded size and match the decoded CRC. Decode
and input work are bounded to one tile; callers schedule reads off the UI thread
and check cancellation between operations. Reader/workspace ownership remains
single-worker. CMake `TMAP_ENABLE_LZ4=OFF` excludes the decoder; the same macro
can be defined for non-CMake builds. It defaults to enabled otherwise.

## Production and conversion

Center's `TmapOptions.RasterStorage` selects Raw (the compatible default) or Lz4.
The builder encodes unique payloads directly during staging. Its CLI supports
`repack input.tmap output.tmap Raw|Lz4`. Conversion writes a new
file, preserves shared payload references and non-raster sections, validates
decoded pixels, and publishes only a complete verified result. Font references
remain unchanged; keep the existing content-addressed font packs available.
Conversion needs temporary space in addition to the source and output maps.

`compose_map.py` accepts either raster mode but rejects different modes among
raster inputs, and propagates the mode into the unified output. Numeric outdoor
data can be composed with either raster representation.

Whole-archive compression ratios do not predict independently compressed tile
sizes. Measure final bytes, cold/warm reads, tail latency and memory on the actual
device. Host correctness and compiler stack reports are not hardware performance
or energy measurements.
