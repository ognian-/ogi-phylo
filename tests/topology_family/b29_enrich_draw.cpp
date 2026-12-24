// Match the cost of adding independent histories to one common base.
// All history-specific credit and seen-right sets restart at each stream.
#include "b23_enrich_probe.hpp"
#define main archived_b27_enrichment_draw
#include "b27_enrich_draw.cpp"
#undef main
namespace {
constexpr Wide histories[]{
    0x1623ad90e5742670ULL,0x28569b467dcd7041ULL,0xd69bc7b429dea4ecULL,0x92d2812bb6625ab4ULL,
    0x004ccf02f63d77efULL,0xdb65a3da1bdf648bULL,0x082cf9fe99a80298ULL,0x54d91e4f0121b161ULL};
constexpr Wide cap=22000000,maxAttempt=38;
struct Extensions: Campaign {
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
        check(input.eof()&&os.flush()&&s.old.size()==28692637,"B28 inventory");
        std::cout<<"b28_active\tb28_dormant\tprepaid\n"<<active<<'\t'
                 <<s.old.size()-active<<'\t'<<s.old.size()<<'\n'<<std::flush;
        claims.reserve(2500000);
        rules<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
        donors<<"probe\tp\tc\tx\ty\tz\troute\n";
        draws<<"stream\tseed\tarm\tfirst_probe\tdraws\tneutral\tpaid\tsingles\tpairs\tnovel"
               "\trights\tnew_in_union\tcumulative\tcdf_builds\n";
        waves<<"stream\tend\tneutral\tpaid\tsingles\tpairs\tnovel\trights\tcomparisons\tunits\n";
        work<<"stream\tparents\tcdf_writes\tcomparisons\twords\tunits\tremaining\n";
        s.eligible.clear();
        for(U i=0;i<g.nodes.size();++i)if(s.size(i)>=3){
            s.eligible.push_back(i);
            auto& v=g.nodes[i];
            N current=v.inside*v.outside,n=(current<<40)/g.total;
            mass.push_back(std::max<Wide>(1,n.get_ui()));
        }
    }
    void sample(U stream,U seed,U arm){
        U last=id(claims.size()),builds=0,n=0;
        Stats stat(id(g.nodes.size()));
        s.rng.state=histories[seed];
        vector<Wide> cdf(mass.size());
        check(mass.size()<(1u<<19),"increase comparison allowance");
        Wide comparisons=0,units=0;
        auto checkpoint=[&]{
            waves<<stream<<'\t'<<n<<'\t'<<stat.neutral<<'\t'<<stat.paid<<'\t'<<stat.singles
                 <<'\t'<<stat.pairs<<'\t'<<stat.novel<<'\t'<<stat.rights<<'\t'
                 <<comparisons<<'\t'<<units<<'\n';
        };
        bool base=seed<4;
        while(!base||n<500000){
            bool rebuild=!n||(arm&&n%block==0);
            Wide fixed=rebuild?1+mass.size():0;
            if(!base&&units+fixed+maxAttempt>cap)break;
            check(n<750000,"draw limit");
            if(rebuild){
                ++builds;
                Wide total=0;
                for(U k=0;k<mass.size();++k){
                    U p=s.eligible[k];Wide w=mass[k];
                    if(n)w=std::max<Wide>(1,(__uint128_t(w)*20*(2+stat.credit[p]))/(40+stat.pulls[p]));
                    check(w<=UINT64_MAX-total,"sampling weight overflow");
                    total+=w;cdf[k]=total;
                }
            }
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
            ++n;
            Wide next=builds*(1+mass.size())+12ULL*n+comparisons+2*stat.neutral+
                      2*stat.singles+3*stat.pairs+stat.rights;
            check(next<=units+fixed+maxAttempt,"undercharged draw");
            units=next;
            if(n%block==0)checkpoint();
        }
        if(n%block)checkpoint();
        check(s.rng.state==histories[seed]+5ULL*n*0x9e3779b97f4a7c15ULL,"paired draw schedule");
        close(stream,seed,arm,n,last,builds,stat);
        work<<stream<<'\t'<<mass.size()<<'\t'<<builds*mass.size()<<'\t'<<comparisons<<'\t'
            <<5*n<<'\t'<<units<<'\t'<<(base?0:cap-units)<<'\n';
        check(bool(work.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"OBS B28 COUNT DORMANT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Extensions data{{h,argv[5]}};
    data.open(argv[4]);
    for(U seed=0;seed<4;++seed)data.sample(seed,seed,1);
    for(U i=0;i<4;++i)
        for(U arm=0;arm<2;++arm)data.sample(4+2*i+arm,4+i,arm);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
