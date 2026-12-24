// One left branch, eight mutually crossing right spans and three anchors.
// The first two grafts are also built directly by the disjoint planner.
#include <set>
#define main b29_chain_main
#include "b29_distance_chain.cpp"
#undef main

namespace {
constexpr U ncuts=12, fullmask=(1<<ncuts)-1;
const vector<Arc> targets={{29645,100004},{33903,113283},{15124,59067},{15440,59163},
                           {15491,59181},{15519,59197},{33952,113301},{34005,113336},
                           {34143,113396},{1739,4301},{9469,32389},{34608,326243}};

bool crosses(const Mask& a,const Mask& b) {
    bool left=false,right=false,common=false;
    for (U j=0;j<a.size();++j) {
        common|=bool(a[j]&b[j]);
        left|=bool(a[j]&~b[j]);
        right|=bool(b[j]&~a[j]);
    }
    return left && right && common;
}

Choices batch(const Graph& a,const Graph& b,const vector<Arc>& selected) {
    Choices s(a,b,{});
    s.cuts=selected;
    NamedProduct p(a,b); p.intersect();
    auto span=[&](U i)->const Mask& { return a.spans[a.nodes.at(i).span].m; };
    for (U j=0;j<ncuts;++j) {
        auto [x,y]=selected[j];
        const auto& m=span(x);
        check(!s.bit.at(x) && m==b.spans[b.nodes.at(y).span].m,"repeated state or mismatched span");
        for (U k=0;k<j;++k) {
            const auto& n=span(selected[k].x);
            if (k>0 && j<9) check(crosses(m,n),"noncrossing right spans");
            else for (U l=0;l<m.size();++l) check(!(m[l]&n[l]),"dependent spans");
        }
        const auto& r=p.matches.at(p.at(x,y));
        check(r.inside==a.nodes[x].inside && r.outside==a.nodes[x].outside &&
              r.inside<b.nodes[y].inside,"unlicensed image");
        s.bit[x]=s.reachable[x]=1u<<j;
        s.owner[y]|=1u<<j;
    }
    for (U i=0;i<a.nodes.size();++i) {
        const auto& n=a.nodes[i];
        for (U j=n.start;j<n.stop;++j) {
            auto [l,r]=a.arcs[j];
            s.reachable[i]|=s.reachable[l]|s.reachable[r];
        }
    }
    check(s.reachable.back()==fullmask,"missing source state");
    // Install each donor production just once even when several owners
    // require it. Sum subsets of owners omitted by the chosen mask.
    vector<Wide> charges(fullmask+1);
    for (U i=id(b.nodes.size());i--;) if (s.owner[i]) {
        const auto& n=b.nodes[i];
        for (U j=n.start;j<n.stop;++j) {
            auto [l,r]=b.arcs[j];
            s.owner[l]|=s.owner[i]; s.owner[r]|=s.owner[i];
        }
        charges.at(s.owner[i])+=n.stop-n.start;
    }
    for (U bit=1;bit<=fullmask;bit<<=1)
        for (U i=0;i<=fullmask;++i) if (i&bit) charges[i]+=charges[i^bit];
    s.rules.resize(fullmask+1);
    for (U i=0;i<=fullmask;++i) s.rules[i]=charges.back()-charges[fullmask^i];
    return s;
}

// Exercise literal reachability on all steps in several orderings,
// including a prefix with some crossing states present.
void probes(const Choices& s,const string& path) {
    std::ofstream out(path);
    out << "set\tindex\tstate\timage\ttips\tbase\tdonors\texterior\tdonor_rules\n";
    for (U j=0;j<ncuts;++j) {
        U b=1u<<j;
        auto [x,y]=s.cuts[j];
        std::set<U> masks{0,b-1,fullmask^b,fullmask^(2*b-1),0x554u&~b,0xaaau&~b};
        for (U k:masks) {
            auto r=s.walk(k,b,true);
            out << k << '\t' << j << '\t' << x << '\t' << y << '\t'
                << bits(s.old.spans[s.old.nodes[x].span].m) << '\t' << r.base << '\t'
                << s.rules[r.replaced] << '\t' << r.base+s.rules[r.replaced] << '\t' << s.rules[b] << '\n';
        }
    }
    check(bool(out.flush()),"probe output");
}
}

int main(int argc,char** argv) try {
    check(argc==6 || argc==7,"BASE N FULL N DIR [nested|swap|repeat]");
    Graph a,b;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    auto selected=targets;
    if (argc==7) {
        string mode=argv[6];
        if (mode=="nested") selected[2]={7772,17620};
        else if (mode=="swap") std::swap(selected[1].y,selected[0].y);
        else if (mode=="repeat") selected[2]=selected[1];
        else check(false,"unknown mutation");
    }
    auto s=batch(a,b,selected);
    check(argc==6,"accepted damaged batch");
    string dir=argv[5];
    probes(s,dir+"/probes.tsv");
    std::cout << "state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded"
              << "\texterior\tdonor_rules\tprior_imports\tall_imports\tprevious\n";
    N initial=a.total;
    for (U j=0;j<ncuts;++j) {
        auto [x,y]=selected[j];
        const auto& span=a.spans[a.nodes[x].span];
        U next=1u<<j,set=next-1;
        string prefix=dir+"/"+std::to_string(x);
        auto active=s.walk(set,next,true);
        if (j>0 && j<9) check((active.replaced&0x1fe)==0,"co-occurring right states");
        N left=s.write(set,next,prefix+"-old.tsv");
        N right=s.write(set|next,next,prefix+"-new.tsv");
        N after=s.write(set|next,0,prefix+"-all.tsv");
        check(initial-left==after-right && after>initial &&
              left*b.nodes[y].inside==right*a.nodes[x].inside,"wrong growth");
        std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.label << '\t'
                  << initial << '\t' << left << '\t' << right << '\t' << after << '\t' << after-initial
                  << '\t' << s.exterior(set,next) << '\t' << s.rules[next] << '\t' << s.rules[set]
                  << '\t' << s.rules[set|next] << '\t' << active.replaced << std::endl;
        initial=after;
    }
    check(bool(std::cout.flush()),"batch output");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B34 batch: " << e.what() << '\n';
    return 1;
}
