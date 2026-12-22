// Project all adjacent two-edge NNI windows. The exterior recurrence
// and input audit follow the A17 single-move oracle.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace {
U digit(const Response& p, U s) {
    return U((p.sets[s/16] >> (4*(s%16))) & 15);
}

struct Audit {
    const Graph& g;
    const Observations& obs;
    const vector<Response>& in;
    vector<Response> out;
    vector<U> eligible;
    U score;
    bool leaf(U i) const { return g.nodes[i].start == g.nodes[i].stop; }

    Audit(const Graph& grammar, const Observations& observations, const vector<Response>& data, U price)
      : g(grammar), obs(observations), in(data), out(in.size()), score(price) {
        vector<bool> seen(in.size());
        for (U i = id(in.size()); i--;) {
            const auto& r = g.nodes[i];
            if (r.span == g.root()) { seen[i] = true; out[i] = obs.tips[0]; }
            check(seen[i] && join(in[i], out[i]).cost == score, "wrong incoming context");
            if (leaf(i)) continue;
            const auto first = g.arcs[r.start];
            if (!leaf(first.x) || !leaf(first.y)) eligible.push_back(i);
            for (U j = r.start; j < r.stop; ++j) {
                auto [a,b] = g.arcs[j];
                if (!seen[a]) { seen[a] = true; out[a] = join(out[i], in[b]); }
                if (!seen[b]) { seen[b] = true; out[b] = join(out[i], in[a]); }
            }
        }
    }

    // Exact one-site projections of all accepting outside contexts.
    // The chosen exterior in out[] supplies one reachable mask per site.
    // Store only additional possibilities and propagate the varying sites.
    using Domain = std::array<uint16_t,320>;
    vector<Domain> exteriors() const {
        vector<Domain> alternatives(in.size());
        vector<vector<uint16_t>> varied(in.size());
        const auto add = [&](U i,U k,U z) {
            if (z==digit(out[i],k)) return;
            auto& at = alternatives[i][k];
            if (!at) varied[i].push_back(uint16_t(k));
            at |= uint16_t(1u<<z);
        };
        for (U i=id(in.size()); i--;) {
            const auto& parent = g.nodes[i];
            auto visit = [&](U c,U s) {
                for (U w=0; w<20; ++w) {
                    const Wide a=out[i].sets[w], b=in[s].sets[w], both=a&b;
                    const Wide lost = ~(both | both>>1 | both>>2 | both>>3) & 0x1111111111111111ULL;
                    const Wide arrived=both|((a|b)&(lost*15));
                    for (Wide diff=arrived ^ out[c].sets[w]; diff;) {
                        const U k=std::countr_zero(diff)/4;
                        add(c,16*w+k,(arrived>>(4*k))&15);
                        diff &= ~(Wide(15) << (4*k));
                    }
                }
                for (U k:varied[i]) {
                    const auto b=digit(in[s],k);
                    for (U options=alternatives[i][k]; options; options&=options-1) {
                        U a=std::countr_zero(options);
                        add(c,k,a&b ? a&b : a|b);
                    }
                }
            };
            for (U k=parent.start; k<parent.stop; ++k) {
                auto [a,b]=g.arcs[k];
                visit(a,b);
                visit(b,a);
            }
        }
        Wide affected=0, entries=0;
        for (const auto& v:varied) { affected+=!v.empty(); entries+=v.size(); }
        std::cerr << "states with multiple exteriors " << affected << " varying cells " << entries << '\n';
        return alternatives;
    }

};

struct Hash {
    size_t operator()(const Profile& p) const {
        Wide z=1;
        for(auto v:p) z=(z^v)*0xbf58476d1ce4e5b9ull;
        return z;
    }
};

// A five-port neighborhood has two cherries and one central port.
// Enumerate swaps at one cherry, then the other, in both orders.
int price(U x,U y,U u,U v,U s) {
    auto f=[](U a,U b){return a&b?a&b:a|b;};
    U a=f(x,y), b=f(u,v);
    return !(x&y)+!(u&v)+!(a&s)+!(f(a,s)&b);
}
struct Changes {
    std::array<int8_t,8> change;
    bool gain;
};
static Changes table[1<<20];
const Changes& delta(U a,U b,U c,U d,U e) {
    return table[(a<<16)|(b<<12)|(c<<8)|(d<<4)|e];
}
void prepare() {
    for(U k=0;k<(1u<<20);++k) {
        U a=k>>16,b=(k>>12)&15,c=(k>>8)&15,d=(k>>4)&15,e=k&15;
        if(!a||!b||!c||!d||!e)continue;
        int old=price(a,b,c,d,e);
        auto& cell=table[k];
        U j=0;
        for(U side=0;side<2;++side) {
            for(U x:{a,b}) for(U y:{c,d}) {
                int diff=price(x,e,y,a^b^x,c^d^y)-old;
                cell.change[j++]=int8_t(diff);
                cell.gain|=diff<0;
            }
            std::swap(a,c);
            std::swap(b,d);
        }
    }
}

struct Screen {
    const Audit& source;
    const Graph& g;
    const vector<Response>& in;
    vector<Audit::Domain> outside;
    vector<vector<Arc>> incoming;
    vector<U> cls;
    vector<Response> profiles;
    struct Watch {
        U x,y,p;
        vector<uint16_t> balanced,chain;
    };
    using Options=std::array<vector<uint8_t>,320>;
    vector<Watch> records;
    vector<U> record_index;
    Wide trials{},survive{},full{},negative{},zero{};
    Wide cached{},flush_at{70000000};
    struct Group {U code; vector<Arc> entries;};
    using Entry=vector<Group>;
    std::unordered_map<Wide,Entry> index;
    static constexpr Wide limit=50000000;
    Screen(const Audit& audit)
       :source(audit),g(audit.g),in(audit.in),outside(audit.exteriors()),incoming(g.nodes.size()) {
        std::unordered_map<Profile,U,Hash> classes;
        for (U i=0;i<in.size();++i) {
            for(U k=0;k<source.obs.width;++k)
                outside[i][k]|=uint16_t(1u<<digit(audit.out[i],k));
            auto [it,ok]=classes.try_emplace(in[i].sets,id(classes.size()));
            if(ok) profiles.push_back(in[i]);
            cls.push_back(it->second);
        }
        check(profiles.size()<4096,"class limit");
        record_index.resize(profiles.size()*profiles.size(),none);
        for(U i=0;i<in.size();++i) {
            auto add=[&](U x,U y) {
                incoming[x].push_back({i,y});
                U& ix=record_index[slot(x,y)];
                if(ix==none) {
                    ix=id(records.size());
                    records.push_back({cls[x],cls[y],cls[i],{},{}});
                }
            };
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                add(x,y);
                add(y,x);
            }
        }
        std::cerr<<"profiles "<<profiles.size()<<" records "<<records.size()<<std::endl;
    }
    U slot(U x,U y) const {return cls[x]*U(profiles.size())+cls[y];}
    void watches() {
        vector<Options> down(profiles.size()),up(profiles.size());
        vector<Audit::Domain> ext(profiles.size());
        for(U i=0;i<in.size();++i) {
            for(U k=0;k<source.obs.width;++k) ext[cls[i]][k]|=outside[i][k];
        }
        auto push=[](vector<uint8_t>& v,U code){
            if(std::find(v.begin(),v.end(),code)==v.end()) v.push_back(uint8_t(code));
        };
        for(auto& row:records) {
            const auto [x,y,p]=std::array<U,3>{row.x,row.y,row.p};
            for(U k=0;k<source.obs.width;++k) {
                U a=digit(profiles[x],k), b=digit(profiles[y],k);
                if(a<=b) push(down[p][k],(a<<4)|b);
                for(U mask=ext[p][k];mask;mask&=mask-1) {
                    U e=std::countr_zero(mask);
                    push(up[x][k],(b<<4)|e);
                }
            }
        }
        Wide b=0,c=0;
        for(auto& row:records) for(U k=0;k<source.obs.width;++k) {
            auto [x,y,p]=std::array<U,3>{row.x,row.y,row.p};
            bool balanced=false,chain=false;
            for(U ab:down[x][k]) {
                for(U cd:down[y][k]) for(U e=ext[p][k];e;e&=e-1)
                    balanced|=delta(ab>>4,ab&15,cd>>4,cd&15,std::countr_zero(e)).gain;
                for(U cd:up[p][k])
                    chain|=delta(ab>>4,ab&15,cd>>4,cd&15,digit(profiles[y],k)).gain;
            }
            if(balanced) {row.balanced.push_back(uint16_t(k));++b;}
            if(chain) {row.chain.push_back(uint16_t(k));++c;}
        }
        std::cerr<<"watched class sites "<<b<<" "<<c<<std::endl;
    }
    const Entry& get(U i,U k,bool above) {
        auto [it,ok]=index.try_emplace((Wide(i)<<10)|(k<<1)|U(above));
        auto& groups=it->second;
        if(!ok)return groups;
        auto add=[&](U code,Arc a) {
            auto pos=std::find_if(groups.begin(),groups.end(),[&](const Group& v){return v.code==code;});
            if(pos==groups.end()) {
                groups.push_back({code,{}});
                pos=groups.end()-1;
            }
            pos->entries.push_back(a);
            ++cached;
        };
        if(above) {
            for(auto a:incoming[i]) {
                U c=digit(in[a.y],k);
                // Keep one group per actual projected domain.
                add((c<<16)|outside[a.x][k],a);
            }
        } else {
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto a=g.arcs[j];
                add((digit(in[a.x],k)<<4)|digit(in[a.y],k),a);
            }
        }
        return groups;
    }
    // Return the common lower bound for each of the eight endpoint
    // topologies. Different sites may select different exterior masks.
    void check_window(U i,U y,Arc ab,Arc cd,U k,bool chain) {
        std::array<int,8> sum{};
        for(U t=0;t<source.obs.width;++t) {
            U a=digit(in[ab.x],t),b=digit(in[ab.y],t);
            U c=digit(in[chain?cd.y:cd.x],t),d=digit(in[chain?y:cd.y],t);
            std::array<int8_t,8> best;
            best.fill(8);
            for(U m=outside[chain?cd.x:i][t];m;m&=m-1) {
                U e=std::countr_zero(m);
                auto& cell=chain?delta(a,b,c,e,d):delta(a,b,c,d,e);
                if(t<k && cell.gain)return;
                for(U j=0;j<8;++j) best[j]=std::min(best[j],cell.change[j]);
            }
            for(U j=0;j<8;++j)sum[j]+=best[j];
        }
        ++full;
        for(auto a:sum) { negative+=a<0; zero+=a==0; }
    }
    void visit(U i,U x,U y,bool chain) {
        const auto& row=records[record_index[slot(x,y)]];
        const auto& sites=chain?row.chain:row.balanced;
        Wide count=Wide(g.nodes[x].stop-g.nodes[x].start)*
             (chain?incoming[i].size():size_t(g.nodes[y].stop-g.nodes[y].start));
        check(count<=UINT64_MAX/8 - trials,"orientation count overflow");
        trials+=count;
        if(!count || sites.empty())return;
        survive+=count;
        for(U k:sites) {
            auto& left=get(x,k,false);
            auto& right=get(chain?i:y,k,chain);
            for(auto& l:left) for(auto& r:right) {
                U a=l.code>>4,b=l.code&15,c=chain?r.code>>16:r.code>>4,d=chain?digit(in[y],k):r.code&15;
                bool hit=false;
                for(U m=chain?r.code&65535:outside[i][k];m;m&=m-1) {
                    U e=std::countr_zero(m);
                    hit|=(chain?delta(a,b,c,e,d):delta(a,b,c,d,e)).gain;
                }
                if(!hit) continue;
                for(auto ab:l.entries) for(auto cd:r.entries) {
                    check(full<limit,"full evaluation cap");
                    check_window(i,y,ab,cd,k,chain);
                }
            }
            if(cached>flush_at) {
                index.clear();
                flush_at=cached+70000000;
            }
        }
    }
    void run() {
        watches();
        for(U i=0;i<in.size();++i) {
            if(i%25000==0)std::cerr<<i<<" trials "<<trials<<" cache "<<cached<<" full "<<full<<" neg "<<negative<<std::endl;
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                visit(i,x,y,false);
                visit(i,x,y,true);
                visit(i,y,x,true);
            }
        }
        std::cout<<"profile_vectors\tordered_pairs\twindows\torientations\tclass_survivors\tcached_entries\tfull_windows\tzero_bounds\tnegative_bounds\n"
                 <<profiles.size()<<'\t'<<records.size()<<'\t'<<trials<<'\t'<<8*trials<<'\t'<<survive
                 <<'\t'<<cached<<'\t'<<full<<'\t'<<zero<<'\t'<<negative<<'\n';
    }
};
}
int main(int argc,char** argv) try {
    check(argc==4,"expected OBS GRAMMAR COUNT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    prepare();
    Screen(audit).run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"coupled projection "<<e.what()<<'\n';
    return 1;
}
