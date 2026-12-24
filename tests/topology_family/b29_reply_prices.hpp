#pragma once
namespace {
struct Charges {
    Wide probes{},terms{},mass{},reused{},dropped{},misses{},singles{},joints{},cells{},hits{};
    Wide elapsed{};
};
struct Table {
    Rights enabled; // named rights in the current menu
    vector<U> offers;
    Vector in,out,mass,single,contact,price;
    bool operator==(const Table&)const=default;
    bool live()const{return !enabled.empty();}
};
Table compute(const Market& m,const Epoch& e,Charges& w,const Table* old=nullptr,const Dirty* delta=nullptr){
    Table t;
    if(m.panel==Live){
        for(U q:m.offers){
            auto [l,u]=m.name(q);
            if(!e.owned[l]&&!e.owned[u])t.offers.push_back(q);
        }
        if(t.offers.size()<2){
            if(old)w.dropped+=activeCount(old->enabled);
            return {};
        }
        t.enabled.assign(m.total(),0);
        for(U q:t.offers)t.enabled[m.low(q)]=t.enabled[m.high(q)]=1;
    }else{
        t.enabled.assign(m.total(),1);
        t.offers=m.offers;
    }
    const auto& s=e.count;
    U k=m.width;
    t.in.resize(k);t.out.resize(k);
    if(m.panel!=Cuts){
        for(U i=0;i<k;++i){t.in[i]=s.in[m.begin+i];t.out[i]=s.out[m.begin+i];}
    }
    Rights changed(m.total()),repriced(m.total());
    t.mass.resize(m.total()*k);
    t.single.resize(m.total());
    for(U r=0;r<m.total();++r){
        if(!t.enabled[r]){
            if(old&&old->enabled.at(r))++w.dropped;
            continue;
        }
        bool lower=r<m.nlower;
        bool dirty=!old;
        // A live offer is still unpaid. Every historical or cut right is
        // inherited. Consequently the placement list of each retained right
        // is fixed, even when some of its input counts have just become live.
        if(old){
            check(old->enabled.at(r),"revived right");
            for(auto& c:m.slots[r].terms){
                ++w.probes;
                if((lower?delta->in[c.x]:delta->out[c.x])||delta->in[c.y]){dirty=true;break;}
            }
        }
        ++w.mass;
        auto at=r*k;
        if(!dirty){
            std::copy_n(old->mass.begin()+at,k,t.mass.begin()+at);
            ++w.reused;
        }else{
            ++w.misses;
            for(auto& c:m.slots[r].terms){
                check(bool(e.active[c.j])==(m.panel!=Live),"unexpected grant status");
                addmul(t.mass[at+c.s],lower?s.in[c.x]:s.out[c.x],s.in[c.y]);
                ++w.terms;
            }
            changed[r]=!old||!std::equal(t.mass.begin()+at,t.mass.begin()+at+k,old->mass.begin()+at);
        }
        if(m.panel==Past){
            auto& base=lower?t.in:t.out;
            for(U i=0;i<k;++i){
                base[i]-=t.mass[at+i];
                check(base[i]>=0,"overlapping historical withdrawal");
            }
        }
    }
    bool inChanged=!old||t.in!=old->in,outChanged=!old||t.out!=old->out;
    if(m.panel!=Cuts)for(U r=0;r<m.total();++r)if(t.enabled[r]){
        bool l=r<m.nlower;
        if(changed[r]||(l?outChanged:inChanged)){
            for(U i=0;i<k;++i)addmul(t.single[r],t.mass[r*k+i],l?t.out[i]:t.in[i]);
            ++w.singles;
            repriced[r]=!old||t.single[r]!=old->single[r];
        }else t.single[r]=old->single[r];
    }
    t.contact.resize(m.cells());t.price.resize(m.cells());
    for(U l=0;l<m.nlower;++l)if(t.enabled[l])
        for(U u=m.nlower;u<m.total();++u)if(t.enabled[u]){
            U q=m.cell(l,u);
            ++w.cells;
            if(changed[l]||changed[u]){
                for(U i=0;i<k;++i)addmul(t.contact[q],t.mass[l*k+i],t.mass[u*k+i]);
                ++w.joints;
            }else t.contact[q]=old->contact[q];
            if(old&&!repriced[l]&&!repriced[u]&&t.contact[q]==old->contact[q]){
                t.price[q]=old->price[q];
                ++w.hits;
            }else t.price[q]=t.single[l]+t.single[u]+t.contact[q];
            if(m.panel==Cuts&&t.contact[q]>0)t.offers.push_back(q);
        }
    for(U q:t.offers)check(t.contact[q]>0,"missing intact witness");
    return t;
}

N joint(const Market& m,const Table& t,U a,U q){
    return t.price[a]+t.price[q]+t.contact[m.mixed(a,q)]+t.contact[m.mixed(q,a)];
}
N recount(const Market& m,const Table& t,U a,U q){
    N gain=0;
    for(U s=0;s<m.width;++s){
        auto mass=[&](U slot)->const N&{return t.mass[slot*m.width+s];};
        N i=t.in[s]+mass(m.low(a))+mass(m.low(q));
        N o=t.out[s]+mass(m.high(a))+mass(m.high(q));
        gain+=i*o-t.in[s]*t.out[s];
    }
    return gain;
}

struct Reply {
    U lead[2];
    vector<U> legal[2],best[2];
    // Paths in original order. The first joint maximum wins a deterministic tie.
    vector<std::pair<U,U>> winners;
    bool operator==(const Reply&)const=default;
    bool balanced()const{return !legal[0].empty()&&!legal[1].empty();}
};
struct Decision {
    vector<std::pair<U,U>> ties;
    vector<Reply> trials;
    bool operator==(const Decision&)const=default;
};
Decision choose(const Market& m,const Table& t){
    Decision result;
    if(!t.live())return result;
    auto& price=t.price;
    vector<U> sorted=t.offers;
    std::sort(sorted.begin(),sorted.end(),[&](U x,U y){
        return price[x]!=price[y]?price[x]>price[y]:m.name(x)<m.name(y);
    });
    auto evaluate=[&](U a,U b){
        Reply reply{{a,b},{},{},{}};
        N first=0;
        for(U side:{0u,1u}){
            U lead=reply.lead[side];
            check(t.contact[lead]>0,"empty lead");
            N maximum=0;
            for(U q:sorted){
                if((m.panel!=Cuts&&q==a)||!m.apart(lead,q))continue;
                reply.legal[side].push_back(q);
                N value=joint(m,t,lead,q);
                if(value>maximum){maximum=value;reply.best[side].clear();}
                if(value==maximum)reply.best[side].push_back(q);
                if(value>first){first=value;reply.winners.clear();}
                if(value==first)reply.winners.emplace_back(side,q);
            }
        }
        result.trials.push_back(std::move(reply));
    };
    if(m.panel==Past){
        U a=m.original[0],b=m.original[1];
        if(price[a]==price[b])result.ties.emplace_back(a,b);
        evaluate(a,b);
    }else if(m.panel==Live){
        // Examine every tie, including those between a crossed lead and
        // multiple equally priced intact offers. Use B27 order to pick one.
        std::map<N,vector<U>> intact;
        for(U q:t.offers)intact[price[q]].push_back(q);
        U a=none,b=none;
        for(U q=0;q<m.cells();++q){
            if(!t.contact[q]||std::binary_search(t.offers.begin(),t.offers.end(),q))continue;
            auto hit=intact.find(price[q]);
            if(hit==intact.end())continue;
            for(U i:hit->second)result.ties.emplace_back(i,q);
            if(a==none||price[q]>price[a]){a=hit->second.front();b=q;}
        }
        if(a!=none)evaluate(a,b);
    }else{
        vector<U> ready;
        for(U q:t.offers)
            if(std::any_of(t.offers.begin(),t.offers.end(),[&](U i){return m.apart(q,i);}))
                ready.push_back(q);
        U left[3]{none,none,none},right[3]{};
        for(U a:ready)for(U b:ready)if(a<b&&price[a]==price[b]){
            result.ties.emplace_back(a,b);
            U z=m.low(a)==m.low(b)?0:m.high(a)==m.high(b)?1:2;
            if(left[z]==none||price[a]>price[left[z]]){left[z]=a;right[z]=b;}
        }
        for(U z=0;z<3;++z)if(left[z]!=none)evaluate(left[z],right[z]);
    }
    return result;
}

enum Reason { Unchanged,Scale,Changed,Menu,Vacant,Reasons };
struct Workspace {N lhs,rhs;};
struct Reuse {
    Wide reasons[Reasons]{},tests{},elapsed{};
    Workspace* buffer{};
};
// All decisions inside the market depend only on offers, V and H. An
// exact proportional change preserves equality and every strict order.
Reason reusable(const Table& a,const Table& b,Reuse& w){
    if(!b.live())return a.live()?Menu:Vacant;
    if(a.enabled!=b.enabled||a.offers!=b.offers)return Menu;
    if(a.price==b.price&&a.contact==b.contact)return Unchanged;
    auto j=std::find_if(a.contact.begin(),a.contact.end(),[](auto& x){return x>0;});
    if(j==a.contact.end())return Changed;
    auto& numerator=b.contact[j-a.contact.begin()];
    if(!numerator)return Changed;
    auto proportional=[&](const Vector& before,const Vector& after){
        for(U q=0;q<before.size();++q){
            ++w.tests;
            if(auto* wip=w.buffer){
                wip->lhs=before[q]*numerator;
                wip->rhs=after[q]*(*j);
                if(wip->lhs!=wip->rhs)return false;
            }else if(before[q]*numerator!=after[q]*(*j))return false;
        }
        return true;
    };
    return proportional(a.contact,b.contact)&&proportional(a.price,b.price)?Scale:Changed;
}
using PlanPtr=std::shared_ptr<const Decision>;
struct Evaluated {
    vector<Table> values;
    vector<PlanPtr> actions;
    // The global order and reservations belong to this grammar, even
    // when the decisions at every individual middle were reusable.
    vector<U> order;
    Rights reserved;
    bool operator==(const Evaluated& other)const{
        if(values!=other.values||order!=other.order||reserved!=other.reserved||actions.size()!=other.actions.size())
            return false;
        for(U i=0;i<actions.size();++i)if(*actions[i]!=*other.actions[i])return false;
        return true;
    }
};
using Markets=vector<Market>;
void reserve(const Markets& list,Evaluated& out,U n){
    for(U i=0;i<list.size();++i)if(!out.actions[i]->trials.empty())out.order.push_back(i);
    auto value=[&](U i)->const N&{
        return out.values[i].price[out.actions[i]->trials.front().lead[0]];
    };
    std::sort(out.order.begin(),out.order.end(),[&](U i,U j){
        return value(i)!=value(j)?value(i)>value(j):list[i].m<list[j].m;
    });
    Rights used(n);
    out.reserved.assign(list.size(),0);
    for(U i:out.order){
        auto& m=list[i];auto& enabled=out.values[i].enabled;
        bool free=true;
        for(U r=0;r<m.total();++r)if(enabled[r]&&used[m.slots[r].name])free=false;
        if(!free)continue;
        out.reserved[i]=1;
        for(U r=0;r<m.total();++r)if(enabled[r])used[m.slots[r].name]=1;
    }
}
Evaluated evaluate(const Markets& list,const Epoch& e,Charges& w,Reuse& reuse,
                   const Evaluated* previous=nullptr,const Dirty* delta=nullptr){
    Wide tick=clock_ns();
    Evaluated out;
    out.values.reserve(list.size());
    // A previous decision alone permits the scale test. Reusing the
    // physical price vectors also requires exact changed-state flags.
    for(U i=0;i<list.size();++i)
        out.values.push_back(compute(list[i],e,w,previous&&delta?&previous->values[i]:nullptr,delta));
    w.elapsed=clock_ns()-tick;
    tick=clock_ns();
    out.actions.reserve(list.size());
    for(U i=0;i<list.size();++i){
        Reason reason=previous?reusable(previous->values[i],out.values[i],reuse):Changed;
        ++reuse.reasons[reason];
        if(reason==Unchanged||reason==Scale||reason==Vacant)out.actions.push_back(previous->actions[i]);
        else out.actions.push_back(std::make_shared<Decision>(choose(list[i],out.values[i])));
    }
    if(!list.empty()&&list.front().panel==Live)reserve(list,out,id(e.owned.size()));
    reuse.elapsed=clock_ns()-tick;
    return out;
}
}
