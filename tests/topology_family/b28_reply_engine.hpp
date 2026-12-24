// Fixed middle, two tied leads and a legal continuation menu per lead.
// All coordinates refer to the same physical states. Every right at this
// middle is indexed separately, even if its response vector repeats.
#pragma once
#include <ctime>
#include <set>
#include <numeric>

namespace {
using Vector=vector<N>;
N dot(const Vector& a,const Vector& b){
    check(a.size()==b.size(),"different states");
    N value=0;
    for(U i=0;i<a.size();++i)addmul(value,a[i],b[i]);
    return value;
}
bool disjoint(Pair x,Pair y){
    return x.l!=y.l&&x.l!=y.u&&x.u!=y.l&&x.u!=y.u;
}
bool has(Pair q,U right){return q.l==right||q.u==right;}
U kind(Pair a,Pair b){return a.l==b.l?0u:a.u==b.u?1u:2u;}
struct Right {
    U id;
    bool lower;
    Vector counts;
    N single;
};
struct Board {
    string label;
    Vector inside,outside;
    vector<Right> rights{};
    U width()const{return id(inside.size());}
    U add(U name,bool lower,Vector mass){
        U i=id(rights.size());
        N value=dot(mass,lower?outside:inside);
        rights.push_back({name,lower,std::move(mass),std::move(value)});
        return i;
    }
    N interaction(U l,U u)const{
        check(rights[l].lower&&!rights[u].lower,"mixed roles");
        return dot(rights[l].counts,rights[u].counts);
    }
    N price(Pair q)const{
        return rights[q.l].single+rights[q.u].single+interaction(q.l,q.u);
    }
    Pair name(Pair q)const{return {rights[q.l].id,rights[q.u].id};}
};
struct Offer { Pair q; N value; };
struct Case {
    const Board& b;
    Pair lead[2];
    N tie;
    vector<Offer> offers;
    vector<U> paths;
    U split{};
    U side(U i)const{return i<split?0:1;}
    Pair reply(U i)const{return offers[paths[i]].q;}
    explicit Case(const Board& board,Pair a,Pair c,vector<Offer> second)
        :b(board),lead{a,c},tie(board.price(a)),offers(std::move(second)){
        check(a!=c&&tie>0&&tie==b.price(c),"lead prices");
        std::sort(offers.begin(),offers.end(),[&](auto& x,auto& y){
            return x.value!=y.value?x.value>y.value:b.name(x.q)<b.name(y.q);
        });
        for(U j:{0u,1u}){
            for(U k=0;k<offers.size();++k)if(disjoint(lead[j],offers[k].q))
                paths.push_back(k);
            if(!j)split=id(paths.size());
        }
        check(split&&split<paths.size(),"unbalanced offers");
    }
};

enum Method { Full,Endpoint,Forest,Scalar,Fused,Positive,Ties,Count };
constexpr const char* names[]={"full","endpoint","forest","scalar","fused","positive","ties"};
struct Work {
    Wide quotes{},dots{},products{},lookups{},hits{},drops{},bounds{},sums{},nodes{},edges{},derived{};
    Wide elapsed{};
};
Wide clock_ns(){
    timespec t;
    check(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0,"thread clock");
    return Wide(t.tv_sec)*1000000000+t.tv_nsec;
}
struct Price {
    const Case& c;
    Work& w;
    Vector gains=Vector(c.paths.size());
    std::map<Pair,N> cache{};
    std::map<U,N> sums{};
    N term(U l,U u,bool memo){
        auto evaluate=[&]{
            ++w.dots;w.products+=c.b.width();
            return c.b.interaction(l,u);
        };
        if(!memo)return evaluate();
        ++w.lookups;
        auto [p,newKey]=cache.try_emplace(Pair{l,u});
        if(newKey)p->second=evaluate();
        else ++w.hits;
        return p->second;
    }
    void quote(U i,bool memo){
        auto [l,u]=c.lead[c.side(i)];
        auto [j,v]=c.reply(i);
        ++w.quotes;
        gains[i]=c.tie+c.offers[c.paths[i]].value+term(l,v,memo)+term(j,u,memo);
    }
    const N& mass(U x){
        ++w.lookups;
        auto [p,newKey]=sums.try_emplace(x);
        if(newKey){
            w.sums+=c.b.width();
            for(auto& n:c.b.rights[x].counts)p->second+=n;
        }else ++w.hits;
        return p->second;
    }
    N bound(U i){
        auto [l,u]=c.lead[c.side(i)];
        auto [j,v]=c.reply(i);
        ++w.bounds;w.products+=2;
        return c.tie+c.offers[c.paths[i]].value+mass(l)*mass(v)+mass(j)*mass(u);
    }
    void prune(bool ties){
        // Fixed thresholds. A strict improvement suffices for the first
        // ordered winner. For full ties keep equality in each separate menu.
        for(U i=0;i<c.paths.size();++i){
            U initial=(ties&&i>=c.split)?c.split:0;
            if(i==initial){quote(i,false);continue;}
            N ceiling=bound(i);
            if(ties?ceiling>=gains[initial]:ceiling>gains[initial])quote(i,false);
        }
    }
    void reuse(bool scalar){
        // Indexed by intact offer number, so matching includes both rights.
        vector<U> first(c.offers.size(),none);
        for(U i=0;i<c.split;++i){first[c.paths[i]]=i;quote(i,true);}
        struct Arc {U y,path;};
        vector<vector<Arc>> incident;
        auto [a,b]=c.lead[0];auto [d,e]=c.lead[1];
        if(!scalar)incident.resize(c.b.rights.size());
        for(U i=c.split;i<c.paths.size();++i){
            U alias=first[c.paths[i]];
            if(alias==none){quote(i,true);continue;}
            if(scalar){gains[i]=gains[alias];++w.derived;continue;}
            // Collapse known-zero endpoint terms for shared lead rights.
            // Left and right vertices are distinct, even for zero terms.
            auto [l,u]=c.reply(i);
            if(b==e)l=a;
            if(a==d)u=b;
            ++w.edges;
            incident[l].push_back({u,i});
            incident[u].push_back({l,i});
        }
        if(scalar)return;
        // g0(j,v)-g1(j,v) = potential(j)-potential(v).
        Vector potential(incident.size());
        vector<bool> seen(incident.size());
        vector<U> queue;
        for(U root=0;root<incident.size();++root)if(!incident[root].empty()&&!seen[root]){
            seen[root]=true;
            queue.push_back(root);
            while(!queue.empty()){
                U x=queue.back();queue.pop_back();
                ++w.nodes;
                bool lower=c.b.rights[x].lower;
                for(auto [y,i]:incident[x]){
                    U alias=first[c.paths[i]];
                    if(!seen[y]){
                        quote(i,true);
                        N diff=gains[alias]-gains[i];
                        potential[y]=potential[x]+(lower?-diff:diff);
                        queue.push_back(y);
                        seen[y]=true;
                    }else if(!gains[i]){
                        N diff=potential[x]-potential[y];
                        gains[i]=gains[alias]+(lower?-diff:diff);
                        ++w.derived;
                    }
                }
            }
        }
    }
    // Buying the four rights at once needs one product per state after
    // pricing the old cut. No factorization across states is assumed.
    void fused(){
        bool duplicate=c.b.width()==1&&kind(c.lead[0],c.lead[1])<2;
        vector<U> first(duplicate?c.offers.size():0,none);
        N old=dot(c.b.inside,c.b.outside);
        ++w.dots;w.products+=c.b.width();
        for(U i=0;i<c.paths.size();++i){
            if(duplicate){
                auto& index=first[c.paths[i]];
                if(index!=none){gains[i]=gains[index];++w.derived;continue;}
                index=i;
            }
            auto [l,u]=c.lead[c.side(i)];
            auto [j,v]=c.reply(i);
            ++w.quotes;++w.dots;w.products+=c.b.width();
            for(U k=0;k<c.b.width();++k){
                auto& r=c.b.rights;
                N left=c.b.inside[k]+r[l].counts[k]+r[j].counts[k];
                N right=c.b.outside[k]+r[u].counts[k]+r[v].counts[k];
                addmul(gains[i],left,right);
            }
            gains[i]-=old;
        }
    }
    Vector run(Method m){
        if(m==Positive||m==Ties)prune(m==Ties);
        else if(m==Forest)reuse(false);
        else if(m==Fused)fused();
        else if(m==Scalar&&c.b.width()==1&&kind(c.lead[0],c.lead[1])<2)reuse(true);
        else for(U i=0;i<c.paths.size();++i)quote(i,m!=Full);
        // No cache is valid for another trial or changed price vector.
        w.drops+=cache.size()+sums.size();
        return std::move(gains);
    }
};

struct Decisions {
    N value[2];
    std::set<U> best[2],common;
    U choice{none};
    Decisions(const Case& c,const Vector& prices,U removed=none){
        for(U i=0;i<c.paths.size();++i)if(prices[i]&&!has(c.reply(i),removed)){
            U s=c.side(i);
            if(prices[i]>value[s]){best[s].clear();value[s]=prices[i];}
            if(prices[i]==value[s])best[s].insert(c.paths[i]);
            if(choice==none||prices[i]>prices[choice])choice=i;
        }
        for(U q:best[0])if(best[1].contains(q))common.insert(q);
    }
};

struct Summary {
    string label;
    Wide middles{},eligible{},ambiguous{},ties{},cases{},multi{},paths{},loose{},looseCases{};
    Wide shared{},changed{},sharedSide{},changedSide{},scalar{},sameValue{},action{},falseValue{};
    Wide wrongFirst{},missedAlone{},misleadingBound{},wrongBound{},strict{},differentFirst{};
    Wide withdrawals{},checked{},empty{},lost{},restored{},robust{};
    Work work[Count]{};
    void stress(const Case& c,const Vector& prices,const Decisions& d){
        if(d.common.empty())return;
        std::set<U> rights;
        for(auto k:c.paths){
            auto pair=c.offers[k].q;
            for(U x:{pair.l,pair.u})if(!has(c.lead[0],x)&&!has(c.lead[1],x))rights.insert(x);
        }
        auto first=c.offers[*d.common.begin()].q;
        auto status=[&](U x){
            Decisions after(c,prices,x);
            if(after.best[0].empty()||after.best[1].empty())return 0;
            return after.common.empty()?1:2;
        };
        std::map<U,int> actual;
        for(U x:{first.l,first.u})if(std::all_of(d.common.begin(),d.common.end(),
                                  [&](U k){return has(c.offers[k].q,x);})){
            check(rights.contains(x),"erased lead");
            int s=actual[x]=status(x);
            ++checked;
            empty+=s==0;lost+=s==1;restored+=s==2;
        }
        bool stable=true;
        for(U x:rights){
            ++withdrawals;
            auto s=status(x);
            check(s==(actual.contains(x)?actual[x]:2),"withdrawal shortcut");
            stable&=s==2;
        }
        robust+=stable;
    }
    void audit(const Case& c,const Vector& reference,const Vector& ceilings){
        ++cases;multi+=c.b.width()>1;paths+=c.paths.size();
        Decisions d(c,reference),optimistic(c,ceilings);
        check(d.choice!=none,"missing best");
        strict+=reference[d.choice]>reference.front();
        wrongBound+=optimistic.choice!=d.choice;
        misleadingBound+=reference[optimistic.choice]<reference[d.choice];
        sameValue+=d.value[0]==d.value[1];
        action+=!d.common.empty();
        falseValue+=(d.value[0]==d.value[1]&&d.common.empty());
        missedAlone+=c.paths.front()==c.paths[c.split]&&d.common.empty();
        differentFirst+=(!d.common.empty()&&*d.best[0].begin()!=*d.best[1].begin());
        vector<U> alias(c.offers.size(),none);
        bool inexact=false,side=kind(c.lead[0],c.lead[1])<2;
        for(U i=0;i<c.paths.size();++i){
            check(reference[i]>0&&reference[i]<=ceilings[i],"invalid upper");
            loose+=reference[i]!=ceilings[i];inexact|=reference[i]!=ceilings[i];
            auto& first=alias[c.paths[i]];
            if(first==none)first=i;
            else{
                ++shared;
                bool diff=reference[i]!=reference[first];
                changed+=diff;sharedSide+=side;changedSide+=side&&diff;
                if(side&&c.b.width()==1){++scalar;check(!diff,"scalar shortcut");}
            }
        }
        looseCases+=inexact;
        stress(c,reference,d);
        // Rotate the method order. Include per-case allocation and teardown.
        for(U z=0;z<Count;++z){
            auto m=Method((z+cases)%Count);
            auto& w=work[m];
            Wide initial=clock_ns();
            Vector g=Price{c,w}.run(m);
            w.elapsed+=clock_ns()-initial;
            if(m==Ties||m==Positive){
                Decisions e(c,g);
                check(e.choice==d.choice,"incumbent path");
                for(U k=0;k<g.size();++k)check(!g[k]||g[k]==reference[k],"screened price");
                if(m==Ties)for(U s:{0u,1u})check(e.best[s]==d.best[s],"lost best tie");
                else wrongFirst+=e.best[0]!=d.best[0]||e.best[1]!=d.best[1];
            }else check(g==reference,"joint price mismatch");
        }
    }
};
}
