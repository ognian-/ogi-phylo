// Independent all-triples oracle for the A23 research harness.
// Input option lists carry indices of unrooted splits. The crossing masks
// are exactly those used by the signed d10 catalog. Only integer tests.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using Bits = std::uint64_t;
struct Event {
    int name, gap;
    std::vector<int> choices;
};
struct Split {
    int id;
    std::string hex_mask;
    bool forbids(int other) const {
        std::size_t offset = other / 4;
        if (offset >= hex_mask.size()) return false;
        const char ch = hex_mask[hex_mask.size() - 1 - offset];
        const int digit = ch < 'a' ? ch - '0' : ch - 'a' + 10;
        return (digit & (1 << (other % 4))) != 0;
    }
};

int main() {
    std::ios::sync_with_stdio(false);
    int s, m, n;
    if (!(std::cin >> s >> m >> n) || s < 0 || m < 0 || n < 0) return 1;
    std::vector<Split> splits(s);
    for (auto& x : splits) std::cin >> x.id >> x.hex_mask;
    const int width = (m + 63) / 64;
    std::vector<std::vector<int>> alternatives(m);
    std::vector<std::vector<Bits>> killed(s, std::vector<Bits>(width));
    for (int v = 0; v < m; ++v) {
        int count;
        std::cin >> count;
        if (!std::cin || count < 0) return 2;
        for (int j = 0; j < count; ++j) {
            int a;
            std::cin >> a;
            if (!std::cin || a < 0 || a >= s) return 2;
            alternatives[v].push_back(a);
            for (int i = 0; i < s; ++i) {
                if (splits[i].forbids(splits[a].id))
                    killed[i][v / 64] |= Bits{1} << (v % 64);
            }
        }
    }
    std::vector<std::vector<Bits>> reject(m, std::vector<Bits>(width));
    for (int v = 0; v < m; ++v)
        for (int a : alternatives[v])
            for (int j = 0; j < width; ++j) reject[v][j] |= killed[a][j];
    std::vector<Event> events(n);
    for (auto& e : events) {
        int count;
        std::cin >> e.name >> e.gap >> count;
        if (!std::cin || e.gap < 0 || e.gap >= 1000000000 || count <= 0) return 3;
        e.choices.resize(count);
        for (auto& x : e.choices)
            if (!(std::cin >> x) || x < 0 || x >= m) return 4;
    }
    std::sort(events.begin(),events.end(),[](const auto& a, const auto& b) { return a.gap < b.gap; });
    auto conflict = [&](int a, int b) {
        return (reject[a][b/64] >> (b%64)) & 1;
    };
    auto joined = [&](int i, int j, int k) {
        int u = events[i].choices.front(), v = events[j].choices.front(), w = events[k].choices.front();
        if (!conflict(u,v) && !conflict(u,w) && !conflict(v,w)) return true;
        std::array<int,3> slots{i,j,k};
        std::sort(slots.begin(),slots.end(),[&](int a, int b) {
            return events[a].choices.size() < events[b].choices.size();
        });
        for (int x : events[slots[0]].choices)
            for (int y : events[slots[1]].choices) {
                if (conflict(x,y)) continue;
                for (int z : events[slots[2]].choices)
                    if (!conflict(x,z) && !conflict(y,z)) return true;
            }
        return false;
    };
    std::uint64_t candidates = 0, missing = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            const int limit = 1000000000 - events[i].gap - events[j].gap;
            if (events[j].gap >= limit) break;
            for (int k = j + 1; k < n && events[k].gap < limit; ++k) {
                ++candidates;
                if (!joined(i,j,k)) {
                    ++missing;
                    std::cout << events[i].name << ' ' << events[j].name << ' ' << events[k].name << '\n';
                }
            }
        }
    std::cout << candidates << ' ' << missing << '\n';
}
