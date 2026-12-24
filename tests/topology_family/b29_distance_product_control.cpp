// Distinguish shared local productions from duplicate whole trees.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"

namespace {
Graph four(bool duplicate) {
    Graph g;
    auto state=[&](U label, vector<Arc> arcs) {
        Mask m{};
        m.back()=label;
        U i=id(g.nodes.size()), start=id(g.arcs.size());
        if (g.spans.empty() || g.spans.back().m!=m) g.spans.push_back({m,"",i,i});
        ++g.spans.back().end;
        N count=arcs.empty()?1:0;
        for (auto e:arcs) {
            addmul(count,g.nodes[e.x].inside,g.nodes[e.y].inside);
            g.arcs.push_back(e);
        }
        g.nodes.push_back({g.root(),start,id(g.arcs.size()),count});
    };
    state(1,{}); state(2,{});
    state(3,{{0,1}}); state(3,{{0,1}});
    state(4,{});
    vector<Arc> first{{2,4}};
    if (duplicate) first.push_back({3,4});
    state(7,first);
    state(8,{});
    state(11,{{3,6}});
    state(15,{{4,7},{5,6}});
    g.total=g.nodes.back().inside;
    return g;
}

N pairs(const Graph& a, const Graph& b) {
    NamedProduct p(a,b);
    p.intersect();
    N count=p.matches.back().inside, marked;
    for (const auto& pair:p.matches) addmul(marked,pair.inside,pair.outside);
    check(marked==7*count, "wrong four-tip product moments");
    return count;
}
}

int main(int argc, char** argv) try {
    check(argc==3, "WIDE COUNT");
    auto a=four(false), b=four(true);
    N aa=pairs(a,a), ab=pairs(a,b), ba=pairs(b,a), bb=pairs(b,b);
    check(a.total==2 && b.total==3 && aa==2 && ab==3 && ba==3 && bb==5, "four-tip ambiguity");
    Graph g;
    g.read(argv[1],N(argv[2]));
    g.reverse();
    Wide shared=0;
    for (auto& s:g.spans) if (s.end>s.first+1) {
        std::map<Arc,U> count;
        for (U i=s.first; i<s.end; ++i) {
            const auto& p=g.nodes[i];
            for (U j=p.start; j<p.stop; ++j) ++count[g.arcs[j]];
        }
        for (const auto& entry:count) shared+=entry.second>1;
    }
    N self=named_intersection(g,g);
    check(shared && self==g.total, "missing local sharing or duplicate start");
    std::cout << "clean\tclean_pairs\tchanged\tchanged_pairs\tcommon_pairs\tshared_products\ttrees\tself_pairs\n"
              << a.total << '\t' << aa << '\t' << b.total << '\t' << bb << '\t' << ab << '\t'
              << shared << '\t' << g.total << '\t' << self << '\n';
    check(bool(std::cout.flush()), "write product controls");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B29 product controls: " << e.what() << '\n';
    return 1;
}
