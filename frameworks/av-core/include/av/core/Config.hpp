#pragma once

#include "av/core/Result.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace av::core {

// Key/value configuration with typed accessors.
//
// Text format (INI-like):
//   # comment, ; comment
//   key = value
//   [section]          keys below are stored as "section.key"
//   name = "quoted value"
//
// Parsing is all-or-nothing: on error the configuration is left unchanged.
class Config {
public:
    // Files larger than this are rejected before they are read (ResourceExhausted).
    static constexpr std::uintmax_t kMaxFileBytes = 1024 * 1024;

    Status parse(std::string_view text);
    Status load_file(const std::filesystem::path& path);

    void set(std::string key, std::string value);
    [[nodiscard]] bool contains(std::string_view key) const;
    [[nodiscard]] std::size_t size() const noexcept { return values_.size(); }

    [[nodiscard]] Result<std::string> get_string(std::string_view key) const;
    [[nodiscard]] Result<std::int64_t> get_int(std::string_view key) const;
    [[nodiscard]] Result<double> get_double(std::string_view key) const;
    // Accepts true/false, yes/no, on/off and 1/0 (case-insensitive).
    [[nodiscard]] Result<bool> get_bool(std::string_view key) const;

private:
    std::map<std::string, std::string, std::less<>> values_;
};

} // namespace av::core
