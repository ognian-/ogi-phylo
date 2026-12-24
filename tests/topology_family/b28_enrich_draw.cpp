// Fixed B27 donors. Reuse the literal-tripod check and exposure receipt
// unchanged. The new comparison is a reservation in the draw schedule.
#include "b23_enrich_probe.hpp"
#define main archived_b27_enrichment_draw
#include "b27_enrich_draw.cpp"
#undef main

namespace {
constexpr Wide pairedSeeds[]{0x827ab801ee27c129ULL,0x4773ef45f52de7d3ULL,
                              0x3f61786733d435d1ULL,0x21f93c3d6c30e266ULL};
struct Paired: Campaign {
    std::ofstream work{root+"drawing.tsv"};
    void open(const string& prior) {
        lookup.reserve(750000);spans.reserve(750000);
        in.resize(g.spans.size());out.resize(g.spans.size());
        for(auto& sp:g.spans)rank(sp.m);
        for(auto& v:g.nodes){in[v.span]+=v.inside;out[v.span]+=v.outside;}
        auto active=s.old.size();
        string row;
        std::ifstream input(prior);
        std::getline(input,row);check(row=="parent\tleft\tright","inventory header");
        std::ofstream os(root+"dormant.tsv");os<<row<<'\n';
        while(std::getline(input,row)){
            const char *p=row.data(),*end=p+row.size();
            auto parent=mask(field(p,end)),a=mask(field(p,end)),b=mask(std::string_view(p,end-p));
            check(unite(a,b)==parent,"old named split");
            rank(parent);U x=rank(a),y=rank(b);
            if(s.old.insert(Paid::edge(x,y)).second)os<<row<<'\n';
        }
        check(input.eof()&&os.flush()&&s.old.size()==27955687,"B27 inventory");
        std::cout<<"b27_active\tb27_dormant\tprepaid\n"<<active<<'\t'
                 <<s.old.size()-active<<'\t'<<s.old.size()<<'\n'<<std::flush;
        claims.reserve(2500000);
        rules<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
        donors<<"probe\tp\tc\tx\ty\tz\troute\n";
        draws<<"stream\tseed\tarm\tfirst_probe\tdraws\tneutral\tpaid\tsingles\tpairs\tnovel"
               "\trights\tnew_in_union\tcumulative\tcdf_builds\n";
        waves<<"stream\tend\tneutral\tpaid\tsingles\tpairs\tnovel\trights\n";
        work<<"stream\tparents\tcdf_writes\tcomparisons\twords\tproportional\tadaptive\n";
        s.eligible.clear();
        for(U i=0;i<g.nodes.size();++i)if(s.size(i)>=3){
            s.eligible.push_back(i);
            auto& v=g.nodes[i];
            N current=v.inside*v.outside,n=(current<<40)/g.total;
            mass.push_back(std::max<Wide>(1,n.get_ui()));
        }
    }
    void paired(U stream,U seed,U arm,U n){
        U last=id(claims.size()),builds=0,proportional=0;
        Stats stat(id(g.nodes.size()));
        s.rng.state=pairedSeeds[seed];
        vector<Wide> frozen(mass.size()),adapt(mass.size());
        Wide comparisons=0;
        for(U j=0;j<n;++j){
            // The first adaptive block has exactly the proportional law.
            // Retain this first CDF for the reserved stream.
            if(!j||(arm&&j%block==0)){
                auto& cdf=j?adapt:frozen;
                ++builds;
                Wide total=0;
                for(U k=0;k<mass.size();++k){
                    U p=s.eligible[k];Wide w=mass[k];
                    if(j)w=std::max<Wide>(1,(__uint128_t(w)*20*(2+stat.credit[p]))/(40+stat.pulls[p]));
                    check(w<=UINT64_MAX-total,"sampling weight overflow");
                    total+=w;cdf[k]=total;
                }
            }
            bool reserve=!arm||(arm==2&&j%4==3);
            proportional+=reserve;
            const auto& cdf=(reserve||j<block)?frozen:adapt;
            Wide key=Wide((__uint128_t(s.rng.draw())*cdf.back())>>64);
            U left=0,right=id(cdf.size());
            while(left<right){
                ++comparisons;
                U mid=left+(right-left)/2;
                if(key<cdf[mid])right=mid;
                else left=mid+1;
            }
            U p=s.eligible[left];
            auto [c,z]=s.sample(p);
            bool flip=s.rng.pick(2);
            if(s.size(c)==1||(s.size(z)>1&&flip))std::swap(c,z);
            auto [x,y]=s.sample(c);
            if(s.rng.pick(2))std::swap(x,y);
            probe(stat,2,{p,c,x,y,z}); // B27 exposure-weighted novelty
            if((j+1)%block==0)wave(stream,j+1,stat);
        }
        check(s.rng.state==pairedSeeds[seed]+5ULL*n*0x9e3779b97f4a7c15ULL,"paired draw schedule");
        close(stream,seed,arm,n,last,builds,stat);
        work<<stream<<'\t'<<mass.size()<<'\t'<<builds*mass.size()<<'\t'<<comparisons<<'\t'
            <<5*n<<'\t'<<proportional<<'\t'<<n-proportional<<'\n';
        check(bool(work.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"OBS B27 COUNT DORMANT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Paired data{{h,argv[5]}};
    data.open(argv[4]);
    for(U seed=0;seed<4;++seed)
        for(U k=0;k<3;++k)data.paired(3*seed+k,seed,k,500000);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
