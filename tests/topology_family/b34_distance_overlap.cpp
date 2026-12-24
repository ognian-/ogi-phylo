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
    // The context comparison reuses the already marked active charts.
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
// intervention only the inside can grow. When replaying B33 probes on
// updated exteriors both directions may grow.
void compare(Graph& a,Graph& b,const Mask& m,U step,U mode,const string& relation,std::ostream& out) {
    U x=cut(a,m),y=cut(b,m);
    NamedProduct p(a,b); p.intersect();
    U here=p.at(x,y);
    N inside=p.matches[here].inside,contexts=p.matches[here].outside;
    check(p.matches.back().inside==a.total && inside==a.nodes[x].inside &&
          contexts==a.nodes[x].outside && inside*contexts==a.total,"partial active inclusion");
    auto& node=b.nodes[y];
    check((mode==0?contexts==node.outside:contexts<=node.outside) &&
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
    out << step << '\t' << relation << '\t' << mode << '\t' << bits(m) << '\t' << spans.size() << '\t' << parents.size()
        << '\t' << old.size() << '\t' << actual.size() << '\t' << matched << '\t' << contexts << '\t'
        << node.outside << '\t' << inside << '\t' << node.inside << '\t' << a.total << '\t' << b.total << '\n';
}
}

int main(int argc,char** argv) try {
    constexpr int start=18,probes=start+17*7,history=probes+14;
    const string names[]={"A","B","H","R","X","W","Z","P","N","M","D31","D32","D33",
                           "pair33","small33","mapped33","V33","K33","pair","batch"};
    check(argc==history+2*int(std::size(names)),
          "OUTPUT (B32 B33 V D E L A G) (MASK OLD NEW ALL)x17 PROBES HISTORY");
    string dir=argv[1];
    Graph old,full,base,prior,predicted,expanded,pair,final;
    load(old,argv[2],argv[3]); load(full,argv[4],argv[5]); load(base,argv[6],argv[7]);
    load(prior,argv[8],argv[9]); load(predicted,argv[10],argv[11]); load(expanded,argv[12],argv[13]);
    load(pair,argv[14],argv[15]); load(final,argv[16],argv[17]);
    std::ofstream mark(dir+"/marked.tsv");
    mark << "panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(full,"B33",mark);
    check(bool(mark.flush()),"marked rows");
    unique(base); unique(prior); unique(predicted); unique(expanded); unique(pair); unique(final);
    subset(base,prior); subset(prior,predicted); subset(predicted,expanded); subset(expanded,final);
    subset(predicted,pair); subset(pair,final); subset(final,full);
    check(named_intersection(old,pair)==predicted.total && named_intersection(old,final)==expanded.total,
          "incorrect old restriction");
    std::ofstream parents(dir+"/parents.tsv"),orders(dir+"/first.tsv");
    parents << "step\trelation\tmode\ttips\tparent_spans\tparent_states\told_products\tnew_products\tmatched_products"
            << "\texteriors\tupdated\tinside\tfull\tbefore\tafter\n";
    std::cout << "step\tbranch\tbefore\tactive_old\tactive_new\tafter\tadded\tcommon_B32\tcommon_D"
              << "\tcommon_E\tcommon_L\tcommon_pair\tadded_B32\tadded_since_B32\tadded_D\tadded_union\n";
    Graph current;
    N seen,known;
    for (U j=0;j<17;++j) {
        const int k=start+int(j)*7;
        auto m=mask(argv[k]);
        bool reset=j==0 || j==5;
        if (reset) seen=known=base.total;
        const Graph& prev=reset?base:current;
        Graph a,b,next;
        load(a,argv[k+1],argv[k+2]);
        load(b,argv[k+3],argv[k+4]);
        load(next,argv[k+5],argv[k+6]);
        unique(a); unique(b); unique(next);
        subset(a,prev);
        compare(a,b,m,j,0,"installed",parents);
        check(named_intersection(prev,b)==a.total,"incorrect active intersection");
        subset(prev,next); subset(b,next); subset(next,final);
        N added=b.total-a.total;
        check(added>0 && next.total==prev.total+added,"wrong union");
        N shared=named_intersection(old,next),covered=named_intersection(prior,next);
        N early=named_intersection(predicted,next),batch=named_intersection(expanded,next);
        N common=named_intersection(pair,next);
        check(shared==batch && shared>=seen && covered>=known && covered-known<=shared-seen
              && shared-seen<=added && covered<=early && early<=common && early<=batch,
              "wrong cumulative overlap");
        check(named_intersection(prior,b)-named_intersection(prior,a)==covered-known,
              "conditional and global growth disagree");
        std::cout << j << '\t' << (j<5?"pair":"batch") << '\t' << prev.total << '\t' << a.total << '\t'
                  << b.total << '\t' << next.total << '\t' << added << '\t' << shared << '\t'
                  << covered << '\t' << early << '\t' << batch << '\t' << common << '\t' << shared-seen
                  << '\t' << added+seen-shared << '\t' << covered-known << '\t' << added+known-covered << std::endl;
        seen=shared; known=covered;
        if (j==4) check(known==prior.total && seen==predicted.total && next.total==pair.total,"lost pair family");
        current=std::move(next);

        auto compared=[&](U source,U mode,const string& label,Graph& live) {
            Graph probe;
            load(probe,argv[source],argv[source+1]); unique(probe);
            compare(probe,live,m,j,mode,label,parents);
        };
        if (j==5) compared(probes,0,"B33_donor",b);
        if (j==1 || j==6 || j>=14) {
            U peer=j==1?5:j==6?0:j-12;
            U offset=start+7*peer;
            compared(offset+1,1,"other_old",a);
            compared(offset+3,1,"other_new",b);
        }
        if (j>=2 && j<5) {
            U offset=probes+2+4*(j-2);
            compared(offset,1,"B33_old",a);
            compared(offset+2,2,"B33_new",b);
        }
    }
    check(known==prior.total && seen==expanded.total && current.total==final.total,"lost batch family");
    {
        Graph right,left,both;
        load(right,argv[start+5],argv[start+6]);
        load(left,argv[start+40],argv[start+41]);
        load(both,argv[start+12],argv[start+13]);
        N common=named_intersection(left,right);
        N joined=left.total+right.total-common;
        check(common==base.total && joined<both.total,"incorrect one-change union");
        orders << "left\tright\tcommon\tcombined\tboth\tinteraction\n"
               << left.total << '\t' << right.total << '\t' << common << '\t' << joined << '\t'
               << both.total << '\t' << both.total-joined << '\n';
    }
    std::ofstream out(dir+"/history.tsv");
    out << "panel\ttrees\tcommon_final\tcommon_pair\tcommon_B33\tcommon_B32\tcommon_D\n";
    for (U i=0;i<std::size(names);++i) {
        Graph panel;
        load(panel,argv[history+2*i],argv[history+2*i+1]);
        N common=named_intersection(panel,final),covered=named_intersection(panel,full);
        N anchored=named_intersection(panel,pair);
        N previous=named_intersection(panel,old),d=named_intersection(panel,prior);
        check(covered==panel.total && d<=anchored && anchored<=common,"incorrect historical intersection");
        out << names[i] << '\t' << panel.total << '\t' << common << '\t' << anchored << '\t'
            << covered << '\t' << previous << '\t' << d << std::endl;
    }
    check(parents.flush() && orders.flush() && out.flush() && std::cout.flush(),"overlap receipts");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B34 named overlap: " << e.what() << '\n';
    return 1;
}
