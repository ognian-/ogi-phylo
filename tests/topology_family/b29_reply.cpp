// Research-only B29 price refresh. Compare old and new counts on exactly
// the same verified supergrammar, without rebuilding that grammar.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b29_reply_flow.hpp"
#include "b29_reply_menus.hpp"
#include "b29_reply_prices.hpp"
#include "b29_reply_audit.hpp"

namespace {
struct State {
    Epoch epoch;
    std::array<Evaluated,PanelCount> panels;
};
struct Controller {
    const Flows& f;
    const Catalogue& all;
    Audit& log;
    string src;
    void menus(State& state,const string& name,const State* prior=nullptr,const Dirty* delta=nullptr)const{
        for(U j=0;j<PanelCount;++j){
            auto& list=all.menus[j];
            Charges full{},cache{};
            Reuse direct{},scale{};
            auto& reference=state.panels[j];
            reference=evaluate(list,state.epoch,full,direct);
            log.costs(name,labels[j],"full",full,direct);
            if(prior){
                auto& earlier=prior->panels[j];
                auto updated=evaluate(list,state.epoch,cache,scale,&earlier,delta);
                check(reference==updated,"incremental table, tie set, order or reservation differs");
                log.costs(name,labels[j],"refresh",cache,scale);
            }else if(j==Live)prior_ledger(src,f.g,list,reference);
            audit(log,name,f.g,list,reference,prior?&prior->panels[j]:nullptr,scale);
        }
    }
    State update(const State& prior,string from,string name,const vector<U>& grants,bool indexed=false)const{
        State target;
        auto& next=target.epoch;
        auto& old=prior.epoch;
        auto batch=f.activate(old,grants,next);
        check(batch.grants>0&&batch.edges>=batch.grants,"empty transition");
        log.timing(name,"counts","activate",batch.time);
        Work exact,scan;
        next.count=f.full(next,exact);
        log.count(name,"full",exact);
        Dirty delta(0);
        for(bool index:{false,true}){
            if(index&&!indexed)continue;
            Work meter;
            Wide begin=clock_ns();
            Dirty changed(f.g.nodes.size());
            auto found=f.delta(old,next,batch,index,changed,meter);
            meter.elapsed=clock_ns()-begin; // includes flags and temporary vector destruction
            check(found.in==next.count.in&&found.out==next.count.out&&found.total==next.count.total,
                  "count vector mismatch");
            for(U i=0;i<f.g.nodes.size();++i)
                check((old.count.in[i]!=found.in[i])==changed.in[i]&&
                      (old.count.out[i]!=found.out[i])==changed.out[i],"wrong invalidation");
            if(index)check(changed.in==delta.in&&changed.out==delta.out,"inconsistent delta frontier");
            else {delta=std::move(changed);scan=meter;}
            log.count(name,index?"indexed":"scan",meter);
        }
        check(next.count.total>old.count.total,"no new trees");
        log.flow<<name<<'\t'<<from<<'\t'<<grants.size()<<'\t'<<batch.grants<<'\t'<<batch.edges<<'\t'
                <<activeCount(next.owned)-1<<'\t'<<activeCount(next.active)<<'\t'<<activeCount(delta.in)
                <<'\t'<<activeCount(delta.out)<<'\t'<<old.count.total<<'\t'<<next.count.total<<'\n';
        menus(target,name,&prior,&delta);
        log.flush();
        std::cout<<log.phase<<' '<<name<<" grants "<<batch.grants<<" changed "<<activeCount(delta.in)
                 <<' '<<activeCount(delta.out)<<" full/scan ns "<<exact.elapsed<<' '<<scan.elapsed<<std::endl;
        return target;
    }
};
void run(string phase,string previous,string current,const N& before,const N& after,string scratch,string out){
    check(phase=="B28"||phase=="B29","unknown phase");
    Audit ledger(phase,out);
    Wide then=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Plan plan(p,current,phase=="B29");
    ledger.timing("start","setup","read",clock_ns()-then);
    Parents reverse(g);
    ledger.timing("start","setup","index",reverse.elapsed);
    Flows flows(p,reverse);
    State start;
    then=clock_ns();
    start.epoch=flows.initial();
    ledger.timing("start","setup","project",clock_ns()-then);
    check(start.epoch.count.total==before,"prior chart count");
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.epoch.active)<<'\t'<<reverse.bytes<<'\n';
    Catalogue catalogue{p,g,start.epoch};
    catalogue.build(previous);
    for(U j=0;j<PanelCount;++j)ledger.timing("start","setup",labels[j],catalogue.elapsed[j]);
    Controller test{flows,catalogue,ledger,current};
    test.menus(start,"start");
    ledger.flush();
    std::cout<<phase<<" projected "<<before<<" restored native selection"<<std::endl;
    test.update(start,"start","double",plan.first,true);
    test.update(start,"start","128",plan.small,true);
    test.update(start,"start","2048",plan.medium);
    vector<U> everything(p.head.size()-1);
    std::iota(everything.begin(),everything.end(),1u);
    {
        auto final=test.update(start,"start","union",everything);
        auto& result=final.epoch.count;
        check(result.total==after,"full construction");
        for(U i=0;i<g.nodes.size();++i)
            check(result.in[i]==g.nodes[i].inside&&result.out[i]==g.nodes[i].outside,"native state");
    }
    auto base=test.update(start,"start","base",plan.base,true);
    for(auto& [label,grants]:plan.extensions)test.update(base,"base",label,grants);
}
}

int main(int argc,char** argv)try{
    check(argc==8,"B28|B29 OLD/ NEW/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/");
    run(argv[1],argv[2],argv[3],N(argv[4]),N(argv[5]),argv[6],argv[7]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
