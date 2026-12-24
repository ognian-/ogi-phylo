// Admit every acquired permission. The crossing test in each row uses named
// permissions rather than donor routes. All charts share the B32 rights.
#include <sstream>
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
constexpr U groups=4, arms=4, prefix=50000, matched=500000;
struct Menu {
    Rights rights;
    N count;
};
struct Extension {
    Pricer& p;
    N old;
    std::ofstream pairs{p.root+"overlap.tsv"};
    std::ofstream control{p.root+"control.tsv"};
    std::ofstream cross{p.root+"cross.tsv"};
    std::ofstream removal{p.root+"removed.tsv"};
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
    void compare(U stage,U panel,const Menu& base,const Menu& complement,const Menu& adaptive){
        auto meet=join_rights(complement.rights,adaptive.rights,true);
        auto pool=join_rights(complement.rights,adaptive.rights,false);
        N both=count(meet),either=count(pool),extra=either+both-complement.count-adaptive.count;
        check(extra>=0&&base.count<=both&&both<=complement.count&&both<=adaptive.count
              &&either<=p.g.total,"bad comparison");
        pairs<<stage<<'\t'<<panel<<'\t'<<size_of(meet)-size_of(base.rights)
             <<'\t'<<size_of(pool)-size_of(base.rights)<<'\t'<<both-base.count
             <<'\t'<<complement.count-both<<'\t'<<adaptive.count-both
             <<'\t'<<extra<<'\t'<<either<<'\n';
    }
    void sensitivity(U stage,U panel,const Menu& shared,const Rights* cuts){
        for(U arm=0;arm<arms;++arm){
            auto& c=cuts[arm];
            N a=count(c);
            check(a>=shared.count&&a<=p.g.total,"bad matched comparison");
            control<<stage<<'\t'<<panel<<'\t'<<arm<<'\t'<<shared.count
                   <<'\t'<<size_of(c)-size_of(shared.rights)<<'\t'<<a-shared.count<<'\t'<<a<<'\n';
        }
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
        check(draws.eof()&&grants.size()==groups*(1+arms)&&active==p.packets.size(),"stream count");
        p.counts<<"stage\tpanel\tarm\tstream\tprior_rights\toffered\tadded\trights\tprior\tgain\tcount\n";
        pairs<<"stage\tpanel\tshared_rights\tunion_rights\tshared_gain\tc_only\ty_only"
               "\trecombination\tunion_count\n";
        control<<"stage\tpanel\tarm\tprior\tadded\tgain\tcount\n";
        cross<<"stage\tpanel\tarm\tshared_rights\tshared_gain\tfirst_only\tsecond_only"
               "\trecombination\tgain\n";
        Menu origin{empty,old},pooled=origin,pooledPrefix=origin;
        Menu pair[arms],solo[arms];
        Rights shortMenus[arms];
        for(auto& grant:shortMenus)grant=empty;
        for(U i=0;i<groups;++i){
            U k=groups+arms*i;
            for(U a=1;a<arms;++a)
                check(common[k]==common[k+a],"unmatched prefix rights");
            auto first=add(origin,0,i,1,i,grants[i]);
            auto trunk=add(first,3,i,0,k,common[k]);
            Menu combined[arms],second[arms];
            Rights fixed[arms];
            for(U arm=0;arm<arms;++arm){
                combined[arm]=add(first,1,i,arm,k+arm,grants[k+arm]);
                second[arm]=add(origin,5,i,arm,k+arm,grants[k+arm]);
                fixed[arm]=join_rights(first.rights,sameDraws[k+arm],false);
                shortMenus[arm]=join_rights(shortMenus[arm],fixed[arm],false);
                pickup(1,i,arm,first,second[arm],combined[arm]);
            }
            compare(1,i,first,combined[0],combined[1]);
            sensitivity(1,i,first,fixed);
            if(!i){
                pooled=std::move(first);
                pooledPrefix=std::move(trunk);
                for(U arm=0;arm<arms;++arm){
                    pair[arm]=std::move(combined[arm]);
                    solo[arm]=std::move(second[arm]);
                }
                continue;
            }
            pooled=add(pooled,6,i,1,i,grants[i]);
            pooledPrefix=add(pooledPrefix,4,i,0,k,trunk.rights);
            for(U arm=0;arm<arms;++arm){
                pair[arm]=add(pair[arm],2,i,arm,k+arm,combined[arm].rights);
                solo[arm]=add(solo[arm],7,i,arm,k+arm,second[arm].rights);
                pickup(2,i,arm,pooled,solo[arm],pair[arm]);
            }
            compare(2,i,pooled,pair[0],pair[1]);
            sensitivity(2,i,pooled,shortMenus);
        }
        removal<<"arm\trights\tcount\tremoved_rights\tlost\n";
        Rights full=empty;
        for(auto& m:pair)full=join_rights(full,m.rights,false);
        check(full==Rights(p.head.size(),1),"incomplete union");
        for(U j=0;j<arms;++j){
            Rights rest=empty;
            for(U a=0;a<arms;++a)if(j!=a)rest=join_rights(rest,pair[a].rights,false);
            N value=count(rest);
            check(value>=pooled.count&&value<=p.g.total,"removal count");
            removal<<j<<'\t'<<size_of(rest)<<'\t'<<value<<'\t'<<size_of(full)-size_of(rest)
                   <<'\t'<<p.g.total-value<<'\n';
        }
        check(bool(removal.flush()),"removal outputs");
        p.prices<<"forward_scans\tproducts_per_scan\tstreams\tprobes\n"
                <<scans<<'\t'<<p.g.arcs.size()<<'\t'<<grants.size()<<'\t'<<total<<'\n';
        check(p.prices.flush()&&p.counts.flush()&&pairs.flush()&&p.buys.flush()&&control.flush()&&cross.flush(),"portfolio outputs");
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
        check(product.matches.back().inside==a.total&&b.total>a.total,"lost B32 language");
        std::cout<<'\n'<<std::flush;
    }else{
        Graph g;g.read(argv[2],N{argv[3]});
        Pricer p{g,argv[4]};p.read();
        Extension market{p,N{argv[1]}};
        market.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
