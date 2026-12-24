#pragma once
namespace {
enum Method31 { Fresh31,Proof31,Vectors31,Guard31,Methods31 };
constexpr const char* methods31[]={"direct","proof","vectors","guard"};

struct Policy31 {
    struct Line {Wide cut{};string small{"direct"},large{"direct"};};
    std::map<string,Line> policy;
    explicit Policy31(const string& path){
        if(path.empty()){
            policy["counts"]={};
            for(U j=0;j<NPanels31;++j)policy[panel31(j)]={};
            return;
        }
        std::ifstream input(path);
        string row;
        check(bool(std::getline(input,row))&&row=="panel\tcut\tsmall\tlarge","policy heading");
        while(std::getline(input,row)){
            string panel;Line l;
            check(bool(std::istringstream(row)>>panel>>l.cut>>l.small>>l.large)&&
                  policy.emplace(panel,l).second,"policy row");
        }
        check(policy.size()==NPanels31+1,"policy length");
    }
    string choose(const string& panel,Wide edges)const{
        auto& l=policy.at(panel);
        return edges<=l.cut?l.small:l.large;
    }
};

struct Bill31 {
    Effort w;
    Wide checks{},unchanged{},empty{},saved{},probes{};
    bool operator==(const Bill31&)const=default;
};

// A paid role is a sum of nonnegative terms of a paid state count.
// Every summand is monotone. If both paid counts are unchanged at every
// middle state, every paid role is identical including inactive support.
// For a live quote, its unpaid products are absent from those sums.
bool identity31(const Market& m,const Epoch& parent,const Epoch& next,
                const Table& before,Bill31& cost){
    if(!before.live())return true; // adding grants cannot revive an unpaid offer
    for(U s=m.begin;s<m.begin+m.width;++s){
        ++cost.checks;
        if(parent.count.in[s]!=next.count.in[s]||parent.count.out[s]!=next.count.out[s])return false;
    }
    if(m.panel!=Live)return true;
    for(U r=0;r<m.total();++r)if(before.enabled[r]){
        auto& slot=m.slots[r];
        ++cost.probes;
        if(next.owned[slot.name])return false;
        for(auto& q:slot.terms){
            ++cost.probes;
            bool lower=r<m.nlower;
            if((lower?parent.count.in[q.x]:parent.count.out[q.x])!=
               (lower?next.count.in[q.x]:next.count.out[q.x])||
               parent.count.in[q.y]!=next.count.in[q.y])return false;
        }
    }
    return true;
}

struct Book31 {
    vector<std::shared_ptr<const Table>> values;
    vector<PlanPtr> actions;
    vector<U> order;
    Rights reserved;
    void compare(const Evaluated& direct)const{
        check(direct.values.size()==values.size()&&direct.actions.size()==actions.size()&&
              direct.order==order&&direct.reserved==reserved,"reservation mismatch");
        for(U i=0;i<values.size();++i)
            check(*values[i]==direct.values[i]&&*actions[i]==*direct.actions[i],
                  "price, offers, lead, tie or winner mismatch");
    }
    void reserve(const Markets& list,U rights){
        for(U i=0;i<list.size();++i)if(!actions[i]->trials.empty())order.push_back(i);
        auto price=[&](U i)->const N&{return values[i]->price[actions[i]->trials.front().lead[0]];};
        std::sort(order.begin(),order.end(),[&](U a,U b){
            return price(a)!=price(b)?price(a)>price(b):list[a].m<list[b].m;
        });
        reserved.assign(list.size(),0);
        Rights busy(rights);
        for(U i:order){
            auto& m=list[i];
            auto& enabled=values[i]->enabled;
            bool free=true;
            for(U r=0;r<m.total();++r)if(enabled[r]&&busy[m.slots[r].name])free=false;
            if(free){
                reserved[i]=1;
                for(U r=0;r<m.total();++r)if(enabled[r])busy[m.slots[r].name]=1;
            }
        }
    }
};

template<Method31 method>
Book31 query31(const Markets& list,const Epoch& current,const Epoch& previous,
               const Book31& old,Bill31& cost){
    Book31 now;
    now.values.reserve(list.size());now.actions.reserve(list.size());
    TestSpace scratch;
    Prepared noIndex;
    Reuse decision{};
    decision.buffer=&scratch.scratch;
    auto& w=cost.w;
    for(U i=0;i<list.size();++i){
        auto& m=list[i];
        auto& before=*old.values[i];
        if constexpr(method==Guard31){
            if(identity31(m,previous,current,before,cost)){
                now.values.push_back(old.values[i]);now.actions.push_back(old.actions[i]);
                if(before.live()){
                    ++cost.unchanged;
                    Wide n=std::count(before.enabled.begin(),before.enabled.begin()+m.nlower,1);
                    cost.saved+=n*std::count(before.enabled.begin()+m.nlower,before.enabled.end(),1);
                    ++w.reasons[Unchanged];
                }else{++cost.empty;++w.reasons[Vacant];}
                continue;
            }
        }
        auto t=std::make_shared<Table>(physical(m,current,w));
        constexpr Method30 mode=method==Fresh31?Direct30:method==Vectors31?Current30:Proof30;
        Reason why=price30<mode,method==Vectors31>(m,before,*t,noIndex,i,scratch,w,decision);
        ++w.reasons[why];
        if(method!=Fresh31&&(why==Unchanged||why==Scale||why==Vacant))now.actions.push_back(old.actions[i]);
        else now.actions.push_back(std::make_shared<Decision>(choose(m,*t)));
        now.values.push_back(std::move(t));
    }
    w.ratios=decision.tests;
    if(list.front().panel==Live)now.reserve(list,id(current.owned.size()));
    return now;
}
constexpr auto queryMethods31=std::array{query31<Fresh31>,query31<Proof31>,query31<Vectors31>,query31<Guard31>};

struct Study31 {
    std::ofstream routes,bills,trials,invalid;
    explicit Study31(const string& out):routes(out+"routes.tsv"),bills(out+"methods.tsv"),
        trials(out+"trials.tsv"),invalid(out+"invalid.tsv"){
        routes<<"stage\tpanel\tedges\tmethod\n";
        bills<<"stage\tpanel\tmethod\tterms\tsingles\tcells\tdots\tcopies\taliases"
               "\tstate_tests\tprice_tests\tcertified\theld\tvacant_held\theld_cells\tbasis_probes\trole_probes"
               "\tunchanged\tscaled\trefresh\tmenu_change\tvacant\n";
        trials<<"stage\tpanel\tround\tposition\tmethod\tcompute_ns\tdispose_ns\n";
        invalid<<"stage\tpanel\tactive\tsame_basis\tsame_menu\twrong_tables\twrong_actions\n";
    }
    void write(const string& stage,const string& panel,U method,const Bill31& bill){
        auto& w=bill.w;
        bills<<stage<<'\t'<<panel<<'\t'<<methods31[method];
        for(auto v:{w.terms,w.singles,w.cells,w.dots,w.copied,w.aliases,w.factors,w.ratios,w.certified,
                    bill.unchanged,bill.empty,bill.saved,bill.checks,bill.probes})bills<<'\t'<<v;
        for(auto v:w.reasons)bills<<'\t'<<v;
        bills<<'\n';
    }
    // A deliberately insufficient rule on the unpaid panel. Quantify
    // how often paid counts alone would have given a stale quote.
    void failures(const string& stage,const string& panel,const Markets& list,const Epoch& prior,
                  const Epoch& now,const Evaluated& old,const Evaluated& test,const Bill31& guard){
        Wide active=0,totals=0,unchanged=0,wrong=0,bad=0;
        for(U i=0;i<list.size();++i){
            auto& m=list[i];auto& a=old.values[i];auto& b=test.values[i];
            if(!b.live())continue;
            ++active;
            bool same=true;
            for(U s=m.begin;s<m.begin+m.width;++s)
                if(prior.count.in[s]!=now.count.in[s]||prior.count.out[s]!=now.count.out[s])same=false;
            if(!same)continue;
            ++totals;
            if(a.enabled!=b.enabled||a.offers!=b.offers)continue;
            ++unchanged;
            wrong+=a!=b;
            bad+=*old.actions[i]!=*test.actions[i];
        }
        check(guard.unchanged<=unchanged-wrong,"held stale table");
        if(list.front().panel!=Live)check(!wrong&&!bad&&totals==guard.unchanged,"paid identity failure");
        invalid<<stage<<'\t'<<panel<<'\t'<<active<<'\t'<<totals<<'\t'<<unchanged<<'\t'<<wrong<<'\t'<<bad<<'\n';
    }
    void compare(const string& stage,const string& panel,U rotation,const Markets& list,
                 const Epoch& now,const Epoch& prior,const Book31& old,const Evaluated& ref,
                 const Evaluated& previous,const string& selected,Book31& answer){
        std::array<Bill31,Methods31> first{};
        // Only this result survives to the next transaction. No measured
        // alternative can alter this menu, its prices or the policy.
        U chosen=0;while(chosen<Methods31&&methods31[chosen]!=selected)++chosen;
        check(chosen<Methods31,"unknown price method");
        Bill31 invoice;
        answer=queryMethods31[chosen](list,now,prior,old,invoice);
        answer.compare(ref);
        for(U trial=0;trial<8;++trial)for(U step=0;step<Methods31;++step){
            U k=(rotation+trial+step)%Methods31;
            Bill31 cost;
            auto tick=clock_ns();
            auto candidate=queryMethods31[k](list,now,prior,old,cost);
            auto firstCost=clock_ns()-tick;
            candidate.compare(ref);
            tick=clock_ns();candidate=Book31{};auto dispose=clock_ns()-tick;
            if(!trial)first[k]=cost;
            else check(first[k]==cost,"unstable query effort");
            trials<<stage<<'\t'<<panel<<'\t'<<trial<<'\t'<<step<<'\t'<<methods31[k]
                  <<'\t'<<firstCost<<'\t'<<dispose<<'\n';
        }
        check(invoice==first[chosen],"selected effort");
        for(U k=0;k<Methods31;++k){
            auto& w=first[k].w;
            check(w.cells==w.dots+w.copied&&w.cells+first[k].saved==first[Fresh31].w.cells,"dropped contact");
            if(k!=Fresh31)for(U j=0;j<Reasons;++j)
                check(w.reasons[j]==first[Proof31].w.reasons[j],"inconsistent reuse");
            write(stage,panel,k,first[k]);
        }
        failures(stage,panel,list,prior,now,previous,ref,first[Guard31]);
        check(bool(bills.flush()&&trials.flush()&&invalid.flush()),"policy ledger write");
    }
};
}
