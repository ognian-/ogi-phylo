// Independent d10 response and temporal language audit. This research-only
// executable uses STL and GMP and is never linked to the Larch3 binaries.
#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <gmpxx.h>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/resource.h>
#include <utility>
#include <vector>

using U = uint32_t;
using Wide = uint64_t;
using N = mpz_class;
using Mask = std::array<Wide, 5>;
using Profile = std::array<Wide, 20>;
using std::string;
using std::vector;
constexpr U none = UINT32_MAX;

static void check(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}

static U id(size_t n) {
    check(n < none, "32-bit index overflow");
    return static_cast<U>(n);
}

static U number(const char*& p, const char* end) {
    U n;
    auto r = std::from_chars(p, end, n);
    check(r.ec == std::errc{}, "expected integer");
    p = r.ptr;
    return n;
}

static auto field(const char*& p, const char* end) {
    auto q = static_cast<const char*>(std::memchr(p, '\t', end - p));
    check(q && q != p, "missing field");
    std::string_view f(p, q - p);
    p = q + 1;
    return f;
}

static Mask mask(std::string_view s) {
    check(s.size() <= 80 && !s.empty() && s.front() != '0', "noncanonical mask");
    Mask m{};
    for (size_t w = 5; !s.empty();) {
        auto n = std::min<size_t>(16, s.size());
        auto r = std::from_chars(s.end() - n, s.end(), m[--w], 16);
        check(r.ec == std::errc{} && r.ptr == s.end(), "bad mask");
        s.remove_suffix(n);
    }
    return m;
}

static U bits(const Mask& m) {
    U n = 0;
    for (auto v : m) n += std::popcount(v);
    return n;
}

static U singleton(const Mask& m) {
    check(bits(m) == 1, "wrong leaf span");
    for (size_t w = 5; w--;) if (m[w]) return U((4 - w) * 64 + std::countr_zero(m[w]));
    throw std::runtime_error("empty span");
}

struct Response {
    Profile sets{};
    U cost{};
    bool operator==(const Response&) const = default;
};

struct Observations {
    vector<Response> tips;
    U width{}, n{};
    explicit Observations(const string& path) {
        std::ifstream input(path);
        string s;
        input >> n >> width;
        check(n == 297 && width > 0 && width <= 320, "expected d10 observations");
        tips.resize(n + 1);
        for (auto& t : tips) {
            input >> s;
            check(s.size() == width, "wrong observation width");
            for (size_t k = 0; k < 320; ++k) {
                unsigned v = 1;
                if (k < width) {
                    auto r = std::from_chars(&s[k], &s[k] + 1, v, 16);
                    check(r.ec == std::errc{} && v, "bad observation");
                }
                t.sets[k / 16] |= Wide(v) << (4 * (k % 16));
            }
        }
        check(!(input >> s), "trailing observations");
    }
};

static Response join(const Response& a, const Response& b) {
    Response c{};
    c.cost = a.cost + b.cost;
    for (size_t i = 0; i < c.sets.size(); ++i) {
        auto x = a.sets[i], y = b.sets[i], m = x & y;
        auto pair = m | (m >> 1);
        auto lost = ~(pair | (pair >> 2)) & 0x1111111111111111ULL;
        c.cost += std::popcount(lost);
        c.sets[i] = m | ((x | y) & (15 * lost));
    }
    return c;
}

struct Arc {
    U x, y;
    bool operator==(const Arc&) const = default;
    auto operator<=>(const Arc&) const = default;
};

struct Span {
    Mask m;
    string label;
    U first, end;
    N support{};
};

struct Node {
    U span, start, stop;
    N inside, outside{};
};

struct Graph {
    vector<Node> nodes;
    vector<Span> spans;
    vector<Arc> arcs;
    N total{};
    U root() const { return id(spans.size() - 1); }

    void read(const string& path, const N& expected, const Observations* obs = nullptr, U price = 0,
              vector<Response>* retain = nullptr) {
        std::ifstream f(path);
        string line;
        std::getline(f, line);
        check(line == "state\tmask\tnamed_count\tchildren", "wrong grammar header");
        const auto size = std::ifstream(path, std::ios::ate).tellg();
        check(size > 0, "missing grammar");
        arcs.reserve(static_cast<size_t>(size) / 12);
        vector<Response> profiles;
        N count;
        U tips = 0;
        while (std::getline(f, line)) {
            const char *p = line.data(), *end = p + line.size();
            U i = id(nodes.size());
            check(number(p, end) == i && p < end && *p++ == '\t', "bad state order");
            auto label = field(p, end);
            if (spans.empty() || label != spans.back().label) {
                auto m = mask(label);
                check(spans.empty() || spans.back().m < m, "unordered masks");
                spans.push_back({m, string(label), i, i});
            }
            auto& s = spans.back();
            ++s.end;
            N named{string(field(p, end))};
            check(named > 0 && p < end, "empty state");
            U first = id(arcs.size());
            Response row{};
            if (*p == '-') {
                check(++p == end && s.end == s.first + 1, "bad leaf");
                auto rank = singleton(s.m);
                check(rank < 297, "leaf rank");
                if (obs) row = obs->tips[rank + 1];
                ++tips;
                count = 1;
            } else {
                count = 0;
                for (;;) {
                    U a = number(p, end);
                    check(p < end && *p++ == '/', "missing separator");
                    U b = number(p, end);
                    check(a < s.first && b < s.first, "cyclic child");
                    const auto &x = nodes[a], &y = nodes[b];
                    check(x.span < y.span, "noncanonical split");
                    const auto &l = spans[x.span].m, &r = spans[y.span].m;
                    for (size_t k = 0; k < l.size(); ++k)
                        check(!(l[k] & r[k]) && (l[k] | r[k]) == s.m[k], "wrong child partition");
                    if (obs) {
                        auto v = join(profiles[a], profiles[b]);
                        if (arcs.size() == first) row = v;
                        else check(row == v, "mixed response or price");
                    }
                    mpz_addmul(count.get_mpz_t(), x.inside.get_mpz_t(), y.inside.get_mpz_t());
                    arcs.push_back({a, b});
                    if (p == end) break;
                    check(*p++ == ',', "bad child list");
                }
                auto begin = arcs.begin() + first;
                std::sort(begin, arcs.end());
                check(std::adjacent_find(begin, arcs.end()) == arcs.end(), "duplicate production");
            }
            check(named == count, "named count mismatch");
            nodes.push_back({root(), first, id(arcs.size()), std::move(named)});
            if (obs) {
                for (auto j = s.first; j < i; ++j) check(!(profiles[j] == row), "duplicate state");
                profiles.push_back(row);
            }
        }
        check(f.eof() && tips == 297 && bits(spans.back().m) == tips, "wrong tips or incomplete read");
        for (U i = spans.back().first; i < nodes.size(); ++i) {
            nodes[i].outside = 1;
            total += nodes[i].inside;
            if (obs) check(join(profiles[i], obs->tips[0]).cost == price, "wrong reference price");
        }
        check(total == expected, "wrong root count");
        if (retain) *retain = std::move(profiles);
    }

    void reverse() {
        for (U i = id(nodes.size()); i--;) {
            const auto& p = nodes[i];
            check(p.outside > 0, "unreachable state");
            spans[p.span].support += p.inside * p.outside;
            for (U j = p.start; j < p.stop; ++j) {
                auto [a, b] = arcs[j];
                mpz_addmul(nodes[a].outside.get_mpz_t(), p.outside.get_mpz_t(), nodes[b].inside.get_mpz_t());
                mpz_addmul(nodes[b].outside.get_mpz_t(), p.outside.get_mpz_t(), nodes[a].inside.get_mpz_t());
            }
        }
        N sum = 0;
        for (const auto& s : spans) {
            check(s.support > 0 && s.support <= total, "wrong marked count");
            sum += s.support;
        }
        check(sum == total * 593, "lost a clade");
    }
};

struct Image {
    U label{none}, begin{}, end{};
};

struct Rule {
    U p, a, b;
    auto operator<=>(const Rule&) const = default;
};

struct Schedule {
    vector<Image> rows;
    vector<U> members;
    vector<Wide> tests;
    size_t comparisons{};
    U distinct{};

    // Backward induction. A named exterior starts with one sibling tree.
    // Its raw state and the class reached just above it suffice. Absence
    // of an entry is a rejection. Different sibling states have disjoint
    // tree sets, including siblings at the same named span.
    void minimize(const Graph& g) {
        rows.resize(g.nodes.size());
        for (const auto& a : g.arcs) { ++rows[a.x].end; ++rows[a.y].end; }
        size_t used = 0;
        for (auto& s : g.spans) {
            for (U i = s.first; i < s.end; ++i) {
                U n = s.end - s.first > 1 ? rows[i].end : 0;
                rows[i].begin = rows[i].end = id(used);
                used += n;
            }
        }
        id(used);
        tests.resize(used);
        for (size_t t = g.spans.size(); t--;) {
            const auto& s = g.spans[t];
            for (U i = s.first; i < s.end; ++i) {
                auto& a = rows[i];
                auto start = tests.begin() + a.begin, end = tests.begin() + a.end;
                std::sort(start, end);
                for (U k = a.begin + 1; k < a.end; ++k)
                    check((tests[k - 1] >> 32) != (tests[k] >> 32), "two parents for one pair");
                for (U j = s.first; j < i; ++j) {
                    auto& b = rows[j];
                    if (a.end - a.begin != b.end - b.begin) continue;
                    ++comparisons;
                    if (std::equal(start, end, tests.begin() + b.begin)) {
                        a.label = b.label;
                        break;
                    }
                }
                if (a.label == none) a.label = distinct++;
            }
            for (U i = s.first; i < s.end; ++i) {
                for (U k = g.nodes[i].start; k < g.nodes[i].stop; ++k) {
                    auto [x, y] = g.arcs[k];
                    auto append = [&](U a, U b) {
                        const auto& below = g.spans[g.nodes[a].span];
                        if (below.end - below.first > 1)
                            tests[rows[a].end++] = (Wide(b) << 32) | rows[i].label;
                    };
                    append(x, y);
                    append(y, x);
                }
            }
        }
        members.resize(distinct);
        for (auto& row : rows) ++members[row.label = distinct - 1 - row.label];
    }

    void emit(const Graph& g, const string& prefix, bool emit_support) {
        std::ofstream out(prefix + ".q.tsv");
        std::ofstream support;
        if (emit_support) support.open(prefix + ".support.tsv");
        out << "state\tmask\tnamed_count\tchildren\n";
        vector<Rule> edges;
        U emitted = 0;
        size_t rules = 0, splits = 0;
        vector<N> values;
        vector<U> first;
        for (const auto& s : g.spans) {
            U classes = 0;
            edges.clear();
            for (U i = s.first; i < s.end; ++i) {
                const auto& n = g.nodes[i];
                const auto label = rows[i].label;
                classes = std::max(classes, label - emitted + 1);
                for (U k = n.start; k < n.stop; ++k) {
                    auto [x, y] = g.arcs[k];
                    edges.push_back({label, rows[x].label, rows[y].label});
                }
            }
            std::sort(edges.begin(), edges.end());
            first.assign(classes, none);
            values.assign(classes, 0);
            for (U i = s.first; i < s.end; ++i) {
                auto label = rows[i].label - emitted;
                check(label < classes, "noncontiguous labels");
                values[label] += g.nodes[i].inside;
                if (first[label] == none) first[label] = i;
                check(g.nodes[i].outside == g.nodes[first[label]].outside, "outside weights differ");
            }
            size_t k = 0;
            for (U j = 0; j < classes; ++j, ++emitted) {
                out << emitted << '\t' << s.label << '\t' << values[j] << '\t';
                bool leaf = true;
                while (k < edges.size() && edges[k].p == emitted) {
                    const auto r = edges[k];
                    auto begin = k++;
                    while (k < edges.size() && edges[k] == r) ++k;
                    check(k - begin == Wide(members[r.a]) * members[r.b], "incomplete child rectangle");
                    if (!leaf) out << ',';
                    leaf = false;
                    out << r.a << '/' << r.b;
                    ++rules;
                }
                if (leaf) out << '-';
                out << '\n';
            }
            check(k == edges.size(), "unemitted products");
            if (emit_support && bits(s.m) > 1 && s.m != g.spans.back().m)
                support << s.label << '\t' << s.support << '\n';
            // Count distinct named splits, including those with many raw rules.
            vector<U> labels;
            for (U i = s.first; i < s.end; ++i)
                for (U k = g.nodes[i].start; k < g.nodes[i].stop; ++k)
                    labels.push_back(g.nodes[g.arcs[k].x].span);
            std::sort(labels.begin(), labels.end());
            splits += std::unique(labels.begin(), labels.end()) - labels.begin();
        }
        out.close();
        check(!out.fail() && emitted == distinct, "failed to emit quotient");
        if (emit_support) { support.close(); check(!support.fail(), "failed to emit support"); }
        Graph q;
        q.read(prefix + ".q.tsv", g.total);
        q.reverse();
        check(q.nodes.size() == distinct && q.arcs.size() == rules && g.spans.size() == q.spans.size(),
              "changed quotient size");
        for (size_t i = 0; i < g.spans.size(); ++i)
            check(g.spans[i].m == q.spans[i].m && g.spans[i].support == q.spans[i].support,
                  "changed support");
        check(q.spans.back().end - q.spans.back().first == 1, "multiple accepting states");
        std::cout << g.nodes.size() << '\t' << g.arcs.size() << '\t' << g.spans.size() << '\t'
                  << splits << '\t' << g.total << '\t' << distinct << '\t' << rules << '\t'
                  << tests.size() << '\t' << comparisons;
    }
};

struct Block {
    U base{}, old{}, next{}, width{};
    U at(U i, U j) const { return base + (i - old) * width + (j - next); }
};

struct Match {
    U i, j;
    N inside{}, outside{};
};

struct Slice {
    U left_span, a, b, p, slot;
    auto operator<=>(const Slice&) const = default;
};

static void slices(const Graph& g, U span, vector<Slice>& rows) {
    rows.clear();
    if (span == none) return;
    const auto& s = g.spans[span];
    for (U i = s.first; i < s.end; ++i) {
        for (U k = g.nodes[i].start; k < g.nodes[i].stop; ++k) {
            auto [x, y] = g.arcs[k];
            rows.push_back({g.nodes[x].span, x, y, i, k});
        }
    }
    std::sort(rows.begin(), rows.end());
    for (size_t j = 1; j < rows.size(); ++j) {
        if (rows[j-1].p == rows[j].p) continue;
        check(rows[j-1].a != rows[j].a || rows[j-1].b != rows[j].b, "ambiguous product");
    }
}

static void addmul(N& z, const N& x, const N& y) {
    mpz_addmul(z.get_mpz_t(), x.get_mpz_t(), y.get_mpz_t());
}

// Compare quotient classes by exact intersection of their named languages.
// Each pair has at most one derivation of each named tree. Matching sibling
// splits induces a product automaton, whose reverse pass counts common
// exteriors without enumerating them.
struct Product {
    const Graph &a, &b;
    vector<Block> index;
    vector<Match> matches;
    vector<Rule> edges;
    vector<U> new_split;
    U novel{};
    explicit Product(const Graph& old, const Graph& next)
        : a(old), b(next), index(old.spans.size()), new_split(next.arcs.size(), none) {}

    U at(U i, U j) const { return index[a.nodes[i].span].at(i, j); }

    void intersect() {
        U oi = 0;
        vector<Slice> x, y;
        for (U ni = 0; ni < b.spans.size(); ++ni) {
            const auto& v = b.spans[ni];
            while (oi < a.spans.size() && a.spans[oi].m < v.m) ++oi;
            bool shared = oi < a.spans.size() && a.spans[oi].m == v.m;
            if (shared) {
                const auto& u = a.spans[oi];
                index[oi] = {id(matches.size()), u.first, v.first, v.end - v.first};
                for (U i = u.first; i < u.end; ++i)
                    for (U j = v.first; j < v.end; ++j)
                        matches.push_back({i, j});
                if (bits(v.m) == 1) matches.back().inside = 1;
            }
            slices(a, shared ? oi : none, x);
            slices(b, ni, y);
            size_t k = 0;
            for (size_t j = 0; j < y.size();) {
                auto from = j++;
                const auto& split = b.spans[y[from].left_span].m;
                while (j < y.size() && y[j].left_span == y[from].left_span) ++j;
                while (k < x.size() && a.spans[x[k].left_span].m < split) ++k;
                if (k == x.size() || a.spans[x[k].left_span].m != split) {
                    for (auto r = from; r < j; ++r) new_split[y[r].slot] = novel;
                    ++novel;
                    continue;
                }
                auto first = k++;
                while (k < x.size() && x[k].left_span == x[first].left_span) ++k;
                for (auto r = from; r < j; ++r) {
                    for (auto t = first; t < k; ++t) {
                        auto l = at(x[t].a, y[r].a), h = at(x[t].b, y[r].b);
                        if (!matches[l].inside || !matches[h].inside) continue;
                        auto p = at(x[t].p, y[r].p);
                        addmul(matches[p].inside, matches[l].inside, matches[h].inside);
                        edges.push_back({p, l, h});
                    }
                }
            }
        }
        check(!matches.empty() && matches.back().i + 1 == a.nodes.size() &&
              matches.back().j + 1 == b.nodes.size(), "incompatible roots");
        matches.back().outside = 1;
        for (size_t k = edges.size(); k--;) {
            auto [p, l, r] = edges[k];
            addmul(matches[l].outside, matches[p].outside, matches[r].inside);
            addmul(matches[r].outside, matches[p].outside, matches[l].inside);
        }
    }

    void changes() const {
        const auto& both = matches.back().inside;
        vector<U> images(a.nodes.size()), preimages(b.nodes.size());
        vector<N> in(a.nodes.size()), out(b.nodes.size());
        size_t paired = 0, same = 0, up = 0, down = 0, crossed = 0;
        N shared = 0, gained = 0, lost = 0;
        for (const auto& m : matches) if (m.inside) {
            auto i = m.i, j = m.j;
            ++images[i];
            ++preimages[j];
            ++paired;
            in[i] += m.inside;
            out[j] += m.inside;
            auto& prev = a.nodes[i].outside;
            auto& next = b.nodes[j].outside;
            check(m.outside <= prev && m.outside <= next, "too many common contexts");
            if (m.outside < next && m.outside < prev) ++crossed;
            else if (m.outside < next) ++up;
            else if (m.outside < prev) ++down;
            else ++same;
            if (i + 1 == a.nodes.size() || a.nodes[i].start == a.nodes[i].stop) continue;
            addmul(shared, m.inside, m.outside);
            addmul(gained, m.inside, next - m.outside);
            addmul(lost, m.inside, prev - m.outside);
        }
        check(shared == 295 * both, "wrong synchronized marked mass");
        auto stats = [](const Graph& g, const vector<N>& seen, const vector<U>& count) {
            size_t unseen = 0, split = 0, spans = 0;
            U last = none;
            N exclusive = 0;
            for (U i = 0; i < g.nodes.size(); ++i) {
                auto& n = g.nodes[i];
                check(seen[i] <= n.inside, "non-disjoint class intersections");
                if (!count[i]) ++unseen;
                if (count[i] > 1) {
                    ++split;
                    spans += n.span != last;
                    last = n.span;
                }
                if (n.start != n.stop && i + 1 < g.nodes.size())
                    addmul(exclusive, n.inside - seen[i], n.outside);
            }
            std::cout << '\t' << unseen << '\t' << split << '\t' << spans << '\t'
                      << *std::max_element(count.begin(), count.end());
            return exclusive;
        };
        std::cout << a.nodes.size() << '\t' << b.nodes.size() << '\t' << paired;
        N absent = stats(a, in, images);
        N fresh = stats(b, out, preimages);
        check((a.total - both) * 295 == absent + lost, "old mark decomposition");
        check((b.total - both) * 295 == fresh + gained, "new mark decomposition");
        std::cout << '\t' << same << '\t' << up << '\t' << down << '\t' << crossed << '\t'
                  << both << '\t' << a.total - both << '\t' << b.total - both << '\t' << absent
                  << '\t' << lost << '\t' << fresh << '\t' << gained;
    }

    // Coefficients z^0, z^1 and z^2 count trees by the number of named
    // splits unavailable before. The exterior derivative at zero recovers
    // each individual split's gain if acquired alone.
    void acquisition() const {
        vector<std::array<N, 3>> coeff(b.nodes.size());
        for (U i = 0; i < b.nodes.size(); ++i) {
            auto& p = b.nodes[i];
            if (p.start == p.stop) coeff[i][0] = 1;
            for (U k = p.start; k < p.stop; ++k) {
                auto [l, r] = b.arcs[k];
                U step = new_split[k] != none;
                for (U t = step; t < 3; ++t)
                    for (U u = 0; u <= t - step; ++u)
                        addmul(coeff[i][t], coeff[l][u], coeff[r][t - step - u]);
            }
        }
        vector<N> exterior(b.nodes.size()), solo(novel);
        exterior.back() = 1;
        for (U i = id(b.nodes.size()); i--;) if (exterior[i]) {
            auto& p = b.nodes[i];
            for (U k = p.start; k < p.stop; ++k) {
                auto [l, r] = b.arcs[k];
                if (new_split[k] != none)
                    addmul(solo[new_split[k]], exterior[i], coeff[l][0] * coeff[r][0]);
                else {
                    addmul(exterior[l], exterior[i], coeff[r][0]);
                    addmul(exterior[r], exterior[i], coeff[l][0]);
                }
            }
        }
        U positive = 0;
        N best = 0, sum = 0;
        for (const auto& n : solo) if (n) {
            ++positive;
            best = std::max(best, n);
            sum += n;
        }
        auto& root = coeff.back();
        N tail = b.total - root[0] - root[1] - root[2];
        check(sum == root[1] && tail >= 0 && root[0] >= matches.back().inside, "novelty coefficients");
        std::cout << '\t' << novel << '\t' << positive << '\t' << best << '\t'
                  << root[0] - matches.back().inside << '\t' << root[1] << '\t' << root[2] << '\t' << tail;
    }
};

#ifndef A17_ACCEPT_NO_MAIN
int main(int argc, char** argv) try {
    auto start = std::chrono::steady_clock::now();
    if (argc == 7 && string(argv[1]) == "build") {
        Observations obs(argv[2]);
        Graph g;
        g.read(argv[3], N{argv[4]}, &obs, 629);
        g.reverse();
        Schedule schedule;
        schedule.minimize(g);
        schedule.emit(g, argv[5], string(argv[6]) == "support");
    } else if (argc == 6 && string(argv[1]) == "compare") {
        Graph a, b;
        a.read(argv[2], N{argv[3]});
        b.read(argv[4], N{argv[5]});
        a.reverse();
        b.reverse();
        Product product(a, b);
        product.intersect();
        product.changes();
        product.acquisition();
    } else throw std::runtime_error("expected build or compare");
    rusage data{};
    getrusage(RUSAGE_SELF, &data);
    std::cout << '\t' << data.ru_maxrss << '\t' << std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start).count() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "acceptance audit: " << e.what() << '\n';
    return 1;
}
#endif
