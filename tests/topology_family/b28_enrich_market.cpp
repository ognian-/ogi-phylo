// Project independently purchased portfolios onto the verified B28 chart.
// Named trees are unambiguous in this chart. A winner in both portfolios
// uses only the common permissions, even when several states share a clade.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
constexpr U attempts=500000, seeds=4, arms=3, cap=8192;

struct Portfolio {
    Rights rights;
    N total;
};
struct Paired {
    Pricer& p;
    N old;
    std::ofstream pairs{p.root+"overlap.tsv"};
    U scans{};
    N count(const Rights& owned){
        ++scans;
        return p.evaluate(owned).total;
    }
    void compare(U panel,U arm,U limit,const Portfolio& y,const Portfolio& other) {
        auto meet=join_rights(y.rights,other.rights,true);
        auto pool=join_rights(y.rights,other.rights,false);
        N both=count(meet),either=count(pool),extra=either+both-y.total-other.total;
        check(extra>=0&&old<=both&&both<=y.total&&both<=other.total&&either<=p.g.total,"arm intersection");
        pairs<<panel<<'\t'<<arm<<'\t'<<limit<<'\t'<<size_of(meet)<<'\t'<<size_of(pool)
             <<'\t'<<both-old<<'\t'<<y.total-both<<'\t'<<other.total-both<<'\t'<<extra<<'\t'<<either<<'\n';
    }
    // Count key comparisons deterministically by merging runs of length
    // 1, 2, 4, ... . The diagnostic distinct-packet sort is separate.
    using Key=std::pair<Wide,U>;
    static Wide order(vector<Key>& rank){
        vector<Key> next(rank.size());
        Wide comparisons=0;
        for(size_t width=1;width<rank.size();width*=2){
            for(size_t j=0;j<rank.size();j+=2*width){
                auto middle=std::min(j+width,rank.size());
                auto stop=std::min(middle+width,rank.size());
                auto a=j,b=middle;
                for(size_t k=j;k<stop;++k){
                    if(a!=middle&&b!=stop)++comparisons;
                    next[k]=b==stop||(a!=middle&&rank[a]<rank[b])?rank[a++]:rank[b++];
                }
            }
            rank.swap(next);
        }
        check(std::is_sorted(rank.begin(),rank.end()),"unstable ranking");
        return comparisons;
    }
    Portfolio price(U panel,U arm,U limit,const vector<U>& group) {
        Rights bought(p.head.size());bought[0]=1;
        vector<Key> rank;
        vector<Pair> distinct;
        Rights full=bought;
        U raw=0;
        for(U i:group){
            auto& offer=p.packets[i];auto q=offer.q;
            if(limit)rank.emplace_back(~(offer.proxy-(Wide(q.both())<<52)),i);
            distinct.push_back(q);
            full[q.l]=full[q.u]=1;
            raw+=1+q.both();
        }
        std::sort(distinct.begin(),distinct.end());
        auto packets=std::unique(distinct.begin(),distinct.end())-distinct.begin();
        U spent=0,visited=0,singles=0,doubles=0,reserved=0,fromP=0;
        Wide comparisons=order(rank);
        if(limit){
            auto fill=[&](U target,bool reserve){
                for(auto [_,i]:rank){
                    ++visited;
                    auto& offer=p.packets[i];auto q=offer.q;
                    bool proportional=arm==0||(arm>=2&&offer.probe%4==3);
                    if(reserve&&!proportional)continue;
                    U slots=1+q.both();
                    if(!Pricer::free(bought,q)||spent+slots>target)continue;
                    Pricer::buy(bought,q);
                    spent+=slots;singles+=!q.both();doubles+=q.both();
                    if(proportional)fromP+=slots;
                    p.buys<<panel<<'\t'<<arm<<'\t'<<limit<<'\t'<<offer.probe<<'\t'
                          <<q.l<<'\t'<<q.u<<'\t'<<reserve<<'\n';
                    if(spent==target)break;
                }
            };
            if(arm==3){fill(cap/4,true);reserved=spent;}
            fill(cap,false);
            check(spent==size_of(bought)&&spent==limit,"duplicate or insufficient payment");
        }else{
            bought=full;
            spent=size_of(full);
        }
        N total=count(bought);
        check(old<total&&total<=p.g.total,"portfolio outside envelope");
        p.counts<<panel<<'\t'<<arm<<'\t'<<(panel==seeds?seeds:1)*attempts<<'\t'<<limit<<'\t'
                <<group.size()<<'\t'<<packets<<'\t'<<raw<<'\t'<<size_of(full)<<'\t'<<comparisons
                <<'\t'<<visited<<'\t'<<singles<<'\t'<<doubles<<'\t'<<reserved<<'\t'<<fromP<<'\t'
                <<spent<<'\t'<<total-old<<'\t'<<total<<'\n'<<std::flush;
        return {std::move(bought),std::move(total)};
    }
    void run(){
        Rights empty(p.head.size());empty[0]=1;
        check(count(empty)==old&&count(Rights(p.head.size(),1))==p.g.total,"unlicensed endpoints");
        p.counts<<"panel\tarm\tattempts\tlimit\toffers\tdistinct_packets\traw_slots\tdistinct_rights"
                   "\tcomparisons\tvisited\tsingles\tpairs\treserved\tfrom_p\tslots\tgain\tcount\n";
        p.buys<<"panel\tarm\tlimit\tprobe\tlower\tupper\treserve\n";
        pairs<<"panel\tarm\tlimit\tshared_rights\tunion_rights\tshared_gain\ty_only"
               "\tchallenger_only\trecombination\tunion_count\n";
        std::array<std::array<vector<U>,arms>,seeds+1> by;
        for(U i=0;i<p.packets.size();++i){
            auto& r=p.packets[i];
            check(!r.source&&(!i||r.probe>p.packets[i-1].probe)&&r.probe<attempts*seeds*arms,"probe order");
            U k=r.probe/attempts;
            by[k/arms][k%arms].push_back(i);by[seeds][k%arms].push_back(i);
        }
        for(U seed=0;seed<=seeds;++seed){
            for(U limit:{cap,0u}){
                const auto y=price(seed,1,limit,by[seed][1]);
                for(U arm:{0u,2u,3u}){
                    if(arm==3&&!limit)continue;
                    auto other=price(seed,arm,limit,by[seed][std::min(arm,2u)]);
                    compare(seed,arm,limit,y,other);
                }
            }
        }
        p.prices<<"forward_scans\tproducts_per_scan\tpanels\tprobes\n"
                <<scans<<'\t'<<p.g.arcs.size()<<'\t'<<seeds+1<<'\t'<<attempts*seeds*arms<<'\n';
        check(p.prices.flush()&&p.buys.flush()&&p.counts.flush()&&pairs.flush(),"portfolio outputs");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"OLD N0 NEW N1 or N0 NEW N1 PREFIX");
    if(std::string(argv[1]).ends_with(".tsv")){
        Graph a,b;
        a.read(argv[1],N{argv[2]});b.read(argv[3],N{argv[4]});
        a.reverse();b.reverse();
        Product product(a,b);product.intersect();product.changes();
        check(product.matches.back().inside==a.total&&b.total>a.total,"lost B27 language");
        std::cout<<'\n'<<std::flush;
    }else{
        Graph g;g.read(argv[2],N{argv[3]});
        Pricer p{g,argv[4]};p.read();
        Paired market{p,N{argv[1]}};
        market.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
