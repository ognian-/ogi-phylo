// S33. Hosted, standalone exact index for the optional-separator class.
// Each of the six states represents physical named trees or pairs of branches.
// See publication/S33-separators.md for the partition and its inverse.
#include <gmpxx.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using Z = mpz_class;
using V = std::vector<Z>;
using Pair = std::array<Z,2>;
using Name = std::set<Z>;
using L = std::uint64_t;

static void check(bool good, std::string const &reason) {
    if (!good) throw std::runtime_error(reason);
}
static int size(Z const &s) { return int(mpz_popcount(s.get_mpz_t())); }
static int first(Z const &s) { return int(mpz_scan1(s.get_mpz_t(),0)); }
static bool covers(Z const &a, Z const &b) { return (a&b)==b; }
static Z bit(int i) { return Z(1)<<i; }
static Z pop(Z &x, Z const &base) {
    check(base>0 && x>=0,"invalid radix");
    Z r=x%base;
    x/=base;
    return r;
}
static Z combine(Z const &x, Z const &base, Z const &r) {
    check(x>=0 && r>=0 && r<base,"digit out of range");
    return x*base+r;
}

// Both directions on every physical edge, including the unary ancestor leaf.
// Within an orientation the two rooted children have no specified order.
struct Physical {
    std::map<Z,Pair> branch;
    Physical(int n, Name const &input) {
        check(int(input.size())==n-1,"wrong number of clades");
        Z U=bit(n+1)-1;
        V spot(n);
        for (int i=0;i<n;++i) spot[i]=bit(i);
        for (auto const &s:input) {
            check(s>0 && s<bit(n) && size(s)>=2,"invalid physical mask");
            Z a=spot[first(s)], b=s^a;
            check(a>0 && b>0 && (a&b)==0 && spot[first(b)]==b,"nonbinary tree");
            branch[s]={a,b};
            branch[U^a]={b,U^s};
            branch[U^b]={a,U^s};
            spot[first(b)]=0;
            spot[first(s)]=s;
        }
        check(spot.front()==bit(n)-1,"root absent");
    }
    bool edge(Z const &x) const { return size(x)==1 || branch.contains(x); }
    Pair split(Z const &x) const {
        auto it=branch.find(x);
        check(it!=branch.end(),"absent directed branch");
        return it->second;
    }
};

// Counts and random access to a free junction, or to one where both root
// children must contain fixed units. The last f units are transferable.
// sign>0 forces a direct first child. sign<0 forbids that child.
struct Junction {
    Z U;
    V D{0,1};
    V even{1};
    Junction(int n):U(bit(n+1)-1) {
        for (int i=2;i<=n+2;++i) D.push_back((2*i-3)*D[i-1]);
        for (int i=1;i<=n+2;++i) even.push_back(2*i*even[i-1]);
    }
    void emit(Name &tree, Z x) const {
        check(x>0 && x<U,"empty or full edge");
        if ((x&(U+1)/2)!=0) x=U^x;
        if (size(x)>1) tree.insert(x);
    }
    static Z choose(int n, int k) {
        if (k<0 || k>n) return 0;
        Z r;
        mpz_bin_uiui(r.get_mpz_t(),n,k);
        return r;
    }
    Z ways(int n, int f=0, int sign=0) {
        check(n>=1 && n>f && f>=0 && (!sign || n>f+1),"bad junction");
        if (sign>0) return D[n-1];
        // A flexible leaf can subdivide any edge below the root,
        // never the stem above it. This keeps both fixed children present.
        Z r=D[n];
        if (f) {
            int fixed=n-f;
            if (fixed==1) return 0;
            r=D[fixed]*even[n-2]/even[fixed-2];
        }
        if (sign<0) r-=D[n-1];
        check(r>=0,"negative junction mass");
        return r;
    }
    // Choose subsets of the fixed and transferable groups independently.
    static void take(V const &x, int start, int end, int k, Z ordinal, V &a,V &b) {
        for (int i=start;i<end;++i) {
            if (k==0 || k==end-i) {
                V &dest=k==0?b:a;
                dest.insert(dest.end(),x.begin()+i,x.begin()+end);
                k=0;
                break;
            }
            Z w=choose(end-i-1,k-1);
            if (ordinal<w) { a.push_back(x[i]); --k; }
            else { b.push_back(x[i]); ordinal-=w; }
        }
        check(!k && !ordinal,"invalid subset ordinal");
    }
    static Z subset(V const &x, int start,int end,int k,Z const &mask) {
        Z ordinal=0;
        for (int i=start;i<end;++i) {
            if (k==0 || k==end-i) return ordinal;
            if (covers(mask,x[i])) --k;
            else ordinal+=choose(end-i-1,k-1);
        }
        check(!k,"subset size mismatch");
        return ordinal;
    }
    template<class Callback>
    static void parts(int n,int f,int sign,bool descending,Callback match) {
        int fixed=n-f;
        for (int j=0;j<fixed-1;++j) for (int m=0;m<=f;++m) {
            int a=descending?fixed-2-j:j, b=descending?f-m:m;
            if (sign && ((a+b==0)!=(sign>0))) continue;
            if (match(a,b)) return;
        }
        throw std::runtime_error("junction resolution is outside family");
    }
    Z build(Name &tree, V const &x, Z ordinal, int f=0, int sign=0) {
        int n=int(x.size());
        check(ordinal>=0 && ordinal<ways(n,f,sign),"junction index out of bounds");
        if (n==1) return x[0];
        Z result;
        Z end=ways(n,f,sign);
        bool descending=2*ordinal>end;
        parts(n,f,sign,descending,[&](int a,int b) {
            int k=1+a+b;
            Z w=choose(n-f-1,a)*choose(f,b)*D[k]*D[n-k];
            if (descending) {
                end-=w;
                if (ordinal<end) return false;
                ordinal-=end;
            } else if (ordinal>=w) { ordinal-=w; return false; }
            Z right=pop(ordinal,D[n-k]), left=pop(ordinal,D[k]);
            Z flex=pop(ordinal,choose(f,b));
            V A{x[0]}, B;
            take(x,1,n-f,a,ordinal,A,B);
            take(x,n-f,n,b,flex,A,B);
            Z u=build(tree,A,left), v=build(tree,B,right);
            check((u&v)==0,"overlap");
            result=u|v;
            emit(tree,result);
            return true;
        });
        return result;
    }
    Z rank(Physical const &p, V const &x, int f=0,int sign=0) {
        int n=int(x.size());
        if (n==1) return 0;
        Z whole=0;
        for (auto const &y:x) whole|=y;
        auto [l,r]=p.split(whole);
        if (!covers(l,x[0])) std::swap(l,r);
        V A,B;
        int b=0;
        for (int i=0;i<n;++i) {
            if (covers(l,x[i])) { A.push_back(x[i]); b+=i>=n-f; }
            else { check(covers(r,x[i]),"junction cuts a required unit"); B.push_back(x[i]); }
        }
        bool descending=2*int(A.size())>n;
        Z result=descending?ways(n,f,sign):Z(0);
        parts(n,f,sign,descending,[&](int i,int j) {
            int k=1+i+j;
            Z block=choose(n-f-1,i)*choose(f,j)*D[k]*D[n-k];
            if (descending) result-=block;
            if (k!=int(A.size()) || j!=b) {
                if (!descending) result+=block;
                return false;
            }
            Z index=subset(x,1,n-f,i,l);
            index=combine(index,choose(f,j),subset(x,n-f,n,j,l));
            index=combine(index,D[k],rank(p,A));
            result+=combine(index,D[n-k],rank(p,B));
            return true;
        });
        check(result<ways(n,f,sign),"junction rank overflow");
        return result;
    }
};

enum State { O0, O1, BOTH, HIDDEN, Q0, Q1, STATES };
using Mass=std::array<Z,STATES>;
enum Kind { OFF, MOVE, PIVOT, JUMP };
static int color(int s) { return s==O1 || s==Q1; }
static bool down(int s) { return s==Q0 || s==Q1; }
static std::vector<Kind> kinds(int s) {
    if (s==HIDDEN) return {OFF};
    if (s==BOTH) return {MOVE};
    return {PIVOT,JUMP};
}

// A child contributes one of four terms. (0) unit to each side, (1) to
// distinguished side, (2) special, (3) to opposite side. The special term
// is an unrestricted child, or the pivot path for JUMP.
using Key=std::array<int,4>;
using Weights=std::array<Z,4>;
struct Gate { bool show=true, hide=true; };
struct Option {
    int a=-1,b=-1;
    Z weight(Mass const &n) const {
        Z w=0;
        if (a>=0) w=n[a];
        if (b>=0) w+=n[b];
        return w;
    }
    void distribute(Mass &outside,Z const &x) const {
        if (a>=0) outside[a]+=x;
        if (b>=0) outside[b]+=x;
    }
};
static Option option(Kind k,int d,int j, Gate const &g) {
    if (j==0) return g.hide ? Option{HIDDEN} : Option{};
    if (j==2 && k==JUMP) return g.hide ? Option{Q0+d} : Option{};
    if (!g.show) return {};
    if (j==2) return {BOTH};
    return {j==1 ? d : 1-d, k==JUMP ? BOTH : -1};
}

struct Budget {
    L cells=0, terms=0, tries=0, cap=1500000;
    void cell() { check(++cells<=cap,"cell limit"); }
    void trial() { check(++tries<=16*cap,"product limit"); }
};

struct Poly {
    Kind kind{};
    int d{};
    bool flat=true;
    std::vector<Weights> w;
    std::vector<std::map<Key,Z>> prefix;
    std::array<V,4> powers;

    void init(Kind k,int c,Budget &budget) {
        kind=k;
        d=c;
        int n=int(w.size());
        for (int i=1;i<n;++i) if (w[i]!=w[0]) flat=false;
        if (flat) {
            for (int j=0;j<4;++j) {
                auto &p=powers[j];
                p.push_back(1);
                for (int i=0;i<n;++i) p.push_back(p.back()*w[0][j]);
            }
            return;
        }
        prefix.resize(n+1);
        prefix[0][{}]=1;
        budget.cell();
        for (int i=0;i<n;++i) for (auto const &[key,b]:prefix[i]) {
            for (int j=0;j<4;++j) if (w[i][j]!=0) {
                if (kind==JUMP && j==2 && key[j]) continue;
                Key dest=key;
                ++dest[j];
                budget.trial();
                auto [it,inserted]=prefix[i+1].try_emplace(dest,0);
                if (inserted) budget.cell();
                it->second+=b*w[i][j];
            }
        }
    }
    Z coefficient(int n,Key key) const {
        if (!flat) {
            auto it=prefix[n].find(key);
            if (it==prefix[n].end()) return 0;
            return it->second;
        }
        Z r=1;
        for (int j=0;j<4;++j) if (key[j]) {
            r*=Junction::choose(n,key[j]);
            r*=powers[j][key[j]];
            n-=key[j];
        }
        return r;
    }
    template<class F>
    void each(Budget &budget,F finish) const {
        int n=int(w.size());
        if (!flat) {
            for (auto const &[key,b]:prefix[n]) if (kind!=JUMP || key[2]==1) finish(key,b);
            return;
        }
        // Identical factors: skip the prefix table, not the label permutations.
        if (!n) {
            if (kind!=JUMP) { budget.cell(); finish({},Z(1)); }
            return;
        }
        if (kind==JUMP && !w[0][2]) return;
        for (int h=0;h<=(w[0][0]?n:0);++h)
        for (int a=0;a<=(w[0][1]?n-h:0);++a) {
            int low=kind==JUMP?1:0, high=w[0][2] ? (kind==JUMP ? std::min(n-h-a,1) : n-h-a) : 0;
            if (!w[0][3]) low=std::max(low,n-h-a);
            for (int b=low;b<=high;++b) {
                Key key{h,a,b,n-h-a-b};
                budget.cell();
                finish(key,coefficient(n,key));
            }
        }
    }
    // Reverse the coefficient product to price each child boundary state.
    template<class F>
    void reverse(std::map<Key,Z> adj,F send) const {
        int n=int(w.size());
        if (!n) return;
        if (flat) {
            Weights sum{};
            for (auto const &[key,v]:adj) {
                Z r=v*coefficient(n,key);
                for (int j=0;j<4;++j) sum[j]+=r*key[j];
            }
            for (int j=0;j<4;++j) if (sum[j]) {
                Z den=w[0][j]*n;
                check(den>0 && sum[j]%den==0,"asymmetric coefficient");
                sum[j]/=den;
                for (int i=0;i<n;++i) send(i,j,sum[j]);
            }
            return;
        }
        for (int i=n-1;i>=0;--i) {
            std::map<Key,Z> prev;
            for (auto const &[key,v]:adj) for (int j=0;j<4;++j) if (key[j] && w[i][j]) {
                Key p=key;
                --p[j];
                auto it=prefix[i].find(p);
                if (it==prefix[i].end()) continue;
                send(i,j,v*it->second);
                prev[p]+=v*w[i][j];
            }
            adj.swap(prev);
        }
    }
};

using Selection=std::pair<int,Z>;
struct Range { Kind kind; Key key; Z end; };
struct Bag {
    Z mask;
    int parent=-1, copies=0;
    Gate gate;
    std::array<V,2> tips;
    std::vector<int> child;
    std::map<std::pair<Kind,int>,Poly> models;
    Mass inside{},outside{};
    std::array<std::vector<Range>,STATES> ranges;
    Z shown;
    int weakSize=1;
};
struct Lock {
    int all=0; // 0 free, 1 shown, -1 hide all unit markers
    std::map<Z,int> marker;
};
struct Instance {
    std::vector<std::string> rows;
    int signal=0;
};
struct UnitLists {
    std::array<V,2> x;
    V flexible,group,both;
    int jump=-1;
    UnitLists(Bag const &v,int state,Kind k,Z const &outside,Pair const &above):x(v.tips) {
        if (down(state)) {
            for (int c:{0,1}) x[c].insert(x[c].begin(),above[c]);
        } else if (state==BOTH) group.push_back(outside);
        else if (state!=HIDDEN) {
            if (k==PIVOT) flexible.push_back(outside);
            else x[color(state)].push_back(outside);
        }
    }
    void add(Kind k,int d,int j,int child,Z const &domain,Pair const &branches) {
        if (j==0) for (int c:{0,1}) x[c].push_back(branches[c]);
        else if (j==1) x[d].push_back(domain);
        else if (j==3) x[1-d].push_back(domain);
        else if (k!=JUMP) both.push_back(domain);
        else { check(k==JUMP && jump<0,"duplicate pivot path"); jump=child; }
    }
    void finish(int d) { x[d].insert(x[d].end(),flexible.begin(),flexible.end()); }
};

struct Index {
    int n,score=0,largest=0,degree=0;
    Z signal,total;
    Junction junction;
    Budget budget;
    std::vector<Bag> bags;
    Index(Instance const &in, Lock lock,L cap):n(int(in.rows.size())-1),junction(n) {
        budget.cap=cap;
        parse(in,lock);
        for (int i=int(bags.size())-1;i>=0;--i) compile(i);
        auto &root=bags[0];
        total=root.inside[O0]+root.inside[BOTH];
        root.outside[O0]=root.outside[BOTH]=1;
        for (auto &v:bags) support(v);
    }

    void parse(Instance const &in,Lock const &lock) {
        check(n>=2 && n<=2048,"tip limit");
        int width=int(in.rows.front().size());
        check(width>0 && width<=4096 && in.signal>=0 && in.signal<width,"site limit or signal absent");
        for (auto const &r:in.rows)
            check(int(r.size())==width && r.find_first_not_of("ACGT")==std::string::npos,"incomplete DNA");
        std::map<Z,int,std::greater<Z>> marks;
        for (int j=0;j<width;++j) {
            Z mask=0;
            std::map<char,int> counts;
            char a=in.rows[0][j];
            for (int i=0;i<=n;++i) {
                char b=in.rows[i][j];
                ++counts[b];
                if (b!=a) mpz_setbit(mask.get_mpz_t(),i-1);
            }
            int multi=0;
            for (auto [x,k]:counts) multi+=k>=2;
            if (j!=in.signal && multi<=1) { score+=int(counts.size())-1; continue; }
            check(counts.size()==2,"nonbinary active column");
            if (j==in.signal) signal=mask;
            else { ++marks[mask]; ++score; }
        }
        for (auto const &[mask,x]:lock.marker)
            check(marks.contains(mask) && !lock.all && (x==1 || x==-1),"unrecognized marker constraint");
        bags.resize(1+marks.size());
        bags[0].mask=bit(n)-1;
        int i=0;
        for (auto const &[m,r]:marks) {
            Bag &v=bags[++i];
            v.mask=m;
            v.copies=r;
            int request=lock.all<0 && r>1 ? 0 : lock.all;
            if (lock.marker.contains(m)) request=lock.marker.at(m);
            v.gate={request>=0,r==1 && request<=0};
            for (int p=0;p<i;++p) if ((m&bags[p].mask)!=0) {
                check(covers(bags[p].mask,m),"crossing markers");
                v.parent=p;
            }
            check(v.parent>=0,"missing root");
            bags[v.parent].child.push_back(i);
        }
        for (auto &v:bags) {
            Z local=v.mask;
            for (int child:v.child) local^=bags[child].mask;
            while (local) {
                int pos=first(local);
                v.tips[mpz_tstbit(signal.get_mpz_t(),pos)].push_back(bit(pos));
                mpz_clrbit(local.get_mpz_t(),pos);
            }
            check(!v.tips[0].empty() && !v.tips[1].empty(),"missing bag color");
            degree=std::max(degree,int(v.child.size())+(v.parent>=0));
        }
        score+=int(bags.size());
    }

    // x and y include the entry units on the two sides. PIVOT fixes a
    // canonical signal edge. Q states must also avoid a parent-pivot tie.
    Z local(Bag const &v,int s,Kind k,Key const &key) {
        int d=color(s);
        int x=int(v.tips[d].size())+key[0]+key[1];
        int y=int(v.tips[1-d].size())+key[0]+key[3];
        if (s==O0 || s==O1 || down(s)) ++x;
        if (down(s)) ++y;
        if (k==JUMP) return junction.D[x]*junction.D[y];
        if (k==OFF) {
            // At a nonpivot the two sides are rooted independently.
            return junction.D[x]*junction.D[y]*junction.even[x+y+key[2]-2]/junction.even[x+y-2];
        }
        // Prune the unconstrained displayed ports at a pivot. Reinsert
        // them in label order by subdividing any unrooted interface edge.
        int m=x+y+(k==MOVE), f=key[2];
        Z r=junction.ways(x,k==PIVOT && !down(s))*junction.D[y];
        r*=junction.D[m+f-1]/junction.D[m-1];
        if (down(s)) {
            // In a tie each insertion has three prohibited edges:
            // the signal edge and both branches facing the parent.
            Z tie=junction.D[x-1]*junction.D[y-1];
            r-=tie*junction.even[m+f-4]/junction.even[m-4];
        }
        check(r>=0,"negative pivot mass");
        return r;
    }
    void compile(int i) {
        auto &v=bags[i];
        for (int child:v.child) if (bags[child].copies==1) v.weakSize+=bags[child].weakSize;
        largest=std::max(largest,v.weakSize);
        for (int s=0;s<STATES;++s) {
            if (!i && s!=O0 && s!=BOTH) continue;
            if (i && (s<=BOTH ? !v.gate.show : !v.gate.hide)) continue;
            for (auto k:kinds(s)) {
                int d=color(s);
                auto [it,inserted]=v.models.try_emplace({k,d});
                auto &poly=it->second;
                if (inserted) {
                    for (int id:v.child) {
                        auto const &c=bags[id];
                        Weights w{};
                        for (int j=0;j<4;++j) w[j]=option(k,d,j,c.gate).weight(c.inside);
                        poly.w.push_back(w);
                    }
                    poly.init(k,d,budget);
                }
                poly.each(budget,[&](Key const &key,Z const &coefficient) {
                    Z w=coefficient*local(v,s,k,key);
                    if (w) {
                        v.inside[s]+=w;
                        v.ranges[s].push_back({k,key,v.inside[s]});
                        check(++budget.terms<=budget.cap,"range limit");
                    }
                });
            }
        }
    }
    void support(Bag &v) {
        Z all=0;
        for (int s=0;s<STATES;++s) {
            all+=v.outside[s]*v.inside[s];
            if (s==BOTH) v.shown=all;
        }
        check(all==total,"incomplete state cover");
        if (v.child.empty()) return;
        for (auto const &[spec,poly]:v.models) {
            auto [k,d]=spec;
            std::map<Key,Z> adj;
            for (int s=0;s<STATES;++s) if (color(s)==d && v.outside[s]) {
                for (auto const &r:v.ranges[s]) if (r.kind==k)
                    adj[r.key]+=v.outside[s]*local(v,s,k,r.key);
            }
            poly.reverse(std::move(adj),[&](int i,int j,Z const &x) {
                auto &c=bags[v.child[i]];
                option(k,d,j,c.gate).distribute(c.outside,x);
            });
        }
    }
    static int gateID(Kind k,int d,Bag const &child,int state,int side) {
        for (int j=0;j<4;++j) {
            auto [a,b]=option(k,d,j,child.gate);
            if (state!=a && state!=b) continue;
            if (j==0 || j==2) return j;
            if (side==(j==3 ? 1-d : d)) return j;
        }
        throw std::runtime_error("impossible child assignment");
    }
    // Local terminal mass is one or two positive rectangles. In the latter
    // case a direct parent branch on side d requires a nondirect one opposite.
    struct Rectangle { int a,b; Z x,y; };
    std::vector<Rectangle> rectangles(UnitLists const &lists,int s,Kind k) {
        int d=color(s),x=int(lists.x[d].size()),y=int(lists.x[1-d].size()),f=int(lists.flexible.size());
        auto rect=[&](int a,int b) {
            return Rectangle{a,b,junction.ways(x,f,a),junction.ways(y,0,b)};
        };
        if (k==PIVOT && down(s)) return {rect(-1,0),rect(1,-1)};
        return {rect(0,0)};
    }

    // Split the unrestricted ports only on the requested derivation.
    // The full index stores one interval for all their placements.
    struct Allocation { Z offset=0, digit=0, ways=1; };
    Allocation allocate(UnitLists &lists,int s,Kind k,Z &part,Pair const *fixed) {
        int f=int(lists.both.size()), d=color(s);
        if (!f) { lists.finish(d); return {}; }
        int x=int(lists.x[d].size()+lists.flexible.size()), y=int(lists.x[1-d].size());
        int fa=0,fb=0;
        if (fixed) for (auto const &z:lists.both) {
            fa+=covers((*fixed)[d],z);
            fb+=covers((*fixed)[1-d],z);
        }
        Z offset=0;
        for (int a=0;a<=f;++a) {
            if (k==MOVE) {
                // Sum over the split of the remaining ports between
                // the other side and the incoming transfer group.
                Z block=junction.choose(f,a)*junction.D[x+a]*junction.D[y]
                        *junction.even[y+f-a-1]/junction.even[y-1];
                if (fixed ? a!=fa : part>=block) {
                    if (fixed) offset+=block;
                    else part-=block;
                    continue;
                }
            }
            for (int b=k==MOVE?0:f-a;b<=f-a;++b) {
                Z w=junction.ways(x+a,k==PIVOT?a+int(lists.flexible.size()):0)*junction.D[y+b];
                if (down(s)) w-=junction.D[x+a-1]*junction.D[y+b-1];
                w*=junction.D[1+f-a-b];
                Z choices=junction.choose(f,a)*junction.choose(f-a,b);
                if (!w || (fixed ? (a!=fa || b!=fb) : part>=choices*w)) {
                    if (fixed) offset+=choices*w;
                    else part-=choices*w;
                    continue;
                }
                V A,B,rest,transfer;
                Z i,j,digit;
                if (fixed) i=junction.subset(lists.both,0,f,a,(*fixed)[d]);
                else {
                    digit=part/w;
                    part%=w;
                    j=pop(digit,junction.choose(f-a,b));
                    i=digit;
                }
                junction.take(lists.both,0,f,a,i,A,rest);
                if (fixed) j=junction.subset(rest,0,f-a,b,(*fixed)[1-d]);
                junction.take(rest,0,f-a,b,j,B,transfer);
                V &to=k==PIVOT ? lists.flexible : lists.x[d];
                to.insert(to.end(),A.begin(),A.end());
                auto &other=lists.x[1-d];
                other.insert(other.end(),B.begin(),B.end());
                lists.group.insert(lists.group.end(),transfer.begin(),transfer.end());
                lists.finish(d);
                return {offset,combine(i,junction.choose(f-a,b),j),w};
            }
        }
        throw std::runtime_error("impossible free-port allocation");
    }

    Pair expand(int id,int s,Z r,Pair const &above,Name &tree) {
        Bag const &v=bags[id];
        int d=color(s);
        check(r>=0 && r<v.inside[s],"rank out of range");
        auto const &ranges=v.ranges[s];
        auto loc=std::upper_bound(ranges.begin(),ranges.end(),r,[](Z const &a,Range const &b){return a<b.end;});
        if (loc!=ranges.begin()) r-=std::prev(loc)->end;
        auto [k,key,end]=*loc;
        auto const &poly=v.models.at({k,d});
        Z part=pop(r,local(v,s,k,key));
        if (s<=BOTH) junction.emit(tree,v.mask);
        UnitLists lists(v,s,k,junction.U^v.mask,above);
        Z jumpIndex=0;
        for (int i=int(v.child.size())-1;i>=0;--i) {
            int child=v.child[i];
            Bag const &c=bags[child];
            int j=0;
            for (;j<4;++j) if (key[j] && poly.w[i][j]) {
                auto p=key;
                --p[j];
                Z w=poly.coefficient(i,p)*poly.w[i][j];
                if (r<w) { key=p; break; }
                r-=w;
            }
            check(j!=4,"missing polynomial factor");
            Z digit=pop(r,poly.w[i][j]);
            auto [a,b]=option(k,d,j,c.gate);
            if (digit>=c.inside[a]) { digit-=c.inside[a]; a=b; }
            check(a>=0 && digit<c.inside[a],"option overflow");
            Pair son{};
            if (down(a)) jumpIndex=digit;
            else son=expand(child,a,digit,{},tree);
            lists.add(k,d,j,child,c.mask,son);
        }
        check(!r,"coefficient remainder");
        allocate(lists,s,k,part,nullptr);
        if (k==MOVE) junction.build(tree,lists.group,pop(part,junction.D[lists.group.size()]));
        Pair result;
        for (auto const &[a,b,x,y]:rectangles(lists,s,k)) {
            if (part>=x*y) { part-=x*y; continue; }
            Z rankY=pop(part,y);
            result[d]=junction.build(tree,lists.x[d],part,int(lists.flexible.size()),a);
            result[1-d]=junction.build(tree,lists.x[1-d],rankY,0,b);
            if (k==JUMP) return expand(lists.jump,Q0+d,jumpIndex,result,tree);
            return result;
        }
        throw std::runtime_error("no positive resolution");
    }
    Name unrank(Z r) {
        check(r>=0 && r<total,"index out of range");
        Name tree;
        int s=O0;
        if (r>=bags.front().inside[O0]) { r-=bags.front().inside[O0]; s=BOTH; }
        expand(0,s,r,{},tree);
        check(int(tree.size())==n-1,"tree size mismatch");
        return tree;
    }

    struct Component {
        int top,pivot;
        std::vector<int> members;
        std::map<int,Selection> ports;
        Pair tips{},side{};
    };
    void collect(Component &c,int i,Physical const &p) {
        c.members.push_back(i);
        for (int d:{0,1}) for (auto const &x:bags[i].tips[d]) c.tips[d]|=x;
        for (int j:bags[i].child) {
            if (p.edge(bags[j].mask)) c.ports.emplace(j,read(j,p));
            else {
                check(bags[j].gate.hide,"missing mandatory marker");
                collect(c,j,p);
            }
        }
    }
    Selection read(int top,Physical const &p) {
        Component c{};
        c.top=c.pivot=top;
        collect(c,top,p);
        Z entry=junction.U^bags[top].mask;
        Pair lo{},hi{};
        auto inspect=[&](Z const &a) {
            if (!covers(a,c.tips[0]) || (a&c.tips[1])!=0) return;
            for (auto const &[id,child]:c.ports) if (child.first!=BOTH) {
                if (covers(a,bags[id].mask)!=(child.first==O0)) return;
            }
            int j=covers(a,entry)?0:1;
            if (!lo[j] || a<lo[j]) lo[j]=a;
            if (!hi[j] || a>hi[j]) hi[j]=a;
        };
        if (size(c.tips[0])==1) inspect(c.tips[0]);
        for (auto const &[mask,x]:p.branch) inspect(mask);
        check(lo[0] || lo[1],"no legal signal change");
        int s=lo[0] ? (lo[1]?BOTH:O0) : O1;
        if (s==BOTH) {
            c.side={hi[1],junction.U^lo[0]};
            check(p.edge(lo[0]^hi[1]),"no transfer unit");
        } else {
            c.side[0]=s==O0?lo[0]:hi[1];
            c.side[1]=junction.U^c.side[0];
            // If either outward child half is not an edge, every pivot is
            // inside that child. Taking the deepest forced turn prefers
            // the pivot nearest the entry when two adjacent pivots tie.
            for (int i:c.members) if (i!=top) {
                Z m=bags[i].mask;
                if (!p.edge(c.side[0]&m) || !p.edge(c.side[1]&m)) {
                    check(covers(bags[c.pivot].mask,m),"inconsistent pivots");
                    c.pivot=i;
                }
            }
        }
        return {s,readPart(c,top,s,p)};
    }
    Z readPart(Component const &c,int id,int s,Physical const &p) {
        auto const &v=bags[id];
        int d=color(s);
        Kind k=s==HIDDEN?OFF:s==BOTH?MOVE:id==c.pivot?PIVOT:JUMP;
        auto it=v.models.find({k,d});
        check(it!=v.models.end(),"state prohibited");
        auto const &poly=it->second;
        Z ext=junction.U^v.mask;
        UnitLists lists(v,s,k,ext,{c.side[0]&ext,c.side[1]&ext});
        Key key{};
        struct Step { int j; Z digit; };
        std::vector<Step> path(v.child.size());
        for (int i=int(v.child.size())-1;i>=0;--i) {
            int child=v.child[i];
            auto const &son=bags[child];
            int side=-1;
            Selection result;
            if (c.ports.contains(child)) {
                result=c.ports.at(child);
                side=covers(c.side[0],son.mask)?0:covers(c.side[1],son.mask)?1:2;
            } else {
                int mode=covers(son.mask,bags[c.pivot].mask)?Q0+d:HIDDEN;
                result={mode,readPart(c,child,mode,p)};
            }
            int j=gateID(k,d,son,result.first,side);
            ++key[j];
            auto op=option(k,d,j,son.gate);
            Z digit=result.second;
            if (result.first==op.b) digit+=son.inside[op.a];
            path[i]={j,digit};
            lists.add(k,d,j,child,son.mask,{c.side[0]&son.mask,c.side[1]&son.mask});
        }
        Z unused=0;
        auto allocation=allocate(lists,s,k,unused,&c.side);
        Key accum{};
        Z r=0;
        for (int i=0;i<int(v.child.size());++i) {
            auto const &[j,digit]=path[i];
            ++accum[j];
            r=combine(r,poly.w[i][j],digit);
            for (int a=0;a<j;++a) if (accum[a] && poly.w[i][a]) {
                auto prev=accum;
                --prev[a];
                r+=poly.coefficient(i,prev)*poly.w[i][a];
            }
        }
        bool parentDirect=false;
        if (k==PIVOT && down(s)) {
            auto a=p.split(c.side[d]);
            parentDirect=a[0]==lists.x[d][0] || a[1]==lists.x[d][0];
        }
        Z part=0;
        for (auto const &[a,b,x,y]:rectangles(lists,s,k)) {
            if (parentDirect && a<0) { part+=x*y; continue; }
            Z ra=junction.rank(p,lists.x[d],int(lists.flexible.size()),a);
            Z rb=junction.rank(p,lists.x[1-d],0,b);
            part+=combine(ra,y,rb);
            break;
        }
        if (k==MOVE) part=combine(part,junction.D[lists.group.size()],junction.rank(p,lists.group));
        if (!lists.both.empty())
            part=allocation.offset+combine(allocation.digit,allocation.ways,part);
        Z digit=combine(r,local(v,s,k,key),part);
        auto const &rows=v.ranges[s];
        auto cmp=[](Range const &a,Range const &b) { return std::tie(a.kind,a.key)<std::tie(b.kind,b.key); };
        auto loc=std::lower_bound(rows.begin(),rows.end(),Range{k,key,0},cmp);
        check(loc!=rows.end() && loc->kind==k && loc->key==key,"outside positive ranges");
        if (loc!=rows.begin()) digit+=std::prev(loc)->end;
        check(digit<loc->end,"rank exceeds range");
        return digit;
    }
    Z rank(Name const &tree) {
        Physical p(n,tree);
        auto [s,r]=read(0,p);
        check(s==O0 || s==BOTH,"UA color prohibited");
        if (s==BOTH) r+=bags.front().inside[O0];
        check(unrank(r)==tree,"rank is not a family member");
        return r;
    }
};

#include "s33_separator_clades.hpp"

static void print(Name const &tree) {
    bool first=true;
    for (auto const &x:tree) {
        if (!first) std::cout<<',';
        std::cout<<x.get_str(16);
        first=false;
    }
}
static Z mask(std::string const &text) {
    check(!text.empty() && text.size()<=512 &&
          text.find_first_not_of("0123456789abcdef")==std::string::npos,"bad hexadecimal mask");
    return Z(text,16);
}
static Name parseName(std::string const &text) {
    check(!text.empty() && text.back()!=',',"bad tree");
    Name tree;
    std::istringstream input(text);
    std::string part;
    while (std::getline(input,part,',')) check(tree.insert(mask(part)).second,"duplicate clade");
    return tree;
}
static Instance readRows(std::string const &path) {
    Instance in;
    std::ifstream input(path);
    check(bool(input>>in.signal),"bad input");
    std::string s;
    while (input>>s) in.rows.push_back(s);
    check(in.rows.size()>=3 && in.rows.size()<=2049,"tip limit");
    return in;
}
int main(int argc,char **argv) {
    try {
        check(argc>=2,"need alignment file");
        auto in=readRows(argv[1]);
        Lock lock;
        L cap=1500000;
        int all=0;
        V queries;
        std::vector<Name> inspect;
        std::vector<Pair> supports;
        for (int i=2;i<argc;++i) {
            std::string op=argv[i];
            if (op=="--separated" || op=="--hidden") {
                check(!lock.all,"duplicate setting");
                lock.all=op=="--separated"?1:-1;
                continue;
            }
            check(++i<argc,"missing option value");
            std::string arg=argv[i];
            if (op=="--tree" || op=="--all" || op=="--cap")
                check(!arg.empty() && arg.find_first_not_of("0123456789")==std::string::npos,"bad integer");
            if (op=="--present" || op=="--absent") {
                check(lock.marker.emplace(mask(arg),op=="--present"?1:-1).second,"duplicate marker");
            } else if (op=="--clade") {
                supports.push_back({mask(arg),0});
            } else if (op=="--rule") {
                auto k=arg.find(',');
                check(k!=std::string::npos,"expected two masks");
                Z b=mask(arg.substr(k+1));
                check(b>0,"empty daughter");
                supports.push_back({mask(arg.substr(0,k)),b});
            } else if (op=="--cap") {
                cap=std::stoull(arg);
                check(cap>=1 && cap<=1500000,"invalid cell limit");
            } else if (op=="--tree") queries.emplace_back(arg,10);
            else if (op=="--rank") inspect.push_back(parseName(arg));
            else if (op=="--all") {
                all=std::stoi(arg);
                check(all>0,"invalid enumeration cap");
            }
            else throw std::runtime_error("unknown option");
        }
        Index index(in,lock,cap);
        auto const &b=index.budget;
        check(!all || index.total<=all,"enumeration limit");
        std::vector<std::pair<Z,Name>> answers;
        for (auto const &tree:inspect) answers.emplace_back(index.rank(tree),tree);
        for (auto const &r:queries) {
            auto tree=index.unrank(r);
            check(index.rank(tree)==r,"rank round trip");
            answers.emplace_back(r,std::move(tree));
        }
        check(supports.empty() || (!lock.all && lock.marker.empty()),"cannot combine star queries and conditions");
        V hits;
        for (auto const &[a,b]:supports) hits.push_back(starSupport(index,a,b));
        Z pivot=0;
        auto const &root=index.bags.front();
        for (auto const &r:root.ranges[O0]) if (r.kind==PIVOT) pivot=r.end;
        std::cout<<"summary\t"<<index.score<<'\t'<<index.total<<'\t'<<index.bags.size()
                 <<'\t'<<index.degree<<'\t'<<index.largest<<'\t'<<b.cells<<'\t'<<b.terms<<'\t'<<b.tries
                 <<'\t'<<pivot<<'\t'<<root.inside[O0]-pivot<<'\t'<<root.inside[BOTH]<<'\n';
        for (auto const &v:index.bags) if (v.parent>=0)
            std::cout<<"support\t"<<v.mask.get_str(16)<<'\t'<<v.copies<<'\t'<<v.shown<<'\t'<<index.total-v.shown<<'\n';
        auto output=[&](Z const &r,Name const &tree) {
            std::cout<<"tree\t"<<r<<'\t';
            print(tree);
            std::cout<<'\n';
        };
        for (auto const &[r,tree]:answers) output(r,tree);
        for (std::size_t i=0;i<supports.size();++i) {
            auto const &[a,b]=supports[i];
            if (b) std::cout<<"rule\t"<<a.get_str(16)<<','<<b.get_str(16);
            else std::cout<<"clade\t"<<a.get_str(16);
            std::cout<<'\t'<<hits[i]<<'\n';
        }
        if (all) {
            for (int i=0;i<index.total;++i) output(i,index.unrank(i));
        }
    } catch (std::exception const &e) {
        std::cerr<<"rejected: "<<e.what()<<'\n';
        return 2;
    }
}
