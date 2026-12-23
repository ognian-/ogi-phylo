#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

using Bits = std::uint64_t;
using Gap = std::int64_t;
using Quad = std::array<int,4>;
constexpr Gap UNIT = 1000000000;
struct Event {
    int name;
    Gap gap;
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
struct Input {
    std::vector<Event> events;
    std::vector<std::vector<Bits>> reject;
    int n = 0, options = 0, remain = 0;
    bool bad(int i,int j) const { return (reject[i][j/64] >> (j%64)) & 1; }
    int first(int j) const { return events[j].choices.front(); }
    int size(int j) const { return static_cast<int>(events[j].choices.size()); }
    explicit Input(std::istream &in) {
        int s,m;
        in.exceptions(std::ios::badbit | std::ios::failbit);
        in >> s >> m >> n;
        if (s < 0 || m < 0 || n < 0) throw std::invalid_argument("sizes");
        std::vector<Split> splits(s);
        for (auto& x : splits) in >> x.id >> x.hex_mask;
        const int width = (m + 63) / 64;
        std::vector<std::vector<int>> alternatives(m);
        std::vector<std::vector<Bits>> killed(s,std::vector<Bits>(width));
        for (int v=0; v<m; ++v) {
            int length;
            in >> length;
            for (int j=0; j<length; ++j) {
                int a;
                in >> a;
                if (a<0 || a>=s) throw std::invalid_argument("split");
                alternatives[v].push_back(a);
                for (int i=0; i<s; ++i)
                    if (splits[i].forbids(splits[a].id)) killed[i][v/64] |= Bits{1} << (v%64);
            }
        }
        reject.resize(m,std::vector<Bits>(width));
        for (int v=0; v<m; ++v)
            for (int a : alternatives[v])
                for (int j=0; j<width; ++j) reject[v][j] |= killed[a][j];
        events.resize(n);
        for (auto &e : events) {
            int count;
            in >> e.name >> e.gap >> count;
            if (e.gap<0 || e.gap>=UNIT || count<=0) throw std::invalid_argument("unset low event");
            options += count;
            std::vector<int> order(count);
            for (auto &v : order) {
                in >> v;
                if (v<0 || v>=m) throw std::invalid_argument("option");
            }
            // Removing a more restrictive option preserves every existential
            // join. One replacement with a smaller forbidden set suffices.
            auto degree = [&](int v) {
                int a=0;
                for (Bits z:reject[v]) a+=std::popcount(z);
                return a;
            };
            std::vector<std::pair<int,int>> ranked;
            for (int v:order) ranked.emplace_back(degree(v),v);
            std::sort(ranked.begin(),ranked.end());
            for (auto [cost,v]:ranked) {
                bool drop=false;
                for (int y:e.choices) {
                    int h=0;
                    while (h<width && !(reject[y][h]&~reject[v][h])) ++h;
                    if (h==width) { drop=true; break; }
                }
                if (!drop) e.choices.push_back(v);
            }
            remain += size_from(e);
        }
        std::sort(events.begin(),events.end(),[](auto &a,auto &b){
            return std::pair{a.gap,a.name}<std::pair{b.gap,b.name};
        });
    }
    static int size_from(const Event &e) { return static_cast<int>(e.choices.size()); }
    Quad names(Quad q) const {
        for (int &i:q) i=events[i].name;
        std::sort(q.begin(),q.end());
        return q;
    }
};
struct Arc {
    Bits conflict=0, supported=0;
    int pairs=0;
};
struct Counts {
    Gap edges=0, triples=0, admissible=0, cover=0, star=0, hard=0, easy=0;
};
struct Graph {
    const Input &in;
    const int n,words;
    std::vector<std::vector<Arc>> arcs;
    std::vector<std::vector<std::vector<Bits>>> blockers;
    std::vector<Bits> full;
    Counts stats;
    Graph(const Input &problem):in(problem),n(in.n),words((n+63)/64),arcs(n,std::vector<Arc>(n)),
                                  blockers(n),full(n) {
        for (int i=0;i<n;++i) {
            const int a=std::min(in.size(i),64);
            full[i]=a==64?~Bits{0}:(Bits{1}<<a)-1;
            blockers[i].resize(a+1,std::vector<Bits>(words));
        }
        for (int i=0;i<n;++i) for (int j=i+1;j<n;++j) {
            if (in.events[i].gap+in.events[j].gap>=UNIT) break;
            auto &a=arcs[i][j], &b=arcs[j][i];
            for (int x=0;x<in.size(i);++x) for (int y=0;y<in.size(j);++y) {
                if (in.bad(in.events[i].choices[x],in.events[j].choices[y])) {
                    if (x<64) a.conflict|=Bits{1}<<x;
                    if (y<64) b.conflict|=Bits{1}<<y;
                } else {
                    if (x<64) a.supported|=Bits{1}<<x;
                    if (y<64) b.supported|=Bits{1}<<y;
                    ++a.pairs;
                }
            }
            if (!a.pairs) throw std::invalid_argument("unpaid pair");
            b.pairs=a.pairs;
            if (a.pairs<in.size(i)*in.size(j)) {
                ++stats.edges;
                mark(i,j); mark(j,i);
            }
        }
    }
    void mark(int i,int j) {
        Bits mask=arcs[i][j].conflict;
        for (;mask;mask&=mask-1) blockers[i][std::countr_zero(mask)][j/64]|=Bits{1}<<(j%64);
        blockers[i].back()[j/64]|=Bits{1}<<(j%64);
    }
    const std::vector<Bits>* need(int i,int j,int k) const {
        const Bits x=full[i]&~(arcs[i][j].conflict|arcs[i][k].conflict);
        return x ? &blockers[i][std::countr_zero(x)] : nullptr;
    }
    bool covered(int i,int j,int k,int l) const {
        return (arcs[i][j].conflict|arcs[i][k].conflict|arcs[i][l].conflict)==full[i];
    }
    bool star(int i,int j,int k,int l) const {
        return in.size(i)<=64 && !(arcs[i][j].supported&arcs[i][k].supported&arcs[i][l].supported);
    }
    template<class Emit> void scan(Emit emit) {
        for (int i=0;i<n;++i) {
            auto si=in.events[i].gap;
            if (4*si>=UNIT) break;
            for (int j=i+1;j<n;++j) {
                const auto sj=si+in.events[j].gap;
                if (sj+2*in.events[j].gap>=UNIT) break;
                int stop=n;
                for (int k=j+1;k<n;++k) {
                    auto sk=sj+in.events[k].gap;
                    if (sk+in.events[k].gap>=UNIT) break;
                    while (stop>k+1 && sk+in.events[stop-1].gap>=UNIT) --stop;
                    if (stop<=k+1) break;
                    ++stats.triples;
                    stats.admissible+=stop-k-1;
                    auto *a=need(i,j,k),*b=need(j,i,k),*c=need(k,i,j);
                    for (int w=(k+1)/64; w*64<stop; ++w) {
                        Bits eligible=(a?(*a)[w]:~Bits{0}) & (b?(*b)[w]:~Bits{0}) & (c?(*c)[w]:~Bits{0});
                        if (!a&&!b&&!c)
                            eligible &= blockers[i].back()[w]|blockers[j].back()[w]|blockers[k].back()[w];
                        if (w==(k+1)/64) eligible &= ~Bits{0}<<((k+1)%64);
                        if (w==stop/64) eligible &= (Bits{1}<<(stop%64))-1;
                        for (;eligible;eligible&=eligible-1) {
                            int l=64*w+std::countr_zero(eligible);
                            if (!covered(i,j,k,l)||!covered(j,i,k,l)||!covered(k,i,j,l)||!covered(l,i,j,k)) continue;
                            ++stats.cover;
                            if (star(i,j,k,l)||star(j,i,k,l)||star(k,i,j,l)||star(l,i,j,k)) {
                                ++stats.star;
                                emit(Quad{i,j,k,l},UNIT-sk-in.events[l].gap,true);
                                continue;
                            }
                            auto x=in.first(i),y=in.first(j),z=in.first(k),u=in.first(l);
                            if (!in.bad(x,y)&&!in.bad(x,z)&&!in.bad(x,u)&&
                                !in.bad(y,z)&&!in.bad(y,u)&&!in.bad(z,u)) { ++stats.easy; continue; }
                            ++stats.hard;
                            emit(Quad{i,j,k,l},UNIT-sk-in.events[l].gap,false);
                        }
                    }
                }
            }
        }
    }
};
