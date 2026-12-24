// In a rooted tree two crossing clades are incompatible. Their active
// slices can therefore be enlarged independently. Containment would
// invalidate this shortcut. Check the relationship on every pair.
#define main b29_distance_chain_main
#include "b29_distance_chain.cpp"
#undef main
namespace {
bool crosses(const Mask& a,const Mask& b) {
    bool left=false,right=false,common=false;
    for (U j=0;j<a.size();++j) {
        common|=bool(a[j]&b[j]);
        left|=bool(a[j]&~b[j]);
        right|=bool(b[j]&~a[j]);
    }
    return left && right && common;
}

Choices portfolio(const Graph& a,const Graph& b,const vector<Arc>& targets) {
    Choices s(a,b,{});
    check(targets.size()>=2 && targets.size()<=12,"batch size");
    s.cuts=targets;
    NamedProduct p(a,b);
    p.intersect();
    for (U j=0;j<targets.size();++j) {
        const auto [x,y]=targets[j];
        const auto& left=a.nodes.at(x);
        const auto& right=b.nodes.at(y);
        const auto& m=a.spans[left.span].m;
        check(!s.bit[x] && !s.owner[y] && m==b.spans[right.span].m,"repeated state or mismatched span");
        for (U k=0;k<j;++k) {
            const auto& prev=a.spans[a.nodes[targets[k].x].span].m;
            if (j+1<targets.size()) check(crosses(prev,m),"noncrossing batch");
            else for (U l=0;l<m.size();++l) check(!(prev[l]&m[l]),"dependent final cut");
        }
        const auto& r=p.matches.at(p.at(x,y));
        check(r.i==x && r.j==y && r.inside==left.inside && r.outside==left.outside &&
              left.inside<right.inside,"unlicensed image");
        s.bit[x]=s.reachable[x]=s.owner[y]=1u<<j;
    }
    for (U i=0;i<a.nodes.size();++i) {
        const auto& n=a.nodes[i];
        for (U j=n.start;j<n.stop;++j) {
            auto [l,r]=a.arcs[j];
            s.reachable[i]|=s.reachable[l]|s.reachable[r];
        }
    }
    const U count=1u<<targets.size();
    check(s.reachable.back()+1==count,"unreachable switch");
    vector<Wide> charges(count);
    for (U i=id(b.nodes.size());i--;) if (s.owner[i]) {
        const auto& n=b.nodes[i];
        for (U j=n.start;j<n.stop;++j) {
            auto [l,r]=b.arcs[j];
            s.owner[l]|=s.owner[i]; s.owner[r]|=s.owner[i];
        }
        charges.at(s.owner[i])+=n.stop-n.start;
    }
    s.rules.resize(count);
    for (U i=1;i<count;++i) for (U j=1;j<count;++j) if (i&j) s.rules[i]+=charges[j];
    return s;
}
}

int main(int argc,char** argv) try {
    check(argc==6 || argc==7,"BASE N FULL N DIR [nested|swap|repeat]");
    Graph a,b;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    vector<Arc> selected={{17068,60803},{19014,61699},{19863,62083},{20620,62419},{20679,62443},
                          {20728,62465},{20291,62275},{20509,62371},{20718,62463},{28502,113226}};
    if (argc==7) {
        string mode=argv[6];
        if (mode=="nested") selected[1]={17062,60802};
        else if (mode=="swap") std::swap(selected[1].y,selected[0].y);
        else if (mode=="repeat") selected[1]=selected[0];
        else check(false,"unknown mutation");
    }
    auto s=portfolio(a,b,selected);
    check(argc==6,"accepted damaged batch");
    string dir=argv[5];
    std::cout << "state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded"
              << "\texterior\tdonor_rules\tprior_imports\tall_imports\n";
    N initial=a.total;
    for (U j=0;j<selected.size();++j) {
        auto [x,y]=selected[j];
        const auto& span=a.spans[a.nodes[x].span];
        U next=1u<<j,set=next-1;
        string prefix=dir+"/"+std::to_string(x);
        auto active=s.walk(set,next,true);
        if (j+1<selected.size()) {
            check(!active.replaced && active.base==s.exterior(0,next),"co-occurring batch states");
        } else check(active.replaced==set,"missing updated exterior");
        N left=s.write(set,next,prefix+"-old.tsv");
        N right=s.write(set|next,next,prefix+"-new.tsv");
        N after=s.write(set|next,0,prefix+"-all.tsv");
        check(initial-left==after-right && after>initial &&
              left*b.nodes[y].inside==right*a.nodes[x].inside,"wrong growth");
        std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.label << '\t'
                  << initial << '\t' << left << '\t' << right << '\t' << after << '\t' << after-initial
                  << '\t' << s.exterior(set,next) << '\t' << s.rules[next] << '\t' << s.rules[set]
                  << '\t' << s.rules[set|next] << std::endl;
        initial=after;
    }
    check(bool(std::cout.flush()),"batch output");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B32 patch: " << e.what() << '\n';
    return 1;
}
