// Follow-up to the full price refresh. Reprice every physical contact and
// ask whether retaining only the old local decision after a scale check pays.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b29_reply_flow.hpp"
#include "b29_reply_menus.hpp"
#include "b29_reply_prices.hpp"

namespace {
bool buffered=false;
Epoch direct(const Pricer& p,const vector<U>& grants,const Epoch* prior=nullptr){
    Epoch e;
    if(prior)e.owned=prior->owned;
    else e.owned.assign(p.head.size(),0);
    e.owned[0]=1;
    for(U x:grants)e.owned.at(x)=1;
    e.active.reserve(p.tags.size());
    for(U x:p.tags)e.active.push_back(e.owned[x]);
    e.count=p.evaluate(e.owned,true);
    return e;
}

void compare(std::ofstream& out,const Catalogue& data,const string& stage,
             const Epoch& before,const Epoch& after){
    for(U panel=0;panel<PanelCount;++panel){
        auto& menu=data.menus[panel];
        Charges c{};
        Reuse w{};
        auto old=evaluate(menu,before,c,w);
        auto reference=evaluate(menu,after,c,w);
        for(U trial=0;trial<8;++trial)for(U step=0;step<2;++step){
            bool share=(step+trial)%2;
            Charges cost{};
            Reuse decision{};
            Wide start=clock_ns();
            Evaluated answer;
            if(buffered&&share){
                Workspace wip;
                decision.buffer=&wip;
                answer=evaluate(menu,after,cost,decision,&old);
                decision.buffer=nullptr;
            }else answer=evaluate(menu,after,cost,decision,share?&old:nullptr);
            Wide elapsed=clock_ns()-start;
            check(!cost.probes&&!cost.reused&&!cost.hits&&cost.joints==cost.cells,"price cache enabled");
            check(answer==reference,"decision-only mismatch");
            start=clock_ns();
            answer=Evaluated{};
            Wide disposal=clock_ns()-start;
            out<<stage<<'\t'<<labels[panel]<<'\t'<<trial<<'\t'<<step<<'\t'<<share<<'\t'<<after.count.total
               <<'\t'<<cost.terms<<'\t'<<cost.singles<<'\t'<<cost.cells<<'\t'<<decision.tests;
            for(auto n:decision.reasons)out<<'\t'<<n;
            out<<'\t'<<cost.elapsed<<'\t'<<decision.elapsed<<'\t'<<elapsed<<'\t'<<disposal<<'\n';
        }
    }
    check(bool(out.flush()),"local timing ledger");
}

void run(const string& phase,const string& previous,const string& current,
         const N& before,const N& after,const string& scratch,const string& root){
    check(phase=="B28"||phase=="B29","unknown phase");
    Graph g;
    g.read(current+"full/restricted.tsv",after);
    Pricer p{g,scratch,{},{none},{},{}};
    p.read();
    Plan plan(p,current,phase=="B29");
    auto start=direct(p,{});
    check(start.count.total==before,"old count");
    Catalogue catalogue{p,g,start};
    catalogue.build(previous);
    std::ofstream out(root+(buffered?"buffered.tsv":"local.tsv"));
    out<<"stage\tpanel\ttrial\tposition\tshare\tcount\tterms\tsingles\tdots\tratio_tests"
         "\tunchanged\tscaled\trefresh\tmenu_change\tvacant\tprices_ns\tchoose_ns\tevaluate_ns\tdispose_ns\n";
    compare(out,catalogue,"double",start,direct(p,plan.first));
    compare(out,catalogue,"128",start,direct(p,plan.small));
    auto base=direct(p,plan.base);
    compare(out,catalogue,"base",start,base);
    for(U k:{0u,5u}){
        auto& [label,buy]=plan.extensions.at(k);
        compare(out,catalogue,label,base,direct(p,buy,&base));
    }
    vector<U> everything(p.head.size()-1);
    std::iota(everything.begin(),everything.end(),1u);
    auto final=direct(p,everything);
    check(final.count.total==after,"new count");
    compare(out,catalogue,"union",start,final);
    std::cout<<phase<<" local repricing and scale test verified"<<std::endl;
}
}
int main(int argc,char** argv)try{
    buffered=argc==9&&string(argv[8])=="--buffered";
    check(argc==8||buffered,"B28|B29 OLD/ NEW/ OLD_COUNT NEW_COUNT SCRATCH/ OUT/ [--buffered]");
    run(argv[1],argv[2],argv[3],N(argv[4]),N(argv[5]),argv[6],argv[7]);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
