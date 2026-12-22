// Challenge the representative-price simplification with EVERY reachable
// physical Fitch mask at one site, holding a B22 accepting state fixed.
// The product over sites is never asserted to come from one derivation.
#include "b23_enrich_probe.hpp"
#define main b23_prospective_driver
#include "b23_enrich_cross.cpp"
#undef main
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
    Planner& planner;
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
        std::ofstream out(planner.root+"domains.tsv");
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
    void audit(const string& mode,std::ofstream& output,std::ofstream& sample) {
        auto& v=planner.v;
        std::map<U,std::array<Wide,5>> histogram;
        U logged=0;
        for(U i=0;i<v.size();) {
            U begin=i++;
            while(i<v.size()&&v[begin].middle==v[i].middle)++i;
            if(begin+1==i)continue;
            std::map<Wide,U> l,r;
            std::set<Wide> seen;
            for(U j=begin;j<i;++j) {
                auto t=v[j].c.t;
                l.emplace(Paid::edge(t.x,t.z),j);r.emplace(Planner::edge(t.p,t.y),j);
                seen.insert(Planner::edge(v[j].lo,v[j].hi));
            }
            if(l.size()<2||r.size()<2)continue;
            U unseen=0;
            Row left{},right{};
            for(auto [_,a]:l) {
                auto t=v[a].c.t;
                add(left,inside[t.x],inside[t.z]);
                for(auto [id,b]:r)unseen+=!seen.count(Planner::edge(v[a].lo,v[b].hi));
            }
            for(auto [_,b]:r) {
                auto u=v[b].c.t;
                add(right,outside[u.p],inside[u.y]);
            }
            U both=0,interacting=0;
            for(U k=0;k<left.size();++k) {
                both+=!std::has_single_bit(left[k])&&!std::has_single_bit(right[k]);
                if(!mixed(left[k],right[k]))continue;
                ++interacting;
                if(logged<12) {
                    sample<<mode<<'\t'<<name(v[begin].middle)<<'\t'<<unseen<<'\t'<<k<<'\t'<<left[k]<<'\t'<<right[k]<<'\n';
                    ++logged;
                }
            }
            auto& row=histogram[interacting];
            ++row[0];row[1]+=both;row[2]+=l.size()*r.size();row[3]+=unseen>0;row[4]+=unseen;
        }
        for(auto [k,row]:histogram) {
            output<<mode<<'\t'<<k;
            for(auto n:row)output<<'\t'<<n;
            output<<'\n';
        }
    }
    void run(const Observations& obs) {
        propagate(obs);
        std::ofstream summary(planner.root+"domain-mixing.tsv"),sample(planner.root+"mixed-examples.tsv");
        summary<<"scope\tmixed_sites\tgroups\tboth_vary_sum\tproducts\tgroups_with_unseen\tunseen\n";
        sample<<"scope\tmiddle\tunseen\tcolumn\tlower_masks\tupper_masks\n";
        audit("states",summary,sample);
        widen();
        audit("spans",summary,sample);
        check(summary.flush()&&sample.flush(),"domain summaries");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"expected OBS GRAMMAR COUNT PREFIX");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    Planner p(history,argv[4]);
    Domains{p,history.g}.run(obs);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
