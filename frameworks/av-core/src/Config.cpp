#include "av/core/Config.hpp"

#include <cctype>
#include <charconv>
#include <fstream>
#include <sstream>
#include <system_error>

namespace av::core {

namespace {

[[nodiscard]] bool is_space(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

[[nodiscard]] std::string_view trim(std::string_view text) noexcept {
    while (!text.empty() && is_space(text.front())) {
        text.remove_prefix(1);
    }
    while (!text.empty() && is_space(text.back())) {
        text.remove_suffix(1);
    }
    return text;
}

[[nodiscard]] std::string to_lower(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

[[nodiscard]] Error parse_error(std::size_t line_no, std::string_view what) {
    return Error{ErrorCode::ParseError,
                 "line " + std::to_string(line_no) + ": " + std::string(what)};
}

} // namespace

Status Config::parse(std::string_view text) {
    std::map<std::string, std::string, std::less<>> staged = values_;
    std::string section;
    std::size_t line_no = 0;

    while (!text.empty()) {
        const std::size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);
        text = (newline == std::string_view::npos) ? std::string_view{} : text.substr(newline + 1);
        ++line_no;

        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';') {
            continue;
        }

        if (line.front() == '[') {
            if (line.size() < 3 || line.back() != ']') {
                return parse_error(line_no, "malformed section header");
            }
            section = std::string(trim(line.substr(1, line.size() - 2)));
            continue;
        }

        const std::size_t equals = line.find('=');
        if (equals == std::string_view::npos) {
            return parse_error(line_no, "expected 'key = value'");
        }

        const std::string_view key = trim(line.substr(0, equals));
        std::string_view value = trim(line.substr(equals + 1));
        if (key.empty()) {
            return parse_error(line_no, "empty key");
        }
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
            value = value.substr(1, value.size() - 2);
        }

        std::string full_key =
            section.empty() ? std::string(key) : section + "." + std::string(key);
        staged.insert_or_assign(std::move(full_key), std::string(value));
    }

    values_ = std::move(staged);
    return std::monostate{};
}

Status Config::load_file(const std::filesystem::path& path) {
    std::error_code size_ec;
    const std::uintmax_t size = std::filesystem::file_size(path, size_ec);
    if (size_ec) {
        return Error{ErrorCode::IoError, "cannot stat configuration file: " + path.string()};
    }
    if (size > kMaxFileBytes) {
        return Error{ErrorCode::ResourceExhausted,
                     "configuration file exceeds 1 MiB: " + path.string()};
    }

    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return Error{ErrorCode::IoError, "cannot open configuration file: " + path.string()};
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    if (file.bad()) {
        return Error{ErrorCode::IoError, "cannot read configuration file: " + path.string()};
    }
    return parse(buffer.str());
}

void Config::set(std::string key, std::string value) {
    values_.insert_or_assign(std::move(key), std::move(value));
}

bool Config::contains(std::string_view key) const {
    return values_.find(key) != values_.end();
}

Result<std::string> Config::get_string(std::string_view key) const {
    const auto it = values_.find(key);
    if (it == values_.end()) {
        return Error{ErrorCode::NotFound, "missing configuration key: " + std::string(key)};
    }
    return it->second;
}

Result<std::int64_t> Config::get_int(std::string_view key) const {
    auto text = get_string(key);
    if (!text) {
        return text.error();
    }
    const std::string& raw = text.value();
    std::int64_t out = 0;
    const char* begin = raw.data();
    const char* end = raw.data() + raw.size();
    const auto [ptr, ec] = std::from_chars(begin, end, out);
    if (ec != std::errc{} || ptr != end) {
        return Error{ErrorCode::ParseError, "not an integer: " + std::string(key)};
    }
    return out;
}

Result<double> Config::get_double(std::string_view key) const {
    auto text = get_string(key);
    if (!text) {
        return text.error();
    }
    const std::string& raw = text.value();
    double out = 0.0;
    const char* begin = raw.data();
    const char* end = raw.data() + raw.size();
    const auto [ptr, ec] = std::from_chars(begin, end, out);
    if (ec != std::errc{} || ptr != end) {
        return Error{ErrorCode::ParseError, "not a number: " + std::string(key)};
    }
    return out;
}

Result<bool> Config::get_bool(std::string_view key) const {
    auto text = get_string(key);
    if (!text) {
        return text.error();
    }
    const std::string lowered = to_lower(text.value());
    if (lowered == "true" || lowered == "yes" || lowered == "on" || lowered == "1") {
        return true;
    }
    if (lowered == "false" || lowered == "no" || lowered == "off" || lowered == "0") {
        return false;
    }
    return Error{ErrorCode::ParseError, "not a boolean: " + std::string(key)};
}

} // namespace av::core
