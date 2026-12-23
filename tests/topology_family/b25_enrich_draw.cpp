// Fixed physical offers from B23 and B24. Account for all paid rights,
// including the ones which have never occurred at the winning score.
#include "b24_enrich_census.hpp"
namespace {
void recode(Census& c) {
    auto& lookup=c.lookup;
    lookup.reserve(700000);
    auto& g=c.live.g;
    for(auto& sp:g.spans)c.rank(sp.m);
    for(auto& sp:c.past.g.spans){
        auto j=c.rank(sp.m);check(j<g.spans.size(),"missing historical span");
        c.forward.push_back(j);
    }
    auto& active=c.live.s.old;
    auto initial=active.size();
    std::ifstream list(c.root+"old.list");
    std::ofstream out(c.root+"dormant.tsv");
    out<<"parent\tleft\tright\n";
    string file;
    U n=0;
    while(std::getline(list,file)){
        std::ifstream in(file);
        string row;
        std::getline(in,row);
        if(!n++) {
            check(row=="state\tmask\tnamed_count\tchildren","old grammar header");
            for(auto& node:c.past.g.nodes)for(U j=node.start;j<node.stop;++j){
                auto [a,b]=c.past.g.arcs[j];
                check(active.contains(Paid::edge(c.forward[c.past.g.nodes[a].span],
                      c.forward[c.past.g.nodes[b].span])),"lost old production");
            }
            continue;
        }
        check(row=="parent\tleft\tright","menu header");
        while(std::getline(in,row)) {
            const char *p=row.data(),*end=p+row.size();
            auto parent=mask(field(p,end)),a=mask(field(p,end)),b=mask(std::string_view(p,end-p));
            check(unite(a,b)==parent,"old named split");
            auto x=c.rank(a),y=c.rank(b);
            if(active.insert(Paid::edge(x,y)).second)out<<row<<'\n';
        }
        check(in.eof(),"input menu");
    }
    check(n==3&&active.size()==16423888&&out.flush(),"B24 inventory");
    std::cout<<"inputs\taccepted\tdormant\tpaid\n"<<n<<'\t'<<initial<<'\t'
             <<active.size()-initial<<'\t'<<active.size()<<'\n'<<std::flush;
}
struct Sampling {
    Census& c;
    void sample(History& h,bool current,U uniform,U targeted) {
        auto& g=h.g;auto& s=h.s;
        const auto& v=g.nodes;
        std::ofstream out(c.root+(current?"fresh.tsv":"stale.tsv"));
        out<<"probe\tp\tc\tx\ty\tz\tcost\tfresh\tlocal\treceiver\n";
        // Same receiver for both histories. These initial prices use physical
        // donor endpoints with the complete B24 span counts on the other side.
        const auto& common=c.live.g;
        vector<N> inside(common.spans.size()),outside(common.spans.size());
        for(auto& n:common.nodes){inside[n.span]+=n.inside;outside[n.span]+=n.outside;}
        s.eligible.clear();
        vector<Wide> weights;
        Wide sum=0;
        auto scale=mpz_sizeinbase(g.total.get_mpz_t(),2);
        for(U i=0;i<v.size();++i)if(s.size(i)>=3){
            s.eligible.push_back(i);
            N total=v[i].inside*v[i].outside;
            auto bits=mpz_sizeinbase(total.get_mpz_t(),2);
            check(bits<=scale&&total>0,"support range");
            sum+=Wide(1)<<(32-std::min<size_t>(32,(scale-bits)/4));
            weights.push_back(sum);
        }
        s.rng.state=0x8c4ca71bc0192f37ULL;
        auto label=[&](U i){return current?v[i].span:c.forward[v[i].span];};
        std::map<std::array<U,4>,U> totals;
        for(U j=0;j<uniform+targeted;++j) {
            U pos;
            if(j<uniform)pos=s.rng.pick(id(s.eligible.size()));
            else {
                Wide k=Wide((__uint128_t(s.rng.draw())*sum)>>64);
                pos=std::upper_bound(weights.begin(),weights.end(),k)-weights.begin();
            }
            auto t=s.tripod(s.eligible.at(pos));
            auto actual=join(join(s.in[t.x],s.in[t.y]),s.in[t.z]);
            check(join(actual,s.out[t.p]).cost==629,"dead donor");
            U price=join(s.rotated(t),s.out[t.p]).cost;
            check(price>=629,"strict improvement in fresh offer");
            auto hit=c.lookup.find(unite(s.label(t.x),s.label(t.z)));
            U m=hit==c.lookup.end()?none:hit->second;
            auto& menu=c.live.s.old;
            U fresh=(menu.contains(Paid::edge(label(t.x),label(t.z)))?0u:1u)
                    |(m!=none&&menu.contains(Paid::edge(label(t.y),m))?0u:2u);
            ++totals[{U(j>=uniform),price,fresh,U(m==none)}];
            if(!fresh)continue;
            N l=v[t.x].inside*v[t.z].inside,u=v[t.y].inside*v[t.p].outside;
            N weight=l*u;
            Wide base=encode(weight);
            if(m<inside.size()) {
                if(fresh&1)weight+=l*outside[m];
                if(fresh&2)weight+=u*inside[m];
            }
            out<<j<<'\t';t.print(out);
            out<<'\t'<<price<<'\t'<<fresh<<'\t'<<base<<'\t'<<encode(weight)<<'\n';
        }
        check(bool(out.flush()),"probe file");
        std::ofstream summary(c.root+(current?"fresh-prices.tsv":"stale-prices.tsv"));
        summary<<"biased\tprice\tfresh\tmissing\tdraws\n";
        for(auto [k,count]:totals)summary<<k[0]<<'\t'<<k[1]<<'\t'<<k[2]<<'\t'<<k[3]<<'\t'<<count<<'\n';
        check(bool(summary.flush()),"summary");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==9,"OBS S N0 V N1 PREFIX UNIFORM TARGETED");
    Observations obs(argv[1]);
    History past(obs,argv[2],argv[3]),live(obs,argv[4],argv[5]);
    Census c{past,live,argv[6]};
    recode(c);
    Sampling data{c};
    data.sample(past,false,std::stoul(argv[7]),0);
    data.sample(live,true,std::stoul(argv[7]),std::stoul(argv[8]));
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
