// RF ball via bounded contractions and arbitrary binary refinements.
// A compact state retains its full named span. A frontier contains the
// branches visible after contracting old internal edges; it is reachable
// through one common production before we reorder the response keys.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <unordered_map>
#include <unordered_set>

namespace {
struct Hash {
    size_t operator()(const auto& a) const {
        Wide z=1;
        for(auto v:a) z=(z^v)*0xbf58476d1ce4e5b9ull;
        return z;
    }
};
using Key=std::array<U,5>;
struct Result {U label, cost;};
using Values=vector<Result>;
using CostMap=std::unordered_map<U,U>;
using Frontier=std::unordered_map<Key,U,Hash>;
struct Item { Key key{}; U cost{},intersection{}; };
using Offers=vector<Item>;
void minimize(auto& map,const auto& key,U cost){
    auto [it,ok]=map.try_emplace(key,cost);
    if(!ok)it->second=std::min(cost,it->second);
}
// Removing singleton base occurrences preserves the score up to one
// fixed change per occurrence on every topology. A column with just
// one nonprivate base becomes a constant. Unmodified observations
// outside the experiment are never overwritten.
U private_bases(Observations& obs){
    U offset=0;
    for(U t=0;t<obs.width;++t){
        U word=t/16,shift=4*(t%16);
        U counts[16]{};
        auto read=[&](auto& p){return U((p.sets[word]>>shift)&15);};
        for(auto& row:obs.tips){
            U v=read(row);
            check(std::has_single_bit(v),"requires unambiguous tip observations");
            ++counts[v];
        }
        U other=0;
        for(U a:{1u,2u,4u,8u})if(counts[a]>1)other|=a;
        check(other,"no nonprivate tip");
        for(auto& row:obs.tips)if(counts[read(row)]==1){
            auto& w=row.sets[word];
            w=(w&~(Wide(15)<<shift))|(Wide(other)<<shift);
            ++offset;
        }
    }
    return offset;
}
struct Bank {
    vector<Response> profiles;
    std::unordered_map<Profile,U,Hash> names;
    std::unordered_map<Wide,Result> combinations;
    std::unordered_map<Key,Values,Hash> refinements;
    Wide joins{},resolutions{};
    U intern(const Response& p){
        auto [it,ok]=names.try_emplace(p.sets,id(profiles.size()));
        if(ok)profiles.push_back({p.sets,0});
        return it->second;
    }
    Result combine(U a,U b){
        ++joins;
        if(b<a)std::swap(a,b);
        Wide key=Wide(a)<<32|b;
        auto [it,ok]=combinations.try_emplace(key);
        if(ok){
            auto v=join(profiles[a],profiles[b]);
            it->second={intern(v),v.cost};
        }
        return it->second;
    }
    bool subset(U a,U b)const{
        if(a==b)return true;
        const auto& x=profiles[a].sets;
        const auto& y=profiles[b].sets;
        for(U w=0;w<20;++w)if(x[w]&~y[w])return false;
        return true;
    }
    // A branch admitting every mask choice of another can always be
    // reattached as that branch's sister at zero additional price.
    Key absorb(const Key& input){
        Key r;r.fill(none);
        U size=0;
        for(auto a:input){
            if(a==none)break;
            bool keep=true;
            for(U j=0;j<size;++j)if(subset(r[j],a)){keep=false;break;}
            if(!keep)continue;
            U n=0;
            for(U j=0;j<size;++j)if(!subset(a,r[j]))r[n++]=r[j];
            r[n++]=a;
            for(U j=n;j<size;++j)r[j]=none;
            size=n;
        }
        return r;
    }
    const Values& resolve(const Key& terms){
        auto [it,ok]=refinements.try_emplace(terms);
        Values& result=it->second;
        if(!ok)return result;
        ++resolutions;
        U size=0;
        while(size<5&&terms[size]!=none)++size;
        check(size>=1,"invalid frontier");
        if(size==1){
            result.push_back({terms[0],0});
            return result;
        }
        if(size==2) {
            result.push_back(combine(terms[0],terms[1]));
        }else{
            // Every refinement has a cherry. Duplicate derivations of a
            // refinement cannot affect a minimum.
            CostMap costs;
            for(U i=0;i<size;++i)for(U j=i+1;j<size;++j){
                auto step=combine(terms[i],terms[j]);
                Key rest;rest.fill(none);
                U w=0;
                for(U k=0;k<size;++k)if(k!=i&&k!=j)rest[w++]=terms[k];
                while(w&&rest[w-1]>step.label){rest[w]=rest[w-1];--w;}
                rest[w]=step.label;
                for(auto v:resolve(rest))minimize(costs,v.label,v.cost+step.cost);
            }
            result.reserve(costs.size());
            for(auto [key,price]:costs)result.push_back({key,price});
        }
        return result;
    }
    void trim(){
        check(profiles.size()<3000000,"profile limit");
        if(combinations.size()>5000000)combinations.clear();
        if(refinements.size()>800000)refinements.clear();
    }
};
Key single(U x){return {x,none,none,none,none};}
Key meld(const Key& a,const Key& b){
    Key answer;
    U x=0,y=0;
    for(U k=0;k<5;++k)answer[k]=a[x]<b[y]?a[x++]:b[y++];
    return answer;
}
struct Pair { U sibling, upper, cost; };
struct Cell {
    U stop{};
    bool live{};
    std::array<Offers,3> open;
    Values out;
    vector<Pair> pair;
};
struct Search {
    Graph& g;
    const Observations& obs;
    const U cap,base,offset;
    Bank bank;
    vector<Cell> cells;
    Wide live{},rules{},changes{},queries{},products{},unique{},final{},outside{},dropped{},opened{};
    U peak{},peak_out{},best;
    N total{};
    Search(Graph& source,const Observations& o,U limit,U score,U extra):g(source),obs(o),cap(limit),base(score-extra),offset(extra),
        cells(g.nodes.size()),best(base) {}
    void select(){
        // Maximize the unambiguous inside count subject to the given
        // per-state cap. Keep the original arc order as a tie breaker.
        vector<std::pair<N,Arc>> ranked;
        for(U i=0;i<cells.size();++i){
            auto& p=g.nodes[i];
            auto& cell=cells[i];
            cell.stop=p.stop;
            if(p.start==p.stop)continue;
            if(cap&&p.stop-p.start>cap){
                ranked.clear();
                for(U j=p.start;j<p.stop;++j){
                    auto [a,b]=g.arcs[j];
                    ranked.emplace_back(g.nodes[a].inside*g.nodes[b].inside,g.arcs[j]);
                }
                std::partial_sort(ranked.begin(),ranked.begin()+cap,ranked.end(),[](auto& a,auto& b){
                    return a.first==b.first?a.second<b.second:a.first>b.first;
                });
                for(U j=0;j<cap;++j)g.arcs[p.start+j]=ranked[j].second;
                cell.stop=p.start+cap;
            }
            p.inside=0;
            for(U j=p.start;j<cell.stop;++j){
                auto [a,b]=g.arcs[j];
                mpz_addmul(p.inside.get_mpz_t(),g.nodes[a].inside.get_mpz_t(),g.nodes[b].inside.get_mpz_t());
            }
        }
        for(U i=id(cells.size());i--;){
            auto& p=g.nodes[i];
            if(p.span==g.root()){cells[i].live=true;total+=p.inside;}
            if(!cells[i].live)continue;
            ++live;
            rules+=cells[i].stop-p.start;
            for(U j=p.start;j<cells[i].stop;++j){
                auto [a,b]=g.arcs[j];
                cells[a].live=cells[b].live=true;
            }
        }
        check(total>0&&total<=g.total&&(cap||total==g.total),"bad selected count");
        std::cerr<<"cap "<<cap<<" live "<<live<<" rules "<<rules<<" total "<<total<<"\n";
    }
    void originals(){
        const auto ref=bank.intern(obs.tips[0]);
        for(U i=0;i<cells.size();++i)if(cells[i].live){
            const auto& p=g.nodes[i];
            auto& row=cells[i].open[0];
            CostMap values;
            if(p.start==p.stop)
                values[bank.intern(obs.tips[singleton(g.spans[p.span].m)+1])]=0;
            for(U j=p.start;j<cells[i].stop;++j) {
                auto [a,b]=g.arcs[j];
                for(auto& l:cells[a].open[0])for(auto& r:cells[b].open[0]){
                    auto v=bank.combine(l.key[0],r.key[0]);
                    U cost=l.cost+r.cost+v.cost;
                    auto [it,ok]=values.try_emplace(v.label,cost);
                    check(ok||it->second==cost,"mixed original price");
                }
            }
            for(auto [label,cost]:values)row.push_back({single(label),cost});
        }
        // Every selected outside is a real accepting path. Equivalent
        // full masks permit cost merging. No cross-site choices.
        for(U i=id(cells.size());i--;)if(cells[i].live){
            const auto& p=g.nodes[i];
            auto& out=cells[i].out;
            if(p.span==g.root())out.push_back({ref,0});
            check(!out.empty(),"missing exterior");
            outside+=out.size();peak_out=std::max(peak_out,id(out.size()));
            check(outside<=50000000,"exterior cap");
            for(auto q:out)for(auto& v:cells[i].open[0])
                check(bank.combine(v.key[0],q.label).cost+v.cost+q.cost==base,"nonwinning context");
            auto pass=[&](U x,U s){
                auto& dest=cells[x].out;
                for(auto q:out)for(auto& v:cells[s].open[0]){
                    auto& contexts=cells[x].pair;
                    const Pair candidate{v.key[0],q.label,v.cost+q.cost};
                    auto hit=std::find_if(contexts.begin(),contexts.end(),[&](const Pair& a){
                        return a.sibling==candidate.sibling&&a.upper==candidate.upper;
                    });
                    if(hit==contexts.end())contexts.push_back(candidate);
                    else check(hit->cost==candidate.cost,"wrong exterior pair price");
                    auto t=bank.combine(q.label,v.key[0]);t.cost+=v.cost+q.cost;
                    auto it=std::find_if(dest.begin(),dest.end(),[&](Result r){return r.label==t.label;});
                    if(it==dest.end())dest.push_back(t);
                    else check(it->cost==t.cost,"mixed exterior price");
                }
            };
            for(U j=p.start;j<cells[i].stop;++j){
                auto [x,y]=g.arcs[j];pass(x,y);pass(y,x);
            }
            bank.trim();
        }
        std::cerr<<"exteriors "<<outside<<" peak "<<peak_out<<"\n";
    }
    bool dominated(const Cell& cell,U label,U price){
        for(auto& old:cell.open[0]){
            if(price<old.cost)continue;
            if(label==old.key[0])return true;
            const auto& a=bank.profiles[label].sets;
            const auto& b=bank.profiles[old.key[0]].sets;
            U possible=0;
            for(U w=0;w<20;++w){
                Wide extra=a[w]&~b[w];
                Wide pair=extra|(extra>>1);
                possible+=std::popcount((pair|(pair>>2))&0x1111111111111111ULL);
            }
            if(price-old.cost>=possible)return true;
        }
        return false;
    }
    Wide excluded{},final_trials{};
    void intersections(U i){
        for(auto& row:cells[i].open)for(auto& it:row){
            Profile common=bank.profiles[it.key[0]].sets;
            for(U k=1;k<5&&it.key[k]!=none;++k){
                const auto& q=bank.profiles[it.key[k]].sets;
                for(U w=0;w<20;++w)common[w]&=q[w];
            }
            it.intersection=bank.intern({common,0});
        }
    }
    bool possible(const Cell& cell,const Item& a,const Item& b){
        ++final_trials;
        const auto& x=bank.profiles[a.intersection].sets;
        const auto& y=bank.profiles[b.intersection].sets;
        for(auto e:cell.out){
            const auto& z=bank.profiles[e.label].sets;
            U price=a.cost+b.cost+e.cost;
            for(U w=0;w<20;++w){
                Wide common=x[w]&y[w]&z[w];
                Wide pair=common|(common>>1);
                price+=std::popcount(~(pair|(pair>>2))&0x1111111111111111ULL);
            }
            if(price<base)return true;
        }
        ++excluded;
        return false;
    }
    // The entire budget can lie on one side of the final join.
    // Instead of storing a potentially large transparent budget-three
    // frontier, expand it here against every actual old sibling and
    // upper exterior pair. The two masks must remain separate.
    Wide nested{},nested_cut{},nested_full{};
    void finish(const Cell& cell,const Key& key,U price){
        Profile common=bank.profiles[key[0]].sets;
        for(U j=1;j<5&&key[j]!=none;++j){
            const auto& a=bank.profiles[key[j]].sets;
            for(U w=0;w<20;++w)common[w]&=a[w];
        }
        for(const auto& context:cell.pair){
            ++nested;
            U total=price+context.cost;
            U bound=total;
            const auto& s=bank.profiles[context.sibling].sets;
            const auto& e=bank.profiles[context.upper].sets;
            for(U w=0;w<20;++w){
                Wide m=common[w]&s[w]&e[w];
                Wide pair=m|(m>>1);
                bound+=std::popcount(~(pair|(pair>>2))&0x1111111111111111ULL);
            }
            if(bound>=base){++nested_cut;continue;}
            auto merged=bank.absorb(meld(key,single(context.sibling)));
            for(auto v:bank.resolve(merged)){
                ++nested_full;
                U score=total+v.cost+bank.combine(v.label,context.upper).cost;
                best=std::min(best,score);
            }
        }
    }
    void changed(U i,U d){
        auto& cell=cells[i];
        Frontier menu;
        for(U j=g.nodes[i].start;j<cell.stop;++j){
            auto [x,y]=g.arcs[j];
            for(U h=0;h<=d;++h){
                if(h>=3||d-h>=3)continue;
                for(auto& a:cells[x].open[h])for(auto& b:cells[y].open[d-h]){
                    ++products;
                    if(d==3&&!possible(cell,a,b))continue;
                    minimize(menu,bank.absorb(meld(a.key,b.key)),a.cost+b.cost);
                }
            }
        }
        unique+=menu.size();
        check(menu.size()<5000000,"menu cap");
        CostMap scores;
        for(auto& [key,cost]:menu){
            if(d<2&&key[1]!=none){cell.open[d+1].push_back({key,cost});++opened;}
            if(d==2)finish(cell,key,cost);
            if(!d)continue;
            for(auto v:bank.resolve(key)){
                ++queries;
                minimize(scores,v.label,cost+v.cost);
            }
            if(bank.refinements.size()>800000)bank.trim();
        }
        for(auto [label,price]:scores){
            ++changes;
            if(dominated(cell,label,price)){++dropped;continue;}
            if(d<3)cell.open[d].push_back({single(label),price});
            for(auto e:cell.out){
                ++final;
                U cost=price+e.cost+bank.combine(label,e.label).cost;
                if(cost<best){
                    best=cost;
                    std::cerr<<"strict relaxation "<<i<<" "<<d<<" "<<cost<<"\n";
                }
            }
        }
        if(d<3)peak=std::max(peak,id(cell.open[d].size()));
        bank.trim();
    }
    void run(){
        select();originals();
        Wide done=0;
        for(U i=0;i<cells.size();++i)if(cells[i].live){
            if(g.nodes[i].start<g.nodes[i].stop)
                for(U d=0;d<=3;++d)changed(i,d);
            intersections(i);
            if(++done%5000==0)std::cerr<<"live "<<done<<" of "<<live<<" products "<<products<<" unique "<<unique
                <<" excluded "<<excluded<<" peak "<<peak<<" masks "<<bank.names.size()<<" profiles "<<changes<<" price "<<best<<"\n";
        }
        std::cout<<"cap\tlive\trules\ttrees\texteriors\tpeak_out\tproducts\tfrontiers\topen\tqueries\tchanges\tdominated\tpeak\tprofiles\tfinal\tlast_combinations\texcluded\tnested\tnested_cut\tnested_full\toffset\tbest\n"
                 <<cap<<'\t'<<live<<'\t'<<rules<<'\t'<<total<<'\t'<<outside<<'\t'<<peak_out<<'\t'<<products
                 <<'\t'<<unique<<'\t'<<opened<<'\t'<<queries<<'\t'<<changes<<'\t'<<dropped<<'\t'<<peak
                 <<'\t'<<bank.names.size()<<'\t'<<final<<'\t'<<final_trials<<'\t'<<excluded<<'\t'<<nested<<'\t'<<nested_cut<<'\t'<<nested_full<<'\t'<<offset<<'\t'<<best+offset<<'\n';
    }
};
}
int main(int argc,char** argv)try{
    check(argc==6,"expected OBS GRAMMAR COUNT CAP BASE");
    Observations obs(argv[1]);
    Graph g;
    g.read(argv[2],N{argv[3]});
    U extra=private_bases(obs);
    Search s(g,obs,std::stoul(argv[4]),std::stoul(argv[5]),extra);
    s.run();
    return 0;
}catch(const std::exception& e){
    std::cerr<<"RF: "<<e.what()<<'\n';return 1;
}
