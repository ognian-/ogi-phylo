#pragma once
namespace {
void matrix33(std::ofstream& file){
    Graph g;
    g.spans.resize(1);
    for(U k:{2u,3u,4u}){
        U pass=0,n=1u<<(k*k);
        Market m(Live,0,g);
        m.nlower=k;
        for(U i=0;i<2*k;++i)m.slots.push_back({i+1});
        for(U mask=0;mask<n;++mask){
            vector<U> degree(2*k);
            m.offers.clear();
            for(U q=0;q<k*k;++q)if((mask>>q)&1){
                m.offers.push_back(q);
                ++degree[m.low(q)];++degree[m.high(q)];
            }
            Costs w{};
            bool test=shape(m,degree,id(m.offers.size()),w),valid=false;
            for(U a:m.offers){
                bool first=false;
                for(U q:m.offers)first|=m.apart(a,q);
                if(!first)continue;
                for(U b=0;b<k*k&&!valid;++b){
                    if(!degree[m.low(b)]||!degree[m.high(b)]||((mask>>b)&1))continue;
                    for(U q:m.offers)valid|=q!=a&&m.apart(b,q);
                }
                if(valid)break;
            }
            check(valid==test,"degree differs from pair enumeration");
            pass+=test;
        }
        file<<k<<'\t'<<n<<'\t'<<pass<<'\t'<<n-pass<<'\n';
    }
}

// One-state projections of the six- and seven-tip literal B32 enumerations.
// A shared right has the same ID in both roles. For the six-leaf case
// test removal of a blocking reservation and for seven test an untied
// but still live middle with unchanged paid totals.
void projection33(bool six,std::ofstream& file){
    Graph g;
    g.spans.resize(2);
    for(U i=0;i<2;++i){g.spans[i].first=i;g.spans[i].end=i+1;}
    Markets list;
    Epoch a;
    a.owned.assign(10,0);a.active.assign(10,0);
    a.count.in={1,1,1,2,3};a.count.out={six?2:1,1,1,2,3};
    if(six){
        list.emplace_back(Live,0,g).initialize({{1,3},{2,4}});
        list.emplace_back(Live,1,g).initialize({{3,7},{5,8},{6,7}});
        for(auto& m:list)for(U r=0;r<m.total();++r){
            auto& slot=m.slots[r];
            U input=m.m==1&&slot.name==3?0:1;
            slot.terms.push_back({input,1,0,slot.name});
        }
    }else{
        list.emplace_back(Live,0,g).initialize({{1,4},{2,5},{3,6}});
        for(U i=0;i<6;++i)list[0].slots[i].terms.push_back({2+i%3,1,0,i+1});
    }
    Epoch b=a;
    U paid=six?1:7;
    b.owned[paid]=b.active[paid]=1;b.count.in[six?0:2]=2;
    Crossings cross(list,10);
    check(cross.repeated==six,"fixture collisions");
    Lane initial;
    for(bool change:{false,true}){
        auto& current=change?b:a;
        auto prior=change?&initial:nullptr;
        Query33 study{list,cross,change?&a:nullptr,current,U(change),nullptr,prior,prior};
        Costs cost{};Times33 t{};
        auto chosen=study(Mode::BuyProbe,cost,t);
        Charges direct{};Reuse fresh{};
        auto ref=evaluate(list,current,direct,fresh);
        vector<Ticket> expected;
        if(change){
            if(six)expected.push_back({1,0,3,11});
            else expected.push_back({0,4,8,35});
        }
        chosen.compare(ref,expected,false);
        check(chosen.live.ids.size()==(six&&!change?2:1)&&cost.conflict==(six&&!change),"retained fixture");
        if(!change&&six){
            auto& r=ref.actions[1]->trials.front();
            check(r.balanced()&&!ref.reserved[1]&&ref.reserved[0]&&
                  joint(list[1],ref.values[1],0,3)==8,"unsafe local prune not exposed");
        }
        if(!six)check(change?(cost.guard&&cost.w.bill.unchanged==0&&cost.w.bill.probes>0):
                      ref.actions[0]->ties.empty(),"false seven-tip hold");
        file<<(six?6:7)<<'\t'<<change<<'\t'<<cost.input<<'\t'<<cost.eligible<<'\t'<<cost.candidates
            <<'\t'<<cost.conflict<<'\t'<<cost.retained<<'\t'<<cost.guard<<'\t'<<cost.w.bill.unchanged
            <<'\t'<<cost.balanced<<'\t'<<(expected.empty()?N(0):expected.front().price)<<'\n';
        if(!change)initial=std::move(chosen);
    }
}
void controls33(const string& out){
    std::ofstream matrix(out+"matrix.tsv"),cases(out+"controls.tsv");
    matrix<<"side\tgraphs\taccept\treject\n";
    cases<<"tips\tgrant\tinput\teligible\tcandidates\tconflict\tretained\tguard\theld\tbuys\tgain\n";
    matrix33(matrix);
    for(bool six:{true,false})projection33(six,cases);
    check(bool(matrix.flush()&&cases.flush()),"control receipts");
}
}
