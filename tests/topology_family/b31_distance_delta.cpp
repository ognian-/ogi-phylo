// Isolate the last two 36-tip changes with B29 donors held fixed.
// The old and new closed zero-edit responses agree on each changed
// state. An additional exposed forest must therefore use an edit at
// or below that span. Mark the entire span, including unchanged states.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"
#include "b29_distance_product.hpp"

namespace {
struct Delta : Projected {
    using Projected::Projected;
    Wide background{},below{},propagated{},roots{};
    Layer delta,raw;

    // Unedited branches and siblings with a single contraction are
    // sufficient off the marked path. Only the marked subtrees need
    // full budget two. Do not merge nodes before assigning marks.
    void update(const Graph& source,U x,const Mask& target) {
        Shell q(source,obs,offset,x,true);
        Graph& g=q.g;
        auto& s=q.s;
        vector<bool> root(g.nodes.size()),descendant(root),above(root);
        U ordinary=0;
        for (auto& node:source.nodes) {
            const auto& span=source.spans[node.span].m;
            if (!disjoint(mask,span)) continue;
            if (span==target) {
                root.at(ordinary)=descendant[ordinary]=true;
                ++roots;
            }
            ++ordinary;
        }
        check(roots && ordinary<g.nodes.size(),"missing disjoint stem");
        for (U i=ordinary;i--;) if (descendant[i]) {
            auto& p=g.nodes[i];
            for (U j=p.start;j<p.stop;++j) {
                auto [a,b]=g.arcs[j];
                descendant[a]=descendant[b]=true;
            }
        }
        q.compute(1);
        background=s.products;
        vector<std::array<Offers,3>> edited(g.nodes.size());
        for (U i=0;i<g.nodes.size();++i) {
            const auto& p=g.nodes[i];
            if (descendant[i]) {
                if (p.start!=p.stop) s.changed(i,2);
                if (root[i]) {
                    above[i]=true;
                    for (U d=1;d<=2;++d) edited[i][d]=s.cells[i].open[d];
                }
                continue;
            }
            Layer menus;
            for (U j=p.start;j<p.stop;++j) {
                auto [a,b]=g.arcs[j];
                if (!above[a]) std::swap(a,b);
                if (!above[a]) continue;
                check(!above[b],"two copies of the marked stem");
                above[i]=true;
                for (U h=1;h<=2;++h) for (U d=h;d<=2;++d)
                    for (auto& u:edited[a][h]) for (auto& v:s.cells[b].open[d-h]) {
                        ++propagated;
                        minimize(menus[d],s.bank.absorb(meld(u.key,v.key)),u.cost+v.cost);
                    }
            }
            if (!above[i]) continue;
            if (i+1==g.nodes.size()) {
                for (U d=1;d<=2;++d) for (auto& [k,c]:menus[d])
                    minimize(delta[d],translate(s.bank,k),c);
                continue;
            }
            for (U d=1;d<=2;++d) {
                CostMap scores;
                for (auto& [k,c]:menus[d]) {
                    if (d==1 && k[1]!=none) edited[i][2].push_back({k,c});
                    for (auto v:s.bank.resolve(k)) minimize(scores,v.label,c+v.cost);
                    s.bank.trim();
                }
                for (auto [label,price]:scores)
                    if (!s.dominated(s.cells[i],label,price))
                        edited[i][d].push_back({single(label),price});
            }
        }
        check(above.back() && !delta[2].empty(),"empty propagation");
        below=s.products-background;
        for (U d=0;d<2;++d) for (auto& [k,c]:q.terminal[d])
            minimize(raw[d],translate(s.bank,k),c);
    }

    void reset() {
        outer={}; opened={}; closed={};
        charged={}; floor_miss={}; strength_miss={}; resolved_miss={}; degree=0;
    }

    void test(const string& prior,Graph& fresh,U y,const string& control) {
        read(prior);
        screen();
        Layer old=std::move(outer),fail=std::move(opened);
        reset();
        outer=old;
        for (U d=0;d<=2;++d) {
            for (auto& [k,c]:delta[d]) minimize(outer[d],k,c);
            if (d<2) check(outer[d]==raw[d],"zero- or one-edit discrepancy");
        }
        if (!control.empty()) {
            auto merged=std::move(outer);
            outer={};
            read(control);
            check(outer==merged,"incremental and direct frontiers differ");
        }
        screen();
        degree=0;
        auto full=opened;
        for (U d=0;d<=2;++d) {
            check(!resolved_miss[d],"uncovered retained stem");
            for (auto i=opened[d].begin();i!=opened[d].end();) {
                auto p=fail[d].find(i->first);
                if (p!=fail[d].end() && p->second<=i->second) i=opened[d].erase(i);
                else ++i;
            }
            if (!opened[d].empty()) maximize(2-d);
        }
        if (!opened[1].empty() || !opened[2].empty()) price(fresh,y);
        check(opened[0].empty() && best==goal,"uncovered incremental offer");
        std::cout << "tips\tbudget\tmarked\tbackground\tbelow\tpropagated\tprevious\ttouched\tfrontier"
                  << "\tcheaper\told_failed\tfailed\tchanged_failed\tinside_work\ttrials\tsurvived\tprices\tbest\tdirect\n";
        for (U d=0;d<=2;++d) {
            U cheaper=0;
            for (auto& [k,c]:old[d]) cheaper+=outer[d].at(k)<c;
            std::cout << bits(mask) << '\t' << d << '\t' << roots << '\t' << background << '\t' << below
                      << '\t' << propagated << '\t' << old[d].size() << '\t' << delta[d].size()
                      << '\t' << outer[d].size() << '\t' << cheaper << '\t' << fail[d].size() << '\t'
                      << full[d].size() << '\t' << opened[d].size() << '\t' << work_inside << '\t'
                      << open_trials << '\t' << remaining << '\t' << scored << '\t' << offset+best
                      << '\t' << !control.empty() << std::endl;
        }
        check(bool(std::cout.flush()),"delta receipt");
    }
};

U inclusion(Graph& source,const Mask& m,const char* file,const char* count) {
    Graph prior;
    prior.read(file,N(count));
    prior.reverse();
    U i=compulsory(prior,m),j=compulsory(source,m);
    NamedProduct p(prior,source);
    p.intersect();
    const auto& cut=p.matches[p.at(i,j)];
    check(p.matches.back().inside==prior.total && cut.inside==prior.nodes[i].inside
          && cut.inside==source.nodes[j].inside && cut.outside==prior.nodes[i].outside
          && named_intersection(source,source)==source.total,"changed donor or lost exterior");
    return j;
}
}

int main(int argc,char** argv) try {
    check(argc==13 || argc==14,"OBS STEM MARK DIR OLD_A N OLD_B N A N B N [CONTROL]");
    Delta s(argv[1],mask(argv[2]));
    Graph a,b;
    a.read(argv[9],N(argv[10])); a.reverse();
    b.read(argv[11],N(argv[12])); b.reverse();
    U x=inclusion(a,s.mask,argv[5],argv[6]),y=inclusion(b,s.mask,argv[7],argv[8]);
    same_exterior(a,b,s.mask,x,y);
    s.update(a,x,mask(argv[3]));
    s.test(argv[4],b,y,argc==14?argv[13]:"");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B31 incremental frontier: " << e.what() << '\n';
    return 1;
}
