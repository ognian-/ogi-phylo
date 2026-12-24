// Conditioning on one physical edge (two regions) or vertex (three regions).
// The labels indicate query regions. They do not encode Fitch states.
#pragma once
#include "s34_separator_base.hpp"

static bool pure(int x) { return x && !(x&(x-1)); }
struct Query {
    V region;
    int full;
    Query(int n,Z const &a,Z const &b) {
        check(a>=0 && b>=0 && (a || !b) && (a&b)==0 && (a|b)<bit(n),"bad query partition");
        if (a) region.push_back(a);
        if (b) region.push_back(b);
        region.push_back((bit(n+1)-1)^(a|b));
        full=(1<<region.size())-1;
    }
    int labels(Z const &s) const {
        int result=0;
        for (int j=0;j<int(region.size());++j) if ((s&region[j])!=0) result|=1<<j;
        return result;
    }
    bool fits(Name const &tree) const {
        for (auto const &r:region) {
            Z oriented=r;
            if (r==region.back()) {
                oriented=0;
                for (auto const &m:region) if (m!=r) oriented|=m;
            }
            if (size(oriented)>1 && !tree.contains(oriented)) return false;
        }
        return true;
    }
};

// Query-color sets take values 1..7. The subset of transferable port units
// is needed only for a distinguished signal-side root at its pivot.
struct Counts {
    int labels=0,n=0,f=0,parent=0;
    std::array<int,8> by{},flex{};
    void add(int x,bool free=false,bool above=false,int w=1) {
        if (!w) return;
        labels|=x;
        n+=w;
        by[x]+=w;
        if (free) { f+=w; flex[x]+=w; }
        if (above) parent=x;
    }
};
struct Unit {
    Z mask;
    int label;
    bool free=false,above=false;
};
using Units=std::vector<Unit>;

// Replace non-anchor groups by one branch. If no unit matches the exterior
// and there are two other groups, the split at this root is forced.
struct Layout {
    int outer=0,a=0,b=0;
    int root=0,flex=0,sign=0;
    bool parentInside=false;
    Z mass=0;
    Layout(Junction &j,Counts const &c,int exterior,int constraint) {
        if (!c.n || !exterior || (!pure(exterior) && !pure(c.labels))) return;
        auto plain=[&]() {
            root=c.n;
            flex=c.f;
            sign=constraint;
            mass=j.ways(root,flex,sign);
        };
        // Any mixed unit must see a pure complement. All local refinements
        // then work. This includes a mixed exterior with one pure region here.
        if (pure(c.labels)) { plain(); return; }
        for (int x:{3,5,6,7}) if (c.by[x]) {
            if (c.by[x]==1 && c.by[exterior]+1==c.n) plain();
            return;
        }
        for (int x:{1,2,4}) if (x!=exterior && c.by[x]) {
            if (!a) a=x;
            else b=x;
        }
        int same=c.by[exterior];
        if (!a || (!same && !b)) { a=b=0; plain(); return; }
        outer=exterior;
        if (!same) {
            if (c.by[a]==c.flex[a] || c.by[b]==c.flex[b]) return;
            if (constraint && (c.by[c.parent]==1)!=(constraint>0)) return;
            mass=j.D[c.by[a]]*j.D[c.by[b]];
            return;
        }
        int merged=c.n-same;
        root=same+1;
        flex=c.flex[outer]+(merged==c.f-c.flex[outer]);
        if (constraint) {
            parentInside=c.parent!=outer;
            if (parentInside && merged>1) {
                if (constraint>0) return;
            } else sign=constraint;
        }
        mass=j.ways(root,flex,sign)*j.D[c.by[a]];
        if (b) mass*=j.D[c.by[b]];
    }
    // Return a named unit after decoding, or invert the construction against
    // a directed physical tree when p is non-null.
    Z resolve(Junction &j,Units const &list,Name *tree,Physical const *p,Z &index) const {
        check(mass>0,"empty junction cell");
        auto combineUnits=[](V const &xs) {
            Z u=0;
            for (auto const &x:xs) u|=x;
            return u;
        };
        V left,right,ordinary,loose;
        bool looseGroup=true;
        for (auto const &u:list) {
            if (a && u.label==a) { left.push_back(u.mask); looseGroup&=u.free; }
            else if (b && u.label==b) { right.push_back(u.mask); looseGroup&=u.free; }
            else if (u.free) loose.push_back(u.mask);
            else ordinary.push_back(u.mask);
        }
        Z code=0;
        auto sub=[&](V const &members) -> Z {
            auto const &width=j.D[members.size()];
            if (p) {
                Z digit=j.rank(*p,members);
                code=combine(code,width,digit);
                return combineUnits(members);
            }
            return j.build(*tree,members,pop(index,width));
        };
        Z digit;
        if (!p && root) digit=pop(index,j.ways(root,flex,sign));
        Z group=0;
        if (a) {
            // For a two-branch superunit the first branch is the high digit.
            if (b && !p) {
                Z y=sub(right);
                group=sub(left)|y;
            } else {
                group=sub(left);
                if (b) group|=sub(right);
            }
            if (b) {
                if (p) check(p->edge(group),"missing grouped cut");
                else j.emit(*tree,group);
            }
            if (root) {
                if (parentInside && sign) ordinary.insert(ordinary.begin(),group);
                else (looseGroup?loose:ordinary).push_back(group);
            }
        }
        Z result=group;
        if (root) {
            check(int(ordinary.size()+loose.size())==root && int(loose.size())==flex,
                  "bad anchor transformation");
            ordinary.insert(ordinary.end(),loose.begin(),loose.end());
            if (p) {
                code=combine(code,j.ways(root,flex,sign),j.rank(*p,ordinary,flex,sign));
                result=combineUnits(ordinary);
            } else result=j.build(*tree,ordinary,digit,flex,sign);
        }
        if (p) { index=code; check(code<mass,"junction overflow"); }
        else check(index==0,"nonempty junction remainder");
        return result;
    }
};
