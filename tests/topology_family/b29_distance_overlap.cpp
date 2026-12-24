// Verify each global replacement by named products alone. The rerooted
// price charts never enter this calculation.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main
#include "b29_distance_product.hpp"

namespace {
void subset(const Graph& a, const Graph& b) {
    check(named_intersection(a,b)==a.total, "missing named inclusion");
}
void unique(const Graph& a) {
    // Each named start with k derivations contributes k^2 to this product.
    check(named_intersection(a,a)==a.total, "multiple derivations");
}
}

int main(int argc, char** argv) try {
    check(argc>=31 && (argc-25)%6==0,
          "MARKED HISTORICAL (B27 B28 A B H R X W Z P REVERSE) (OLD NEW ALL)+, each grammar followed by its count");
    Graph old,full,base;
    load(old,argv[3],argv[4]);
    load(full,argv[5],argv[6]);
    load(base,argv[13],argv[14]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B28",mark);
    check(bool(mark.flush()), "marked receipt");
    unique(base);
    subset(base,old);

    Graph current;
    std::cout << "step\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B27\tadded_B27\tadded_since_B27\n";
    N seen=base.total;
    for (int k=25; k<argc; k+=6) {
        const Graph& prev=k==25 ? base : current;
        Graph a,b,next;
        load(a,argv[k],argv[k+1]);
        load(b,argv[k+2],argv[k+3]);
        load(next,argv[k+4],argv[k+5]);
        unique(a); unique(b); unique(next);
        subset(a,prev); subset(a,b);
        check(named_intersection(prev,b)==a.total, "incorrect active intersection");
        subset(prev,next); subset(b,next);
        check(b.total>a.total && next.total==prev.total+b.total-a.total, "union mass");
        N shared=named_intersection(old,next);
        N added=next.total-prev.total;
        check(shared>=seen && shared-seen<=added, "wrong historical mass");
        std::cout << (k-25)/6 << '\t' << prev.total << '\t' << a.total << '\t' << b.total << '\t'
                  << next.total << '\t' << added << '\t' << shared << '\t' << shared-seen
                  << '\t' << added+seen-shared << std::endl;
        seen=shared;
        current=std::move(next);
    }
    // Monotonicity carries this inclusion to every preceding panel.
    subset(current,full);
    std::ofstream out(argv[2]);
    out << "panel\ttrees\tcommon_final\tcommon_B28\n";
    const string names[]={"A","B","H","R","X","W","Z","P","reverse"};
    for (U j=0; j<std::size(names); ++j) {
        Graph prior;
        load(prior,argv[7+2*j],argv[8+2*j]);
        N common=named_intersection(prior,current);
        N covered=named_intersection(prior,full);
        check(covered==prior.total, "missing historical panel");
        check(common==(j<2?N(0):j==2?base.total:prior.total), "unexpected historical overlap");
        if (j==8) {
            unique(prior);
            check(prior.total==current.total, "unequal substitution orders");
        }
        out << names[j] << '\t' << prior.total << '\t' << common << '\t' << covered << std::endl;
    }
    check(out.flush() && std::cout.flush(), "overlap receipts");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B29 physical intersections: " << e.what() << '\n';
    return 1;
}
