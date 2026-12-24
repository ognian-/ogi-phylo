// Research-only price replay. The accepted states belong to the successor
// grammar. Only its inventory changes within a comparison.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b29_reply_flow.hpp"
#include "b29_reply_menus.hpp"
#include "b29_reply_prices.hpp"
#include "b29_reply_audit.hpp"
#include "b30_reply_markets.hpp"
#include "b30_reply_engine.hpp"
#include "b30_reply_audit.hpp"
#include "b30_reply_joint.hpp"

namespace {
struct State30 {
    string name;
    Epoch epoch;
    std::array<Evaluated,Panels> prices;
    std::array<Prepared,Panels> saved;
};
struct Trial30 {
    const Flows& f;
    const Boards& all;
    Audit& ledger;
    Ledger30& log;
    Joint30& joint;
    string src;
    U serial{};
    void menus(State30& now,bool prepare,const State30* prior=nullptr){
        for(U j=0;j<Panels;++j){
            auto& list=all[j];
            auto& name=now.name;
            auto stage=auditName(j,name);
            auto panel=panelName(j);
            Charges direct{};
            Reuse fresh{},post{};
            auto& reference=now.prices[j];
            reference=evaluate(list,now.epoch,direct,fresh);
            ledger.costs(stage,labels[list.at(0).panel],"full",direct,fresh);
            if(prior){
                auto& earlier=prior->prices[j];
                auto& saved=prior->saved[j];
                post=log.benchmark(name,panel,list,now.epoch,earlier,reference,saved,serial+j);
                log.failures(name,panel,f.g,list,earlier,reference,saved);
            }else if(j==Live)prior_ledger(src,f.g,list,reference);
            audit(ledger,stage,f.g,list,reference,prior?&prior->prices[j]:nullptr,post);
            if(prepare)for(bool rows:{true,false})
                now.saved[j].build(list,reference,rows,log.index,name,panel);
            if(j==Cuts||j==Extra){
                if(prepare)joint.prepare(name,panel,reference,now.saved[j]);
                if(prior)joint.compare(name,panel,list,now.epoch,prior->prices[j],
                                       reference,prior->saved[j],serial+j);
            }
        }
        ++serial;
        ledger.flush();log.flush();
    }
    State30 update(const State30& parent,string name,const vector<U>& grants,bool prepare=false){
        State30 target;
        target.name=name;
        auto& next=target.epoch;
        auto& old=parent.epoch;
        auto bought=f.activate(old,grants,next);
        check(bought.grants&&bought.edges>=bought.grants,"empty transition");
        ledger.timing(name,"counts","activate",bought.time);
        Work exact;
        next.count=f.full(next,exact);
        ledger.count(name,"full",exact);
        check(next.count.total>old.count.total,"no extension gain");
        Wide di=0,dout=0;
        for(U i=0;i<f.g.nodes.size();++i){
            check(old.count.in[i]<=next.count.in[i]&&old.count.out[i]<=next.count.out[i],"nonmonotone state");
            di+=old.count.in[i]!=next.count.in[i];dout+=old.count.out[i]!=next.count.out[i];
        }
        if(name=="double"){
            Work scan;
            Wide tick=clock_ns();
            Dirty dirty(f.g.nodes.size());
            auto found=f.delta(old,next,bought,false,dirty,scan);
            scan.elapsed=clock_ns()-tick;
            check(found.in==next.count.in&&found.out==next.count.out&&found.total==next.count.total,
                  "sparse scan mismatch");
            for(U i=0;i<f.g.nodes.size();++i)
                check((old.count.in[i]!=found.in[i])==dirty.in[i]&&
                      (old.count.out[i]!=found.out[i])==dirty.out[i],"invalidation mismatch");
            ledger.count(name,"scan",scan);
        }
        ledger.flow<<name<<'\t'<<parent.name<<'\t'<<grants.size()<<'\t'<<bought.grants<<'\t'<<bought.edges
                   <<'\t'<<activeCount(next.owned)-1<<'\t'<<activeCount(next.active)<<'\t'<<di<<'\t'<<dout
                   <<'\t'<<old.count.total<<'\t'<<next.count.total<<'\n';
        menus(target,prepare,&parent);
        std::cout<<ledger.phase<<' '<<name<<" added "<<bought.grants<<" changed "<<di<<' '<<dout<<std::endl;
        return target;
    }
};

void run30(const string& chart,const string& prior,const string& current,
           const N& before,const N& after,const string& scratch,const string& out){
    bool test=chart=="B30";
    check(test||chart=="B29","unknown chart");
    Audit ledger(chart,out);
    Ledger30 log(out);
    Wide startTime=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Histories plan(p,current,test);
    ledger.timing("start","setup","read",clock_ns()-startTime);
    // B29's contiguous scan requires no reverse incidence storage.
    Parents noIndex(Graph{});
    Flows counts(p,noIndex);
    State30 start;
    start.name="start";
    startTime=clock_ns();
    start.epoch=counts.initial();
    ledger.timing("start","setup","project",clock_ns()-startTime);
    check(start.epoch.count.total==before,"prior grammar");
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.epoch.active)<<"\t0\n";
    Boards boards{{p,g,start.epoch},{}};
    startTime=clock_ns();
    boards.build(prior,log.catalog);
    ledger.timing("start","setup","boards",clock_ns()-startTime);
    Joint30 joint(out);
    Trial30 run{counts,boards,ledger,log,joint,current};
    run.menus(start,true);
    std::cout<<chart<<" ready with "<<boards.extra.size()<<" additional middles"<<std::endl;
    run.update(start,"double",plan.arms.first);
    {
        vector<U> everything(p.head.size()-1);
        std::iota(everything.begin(),everything.end(),1u);
        auto all=run.update(start,"union",everything);
        auto& s=all.epoch.count;
        check(s.total==after,"full grammar");
        for(U i=0;i<g.nodes.size();++i)
            check(s.in[i]==g.nodes[i].inside&&s.out[i]==g.nodes[i].outside,"native state");
    }
    auto base=run.update(start,"base",plan.arms.base,true);
    if(!test){
        run.update(base,"P0",plan.arms.streams[4]);
        run.update(base,"Y0",plan.arms.streams[5]);
        return;
    }
    vector<U> pool;
    for(U i=0;i<4;++i){
        auto name=std::to_string(i);
        auto& common=plan.shared[i];
        auto prefix=run.update(base,"S"+name,common,true);
        run.update(prefix,"C"+name,plan.arms.streams[4+2*i]);
        run.update(prefix,"Y"+name,plan.arms.streams[5+2*i]);
        pool.insert(pool.end(),common.begin(),common.end());
    }
    auto prefix=run.update(base,"S-all",pool,true);
    run.update(prefix,"C-all",plan.arms.extensions[4].second);
    run.update(prefix,"Y-all",plan.arms.extensions[9].second);
}
}

int main(int argc,char** argv)try{
    check(argc==8,"B29|B30 OLD/ NEW/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/");
    run30(argv[1],argv[2],argv[3],N(argv[4]),N(argv[5]),argv[6],argv[7]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
