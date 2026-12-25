// Fixed B34/B35 d10 charts. Reuse the B34 count, filter and native oracle.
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
struct Banks35 {
    Markets narrow,wave;
    std::array<vector<U>,4> first;
    vector<U> arrival;
    Banks35(const Markets& list,const Pricer& p,const string& path,bool fresh):narrow(list),wave(list){
        const U streams=fresh?32:20,half=fresh?16:12;
        std::ifstream draws(path+"draws.tsv");
        string row;
        std::getline(draws,row);
        vector<U> ends(streams+1);
        for(U j=0;j<streams;++j){
            U i,seed,arm,probe,size;
            check(bool(std::getline(draws,row))&&bool(std::istringstream(row)>>i>>seed>>arm>>probe>>size)&&
                  i==j&&probe==ends[j]&&size,"draw range");
            ends[j+1]=ends[j]+size;
        }
        check(!std::getline(draws,row)&&draws.eof(),"stream total");
        std::set<Pair> firstPairs,firstWave;
        Rights seen(p.head.size());
        U k=0;
        for(auto& d:p.packets){
            while(d.probe>=ends.at(k+1))++k;
            if(k>=half)break;
            if(k<4)for(U x:{d.q.l,d.q.u})if(x){
                first[k].push_back(x);
                if(!k&&!seen[x]&&arrival.size()<1024){arrival.push_back(x);seen[x]=1;}
            }
            if(d.q.both()){
                if(!k)firstPairs.insert(d.q);
                firstWave.insert(d.q);
            }
        }
        check(arrival.size()==1024,"short permission prefix");
        for(auto& stream:first){
            std::sort(stream.begin(),stream.end());
            stream.erase(std::unique(stream.begin(),stream.end()),stream.end());
        }
        auto restrict=[](Markets& stock,const std::set<Pair>& selected){
            for(auto& m:stock)std::erase_if(m.offers,[&](U q){return !selected.contains(m.name(q));});
        };
        restrict(narrow,firstPairs);restrict(wave,firstWave);
    }
};

vector<Ticket> order35(const Markets& list,const Evaluated& book){
    vector<Ticket> order;
    for(U i:book.order)if(book.reserved[i]){
        auto& r=book.actions[i]->trials.front();
        if(!r.balanced())continue;
        auto [side,b]=r.winners.front();
        U a=r.lead[side];
        order.push_back({i,a,b,recount(list[i],book.values[i],a,b)});
    }
    return order;
}

void close35(const Graph& g,const Rights& active,Demand34& d,Wide requests){
    if(requests){d.close(g,&active);return;}
    auto t=clock_ns();
    d.valid.assign(g.nodes.size(),0);
    d.elapsed=clock_ns()-t;
}
#include "b35_reply_windows.hpp"

struct Trial35 {
    const Flows& f;
    const Graph& g;
    const Markets& all;
    const Crossings& cross;
    const Demand34& envelope;
    Audit& ledger;
    Ledger34& log;
    Windows35& windows;
    const N& before;
    U serial{};

    State34 query(const string& name,const State34* prior,const vector<U>& grants,bool banks=false){
        State34 now;
        now.name=name;
        now.bank=2;
        auto& current=now.e;
        auto tick=clock_ns();
        Receipt receipt;
        if(!prior){
            current.owned.assign(f.p.head.size(),0);
            current.owned[0]=1;
            current.active.resize(g.arcs.size());
            for(U j=0;j<g.arcs.size();++j)current.active[j]=!f.p.tags[j];
            receipt.time=clock_ns()-tick;
        }else{
            receipt=f.activate(prior->e,grants,current);
            check(receipt.grants==grants.size()&&receipt.edges>0,"payment without a new right");
        }
        auto part=[&](const string& method,Wide ns){ledger.timing(name,"local",method,ns);};
        part("activate",receipt.time);
        U mode=prior&&receipt.edges<=256;
        Filter34 filter;
        tick=clock_ns();
        now.demand=Demand34(g.nodes.size());
        auto init=clock_ns()-tick;
        filter.prepare(all,cross,prior,now,false,receipt.edges);
        part("filter",filter.filtering);part("target",filter.targets+init);
        auto& demand=now.demand;
        close35(g,current.active,demand,filter.requests);
        part("mark",demand.elapsed);

        // Independent direct count, direct subset and restoration.
        // Rotate order, sharing only the direct inside pass with envelope.
        Source34 src;
        Snapshot direct,diff;
        Vector outer;
        auto& full=current.count;
        for(U k=0;k<3;++k){
            Work w;
            switch((k+serial)%3){
                case 0:
                    full=f.full(current,w);
                    ledger.count(name,"full",w);
                    break;
                case 1:{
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
                    if(!prior)break;
                    tick=clock_ns();
                    diff=restore34(g,prior->e.active,current.active,false,prior->carry,prior->demand.valid,demand.valid,w,src);
                    w.elapsed=clock_ns()-tick;
                    ledger.count(name,"restore",w);
            }
        }
        if(prior)check(diff.in==direct.in&&diff.out==direct.out&&diff.total==direct.total,"restoration mismatch");
        check(direct.in==full.in&&direct.total==full.total,"new inside mismatch");
        if(!prior)check(before==full.total,"starting count");
        Wide di=0,dout=0;
        for(U i=0;i<g.nodes.size();++i){
            bool valid=demand.valid[i],superset=envelope.valid[i];
            check(!valid||superset,"static bound excluded demand");
            check(valid?direct.out[i]==full.out[i]:!direct.out[i],"wrong demanded outside");
            check(superset?outer[i]==full.out[i]:!outer[i],"wrong envelope outside");
            if(!prior)continue;
            auto& prev=prior->e.count;
            bool a=prev.in[i]!=full.in[i],b=prev.out[i]!=full.out[i];
            di+=a;dout+=b;
            check(prev.in[i]<=full.in[i]&&prev.out[i]<=full.out[i],"nonmonotone activation");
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
        check(src.inherited==src.copied,"wrong copied mask");
        now.carry=mode?std::move(diff):std::move(direct);
        ledger.flow<<name<<'\t'<<(prior?prior->name:"-")<<'\t'<<grants.size()<<'\t'<<receipt.grants
                   <<'\t'<<receipt.edges<<'\t'<<activeCount(current.owned)-1<<'\t'<<activeCount(current.active)
                   <<'\t'<<di<<'\t'<<dout<<'\t'<<(prior?prior->e.count.total:before)<<'\t'<<full.total<<'\n';

        filter.evaluate34(all,prior,now);
        part("price",filter.price);part("reserve",filter.reserve);
        Charges directPrice{};Reuse fresh{};
        now.ref=evaluate(all,current,directPrice,fresh);
        ledger.costs(name,"unpaid","full",directPrice,fresh);
        auto expected=order35(all,now.ref);
        now.book.compare(now.ref,expected,false);
        audit(ledger,name,g,all,now.ref,nullptr,fresh);
        log.log(now,filter,src,mode,false);
        log.store(now,g,all);
        if(banks)windows.study(now,outer);
        ledger.flush();
        std::cerr<<ledger.phase<<" "<<name<<" new products "<<receipt.edges<<" marked "<<activeCount(demand.valid)
                 <<" buys "<<expected.size()<<std::endl;
        ++serial;
        return now;
    }

    void purchases(const State34& initial){
        const State34* previous=&initial;
        State34 paid;
        U round=0;
        while(!previous->book.purchases.empty()){
            string name="P"+std::to_string(++round);
            vector<U> grants;
            N total=0;
            for(auto& q:previous->book.purchases){
                auto& m=all[q.id];
                auto a=m.name(q.a),b=m.name(q.b);
                log.record(log.basket,name,g,all,q);
                grants.insert(grants.end(),{a.l,a.u,b.l,b.u});
                total+=q.price;
            }
            check(total>0&&std::set<U>(grants.begin(),grants.end()).size()==grants.size(),"overlapping purchase");
            auto target=query(name,previous,grants,round==1);
            N gain=target.e.count.total-previous->e.count.total;
            check(gain>=total&&(grants.size()!=4||gain==total),"paid price");
            paid=std::move(target);
            previous=&paid;
        }
        for(U i:previous->ref.order)if(previous->ref.reserved[i])
            check(!previous->ref.actions[i]->trials.front().balanced(),"incomplete payment sequence");
    }
};

void run35(bool fresh,const string& current,const N& before,const N& after,const string& scratch,const string& out){
    Audit ledger(fresh?"B35":"B34",out);
    Ledger34 log(out);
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
    Banks35 plan(all,p,current,fresh);
    ledger.timing("start","setup","streams",clock_ns()-tick);
    Demand34 envelope;
    log.staticBound(g,all,envelope,ledger);
    Windows35 windows(g,all,plan,cross,envelope,log,out);
    Trial35 trial{counts,g,all,cross,envelope,ledger,log,windows,before};
    auto start=trial.query("start",nullptr,{},true);
    ledger.build<<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<p.places.size()<<'\t'<<p.head.size()-1<<'\t'
                <<activeCount(start.e.active)<<"\t0\n";
    prior_ledger(current,g,all,start.ref);
    trial.purchases(start);
    if(fresh){
        for(U n:{1u,4u,8u,16u,32u,64u,128u,256u,512u,1024u})
            trial.query("A"+std::to_string(n),&start,vector<U>(plan.arrival.begin(),plan.arrival.begin()+n));
        std::array<string,4> names={"D1","D3","D6","D9"};
        for(U k=0;k<4;++k)trial.query(names[k],&start,plan.first[k],!k);
    }
}
}
int main(int argc,char** argv)try{
    check(argc==7&&(string(argv[1])=="B34"||string(argv[1])=="B35"),"CHART INPUT/ OLD NEW SCRATCH/ OUT/");
    run35(string(argv[1])=="B35",argv[2],N(argv[3]),N(argv[4]),argv[5],argv[6]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
