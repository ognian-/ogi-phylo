#pragma once
// Requires a17_accept.cpp. A grafted grammar can have two states that
// admit the same child pair but have disjoint accepting contexts. Count
// *all* pairs of derivations. The self-product test at the root is what
// certifies global unambiguity. Never discard equal local productions.
struct NamedProduct {
    const Graph& left;
    const Graph& right;
    vector<Block> index;
    vector<Match> matches;
    vector<Rule> edges;
    explicit NamedProduct(const Graph& a, const Graph& b)
        : left(a), right(b), index(a.spans.size()) {}

    U at(U i, U j) const { return index[left.nodes[i].span].at(i,j); }

    void intersect() {
        vector<U> image(left.spans.size(),none);
        U t=0;
        for (U s=0; s<left.spans.size(); ++s) {
            const auto& a=left.spans[s];
            while (t<right.spans.size() && right.spans[t].m<a.m) ++t;
            if (t==right.spans.size() || right.spans[t].m!=a.m) continue;
            const auto& b=right.spans[t];
            image[s]=t;
            index[s]={id(matches.size()),a.first,b.first,b.end-b.first};
            for (U i=a.first; i<a.end; ++i) for (U j=b.first; j<b.end; ++j) {
                U here=id(matches.size());
                matches.push_back({i,j});
                const auto& x=left.nodes[i];
                const auto& y=right.nodes[j];
                if (x.start==x.stop) {
                    check(y.start==y.stop && bits(a.m)==1, "wrong named tip");
                    matches[here].inside=1;
                    continue;
                }
                // Each state's productions are sorted by left child ID.
                // Equal parent and left spans imply equal right spans.
                U q=y.start;
                for (U k=x.start; k<x.stop; ++k) {
                    auto [l,r]=left.arcs[k];
                    U span=image[left.nodes[l].span];
                    if (span==none) continue;
                    while (q<y.stop && right.nodes[right.arcs[q].x].span<span) ++q;
                    for (U h=q; h<y.stop && right.nodes[right.arcs[h].x].span==span; ++h) {
                        auto [u,v]=right.arcs[h];
                        check(image[left.nodes[r].span]==right.nodes[v].span, "wrong complement");
                        U first=at(l,u), second=at(r,v);
                        if (!matches[first].inside || !matches[second].inside) continue;
                        addmul(matches[here].inside,matches[first].inside,matches[second].inside);
                        edges.push_back({here,first,second});
                    }
                }
            }
        }
        check(!matches.empty() && matches.back().i+1==left.nodes.size() &&
              matches.back().j+1==right.nodes.size() &&
              left.spans.back().first+1==left.nodes.size() &&
              right.spans.back().first+1==right.nodes.size(), "incompatible accepting roots");
        matches.back().outside=1;
        for (size_t j=edges.size(); j--;) {
            auto [p,x,y]=edges[j];
            if (!matches[p].outside) continue;
            addmul(matches[x].outside,matches[p].outside,matches[y].inside);
            addmul(matches[y].outside,matches[p].outside,matches[x].inside);
        }
    }
};

inline N named_intersection(const Graph& a, const Graph& b) {
    NamedProduct p(a,b);
    p.intersect();
    N number=p.matches.back().inside;
    N marked;
    for (const auto& pair:p.matches) addmul(marked,pair.inside,pair.outside);
    check(marked==593*number, "wrong number of common marked nodes");
    return number;
}
