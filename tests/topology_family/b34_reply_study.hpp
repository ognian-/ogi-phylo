#pragma once
namespace {
struct Ledger34 {
    std::ofstream kept,choices,basket,tasks,price,index,roles,mask;
    explicit Ledger34(const string& out):kept(out+"kept.tsv"),choices(out+"choices.tsv"),basket(out+"basket.tsv"),
          tasks(out+"requests.tsv"),price(out+"local.tsv"),index(out+"envelope.tsv"),roles(out+"roles.tsv"),
          mask(out+"mask.bin",std::ios::binary){
        kept<<"stage\tmarkets\n";
        choices<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
        basket<<"stage\tmarket\tmiddle\tl0\tu0\tl1\tu1\tquote\n";
        tasks<<"stage\tbank\tmode\treset\tmiddle\tparents\trequested\tmarked\treads\tactive_reads"
               "\tinherited\tprior_positive\trestored\tnew_positive\tomitted_positive\tdropped\tdropped_positive"
               "\tnew_inputs\tnew_parents\trestore_products\tsame\tcopied\n";
        price<<"stage\trebuild\tguard\tinput\teligible\tcandidates\tconflicts\tretained\tfilter_scans\tdegree_tests"
               "\tcached\tlinks\tjoins\trequest_scans\tupper_names\tupper_terms\tseen\tmatched\theld"
               "\tstate_tests\tinput_tests\tterms\tsingles\tdots\tcomparisons\tpurchases\n";
        index<<"middle\tparents\trequested\tmarked\treads\tupper_terms\n";
        roles<<"market\tmiddle\tbegin\twidth\tupper\tproduct\tparent\tsibling\tstate\n";
        std::cout<<"stage\tmarket\tmiddle\tinside\toutside\tlower\tupper\n";
    }
    void bits(const Demand34& d){
        auto packed=d.target;
        for(U i=0;i<packed.size();++i)packed[i]|=d.valid[i]<<2;
        mask.write(reinterpret_cast<const char*>(packed.data()),packed.size());
        check(bool(mask.flush()),"mark ledger");
    }
    void store(const State34& state,const Graph& g,const Markets& list){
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
        auto& ids=state.book.live.ids;
        if(ids.empty())kept<<'-';
        for(U k=0;k<ids.size();++k)kept<<(k?",":"")<<ids[k]<<':'<<int(state.book.core[k]);
        kept<<'\n';
        for(auto& q:state.book.purchases)record(choices,state.name,g,list,q);
        check(bool(std::cout.flush()&&kept.flush()&&choices.flush()&&basket.flush()),"vector output");
    }
    void record(std::ofstream& file,const string& name,const Graph& g,const Markets& list,const Ticket& q){
        auto& m=list[q.id];
        auto a=m.name(q.a),b=m.name(q.b);
        file<<name<<'\t'<<q.id<<'\t'<<g.spans[m.m].label<<'\t'<<a.l<<'\t'<<a.u
            <<'\t'<<b.l<<'\t'<<b.u<<'\t'<<q.price<<'\n';
    }

    void log(const State34& now,const Filter34& q,const Source34& src,U mode,bool reset){
        auto& d=now.demand;
        auto& p=q.bill;
        auto& b=p.w.bill;
        tasks<<now.name<<'\t'<<now.bank<<'\t'<<mode<<'\t'<<reset;
        for(Wide k:{q.mid,q.upper,q.requests,Wide(activeCount(d.valid)),d.reads,d.links,
           src.inherited,src.inheritedPositive,src.restored,src.restoredPositive,src.revived,src.dropped,src.lostPositive,
           src.newActive,src.newParents,src.edgesToRestore,src.unchanged,src.copied})tasks<<'\t'<<k;
        tasks<<'\n';
        price<<now.name<<'\t'<<q.cold<<'\t'<<q.reuse;
        for(Wide k:{p.input,p.eligible,p.candidates,p.conflict,p.retained,p.w.scans,p.degreeTests,p.cached,p.probes,
                    p.collisions,q.scans,q.slots,q.terms,q.seen,q.matched,q.same,b.checks,b.probes,b.w.terms,b.w.singles,
                    b.w.dots,p.w.compares,Wide(now.book.purchases.size())})price<<'\t'<<k;
        price<<'\n';
        bits(now.demand);
        check(bool(tasks.flush()&&price.flush()),"request ledgers");
    }
    void staticBound(const Graph& g,const Markets& list,Demand34& d,Audit& out){
        auto start=clock_ns();
        Wide terms=0;
        d.target.resize(g.nodes.size());
        for(auto& m:list){
            for(U s=m.begin;s<m.begin+m.width;++s)d.target[s]|=1;
            for(U j=m.nlower;j<m.total();++j)for(auto& t:m.slots[j].terms){
                ++terms;d.target[t.x]|=2;
            }
        }
        d.close(g,nullptr);
        out.timing("start","setup","envelope",clock_ns()-start);
        Wide mid=0,upper=0,used=0;
        for(auto q:d.target){mid+=bool(q&1);upper+=bool(q&2);used+=bool(q);}
        index<<mid<<'\t'<<upper<<'\t'<<used<<'\t'<<activeCount(d.valid)<<'\t'<<d.reads<<'\t'<<terms<<'\n';
        bits(d);
        for(U i=0;i<list.size();++i){
            auto& m=list[i];
            for(U j=m.nlower;j<m.total();++j)for(auto& t:m.slots[j].terms){
                roles<<i<<'\t'<<g.spans[m.m].label<<'\t'<<m.begin<<'\t'<<m.width<<'\t'<<m.slots[j].name<<'\t'
                     <<t.j<<'\t'<<t.x<<'\t'<<t.y<<'\t'<<t.s<<'\n';
            }
        }
        check(bool(roles.flush()&&index.flush()),"static receipts");
    }
};
}
