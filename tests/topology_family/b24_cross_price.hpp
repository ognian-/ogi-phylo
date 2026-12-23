// Exact separable and mixed block pricing. No response at another
// physical state is substituted for the donor used by a purchase.
#pragma once
#include "b24_enrich_pool.hpp"
namespace {
struct Axis {
    struct End {U index{},label{};Response response;N weight;U anchored{},group{};};
    using Block=vector<U>;
    vector<Block> groups;
    vector<End> v;
    static U maskAt(const End& x,U k) {return (x.response.sets[k/16]>>(4*(k%16)))&15;}
    void pack(const Response& opposite,const vector<U>& mixed_sites) {
        std::map<vector<U>,U> ids;
        for(U i=0;i<v.size();++i) {
            auto& item=v[i];
            item.anchored=join(item.response,opposite).cost;
            vector<U> key{item.anchored};
            for(U k:mixed_sites)key.push_back(maskAt(item,k));
            auto [it,inserted]=ids.emplace(key,id(groups.size()));
            if(inserted)groups.emplace_back();
            item.group=it->second;
            groups[item.group].push_back(i);
        }
        for(auto& block:groups) {
            std::sort(block.begin(),block.end(),[&](U i,U j) {
                if(v[i].weight!=v[j].weight)return v[i].weight>v[j].weight;
                return v[i].index<v[j].index;
            });
        }
    }
    const End& first(U block) const {return v[groups[block].front()];}
};
struct Price {
    Pool& pool;
    const vector<Offer>& v;
    struct Domain {Row inside,outside;};
    vector<Domain> domains;
    struct Quote {Choice crossed,blind,whole;U scope{};};
    vector<Quote> output;
    struct Work {
        Wide matrices{},lower{},upper{},products{},observed{},blocks{},residual{},dual{},unseen{},neutral{},
             mixed_groups{},max_mixed{},anchor_errors{},site57_errors{},direct{},probed{},exposures{},winners{};
    };
    std::array<Work,3> stats{};
    std::map<std::array<U,2>,std::array<Wide,5>> histogram;
    std::map<std::array<U,2>,std::array<Wide,4>> sites;
    Wide scans{};
    static Wide edge(U a,U b){return (Wide(a)<<32)|b;}
    void group(U begin,U end) {
        const auto& order=pool.order;
        U middle=v[order[begin]].middle,scope=pool.scope(middle);
        if(end<=begin+1)return;
        // First filter completely observed Cartesian products at the
        // named level. A whole sighting at any cost forbids that pair.
        std::map<U,U> ls,rs;
        std::set<Wide> seen;
        Choice whole;
        for(U k=begin;k<end;++k) {
            auto i=order[k];auto& r=v[i];
            if(r.c.fresh&1)ls.emplace(r.left,i);
            if(r.c.fresh&2)rs.emplace(r.sibling,i);
            if(r.c.fresh==3) {
                seen.insert(edge(r.left,r.sibling));
                if(r.c.cost==629&&r.c.receiver>whole.weight)whole={i,i,629,r.c.receiver};
            }
        }
        if(ls.size()*rs.size()<=seen.size())return;
        auto& work=stats[scope];++work.matrices;
        Row left{},right{};
        for(auto [_,i]:ls)add(left,domains[v[i].left].inside,domains[v[i].right].inside);
        for(auto [_,i]:rs)add(right,domains[v[i].sibling].inside,domains[v[i].parent].outside);
        vector<U> corrections;
        for(U k=0;k<left.size();++k)if(mixed(left[k],right[k]))corrections.push_back(k);
        work.mixed_groups+=!corrections.empty();
        work.max_mixed=std::max(work.max_mixed,Wide(corrections.size()));
        Axis lower,upper;
        std::set<std::array<U,3>> lseen,rseen;
        auto add_end=[&](Axis& axis,U i,U label,Response response,const Row& reach,N weight){
            for(U k=0;k<reach.size();++k)
                check((reach[k]>>((response.sets[k/16]>>(4*(k%16)))&15))&1,"unreachable mask");
            axis.v.push_back({i,label,response,std::move(weight)});
        };
        for(U k=begin;k<end;++k) {
            auto i=order[k];auto& r=v[i];auto& s=pool.search(i);auto t=r.c.t;
            const auto& n=pool.nodes(i);
            if((r.c.fresh&1)&&lseen.insert({r.history,std::min(t.x,t.z),std::max(t.x,t.z)}).second)
                add_end(lower,i,r.left,join(s.in[t.x],s.in[t.z]),left,n[t.x].inside*n[t.z].inside);
            if((r.c.fresh&2)&&rseen.insert({r.history,t.p,t.y}).second)
                add_end(upper,i,r.sibling,join(s.out[t.p],s.in[t.y]),right,n[t.y].inside*n[t.p].outside);
        }
        auto& a=lower.v[0];auto& b=upper.v[0];
        auto origin=join(a.response,b.response).cost;
        lower.pack(b.response,corrections);upper.pack(a.response,corrections);
        auto lost=[](U x,U y){return !(x&y);};
        auto delta=[&](const Axis::End& x,const Axis::End& y,U k) {
            auto l=Axis::maskAt(x,k),r=Axis::maskAt(y,k),A=Axis::maskAt(a,k),B=Axis::maskAt(b,k);
            return lost(l,r)-lost(l,B)-lost(A,r)+lost(A,B);
        };
        work.lower+=lower.v.size();work.upper+=upper.v.size();
        Wide products=Wide(lower.v.size())*upper.v.size();
        work.products+=products;
        auto& profile=histogram[{scope,id(corrections.size())}];++profile[0];profile[1]+=products;
        for(auto site:corrections)++sites[{scope,site}][0];
        // Count forbidden named pairs inside each block without
        // expanding physical Cartesian products.
        using Multiplicity=std::map<U,std::map<U,U>>;
        Multiplicity nl,nr;
        for(auto& x:lower.v)++nl[x.label][x.group];
        for(auto& y:upper.v)++nr[y.label][y.group];
        std::map<Wide,Wide> blocked;
        for(auto pair:seen)for(auto [i,u]:nl[pair>>32])for(auto [j,w]:nr[U(pair)])blocked[edge(i,j)]+=Wide(u)*w;
        Quote q{{},{},whole,scope};
        N best,blind;
        const N zero=0;
        const auto& inside=scope?zero:pool.inside[middle];
        const auto& outside=scope?zero:pool.outside[middle];
        for(U i=0;i<lower.groups.size();++i)for(U j=0;j<upper.groups.size();++j) {
            const auto& l=lower.groups[i];const auto& r=upper.groups[j];
            Wide total=Wide(l.size())*r.size(),skip=blocked[edge(i,j)];
            check(skip<=total,"block occupancy");
            work.observed+=skip;
            if(total==skip)continue;
            Wide n=total-skip;
            work.unseen+=n;profile[2]+=n;
            auto& x=lower.first(i);auto& y=upper.first(j);
            int raw=int(x.anchored)+int(y.anchored)-int(origin),price=raw,using57=raw;
            for(auto site:corrections) {
                auto d=delta(x,y,site);
                price+=d;
                if(site==26)using57+=d;
                auto& row=sites[{scope,site}];
                row[1]+=n;row[2]+=d!=0?n:0;row[3]+=d<0?n:0;
            }
            check(price>=629,"strict improvement in crossed proposal");
            ++work.blocks;++profile[3];
            work.residual+=corrections.size();
            work.anchor_errors+=raw!=price?n:0;
            work.site57_errors+=using57!=price?n:0;
            if(price==629) {work.neutral+=n;profile[4]+=n;}
            // Independent direct block price. Its result checks the
            // compressed calculation and never supplies a ranking.
            check(join(x.response,y.response).cost==U(price),"bad block price");
            ++work.direct;
            if(products<=256||price!=raw)for(U li:l)for(U ri:r) {
                check(join(lower.v[li].response,upper.v[ri].response).cost==U(price),"bad literal price");
                ++work.direct;
            }
            for(U li:l)for(U ri:r) {
                ++work.probed;
                auto& lo=lower.v[li];auto& hi=upper.v[ri];
                if(seen.contains(edge(lo.label,hi.label)))continue;
                // With a fixed lower response and price block the score
                // increases strictly in the upper volume. First legal
                // upper therefore suffices even for a rejected block.
                N value=lo.weight*hi.weight+inside*hi.weight+outside*lo.weight;
                ++work.exposures;
                if(value>blind){blind=value;q.blind={lo.index,hi.index,U(price),encode(value)};}
                if(price==629&&value>best){best=value;q.crossed={lo.index,hi.index,U(price),encode(value)};}
                break;
            }
        }
        check(q.blind.weight,"empty quote");
        if(q.crossed.weight) {
            ++work.winners;
            if(v[q.crossed.lower].history!=v[q.crossed.upper].history)++work.dual;
            output.push_back(q);
        }
    }
    void run() {
        domains.resize(pool.live.g.spans.size());
        std::ifstream input(pool.root+"domains.bin",std::ios::binary);
        input.read(reinterpret_cast<char*>(domains.data()),domains.size()*sizeof(Domain));
        check(input&&input.peek()==EOF,"domain cache");
        auto& order=pool.order;
        for(U i=0;i<order.size();) {
            U j=i+1;
            while(j<order.size()&&v[order[j]].middle==v[order[i]].middle)++j;
            group(i,j);i=j;
        }
        std::ofstream out(pool.root+"pricing.tsv"),h(pool.root+"mixing.tsv"),ledger(pool.root+"residual.tsv");
        out<<"scope\tmatrices\tlower\tupper\tproducts\tobserved\tblocks\tterms\tprobes\texposures\tdirect_checks"
           <<"\tunseen\tneutral\tmixed\tmaximum\tanchor_wrong\tusing57_wrong\twinners\tdual_source\n";
        for(U k=0;k<3;++k) {
            const auto& w=stats[k];
            check(w.unseen+w.observed==w.products,"counting identity");
            out<<k<<'\t'<<w.matrices<<'\t'<<w.lower<<'\t'<<w.upper<<'\t'<<w.products<<'\t'<<w.observed<<'\t'
               <<w.blocks<<'\t'<<w.residual<<'\t'<<w.probed<<'\t'<<w.exposures<<'\t'<<w.direct<<'\t'<<w.unseen<<'\t'
               <<w.neutral<<'\t'<<w.mixed_groups<<'\t'<<w.max_mixed<<'\t'<<w.anchor_errors<<'\t'<<w.site57_errors<<'\t'
               <<w.winners<<'\t'<<w.dual<<'\n';
        }
        h<<"scope\tmixed_sites\tgroups\tproducts\tunseen\tblocks\tneutral\n";
        ledger<<"scope\tcolumn\tgroups\tunseen\tnonzero\tnegative\n";
        for(auto [key,row]:histogram){h<<key[0]<<'\t'<<key[1];for(auto n:row)h<<'\t'<<n;h<<'\n';}
        for(auto [key,row]:sites){ledger<<key[0]<<'\t'<<key[1];for(auto n:row)ledger<<'\t'<<n;ledger<<'\n';}
        check(out.flush()&&h.flush()&&ledger.flush(),"matrix receipts");
        vector<Domain>{}.swap(domains);
    }
};
}
