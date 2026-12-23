// Single-site reachability from the B23 domain audit.
#pragma once
#include "b23_enrich_probe.hpp"
namespace {
using Cell=uint16_t;
using Row=std::array<Cell,312>;
U fitch(U x,U y) {return (x&y)?x&y:x|y;}
Cell merge(Cell x,Cell y) {
    if(std::has_single_bit(x)&&std::has_single_bit(y))
        return 1u<<fitch(std::countr_zero(x),std::countr_zero(y));
    U answer=0;
    for(U i=x;i;i&=i-1)for(U j=y;j;j&=j-1)
        answer|=1u<<fitch(std::countr_zero(i),std::countr_zero(j));
    return answer;
}
void add(Row& dst,const Row& a,const Row& b) {
    for(U k=0;k<dst.size();++k)dst[k]|=merge(a[k],b[k]);
}
Row literal(const Response& response) {
    Row r;
    for(U k=0;k<r.size();++k)r[k]=1u<<((response.sets[k/16]>>(4*(k%16)))&15);
    return r;
}
bool mixed(U xs,U ys) {
    if(std::has_single_bit(xs)||std::has_single_bit(ys))return false;
    auto d=[](U x,U y){return !(x&y);};
    U a=std::countr_zero(xs),b=std::countr_zero(ys);
    for(U i=xs;i;i&=i-1)for(U j=ys;j;j&=j-1) {
        U x=std::countr_zero(i),y=std::countr_zero(j);
        if(d(x,y)+d(a,b)!=d(x,b)+d(a,y))return true;
    }
    return false;
}
struct Domains {
    History& planner;
    const string root;
    const Graph& g;
    vector<Row> inside,outside;
    void propagate(const Observations& obs) {
        const auto& nodes=g.nodes;
        check(obs.width==Row{}.size(),"d10 observations");
        inside.resize(nodes.size());outside.resize(nodes.size());
        for(U i=0;i<nodes.size();++i) {
            auto& n=nodes[i];
            if(n.start==n.stop)inside[i]=literal(obs.tips[singleton(g.spans[n.span].m)+1]);
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                add(inside[i],inside[a],inside[b]);
            }
        }
        Wide many[2]{},rows[2]{},active[2]{};
        U peak[2]{};
        for(U i=id(nodes.size());i--;) {
            auto& n=nodes[i];
            if(n.span==g.root())outside[i]=literal(obs.tips[0]);
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                add(outside[a],outside[i],inside[b]);
                add(outside[b],outside[i],inside[a]);
            }
            auto check_domain=[&](U arm,const Row& domain,const Row& fixed) {
                bool any=false;
                for(U k=0;k<domain.size();++k) {
                    check((domain[k]&fixed[k])!=0,"unreachable representative response");
                    U count=std::popcount(domain[k]);
                    any|=count>1;many[arm]+=count>1;peak[arm]=std::max(peak[arm],count);
                    active[arm]+=count;
                }
                rows[arm]+=any;
            };
            check_domain(0,inside[i],literal(planner.s.in[i]));
            check_domain(1,outside[i],literal(planner.s.out[i]));
        }
        std::ofstream out(root+"domains.tsv");
        out<<"axis\tstates\tvariable_states\tcells\tvariable_cells\tmasks\tmaximum\n";
        for(U i=0;i<2;++i)out<<(i?"exterior":"interior")<<'\t'<<nodes.size()<<'\t'<<rows[i]<<'\t'
            <<nodes.size()*obs.width<<'\t'<<many[i]<<'\t'<<active[i]<<'\t'<<peak[i]<<'\n';
        check(bool(out.flush()),"domain output");
    }
    void widen() {
        for(auto& sp:g.spans)if(sp.first+1<sp.end)for(auto* d:{&inside,&outside}) {
            Row sum{};
            for(U i=sp.first;i<sp.end;++i)for(U k=0;k<sum.size();++k)sum[k]|=(*d)[i][k];
            for(U i=sp.first;i<sp.end;++i)(*d)[i]=sum;
        }
    }
};
}
