// Fixed-chart d10 replay. A route is committed before the update is priced.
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

namespace {
struct State31 {
    string name;
    Epoch epoch;
    std::array<Evaluated,NPanels31> ref;
    std::array<Book31,NPanels31> booked;
};
struct Trial31 {
    const Flows& f;
    const Menus31& all;
    Audit& ledger;
    Study31& log;
    const Policy31& rules;
    string src;
    U serial{};
    void menus(State31& now,const State31* prior=nullptr,Wide edges=0){
        for(U j=0;j<NPanels31;++j){
            auto& list=all[j];
            auto& name=now.name;
            auto stage=audit31(j,name),panel=panel31(j);
            Charges direct{};
            Reuse fresh{},post{};
            auto& ref=now.ref[j];auto& paid=now.booked[j];
            ref=evaluate(list,now.epoch,direct,fresh);
            ledger.costs(stage,labels[list.at(0).panel],"full",direct,fresh);
            if(prior){
                auto& earlier=prior->ref[j];
                log.compare(name,panel,serial+j,list,now.epoch,prior->epoch,prior->booked[j],ref,
                            earlier,rules.choose(panel,edges),paid);
                Workspace scratch;post.buffer=&scratch;
                for(U i=0;i<list.size();++i)
                    ++post.reasons[reusable(earlier.values[i],ref.values[i],post)];
                post.buffer=nullptr;
            }else{
                for(auto& t:ref.values)paid.values.push_back(std::make_shared<Table>(t));
                paid.actions=ref.actions;paid.order=ref.order;paid.reserved=ref.reserved;
                if(j==Live)prior_ledger(src,f.g,list,ref);
            }
            audit(ledger,stage,f.g,list,ref,prior?&prior->ref[j]:nullptr,post);
        }
        ++serial;
        ledger.flush();
    }
    State31 update(const State31& parent,const string& name,const vector<U>& grants){
        State31 target;
        target.name=name;
        auto& next=target.epoch;auto& old=parent.epoch;
        auto bought=f.activate(old,grants,next);
        check(bought.grants&&bought.edges>=bought.grants,"empty transition");
        ledger.timing(name,"counts","activate",bought.time);
        auto route=[&](const string& panel){
            auto method=rules.choose(panel,bought.edges);
            log.routes<<name<<'\t'<<panel<<'\t'<<bought.edges<<'\t'<<method<<'\n';
            return method;
        };
        auto counts=route("counts");
        check(counts=="direct"||counts=="scan","unknown count method");
        for(U j=0;j<NPanels31;++j)route(panel31(j));
        check(bool(log.routes.flush()),"policy commitment");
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
        check(full.total>old.count.total,"no extension gain");
        Wide di=0,dout=0;
        for(U i=0;i<f.g.nodes.size();++i){
            bool a=old.count.in[i]!=full.in[i],b=old.count.out[i]!=full.out[i];
            check(a==flags->in[i]&&b==flags->out[i],"bad count mask");
            check(old.count.in[i]<=full.in[i]&&old.count.out[i]<=full.out[i],"nonmonotone state");
            di+=a;dout+=b;
        }
        next.count=counts=="direct"?std::move(full):std::move(diff);
        ledger.flow<<name<<'\t'<<parent.name<<'\t'<<grants.size()<<'\t'<<bought.grants<<'\t'<<bought.edges
                   <<'\t'<<activeCount(next.owned)-1<<'\t'<<activeCount(next.active)<<'\t'<<di<<'\t'<<dout
                   <<'\t'<<old.count.total<<'\t'<<next.count.total<<'\n';
        menus(target,&parent,bought.edges);
        std::cout<<ledger.phase<<" "<<name<<" added "<<bought.grants<<" changed "<<di<<" "<<dout<<std::endl;
        return target;
    }
};

void run31(const string& chart,const string& historical,const string& current,
           const N& before,const N& after,const string& scratch,const string& out,
           const string& development,const string& policy){
    bool test=chart=="B31";
    check(test||chart=="B30","unknown chart");
    Policy31 rules(test?policy:"");
    Audit ledger(chart,out);
    Study31 log(out);
    auto tick=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Histories plan(p,current,true);
    Small31 first(p,current);
    ledger.timing("start","setup","read",clock_ns()-tick);
    Parents noIndex(Graph{});
    Flows counts(p,noIndex);
    State31 start;
    start.name="start";
    tick=clock_ns();
    start.epoch=counts.initial();
    ledger.timing("start","setup","project",clock_ns()-tick);
    check(start.epoch.count.total==before,"prior grammar");
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.epoch.active)<<"\t0\n";
    Menus31 boards{{{p,g,start.epoch},{}},{}};
    tick=clock_ns();
    boards.build(historical,test?development:"",out);
    ledger.timing("start","setup","boards",clock_ns()-tick);
    Trial31 run{counts,boards,ledger,log,rules,current};
    run.menus(start);
    std::cout<<chart<<" ready with "<<boards.dense.size()<<" dense middles"<<std::endl;
    vector<U> lengths=test?vector<U>{1,8,64,512}:vector<U>{1,4,8,16,32,64,128,512,2048};
    for(U s=0;s<(test?4u:1u);++s){
        auto id=std::to_string(s);
        run.update(start,s?"double"+id:"double",first.first[s]);
        for(U n:lengths){
            auto it=first.rights[s].begin();
            run.update(start,"A"+id+"-"+std::to_string(n),vector<U>(it,it+n));
        }
    }
    {
        vector<U> all(p.head.size()-1);
        std::iota(all.begin(),all.end(),1u);
        auto endpoint=run.update(start,"union",all);
        auto& s=endpoint.epoch.count;
        check(s.total==after,"full grammar");
        for(U i=0;i<g.nodes.size();++i)
            check(s.in[i]==g.nodes[i].inside&&s.out[i]==g.nodes[i].outside,"native state");
    }
    auto base=run.update(start,"base",plan.arms.base);
    vector<U> pool;
    for(U i=0;i<(test?4u:1u);++i){
        auto name=std::to_string(i);
        auto& common=plan.shared[i];
        auto prefix=run.update(base,"S"+name,common);
        run.update(prefix,"C"+name,plan.arms.streams[4+2*i]);
        run.update(prefix,"Y"+name,plan.arms.streams[5+2*i]);
        pool.insert(pool.end(),common.begin(),common.end());
    }
    if(test){
        auto prefix=run.update(base,"S-all",pool);
        run.update(prefix,"C-all",plan.arms.extensions[4].second);
        run.update(prefix,"Y-all",plan.arms.extensions[9].second);
    }
}
}
int main(int argc,char** argv)try{
    check(argc==10,"B30|B31 HISTORICAL/ INPUT/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/ DEVELOPMENT/ POLICY");
    run31(argv[1],argv[2],argv[3],N(argv[4]),N(argv[5]),argv[6],argv[7],argv[8],argv[9]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
