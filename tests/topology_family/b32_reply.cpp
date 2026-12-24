// Fixed grant charts, immutable original doubles and independently priced
// controls. B32 follows the four adaptive first histories and branches
// separately at each paired second history's common 50k attempts.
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

namespace {
struct State32 {
    string name;
    Epoch epoch;
    Evaluated ref;
    Sparse paid;
};

struct Trial32 {
    const Flows& f;
    const Markets& list;
    Audit& ledger;
    Reports& log;
    string src;
    U serial{};

    void menus(State32& now,const State32* prior=nullptr){
        Charges direct{};
        Reuse fresh{},post{};
        auto& ref=now.ref;
        ref=evaluate(list,now.epoch,direct,fresh);
        ledger.costs(now.name,"unpaid","full",direct,fresh);
        if(prior){
            auto& earlier=prior->ref;
            log.compare(list,now.name,serial,prior->epoch,now.epoch,earlier,prior->paid,ref,now.paid);
            Workspace scratch;post.buffer=&scratch;
            for(U i=0;i<list.size();++i)
                ++post.reasons[reusable(earlier.values[i],ref.values[i],post)];
            post.buffer=nullptr;
        }else{
            now.paid.ids.resize(list.size());
            std::iota(now.paid.ids.begin(),now.paid.ids.end(),0u);
            now.paid.book=dense(ref);
            now.paid.compare(ref);
            prior_ledger(src,f.g,list,ref);
        }
        log.store(now.name,f.g,list,ref);
        audit(ledger,now.name,f.g,list,ref,prior?&prior->ref:nullptr,post);
        ++serial;
        ledger.flush();
    }
    State32 update(const State32& parent,const string& name,const vector<U>& grants){
        State32 target;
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
        menus(target,&parent);
        std::cout<<ledger.phase<<" "<<name<<" added "<<bought.grants<<" active "<<target.paid.ids.size()
                 <<"/"<<list.size()<<std::endl;
        return target;
    }
    // Buy only when both tied leads have an eligible continuation, committing
    // both offers at the jointly best pair. All choices use the carried book.
    void buy(const State32& source,const string& stage,bool optional=false){
        auto& b=source.paid.book;
        vector<U> grants;
        N total=0;
        for(U k:b.order)if(b.reserved[k]){
            auto& trial=b.actions[k]->trials.at(0);
            if(!trial.balanced())continue;
            U i=source.paid.ids[k];
            auto& m=list[i];
            auto [side,reply]=trial.winners.front();
            U lead=trial.lead[side];
            auto a=m.name(lead),z=m.name(reply);
            N price=joint(m,*b.values[k],lead,reply);
            log.basket<<stage<<'\t'<<i<<'\t'<<f.g.spans[m.m].label<<'\t'<<a.l<<'\t'<<a.u
                      <<'\t'<<z.l<<'\t'<<z.u<<'\t'<<price<<'\n';
            grants.insert(grants.end(),{a.l,a.u,z.l,z.u});
            total+=price;
            if(stage=="one")break;
        }
        if(optional&&grants.empty())return;
        check(!grants.empty()&&std::set<U>(grants.begin(),grants.end()).size()==grants.size(),"empty or overlapping purchase");
        auto target=update(source,stage,grants);
        auto gain=target.epoch.count.total-source.epoch.count.total;
        check(gain>=total&&(grants.size()!=4||gain==total),"paid price");
        if(stage=="joint"&&ledger.phase=="B32")buy(target,"follow",true);
    }
};

vector<U> paired(const Pricer& p,const string& current,U i){
    std::ifstream input(current+"draws.tsv");
    string row;
    std::getline(input,row);
    auto exact=[&](U n){
        U stream,seed,arm,offset,draws;
        check(bool(std::getline(input,row))&&bool(std::istringstream(row)>>stream>>seed>>arm>>offset>>draws)
              &&stream==n&&draws>50000,"short stream");
        return offset;
    };
    U first=4+2*i;
    for(U s=0;s<first;++s)exact(s);
    auto read=[&](U offset){
        vector<std::pair<U,Pair>> log;
        auto it=std::lower_bound(p.packets.begin(),p.packets.end(),offset,
                                 [](auto& d,U probe){return d.probe<probe;});
        for(;it!=p.packets.end()&&it->probe-offset<50000;++it)
            log.emplace_back(it->probe-offset,it->q);
        return log;
    };
    auto prefix=read(exact(first));
    check(prefix==read(exact(first+1)),"mismatched second prefix");
    std::set<U> rights;
    for(auto& d:prefix)for(U x:{d.second.l,d.second.u})if(x)rights.insert(x);
    return vector<U>(rights.begin(),rights.end());
}

void run32(const string& chart,const string& current,const N& before,const N& after,
           const string& scratch,const string& out){
    bool test=chart=="B32";
    check(test||chart=="B31","unknown chart");
    Audit ledger(chart,out);
    Reports log(out);
    auto tick=clock_ns();
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    g.reverse();
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Histories plan(p,current,!test);
    Small31 first(p,current);
    ledger.timing("start","setup","read",clock_ns()-tick);
    Parents noIndex(Graph{});
    Flows counts(p,noIndex);
    State32 start;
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
    Trial32 trial{counts,boards.menus[Live],ledger,log,current};
    trial.menus(start);
    std::cout<<chart<<" ready with "<<trial.list.size()<<" unpaid menus"<<std::endl;
    for(U s=0;s<4;++s){
        auto id=std::to_string(s);
        if(test||s==2)trial.update(start,s?"double"+id:"double",first.first[s]);
        auto it=first.rights[s].begin();
        if(test||!s)trial.update(start,"A"+id+"-8",vector<U>(it,it+8));
    }
    if(test)trial.buy(start,"one");
    trial.buy(start,"joint");
    vector<U> pool,all(p.head.size()-1);
    std::iota(all.begin(),all.end(),1u);
    for(U i=0;i<4;++i){
        auto common=test?paired(p,current,i):plan.shared[i];
        if(test){
            auto tag=std::to_string(i);
            auto first=trial.update(start,"F"+tag,plan.arms.streams[i]);
            auto both=trial.update(first,"S"+tag,common);
            trial.update(both,"C"+tag,plan.arms.streams[4+2*i]);
            trial.update(both,"Y"+tag,plan.arms.streams[5+2*i]);
        }
        pool.insert(pool.end(),common.begin(),common.end());
    }
    {
        auto base=trial.update(start,"base",plan.arms.base);
        auto common=trial.update(base,"S-all",pool);
        trial.update(common,"Y-all",plan.arms.extensions[9].second);
        auto c=trial.update(common,"C-all",plan.arms.extensions[4].second);
        if(test){
            trial.update(c,"repeat",plan.arms.extensions[4].second);
            trial.update(c,"union",all);
        }
    }
    if(!test)trial.update(start,"union",all);
}
}
int main(int argc,char** argv)try{
    check(argc==7,"B31|B32 INPUT/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/");
    run32(argv[1],argv[2],N(argv[3]),N(argv[4]),argv[5],argv[6]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
