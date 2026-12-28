#include "MiniTest.hpp"
#include "av/arrange/Wav.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace av::arrange;
using av::core::ErrorCode;

namespace {

void put16(std::vector<std::uint8_t>& out, std::uint16_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFF));
    out.push_back(static_cast<std::uint8_t>(v >> 8));
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    put16(out, static_cast<std::uint16_t>(v & 0xFFFF));
    put16(out, static_cast<std::uint16_t>(v >> 16));
}

void put_tag(std::vector<std::uint8_t>& out, const char* tag) {
    out.insert(out.end(), tag, tag + 4);
}

// Builds a RIFF file with one fmt chunk and one data chunk, both given as raw bytes.
std::vector<std::uint8_t> build_wav(std::uint16_t tag, std::uint16_t channels, std::uint32_t rate,
                                    std::uint16_t bits, const std::vector<std::uint8_t>& data) {
    const auto block_align = static_cast<std::uint16_t>(channels * (bits / 8));
    std::vector<std::uint8_t> out;
    put_tag(out, "RIFF");
    put32(out, static_cast<std::uint32_t>(36 + data.size()));
    put_tag(out, "WAVE");
    put_tag(out, "fmt ");
    put32(out, 16);
    put16(out, tag);
    put16(out, channels);
    put32(out, rate);
    put32(out, rate * block_align);
    put16(out, block_align);
    put16(out, bits);
    put_tag(out, "data");
    put32(out, static_cast<std::uint32_t>(data.size()));
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

AudioAsset stereo_asset() {
    AudioAsset asset;
    asset.sample_rate = 48000;
    asset.channels = 2;
    asset.samples = {0.0f, 0.5f, -0.25f, 0.75f, 1.0f, -1.0f};
    return asset;
}

} // namespace

AV_TEST("Float32 WAV round trip is exact") {
    const AudioAsset asset = stereo_asset();
    auto bytes = write_wav(asset, WavSampleFormat::Float32);
    AV_CHECK(bytes.ok());
    auto back = read_wav(bytes.value());
    AV_CHECK(back.ok());
    AV_CHECK(back.value().sample_rate == 48000);
    AV_CHECK(back.value().channels == 2);
    AV_CHECK(back.value().samples == asset.samples);
}

AV_TEST("PCM16 WAV round trip is within one quantization step and clips to [-1, 1]") {
    AudioAsset asset = stereo_asset();
    asset.samples[4] = 2.0f; // clipped to 1.0 on write
    auto bytes = write_wav(asset, WavSampleFormat::Pcm16);
    AV_CHECK(bytes.ok());
    AV_CHECK_EQ(bytes.value().size(), std::size_t{44 + 12});
    auto back = read_wav(bytes.value());
    AV_CHECK(back.ok());
    for (std::size_t i = 0; i < asset.samples.size(); ++i) {
        const float expected = std::fmax(-1.0f, std::fmin(1.0f, asset.samples[i]));
        AV_CHECK(std::fabs(back.value().samples[i] - expected) <= 1.0f / 32767.0f + 1e-6f);
    }
}

AV_TEST("Reads 8, 16, 24 and 32-bit PCM with known values") {
    // 8-bit unsigned: 0x80 is 0, 0xFF is about +1.
    auto b8 = read_wav(build_wav(1, 1, 48000, 8, {0x80, 0xFF}));
    AV_CHECK(b8.ok());
    AV_CHECK(std::fabs(b8.value().samples[0]) < 1e-6f);
    AV_CHECK(b8.value().samples[1] > 0.99f);

    // 16-bit little endian: 0x8000 is -1.0.
    auto b16 = read_wav(build_wav(1, 1, 48000, 16, {0x00, 0x80, 0xFF, 0x7F}));
    AV_CHECK(b16.ok());
    AV_CHECK(b16.value().samples[0] == -1.0f);
    AV_CHECK(b16.value().samples[1] > 0.99f);

    // 24-bit: 0x800000 is -1.0, 0x400000 is +0.5.
    auto b24 = read_wav(build_wav(1, 1, 48000, 24, {0x00, 0x00, 0x80, 0x00, 0x00, 0x40}));
    AV_CHECK(b24.ok());
    AV_CHECK(b24.value().samples[0] == -1.0f);
    AV_CHECK(b24.value().samples[1] == 0.5f);

    // 32-bit PCM: 0x80000000 is -1.0.
    auto b32 = read_wav(build_wav(1, 1, 48000, 32, {0x00, 0x00, 0x00, 0x80}));
    AV_CHECK(b32.ok());
    AV_CHECK(b32.value().samples[0] == -1.0f);
}

AV_TEST("Reads WAVE_FORMAT_EXTENSIBLE float and skips unknown chunks") {
    std::vector<std::uint8_t> out;
    put_tag(out, "RIFF");
    put32(out, 0);
    put_tag(out, "WAVE");
    put_tag(out, "LIST"); // odd-sized unknown chunk, padded to even
    put32(out, 3);
    out.insert(out.end(), {'a', 'b', 'c', 0});
    put_tag(out, "fmt ");
    put32(out, 40);
    put16(out, 0xFFFE);
    put16(out, 1);
    put32(out, 44100);
    put32(out, 44100 * 4);
    put16(out, 4);
    put16(out, 32);
    put16(out, 22);               // cbSize
    put16(out, 32);               // valid bits
    put32(out, 4);                // channel mask
    put16(out, 3);                // subformat: IEEE float
    out.insert(out.end(), 14, 0); // rest of the GUID
    put_tag(out, "data");
    put32(out, 4);
    put32(out, 0x3F000000); // 0.5f
    auto asset = read_wav(out);
    AV_CHECK(asset.ok());
    AV_CHECK(asset.value().sample_rate == 44100);
    AV_CHECK(asset.value().samples.size() == 1);
    AV_CHECK(asset.value().samples[0] == 0.5f);
}

AV_TEST("Rejects malformed and unsupported WAV data") {
    AV_CHECK(read_wav(std::vector<std::uint8_t>{'R', 'I', 'F', 'F'}).error().code ==
             ErrorCode::ParseError);
    AV_CHECK(read_wav(build_wav(2, 1, 48000, 16, {0, 0})).error().code ==
             ErrorCode::Unsupported); // ADPCM
    AV_CHECK(read_wav(build_wav(1, 9, 48000, 16, {0, 0})).error().code == ErrorCode::ParseError);
    AV_CHECK(read_wav(build_wav(1, 1, 4000, 16, {0, 0})).error().code == ErrorCode::ParseError);
    AV_CHECK(read_wav(build_wav(1, 1, 48000, 16, {0, 0, 0})).error().code ==
             ErrorCode::ParseError); // ragged
    AV_CHECK(read_wav(build_wav(1, 1, 48000, 16, {})).error().code ==
             ErrorCode::ParseError); // empty

    // A chunk that claims more bytes than the file holds.
    auto truncated = build_wav(1, 1, 48000, 16, {0, 0, 0, 0});
    truncated.resize(truncated.size() - 2);
    AV_CHECK(read_wav(truncated).error().code == ErrorCode::ParseError);

    // Data before fmt.
    std::vector<std::uint8_t> reversed;
    put_tag(reversed, "RIFF");
    put32(reversed, 0);
    put_tag(reversed, "WAVE");
    put_tag(reversed, "data");
    put32(reversed, 2);
    put16(reversed, 0);
    AV_CHECK(read_wav(reversed).error().code == ErrorCode::ParseError);
}

AV_TEST("write_wav rejects invalid assets") {
    AudioAsset bad = stereo_asset();
    bad.channels = 9; // above the 8-channel limit
    AV_CHECK(write_wav(bad, WavSampleFormat::Pcm16).error().code == ErrorCode::InvalidArgument);
    AudioAsset empty;
    empty.sample_rate = 48000;
    empty.channels = 1;
    AV_CHECK(!write_wav(empty, WavSampleFormat::Float32).ok());
}

AV_TEST("WAV file helpers write then read the same audio") {
    const auto path = (std::filesystem::temp_directory_path() / "av_arrange_wav_test.wav").string();
    AudioAsset asset = stereo_asset();
    AV_CHECK(write_wav_file(path, asset, WavSampleFormat::Float32).ok());
    auto back = read_wav_file(path);
    AV_CHECK(back.ok());
    AV_CHECK(back.value().samples == asset.samples);
    std::filesystem::remove(path);
    AV_CHECK(read_wav_file(path).error().code == ErrorCode::IoError);
}
