// Compare compact products with the raw moment pass. Independently
// check full-language containment of the last panel and old overlap.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main
int main(int argc,char** argv)try{
    check(argc==8,"B24 N B25 N FINAL N MARKED");
    Graph a,b,p;
    load(a,argv[1],argv[2]);load(b,argv[3],argv[4]);load(p,argv[5],argv[6]);
    std::ofstream out(argv[7]);
    out<<"panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(b,"B25",out);
    check(bool(out.flush()),"mark report");
    auto old=intersection(a,p),full=intersection(b,p);
    check(full==p.total && full>=old,"missing final panel starts");
    std::cout<<"trees\tcommon_B25\tcommon_B24\tnew_since_B24\n"
             <<p.total<<'\t'<<full<<'\t'<<old<<'\t'<<full-old<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<"overlap: "<<e.what()<<'\n';return 1;}
