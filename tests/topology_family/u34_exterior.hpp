// Separate diagnostic only. A complete unrooted price table for every
// observed partition on 6, 7 or 8 rows. A table entry counts changes
// in excess of the single-character floor. Charge every scalar join.
#pragma once
#include "u34_conflicts.hpp"
#include <cstdlib>
#include "u34_nine.hpp"

struct Projected : Conflicts {
    Ninth ninth;
    struct Branch { unsigned states, price; };
    enum Cost { patterns, joins, writes, masks, columns, adds, scans, lifts, queries, better, increase, size };
    std::array<Word,size> cost{};
    std::vector<int> excess;

    // Unordered rooted trees on all but the last row, then the
    // outgroup edge. The order depends only on the subset size.
    template<int K>
    std::vector<unsigned char> catalogue(const std::array<unsigned,K> &row, unsigned floor) {
        constexpr Mask all = (1u<<(K-1))-1;
        std::array<std::vector<Branch>,all+1> cells;
        for (Mask m=1; m<=all; ++m) {
            if (std::has_single_bit(m)) {
                cells[m].push_back({row[std::countr_zero(m)],0});
                continue;
            }
            for (Mask a=m&-m; a<(m^a); a=(a-m)&m)
                for (auto x : cells[a]) for (auto y : cells[m^a]) {
                    unsigned meet = x.states&y.states;
                    cells[m].push_back({meet ? meet : x.states|y.states,x.price+y.price+!meet});
                    ++cost[joins];
                }
        }
        std::vector<unsigned char> price;
        price.reserve(cells[all].size());
        for (auto x : cells[all]) {
            price.push_back(x.price+!(x.states&row[K-1])-floor);
            ++cost[joins];
            ++cost[writes];
        }
        ++cost[patterns];
        return price;
    }

    // Alignment-independent version. Cache every restricted-growth
    // pattern in lexical order. The table stores single bytes only.
    template<int K> void transfer(std::vector<std::vector<unsigned char>> &lookup,
                                  std::ifstream *in,std::ofstream *out) {
        std::array<unsigned,K> row{};
        auto visit = [&](auto &&self,int j,unsigned key,unsigned colors) -> void {
            if (j==K) {
                if (in) {
                    int trees = 1;
                    for (int i=3; i<K; ++i) trees *= 2*i-3;
                    lookup[key].resize(trees);
                    if (!in->read(reinterpret_cast<char*>(lookup[key].data()),trees))
                        throw std::runtime_error("incomplete catalogue");
                } else {
                    auto v = catalogue<K>(row,colors-1);
                    out->write(reinterpret_cast<const char*>(v.data()),v.size());
                    if (!*out) throw std::runtime_error("catalogue write");
                }
                return;
            }
            for (unsigned c=0; c<=colors && c<4; ++c) {
                row[j] = 1u<<c;
                self(self,j+1,key*4+c,std::max(colors,c+1));
            }
        };
        visit(visit,0,0,0);
    }
    explicit Projected(const std::string &path) : Conflicts(Rows{{1}},0,"") {
        std::ofstream out(path,std::ios::binary);
        std::vector<std::vector<unsigned char>> unused;
        transfer<6>(unused,nullptr,&out);
        transfer<7>(unused,nullptr,&out);
        transfer<8>(unused,nullptr,&out);
        out.close();
        if (!out) throw std::runtime_error("catalogue close");
    }

    template<int K> void project(const Rows &r,std::ifstream *in,bool nine=false) {
        std::vector<std::vector<unsigned char>> lookup(1u<<(2*K-2));
        if (in) transfer<K>(lookup,in,nullptr);
        int trees = 1;
        for (int i=3; i<K; ++i) trees *= 2*i-3;
        std::vector<unsigned char> sums(trees);
        for (Mask m=1; m<full; ++m) if (std::popcount(m)==K) {
            ++cost[masks];
            std::fill(sums.begin(),sums.end(),0);
            for (int j=0; j<width; ++j) {
                unsigned next=0, id[9]{}, key=0, k=0;
                std::array<unsigned,K> row{};
                for (Mask a=m; a; a&=a-1) {
                    unsigned &v = id[r[std::countr_zero(a)][j]];
                    if (!v) v = ++next;
                    row[k++] = 1u<<(v-1);
                    key = 4*key+v-1;
                }
                auto &price = lookup[key];
                if (price.empty()) price = catalogue<K>(row,next-1);
                if (int(price.size())!=trees) throw std::runtime_error("catalogue size");
                for (int i=0; i<trees; ++i) sums[i] += price[i];
                ++cost[columns];
                cost[adds] += trees;
            }
            excess[m] = *std::min_element(sums.begin(),sums.end());
            cost[scans] += trees;
        }
        if (nine) ninth.compute(r,lookup,excess);
    }

    Projected(const Rows &r,int mode,const std::string &file)
        : Conflicts(r,mode,file), excess(full+1) {
        auto key = std::getenv("U34_ROWS");
        int depth = key ? std::stoi(key) : 7;
        if (depth<6 || depth>9 || mode!=2 || width>20 || std::popcount(full)<11)
            throw std::runtime_error("projection scope");
        auto file_name = std::getenv("U34_CATALOG");
        std::ifstream src;
        if (file_name) src.open(file_name,std::ios::binary);
        auto input = file_name ? &src : nullptr;
        project<6>(r,input);
        if (depth>=7) project<7>(r,input);
        if (depth==9 && !input) throw std::runtime_error("need eight-row catalogue");
        if (depth>=8) project<8>(r,input,depth==9);
        if (input && depth>=8 && src.peek()!=std::char_traits<char>::eof())
            throw std::runtime_error("trailing catalogue");
        // Missing colors require at least one additional edge each.
        // Hence excess on a restriction cannot exceed full excess.
        for (Mask m=1; m<full; ++m) if (std::popcount(m)>depth) {
            for (Mask b=m; b; b&=b-1) {
                ++cost[lifts];
                excess[m] = std::max(excess[m],excess[m^(b&-b)]);
            }
        }
    }
    int extra(Mask exterior) {
        auto base = Conflicts::extra(exterior);
        ++cost[queries];
        if (excess[exterior]<=base) return base;
        ++cost[better];
        cost[increase] += excess[exterior]-base;
        return excess[exterior];
    }
    ~Projected() {
        for (auto v : cost) std::cerr << v << ' ';
        std::cerr << '\n';
        if (ninth.sets) ninth.receipt();
    }
};
