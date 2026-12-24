// Retained stem, no interior edits. Keep one actual named tree for
// each response and select one old tree for all disputed columns.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"

namespace {
struct Interior {
    Shell tree;
    vector<U> source;
    Interior(const Graph& g, U cut, const Study& s) : tree(g,s.obs,s.offset,cut,false) {
        for (U i=0; i<g.nodes.size(); ++i)
            if (subset_of(g.spans[g.nodes[i].span].m,s.mask)) source.push_back(i);
        check(source.size()==tree.g.nodes.size() && source.back()==cut, "interior indexing");
        tree.compute(0); // Keep physical states, even where quotient pricing suffices.
    }
    const Offers& offers() const { return tree.s.cells.back().open[0]; }
    const Response& response(const Item& p) const { return tree.s.bank.profiles[p.key[0]]; }
    void descend(U i, const Item& target, vector<U>& ids) {
        const auto& g=tree.g;
        const auto& p=g.nodes[i];
        if (p.start!=p.stop) {
            for (U j=p.start; j<p.stop; ++j) {
                auto [x,y]=g.arcs[j];
                for (auto& a:tree.s.cells[x].open[0]) for (auto& b:tree.s.cells[y].open[0]) {
                    auto v=tree.s.bank.combine(a.key[0],b.key[0]);
                    if (v.label!=target.key[0] || a.cost+b.cost+v.cost!=target.cost) continue;
                    descend(x,a,ids);
                    descend(y,b,ids);
                    ids.push_back(source[i]);
                    return;
                }
            }
            check(false, "no physical donor");
        }
        check(!target.cost && tree.tips[i]!=none, "bad donor tip");
        ids.push_back(source[i]);
    }
    string witness(const Item& p) {
        vector<U> ids;
        descend(id(source.size()-1),p,ids);
        std::ostringstream os;
        for (U i:ids) os << (os.tellp() ? "," : "") << i;
        return os.str();
    }
};
}

int main(int argc, char** argv) try {
    check(argc==7, "OBS MASK OLD COUNT NEW COUNT");
    Graph a,b;
    a.read(argv[3],N(argv[4])); a.reverse();
    b.read(argv[5],N(argv[6])); b.reverse();
    Projected s(argv[1],mask(argv[2]));
    U x=compulsory(a,s.mask), y=compulsory(b,s.mask);
    same_exterior(a,b,s.mask,x,y);
    Interior old(a,x,s), fresh(b,y,s);
    Shell out(a,s.obs,s.offset,x,true);
    collapse(out);
    Projection domain(out);
    std::cout << "candidate\tcost\tdonor\tprice\tliteral\tpenalty\tdomains\tnew_tree\told_tree\n";
    for (U i=0; i<fresh.offers().size(); ++i) {
        const auto& p=fresh.offers()[i];
        const auto& P=fresh.response(p);
        bool covered=false;
        for (U exact : {1u,0u}) {
            for (U j=0; j<old.offers().size(); ++j) {
                const auto& q=old.offers()[j];
                const auto& Q=old.response(q);
                if (q.cost>p.cost || U(P==Q)!=exact) continue;
                U penalty=0;
                std::ostringstream terms;
                for (U t=0; t<s.obs.width && q.cost+penalty<=p.cost; ++t) {
                    const U v=digit(P,t), w=digit(Q,t);
                    if (!(v & ~w)) continue;
                    const U masks=domain.projected(t);
                    terms << (terms.tellp() ? "," : "") << t << "=" << masks;
                    for (U m=masks; m; m&=m-1) {
                        U e=std::countr_zero(m);
                        if ((v&e) && !(w&e)) { ++penalty; break; }
                    }
                }
                if (q.cost+penalty>p.cost) continue;
                std::cout << i << '\t' << p.cost << '\t' << j << '\t' << q.cost << '\t' << exact
                          << '\t' << penalty << '\t' << (terms.tellp() ? terms.str() : "-")
                          << '\t' << fresh.witness(p) << '\t' << old.witness(q) << '\n';
                covered=true;
                break;
            }
            if (covered) break;
        }
        check(covered, "no joint donor");
    }
    check(bool(std::cout.flush()), "write donors");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B28 actual donors: " << e.what() << '\n';
    return 1;
}
