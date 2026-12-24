// Second builder. Check the named size and intersections of every
// selection independently of the active substitution chain.
#define main b32_projection_main
#include "b32_distance_projection.cpp"
#undef main

int main(int argc,char** argv) try {
    check(argc==19,"BASE N FULL N PRICED N D N E N FIXED N B31 N NINE N SELECTED DIR");
    Graph a,b,g,d,e,f,old,n;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    g.read(argv[5],N(argv[6]));
    d.read(argv[7],N(argv[8]));
    e.read(argv[9],N(argv[10]));
    f.read(argv[11],N(argv[12]));
    old.read(argv[13],N(argv[14]));
    n.read(argv[15],N(argv[16]));
    NamedProduct p(a,b); p.intersect();
    check(p.matches.back().inside==a.total,"missing base");
    std::ifstream input(argv[17]);
    string line,dir=argv[18];
    std::getline(input,line);
    std::map<string,vector<Arc>> panels;
    while (std::getline(input,line)) {
        std::istringstream parser(line);
        string name,part;
        U i,j;
        check(bool(parser>>name>>part>>i>>j),"selection row");
        panels[name].push_back({i,j});
    }
    check(input.eof() && panels.size()>=3,"missing simultaneous builds");
    std::cout << "panel\tstates\timages\tnodes\trules\ttrees\tcommon_final\tcommon_D\tcommon_E"
              << "\tcommon_fixed\tcommon_B31\tcommon_nine\n";
    for (const auto& [key,selected]:panels) {
        std::cout << key << '\t';
        Graph h=substitute(a,b,p,selected,dir+"/"+key+".tsv");
        N common=named_intersection(h,g),pre=named_intersection(h,d);
        check(pre==d.total && ((common==g.total && h.total==g.total)==(key=="priced")),
              "wrong prior intersection");
        std::cout << '\t' << common << '\t' << pre << '\t' << named_intersection(h,e)
                  << '\t' << named_intersection(h,f) << '\t' << named_intersection(h,old)
                  << '\t' << named_intersection(h,n) << std::endl;
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B33 projection: " << e.what() << '\n';
    return 1;
}
