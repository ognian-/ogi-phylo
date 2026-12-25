#pragma once
// The grammar never changes within a window. A partial snapshot either
// retains all earlier exact exterior values or discards unrequested ones.
// In both cases the stored validity mask is ancestor closed.
struct Access35 {
    Wide probes{},visits{},mark{},down{},products{},added{},valid{},elapsed{},price{},reserve{};
};
struct Cached35 {
    Rights valid;
    Vector out;

    void extend(const Graph& g,const Rights& active,const Vector& inside,const Demand34& d,
                bool retain,Access35& work){
        auto start=clock_ns();
        if(valid.empty()){valid.resize(g.nodes.size());out.resize(g.nodes.size());}
        if(retain){
            bool covered=true;
            for(U i=0;i<valid.size();++i){
                ++work.probes;
                if(d.target[i]&&!valid[i]){covered=false;break;}
            }
            if(covered){
                work.elapsed=clock_ns()-start;
                work.valid=activeCount(valid);
                return;
            }
        }
        // Charge an exact closure whenever an uncovered target exists.
        // Merging two closed sets gives the closed union. A parent can
        // supply an omitted child even if it was marked before this call.
        Rights want=d.valid;
        work.visits=d.reads;
        work.mark=d.elapsed;
        for(U i=0;i<want.size();++i){
            if(retain)want[i]|=valid[i];
            if(want[i]&&!valid[i]){out[i]=0;++work.added;}
        }
        if(work.added){
            if(want.back())out.back()=1;
            for(U i=id(g.nodes.size());i--;){
                if(!want[i])continue;
                auto& v=g.nodes[i];
                work.down+=v.stop-v.start;
                for(U k=v.start;k<v.stop;++k)if(active[k]){
                    auto [x,y]=g.arcs[k];
                    if(want[x]&&!valid[x]){addmul(out[x],out[i],inside[y]);++work.products;}
                    if(want[y]&&!valid[y]){addmul(out[y],out[i],inside[x]);++work.products;}
                }
            }
        }
        valid=std::move(want);
        work.elapsed=clock_ns()-start;
        work.valid=activeCount(valid);
    }

    void verify(const Snapshot& dense,const Demand34& d)const{
        for(U i=0;i<valid.size();++i){
            check(valid[i]||!d.valid[i],"unavailable exterior");
            if(valid[i])check(out[i]==dense.out[i],"wrong cached exterior");
        }
    }
};

struct Windows35 {
    const Graph& g;
    const Markets& all;
    const Banks35& plan;
    const Crossings& cross;
    const Demand34& bound;
    Ledger34& log;
    std::ofstream record,cost,paid;
    Windows35(const Graph& g,const Markets& list,const Banks35& plan,const Crossings& cross,
              const Demand34& bound,Ledger34& log,const string& path)
        :g(g),all(list),plan(plan),cross(cross),bound(bound),log(log),record(path+"queries.tsv"),
         cost(path+"latency.tsv"),paid(path+"window-buys.tsv"){
        record<<"stage\tsequence\tstep\tbank\tmethod\thit\tfilter_scans\tdegree_tests\trequest_scans"
                "\tretained\tpurchases\tprobes\tmark_reads\tread_down\tproducts\tadded\tvalid\n";
        cost<<"stage\tsequence\tstep\tbank\tmethod\tidentity\tfilter\ttarget\tmark\textend\tprice\treserve\n";
        paid<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
    }

    void study(State34& base,Vector& envelope){
        // All banks use this same immutable permission generation. Both
        // sequences request each bank twice, with a consecutive repeat.
        std::array<vector<Ticket>,3> exact;
        std::array<bool,3> known{};
        std::array<string,4> methods={"dense","envelope","minimal","growing"};
        for(string schedule:{"011202","211020"}){
            Cached35 minimal,growing;
            U last=none;
            const Epoch* owner=nullptr;
            for(U j=0;j<schedule.size();++j){
                U bank=schedule[j]-'0';
                std::array<Access35,4> accesses{};
                auto tick=clock_ns();
                bool hit=owner==&base.e&&last==bank;
                owner=&base.e;last=bank;
                Wide identity=clock_ns()-tick;
                Filter34 filter;
                State34 row;
                bool first=!known[bank];
                if(!hit){
                    auto& list=bank==2?all:bank==1?plan.wave:plan.narrow;
                    row.bank=bank;
                    tick=clock_ns();
                    row.demand=Demand34(g.nodes.size());
                    auto init=clock_ns()-tick;
                    std::swap(row.e,base.e);
                    filter.prepare(list,cross,nullptr,row,false,0);
                    std::swap(row.e,base.e);
                    filter.targets+=init;
                    close35(g,base.e.active,row.demand,filter.requests);
                    auto& d=row.demand;
                    if(bank==2)check(d.target==base.demand.target&&d.valid==base.demand.valid,"full bank membership");
                    else if(first)log.bits(d);

                    Charges charge{};Reuse fresh{};
                    auto ref=evaluate(list,base.e,charge,fresh);
                    auto expected=order35(list,ref);
                    if(first){
                        string label=base.name+"-"+std::to_string(bank);
                        for(auto& q:expected)log.record(paid,label,g,list,q);
                        exact[bank]=expected;
                        known[bank]=true;
                    }else check(exact[bank]==expected,"repeated query differs");
                    if(bank==2)check(expected==base.book.purchases,"outer quote changed");

                    for(U k=0;k<4;++k){
                        U i=(j+k+U(schedule.front()-'0'))%4;
                        auto& work=accesses[i];
                        if(i<2)work.valid=i?activeCount(bound.valid):g.nodes.size();
                        else{
                            auto& cache=i==2?minimal:growing;
                            cache.extend(g,base.e.active,base.e.count.in,d,i==3,work);
                            cache.verify(base.e.count,d);
                        }
                        // Execute every local calculation against its own
                        // snapshot. Swap vector ownership only, never copy.
                        State34 priced;
                        priced.book.core=row.book.core;
                        priced.book.live.ids=row.book.live.ids;
                        std::swap(base.e,priced.e);
                        std::swap(priced.carry,priced.e.count);
                        auto& outside=i==1?envelope:i==2?minimal.out:growing.out;
                        if(i)outside.swap(priced.carry.out);
                        filter.evaluate34(list,nullptr,priced);
                        if(i)outside.swap(priced.carry.out);
                        std::swap(priced.carry,priced.e.count);
                        std::swap(base.e,priced.e);
                        work.price=filter.price;work.reserve=filter.reserve;
                        priced.book.compare(ref,expected,false);
                    }
                }else{
                    check(!first,"cache hit before opening");
                    accesses[0].valid=g.nodes.size();
                    accesses[1].valid=activeCount(bound.valid);
                    accesses[2].valid=activeCount(minimal.valid);
                    accesses[3].valid=activeCount(growing.valid);
                }
                for(U i=0;i<4;++i){
                    auto& w=accesses[i];
                    for(auto f:{&record,&cost})
                        *f<<base.name<<'\t'<<schedule<<'\t'<<j<<'\t'<<bank<<'\t'<<methods[i];
                    record<<'\t'<<hit<<'\t'<<filter.bill.w.scans<<'\t'<<filter.bill.degreeTests<<'\t'<<filter.scans
                          <<'\t'<<filter.bill.retained<<'\t'<<exact[bank].size();
                    for(Wide k:{w.probes,w.visits,w.down,w.products,w.added,w.valid})record<<'\t'<<k;
                    record<<'\n';
                    for(Wide k:{identity,filter.filtering,filter.targets,w.mark,w.elapsed,w.price,w.reserve})cost<<'\t'<<k;
                    cost<<'\n';
                }
            }
        }
        check(bool(record.flush()&&cost.flush()&&paid.flush()),"window output");
    }
};
