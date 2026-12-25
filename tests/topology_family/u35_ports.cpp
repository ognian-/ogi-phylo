// Expose the exact production gate on a complete attachment boundary.
#define U35_LIBRARY
#include "u35_native.cpp"

int main() {
    unsigned n,w;
    while (std::cin>>n>>w) {
        if (n<4 || n>7 || !w || w>32) throw std::runtime_error("scope");
        Rows rows(n);
        for (auto &row:rows) for (unsigned j=0;j<w;++j) {
            unsigned v;
            if (!(std::cin>>v) || !v || v>15) throw std::runtime_error("missing observation");
            row.push_back(v);
        }
        Gate gate(rows,1,"");
        const auto &packed=gate.pairs_for(gate.full);
        // Only a disjoint mismatch suppresses a charge. Probe all masks
        // on either member while holding the other sites fully flexible.
        Word probes=0;
        for (auto e:packed) for (unsigned which:{0,1}) for (Word v=1;v<16;++v) {
            unsigned j=which ? e.j : e.i;
            std::array<Word,2> p{~Word{},~Word{}};
            p[j/16]^=(15^v)<<(4*(j%16));
            int room=int(packed.size())-!(v&(which ? e.cj : e.ci));
            if (!gate.admissible(gate.full,p,room) || gate.admissible(gate.full,p,room-1))
                throw std::runtime_error("attachment debit");
            ++probes;
        }
        std::cout << packed.size() << ' ' << probes;
        for (auto e:packed) std::cout << ' ' << e.i << ' ' << e.j << ' ' << e.ci << ' ' << e.cj;
        std::cout << '\n';
    }
    if (!std::cin.eof()) return 1;
}
