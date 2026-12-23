// Private C++20 verifier for the B26 factorization and avoidance experiment.
// It receives a viable, deterministic named split grammar. Retain every
// reachable Fitch transition, including ones above the current minimum.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <queue>
#include <set>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace {
using U = std::uint64_t;
using List = std::vector<unsigned>;
using Mask = std::vector<U>;
constexpr U ones = 0x1111111111111111ULL;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
U add(U a, U b) {
    require(b <= UINT64_MAX - a, "count or price overflow");
    return a + b;
}
U mul(U a, U b) {
    require(!a || b <= UINT64_MAX/a, "product overflow");
    return a*b;
}
unsigned number(unsigned cap) {
    U x{};
    require(bool(std::cin >> x) && x <= cap, "unexpected size or index");
    return unsigned(x);
}

struct Value {
    U price{}, n{}; // n=0 is unreachable
    bool operator==(const Value&) const = default;
    void include(U p, U count) {
        if (!count) return;
        if (!n || p < price) *this = {p,count};
        else if (p == price) n = add(n,count);
    }
};
struct Arc { unsigned rule, left, right, charge; };
struct Row {
    Mask profile;
    std::vector<Arc> arcs;
    Value base{}, current{};
    U outside{}, reference{};
};
struct Span {
    Mask tips;
    List rows, parents;
};
struct Work {
    U pairs{}, live{}, products{}, candidates{}, direct{}, repair{}, charge{}, changes{}, roots{};
};

unsigned join(const Mask& a, const Mask& b, Mask& c) {
    unsigned price = 0;
    for (unsigned j = 0; j < a.size(); ++j) {
        U x = a[j] & b[j];
        U empty = ~(x | (x >> 1) | (x >> 2) | (x >> 3)) & ones;
        c[j] = x | ((a[j] | b[j]) & (15*empty));
        price += std::popcount(empty);
    }
    return price;
}

void unique(Mask& v) {
    std::sort(v.begin(),v.end());
    v.erase(std::unique(v.begin(),v.end()),v.end());
}

// This second implementation works directly at named width. Start with
// no deletions. A missed local winner demands at least one of its splits.
Mask dual(const Mask& edges, Work& meter) {
    Mask kept{0};
    for (auto e : edges) {
        Mask next;
        for (auto x : kept) {
            if (e & x) next.push_back(x);
            else for (auto b = e; b; b &= b-1) next.push_back(x | (b & -b));
            require(next.size() <= 1000000, "blocker layer cap");
        }
        meter.candidates += next.size();
        unique(next);
        std::sort(next.begin(),next.end(),[](U a, U b) {
            return std::popcount(a) < std::popcount(b);
        });
        kept.clear();
        for (U v : next) {
            if (std::none_of(kept.begin(),kept.end(),[v](U x){ return (x & v) == x; }))
                kept.push_back(v);
        }
    }
    unique(kept);
    return kept;
}

class Chart {
    unsigned tips, sites, spans, rules, width;
    Mask reference;
    std::vector<Span> clades;
    std::vector<Row> rows;
    List owner;
    std::vector<bool> banned, pending, assigned;
    std::vector<U> usage, toll;
    std::vector<unsigned> changed;
    std::vector<List> named;
    U factor_product = 1;

    Mask label() const {
        Mask v(width);
        for (auto& x : v)
            require(bool(std::cin >> x) && ((x | (x>>1) | (x>>2) | (x>>3)) & ones) == ones,
                    "empty observation");
        if (sites%16) require(!((v.back() ^ ones) >> (4*(sites%16))), "nonconstant padding");
        return v;
    }
    void new_row(unsigned i, const Mask& profile) {
        require(rows.size() < 200000, "profile cap");
        clades[i].rows.push_back(unsigned(rows.size()));
        rows.push_back(Row{profile,{}});
    }
    Value reduce(unsigned i, U& tested, bool soft) const {
        Value best;
        for (auto a : rows[i].arcs) {
            ++tested;
            if (banned[a.rule] && !soft) continue;
            const auto x = rows[a.left].current, y = rows[a.right].current;
            if (x.n && y.n)
                best.include(add(add(x.price,y.price),add(a.charge,soft ? toll[a.rule] : 0)),mul(x.n,y.n));
        }
        return best;
    }
    Value finish() const {
        Value best;
        for (auto i : clades.back().rows)
            best.include(add(rows[i].current.price,rows[i].reference),rows[i].current.n);
        return best;
    }
    bool live(const Row& z, Arc a) const {
        return rows[a.left].base.price + rows[a.right].base.price + a.charge == z.base.price;
    }

    void outside() {
        for (unsigned i : clades.back().rows) {
            auto& z = rows[i];
            z.outside = (z.base.price + z.reference == optimum.price);
        }
        for (size_t j = rows.size(); j--;) {
            auto& z = rows[j];
            if (!z.outside) continue;
            for (auto a : z.arcs) if (live(z,a)) {
                ++meter.live;
                auto& l = rows[a.left];
                auto& r = rows[a.right];
                l.outside = add(l.outside,mul(z.outside,r.base.n));
                r.outside = add(r.outside,mul(z.outside,l.base.n));
                usage[a.rule] = add(usage[a.rule],mul(mul(l.base.n,r.base.n),z.outside));
            }
        }
        for (U n : usage) require(n <= optimum.n, "invalid split usage");
    }

    // Reproject from the whole live DAG. No cut or outlet choice supplied
    // by the Python factorizer is trusted as an independence certificate.
    Mask project(const Mask& tags) {
        std::vector<Mask> sets(rows.size());
        for (size_t i = 0; i < rows.size(); ++i) {
            const Row& z = rows[i];
            if (!z.outside) continue;
            auto& dest = sets[i];
            if (z.arcs.empty()) dest.push_back(0);
            for (auto a : z.arcs) if (live(z,a)) {
                for (U x : sets[a.left]) for (U y : sets[a.right]) {
                    ++meter.products;
                    require(dest.size() < 1000000, "projected terms cap");
                    dest.push_back(x | y | tags[a.rule]);
                }
            }
            unique(dest);
        }
        Mask all;
        for (auto i : clades.back().rows) all.insert(all.end(),sets[i].begin(),sets[i].end());
        unique(all);
        return all;
    }

    // A hard ban removes transitions. A nonnegative toll keeps them.
    // The full closure already includes all child profiles either query
    // can reach. Equal scalar values alone would be insufficient here.
    Value refresh(bool sparse, bool soft) {
        U& tests = soft ? meter.charge : sparse ? meter.repair : meter.direct;
        changed.clear();
        auto update = [&](unsigned m) {
            bool diff = false;
            for (unsigned i : clades[m].rows) {
                auto& z = rows[i];
                auto v = reduce(i,tests,soft);
                if (v == z.base) continue;
                z.current = v;
                changed.push_back(i);
                diff = true;
            }
            return diff;
        };
        if (sparse) {
            std::priority_queue<unsigned,List,std::greater<unsigned>> heap;
            auto queue = [&](unsigned m) {
                if (!pending[m]) {
                    pending[m] = true;
                    heap.push(m);
                }
            };
            for (unsigned r : current_ban) queue(owner[r]);
            while (!heap.empty()) {
                auto m = heap.top();
                heap.pop();
                pending[m] = false;
                if (update(m)) for (auto p : clades[m].parents) queue(p);
            }
            if (!soft) {
                meter.changes += changed.size();
                meter.roots += clades.back().rows.size();
            }
        } else {
            for (unsigned m = tips; m < spans; ++m) update(m);
        }
        Value v = finish();
        for (unsigned i : changed) rows[i].current = rows[i].base;
        return v;
    }

    List current_ban;

public:
    Value optimum;
    Work meter;

    Chart(unsigned n, unsigned s, unsigned c, unsigned r)
        : tips(n), sites(s), spans(c), rules(r), width((s+15)/16), clades(c),
          owner(r), banned(r), pending(c), assigned(r), usage(r), toll(r) {
        require(n>=2 && s && c>n && r && U(c)*n<=100000000 && U(width)*(r+n)<=50000000,
                "invalid chart dimensions");
        reference = label();
        std::set<Mask> known;
        for (unsigned j=0; j<n; ++j) {
            Mask x((n+63)/64);
            x[j/64] = U(1) << (j%64);
            known.insert(x);
            clades[j].tips = x;
            new_row(j,label());
            rows[j].base = rows[j].current = {0,1};
        }
        std::set<std::tuple<unsigned,unsigned,unsigned>> splits;
        Mask scratch(width);
        for (unsigned j=0; j<r; ++j) {
            unsigned m = number(c-1), a = number(c-1), b = number(c-1);
            require(m>=n && a<b && b<m && (!j || m>=owner[j-1]) &&
                    splits.emplace(m,a,b).second, "invalid named split");
            auto& span = clades[m];
            const auto& left = clades[a].tips;
            const auto& right = clades[b].tips;
            require(!left.empty() && left.size()==right.size(), "incomplete child");
            Mask x(left.size());
            for (unsigned k=0; k<x.size(); ++k) {
                require(!(left[k] & right[k]), "overlapping children");
                x[k] = left[k] | right[k];
            }
            if (span.tips.empty()) {
                require(known.insert(x).second, "aliased clade");
                span.tips = x;
            }
            require(x == span.tips, "different parent");
            clades[a].parents.push_back(m);
            clades[b].parents.push_back(m);
            owner[j] = m;
            for (auto l : clades[a].rows) for (auto h : clades[b].rows) {
                require(++meter.pairs<=50000, "Fitch pair cap");
                unsigned cost = join(rows[l].profile,rows[h].profile,scratch);
                auto it = std::find_if(span.rows.begin(),span.rows.end(),
                                       [&](unsigned i){ return rows[i].profile==scratch; });
                unsigned target;
                if (it == span.rows.end()) {
                    new_row(m,scratch);
                    target = span.rows.back();
                } else target = *it;
                rows[target].arcs.push_back({j,l,h,cost});
            }
        }
        size_t bits = 0;
        for (U x : clades.back().tips) bits += std::popcount(x);
        require(bits == n && known.size()==c, "incomplete rooted grammar");
        U tested = 0;
        for (unsigned i=tips; i<rows.size(); ++i)
            rows[i].base = rows[i].current = reduce(i,tested,false);
        for (unsigned i : clades.back().rows)
            rows[i].reference = join(reference,rows[i].profile,scratch);
        optimum = finish();
        require(optimum.n && tested==meter.pairs, "missing optimum");
        outside();
    }

    void factor() {
        unsigned k = number(64);
        require(k>=2, "trivial factor");
        List ids(k);
        Mask tags(rules);
        for (unsigned j=0; j<k; ++j) {
            auto r = number(rules-1);
            require(!assigned[r] && usage[r] && usage[r]<optimum.n, "invalid factor label");
            assigned[r] = true;
            tags[r] = U(1) << j;
            ids[j] = r;
        }
        auto edges = project(tags);
        require(edges.size()>=2, "invalid factor");
        factor_product = mul(factor_product,edges.size());
        const auto minimal = dual(edges,meter);
        require(dual(minimal,meter)==edges, "failure of blocker involution");
        for (U v : minimal) {
            List ban;
            require(std::popcount(v)>=2, "mandatory split in optional factor");
            for (unsigned i=0; i<k; ++i) if ((v>>i)&1) {
                const U bit = U(1) << i;
                require(std::any_of(edges.begin(),edges.end(),[&](U x){return (v&x)==bit;}),
                        "no private winner");
                ban.push_back(ids[i]);
            }
            std::sort(ban.begin(),ban.end());
            named.push_back(ban);
        }
    }

    void certify() {
        for (unsigned i=0; i<rules; ++i)
            require(assigned[i] == (usage[i] && usage[i]<optimum.n), "missing optional split");
        // Named trees inject into the product of their projected split
        // sets. Equality of finite cardinalities proves surjectivity.
        require(factor_product==optimum.n, "dependent projections");
        std::sort(named.begin(),named.end());
        std::cout << optimum.price << ' ' << optimum.n << ' ' << named.size() << '\n';
        for (const auto& ban : named) {
            std::cout << ban.size();
            for (unsigned r : ban) std::cout << ' ' << r;
            std::cout << '\n';
        }
    }

    void query() {
        unsigned k = number(rules);
        require(k, "empty ban");
        current_ban.clear();
        for (unsigned j=0; j<k; ++j) {
            unsigned r = number(rules-1);
            require(!banned[r], "duplicate ban");
            banned[r] = true;
            current_ban.push_back(r);
        }
        auto direct = refresh(false,false);
        auto fast = refresh(true,false);
        require(fast == direct && (!fast.n || fast.price>=optimum.price), "stale avoidance price");
        if (fast.n) std::cout << fast.price-optimum.price;
        else std::cout << "inf";
        std::cout << ' ' << fast.n;
        if (std::binary_search(named.begin(),named.end(),current_ban)) {
            require(!fast.n || fast.price>optimum.price, "blocker missed a winner");
            // A finite diagonal boundary includes both surviving private
            // winners and new, optimal avoiding trees. Keep all equalities.
            const U gap = fast.n ? fast.price-optimum.price : UINT64_MAX;
            for (unsigned test=0; test<4; ++test) {
                U gain = gap;
                for (unsigned j=0; j<k; ++j) {
                    U a = test==0 ? 2 : test==1 ? (fast.n ? gap : 1)
                        : test==2 ? j+1 : j==0 ? 2 : 0;
                    toll[current_ban[j]] = a;
                    gain = std::min(gain,a);
                }
                auto result = refresh(true,true);
                require(result.n && result.price==add(optimum.price,gain), "incorrect joint surcharge");
                std::cout << ' ' << gain << ' ' << result.n;
            }
            for (auto r : current_ban) toll[r] = 0;
        } else std::cout << " -";
        std::cout << '\n';
        for (auto r : current_ban) banned[r] = false;
    }
};
} // namespace

int main() {
    try {
        std::ios::sync_with_stdio(false);
        std::cin.tie(nullptr);
        const auto n=number(10000), s=number(100000), c=number(100000), r=number(100000);
        const auto nf=number(r), nq=number(1000000);
        Chart chart(n,s,c,r);
        for (unsigned i=0; i<nf; ++i) chart.factor();
        chart.certify();
        for (unsigned i=0; i<nq; ++i) chart.query();
        const auto& m=chart.meter;
        std::cout << m.pairs << ' ' << m.live << ' ' << m.products << ' ' << m.candidates << ' '
                  << m.direct << ' ' << m.repair << ' ' << m.charge << ' ' << m.changes << ' '
                  << m.roots << '\n';
        std::cin >> std::ws;
        require(std::cin.eof() && bool(std::cout), "invalid trailing data");
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
