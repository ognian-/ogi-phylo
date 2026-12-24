// Fixed accepting chart. Stream updates only add named permissions.
// The incoming index is a separate, optional one-time cost.
#pragma once
#include <ctime>
#include <set>
#include <numeric>
#include <memory>
#include <sstream>
namespace {
using Vector=vector<N>;
Wide clock_ns(){
    timespec t;
    check(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0,"thread clock");
    return Wide(t.tv_sec)*1000000000+t.tv_nsec;
}
struct Epoch {
    Rights owned,active;
    Snapshot count;
};
struct Work {
    Wide reads{},inside{},seeds{},out_reads{},outside{},elapsed{};
};
struct Dirty {
    Rights in,out;
    explicit Dirty(size_t n):in(n),out(n){}
};
struct Receipt {
    Wide grants{},edges{},time{};
    vector<U> bought;
};
struct Parents {
    struct Entry {U p,j;};
    vector<U> offsets;
    vector<Entry> links;
    Wide bytes{},elapsed{};
    explicit Parents(const Graph& g){
        auto begin=clock_ns();
        offsets.assign(g.nodes.size()+1,0);
        for(auto [x,y]:g.arcs){++offsets[x+1];++offsets[y+1];}
        check(g.arcs.size()<none/2,"index size");
        std::partial_sum(offsets.begin(),offsets.end(),offsets.begin());
        links.resize(offsets.back());
        auto free=offsets;
        for(U p=0;p<g.nodes.size();++p){
            auto& v=g.nodes[p];
            for(U j=v.start;j<v.stop;++j){
                auto [x,y]=g.arcs[j];
                links[free[x]++]={p,j};
                links[free[y]++]={p,j};
            }
        }
        bytes=offsets.capacity()*sizeof(U)+links.capacity()*sizeof(Entry);
        elapsed=clock_ns()-begin;
    }
};
struct Flows {
    const Pricer& p;
    const Graph& g=p.g;
    const Parents& parents;
    explicit Flows(const Pricer& pr,const Parents& idx):p(pr),parents(idx){}
    Epoch initial()const{
        Epoch a{Rights(p.head.size()),Rights(g.arcs.size()),{}};
        a.owned[0]=1;
        for(U j=0;j<g.arcs.size();++j)a.active[j]=!p.tags[j];
        a.count=p.evaluate(a.owned,true);
        return a;
    }
    Receipt activate(const Epoch& a,const vector<U>& grants,Epoch& next)const{
        Wide then=clock_ns();
        next.owned=a.owned;
        next.active=a.active;
        Receipt r;
        for(U x:grants)if(!next.owned.at(x)){
            next.owned[x]=1;
            ++r.grants;
            r.bought.push_back(x);
            for(U i=p.head[x];i!=none;i=p.places[i].next){
                auto& w=p.places[i];
                check(!next.active[w.j]&&p.tags[w.j]==x,"bad activation");
                next.active[w.j]=1;
                ++r.edges;
            }
        }
        r.time=clock_ns()-then;
        return r;
    }
    Snapshot full(const Epoch& now,Work& w)const{
        Wide then=clock_ns();
        Snapshot s;
        s.in.resize(g.nodes.size());s.out.resize(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i){
            auto& v=g.nodes[i];
            if(v.start==v.stop)s.in[i]=1;
            for(U j=v.start;j<v.stop;++j)if(now.active[j]){
                auto [x,y]=g.arcs[j];
                addmul(s.in[i],s.in[x],s.in[y]);
                ++w.inside;
            }
        }
        s.total=s.in.back();s.out.back()=1;
        for(U i=id(g.nodes.size());i--;){
            auto& v=g.nodes[i];
            for(U j=v.start;j<v.stop;++j)if(now.active[j]){
                auto [x,y]=g.arcs[j];
                addmul(s.out[x],s.out[i],s.in[y]);
                addmul(s.out[y],s.out[i],s.in[x]);
            }
        }
        w.reads=w.out_reads=g.arcs.size();
        w.outside=2*w.inside;
        w.elapsed=clock_ns()-then;
        return s;
    }
    Snapshot delta(const Epoch& prior,const Epoch& next,const Receipt& r,
                   bool indexed,Dirty& changed,Work& w)const{
        auto& old=prior.count;
        Snapshot s;
        s.in.resize(g.nodes.size());s.out.resize(g.nodes.size());
        Vector di(g.nodes.size()),dout(g.nodes.size());
        // Indexed variant seeds new products on OLD counts, then propagates
        // changes through all enabled incoming edges, including these new ones.
        if(indexed)for(U x:r.bought)for(U k=p.head[x];k!=none;k=p.places[k].next){
            auto [i,j,unused]=p.places[k];
            auto [a,b]=g.arcs[j];
            addmul(di[i],old.in[a],old.in[b]);
            addmul(dout[a],old.out[i],old.in[b]);
            addmul(dout[b],old.out[i],old.in[a]);
            ++w.inside;w.seeds+=2;++w.reads;
        }
        for(U i=0;i<g.nodes.size();++i){
            auto& v=g.nodes[i];
            if(!indexed){
                // On an OLD edge x<y, use dx*old(y)+new(x)*dy.
                // New edges already see both updated children in this order.
                w.reads+=v.stop-v.start;
                for(U j=v.start;j<v.stop;++j)if(next.active[j]){
                    auto [x,y]=g.arcs[j];
                    if(!prior.active[j]){
                        addmul(di[i],s.in[x],s.in[y]);
                        addmul(dout[x],old.out[i],s.in[y]);
                        addmul(dout[y],old.out[i],s.in[x]);
                        ++w.inside;w.seeds+=2;
                    }else{
                        if(changed.in[x]){
                            addmul(di[i],di[x],old.in[y]);
                            addmul(dout[y],old.out[i],di[x]);
                            ++w.inside;++w.seeds;
                        }
                        if(changed.in[y]){
                            addmul(di[i],s.in[x],di[y]);
                            addmul(dout[x],old.out[i],di[y]);
                            ++w.inside;++w.seeds;
                        }
                    }
                }
            }
            s.in[i]=old.in[i]+di[i];
            if(!di[i])continue;
            changed.in[i]=1;
            if(indexed){
                auto begin=parents.offsets[i],end=parents.offsets[i+1];
                w.reads+=end-begin;
                for(U k=begin;k<end;++k){
                    auto [parent,j]=parents.links[k];
                    if(!next.active[j])continue;
                    auto [x,y]=g.arcs[j];
                    U other=x==i?y:x;
                    addmul(di[parent],di[i],other<i?s.in[other]:old.in[other]);
                    addmul(dout[other],old.out[parent],di[i]);
                    ++w.inside;++w.seeds;
                }
            }
        }
        // Every source term old(outside)*delta(sibling) is already present.
        // Add delta(outside)*new(sibling) once while descending.
        for(U i=id(g.nodes.size());i--;){
            s.out[i]=old.out[i]+dout[i];
            if(!dout[i])continue;
            changed.out[i]=1;
            auto& v=g.nodes[i];
            w.out_reads+=v.stop-v.start;
            for(U j=v.start;j<v.stop;++j)if(next.active[j]){
                auto [x,y]=g.arcs[j];
                addmul(dout[x],dout[i],s.in[y]);
                addmul(dout[y],dout[i],s.in[x]);
                w.outside+=2;
            }
        }
        s.total=s.in.back();
        return s;
    }
};

U activeCount(const Rights& r){return id(std::count(r.begin(),r.end(),uint8_t(1)));}

struct Plan {
    vector<vector<U>> streams;
    vector<U> first,small,medium,base;
    vector<std::pair<string,vector<U>>> extensions;
    explicit Plan(const Pricer& p,string dir,bool fresh){
        std::ifstream input(dir+"draws.tsv");
        string line;std::getline(input,line);
        vector<U> stops;
        U start=0;
        while(std::getline(input,line)){
            std::istringstream row(line);
            U stream,seed,arm,probe,draws;
            check(bool(row>>stream>>seed>>arm>>probe>>draws)&&probe==start&&stream==stops.size(),"stream order");
            if(fresh)check(arm==(stream<4?1:stream%2)&&seed==(stream<4?stream:4+(stream-4)/2),"fresh arms");
            else check(arm==stream%3&&seed==stream/3,"development arms");
            start+=draws;
            stops.push_back(start);
        }
        check(stops.size()==12&&input.eof(),"stream coverage");
        streams.resize(12);
        U slot=0;
        Rights seen(p.head.size());
        for(auto& d:p.packets){
            while(d.probe>=stops.at(slot))++slot;
            if(slot==(fresh?0u:1u)&&first.empty()&&d.q.both())first={d.q.l,d.q.u};
            for(U x:{d.q.l,d.q.u})if(x){
                streams[slot].push_back(x);
                if(slot==(fresh?0u:1u)&&medium.size()<2048&&!seen[x]){medium.push_back(x);seen[x]=1;}
            }
        }
        check(first.size()==2&&medium.size()==2048,"small grant cohorts");
        small.assign(medium.begin(),medium.begin()+128);
        auto merge=[](vector<U>& dest,const vector<U>& from){
            dest.insert(dest.end(),from.begin(),from.end());
        };
        for(auto& list:streams){
            std::sort(list.begin(),list.end());
            list.erase(std::unique(list.begin(),list.end()),list.end());
        }
        for(U i=0;i<4;++i)merge(base,streams[fresh?i:i*3+1]);
        for(U arm:{0u,1u}){
            string tag=arm?(fresh?"Y":"R"):"P";
            vector<U> pooled;
            for(U i=0;i<4;++i){
                auto list=streams[fresh?4+2*i+arm:3*i+2*arm];
                merge(pooled,list);
                extensions.emplace_back(tag+std::to_string(i),std::move(list));
            }
            extensions.emplace_back(tag+"-all",std::move(pooled));
        }
    }
};
}
