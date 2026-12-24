// Confirm the simultaneous three-stem panel and its inclusion-exclusion
// terms by exact named products, without using counts of individual gains.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main

int main(int argc, char** argv) try {
    Graph old,full,a,b,h,x,w,z,s,t,k,m,l,u,v,q,p;
    Graph* panels[]={&old,&full,&a,&b,&h,&x,&w,&z,&s,&t,&k,&m,&l,&u,&v,&q,&p};
    check(argc==1+2*std::size(panels), "expected B26 B27 A B H X W Z S T K M L U V Q P with counts");
    for (U i=0; i<std::size(panels); ++i) load(*panels[i],argv[2*i+1],argv[2*i+2]);
    auto subset=[](const Graph& small, const Graph& large) {
        check(intersection(small,large)==small.total,"missing named subtree");
    };
    auto meet=[&](const Graph& left, const Graph& right, const Graph& common) {
        subset(common,left);
        subset(common,right);
        check(intersection(left,right)==common.total,"unexpected named intersection");
    };
    // M is the active 33-tip slice of K. Enlarging M at that stem
    // produces L. The final 70-tip graft gives P.
    meet(k,l,m);
    subset(l,p);
    meet(w,p,v);
    meet(z,p,q);
    meet(x,p,u);
    meet(s,t,u);
    meet(v,q,u);
    check(intersection(w,z)==u.total,"extra shared starts");
    check(intersection(a,p)==0 && intersection(b,p)==0 && intersection(h,p)==intersection(h,u),
          "historical overlap");
    std::cout << "panel\ttrees\tcommon_B27\tcommon_B26\tcommon_X\tcommon_W\tcommon_Z\n";
    auto tally=[&](const char* name, const Graph& r) {
        check(intersection(r,r)==r.total,"duplicate start");
        auto after=intersection(full,r), before=intersection(old,r);
        check(after==r.total && before<=after,"unrecognized named start");
        std::cout << name << '\t' << r.total << '\t' << after << '\t' << before
                  << '\t' << intersection(x,r) << '\t' << intersection(w,r)
                  << '\t' << intersection(z,r) << std::endl;
    };
    tally("M",m);
    tally("L",l);
    tally("U",u);
    tally("V",v);
    tally("Q",q);
    tally("P",p);
    check(bool(std::cout.flush()),"joint report");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B28 joint product: " << e.what() << '\n';
    return 1;
}
