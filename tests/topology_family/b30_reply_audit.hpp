#pragma once
namespace {
struct Ledger30 {
    std::ofstream catalog,index,speed,work,stale,samples;
    explicit Ledger30(const string& path):catalog(path+"catalog.tsv"),index(path+"prepare.tsv"),
        speed(path+"trials.tsv"),work(path+"methods.tsv"),stale(path+"equalities.tsv"),samples(path+"examples.tsv"){
        index<<"stage\tpanel\tmethod\tprobes\tduplicates\tbytes\tcpu_ns\n";
        speed<<"stage\tpanel\ttrial\tposition\tmethod\tcompute_ns\tdispose_ns\n";
        work<<"stage\tpanel\tmethod\tterms\tsingles\tdots\tcells\tvector_aliases\tcopies\tzero"
              "\tprobes\trejected\tfactor_tests\tsupport_checks\tcertified\tcovered\tidentity"
              "\tprice_tests\tunchanged\tscaled\trefresh\tmenu_change\tvacant\n";
        stale<<"stage\tpanel\tretained\tduplicated\twrong\tbroken_markets\tmissed_scale"
               "\trole_candidates\tbad_roles\tsplit_roles\n";
        samples<<"stage\tpanel\tmarket\tmiddle\tcategory\twidth\tlower\tproof\tdecision";
        for(auto age:{"before","after"})
            for(auto field:{"enabled","in","out","mass","single","contact","price","offers"})
                samples<<'\t'<<age<<'_'<<field;
        samples<<'\n';
    }
    void flush(){
        check(catalog.flush()&&index.flush()&&speed.flush()&&work.flush()&&stale.flush()&&samples.flush(),
              "price audit write");
    }
    void meter(const string& stage,const string& panel,U method,const Effort& t){
        work<<stage<<'\t'<<panel<<'\t'<<method30[method];
        for(auto value:{t.terms,t.singles,t.dots,t.cells,t.aliases,t.copied,t.zero,t.steps,t.rejected,
                        t.factors,t.supported,t.certified,t.certifiedCells,t.identity,t.ratios})work<<'\t'<<value;
        for(auto v:t.reasons)work<<'\t'<<v;
        work<<'\n';
    }
    void sample(const Table& t){
        auto column=[&](const auto& list){
            samples<<'\t';
            if(list.empty())samples<<'-';
            for(U j=0;j<list.size();++j){if(j)samples<<',';samples<<list[j];}
        };
        column(vector<U>(t.enabled.begin(),t.enabled.end()));
        column(t.in);column(t.out);column(t.mass);column(t.single);
        column(t.contact);column(t.price);column(t.offers);
    }
    void failures(const string& stage,const string& panel,const Graph& g,const Markets& list,
                  const Evaluated& prior,const Evaluated& current,const Prepared& old){
        Wide cells=0,duplicates=0,errors=0,broken=0,missed=0,tried=0,bad=0,split=0;
        TestSpace space;
        std::set<string> done;
        for(U i=0;i<list.size();++i){
            auto& m=list[i];auto& a=prior.values[i];auto& b=current.values[i];
            if(!b.live())continue;
            Effort probe;
            Reason proof=space.certify(m,a,b,probe);
            Reuse direct{};
            direct.buffer=&space.scratch;
            Reason decision=reusable(a,b,direct);
            if(proof==Scale||proof==Unchanged)check(proof==decision,"nonuniform scaling");
            bool missedScale=proof==Changed&&(decision==Scale||decision==Unchanged);
            missed+=missedScale;
            Wide changed=0,invalid=0;
            for(U r=0;r<m.total();++r)if(b.enabled[r]&&old.rows[i][r]!=r){
                ++tried;
                U rep=old.rows[i][r];
                if(!b.enabled[rep]||!sameRole(b,m.width,r,rep)){
                    ++bad;
                    if(b.enabled[rep]){++split;++invalid;}
                }
            }
            // Compare only surviving contacts. Choose the first current
            // member of each old price class, even if its old head retired.
            std::map<N,U> head;
            for(U q=0;q<m.cells();++q)if(b.enabled[m.low(q)]&&b.enabled[m.high(q)]){
                ++cells;
                auto [it,inserted]=head.emplace(a.contact[q],q);
                if(inserted)continue;
                ++duplicates;
                if(b.contact[it->second]!=b.contact[q])++changed;
            }
            check(!changed||(proof!=Scale&&proof!=Unchanged),"unsafe proof");
            broken+=changed>0;errors+=changed;
            auto example=[&](string category){
                if(m.cells()>256||!done.insert(category).second)return;
                samples<<stage<<'\t'<<panel<<'\t'<<i<<'\t'<<g.spans[m.m].label<<'\t'<<category<<'\t'
                       <<m.width<<'\t'<<m.nlower<<'\t'<<proof<<'\t'<<decision;
                sample(a);sample(b);samples<<'\n';
            };
            if(proof==Unchanged)example("unchanged");
            if(proof==Scale)example("scaled");
            if(missedScale)example("missed");
            if(changed)example("split");
            if(invalid)example("invalid");
            if(decision==Menu)example("menu");
        }
        stale<<stage<<'\t'<<panel<<'\t'<<cells<<'\t'<<duplicates<<'\t'<<errors<<'\t'<<broken
             <<'\t'<<missed<<'\t'<<tried<<'\t'<<bad<<'\t'<<split<<'\n';
    }
    Reuse benchmark(const string& stage,const string& panel,const Markets& list,const Epoch& e,
                    const Evaluated& prior,const Evaluated& reference,const Prepared& saved,U rotation){
        std::array<Effort,Methods30> first{};
        for(U round=0;round<Methods30;++round)for(U step=0;step<Methods30;++step){
            U method=(round+step+rotation)%Methods30;
            Effort meter{};
            Wide start=clock_ns();
            auto answer=runners30[method](list,e,prior,saved,meter);
            Wide elapsed=clock_ns()-start;
            check(answer==reference,"numeric price, menu, lead, tie, reply or reservation mismatch");
            start=clock_ns();answer=Evaluated{};Wide dispose=clock_ns()-start;
            speed<<stage<<'\t'<<panel<<'\t'<<round<<'\t'<<step<<'\t'<<method30[method]<<'\t'
                 <<elapsed<<'\t'<<dispose<<'\n';
            if(!round)first[method]=meter;
            else check(first[method]==meter,"method work differs");
        }
        for(U k=0;k<Methods30;++k){
            auto& w=first[k];
            check(w.cells==w.dots+w.copied+w.zero+w.identity&&w.cells==first[Direct30].cells,
                  "incomplete price table");
            if(k!=Direct30)for(U j=0;j<Reasons;++j)
                check(w.reasons[j]==first[Post30].reasons[j],"inconsistent reuse decision");
            meter(stage,panel,k,w);
        }
        Reuse post{};
        post.tests=first[Post30].ratios;
        for(U j=0;j<Reasons;++j)post.reasons[j]=first[Post30].reasons[j];
        return post;
    }
};
}
