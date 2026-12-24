// Exploratory follow-up. Hold the state proof and tie handling fixed
// while changing only the way exact contact prices are materialized.
#pragma once
namespace {
struct Joint30 {
    std::ofstream build,trials;
    explicit Joint30(const string& path):build(path+"linear.tsv"),trials(path+"joint.tsv"){
        build<<"stage\tpanel\tcomparisons\tduplicates\tbytes\tcpu_ns\n";
        trials<<"stage\tpanel\ttrial\tposition\tmethod\tterms\tdots\tcopies\tzero\tidentity"
                "\tvector_aliases\tprobes\tfactor_tests\tprice_tests\tcertified\tcovered"
                "\tcompute_ns\tdispose_ns\n";
    }

    // Only the two ambiguous panels have fixed full rectangles of <=64
    // cells. A short exact scan can replace the temporary ordered map.
    void prepare(const string& stage,const string& panel,const Evaluated& book,const Prepared& old){
        Wide tick=clock_ns(),probes=0,duplicates=0;
        Index30 data;
        data.reserve(book.values.size());
        Wide bytes=data.capacity()*sizeof(vector<U>);
        for(auto& t:book.values){
            auto& to=data.emplace_back(t.contact.size());
            bytes+=to.capacity()*sizeof(U);
            for(U q=0;q<to.size();++q){
                U i=0;
                for(;i<q;++i){
                    ++probes;
                    if(t.contact[i]==t.contact[q])break;
                }
                to[q]=i;
                duplicates+=i<q;
            }
        }
        auto elapsed=clock_ns()-tick;
        check(data==old.prices,"different equal-price index");
        build<<stage<<'\t'<<panel<<'\t'<<probes<<'\t'<<duplicates<<'\t'<<bytes<<'\t'<<elapsed<<'\n';
        check(bool(build.flush()),"linear ledger");
    }

    void compare(const string& stage,const string& panel,const Markets& list,const Epoch& e,
                 const Evaluated& previous,const Evaluated& exact,const Prepared& old,U rotation){
        constexpr std::array methods={pricePanel<Proof30>,pricePanel<Current30,true>,
                                      pricePanel<Prior30,true>,pricePanel<Factor30>};
        constexpr std::array names={"proof","current","prior","factor"};
        for(U trial=0;trial<8;++trial)for(U step=0;step<methods.size();++step){
            U k=(rotation+trial+step)%methods.size();
            Wide start=clock_ns();
            Effort cost{};
            auto result=methods[k](list,e,previous,old,cost);
            Wide elapsed=clock_ns()-start;
            check(result==exact,"combined price and decision shortcut mismatch");
            start=clock_ns();result=Evaluated{};Wide dispose=clock_ns()-start;
            trials<<stage<<'\t'<<panel<<'\t'<<trial<<'\t'<<step<<'\t'<<names[k];
            for(auto value:{cost.terms,cost.dots,cost.copied,cost.zero,cost.identity,cost.aliases,
                            cost.steps,cost.factors,cost.ratios,cost.certified,cost.certifiedCells})
                trials<<'\t'<<value;
            trials<<'\t'<<elapsed<<'\t'<<dispose<<'\n';
        }
        check(bool(trials.flush()),"joint ledger");
    }
};
}
