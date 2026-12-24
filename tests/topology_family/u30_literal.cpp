// Exhaust every unordered resolution, retaining small subtrees only.
// Input columns include the outside direction. State bit planes are
// independent of the four-bit Python profiles used for scheduling.
#include <array>
#include <bit>
#include <cstdint>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using Word = std::uint64_t;
using Planes = std::array<Word, 4>;
struct Message {
    std::vector<Planes> bases;
    unsigned cost = 0;
    explicit Message(unsigned words) : bases(words) {}
};

void join(Message &out, const Message &x, const Message &y) {
    unsigned price = x.cost + y.cost;
    for (unsigned w = 0; w < out.bases.size(); ++w) {
        const auto &a = x.bases[w];
        const auto &b = y.bases[w];
        auto &c = out.bases[w];
        Word change = ~Word{0};
        for (unsigned k = 0; k < 4; ++k) {
            c[k] = a[k] & b[k];
            change &= ~c[k];
        }
        for (unsigned k = 0; k < 4; ++k) c[k] |= (a[k] | b[k]) & change;
        price += std::popcount(change);
    }
    out.cost = price;
}

struct Literal {
    unsigned words, full;
    std::vector<std::vector<Message>> memo;
    using Visitor = std::function<void(const Message &)>;

    Literal(unsigned n, unsigned sites) :
        words((sites + 63) / 64), full((1u << n) - 1), memo(full + 1) {}

    void read(unsigned mask, unsigned sites) {
        auto &t = memo.at(mask).emplace_back(words);
        std::string hex;
        if (!(std::cin >> hex) || hex.size() != sites) throw std::runtime_error("width");
        for (unsigned i = 0; i < words * 64; ++i) {
            // Pad with a common state so that every bit has semantics.
            unsigned x = 1;
            if (i < sites) {
                char c = hex[i];
                x = c >= 'a' ? 10 + c - 'a' : c - '0';
                if (!x || x > 15) throw std::runtime_error("mask");
            }
            for (unsigned k = 0; k < 4; ++k)
                if (x >> k & 1u) t.bases[i / 64][k] |= Word{1} << (i % 64);
        }
    }

    void visit(unsigned m, const Visitor &emit) {
        if (!memo[m].empty()) {
            for (const auto &t : memo[m]) emit(t);
            return;
        }
        Message merged(words);
        const bool cache = std::popcount(m) <= 5;
        // Put the lowest leaf on the left. Iterate the nonempty
        // submasks of all remaining leaves as the right daughter.
        unsigned rest = m & (m - 1);
        for (unsigned b = rest; b; b = (b - 1) & rest) {
            unsigned a = m ^ b;
            if (std::popcount(a) < std::popcount(b)) {
                // Both child trees have the same treatment in join().
                // Stream the larger operand, replay the smaller one.
                children(b, a, merged, m, cache, emit);
            } else {
                children(a, b, merged, m, cache, emit);
            }
        }
    }

    void children(unsigned a, unsigned b, Message &tmp, unsigned mask,
                  bool cache, const Visitor &emit) {
        visit(a, [&](const Message &x) {
            visit(b, [&](const Message &y) {
                join(tmp, x, y);
                if (cache) memo[mask].push_back(tmp);
                emit(tmp);
            });
        });
    }
};

int main() {
    std::string name;
    unsigned n, width, offset;
    while (std::cin >> name >> n >> width >> offset) {
        if (n < 2 || n > 10 || !width || width > 100000) throw std::runtime_error("scope");
        Literal family(n, width);
        family.read(0, width);
        for (unsigned k = 0; k < n; ++k) family.read(1u << k, width);
        Message root(family.words);
        std::vector<std::uint64_t> histogram(n * width + 1);
        family.visit(family.full, [&](const Message &t) {
            join(root, t, family.memo[0].front());
            ++histogram.at(root.cost);
        });
        for (unsigned j = 0; j < histogram.size(); ++j)
            if (histogram[j]) std::cout << name << '\t' << offset + j << '\t' << histogram[j] << '\n';
        std::cout.flush();
    }
    if (!std::cin.eof()) throw std::runtime_error("input");
}
