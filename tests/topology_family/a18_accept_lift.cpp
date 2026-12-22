// Exploratory lower bounds on standalone package yield, computed from old
// accepted raw response tables alone. Each descent selects a named sibling
// clade and one of its disjoint old response states. Stop on first landing
// in a retained response, so every counted exterior has a unique address.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <sstream>

struct Bounds {
    std::array<N,3> value{};
    void add(const Bounds& b, const N& weight) {
        for (size_t i=0;i<value.size();++i) addmul(value[i],b.value[i],weight);
    }
    void close(const N& weight, size_t depth) {
        for (size_t i=depth;i<value.size();++i) value[i]+=weight;
    }
};

struct Probe {
    Graph g;
    vector<Response> profiles;
    vector<vector<Arc>> incoming;
    Response reference;
    U pushed{},trials{};
    bool cut{};
    static constexpr U extension_limit=256, triple_limit=256;

    Probe(const string& path, const N& expected, const Observations& obs) : reference(obs.tips[0]) {
        g.read(path,expected,&obs,629,&profiles);
        g.reverse();
        incoming.resize(g.spans.size());
        vector<U> marked(g.spans.size(),none);
        for (U i=0;i<g.nodes.size();++i) {
            const auto& p=g.nodes[i];
            for (U k=p.start;k<p.stop;++k) {
                auto r=g.arcs[k];
                U x=g.nodes[r.x].span, y=g.nodes[r.y].span;
                if (marked[x]==p.span) continue;
                marked[x]=p.span;
                incoming[x].push_back({p.span,y});
                incoming[y].push_back({p.span,x});
            }
        }
    }

    U span(const string& label) const {
        Mask m=mask(label);
        auto it=std::lower_bound(g.spans.begin(),g.spans.end(),m,
            [](const Span& s,const Mask& key) {return s.m<key;});
        check(it!=g.spans.end() && it->m==m, "unknown boundary");
        return id(it-g.spans.begin());
    }

    Bounds extension(U p, const Response& response, U depth) {
        Bounds result;
        const auto& parent=g.spans[p];
        for (U i=parent.first;i<parent.end;++i) {
            if (!(profiles[i]==response)) continue;
            result.close(g.nodes[i].outside,depth);
            return result;
        }
        if (p==g.root()) {
            if (join(reference,response).cost==629) result.close(1,depth);
            return result;
        }
        if (depth==2) return result;
        // Bound each local tuple independently. Partial sums remain lower
        // bounds if the search hits either of the two limits.
        for (auto [up,s]:incoming[p]) {
            auto& sibling=g.spans[s];
            for (U i=sibling.first;i<sibling.end;++i) {
                if (pushed==extension_limit) {
                    cut=true;
                    return result;
                }
                ++pushed;
                auto q=join(response,profiles[i]);
                result.add(extension(up,q,depth+1),g.nodes[i].inside);
            }
        }
        return result;
    }

    Bounds predict(U p, U x, U y, U z) {
        auto& X=g.spans[x];
        auto& Y=g.spans[y];
        auto& Z=g.spans[z];
        Bounds result;
        cut=false;
        trials=pushed=0;
        U total=0;
        for (U i=X.first;i<X.end;++i)
            for (U j=Y.first;j<Y.end;++j) {
                auto a=join(profiles[i],profiles[j]);
                for (U k=Z.first;k<Z.end;++k) {
                    if (trials==triple_limit) {
                        cut=true;
                        pushed=total;
                        return result;
                    }
                    ++trials;
                    pushed=0;
                    auto b=join(a,profiles[k]);
                    N weight=g.nodes[i].inside*g.nodes[j].inside*g.nodes[k].inside;
                    result.add(extension(p,b,0),weight);
                    total+=pushed;
                }
            }
        pushed=total;
        return result;
    }
};

int main(int argc,char** argv) try {
    check(argc==5,"expected OBS OLD NAMED FEATURES");
    Observations obs(argv[1]);
    Probe probe(argv[2],N{argv[3]},obs);
    std::ifstream in(argv[4]);
    string line;
    std::getline(in,line);
    std::cout<<"offer\ttriples\textensions\tcapped\td0\td1\td2\n";
    while (std::getline(in,line)) {
        std::istringstream input(line);
        U j,draw;
        string p,m,x,y,z;
        input>>j>>draw>>p>>m>>x>>y>>z;
        check(!input.fail(),"missing boundary");
        auto lifted=probe.predict(probe.span(p),probe.span(x),probe.span(y),probe.span(z));
        std::cout<<j<<'\t'<<probe.trials<<'\t'<<probe.pushed<<'\t'<<probe.cut;
        for (const auto& value:lifted.value) std::cout<<'\t'<<value;
        std::cout<<'\n';
    }
    check(in.eof() && std::cout.good(),"lift I/O error");
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"A18 local lift: "<<e.what()<<'\n';
    return 1;
}
