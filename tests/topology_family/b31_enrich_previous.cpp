// Independent B30 replay. Only donor inventory and seeds change.
// Match the cost of adding independent histories to one common base.
// All history-specific credit and seen-right sets restart at each stream.
#include "b23_enrich_probe.hpp"
#define main archived_b27_enrichment_draw
#include "b27_enrich_draw.cpp"
#undef main
namespace {
constexpr Wide histories[]{
    0xc41ef3727c8e59adULL,0x936b243a5a2d185bULL,0xeeb33e874be94840ULL,0xf0c12ec36671288eULL,
    0x84f545d7db165403ULL,0x9ca25f98b4ac2a89ULL,0x042d64df43019d56ULL,0xe59c4ddade422315ULL};
constexpr Wide cap=22000000,prefix=400000;
struct Extensions: Campaign {
    std::ofstream work{root+"drawing.tsv"};
    U common{};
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
        check(input.eof()&&os.flush()&&s.old.size()==30713870,"B30 inventory");
        std::cout<<"b30_active\tb30_dormant\tprepaid\n"<<active<<'\t'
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
        // Arm C builds its additional credit state from this history alone.
        // Claim IDs <= common were first submitted by the four base streams.
        vector<Wide> credit(arm?0:g.nodes.size());
        std::unordered_set<U> fresh;
        Wide extra=credit.size(),reward=0;
        Wide comparisons=0,units=extra,maxAttempt=arm?38:45;
        auto checkpoint=[&]{
            waves<<stream<<'\t'<<n<<'\t'<<stat.neutral<<'\t'<<stat.paid<<'\t'<<stat.singles
                 <<'\t'<<stat.pairs<<'\t'<<stat.novel<<'\t'<<stat.rights<<'\t'
                 <<comparisons<<'\t'<<units<<'\t'<<extra<<'\t'<<fresh.size()<<'\t'<<reward<<'\n';
        };
        bool base=seed<4;
        while(!base||n<500000){
            bool rebuild=n%block==0;
            Wide fixed=rebuild?1+mass.size():0;
            if(!base&&units+fixed+maxAttempt>cap)break;
            check(n<750000,"draw limit");
            if(rebuild){
                ++builds;
                Wide total=0;
                for(U k=0;k<mass.size();++k){
                    U p=s.eligible[k];Wide w=mass[k];
                    Wide points=!arm&&n>=prefix?credit[p]:stat.credit[p];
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
            if(!arm&&stat.credit[p]>before){
                U m=lookup.at(unite(s.label(x),s.label(z)));
                auto& v=g.nodes;
                extra+=3;
                for(auto edge:{Paid::edge(v[x].span,v[z].span),Paid::edge(m,v[y].span)}){
                    auto it=claims.find(edge);
                    if(it==claims.end())continue;
                    ++extra;
                    if(it->second>common&&fresh.insert(it->second).second){
                        ++extra;
                        credit[p]+=stat.credit[p]-before;
                        reward+=stat.credit[p]-before;
                    }
                }
            }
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
            <<5*n<<'\t'<<units<<'\t'<<(base?0:cap-units)<<'\n';
        check(bool(work.flush()),"work ledger");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"OBS B30 COUNT DORMANT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Extensions data{{h,argv[5]}};
    data.open(argv[4]);
    for(U seed=0;seed<4;++seed)data.sample(seed,seed,1);
    data.common=id(data.claims.size());
    for(U i=0;i<4;++i)
        for(U arm=0;arm<2;++arm)data.sample(4+2*i+arm,4+i,arm);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
