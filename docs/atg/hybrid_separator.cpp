// Fast discovery of cheap binary circuits in the pinned small panels.
// This is an optional untrusted proposer. hybrid.py reconstructs every selected
// submatrix from the original observations and verifies its nullity afresh.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {
constexpr int N = 1024, K = 4;
constexpr double eps = 1e-6;
using word = std::uint64_t;
struct Block {
    std::vector<int> label;
    std::vector<double> cost;
};
struct Row {
    std::array<word, K * N / 64> left;
    std::array<word, N / 64> right;
};
struct Entry {
    std::array<int, K> labels{};
    double price = 0;
    bool operator<(const Entry &b) const {
        return price == b.price ? labels < b.labels : price < b.price;
    }
};
using Set = std::vector<int>;

int integer(int lo, int hi) {
    int v;
    if (!(std::cin >> v) || v < lo || v > hi)
        throw std::runtime_error("invalid input");
    return v;
}

Row pivots[K * N];
int ids[K * N], index_in_block[K * N];
double price[K * N];

void emit(const Set &s, int k) {
    std::cout << k;
    for (int v : s)
        std::cout << ' ' << ids[v] << ' ' << index_in_block[v];
    std::cout << '\n';
}

void discover(const std::vector<Block> &blocks, const Set &group, int n) {
    const int m = int(group.size());
    std::array<Entry, N> entries;
    int width = 0;
    for (int p = 0; p < m; ++p) {
        const auto &b = blocks[group[p]];
        for (int t = 0; t < n; ++t) {
            entries[t].labels[p] = width + b.label[t];
            entries[t].price += b.cost[b.label[t]];
        }
        for (int i = 0; i < int(b.cost.size()); ++i, ++width) {
            ids[width] = group[p];
            index_in_block[width] = i;
            price[width] = b.cost[i];
        }
    }
    // Eliminate duplicate named tuples before counting dependencies.
    std::sort(entries.begin(), entries.begin() + n);
    n = int(std::unique(entries.begin(), entries.begin() + n,
                        [](const auto &a, const auto &b) { return a.labels == b.labels; }) -
            entries.begin());
    if (n < 4)
        return;

    std::array<bool, K * N> active{};
    std::array<int, K * N> count{}, seen{};
    std::vector<Set> deps;
    for (int i = 0; i < n; ++i) {
        const int right = 1 + i / 64;
        Row row;
        int high = entries[i].labels[m - 1] / 64;
        std::fill_n(row.left.begin(), high + 1, 0);
        std::fill_n(row.right.begin(), right, 0);
        for (int p = 0; p < m; ++p) {
            int v = entries[i].labels[p];
            row.left[v / 64] |= word(1) << (v % 64);
        }
        row.right[i / 64] = word(1) << (i % 64);
        bool dependent = true;
        while (true) {
            while (high >= 0 && !row.left[high])
                --high;
            if (high < 0)
                break;
            int k = high * 64 + 63 - std::countl_zero(row.left[high]);
            auto &base = pivots[k];
            if (!active[k]) {
                active[k] = true;
                std::copy_n(row.left.begin(), high + 1, base.left.begin());
                std::copy_n(row.right.begin(), right, base.right.begin());
                std::fill(base.right.begin() + right, base.right.end(), 0);
                dependent = false;
                break;
            }
            for (int j = 0; j <= high; ++j)
                row.left[j] ^= base.left[j];
            for (int j = 0; j < right; ++j)
                row.right[j] ^= base.right[j];
        }
        if (!dependent)
            continue;
        Set labels;
        double cost = 0;
        for (int j = 0; j < right; ++j)
            for (word v = row.right[j]; v; v &= v - 1) {
                const auto &e = entries[64 * j + std::countr_zero(v)];
                for (int p = 0; p < m; ++p) {
                    const auto a = e.labels[p];
                    if (seen[a] == i + 1)
                        continue;
                    seen[a] = i + 1;
                    labels.push_back(a);
                    cost += price[a];
                    ++count[a];
                }
            }
        if (cost < 1 - eps)
            emit(labels, 1);
        deps.push_back(std::move(labels));
    }

    // Every subcollection of fundamental circuits is linearly independent.
    // Charge their combined nullity once on the union of their labels.
    if (deps.size() < 2)
        return;
    auto offer = [&](int debit) {
        double cost = 0;
        Set support;
        for (int i = 0; i < width; ++i)
            if (count[i]) {
                cost += price[i];
                support.push_back(i);
            }
        if (cost < debit - eps)
            emit(support, debit);
    };
    offer(int(deps.size()));
    const auto original = deps.size();
    while (deps.size() > 1) {
        double best = 1 + eps;
        int remove = -1;
        for (int j = 0; j < int(deps.size()); ++j) {
            double cost = 0;
            for (int a : deps[j])
                if (count[a] == 1)
                    cost += price[a];
            if (cost <= best)
                continue;
            best = cost;
            remove = j;
        }
        if (remove < 0)
            break;
        for (int a : deps[remove])
            --count[a];
        deps.erase(deps.begin() + remove);
    }
    if (deps.size() > 1 && deps.size() != original)
        offer(int(deps.size()));
}
} // namespace

int main() try {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    int n = integer(1, N), blocks = integer(1, 10000);
    std::vector<Block> data(blocks);
    for (auto &b : data) {
        int k = integer(1, n);
        for (int i = 0; i < n; ++i)
            b.label.push_back(integer(0, k - 1));
        for (int i = 0; i < k; ++i) {
            double v;
            if (!(std::cin >> v) || !std::isfinite(v))
                return 1;
            b.cost.push_back(v);
        }
    }
    int choices = integer(0, 1000000);
    for (int i = 0; i < choices; ++i) {
        Set group(integer(2, K));
        for (auto &b : group)
            b = integer(0, blocks - 1);
        discover(data, group, n);
    }
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
