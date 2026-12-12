#include "common/Constants.h"
#include <array>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <cerrno>
#include <sys/random.h>
#endif

namespace nexora {
std::string generateRoomId() {
    std::array<unsigned char, 6> data{};
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, data.data(), static_cast<ULONG>(data.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        throw std::runtime_error("Windows random number generator failed.");
#else
    for (size_t pos = 0; pos < data.size();) {
        auto n = getrandom(data.data()+pos, data.size()-pos, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) throw std::runtime_error("System random number generator failed.");
        pos += static_cast<size_t>(n);
    }
#endif
    constexpr char hex[] = "0123456789ABCDEF";
    std::string id;
    for (auto c : data) { id += hex[c >> 4]; id += hex[c & 15]; }
    return id;
}
}
