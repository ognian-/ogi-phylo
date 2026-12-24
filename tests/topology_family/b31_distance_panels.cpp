// Build independent fixed and reopened winners in the two source
// grammars. The next reader checks all counts by synchronized products.
#define B31_DISTANCE_LIBRARY
#include "b31_distance_chain.cpp"
#undef B31_DISTANCE_LIBRARY
namespace {
void export_panel(const Choices& s,U mask,const string& name,const string& dir) {
    N n=write(s,mask,0,dir+"/"+name+".tsv");
    std::cout << name << '\t' << n << std::endl;
}
}
int main(int argc,char** argv) try {
    check(argc==12,"DIR V COUNT U COUNT J COUNT B29 COUNT B30 COUNT");
    string dir=argv[1];
    Graph v,u,j;
    v.read(argv[2],N(argv[3])); v.reverse();
    u.read(argv[4],N(argv[5])); u.reverse();
    j.read(argv[6],N(argv[7])); j.reverse();
    std::cout << "panel\ttrees\n";
    {
        Graph old;
        old.read(argv[8],N(argv[9]));
        auto legacy=grants(u,old,{{11602,58995},{11604,58997},{17252,71701},{17253,71701},
                                  {1484,4301},{6855,32389},{24492,325771}});
        export_panel(legacy,112,"restored",dir);
        export_panel(legacy,117,"old_single",dir);
        export_panel(legacy,127,"old_nested",dir);
    }
    Graph full;
    full.read(argv[10],N(argv[11]));
    {
        auto fixed=grants(v,full,{{10240,58990},{10330,59112},{16114,99728},{16115,99729},
                                  {1437,4301},{5737,32389},{18444,325916},{10241,58991},{10242,58992}});
        export_panel(fixed,119,"fixed_single",dir);
        export_panel(fixed,399,"same_prefix",dir);
        export_panel(fixed,511,"fixed",dir);
    }
    {
        auto fresh=grants(j,full,{{11602,58995},{11604,58997},{17252,71701},{17253,71701},
                                  {1484,4301},{6855,32389},{24492,325916}});
        export_panel(fresh,112,"reanchored",dir);
        export_panel(fresh,117,"nested_single",dir);
    }
    check(bool(std::cout.flush()),"panel summary");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B31 panels: " << e.what() << '\n';
    return 1;
}
