// Blind one-NNI nomination from a fully priced named d10 grammar.
// This program never sees the grammar extended with any test offers.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <iomanip>
#include <set>
#include <sstream>

struct Generator {
    Wide state;
    Wide draw() {
        Wide z = (state += 0x9e3779b97f4a7c15ULL);
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        return z ^ (z >> 31);
    }
    U pick(U k) { return U((__uint128_t(draw()) * k) >> 64); }
};

static string hex_name(const Mask& m) {
    std::ostringstream s;
    s << std::hex;
    bool started = false;
    for (auto v : m) {
        if (started) s << std::setw(16) << std::setfill('0') << v;
        else if (v) { started = true; s << v; }
    }
    return s.str();
}

int main(int argc, char** argv) try {
    check(argc == 8, "expected OBS RAW COUNT SEED CAP EXCLUDE PREFIX");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2], N{argv[3]}, &obs, 629, &profiles);
    g.reverse();
    Generator sampling{std::stoull(argv[4])}, shuffling{sampling.state ^ 0x764b203aac1df715ULL};
    U cap = id(std::stoul(argv[5]));
    std::set<Mask> occupied, excluded, bought;
    std::ifstream exclude(argv[6]);
    for (string line; std::getline(exclude,line);) excluded.insert(mask(line));
    check(exclude.eof() && !excluded.empty(), "missing held-out spans");
    const string prefix(argv[7]);
    std::ofstream out(prefix + ".features.tsv"), splits(prefix + ".splits.tsv");
    out << "id\tprobe\tp\tm\tx\ty\tz\tp_id\tc_id\tx_id\ty_id\tz_id\tinside\tmarked\tp_inside\tdirect\tshuffle\n";
    splits << "parent\tleft\tright\n";
    vector<N> values(g.spans.size());
    for (U j = 0; j < g.spans.size(); ++j) {
        auto& s = g.spans[j];
        occupied.insert(s.m);
        for (U i=s.first; i<s.end; ++i) values[j] += g.nodes[i].inside;
    }
    auto leaf = [&](U i) { return g.nodes[i].start == g.nodes[i].stop; };
    auto span = [&](U i) { return g.nodes[i].span; };
    auto name = [&](U i) -> const string& { return g.spans[span(i)].label; };
    auto sample = [&](U i) { auto& n=g.nodes[i]; return g.arcs[n.start+sampling.pick(n.stop-n.start)]; };
    vector<Response> outside(g.nodes.size());
    vector<Arc> cuts(g.nodes.size(), {none,none});
    vector<U> eligible;
    for (U i=id(g.nodes.size()); i--;) {
        const auto& n=g.nodes[i];
        if (n.span==g.root()) outside[i]=obs.tips[0];
        else {
            auto [p,s] = cuts[i];
            check(p>i && p<g.nodes.size(), "orphan");
            outside[i] = join(outside[p], profiles[s]);
        }
        check(join(outside[i],profiles[i]).cost==629, "wrong incoming response");
        if (bits(g.spans[n.span].m)>=3) eligible.push_back(i);
        for (U k=n.start; k<n.stop; ++k) {
            auto [x,y]=g.arcs[k];
            if (cuts[x].x==none) cuts[x]={i,y};
            if (cuts[y].x==none) cuts[y]={i,x};
        }
    }
    auto emit = [&](const string& parent, const string& a, const string& b) {
        bool flip = a.size() == b.size() ? a > b : a.size() > b.size();
        splits << parent << '\t' << (flip ? b : a) << '\t' << (flip ? a : b) << '\n';
    };
    U attempts=0, neutral=0, fresh=0, reserved=0;
    while (bought.size()<cap && attempts<2000000) {
        ++attempts;
        U p=eligible[sampling.pick(id(eligible.size()))];
        auto [c,y]=sample(p);
        if (leaf(c) || (!leaf(y) && sampling.pick(2))) std::swap(c,y);
        auto [x,z]=sample(c);
        if (sampling.pick(2)) std::swap(x,z);
        auto test=join(join(profiles[x],profiles[y]),profiles[z]);
        auto price=join(test,outside[p]).cost;
        Mask middle=g.spans[span(x)].m;
        for (size_t w=0; w<middle.size(); ++w) middle[w]|=g.spans[span(y)].m[w];
        if (price<629) {
            std::ofstream proof(prefix+".improved");
            auto subtree = [&](auto&& recurse,U i)->void {
                if (leaf(i)) return;
                proof << name(i) << '\n';
                auto [a,b]=g.arcs[g.nodes[i].start];
                recurse(recurse,a);
                recurse(recurse,b);
            };
            proof << hex_name(middle) << '\n';
            for (auto i : {x,y,z}) subtree(subtree,i);
            for (U j=p; cuts[j].x!=none; j=cuts[j].x) {
                proof << name(j) << '\n';
                subtree(subtree,cuts[j].y);
            }
            throw std::runtime_error("improving tree found, check witness");
        }
        if (price!=629) continue;
        ++neutral;
        if (occupied.contains(middle)) continue;
        ++fresh;
        if (excluded.contains(middle)) { ++reserved; continue; }
        if (!bought.insert(middle).second) continue;
        const auto m=hex_name(middle);
        emit(m,name(x),name(y));
        emit(name(p),m,name(z));
        N local=values[span(x)]*values[span(y)]*values[span(z)];
        N direct=g.nodes[x].inside*g.nodes[y].inside*g.nodes[z].inside*g.nodes[p].outside;
        out << bought.size()-1 << '\t' << attempts << '\t' << name(p) << '\t' << m << '\t'
            << name(x) << '\t' << name(y) << '\t' << name(z) << '\t' << p << '\t' << c << '\t'
            << x << '\t' << y << '\t' << z << '\t' << local << '\t' << g.spans[span(p)].support
            << '\t' << values[span(p)] << '\t' << direct << '\t' << shuffling.draw() << '\n';
    }
    out.close();
    splits.close();
    check(!out.fail() && !splits.fail() && !bought.empty(), "missing nomination");
    std::cout << attempts << '\t' << neutral << '\t' << fresh << '\t' << reserved << '\t' << bought.size() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "A18 nomination: " << e.what() << '\n';
    return 1;
}
