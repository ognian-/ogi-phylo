// Use the B28 independent arc, physical witness, multiplicity and packed
// set checks on the new base. The older entry point fixes B27 inventory.
#include "b23_enrich_probe.hpp"
#define main archived_b28_donor_audit
#include "b28_enrich_validate.cpp"
#undef main
int main(int argc,char** argv) try {
    check(argc==5,"OBS B31 COUNT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Audit a{h,argv[4]};
    a.ids.reserve(750000);
    for(auto& sp:a.g.spans)a.rank(sp.m);
    a.in.resize(a.g.spans.size());a.out.resize(a.g.spans.size());
    for(auto& n:a.g.nodes){a.in[n.span]+=n.inside;a.out[n.span]+=n.outside;}
    check(a.s.old.size()==31458687,"B31 active inventory");
    a.add(false);
    check(a.s.old.size()==31602933,"B31 paid inventory");
    a.add(true);
    a.donors();
    a.packed();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
