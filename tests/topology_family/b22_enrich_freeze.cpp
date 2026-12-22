// This process has no input from the paired-offer or new price charts.
#include "b22_enrich_donor.hpp"
int main(int argc,char** argv) try {
    check(argc==6,"OBS OLD N0 TRIALS FILE");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    auto& s=h.s;
    s.eligible.clear();
    for(U i=0;i<h.g.nodes.size();++i)if(s.size(i)>=3)s.eligible.push_back(i);
    s.rng.state=0x9ca7543ebf1686d1ULL;
    struct Example { History::Key key; U probe; Tripod t; };
    U trials=std::stoul(argv[4]);
    vector<Example> rows;
    rows.reserve(trials);
    for(U j=0;j<trials;++j) {
        auto t=s.tripod(s.eligible[s.rng.pick(id(s.eligible.size()))]);
        auto actual=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
        check(join(actual,s.out[t.p]).cost==629,"dead sample");
        auto price=join(s.rotated(t),s.out[t.p]).cost;
        check(price>=629,"strict improvement requires its own chart");
        if(price==629)rows.push_back({h.key(t),j,t});
    }
    std::sort(rows.begin(),rows.end(),[](auto& a,auto& b){
        return a.key==b.key?a.probe<b.probe:a.key<b.key;
    });
    std::ofstream out(argv[5]);
    out<<"xspan\tzspan\tyspan\tprobe\tparent\tchild\tx\ty\tz\n";
    History::Key previous{none,none,none};
    U n=0;
    for(auto& row:rows)if(row.key!=previous) {
        previous=row.key;++n;
        for(auto k:row.key)out<<k<<'\t';
        out<<row.probe<<'\t';row.t.print(out);out<<'\n';
    }
    check(bool(out.flush()),"freeze failed");
    std::cout<<"probes\tneutral\tdistinct\n"<<trials<<'\t'<<rows.size()<<'\t'<<n<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
