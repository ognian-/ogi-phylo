// Prospective d10 refresh comparison. Offer eligibility and the conflict
// graph depend only on grants. A launch writes its vector audit to stdout.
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
#include "b33_reply_study.hpp"

namespace {
struct Trial33 {
    const Flows& f;
    const Markets& list;
    const Crossings& cross;
    Audit& ledger;
    Study33& log;
    U serial{};
    const Lane* seed{};

    void menus(State33& now,const State33* prior=nullptr,Wide edges=0){
        Query33 query{list,cross,prior?&prior->epoch:nullptr,now.epoch,edges,
                      prior?&prior->full:nullptr,prior?&prior->buy:nullptr,seed};
        auto lock=log.commit(now.name,query);
        Charges direct{};
        Reuse fresh{},post{};
        auto& ref=now.ref;
        ref=evaluate(list,now.epoch,direct,fresh);
        ledger.costs(now.name,"unpaid","full",direct,fresh);
        log.compare(serial,query,now,lock);
        if(prior){
            auto& earlier=prior->ref;
            Workspace scratch;post.buffer=&scratch;
            for(U i=0;i<list.size();++i)
                ++post.reasons[reusable(earlier.values[i],ref.values[i],post)];
            post.buffer=nullptr;
        }else{
            seed=&now.buy;
        }
        log.store(now,f.g,list);
        audit(ledger,now.name,f.g,list,ref,prior?&prior->ref:nullptr,post);
        ++serial;
        ledger.flush();
    }
    State33 update(const State33& parent,const string& name,const vector<U>& grants){
        State33 target;
        target.name=name;
        auto& next=target.epoch;auto& old=parent.epoch;
        auto bought=f.activate(old,grants,next);
        check((bought.grants>0)==(name!="repeat")&&bought.edges>=bought.grants,"empty transition");
        ledger.timing(name,"counts","activate",bought.time);
        Work exact,scan;
        Snapshot full,diff;
        std::unique_ptr<Dirty> flags;
        for(U round:{0u,1u}){
            if((serial+round)%2){
                full=f.full(next,exact);ledger.count(name,"full",exact);
            }else{
                auto tick=clock_ns();
                flags=std::make_unique<Dirty>(f.g.nodes.size());
                diff=f.delta(old,next,bought,false,*flags,scan);
                scan.elapsed=clock_ns()-tick;
                ledger.count(name,"scan",scan);
            }
        }
        check(full.in==diff.in&&full.out==diff.out&&full.total==diff.total,"difference scan mismatch");
        check(bought.grants?full.total>old.count.total:full.total==old.count.total,"extension gain");
        Wide di=0,dout=0;
        for(U i=0;i<f.g.nodes.size();++i){
            bool a=old.count.in[i]!=full.in[i],b=old.count.out[i]!=full.out[i];
            check(a==flags->in[i]&&b==flags->out[i],"bad count mask");
            check(old.count.in[i]<=full.in[i]&&old.count.out[i]<=full.out[i],"nonmonotone state");
            di+=a;dout+=b;
            if(name=="union")
                check(full.in[i]==f.g.nodes[i].inside&&full.out[i]==f.g.nodes[i].outside,"native state");
        }
        next.count=bought.edges<=8?std::move(diff):std::move(full);
        ledger.flow<<name<<'\t'<<parent.name<<'\t'<<grants.size()<<'\t'<<bought.grants<<'\t'<<bought.edges
                   <<'\t'<<activeCount(next.owned)-1<<'\t'<<activeCount(next.active)<<'\t'<<di<<'\t'<<dout
                   <<'\t'<<old.count.total<<'\t'<<next.count.total<<'\n';
        menus(target,&parent,bought.edges);
        std::cerr<<ledger.phase<<" "<<name<<" added "<<bought.grants<<" active "<<target.full.live.ids.size()
                 <<"/"<<list.size()<<" priced for purchase "<<target.buy.live.ids.size()<<std::endl;
        return target;
    }
    // Decisions originate exclusively in the carried purchase-only branch.
    void buy(const State33& prior,const string& name){
        vector<U> grants;
        N total=0;
        for(auto& q:prior.buy.purchases){
            auto& m=list[q.id];
            auto a=m.name(q.a),b=m.name(q.b);
            log.record(log.basket,name,f.g,list,q);
            grants.insert(grants.end(),{a.l,a.u,b.l,b.u});
            total+=q.price;
            if(name=="one")break;
        }
        if(name=="follow"&&grants.empty())return;
        check(!grants.empty()&&std::set<U>(grants.begin(),grants.end()).size()==grants.size(),"overlapping purchase");
        auto target=update(prior,name,grants);
        auto gain=target.epoch.count.total-prior.epoch.count.total;
        check(gain>=total&&(grants.size()!=4||gain==total),"paid price");
        if(name=="joint")buy(target,"follow");
    }
};

struct Histories33 {
    std::array<vector<U>,20> streams;
    std::array<vector<U>,4> shared;
    explicit Histories33(const Pricer& p,const string& path){
        std::ifstream input(path+"draws.tsv");
        string row;
        std::getline(input,row);
        std::array<U,21> at{};
        std::array<vector<std::pair<U,Pair>>,20> prefix;
        for(U i=0;i<20;++i){
            U stream,seed,arm,offset,draws;
            check(bool(std::getline(input,row))&&bool(std::istringstream(row)>>stream>>seed>>arm>>offset>>draws)
                  &&stream==i&&offset==at[i]&&draws>50000&&arm==(i<4?1:i%4)&&seed==(i<4?i:4+(i-4)/4),
                  "wrong stream");
            at[i+1]=at[i]+draws;
        }
        check(!std::getline(input,row)&&input.eof(),"trailing draws");
        U k=0;
        for(auto& d:p.packets){
            while(d.probe>=at.at(k+1))++k;
            for(U x:{d.q.l,d.q.u})if(x)streams[k].push_back(x);
            if(k>=4&&d.probe-at[k]<50000)prefix[k].emplace_back(d.probe-at[k],d.q);
        }
        auto unique=[](vector<U>& list){
            std::sort(list.begin(),list.end());
            list.erase(std::unique(list.begin(),list.end()),list.end());
        };
        for(auto& list:streams)unique(list);
        for(U j=0;j<4;++j){
            U base=4+4*j;
            for(U a=1;a<4;++a)check(prefix[base]==prefix[base+a],"unpaired prefix");
            for(auto& d:prefix[base])for(U x:{d.second.l,d.second.u})if(x)shared[j].push_back(x);
            unique(shared[j]);
        }
    }
};

void run33(const string& current,const N& before,const N& after,const string& scratch,const string& out){
    Audit ledger("B33",out);
    Study33 log(out);
    auto tick=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Histories33 plan(p,current);
    Small31 first(p,current);
    ledger.timing("start","setup","read",clock_ns()-tick);
    Parents noIndex(Graph{});
    Flows counts(p,noIndex);
    State33 start;
    start.name="start";
    tick=clock_ns();
    start.epoch=counts.initial();
    ledger.timing("start","setup","project",clock_ns()-tick);
    check(start.epoch.count.total==before,"prior grammar");
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.epoch.active)<<"\t0\n";
    Catalogue boards{p,g,start.epoch};
    tick=clock_ns();
    boards.live();
    ledger.timing("start","setup","boards",clock_ns()-tick);
    auto& list=boards.menus[Live];
    tick=clock_ns();
    Crossings cross(list,id(p.head.size()));
    ledger.timing("start","setup","shared",clock_ns()-tick);
    Trial33 trial{counts,list,cross,ledger,log};
    trial.menus(start);
    std::cerr<<"B33 ready with "<<list.size()<<" unpaid menus and "<<cross.repeated<<" shared rights"<<std::endl;
    // Keep ownership transitions for the actual purchase branch first.
    // These are also checked in a separate physical replay.
    trial.buy(start,"one");
    trial.buy(start,"joint");
    for(U s=0;s<4;++s){
        auto name=std::to_string(s);
        trial.update(start,"double"+name,first.first[s]);
        auto it=first.rights[s].begin();
        for(U n:{1u,4u,8u,32u})trial.update(start,"A"+name+"-"+std::to_string(n),vector<U>(it,it+n));
    }
    const string arms="CYRF";
    auto append=[](vector<U>& v,const vector<U>& source){v.insert(v.end(),source.begin(),source.end());};
    vector<U> all(p.head.size()-1),base,shared;
    std::array<vector<U>,4> pooled;
    std::iota(all.begin(),all.end(),1u);
    for(U i=0;i<4;++i){
        auto tag=std::to_string(i);
        append(base,plan.streams[i]);append(shared,plan.shared[i]);
        auto first=trial.update(start,"I"+tag,plan.streams[i]);
        auto common=trial.update(first,"S"+tag,plan.shared[i]);
        for(U a=0;a<4;++a){
            auto& branch=plan.streams[4+4*i+a];
            append(pooled[a],branch);
            trial.update(common,arms[a]+tag,branch);
        }
    }
    auto initial=trial.update(start,"base",base);
    auto prefix=trial.update(initial,"S-all",shared);
    for(U a=1;a<4;++a)trial.update(prefix,arms[a]+string("-all"),pooled[a]);
    auto c=trial.update(prefix,"C-all",pooled[0]);
    trial.update(c,"repeat",pooled[0]);
    trial.update(c,"union",all);
    prior_ledger(current,g,list,start.ref);
}
}
#include "b33_reply_fixture.hpp"
int main(int argc,char** argv)try{
    if(argc==3&&string(argv[1])=="--fixture"){
        controls33(argv[2]);
        return 0;
    }
    check(argc==6,"INPUT/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/");
    run33(argv[1],N(argv[2]),N(argv[3]),argv[4],argv[5]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
