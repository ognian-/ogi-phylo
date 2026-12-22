// Fixed and refreshed histories both buy against the full B23 menu.
#include "b23_enrich_probe.hpp"
namespace {
struct Planner {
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
        // Every A19 production occurs in an old accepting tree. The
        // live menu may have dormant supplement rows from any stage.
        std::ifstream files(root+"full.list");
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
        check(n==42&&menu.size()==expected&&out.flush(),"input menu inventory");
        std::cout<<"inputs\taccepted\tdormant\tpaid\n"<<n<<'\t'<<initial<<'\t'<<menu.size()-initial<<'\t'<<menu.size()<<'\n'<<std::flush;
    }
    struct Item {
        Candidate r;
        std::array<Wide,2> edges;
        bool novel{};
    };
    using Panel=std::array<vector<Item>,2>;
    Panel chosen[4];
    Set blocked;
    std::ofstream stats{root+"wave-selection.tsv"},receipt{root+"wave-probes.tsv"};
    void draw(History& history,U trials,bool current) {
        auto& g=history.g;
        auto& s=history.s;
        const auto& v=g.nodes;
        vector<N> inside(g.spans.size()),outside(g.spans.size());
        for(auto& n:v){inside[n.span]+=n.inside;outside[n.span]+=n.outside;}
        s.eligible.clear();
        for(U i=0;i<v.size();++i)if(s.size(i)>=3)s.eligible.push_back(i);
        s.rng.state=0xad3f285a7ff141c9ULL;
        vector<Item> pool;
        pool.reserve(trials);
        vector<U> order;
        U counts[2][2]{};
        auto label=[&](U i){return current?v[i].span:forward[v[i].span];};
        auto inherited=[&](U i,U j) {
            U a=inverse[label(i)],b=inverse[label(j)];
            return a!=none&&b!=none&&past.s.old.count(Paid::edge(a,b));
        };
        for(U j=0;j<trials;++j) {
            auto t=s.tripod(s.eligible[s.rng.pick(id(s.eligible.size()))]);
            auto actual=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
            check(join(actual,s.out[t.p]).cost==629,"dead source");
            U price=join(s.rotated(t),s.out[t.p]).cost;
            check(price>=629,"strict improvement in follow-up");
            if(price!=629)continue;
            U m=rank(unite(s.label(t.x),s.label(t.z)));
            std::array<Wide,2> edges{Paid::edge(label(t.x),label(t.z)),Paid::edge(label(t.y),m)};
            auto& menu=live.s.old;
            U fresh=(menu.contains(edges[0])?0u:1u)|(menu.contains(edges[1])?0u:2u);
            if(!fresh)continue;
            bool novel=current&&(!inherited(t.x,t.y)||!inherited(t.child,t.z));
            ++counts[novel][fresh==3];
            N l=v[t.x].inside*v[t.z].inside,u=v[t.y].inside*v[t.p].outside;
            N weight=l*u;
            Candidate r{j,t,price,fresh,encode(weight)};
            if(!current)m=m<inverse.size()?inverse[m]:none;
            if(m<inside.size()) {
                if(fresh&1)weight+=l*outside[m];
                if(fresh&2)weight+=u*inside[m];
            }
            r.receiver=encode(weight);
            order.push_back(id(pool.size()));
            pool.push_back({r,edges,novel});
        }
        auto sort=[&](vector<U>& index,auto score) {
            std::sort(index.begin(),index.end(),[&](U i,U j){
                auto a=score(pool[i].r),b=score(pool[j].r);
                return a!=b?a>b:i<j;
            });
        };
        sort(order,[](auto& r){return r.receiver;});
        std::array<Set,4> used;
        auto submit=[&](const Item& o,Set& seen) {
            for(U k=0;k<2;++k)if((o.r.fresh>>k&1)&&seen.count(o.edges[k]))return false;
            for(U k=0;k<2;++k)if(o.r.fresh>>k&1)seen.insert(o.edges[k]);
            return true;
        };
        for(U j:order) {
            auto& o=pool[j];
            U size=o.r.fresh==3;
            auto place=[&](U arm,U quota) {
                auto& target=chosen[arm][size];
                if(target.size()<quota&&submit(o,used[arm]))target.push_back(o);
            };
            place(current?1:0,size?75000:350000);
            if(current)place(o.novel?2:3,size?20000:80000);
        }
        for(U k=0;k<=(current?1u:0u);++k)
            stats<<(current?(k?"new-pool":"old-pool"):"static-pool")<<'\t'<<counts[k][0]<<'\t'<<counts[k][1]
                 <<'\t'<<counts[k][0]+2*counts[k][1]<<"\t-\n"<<std::flush;
        if(!current)return;
        auto commit=[&](const string& arm,Panel& items,Search& graph) {
            std::ofstream menu(root+arm+".tsv");
            menu<<"parent\tleft\tright\n";
            U novel{};
            for(auto& rows:items)for(auto& o:rows) {
                auto& r=o.r;
                auto pair=graph.rules(r.t);
                for(U k=0;k<2;++k)if(r.fresh>>k&1) {
                    blocked.insert(o.edges[k]);pair[k].print(menu);
                }
                novel+=o.novel;
                receipt<<arm<<'\t'<<r.probe<<'\t'<<r.fresh<<'\t'<<o.novel<<'\t'<<r.base<<'\t'<<r.receiver<<'\t';
                r.t.print(receipt);receipt<<'\n';
            }
            check(bool(menu.flush()),"follow-up menu");
            auto a=items[0].size(),b=items[1].size();
            stats<<arm<<'\t'<<a<<'\t'<<b<<'\t'<<a+2*b<<'\t'<<novel<<'\n'<<std::flush;
        };
        for(U arm:{0u,2u})for(U q:{0u,1u}) {
            auto n=std::min(chosen[arm][q].size(),chosen[arm+1][q].size());
            check(n>0,"empty follow-up quota");
            for(U i=0;i<2;++i)chosen[arm+i][q].resize(n);
        }
        commit("S",chosen[0],past.s);commit("V",chosen[1],live.s);
        commit("J",chosen[2],live.s);commit("K",chosen[3],live.s);
        Panel extra;
        vector<U> alternate=order;
        sort(alternate,[](auto& r){return r.base;});
        U slots=0;
        for(U j=0;j<order.size()&&slots<1000000;++j)for(auto k:{order[j],alternate[j]}) {
            auto& o=pool[k];U size=std::popcount(o.r.fresh);
            if(slots+size>1000000||!submit(o,blocked))continue;
            extra[size-1].push_back(o);slots+=size;
        }
        check(slots==1000000,"extension quota");
        commit("M",extra,live.s);
    }
    void run(U expected,U trials) {
        stats<<"arm\tone\ttwo\tslots\tnovel\n";
        receipt<<"arm\tprobe\tfresh\tnovel\tbase\treceiver\tp\tc\tx\ty\tz\n";
        recode(expected);
        draw(past,trials,false);draw(live,trials,true);
        check(stats.flush()&&receipt.flush(),"wave output");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==9,"expected OBS B22 COUNT FULL COUNT PREFIX SPLITS DRAWS");
    Observations obs(argv[1]);
    History past(obs,argv[2],argv[3]),live(obs,argv[4],argv[5]);
    Planner{past,live,argv[6]}.run(std::stoul(argv[7]),std::stoul(argv[8]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
