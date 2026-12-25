// Admit every acquired permission. The crossing test in each row uses named
// permissions rather than donor routes. All charts share the B34 rights.
#include <sstream>
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
constexpr U groups=4, arms=8, prefix=50000, matched=500000;
constexpr U bonus[]{1,3,6,9};
struct Menu {
    Rights rights;
    N count;
};
struct Extension {
    Pricer& p;
    N old;
    std::ofstream prefixes{p.root+"prefix.tsv"};
    std::ofstream control{p.root+"control.tsv"};
    std::ofstream cross{p.root+"cross.tsv"};
    std::ofstream removal{p.root+"removed.tsv"};
    std::ofstream mix{p.root+"diversity.tsv"};
    U scans{};
    N count(const Rights& owned){
        ++scans;
        return p.evaluate(owned).total;
    }
    Menu add(const Menu& src,U stage,U panel,U arm,U stream,const Rights& grant){
        auto rights=join_rights(src.rights,grant,false);
        N value=count(rights);
        check(src.count<value&&value<=p.g.total,"nonpositive marginal");
        U before=size_of(src.rights),after=size_of(rights);
        p.counts<<stage<<'\t'<<panel<<'\t'<<arm<<'\t'<<stream<<'\t'<<before<<'\t'<<size_of(grant)
                <<'\t'<<after-before<<'\t'<<after<<'\t'<<src.count<<'\t'<<value-src.count
                <<'\t'<<value<<'\n'<<std::flush;
        return {std::move(rights),std::move(value)};
    }
    void matchedGrant(U stage,U panel,U arm,const Rights& cut,const Menu& complete){
        N a=count(cut);
        check(old<=a&&a<=complete.count,"invalid matched grant");
        control<<stage<<'\t'<<panel<<'\t'<<arm<<'\t'<<size_of(cut)<<'\t'<<a-old<<'\t'<<a<<'\n';
    }
    void pickup(U stage,U panel,U arm,const Menu& first,const Menu& second,const Menu& combined){
        auto shared=join_rights(first.rights,second.rights,true);
        N both=count(shared),extra=combined.count+both-first.count-second.count;
        check(old<=both&&both<=first.count&&both<=second.count&&extra>=0,"pickup overlap");
        cross<<stage<<'\t'<<panel<<'\t'<<arm<<'\t'<<size_of(shared)<<'\t'<<both-old
             <<'\t'<<first.count-both<<'\t'<<second.count-both<<'\t'<<extra
             <<'\t'<<combined.count-first.count<<'\n';
    }
    void run(){
        Rights empty(p.head.size());empty[0]=1;
        check(count(empty)==old&&count(Rights(p.head.size(),1))==p.g.total,"unlicensed endpoints");
        std::ifstream draws(p.root+"draws.tsv");
        string row;
        std::getline(draws,row);
        p.buys<<"stream\tprobe\tright\n";
        vector<Rights> grants,common,sameDraws;
        U total=0;
        size_t active=0;
        while(std::getline(draws,row)){
            const char *q=row.data(),*end=q+row.size();
            U fields[6]{};
            for(auto& x:fields){
                x=number(q,end);
                check(q!=end&&*q++=='\t',"stream field");
            }
            U stream=id(grants.size());
            check(fields[0]==stream&&fields[3]==total&&fields[4]>0,"stream order");
            total+=fields[4];
            check(fields[4]>=matched&&fields[4]<matched+50000,"different common block");
            grants.emplace_back(empty);
            common.emplace_back(empty);
            sameDraws.emplace_back(empty);
            while(active<p.packets.size()&&p.packets[active].probe<total){
                auto& offer=p.packets[active++];
                check(!offer.source&&offer.probe>=fields[3]&&
                      (active==1||p.packets[active-2].probe<offer.probe),"probe order");
                for(auto right:{offer.q.l,offer.q.u})if(!grants.back()[right]){
                    grants.back()[right]=1;
                    if(offer.probe-fields[3]<prefix)common.back()[right]=1;
                    if(offer.probe-fields[3]<matched)sameDraws.back()[right]=1;
                    p.buys<<stream<<'\t'<<offer.probe<<'\t'<<right<<'\n';
                }
            }
        }
        check(draws.eof()&&grants.size()==groups*arms&&active==p.packets.size(),"stream count");
        p.counts<<"stage\tpanel\tarm\tstream\tprior_rights\toffered\tadded\trights\tprior\tgain\tcount\n";
        control<<"stage\tpanel\tarm\trights\tgain\tcount\n";
        prefixes<<"stage\tpanel\trights\tgain\tcount\n";
        cross<<"stage\tpanel\tarm\tshared_rights\tshared_gain\tfirst_only\tsecond_only"
               "\trecombination\tgain\n";
        Menu origin{empty,old};
        Menu pooled[arms],combined[4][4];
        Rights pooledCuts[arms],pooledPrefix[2]{empty,empty};
        for(auto& q:pooledCuts)q=empty;
        for(U i=0;i<groups;++i){
            U streams[]{4*i,4*i+1,4*i+2,4*i+3,16+4*i,17+4*i,18+4*i,19+4*i};
            Menu isolated[arms],pair[4][4];
            Rights cuts[arms];
            for(U stage=0;stage<=(i?1u:0u);++stage){
                auto* base=stage?pooled:isolated;
                auto* match=stage?pooledCuts:cuts;
                auto* combo=stage?combined:pair;
                for(U k=0;k<arms;++k){
                    U stream=streams[k],arm=bonus[k%4];
                    U row=k<4?(stage?6:0):(stage?7:5);
                    base[k]=add(stage?pooled[k]:origin,row,i,arm,stream,grants[stream]);
                    if(stage)match[k]=join_rights(match[k],sameDraws[stream],false);
                    else match[k]=sameDraws[stream];
                    matchedGrant(row,i,arm,match[k],base[k]);
                    U side=k>=4;
                    if(arm==1){
                        auto& prefixRights=common[stream];
                        if(!stage)pooledPrefix[side]=join_rights(pooledPrefix[side],prefixRights,false);
                        auto& use=stage?pooledPrefix[side]:prefixRights;
                        N value=count(use);
                        check(value>old&&value<=base[k].count,"prefix price");
                        prefixes<<row<<'\t'<<i<<'\t'<<size_of(use)<<'\t'<<value-old<<'\t'<<value<<'\n';
                    }else check(common[stream]==common[streams[4*side]],"prefix disagreement");
                }
                for(U j=0;j<4;++j)for(U k=0;k<4;++k){
                    U arm=10*bonus[j]+bonus[k],row=stage?2:1;
                    auto& q=combo[j][k];
                    auto& a=base[j];
                    auto& b=base[4+k];
                    q=add(stage?q:a,row,i,arm,streams[4+k],stage?pair[j][k].rights:b.rights);
                    auto cut=join_rights(match[j],match[4+k],false);
                    matchedGrant(row,i,arm,cut,q);
                    pickup(row,i,arm,a,b,q);
                }
                if(!i){
                    for(U k=0;k<arms;++k){
                        pooled[k]=std::move(base[k]);
                        pooledCuts[k]=std::move(match[k]);
                    }
                    for(U j=0;j<4;++j)for(U k=0;k<4;++k)combined[j][k]=std::move(combo[j][k]);
                }
            }
        }
        removal<<"stage\tarm\trights\tcount\tremoved_rights\tlost\n";
        Rights full=empty;
        for(auto& m:pooled)full=join_rights(full,m.rights,false);
        check(full==Rights(p.head.size(),1),"incomplete union");
        for(U j=0;j<arms;++j){
            Rights rest=empty;
            for(U a=0;a<arms;++a)if(j!=a)rest=join_rights(rest,pooled[a].rights,false);
            N value=count(rest);
            check(value>=old&&value<=p.g.total,"removal count");
            removal<<(j<4?6:7)<<'\t'<<bonus[j%4]<<'\t'<<size_of(rest)<<'\t'<<value
                   <<'\t'<<size_of(full)-size_of(rest)<<'\t'<<p.g.total-value<<'\n';
        }
        mix<<"base\talternative\tshared_rights\tadded_rights\tshared_gain\tbase_only\tother_only"
             "\trecombination\tadded_gain\treverse_gain\tunion_count\n";
        const Menu& high=combined[3][3];
        for(U j=0;j<3;++j){
            const auto& other=combined[j][j];
            auto meet=join_rights(high.rights,other.rights,true);
            auto pool=join_rights(high.rights,other.rights,false);
            N both=count(meet),total=count(pool),extra=total+both-high.count-other.count;
            check(old<=both&&both<=std::min(high.count,other.count)&&extra>=0&&total<=p.g.total,"mix");
            mix<<99<<'\t'<<11*bonus[j]<<'\t'<<size_of(meet)<<'\t'<<size_of(pool)-size_of(high.rights)
               <<'\t'<<both-old<<'\t'<<high.count-both<<'\t'<<other.count-both<<'\t'<<extra
               <<'\t'<<total-high.count<<'\t'<<total-other.count<<'\t'<<total<<'\n';
        }
        check(removal.flush()&&mix.flush(),"removal and diversity outputs");
        p.prices<<"forward_scans\tproducts_per_scan\tstreams\tprobes\n"
                <<scans<<'\t'<<p.g.arcs.size()<<'\t'<<grants.size()<<'\t'<<total<<'\n';
        check(p.prices.flush()&&p.counts.flush()&&prefixes.flush()&&p.buys.flush()&&control.flush()&&cross.flush(),"portfolio outputs");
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
        check(product.matches.back().inside==a.total&&b.total>a.total,"lost B34 language");
        std::cout<<'\n'<<std::flush;
    }else{
        Graph g;g.read(argv[2],N{argv[3]});
        Pricer p{g,argv[4]};p.read();
        Extension market{p,N{argv[1]}};
        market.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
