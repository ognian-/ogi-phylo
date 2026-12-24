// Price all contacts in integer coordinates, keeping the identity and
// current eligibility of every named purchase even when two weights agree.
#pragma once
namespace {
enum Method30 {Direct30,Post30,Current30,Prior30,Proof30,Factor30,Methods30};
constexpr const char* method30[]={"direct","post","current","prior","proof","factor"};
using Index30=vector<vector<U>>;
struct Effort {
    Wide terms{},singles{},dots{},cells{},aliases{},copied{},zero{},steps{},rejected{},
         factors{},supported{},certified{},certifiedCells{},identity{},ratios{};
    Wide reasons[Reasons]{};
    bool operator==(const Effort&)const=default;
};

bool sameRole(const Table& t,U width,U r,U other){
    auto start=t.mass.data()+width*r;
    return std::equal(start,start+width,t.mass.data()+width*other);
}

// A newly formed class must be found afresh. With a saved representative,
// losing it or changing its vector causes a miss for this role.
vector<U> roles30(const Market& m,const Table& t,const vector<U>* prior,Effort& meter){
    vector<U> index(m.total());
    for(U r=0;r<m.total();++r){
        index[r]=r;
        if(!t.enabled[r])continue;
        if(prior){
            U peer=prior->at(r);
            if(peer==r)continue;
            ++meter.steps;
            if(t.enabled[peer]&&sameRole(t,m.width,r,peer))index[r]=peer;
            else ++meter.rejected;
        }else for(U peer=r<m.nlower?0u:m.nlower;peer<r;++peer)if(t.enabled[peer]){
            ++meter.steps;
            if(sameRole(t,m.width,r,peer)){index[r]=peer;break;}
        }
        meter.aliases+=index[r]!=r;
    }
    return index;
}

struct Prepared {
    Index30 rows,prices;
    void build(const Markets& list,const Evaluated& book,bool rowsOnly,std::ofstream& log,
               const string& stage,const string& name){
        auto begin=clock_ns();
        Index30& into=rowsOnly?rows:prices;
        Effort meter;
        into.reserve(list.size());
        Wide saved=0,bytes=sizeof(vector<U>)*into.capacity();
        for(U i=0;i<list.size();++i){
            auto& m=list[i];auto& t=book.values[i];
            if(!t.live())into.emplace_back();
            else if(rowsOnly)into.push_back(roles30(m,t,nullptr,meter));
            else{
                std::map<N,U> representative;
                auto& index=into.emplace_back(m.cells(),none);
                for(U q=0;q<m.cells();++q)if(t.enabled[m.low(q)]&&t.enabled[m.high(q)]){
                    auto [it,created]=representative.emplace(t.contact[q],q);
                    index[q]=it->second;
                    saved+=!created;
                    ++meter.steps;
                }
            }
            bytes+=into.back().capacity()*sizeof(U);
        }
        Wide elapsed=clock_ns()-begin;
        log<<stage<<'\t'<<name<<'\t'<<(rowsOnly?"prior":"factor")<<'\t'<<meter.steps<<'\t'
           <<(rowsOnly?meter.aliases:saved)<<'\t'<<bytes<<'\t'<<elapsed<<'\n';
    }
};

struct RatioTest {
    const N *old{},*now{};
    bool include(const N& a,const N& b,Workspace& work,Effort& meter){
        ++meter.supported;
        if(!a||!b)return !a&&!b;
        if(!old){old=&a;now=&b;return true;}
        if((a==*old&&b==*now)||(a==b&&*old==*now))return true;
        ++meter.factors;
        work.lhs=a*(*now);work.rhs=b*(*old);
        return work.lhs==work.rhs;
    }
};

// For each state, lower entries (including I) may scale by one positive
// rational and upper entries (including O) by another. Require the product
// to agree on all contributing states. Zero coordinates must stay zero.
struct TestSpace {
    Workspace scratch;
    N baseOld,baseNow,stateOld,stateNow;
    Reason certify(const Market& m,const Table& before,const Table& fresh,Effort& meter){
        if(!before.live()||before.enabled!=fresh.enabled||
           (m.panel!=Cuts&&before.offers!=fresh.offers))return Menu;
        bool found=false;
        for(U j=0;j<m.width;++j){
            RatioTest left,right;
            if(m.panel!=Cuts&&(!left.include(before.in[j],fresh.in[j],scratch,meter)||
                               !right.include(before.out[j],fresh.out[j],scratch,meter)))return Changed;
            for(U r=0;r<m.total();++r)if(fresh.enabled[r]){
                U k=r*m.width+j;
                if(!(r<m.nlower?left:right).include(before.mass[k],fresh.mass[k],scratch,meter))return Changed;
            }
            if(!left.old||!right.old)continue;
            ++meter.factors; // pair of pivot products
            stateOld=(*left.old)*(*right.old);
            stateNow=(*left.now)*(*right.now);
            if(!found){baseOld=stateOld;baseNow=stateNow;found=true;}
            else{
                ++meter.factors;
                scratch.lhs=baseOld*stateNow;scratch.rhs=baseNow*stateOld;
                if(scratch.lhs!=scratch.rhs)return Changed;
            }
        }
        if(!found)return Changed;
        return baseOld==baseNow?Unchanged:Scale;
    }
};

Table physical(const Market& m,const Epoch& e,Effort& meter){
    Table t;
    if(m.panel==Live){
        for(U q:m.offers){
            auto [l,u]=m.name(q);
            if(!e.owned[l]&&!e.owned[u])t.offers.push_back(q);
        }
        if(t.offers.size()<2)return {};
        t.enabled.assign(m.total(),0);
        for(U q:t.offers)t.enabled[m.low(q)]=t.enabled[m.high(q)]=1;
    }else{
        t.enabled.assign(m.total(),1);
        t.offers=m.offers;
    }
    U k=m.width;
    t.in.resize(k);t.out.resize(k);
    if(m.panel!=Cuts){
        std::copy_n(e.count.in.begin()+m.begin,k,t.in.begin());
        std::copy_n(e.count.out.begin()+m.begin,k,t.out.begin());
    }
    t.mass.resize(size_t(m.total())*k);
    for(U r=0;r<m.total();++r)if(t.enabled[r]){
        bool lower=r<m.nlower;
        auto at=r*k;
        for(auto& c:m.slots[r].terms){
            check(bool(e.active[c.j])==(m.panel!=Live),"active status");
            addmul(t.mass[at+c.s],lower?e.count.in[c.x]:e.count.out[c.x],e.count.in[c.y]);
            ++meter.terms;
        }
        if(m.panel==Past){
            auto& basis=lower?t.in:t.out;
            for(U j=0;j<k;++j){
                basis[j]-=t.mass[at+j];
                check(basis[j]>=0,"overlap in withdrawal");
            }
        }
    }
    return t;
}

template<Method30 method,bool testFactors=false>
Reason price30(const Market& m,const Table& prior,Table& t,const Prepared& index,U market,
               TestSpace& workspace,Effort& meter,Reuse& decision){
    if(!t.live())return prior.live()?Menu:Vacant;
    check(prior.live(),"nonmonotone participation");
    Reason witness=Changed;
    if constexpr(method==Factor30||method==Proof30||testFactors){
        witness=workspace.certify(m,prior,t,meter);
        if(witness==Unchanged||witness==Scale)++meter.certified;
    }
    vector<U> alias;
    constexpr bool group=method==Current30||method==Prior30;
    if constexpr(group)
        alias=roles30(m,t,method==Prior30?&index.rows.at(market):nullptr,meter);
    U k=m.width;
    t.single.resize(m.total());
    if(m.panel!=Cuts)for(U r=0;r<m.total();++r)if(t.enabled[r]){
        if(method==Factor30&&witness==Unchanged){t.single[r]=prior.single[r];continue;}
        if(group&&alias[r]!=r){t.single[r]=t.single[alias[r]];continue;}
        auto& basis=r<m.nlower?t.out:t.in;
        for(U j=0;j<k;++j)addmul(t.single[r],t.mass[r*k+j],basis[j]);
        ++meter.singles;
    }
    t.contact.resize(m.cells());t.price.resize(m.cells());
    for(U l=0;l<m.nlower;++l)if(t.enabled[l])
        for(U u=m.nlower;u<m.total();++u)if(t.enabled[u]){
            U q=m.cell(l,u),rep=q;
            ++meter.cells;
            if constexpr(group)rep=m.cell(alias[l],alias[u]);
            if constexpr(method==Factor30||method==Proof30||testFactors){
                if(witness==Unchanged||witness==Scale)++meter.certifiedCells;
                if(method==Factor30&&witness==Scale)rep=index.prices.at(market).at(q);
            }
            if(method==Factor30&&witness==Unchanged){
                t.contact[q]=prior.contact[q];++meter.identity;
            }else if(method==Factor30&&witness==Scale&&!prior.contact[q]){
                ++meter.zero;
            }else if(rep!=q){
                check(rep<q,"forward alias");
                t.contact[q]=t.contact[rep];
                ++meter.copied;
            }else{
                for(U j=0;j<k;++j)addmul(t.contact[q],t.mass[l*k+j],t.mass[u*k+j]);
                ++meter.dots;
            }
            if(m.panel==Cuts){
                t.price[q]=t.contact[q];
                if(t.contact[q])t.offers.push_back(q);
            }else t.price[q]=t.contact[q]+t.single[l]+t.single[u];
        }
    for(U q:t.offers)check(t.contact[q]>0,"missing intact contact");
    if constexpr(method==Direct30)return Changed;
    if(witness==Scale||witness==Unchanged){
        check(t.offers==prior.offers,"changed support under certificate");
        return witness;
    }
    return reusable(prior,t,decision);
}

template<Method30 method,bool testFactors=false>
Evaluated pricePanel(const Markets& list,const Epoch& e,const Evaluated& prior,
                     const Prepared& index,Effort& meter){
    Evaluated out;
    out.values.reserve(list.size());out.actions.reserve(list.size());
    TestSpace workspace;
    Reuse decision{};
    decision.buffer=&workspace.scratch;
    for(U i=0;i<list.size();++i){
        auto& market=list[i];
        auto& table=out.values.emplace_back(physical(market,e,meter));
        Reason reason=price30<method,testFactors>(market,prior.values[i],table,index,i,workspace,meter,decision);
        ++meter.reasons[reason];
        if(method!=Direct30&&(reason==Scale||reason==Unchanged||reason==Vacant))
            out.actions.push_back(prior.actions[i]);
        else out.actions.push_back(std::make_shared<Decision>(choose(market,table)));
    }
    meter.ratios=decision.tests;
    if(!list.empty()&&list.front().panel==Live)reserve(list,out,id(e.owned.size()));
    return out;
}
constexpr auto runners30=std::array{pricePanel<Direct30>,pricePanel<Post30>,pricePanel<Current30>,
                                   pricePanel<Prior30>,pricePanel<Proof30>,pricePanel<Factor30>};
}
