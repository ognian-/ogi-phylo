// Fixed physical offers. Run and seal before building any new chart.
#include "b24_enrich_census.hpp"
namespace {
struct Sampling {
    Census& c;
    void sample(History& h,bool current,U trials) {
        auto& g=h.g;auto& s=h.s;
        const auto& v=g.nodes;
        std::ofstream out(c.root+(current?"fresh.tsv":"stale.tsv"));
        out<<"probe\tp\tc\tx\ty\tz\tcost\tfresh\tlocal\treceiver\n";
        vector<N> inside(g.spans.size()),outside(g.spans.size());
        for(auto& n:v){inside[n.span]+=n.inside;outside[n.span]+=n.outside;}
        s.eligible.clear();
        for(U i=0;i<v.size();++i)if(s.size(i)>=3)s.eligible.push_back(i);
        s.rng.state=0x67605624229f6af3ULL;
        auto label=[&](U i){return current?v[i].span:c.forward[v[i].span];};
        std::map<std::array<U,3>,U> totals;
        for(U j=0;j<trials;++j) {
            auto t=s.tripod(s.eligible[s.rng.pick(id(s.eligible.size()))]);
            auto actual=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
            check(join(actual,s.out[t.p]).cost==629,"dead donor");
            U price=join(s.rotated(t),s.out[t.p]).cost;
            check(price>=629,"strict improvement in fresh offer");
            auto hit=c.lookup.find(unite(s.label(t.x),s.label(t.z)));
            U m=hit==c.lookup.end()?none:hit->second;
            auto& menu=c.live.s.old;
            U fresh=(menu.contains(Paid::edge(label(t.x),label(t.z)))?0u:1u)
                    |(m!=none&&menu.contains(Paid::edge(label(t.y),m))?0u:2u);
            ++totals[{price,fresh,U(m==none)}];
            if(!fresh)continue;
            N l=v[t.x].inside*v[t.z].inside,u=v[t.y].inside*v[t.p].outside;
            N weight=l*u;
            Wide base=encode(weight);
            if(!current)m=m<c.inverse.size()?c.inverse[m]:none;
            if(m<inside.size()) {
                if(fresh&1)weight+=l*outside[m];
                if(fresh&2)weight+=u*inside[m];
            }
            out<<j<<'\t';t.print(out);
            out<<'\t'<<price<<'\t'<<fresh<<'\t'<<base<<'\t'<<encode(weight)<<'\n';
        }
        check(bool(out.flush()),"probe file");
        std::ofstream summary(c.root+(current?"fresh-prices.tsv":"stale-prices.tsv"));
        summary<<"price\tfresh\tmissing\tdraws\n";
        for(auto [k,count]:totals)summary<<k[0]<<'\t'<<k[1]<<'\t'<<k[2]<<'\t'<<count<<'\n';
        check(bool(summary.flush()),"summary");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==9,"OBS S N0 V N1 PREFIX PAID DRAWS");
    Observations obs(argv[1]);
    History past(obs,argv[2],argv[3]),live(obs,argv[4],argv[5]);
    Census c{past,live,argv[6]};
    c.recode(std::stoul(argv[7]));
    Sampling data{c};
    data.sample(past,false,std::stoul(argv[8]));
    data.sample(live,true,std::stoul(argv[8]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
