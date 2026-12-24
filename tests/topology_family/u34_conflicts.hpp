// U34 exterior certificates. An exterior is a subset of the n+1 terminals.
// Mark minimal row witnesses once and propagate their site obligations to
// larger exteriors by a bitwise subset transform. No paid join is hidden here.
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

using Word = std::uint64_t;
using Mask = unsigned;
using Rows = std::vector<std::vector<unsigned>>;

struct Conflicts {
    enum Fee { graph, paths, codes, tests, seeds, propagate, lookups, reads,
               pairs, triples, decisions, touches, credits, length };
    std::array<Word,length> bill{};
    bool greedy;
    int width;
    Mask full;
    std::vector<Mask> sites;
    int stride = 0;
    std::vector<Word> table;

    void mark(Mask rows, int index) {
        ++bill[seeds];
        table[rows*stride+index/64] |= Word{1}<<(index%64);
    }

    // Enumerate each simple cycle starting and ending at its smallest
    // vertex. Distinct rows supporting the same state pair are alternatives.
    void cycles(int i, int j, int index, const Rows &data) {
        Mask adj[8][8]{};
        int r = 0;
        for (auto &row : data) {
            ++bill[graph];
            int a = std::countr_zero(row[i]), b = std::countr_zero(row[j])+4;
            adj[a][b] |= 1u<<r;
            adj[b][a] |= 1u<<r++;
        }
        for (int first=0; first<4; ++first) {
            auto visit = [&](auto &&self, int cur, int second, Mask taken, Mask used) -> void {
                for (int v=cur<4 ? 4 : first; v<(cur<4 ? 8 : 4); ++v) {
                    ++bill[paths];
                    auto bits = adj[cur][v];
                    if (!bits) continue;
                    if (v==first) {
                        if (cur<=second) continue;  // no two-edge return or reverse repeat
                    } else if (taken&(1u<<v)) continue;
                    for (; bits; bits &= bits-1) {
                        Mask next = used|(bits&-bits);
                        if (v==first) mark(next,index);
                        else self(self,v,cur==first ? v : second,taken|(1u<<v),next);
                    }
                }
            };
            visit(visit,first,8,1u<<first,0);
        }
    }

    // A partition on five ordered rows has a canonical first symbol A.
    // Store the remaining four 2-bit symbols as a byte.
    static unsigned code(const std::string &word) {
        if (word.size()!=5 || word[0]!='A') throw std::runtime_error("partition");
        unsigned key = 0;
        for (auto c : word) key = 4*key+std::string("ACGT").find(c);
        return key;
    }

    void five(const Rows &data, const std::string &file, int offset) {
        std::ifstream src(file);
        std::string line;
        std::getline(src,line);
        std::array<int,256> ids{};
        std::vector<unsigned char> bad(53*53*53);
        int n = 0, patterns = 0;
        while (std::getline(src,line)) {
            std::istringstream in(line);
            std::string skip,x,y,z;
            if (!(in>>skip>>skip>>x>>y>>z)) throw std::runtime_error("triple input");
            for (auto a : {x,y,z}) if (!ids[code(a)]) ids[code(a)] = ++n;
            if (n>52) throw std::runtime_error("triple range");
            std::array<int,3> c{ids[code(x)],ids[code(y)],ids[code(z)]};
            std::sort(c.begin(),c.end());
            do bad[(c[0]*53+c[1])*53+c[2]] = 1;
            while (std::next_permutation(c.begin(),c.end()));
            ++patterns;
        }
        if (patterns!=200) throw std::runtime_error("triple catalogue");
        for (Mask m=1; m<=full; ++m) if (std::popcount(m)==5) {
            int id[20];
            for (int i=0; i<width; ++i) {
                int next = 0, label[9]{}, key = 0;
                for (Mask v=m; v; v&=v-1) {
                    int &a = label[data[std::countr_zero(v)][i]];
                    if (!a) a = ++next;
                    key = 4*key+a-1;
                }
                id[i] = ids[key];
                ++bill[codes];
            }
            int index = offset;
            for (int i=0; i<width; ++i) for (int j=i+1; j<width; ++j) {
                auto p = bad.data()+(id[i]*53+id[j])*53;
                for (int k=j+1; k<width; ++k,++index) {
                    ++bill[tests];
                    if (p[id[k]]) mark(m,index);
                }
            }
        }
    }

    Conflicts(const Rows &data, int mode, const std::string &file)
        : greedy(mode==1), width(data.front().size()), full((1u<<data.size())-1) {
        if (mode==0) return;
        if (width>20) throw std::runtime_error("conflict width");
        for (auto &row : data) for (auto v : row)
            if (!std::has_single_bit(v)) throw std::runtime_error("ambiguous conflict input");
        for (int i=0; i<width; ++i) for (int j=i+1; j<width; ++j)
            sites.push_back((1u<<i)|(1u<<j));
        int offset = sites.size();
        if (!greedy) for (int i=0; i<width; ++i) for (int j=i+1; j<width; ++j)
            for (int k=j+1; k<width; ++k) sites.push_back((1u<<i)|(1u<<j)|(1u<<k));
        stride = (sites.size()+63)/64;
        table.resize((full+1)*stride);
        int index = 0;
        for (int i=0; i<width; ++i) for (int j=i+1; j<width; ++j)
            cycles(i,j,index++,data);
        if (!greedy && width>=3) five(data,file,offset);
        for (Mask b=1; b<=full; b*=2) for (Mask m=0; m<=full; ++m) if (m&b) {
            for (int j=0; j<stride; ++j)
                table[m*stride+j] |= table[(m^b)*stride+j];
            bill[propagate] += stride;
        }
    }

    // Branch on paying for a site or making it unavailable. Excluding
    // it forces its pair-neighbors and contracts its remaining triples.
    int cover(const std::vector<Mask> &edges) {
        if (edges.empty()) return 0;
        ++bill[decisions];
        std::array<int,20> degree{};
        for (auto m : edges) for (; m; m&=m-1) ++degree[std::countr_zero(m)];
        Mask bit = 1u<<(std::max_element(degree.begin(),degree.end())-degree.begin());
        std::vector<Mask> child;
        Mask forced = 0;
        for (auto e : edges) {
            if (!(e&bit)) child.push_back(e);
            else if (std::has_single_bit(e^bit)) forced |= e^bit;
        }
        bill[touches] += 2*edges.size();
        int pay = 1+cover(child), skip = std::popcount(forced);
        if (skip>=pay) return pay;
        child.clear();
        for (auto e : edges) if (!(e&forced)) child.push_back(e&~bit);
        bill[touches] += edges.size();
        return std::min(pay,skip+cover(child));
    }

    int extra(Mask exterior) {
        if (!stride) return 0;
        ++bill[lookups];
        std::vector<Mask> edges;
        Mask used = 0, forbidden[20]{};
        int result = 0;
        for (int k=0; k<stride; ++k) {
            auto bits = table[exterior*stride+k];
            ++bill[reads];
            for (; bits; bits&=bits-1) {
                auto m = sites[k*64+std::countr_zero(bits)];
                ++bill[touches];
                if (greedy) {
                    ++bill[pairs];
                    if (!(used&m)) ++result, used |= m;
                    continue;
                }
                auto i = std::countr_zero(m), j = std::countr_zero(m&(m-1));
                if (std::popcount(m)==2) {
                    ++bill[pairs];
                    forbidden[i] |= 1u<<j;
                } else {
                    if ((forbidden[i]|forbidden[j])&m) continue;
                    ++bill[triples];
                }
                edges.push_back(m);
            }
        }
        if (!greedy) result = cover(edges);
        bill[credits] += result;
        return result;
    }
};
