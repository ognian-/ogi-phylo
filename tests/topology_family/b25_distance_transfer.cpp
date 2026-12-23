// Reuse an existing RF-3 exclusion across a compulsory named cut. Only
// price donor interiors. Complementary exteriors are checked by the
// independent named-language product in b25_distance_splice.py.
#define main b23_distance_main
#include "b23_distance_rf.cpp"
#undef main
#include <set>

namespace {
struct Boundary {
    // All keys use one shared intern table across independently read graphs.
    using Entry=std::pair<vector<U>,U>;
    std::array<std::set<Entry>,3> open;
    std::set<std::pair<U,U>> outside;
    std::set<std::array<U,3>> contexts;
};

U missing(const auto& desired,const auto& existing) {
    U count=0;
    for(const auto& e:desired)count+=!existing.count(e);
    return count;
}

bool inside(const Mask& m,const Mask& target) {
    for(U k=0;k<5;++k)if(m[k]&~target[k])return false;
    return true;
}

struct Transfer {
    Observations obs;
    const U offset;
    const Mask target;
    Bank common;
    Profile visible{};
    Transfer(const char* path,const Mask& m):obs(path),offset(private_bases(obs)),target(m) {
        check(offset==149&&bits(m)==34,"wrong cut or observations");
        // Every possible changed Fitch set lies inside this tip union.
        for(U j=0;j<297;++j)if(m[4-j/64]&(Wide(1)<<(j%64)))
            for(U w=0;w<20;++w)visible[w]|=obs.tips[j+1].sets[w];
    }
    bool covered(U label,U price,const Boundary& donor)const {
        // A more favorable (or identical) historical exterior suffices.
        // At most one extra change per site with a newly available base.
        for(auto [k,cost]:donor.outside) {
            U loss=cost;
            for(U w=0;w<20;++w) {
                Wide d=common.profiles[label].sets[w]&visible[w]&~common.profiles[k].sets[w];
                loss+=std::popcount((d|d>>1|d>>2|d>>3)&0x1111111111111111ULL);
            }
            if(loss<=price)return true;
        }
        return false;
    }
    // Keep the entire exterior resolution and substitute one anchor port
    // per changed branch. With all attachment bases fixed, each site lost
    // from a branch's Fitch mask costs at most one extra change.
    bool proxy(const Boundary::Entry& e,U d,const Boundary& anchor)const {
        for(U j=0;j<=d;++j)for(auto& [key,price]:anchor.open[j]) {
            if(key.size()!=e.first.size()||price>e.second)continue;
            auto p=key;
            do {
                U upper=price;
                for(U k=0;k<p.size();++k)for(U w=0;w<20;++w) {
                    Wide diff=common.profiles[e.first[k]].sets[w]&~common.profiles[p[k]].sets[w];
                    upper+=std::popcount((diff|diff>>1|diff>>2|diff>>3)&0x1111111111111111ULL);
                }
                if(upper<=e.second)return true;
            }while(std::next_permutation(p.begin(),p.end()));
        }
        return false;
    }
    Boundary visit(const string& name,const char* path,const char* n,const Boundary* anchor=nullptr,
                   const Boundary* donor=nullptr) {
        Graph g;
        g.read(path,N(n));
        g.reverse();
        U cut=none;
        for(U i=0;i<g.nodes.size();++i)if(g.spans[g.nodes[i].span].m==target) {
            check(cut==none,"multiple cut states");
            cut=i;
        }
        check(cut!=none&&g.nodes[cut].outside*g.nodes[cut].inside==g.total,"optional cut");
        Search s(g,obs,0,629,offset);
        s.select();
        s.originals();
        Boundary b;
        auto label=[&](U x){return common.intern(s.bank.profiles[x]);};
        U uncovered=0;
        for(auto e:s.cells[cut].out) {
            auto k=label(e.label);
            b.outside.emplace(k,e.cost);
            if(donor&&!covered(k,e.cost,*donor))++uncovered;
        }
        for(auto p:s.cells[cut].pair)b.contexts.insert({label(p.sibling),label(p.upper),p.cost});
        if(donor)check(b.outside==anchor->outside && b.contexts==anchor->contexts,"exterior mismatch");
        U states=0,rules=0,peak=0;
        for(U i=0;i<=cut;++i) {
            const auto& node=g.nodes[i];
            if(!inside(g.spans[node.span].m,target))continue;
            ++states;
            rules+=node.stop-node.start;
            auto& cell=s.cells[i];
            // Exposed budget three at the cut must use a real sibling
            // and upper mask pair. Strictly lower terminal queries can
            // inherit a donor proof only with exterior coverage.
            if(!uncovered) {
                cell.out.clear();
                if(!donor||i!=cut)cell.pair.clear();
            }
            if(node.start<node.stop)
                for(U d=0;d<=(uncovered?3u:2u);++d)s.changed(i,d);
            s.intersections(i);
            for(auto& row:cell.open)peak=std::max(peak,id(row.size()));
        }
        check(s.best+offset==629,"strict local endpoint");
        std::cout<<name<<'\t'<<g.total<<'\t'<<states<<'\t'<<rules<<'\t'<<b.outside.size()<<'\t'
                 <<b.contexts.size()<<'\t'<<(donor?missing(b.outside,donor->outside):0)<<'\t'
                 <<(donor?missing(b.contexts,donor->contexts):0)<<'\t'<<uncovered;
        // Pruning a donor rule can make dominated records reappear.
        bool valid=true;
        for(U d=0;d<3;++d) {
            for(const auto& it:s.cells[cut].open[d]) {
                vector<U> key;
                for(U k:it.key)if(k!=none)key.push_back(label(k));
                std::sort(key.begin(),key.end());
                b.open[d].emplace(std::move(key),it.cost);
            }
            U lack=0,proxies=0;
            if(anchor)for(auto& e:b.open[d])if(!anchor->open[d].count(e)) {
                if(d&&proxy(e,d,*anchor))++proxies;
                else {
                    ++lack;
                    std::cerr<<name<<" uncovered budget "<<d<<" price "<<e.second<<" labels";
                    for(auto v:e.first)std::cerr<<' '<<v;
                    std::cerr<<'\n';
                }
            }
            valid&=!donor||!lack;
            std::cout<<'\t'<<b.open[d].size()<<'\t'<<proxies<<'\t'<<lack;
        }
        std::cout<<'\t'<<s.products<<'\t'<<s.unique<<'\t'<<peak<<'\t'<<s.nested<<'\t'
                 <<s.nested_full<<'\t'<<s.best+offset<<'\n'<<std::flush;
        check(valid,"uncovered frontier");
        return b;
    }
};
}

int main(int argc,char** argv)try{
    check(argc==13,"OBS CUT X N A N GRAFT_A N B N GRAFT_B N");
    Transfer transfer(argv[1],mask(argv[2]));
    std::cout<<"panel\ttrees\tinside_states\tinside_rules\texteriors\tcontexts\tnew_exteriors\tnew_contexts\tuncovered_exteriors"
             <<"\topen0\tproxy0\tmissing0\topen1\tproxy1\tmissing1\topen2\tproxy2\tmissing2"
             <<"\tproducts\tfrontiers\tpeak\tnested\tnested_full\tincumbent\n";
    auto anchor=transfer.visit("anchor",argv[3],argv[4]);
    for(int i:{5,9}){
        string id=i==5?"A":"B";
        auto donor=transfer.visit(id,argv[i],argv[i+1],&anchor);
        transfer.visit("graft-"+id,argv[i+2],argv[i+3],&anchor,&donor);
    }
    check(bool(std::cout),"report write failure");
    return 0;
}catch(const std::exception& e){
    std::cerr<<"transfer: "<<e.what()<<'\n';
    return 1;
}
