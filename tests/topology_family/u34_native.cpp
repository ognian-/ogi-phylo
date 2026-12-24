// Paid U34 leaf-centroid chart. Input in physical tip order, UA last.
// Return only an entire optimal DAG. Native time includes construction,
// screen compilation, fill and witness, followed by separate trace time.
#include "u34_conflicts.hpp"
#include <chrono>
#include <ctime>
#include <deque>
#include <iostream>
#include <map>
#include <memory>
#include <utility>

#ifdef U34_PROJECT
#include "u34_exterior.hpp"
using Gate = Projected;
#else
using Gate = Conflicts;
#endif

struct Clock {
    std::clock_t cpu = std::clock();
    using Wall = std::chrono::steady_clock;
    Wall::time_point wall = Wall::now();
    std::string read() const {
        auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Wall::now()-wall).count();
        return std::to_string(Word(std::clock()-cpu)*1000000000/CLOCKS_PER_SEC)+" "+std::to_string(ns);
    }
};

struct Stop {};
using Edge = std::pair<int,int>;
struct Node {
    Mask tips;
    Word count;
    std::vector<Edge> edges;
};

struct Budget {
    enum Fee { outside, floor, products, checks, front, unions, probes, exact, verify, length };
    std::array<Word,length> bill{};
    Word left, soft_columns=0, soft_probes=0, soft_rows=0;
    explicit Budget(Word max) : left(max) {}
    void pay(Fee key, Word n=1) {
        if (n>left) throw Stop{};
        bill[key] += n;
        left -= n;
    }
};

template<int W> struct Chart : Budget {
    using Profile = std::array<Word,W>;
    using Value = std::pair<Profile,int>;
    struct Hash {
        std::size_t operator()(const Profile &p) const {
            Word h = 0;
            for (auto v : p) h = (h^v)*0x9e3779b97f4a7c15ull+(h>>23);
            return h^(h>>32);
        }
    };
    static int join(const Profile &x, const Profile &y, Profile &out) {
        int d = 0;
        for (int i=0; i<W; ++i) {
            Word a = x[i]&y[i];
            Word empty = ~(a|(a>>1)|(a>>2)|(a>>3))&0x1111111111111111ull;
            d += std::popcount(empty);
            out[i] = a|((x[i]|y[i])&(empty*15));
        }
        return d;
    }
    static int mismatch(const Profile &x, const Profile &y) {
        Profile scratch;
        return join(x,y,scratch);
    }
    struct Cell { Profile p; int price, node; };
    struct Bucket { Profile allowed{}; std::vector<const Cell*> values; };
    struct Memo {
        bool live=false, grouped=false;
        std::vector<Cell> cells;
        std::map<int,Bucket> groups;
    };
    struct Builder {
        std::vector<Cell> cells;
        std::unordered_map<Profile,int,Hash> by;
        void add(Chart &c, Mask mask, const Profile &p, int d, int a, int b) {
            auto [it,new_profile] = by.try_emplace(p,cells.size());
            if (new_profile) {
                cells.push_back({p,d,int(c.arena.size())});
                c.arena.push_back({mask,0,{}});
            }
            auto &cell = cells[it->second];
            if (d>cell.price) return;
            auto &node = c.arena[cell.node];
            if (d<cell.price) {
                node.count = 0;
                node.edges.clear();
                cell.price = d;
            }
            node.count += c.arena[a].count*c.arena[b].count;
            node.edges.emplace_back(a,b);
        }
    };
    const Rows &data;
    Gate &conflicts;
    Mask full, ua;
    int width, entry, cap;
    std::vector<Memo> memo;
    std::deque<Node> arena;
    std::vector<Value> suffix;
    std::array<unsigned char,65536> soft{};
    Node root;
    explicit Chart(const Rows &r, Gate &screen, int price, Word limit)
        : Budget(limit), data(r), conflicts(screen), full(screen.full), ua((full+1)/2),
          width(r.front().size()), entry(price), cap(price), memo(2*(full+1)), suffix(full+1), root{full,0,{}} {
        for (auto &x : suffix) x.second = -1;
        for (Mask b=1; b<=full; b*=2) {
            Profile p{};
            for (int i=0; i<16*W; ++i) {
                unsigned v = i<width ? data[std::countr_zero(b)][i] : 1;
                p[i/16] |= Word(v)<<(4*(i%16));
            }
            memo[b].live = true;
            memo[b].cells.push_back({p,0,int(arena.size())});
            arena.push_back({b,1,{}});
        }
    }
    // Cache the union of all smallest hitting sets and their size.
    // The code depends only on the subset of the 15 possible observations.
    const Value &exterior(Mask m) {
        Mask rest = full^m;
        auto &[x,f] = suffix[m];
        if (f>=0) return suffix[m];
        pay(outside,std::popcount(rest)-1);
        f = conflicts.extra(rest);
        soft_columns += width;
        soft_rows += width*std::popcount(rest);
        for (int j=0; j<16*W; ++j) {
            Word states = 1;
            if (j<width) {
                Mask observed = 0;
                for (Mask t=rest; t; t&=t-1)
                    observed |= 1u<<data[std::countr_zero(t)][j];
                auto &v = soft[observed];
                if (!v) {
                    int best=5, possible=0;
                    for (unsigned k=1; k<16; ++k) {
                        int n = std::popcount(k);
                        if (n>best) continue;
                        bool ok = true;
                        for (Mask a=observed; a; a&=a-1) {
                            ++soft_probes;
                            if (!(std::countr_zero(a)&k)) { ok=false; break; }
                        }
                        if (!ok) continue;
                        if (n<best) best=n, possible=0;
                        possible |= k;
                    }
                    v = 16*(best-1)+possible;
                }
                states = v&15;
                f += v>>4;
            }
            x[j/16] |= states<<(4*(j%16));
        }
        return suffix[m];
    }
    const std::vector<Cell> &visit(Mask m, bool child=true) {
        // Preserve the U30 meter for a normalized two-tip child and
        // a requested unrestricted two-tip hole (distinct memo keys).
        auto &slot = memo[m+(child && std::popcount(m)==2 ? full+1 : 0)];
        if (slot.live) return slot.cells;
        slot.live = true;
        Builder tmp;
        for (Mask a=(-m)&m; a<(m^a); a=(a-m)&m) {
            auto &left = visit(a);
            if (left.empty()) continue;
            auto &right = visit(m^a);
            for (auto &x : left) for (auto &y : right) {
                pay(products);
                Profile p;
                int d = x.price+y.price+join(x.p,y.p,p);
                tmp.add(*this,m,p,d,x.node,y.node);
            }
        }
        if (!tmp.cells.empty()) {
            auto &[allowed,cost] = exterior(m);
            for (auto &v : tmp.cells) {
                pay(checks);
                if (v.price+cost+mismatch(v.p,allowed)<=entry) slot.cells.push_back(v);
            }
        }
        return slot.cells;
    }
    const auto &groups(Mask m) {
        auto &s = memo[m];
        if (!s.grouped) {
            s.grouped = true;
            for (auto &x : visit(m,false)) s.groups[x.price].values.push_back(&x);
            for (auto &[price,b] : s.groups) {
                pay(unions,b.values.size()-1);
                for (auto v : b.values) for (int i=0; i<W; ++i) b.allowed[i] |= v->p[i];
            }
        }
        return s.groups;
    }
    void center(Mask c, const std::vector<std::pair<Mask,Mask>> &splits) {
        auto &last = groups(c);
        if (last.empty()) return;
        int minimum = last.begin()->first;
        Mask rest = full^c;
        Builder tmp;
        for (auto [a,b] : splits) {
            auto &left = groups(a);
            auto &right = groups(b);
            for (auto &[f,xs] : left) for (auto &[g,ys] : right) {
                if (f+g+minimum>cap) break;
                pay(front);
                Profile p;
                int d = f+g+join(xs.allowed,ys.allowed,p);
                for (auto &[q,ws] : last) {
                    if (d+q>cap) break;
                    pay(floor);
                    if (d+q+mismatch(p,ws.allowed)>cap) continue;
                    if (xs.values.size()==1 && ys.values.size()==1) {
                        tmp.add(*this,rest,p,d,xs.values[0]->node,ys.values[0]->node);
                    } else for (auto x : xs.values) for (auto y : ys.values) {
                        pay(front);
                        Profile z;
                        int cost = f+g+join(x->p,y->p,z);
                        if (cost+minimum<=cap) tmp.add(*this,rest,z,cost,x->node,y->node);
                    }
                    break;
                }
            }
        }
        std::stable_sort(tmp.cells.begin(),tmp.cells.end(),[](auto &a,auto &b){return a.price<b.price;});
        for (auto &x : tmp.cells) for (auto &[price,w] : last) {
            int subtotal = price+x.price;
            if (subtotal>cap) break;
            if (w.values.size()>1) {
                pay(probes);
                if (subtotal+mismatch(x.p,w.allowed)>cap) continue;
            }
            for (auto z : w.values) {
                pay(exact);
                int cost = subtotal+mismatch(x.p,z->p);
                if (cost<cap) cap=cost, root={full,0,{}};
                if (cost==cap) {
                    root.edges.emplace_back(x.node,z->node);
                    root.count += arena[x.node].count*arena[z->node].count;
                }
            }
        }
    }
    // Reorient the first derivation to the physical UA. The two
    // children of the artificial root meet at a suppressed edge.
    int first() const {
        std::vector<Mask> splits;
        auto walk = [&](auto &&self, int i) -> void {
            auto &v = arena[i];
            splits.push_back((v.tips&ua) ? full^v.tips : v.tips);
            if (v.edges.empty()) return;
            self(self,v.edges[0].first);
            self(self,v.edges[0].second);
        };
        walk(walk,root.edges[0].first);
        walk(walk,root.edges[0].second);
        std::sort(splits.begin(),splits.end());
        splits.erase(std::unique(splits.begin(),splits.end()),splits.end());
        std::map<Mask,Profile> live;
        int cost = 0;
        for (auto m : splits) {
            if (std::has_single_bit(m)) live[m] = memo[m].cells.front().p;
            else {
                Mask a = 0;
                for (auto &[b,x] : live) if ((b&m)==b) { a=b; break; }
                if (!a) throw std::runtime_error("physical root");
                cost += join(live.at(a),live.at(m^a),live[m]);
                live.erase(a);
                live.erase(m^a);
            }
        }
        return cost+mismatch(live.at(ua-1),memo[ua].cells.front().p);
    }
    void solve() {
        int n = std::popcount(full);
        for (Mask c=1; c<full; ++c) {
            int k = std::popcount(c);
            if (3*k<n || 2*k>n || (2*k==n && (c&ua))) continue;
            Mask rest = full^c;
            std::vector<std::pair<Mask,Mask>> splits;
            for (Mask a=(rest-1)&rest; a; a=(a-1)&rest) {
                Mask b = rest^a;
                if (a<b && std::max(std::pair{std::popcount(a),a},std::pair{std::popcount(b),b})
                          < std::pair{k,c}) splits.emplace_back(a,b);
            }
            if (!splits.empty()) center(c,splits);
        }
        if (!root.count) throw std::runtime_error("infeasible cap");
        pay(verify,std::popcount(full)-1);
        if (first()!=cap) throw std::runtime_error("reorientation");
    }
    std::string trace() {
        std::unordered_map<int,int> ids;
        std::ostringstream text;
        auto emit = [&](auto &&self, int i) -> int {
            if (auto f=ids.find(i); f!=ids.end()) return f->second;
            auto &v = arena[i];
            std::string edges;
            for (auto [a,b] : v.edges) {
                auto x = self(self,a);
                auto y = self(self,b);
                if (!edges.empty()) edges += ',';
                edges += std::to_string(x)+"/"+std::to_string(y);
            }
            int id = ids.size()+1;
            ids.emplace(i,id);
            text << id << ' ' << v.tips << ' ' << v.count << ' ' << (edges.empty() ? "-" : edges) << '\n';
            return id;
        };
        arena.push_back(std::move(root));
        emit(emit,int(arena.size()-1));
        return text.str();
    }
};

template<int W> void process(const Rows &r, int mode, int price, Word limit, const std::string &file) {
    Clock t;
    Gate screen(r,mode,file);
    auto compiled = t.read();
    Chart<W> solver(r,screen,price,limit);
    bool done = false;
    try {
        solver.solve();
        done = true;
    } catch (const Stop &) {}
    auto filled = t.read();
    auto count = done ? solver.root.count : 0;
    std::string dag = done ? solver.trace() : "";
    auto traced = t.read();
    std::cout << (done ? solver.cap : -1) << ' ' << count;
    for (auto v : solver.bill) std::cout << ' ' << v;
    std::cout << ' ' << solver.soft_columns << ' ' << solver.soft_probes << ' ' << solver.soft_rows;
    for (auto v : screen.bill) std::cout << ' ' << v;
    std::cout << ' ' << compiled << ' ' << filled << ' ' << traced << '\n' << dag;
}

int main(int argc, char **argv) {
#ifdef U34_PROJECT
    if (argc==3 && std::string(argv[1])=="--catalogue") {
        Clock t;
        Projected all(argv[2]);
        std::cout << t.read() << '\n';
        return 0;
    }
#endif
    int width,n,mode,cap;
    Word limit;
    if (argc!=2 || !(std::cin>>n>>width>>mode>>cap>>limit) || n<3 || n>12 ||
        width<1 || width>2048 || mode<0 || mode>2 || cap<0)
        throw std::runtime_error("expected n width mode cap budget then n+1 state vectors");
    Rows r(n+1);
    for (auto &row : r) {
        std::string s;
        if (!(std::cin>>s) || int(s.size())!=width) throw std::runtime_error("row width");
        for (unsigned char c : s) {
            int v = c>='a' ? c-'a'+10 : c-'0';
            if (v<1 || v>15) throw std::runtime_error("state");
            row.push_back(v);
        }
    }
    if (width<=32) process<2>(r,mode,cap,limit,argv[1]);
    else if (width<=96) process<6>(r,mode,cap,limit,argv[1]);
    else if (width<=192) process<12>(r,mode,cap,limit,argv[1]);
    else process<128>(r,mode,cap,limit,argv[1]);
}
