"""Carry changed unedited responses, including before the first contraction."""
from pathlib import Path
import sys
from optimal import check
from b36_distance import build,HERE
from b36_delta import verify
from b38_distance import PICKS,ANCHORS


def compile_delta(folder):
    # The B36 builder has installed the two crossing labels in B31's
    # marked-shell recurrence. Preserve the old lower layers for pricing.
    src=(folder/'delta.cpp').read_text()
    def replace(x,y):
        nonlocal src
        check(src.count(x)==1,'changed B36 template '+x[:28])
        src=src.replace(x,y)
    src=src[src.index('#define B27_DISTANCE_LIBRARY'):]
    replace('    // Unedited branches and siblings with a single contraction are\n'
            '    // sufficient off the marked path. Only the marked subtrees need\n'
            '    // full budget two. Do not merge nodes before assigning marks.',
            '    // Request two edits from a sibling if an unedited mark reaches it.')
    replace('    Layer delta,raw;',r'''    Layer delta,raw;
    Wide zero_roots=0, zero_closed=0, zero_tests=0, whole=0, parents=0;
    bool skip=false;''')
    replace('        for (U i=0;i<g.nodes.size();++i) {',r'''        vector<bool> expanded(g.nodes.size());
        auto demand=[&](auto&& self,U i)->void {
            if(expanded[i])return;
            expanded[i]=true;
            const auto& p=g.nodes[i];
            for(U j=p.start;j<p.stop;++j){
                auto [a,b]=g.arcs[j];
                self(self,a); self(self,b);
            }
            if(p.start!=p.stop){
                auto old=s.products;
                s.changed(i,2);
                whole+=s.products-old;
            }
        };
        for (U i=0;i<g.nodes.size();++i) {''')
    replace('                if (p.start!=p.stop) s.changed(i,2);',r'''                if (p.start!=p.stop) s.changed(i,2);
                expanded[i]=true;''')
    replace('                    above[i]=true;',r'''                    above[i]=true;
                    if(!skip){
                        edited[i][0]=s.cells[i].open[0];
                        zero_roots+=edited[i][0].size();
                    }''')
    replace('                for (U h=1;h<=2;++h) for (U d=h;d<=2;++d)',r'''                if(!edited[a][0].empty())demand(demand,b);
                for (U h=0;h<=2;++h) for (U d=h;d<=2;++d)''')
    replace('                for (U d=1;d<=2;++d) for (auto& [k,c]:menus[d])',
            '                for (U d=0;d<=2;++d) for (auto& [k,c]:menus[d])')
    replace('            for (U d=1;d<=2;++d) {\n                CostMap scores;',r'''            // Every unedited response attainable without either marked
            // span already had all of its unmarked contexts. A different
            // open pair can still contribute even when its closed response
            // agrees. Expose that pair before suppressing the closed one.
            if(!menus[0].empty()){
                ++parents;
                CostMap retained;
                auto known=[&](U x,const auto& r){
                    for(auto& q:edited[x][0])if(q.key==r.key&&q.cost==r.cost)return false;
                    return true;
                };
                for(U j=p.start;j<p.stop;++j){
                    auto [a,b]=g.arcs[j];
                    for(auto& u:s.cells[a].open[0])for(auto& v:s.cells[b].open[0]){
                        ++zero_tests;
                        if(!known(a,u)||!known(b,v))continue;
                        auto t=s.bank.combine(u.key[0],v.key[0]);
                        minimize(retained,t.label,u.cost+v.cost+t.cost);
                    }
                }
                for(auto& [key,price]:menus[0])
                    if(key[1]!=none)edited[i][1].push_back({key,price});
                for(auto& r:s.cells[i].open[0]){
                    auto found=retained.find(r.key[0]);
                    if(found!=retained.end()){
                        check(found->second==r.cost,"changed cost for a retained response");
                    }else{
                        edited[i][0].push_back(r);
                        ++zero_closed;
                    }
                }
            }
            for (U d=1;d<=2;++d) {
                CostMap scores;''')
    replace('            check(outer==merged,"incremental and direct frontiers differ");',r'''            std::ofstream out(control+(skip?"/zero-omitted.tsv":"/zero-carried.tsv"));
            out<<"budget\troots\tlabels\tparents\ttests\tsiblings\tpropagated\tprior\tcandidate\tdirect"
                 "\tmissing\tredundant\tprice_mismatch\tprior_only\tkept\tcontrol_kept\tprobes\tequal\n";
            // Identical open ports at no higher charge and fewer edits
            // admit every continuation, including an edit at the stem.
            // Compare minimal presentations. Use the actual merged
            // frontier, including its duplicates, when charging below.
            auto prune=[](const Layer& tab,U d,Wide& probes){
                Frontier fine;
                for(auto& [key,v]:tab[d]){
                    bool keep=true;
                    for(U k=0;k<d;++k){
                        ++probes;
                        auto p=tab[k].find(key);
                        if(p!=tab[k].end() && p->second<=v){keep=false;break;}
                    }
                    if(keep)fine.emplace(key,v);
                }
                return fine;
            };
            bool verified=true;
            for(U d=0;d<=2;++d){
                Wide missing=0,redundant=0,changed=0;
                for(auto& [k,v]:outer[d]){
                    auto it=merged[d].find(k);
                    if(it==merged[d].end())++missing;
                    else changed+=it->second!=v;
                }
                Wide prior_only=0,probes=0,control_probes=0;
                for(auto& [k,v]:merged[d])if(!outer[d].contains(k)){
                    ++redundant;
                    prior_only+=old[d].contains(k)&&old[d].at(k)==v;
                }
                auto x=prune(merged,d,probes),y=prune(outer,d,control_probes);
                verified&=(x==y);
                out<<d<<'\t'<<zero_roots<<'\t'<<zero_closed<<'\t'<<parents<<'\t'<<zero_tests<<'\t'
                   <<whole<<'\t'<<propagated<<'\t'<<old[d].size()<<'\t'<<merged[d].size()<<'\t'
                   <<outer[d].size()<<'\t'<<missing<<'\t'<<redundant<<'\t'<<changed<<'\t'
                   <<prior_only<<'\t'<<x.size()<<'\t'<<y.size()<<'\t'<<probes<<'\t'<<(x==y)<<'\n';
            }
            check(bool(out.flush()),"zero ledger");
            if(skip)return;
            check(verified,"undominated incremental and direct frontiers differ");
            outer=std::move(merged);''')
    replace('if (d<2) check(outer[d]==raw[d]', 'if (d<2 && !skip) check(outer[d]==raw[d]')
    replace('    s.update(a,x,mask(argv[3]),mask(argv[14]));',r'''    {
        Delta test(argv[1],mask(argv[2]));
        test.skip=true;
        test.update(a,x,mask(argv[3]),mask(argv[14]));
        test.test(argv[4],b,y,argv[13]);
    }
    s.update(a,x,mask(argv[3]),mask(argv[14]));''')
    raw=folder/'zero.cpp'
    raw.write_text(src)
    build(folder,raw,'zero')
    (folder/'zero').replace(folder/'delta')


if __name__=='__main__':
    folder,data=map(Path,sys.argv[1:3])
    for key in sys.argv[3:]or ['compile',*ANCHORS]:
        if key=='compile':compile_delta(folder)
        else:verify(folder,data,int(key),PICKS)
