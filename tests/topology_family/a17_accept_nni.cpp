// Research-only extension of the audit. Retain one coherent exterior per
// raw state, test both rotations of every inward production, and nominate
// one neutral or improving two-split bundle per previously unseen span.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <iomanip>
#include <sstream>
#include <unordered_set>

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

struct Hash {
    size_t operator()(const Mask& m) const {
        Wide z = 0;
        for (auto v : m) {
            z ^= v;
            z ^= z >> 32;
            z *= 0x9e3779b97f4a7c15ULL;
            z ^= z >> 29;
        }
        return z;
    }
};

struct Offer {
    U p, a, b;
    Mask child;
    U score;
};

int main(int argc, char** argv) try {
    auto start = std::chrono::steady_clock::now();
    check(argc == 6, "expected OBS GRAMMAR COUNT PREFIX MAX_BUNDLES");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2], N{argv[3]}, &obs, 629, &profiles);
    string prefix(argv[4]);
    auto cap = id(std::stoul(argv[5]));
    vector<Arc> cuts(g.nodes.size(), {none, none});
    vector<Response> outer(g.nodes.size());
    std::unordered_set<Mask, Hash> present, found;
    for (const auto& s : g.spans) present.insert(s.m);
    auto mask_of = [&](U i) -> const Mask& { return g.spans[g.nodes[i].span].m; };
    for (U p = 0; p < g.nodes.size(); ++p) {
        const auto& n = g.nodes[p];
        for (U k = n.start; k < n.stop; ++k) {
            auto [x, y] = g.arcs[k];
            if (cuts[x].x == none) cuts[x] = {p, y};
            if (cuts[y].x == none) cuts[y] = {p, x};
        }
    }
    size_t tested = 0, neutral = 0, improved = 0, unseen = 0;
    vector<Offer> keep;
    Offer best{none, none, none, {}, none};
    for (U p = id(g.nodes.size()); p--;) {
        const auto& n = g.nodes[p];
        if (n.span == g.root()) { outer[p] = obs.tips[0]; continue; }
        auto [parent, sibling] = cuts[p];
        check(parent > p && parent < g.nodes.size(), "missing accepting exterior");
        outer[p] = join(outer[parent], profiles[sibling]);
        check(join(outer[p], profiles[p]).cost == 629, "incoherent quartet");
        auto move = [&](U a, U b) {
            ++tested;
            auto new_pair = join(profiles[a], profiles[sibling]);
            auto new_parent = join(new_pair, profiles[b]);
            U score = join(new_parent, outer[parent]).cost;
            if (score > 629) return;
            neutral += score == 629;
            improved += score < 629;
            Mask child = mask_of(a);
            for (size_t j = 0; j < child.size(); ++j) child[j] |= mask_of(sibling)[j];
            bool added = !present.contains(child);
            Offer item{p, a, b, child, score};
            if (score < best.score || (score == best.score && added && present.contains(best.child))) best = item;
            unseen += added;
            if (added && found.insert(child).second && keep.size() < cap) keep.push_back(item);
        };
        for (U k = n.start; k < n.stop; ++k) {
            auto [a, b] = g.arcs[k];
            move(a, b);
            move(b, a);
        }
    }
    // A strict witness always survives the cap, even on a previously seen span.
    if (best.score < 629) keep.push_back(best);
    check(tested && best.p != none && !keep.empty(), "no nomination");
    std::ofstream splits(prefix + ".splits.tsv");
    splits << "parent\tleft\tright\n";
    auto emit = [&](Mask a, Mask b, const Mask& parent) {
        if (a > b) std::swap(a, b);
        splits << hex_name(parent) << '\t' << hex_name(a) << '\t' << hex_name(b) << '\n';
    };
    for (const auto& v : keep) {
        auto [parent, sibling] = cuts[v.p];
        emit(mask_of(v.a), mask_of(sibling), v.child);
        emit(v.child, mask_of(v.b), mask_of(parent));
    }
    splits.close();
    check(!splits.fail(), "cannot write nominations");
    std::ofstream proof(prefix + ".clades");
    auto subtree = [&](auto&& recurse, U i) -> void {
        const auto& node = g.nodes[i];
        if (node.start == node.stop) return;
        auto [a, b] = g.arcs[node.start];
        proof << hex_name(mask_of(i)) << '\n';
        recurse(recurse, a);
        recurse(recurse, b);
    };
    auto [parent, sibling] = cuts[best.p];
    subtree(subtree, best.a);
    subtree(subtree, best.b);
    subtree(subtree, sibling);
    proof << hex_name(best.child) << '\n';
    for (U i = parent; cuts[i].x != none; i = cuts[i].x) {
        proof << hex_name(mask_of(i)) << '\n';
        subtree(subtree, cuts[i].y);
    }
    proof.close();
    check(!proof.fail(), "cannot write witness");
    rusage data{};
    getrusage(RUSAGE_SELF, &data);
    std::cout << tested << '\t' << neutral << '\t' << improved << '\t' << unseen << '\t'
              << found.size() << '\t' << keep.size() << '\t' << best.score << '\t'
              << hex_name(best.child) << '\t' << data.ru_maxrss << '\t'
              << std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now() - start).count() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << "NNI audit: " << e.what() << '\n';
    return 1;
}
