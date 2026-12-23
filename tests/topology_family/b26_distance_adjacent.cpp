// Adjacent two-rotation windows. Reuse complete ordered port tuples
// with verified response identities and charge named multiplicities.
// The snapshot reader and reverse pass follow b25_distance_adjacent.cpp.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
// GCC 16 misses the throw on a failed from_chars in the A17 reader.
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#define main a18_distance_main
#include "a18_expand_screen.cpp"
#undef main
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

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

struct Grouped {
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
    explicit Grouped(const Observations& obs):audit(g,obs,in,629),s(audit){}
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
    struct Weighted { Arc arc; U count; };
    std::unordered_map<const Screen::Group*,vector<Weighted>> by_profile;
    Wide trials{};
    // At a high-degree state, one projection can already occupy most
    // of the ordinary site cache. Group complete exterior records once,
    // and retain their projections until the last chain at this state.
    U threshold{4096};
    bool heavy{};
    vector<Arc> representatives;
    std::unordered_map<Wide,U> multiplicities;
    std::array<Screen::Entry,320> projected;
    Wide outer_key(Arc a)const{return (Wide(domain[a.x])<<12)|s.cls[a.y];}
    void start(U i) {
        heavy=s.incoming[i].size()>threshold;
        if(!heavy)return;
        check(s.incoming[i].size()==degree[i],"wrong raw exterior count");
        for(auto a:s.incoming[i]) {
            auto& count=multiplicities[outer_key(a)];
            if(!count++)representatives.push_back(a);
        }
        Wide n=0;
        for(auto a:representatives)n+=multiplicities.at(outer_key(a));
        check(n==degree[i],"exterior weight mismatch");
        if(degree[i]>500000)std::cerr<<"state "<<i<<" exteriors "<<n
            <<" representatives "<<representatives.size()<<'\n';
    }
    const Screen::Entry& above(U k) {
        auto& menu=projected[k];
        if(!menu.empty())return menu;
        std::unordered_map<U,U> position;
        for(auto a:representatives) {
            U code=(digit(in[a.y],k)<<16)|s.outside[a.x][k];
            auto [it,first]=position.try_emplace(code,id(menu.size()));
            if(first)menu.push_back({code,{}});
            menu[it->second].entries.push_back(a);
        }
        return menu;
    }
    void finish(){
        if(!heavy)return;
        by_profile.clear();
        for(auto& row:projected)row.clear();
        representatives.clear();
        multiplicities.clear();
    }
    // Each group belongs either to a downward or an upward menu.
    // Its address is stable until the shared site index is flushed.
    const auto& group(const Screen::Group& g,bool above) {
        auto [it,new_group]=by_profile.try_emplace(&g);
        auto& menu=it->second;
        if(!new_group)return menu;
        std::unordered_map<Wide,U> where;
        for(auto arc:g.entries){
            Wide key=(Wide(above?domain[arc.x]:s.cls[arc.x])<<12)|s.cls[arc.y];
            auto [pos,first]=where.try_emplace(key,id(menu.size()));
            if(first)menu.push_back({arc,0});
            menu[pos->second].count+=above&&heavy?multiplicities.at(key):1;
        }
        return menu;
    }
    // Sites with identical masks on all four interior branches
    // have topology-independent cost for every exterior choice.
    Price sparse(U i,U y,Arc ab,Arc cd,U k,bool chain)const{
        auto& a=in[ab.x].sets;
        auto& b=in[ab.y].sets;
        auto& c=in[chain?cd.y:cd.x].sets;
        auto& d=in[chain?y:cd.y].sets;
        auto& ext=s.outside[chain?cd.x:i];
        std::array<int,8> sum{};
        for(U j=0;j<20;++j) {
            Wide x=(a[j]^b[j])|(a[j]^c[j])|(a[j]^d[j]);
            if(!x)continue;
            for(Wide z=(x|(x>>1)|(x>>2)|(x>>3))&0x1111111111111111ULL;z;z&=z-1){
                U q=std::countr_zero(z),t=16*j+q/4;
                U A=(a[j]>>q)&15,B=(b[j]>>q)&15,C=(c[j]>>q)&15,D=(d[j]>>q)&15;
                std::array<int8_t,8> best;
                best.fill(8);
                for(U m=ext[t];m;m&=m-1) {
                    U e=std::countr_zero(m);
                    auto& cell=chain?delta(A,B,C,e,D):delta(A,B,C,D,e);
                    if(t<k&&cell.gain)return {};
                    for(U h=0;h<8;++h)best[h]=std::min(best[h],cell.change[h]);
                }
                for(U h=0;h<8;++h)sum[h]+=best[h];
            }
        }
        Price result{1,0,0};
        for(auto v:sum){result.zero+=v==0;result.negative+=v<0;}
        return result;
    }
    void evaluate(U i,U y,Weighted l,Weighted r,U k,bool chain,Summary& v) {
        auto ab=l.arc,cd=r.arc;
        Wide n=Wide(l.count)*r.count;
        ++trials;
        v.hits+=n;
        Wide ports=(Wide(s.cls[ab.x])<<36)|(Wide(s.cls[ab.y])<<24)|
                   (Wide(s.cls[chain?cd.y:cd.x])<<12)|s.cls[chain?y:cd.y];
        Key key{ports,domain[chain?cd.x:i],2*k+U(chain)};
        if(prices.size()>=1000000)prices.clear();
        auto [it,miss]=prices.try_emplace(key);
        auto& p=it->second;
        if(miss) {
            ++v.misses;
            p=sparse(i,y,ab,cd,k,chain);
        }
        v.full+=n*p.counted;
        v.zero+=n*p.zero;
        v.negative+=n*p.negative;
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
            auto& right=chain&&heavy?above(k):s.get(chain?i:y,k,chain);
            for(auto& l:left)for(auto& v:right) {
                U a=l.code>>4,b=l.code&15,c=chain?v.code>>16:v.code>>4,d=chain?digit(in[y],k):v.code&15;
                bool hit=false;
                for(U m=chain?v.code&65535:s.outside[i][k];m;m&=m-1) {
                    U e=std::countr_zero(m);
                    if((chain?delta(a,b,c,e,d):delta(a,b,c,d,e)).gain){hit=true;break;}
                }
                if(hit)for(auto ab:group(l,false))for(auto cd:group(v,chain))evaluate(i,y,ab,cd,k,chain,r);
            }
            if(s.cached>s.flush_at){by_profile.clear();s.index.clear();s.flush_at=s.cached+12000000;}
        }
    }
    void run(const string& folder) {
        read(folder);
        reverse();
        s.flush_at=12000000;
        for(U i=0;i<in.size();++i) {
            if(i%5000==0)std::cerr<<i<<" cache "<<s.cached<<" full "<<balanced.full+path.full
                                    <<" neg "<<balanced.negative+path.negative<<" priced "<<balanced.misses+path.misses<<" trials "<<trials<<'\n';
            start(i);
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                scan(i,x,y,false,balanced);
                scan(i,x,y,true,path);
                scan(i,y,x,true,path);
            }
            finish();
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
    check(argc==3||(argc==4&&string(argv[3])=="all"),"expected OBS FOLDER [all]");
    prepare();
    Observations obs(argv[1]);
    Grouped sweep(obs);
    if(argc==4)sweep.threshold=0;
    sweep.run(argv[2]);
    return 0;
}catch(const std::exception& e){
    std::cerr<<"grouped adjacent: "<<e.what()<<'\n';
    return 1;
}
