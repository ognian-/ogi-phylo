// Treat the charged reference as a leaf. Reroot at a compulsory state,
// without interchanging distinct states on the same named span.
#pragma once
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
// GCC 16 misses the throw on a failed from_chars in the A17 reader.
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#define main b23_distance_main
#include "b23_distance_rf.cpp"
#undef main
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
namespace {
bool subset_of(const Mask& m,const Mask& target) {
    for(U k=0;k<5;++k)if(m[k]&~target[k])return false;
    return true;
}
bool disjoint(const Mask& m,const Mask& target) {
    for(U k=0;k<5;++k)if(m[k]&target[k])return false;
    return true;
}
U compulsory(const Graph& g,const Mask& target) {
    U found=none;
    for(U i=0;i<g.nodes.size();++i)if(g.spans[g.nodes[i].span].m==target) {
        check(found==none,"multiple cut states");
        found=i;
    }
    check(found!=none && g.nodes[found].inside*g.nodes[found].outside==g.total,"optional cut");
    return found;
}
// splice preserves the order of every non-interior state and product.
// Check the complete exterior grammar with the cut replaced by one atom.
// Equal exterior volumes alone would be insufficient for price transfer.
void same_exterior(const Graph& a,const Graph& b,const Mask& m,U x,U y) {
    vector<U> image(a.nodes.size(),none);
    auto strict=[&](const Graph& g,U i) {
        const auto& span=g.spans[g.nodes[i].span].m;
        return span!=m && subset_of(span,m);
    };
    U j=0;
    for(U i=0;i<a.nodes.size();++i) {
        if(strict(a,i))continue;
        while(j<b.nodes.size()&&strict(b,j))++j;
        check(j<b.nodes.size(),"missing exterior state");
        const auto &p=a.nodes[i],&q=b.nodes[j];
        check(a.spans[p.span].m==b.spans[q.span].m,"changed exterior span");
        image[i]=j++;
        if(i==x){
            check(image[i]==y,"wrong cut image");
            continue;
        }
        check(p.stop-p.start==q.stop-q.start,"changed exterior degree");
        for(U k=p.start;k<p.stop;++k) {
            auto [l,r]=a.arcs[k];
            check(Arc{image[l],image[r]}==b.arcs[q.start+(k-p.start)],"changed exterior product");
        }
    }
    check(j==b.nodes.size(),"extra exterior state");
}
struct Shell {
    Graph g;
    Search s;
    vector<U> tips;
    std::array<Frontier,3> terminal;
    Shell(const Graph& original,const Observations& obs,U offset,U cut,bool outside)
     :s(g,obs,0,629,offset) {
        const auto& m=original.spans[original.nodes[cut].span].m;
        vector<U> ordinary(original.nodes.size(),none);
        vector<vector<Arc>> incoming(original.nodes.size());
        auto append=[&](U tip,const vector<Arc>& products){
            U i=id(g.nodes.size()),start=id(g.arcs.size());
            N count=products.empty()?1:0;
            check((tip!=none)==products.empty(),"missing shell tip or product");
            for(auto [a,b]:products){
                check(a<i&&b<i,"unordered shell");
                addmul(count,g.nodes[a].inside,g.nodes[b].inside);
                g.arcs.push_back({a,b});
            }
            tips.push_back(tip);
            g.nodes.push_back({none,start,id(g.arcs.size()),std::move(count)});
            return i;
        };
        vector<Arc> products;
        for(U i=0;i<original.nodes.size();++i) {
            const auto& r=original.nodes[i];
            const auto& span=original.spans[r.span].m;
            if(outside?!disjoint(span,m):!subset_of(span,m))continue;
            products.clear();
            for(U j=r.start;j<r.stop;++j) {
                auto [x,y]=original.arcs[j];
                products.push_back({ordinary[x],ordinary[y]});
            }
            ordinary[i]=append(products.empty()?singleton(span)+1:none,products);
        }
        // The complement of the old root is the charged reference.
        // Each earlier context consists of a sibling and the context
        // above their common parent.
        if(outside)for(U p=id(original.nodes.size());p-->cut;) {
            const auto& r=original.nodes[p];
            if(!subset_of(m,original.spans[r.span].m))continue;
            U up=append(r.span==original.root()?0:none,incoming[p]);
            if(p==cut)continue;
            for(U j=r.start;j<r.stop;++j) {
                auto [a,b]=original.arcs[j];
                if(ordinary[a]!=none)std::swap(a,b);
                check(ordinary[a]==none&&ordinary[b]!=none,"product bypasses cut");
                incoming[a].push_back({ordinary[b],up});
            }
        }
        g.total=g.nodes.back().inside;
        const auto& n=original.nodes[cut];
        check(g.total==(outside?n.outside:n.inside),"wrong shell count");
        s.cells.resize(g.nodes.size());
    }
    // Compute the old mask records and the transparent frontier at
    // budgets 0..2. The independent ends of the stem are still open.
    void compute(U depth) {
        check(depth<=2,"shell radius");
        for(U i=0;i<g.nodes.size();++i) {
            auto& cell=s.cells[i];
            const auto& r=g.nodes[i];
            cell.stop=r.stop;
            auto& bank=s.bank;
            auto& row=cell.open[0];
            CostMap original;
            if(tips[i]!=none)original[bank.intern(s.obs.tips[tips[i]])]=0;
            for(U j=r.start;j<r.stop;++j) {
                auto [x,y]=g.arcs[j];
                for(auto& a:s.cells[x].open[0])for(auto& b:s.cells[y].open[0]){
                    auto v=bank.combine(a.key[0],b.key[0]);
                    U cost=a.cost+b.cost+v.cost;
                    auto [it,ok]=original.try_emplace(v.label,cost);
                    check(ok||it->second==cost,"mixed shell price");
                }
            }
            for(auto [label,cost]:original)row.push_back({single(label),cost});
            if(i+1==g.nodes.size()){
                for(U j=r.start;j<r.stop;++j) {
                    auto [x,y]=g.arcs[j];
                    for(U d=0;d<=depth;++d)for(U h=0;h<=d;++h)
                        for(auto& a:s.cells[x].open[h])for(auto& b:s.cells[y].open[d-h]){
                            ++s.products;
                            minimize(terminal[d],bank.absorb(meld(a.key,b.key)),a.cost+b.cost);
                        }
                }
            } else if(tips[i]==none&&depth) {
                for(U d=0;d<=depth;++d)s.changed(i,d);
            }
            bank.trim();
        }
    }
};
U digit(const Response& p,U k){return U(p.sets[k/16]>>(4*(k%16)))&15;}
struct Floor {
    U width{};
    std::array<U,320> forced{};
    vector<Arc> pairs;
    vector<U> tips;
    U sites{};
    Floor(const Mask& m,const Observations& obs):width(obs.width){
        for(U j=0;j<297;++j)if(m[4-j/64]&(Wide(1)<<(j%64)))tips.push_back(j+1);
        for(U t=0;t<width;++t){
            for(U i:tips){
                U x=digit(obs.tips[i],t);
                if(std::has_single_bit(x))forced[t]|=x;
            }
            if(forced[t])sites+=std::popcount(forced[t])-1;
        }
        // Disjoint two-state four-gamete witnesses give one extra
        // change per pair when no additional base is needed there.
        vector<bool> used(width);
        for(U t=0;t<width;++t)if(!used[t]&&std::popcount(forced[t])==2)
            for(U k=t+1;k<width;++k)if(!used[k]&&std::popcount(forced[k])==2){
                U seen=0;
                for(U j:tips){
                    U a=digit(obs.tips[j],t),b=digit(obs.tips[j],k);
                    if(std::has_single_bit(a)&&std::has_single_bit(b))
                        seen|=1u<<(4*std::countr_zero(a)+std::countr_zero(b));
                }
                if(std::popcount(seen)==4){
                    pairs.push_back({t,k});used[t]=used[k]=true;break;
                }
            }
    }
    U lower(const Bank& bank,const Key& key,U price)const{
        U result=price+sites;
        std::array<bool,320> added{};
        for(U t=0;t<width;++t){
            U mask=forced[t],common=15;
            for(auto k:key){
                if(k==none)break;
                U v=digit(bank.profiles[k],t);
                common&=v;
                if(mask&&!(v&mask)){added[t]=true;break;}
            }
            if(!mask&&!common)added[t]=true;
            result+=added[t];
        }
        for(auto [x,y]:pairs)result+=!added[x]&&!added[y];
        return result;
    }
};
}
