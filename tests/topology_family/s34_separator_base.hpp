// Fixed branch and physical-tree primitives inherited from S33.
// Numerical orientation and local rank order are unchanged.
#pragma once
#include <gmpxx.h>
#include <algorithm>
#include <array>
#include <compare>
#include <cstdint>
#include <functional>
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
struct Gate { bool show=true, hide=true; };
struct Lock {
    int all=0; // 0 free, 1 shown, -1 hide all unit markers
    std::map<Z,int> marker;
};
struct Instance {
    std::vector<std::string> rows;
    int signal=0;
};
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
