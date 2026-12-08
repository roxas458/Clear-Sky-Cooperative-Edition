#pragma once
#include <algorithm>
#include <cstdint>
#include <sstream>
#include <string>

namespace csce_checkpoint {
constexpr size_t limit = 16 * 1024 * 1024;
constexpr size_t chunk = 4096;

// Corruption detection only; not authentication.
inline uint64_t checksum(const std::string& bytes){
    uint64_t h=14695981039346656037ULL;
    for(unsigned char c:bytes){h^=c;h*=1099511628211ULL;}
    return h;
}
inline bool header_ok(const std::string& bytes) {
    if (bytes.size() <= 12 || bytes.size() > limit) return false;
    auto word = [&](size_t offset) {
        uint32_t value = 0;
        for (unsigned i = 0; i < 4; ++i)
            value |= uint32_t(static_cast<unsigned char>(bytes[offset+i])) << (8*i);
        return value;
    };
    return word(0) == UINT32_MAX && word(4) == 7 && word(8) > 0 && word(8) <= 128*1024*1024;
}
inline std::string encode(const std::string& bytes, size_t offset) {
    static const char digits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = offset; i < std::min(bytes.size(), offset+chunk); ++i) {
        unsigned char c = bytes[i];
        out.push_back(digits[c >> 4]); out.push_back(digits[c & 15]);
    }
    return out;
}
inline bool decode(const std::string& hex, std::string& bytes) {
    if (hex.empty() || hex.size()%2 || hex.size() > 2*chunk) return false;
    auto digit = [](char c) { return c >= '0' && c <= '9' ? c-'0' :
        c >= 'a' && c <= 'f' ? c-'a'+10 : -1; };
    std::string part;
    for (size_t i=0; i<hex.size(); i+=2) {
        int a=digit(hex[i]), b=digit(hex[i+1]);
        if (a<0 || b<0) return false;
        part.push_back(static_cast<char>(16*a+b));
    }
    bytes.append(part);
    return true;
}
struct Store {
    uint64_t revision=0;
    size_t expected=0;
    std::string staged, published;
    void reset() { expected=0; staged.clear(); published.clear(); ++revision; }
    std::string process(unsigned id, unsigned host, std::istream& in) {
        std::string op, extra;
        size_t n;
        in >> op;
        if (op=="META" && !(in>>extra)) {
            if (published.empty()) return "ERR no_checkpoint";
            return "SAVE " + std::to_string(revision) + " " + std::to_string(published.size());
        }
        if (op=="GET") {
            uint64_t rev;
            if (!(in>>rev>>n) || in>>extra || rev!=revision || n>=published.size())
                return "ERR checkpoint_changed";
            return "DATA "+encode(published,n);
        }
        if (id!=host) return "ERR host_only";
        if (op=="START" && in>>n && !(in>>extra) && n>12 && n<=limit) {
            expected=n; staged.clear();
            return "OK START";
        }
        if (op=="PUT") {
            std::string hex;
            if (!(in>>n>>hex) || in>>extra || n!=staged.size() || n>=expected ||
                hex.size()/2>expected-n || !decode(hex,staged)) return "ERR chunk";
            return "OK PUT";
        }
        if (op=="COMMIT" && !(in>>extra) && expected==staged.size() && header_ok(staged)) {
            published.swap(staged); staged.clear(); expected=0; ++revision;
            return "OK COMMIT";
        }
        return "ERR checkpoint";
    }
};
}
