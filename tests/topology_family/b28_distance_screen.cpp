// Screen disjoint grafts by all *actual* sibling/upper pairs at their
// stems. This pass only selects cuts. The proof repeats the floor using
// the rerooted active grammar before any contraction price is reused.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"

int main(int argc, char** argv) try {
    check(argc == 7, "OBS BASE COUNT PRIOR_MASK CANDIDATES LIMIT");
    Graph g;
    g.read(argv[2], N(argv[3]));
    const Mask prior = mask(argv[4]);
    const U limit = id(std::stoul(argv[6]));
    Observations obs(argv[1]);
    U offset = private_bases(obs);
    check(offset == 149, "private change count");
    Search search(g, obs, 0, 629, offset);
    search.select();
    search.originals();
    std::ifstream input(argv[5]);
    std::string line;
    std::getline(input, line);
    std::cout << "state\ttips\tpairs\tlow\tmiss\n";
    while (std::getline(input, line)) {
        U i = id(std::stoul(line));
        const auto& span = g.spans[g.nodes.at(i).span];
        const U n = bits(span.m);
        if (n > limit || span.end != span.first+1 || !disjoint(span.m, prior)) continue;
        Projected s(argv[1], span.m);
        U low = 629, miss = 0;
        const auto& pairs = search.cells[i].pair;
        check(!pairs.empty(), "missing sibling or upper context");
        for (auto [x, y, cost] : pairs) {
            auto k = s.translate(search.bank, meld(single(x), single(y)));
            U floor = s.strong(s.bank.absorb(k), cost) + offset;
            low = std::min(low, floor);
            miss += floor < 629;
        }
        std::cout << i << '\t' << n << '\t' << pairs.size() << '\t' << low << '\t' << miss << '\n';
    }
    check(input.eof() && std::cout.flush(), "screen output");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B28 disjoint screen: " << e.what() << '\n';
    return 1;
}
