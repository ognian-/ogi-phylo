// Replay A19's conservative one-NNI exterior envelopes and refine every
// negative receiver using the live grammar, including the reference stem.
// External research checker. Like A17 and A19, uses GMP for the independent
// language recount. Nothing here is linked into the native producer.
#include "b20_distance_site.hpp"

namespace {
using Group=std::pair<U,Profile>;
struct Panel {
    const Audit& source;
    const Graph& g;
    const vector<Response>& in;
    std::map<Group,Offer> offers;
    std::map<U,Wide> sites;
    Wide oriented{}, candidates{}, zero{}, negative{}, rejected{}, scans{}, entries{};
    explicit Panel(const Audit& a):source(a),g(a.g),in(a.in){}
    // Reconstruct oriented receivers with all four outputs named, and
    // charge a receiver only at its earliest possibly favourable site.
    void discover(const vector<Audit::Domain>& old,const vector<Audit::Domain>& outer){
        struct Site {U k, exposure;};
        struct Hit {U site; vector<Arc> pairs;};
        vector<Site> watch;
        vector<vector<Hit>> by_child(in.size());
        for(U p=0;p<in.size();++p){
            const auto& r=g.nodes[p];
            if(r.start==r.stop)continue;
            auto at=[&](U k,const vector<Audit::Domain>& msgs){
                return bit(digit(source.out[p],k))|msgs[p][k];
            };
            watch.clear();
            for(U k=0;k<source.obs.width;++k){
                U exposure=0;
                for(U q=at(k,outer);q;q&=q-1){
                    U a=std::countr_zero(q);
                    if(!(a&digit(in[p],k)))exposure|=a;
                }
                check((at(k,old)&at(k,outer))==at(k,old),"old exterior missing");
                if(exposure)watch.push_back({k,exposure});
            }
            auto test=[&](U c,U z) {
                const auto& node=g.nodes[c];
                if(node.stop==node.start)return;
                oriented+=2ull*(node.stop-node.start);
                auto& slot=by_child[c];
                for(auto [k,q]:watch){
                    U s=digit(in[z],k);
                    const U key=(k<<8)|(q<<4)|s;
                    auto ptr=std::find_if(slot.begin(),slot.end(),[&](const Hit& h){return h.site==key;});
                    if(ptr==slot.end()){
                        ++entries;
                        slot.push_back({key,{}});
                        ptr=slot.end()-1;
                        for(U j=node.start;j<node.stop;++j){
                            const auto [x,y]=g.arcs[j];
                            const U a=digit(in[x],k), b=digit(in[y],k);
                            scans+=2;
                            if(f(f(a,s),b)&q)ptr->pairs.push_back({x,y});
                            if(f(f(b,s),a)&q)ptr->pairs.push_back({y,x});
                        }
                    }
                    for(auto [x,y]:ptr->pairs){
                        auto v=join(join(in[x],in[z]),in[y]);
                        check(in[p].cost==v.cost,"three-component Fitch price changed");
                        bool skip=false;
                        for(auto [t,e]:watch){
                            if(t==k)break;
                            if(digit(v,t)&e){skip=true;break;}
                        }
                        if(skip)continue;
                        ++candidates;
                        int d=0, b=0;
                        for(U t=0;t<source.obs.width;++t){
                            U u=digit(in[p],t), w=digit(v,t);
                            if(u==w)continue;
                            d+=lower(u,w,at(t,outer));
                            b+=lower(u,w,at(t,old));
                        }
                        // This bound simultaneously verifies that the first
                        // move in either ordering is always non-improving.
                        check(b>=0&&b>=d,"single-rotation bound failed");
                        zero+=d==0;
                        rejected+=d>0;
                        if(d>=0)continue;
                        ++negative;
                        auto [it,first]=offers.try_emplace({p,v.sets},Offer{p,x,y,z,0,d,b,0});
                        auto& row=it->second;
                        check(row.loose==d&&row.original==b,"group price mismatch");
                        ++row.count;
                        if(first)for(U t=0;t<source.obs.width;++t)
                            if(digit(in[p],t)!=digit(v,t))++sites[t];
                    }
                }
            };
            for(U j=r.start;j<r.stop;++j){
                auto [a,b]=g.arcs[j];
                test(a,b);test(b,a);
            }
        }
        check(negative+rejected+zero==candidates&&candidates<=oriented,"incomplete candidate partition");
        std::cerr<<"receivers "<<negative<<" groups "<<offers.size()<<" sites "<<sites.size()<<"\n";
    }
};
}

// Compact, temporary scratch stream. It lives only between the two
// consecutive passes of the driver, never an input premise on replay.
template<class T>
void emit(std::ofstream& file,const T& a) {
    static_assert(std::is_trivially_copyable_v<T>);
    file.write(reinterpret_cast<const char*>(&a),sizeof(T));
}
void snapshot(const string& path,const Panel& p,const vector<Audit::Domain>& old,const vector<Audit::Domain>& outer) {
    std::ofstream file(path+"/cache.bin",std::ios::binary);
    emit(file,p.source.obs.width);
    emit(file,id(p.in.size()));
    emit(file,id(p.g.arcs.size()));
    emit(file,id(p.offers.size()));
    for(U i=0;i<p.in.size();++i){
        emit(file,p.g.nodes[i].start);
        emit(file,p.g.nodes[i].stop);
        emit(file,p.in[i]);
        emit(file,p.source.out[i]);
        emit(file,old[i]);
        emit(file,outer[i]);
    }
    for(auto& row:p.g.arcs)emit(file,row);
    std::ofstream groups(path+"/groups.tsv");
    groups<<"state\tx\ty\tz\tcount\tloose\told\tchanged\n";
    for(auto& [key,offer]:p.offers){
        emit(file,offer);
        groups<<offer.p<<'\t'<<offer.x<<'\t'<<offer.y<<'\t'<<offer.z<<'\t'<<offer.count<<'\t'
              <<offer.loose<<'\t'<<offer.original<<'\t';
        bool first=true;
        for(U k=0;k<p.source.obs.width;++k){
            U a=digit(p.in[offer.p],k), b=digit(Response{key.second,0},k);
            if(a!=b){
                if(!first)groups<<',';
                groups<<k<<'='<<a<<'-'<<b;
                first=false;
            }
        }
        groups<<'\n';
    }
    std::ofstream out(path+"/envelope.tsv");
    out<<"oriented\tindexes\tscans\tpassed\tpositive\tzero\tnegative\tgroups\tsites\n"
       <<p.oriented<<'\t'<<p.entries<<'\t'<<p.scans<<'\t'<<p.candidates<<'\t'
       <<p.rejected<<'\t'<<p.zero<<'\t'<<p.negative<<'\t'<<p.offers.size()<<'\t'<<p.sites.size()<<'\n';
    check(file.flush()&&groups.flush()&&out.flush(),"scratch stream write failure");
}
int main(int argc,char** argv) try {
    check(argc==5,"expected OBS GRAMMAR COUNT OUTPUT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    auto old=audit.exteriors(), envelope=audit.one_edit(old);
    Panel p(audit);
    p.discover(old,envelope);
    snapshot(argv[4],p,old,envelope);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"receiver screening: "<<e.what()<<'\n';
    return 1;
}
