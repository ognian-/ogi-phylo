// Named adjacent windows on the same audited cache as the separated pass.
// Reuse a price only for equality of all four ordered interior vectors,
// the complete projected exterior, shape and first possible gain site.
#define main a18_distance_main
#include "a18_expand_screen.cpp"
#undef main

namespace {
template<class T>
void read_exact(std::ifstream& file,T& v) {
    static_assert(std::is_trivially_copyable_v<T>);
    file.read(reinterpret_cast<char*>(&v),sizeof(T));
    check(bool(file),"short cache");
}
struct DomainHash {
    size_t operator()(const Audit::Domain* p) const {
        Wide z=1;
        for(auto v:*p)z=(z^v)*0xbf58476d1ce4e5b9ull;
        return z;
    }
};
struct Equal {
    bool operator()(const Audit::Domain* a,const Audit::Domain* b) const {return *a==*b;}
};
struct Key {
    Wide ports;
    U exterior,site;
    bool operator==(const Key&)const=default;
};
struct KeyHash {
    size_t operator()(const Key& k) const {
        auto z=k.ports*0xbf58476d1ce4e5b9ull;
        return z^((Wide(k.exterior)<<10)|k.site)*0x94d049bb133111ebull;
    }
};
struct Price { U counted{},zero{},negative{}; };
struct Summary { Wide windows{},survivors{},hits{},misses{},full{},zero{},negative{}; };

struct Sweep {
    // The audit and screen hold references. Attach them before importing
    // the already verified inside records and site domains from the cache.
    Graph g;
    vector<Response> in;
    Audit audit;
    Screen s;
    vector<U> degree,domain;
    U domains{};
    std::unordered_map<Key,Price,KeyHash> prices;
    Summary balanced,path;
    explicit Sweep(const Observations& obs):audit(g,obs,in,629),s(audit){}
    void read(const string& path) {
        std::ifstream file(path+"/cache.bin",std::ios::binary);
        U w,n,e,groups;
        read_exact(file,w);read_exact(file,n);read_exact(file,e);read_exact(file,groups);
        check(w==audit.obs.width&&w<=320&&n&&e,"bad dimensions");
        g.nodes.resize(n);
        in.resize(n);
        degree.resize(n);
        s.outside.resize(n);
        s.incoming.resize(n);
        std::unordered_map<Profile,U,Hash> classes;
        std::unordered_map<const Audit::Domain*,U,DomainHash,Equal> ids;
        for(U i=0;i<n;++i) {
            auto& node=g.nodes[i];
            read_exact(file,node.start);read_exact(file,node.stop);
            check(node.start==(i?g.nodes[i-1].stop:0)&&node.start<=node.stop&&node.stop<=e,"offset");
            Response exterior{};
            Audit::Domain spare;
            read_exact(file,in[i]);read_exact(file,exterior);
            read_exact(file,s.outside[i]);read_exact(file,spare);
            for(U k=0;k<w;++k)s.outside[i][k]|=uint16_t(1u<<digit(exterior,k));
            domain.push_back(ids.try_emplace(&s.outside[i],id(ids.size())).first->second);
            auto [it,fresh]=classes.try_emplace(in[i].sets,id(classes.size()));
            if(fresh)s.profiles.push_back(in[i]);
            s.cls.push_back(it->second);
        }
        check(g.nodes.back().stop==e && s.profiles.size()<4096,"class limit or trailing arc");
        domains=id(ids.size());
        s.record_index.resize(s.profiles.size()*s.profiles.size(),none);
        g.arcs.resize(e);
        file.read(reinterpret_cast<char*>(g.arcs.data()),sizeof(Arc)*e);
        check(bool(file),"missing arcs");
        for(U p=0;p<n;++p) {
            auto add=[&](U x,U y){
                ++degree[x];
                U& ix=s.record_index[s.slot(x,y)];
                if(ix==none) {
                    ix=id(s.records.size());
                    s.records.push_back({s.cls[x],s.cls[y],s.cls[p],{},{}});
                }
                check(s.records[ix].p==s.cls[p],"inconsistent parent response");
            };
            for(U j=g.nodes[p].start;j<g.nodes[p].stop;++j){
                auto [x,y]=g.arcs[j];
                check(x<p&&y<p,"bad child");
                add(x,y);add(y,x);
            }
        }
        std::cerr<<"profiles "<<classes.size()<<" domains "<<domains<<" records "<<s.records.size()<<'\n';
    }
    const Screen::Watch& watch(U x,U y)const {return s.records[s.record_index[s.slot(x,y)]];}
    void reverse() {
        // Count all chain trials using degree. Store incoming edges only
        // where a watched chain could need its actual parent and sibling.
        s.watches();
        for(U i=0;i<in.size();++i)
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                if(!watch(x,y).chain.empty()||!watch(y,x).chain.empty()){
                    s.incoming[i].reserve(degree[i]);
                    break;
                }
            }
        for(U i=0;i<in.size();++i)
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                if(s.incoming[x].capacity())s.incoming[x].push_back({i,y});
                if(s.incoming[y].capacity())s.incoming[y].push_back({i,x});
            }
    }
    void evaluate(U i,U y,Arc ab,Arc cd,U k,bool chain,Summary& r) {
        ++r.hits;
        Wide ports=(Wide(s.cls[ab.x])<<36)|(Wide(s.cls[ab.y])<<24)|
                   (Wide(s.cls[chain?cd.y:cd.x])<<12)|s.cls[chain?y:cd.y];
        Key key{ports,domain[chain?cd.x:i],2*k+U(chain)};
        if(prices.size()>=1000000)prices.clear();
        auto [it,miss]=prices.try_emplace(key);
        auto& p=it->second;
        if(miss) {
            ++r.misses;
            s.full=s.zero=s.negative=0;
            s.check_window(i,y,ab,cd,k,chain);
            p={id(s.full),id(s.zero),id(s.negative)};
        }
        r.full+=p.counted;
        r.zero+=p.zero;
        r.negative+=p.negative;
    }
    void scan(U i,U x,U y,bool chain,Summary& r) {
        const auto& row=watch(x,y);
        const auto& sites=chain?row.chain:row.balanced;
        Wide count=Wide(g.nodes[x].stop-g.nodes[x].start)*
             (chain?degree[i]:g.nodes[y].stop-g.nodes[y].start);
        check(count<=UINT64_MAX/8-r.windows,"orientation count overflow");
        r.windows+=count;
        if(!count||sites.empty())return;
        if(chain)check(s.incoming[i].size()==degree[i],"missing exterior");
        r.survivors+=count;
        for(U k:sites) {
            auto& left=s.get(x,k,false);
            auto& right=s.get(chain?i:y,k,chain);
            for(auto& l:left)for(auto& v:right) {
                U a=l.code>>4,b=l.code&15,c=chain?v.code>>16:v.code>>4,d=chain?digit(in[y],k):v.code&15;
                bool hit=false;
                for(U m=chain?v.code&65535:s.outside[i][k];m;m&=m-1) {
                    U e=std::countr_zero(m);
                    if((chain?delta(a,b,c,e,d):delta(a,b,c,d,e)).gain){hit=true;break;}
                }
                if(hit)for(auto ab:l.entries)for(auto cd:v.entries)evaluate(i,y,ab,cd,k,chain,r);
            }
            if(s.cached>s.flush_at){s.index.clear();s.flush_at=s.cached+12000000;}
        }
    }
    void run(const string& folder) {
        read(folder);
        reverse();
        s.flush_at=12000000;
        for(U i=0;i<in.size();++i) {
            if(i%100000==0)std::cerr<<i<<" cache "<<s.cached<<" full "<<balanced.full+path.full
                                    <<" neg "<<balanced.negative+path.negative<<'\n';
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                scan(i,x,y,false,balanced);
                scan(i,x,y,true,path);
                scan(i,y,x,true,path);
            }
        }
        std::ofstream out(folder+"/shapes.tsv");
        out<<"shape\twindows\tclass_survivors\thits\tprice_misses\tfull\tzero\tnegative\n";
        auto emit=[&](const char* name,const Summary& r){
            out<<name<<'\t'<<r.windows<<'\t'<<r.survivors<<'\t'<<r.hits<<'\t'<<r.misses<<'\t'
               <<r.full<<'\t'<<r.zero<<'\t'<<r.negative<<'\n';
        };
        emit("balanced",balanced);
        emit("chain",path);
        check(bool(out.flush()),"could not write shape report");
        auto& b=balanced;
        auto& c=path;
        check(b.windows<=UINT64_MAX/8-c.windows,"orientation total overflow");
        std::cout<<"profile_vectors\tordered_pairs\tdomains\twindows\torientations\tclass_survivors\tfull_windows\tzero_bounds\tnegative_bounds\n"
                 <<s.profiles.size()<<'\t'<<s.records.size()<<'\t'<<domains<<'\t'<<b.windows+c.windows<<'\t'
                 <<8*(b.windows+c.windows)<<'\t'<<b.survivors+c.survivors<<'\t'<<b.full+c.full<<'\t'
                 <<b.zero+c.zero<<'\t'<<b.negative+c.negative<<'\n';
        check(bool(std::cout.flush())&&!b.negative&&!c.negative,"unresolved adjacent pair or write failure");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==3,"expected OBS FOLDER");
    prepare();
    Observations obs(argv[1]);
    Sweep(obs).run(argv[2]);
    return 0;
}catch(const std::exception& e){
    std::cerr<<"cached adjacent: "<<e.what()<<'\n';
    return 1;
}
