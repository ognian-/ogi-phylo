// For each right-hand offer, differentiate the anchored count before
// and after the change. A left derivative is its exact exterior volume.
// The difference is divisible by the added right interior volume.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"

namespace {
bool overlap(const Mask& a,const Mask& b) {
    for (U j=0;j<a.size();++j) if (a[j]&b[j]) return true;
    return false;
}

struct Counts {
    const Graph& base;
    vector<N> in,out;
    explicit Counts(const Graph& x):base(x),in(x.nodes.size()),out(x.nodes.size()) {}

    void evaluate(const std::map<U,N>& replacements) {
        for (U i=0;i<base.nodes.size();++i) {
            const auto& n=base.nodes[i];
            auto p=replacements.find(i);
            if (p!=replacements.end()) in[i]=p->second;
            else {
                in[i]=n.start==n.stop;
                for (U j=n.start;j<n.stop;++j) {
                    auto [l,r]=base.arcs[j];
                    addmul(in[i],in[l],in[r]);
                }
            }
            check(in[i]>=n.inside,"reduced interior");
        }
        std::fill(out.begin(),out.end(),0);
        out.back()=1;
        for (U i=id(base.nodes.size());i--;) if (!replacements.contains(i)) {
            const auto& n=base.nodes[i];
            for (U j=n.start;j<n.stop;++j) {
                auto [l,r]=base.arcs[j];
                addmul(out[l],out[i],in[r]);
                addmul(out[r],out[i],in[l]);
            }
        }
        N marked;
        for (auto& [i,value]:replacements) {
            check(in[i]==value && out[i]>0,"unused replacement");
            addmul(marked,in[i],out[i]);
        }
        check(marked<=in.back()*replacements.size(),"incorrect marked volume");
    }
};
}

int main(int argc,char** argv) try {
    check(argc==6,"BASE N FULL N COSTS");
    Graph a,b;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    NamedProduct p(a,b); p.intersect();
    check(p.matches.back().inside==a.total,"missing base");
    auto mask_of=[&a](U i)->const Mask& { return a.spans[a.nodes.at(i).span].m; };
    auto target=[&](U x,U y) {
        const auto& old=a.nodes.at(x);
        const auto& next=b.nodes.at(y);
        check(mask_of(x)==b.spans[next.span].m,"wrong donor");
        const auto& r=p.matches.at(p.at(x,y));
        check(r.inside==old.inside && r.outside==old.outside && old.inside<next.inside,"incomplete donor");
        return next.inside;
    };
    std::map<U,N> anchored={{1600,target(1600,4301)},{8130,target(8130,32389)},{28935,target(28935,326032)}};
    Counts before(a),after(a);
    before.evaluate(anchored);
    std::map<U,N> left,right;
    std::ifstream costs(argv[5]);
    std::string line;
    std::getline(costs,line);
    while (std::getline(costs,line)) {
        const char* c=line.data();
        const char* end=c+line.size();
        U x=number(c,end);
        check(c<end && *c++=='\t',"incomplete row");
        U y=number(c,end);
        bool l=overlap(mask_of(x),mask_of(17068));
        bool r=overlap(mask_of(x),mask_of(28502));
        check(l!=r && a.nodes[x].inside==before.in[x],"unexpected conflict");
        N gain=target(x,y)-before.in[x];
        check((l?left:right).emplace(x,gain).second,"duplicate state");
    }
    check(costs.eof() && left.size()==1757 && right.size()==26,"incomplete menu");
    std::cout << "left\tright\tcontexts\tinteraction\n";
    for (auto& [y,dy]:right) {
        anchored[y]=before.in[y]+dy;
        after.evaluate(anchored);
        check(before.in.back()+before.out[y]*dy==after.in.back(),"wrong conditional base");
        for (auto& [x,dx]:left) {
            check(!overlap(mask_of(x),mask_of(y)) && before.in[x]==after.in[x],"cross-cut dependence");
            N gain=after.out[x]-before.out[x];
            N visits=gain/dy;
            check(visits>=0 && visits*dy==gain && visits*before.in[y]<=before.out[x]
                  && visits*before.in[x]<=before.out[y],"invalid joint context");
            std::cout << x << '\t' << y << '\t' << visits << '\t' << dx*gain << '\n';
        }
        anchored.erase(y);
    }
    check(bool(std::cout.flush()),"joint output");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B32 joint: " << e.what() << '\n';
    return 1;
}
