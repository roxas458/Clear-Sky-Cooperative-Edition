#pragma once
#include <cstdint>
#include <string>

namespace csce_exit {
// Keep existing route keys for normal names. Encode other native byte
// strings deterministically without relying on process-local hash seeds.
// Graph GUID, destination vertex and node are appended separately.
inline std::string token(const char* raw) {
    if (!raw || !*raw) return "unnamed";
    const std::string name(raw);
    if (name.size() <= 80 && name.find_first_not_of(
            "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == std::string::npos)
        return name;
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : name) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return "exit_" + std::to_string(hash);
}
}
