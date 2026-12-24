// Independent dense credit replay with explicit receiver lookups.
// Model the fused stop, so every proposal should match the paid run.
#include "b23_enrich_probe.hpp"
#define main archived_b27_enrichment_draw
#include "b27_enrich_draw.cpp"
#undef main
namespace {
constexpr Wide histories[]{
    0xf19083ec9d2bf925ULL,0xfea292189edf070cULL,0x9cc65b9bba9fe97fULL,0xa3382b44e73e2647ULL,
    0x936f634a5bd7cbd4ULL,0x5c2a23af7c1252c5ULL,0xd35cd7c0cb3cdbbdULL,0x2aed2001cbb6b0b6ULL};
constexpr Wide cap=22000000;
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
        check(input.eof()&&os.flush()&&s.old.size()==33786970,"B33 inventory");
        std::cout<<"b33_active\tb33_dormant\tprepaid\n"<<active<<'\t'
                 <<s.old.size()-active<<'\t'<<s.old.size()<<'\n'<<std::flush;
        claims.reserve(2500000);
        rules<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
        donors<<"probe\tp\tc\tx\ty\tz\troute\n";
        draws<<"stream\tseed\tarm\tfirst_probe\tdraws\tneutral\tpaid\tsingles\tpairs\tnovel"
               "\trights\tnew_in_union\tcumulative\tcdf_builds\n";
        waves<<"stream\tend\tneutral\tpaid\tsingles\tpairs\tnovel\trights\tcomparisons\tunits\textra\tcredited\treward\n";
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
        vector<Wide> credit(g.nodes.size());
        std::unordered_set<U> fresh;
        Wide extra=0,reward=0,hits=0;
        Wide comparisons=0,units=extra,maxAttempt=38;
        auto checkpoint=[&]{
            waves<<stream<<'\t'<<n<<'\t'<<stat.neutral<<'\t'<<stat.paid<<'\t'<<stat.singles
                 <<'\t'<<stat.pairs<<'\t'<<stat.novel<<'\t'<<stat.rights<<'\t'
                 <<comparisons<<'\t'<<units<<'\t'<<extra<<'\t'<<hits<<'\t'<<reward<<'\n';
        };
        while(true){
            bool rebuild=n%block==0;
            Wide fixed=rebuild?1+mass.size():0;
            if(units+fixed+maxAttempt>cap)break;
            check(n<750000,"draw limit");
            if(rebuild){
                ++builds;
                Wide total=0;
                for(U k=0;k<mass.size();++k){
                    U p=s.eligible[k];Wide w=mass[k];
                    Wide points=credit[p];
                    if(n)w=std::max<Wide>(1,(__uint128_t(w)*20*(2+points))/(40+stat.pulls[p]));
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
            Wide before=stat.credit[p];
            probe(stat,2,{p,c,x,y,z}); // Y credit updates on internally novel offers.
            if(stat.credit[p]>before){
                U m=lookup.at(unite(s.label(x),s.label(z)));
                auto& v=g.nodes;
                U awarded=0;
                for(auto edge:{Paid::edge(v[x].span,v[z].span),Paid::edge(m,v[y].span)}){
                    auto it=claims.find(edge);
                    if(it==claims.end()||!fresh.insert(it->second).second)continue;
                    ++awarded;
                }
                check(awarded>0&&awarded<=2,"credit lookup");
                awarded=1+(awarded-1)*(arm-1);
                hits+=awarded;
                credit[p]+=awarded*(stat.credit[p]-before);
                reward+=awarded*(stat.credit[p]-before);
            }
            check(stat.rights==fresh.size(),"missing grant");
            ++n;
            Wide next=extra+builds*(1+mass.size())+12ULL*n+comparisons+2*stat.neutral+
                      2*stat.singles+3*stat.pairs+stat.rights;
            check(next<=units+fixed+maxAttempt,"undercharged draw");
            units=next;
            if(n%block==0)checkpoint();
        }
        if(n%block)checkpoint();
        check(s.rng.state==histories[seed]+5ULL*n*0x9e3779b97f4a7c15ULL,"paired draw schedule");
        close(stream,seed,arm,n,last,builds,stat);
        work<<stream<<'\t'<<mass.size()<<'\t'<<builds*mass.size()<<'\t'<<comparisons<<'\t'
            <<5*n<<'\t'<<units<<'\t'<<(cap-units)<<'\n';
        check(bool(work.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"OBS B33 COUNT DORMANT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Extensions data{{h,argv[5]}};
    data.open(argv[4]);
    for(U stream=0;stream<20;++stream){
        U seed=stream<12?stream/3:4+(stream-12)/2;
        data.sample(stream,seed,1+(stream<12?stream%3:stream%2));
    }
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
