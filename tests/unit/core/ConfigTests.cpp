#include "MiniTest.hpp"
#include "av/core/Config.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

using av::core::Config;
using av::core::ErrorCode;

AV_TEST("Config parses keys, comments and sections") {
    Config config;
    const auto status = config.parse("# top comment\n"
                                     "name = AudioVision\n"
                                     "; another comment\n"
                                     "[audio]\n"
                                     "sample_rate = 48000\n"
                                     "buffer = \"256\"\n");

    AV_CHECK(status.ok());
    AV_CHECK_EQ(config.get_string("name").value(), std::string("AudioVision"));
    AV_CHECK_EQ(config.get_int("audio.sample_rate").value(), std::int64_t{48000});
    AV_CHECK_EQ(config.get_string("audio.buffer").value(), std::string("256"));
    AV_CHECK(!config.contains("sample_rate"));
}

AV_TEST("Later values override earlier ones") {
    Config config;
    AV_CHECK(config.parse("gain = 1\ngain = 2\n").ok());
    AV_CHECK_EQ(config.get_int("gain").value(), std::int64_t{2});
}

AV_TEST("Typed getters parse integers, doubles and booleans") {
    Config config;
    config.set("i", "-17");
    config.set("d", "0.75");
    config.set("b_on", "Yes");
    config.set("b_off", "off");

    AV_CHECK_EQ(config.get_int("i").value(), std::int64_t{-17});
    AV_CHECK_EQ(config.get_double("d").value(), 0.75);
    AV_CHECK(config.get_bool("b_on").value());
    AV_CHECK(!config.get_bool("b_off").value());
}

AV_TEST("Typed getters report ParseError for wrong types") {
    Config config;
    config.set("text", "abc");
    AV_CHECK(config.get_int("text").error().code == ErrorCode::ParseError);
    AV_CHECK(config.get_double("text").error().code == ErrorCode::ParseError);
    AV_CHECK(config.get_bool("text").error().code == ErrorCode::ParseError);
}

AV_TEST("Missing keys report NotFound") {
    Config config;
    AV_CHECK(config.get_string("nope").error().code == ErrorCode::NotFound);
}

AV_TEST("Parse errors report the line number and leave the config unchanged") {
    Config config;
    config.set("keep", "1");
    const auto status = config.parse("added = 2\nthis line is broken\n");

    AV_CHECK(!status.ok());
    AV_CHECK(status.error().code == ErrorCode::ParseError);
    AV_CHECK(status.error().message.find("line 2") != std::string::npos);
    AV_CHECK(!config.contains("added"));
    AV_CHECK(config.contains("keep"));
}

AV_TEST("Malformed section header and empty key are rejected") {
    Config config;
    AV_CHECK(config.parse("[broken\n").error().code == ErrorCode::ParseError);
    AV_CHECK(config.parse(" = value\n").error().code == ErrorCode::ParseError);
}

AV_TEST("load_file reports IoError for a missing file") {
    Config config;
    const auto status = config.load_file("this/file/does/not/exist.cfg");
    AV_CHECK(status.error().code == ErrorCode::IoError);
}

AV_TEST("load_file reads a configuration file from disk") {
    const auto path = std::filesystem::temp_directory_path() / "av_core_config_test.cfg";
    {
        std::ofstream out(path);
        out << "[ui]\ntheme = dark\n";
    }
    Config config;
    const auto status = config.load_file(path);
    std::filesystem::remove(path);

    AV_CHECK(status.ok());
    AV_CHECK_EQ(config.get_string("ui.theme").value(), std::string("dark"));
}

AV_TEST("load_file rejects files above the size cap before reading them") {
    const auto path = std::filesystem::temp_directory_path() / "av_core_config_big.cfg";
    {
        std::ofstream out(path, std::ios::binary);
        std::string filler(Config::kMaxFileBytes + 1, '#');
        out << filler;
    }
    Config config;
    const auto status = config.load_file(path);
    std::filesystem::remove(path);

    AV_CHECK(!status.ok());
    AV_CHECK(status.error().code == ErrorCode::ResourceExhausted);
    AV_CHECK_EQ(config.size(), std::size_t{0});
}

AV_TEST(
    "Config parser on 5000 deterministic random inputs never crashes and reports only ParseError") {
    std::uint32_t state = 0x12345678u;
    auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state;
    };

    bool only_parse_errors = true;
    for (int round = 0; round < 5000; ++round) {
        const std::size_t length = next() % 128;
        std::string text;
        text.reserve(length);
        for (std::size_t i = 0; i < length; ++i) {
            text.push_back(static_cast<char>(next() >> 24));
        }
        Config config;
        const auto status = config.parse(text);
        if (!status.ok() && status.error().code != ErrorCode::ParseError) {
            only_parse_errors = false;
        }
    }
    AV_CHECK(only_parse_errors);
}
