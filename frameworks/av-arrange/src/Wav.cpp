#include "av/arrange/Wav.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>

namespace av::arrange {

using av::core::Error;
using av::core::ErrorCode;
using av::core::Result;
using av::core::Status;

namespace {

constexpr std::uint16_t kTagPcm = 1;
constexpr std::uint16_t kTagFloat = 3;
constexpr std::uint16_t kTagExtensible = 0xFFFE;

std::uint16_t read_u16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

std::uint32_t read_u32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

void push_u16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void push_u32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    push_u16(out, static_cast<std::uint16_t>(v & 0xFFFF));
    push_u16(out, static_cast<std::uint16_t>(v >> 16));
}

void push_tag(std::vector<std::uint8_t>& out, const char (&tag)[5]) {
    out.insert(out.end(), tag, tag + 4);
}

float decode_sample(const std::uint8_t* p, std::uint16_t tag, std::uint16_t bits) noexcept {
    if (tag == kTagFloat) {
        return std::bit_cast<float>(read_u32(p));
    }
    switch (bits) {
    case 8:
        return (static_cast<float>(p[0]) - 128.0f) / 128.0f;
    case 16:
        return static_cast<float>(static_cast<std::int16_t>(read_u16(p))) / 32768.0f;
    case 24: {
        // Sign-extend the 24-bit value.
        const auto raw = static_cast<std::int32_t>((static_cast<std::uint32_t>(p[0]) << 8) |
                                                   (static_cast<std::uint32_t>(p[1]) << 16) |
                                                   (static_cast<std::uint32_t>(p[2]) << 24));
        return static_cast<float>(raw / 256) / 8388608.0f;
    }
    default:
        return static_cast<float>(static_cast<std::int32_t>(read_u32(p))) / 2147483648.0f;
    }
}

Error parse_error(const char* message) {
    return Error{ErrorCode::ParseError, message};
}

} // namespace

Result<AudioAsset> read_wav(std::span<const std::uint8_t> bytes) {
    const std::uint8_t* data = bytes.data();
    const std::size_t size = bytes.size();
    if (size < 12 || std::memcmp(data, "RIFF", 4) != 0 || std::memcmp(data + 8, "WAVE", 4) != 0) {
        return parse_error("not a RIFF/WAVE file");
    }

    bool have_fmt = false;
    std::uint16_t tag = 0;
    std::uint16_t channels = 0;
    std::uint32_t sample_rate = 0;
    std::uint16_t block_align = 0;
    std::uint16_t bits = 0;

    std::size_t pos = 12;
    while (pos + 8 <= size) {
        const std::uint8_t* header = data + pos;
        const std::uint32_t chunk_size = read_u32(header + 4);
        const std::size_t body = pos + 8;
        if (chunk_size > size - body) {
            return parse_error("chunk extends past the end of the file");
        }
        const std::uint8_t* chunk = data + body;

        if (std::memcmp(header, "fmt ", 4) == 0) {
            if (chunk_size < 16) {
                return parse_error("fmt chunk is too small");
            }
            tag = read_u16(chunk);
            channels = read_u16(chunk + 2);
            sample_rate = read_u32(chunk + 4);
            block_align = read_u16(chunk + 12);
            bits = read_u16(chunk + 14);
            if (tag == kTagExtensible) {
                if (chunk_size < 40) {
                    return parse_error("extensible fmt chunk is too small");
                }
                // The first two bytes of the subformat GUID hold the format tag.
                tag = read_u16(chunk + 24);
            }
            if (channels == 0 || channels > kMaxChannels) {
                return parse_error("channel count must be 1..8");
            }
            if (sample_rate < kMinSampleRate || sample_rate > kMaxSampleRate) {
                return parse_error("sample rate must be 8000..768000 Hz");
            }
            const bool pcm_ok =
                tag == kTagPcm && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
            const bool float_ok = tag == kTagFloat && bits == 32;
            if (!pcm_ok && !float_ok) {
                return Error{ErrorCode::Unsupported,
                             "only PCM 8/16/24/32 and float32 WAV files are supported"};
            }
            if (block_align != channels * (bits / 8)) {
                return parse_error("block align does not match channels and bit depth");
            }
            have_fmt = true;
        } else if (std::memcmp(header, "data", 4) == 0) {
            if (!have_fmt) {
                return parse_error("data chunk comes before fmt chunk");
            }
            if (chunk_size == 0) {
                return parse_error("data chunk is empty");
            }
            if (chunk_size % block_align != 0) {
                return parse_error("data size is not a whole number of frames");
            }
            AudioAsset asset;
            asset.sample_rate = sample_rate;
            asset.channels = channels;
            const std::size_t sample_bytes = bits / 8;
            const std::size_t count = chunk_size / sample_bytes;
            asset.samples.resize(count);
            for (std::size_t i = 0; i < count; ++i) {
                asset.samples[i] = decode_sample(chunk + i * sample_bytes, tag, bits);
            }
            return asset;
        }

        pos = body + chunk_size + (chunk_size & 1u); // chunks are padded to even sizes
    }
    return parse_error("no data chunk");
}

Result<std::vector<std::uint8_t>> write_wav(const AudioAsset& asset, WavSampleFormat format) {
    if (asset.sample_rate < kMinSampleRate || asset.sample_rate > kMaxSampleRate) {
        return Error{ErrorCode::InvalidArgument, "sample rate must be 8000..768000 Hz"};
    }
    if (asset.channels == 0 || asset.channels > kMaxChannels) {
        return Error{ErrorCode::InvalidArgument, "asset must have 1..8 channels"};
    }
    if (asset.samples.empty() || asset.samples.size() % asset.channels != 0) {
        return Error{ErrorCode::InvalidArgument,
                     "asset samples must be non-empty and a whole number of frames"};
    }

    const std::uint32_t bytes_per_sample = format == WavSampleFormat::Pcm16 ? 2u : 4u;
    const std::uint64_t data_size =
        static_cast<std::uint64_t>(asset.samples.size()) * bytes_per_sample;
    constexpr std::uint64_t kHeaderSize = 36; // RIFF header through the data chunk header, minus 8
    if (data_size > std::numeric_limits<std::uint32_t>::max() - kHeaderSize) {
        return Error{ErrorCode::ResourceExhausted,
                     "audio is too large for a RIFF file (4 GiB limit)"};
    }
    const auto data_bytes = static_cast<std::uint32_t>(data_size);
    const auto block_align = static_cast<std::uint16_t>(asset.channels * bytes_per_sample);

    std::vector<std::uint8_t> out;
    out.reserve(static_cast<std::size_t>(44 + data_size));
    push_tag(out, "RIFF");
    push_u32(out, static_cast<std::uint32_t>(kHeaderSize) + data_bytes);
    push_tag(out, "WAVE");
    push_tag(out, "fmt ");
    push_u32(out, 16);
    push_u16(out, format == WavSampleFormat::Pcm16 ? kTagPcm : kTagFloat);
    push_u16(out, asset.channels);
    push_u32(out, asset.sample_rate);
    push_u32(out, asset.sample_rate * block_align);
    push_u16(out, block_align);
    push_u16(out, static_cast<std::uint16_t>(bytes_per_sample * 8));
    push_tag(out, "data");
    push_u32(out, data_bytes);

    for (const float raw : asset.samples) {
        const float sample = std::isfinite(raw) ? raw : 0.0f;
        if (format == WavSampleFormat::Pcm16) {
            const float clipped = std::clamp(sample, -1.0f, 1.0f);
            const auto q = static_cast<std::int16_t>(std::lround(clipped * 32767.0f));
            push_u16(out, static_cast<std::uint16_t>(q));
        } else {
            push_u32(out, std::bit_cast<std::uint32_t>(sample));
        }
    }
    return out;
}

Result<AudioAsset> read_wav_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return Error{ErrorCode::IoError, "cannot open WAV file for reading"};
    }
    file.seekg(0, std::ios::end);
    const std::streamoff length = file.tellg();
    file.seekg(0, std::ios::beg);
    if (length < 0) {
        return Error{ErrorCode::IoError, "cannot determine WAV file size"};
    }
    if (static_cast<std::uint64_t>(length) > kMaxWavFileBytes) {
        return Error{ErrorCode::ResourceExhausted, "WAV file is larger than the 1 GiB limit"};
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    if (!bytes.empty() && !file.read(reinterpret_cast<char*>(bytes.data()), length)) {
        return Error{ErrorCode::IoError, "failed to read WAV file"};
    }
    return read_wav(bytes);
}

Status write_wav_file(const std::string& path, const AudioAsset& asset, WavSampleFormat format) {
    auto encoded = write_wav(asset, format);
    if (!encoded.ok()) {
        return encoded.error();
    }
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        return Error{ErrorCode::IoError, "cannot open WAV file for writing"};
    }
    const std::vector<std::uint8_t>& out = encoded.value();
    file.write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
    if (!file) {
        return Error{ErrorCode::IoError, "failed to write WAV file"};
    }
    return std::monostate{};
}

} // namespace av::arrange
