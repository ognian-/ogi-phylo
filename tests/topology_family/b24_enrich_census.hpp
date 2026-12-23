#pragma once
#include "b23_enrich_probe.hpp"
namespace {
struct Census {
    History& past;
    History& live;
    string root;
    using Set=std::unordered_set<Wide>;
    std::unordered_map<Mask,U,Hash> lookup;
    U rank(const Mask& key) {
        auto [p,_]=lookup.emplace(key,id(lookup.size()));
        return p->second;
    }
    vector<U> forward,inverse;
    void recode(U expected) {
        const auto& g=live.g;
        lookup.reserve(700000);
        for(auto& sp:g.spans)rank(sp.m);
        inverse.assign(g.spans.size(),none);
        for(auto& sp:past.g.spans) {
            U i=rank(sp.m);
            check(i<g.spans.size(),"lost old span");
            inverse[i]=id(forward.size());forward.push_back(i);
        }
        auto& menu=live.s.old;
        auto initial=menu.size();
        std::ofstream out(root+"dormant.tsv");
        out<<"parent\tleft\tright\n";
        // Every B23 first production occurs in an old accepting tree. The
        // live menu may have dormant supplement rows from any stage.
        std::ifstream files(root+"old.list");
        U n=0;
        string path;
        while(std::getline(files,path)) {
            if(!n++) {
                std::ifstream grammar(path);
                string row;
                std::getline(grammar,row);
                check(row=="state\tmask\tnamed_count\tchildren","historical grammar");
                vector<U> ids;
                ids.reserve(320000);
                while(std::getline(grammar,row)) {
                    const char *p=row.data(),*end=p+row.size();
                    check(number(p,end)==ids.size()&&p!=end&&*p++=='\t',"id");
                    ids.push_back(rank(mask(field(p,end))));field(p,end);
                    if(p!=end&&*p=='-')continue;
                    while(p!=end) {
                        auto i=number(p,end);
                        check(p!=end&&*p++=='/',"slash");
                        auto j=number(p,end);
                        check(i<ids.size()&&j<ids.size()&&menu.count(Paid::edge(ids[i],ids[j])),
                              "lost original grammar production");
                        if(p!=end)check(*p++==',',"comma");
                    }
                }
                check(grammar.eof(),"grammar read");
                continue;
            }
            std::ifstream in(path);string row;std::getline(in,row);
            check(row=="parent\tleft\tright","menu header");
            while(std::getline(in,row)) {
                const char *p=row.data(),*end=p+row.size();
                field(p,end);
                U i=rank(mask(field(p,end))),j=rank(mask(std::string_view(p,end-p)));
                if(menu.insert(Paid::edge(i,j)).second)out<<row<<'\n';
            }
            check(in.eof(),"menu read");
        }
        check(n==7&&menu.size()==expected&&out.flush(),"input menu inventory");
        std::cout<<"inputs\taccepted\tdormant\tpaid\n"<<n<<'\t'<<initial<<'\t'<<menu.size()-initial<<'\t'<<menu.size()<<'\n'<<std::flush;
    }
};
}
