// Necessary condition for a receiving NNI after a remote edit.
// Original single-rotation indexing and exact masks follow A17.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <sstream>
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

    // Let E1 contain old exteriors and any exterior after one NNI.
    // For an incoming edge the edit either lies strictly in one branch
    // or rotates their join. A conservative rotation table forgets which
    // children yielded each of the two incident masks.
    vector<Domain> one_edit(const vector<Domain>& previous) const {
        auto join_mask=[](U a,U b){return a&b?a&b:a|b;};
        U rotation[16][16]{};
        for(U a=1;a<16;++a)for(U b=1;b<16;++b)for(U c=1;c<16;++c) {
            U x=join_mask(a,b), y=join_mask(join_mask(a,c),b);
            rotation[x][c]|=1u<<y;
            rotation[c][x]|=1u<<y;
        }
        // Singleton agreement is stable under every local rotation.
        for(U a:{1u,2u,4u,8u})check(rotation[a][a]==(1u<<a),"invalid rotation identity");
        struct Sparse {
            vector<Domain> changed;
            vector<vector<uint16_t>> sites;
            const vector<Response>& canonical;
            explicit Sparse(const vector<Response>& r):changed(r.size()),sites(r.size()),canonical(r){}
            void add(U i,U k,U bits) {
                bits&=~(1u<<digit(canonical[i],k));
                if(!bits)return;
                auto& at=changed[i][k];
                if(!at)sites[i].push_back(uint16_t(k));
                at|=uint16_t(bits);
            }
        };
        Sparse inner(in),outer(out);
        auto local=[&](Sparse& dst,U i,const Response& a,const Response& b) {
            for(U w=0;w<20;++w) {
                Wide x=a.sets[w],y=b.sets[w];
                // Mark positions that differ or have a multibit mask.
                Wide d=x^y;
                Wide multi=x & ((x>>1&0x7777777777777777ull)|
                               (x>>2&0x3333333333333333ull)|(x>>3&0x1111111111111111ull));
                for(Wide m=d|multi;m;){
                    U k=std::countr_zero(m)/4;
                    dst.add(i,16*w+k,rotation[x>>(4*k)&15][y>>(4*k)&15]);
                    m &= ~(Wide(15)<<(4*k));
                }
            }
        };
        auto combine=[&](U set,U m) {
            U v=0;
            for(;set;set&=set-1)v|=1u<<join_mask(std::countr_zero(set),m);
            return v;
        };
        auto pass=[&](Sparse& dst,U i,const Sparse& src,U x,const Response& sibling) {
            for(U k:src.sites[x])dst.add(i,k,combine(src.changed[x][k],digit(sibling,k)));
        };
        for(U i=0;i<in.size();++i) {
            const auto& r=g.nodes[i];
            for(U j=r.start;j<r.stop;++j) {
                auto [a,b]=g.arcs[j];
                local(inner,i,in[a],in[b]);
                pass(inner,i,inner,a,in[b]);
                pass(inner,i,inner,b,in[a]);
            }
        }
        std::cerr<<"inside edit projections complete"<<std::endl;
        for(U i=id(in.size());i--;) {
            const auto& r=g.nodes[i];
            vector<U> varied;
            for(U k=0;k<obs.width;++k) if(previous[i][k]) {
                varied.push_back(k);
                outer.add(i,k,previous[i][k]);
            }
            auto visit=[&](U child,U sibling) {
                if(leaf(child))return;
                local(outer,child,out[i],in[sibling]);
                pass(outer,child,outer,i,in[sibling]);
                pass(outer,child,inner,sibling,out[i]);
                for(U k:varied) {
                    U unioned=0;
                    for(U options=previous[i][k];options;options&=options-1) {
                        U a=std::countr_zero(options);
                        unioned|=rotation[a][digit(in[sibling],k)];
                        unioned|=combine(inner.changed[sibling][k],a);
                    }
                    outer.add(child,k,unioned);
                }
            };
            for(U j=r.start;j<r.stop;++j) {
                auto [a,b]=g.arcs[j];
                visit(a,b);
                visit(b,a);
            }
        }
        std::cerr<<"outside edit projections complete"<<std::endl;
        return std::move(outer.changed);
    }

    // At a fixed parent and exterior, rerooting a three-child star
    // preserves its internal optimum. A possible improvement needs a site
    // where the old stem pays and the alternative no longer pays.
    void screen(const vector<Domain>& extra) const {
        auto join_mask = [](U a, U b) { return (a&b) ? (a&b) : (a|b); };
        for (U a=1; a<=15; ++a) for (U b=1; b<=15; ++b) for (U c=1; c<=15; ++c)
            check(!(a&b) + !(join_mask(a,b)&c) == !(a&c) + !(join_mask(a,c)&b),
                  "invalid three-terminal identity");
        struct Site { U position, exposure; };
        struct Bucket { U key; vector<U> hits; };
        vector<vector<Bucket>> maps(in.size());
        Wide oriented=0, vulnerable=0, passed=0, strict=0, tied=0, indexes=0, scans=0;
        vector<Site> sites;
        for (U i=0; i<g.nodes.size(); ++i) {
            const auto& v = g.nodes[i];
            if (leaf(i)) continue;
            if (i%50000==0)std::cerr<<"screen "<<i<<" passed "<<passed<<" possible "<<strict<<std::endl;
            sites.clear();
            auto possibilities = [&](U k){
                return (1u<<digit(out[i],k)) | (extra.empty() ? 0u : extra[i][k]);
            };
            for (U k=0; k<obs.width; ++k) {
                U exposure=0;
                for (U d=possibilities(k);d;d&=d-1) {
                    U q=std::countr_zero(d);
                    if (!(digit(in[i],k)&q)) exposure|=q;
                }
                if (exposure) sites.push_back({k,exposure});
            }
            for (U j=v.start; j<v.stop; ++j) {
                auto [c,s]=g.arcs[j];
                for (U side=0; side<2; ++side) {
                    if (side) std::swap(c,s);
                    if (leaf(c)) continue;
                    auto& child = g.nodes[c];
                    const Wide width=2*(child.stop-child.start);
                    oriented+=width;
                    if (sites.empty()) continue;
                    vulnerable+=width;
                    for (auto [k,q] : sites) {
                        const U h=digit(in[s],k);
                        auto& m=maps[c];
                        U key=(k<<8)|(q<<4)|h;
                        auto item=std::find_if(m.begin(),m.end(),[&](const Bucket& b){return b.key==key;});
                        if (item==m.end()) {
                            ++indexes;
                            scans+=width;
                            m.push_back({key,{}});
                            item=m.end()-1;
                            for (U l=child.start; l<child.stop; ++l) {
                                auto [x,y]=g.arcs[l];
                                U a=digit(in[x],k), b=digit(in[y],k);
                                if (q&join_mask(join_mask(a,h),b)) item->hits.push_back(2*l);
                                if (q&join_mask(join_mask(b,h),a)) item->hits.push_back(2*l+1);
                            }
                        }
                        for (U hit : item->hits) {
                            auto [x,y]=g.arcs[hit/2];
                            if (hit&1) std::swap(x,y);
                            auto alt=join(join(in[x],in[s]),in[y]);
                            // Count an orientation only at its first saved site.
                            bool first=true;
                            for (auto u : sites) {
                                if (u.position==k) break;
                                if (digit(alt,u.position)&u.exposure) { first=false; break; }
                            }
                            if (!first) continue;
                            ++passed;
                            check(passed<100000000,"full comparison cap");
                            // Different coordinates may attain their minima in
                            // different exteriors, hence this is a lower bound.
                            check(alt.cost==in[i].cost,"tripod price changed");
                            int price=score;
                            for (U v=0; v<obs.width; ++v) {
                                U a=digit(in[i],v), b=digit(alt,v);
                                if (a==b) continue;
                                int delta=1;
                                for (U d=possibilities(v);d;d&=d-1) {
                                    U mask=std::countr_zero(d);
                                    delta=std::min(delta, int(!(mask&b))-int(!(mask&a)));
                                }
                                price+=delta;
                            }
                            if (extra.empty()) check(U(price)==join(alt,out[i]).cost,"canonical stem check");
                            tied+=price==int(score);
                            strict+=price<int(score);
                            if (price<int(score) && strict<=10)
                                std::cerr << "possible " << i << " " << x << " " << y << " " << s << " " << price << '\n';
                        }
                    }
                }
            }
        }
        std::cout << "oriented\tvulnerable\tindexes\tscans\tpassed\tzero_bound\tnegative_bound\n"
                  << oriented << '\t' << vulnerable << '\t' << indexes << '\t' << scans
                  << '\t' << passed << '\t' << tied << '\t' << strict << std::endl;
    }
};

} // namespace

int main(int argc, char** argv) try {
    check(argc==4,"expected OBS GRAMMAR COUNT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    audit.screen(audit.one_edit(audit.exteriors()));
    return 0;
} catch (const std::exception& e) {
    std::cerr << "expansion audit " << e.what() << '\n';
    return 1;
}
