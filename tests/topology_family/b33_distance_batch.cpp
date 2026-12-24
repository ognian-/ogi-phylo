// Simultaneously substitute six mutually crossing states, four aliases
// and three disjoint anchors. Count exterior work for *every* order by
// following all paths to each production, conditional on the priced cut.
#define main b29_distance_chain_main
#include "b29_distance_chain.cpp"
#undef main

namespace {
constexpr U count=13,limit=1u<<count;
const vector<Arc> changes={{14469,59201},{31397,113269},{31503,113332},{31518,113349},
                           {31522,113352},{31491,113325},
                           {21930,62087},{21931,62087},{21932,62087},{21933,62087},
                           {1669,4301},{8797,32389},{31926,326147}};

bool crosses(const Mask& a,const Mask& b) {
    bool left=false,right=false,common=false;
    for (U j=0;j<a.size();++j) {
        common|=bool(a[j]&b[j]);
        left|=bool(a[j]&~b[j]);
        right|=bool(b[j]&~a[j]);
    }
    return left && right && common;
}

void sums(vector<Wide>& f) {
    for (U h=1;h<limit;h<<=1)
        for (U i=0;i<limit;++i) if (i&h) f[i]+=f[i^h];
}

Choices prepare(const Graph& a,const Graph& b,const vector<Arc>& selected) {
    Choices s(a,b,{});
    s.cuts=selected;
    NamedProduct p(a,b); p.intersect();
    auto span=[&](U i)->const Mask& { return a.spans[a.nodes.at(i).span].m; };
    for (U j=0;j<count;++j) {
        auto [x,y]=selected[j];
        const auto& m=span(x);
        check(!s.bit.at(x) && m==b.spans[b.nodes.at(y).span].m,"repeated state or mismatched span");
        for (U k=0;k<j;++k) {
            const auto& n=span(selected[k].x);
            if (j<6) check(crosses(m,n),"noncrossing choices");
            else if (k>=6 && j<10) check(m==n && selected[k].y==y,"not aliases");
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
    check(s.reachable.back()+1==limit,"missing source state");
    // A donor production is imported once whenever at least one of
    // its owners is installed. Sum over the complement for exclusions.
    vector<Wide> charges(limit);
    for (U i=id(b.nodes.size());i--;) if (s.owner[i]) {
        const auto& n=b.nodes[i];
        for (U j=n.start;j<n.stop;++j) {
            auto [l,r]=b.arcs[j];
            s.owner[l]|=s.owner[i]; s.owner[r]|=s.owner[i];
        }
        charges.at(s.owner[i])+=n.stop-n.start;
    }
    sums(charges);
    s.rules.resize(limit);
    for (U i=0;i<limit;++i) s.rules[i]=charges.back()-charges[limit-1-i];
    return s;
}

void orders(const Choices& s,const string& path) {
    const auto& a=s.old;
    std::ofstream out(path);
    out << "set\tindex\tstate\timage\ttips\tbase\tdonors\texterior\tdonor_rules\tjoint\tretired\n";
    for (U j=0;j<count;++j) {
        const U next=1u<<j;
        const auto [x,y]=s.cuts[j];
        vector<U> via(a.nodes.size());
        vector<Wide> removed(limit);
        via.back()=limit;
        U joint=0;
        Wide first=0;
        for (U i=id(a.nodes.size());i--;) if (via[i] && i!=x) {
            if (s.bit[i]) {
                check(via[i]==limit,"nested cut");
                joint|=s.bit[i];
                via[i]=s.bit[i];
            }
            const auto& p=a.nodes[i];
            for (U k=p.start;k<p.stop;++k) {
                auto e=a.arcs[k];
                if (!s.retain(i,e,next)) continue;
                ++first;
                if (!(via[i]&limit)) ++removed[via[i]];
                via[e.x]|=via[i];
                via[e.y]|=via[i];
            }
        }
        sums(removed);
        check(via[x]==limit && first==s.exterior(0,next),"bad first charge");
        for (U set=0;set<limit;++set) if (!(set&next)) {
            Wide base=first-removed[set],donors=s.rules[set&joint];
            // Recompute selected boundary and interior subsets literally.
            U aliases_first=j<6 ? 0x3c0u|(next-1) : j<10 ? (next-1)&~63u : next-1;
            if (set==next-1 || set==aliases_first || set==((limit-1)^next) ||
                set==(0x1555u&~next) || set==(0xaaau&~next)) {
                auto actual=s.walk(set,next,true);
                check(actual.base==base && actual.replaced==(set&joint),"incorrect conditional charge");
            }
            out << set << '\t' << j << '\t' << x << '\t' << y << '\t' << bits(a.spans[a.nodes[x].span].m)
                << '\t' << base << '\t' << donors << '\t' << base+donors << '\t' << s.rules[next]
                << '\t' << joint << '\t' << removed[set] << '\n';
        }
    }
    check(bool(out.flush()),"order table");
}
}

int main(int argc,char** argv) try {
    check(argc==6 || argc==7,"BASE N FULL N DIR [nested|swap|repeat]");
    Graph a,b;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    vector<Arc> selected=changes;
    if (argc==7) {
        string mode=argv[6];
        if (mode=="nested") selected[1]={7106,17620};
        else if (mode=="swap") std::swap(selected[1].y,selected[0].y);
        else if (mode=="repeat") selected[7]=selected[6];
        else check(false,"unknown mutation");
    }
    auto s=prepare(a,b,selected);
    check(argc==6,"accepted damaged batch");
    string dir=argv[5];
    orders(s,dir+"/edges.tsv");
    std::cout << "state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded"
              << "\texterior\tdonor_rules\tprior_imports\tall_imports\tprevious\n";
    N initial=a.total;
    for (U j=0;j<count;++j) {
        auto [x,y]=selected[j];
        const auto& span=a.spans[a.nodes[x].span];
        U next=1u<<j,set=next-1;
        string prefix=dir+"/"+std::to_string(x);
        auto active=s.walk(set,next,true);
        if (j<6) check(!active.replaced,"co-occurring crossing stems");
        if (j>=6 && j<10) check(!(active.replaced&0x3c0),"co-occurring aliases");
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
    std::cerr << "B33 patch: " << e.what() << '\n';
    return 1;
}
