// Research-only candidate selection, separate from native repricing.
// Use exact raw states, even though we later seed the split menu with
// a much smaller but split-equivalent context quotient.
#define main archived_search_driver
#include "a19_enrich.cpp"
#undef main
namespace { using Purchase = Rule; }

int main(int argc, char** argv) try {
    check(argc == 7, "expected OBS RAW COUNT PREFIX DRAWS LIMIT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2], N{argv[3]}, &obs, 629, &profiles);
    Search s(g, profiles, obs);
    s.rng.state = 0x20b2b51b67d8461bULL;
    const auto path = string(argv[4]);
    const U draws = std::stoul(argv[5]), limit = std::stoul(argv[6]);
    std::array<std::ofstream, 2> stream;
    for (U i : {0, 1}) {
        stream[i].open(path + (i ? "B.tsv" : "A.tsv"));
        stream[i] << "parent\tleft\tright\n";
    }
    std::ofstream paths(path + "paths.tsv");
    paths << "probe\tparent\tbranch\tsiblings\tA\tAc\tAx\tAy\tAz\tB\tBc\tBx\tBy\tBz"
             "\tprice_a\tprice_b\tprice_joint\tnew_a\tnew_b\n";
    std::set<Purchase> seen;
    std::map<std::array<U,3>,Wide> possible, selected;
    Draw d;
    U taken = 0, trials = 0;
    for (; trials < draws && taken < limit; ++trials) {
        if (!s.generate(d)) continue;
        const auto& ext = s.out[d.root];
        const U a = join(d.left, ext).cost, b = join(d.right, ext).cost, j = join(d.both, ext).cost;
        ++possible[{a,b,j}];
        if (std::min({a,b,j}) < 629) {
            std::ofstream gain(path+"strict.tsv");
            gain << "parent\tleft\tright\n";
            for (auto v : {d.a,d.b}) for (auto rule : s.rules(v)) rule.print(gain);
            check(false, "strict improvement needs repricing");
        }
        // Keep uphill partners. A frozen physical price does not bound
        // another exterior's price after recombination.
        if (a > 630 || b > 630 || j > 630) continue;
        std::array<vector<Purchase>,2> fresh;
        for (U i : {0,1})
            for (auto rule : s.rules(i ? d.b : d.a))
                if (!s.known(rule)) fresh[i].push_back(rule);
        // Neither receiver can rely on another package's new split.
        if (fresh[0].empty() || fresh[1].empty()) continue;
        bool overlap = false;
        for (auto& side : fresh) for (auto& v : side) overlap |= seen.contains(v);
        if (overlap) continue;
        for (U i : {0,1}) for (auto& rule : fresh[i]) {
            check(seen.insert(rule).second, "joint split repeated");
            rule.print(stream[i]);
        }
        ++taken;
        ++selected[{a,b,j}];
        paths << trials << '\t' << d.root << '\t' << d.branch << '\t';
        if (d.spine.empty()) paths << '-';
        for (U i=0; i<d.spine.size(); ++i) paths << (i?",":"") << d.spine[i];
        paths << '\t'; d.a.print(paths); paths << '\t'; d.b.print(paths);
        paths << '\t' << a << '\t' << b << '\t' << j << '\t' << fresh[0].size()
              << '\t' << fresh[1].size() << '\n';
    }
    check(stream[0].flush() && stream[1].flush() && paths.flush(), "proposal write");
    std::ofstream counts(path + "prices.tsv");
    counts << "left\tright\tjoint\teligible\tbought\n";
    for (auto [key,value] : possible)
        counts << key[0] << '\t' << key[1] << '\t' << key[2] << '\t' << value << '\t' << selected[key] << '\n';
    check(bool(counts.flush()), "price write");
    std::cout << "trials\tpackages\tsplits\n" << trials << '\t' << taken << '\t' << seen.size() << '\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
