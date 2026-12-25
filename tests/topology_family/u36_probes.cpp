// Frozen topology probes. A full, ordered canonical byte string is the
// equality key. Hash collisions never identify two distinct physical names.
#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
using namespace std;
using U=uint64_t;
using Mask=unsigned __int128;
using Dist=array<int,4>;
constexpr int n=95, m=5;
Mask read_mask(){
    U a,b;
    if(!(cin>>a>>b))throw runtime_error("truncated mask");
    return (Mask(b)<<64)|a;
}
Mask low(Mask a){return a&-a;}
int id(Mask a){return U(a)?countr_zero(U(a)):64+countr_zero(U(a>>64));}
const Mask all=(Mask(1)<<n)-1;
array<U,4> panels;
array<U,m> originals;
array<U,n> first,second,third;
vector<pair<Mask,U>> clades;

struct Node{int a,b;Mask mask;};
struct Tree{
    array<Node,2*n> a;
    int size=0;
    int leaf(int v){a[size]={-1,-1,Mask(1)<<v};return size++;}
    int link(int u,int v){
        if(u<0)return v;
        if(v<0)return u;
        const Mask x=a[u].mask,y=a[v].mask;
        assert(!(x&y) && size<2*n);
        if(low(x)>low(y))swap(u,v);
        a[size]={u,v,x|y};
        return size++;
    }
    void build(vector<Mask> sets){
        sort(sets.begin(),sets.end());
        array<int,n> tips;
        size=0;
        for(int i=0;i<n;++i)tips[i]=leaf(i);
        for(auto x:sets){
            int i=id(x),l=tips[i];
            assert(x!=a[l].mask);
            int j=id(x^a[l].mask);
            tips[i]=link(l,tips[j]);
            assert(a[tips[i]].mask==x);
        }
        assert(size==2*n-1 && a[size-1].mask==all);
    }
    int prune(const Tree& t,int root,Mask cut,Mask flip=0){
        auto x=t.a[root];
        if(!(x.mask&~cut))return -1;
        if(x.a<0)return leaf(id(x.mask&flip?x.mask^flip:x.mask));
        int l=prune(t,x.a,cut,flip),r=prune(t,x.b,cut,flip);
        return link(l,r);
    }
};
struct State{U x,y,z;Mask mask;};
struct Encode{
    string bytes=string(2*n-1,' ');
    size_t pos=0;
    U response=0;
    Mask graft=0;
    int edge=-1;
    State simple(int i){
        bytes[pos++]=char(i+1);
        return {first[i],second[i],third[i],Mask(1)<<i};
    }
    State combine(State x,State y){
        const State z{x.x|y.x,x.y|y.y,x.z|y.z,x.mask|y.mask};
        response|=z.x&z.y&~z.z;
        for(auto [mask,bit]:clades)if(mask==z.mask)response|=bit;
        return z;
    }
    State branch(){
        if(low(graft)==graft)return simple(id(graft));
        bytes[pos++]=0;
        auto x=simple(id(graft));
        return combine(x,simple(id(graft-low(graft))));
    }
    State emit(const Tree&t,int r){
        const auto x=t.a[r];
        if(r==edge){
            edge=-1;
            bytes[pos++]=0;
            if(low(graft)<low(x.mask)){
                auto u=branch();
                return combine(u,emit(t,r));
            }
            auto u=emit(t,r);
            return combine(u,branch());
        }
        if(x.a<0)return simple(id(x.mask));
        bytes[pos++]=0;
        int a=x.a,b=x.b;
        if(edge>=0 && low(graft)<low(x.mask) && (t.a[b].mask&t.a[edge].mask)==t.a[edge].mask)
            swap(a,b);
        auto u=emit(t,a);
        return combine(u,emit(t,b));
    }
    void code(const Tree& t,int target,Mask moving){
        pos=0;response=0;edge=target;graft=moving;
        auto state=emit(t,t.size-1);
        assert(pos==2*n-1 && edge<0 && state.mask==all);
    }
} enc;
struct Value{
    int phase;
    U code;
    Dist d;
};
unordered_map<string,Value> past;
set<string> unchanged;
map<Dist,U> raw,unique_names,fresh;
set<Dist> examples;
U skip_count=0,overlap=0,prior_names=0;
Dist compare(int i,U code){
    auto z=originals;z[i]=code;
    Dist v;v.fill(100);
    for(int a=0;a<m;++a)for(int b=0;b<a;++b)for(int j=0;j<4;++j)
        v[j]=min(v[j],popcount((z[a]^z[b])&panels[j]));
    return v;
}
void score(int p,int i,const Tree&t,int edge=-1,Mask moving=0){
    enc.code(t,edge,moving);
    if(unchanged.count(enc.bytes)){++skip_count;return;}
    Dist d=compare(i,enc.response);
    ++raw[d];
    auto [it,inserted]=past.try_emplace(enc.bytes,Value{p,enc.response,d});
    Value &v=it->second;
    assert(v.code==enc.response);
    const bool earlier=v.phase!=p;
    const bool repeat=earlier && v.phase==-p;
    if(earlier)++overlap;
    if(!inserted && (!earlier||repeat)){
        --unique_names[v.d];
        if(!earlier)--fresh[v.d];
        for(int j=0;j<4;++j)d[j]=min(d[j],v.d[j]);
    }else if(!inserted)++prior_names;
    v.phase=inserted||!earlier?p:-p;
    v.d=d;
    ++unique_names[d];
    if(!earlier)++fresh[d];
    if(examples.insert(d).second){
        cout<<"sample "<<p<<' '<<i<<' '<<enc.response;
        for(unsigned char c:enc.bytes)cout<<' '<<int(c);
        cout<<'\n';
    }
}
int main(){
    int q;
    cin>>q;
    assert(q<64);
    for(int j=0;j<q;++j){
        int kind;cin>>kind;
        U bit=U(1)<<j;
        if(kind==1)clades.emplace_back(read_mask(),bit);
        else{
            first[id(read_mask())]|=bit;
            second[id(read_mask())]|=bit;
            third[id(read_mask())]|=bit;
        }
    }
    for(U& v:panels)cin>>v;
    array<Tree,m> base;
    array<vector<Mask>,m> sets;
    for(int i=0;i<m;++i){
        for(int j=0;j<n-1;++j)sets[i].push_back(read_mask());
        base[i].build(sets[i]);
        enc.code(base[i],-1,0);
        unchanged.insert(enc.bytes);
        originals[i]=enc.response;
        cout<<"base "<<i<<' '<<enc.response<<'\n';
    }
    assert(unchanged.size()==m);
    for(int p=1;p<=5;++p){
        raw.clear();fresh.clear();unique_names.clear();examples.clear();
        skip_count=overlap=prior_names=0;
        if(p==5)past.reserve(4400000);
        for(int i=0;i<m;++i){
            auto& t=base[i];
            if(p==2){
                for(int j=n;j<t.size;++j){
                    int a=t.a[j].a,b=t.a[j].b;
                    for(auto x:{a,b})if(x>=n){
                        int w=x==a?b:a;
                        for(auto y:{t.a[x].a,t.a[x].b}){
                            auto h=sets[i];
                            *find(h.begin(),h.end(),t.a[x].mask)=t.a[w].mask|t.a[y].mask;
                            Tree u;u.build(h);score(p,i,u);
                        }
                    }
                }
            }else if(p==3){
                for(int j=0;j<n;++j){
                    Tree u;Mask x=Mask(1)<<j;u.prune(t,t.size-1,x);
                    for(int e=0;e<u.size;++e)score(p,i,u,e,x);
                }
            }else for(int j=0;j<n;++j)for(int k=0;k<j;++k){
                Mask x=(Mask(1)<<j)|(Mask(1)<<k);
                Tree u;
                if(p==1){u.prune(t,t.size-1,0,x);score(p,i,u);}
                else if((find(sets[i].begin(),sets[i].end(),x)!=sets[i].end())==(p==4)){
                    u.prune(t,t.size-1,x);
                    for(int e=0;e<u.size;++e)score(p,i,u,e,x);
                }
            }
        }
        cout<<"stage "<<p<<' '<<skip_count<<' '<<overlap<<' '<<prior_names<<' '<<past.size()<<'\n';
        int h=0;
        for(auto z:{&raw,&unique_names,&fresh}){
            for(auto& [d,names]:*z)if(names){
                cout<<"bin "<<p<<' '<<h;
                for(auto x:d)cout<<' '<<x;
                cout<<' '<<names<<'\n';
            }
            ++h;
        }
        cout<<flush;
    }
}
