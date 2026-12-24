// Audit each named intervention including every incoming parent arc.
// Only the separate complete-grammar intersections are used to measure
// coverage. The restricted intersections check conditional licensing.
#define main b24_distance_main
#include "b24_distance_overlap.cpp"
#undef main
#include "b29_distance_product.hpp"

namespace {
void subset(const Graph& a,const Graph& b) {
    check(named_intersection(a,b)==a.total,"missing inclusion");
}
void unique(const Graph& a) {
    check(named_intersection(a,a)==a.total,"ambiguous grammar");
}
U cut(Graph& g,const Mask& target) {
    // The alias comparison reuses the already marked active charts.
    if (!g.spans.back().support) g.reverse();
    for (const auto& s:g.spans) if (s.m==target) {
        check(s.first+1==s.end && s.support==g.total,"optional selected cut");
        return s.first;
    }
    throw std::runtime_error("missing cut");
}

using Counts=std::map<Arc,N>;
Counts incoming(const Graph& a,U x) {
    Counts ret;
    for (U i=x+1;i<a.nodes.size();++i) {
        const auto& p=a.nodes[i];
        for (U j=p.start;j<p.stop;++j) {
            auto [l,r]=a.arcs[j];
            if (l!=x && r!=x) continue;
            U s=l==x?r:l;
            check(ret.emplace(Arc{i,s},p.outside*a.nodes[s].inside).second,"duplicate parent");
        }
    }
    return ret;
}

// The original grammar must be included in the replacement. For an
// intervention only the inside can grow. When replaying B32 probes on
// updated exteriors both directions may grow.
void compare(Graph& a,Graph& b,const Mask& m,U step,U mode,std::ostream& out) {
    U x=cut(a,m),y=cut(b,m);
    NamedProduct p(a,b); p.intersect();
    U here=p.at(x,y);
    N inside=p.matches[here].inside,contexts=p.matches[here].outside;
    check(p.matches.back().inside==a.total && inside==a.nodes[x].inside &&
          contexts==a.nodes[x].outside && inside*contexts==a.total,"partial active inclusion");
    auto& node=b.nodes[y];
    check((mode==0?contexts==node.outside:contexts<node.outside) &&
          (mode==1?inside==node.inside:inside<node.inside),"incorrect changed side");
    N marked;
    for (const auto& t:p.matches) addmul(marked,t.inside,t.outside);
    check(marked==593*a.total,"incomplete common vertices");
    Counts old,fresh;
    std::map<U,U> parents,spans;
    U matched=0;
    for (auto [i,l,r]:p.edges) {
        if (l!=here && r!=here) continue;
        const auto &parent=p.matches[i], &other=p.matches[l==here?r:l];
        if (!parent.outside) continue;
        N count=parent.outside*other.inside;
        old[{parent.i,other.i}]+=count;
        fresh[{parent.j,other.j}]+=count;
        ++parents[parent.i]; ++spans[a.nodes[parent.i].span]; ++matched;
    }
    Counts actual=incoming(b,y);
    check(old==incoming(a,x),"incomplete old contexts");
    for (const auto& [key,v]:fresh) check(v<=actual.at(key),"missing parent");
    if (mode==0) check(fresh==actual,"changed parent cell");
    out << step << '\t' << mode << '\t' << bits(m) << '\t' << spans.size() << '\t' << parents.size()
        << '\t' << old.size() << '\t' << actual.size() << '\t' << matched << '\t' << contexts << '\t'
        << node.outside << '\t' << inside << '\t' << node.inside << '\t' << a.total << '\t' << b.total << '\n';
}
}

int main(int argc,char** argv) try {
    constexpr int start=21,aliases=start+13*7,history=aliases+4*4;
    const string names[]={"A","B","H","R","X","W","Z","P","N","M","D31","D","E","fixed","nine","G"};
    check(argc==history+2*int(std::size(names)),
          "MARK HISTORY PARENTS ALIASES (B31 B32 K D E FIXED NINE G) (MASK OLD NEW ALL)x13 (PROBES)x4 HISTORY");
    Graph old,full,base,prior,reopened,fixed,nine,final;
    load(old,argv[5],argv[6]); load(full,argv[7],argv[8]); load(base,argv[9],argv[10]);
    load(prior,argv[11],argv[12]); load(reopened,argv[13],argv[14]); load(fixed,argv[15],argv[16]);
    load(nine,argv[17],argv[18]); load(final,argv[19],argv[20]);
    std::ofstream mark(argv[1]);
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B32",mark);
    check(bool(mark.flush()),"marked rows");
    unique(base); unique(prior); unique(reopened); unique(final);
    subset(base,prior); subset(prior,nine); subset(nine,reopened); subset(nine,fixed);
    subset(reopened,final); subset(final,full);
    check(named_intersection(old,final)==reopened.total,"old intersection grew beyond projection");
    std::ofstream parents(argv[3]),peers(argv[4]);
    parents << "step\tmode\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
            << "\texteriors\tupdated\tinside\tfull\tbefore\tafter\n";
    peers << "left\tright\told_old\tnew_new\told_new\tnew_old\n";
    std::cout << "step\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B31\tcommon_D\tcommon_E"
              << "\tcommon_fixed\tcommon_nine\tadded_B31\tadded_since_B31\tadded_D\tadded_union\n";
    Graph current;
    vector<Graph> originals(4),expanded(4);
    N seen=base.total,known=base.total;
    for (int k=start;k<aliases;k+=7) {
        U step=(k-start)/7;
        auto m=mask(argv[k]);
        const Graph& prev=k==start?base:current;
        Graph a,b,next;
        load(a,argv[k+1],argv[k+2]);
        load(b,argv[k+3],argv[k+4]);
        load(next,argv[k+5],argv[k+6]);
        unique(a); unique(b); unique(next);
        subset(a,prev);
        compare(a,b,m,step,0,parents);
        check(named_intersection(prev,b)==a.total,"wrong active intersection");
        subset(prev,next); subset(b,next); subset(next,final);
        N added=b.total-a.total;
        check(added>0 && next.total==prev.total+added,"wrong union");
        N shared=named_intersection(old,next),covered=named_intersection(prior,next);
        N common=named_intersection(reopened,next),earlier=named_intersection(fixed,next);
        N before=named_intersection(nine,next);
        check(shared==common && shared>=seen && covered>=known && covered-known<=shared-seen
              && shared-seen<=added && covered<=before && before<=earlier && earlier<=common,
              "wrong cumulative overlap");
        check(named_intersection(prior,b)-named_intersection(prior,a)==covered-known,
              "conditional and global growth disagree");
        std::cout << step << '\t' << prev.total << '\t' << a.total << '\t' << b.total << '\t'
                  << next.total << '\t' << added << '\t' << shared << '\t' << covered << '\t' << common
                  << '\t' << earlier << '\t' << before << '\t' << shared-seen << '\t' << added+seen-shared
                  << '\t' << covered-known << '\t' << added+known-covered << std::endl;
        seen=shared; known=covered;
        current=std::move(next);
        if (step>=6 && step<10) {
            U h=step-6,idx=aliases+4*h;
            Graph x,y;
            load(x,argv[idx],argv[idx+1]); load(y,argv[idx+2],argv[idx+3]);
            unique(x); unique(y);
            compare(x,a,m,step,1,parents);
            compare(y,b,m,step,2,parents);
            for (U j=0;j<h;++j) {
                N aa=named_intersection(originals[j],a),bb=named_intersection(expanded[j],b);
                N ab=named_intersection(originals[j],b),ba=named_intersection(expanded[j],a);
                check(aa+bb+ab+ba==0,"alias overlap");
                peers << j+6 << '\t' << step << '\t' << aa << '\t' << bb << '\t' << ab << '\t' << ba << '\n';
            }
            originals[h]=std::move(a); expanded[h]=std::move(b);
        }
    }
    check(known==prior.total && seen==reopened.total && current.total==final.total,"lost family");
    std::ofstream out(argv[2]);
    out << "panel\ttrees\tcommon_final\tcommon_B32\tcommon_B31\tcommon_D\n";
    const N r(argv[history+7]);
    for (U i=0;i<std::size(names);++i) {
        Graph panel;
        load(panel,argv[history+2*i],argv[history+2*i+1]);
        N common=named_intersection(panel,final),covered=named_intersection(panel,full);
        N previous=named_intersection(panel,old),d=named_intersection(panel,prior);
        N expected=i<2?N(0):i==2?r:i==13?named_intersection(fixed,reopened):panel.total;
        check(covered==panel.total && common==expected,"incorrect historical intersection");
        out << names[i] << '\t' << panel.total << '\t' << common << '\t' << covered
            << '\t' << previous << '\t' << d << std::endl;
    }
    check(parents.flush() && peers.flush() && out.flush() && std::cout.flush(),"overlap receipts");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B33 named overlap: " << e.what() << '\n';
    return 1;
}
