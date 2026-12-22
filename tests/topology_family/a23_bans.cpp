// Independent exact local counters. Input arcs are proper-containment and
// overlap on immediate children, not masks on the original leaf labels.
#include <bit>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <gmpxx.h>
namespace {
using Mask = __uint128_t;
using Poly = std::vector<mpz_class>;
struct Hash {
    size_t operator()(Mask x) const {
        return uint64_t(x) ^ (uint64_t(x>>64)*0x9e3779b97f4a7c15ULL);
    }
};
unsigned first(Mask x) {
    return uint64_t(x) ? std::countr_zero(uint64_t(x)) : 64+std::countr_zero(uint64_t(x>>64));
}
int size(Mask x) { return std::popcount(uint64_t(x))+std::popcount(uint64_t(x>>64)); }

struct Solver {
    std::unordered_map<Mask, Poly, Hash> memo;
    Mask overlap[128]{}, inside[128]{}, containers[128]{};
    unsigned width[128]{};
    Poly weight, trees;
    bool fixed;
    // In fixed mode, count disjoint maximal clades with precomputed internal
    // multiplicities. In recursive mode decide a currently maximal clade
    // and sum all available interior constraints at that step.
    mpz_class eval(Mask set,unsigned arity) {
        const auto& v = poly(set);
        mpz_class result;
        for (unsigned i=0;i<v.size();++i) result += v[i]*trees.at(arity-i);
        return result;
    }
    const Poly& poly(Mask set) {
        auto [it, fresh] = memo.try_emplace(set);
        Poly& out = it->second;
        if(!fresh) return out;
        if(!set) {
            out.emplace_back(1);
            return out;
        }
        Mask todo = set & -set, seen = 0;
        unsigned pivot = 0;
        int degree = -1;
        while(todo) {
            auto i = first(todo);
            auto neighbors = set & overlap[i];
            int d = size(neighbors);
            if((fixed || !(containers[i] & set)) && d>degree) {
                degree = d;
                pivot = i;
            }
            seen |= Mask(1)<<i;
            todo = (todo | neighbors) & ~seen;
        }
        if(seen != set) {
            const Poly& a = poly(seen);
            const Poly& b = poly(set^seen);
            out.resize(a.size()+b.size()-1);
            for(unsigned i=0;i<a.size();++i) if(a[i]!=0)
                for(unsigned j=0;j<b.size();++j) if(b[j]!=0)
                    out[i+j] += a[i]*b[j];
        } else {
            out = poly(set^(Mask(1)<<pivot));
            const Poly& other = poly(set & ~overlap[pivot]);
            auto d = width[pivot]-1;
            if(out.size() < other.size()+d) out.resize(other.size()+d);
            mpz_class w = fixed ? weight[pivot] : eval(set & inside[pivot],width[pivot]);
            for(unsigned i=0;i<other.size();++i) out[i+d] -= other[i]*w;
        }
        return out;
    }
};
}
// arcs uses 0 disjoint, 1 overlap, 2 proper subset in column. Input order
// is by increasing size. The caller checks all masks before creating arcs.
extern "C" int a23_bans(unsigned n, unsigned m, const uint16_t* widths,
                        const unsigned char* arcs, int fixed, char* output, unsigned capacity) {
    if(!n || m>128) return 1;
    try {
        Solver s;
        s.fixed = fixed;
        s.trees.assign(n+1, 1);
        for(unsigned i=2;i<=n;++i) s.trees[i] = s.trees[i-1]*(2*i-3);
        for(unsigned i=0;i<m;++i) {
            s.width[i] = widths[i];
            if(widths[i]<2 || widths[i]>=n || !arcs[i*m+i]) return 2;
            for(unsigned j=0;j<m;++j) {
                if(arcs[i*m+j]) s.overlap[i] |= Mask(1)<<j;
                if(arcs[i*m+j]==2) {
                    if(j>=i || widths[j]>=widths[i]) return 3;
                    s.inside[i] |= Mask(1)<<j;
                    s.containers[j] |= Mask(1)<<i;
                }
            }
        }
        if(fixed) for(unsigned i=0;i<m;++i)
            s.weight.push_back(s.eval(s.inside[i],widths[i]));
        auto total = s.eval(m==128 ? ~Mask(0) : (Mask(1)<<m)-1,n);
        if(total<0 || total>s.trees[n] || mpz_sizeinbase(total.get_mpz_t(),10)+2>capacity) return 4;
        mpz_get_str(output,10,total.get_mpz_t());
        return 0;
    } catch (...) { return 5; }
}
