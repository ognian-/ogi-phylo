#pragma once
namespace {
enum class Mode : U {Guard, Screen, Size, Probe, Static, Restart, Carry, BuyProbe};
constexpr U methods=8;
constexpr const char* labels33[]{"guard","screen","size","probe","static","restart","carry","buy-probe"};
constexpr bool purchase(Mode mode){return mode>=Mode::Static;}

struct Costs {
    Work32 w;
    Wide sample{},same{},stateTests{},input{},eligible{},retained{},candidates{},conflict{},probes{},
         degreeTests{},cached{},collisions{},components{},tied{},admitted{},balanced{};
    bool guard{};
    bool operator==(const Costs&)const=default;
};
struct Times33 {Wide route{},filter{},local{},reserve{},other{},dispose{};};
struct Ticket {
    U id,a,b;
    N price;
    bool operator==(const Ticket&)const=default;
};
struct Lane {
    Sparse live;
    Rights core; // structural eligibility, before closing under shared names
    vector<Ticket> purchases;
    void compare(const Evaluated& ref,const vector<Ticket>& expected,bool complete)const{
        check(purchases==expected,"lost or reordered joint purchase");
        if(complete){
            live.compare(ref);
            return;
        }
        auto& b=live.book;
        U k=0;
        for(U i:live.ids){
            check(ref.values[i].live()&&ref.values[i]==*b.values[k]&&
                  *ref.actions[i]==*b.actions[k]&&ref.reserved[i]==b.reserved[k],"wrong partial quote");
            ++k;
        }
        vector<U> filtered;
        for(U i:ref.order)if(std::binary_search(live.ids.begin(),live.ids.end(),i))filtered.push_back(i);
        check(b.order.size()==filtered.size(),"wrong partial order");
        for(k=0;k<filtered.size();++k)check(live.ids[b.order[k]]==filtered[k],"changed rank");
    }
};

// Only repeated names can connect menus. A synonym in the opposite role
// is the same named right, even when it occurs at a different middle.
struct Crossings {
    vector<vector<std::pair<U,U>>> links;
    U repeated{};
    Wide occurrences{},setup{};
    Crossings(const Markets& list,U n){
        auto start=clock_ns();
        vector<U> count(n),where(n);
        links.resize(list.size());
        for(auto& m:list)for(auto& r:m.slots)++count.at(r.name);
        for(U i=0;i<list.size();++i)for(U r=0;r<list[i].total();++r){
            U name=list[i].slots[r].name;
            if(count[name]<2)continue;
            if(!where[name])where[name]=++repeated;
            links[i].emplace_back(r,where[name]-1);
            ++occurrences;
        }
        setup=clock_ns()-start;
    }
};
struct Components {
    vector<U> parent,first;
    Components(U n,U repeated):parent(n),first(repeated,none){
        std::iota(parent.begin(),parent.end(),0u);
    }
    U find(U i){
        while(parent[i]!=i){parent[i]=parent[parent[i]];i=parent[i];}
        return i;
    }
    void add(U i,U slot,Costs& w){
        U& previous=first[slot];
        if(previous==none)previous=i;
        else{
            ++w.collisions;
            parent[find(previous)]=find(i);
        }
    }
};

// A missing cell has a legal continuation exactly if an intact offer lies
// off its row and column. Its incident row/column offers serve as the
// intact lead and the other continuation. The two incidence sets do not
// intersect. Contact support and price equality are checked later.
bool shape(const Market& m,const vector<U>& degrees,U intact,Costs& w){
    if(intact<3)return false;
    for(U l=0;l<m.nlower;++l)if(degrees[l])
        for(U u=m.nlower;u<m.total();++u)if(degrees[u]){
            ++w.degreeTests;
            if(degrees[l]+degrees[u]>=intact)continue;
            U q=m.cell(l,u);
            // Both names survive. Their pair was never intact if absent now.
            if(!std::binary_search(m.offers.begin(),m.offers.end(),q))return true;
        }
    return false;
}

struct Scan {
    vector<U> back;
    void select(Mode mode,const Markets& list,const Crossings& cross,const Epoch& e,
                const Lane* old,Lane& now,Costs& w){
        const bool prune=purchase(mode)&&(mode!=Mode::Static||!old);
        const U input=id(old?old->live.ids.size():list.size());
        w.input=input;
        auto& ids=now.live.ids;
        Components group(prune?input:0,prune?cross.repeated:0);
        vector<U> degrees;
        for(U k=0;k<input;++k){
            U i=old?old->live.ids[k]:k;
            const auto& m=list[i];
            const auto& offers=old?old->live.book.values[k]->offers:m.offers;
            if(prune)degrees.assign(m.total(),0);
            U left=0;
            for(U q:offers){
                ++w.w.scans;
                auto [l,u]=m.name(q);
                if(e.owned[l]||e.owned[u])continue;
                ++left;
                if(prune){
                    ++degrees[m.low(q)];++degrees[m.high(q)];
                }else if(left==2)break;
            }
            if(left<2)continue;
            U row=id(ids.size());
            ids.push_back(i);back.push_back(k);
            if(!prune)continue;
            bool valid;
            if(old&&left==offers.size()){
                ++w.cached;
                valid=old->core[k];
            }else valid=shape(m,degrees,left,w);
            now.core.push_back(valid);
            w.candidates+=valid;
            for(auto [r,shared]:cross.links[i]){
                ++w.probes;
                if(degrees[r])group.add(row,shared,w);
            }
        }
        w.eligible=ids.size();
        if(prune){
            Rights retain(ids.size());
            for(U i=0;i<ids.size();++i){
                U root=group.find(i);
                w.components+=root==i;
                retain[root]|=now.core[i];
            }
            U n=0;
            for(U i=0;i<ids.size();++i)if(retain[group.find(i)]){
                ids[n]=ids[i];back[n]=back[i];now.core[n]=now.core[i];++n;
            }
            ids.resize(n);back.resize(n);now.core.resize(n);
            w.conflict=n-w.candidates;
        }
        w.retained=ids.size();
    }
};

// This is a cost prediction, never an identity certificate. It samples
// only paid middle totals known before either book is priced.
void schedule(Mode mode,Wide edges,const Markets& list,const Lane* old,
              const Epoch* prior,const Epoch& now,Costs& w){
    if(!old||old->live.ids.empty())return;
    if(mode==Mode::Guard)w.guard=true;
    if(mode==Mode::Size)w.guard=edges<=4;
    if((mode!=Mode::Probe&&mode!=Mode::BuyProbe)||edges>64)return;
    const auto& ids=old->live.ids;
    w.sample=std::min<Wide>(ids.size(),64);
    for(Wide j=0;j<w.sample;++j){
        auto& m=list[ids[j*ids.size()/w.sample]];
        bool same=true;
        for(U s=m.begin;s<m.begin+m.width;++s){
            ++w.stateTests;
            if(prior->count.in[s]!=now.count.in[s]||prior->count.out[s]!=now.count.out[s]){
                same=false;break;
            }
        }
        w.same+=same;
    }
    w.guard=w.same*4>=w.sample;
}

template<bool guard>
void amounts(const Markets& list,const Epoch* prior,const Epoch& now,const Lane* old,const Scan& scan,
             Lane& result,Work32& cost){
    auto& out=result.live.book;
    out.values.reserve(scan.back.size());out.actions.reserve(scan.back.size());
    auto& counter=cost.bill;
    auto& w=counter.w;
    TestSpace scratch;
    Prepared noIndex;
    Reuse decision{};
    decision.buffer=&scratch.scratch;
    auto empty=std::make_shared<Decision>();
    for(U r=0;r<scan.back.size();++r){
        U k=scan.back[r],i=result.live.ids[r];
        auto& m=list[i];
        if constexpr(guard){
            auto& prev=old->live.book;
            auto& row=*prev.values[k];
            if(identity31(m,*prior,now,row,counter)){
                out.values.push_back(prev.values[k]);
                out.actions.push_back(prev.actions[k]);
                ++counter.unchanged;
                Wide n=std::count(row.enabled.begin(),row.enabled.begin()+m.nlower,1);
                counter.saved+=n*std::count(row.enabled.begin()+m.nlower,row.enabled.end(),1);
                ++w.reasons[Unchanged];
                continue;
            }
        }
        auto t=std::make_shared<Table>(physical(m,now,w));
        check(t->live(),"bad retirement");
        Wide start=w.cells;
        // Direct pricing needs no earlier table. Use current support at
        // cold start and during a full structural rebuild.
        auto& earlier=guard?*old->live.book.values[k]:*t;
        Reason why=price30<guard?Proof30:Direct30>(m,earlier,*t,noIndex,i,scratch,w,decision);
        ++w.reasons[why];
        if(why==Unchanged||why==Scale)out.actions.push_back(old->live.book.actions[k]);
        else if(!guard&&noTie(m,*t,w.cells-start,cost))out.actions.push_back(empty);
        else out.actions.push_back(std::make_shared<Decision>(choose(m,*t)));
        out.values.push_back(std::move(t));
    }
    w.ratios=decision.tests;
}

struct Query33 {
    const Markets& list;
    const Crossings& cross;
    const Epoch* previous;
    const Epoch& now;
    Wide edges;
    const Lane *full,*buy,*initial;
    const Lane* parent(Mode mode)const{
        if(!purchase(mode))return full;
        if(mode==Mode::Static)return initial;
        return mode==Mode::Restart?nullptr:buy;
    }
    Lane operator()(Mode mode,Costs& w,Times33& t)const{
        auto tick=clock_ns();
        auto old=parent(mode);
        schedule(mode,edges,list,old,previous,now,w);
        auto end=clock_ns();
        t.route=end-tick;
        Lane result;
        Scan scan;
        scan.select(mode,list,cross,now,old,result,w);
        tick=clock_ns();
        t.filter=tick-end;
        if(w.guard)amounts<true>(list,previous,now,old,scan,result,w.w);
        else amounts<false>(list,previous,now,old,scan,result,w.w);
        end=clock_ns();
        t.local=end-tick;
        result.live.reserve(list,id(now.owned.size()));
        auto& b=result.live.book;
        w.tied=b.order.size();
        for(U k:b.order)if(b.reserved[k]){
            ++w.admitted;
            auto& a=b.actions[k]->trials.front();
            if(!a.balanced())continue;
            U i=result.live.ids[k];
            auto [side,reply]=a.winners.front();
            auto lead=a.lead[side];
            result.purchases.push_back({i,lead,reply,joint(list[i],*b.values[k],lead,reply)});
        }
        w.balanced=result.purchases.size();
        t.reserve=clock_ns()-end;
        return result;
    }
};
}
