// A control for the 20-tip proposal. Matching every unedited closed
// response need not match every open forest at a contracted stem.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"
int main(int argc, char** argv) try {
    check(argc==7, "OBS MASK OLD COUNT NEW COUNT");
    Graph a,b;
    a.read(argv[3],N(argv[4])); a.reverse();
    b.read(argv[5],N(argv[6])); b.reverse();
    Projected s(argv[1],mask(argv[2]));
    U x=compulsory(a,s.mask), y=compulsory(b,s.mask);
    same_exterior(a,b,s.mask,x,y);
    Layer old_open, old_closed, new_open, new_closed;
    Shell p(a,s.obs,s.offset,x,false), q(b,s.obs,s.offset,y,false);
    collapse(p); collapse(q);
    s.project(p,old_open,old_closed);
    s.project(q,new_open,new_closed);
    std::cout << "budget\told_open\told_closed\tnew_open\tnew_closed\tmissing_open\tmissing_closed\twork\n";
    for (U d=0; d<3; ++d) {
        std::cout << d << '\t' << old_open[d].size() << '\t' << old_closed[d].size()
                  << '\t' << new_open[d].size() << '\t' << new_closed[d].size();
        s.remove_covered(new_open[d],old_open,d);
        s.remove_covered(new_closed[d],old_closed,d);
        std::cout << '\t' << new_open[d].size() << '\t' << new_closed[d].size()
                  << '\t' << s.work_inside << std::endl;
    }
    check(bool(std::cout.flush()), "write local comparison");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B28 local transfer: " << e.what() << '\n';
    return 1;
}
