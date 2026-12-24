// Fixed B26 donors. Keep the receipt of every admitted literal tripod.
#include "b23_enrich_probe.hpp"
#include <queue>
namespace {
constexpr Wide seeds[]={0x6bb2d14c9a038ad7ULL,0xd860060ebd233951ULL,
                         0xc07bf70412acd913ULL,0x457a39f9b606afeeULL,
                         0xafe859fc230188b9ULL,0x60bfb5d0fc1b947eULL};
constexpr U block=50000;
struct Stats {
    U neutral{},paid{},singles{},pairs{},novel{},rights{};
    std::unordered_set<U> seen;
    vector<U> pulls;
    vector<Wide> credit;
    explicit Stats(U n):pulls(n),credit(n){}
};
struct Campaign {
    History& h;
    const string root;
    Graph& g=h.g;
    Search& s=h.s;
    std::unordered_map<Mask,U,Hash> lookup;
    std::unordered_map<Wide,U> claims;
    vector<Mask> spans;
    vector<N> in,out;
    vector<Wide> mass,fan;
    std::ofstream rules{root+"claims.tsv"},packets{root+"packets.tsv"},draws{root+"draws.tsv"};
    std::ofstream donors{root+"donors.tsv"},waves{root+"waves.tsv"};
    U nextProbe{};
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
        check(input.eof()&&os.flush()&&s.old.size()==25292491,"B26 inventory");
        std::cout<<"b26_active\tb26_dormant\tprepaid\n"<<active<<'\t'
                 <<s.old.size()-active<<'\t'<<s.old.size()<<'\n'<<std::flush;
        claims.reserve(4000000);
        rules<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
        donors<<"probe\tp\tc\tx\ty\tz\troute\n";
        draws<<"stream\tseed\tarm\tfirst_probe\tdraws\tneutral\tpaid\tsingles\tpairs\tnovel"
               "\trights\tnew_in_union\tcumulative\tcdf_builds\n";
        waves<<"stream\tend\tneutral\tpaid\tsingles\tpairs\tnovel\trights\n";
        auto& eligible=s.eligible;eligible.clear();
        for(U i=0;i<g.nodes.size();++i)if(s.size(i)>=3){
            eligible.push_back(i);
            auto& v=g.nodes[i];
            N current=v.inside*v.outside,n=(current<<40)/g.total;
            mass.push_back(std::max<Wide>(1,n.get_ui()));
            Wide total=0;
            for(U j=v.start;j<v.stop&&total<4096;++j){
                auto [a,b]=g.arcs[j];
                for(auto x:{a,b})total+=2ull*(g.nodes[x].stop-g.nodes[x].start);
            }
            U w=1;
            while(w<64&&(w+1)*(w+1)<=total)++w;
            fan.push_back(w);
        }
    }
    U buy(U a,U b){
        Wide key=Paid::edge(a,b);
        if(s.old.contains(key))return 0;
        auto [p,ok]=claims.emplace(key,id(1+claims.size()));
        if(ok)Rule(spans.at(a),spans.at(b)).print(rules);
        return p->second;
    }
    void probe(Stats& stat,U arm,Tripod t){
        U j=nextProbe++;
        auto [p,c,x,y,z]=t;
        ++stat.pulls[p];
        check(join(join(join(s.in[x],s.in[y]),s.in[z]),s.out[p]).cost==629,"dead source");
        U price=join(join(join(s.in[x],s.in[z]),s.in[y]),s.out[p]).cost;
        check(price>=629,"strict improvement");
        if(price>629)return;
        ++stat.neutral;
        auto& v=g.nodes;
        U middle=rank(unite(s.label(x),s.label(z)));
        U l=buy(v[x].span,v[z].span),u=buy(middle,v[y].span);
        if(!(l||u)){++stat.paid;return;}
        if(l&&u)++stat.pairs;else ++stat.singles;
        N low=v[x].inside*v[z].inside,high=v[y].inside*v[p].outside;
        N proxy=low*high;Wide route=encode(proxy);
        if(middle<in.size()){
            if(l)proxy+=low*out[middle];
            if(u)proxy+=high*in[middle];
        }
        Wide weight=encode(proxy);
        packets<<0<<'\t'<<j<<'\t'<<l<<'\t'<<u<<'\t'<<weight<<'\n';
        donors<<j<<'\t';t.print(donors);donors<<'\t'<<route<<'\n';
        bool novel=false;
        for(U r:{l,u})if(r&&stat.seen.insert(r).second){novel=true;++stat.rights;}
        if(novel){
            ++stat.novel;
            // Each factor of two in receiver exposure buys an extra
            // factor of two in reward, bounded for large individual hits.
            int gap=int(mpz_sizeinbase(g.total.get_mpz_t(),2))-int(weight>>52);
            int bonus=arm==2?std::clamp(23-gap,0,6):0;
            stat.credit[p]+=Wide(1)<<bonus;
        }
    }
    void wave(U stream,U end,const Stats& v){
        waves<<stream<<'\t'<<end<<'\t'<<v.neutral<<'\t'<<v.paid<<'\t'<<v.singles<<'\t'
             <<v.pairs<<'\t'<<v.novel<<'\t'<<v.rights<<'\n';
    }
    void close(U stream,U seed,U arm,U n,U last,U builds,const Stats& v){
        draws<<stream<<'\t'<<seed<<'\t'<<arm<<'\t'<<nextProbe-n<<'\t'<<n<<'\t'<<v.neutral<<'\t'<<v.paid
             <<'\t'<<v.singles<<'\t'<<v.pairs<<'\t'<<v.novel<<'\t'<<v.rights<<'\t'<<claims.size()-last
             <<'\t'<<claims.size()<<'\t'<<builds<<'\n'<<std::flush;
        check(rules.flush()&&packets.flush()&&donors.flush()&&waves.flush()&&draws,"draw outputs");
    }
    void sample(U stream,U seed,U arm,U n){
        U last=id(claims.size()),builds=0;
        Stats stat(id(g.nodes.size()));
        s.rng.state=seeds[seed];
        vector<Wide> cdf(mass.size());
        for(U j=0;j<n;++j){
            if(!j||((arm==1||arm==2)&&j%block==0)){
                ++builds;
                Wide total=0;
                for(U k=0;k<mass.size();++k){
                    U p=s.eligible[k];Wide w=mass[k];
                    // Multiplying by 20 preserves the proportional law
                    // before the first block and avoids rounding small rates.
                    if(arm==1||arm==2)
                        w=std::max<Wide>(1,(__uint128_t(w)*20*(2+stat.credit[p]))/(40+stat.pulls[p]));
                    if(arm==3)w*=fan[k];
                    check(w<=UINT64_MAX-total,"sampling weight overflow");
                    total+=w;cdf[k]=total;
                }
            }
            Wide key=Wide((__uint128_t(s.rng.draw())*cdf.back())>>64);
            U p=s.eligible[std::upper_bound(cdf.begin(),cdf.end(),key)-cdf.begin()];
            auto [c,z]=s.sample(p);
            bool flip=s.rng.pick(2);
            if(s.size(c)==1||(s.size(z)>1&&flip))std::swap(c,z);
            auto [x,y]=s.sample(c);
            if(s.rng.pick(2))std::swap(x,y);
            probe(stat,arm,{p,c,x,y,z});
            if((j+1)%block==0)wave(stream,j+1,stat);
        }
        close(stream,seed,arm,n,last,builds,stat);
    }
    // A row consists of one outside arc p -> c,z (opening c)
    // and all arcs x,y under c. The next best tuple in that row is
    // determined entirely by descending I_x I_y. Keep only the best
    // K row heads, since at most K tuples can be taken.
    void heap(U stream,U n){
        check(n%2==0,"even rotation budget");
        struct Row {
            Wide score;
            U p,c,z,pos;
            auto operator<=>(const Row&) const=default;
        };
        auto& v=g.nodes;
        auto inner=[&](U j)->N{
            auto [x,y]=g.arcs[j];
            return v[x].inside*v[y].inside;
        };
        vector<N> best(v.size());
        for(U i=0;i<v.size();++i)for(U j=v[i].start;j<v[i].stop;++j){
            N product=inner(j);
            if(product>best[i])best[i]=std::move(product);
        }
        Wide heads=0,pushes=0,ordered=0;
        std::priority_queue<Row,vector<Row>,std::greater<Row>> keep;
        U cap=n/2;
        for(U p:s.eligible)for(U j=v[p].start;j<v[p].stop;++j){
            auto [a,b]=g.arcs[j];
            auto add=[&](U c,U z){
                if(!best[c])return;
                Row top{encode(v[p].outside*v[z].inside*best[c]),p,c,z,0};++heads;
                if(keep.size()==cap&&top<=keep.top())return;
                if(keep.size()==cap)keep.pop();
                keep.push(top);++pushes;
            };
            add(a,b);add(b,a);
        }
        check(keep.size()==cap,"insufficient rows");
        std::priority_queue<Row> queue;
        while(!keep.empty()){queue.push(keep.top());keep.pop();}
        vector<vector<U>> cache(v.size());
        auto ranked=[&](U c)->const vector<U>&{
            if(cache[c].empty()){
                vector<std::pair<N,U>> by;
                for(U j=v[c].start;j<v[c].stop;++j)by.emplace_back(inner(j),j);
                std::sort(by.begin(),by.end(),std::greater<>());
                for(auto& [_,j]:by)cache[c].push_back(j);
                ordered+=by.size();
            }
            return cache[c];
        };
        Wide prev=UINT64_MAX,first=0;
        U last=id(claims.size());
        Stats stat(id(v.size()));
        for(U i=0;i<cap;++i){
            auto [score,p,c,z,pos]=queue.top();queue.pop();
            if(!i)first=score;
            check(score<=prev,"frontier order");prev=score;
            auto& order=ranked(c);
            auto [x,y]=g.arcs[order.at(pos)];
            probe(stat,4,{p,c,x,y,z});
            probe(stat,4,{p,c,y,x,z});
            if((i+1)*2%block==0)wave(stream,(i+1)*2,stat);
            if(++pos<order.size())
                queue.push({encode(v[p].outside*v[z].inside*inner(order[pos])),p,c,z,pos});
        }
        std::ofstream work(root+"heap.tsv");
        work<<"arcs\trow_heads\tpushes\tsorted_arcs\tretained\tfirst\tlast\n"<<g.arcs.size()
            <<'\t'<<heads<<'\t'<<pushes<<'\t'<<ordered<<'\t'<<cap<<'\t'<<first<<'\t'<<prev<<'\n';
        check(bool(work.flush()),"heap counters");
        close(stream,0,4,n,last,0,stat);
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"OBS B26 COUNT DORMANT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Campaign data{h,argv[5]};
    data.inventory(argv[4]);
    for(U seed=0;seed<4;++seed)
        for(U k=0;k<4;++k)data.sample(4*seed+k,seed,k,500000);
    data.heap(16,2000000);
    data.sample(17,4,3,3000000);
    data.sample(18,5,2,3000000);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
