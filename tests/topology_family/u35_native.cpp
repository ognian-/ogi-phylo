// Paid centroid calls with a strict proof pass, reusable exterior charges
// and a one-change incompatibility test for ambiguous boundary messages.
#include "u34_exterior.hpp"
#include <chrono>
#include <ctime>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <utility>
#include <sys/resource.h>

struct Gate : Conflicts {
    struct Choice { Mask left, right; };
    struct Site {
        unsigned index, colors=0;
        std::vector<Choice> options;
    };
    struct Pair { unsigned i,j,ci,cj; };
    enum Stat { rows, columns, options, possible, tested, comparisons,
                packed, consulted, charged, pruned, length };
    std::array<Word,length> counters{};
    std::unordered_map<Mask,std::vector<Pair>> saved;
    std::unique_ptr<Projected> catalogue;
    const Rows &input;
    bool mixed;

    Gate(const Rows &r,int depth,const std::string &file)
        : Conflicts(r,depth==2 ? 2 : 0,file), input(r), mixed(depth==1) {
        if (depth>=8) catalogue = std::make_unique<Projected>(r,2,file);
    }

    // If two possible one-change splits admit a common tree, one of
    // the four intersections is empty. Flexible rows can be assigned
    // independently to keep this intersection empty. Only forced rows
    // can prevent that choice.
    bool conflict(const Site &a,const Site &b) {
        ++counters[tested];
        for (auto x:a.options) for (auto y:b.options) {
            ++counters[comparisons];
            if (!(x.left & y.left) || !(x.right & y.right) ||
                !(x.left & y.right) || !(x.right & y.left)) return false;
        }
        return true;
    }

    const std::vector<Pair>& pairs_for(Mask rest) {
        auto [it,inserted]=saved.try_emplace(rest);
        if (!inserted) return it->second;
        auto &out=it->second;
        if (std::popcount(rest)<4) return out;
        std::vector<Site> sites;
        for (unsigned j=0; j<unsigned(width); ++j) {
            ++counters[columns];
            Mask allows[4]{};
            for (Mask t=rest;t;t&=t-1) {
                ++counters[rows];
                auto v=input[std::countr_zero(t)][j];
                for (;v;v&=v-1) allows[std::countr_zero(v)] |= t&-t;
            }
            if (std::find(allows,allows+4,rest)!=allows+4) continue;
            Site z{j,0,{}};
            bool can_cross=true;
            for (unsigned a=0;a<4;++a) for (unsigned b=0;b<a;++b) {
                ++counters[options];
                if ((allows[a]|allows[b])!=rest) continue;
                Mask x=rest^allows[a], y=rest^allows[b];
                if (std::popcount(x)<2 || std::popcount(y)<2) can_cross=false;
                z.options.push_back({x,y});
                z.colors |= (1u<<a)|(1u<<b);
            }
            if (z.colors && can_cross) sites.push_back(std::move(z));
        }
        counters[possible]+=sites.size();
        // Pack disjoint conflicts. A mismatch already paid at the
        // attachment consumes the extra change for the entire pair.
        for (unsigned a=0;a<sites.size();++a) {
            auto &x=sites[a];
            if (!x.colors) continue;
            for (unsigned b=a+1;b<sites.size();++b) {
                auto &y=sites[b];
                if (!y.colors || !conflict(x,y)) continue;
                out.push_back({x.index,y.index,x.colors,y.colors});
                y.colors=0;
                ++counters[packed];
                break;
            }
        }
        return out;
    }
    template<typename Profile>
    bool admissible(Mask rest,const Profile &p,int room) {
        if (room<0) return false;
        if (!mixed) return true;
        auto hit=[&](unsigned j,unsigned v){return (p[j/16]>>(4*(j%16)))&v;};
        for (auto e:pairs_for(rest)) {
            ++counters[consulted];
            if (hit(e.i,e.ci) && hit(e.j,e.cj)) {
                ++counters[charged];
                if (--room<0) {
                    ++counters[pruned];
                    return false;
                }
            }
        }
        return true;
    }
    int extra(Mask exterior) {
        return catalogue ? catalogue->extra(exterior) : Conflicts::extra(exterior);
    }
};

// Generated only from the pinned U34 solver. Its traversal, cost bins,
// witness price and complete grammar trace are shared by all arms.
#include "u35_core.hpp"

template<int W> void run(const Rows &data, int mode, int entry, Word limit,
                         bool strict,const std::string &file) {
    Clock t;
    Gate gate(data,mode,file);
    auto compiled=t.read();
    std::array<Word,Budget::length> total{};
    Word columns=0,probes=0,rows=0,count=0,first_fee=0;
    int optimum=-1,proof=0;
    std::string dag,filled;
    for (int pass=strict ? 0 : 1;pass<=1;++pass) {
        Chart<W> solver(data,gate,entry-1+pass,limit);
        bool done=true;
        try { solver.solve(); }
        catch (const Stop &) { done=false; }
        for (unsigned j=0;j<total.size();++j) total[j]+=solver.bill[j];
        columns+=solver.soft_columns;
        probes+=solver.soft_probes;
        rows+=solver.soft_rows;
        if (!pass) first_fee=limit-solver.left;
        limit=solver.left;
        filled=t.read();
        if (!done) break;
        if (!solver.root.count) {
            if (pass) throw std::runtime_error("invalid feasible cap");
            proof=1;
            continue;  // certified price, equality still needs a complete pass
        }
        if (proof && solver.cap!=entry) throw std::runtime_error("missed strict improvement");
        count=solver.root.count;
        optimum=solver.cap;
        dag=solver.trace();
        break;
    }
    auto traced=t.read();
    rusage mem{};
    if (getrusage(RUSAGE_SELF,&mem)) throw std::runtime_error("resident memory");
    std::cout << optimum << ' ' << count;
    for (auto v:total) std::cout << ' ' << v;
    std::cout << ' ' << columns << ' ' << probes << ' ' << rows;
    for (auto v:gate.catalogue ? gate.catalogue->bill : gate.bill) std::cout << ' ' << v;
    for (auto v:gate.counters) std::cout << ' ' << v;
    std::cout << ' ' << proof << ' ' << first_fee << ' ' << mem.ru_maxrss
              << ' ' << compiled << ' ' << filled << ' ' << traced << '\n' << dag;
}

#ifndef U35_LIBRARY
int main(int argc,char **argv) {
    int width,n,mode,cap,strict;
    Word limit;
    if (argc!=2 || !(std::cin>>n>>width>>mode>>cap>>limit>>strict) ||
        n<3 || n>12 || width<1 || width>2048 || cap<0 ||
        !(mode==0 || mode==1 || mode==2 || mode==8 || mode==9) ||
        (strict!=0 && strict!=1)) throw std::runtime_error("input");
    Rows r(n+1);
    for (auto &row:r) {
        std::string s;
        if (!(std::cin>>s) || int(s.size())!=width) throw std::runtime_error("row width");
        for (char c:s) {
            if (!(('1'<=c && c<='9') || ('a'<=c && c<='f'))) throw std::runtime_error("mask");
            row.push_back(c>='a' ? c-'a'+10 : c-'0');
        }
    }
    if (mode>=8) {
        if (!std::getenv("U34_CATALOG")) throw std::runtime_error("missing price table");
        setenv("U34_ROWS",std::to_string(mode).c_str(),1);
    }
    if (width<=32) run<2>(r,mode,cap,limit,strict,argv[1]);
    else if (width<=96) run<6>(r,mode,cap,limit,strict,argv[1]);
    else if (width<=192) run<12>(r,mode,cap,limit,strict,argv[1]);
    else run<128>(r,mode,cap,limit,strict,argv[1]);
}
#endif
