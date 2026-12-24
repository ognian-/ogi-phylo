#pragma once
namespace {
struct State34 {
    string name;
    Epoch e;
    U bank{};
    Snapshot carry;
    Demand34 demand;
    Lane book;
    Evaluated ref;
};
struct Filter34 {
    Costs bill;
    std::vector<std::vector<U>> intact;
    Wide scans{},slots{},terms{},mid{},upper{},requests{},seen{},matched{},same{};
    Wide filtering{},targets{},price{},reserve{};
    bool cold{},reuse{};

    // Rebuild on every change in the permitted bank. In a fixed bank
    // permanent retirement requires grants only, never withdrawals.
    void prepare(const Markets& list,const Crossings& cross,const State34* prior,
                 State34& now,bool reset,Wide added){
        auto tick=clock_ns();
        cold=!prior||prior->bank!=now.bank||reset;
        reuse=prior&&!reset&&added<=8;
        Scan scan;
        scan.select(cold?Mode::Restart:Mode::Carry,list,cross,now.e,cold?nullptr:&prior->book,now.book,bill);
        filtering=clock_ns()-tick;
        tick=clock_ns();
        auto& m=now.demand.target;
        auto& ids=now.book.live.ids;
        intact.reserve(ids.size());
        for(U i:ids){
            auto& base=list[i];
            for(U j=base.begin;j<base.begin+base.width;++j)m[j]|=1;
            Rights enabled(base.total());
            auto& offers=intact.emplace_back();
            for(auto q:base.offers){
                ++scans;
                auto [l,u]=base.name(q);
                if(now.e.owned[l]||now.e.owned[u])continue;
                enabled[base.high(q)]=1;
                offers.push_back(q);
            }
            check(offers.size()>=2,"missed retirement");
            for(U r=base.nlower;r<base.total();++r)if(enabled[r]){
                ++slots;
                for(auto& q:base.slots[r].terms){m[q.x]|=2;++terms;}
            }
        }
        targets=clock_ns()-tick;
        for(auto q:m){mid+=bool(q&1);upper+=bool(q&2);requests+=bool(q);}
        // Separate structural control before either count pass.
        Scan test;Costs w{};Lane rebuilt;
        test.select(Mode::Restart,list,cross,now.e,nullptr,rebuilt,w);
        check(ids==rebuilt.live.ids&&now.book.core==rebuilt.core,"carried menu missed a permission");
    }

    void evaluate34(const Markets& list,const State34* prior,State34& now){
        auto tick=clock_ns();
        auto& lane=now.book;
        auto& ids=lane.live.ids;
        auto& book=lane.live.book;
        auto& current=now.e;
        std::swap(current.count,now.carry);
        auto& cost=bill.w.bill;
        auto& work=cost.w;
        U prev=0;
        auto empty=std::make_shared<Decision>();
        Prepared noneUsed;
        TestSpace scratch;
        Reuse probes{};
        book.values.reserve(ids.size());
        book.actions.reserve(ids.size());
        for(U k=0;k<ids.size();++k){
            U i=ids[k];
            auto& market=list[i];
            if(reuse){
                auto& earlier=prior->book.live;
                while(prev<earlier.ids.size()&&earlier.ids[prev]<i)++prev;
                if(prev<earlier.ids.size()&&earlier.ids[prev]==i){
                    ++seen;
                    auto& row=*earlier.book.values[prev];
                    if(row.offers==intact[k]){
                        ++matched;
                        // Both epochs requested every referenced coordinate.
                        bool equal=true;
                        auto& old=prior->carry;
                        auto& fresh=current.count;
                        for(U s=market.begin;s<market.begin+market.width;++s){
                            ++cost.checks;
                            if(old.in[s]!=fresh.in[s]||old.out[s]!=fresh.out[s]){
                                equal=false;break;
                            }
                        }
                        if(equal)for(U r=0;r<market.total()&&equal;++r)if(row.enabled[r]){
                            bool lower=r<market.nlower;
                            for(auto& q:market.slots[r].terms){
                                ++cost.probes;
                                check(lower||(prior->demand.valid[q.x]&&now.demand.valid[q.x]),"absent upper input");
                                if((lower?old.in[q.x]!=fresh.in[q.x]:old.out[q.x]!=fresh.out[q.x])||
                                   old.in[q.y]!=fresh.in[q.y]){
                                    equal=false;break;
                                }
                            }
                        }
                        if(equal){
                            ++same;
                            book.values.push_back(earlier.book.values[prev]);
                            book.actions.push_back(earlier.book.actions[prev]);
                            continue;
                        }
                    }
                }
            }
            auto t=std::make_shared<Table>(physical(market,current,work));
            auto n=work.cells;
            price30<Direct30>(market,*t,*t,noneUsed,i,scratch,work,probes);
            check(t->offers==intact[k],"different purchase terms");
            if(noTie(market,*t,work.cells-n,bill.w))book.actions.push_back(empty);
            else book.actions.push_back(std::make_shared<Decision>(choose(market,*t)));
            book.values.push_back(std::move(t));
        }
        price=clock_ns()-tick;
        tick=clock_ns();
        lane.live.reserve(list,id(current.owned.size()));
        for(U k:book.order)if(book.reserved[k]){
            auto& a=book.actions[k]->trials.front();
            if(!a.balanced())continue;
            U i=ids[k];
            auto [side,reply]=a.winners.front();
            auto lead=a.lead[side];
            lane.purchases.push_back({i,lead,reply,joint(list[i],*book.values[k],lead,reply)});
        }
        std::swap(current.count,now.carry);
        reserve=clock_ns()-tick;
    }
};

struct Banks34 {
    Markets first,wave;
    std::array<vector<U>,20> streams;
    vector<U> arrival,doubled;
    explicit Banks34(const Markets& all,const Pricer& p,const string& path,bool fresh):first(all),wave(all){
        std::ifstream input(path+"draws.tsv");
        string row;
        std::getline(input,row);
        std::array<U,21> at{};
        std::set<Pair> firstPairs,wavePairs;
        for(U j=0;j<20;++j){
            U serial,seed,arm,offset,draws;
            check(bool(std::getline(input,row))&&bool(std::istringstream(row)>>serial>>seed>>arm>>offset>>draws)
                  &&serial==j&&offset==at[j]&&draws>0,"draw order");
            at[j+1]=at[j]+draws;
        }
        check(!std::getline(input,row)&&input.eof(),"trailing streams");
        U k=0;
        Rights seen(p.head.size());
        for(auto& d:p.packets){
            while(d.probe>=at.at(k+1))++k;
            for(U x:{d.q.l,d.q.u})if(x){
                streams[k].push_back(x);
                if(!k&&!seen[x]&&arrival.size()<32){arrival.push_back(x);seen[x]=1;}
            }
            if(d.q.both()){
                if(!k){
                    firstPairs.insert(d.q);
                    if(doubled.empty())doubled={d.q.l,d.q.u};
                }
                if(k<(fresh?12:4))wavePairs.insert(d.q);
            }
        }
        check(doubled.size()==2&&arrival.size()==32,"short first draw");
        for(auto& v:streams){
            std::sort(v.begin(),v.end());
            v.erase(std::unique(v.begin(),v.end()),v.end());
        }
        auto trim=[](Markets& list,const std::set<Pair>& keep){
            for(auto& m:list)std::erase_if(m.offers,[&](U q){return !keep.contains(m.name(q));});
        };
        trim(first,firstPairs);trim(wave,wavePairs);
    }
};
}
