// Append to the eight licensed choices. The first is independent,
// the next four major choices pairwise cross and the three anchors
// are disjoint from all other cuts.
}

int main(int argc,char** argv) try {
    check(argc==6,"BASE COUNT GRAMMAR COUNT OUTPUT");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    a.reverse();
    b.read(argv[3],N(argv[4]));
    auto s=batch(a,b,targets);
    constexpr U extra=1u<<4, prior=fullmask^extra;
    static_assert(ncuts==8);
    string dir=argv[5],prefix=dir+"/25392";
    auto [x,y]=targets[4];
    check(x==25392,"changed alternative");
    auto &m=a.spans[a.nodes.at(x).span];
    auto active=s.walk(prior,extra,true);
    check(!(active.replaced&0xe),"possible crossing choice");
    N before=s.write(prior,0,dir+"/control.tsv");
    N old=s.write(prior,extra,prefix+"-old.tsv");
    N fresh=s.write(fullmask,extra,prefix+"-new.tsv");
    N after=s.write(fullmask,0,prefix+"-all.tsv");
    N common=s.write(prior^1,0,dir+"/common.tsv");
    N major=s.write(fullmask^1,0,dir+"/major.tsv");
    N base=s.write(31,0,dir+"/prefix.tsv");
    check(before-old==after-fresh && fresh>old && old*b.nodes[y].inside==fresh*a.nodes[x].inside,
          "inconsistent increment");
    check(common<before && common<major && major<after && before+major-common<=after,
          "unpriced support");
    std::cout<<"state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded\texterior"
                "\tdonor_rules\tprevious\tcommon\tmajor\tprefix\n"
             <<x<<'\t'<<y<<'\t'<<bits(m.m)<<'\t'<<m.label<<'\t'<<before<<'\t'<<old<<'\t'
             <<fresh<<'\t'<<after<<'\t'<<after-before<<'\t'<<s.exterior(prior,extra)<<'\t'
             <<s.rules[extra]<<'\t'<<active.replaced<<'\t'<<common<<'\t'<<major<<'\t'<<base<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"B38 alternative "<<e.what()<<'\n';
    return 1;
}
