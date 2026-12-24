// Measure the exterior products to be repriced and the named gain if a
// disjoint state were opened before or after the three inherited grafts.
#define main b29_distance_chain_main
#include "b29_distance_chain.cpp"
#undef main

int main(int argc, char** argv) try {
    check(argc==12, "BASE COUNT FULL COUNT MENU (STATE TARGET)x3");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    a.reverse();
    b.read(argv[3],N(argv[4]));
    vector<Arc> cuts;
    for (U i=6; i<12; i+=2) cuts.push_back({id(std::stoul(argv[i])),id(std::stoul(argv[i+1]))});
    Choices s(a,b,cuts);
    // Evaluate the grammar with the full interior volumes at each of
    // the three inherited roots. Reverse differentiation gives exactly
    // the number of named exteriors of each disjoint candidate.
    vector<N> in(a.nodes.size()), out(a.nodes.size());
    Mask occupied{};
    for (auto [x,y]:cuts) {
        const auto& m=a.spans[a.nodes[x].span].m;
        for (U k=0; k<5; ++k) {
            check(!(occupied[k]&m[k]), "overlapping anchors");
            occupied[k]|=m[k];
        }
        in[x]=b.nodes[y].inside;
    }
    for (U i=0; i<a.nodes.size(); ++i) if (!s.bit[i]) {
        const auto& p=a.nodes[i];
        if (p.start==p.stop) in[i]=1;
        for (U j=p.start; j<p.stop; ++j) {
            auto [l,r]=a.arcs[j];
            addmul(in[i],in[l],in[r]);
        }
    }
    out.back()=1;
    for (U i=id(a.nodes.size()); i--;) if (!s.bit[i]) {
        const auto& p=a.nodes[i];
        for (U j=p.start; j<p.stop; ++j) {
            auto [l,r]=a.arcs[j];
            addmul(out[l],out[i],in[r]);
            addmul(out[r],out[i],in[l]);
        }
    }
    s.cuts.push_back({0,0});
    std::ifstream menu(argv[5]);
    std::string line;
    std::getline(menu,line);
    std::cout << "state\timage\ttips\tmultiplicity\tfirst\tlast\tbefore\tafter\tadded_first\tadded_last\tanchor_total\n";
    while (std::getline(menu,line)) {
        const char* p=line.data();
        const char* end=p+line.size();
        U x=number(p,end);
        check(p<end && *p++=='\t', "candidate separator");
        U y=number(p,end);
        const auto& node=a.nodes.at(x);
        const auto& span=a.spans[node.span];
        bool ok=true;
        for (U k=0; k<5; ++k) if (span.m[k]&occupied[k]) ok=false;
        if (!ok) continue;
        check(b.spans[b.nodes.at(y).span].m==span.m && in[x]==node.inside &&
              out[x]>=node.outside && b.nodes[y].inside>in[x], "wrong candidate");
        // Bit 3 marks the cut. Only states above this exact one may
        // transmit that bit, even on a span with several alternatives.
        s.cuts.back()={x,y};
        s.bit[x]=8;
        s.reachable=s.bit;
        for (U i=x+1; i<a.nodes.size(); ++i) {
            const auto& n=a.nodes[i];
            for (U j=n.start; j<n.stop; ++j) {
                auto [l,r]=a.arcs[j];
                if ((s.reachable[l]|s.reachable[r])&8) { s.reachable[i]|=8; break; }
            }
        }
        auto first=s.exterior(0,8), last=s.exterior(7,8);
        s.bit[x]=0;
        N gain=b.nodes[y].inside-in[x];
        std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.end-span.first
                  << '\t' << first << '\t' << last << '\t' << node.outside << '\t' << out[x]
                  << '\t' << gain*node.outside << '\t' << gain*out[x] << '\t' << in.back() << '\n';
    }
    check(menu.eof() && std::cout.flush(), "cost screen");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B29 cost screen: " << e.what() << '\n';
    return 1;
}
