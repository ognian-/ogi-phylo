// Expand a pinned B20 restricted grammar to its raw reduced Fitch states.
// This enumerates products of responses. No physical tree is enumerated.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"

namespace {
struct State {
    Response value;
    N count;
};
struct Expanded {
    const Observations& obs;
    const Graph& compact;
    vector<State> raw;
    vector<Arc> runs;
    std::ofstream out;
    Wide joins{};
    U peak{};
    Expanded(const Observations& o,const Graph& g,const string& name)
      :obs(o),compact(g),out(name) {
        out<<"state\tmask\tnamed_count\tchildren\n";
        raw.reserve(g.nodes.size()*4);
    }
    void span(const Span& s) {
        // A named topology must determine its compact state. Check
        // determinism at each clade before refining any of its states.
        U first=id(raw.size());
        vector<Arc> used;
        if(s.end>s.first+1) {
            for(U i=s.first;i<s.end;++i){
                auto& row=compact.nodes[i];
                used.insert(used.end(),compact.arcs.begin()+row.start,compact.arcs.begin()+row.stop);
            }
            std::sort(used.begin(),used.end());
            check(std::adjacent_find(used.begin(),used.end())==used.end(),"ambiguous compact transition");
        }
        for(U i=s.first;i<s.end;++i) {
            auto& row=compact.nodes[i];
            U start=id(raw.size());
            vector<vector<Arc>> parts;
            if(row.start==row.stop) {
                raw.push_back({obs.tips.at(singleton(s.m)+1),1});
                parts.emplace_back();
            }
            for(U j=row.start;j<row.stop;++j){
                auto [x,y]=compact.arcs[j];
                check(x<runs.size()&&y<runs.size(),"unknown compact children");
                for(U a=runs[x].x;a<runs[x].y;++a)for(U b=runs[y].x;b<runs[y].y;++b){
                    auto c=join(raw[a].value,raw[b].value);
                    U k=start;
                    while(k<raw.size()&&!(raw[k].value==c))++k;
                    if(k==raw.size()) {
                        for(U h=first;h<start;++h)
                            check(!(raw[h].value==c),"raw state split over compact states");
                        raw.push_back({c,0});
                        parts.emplace_back();
                    }
                    mpz_addmul(raw[k].count.get_mpz_t(),raw[a].count.get_mpz_t(),raw[b].count.get_mpz_t());
                    parts[k-start].push_back({a,b});
                    check(++joins<none,"raw rule limit");
                }
            }
            N total=0;
            for(U k=start;k<raw.size();++k) {
                const auto& r=raw[k];
                if(row.span==compact.root())
                    check(join(obs.tips[0],r.value).cost==629,"inconsistent literal root");
                total+=r.count;
                out<<k<<'\t'<<s.label<<'\t'<<r.count<<'\t';
                bool any=false;
                for(auto [a,b]:parts[k-start]){
                    if(any)out<<',';
                    out<<a<<'/'<<b;
                    any=true;
                }
                if(!any)out<<'-';
                out<<'\n';
            }
            check(total==row.inside,"raw count mismatch");
            runs.push_back({start,id(raw.size())});
        }
        peak=std::max(peak,id(raw.size())-first);
    }
    void run(){
        for(auto& s:compact.spans)span(s);
        check(bool(out.flush()),"raw output failed");
        std::cout<<"spans\tcompact_states\tcompact_rules\tstates\trules\tpeak\tscore\ttrees\n"
                 <<compact.spans.size()<<'\t'<<compact.nodes.size()<<'\t'<<compact.arcs.size()<<'\t'
                 <<raw.size()<<'\t'<<joins<<'\t'<<peak<<"\t629\t"<<compact.total<<'\n';
    }
};
}
int main(int argc,char** argv)try {
    check(argc==5,"expected OBS RESTRICTED COUNT RAW");
    Observations obs(argv[1]);
    Graph c;
    c.read(argv[2],N{argv[3]});
    Expanded driver(obs,c,argv[4]);
    driver.run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"raw expansion: "<<e.what()<<'\n';return 1;
}
