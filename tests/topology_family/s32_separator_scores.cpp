// Full aggregate Fitch replay of a named grammar. Standalone research checker.
// Each physical tree contributes one set and one minimum cost per character.
// No enumeration of internal ancestral assignments is involved.
#include <gmpxx.h>

#include <array>
#include <charconv>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
void require(bool b, const char* message) {
    if (!b) throw std::runtime_error(message);
}

using idx = std::uint32_t;
idx integer(std::string_view s) {
    idx result = 0;
    auto r = std::from_chars(s.data(), s.data() + s.size(), result);
    require(r.ec == std::errc{} && r.ptr == s.data() + s.size(), "invalid number");
    return result;
}

std::string_view take(std::string_view& s, char delim) {
    auto n = s.find(delim);
    auto x = s.substr(0, n);
    s.remove_prefix(n == std::string_view::npos ? s.size() : n + 1);
    require(!x.empty(), "empty field");
    return x;
}

struct Node {
    mpz_class mask, ways;
    idx begin, end, tip;
    char op;
};

struct Chart {
    std::vector<Node> nodes;
    std::vector<idx> refs;

    Chart(const std::string& path, std::size_t n) {
        std::ifstream in(path);
        std::string line;
        std::getline(in, line);
        require(line == "op\tmask\tcount\tchildren", "invalid header");
        while (std::getline(in, line)) {
            std::string_view row(line);
            auto op = take(row, '\t');
            require(op.size() == 1, "bad operation");
            Node x{};
            x.op = op[0];
            x.mask = mpz_class(std::string(take(row, '\t')), 16);
            x.ways = mpz_class(std::string(take(row, '\t')), 10);
            require(x.mask > 0 && x.ways > 0 && x.mask < (mpz_class(1) << n), "bad span");
            x.begin = static_cast<idx>(refs.size());
            if (row != "-") {
                while (!row.empty()) {
                    auto j = integer(take(row, ','));
                    require(j < nodes.size(), "forward reference");
                    refs.push_back(j);
                }
            }
            x.end = static_cast<idx>(refs.size());
            if (x.op == 'L') {
                require(x.begin == x.end && x.ways == 1 &&
                        mpz_popcount(x.mask.get_mpz_t()) == 1, "leaf");
                x.tip = static_cast<idx>(mpz_scan1(x.mask.get_mpz_t(), 0));
            } else if (x.op == 'J') {
                require(x.end - x.begin == 2, "join arity");
                const Node& a = nodes[refs[x.begin]];
                const Node& b = nodes[refs[x.begin + 1]];
                require((a.mask & b.mask) == 0 && (a.mask | b.mask) == x.mask &&
                        a.ways * b.ways == x.ways, "join multiplicity");
            } else {
                require(x.op == 'U' && x.end - x.begin >= 2, "union");
                mpz_class ways = 0;
                for (idx j = x.begin; j < x.end; ++j) {
                    const Node& a = nodes[refs[j]];
                    require(a.mask == x.mask, "union mask");
                    ways += a.ways;
                }
                require(ways == x.ways, "union multiplicity");
            }
            nodes.push_back(std::move(x));
        }
        require(!nodes.empty() && nodes.back().mask + 1 == mpz_class(1) << n, "cover");
    }
};

struct Profile {
    // At active binary sites A is always the observed UA color.
    mpz_class a, c, both, cost;
    unsigned pure = 0; // 1 or 2 if the entire span has one terminal color
};

void merge(Profile& p, const Profile& x, const Profile& y, const mpz_class& left,
           const mpz_class& right, const mpz_class& ways) {
    if (x.pure && x.pure == y.pure) {
        p.pure = x.pure;
        return;
    }
    p.pure = 0;
    if (x.pure && y.pure) {
        p.a = 0;
        p.c = 0;
        p.both = ways;
        p.cost = ways;
    } else if (x.pure || y.pure) {
        const auto pure = x.pure ? x.pure : y.pure;
        const Profile& z = x.pure ? y : x;
        const mpz_class& scale = x.pure ? left : right;
        p.both = scale * (pure == 1 ? z.c : z.a);
        p.a = p.c = 0;
        (pure == 1 ? p.a : p.c) = ways - p.both;
        p.cost = scale * z.cost + p.both;
    } else {
        p.a = x.a * (y.a + y.both) + x.both * y.a;
        p.c = x.c * (y.c + y.both) + x.both * y.c;
        p.both = ways - p.a - p.c;
        // The only nonpaying way to obtain both is both on both children.
        p.cost = x.cost * right + y.cost * left + p.both - x.both * y.both;
    }
}

using Clock = std::chrono::steady_clock;
auto nanos(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count();
}

void run(const std::string& root, const std::string& dest) {
    std::ifstream input(root + "/s32-separator-inputs.tsv");
    std::ofstream out(dest + "/s32-separator-scores.tsv");
    std::ofstream detail(dest + "/s32-separator-sites.tsv");
    std::ofstream times(dest + "/score-clock.tsv");
    out << "case\ttips\tnodes\tactive\tscore\ttrees\tsignal_sum\tmarker_sum\tconstant_sum"
           "\tscore_sum\tjoins\tmixed_joins\n";
    detail << "case\tsite\tkind\tmask\tua_changes\tscore_sum\n";
    times << "case\tread_ns\treplay_ns\n";
    std::string line;
    std::getline(input, line);
    require(line == "case\tsignal\tua\ttips", "missing sources");
    while (std::getline(input, line)) {
        std::string_view record(line);
        std::string name(take(record, '\t'));
        auto signal = integer(take(record, '\t'));
        auto ua = take(record, '\t');
        std::vector<std::string_view> tips;
        while (!record.empty()) {
            auto t = take(record, ',');
            require(t.size() == ua.size(), "uneven input");
            tips.push_back(t);
        }
        require(signal < ua.size() && !tips.empty(), "bad sequence");
        auto t0 = Clock::now();
        Chart chart(root + "/grammar/" + name + ".tsv", tips.size());
        auto t1 = Clock::now();
        const auto& nodes = chart.nodes;
        const auto& refs = chart.refs;
        const auto& total = nodes.back().ways;
        std::vector<Profile> dp(nodes.size());
        std::set<mpz_class> distinct;
        mpz_class site_sum = 0, fixed_sum = 0, cut_sum = 0;
        std::uint64_t joins = 0, mixed = 0;
        std::size_t active = 0, constants = 0;
        for (std::size_t j = 0; j < ua.size(); ++j) {
            std::array<unsigned, 256> counts{};
            ++counts[static_cast<unsigned char>(ua[j])];
            mpz_class mask = 0;
            for (std::size_t i = 0; i < tips.size(); ++i) {
                ++counts[static_cast<unsigned char>(tips[i][j])];
                if (tips[i][j] != ua[j]) mpz_setbit(mask.get_mpz_t(), i);
            }
            unsigned colors = 0, common = 0;
            for (auto v : counts) {
                colors += (v > 0);
                common += (v > 1);
            }
            detail << name << '\t' << j << '\t';
            if (j != signal && common < 2) {
                fixed_sum += total * (colors - 1);
                constants += colors - 1;
                detail << "invariant\t-\t-\t" << total * (colors - 1) << '\n';
                continue;
            }
            ++active;
            require(colors == 2, "need binary active sites");
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                auto& z = nodes[i];
                auto& p = dp[i];
                if (z.op == 'L') {
                    p.pure = tips[z.tip][j] == ua[j] ? 1 : 2;
                } else if (z.op == 'J') {
                    auto a = refs[z.begin], b = refs[z.begin + 1];
                    merge(p, dp[a], dp[b], nodes[a].ways, nodes[b].ways, z.ways);
                    ++joins;
                    mixed += p.pure == 0;
                } else {
                    p.pure = dp[refs[z.begin]].pure;
                    if (p.pure) continue;  // purity depends only on the common span
                    p.a = p.c = p.both = p.cost = 0;
                    for (auto k = z.begin; k < z.end; ++k) {
                        auto& q = dp[refs[k]];
                        p.a += q.a;
                        p.c += q.c;
                        p.both += q.both;
                        p.cost += q.cost;
                    }
                }
            }
            auto& p = dp.back();
            require(!p.pure && p.a + p.c + p.both == total, "invalid root");
            mpz_class payment = p.cost + p.c;
            if (j == signal) site_sum += payment;
            else {
                cut_sum += payment;
                distinct.insert(mask);
            }
            detail << (j == signal ? "signal" : "marker") << '\t'
                   << mask.get_str(16) << '\t' << p.c << '\t' << payment << '\n';
        }
        // Every marked bag contains both colors, checked by the Python audit.
        // This is the universal lower bound times the number of derivations.
        auto minimum = distinct.size() + active + constants;
        mpz_class observed = site_sum + cut_sum + fixed_sum;
        require(observed == minimum * total, "suboptimal derivation");
        auto t2 = Clock::now();
        times << name << '\t' << nanos(t0,t1) << '\t' << nanos(t1,t2) << '\n';
        out << name << '\t' << tips.size() << '\t' << nodes.size() << '\t' << active << '\t'
            << minimum << '\t' << total << '\t' << site_sum << '\t' << cut_sum << '\t'
            << fixed_sum << '\t' << observed << '\t' << joins << '\t' << mixed << std::endl;
    }
    require(input.eof() && out && detail && times, "replay I/O");
}
} // namespace

int main(int argc, char** argv) {
    try {
        require(argc == 3, "usage: scores ROOT OUTPUT");
        run(argv[1], argv[2]);
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
