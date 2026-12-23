// B21 refinement in memory, feeding B20's unchanged exterior and receiver
// audit. The compact child IDs and named counts are checked before lifting.
#include "b20_distance_site.hpp"
#define main b20_distance_main
#include "b20_distance.cpp"
#undef main

namespace {
struct Expanded {
    Graph g;
    vector<Response> profiles;
    vector<Arc> runs;
    const Observations& obs;
    U peak{};
    explicit Expanded(const Observations& observations):obs(observations){}
    void build(const string& path,const N& count,const string& folder) {
        Graph c;
        c.read(path,count);
        runs.reserve(c.nodes.size());
        profiles.reserve(10*c.nodes.size());
        g.nodes.reserve(10*c.nodes.size());
        g.arcs.reserve(std::min<size_t>(none-1,32*c.arcs.size()));
        for(const auto& s:c.spans) {
            U first=id(g.nodes.size());
            g.spans.push_back({s.m,s.label,first,first,{}});
            // Deterministic production in the compact graph. Equal child
            // pairs cannot be routed to two different states of one span.
            if(s.end>s.first+1) {
                vector<Arc> used;
                for(U i=s.first;i<s.end;++i) {
                    auto& row=c.nodes[i];
                    used.insert(used.end(),c.arcs.begin()+row.start,c.arcs.begin()+row.stop);
                }
                std::sort(used.begin(),used.end());
                check(std::adjacent_find(used.begin(),used.end())==used.end(),"ambiguous compact transition");
            }
            for(U i=s.first;i<s.end;++i) {
                const auto& row=c.nodes[i];
                U start=id(profiles.size());
                vector<vector<Arc>> parts;
                if(row.start==row.stop) {
                    profiles.push_back(obs.tips.at(singleton(s.m)+1));
                    parts.emplace_back();
                }
                for(U j=row.start;j<row.stop;++j) {
                    auto [x,y]=c.arcs[j];
                    check(x<runs.size()&&y<runs.size(),"child order");
                    for(U a=runs[x].x;a<runs[x].y;++a)for(U b=runs[y].x;b<runs[y].y;++b) {
                        auto v=join(profiles[a],profiles[b]);
                        U k=start;
                        while(k<profiles.size()&&!(profiles[k]==v))++k;
                        if(k==profiles.size()) {
                            for(U h=first;h<start;++h)check(!(profiles[h]==v),"split raw state");
                            profiles.push_back(v);
                            parts.emplace_back();
                        }
                        parts[k-start].push_back({a,b});
                    }
                }
                N total;
                for(U k=start;k<profiles.size();++k) {
                    auto& arcs=parts[k-start];
                    std::sort(arcs.begin(),arcs.end());
                    check(std::adjacent_find(arcs.begin(),arcs.end())==arcs.end(),"duplicate raw transition");
                    N value=arcs.empty()?1:0;
                    for(auto [a,b]:arcs)addmul(value,g.nodes[a].inside,g.nodes[b].inside);
                    U begin=id(g.arcs.size());
                    g.arcs.insert(g.arcs.end(),arcs.begin(),arcs.end());
                    g.nodes.push_back({row.span,begin,id(g.arcs.size()),std::move(value)});
                    total+=g.nodes.back().inside;
                    if(row.span==c.root())
                        check(join(obs.tips[0],profiles[k]).cost==629,"wrong winning price");
                }
                check(total==row.inside,"raw count mismatch");
                runs.push_back({start,id(profiles.size())});
            }
            g.spans.back().end=id(g.nodes.size());
            peak=std::max(peak,id(g.nodes.size())-first);
        }
        g.total=c.total;
        std::ofstream out(folder+"/expanded.tsv");
        out<<"spans\tcompact_states\tcompact_rules\tstates\trules\tpeak\tscore\ttrees\n"
           <<c.spans.size()<<'\t'<<c.nodes.size()<<'\t'<<c.arcs.size()<<'\t'<<g.nodes.size()<<'\t'
           <<g.arcs.size()<<'\t'<<peak<<"\t629\t"<<g.total<<'\n';
        check(bool(out.flush()),"expansion report");
        // Counts have been checked. The independent physical-volume pass
        // rebuilds all raw moments from scratch.
        for(auto& row:g.nodes)row.inside=N{};
        std::cerr<<"states "<<g.nodes.size()<<" rules "<<g.arcs.size()<<" peak "<<peak<<'\n';
    }
};
}
int main(int argc,char** argv)try {
    check(argc==5,"OBS GRAMMAR COUNT FOLDER");
    Observations obs(argv[1]);
    Expanded data(obs);
    data.build(argv[2],N(argv[3]),argv[4]);
    Audit audit(data.g,obs,data.profiles,629);
    auto old=audit.exteriors(), envelope=audit.one_edit(old);
    Panel p(audit);
    p.discover(old,envelope);
    snapshot(argv[4],p,old,envelope);
    return 0;
}catch(const std::exception& e){std::cerr<<"in-memory expansion: "<<e.what()<<'\n';return 1;}
