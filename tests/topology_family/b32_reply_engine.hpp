#pragma once
namespace {
enum Route { FullProof, FullGuard, Direct, Proof, Guard, Screen, Routes };
constexpr const char* route[]={"all-proof","all-guard","direct","proof","guard","screen"};
struct Work32 {
    Bill31 bill;
    Wide scans{},flat{},negative{},compares{};
    bool operator==(const Work32&)const=default;
};
struct Times {Wide filter{},local{},reserve{},dispose{};};

// Compact books use the original market and cell IDs throughout. The only
// new IDs are dense row numbers in a particular live book.
struct Sparse {
    vector<U> ids;
    Book31 book;
    void compare(const Evaluated& ref)const{
        U k=0;
        vector<U> ranks;
        for(U i=0;i<ref.values.size();++i){
            if(!ref.values[i].live()){
                check(*ref.actions[i]==Decision{}&&!ref.reserved[i],"action on dropped row");
                continue;
            }
            check(ids.at(k)==i&&ref.values[i]==*book.values.at(k)&&
                  *ref.actions[i]==*book.actions.at(k)&&ref.reserved[i]==book.reserved.at(k),
                  "wrong current prices, offers, winners or reservation");
            ++k;
        }
        for(U x:book.order)ranks.push_back(ids.at(x));
        check(k==ids.size()&&k==book.values.size()&&k==book.actions.size()&&
              k==book.reserved.size()&&ranks==ref.order,"compact ordering");
    }
    void reserve(const Markets& list,U rights){
        auto& b=book;
        auto& order=b.order;
        for(U i=0;i<ids.size();++i)if(!b.actions[i]->trials.empty())order.push_back(i);
        auto price=[&](U i)->const N&{return b.values[i]->price[b.actions[i]->trials.front().lead[0]];};
        std::sort(order.begin(),order.end(),[&](U a,U b){
            return price(a)!=price(b)?price(a)>price(b):list[ids[a]].m<list[ids[b]].m;
        });
        b.reserved.assign(ids.size(),0);
        if(order.empty())return;
        Rights busy(rights);
        for(U i:order){
            auto& m=list[ids[i]];
            auto& enabled=b.values[i]->enabled;
            bool free=true;
            for(U r=0;r<m.total();++r)if(enabled[r]&&busy[m.slots[r].name])free=false;
            if(free){
                b.reserved[i]=1;
                for(U r=0;r<m.total();++r)if(enabled[r])busy[m.slots[r].name]=1;
            }
        }
    }
};

Book31 dense(const Evaluated& t){
    Book31 b;
    for(auto& row:t.values)b.values.push_back(std::make_shared<Table>(row));
    b.actions=t.actions;b.order=t.order;b.reserved=t.reserved;
    return b;
}

bool noTie(const Market& m,const Table& t,Wide cells,Work32& cost){
    // Crossing is defined only inside the current enabled rectangle.
    if(cells==t.offers.size()){++cost.flat;return true;}
    if(t.offers.size()>8||m.cells()>64)return false;
    for(U q=0;q<m.cells();++q){
        if(!t.contact[q]||std::binary_search(t.offers.begin(),t.offers.end(),q))continue;
        for(U offer:t.offers){
            ++cost.compares;
            if(t.price[q]==t.price[offer])return false;
        }
    }
    ++cost.negative;
    return true;
}

template<Route path>
Sparse refresh(const Markets& list,const Epoch& parent,const Epoch& now,const Sparse& old,
               Work32& cost,Times& time){
    auto tick=clock_ns();
    Sparse result;
    vector<U> back;
    // Scan the parent's live book only. Check both names even when a
    // right appears elsewhere in the opposite role. Two survivors suffice.
    for(U k=0;k<old.ids.size();++k){
        U i=old.ids[k],left=2;
        for(U q:old.book.values[k]->offers){
            ++cost.scans;
            auto [l,u]=list[i].name(q);
            if(!now.owned[l]&&!now.owned[u]&&!--left){
                result.ids.push_back(i);
                back.push_back(k);
                break;
            }
        }
    }
    auto end=clock_ns();
    time.filter=end-tick;
    auto& out=result.book;
    out.values.reserve(back.size());out.actions.reserve(back.size());
    auto& counter=cost.bill;
    auto& w=counter.w;
    TestSpace scratch;
    Prepared noIndex;
    Reuse decision{};
    decision.buffer=&scratch.scratch;
    auto empty=std::make_shared<Decision>();
    for(U r=0;r<back.size();++r){
        U k=back[r],i=result.ids[r];
        auto& m=list[i];auto& prior=*old.book.values[k];
        if constexpr(path==Guard){
            if(identity31(m,parent,now,prior,counter)){
                out.values.push_back(old.book.values[k]);
                out.actions.push_back(old.book.actions[k]);
                ++counter.unchanged;
                Wide n=std::count(prior.enabled.begin(),prior.enabled.begin()+m.nlower,1);
                counter.saved+=n*std::count(prior.enabled.begin()+m.nlower,prior.enabled.end(),1);
                ++w.reasons[Unchanged];
                continue;
            }
        }
        auto t=std::make_shared<Table>(physical(m,now,w));
        check(t->live(),"bad retirement");
        constexpr Method30 mode=path==Guard||path==Proof?Proof30:Direct30;
        Wide start=w.cells;
        Reason why=price30<mode>(m,prior,*t,noIndex,i,scratch,w,decision);
        ++w.reasons[why];
        if(why==Unchanged||why==Scale)out.actions.push_back(old.book.actions[k]);
        else if(path==Screen&&noTie(m,*t,w.cells-start,cost))out.actions.push_back(empty);
        else out.actions.push_back(std::make_shared<Decision>(choose(m,*t)));
        out.values.push_back(std::move(t));
    }
    w.ratios=decision.tests;
    tick=clock_ns();
    time.local=tick-end;
    result.reserve(list,id(now.owned.size()));
    time.reserve=clock_ns()-tick;
    return result;
}
constexpr auto compact=std::array{refresh<Direct>,refresh<Proof>,refresh<Guard>,refresh<Screen>};

struct Reports {
    std::ofstream methods,trials,vectors,basket;
    explicit Reports(const string& out):methods(out+"methods.tsv"),trials(out+"trials.tsv"),
        vectors(out+"vectors.tsv"),basket(out+"basket.tsv"){
        methods<<"stage\tmethod\tscans\tterms\tsingles\tdots\theld\theld_cells\tvacant_held\tpaid_checks"
                 "\trole_probes\tstate_tests\tprice_tests\tflat\tnegative\tcomparisons"
                 "\tunchanged\tscaled\trefresh\tmenu_change\tvacant\n";
        trials<<"stage\tround\tposition\tmethod\tfilter_ns\tlive_ns\treserve_ns\tother_ns\tdispose_ns\n";
        vectors<<"stage\tmarket\tmiddle\tinside\toutside\tlower\tupper\n";
        basket<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
    }
    void store(const string& stage,const Graph& g,const Markets& list,const Evaluated& direct){
        auto mass=[&](const Vector& v,U from,U k){
            for(U i=from;i<from+k;++i){
                if(i!=from)vectors<<',';
                vectors<<v[i];
            }
        };
        for(U i=0;i<list.size();++i){
            auto& t=direct.values[i];
            if(!t.live())continue;
            auto& m=list[i];
            vectors<<stage<<'\t'<<i<<'\t'<<g.spans[m.m].label<<'\t';
            mass(t.in,0,m.width);vectors<<'\t';mass(t.out,0,m.width);
            for(U r=0;r<m.total();++r){
                if(!r||r==m.nlower)vectors<<'\t';
                if(t.enabled[r]){
                    vectors<<m.slots[r].name<<':';
                    mass(t.mass,r*m.width,m.width);
                    vectors<<'|';
                }
            }
            vectors<<'\n';
        }
        check(bool(vectors.flush()),"vector output");
    }
    void compare(const Markets& list,const string& name,U shift,const Epoch& prior,const Epoch& now,
                 const Evaluated& before,const Sparse& old,const Evaluated& ref,Sparse& answer){
        auto full=dense(before);
        Work32 paid{};
        Times none{};
        answer=refresh<Screen>(list,prior,now,old,paid,none);
        answer.compare(ref);
        std::array<Work32,Routes> base{};
        for(U r=0;r<Routes;++r)for(U p=0;p<Routes;++p){
            U k=(p+r+shift)%Routes;
            Work32 w{};
            Times t{};
            auto start=clock_ns();
            Wide other{};
            if(k<Direct){
                U method=k==FullProof?Proof31:Guard31;
                auto query=queryMethods31[method](list,now,prior,full,w.bill);
                other=clock_ns()-start;
                query.compare(ref);start=clock_ns();
                query=Book31{};
                t.dispose=clock_ns()-start;
            }else{
                auto query=compact[k-Direct](list,prior,now,old,w,t);
                other=clock_ns()-start-t.filter-t.local-t.reserve;
                query.compare(ref);start=clock_ns();
                query=Sparse{};
                t.dispose=clock_ns()-start;
            }
            if(!r)base[k]=w;
            else check(w==base[k],"unstable method");
            trials<<name<<'\t'<<r<<'\t'<<p<<'\t'<<route[k]<<'\t'<<t.filter<<'\t'<<t.local<<'\t'
                  <<t.reserve<<'\t'<<other<<'\t'<<t.dispose<<'\n';
        }
        check(base[Screen]==paid,"changed selected effort");
        for(U k=0;k<Routes;++k){
            auto& h=base[k];auto& c=h.bill;auto& w=c.w;
            check(w.cells==w.dots&&w.cells+c.saved==base[Direct].bill.w.cells,"lost price");
            methods<<name<<'\t'<<route[k];
            for(auto v:{h.scans,w.terms,w.singles,w.dots,c.unchanged,c.saved,c.empty,c.checks,c.probes,
                        w.factors,w.ratios,h.flat,h.negative,h.compares})methods<<'\t'<<v;
            for(auto v:w.reasons)methods<<'\t'<<v;
            methods<<'\n';
        }
        check(bool(trials.flush()&&methods.flush()&&basket.flush()),"trial output");
    }
};
}
