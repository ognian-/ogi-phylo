// Supplemental analysis of observed fresh splits. No enlarged charts.
#include "b22_enrich_targets.hpp"
#include <unordered_map>
namespace {
struct Hash {
    size_t operator()(const Rule& q) const {
        size_t v=0;
        for(auto& mask:{q.l,q.r})for(auto part:mask)
            v=(v^part)*0x9e3779b97f4a7c15ULL;
        return v^(v>>32);
    }
};
struct Query {
    string arm;
    U index;
    vector<Rule> need;
    U matches{},strong{};
};
struct Coverage {
    Basis& b;
    vector<Query> queries;
    std::unordered_map<Rule,vector<Arc>,Hash> ref;
    void read(string tag) {
        auto folder=b.folder+tag+"/";
        std::ifstream log(folder+"paths.tsv"),rules(folder+"B.tsv");
        string line;
        std::getline(log,line);std::getline(rules,line);
        U count=0;
        while(std::getline(log,line)) {
            auto pos=line.rfind('\t');
            check(pos!=string::npos,"bad package");
            U n=std::stoul(line.substr(pos+1));
            check(n==1||n==2,"bad split count");
            Query q{tag,count++};
            for(U j=0;j<n;++j) {
                string p,l,r;
                check(bool(rules>>p>>l>>r),"split read");
                Rule v(mask(l),mask(r));
                ref[v].push_back({id(queries.size()),j});
                q.need.push_back(v);
            }
            queries.push_back(std::move(q));
        }
        check(!(rules>>line),"trailing split");
    }
    void run() {
        for(auto tag : {"P","U","B"})read(tag);
        for(auto& r:b.bank) {
            auto pair=b.s.rules(r.t);
            for(U j:{0,1}) {
                auto pos=ref.find(pair[j]);
                if(pos==ref.end())continue;
                auto& other=pair[1-j];
                const bool free=b.s.known(other)||b.paid.contains(other);
                for(auto [i,k]:pos->second) {
                    auto& q=queries[i];
                    q.matches|=1u<<k;
                    if(free||(q.need.size()==2&&q.need[1-k]==other))q.strong|=1u<<k;
                }
            }
        }
        std::ofstream out(b.folder+"coverage.tsv");
        out<<"arm\trow\tsize\tobserved\tcertified\n";
        for(auto& q:queries)
            out<<q.arm<<'\t'<<q.index<<'\t'<<q.need.size()<<'\t'
               <<std::popcount(q.matches)<<'\t'<<std::popcount(q.strong)<<'\n';
        check(bool(out.flush()),"coverage report");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==7,"OBS GRAMMAR COUNT A20/ A21/ OUTPUT/");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Basis b(h,argv[4],argv[5],argv[6]);
    Coverage c{b};
    c.run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
