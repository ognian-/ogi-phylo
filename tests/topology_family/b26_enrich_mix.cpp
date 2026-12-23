// Exploratory extension after the first seed exhausted its proportional
// stream. Four half-million blocks in every portfolio, one per seed.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
struct Pool {
    Pricer& p;
    const N& old;
    std::array<vector<U>,28> groups;
    U portfolios=0;
    void evaluate(const string& label,const std::array<U,4>& streams){
        Rights all(p.head.size());all[0]=1;
        vector<std::pair<Wide,U>> rank;
        for(U j=0;j<4;++j){
            for(auto id:groups[7*j+streams[j]]){
                auto& r=p.packets[id];
                auto q=r.q;
                rank.emplace_back(~(r.proxy-(Wide(q.both())<<52)),id);
                all[q.l]=all[q.u]=1;
            }
        }
        std::sort(rank.begin(),rank.end());
        Rights chosen(p.head.size());chosen[0]=1;
        U slots=0,visited=0;
        for(auto [_,id]:rank){
            auto& d=p.packets[id];++visited;
            if(!Pricer::free(chosen,d.q)||slots+1+d.q.both()>32768)continue;
            Pricer::buy(chosen,d.q);
            slots+=1+d.q.both();
            p.buys<<portfolios<<'\t'<<d.probe<<'\t'<<d.q.l<<'\t'<<d.q.u<<'\n';
            if(slots==32768)break;
        }
        check(slots==32768&&size_of(chosen)==slots,"incomplete purchase");
        auto a=p.evaluate(chosen).total,b=p.evaluate(all).total;
        check(old<a&&a<=b&&b<=p.g.total,"mixture price");
        p.counts<<portfolios++<<'\t'<<label;
        for(U k:streams)p.counts<<'\t'<<k;
        p.counts<<'\t'<<rank.size()<<'\t'<<visited<<'\t'<<slots<<'\t'<<size_of(all)
                <<'\t'<<a-old<<'\t'<<b-old<<'\n'<<std::flush;
    }
    void run(){
        p.counts<<"portfolio\tclass\tseed0\tseed1\tseed2\tseed3\toffers\tvisited\tslots\tall_rights"
                  "\tcap_gain\tall_gain\n";
        p.buys<<"portfolio\tprobe\tlower\tupper\n";
        for(U i=0;i<p.packets.size();++i)groups.at(p.packets[i].probe/500000).push_back(i);
        for(U i=0;i<7;++i)evaluate("same",{i,i,i,i});
        for(U rotate=0;rotate<4;++rotate){
            std::array<U,4> levels;
            for(U j=0;j<4;++j)levels[j]=(j+rotate)%4;
            evaluate("mixed",levels);
            for(auto& k:levels)if(k)k+=3;
            evaluate("mixed-refresh",levels);
        }
        for(U level=1;level<4;++level)for(U bits=0;bits<16;++bits)if(std::popcount(bits)==2){
            std::array<U,4> levels;
            for(U j=0;j<4;++j)levels[j]=level+3*((bits>>j)&1);
            evaluate("half-refresh",levels);
        }
        p.prices<<"portfolios\tdraws_each\tscans\tproducts_per_scan\n"<<portfolios
                <<"\t2000000\t"<<2*portfolios<<'\t'<<p.g.arcs.size()<<'\n';
        check(p.prices.flush()&&p.buys.flush()&&p.counts.flush(),"mixture output");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"PREFIX_COUNT FULL_GRAMMAR FULL_COUNT OUTPUT");
    Graph g;g.read(argv[2],N{argv[3]});
    Pricer p{g,argv[4]};p.read();
    N before{argv[1]};
    Pool{p,before}.run();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
