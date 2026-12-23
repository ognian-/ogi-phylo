// Verify the selected named languages against both historical panels.
// This audit does not use support thresholds, rankings or the RF code.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"

namespace {
void load(Graph& g,const char* path,const char* count) {
    g.read(path,N(count));
    check(g.spans.back().end==g.spans.back().first+1,"expected one root");
}
N intersection(const Graph& old,const Graph& selected) {
    Product p(old,selected);
    p.intersect();
    const N& count=p.matches.back().inside;
    check(count<=old.total && count<=selected.total,"intersection overflow");
    N marked;
    for (const auto& pair:p.matches)
        addmul(marked,pair.inside,pair.outside);
    check(marked==593*count,"wrong common marked count");
    return count;
}
// A direct sum over marked compact products gives a second calculation
// of the physical choice counts, independent of the raw binary cache.
void marked(Graph& g,const char* label,std::ostream& out) {
    g.reverse();
    N branch,adjacent,internal;
    for (const auto& p:g.nodes) {
        if (p.start==p.stop) continue;
        const unsigned incoming=p.span!=g.root();
        for (U j=p.start;j<p.stop;++j) {
            auto [a,b]=g.arcs[j];
            const auto &x=g.nodes[a],&y=g.nodes[b];
            unsigned degree=incoming+(x.start!=x.stop)+(y.start!=y.stop);
            N mass=p.outside*x.inside*y.inside;
            internal+=mass;
            if (degree==3) {
                branch+=mass;
                adjacent+=3*mass;
            } else if (degree==2) adjacent+=mass;
        }
    }
    check(internal==296*g.total && adjacent==294*g.total+branch,"compact moment mismatch");
    out<<label<<'\t'<<g.total<<'\t'<<branch<<'\t'<<590*g.total<<'\t'<<8*adjacent
       <<'\t'<<4*(43365*g.total-adjacent)<<'\n';
}
// Compare the previous unrestricted local ranking on the *same*
// wave. These inputs are counted only and receive no radius-three
// certificate from this calculation.
void baseline(const Graph& g,U cap,std::ostream& out) {
    vector<N> inside(g.nodes.size());
    vector<U> end(g.nodes.size());
    vector<Arc> keep;
    vector<bool> live(g.nodes.size());
    vector<std::pair<N,Arc>> ranked;
    N total;
    for (U i=0;i<g.nodes.size();++i) {
        auto& p=g.nodes[i];
        if (p.start==p.stop) inside[i]=1;
        ranked.clear();
        for (U j=p.start;j<p.stop;++j) {
            auto [a,b]=g.arcs[j];
            ranked.emplace_back(inside[a]*inside[b],g.arcs[j]);
        }
        U top=std::min(cap,id(ranked.size()));
        std::partial_sort(ranked.begin(),ranked.begin()+top,ranked.end(),[](auto& a,auto& b){
            return a.first==b.first?a.second<b.second:a.first>b.first;
        });
        for (U j=0;j<top;++j) {
            inside[i]+=ranked[j].first;
            keep.push_back(ranked[j].second);
        }
        end[i]=id(keep.size());
        if (p.span==g.root()) {
            total+=inside[i];
            live[i]=true;
        }
    }
    U states=0,rules=0;
    for (U i=id(live.size());i--;) if (live[i]) {
        ++states;
        for (U j=i?end[i-1]:0;j<end[i];++j) {
            ++rules;
            auto [x,y]=keep[j];
            live[x]=live[y]=true;
        }
    }
    check(total>0 && total<=g.total,"baseline count");
    out<<cap<<'\t'<<states<<'\t'<<rules<<'\t'<<total<<'\n';
}
}
int main(int argc,char** argv) try {
    check(argc>=9 && (argc-6)%3==0,"B22 COUNT B23 COUNT BASELINE NAME SUBSET COUNT ...");
    Graph old,wave;
    load(old,argv[1],argv[2]);
    load(wave,argv[3],argv[4]);
    std::ofstream volumes(string(argv[5])+".marked");
    volumes<<"panel\ttrees\tbranch_vertices\tsingle\tadjacent\tseparated\n";
    marked(old,"B22",volumes);
    marked(wave,"B23",volumes);
    check(bool(volumes.flush()),"could not write compact moments");
    std::ofstream base(argv[5]);
    base<<"capacity\tstates\trules\ttrees\n";
    for (U cap:{3,4,5}) baseline(wave,cap,base);
    check(bool(base.flush()),"could not write baselines");
    std::cout<<"panel\ttrees\tcommon_B23\tcommon_B22\tnew_since_B22\tcommon_largest\n";
    Graph largest;
    load(largest,argv[argc-2],argv[argc-1]);
    for (int i=6;i<argc;i+=3) {
        Graph selected;
        load(selected,argv[i+1],argv[i+2]);
        auto fresh=intersection(wave,selected);
        auto before=intersection(old,selected);
        auto latest=intersection(largest,selected);
        check(fresh==selected.total && fresh<=largest.total,"incomplete subset");
        std::cout<<argv[i]<<'\t'<<fresh<<'\t'<<fresh<<'\t'<<before<<'\t'<<fresh-before<<'\t'<<latest<<'\n';
    }
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"overlap: "<<e.what()<<'\n';
    return 1;
}
