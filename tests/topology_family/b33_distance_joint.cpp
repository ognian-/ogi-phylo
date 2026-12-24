// Conditional derivatives on both sides of the actual ten substitutions.
// Reuse the B32 counter but supply the selected anchors and candidates
// of each grammar independently.
#define main b32_joint_main
#include "b32_distance_joint.cpp"
#undef main

int main(int argc,char** argv) try {
    check(argc==10,"BASE N FULL N COSTS LEFT RIGHT ANCHORS LABEL");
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
        check(r.inside==old.inside && r.outside==old.outside && old.inside<next.inside,"partial image");
        return next.inside;
    };
    U l=id(std::stoul(argv[6])),r=id(std::stoul(argv[7]));
    string label=argv[9];
    std::map<U,N> anchored,left,right;
    std::ifstream anchors(argv[8]);
    string tag; U i,j;
    while (anchors>>tag>>i>>j) if (tag==label) anchored.emplace(i,target(i,j));
    check(anchors.eof() && anchored.size()==3,"wrong anchor list");
    Counts before(a),after(a);
    before.evaluate(anchored);
    std::ifstream costs(argv[5]);
    string line;
    std::getline(costs,line);
    while (std::getline(costs,line)) {
        const char* c=line.data();
        const char* end=c+line.size();
        U x=number(c,end);
        check(c<end && *c++=='\t',"incomplete row");
        U y=number(c,end);
        bool X=overlap(mask_of(x),mask_of(l));
        bool Y=overlap(mask_of(x),mask_of(r));
        check(X!=Y && a.nodes[x].inside==before.in[x],"unexpected conflict");
        N gain=target(x,y)-before.in[x];
        check((X?left:right).emplace(x,gain).second,"duplicate state");
    }
    check(costs.eof() && !left.empty() && !right.empty(),"empty menu");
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
    std::cerr << "B33 joint: " << e.what() << '\n';
    return 1;
}
