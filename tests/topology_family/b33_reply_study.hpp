#pragma once
namespace {
struct State33 {
    string name;
    Epoch epoch;
    Evaluated ref;
    Lane full,buy;
};

struct Study33 {
    std::ofstream methodsLog,trials,booked,kept,choices,basket;
    explicit Study33(const string& out):methodsLog(out+"methods.tsv"),trials(out+"trials.tsv"),
        booked(out+"routes.tsv"),kept(out+"kept.tsv"),choices(out+"choices.tsv"),basket(out+"basket.tsv"){
        methodsLog<<"stage\tmethod\tguard\tsample\tsame\tstate_tests\tinput\teligible\tretained\tcandidates"
                    "\tconflict\tlink_tests\tdegree_tests\tcached\tjoins\tcomponents\ttied\tadmitted\tbalanced"
                    "\tscans\tterms\tsingles\tdots\theld\theld_cells\tpaid_checks\trole_probes\tfactor_tests"
                    "\tprice_tests\tflat\tnegative\tcomparisons\tunchanged\tscaled\trefresh\tmenu_change\tvacant\n";
        trials<<"stage\tround\tposition\tmethod\troute_ns\tfilter_ns\tprice_ns\treserve_ns\tother_ns\tdispose_ns\n";
        booked<<"stage\tmethod\tproducts\trows\tsample\tsame\tstate_tests\tguard\n";
        kept<<"stage\tmarkets\n";
        choices<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
        basket<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
        std::cout<<"stage\tmarket\tmiddle\tinside\toutside\tlower\tupper\n";
    }
    void store(const State33& state,const Graph& g,const Markets& list){
        auto mass=[](const Vector& v,U from,U k){
            for(U i=from;i<from+k;++i){
                if(i!=from)std::cout<<',';
                std::cout<<v[i];
            }
        };
        for(U i=0;i<list.size();++i){
            auto& t=state.ref.values[i];
            if(!t.live())continue;
            auto& m=list[i];
            std::cout<<state.name<<'\t'<<i<<'\t'<<g.spans[m.m].label<<'\t';
            mass(t.in,0,m.width);std::cout<<'\t';mass(t.out,0,m.width);
            for(U r=0;r<m.total();++r){
                if(!r||r==m.nlower)std::cout<<'\t';
                if(t.enabled[r]){
                    std::cout<<m.slots[r].name<<':';
                    mass(t.mass,r*m.width,m.width);
                    std::cout<<'|';
                }
            }
            std::cout<<'\n';
        }
        kept<<state.name<<'\t';
        auto& ids=state.buy.live.ids;
        if(ids.empty())kept<<'-';
        for(U k=0;k<ids.size();++k)kept<<(k?",":"")<<ids[k]<<':'<<int(state.buy.core[k]);
        kept<<'\n';
        for(auto& q:state.buy.purchases)record(choices,state.name,g,list,q);
        check(bool(std::cout.flush()&&kept.flush()&&choices.flush()&&basket.flush()),"vector output");
    }
    void record(std::ofstream& file,const string& name,const Graph& g,const Markets& list,const Ticket& q){
        auto& m=list[q.id];
        auto a=m.name(q.a),b=m.name(q.b);
        file<<name<<'\t'<<q.id<<'\t'<<g.spans[m.m].label<<'\t'<<a.l<<'\t'<<a.u
            <<'\t'<<b.l<<'\t'<<b.u<<'\t'<<q.price<<'\n';
    }

    // Commit both selected routes against their own prior books before
    // either query or the independent full reference has been evaluated.
    std::array<Costs,methods> commit(const string& name,const Query33& query){
        std::array<Costs,methods> bills{};
        for(U k=0;k<methods;++k){
            Mode mode=Mode(k);
            auto& w=bills[k];auto* p=query.parent(mode);
            schedule(mode,query.edges,query.list,p,query.previous,query.now,w);
            Wide n=p?p->live.ids.size():query.list.size();
            booked<<name<<'\t'<<labels33[k]<<'\t'<<query.edges<<'\t'<<n<<'\t'<<w.sample
                  <<'\t'<<w.same<<'\t'<<w.stateTests<<'\t'<<w.guard<<'\n';
        }
        check(bool(booked.flush()),"pre-price routes");
        return bills;
    }
    void bill(const string& name,U k,const Costs& a){
        auto& p=a.w.bill;auto& w=p.w;
        methodsLog<<name<<'\t'<<labels33[k]<<'\t'<<a.guard;
        for(auto v:{a.sample,a.same,a.stateTests,a.input,a.eligible,a.retained,a.candidates,a.conflict,a.probes,
                    a.degreeTests,a.cached,a.collisions,a.components,a.tied,a.admitted,a.balanced,
                    a.w.scans,w.terms,w.singles,w.dots,p.unchanged,p.saved,p.checks,p.probes,w.factors,w.ratios,
                    a.w.flat,a.w.negative,a.w.compares})methodsLog<<'\t'<<v;
        for(auto v:w.reasons)methodsLog<<'\t'<<v;
        methodsLog<<'\n';
    }
    void compare(U shift,const Query33& query,State33& now,std::array<Costs,methods> lock){
        auto& ref=now.ref;
        vector<Ticket> expected;
        for(U i:ref.order)if(ref.reserved[i]){
            auto& r=ref.actions[i]->trials.front();
            if(!r.balanced())continue;
            auto [side,b]=r.winners.front();
            auto a=r.lead[side];
            expected.push_back({i,a,b,recount(query.list[i],ref.values[i],a,b)});
        }
        std::array<Costs,methods> fixed{};
        for(auto mode:{Mode::Probe,Mode::BuyProbe}){
            Times33 t{};
            auto& answer=purchase(mode)?now.buy:now.full;
            answer=query(mode,fixed[U(mode)],t);
            answer.compare(ref,expected,!purchase(mode));
        }
        for(U r=0;r<methods;++r)for(U p=0;p<methods;++p){
            U k=(p+r+shift)%methods;
            Mode mode=Mode(k);
            Costs w{};
            Times33 t{};
            auto start=clock_ns();
            auto test=query(mode,w,t);
            t.other=clock_ns()-start-t.route-t.filter-t.local-t.reserve;
            test.compare(ref,expected,!purchase(mode));
            if(mode>=Mode::Restart)
                check(test.live.ids==now.buy.live.ids&&test.core==now.buy.core,"unstable structural filter");
            start=clock_ns();test=Lane{};t.dispose=clock_ns()-start;
            if(r||mode==Mode::Probe||mode==Mode::BuyProbe)
                check(w==fixed[k],"different replay effort");
            else fixed[k]=w;
            check(w.guard==lock[k].guard&&w.sample==lock[k].sample&&w.same==lock[k].same&&
                  w.stateTests==lock[k].stateTests,"changed route");
            trials<<now.name<<'\t'<<r<<'\t'<<p<<'\t'<<labels33[k]<<'\t'<<t.route<<'\t'<<t.filter
                  <<'\t'<<t.local<<'\t'<<t.reserve<<'\t'<<t.other<<'\t'<<t.dispose<<'\n';
        }
        for(U k=0;k<methods;++k)bill(now.name,k,fixed[k]);
        check(bool(methodsLog.flush()&&trials.flush()),"cost ledger");
    }
};
}
