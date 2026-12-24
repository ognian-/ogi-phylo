// Simultaneously substitute complete licensed interiors without conditioning
// the whole grammar on any visit. Each proof restricts *only its own* stem.
// A bit names an old state, not just a span. Other states at the same span
// are mutually exclusive and can share donor descendants in the union.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"

namespace {
struct Choices {
    const Graph &old, &full;
    vector<Arc> cuts;
    vector<U> bit, reachable, owner;
    vector<Wide> rules;

    Choices(const Graph& a, const Graph& b, vector<Arc> targets)
        : old(a), full(b), cuts(std::move(targets)), bit(old.nodes.size()),
          reachable(old.nodes.size()), owner(full.nodes.size()), rules(1u<<cuts.size()) {
        NamedProduct p(old,full);
        p.intersect();
        check(p.matches.back().inside==old.total, "base leaves B28");
        for (U j=0; j<cuts.size(); ++j) {
            auto [x,y]=cuts[j];
            const auto& left=old.nodes.at(x);
            const auto& right=full.nodes.at(y);
            const auto& m=old.spans[left.span].m;
            check(!bit[x] && !owner[y] && m==full.spans[right.span].m, "unlicensed cut or target");
            for (U k=0; k<j; ++k) {
                const auto& other=old.spans[old.nodes[cuts[k].x].span].m;
                if (other==m) continue;
                for (U l=0; l<5; ++l) check(!(other[l]&m[l]), "intersecting grafts");
            }
            const auto& image=p.matches.at(p.at(x,y));
            check(image.i==x && image.j==y && image.inside==left.inside &&
                  image.outside==left.outside && left.inside<right.inside, "partial donor");
            bit[x]=reachable[x]=owner[y]=1u<<j;
        }
        // Which of the original cuts can be reached below this state?
        for (U i=0; i<old.nodes.size(); ++i) {
            const auto& p=old.nodes[i];
            for (U j=p.start; j<p.stop; ++j) {
                auto [x,y]=old.arcs[j];
                reachable[i] |= reachable[x]|reachable[y];
            }
        }
        check(reachable.back()+1==rules.size(), "unreachable candidate");
        // Precompute the cost of each union of inserted interior grammars.
        // Count a donor production once even if two states require it.
        for (U i=id(full.nodes.size()); i--;) if (owner[i]) {
            const auto& p=full.nodes[i];
            for (U j=p.start; j<p.stop; ++j) {
                auto [x,y]=full.arcs[j];
                owner[x]|=owner[i];
                owner[y]|=owner[i];
            }
            for (U set=1; set<rules.size(); ++set)
                if (owner[i]&set) rules[set]+=p.stop-p.start;
        }
    }

    bool retain(U i, Arc e, U select) const {
        return !(reachable[i]&select) || (bit[i]&select) || ((reachable[e.x]|reachable[e.y])&select);
    }

    struct Reach {
        vector<bool> live;
        U replaced{};
        Wide base{};
    };
    Reach walk(U set, U select, bool stop) const {
        Reach r{vector<bool>(old.nodes.size())};
        r.live.back()=true;
        for (U i=id(old.nodes.size()); i--;) if (r.live[i]) {
            if (stop && (bit[i]&select)) continue;
            if (bit[i]&set) {
                r.replaced|=bit[i];
                continue;
            }
            const auto& p=old.nodes[i];
            for (U j=p.start; j<p.stop; ++j) {
                auto e=old.arcs[j];
                if (!retain(i,e,select)) continue;
                ++r.base;
                r.live[e.x]=r.live[e.y]=true;
            }
        }
        if (select) check(r.live[cuts[std::countr_zero(select)].x], "missing active state");
        else check(r.replaced==set, "lost a substitution");
        return r;
    }

    // Drop the interior of the current cut to count the exact raw exterior
    // products. This metric is known before running any priced forest DP.
    Wide exterior(U set, U cut) const {
        auto r=walk(set,cut,true);
        return r.base+rules[r.replaced];
    }

    N write(U set, U select, const string& path) const {
        auto r=walk(set,select,false);
        vector<std::pair<Mask,Arc>> order;
        for (U i=0; i<old.nodes.size(); ++i) if (r.live[i] && !(bit[i]&set))
            order.push_back({old.spans[old.nodes[i].span].m,{0,i}});
        for (U i=0; i<full.nodes.size(); ++i) if (owner[i]&r.replaced)
            order.push_back({full.spans[full.nodes[i].span].m,{1,i}});
        std::sort(order.begin(),order.end());
        vector<U> outer(old.nodes.size(),none), inner(full.nodes.size(),none);
        vector<N> values;
        std::ofstream out(path);
        out << "state\tmask\tnamed_count\tchildren\n";
        Mask previous{};
        Wide products=0;
        vector<Arc> arcs;
        for (const auto& [span,record]:order) {
            auto [source,i]=record;
            const auto& g=source?full:old;
            auto& ids=source?inner:outer;
            const auto& p=g.nodes[i];
            U n=id(values.size());
            if (span==previous && p.start==p.stop) {
                check(source && n && bits(span)==1, "bad shared leaf");
                ids[i]=n-1;
                continue;
            }
            previous=span;
            ids[i]=n;
            if (source) for (U k=0; k<cuts.size(); ++k)
                if (cuts[k].y==i && (r.replaced&(1u<<k))) outer[cuts[k].x]=n;
            arcs.clear();
            N count=p.start==p.stop?1:0;
            for (U j=p.start; j<p.stop; ++j) {
                auto e=g.arcs[j];
                if (!source && !retain(i,e,select)) continue;
                U x=ids[e.x], y=ids[e.y];
                check(x<y && y<n, "bad patch order");
                arcs.push_back({x,y});
                addmul(count,values[x],values[y]);
            }
            check(count>0, "empty patched state");
            std::sort(arcs.begin(),arcs.end());
            products+=arcs.size();
            values.push_back(count);
            out << n << '\t' << g.spans[p.span].label << '\t' << count << '\t';
            if (arcs.empty()) out << '-';
            for (U k=0; k<arcs.size(); ++k)
                out << (k?",":"") << arcs[k].x << '/' << arcs[k].y;
            out << '\n';
        }
        check(out.flush() && products==r.base+rules[r.replaced], "patch product count or output");
        return values.back();
    }
};
}

int main(int argc, char** argv) try {
    check(argc>=9 && argc<=29 && (argc%2)==1, "BASE N FULL N DIR MODE STATE TARGET ...");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    a.reverse();
    b.read(argv[3],N(argv[4]));
    vector<Arc> cuts;
    for (int k=7; k<argc; k+=2) cuts.push_back({id(std::stoul(argv[k])),id(std::stoul(argv[k+1]))});
    Choices s(a,b,cuts);
    string dir=argv[5], mode=argv[6];
    check(mode=="plan" || mode=="execute" || mode=="probe" || mode=="final", "unknown mode");
    const U count=id(cuts.size()), end=(1u<<count)-1;
    if (mode=="final") {
        std::cout << s.write(end,0,dir+"/reverse.tsv") << '\n';
    } else if (mode=="plan") {
        std::cout << "set\tindex\tstate\timage\ttips\tbase\tdonors\texterior\tdonor_rules\n";
        for (U set=0; set<end; ++set) for (U j=0; j<count; ++j) if (!(set&(1u<<j))) {
            auto [x,y]=cuts[j];
            auto r=s.walk(set,1u<<j,true);
            std::cout << set << '\t' << j << '\t' << x << '\t' << y << '\t'
                      << bits(a.spans[a.nodes[x].span].m) << '\t' << r.base << '\t'
                      << s.rules[r.replaced] << '\t' << r.base+s.rules[r.replaced] << '\t'
                      << s.rules[1u<<j] << '\n';
        }
    } else {
        N initial=a.total;
        std::cout << "state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded\texterior\tdonor_rules\n";
        for (U j=0; j<count; ++j) {
            auto [x,y]=cuts[j];
            const auto& span=a.spans[a.nodes[x].span];
            U next=1u<<j, set=mode=="probe"?0:next-1;
            string prefix=dir+"/"+std::to_string(x);
            const N left=s.write(set,next,prefix+"-old.tsv");
            const N right=s.write(set|next,next,prefix+"-new.tsv");
            const N after=s.write(set|next,0,prefix+"-all.tsv");
            check(after>initial && initial-left==after-right &&
                  left*b.nodes[y].inside==right*a.nodes[x].inside, "wrong growth");
            std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.label << '\t'
                      << initial << '\t' << left << '\t' << right << '\t' << after << '\t'
                      << after-initial << '\t' << s.exterior(set,next) << '\t' << s.rules[next] << std::endl;
            if (mode=="execute") initial=after;
        }
    }
    check(bool(std::cout.flush()), "chain report");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B29 patch: " << e.what() << '\n';
    return 1;
}
