// Independent literal optimum oracle. Treat the charged exterior as a tip.
// Enumerate all three branches of an unrooted tree at its leaf centroid.
// No profile merging, daughter screening or reuse of the proposed grammar.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using Word = std::uint64_t;
using Bases = std::array<Word, 4>;
struct Message {
    unsigned price = 0;
    std::vector<Bases> states;
    explicit Message(unsigned words) : states(words) {}
};

struct Oracle {
    unsigned n, width, words, full, best;
    Word winners = 0, pairs = 0, kept = 0, triples = 0;
    std::vector<std::vector<Message>> rows;

    Oracle(unsigned tips, unsigned sites, unsigned cap)
        : n(tips), width(sites), words((sites+63)/64), full((1u<<n)-1), best(cap), rows(full+1) {}

    void read(unsigned bit) {
        auto &m = rows.at(bit).emplace_back(words);
        std::string hex;
        if (!(std::cin >> hex) || hex.size() != width) throw std::runtime_error("invalid sequence");
        for (unsigned i = 0; i < 64*words; ++i) {
            char c = i < width ? hex[i] : '1';
            unsigned a = c >= 'a' ? c-'a'+10 : c-'0';
            if (!a || a > 15) throw std::runtime_error("invalid state mask");
            for (unsigned b = 0; b < 4; ++b)
                if (a & (1u<<b)) m.states[i/64][b] |= Word{1}<<(i%64);
        }
    }

    // Ignore ambiguous exterior observations. A site with d forced
    // states already needs d-1 extra changes. If none are optimal at
    // the branch root, the extra charge is at least d.
    void branch(unsigned mask) {
        Message z(words);
        std::vector<Bases> forced(words);
        for (unsigned bit = 1; bit <= full; bit <<= 1) if (!(mask & bit)) {
            const auto &m = rows[bit].front();
            for (unsigned w = 0; w < words; ++w) {
                const auto &t = m.states[w];
                for (unsigned i = 0; i < 4; ++i)
                    forced[w][i] |= t[i] & ~(t[(i+1)%4] | t[(i+2)%4] | t[(i+3)%4]);
            }
        }
        unsigned distinct = 0;
        for (auto &row : forced) for (Word x : row) distinct += std::popcount(x);
        auto &out = rows[mask];
        unsigned rest = mask & (mask-1);
        for (unsigned a = rest; a; a = (a-1)&rest) {
            for (const auto &x : rows[a]) for (const auto &y : rows[mask^a]) {
                ++pairs;
                z.price = x.price+y.price;
                if (z.price > best) continue;
                unsigned hit = 0;
                for (unsigned w = 0; w < words; ++w) {
                    const auto &l = x.states[w], &r = y.states[w];
                    auto &s = z.states[w];
                    Word change = ~Word{0}, present = 0;
                    for (unsigned i = 0; i < 4; ++i) {
                        s[i] = l[i]&r[i];
                        change &= ~s[i];
                    }
                    z.price += std::popcount(change);
                    for (unsigned i = 0; i < 4; ++i) {
                        s[i] |= (l[i]|r[i]) & change;
                        present |= s[i]&forced[w][i];
                    }
                    hit += std::popcount(present);
                }
                if (z.price+distinct-hit <= best) out.push_back(z);
            }
        }
        kept += out.size();
    }

    void centre(unsigned a, unsigned b, unsigned c) {
        for (const auto &x : rows[a]) for (const auto &y : rows[b]) for (const auto &z : rows[c]) {
            ++triples;
            unsigned score = x.price+y.price+z.price;
            for (unsigned w = 0; w < words && score <= best; ++w) {
                Word any = 0, all = 0;
                for (unsigned i = 0; i < 4; ++i) {
                    Word u = x.states[w][i], v = y.states[w][i], s = z.states[w][i];
                    all |= u&v&s;
                    any |= (u&v) | ((u|v)&s);
                }
                score += std::popcount(~all) + std::popcount(~any);
            }
            if (score < best) { best = score; winners = 0; }
            winners += score == best;
        }
    }

    bool eligible(unsigned m) const {
        unsigned twice = 2*std::popcount(m);
        // When an edge bisects the tips, keep its endpoint on the
        // exterior side. Bit 0 is the designated exterior direction.
        return twice < n || (twice == n && !(m & 1u));
    }

    void solve() {
        for (unsigned a = 1; a < full; ++a)
            if ((a & (a-1)) && eligible(a)) branch(a);
        for (unsigned a = 1; a < full; a += 2) {
            if (rows[a].empty()) continue;
            unsigned rest = full^a, choices = rest & (rest-1);
            for (unsigned b = choices; b; b = (b-1)&choices)
                if (!rows[b].empty() && !rows[rest^b].empty()) centre(a, b, rest^b);
        }
        if (!winners) throw std::runtime_error("no tree at supplied cap");
    }
};

int main() {
    std::string name;
    unsigned n, width, cap;
    while (std::cin >> name >> n >> width >> cap) {
        if (n < 3 || n > 11 || !width || width > 4096) throw std::runtime_error("oracle scope");
        Oracle o(n+1, width, cap);
        for (unsigned j = 0; j <= n; ++j) o.read(1u<<j);
        o.solve();
        std::cout << name << '\t' << o.best << '\t' << o.winners << '\t'
                  << o.pairs << '\t' << o.kept << '\t' << o.triples << '\n';
        std::cout.flush();
    }
    if (!std::cin.eof()) throw std::runtime_error("input");
}
