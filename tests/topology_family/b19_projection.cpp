// Research auditor. See b19_projection.py. Only this test includes STL/GMP.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"

struct Menu {
    Graph g;
    vector<vector<Arc>> upper;
    vector<N> anchored;
    Menu(const string& path, const char* total) {
        g.read(path, N(total));
        g.reverse();
        upper.resize(g.nodes.size());
        for (U p = 0; p < g.nodes.size(); ++p)
            for (U k = g.nodes[p].start; k < g.nodes[p].stop; ++k) {
                auto [a, b] = g.arcs[k];
                upper[a].push_back({b, p});
                upper[b].push_back({a, p});
            }
    }
    const Mask& label(U x) const { return g.spans[g.nodes[x].span].m; }
    // A clade occurs at most once in a named tree. Count its occurrence
    // either inside the marked subtree or strictly above/outside it.
    void anchor(const Mask& mark) {
        vector<N> lower(g.nodes.size()), higher(g.nodes.size());
        anchored.resize(g.spans.size());
        N count;
        for (U p = 0; p < g.nodes.size(); ++p) {
            const auto& n = g.nodes[p];
            if (label(p) == mark) {
                lower[p] = n.inside;
                addmul(count, lower[p], n.outside);
            } else {
                for (U k = n.start; k < n.stop; ++k) {
                    auto [a,b] = g.arcs[k];
                    if (lower[a]) addmul(lower[p], lower[a], g.nodes[b].inside);
                    if (lower[b]) addmul(lower[p], lower[b], g.nodes[a].inside);
                }
            }
        }
        check(count == lower.back(), "anchor marginal");
        N sum;
        for (U p = id(g.nodes.size()); p--;) {
            const auto& n = g.nodes[p];
            N z = lower[p] * n.outside + higher[p] * n.inside;
            sum += z;
            anchored[n.span] += z;
            if (label(p) == mark) higher[p] = n.outside;
            if (!higher[p] && !lower[p]) continue;
            for (U k = n.start; k < n.stop; ++k) {
                auto [a,b] = g.arcs[k];
                if (higher[p]) {
                    addmul(higher[a], higher[p], g.nodes[b].inside);
                    addmul(higher[b], higher[p], g.nodes[a].inside);
                }
                if (lower[a]) addmul(higher[b], n.outside, lower[a]);
                if (lower[b]) addmul(higher[a], n.outside, lower[b]);
            }
        }
        check(sum == count * 593, "anchored marked sum");
    }
};

struct Metric {
    N gap{}, total{};
    Wide cells{};
    void add(const N& delta) {
        if (delta > 0) gap += delta;
        total += delta;
        ++cells;
    }
};
using Pair = std::array<N, 2>;

// For a single class on each side, conditional child-split and sibling
// histograms factor. Sort one by likelihood ratio and answer all other
// thresholds by a monotone sweep, without enumerating their cross product.
static void outer(Metric& m, vector<Pair>& x, vector<Pair>& y) {
    auto compare = [](const Pair& a, const Pair& b) { return a[1]*b[0] < b[1]*a[0]; };
    std::sort(x.begin(), x.end(), compare);
    std::sort(y.begin(), y.end(), compare);
    size_t i = y.size();
    Pair sum{}, both{}, all{};
    for (auto& b : y) for (U k = 0; k < 2; ++k) both[k] += b[k];
    for (const auto& a : x) {
        while (i && a[1]*y[i-1][1] > a[0]*y[i-1][0]) {
            --i;
            for (U k = 0; k < 2; ++k) sum[k] += y[i][k];
        }
        m.gap += a[1]*sum[1] - a[0]*sum[0];
        for (U k = 0; k < 2; ++k) all[k] += a[k];
    }
    m.total += all[1]*both[1] - all[0]*both[0];
    m.cells += x.size() * y.size();
}

struct Projection {
    const Menu &a, &b;
    Metric clade, anchor, split, sibling, both;
    Wide work{};
    // Each key is local to this span. The smaller child span fixes both
    // children. All class labels are marginalized before taking variation.
    void compare(U i, U j) {
        const auto* l = i == none ? nullptr : &a.g.spans[i];
        const auto* r = j == none ? nullptr : &b.g.spans[j];
        const auto n = bits(l ? l->m : r->m);
        if (n <= 1 || n == 297) return;
        const N left = l ? l->support*b.g.total : N{0};
        const N right = r ? r->support*a.g.total : N{0};
        const N la = l ? a.anchored[i]*b.g.total : N{0};
        const N ra = r ? b.anchored[j]*a.g.total : N{0};
        clade.add(right - left);
        anchor.add(ra - la);
        anchor.add((right - ra) - (left - la));
        const U before = l ? l->end - l->first : 0;
        const U after = r ? r->end - r->first : 0;
        const U count = before + after;
        std::map<Mask, U> split_keys, sibling_keys;
        vector<vector<N>> x(count), y(count);
        auto obtain = [](auto& keys, const Mask& m) {
            return keys.try_emplace(m, id(keys.size())).first->second;
        };
        auto append = [&](const Menu& g, const Span& s, U offset, const N& scale) {
            for (U p = s.first; p < s.end; ++p) {
                const auto& r = g.g.nodes[p];
                auto& v = x[offset+p-s.first];
                auto& w = y[offset+p-s.first];
                for (U k = r.start; k < r.stop; ++k) {
                    auto [u,z] = g.g.arcs[k];
                    auto pos = obtain(split_keys, g.label(u));
                    if (pos >= v.size()) v.resize(pos+1);
                    addmul(v[pos], g.g.nodes[u].inside, g.g.nodes[z].inside);
                }
                for (auto [sib,par] : g.upper[p]) {
                    auto pos = obtain(sibling_keys, g.label(sib));
                    if (pos >= w.size()) w.resize(pos+1);
                    addmul(w[pos], g.g.nodes[par].outside, g.g.nodes[sib].inside);
                }
                for (auto& t : v) t *= scale;
            }
        };
        if (l) append(a, *l, 0, b.g.total);
        if (r) append(b, *r, before, a.g.total);
        vector<Pair> xs(split_keys.size()), ys(sibling_keys.size());
        vector<N> rows(count), cols(count);
        for (U k=0; k<count; ++k) {
            x[k].resize(xs.size());
            y[k].resize(ys.size());
            for (auto& t : x[k]) rows[k] += t;
            for (auto& t : y[k]) cols[k] += t;
            for (U u=0; u<xs.size(); ++u) addmul(xs[u][k>=before], x[k][u], cols[k]);
            for (U u=0; u<ys.size(); ++u) addmul(ys[u][k>=before], y[k][u], rows[k]);
        }
        Pair sum{};
        for (auto& t : xs) {
            split.add(t[1]-t[0]);
            for (U k=0; k<2; ++k) sum[k] += t[k];
        }
        check(sum[0]==left && sum[1]==right, "factor mass");
        for (auto& t : ys) sibling.add(t[1]-t[0]);
        if (before == 1 && after == 1 && xs.size()*ys.size() > 256) {
            for (U t=0; t<xs.size(); ++t) xs[t] = {x[0][t],x[1][t]};
            for (U t=0; t<ys.size(); ++t) ys[t] = {y[0][t],y[1][t]};
            outer(both, xs, ys);
            return;
        }
        for (U u=0; u<xs.size(); ++u)
            for (U v=0; v<ys.size(); ++v) {
                Pair value{};
                for (U k=0; k<count; ++k)
                    if (x[k][u] && y[k][v]) addmul(value[k>=before], x[k][u], y[k][v]);
                both.add(value[1]-value[0]);
                ++work;
            }
    }
    void run(const N& common) {
        U i=0, j=0;
        while (i<a.g.spans.size() || j<b.g.spans.size()) {
            if (j==b.g.spans.size() || (i<a.g.spans.size() && a.g.spans[i].m < b.g.spans[j].m))
                compare(i++, none);
            else if (i==a.g.spans.size() || b.g.spans[j].m < a.g.spans[i].m) compare(none, j++);
            else compare(i++, j++);
        }
        N denom = a.g.total*b.g.total*295;
        N upper = denom - common*std::min(a.g.total, b.g.total)*295;
        check(clade.gap<=split.gap && clade.gap<=sibling.gap && clade.gap<=anchor.gap &&
              both.gap>=split.gap && both.gap>=sibling.gap && both.gap<=upper &&
              anchor.gap<=upper, "variation contraction");
        std::cout << '\t' << denom << '\t' << upper;
        for (auto* metric : {&clade, &anchor, &split, &sibling, &both}) {
            check(metric->total == 0, "change does not sum to zero");
            std::cout << '\t' << metric->gap << '\t' << metric->cells;
        }
        std::cout << '\t' << work;
    }
};

// Construct a common interior and choose a shared context or a genuinely
// new/absent first sibling. General exclusive walks are not required here.
static void witnesses(const Menu& a, const Menu& b, const Product& product, const string& path) {
    std::ofstream out(path);
    out << "kind\tmark\told\tnew\told_outside\tcommon\tnew_outside\tclades\n";
    vector<U> down(product.matches.size(),none), up(product.matches.size(),none);
    for (U j=0; j<product.edges.size(); ++j) {
        auto [p,x,y] = product.edges[j];
        down[p]=j;
        if (product.matches[p].outside) up[x]=up[y]=j;
    }
    bool done[3]{};
    for (U z=0; z<product.matches.size(); ++z) {
        const auto& m=product.matches[z];
        if (!m.inside || down[z]==none || !m.outside || z+1==product.matches.size()) continue;
        const auto& left=a.g.nodes[m.i];
        const auto& right=b.g.nodes[m.j];
        for (U t=0; t<3; ++t) {
            if (done[t]) continue;
            if (!t && (m.outside!=left.outside || m.outside!=right.outside)) continue;
            if (t==1 && m.outside==right.outside) continue;
            if (t==2 && m.outside==left.outside) continue;
            const auto& g=t==1?b:a;
            const auto& h=t==1?a:b;
            auto p=t==1?m.j:m.i;
            auto q=t==1?m.i:m.j;
            Arc extra{none,none};
            if (t) {
                for (auto e : g.upper[p]) {
                    if (std::none_of(h.upper[q].begin(), h.upper[q].end(),
                           [&](auto w) {return h.label(w.x)==g.label(e.x);})) {
                        extra=e;
                        break;
                    }
                }
                if (extra.x==none) continue;
            }
            vector<string> result;
            auto append=[&](const Menu& g,U p) {
                if (g.g.nodes[p].start!=g.g.nodes[p].stop && p+1<g.g.nodes.size())
                    result.push_back(g.g.spans[g.g.nodes[p].span].label);
            };
            auto inside=[&](auto self,U k)->void {
                if (down[k]==none) return;
                append(a, product.matches[k].i);
                auto e=product.edges[down[k]];
                self(self,e.a);
                self(self,e.b);
            };
            auto sibling=[&](auto self,U x)->void {
                auto& n=g.g.nodes[x];
                if(n.start==n.stop) return;
                append(g,x);
                self(self,g.g.arcs[n.start].x);
                self(self,g.g.arcs[n.start].y);
            };
            inside(inside,z);
            if (!t) {
                for(U k=z; k+1<product.matches.size();) {
                    check(up[k]!=none,"lost upward path");
                    auto e=product.edges[up[k]];
                    inside(inside,k==e.a?e.b:e.a);
                    k=e.p;
                    append(a,product.matches[k].i);
                }
            } else {
                for (Arc e=extra;;e=g.upper[e.y].front()) {
                    sibling(sibling,e.x);
                    append(g,e.y);
                    if (e.y+1==g.g.nodes.size()) break;
                }
            }
            check(result.size()==295,"witness missing nodes");
            done[t]=true;
            out << (t==0?"equal":t==1?"gained":"lost") << '\t' << a.g.spans[left.span].label << '\t'
                << m.i << '\t' << m.j << '\t' << left.outside << '\t' << m.outside << '\t'
                << right.outside << '\t';
            for(U k=0;k<result.size();++k) out << (k?",":"") << result[k];
            out << '\n';
        }
    }
}

int main(int argc, char** argv) try {
    check(argc==6,"expected A N_A B N_B OUTPUT");
    Menu a(argv[1],argv[2]), b(argv[3],argv[4]);
    Product product(a.g,b.g);
    product.intersect();
    product.changes();
    witnesses(a,b,product,argv[5]);
    const auto fixed=mask("2c00000000000000000000000000");
    a.anchor(fixed);
    b.anchor(fixed);
    Projection p{a,b};
    p.run(product.matches.back().inside);
    std::cout << '\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr << "projection: " << e.what() << '\n';
    return 1;
}
