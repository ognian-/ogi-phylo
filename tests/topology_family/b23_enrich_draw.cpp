// Fixed physical probes before any intervention. Uses only B22 source menus.
#include "b23_enrich_probe.hpp"
namespace {
void generate(History& h,const string& menu,const string& prefix,U draws) {
    auto& s=h.s;
    Paid paid(s,menu);
    s.eligible.clear();
    const auto& g=s.g;
    const auto& v=g.nodes;
    for(U i=0;i<v.size();++i)if(s.size(i)>=3)s.eligible.push_back(i);
    s.rng.state=0x824adfd0e8ccbb41ULL;
    std::ofstream missing(prefix+"missing.tsv"),neutral(prefix+"neutral.tsv");
    string header="probe\tp\tc\tx\ty\tz\tcost\tfresh\tlocal\treceiver\n";
    missing<<header;neutral<<header;
    auto emit=[&](auto& file,const Candidate& r){
        file<<r.probe<<'\t';r.t.print(file);
        file<<'\t'<<r.cost<<'\t'<<r.fresh<<'\t'<<r.base<<'\t'<<r.receiver<<'\n';
    };
    vector<N> inside(g.spans.size()),outside(g.spans.size());
    for(auto& n:v){inside[n.span]+=n.inside;outside[n.span]+=n.outside;}
    std::map<std::array<U,3>,U> totals;
    for(U j=0;j<draws;++j) {
        auto t=s.tripod(s.eligible[s.rng.pick(id(s.eligible.size()))]);
        auto actual=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
        check(join(actual,s.out[t.p]).cost==629,"price changed at source");
        auto price=join(s.rotated(t),s.out[t.p]).cost;
        check(price>=629,"strict improvement in draw");
        auto hit=paid.lookup.find(unite(s.label(t.x),s.label(t.z)));
        U middle=hit==paid.lookup.end()?none:hit->second;
        auto [x,z,y]=h.key(t);
        U fresh=!s.old.contains(Paid::edge(x,z))?1:0;
        if(middle==none||!s.old.contains(Paid::edge(middle,y)))fresh|=2;
        ++totals[{price,fresh,U(middle==none)}];
        if(!fresh||(price!=629&&middle!=none))continue;
        N l=v[t.x].inside*v[t.z].inside,u=v[t.y].inside*v[t.p].outside;
        N historical=l*u;
        Candidate r{j,t,price,fresh,encode(historical)};
        if(middle<inside.size()) {
            if(fresh&1)historical+=l*outside[middle];
            if(fresh&2)historical+=u*inside[middle];
        }
        r.receiver=encode(historical);
        if(middle==none) {
            check(fresh==3,"missing partner charge");
            emit(missing,r);
        }
        if(price==629)emit(neutral,r);
    }
    check(neutral.flush()&&missing.flush(),"sample write");
    std::cout<<"cost\tfresh\tmissing\tdraws\n";
    for(auto [k,count]:totals)std::cout<<k[0]<<'\t'<<k[1]<<'\t'<<k[2]<<'\t'<<count<<'\n';
}
}
int main(int argc,char** argv) try {
    check(argc==7,"expected OBS GRAMMAR COUNT MENU PREFIX DRAWS");
    Observations obs(argv[1]);
    History history(obs,argv[2],argv[3]);
    generate(history,argv[4],argv[5],std::stoul(argv[6]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
