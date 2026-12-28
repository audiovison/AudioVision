#pragma once

#include "av/arrange/Arrangement.hpp"
#include "av/core/Result.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

// RIFF/WAVE reading and writing for AudioAsset.
//
// Read: PCM 8, 16, 24 and 32-bit, and 32-bit IEEE float. WAVE_FORMAT_EXTENSIBLE is accepted
// when its subformat is PCM or float. Chunks other than 'fmt ' and 'data' are skipped.
// Channels 1..8. Sample rate 8000..768000.
//
// Write: 16-bit PCM (clipped to [-1, 1]) or 32-bit float. Non-finite samples become 0.
//
// The file helpers use blocking I/O. Do not call them on the audio thread.

namespace av::arrange {

enum class WavSampleFormat : std::uint8_t {
    Pcm16,
    Float32,
};

// Largest file read_wav_file() accepts.
inline constexpr std::uint64_t kMaxWavFileBytes = std::uint64_t{1} << 30;

[[nodiscard]] av::core::Result<AudioAsset> read_wav(std::span<const std::uint8_t> bytes);
[[nodiscard]] av::core::Result<std::vector<std::uint8_t>> write_wav(const AudioAsset& asset,
                                                                    WavSampleFormat format);

[[nodiscard]] av::core::Result<AudioAsset> read_wav_file(const std::string& path);
[[nodiscard]] av::core::Status write_wav_file(const std::string& path, const AudioAsset& asset,
                                              WavSampleFormat format);

} // namespace av::arrange
