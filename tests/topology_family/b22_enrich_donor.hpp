// Research driver only. A compact accepting row can contain several raw
// responses. Fix the literal first realization recursively at every state.
#pragma once
#define main historical_a19_driver
#include "a19_enrich.cpp"
#undef main
namespace {
struct History {
    Graph g;
    vector<Response> profiles;
    static vector<Response> build(Graph& graph,const Observations& obs,const char* path,const char* count) {
        graph.read(path,N{count});
        graph.reverse();
        vector<Response> result;
        result.reserve(graph.nodes.size());
        for(auto& n:graph.nodes) {
            if(n.start==n.stop)result.push_back(obs.tips[singleton(graph.spans[n.span].m)+1]);
            else {
                auto [a,b]=graph.arcs[n.start];
                result.push_back(join(result[a],result[b]));
            }
        }
        return result;
    }
    Search s;
    History(const Observations& obs,const char* grammar,const char* count)
        :profiles(build(g,obs,grammar,count)),s(g,profiles,obs) {}
    using Key=std::array<U,3>;
    Key key(const Tripod& t) const {
        auto x=g.nodes[t.x].span,z=g.nodes[t.z].span;
        return {std::min(x,z),std::max(x,z),g.nodes[t.y].span};
    }
};
}
