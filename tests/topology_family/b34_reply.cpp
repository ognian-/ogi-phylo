// Exact d10 demand counts for paid and quoted menus. No production linkage.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b29_reply_flow.hpp"
#include "b29_reply_menus.hpp"
#include "b29_reply_prices.hpp"
#include "b29_reply_audit.hpp"
#include "b30_reply_markets.hpp"
#include "b30_reply_engine.hpp"
#include "b31_reply_menus.hpp"
#include "b31_reply_policy.hpp"
#include "b32_reply_engine.hpp"

#include "b33_reply_engine.hpp"
#include "b34_reply_counts.hpp"
#include "b34_reply_queries.hpp"
#include "b34_reply_study.hpp"

namespace {
struct Trial34 {
    const Flows& f;
    const Graph& g;
    const Markets& all;
    const Banks34& banks;
    const Crossings& cross;
    const Demand34& envelope;
    Audit& ledger;
    Ledger34& log;
    const N& before;
    U serial{};

    State34 query(const string& name,const State34* prior=nullptr,const vector<U>& grants={},
                  U bank=2,bool reset=false){
        State34 now;
        now.name=name;
        now.bank=bank;
        auto& current=now.e;
        auto& list=bank==2?all:bank==1?banks.wave:banks.first;
        auto tick=clock_ns();
        Receipt receipt;
        if(!prior||reset){
            current.owned.assign(f.p.head.size(),0);
            current.owned[0]=1;
            current.active.resize(g.arcs.size());
            for(U j=0;j<g.arcs.size();++j)current.active[j]=!f.p.tags[j];
            receipt.time=clock_ns()-tick;
        }else receipt=f.activate(prior->e,grants,current);
        auto part=[&](const string& method,Wide ns){ledger.timing(name,"local",method,ns);};
        part("activate",receipt.time);
        bool warm=prior&&!reset;
        bool same=warm&&!receipt.edges;
        U mode=warm&&receipt.edges<=8?(same?2:1):0;

        Filter34 filter;
        tick=clock_ns();
        now.demand=Demand34(g.nodes.size());
        auto init=clock_ns()-tick;
        filter.prepare(list,cross,prior,now,reset,receipt.edges);
        part("filter",filter.filtering);part("target",filter.targets+init);
        auto& demand=now.demand;
        demand.close(g,&current.active);
        part("mark",demand.elapsed);

        // Rotate the cut point in the list of complete counting methods.
        // The two direct outside passes share only their full inside pass.
        Source34 src;
        Snapshot scan,direct,diff,copy;
        Vector outer;
        auto& full=current.count;
        std::unique_ptr<Dirty> flags;
        for(U k=0;k<4;++k){
            Work w;
            switch((k+serial)%4){
                case 0:
                    full=f.full(current,w);
                    ledger.count(name,"full",w);
                    break;
                case 1:
                    if(!warm)break;
                    tick=clock_ns();
                    flags=std::make_unique<Dirty>(g.nodes.size());
                    scan=f.delta(prior->e,current,receipt,false,*flags,w);
                    w.elapsed=clock_ns()-tick;
                    ledger.count(name,"scan",w);
                    break;
                case 2:{
                    inside34(g,current.active,direct,w);
                    part("inside",w.elapsed);
                    Work bound=w;
                    for(U j:{0u,1u}){
                        if((serial+j)%2)
                            direct.out=outside34(g,current.active,direct.in,demand.valid,w);
                        else outer=outside34(g,current.active,direct.in,envelope.valid,bound);
                    }
                    ledger.count(name,"demand",w);
                    ledger.count(name,"envelope",bound);
                    break;
                }
                default:
                    if(!warm)break;
                    tick=clock_ns();
                    diff=restore34(g,prior->e.active,current.active,same,prior->carry,prior->demand.valid,demand.valid,w,src);
                    w.elapsed=clock_ns()-tick;
                    ledger.count(name,"restore",w);
            }
        }
        if(same){
            tick=clock_ns();copy=prior->e.count;part("dense_copy",clock_ns()-tick);
            check(copy.in==full.in&&copy.out==full.out&&copy.total==full.total,"grant-free count");
        }
        if(warm){
            check(scan.in==full.in&&scan.out==full.out&&scan.total==full.total,"dense difference");
            check(diff.in==direct.in&&diff.out==direct.out&&diff.total==direct.total,"restoration mismatch");
        }
        check(direct.in==full.in&&direct.total==full.total,"new inside mismatch");
        if(!prior||reset)check(before==full.total,"projection count");
        Wide di=0,dout=0;
        for(U i=0;i<g.nodes.size();++i){
            bool valid=demand.valid[i],superset=envelope.valid[i];
            check(!valid||superset,"static bound excluded demand");
            check(valid?direct.out[i]==full.out[i]:!direct.out[i],"wrong demanded outside");
            check(superset?outer[i]==full.out[i]:!outer[i],"wrong envelope outside");
            if(name=="union")
                check(full.in[i]==g.nodes[i].inside&&full.out[i]==g.nodes[i].outside,"native state");
            if(!prior)continue;
            auto& prev=prior->e.count;
            bool a=prev.in[i]!=full.in[i],b=prev.out[i]!=full.out[i];
            di+=a;dout+=b;
            if(warm){
                check(flags->in[i]==a&&flags->out[i]==b,"difference masks");
                check(prev.in[i]<=full.in[i]&&prev.out[i]<=full.out[i],"nonmonotone activation");
            }
            if(valid&&prior->demand.valid[i]){
                ++src.inherited;
                src.inheritedPositive+=prev.out[i]>0;
                src.unchanged+=!b;
            }else if(valid){
                ++src.restored;
                src.restoredPositive+=full.out[i]>0;
                src.revived+=prev.out[i]>0;
            }else if(prior->demand.valid[i]){
                ++src.dropped;
                src.lostPositive+=prev.out[i]>0;
            }
        }
        if(warm)check(src.inherited==src.copied,"wrong copied mask");
        now.carry=mode?std::move(diff):std::move(direct);
        ledger.flow<<name<<'\t'<<(prior?prior->name:"-")<<'\t'<<grants.size()<<'\t'<<receipt.grants
                   <<'\t'<<receipt.edges<<'\t'<<activeCount(current.owned)-1<<'\t'<<activeCount(current.active)
                   <<'\t'<<di<<'\t'<<dout<<'\t'<<(prior?prior->e.count.total:before)<<'\t'<<full.total<<'\n';

        filter.evaluate34(list,prior,now);
        part("price",filter.price);part("reserve",filter.reserve);
        Charges directPrice{};Reuse fresh{};
        now.ref=evaluate(list,current,directPrice,fresh);
        ledger.costs(name,"unpaid","full",directPrice,fresh);
        vector<Ticket> expected;
        for(U i:now.ref.order)if(now.ref.reserved[i]){
            auto& r=now.ref.actions[i]->trials.front();
            if(!r.balanced())continue;
            auto [side,b]=r.winners.front();
            auto a=r.lead[side];
            expected.push_back({i,a,b,recount(list[i],now.ref.values[i],a,b)});
        }
        now.book.compare(now.ref,expected,false);
        audit(ledger,name,g,list,now.ref,nullptr,fresh);
        log.log(now,filter,src,mode,reset);
        log.store(now,g,list);
        ledger.flush();
        std::cerr<<ledger.phase<<" "<<name<<" bank "<<bank<<" kept "<<now.book.live.ids.size()
                 <<" marks "<<activeCount(demand.valid)<<" restored "<<src.restored<<" buys "
                 <<expected.size()<<std::endl;
        ++serial;
        return now;
    }

    void equal(const State34& a,const State34& b){
        check(a.e.owned==b.e.owned&&a.e.count.in==b.e.count.in&&a.e.count.out==b.e.count.out&&
              a.demand.valid==b.demand.valid&&a.book.live.ids==b.book.live.ids&&
              a.book.purchases==b.book.purchases&&a.ref==b.ref,"same endpoint disagrees");
    }
    void purchases(const State34& prior,const string& name){
        vector<U> grants;
        N total=0;
        for(auto& q:prior.book.purchases){
            auto& m=all[q.id];
            auto a=m.name(q.a),b=m.name(q.b);
            log.record(log.basket,name,g,all,q);
            grants.insert(grants.end(),{a.l,a.u,b.l,b.u});
            total+=q.price;
            if(name=="one")break;
        }
        if(name=="follow"&&grants.empty())return;
        check(!grants.empty()&&std::set<U>(grants.begin(),grants.end()).size()==grants.size(),"overlapping purchase");
        auto target=query(name,&prior,grants);
        auto gain=target.e.count.total-prior.e.count.total;
        check(gain>=total&&(grants.size()!=4||gain==total),"paid price");
        if(name=="joint")purchases(target,"follow");
    }
};

void run34(bool fresh,const string& current,const N& before,const N& after,const string& scratch,const string& out){
    Audit ledger(fresh?"B34":"B33",out);
    Ledger34 log(out);
    witness34(out);
    auto tick=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    ledger.timing("start","setup","read",clock_ns()-tick);
    Parents noIndex(Graph{});
    Flows counts(p,noIndex);
    Epoch empty;
    Catalogue boards{p,g,empty};
    tick=clock_ns();
    boards.live();
    auto& all=boards.menus[Live];
    Crossings cross(all,id(p.head.size()));
    ledger.timing("start","setup","catalogue",clock_ns()-tick);
    tick=clock_ns();
    Banks34 plan(all,p,current,fresh);
    ledger.timing("start","setup","streams",clock_ns()-tick);
    Demand34 envelope;
    log.staticBound(g,all,envelope,ledger);
    Trial34 trial{counts,g,all,plan,cross,envelope,ledger,log,before};
    auto start=trial.query("start");
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.e.active)<<"\t0\n";
    if(fresh){
        trial.purchases(start,"one");
        trial.purchases(start,"joint");
        trial.query("double",&start,plan.doubled);
    }
    for(U n:{1u,8u,32u})if(fresh||n==8){
        trial.query("A"+std::to_string(n),&start,vector<U>(plan.arrival.begin(),plan.arrival.begin()+n));
    }
    {
        auto first=trial.query("hide",&start,{},0);
        {
            auto wave=trial.query("reveal",&first,{},1);
            trial.equal(trial.query("recover",&wave),start);
        }
        auto grant=trial.query("Y0",&start,plan.streams[0]);
        trial.equal(trial.query("expand",&first,plan.streams[0]),grant);
    }
    if(fresh){
        const string arms="YRX";
        for(U i=1;i<12;++i)
            trial.query(arms[i%3]+std::to_string(i/3),&start,plan.streams[i]);
        auto pooled=[&](U a,U stride){
            vector<U> names;
            for(U j=0;j<4;++j){
                auto& v=plan.streams[a+stride*j];
                names.insert(names.end(),v.begin(),v.end());
            }
            return names;
        };
        for(U j=0;j<3;++j){
            string first=arms.substr(j,1);
            auto base=trial.query(first+"-all",&start,pooled(j,3));
            for(U a=0;a<2;++a){
                auto second=pooled(12+a,2);
                auto pair=trial.query(first+arms[a]+"-all",&base,second);
                if(j==1&&a==1){
                    trial.equal(trial.query("repeat",&pair,second),pair);
                    vector<U> bank(p.head.size()-1);
                    std::iota(bank.begin(),bank.end(),1u);
                    auto complete=trial.query("union",&pair,bank);
                    trial.equal(trial.query("reset",&complete,{},2,true),start);
                }
            }
        }
    }
    prior_ledger(current,g,all,start.ref);
}
}
int main(int argc,char** argv)try{
    if(argc==3&&string(argv[1])=="--fixture"){witness34(argv[2]);return 0;}
    check(argc==7&&(string(argv[1])=="B33"||string(argv[1])=="B34"),"CHART INPUT/ OLD NEW SCRATCH/ OUT/");
    run34(string(argv[1])=="B34",argv[2],N(argv[3]),N(argv[4]),argv[5],argv[6]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
