// Audit each named replacement and every incoming parent context against
// the previous conditional family and the previous two full populations.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main
#include "b29_distance_product.hpp"

namespace {
void subset(const Graph& a, const Graph& b) {
    check(named_intersection(a,b)==a.total, "missing named inclusion");
}
void unique(const Graph& a) {
    check(named_intersection(a,a)==a.total, "ambiguous named root");
}
U cut(Graph& g, const Mask& m) {
    g.reverse();
    for (auto& s:g.spans) if (s.m==m) {
        check(s.first+1==s.end && s.support==g.total, "unexpected active state");
        return s.first;
    }
    throw std::runtime_error("missing cut");
}

// At an obligatory state, fixing the immediate parent and sibling
// partitions the named exteriors. Check each cell in BOTH grammars,
// including parents with repeated spans or shared child productions.
using Cells = std::map<Arc,N>;
Cells census(const Graph& g, U x) {
    Cells v;
    for (U i=x+1; i<g.nodes.size(); ++i) {
        const auto& p=g.nodes[i];
        for (U k=p.start; k<p.stop; ++k) {
            auto [l,r]=g.arcs[k];
            if (l!=x && r!=x) continue;
            U s=l==x?r:l;
            check(v.emplace(Arc{i,s},p.outside*g.nodes[s].inside).second, "repeated incoming production");
        }
    }
    return v;
}

void parents(Graph& a, Graph& b, const Mask& m, U step, std::ostream& out) {
    U x=cut(a,m), y=cut(b,m);
    NamedProduct p(a,b);
    p.intersect();
    U here=p.at(x,y);
    N n=p.matches.back().inside;
    check(n==a.total && p.matches[here].inside==a.nodes[x].inside &&
          p.matches[here].outside==a.nodes[x].outside && a.nodes[x].outside==b.nodes[y].outside,
          "incomplete old or new active product");
    N marked;
    for (const auto& pair:p.matches) addmul(marked,pair.inside,pair.outside);
    check(marked==593*n, "wrong active common marked count");
    Cells left,right;
    N total;
    U matched=0;
    for (auto [i,l,r]:p.edges) {
        if (l!=here && r!=here) continue;
        const auto &parent=p.matches[i], &sibling=p.matches[l==here?r:l];
        if (!parent.outside) continue;
        N count=parent.outside*sibling.inside;
        left[{parent.i,sibling.i}]+=count;
        right[{parent.j,sibling.j}]+=count;
        total+=count;
        ++matched;
    }
    check(left==census(a,x) && right==census(b,y) && total==a.nodes[x].outside,
          "incomplete parent or sibling contexts");
    std::map<U,U> by_parent,by_span;
    for (const auto& [key,count]:left) {
        ++by_parent[key.x];
        ++by_span[a.nodes[key.x].span];
    }
    out << step << '\t' << bits(m) << '\t' << by_span.size() << '\t' << by_parent.size()
        << '\t' << left.size() << '\t' << right.size() << '\t' << matched << '\t' << total
        << '\t' << a.nodes[x].inside << '\t' << b.nodes[y].inside << std::endl;
}
}

int main(int argc, char** argv) try {
    constexpr int start=17, steps=11, history=start+7*steps;
    const string names[]={"A","B","H","R","X","W","Z","P","N","M","C","V","T","U","J","reverse",
                          "restored","old_single","old_nested","fixed_single","same_prefix","fixed","reanchored","nested_single"};
    check(argc==history+2*int(std::size(names)),
          "MARKED HISTORY PARENTS ALIASES (B29 B30 T M C F) (MASK OLD NEW ALL)x11 HISTORY_CHARTS, each grammar followed by its count");
    Graph old,full,base,prior,ceiling,fixed;
    load(old,argv[5],argv[6]);
    load(full,argv[7],argv[8]);
    load(base,argv[9],argv[10]);
    load(prior,argv[11],argv[12]);
    load(ceiling,argv[13],argv[14]);
    load(fixed,argv[15],argv[16]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B30",mark);
    check(bool(mark.flush()), "marked receipt");
    unique(base); unique(prior); unique(ceiling); unique(fixed);
    subset(base,prior); subset(prior,ceiling); subset(ceiling,old); subset(ceiling,fixed);
    std::ofstream incoming(argv[3]);
    incoming << "step\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
             << "\texteriors\tinside\tfull\n";
    Graph current;
    std::cout << "step\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B29\tadded_B29\tadded_since_B29"
              << "\tcommon_M\tadded_M\tadded_union\tcommon_C\tcommon_fixed\n";
    N seen=base.total, known=base.total;
    for (int k=start; k<history; k+=7) {
        U step=(k-start)/7;
        const Graph& prev=k==start ? base : current;
        Graph a,b,next;
        load(a,argv[k+1],argv[k+2]);
        load(b,argv[k+3],argv[k+4]);
        load(next,argv[k+5],argv[k+6]);
        unique(a); unique(b); unique(next);
        subset(a,prev);
        parents(a,b,mask(argv[k]),step,incoming);
        check(named_intersection(prev,b)==a.total, "incorrect active intersection");
        subset(prev,next); subset(b,next);
        check(b.total>a.total && next.total==prev.total+b.total-a.total, "union mass");
        N shared=named_intersection(old,next);
        N overlap=named_intersection(prior,next);
        N c=named_intersection(ceiling,next), f=named_intersection(fixed,next);
        N added=next.total-prev.total;
        check(shared>=seen && shared-seen<=added && overlap>=known && overlap-known<=shared-seen
              && overlap<=c && c<=f && f<=next.total, "wrong historical mass");
        check(named_intersection(prior,b)-named_intersection(prior,a)==overlap-known,
              "active and global intersections disagree");
        std::cout << step << '\t' << prev.total << '\t' << a.total << '\t' << b.total << '\t'
                  << next.total << '\t' << added << '\t' << shared << '\t' << shared-seen
                  << '\t' << added+seen-shared << '\t' << overlap << '\t' << overlap-known
                  << '\t' << added+known-overlap << '\t' << c << '\t' << f << std::endl;
        seen=shared;
        known=overlap;
        current=std::move(next);
    }
    subset(current,full);
    check(known==prior.total,"lost prior panel");
    // All four pairs are alternatives at one span. For the final
    // pair both images are the same state, so this also proves the two
    // accepting exterior languages are disjoint.
    std::ofstream separate(argv[4]);
    separate << "first\tsecond\tleft\tright\tcommon\n";
    for (int i=0; i<8; i+=2) {
        Graph a,b;
        int k=start+7*i+3;
        load(a,argv[k],argv[k+1]);
        load(b,argv[k+7],argv[k+8]);
        N common=named_intersection(a,b);
        check(common==0 && mask(argv[k-3])==mask(argv[k+4]),"shared active exterior");
        separate << i << '\t' << i+1 << '\t' << a.total << '\t' << b.total << '\t' << common << '\n';
    }
    std::ofstream out(argv[2]);
    out << "panel\ttrees\tcommon_final\tcommon_B30\tcommon_B29\tcommon_fixed\n";
    const N r(argv[history+7]);
    for (U j=0; j<std::size(names); ++j) {
        Graph panel;
        load(panel,argv[history+2*j],argv[history+2*j+1]);
        N common=named_intersection(panel,current), covered=named_intersection(panel,full);
        N before=named_intersection(panel,old), anchor=named_intersection(panel,fixed);
        check(covered==panel.total, "missing historical panel");
        check(common==(j<2?N(0):j==2?r:panel.total), "unexpected historical overlap");
        if (j>=15) unique(panel);
        if (names[j]=="reverse") check(panel.total==current.total, "different substitution orders");
        if (names[j]=="restored") subset(ceiling,panel);
        if (names[j]=="old_nested") subset(ceiling,panel);
        if (names[j]=="same_prefix") {
            Graph fresh;
            int k=history+2*14;
            load(fresh,argv[k],argv[k+1]);
            subset(fresh,panel);
        }
        out << names[j] << '\t' << panel.total << '\t' << common << '\t' << covered
            << '\t' << before << '\t' << anchor << std::endl;
    }
    check(out.flush() && incoming.flush() && separate.flush() && std::cout.flush(), "overlap receipts");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B31 physical intersections: " << e.what() << '\n';
    return 1;
}
