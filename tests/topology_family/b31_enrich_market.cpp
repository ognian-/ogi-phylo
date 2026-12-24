// Admit every acquired permission. The crossing test in each row uses named
// permissions rather than donor routes. All charts share the B30 rights.
#include <sstream>
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
constexpr U groups=4, prefix=400000, matched=500000;
struct Menu {
    Rights rights;
    N count;
};
struct Extension {
    Pricer& p;
    N old;
    std::ofstream pairs{p.root+"overlap.tsv"};
    std::ofstream control{p.root+"control.tsv"};
    std::ofstream previous{p.root+"previous.tsv"};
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
        if(stage==2&&panel==groups-1)check(either==p.g.total,"missing union member");
        pairs<<stage<<'\t'<<panel<<'\t'<<size_of(meet)-size_of(base.rights)
             <<'\t'<<size_of(pool)-size_of(base.rights)<<'\t'<<both-base.count
             <<'\t'<<complement.count-both<<'\t'<<adaptive.count-both
             <<'\t'<<extra<<'\t'<<either<<'\n';
    }
    void sensitivity(U stage,U panel,const Menu& shared,const Rights& c,const Rights& y){
        N a=count(c),b=count(y);
        check(a>=shared.count&&b>=shared.count&&a<=p.g.total&&b<=p.g.total,"bad matched comparison");
        control<<stage<<'\t'<<panel<<'\t'<<shared.count<<'\t'<<size_of(c)-size_of(shared.rights)
               <<'\t'<<size_of(y)-size_of(shared.rights)<<'\t'<<a-shared.count<<'\t'<<b-shared.count
               <<'\t'<<a<<'\t'<<b<<'\n';
    }
    void replay(U stage,U panel,const Menu& shared,const Rights& cutoff,const Menu& fused){
        N a=count(cutoff);
        check(a>=shared.count&&a<=fused.count,"bad prior-budget count");
        previous<<stage<<'\t'<<panel<<'\t'<<shared.count<<'\t'<<size_of(cutoff)-size_of(shared.rights)
                <<'\t'<<a-shared.count<<'\t'<<a<<'\t'<<size_of(fused.rights)-size_of(cutoff)
                <<'\t'<<fused.count-a<<'\n';
    }
    void run(){
        Rights empty(p.head.size());empty[0]=1;
        check(count(empty)==old&&count(Rights(p.head.size(),1))==p.g.total,"unlicensed endpoints");
        std::ifstream draws(p.root+"draws.tsv");
        std::ifstream prior(p.root+"previous/draws.tsv");
        string row,prev;
        std::getline(draws,row);
        std::getline(prior,prev);
        check(row==prev,"previous header");
        p.buys<<"stream\tprobe\tright\n";
        vector<Rights> grants,common,sameDraws,original;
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
            check(bool(std::getline(prior,prev)),"missing prior stream");
            std::istringstream input(prev);
            U k,seed,arm,offset,limit;
            check((input>>k>>seed>>arm>>offset>>limit)&&k==stream&&limit>=matched
                  &&(arm?limit==fields[4]:limit<fields[4]),"prior length");
            original.emplace_back(empty);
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
                    if(offer.probe-fields[3]<limit)original.back()[right]=1;
                    if(offer.probe-fields[3]<matched)sameDraws.back()[right]=1;
                    p.buys<<stream<<'\t'<<offer.probe<<'\t'<<right<<'\n';
                }
            }
        }
        check(draws.eof()&&!std::getline(prior,prev)&&prior.eof()&&grants.size()==groups*3&&active==p.packets.size(),"stream count");
        p.counts<<"stage\tpanel\tarm\tstream\tprior_rights\toffered\tadded\trights\tprior\tgain\tcount\n";
        pairs<<"stage\tpanel\tshared_rights\tunion_rights\tshared_gain\tc_only\ty_only"
               "\trecombination\tunion_count\n";
        Menu base{empty,old};
        for(U i=0;i<groups;++i)base=add(base,0,i,1,i,grants[i]);
        control<<"stage\tpanel\tprior\tc_added\ty_added\tc_gain\ty_gain\tc_count\ty_count\n";
        previous<<"stage\tpanel\tprior\tadded\tgain\tcount\tfused_extra\tfused_gain\n";
        Rights pooled=base.rights;
        Menu complement=base,adaptive=base,shared=base;
        Rights shortC=base.rights,shortY=base.rights;
        for(U i=0;i<groups;++i){
            U k=groups+2*i;
            check(common[k]==common[k+1],"unmatched prefix rights");
            auto trunk=add(base,3,i,0,k,common[k]);
            auto a=add(base,1,i,0,k,grants[k]);
            auto b=add(base,1,i,1,k+1,grants[k+1]);
            compare(1,i,trunk,a,b);
            sensitivity(1,i,trunk,join_rights(base.rights,sameDraws[k],false),
                        join_rights(base.rights,sameDraws[k+1],false));
            replay(1,i,trunk,join_rights(base.rights,original[k],false),a);
            pooled=join_rights(pooled,original[k],false);
            shortC=join_rights(shortC,sameDraws[k],false);
            shortY=join_rights(shortY,sameDraws[k+1],false);
            if(!i){
                complement=std::move(a);adaptive=std::move(b);shared=std::move(trunk);
                continue;
            }
            shared=add(shared,4,i,0,k,common[k]);
            complement=add(complement,2,i,0,k,grants[k]);
            adaptive=add(adaptive,2,i,1,k+1,grants[k+1]);
            compare(2,i,shared,complement,adaptive);
            sensitivity(2,i,shared,shortC,shortY);
            replay(2,i,shared,pooled,complement);
        }
        p.prices<<"forward_scans\tproducts_per_scan\tstreams\tprobes\n"
                <<scans<<'\t'<<p.g.arcs.size()<<'\t'<<grants.size()<<'\t'<<total<<'\n';
        check(p.prices.flush()&&p.counts.flush()&&pairs.flush()&&p.buys.flush()&&control.flush()&&previous.flush(),"portfolio outputs");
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
        check(product.matches.back().inside==a.total&&b.total>a.total,"lost B30 language");
        std::cout<<'\n'<<std::flush;
    }else{
        Graph g;g.read(argv[2],N{argv[3]});
        Pricer p{g,argv[4]};p.read();
        Extension market{p,N{argv[1]}};
        market.run();
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
