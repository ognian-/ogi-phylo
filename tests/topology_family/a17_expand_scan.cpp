// Independent d10 contact audit. Like a17_accept.cpp, this is a standalone
// experiment, never linked to the native producer.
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

    void samples(const string& path, U n) const {
        std::ifstream log(path);
        string line;
        std::getline(log, line);
        check(line.starts_with("iteration\tprobe\tparent_state"), "bad sample header");
        Wide state = 0x618f7fa18ca02241ULL ^ 2;
        auto pick = [&](U k) {
            Wide z = (state += 0x9e3779b97f4a7c15ULL);
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return U((__uint128_t(z ^ (z >> 31))*k) >> 64);
        };
        auto sample = [&](U i) {
            const auto& r = g.nodes[i];
            return g.arcs[r.start + pick(r.stop - r.start)];
        };
        auto span = [&](U i) { return g.nodes[i].span; };
        auto mask_of = [&](U i) { return g.spans[span(i)].m; };
        std::map<Mask,U> ids;
        for (U i=0; i<g.spans.size(); ++i) ids[g.spans[i].m] = i;
        std::unordered_set<Wide> additions;
        auto add = [&](U a, U b) {
            if (b < a) std::swap(a,b);
            if (b < g.spans.size()) {
                auto m = g.spans[a].m;
                for (U w=0; w<m.size(); ++w) m[w] |= g.spans[b].m[w];
                const auto it = ids.find(m);
                if (it != ids.end() && it->second < g.spans.size()) {
                    auto& s = g.spans[it->second];
                    for (U i=s.first; i<s.end; ++i) {
                        auto low = g.arcs.begin()+g.nodes[i].start;
                        auto high = g.arcs.begin()+g.nodes[i].stop;
                        auto pos = std::lower_bound(low, high, Arc{g.spans[a].first,0});
                        if (pos != high && span(pos->x) == a) return;
                    }
                }
            }
            additions.insert((Wide(a)<<32) | b);
        };
        U tested=0, admitted=0, distinct=0, improving=0, tied=0;
        for (U j=1; j<=n; ++j) {
            const U i = eligible[pick(id(eligible.size()))];
            auto [c,s] = sample(i);
            if (leaf(c) || (!leaf(s) && !pick(2))) std::swap(c,s);
            auto [x,y] = sample(c);
            if (!pick(2)) std::swap(x,y);
            auto candidate = join(join(in[x],in[s]),in[y]);
            U extra=0;
            for (U k=0; k<obs.width; ++k)
                extra += bool(digit(candidate,k) & ~digit(in[i],k));
            if (candidate.cost >= in[i].cost+extra) continue;
            ++tested;
            U quote=join(candidate,out[i]).cost;
            if (quote>score+1) continue;
            ++admitted;
            improving += quote<score;
            tied += quote==score;
            auto merged = mask_of(x);
            for (U w=0; w<merged.size(); ++w) merged[w] |= mask_of(s)[w];
            U z = ids.try_emplace(merged,id(ids.size())).first->second;
            auto before = additions.size();
            add(span(x),span(s));
            add(z,span(y));
            if (before == additions.size()) continue;
            ++distinct;
            std::ostringstream key;
            key << "2\t" << j << '\t' << i << '\t' << c << '\t' << x << '\t' << y << '\t' << s;
            for (auto u : {i,x,y,s}) key << '\t' << g.spans[span(u)].label;
            key << '\t' << in[i].cost << '\t' << candidate.cost << '\t' << extra << '\t' << quote
                << '\t' << (additions.size()-before);
            check(std::getline(log,line) && key.str()==line,"nomination differs");
        }
        check(!std::getline(log,line),"extra nominations");
        std::cout << "sampled\ttested\tadmitted\timproving\ttied\tproductive\tadded\n"
                  << n << '\t' << tested << '\t' << admitted << '\t' << improving << '\t' << tied
                  << '\t' << distinct << '\t' << additions.size() << std::endl;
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

    // At a fixed parent and exterior, rerooting a three-child star
    // preserves its internal optimum. A strict improvement needs a site
    // where the old stem pays and the alternative no longer pays.
    void screen(const vector<Domain>& extra = {}) const {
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
                                std::cerr << "strict " << i << " " << x << " " << y << " " << s << " " << price << '\n';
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
    check(argc==6,"expected OBS GRAMMAR COUNT ACQUIRED SAMPLES");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    if (std::stoul(argv[5])) audit.samples(argv[4],std::stoul(argv[5]));
    audit.screen();
    audit.screen(audit.exteriors());
    return 0;
} catch (const std::exception& e) {
    std::cerr << "expansion audit " << e.what() << '\n';
    return 1;
}
