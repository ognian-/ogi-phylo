// Historic local and receiving-span controls use every neutral draw,
// including spans B22 already owns. The exploratory extension has its
// own budget and skips splits already offered by the comparison arms.
#include "b23_enrich_probe.hpp"
namespace {
struct Planner {
    History& h;
    string root;
    using Set=std::unordered_set<Wide>;
    std::unordered_map<Mask,U,Hash> lookup;
    U rank(const Mask& key) {
        auto [p,_]=lookup.emplace(key,id(lookup.size()));
        return p->second;
    }
    void run(U extension) {
        lookup.reserve(700000);
        for(auto& sp:h.g.spans)rank(sp.m);
        Set pooled;
        pooled.reserve(2*extension);
        U limit{};
        for(auto arm:{"C","W","F","A","D","H","X","I"}) {
            std::ifstream in(root+arm+".tsv");
            string p,a,b;
            std::getline(in,p);check(p=="parent\tleft\tright","menu header");
            U n=0;
            while(in>>p>>a>>b) {
                U l=rank(mask(a)),r=rank(mask(b));
                pooled.insert(Paid::edge(l,r));++n;
            }
            if(string(arm)=="C")limit=n/2;
            if(string(arm)=="C"||string(arm)=="W"||string(arm)=="F"||string(arm)=="A")
                check(limit&&n==2*limit,"unequal cohort");
            check(in.eof(),"input");
        }
        vector<Candidate> offers;
        offers.reserve(12000000);
        Reader reader(root+"neutral.tsv");
        Candidate r{};
        while(reader.next(r)) {
            check(r.fresh>0&&r.fresh<=3&&r.cost==629,"expected neutral trial");
            offers.push_back(r);
        }
        struct Key {Wide score;U index;bool operator<(const Key& k) const {
            return score!=k.score?score>k.score:index<k.index;
        }};
        std::array<vector<Key>,2> order;
        for(auto& v:order)v.reserve(offers.size());
        for(U j=0;j<offers.size();++j) {
            order[0].push_back({offers[j].base,j});
            order[1].push_back({offers[j].receiver,j});
        }
        std::ofstream log(root+"positions.tsv"),stats(root+"ranked.tsv");
        log<<"arm\tprobe\trank\tfrom\tfresh\n";stats<<"arm\tdraws\tpurchases\tone\ttwo\tslots\n";
        string names="LRE";
        auto emit=[&](U k,Set& seen,U cap) {
            std::ofstream out(root+names[k]+".tsv");
            out<<"parent\tleft\tright\n";
            U taken=0,one=0,two=0;
            auto submit=[&](U role,U j) {
                auto& q=offers[order[role][j].index];
                if(k<2&&q.fresh!=3)return;
                U size=std::popcount(q.fresh);
                if(size+2*two+one>cap)return;
                auto [x,z,y]=h.key(q.t);
                auto& s=h.s;
                auto middle=rank(unite(s.label(q.t.x),s.label(q.t.z)));
                Wide keys[2]{Paid::edge(x,z),Paid::edge(y,middle)};
                for(U i=0;i<2;++i)if((q.fresh>>i&1)&&seen.count(keys[i]))return;
                auto rules=s.rules(q.t);
                for(U i=0;i<2;++i)if(q.fresh>>i&1) {
                    seen.insert(keys[i]);pooled.insert(keys[i]);rules[i].print(out);
                }
                log<<names[k]<<'\t'<<q.probe<<'\t'<<j<<'\t'<<names[role]<<'\t'<<q.fresh<<'\n';
                size==1?++one:++two;
                ++taken;
            };
            for(U j=0;j<offers.size()&&2*two+one<cap;++j) {
                if(k<2)submit(k,j);
                else {submit(1,j);submit(0,j);}
            }
            stats<<names[k]<<'\t'<<offers.size()<<'\t'<<taken<<'\t'<<one<<'\t'<<two<<'\t'<<2*two+one<<'\n'<<std::flush;
            check(bool(out.flush())&&2*two+one==cap,"purchase quota");
        };
        for(U i=0;i<2;++i) {
            std::sort(order[i].begin(),order[i].end());
            Set used;
            emit(i,used,2*limit);
        }
        emit(2,pooled,extension);
        check(log.flush()&&stats.flush(),"receipts");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"expected OBS GRAMMAR COUNT PREFIX SLOTS");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    Planner{history,argv[4]}.run(std::stoul(argv[5]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
