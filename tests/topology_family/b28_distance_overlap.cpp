// Named products are computed on the complete uncollapsed grammars.
// In particular an accepted response is never used as a counting key.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main

int main(int argc, char** argv) try {
    check(argc==34, "MARKED (B26 B27 A B H R G X C J S W D K T Z with counts)");
    Graph old,full,a,b,h,r,g,x,c,j,s,w,d,k,t,z;
    Graph* panels[]={&old,&full,&a,&b,&h,&r,&g,&x,&c,&j,&s,&w,&d,&k,&t,&z};
    for (U i=0; i<std::size(panels); ++i) load(*panels[i],argv[2*i+2],argv[2*i+3]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B27",mark);
    check(bool(mark.flush()),"mark report");
    check(intersection(a,b)==0,"historical donors overlap");

    auto subset=[](const Graph& small, const Graph& large) {
        check(intersection(small,large)==small.total,"missing named subtree");
    };
    auto meet=[&](const Graph& left, const Graph& right, const Graph& common) {
        subset(common,left);
        subset(common,right);
        check(intersection(left,right)==common.total,"unexpected named intersection");
    };
    // Two routes. R lies in H and G. Expanding R at 33 tips gives J.
    // Expanding G at 70 tips gives X. The 33-then-70 proof reaches W,
    // built as the 33-tip replacement on the active slice S of X.
    meet(h,g,r);
    subset(g,x);
    check(intersection(h,x)==r.total,"extra H overlap");
    auto verify_cut=[&](const Graph& c, const Graph& j, const Graph& s, const Graph& w) {
        meet(x,w,s);
        meet(h,w,c);
        subset(c,r);
        subset(c,j);
        subset(j,w);
        check(intersection(r,j)==c.total && intersection(x,j)==c.total,
              "bridge overlap");
    };
    verify_cut(c,j,s,w);
    verify_cut(d,k,t,z);
    check(intersection(w,z)==intersection(s,t),"unaccounted shared additions");
    std::cout << "panel\ttrees\tcommon_B27\tcommon_B26\tcommon_A\tcommon_B\tcommon_H\tcommon_W\tcommon_S\n";
    auto tally=[&](const char* name, const Graph& p) {
        // Synchronizing a panel with itself counts squared derivation
        // multiplicities. Equality to its original count proves uniqueness.
        check(intersection(p,p)==p.total,"duplicate named start");
        auto after=intersection(full,p), before=intersection(old,p);
        check(after==p.total && before<=after,"unrecognized named start");
        auto da=intersection(a,p), db=intersection(b,p);
        std::cout << name << '\t' << p.total << '\t' << after << '\t' << before
                  << '\t' << da << '\t' << db << '\t' << intersection(h,p)
                  << '\t' << intersection(w,p) << '\t' << intersection(s,p) << std::endl;
    };
    subset(a,full); subset(b,full);
    tally("H",h);
    tally("R",r);
    tally("G",g);
    tally("X",x);
    tally("C",c);
    tally("J",j);
    tally("S",s);
    tally("W",w);
    tally("D",d);
    tally("K",k);
    tally("T",t);
    tally("Z",z);
    check(bool(std::cout.flush()),"overlap report");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B28 overlaps: " << e.what() << '\n';
    return 1;
}
