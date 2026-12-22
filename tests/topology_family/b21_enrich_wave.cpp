// Adaptive donor experiment. Both donor grammars propose against the
// identical full B21 menu, including its non-accepting purchases.
#define main archived_search_driver
#include "a19_enrich.cpp"
#undef main
namespace {
struct Choice {
    Tripod t;
    U probe{};
    N local, join_mass;
    vector<Rule> fresh;
};
struct Donor {
    Graph g;
    vector<Response> profiles;
    static vector<Response> build(Graph& graph,const Observations& obs,const char* path,const char* count) {
        graph.read(path,N{count});
        graph.reverse();
        vector<Response> x;
        x.reserve(graph.nodes.size());
        for(auto& n:graph.nodes) {
            if(n.start==n.stop)x.push_back(obs.tips[singleton(graph.spans[n.span].m)+1]);
            else {
                auto [a,b]=graph.arcs[n.start];
                x.push_back(join(x[a],x[b]));
            }
        }
        return x;
    }
    Search s;
    Donor(const Observations& obs,const char* path,const char* count)
        :profiles(build(g,obs,path,count)),s(g,profiles,obs) {
        s.rng.state=0x9fe48c74f82fead1ULL;
        s.eligible.clear();
        for(U i=0;i<g.nodes.size();++i)if(s.size(i)>=3)s.eligible.push_back(i);
    }
};
struct Wave {
    const Search& full;
    std::set<Rule> paid;
    string prefix;
    using List=vector<Choice>;
    using Slots=std::array<vector<U>,2>;
    List pool[2];
    Slots picks[6];
    void remember(const string& path) {
        std::ifstream in(path);
        string p,a,b;
        std::getline(in,p);
        check(p=="parent\tleft\tright","split menu");
        while(in>>p>>a>>b) {
            Rule r(mask(a),mask(b));
            if(!full.known(r))paid.insert(r);
        }
        check(in.eof(),"input menu");
    }
    void proposals(U i,Search& s,U trials) {
        auto& stream=pool[i];
        for(U probe=0;probe<trials;++probe) {
            auto t=s.tripod(s.eligible[s.rng.pick(id(s.eligible.size()))]);
            auto realized=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
            check(join(realized,s.out[t.p]).cost==629,"dead draw");
            auto price=join(s.rotated(t),s.out[t.p]).cost;
            check(price>=629,"strict improvement requires verification");
            if(price!=629)continue;
            Choice c{};
            c.t=t;c.probe=probe;
            auto offered=s.rules(t);
            const bool low=!full.known(offered[0])&&!paid.contains(offered[0]);
            const bool high=!full.known(offered[1])&&!paid.contains(offered[1]);
            if(!low&&!high)continue;
            if(low)c.fresh.push_back(offered[0]);
            if(high)c.fresh.push_back(offered[1]);
            const auto& g=s.g;
            auto& outside=g.nodes[t.p].outside;
            auto& sibling=g.nodes[t.y].inside;
            N lower=g.nodes[t.x].inside*g.nodes[t.z].inside;
            N upper=outside*sibling;
            c.local=lower*upper;
            // Exposure at the middle receiving span in the CURRENT donor.
            // These are prospective multiplicities. Repricing decides
            // which sibling + shifted response combinations actually tie.
            auto middle=s.span(unite(s.label(t.x),s.label(t.z)));
            c.join_mass=c.local;
            if(middle!=none) {
                auto& row=g.spans[middle];
                for(U j=row.first;j<row.end;++j) {
                    if(low)addmul(c.join_mass,lower,g.nodes[j].outside);
                    if(high)addmul(c.join_mass,upper,g.nodes[j].inside);
                }
            }
            stream.push_back(std::move(c));
        }
    }
    void select(U arm) {
        auto& list=pool[arm/3];
        vector<U> order;
        for(U i=0;i<list.size();++i)order.push_back(i);
        if(arm%3)std::stable_sort(order.begin(),order.end(),[&](U a,U b) {
            if(arm%3==2&&list[a].join_mass!=list[b].join_mass)
                return list[a].join_mass>list[b].join_mass;
            return list[a].local>list[b].local;
        });
        std::set<Rule> used;
        for(U k:order) {
            auto& v=list[k];
            bool overlap=false;
            for(auto& r:v.fresh)if(used.contains(r))overlap=true;
            if(overlap)continue;
            for(auto& r:v.fresh)used.insert(r);
            picks[arm][v.fresh.size()-1].push_back(k);
        }
    }
    void run(Search& frozen,Search& adaptive,U trials,U cap) {
        proposals(0,frozen,trials);proposals(1,adaptive,trials);
        for(U arm=0;arm<6;++arm)select(arm);
        std::ofstream out(prefix+"wave-selection.tsv"), audit(prefix+"wave-draws.tsv");
        out<<"arm\tdraws\teligible\tsize\tavailable\ttaken\n";
        audit<<"arm\tprobe\tparent\tchild\tx\ty\tz\tadded\tlocal\tjunction\n";
        for(U arm=0;arm<6;++arm) {
            auto tag=string(arm/3?"A":"F")+std::to_string(arm%3);
            std::ofstream file(prefix+tag+".tsv");
            file<<"parent\tleft\tright\n";
            for(U t:{0,1}) {
                U n=cap;
                for(auto& v:picks)n=std::min(n,id(v[t].size()));
                check(n,"empty matched budget");
                out<<tag<<'\t'<<trials<<'\t'<<pool[arm/3].size()<<'\t'<<t+1<<'\t'
                   <<picks[arm][t].size()<<'\t'<<n<<'\n';
                for(U j=0;j<n;++j) {
                    auto& c=pool[arm/3][picks[arm][t][j]];
                    for(auto& r:c.fresh)r.print(file);
                    audit<<tag<<'\t'<<c.probe<<'\t';c.t.print(audit);
                    audit<<'\t'<<c.fresh.size()<<'\t'<<c.local<<'\t'<<c.join_mass<<'\n';
                }
            }
            check(bool(file.flush()),"selection");
        }
        check(out.flush()&&audit.flush(),"matched draws");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==10,"OBS OLD N0 FULL N1 OLD/ NEW/ TRIALS LIMIT");
    Observations obs(argv[1]);
    Donor old(obs,argv[2],argv[3]),full(obs,argv[4],argv[5]);
    Wave w{full.s,{},argv[7]};
    for(auto tag : {"A.tsv","B.tsv"})w.remember(string(argv[6])+tag);
    for(auto tag : {"Na","Nb","Ua","Ub","Ra","Rb","Sa","Sb","extra"})
        w.remember(string(argv[7])+tag+".tsv");
    w.run(old.s,full.s,std::stoul(argv[8]),std::stoul(argv[9]));
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
