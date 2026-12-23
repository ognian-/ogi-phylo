#include "b24_cross_domains.hpp"
int main(int argc,char** argv) try {
    check(argc==5,"OBS V N1 PREFIX");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    Domains graph{history,argv[4],history.g};
    graph.propagate(obs);
    graph.widen();
    // Temporary same-host interchange. One interior and exterior row
    // per named span. Tabulated receipts are portable.
    std::ofstream out(string(argv[4])+"domains.bin",std::ios::binary);
    for(auto& sp:history.g.spans)for(auto data:{&graph.inside,&graph.outside})
        out.write(reinterpret_cast<const char*>(&(*data)[sp.first]),sizeof(Row));
    check(bool(out.flush()),"domain cache");
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
