// Four-dimensional cube. Each tree direction count occupies one nibble.
// States u stand for the vertex set w = 1 + 2*u, including the reference.
#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace cube38 {
using U=unsigned;
using V=std::vector<U>;
constexpr U sets=1<<15;
constexpr U inc(U j){ return 1u<<(4*j); }
constexpr U get(U x,U j){ return (x>>(4*j))&15; }
constexpr U total(U x){ return get(x,0)+get(x,1)+get(x,2)+get(x,3); }
constexpr bool covers(U x,U y){
    for(U i=0;i<4;++i)if(get(x,i)<get(y,i))return false;
    return true;
}
constexpr U drop(U w,U i){
    constexpr U one[]={0xaaaa,0xcccc,0xf0f0,0xff00};
    return ((w&one[i])>>(1u<<i))|(w&~one[i]);
}

struct Table {
    // At positive caps a,b,c the value is the minimum needed in coordinate d.
    std::array<std::uint8_t,512> need;
    U price=16;
    static constexpr U index(U a,U b,U c){
        return ((std::min(a,8u)-1)*8+std::min(b,8u)-1)*8+std::min(c,8u)-1;
    }
    void install(U x){
        U i=index(std::max(1u,get(x,0)),std::max(1u,get(x,1)),std::max(1u,get(x,2)));
        if(need[i]>get(x,3))need[i]=get(x,3);
        price=std::min(price,total(x));
    }
    void close(){
        for(U j=0;j<512;++j){
            for(U k:{1u,8u,64u})if((j/k)%8)need[j]=std::min(need[j],need[j-k]);
        }
    }
};

struct Catalogue {
    std::vector<Table> cap;
    std::vector<V> front;
    V fixed;
    Catalogue():cap(sets),front(sets),fixed(sets){
        // Delete a nonzero leaf. Conversely each addition attaches that
        // vertex by exactly one edge to an already connected subtree.
        std::vector<V> tree(sets);
        V stamp(1<<16);
        tree[0].push_back(0);
        for(U u=1;u<sets;++u){
            for(U tips=u;tips;tips&=tips-1){
                U bit=tips&-tips,x=1+std::countr_zero(tips);
                for(U i=0;i<4;++i)if((1+2*u)>>(x^(1u<<i))&1){
                    for(U v:tree[u^bit]){
                        U z=v+inc(i);
                        if(stamp[z]!=u){
                            stamp[z]=u;
                            tree[u].push_back(z);
                        }
                    }
                }
            }
        }
        // Every superset candidate has strictly larger total than a
        // spanning tree on this exact vertex set. Sort by increasing
        // total before rejecting vectors dominated by earlier entries.
        for(int p=sets-1;p>=0;--p){
            U u=p;
            fixed[u]=tree[u].size();
            V pool;
            for(U rest=sets-1-u;rest;rest&=rest-1){
                const V& other=front[u|(rest&-rest)];
                pool.insert(pool.end(),other.begin(),other.end());
            }
            std::sort(pool.begin(),pool.end(),[](U x,U y){
                return total(x)!=total(y)?total(x)<total(y):x<y;
            });
            pool.erase(std::unique(pool.begin(),pool.end()),pool.end());
            auto& out=front[u];
            out=std::move(tree[u]);
            for(U v:pool){
                if(std::none_of(out.begin(),out.end(),[v](U x){return covers(v,x);}))out.push_back(v);
            }
            std::sort(out.begin(),out.end());
            cap[u].need.fill(9);
            for(U v:out)cap[u].install(v);
            cap[u].close();
            if(out.empty()||cap[u].price<std::popcount(u)+0u)throw std::runtime_error("front");
        }
    }
    // Returns the first inadequate condition at a failing positive cap.
    // 1 pair, 2 triple price, 3 triple joint, 4 full price, 5 full joint.
    U failure(U w,U a,U b,U c,U d)const{
        U idx=Table::index(a,b,c);
        // Nine denotes an impossible prefix. A physical column can
        // cost more than eight on a larger tree. Do not let that cost
        // buy feasibility for the other three columns.
        const U last=std::min(d,8u);
        if(last>=cap[w/2].need[idx])return 0;
        U budget[]={a,b,c,d};
        U sum=a+b+c+d,why=sum<cap[w/2].price?4:5;
        for(U i=0;i<4;++i){
            U x=drop(w,i);
            const Table& v=cap[x/2];
            if(last<v.need[idx])why=std::min(why,sum-budget[i]<v.price?2u:3u);
            for(U j=0;j<i;++j){
                if(sum-budget[i]-budget[j]<cap[drop(x,j)/2].price)return 1;
            }
        }
        return why;
    }
    bool midpoint(U u,U v)const{
        for(U x:front[u])for(U y:front[u]){
            bool ok=true;
            for(U i=0;i<4;++i)if(get(x,i)+get(y,i)>2*get(v,i)){ok=false;break;}
            if(ok)return true;
        }
        return false;
    }
    static V prices(){
        V options;
        for(U m=2;m<=4;++m)for(U a=1;a<=m;++a)for(U b=1;b<=m;++b)
            for(U c=1;c<=m;++c)for(U d=1;d<=m;++d)if(std::max({a,b,c,d})==m)
                options.push_back(a+16*b+256*c+4096*d);
        return options;
    }
    static U value(U x,U price){
        U z=0;
        for(U i=0;i<4;++i)z+=get(x,i)*get(price,i);
        return z;
    }
    using Flag=std::uint64_t;
    static Flag shape(U price){
        std::array<U,4> y={get(price,0),get(price,1),get(price,2),get(price,3)};
        std::sort(y.begin(),y.end());
        U k=0;
        for(U a=1;a<=4;++a)for(U b=a;b<=4;++b)for(U c=b;c<=4;++c)for(U d=c;d<=4;++d){
            if(std::gcd(std::gcd(a,b),std::gcd(c,d))>1)continue;
            if(y==std::array<U,4>{a,b,c,d})return Flag(1)<<k;
            ++k;
        }
        return 0;
    }
    static auto codes(){
        std::vector<std::pair<U,Flag>> result;
        for(U w:prices())if(Flag f=shape(w))result.emplace_back(w,f);
        return result;
    }
    Flag separate(U u,U v)const{
        if(midpoint(u,v))return 0;
        static const auto ps=codes();
        Flag mask=0;
        for(auto [weight,bit]:ps){
            if(mask&bit)continue;
            U cost=value(v,weight);
            bool useful=true;
            for(U x:front[u])if(value(x,weight)<=cost){useful=false;break;}
            if(useful)mask|=bit;
        }
        if(!mask)throw std::runtime_error("unclassified cap");
        return mask;
    }
    void report(std::ostream& out)const{
        // For each active support test all finite caps through eight.
        // Count only failures passing every proper joint test.
        for(U u=0;u<sets;++u){
            U w=1+2*u;
            bool full=true;
            for(U i=0;i<4;++i)full&=drop(w,i)!=w;
            if(!full)continue;
            U scalar=0,exact=0,above=0,first=0,two=0;
            std::vector<Flag> failures;
            for(U a=1;a<=8;++a)for(U b=1;b<=8;++b)for(U c=1;c<=8;++c){
                U stop=cap[u].need[Table::index(a,b,c)];
                for(U d=1;d<stop&&d<=8;++d){
                    U reason=failure(w,a,b,c,d);
                    if(reason==4)++scalar;
                    if(reason==5){
                        if(a+b+c+d==cap[u].price)++exact;
                        else ++above;
                        U v=a+16*b+256*c+4096*d;
                        Flag receipt=separate(u,v);
                        if(!receipt)++two;
                        failures.push_back(v);
                        failures.push_back(receipt);
                        if(!first||total(v)<total(first))first=v;
                    }
                }
            }
            out<<w<<'\t'<<fixed[u]<<'\t'<<scalar<<'\t'<<exact<<'\t'<<above<<'\t'<<two<<'\t'<<first;
            for(U v:failures)out<<'\t'<<v;
            for(U v:front[u])out<<'\t'<<v;
            out<<'\n';
        }
    }
};
}
