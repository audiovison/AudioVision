#pragma once

#include "av/core/Result.hpp"
#include "av/ui/Canvas.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace av::ui {

// Encodes an RGBA canvas as a PNG file. Uses stored (uncompressed) deflate blocks, so the output
// is large but needs no compression library. Intended for snapshots and tests.
[[nodiscard]] std::vector<std::uint8_t> encode_png(const Canvas& canvas);

// Writes the PNG to `path`. Returns IoError when the file cannot be written.
[[nodiscard]] av::core::Status write_png(const std::string& path, const Canvas& canvas);

// Checksums used by the PNG and zlib formats (exposed for tests).
[[nodiscard]] std::uint32_t crc32(const std::uint8_t* data, std::size_t size,
                                  std::uint32_t seed = 0) noexcept;
[[nodiscard]] std::uint32_t adler32(const std::uint8_t* data, std::size_t size) noexcept;

} // namespace av::ui
