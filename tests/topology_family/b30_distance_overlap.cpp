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
    constexpr int start=32;
    check(argc>=start+7 && (argc-start)%7==0,
          "MARKED HISTORY PARENTS (B28 B29 V N A B H R X W Z P REVERSE REOPENED) (MASK OLD NEW ALL)+, each grammar followed by its count");
    Graph old,full,base,prior;
    load(old,argv[4],argv[5]);
    load(full,argv[6],argv[7]);
    load(base,argv[8],argv[9]);
    load(prior,argv[10],argv[11]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B29",mark);
    check(bool(mark.flush()), "marked receipt");
    unique(base); unique(prior);
    subset(base,prior); subset(prior,old);
    std::ofstream incoming(argv[3]);
    incoming << "step\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
             << "\texteriors\tinside\tfull\n";
    Graph current;
    std::cout << "step\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B28\tadded_B28\tadded_since_B28"
              << "\tcommon_N\tadded_N\tadded_union\n";
    N seen=base.total, known=base.total;
    for (int k=start; k<argc; k+=7) {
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
        N added=next.total-prev.total;
        check(shared>=seen && shared-seen<=added && overlap>=known && overlap-known<=shared-seen,
              "wrong historical mass");
        check(named_intersection(prior,b)-named_intersection(prior,a)==overlap-known,
              "active and global intersections disagree");
        std::cout << step << '\t' << prev.total << '\t' << a.total << '\t' << b.total << '\t'
                  << next.total << '\t' << added << '\t' << shared << '\t' << shared-seen
                  << '\t' << added+seen-shared << '\t' << overlap << '\t' << overlap-known
                  << '\t' << added+known-overlap << std::endl;
        seen=shared;
        known=overlap;
        current=std::move(next);
    }
    subset(current,full);
    check(known==prior.total,"lost prior panel");
    std::ofstream out(argv[2]);
    out << "panel\ttrees\tcommon_final\tcommon_B29\n";
    const string names[]={"V","N","A","B","H","R","X","W","Z","P","reverse","reopened"};
    const N r(argv[19]);
    for (U j=0; j<std::size(names); ++j) {
        Graph panel;
        load(panel,argv[8+2*j],argv[9+2*j]);
        N common=named_intersection(panel,current);
        N covered=named_intersection(panel,full);
        check(covered==panel.total, "missing historical panel");
        check(common==(j==2||j==3?N(0):j==4?r:panel.total), "unexpected historical overlap");
        if (j>=10) {
            unique(panel);
            check(panel.total==current.total, "unequal substitution routes");
        }
        out << names[j] << '\t' << panel.total << '\t' << common << '\t' << covered << std::endl;
    }
    check(out.flush() && incoming.flush() && std::cout.flush(), "overlap receipts");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B30 physical intersections: " << e.what() << '\n';
    return 1;
}
