// Count the optional replacement and its overlap independently from
// all contraction profiles, with the original named product automaton.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main
int main(int argc,char** argv)try{
    check(argc==16,"B25 N B26 N PANEL N ACTIVE N GRAFT N A N B N MARKED");
    Graph old,full,base,active,graft,a,b;
    load(old,argv[1],argv[2]);load(full,argv[3],argv[4]);
    load(base,argv[5],argv[6]);load(active,argv[7],argv[8]);load(graft,argv[9],argv[10]);
    load(a,argv[11],argv[12]);load(b,argv[13],argv[14]);
    std::ofstream out(argv[15]);
    out<<"panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B26",out);
    check(bool(out.flush()),"mark report");
    check(intersection(a,b)==0,"historical donors overlap");
    check(intersection(base,active)==active.total&&intersection(graft,active)==active.total
          &&intersection(base,graft)==active.total,"active intersection mismatch");
    std::cout<<"panel\ttrees\tcommon_B26\tcommon_B25\tcommon_A\tcommon_B\tcommon_H\n";
    auto tally=[&](const char* name,const Graph& g){
        auto before=intersection(old,g),after=intersection(full,g);
        check(after==g.total&&before<=after,"unrecognized named start");
        std::cout<<name<<'\t'<<g.total<<'\t'<<after<<'\t'<<before<<'\t'<<intersection(a,g)
                 <<'\t'<<intersection(b,g)<<'\t'<<intersection(base,g)<<std::endl;
    };
    tally("H",base);
    tally("active",active);
    tally("graft",graft);
    return 0;
}catch(const std::exception& e){std::cerr<<"overlap: "<<e.what()<<'\n';return 1;}
