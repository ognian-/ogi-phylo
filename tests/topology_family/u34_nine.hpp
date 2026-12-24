// Optional post-selection extension of Projected. Reuse the
// eight-terminal table to price an exterior of nine terminals.
#pragma once
#include "u34_conflicts.hpp"
#include <iostream>

struct Ninth {
    Word sets=0, alternatives=0, indexed=0, trials=0, comparisons=0, stops=0;
    std::vector<std::pair<Mask,int>> values;

    // Each unrooted binary tree on nine terminals contains a cherry
    // avoiding a distinguished terminal. Contract such a cherry last in
    // local numbering. Both choices address the same eight-row trees.
    void compute(const Rows &r,const std::vector<std::vector<unsigned char>> &lookup,
                 std::vector<int> &excess) {
        constexpr unsigned trees=10395;
        std::array<unsigned char,trees> sum{};
        Mask full = (1u<<r.size())-1;
        for (Mask m=1; m<full; ++m) if (std::popcount(m)==9) {
            ++sets;
            int lo=0,best=256;
            for (Mask a=m; a; a&=a-1)
                lo = std::max(lo,excess[m^(a&-a)]);
            for (Mask a=m&(m-1); a && best>lo; a&=a-1) {
                for (Mask b=a&(a-1); b && best>lo; b&=b-1) {
                    ++alternatives;
                    auto &p = r[std::countr_zero(a)], &q = r[std::countr_zero(b)];
                    Mask common = m^(a&-a)^(b&-b);
                    sum.fill(0);
                    for (unsigned j=0; j<p.size(); ++j) {
                        ++indexed;
                        unsigned label[9]{}, next=0, key=0;
                        for (Mask t=common; t; t&=t-1) {
                            auto &v = label[r[std::countr_zero(t)][j]];
                            if (!v) v = ++next;
                            key = key*4+v-1;
                        }
                        auto code = [&](unsigned x) {
                            return key*4+(label[x] ? label[x]-1 : next);
                        };
                        auto &x = lookup[code(p[j])], &y = lookup[code(q[j])];
                        if (x.size()!=trees || y.size()!=trees) throw std::runtime_error("ninth-row key");
                        // The cherry costs one on a differing column.
                        // Removing a unique color lowers the floor by one.
                        auto dx = static_cast<unsigned char>(p[j]!=q[j] && label[q[j]]);
                        auto dy = static_cast<unsigned char>(p[j]!=q[j] && label[p[j]]);
                        if (x.data()==y.data() && dx==dy) {
                            for (unsigned i=0; i<trees; ++i) sum[i] += x[i]+dx;
                        } else {
                            comparisons += trees;
                            for (unsigned i=0; i<trees; ++i) sum[i] += std::min(x[i]+dx,y[i]+dy);
                        }
                    }
                    trials += trees;
                    best = std::min(best,int(*std::min_element(sum.begin(),sum.end())));
                }
            }
            if (best<lo || best>=256) throw std::runtime_error("ninth-row price");
            if (best==lo) ++stops;
            excess[m] = best;
            values.emplace_back(m,best);
        }
    }

    void receipt() const {
        std::cerr << sets << ' ' << alternatives << ' ' << indexed << ' ' << trials << ' '
                  << comparisons << ' ' << stops << '\n';
        for (auto [m,v] : values) std::cerr << m << ' ' << v << '\n';
    }
};
