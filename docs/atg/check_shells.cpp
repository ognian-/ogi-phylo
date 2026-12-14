// Standalone check of a shell packing on a supplied, already pinned projection.
// Input: n R, then one row per distinct genotype with
// k, k sorted nonreference codes (16 * site + allele mask), R layer labels.
// Label zero means no charge. Positive labels identify sets within one layer.
// The empty row is the fixed reference. This does not verify Source identity
// or any separate proof on the complementary coordinates.
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

long long number(long long limit) {
    long long value;
    require(bool(std::cin >> value) && value >= 0 && value <= limit, "invalid field");
    return value;
}

struct AtRadius {
    int label = 0;
    int above = 0;  // identifier of the first charged set at any larger radius
};

struct Visit {
    int row;
    int allele;
};

int check() {
    const int n = int(number(40000)), R = int(number(512));
    require(n && n * R <= 2000000, "invalid dimensions");
    const int stride = R + 1;
    std::vector<AtRadius> marks(n * stride);
    std::vector<int> next((n + 1) * stride, -1), size(next.size());
    std::map<long long, std::vector<Visit>> postings;
    std::vector<int> length(n), distance(n);
    int references = 0, floor = n - 1, remaining = 4000000;
    long long pair_visits = 0;
    for (int i = 0; i < n; ++i) {
        const int k = length[i] = int(number(remaining));
        remaining -= k;
        if (!k) ++references;
        for (int j = 0; j < i; ++j) distance[j] = k + length[j];
        long long previous = 0;
        for (int t = 0; t < k; ++t) {
            const auto code = number(std::numeric_limits<long long>::max());
            const auto site = code / 16;
            const int allele = int(code % 16);
            require(site > previous && allele && !(allele & (allele - 1)),
                    "invalid site order or nonsingleton mask");
            previous = site;
            auto& at = postings[site];
            pair_visits += static_cast<long long>(at.size());
            require(postings.size() <= 500000 && pair_visits <= 6000000000LL,
                    "posting budget exceeded");
            // A shared coordinate contributes zero or one, instead of two.
            for (const Visit v : at) distance[v.row] -= 1 + (v.allele == allele);
            at.push_back({i, allele});
        }

        auto* current = &marks[i * stride];
        for (int r = 1; r <= R; ++r) current[r].label = int(number(n));
        int suffix = 0;
        for (int r = R; r >= 0; --r) {
            current[r].above = suffix;
            if (!current[r].label) continue;
            const int id = r * (n + 1) + current[r].label;
            // Every member must have the same next selected ancestor.
            // Inductively that enforces equality of the entire higher suffix.
            if (next[id] < 0) {
                next[id] = suffix;
                ++floor;
            }
            require(next[id] == suffix, "sets cross between layers");
            require(++size[id] < n, "charged whole set");
            suffix = id;
        }
        for (int j = 0; j < i; ++j) {
            const int d = distance[j];
            require(d > 0, "duplicate projected genotype");
            if (d > 2 * R) continue;
            const int q = d / 2;
            const auto a = current[q], b = marks[j * stride + q];
            // At r > floor(d/2) a charged set cannot separate this pair.
            // At d = 2r at most one side may be charged if labels differ.
            require(a.above == b.above, "outside point too close to charged set");
            require(d % 2 || !a.label || !b.label || a.label == b.label,
                    "charged sets touch at the same radius");
        }
    }
    require(references == 1, "missing or repeated reference");
    std::cin >> std::ws;
    require(std::cin.eof() && !std::cin.bad(), "trailing data or read failure");
    return floor;
}
}  // namespace

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    try {
        std::cout << check() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "invalid shell proof: " << e.what() << '\n';
        return 2;
    }
}
