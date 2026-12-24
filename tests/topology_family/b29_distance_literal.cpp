// Second chance for an expensive graft. A low unedited floor may be due
// to relaxing interior topology. Price the *actual* interior with three
// contractions and then all unsupported mixed forests, just as in B26.
// Collapse the two-edit DPs by complete observation-vector languages.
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
    s.original(a,b,x,y);
    check(s.unmatched==0, "missing transfer on an unchanged interior");
    s.local(b,y);
    std::cerr << "local " << s.local_min << " unresolved " << s.local_misses
              << " trials " << s.work_local << '\n';
    Layer old_open, old_closed, new_open, new_closed;
    {
        Shell p(a,s.obs,s.offset,x,false), q(b,s.obs,s.offset,y,false);
        collapse(p); collapse(q);
        s.project(p,old_open,old_closed);
        s.project(q,new_open,new_closed);
    }
    bool mixed=false;
    for (U d=0; d<3; ++d) {
        s.remove_covered(new_open[d],old_open,d);
        s.remove_covered(new_closed[d],old_closed,d);
        s.open_diff[d]=new_open[d].size();
        s.closed_diff[d]=new_closed[d].size();
        if (s.open_diff[d]) { mixed=true; s.depth=std::max(s.depth,2-d); }
        // Unedited closures were proved by the physical donors above.
        if (d && s.closed_diff[d]) { mixed=true; s.depth=std::max(s.depth,3-d); }
        std::cerr << "budget " << d << " open " << s.open_diff[d] << " closed " << s.closed_diff[d] << '\n';
    }
    if (mixed) {
        Shell out(a,s.obs,s.offset,x,true);
        collapse(out);
        s.mixed(out,new_open,new_closed);
    }
    std::cout << "tips\tbefore\tafter\tsites\tpair_bonus\tlocal_floor\tlocal_misses\tlocal_products\tinside_products\toutside_products\tpeak"
              << "\topen0\topen1\topen2\tclosed0\tclosed1\tclosed2\tdepth"
              << "\toutside0\toutside1\toutside2\tmiss0\tmiss1\tmiss2"
              << "\topen_trials\tremaining\tresolved\tclosed_trials\tbest"
              << "\tprior_profiles\tnew_profiles\tliteral\tcolumns\tmissing\n"
              << bits(s.mask) << '\t' << a.total << '\t' << b.total << '\t' << s.floor.sites
              << '\t' << s.floor.pairs.size() << '\t' << s.local_min << '\t' << s.local_misses
              << '\t' << s.work_local << '\t' << s.work_inside << '\t' << s.work_outside << '\t' << s.peak;
    for (auto v:s.open_diff) std::cout << '\t' << v;
    for (auto v:s.closed_diff) std::cout << '\t' << v;
    std::cout << '\t' << s.depth;
    for (auto v:s.outside) std::cout << '\t' << v;
    for (auto v:s.misses) std::cout << '\t' << v;
    std::cout << '\t' << s.open_trials << '\t' << s.remaining << '\t' << s.scored << '\t' << s.closed_trials
              << '\t' << s.offset+s.best << '\t' << s.old_count << '\t' << s.comparisons << '\t' << s.literal
              << '\t' << s.columns << '\t' << s.unmatched << '\n';
    check(std::cout.flush() && s.best==s.goal, "unresolved improvement");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B29 interior proof: " << e.what() << '\n';
    return 1;
}
