#include "Constants.h"
#include <charconv>
#include <algorithm>
namespace nexora {
namespace {
// Decode exactly one Unicode scalar. Overlong forms, surrogate halves and NUL are invalid.
bool nextScalar(const std::string& s, size_t& pos, uint32_t& scalar) {
    unsigned char c = s[pos++];
    if (c < 128) { scalar = c; return c != 0; }
    if (c < 0xc2 || c > 0xf4) return false;
    const int n = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    scalar = c & (0x3f >> n);
    for (int i = 0; i < n; ++i) {
        if (pos == s.size()) return false;
        c = s[pos++];
        if ((c & 0xc0) != 0x80) return false;
        scalar = (scalar << 6) | (c & 0x3f);
    }
    return !(n == 2 && scalar < 0x800) && !(n == 3 && scalar < 0x10000)
        && !(scalar >= 0xd800 && scalar <= 0xdfff) && scalar <= 0x10ffff;
}
bool space(uint32_t c) {
    return (c >= 9 && c <= 13) || c == 32 || c == 0x85 || c == 0xa0 || c == 0x1680
        || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f
        || c == 0x205f || c == 0x3000;
}
Result invalid(std::string msg) { return Result::fail(ErrorCode::InvalidInput, std::move(msg)); }
}
bool validUtf8(const std::string& s) {
    uint32_t scalar;
    for (size_t pos = 0; pos < s.size();) if (!nextScalar(s, pos, scalar)) return false;
    return true;
}
std::string trim(const std::string& s) {
    size_t first = s.size(), end = 0;
    for (size_t pos = 0; pos < s.size();) {
        size_t start = pos;
        uint32_t c;
        if (!nextScalar(s, pos, c)) return s; // preserve malformed input for validation
        if (!space(c)) { first = std::min(first, start); end = pos; }
    }
    return end ? s.substr(first, end-first) : std::string();
}
Result validateUsername(const std::string& name) {
    auto s = trim(name);
    if (s.empty()) return invalid("Enter a username to continue.");
    if (s.size() > MaxUsernameBytes) return invalid("Use a shorter username (49 UTF-8 bytes maximum).");
    for (size_t pos = 0; pos < s.size();) {
        uint32_t c;
        if (!nextScalar(s, pos, c) || c < 32 || (c >= 127 && c <= 159) || c == 0x2028 || c == 0x2029)
            return invalid("Enter a valid single-line username.");
    }
    return {};
}
Result validateMessage(const std::string& s) {
    if (s.size() > MaxMessageBytes) return invalid("Message exceeds 255 UTF-8 bytes.");
    if (!validUtf8(s) || trim(s).empty()) return invalid("Enter a non-empty UTF-8 message.");
    return {};
}
Result validatePort(int port) {
    return port > 0 && port <= 65535 ? Result{} : invalid("Enter a port between 1 and 65535.");
}
Result validateIPv4(const std::string& ip) {
    const char* p = ip.data();
    const char* end = p + ip.size();
    for (int i = 0; i < 4; ++i) {
        unsigned value;
        auto [next, ec] = std::from_chars(p, end, value);
        if (ec != std::errc() || value > 255 || (next-p > 1 && *p == '0')
            || (i < 3 ? next == end || *next != '.' : next != end))
            return invalid("Enter an IPv4 address such as 192.168.1.10.");
        if (i < 3) p = next+1;
    }
    return {};
}
Result validateRoomId(const std::string& id) {
    if (id.empty() || id.size() > 32 || id.find_first_not_of(
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz") != std::string::npos)
        return invalid("Enter a room ID of 1 to 32 letters or digits.");
    return {};
}
}
