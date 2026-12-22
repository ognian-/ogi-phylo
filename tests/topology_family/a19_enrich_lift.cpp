// Reopen A18's capped offers without access to the enlarged grammar.
// Counts are constructive lower bounds until compared with independent
// repricing. A cache entry stores only a completely traversed local query.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <sstream>
#include <unordered_map>
namespace {
unsigned digit(const Response& r,U k) {return (r.sets[k/16]>>(4*(k%16)))&15;}
struct Signature {
    U p,charge,depth;
    vector<uint16_t> bad;
    bool operator==(const Signature&)const=default;
};
struct Hash {
    size_t operator()(const Signature& s)const {
        Wide x=(Wide(s.p)<<32)+(Wide(s.charge)<<4)+s.depth;
        for(auto v:s.bad) x=(x^v)*0xbf58476d1ce4e5b9ull;
        return x;
    }
};
struct Work {
    Wide triples{},joins{},visits{},hits{},landings{},folds{},unknown{};
    bool cut{};
};
struct Domain {
    Response mask{};
    std::array<uint16_t,320> q{};
    vector<U> varied;
};
struct Lift {
    const Observations& obs;
    Graph g;
    vector<Response> profiles;
    vector<vector<Arc>> incoming;
    vector<U> assigned;
    vector<Domain> domains;
    std::array<U,16> disjoint{};
    std::unordered_map<Signature,N,Hash> memo;
    Wide projections{};
    Work work;
    static constexpr Wide triple_limit=65536,join_limit=2000000,memo_limit=500000;
    Lift(const Observations& o,const string& path,N total) :obs(o) {
        g.read(path,total,&obs,629,&profiles);
        g.reverse();
        incoming.resize(g.spans.size());
        assigned.resize(g.spans.size(),none);
        vector<U> marked(g.spans.size(),none);
        for(auto& n:g.nodes)for(U k=n.start;k<n.stop;++k) {
            auto [x,y]=g.arcs[k];
            auto a=g.nodes[x].span,b=g.nodes[y].span;
            if(marked[a]==n.span)continue;
            marked[a]=n.span;
            incoming[a].push_back({n.span,b});
            incoming[b].push_back({n.span,a});
        }
        for(U m=1;m<=15;++m)for(U t=1;t<=15;++t)
            if(!(m&t))disjoint[m]|=1u<<t;
    }
    U span(const string& label)const {
        auto m=mask(label);
        auto it=std::lower_bound(g.spans.begin(),g.spans.end(),m,
            [](const Span& s,const Mask& key){return s.m<key;});
        check(it!=g.spans.end()&&it->m==m,"unknown offer boundary");
        return id(it-g.spans.begin());
    }
    // Superset of every exterior reachable by the witness search.
    // Siblings come from live raw states. Ancestors are unrestricted
    // old named splits. Site coordinates may use distinct exteriors.
    const Domain& domain(U p) {
        if(assigned[p]!=none)return domains[assigned[p]];
        Domain d;
        if(p==g.root()) {
            for(U k=0;k<obs.width;++k)d.q[k]=1u<<digit(obs.tips[0],k);
        }
        for(auto [up,s]:incoming[p]) {
            const auto& above=domain(up);
            for(U i=g.spans[s].first;i<g.spans[s].end;++i) {
                ++projections;
                for(U k=0;k<obs.width;++k) {
                    U m=digit(profiles[i],k);
                    for(U options=above.q[k];options;options&=options-1) {
                        U a=std::countr_zero(options);
                        d.q[k]|=1u<<(m&a?m&a:m|a);
                    }
                }
            }
        }
        for(U k=0;k<320;++k) {
            U bases=k<obs.width?0:1;
            if(std::popcount(d.q[k])>1)d.varied.push_back(k);
            for(U options=d.q[k];options;options&=options-1)bases|=std::countr_zero(options);
            check(bases,"missing exterior");
            d.mask.sets[k/16]|=Wide(bases)<<(4*(k%16));
        }
        assigned[p]=id(domains.size());
        domains.push_back(std::move(d));
        return domains.back();
    }
    Signature key(U p,const Response& r,U depth) {
        const auto& d=domain(p);
        Signature result{p,join(r,d.mask).cost,depth,{}};
        result.bad.reserve(d.varied.size());
        for(U k:d.varied) {
            U bad=d.q[k]&disjoint[digit(r,k)];
            result.bad.push_back(bad==d.q[k]?0:bad);
        }
        return result;
    }
    N extensions(U p,const Response& r,U depth) {
        ++work.visits;
        for(U i=g.spans[p].first;i<g.spans[p].end;++i)
            if(profiles[i]==r){++work.landings;return g.nodes[i].outside;}
        if(p==g.root())return N(join(obs.tips[0],r).cost==629);
        auto candidate=key(p,r,depth);
        auto found=memo.find(candidate);
        if(found!=memo.end()){++work.hits;return found->second;}
        N value=0;
        bool closed=false;
        for(U i=g.spans[p].first;i<g.spans[p].end;++i) {
            auto old=key(p,profiles[i],depth);
            if(old.bad!=candidate.bad||old.charge>candidate.charge)continue;
            if(old.charge==candidate.charge)value=g.nodes[i].outside;
            ++work.folds;
            closed=true;
            break;
        }
        if(!closed) {
            if(depth==0)++work.unknown;
            else for(auto [up,s]:incoming[p]) {
                for(U i=g.spans[s].first;i<g.spans[s].end;++i) {
                    if(work.joins>=join_limit){work.cut=true;return value;}
                    ++work.joins;
                    auto b=extensions(up,join(r,profiles[i]),depth-1);
                    value+=b*g.nodes[i].inside;
                    if(work.cut)return value;
                }
            }
        }
        if(memo.size()<memo_limit)memo.emplace(std::move(candidate),value);
        return value;
    }
    N predict(U p,U x,U y,U z,U depth) {
        work={};
        N total=0;
        for(U i=g.spans[x].first;i<g.spans[x].end;++i)
            for(U j=g.spans[y].first;j<g.spans[y].end;++j) {
                auto pair=join(profiles[i],profiles[j]);
                for(U k=g.spans[z].first;k<g.spans[z].end;++k) {
                    if(work.triples>=triple_limit){work.cut=true;return total;}
                    ++work.triples;
                    auto n=extensions(p,join(pair,profiles[k]),depth);
                    if(n!=0)total+=n*g.nodes[i].inside*g.nodes[j].inside*g.nodes[k].inside;
                    if(work.cut)return total;
                }
            }
        return total;
    }
    void run(const string& proposals) {
        std::ifstream input(proposals);
        string line;
        std::getline(input,line);
        std::cout<<"offer\tdepth\tbound\tcut\ttriples\tjoins\tvisits\thits\tlandings\tfolds\tunknown\tkeys\tdomains\tprojections\n";
        while(std::getline(input,line)) {
            std::istringstream read(line);
            U offer;
            string p,x,y,z;
            check(bool(read>>offer>>p>>x>>y>>z),"malformed input");
            check((mask(x)<mask(p))&&(mask(y)<mask(p))&&(mask(z)<mask(p)),"invalid boundaries");
            for(U depth:{0u,2u}) {
                auto value=predict(span(p),span(x),span(y),span(z),depth);
                std::cout<<offer<<'\t'<<depth<<'\t'<<value<<'\t'<<work.cut<<'\t'<<work.triples
                     <<'\t'<<work.joins<<'\t'<<work.visits<<'\t'<<work.hits<<'\t'<<work.landings
                     <<'\t'<<work.folds<<'\t'<<work.unknown<<'\t'<<memo.size()<<'\t'<<domains.size()
                     <<'\t'<<projections<<'\n';
            }
        }
        check(input.eof()&&std::cout.flush(),"I/O failure");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"expected OBS GRAMMAR COUNT CAPPED");
    Observations obs(argv[1]);
    Lift(obs,argv[2],N{argv[3]}).run(argv[4]);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"exterior lift: "<<e.what()<<'\n';return 1;
}
