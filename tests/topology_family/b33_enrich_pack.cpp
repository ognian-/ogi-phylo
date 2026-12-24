// Pack the B33 union of named splits. The native parser ignores the placeholder
// count field. No score, count or physical state survives this conversion.
// Feed the smallest child in descending order within a parent so native
// sorted-list insertion only inspects the head.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <numeric>
namespace {
struct Union {
    vector<Mask> keys;
    vector<string> labels;
    std::unordered_map<Mask,U,HashLabel> ids;
    vector<vector<Arc>> rights;
    U rank(std::string_view text){
        auto m=mask(text);
        auto [p,ok]=ids.emplace(m,id(keys.size()));
        if(ok){keys.push_back(m);labels.emplace_back(text);rights.emplace_back();}
        return p->second;
    }
    U add(const char* path){
        U added{};
        std::ifstream input(path);
        string line;
        std::getline(input,line);check(line=="parent\tleft\tright","menu header");
        while(std::getline(input,line)){
            const char *p=line.data(),*end=p+line.size();
            U i=rank(field(p,end)),x=rank(field(p,end)),y=rank(std::string_view(p,end-p));
            check(keys[x]<keys[y]&&keys[y]<keys[i],"mask order");
            rights[i].push_back({x,y});
            ++added;
        }
        check(input.eof(),"menu parse");
        return added;
    }
    void write(const char* path,U grants) {
        vector<U> perm(keys.size()),inverse(keys.size());
        std::iota(perm.begin(),perm.end(),0);
        std::sort(perm.begin(),perm.end(),[&](U a,U b){return keys[a]<keys[b];});
        for(U i=0;i<perm.size();++i)inverse[perm[i]]=i;
        U tips=0,maximum=0;
        Wide count=0,squares=0;
        std::ofstream out(path);
        out<<"state\tmask\tnamed_count\tchildren\n";
        for(U i=0;i<perm.size();++i){
            U node=perm[i];
            out<<i<<'\t'<<labels[node]<<"\t1\t";
            auto& row=rights[node];
            if(row.empty()){
                check(bits(keys[node])==1,"missing interior");
                ++tips;out<<'-';
            }else{
                for(auto& [x,y]:row){
                    x=inverse[x];y=inverse[y];
                    check(x<y&&y<i,"parent rank");
                }
                std::sort(row.rbegin(),row.rend());
                row.erase(std::unique(row.begin(),row.end()),row.end());
                for(U k=0;k<row.size();++k){
                    if(k)out<<',';
                    out<<row[k].x<<'/'<<row[k].y;
                }
                maximum=std::max(maximum,id(row.size()));
                count+=row.size();
                squares+=row.size()*(row.size()-1)/2;
            }
            out<<'\n';
        }
        check(out.flush()&&tips==297&&count==32600331+grants,"inventory mismatch");
        std::cout<<"clades\tsplits\tmax_degree\tascending_comparisons\tdescending_comparisons\n"
                 <<keys.size()<<'\t'<<count<<'\t'<<maximum<<'\t'<<squares<<'\t'
                 <<count-(keys.size()-tips)<<'\n';
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"B32 COUNT DORMANT CLAIMS PACKED");
    Graph g;g.read(argv[1],N{argv[2]});
    Union u;
    u.ids.reserve(800000);
    for(auto& s:g.spans)u.rank(s.label);
    for(auto& n:g.nodes)for(U i=n.start;i<n.stop;++i){
        auto [a,b]=g.arcs[i];
        u.rights[n.span].push_back({g.nodes[a].span,g.nodes[b].span});
    }
    u.add(argv[3]);
    U grants=u.add(argv[4]);
    u.write(argv[5],grants);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
