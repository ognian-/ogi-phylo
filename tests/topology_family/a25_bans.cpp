// Fast input path to both A23 polynomial recurrences. Local forbidden masks
// may refer to any of the original 297 tips even at a small multifurcation.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>

extern "C" int a23_bans(unsigned, unsigned, const uint16_t*, const unsigned char*,
                        int, char*, unsigned);

namespace {
constexpr unsigned words = 5, max_masks = 128;
using Clade = std::array<uint64_t, words>;

unsigned width(const Clade& a) {
    unsigned sum = 0;
    for (auto v : a) sum += std::popcount(v);
    return sum;
}

// Equality of this ordered, width-labelled incidence graph suffices for
// equality of the two polynomial inputs. Never identify by hash alone.
using Cache = std::unordered_map<std::string,std::string>;
thread_local Cache memo[2];
thread_local size_t footprint[2]{};
}

extern "C" int a25_bans(unsigned n, unsigned m, const unsigned char* input,
                        int fixed, char* output, unsigned capacity) {
    static_assert(std::endian::native == std::endian::little);
    if (!m || m>max_masks || n>320 || fixed<0 || fixed>1) return 1;
    try {
        Clade clades[max_masks];
        uint16_t widths[max_masks];
        unsigned char arcs[max_masks * max_masks];
        for (unsigned i=0;i<m;++i) {
            std::memcpy(clades[i].data(), input+words*8*i, words*8);
            widths[i] = width(clades[i]);
            arcs[i*m+i] = 1;
            for (unsigned j=0;j<i;++j) {
                uint64_t overlap = 0, outside = 0;
                for (unsigned k=0;k<words;++k) {
                    overlap |= clades[j][k]&clades[i][k];
                    outside |= clades[j][k]&~clades[i][k];
                }
                // Python supplies distinct masks in increasing width order.
                if (widths[j]>widths[i] || (!outside && widths[j]==widths[i])) return 2;
                arcs[j*m+i] = overlap!=0;
                arcs[i*m+j] = outside ? overlap!=0 : 2;
            }
        }
        std::string key(reinterpret_cast<const char*>(&n),sizeof(n));
        key.append(reinterpret_cast<const char*>(widths),sizeof(uint16_t)*m);
        key.append(reinterpret_cast<const char*>(arcs),m*m);
        auto& table = memo[fixed];
        if (auto hit=table.find(key); hit!=table.end()) {
            if (hit->second.size()>=capacity) return 3;
            std::memcpy(output,hit->second.c_str(),hit->second.size()+1);
            return 0;
        }
        int status = a23_bans(n,m,widths,arcs,fixed,output,capacity);
        if (!status) {
            if (footprint[fixed] >= 64u*1024*1024) {
                table.clear();
                footprint[fixed] = 0;
            }
            footprint[fixed] += key.size()+std::strlen(output)+128;
            table.emplace(std::move(key),output);
        }
        return status;
    } catch (...) { return 4; }
}
