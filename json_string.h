#pragma once
#include <cstdio>
#include <string>

namespace graph::detail {
inline std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        if (static_cast<unsigned char>(c) < 32) { char code[8]; std::snprintf(code, sizeof code, "\\u%04x", c); out += code; } else out += c;
    }
    return out + '"';
}
} // namespace graph::detail
