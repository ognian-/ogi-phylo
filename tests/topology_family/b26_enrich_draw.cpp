// Fixed physical donors. Only the sampling distribution changes at the
// refresh, so novel post-prefix states cannot contaminate the comparison.
#include "b23_enrich_probe.hpp"
namespace {
constexpr Wide prefixSeed=0x70badc88a85b1e69ULL;
constexpr Wide seeds[]={0x921c49d128960d39ULL,0xa9d45d18152be41cULL,
                         0xab963762ee1834dbULL,0x21ae9a147dd26c2bULL};
constexpr U denoms[]={0,4,2,1,4,2,1};
struct Stream {
    History& h;
    const string root;
    bool first;
    Graph& g=h.g;
    Search& s=h.s;
    std::unordered_map<Mask,U,Hash> lookup;
    std::unordered_map<Wide,U> claims;
    vector<Mask> spans;
    vector<N> in,out;
    vector<vector<Wide>> bins;
    std::ofstream rules{root+(first?"preclaims.tsv":"claims.tsv")};
    std::ofstream packets{root+(first?"prepackets.tsv":"packets.tsv")};
    std::ofstream draws{root+(first?"predraws.tsv":"draws.tsv")};
    U rank(const Mask& key){
        auto [p,ok]=lookup.emplace(key,id(spans.size()));
        if(ok)spans.push_back(key);
        return p->second;
    }
    void inventory(const string& prior){
        lookup.reserve(750000);spans.reserve(750000);
        in.resize(g.spans.size());out.resize(g.spans.size());
        for(auto& sp:g.spans)rank(sp.m);
        for(auto& v:g.nodes){in[v.span]+=v.inside;out[v.span]+=v.outside;}
        auto active=s.old.size();
        auto load=[&](string file,bool dormant){
            string row;
            std::ifstream input(file);
            std::getline(input,row);check(row=="parent\tleft\tright","inventory header");
            std::ofstream os;
            if(dormant&&first){os.open(root+"dormant.tsv");os<<row<<'\n';}
            while(std::getline(input,row)){
                const char *p=row.data(),*end=p+row.size();
                auto parent=mask(field(p,end)),a=mask(field(p,end)),b=mask(std::string_view(p,end-p));
                check(unite(a,b)==parent,"old named split");
                rank(parent);U x=rank(a),y=rank(b);
                bool fresh=s.old.insert(Paid::edge(x,y)).second;
                if(dormant&&first&&fresh)os<<row<<'\n';
                check(dormant||fresh,"prefix collision");
            }
            check(input.eof(),"input inventory");
            if(dormant&&first)check(bool(os.flush()),"dormant inventory");
        };
        load(prior,true);
        check(s.old.size()==22153270,"B25 inventory");
        if(!first)load(root+"preclaims.tsv",false);
        std::cout<<"b25_active\tb25_dormant\tprepaid\n"<<active<<'\t'
                 <<22153270-active<<'\t'<<s.old.size()<<'\n';
        claims.reserve(first?1000000:5000000);
        rules<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
        draws<<"seed\tarm\tdraws\tneutral\tpaid\tuphill_paid\tsingles\tpairs\tnew_in_union\tcumulative\n";
    }
    U buy(U a,U b){
        Wide key=Paid::edge(a,b);
        if(s.old.contains(key))return 0;
        auto [p,ok]=claims.emplace(key,id(1+claims.size()));
        if(ok)Rule(spans.at(a),spans.at(b)).print(rules);
        return p->second;
    }
    void weights(const Graph* updated){
        auto& eligible=s.eligible;eligible.clear();
        bins.resize(7);
        std::vector<N> after(g.spans.size());
        if(updated){
            for(auto& sp:updated->spans){
                auto hit=lookup.find(sp.m);
                if(hit!=lookup.end()&&hit->second<after.size())after[hit->second]=sp.support;
            }
        }
        for(U i=0;i<g.nodes.size();++i)if(s.size(i)>=3){
            eligible.push_back(i);
            auto& v=g.nodes[i];
            N current=v.inside*v.outside,refresh=current;
            if(updated){
                const auto& base=g.spans[v.span].support;
                check(after[v.span]>=base&&base>0,"old span support lost");
                refresh=(current*after[v.span])/base;
            }
            for(U k=0;k<7;++k)if(!first||k==1){
                auto& b=bins[k];
                Wide w=1;
                if(U d=denoms[k]){
                    auto& mass=k<4?current:refresh;
                    auto& total=k<4?g.total:updated->total;
                    N n=(mass<<(40*d))/total;
                    mpz_root(n.get_mpz_t(),n.get_mpz_t(),d);
                    w=std::max(1UL,n.get_ui());
                    check(w<=(Wide(1)<<40),"mass scale");
                }
                b.push_back(w+(b.empty()?0:b.back()));
            }
        }
    }
    void sample(U seed,U k,U count){
        const auto& b=bins[k];
        auto& v=g.nodes;
        s.rng.state=first?prefixSeed:seeds[seed];
        U neutral=0,paid=0,uphillPaid=0,singles=0,pairs=0,last=id(claims.size());
        for(U j=0;j<count;++j){
            // Always consume exactly five draws. Paired arms use identical
            // random quantiles even when only one child is splittable.
            Wide key=Wide((__uint128_t(s.rng.draw())*b.back())>>64);
            U p=s.eligible[std::upper_bound(b.begin(),b.end(),key)-b.begin()];
            auto [c,z]=s.sample(p);
            bool flip=s.rng.pick(2);
            if(s.size(c)==1||(s.size(z)>1&&flip))std::swap(c,z);
            auto [x,y]=s.sample(c);
            if(s.rng.pick(2))std::swap(x,y);
            auto a=v[x].span,bid=v[y].span,d=v[z].span;
            check(join(join(join(s.in[x],s.in[y]),s.in[z]),s.out[p]).cost==629,"dead source");
            U price=join(join(join(s.in[x],s.in[z]),s.in[y]),s.out[p]).cost;
            check(price>=629,"strict improvement");
            auto m=unite(s.label(x),s.label(z));
            if(price>629){
                auto f=lookup.find(m);
                if(f!=lookup.end()&&s.old.contains(Paid::edge(a,d))&&
                   s.old.contains(Paid::edge(f->second,bid)))++uphillPaid;
                continue;
            }
            ++neutral;
            U middle=rank(m);
            U l=buy(a,d),u=buy(middle,bid);
            if(!(l||u)){++paid;continue;}
            if(l&&u)++pairs;else ++singles;
            N low=v[x].inside*v[z].inside,high=v[y].inside*v[p].outside;
            N proxy=low*high;
            if(middle<in.size()){
                if(l)proxy+=low*out[middle];
                if(u)proxy+=high*in[middle];
            }
            U probe=(first?0:seed*7+k)*count+j;
            packets<<0<<'\t'<<probe<<'\t'<<l<<'\t'<<u<<'\t'<<encode(proxy)<<'\n';
        }
        draws<<seed<<'\t'<<k<<'\t'<<count<<'\t'<<neutral<<'\t'<<paid<<'\t'<<uphillPaid<<'\t'
             <<singles<<'\t'<<pairs<<'\t'<<claims.size()-last<<'\t'<<claims.size()<<'\n'<<std::flush;
        check(rules.flush()&&packets.flush()&&draws,"draw outputs");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==7||argc==9,"OBS B25 COUNT DORMANT PREFIX PROBES [UPDATED COUNT]");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Stream stream{h,argv[5],argc==7};
    stream.inventory(argv[4]);
    Graph a;
    if(argc==9){a.read(argv[7],N{argv[8]});a.reverse();}
    stream.weights(argc==9?&a:nullptr);
    U n=std::stoul(argv[6]);check(n&&n<=10000000,"probe count");
    if(argc==7)stream.sample(0,1,n);
    else for(U seed=0;seed<4;++seed)for(U k=0;k<7;++k)stream.sample(seed,k,n);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
