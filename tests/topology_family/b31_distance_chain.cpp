// Several old states can map to a single licensed interior. Retain
// separate activation bits and price each in its own exterior. A donor
// production remains shared, even when both activations are installed.
#define main b29_distance_chain_main
#include "b29_distance_chain.cpp"
#undef main

namespace {
Choices grants(const Graph& a, const Graph& b, const vector<Arc>& updates) {
    vector<Arc> representatives;
    vector<U> members;
    std::map<U,U> donor;
    for (U j=0; j<updates.size(); ++j) {
        auto [it,first]=donor.emplace(updates[j].y,id(donor.size()));
        if (first) {
            representatives.push_back(updates[j]);
            members.push_back(0);
        }
        members[it->second]|=1u<<j;
    }
    Choices s(a,b,representatives);
    // Verify every duplicate against the synchronized licensed image.
    // The representatives have already checked span compatibility.
    if (representatives.size()!=updates.size()) {
        NamedProduct p(a,b);
        p.intersect();
        for (auto [x,y]:updates) {
            const auto& l=a.nodes.at(x);
            const auto& r=b.nodes.at(y);
            check(a.spans[l.span].m==b.spans[r.span].m,"wrong donor span");
            const auto& pair=p.matches.at(p.at(x,y));
            check(pair.i==x && pair.j==y && l.inside==pair.inside && l.outside==pair.outside
                  && l.inside<r.inside,"partial alias");
        }
    }
    s.cuts=updates;
    std::fill(s.bit.begin(),s.bit.end(),0);
    for (U j=0; j<updates.size(); ++j) {
        U x=updates[j].x;
        check(!s.bit.at(x),"repeated old state");
        s.bit[x]=1u<<j;
    }
    s.reachable=s.bit;
    for (U i=0; i<a.nodes.size(); ++i) {
        const auto& t=a.nodes[i];
        for (U k=t.start; k<t.stop; ++k)
            s.reachable[i]|=s.reachable[a.arcs[k].x]|s.reachable[a.arcs[k].y];
    }
    check(s.reachable.back()+1==(1u<<updates.size()),"missing activation");
    for (auto& mask:s.owner) if (mask) {
        U expanded=0;
        for (U j=0; j<members.size(); ++j)
            if (mask&(1u<<j)) expanded|=members[j];
        mask=expanded;
    }
    auto old=std::move(s.rules);
    s.rules.resize(1u<<updates.size());
    for (U mask=0; mask<s.rules.size(); ++mask) {
        U distinct=0;
        for (U j=0; j<members.size(); ++j)
            if (mask&members[j]) distinct|=1u<<j;
        s.rules[mask]=old.at(distinct);
    }
    return s;
}

// A multiply accepted exterior after an alias would introduce a second
// derivation at the root. Reject it before the new chart can be priced.
N write(const Choices& s,U mask,U selected,const string& path) {
    N total=s.write(mask,selected,path);
    if (!selected) {
        Graph g;
        g.read(path,total);
        check(named_intersection(g,g)==total,"ambiguous patched root");
    }
    return total;
}
}

#ifndef B31_DISTANCE_LIBRARY
int main(int argc, char** argv) try {
    check(argc>=9 && argc<=29 && argc%2==1,"BASE N FULL N DIR MODE STATE TARGET ...");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    a.reverse();
    b.read(argv[3],N(argv[4]));
    vector<Arc> updates;
    for (int j=7; j<argc; j+=2)
        updates.push_back({id(std::stoul(argv[j])),id(std::stoul(argv[j+1]))});
    Choices s=grants(a,b,updates);
    string dir=argv[5], mode=argv[6];
    check(mode=="plan" || mode=="execute" || mode=="final","unknown mode");
    const U count=id(updates.size()), end=(1u<<count)-1;
    if (mode=="final") {
        std::cout << write(s,end,0,dir+"/reverse.tsv") << '\n';
    } else if (mode=="plan") {
        std::cout << "set\tindex\tstate\timage\ttips\tbase\tdonors\texterior\tdonor_rules\n";
        for (U set=0; set<end; ++set) for (U j=0; j<count; ++j) if (!(set&(1u<<j))) {
            auto [x,y]=updates[j];
            auto r=s.walk(set,1u<<j,true);
            std::cout << set << '\t' << j << '\t' << x << '\t' << y << '\t'
                      << bits(a.spans[a.nodes[x].span].m) << '\t' << r.base << '\t'
                      << s.rules[r.replaced] << '\t' << r.base+s.rules[r.replaced] << '\t'
                      << s.rules[1u<<j] << '\n';
        }
    } else {
        N initial=a.total;
        std::cout << "state\timage\ttips\tmask\tbefore\tactive_old\tactive_new\tafter\tadded\texterior\tdonor_rules\n";
        for (U j=0; j<count; ++j) {
            auto [x,y]=updates[j];
            const auto& span=a.spans[a.nodes[x].span];
            U next=1u<<j, set=next-1;
            string prefix=dir+"/"+std::to_string(x);
            N left=write(s,set,next,prefix+"-old.tsv");
            N right=write(s,set|next,next,prefix+"-new.tsv");
            N after=write(s,set|next,0,prefix+"-all.tsv");
            check(after>initial && initial-left==after-right &&
                  left*b.nodes[y].inside==right*a.nodes[x].inside,"wrong growth");
            std::cout << x << '\t' << y << '\t' << bits(span.m) << '\t' << span.label << '\t'
                      << initial << '\t' << left << '\t' << right << '\t' << after << '\t'
                      << after-initial << '\t' << s.exterior(set,next) << '\t' << s.rules[next] << std::endl;
            initial=after;
        }
    }
    check(bool(std::cout.flush()),"chain report");
    return 0;
} catch (const std::exception& e) {
    std::cerr << "B31 patch: " << e.what() << '\n';
    return 1;
}
#endif
