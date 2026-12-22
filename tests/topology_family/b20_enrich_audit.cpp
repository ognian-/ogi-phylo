// Research-only synchronized language product and two-colour activation
// audit. This does not depend on the incremental compiler or its IDs.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <unordered_map>
#include <sstream>

namespace {
struct Fresh {
    U side, package, parent{none}, slot{none};
    bool own{};
};
struct Package {
    U physical{};
    U first[2]{}, count[2]{};
};
struct Audit {
    const Graph& g;
    const string prefix;
    vector<Fresh> fresh;
    vector<Package> packages;
    std::unordered_map<Wide,U> offers;
    vector<U> tags;
    vector<std::array<N,4>> inside;
    vector<Arc> up;
    vector<std::array<bool,2>> reachable;
    U rank(const Mask& key) const {
        auto i=std::lower_bound(g.spans.begin(),g.spans.end(),key,
            [](const Span& a,const Mask& b){return a.m<b;});
        return i==g.spans.end()||i->m!=key ? none : id(i-g.spans.begin());
    }
    static Wide edge(U p,U a) { return (Wide(p)<<32)|a; }
    void read() {
        std::ifstream menus[2]{std::ifstream(prefix+"A.tsv"), std::ifstream(prefix+"B.tsv")};
        std::ifstream records(prefix+"paths.tsv");
        string s;
        for(auto& input:menus) {
            std::getline(input,s);
            check(s=="parent\tleft\tright","menu header");
        }
        std::getline(records,s);
        while(std::getline(records,s)) {
            std::istringstream parser(s);
            for (U j=0;j<16;++j) check(bool(parser>>s),"bad proposal");
            Package p{};
            check(bool(parser>>p.physical>>p.count[0]>>p.count[1]),"bad package");
            check((p.physical==629||p.physical==630) && p.count[0]>=1 && p.count[0]<=2 &&
                  p.count[1]>=1 && p.count[1]<=2, "expected two single rotations");
            for (U arm=0;arm<2;++arm) {
                p.first[arm]=id(fresh.size());
                for (U j=0;j<p.count[arm];++j) {
                    string parent,left,right;
                    check(bool(menus[arm]>>parent>>left>>right),"menu boundary");
                    auto x=rank(mask(parent)), y=rank(mask(left));
                    if(x!=none && y!=none)
                        check(offers.emplace(edge(x,y),id(fresh.size())).second,"repeated fresh split");
                    fresh.push_back({arm+1,id(packages.size())});
                }
            }
            packages.push_back(p);
        }
        for(auto& input:menus)check(!(input>>s),"trailing additions");
    }
    void colours() {
        tags.assign(g.arcs.size(),none);
        inside.resize(g.nodes.size());
        reachable.resize(g.nodes.size());
        up.assign(g.nodes.size(),Arc{none,none});
        for(U i=0;i<g.nodes.size();++i) {
            const auto& n=g.nodes[i];
            auto& dst=inside[i];
            if (n.start==n.stop) dst[0]=1;
            for (U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                auto it=offers.find(edge(n.span,g.nodes[a].span));
                U tag=0;
                if(it!=offers.end()) {
                    auto& f=fresh[it->second];
                    tag=f.side;
                    tags[j]=it->second;
                    f.parent=i;
                    f.slot=j;
                }
                for(U u=0;u<4;++u) if(inside[a][u])
                    for(U v=0;v<4;++v) if(inside[b][v])
                        addmul(dst[u|v|tag],inside[a][u],inside[b][v]);
            }
            check(dst[0]+dst[1]+dst[2]+dst[3]==n.inside,"colour mass");
        }
        check(g.spans.back().first+1==g.nodes.size(),"expected one restricted root");
        reachable.back()={true,true};
        for(U i=id(g.nodes.size());i--;) {
            const auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                if(up[a].x==none) up[a]={i,b};
                if(up[b].x==none) up[b]={i,a};
                U tag=tags[j]==none?0:fresh[tags[j]].side;
                for(U k=0;k<2;++k) if(reachable[i][k] && (!tag||tag==k+1)) {
                    const bool left=inside[a][0]||inside[a][k+1];
                    const bool right=inside[b][0]||inside[b][k+1];
                    if(right) reachable[a][k]=true;
                    if(left) reachable[b][k]=true;
                    if(left && right && tag) fresh[tags[j]].own=true;
                }
            }
        }
        std::ofstream out(prefix+"attribution.tsv");
        out<<"old\tA_only\tB_only\tboth\ttotal\n";
        for(auto& count:inside.back())out<<count<<'\t';
        out<<g.total<<'\n';
        check(bool(out.flush()),"attribution output");
    }
    using Tree=vector<U>;
    void add(Tree& tree,U i) const {
        const auto& n=g.nodes[i];
        if(n.start<n.stop && n.span!=g.root())tree.push_back(n.span);
    }
    void descend(Tree& tree,U i) const {
        add(tree,i);
        const auto& n=g.nodes[i];
        if(n.start==n.stop)return;
        auto [a,b]=g.arcs[n.start];
        descend(tree,a);descend(tree,b);
    }
    void emit(std::ofstream& out,const string& name,U package,Tree& tree) const {
        check(tree.size()==295,"incomplete witness");
        std::sort(tree.begin(),tree.end());
        check(std::adjacent_find(tree.begin(),tree.end())==tree.end(),"duplicate clade");
        out<<name<<'\t'<<package<<'\t';
        bool first=true;
        for(auto t:tree) {
            if(!first)out<<',';
            first=false;
            out<<g.spans[t].label;
        }
        out<<'\n';
    }
    // Require every novel split in a specific purchase. Filtering each
    // selected parent alone would allow trees that bypass it. Track all
    // requested split bits through every product, with named multiplicity.
    void require_package(U package,std::ofstream& proof) const {
        const auto& p=packages[package];
        const U need=(1u<<(p.count[0]+p.count[1]))-1;
        vector<std::array<U,16>> edge_index(g.nodes.size());
        vector<std::array<U,16>> left_mask(g.nodes.size());
        vector<std::array<U,16>> right_mask(g.nodes.size());
        vector<std::array<N,16>> count(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i) {
            const auto& n=g.nodes[i];
            if(n.start==n.stop)count[i][0]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                U mark=(tags[j]!=none && fresh[tags[j]].package==package)?
                    1u<<(tags[j]-p.first[0]):0;
                for(U x=0;x<=need;++x) if(count[a][x])
                    for(U y=0;y<=need;++y) if(count[b][y]) {
                        const U z=x|y|mark;
                        edge_index[i][z]=j;
                        left_mask[i][z]=x;
                        right_mask[i][z]=y;
                        addmul(count[i][z],count[a][x],count[b][y]);
                    }
            }
        }
        std::ofstream stream(prefix+(p.physical==629?"paired.tsv":"uphill-paired.tsv"));
        stream<<"package\tphysical\tsplits\tcount\n"<<package<<'\t'<<p.physical<<'\t'
              <<p.count[0]+p.count[1]<<'\t'<<count.back()[need]<<'\n';
        check(count.back()[need]>0 && stream.flush(),"promised paired purchase lost");
        Tree selected;
        auto walk=[&](auto self,U i,U bits)->void {
            add(selected,i);
            if(g.nodes[i].start==g.nodes[i].stop)return;
            auto [a,b]=g.arcs[edge_index[i][bits]];
            self(self,a,left_mask[i][bits]);self(self,b,right_mask[i][bits]);
        };
        walk(walk,id(g.nodes.size()-1),need);
        emit(proof,p.physical==629?"same-package":"uphill-package",package,selected);
    }
    // A package can be absent on its sampled path yet recur under a
    // different exterior. Query exact co-occurrence of all its new rules,
    // distinguishing unavailable individual splits from joint conflicts.
    U paired_queries() const {
        std::map<std::array<U,2>,std::array<Wide,6>> groups;
        vector<U> seen(g.nodes.size(),none);
        vector<unsigned char> accepted(g.nodes.size());
        std::ofstream detail(prefix+"uphill.tsv");
        detail<<"package\tstart\tsplits\tjoint\tprobes\n";
        U first_uphill=none;
        for(U k=0;k<packages.size();++k) {
            const auto& p=packages[k];
            const auto first=p.first[0], size=p.count[0]+p.count[1];
            const auto all=(1u<<size)-1;
            bool available=true;
            for(U t=0;t<size;++t)available &= fresh[first+t].parent!=none;
            if(!available) {
                ++groups[{p.physical,0}][0];
                check(p.physical==630,"lost purchased split");
                continue;
            }
            auto covers=[&](U parent,U state) {
                const auto& a=g.spans[g.nodes[parent].span].m;
                const auto& b=g.spans[g.nodes[state].span].m;
                for(U j=0;j<a.size();++j)if(b[j]&~a[j])return false;
                return true;
            };
            // If one required split lies above all others we can start
            // there. Every retained class has a valid accepting exterior.
            U top=g.root();
            for(U i=0;i<size;++i) {
                bool encloses=true;
                for(U j=0;j<size;++j)
                    encloses &= covers(fresh[first+i].parent,fresh[first+j].parent);
                if(encloses)top=g.nodes[fresh[first+i].parent].span;
            }
            auto& tally=groups[{p.physical,top==g.root()?2u:1u}];
            U tests=0;
            auto exists=[&](auto self,U i,U need)->bool {
                if(!need)return true;
                // At a reachable subproblem, need is exactly the set
                // of required splits under this state's named mask.
                if(seen[i]==k)return accepted[i];
                seen[i]=k;
                accepted[i]=0;
                const auto& state=g.nodes[i];
                for(U j=state.start;j<state.stop;++j) {
                    check(++tests<=g.arcs.size(),"nonmemoized split search");
                    auto [a,b]=g.arcs[j];
                    U left=0,right=0;bool valid=true;
                    for(U q=need;q;q&=q-1) {
                        auto t=unsigned(std::countr_zero(q));
                        auto target=fresh[first+t].parent;
                        if(tags[j]==first+t)continue;
                        if(covers(a,target))left|=1u<<t;
                        else if(covers(b,target))right|=1u<<t;
                        else {valid=false;break;}
                    }
                    if(valid && self(self,a,left) && self(self,b,right)) {
                        accepted[i]=1;
                        return true;
                    }
                }
                return false;
            };
            bool yes=false;
            for(U i=g.spans[top].first;i<g.spans[top].end && !yes;++i)
                yes=exists(exists,i,all);
            ++tally[yes?1:2];
            if(p.physical==630)detail<<k<<'\t'<<(top==g.root()?"root":"enclosing")
                                     <<'\t'<<size<<'\t'<<yes<<'\t'<<tests<<'\n';
            tally[4]+=tests;
            tally[5]=std::max(tally[5],Wide(tests));
            check(yes||p.physical==630,"lost physical pair");
            if(yes&&p.physical==630&&first_uphill==none)first_uphill=k;
        }
        std::ofstream out(prefix+"compatibility.tsv");
        out<<"physical\tstart\tunavailable\tjoint\tconflict\tcapped\tprobes\tmax_probes\n";
        for(auto& [key,v]:groups) {
            out<<key[0]<<'\t'<<(key[1]==0?"none":key[1]==1?"enclosing":"root");
            for(auto x:v)out<<'\t'<<x;
            out<<'\n';
        }
        check(out.flush()&&detail.flush(),"joint query output");
        return first_uphill;
    }

    void cohort() const {
        vector<std::array<N,4>> values(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i) {
            const auto& n=g.nodes[i];
            if(n.start==n.stop)values[i][0]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                U tag=tags[j]==none?0:packages[fresh[tags[j]].package].physical==629?1:2;
                for(U x=0;x<4;++x)if(values[a][x])
                    for(U y=0;y<4;++y)if(values[b][y])
                        addmul(values[i][x|y|tag],values[a][x],values[b][y]);
            }
        }
        auto& v=values.back();
        check(v[0]+v[1]+v[2]+v[3]==g.total,"cohort total");
        std::ofstream out(prefix+"cohort.tsv");
        out<<"old\tneutral_only\tuphill_only\tmixed\n"<<v[0]<<'\t'<<v[1]<<'\t'<<v[2]<<'\t'<<v[3]<<'\n';
        check(bool(out.flush()),"cohort output");
    }

    void report() const {
        std::ofstream proof(prefix+"witnesses.tsv"), stats(prefix+"activation.tsv");
        proof<<"kind\tpackage\tclades\n";
        stats<<"side\tpurchased\tin_winner\tsolo\tactivated_by_other\n";
        for(U side=1;side<=2;++side) {
            U all=0,live=0,solo=0;
            bool found=false;
            for(auto& v:fresh) if(v.side==side) {
                ++all;
                if(v.parent==none)continue;
                ++live;
                if(v.own){++solo;continue;}
                if(found)continue;
                Tree t;
                auto [a,b]=g.arcs[v.slot];
                descend(t,a);descend(t,b);
                for(U i=v.parent;;) {
                    add(t,i);
                    if(up[i].x==none)break;
                    descend(t,up[i].y);i=up[i].x;
                }
                emit(proof,side==1?"A-needs-B":"B-needs-A",v.package,t);
                found=true;
            }
            stats<<side<<'\t'<<all<<'\t'<<live<<'\t'<<solo<<'\t'<<live-solo<<'\n';
        }
        for(U k=0;k<packages.size();++k) if(packages[k].physical==629) {
            require_package(k,proof);
            break;
        }
        cohort();
        const auto uphill=paired_queries();
        if(uphill!=none)require_package(uphill,proof);
        check(proof.flush()&&stats.flush(),"witness output");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"expected OLD N0 NEW N1 PREFIX");
    Graph a,b;
    a.read(argv[1],N{argv[2]}); b.read(argv[3],N{argv[4]});
    a.reverse(); b.reverse();
    {
        Product product(a,b);
        product.intersect();
        product.changes();
        check(product.matches.back().inside==a.total,"old language loss");
        std::cout<<'\n'<<std::flush;
    }
    Audit audit{b,argv[5]};
    audit.read();
    audit.colours();
    audit.report();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
