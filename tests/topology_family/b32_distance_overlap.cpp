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

int main(int argc,char** argv) try {
    constexpr int start=16,steps=15,history=start+7*steps;
    const string names[]={"A","B","H","R","X","W","Z","P","N","M","K","D","E","U","batch","F",
                          "both","legacy","fixed","reverse","priced","nine","full"};
    check(argc==history+2*int(std::size(names)),
          "MARKED HISTORY PARENTS (B30 B31 K D E F) (MASK OLD NEW ALL)x15 HISTORY_CHARTS with counts");
    Graph old,full,base,prior,ceiling,fixed;
    load(old,argv[4],argv[5]);
    load(full,argv[6],argv[7]);
    load(base,argv[8],argv[9]);
    load(prior,argv[10],argv[11]);
    load(ceiling,argv[12],argv[13]);
    load(fixed,argv[14],argv[15]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B31",mark);
    check(bool(mark.flush()),"marked rows");
    unique(base); unique(prior); unique(ceiling); unique(fixed);
    subset(base,prior); subset(prior,ceiling); subset(ceiling,old); subset(ceiling,fixed);
    check(named_intersection(old,fixed)==ceiling.total,"updated fixed donors displaced earlier starts");
    std::ofstream incoming(argv[3]);
    incoming << "step\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
             << "\texteriors\tinside\tfull\n";
    Graph current;
    std::cout << "step\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B30\tadded_B30\tadded_since_B30"
              << "\tcommon_D\tadded_D\tadded_union\tcommon_E\tcommon_F\n";
    N seen=base.total,known=base.total;
    for (int k=start;k<history;k+=7) {
        U step=(k-start)/7;
        const Graph& prev=k==start ? base : current;
        Graph a,b,next;
        load(a,argv[k+1],argv[k+2]);
        load(b,argv[k+3],argv[k+4]);
        load(next,argv[k+5],argv[k+6]);
        unique(a); unique(b); unique(next);
        subset(a,prev);
        parents(a,b,mask(argv[k]),step,incoming);
        check(named_intersection(prev,b)==a.total,"incorrect active intersection");
        subset(prev,next); subset(b,next);
        check(b.total>a.total && next.total==prev.total+b.total-a.total,"union mass");
        N shared=named_intersection(old,next);
        N overlap=named_intersection(prior,next);
        N c=named_intersection(ceiling,next),f=named_intersection(fixed,next);
        N added=next.total-prev.total;
        check(shared>=seen && shared-seen<=added && overlap>=known && overlap-known<=shared-seen
              && overlap<=c && c<=f && f<=next.total && c<=shared,"wrong overlap");
        check(named_intersection(prior,b)-named_intersection(prior,a)==overlap-known,
              "activated and global intersections disagree");
        std::cout << step << '\t' << prev.total << '\t' << a.total << '\t' << b.total << '\t'
                  << next.total << '\t' << added << '\t' << shared << '\t' << shared-seen
                  << '\t' << added+seen-shared << '\t' << overlap << '\t' << overlap-known
                  << '\t' << added+known-overlap << '\t' << c << '\t' << f << std::endl;
        seen=shared;
        known=overlap;
        current=std::move(next);
    }
    subset(current,full);
    check(known==prior.total,"lost prior family");
    std::ofstream out(argv[2]);
    out << "panel\ttrees\tcommon_final\tcommon_B31\tcommon_B30\tcommon_F\n";
    const N r(argv[history+7]);
    for (U j=0;j<std::size(names);++j) {
        Graph panel;
        load(panel,argv[history+2*j],argv[history+2*j+1]);
        N common=named_intersection(panel,current),covered=named_intersection(panel,full);
        N before=named_intersection(panel,old),anchor=named_intersection(panel,fixed);
        check(covered==panel.total,"missing historical family");
        N expected=j<2 ? N(0) : j==2 ? r : j>=21 ? current.total : panel.total;
        check(common==expected,"incorrect historical intersection");
        if (j>=16) unique(panel);
        if (names[j]=="both" || names[j]=="legacy" || names[j]=="fixed") {
            Graph other;
            int k=history+2*(names[j]=="both"?13:names[j]=="legacy"?12:15);
            load(other,argv[k],argv[k+1]);
            subset(other,panel);
            check(other.total==panel.total,"independent order mismatch");
        }
        if (names[j]=="reverse" || names[j]=="priced") check(panel.total==current.total,"wrong final count");
        out << names[j] << '\t' << panel.total << '\t' << common << '\t' << covered
            << '\t' << before << '\t' << anchor << std::endl;
    }
    check(out.flush() && incoming.flush() && std::cout.flush(),"overlap receipts");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B32 physical intersections: " << e.what() << '\n';
    return 1;
}
