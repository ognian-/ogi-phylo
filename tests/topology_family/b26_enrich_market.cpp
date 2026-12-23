// Fixed-supergrammar replay at the B26 prefix. Reuse B25's physical
// placement and exact transfer counts without changing its receipts.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <set>
namespace {
void overlap(const char* old,const char* before,const char* next,const char* after){
    Graph a,b;
    a.read(old,N{before});b.read(next,N{after});
    a.reverse();b.reverse();
    Product product(a,b);product.intersect();product.changes();
    check(product.matches.back().inside==a.total&&b.total>a.total,"lost earlier language");
    std::cout<<'\n'<<std::flush;
}
#include "b26_enrich_rights.hpp"
struct Market {
    Pricer& p;
    U probes;
    const N& old;
    std::ofstream pairs{p.root+"overlap.tsv"};
    struct Menu {Rights rights;N total;};
    void compare(U seed,U k,U limit,const Menu& fixed,const Menu& refresh){
        auto common=join_rights(fixed.rights,refresh.rights,true);
        auto pool=join_rights(fixed.rights,refresh.rights,false);
        auto i=p.evaluate(common).total,u=p.evaluate(pool).total;
        N extra=u+i-fixed.total-refresh.total;
        check(extra>=0&&old<=i&&i<=fixed.total&&i<=refresh.total&&u<=p.g.total,"arm intersections");
        pairs<<seed<<'\t'<<k<<'\t'<<limit<<'\t'<<size_of(common)<<'\t'<<size_of(pool)
             <<'\t'<<i-old<<'\t'<<fixed.total-i<<'\t'<<refresh.total-i<<'\t'<<extra<<'\t'<<u<<'\n';
    }
    void seed(U index,const std::array<vector<U>,28>& by){
        std::array<std::array<Menu,2>,3> original;
        for(U k=0;k<7;++k){
            const auto& group=by[7*index+k];
            vector<std::pair<Wide,U>> rank;
            std::set<Pair> distinct;
            Rights full(p.head.size());full[0]=1;
            U slots=0;
            for(auto i:group){
                auto& offer=p.packets[i];
                auto q=offer.q;
                // Weight per slot. The significand is unchanged by division by two.
                Wide value=offer.proxy-(Wide(q.both())<<52);
                rank.emplace_back(~value,i);
                distinct.insert(q);full[q.l]=full[q.u]=1;slots+=1+q.both();
            }
            std::sort(rank.begin(),rank.end());
            U spendable=size_of(full);
            for(U limit:{1024u,8192u,32768u,0u}){
                Rights bought(p.head.size());bought[0]=1;
                U used=0,visited=0,singles=0,doubles=0;
                if(limit){
                    for(auto [_,i]:rank){
                        auto& offer=p.packets[i];
                        auto q=offer.q;++visited;
                        if(!Pricer::free(bought,q)||used+1+q.both()>limit)continue;
                        Pricer::buy(bought,q);
                        used+=1+q.both();singles+=!q.both();doubles+=q.both();
                        p.buys<<index<<'\t'<<k<<'\t'<<limit<<'\t'<<offer.probe%probes<<'\t'
                              <<q.l<<'\t'<<q.u<<'\n';
                        if(used==limit)break;
                    }
                    check(used==size_of(bought),"duplicate payment");
                }else{bought=full;used=spendable;visited=id(group.size());}
                auto total=p.evaluate(bought).total;
                check(old<total&&total<=p.g.total,"portfolio outside envelope");
                p.counts<<index<<'\t'<<k<<'\t'<<limit<<'\t'<<group.size()<<'\t'<<distinct.size()
                        <<'\t'<<slots<<'\t'<<spendable<<'\t'<<visited<<'\t'<<singles<<'\t'<<doubles
                        <<'\t'<<used<<'\t'<<total-old<<'\t'<<total<<'\n'<<std::flush;
                if(k&&(!limit||limit==32768)){
                    auto& base=original[(k-1)%3][limit==0];
                    if(k<4)base={std::move(bought),total};
                    else compare(index,k-3,limit,base,{std::move(bought),total});
                }
            }
        }
        check(p.counts.flush()&&p.buys.flush()&&pairs.flush(),"portfolio outputs");
    }
    void run(){
        Rights empty(p.head.size());empty[0]=1;
        check(p.evaluate(empty).total==old&&p.evaluate(Rights(p.head.size(),1)).total==p.g.total,
              "unlicensed endpoints");
        p.counts<<"seed\tarm\tlimit\toffers\tdistinct_packets\traw_slots\tdistinct_rights\tvisited"
                   "\tsingles\tpairs\tslots\tgain\tcount\n";
        p.buys<<"seed\tarm\tlimit\tprobe\tlower\tupper\n";
        pairs<<"seed\tfixed\tlimit\tshared_rights\tunion_rights\tshared_gain\tfixed_only"
               "\trefreshed_only\trecombination\tunion_count\n";
        // source=0 means physical B25 throughout. Each seed/arm owns
        // a contiguous range in the global probe sequence.
        std::array<vector<U>,28> by;
        for(U i=0;i<p.packets.size();++i){
            auto& r=p.packets[i];
            check(!r.source&&(!i||r.probe>p.packets[i-1].probe),"probe order");
            by.at(r.probe/probes).push_back(i);
        }
        for(U i=0;i<4;++i)seed(i,by);
        p.prices<<"forward_scans\tproducts_per_scan\tseeds\tarms\tprobes_per_arm\n"
                <<2+4*7*4+4*3*2*2<<'\t'<<p.g.arcs.size()<<"\t4\t7\t"<<probes<<'\n';
        check(bool(p.prices.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5||argc==6,"OLD N0 NEW N1 or N0 NEW N1 PREFIX PROBES");
    if(argc==5)overlap(argv[1],argv[2],argv[3],argv[4]);
    else {
        Graph g;g.read(argv[2],N{argv[3]});
        N old{argv[1]};
        Pricer p{g,argv[4]};p.read();
        Market{p,U(std::stoul(argv[5])),old}.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
