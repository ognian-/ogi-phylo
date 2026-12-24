// Simultaneously rebuild selected antichains. Imported donor nodes are
// shared, even when several distinct old states map to the same image.
// All physical counts are verified by synchronized named products.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"
#include <set>
#include <sstream>

namespace {
Graph substitute(const Graph& a,const Graph& b,const NamedProduct& p,
                 const vector<Arc>& selected,const string& path) {
    vector<U> image(a.nodes.size(),none);
    std::set<U> distinct;
    for (auto [x,y]:selected) {
        const auto& left=a.nodes.at(x);
        const auto& right=b.nodes.at(y);
        check(image[x]==none && a.spans[left.span].m==b.spans[right.span].m,"bad requested image");
        const auto& r=p.matches.at(p.at(x,y));
        check(left.inside==r.inside && left.outside==r.outside &&
              left.inside<right.inside,"unlicensed image");
        image[x]=y;
        distinct.insert(y);
    }
    vector<bool> outer(a.nodes.size()),inner(b.nodes.size());
    outer.back()=true;
    for (U i=id(a.nodes.size());i--;) if (outer[i]) {
        if (image[i]!=none) { inner[image[i]]=true; continue; }
        const auto& q=a.nodes[i];
        for (U k=q.start;k<q.stop;++k) outer[a.arcs[k].x]=outer[a.arcs[k].y]=true;
    }
    for (auto pair:selected) check(outer[pair.x],"removed requested source");
    for (U i=id(b.nodes.size());i--;) if (inner[i]) {
        const auto& q=b.nodes[i];
        for (U k=q.start;k<q.stop;++k) inner[b.arcs[k].x]=inner[b.arcs[k].y]=true;
    }
    vector<std::pair<Mask,Arc>> order;
    for (U i=0;i<outer.size();++i) if (outer[i] && image[i]==none)
        order.push_back({a.spans[a.nodes[i].span].m,{0,i}});
    for (U i=0;i<inner.size();++i) if (inner[i])
        order.push_back({b.spans[b.nodes[i].span].m,{1,i}});
    std::sort(order.begin(),order.end());
    vector<U> old(a.nodes.size(),none),fresh(b.nodes.size(),none);
    vector<N> values;
    std::ofstream out(path);
    out << "state\tmask\tnamed_count\tchildren\n";
    Mask previous{};
    vector<Arc> arcs;
    for (auto& [span,pair]:order) {
        auto [donor,i]=pair;
        auto& g=donor?b:a;
        auto& ids=donor?fresh:old;
        const auto& node=g.nodes[i];
        U n=id(values.size());
        if (span==previous && node.start==node.stop) {
            check(n && donor && bits(span)==1,"bad shared leaf");
            ids[i]=n-1;
            continue;
        }
        previous=span;
        ids[i]=n;
        auto child=[&](U x) { return !donor && image[x]!=none ? fresh[image[x]] : ids[x]; };
        N count=node.start==node.stop;
        arcs.clear();
        for (U k=node.start;k<node.stop;++k) {
            U l=child(g.arcs[k].x),r=child(g.arcs[k].y);
            check(l<r && r<n,"unresolved child");
            addmul(count,values[l],values[r]);
            arcs.push_back({l,r});
        }
        values.push_back(count);
        std::sort(arcs.begin(),arcs.end());
        check(std::adjacent_find(arcs.begin(),arcs.end())==arcs.end(),"two aliases at one parent");
        out << n << '\t' << g.spans[node.span].label << '\t' << count << '\t';
        if (arcs.empty()) out << '-';
        for (size_t j=0;j<arcs.size();++j)
            out << (j?",":"") << arcs[j].x << '/' << arcs[j].y;
        out << '\n';
    }
    check(bool(out.flush()),"projection output");
    Graph h;
    h.read(path,values.back());
    check(named_intersection(h,h)==h.total,"ambiguous proposal");
    check(named_intersection(h,b)==h.total,"outside full donor chart");
    std::cout << selected.size() << '\t' << distinct.size() << '\t'
              << h.nodes.size() << '\t' << h.arcs.size() << '\t' << h.total;
    return h;
}
}

int main(int argc,char** argv) try {
    check(argc==9 || argc==13,"BASE N FULL N PRICED N SELECTED DIR [NINE N FIXED N]");
    bool reopened=argc==13;
    Graph a,b,current;
    a.read(argv[1],N(argv[2])); a.reverse();
    b.read(argv[3],N(argv[4]));
    current.read(argv[5],N(argv[6]));
    std::ifstream input(argv[7]);
    string line,dir=argv[8];
    std::getline(input,line);
    std::map<string,vector<Arc>> panels;
    while (std::getline(input,line)) {
        std::istringstream parser(line);
        string name,part;
        U i,j;
        check(bool(parser>>name>>part>>i>>j),"selection row");
        panels[name].push_back({i,j});
    }
    check(input.eof() && panels.size()==(reopened?2:3),"wrong simultaneous builds");
    NamedProduct p(a,b); p.intersect();
    check(p.matches.back().inside==a.total,"missing base");
    std::cout << "panel\tstates\timages\tnodes\trules\ttrees\tcommon_previous";
    if (reopened) std::cout << "\tcommon_nine\tcommon_fixed";
    std::cout << '\n';
    vector<string> keys={"priced","nine","full"};
    Graph nine,fixed;
    if (reopened) {
        nine.read(argv[9],N(argv[10]));
        fixed.read(argv[11],N(argv[12]));
        keys={"right","reopened"};
    }
    for (const string& key:keys) {
        std::cout << key << '\t';
        Graph h=substitute(a,b,p,panels.at(key),dir+"/"+key+".tsv");
        N common=named_intersection(h,current);
        check(common==current.total && ((common==h.total)==(key=="priced")),"wrong comparison inclusion");
        std::cout << '\t' << common;
        if (reopened) {
            N n=named_intersection(h,nine),f=named_intersection(h,fixed);
            check(n==nine.total && ((n==h.total)==(key=="right")) && n<=f,"wrong reopened overlap");
            std::cout << '\t' << n << '\t' << f;
        }
        std::cout << std::endl;
        current=std::move(h);
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B32 projected union: " << e.what() << '\n';
    return 1;
}
