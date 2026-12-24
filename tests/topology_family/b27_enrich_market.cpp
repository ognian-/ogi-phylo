// Fixed-supergrammar replay at the B27 prefix. Reuse B25's physical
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
    U scans{};
    U slotCap=8192;
    std::array<Menu,2> bases;
    void panel(U panel,U arm,U attempts,const vector<U>& group){
        vector<std::pair<Wide,U>> rank;
        vector<Pair> distinct;
        Rights full(p.head.size());full[0]=1;
        U slots=0;
        for(auto i:group){
            auto& offer=p.packets[i];
            auto q=offer.q;
            // Exposure per slot in B26. Division by two shifts the exponent.
            Wide value=offer.proxy-(Wide(q.both())<<52);
            rank.emplace_back(~value,i);
            distinct.push_back(q);full[q.l]=full[q.u]=1;slots+=1+q.both();
        }
        std::sort(rank.begin(),rank.end());
        std::sort(distinct.begin(),distinct.end());
        auto packets=std::unique(distinct.begin(),distinct.end())-distinct.begin();
        U spendable=size_of(full);
        for(U limit:{slotCap,0u}){
            if(slotCap!=8192&&!limit)continue;
            if(limit>spendable)continue;
            Rights bought(p.head.size());bought[0]=1;
            U used=0,visited=0,singles=0,doubles=0;
            if(limit){
                for(auto [_,i]:rank){
                    auto& offer=p.packets[i];
                    auto q=offer.q;++visited;
                    if(!Pricer::free(bought,q)||used+1+q.both()>limit)continue;
                    Pricer::buy(bought,q);
                    used+=1+q.both();singles+=!q.both();doubles+=q.both();
                    p.buys<<panel<<'\t'<<arm<<'\t'<<limit<<'\t'<<offer.probe<<'\t'
                          <<q.l<<'\t'<<q.u<<'\n';
                    if(used==limit)break;
                }
                check(used==size_of(bought)&&used==limit,"duplicate or insufficient payment");
            }else{bought=full;used=spendable;visited=id(group.size());}
            auto total=p.evaluate(bought).total;++scans;
            check(old<total&&total<=p.g.total,"portfolio outside envelope");
            p.counts<<panel<<'\t'<<arm<<'\t'<<attempts<<'\t'<<limit<<'\t'<<group.size()<<'\t'
                    <<packets<<'\t'<<slots<<'\t'<<spendable<<'\t'<<visited<<'\t'<<singles<<'\t'
                    <<doubles<<'\t'<<used<<'\t'<<total-old<<'\t'<<total<<'\n'<<std::flush;
            if(attempts==2000000){
                auto& base=bases[limit==0];
                if(arm==0)base={std::move(bought),total};
                else {
                    compare(panel,arm,limit,base,{std::move(bought),total});
                    scans+=2;
                }
            }
        }
        check(p.counts.flush()&&p.buys.flush()&&pairs.flush(),"portfolio outputs");
    }
    void run(){
        Rights empty(p.head.size());empty[0]=1;
        check(p.evaluate(empty).total==old&&p.evaluate(Rights(p.head.size(),1)).total==p.g.total,
              "unlicensed endpoints");
        scans=2;
        p.counts<<"panel\tarm\tattempts\tlimit\toffers\tdistinct_packets\traw_slots\tdistinct_rights\tvisited"
                   "\tsingles\tpairs\tslots\tgain\tcount\n";
        p.buys<<"panel\tarm\tlimit\tprobe\tlower\tupper\n";
        pairs<<"panel\tarm\tlimit\tshared_rights\tunion_rights\tshared_gain\tproportional_only"
               "\tchallenger_only\trecombination\tunion_count\n";
        // Paired histories and pooled seed panels are independent menus.
        std::array<vector<U>,23> by;
        for(U i=0;i<p.packets.size();++i){
            auto& r=p.packets[i];
            check(!r.source&&(!i||r.probe>p.packets[i-1].probe)&&r.probe<16000000,"probe order");
            if(r.probe<8000000){
                auto k=r.probe/500000;
                by[k].push_back(i);by[19+k%4].push_back(i);
            }else by[r.probe<10000000?16:r.probe<13000000?17:18].push_back(i);
        }
        if(slotCap==8192)for(U i=0;i<16;++i)panel(i,i%4,500000,by[i]);
        for(U i=19;i<23;++i)panel(i,i-19,2000000,by[i]);
        if(slotCap==8192){
            panel(16,4,2000000,by[16]);
            panel(17,3,3000000,by[17]);panel(18,2,3000000,by[18]);
        }
        p.prices<<"forward_scans\tproducts_per_scan\tpanels\tprobes\n"
                <<scans<<'\t'<<p.g.arcs.size()<<(slotCap==8192?"\t23\t16000000\n":"\t4\t8000000\n");
        check(bool(p.prices.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5||(argc==6&&string(argv[5])=="--short"),"OLD N0 NEW N1 or N0 NEW N1 PREFIX [--short]");
    if(std::string(argv[1]).ends_with(".tsv"))overlap(argv[1],argv[2],argv[3],argv[4]);
    else {
        Graph g;g.read(argv[2],N{argv[3]});
        N old{argv[1]};
        Pricer p{g,argv[4]};p.read();
        Market market{p,old};
        if(argc==6)market.slotCap=3212;
        market.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
