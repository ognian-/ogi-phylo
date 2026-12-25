// Independent unquotiented enumeration of file and one-refill orders.
// All 90 labelled productions at five names fit into two 64-bit words.
#include <algorithm>
#include <bit>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
namespace {
using U=unsigned;
using Wide=std::uint64_t;
struct Code {
    Wide lo{},hi{};
    Code operator|(Code q)const{return {lo|q.lo,hi|q.hi};}
    U fee(Code g)const{return std::popcount(lo&~g.lo)+std::popcount(hi&~g.hi);}
};
struct Request {
    U fee,id;
    std::vector<U> allowed;
    int rank(const std::vector<U>& prices)const{
        int least=1000,count=0;
        for(U j:allowed){
            int k=int(prices[j]);
            if(k<least){least=k;count=1;}
            else if(k==least)++count;
        }
        if(!count)throw std::runtime_error("empty family");
        return 128*(least+1)-count;
    }
};
struct Choice {
    int rank=1<<28;
    U k{};
};
}
int main(){
    U n,m,cases;
    while(std::cin>>n>>m>>cases){
        if(!cases||m<3||m>105||n<3||n>5)return 2;
        std::vector<Code> names(m);
        for(auto& q:names)std::cin>>q.lo>>q.hi;
        std::vector<std::vector<Request>> requests(m*m);
        for(U i=0;i<m;++i)for(U j=i+1;j<m;++j){
            Code g=names[i]|names[j];
            for(U k=0;k<m;++k){
                Request r{names[k].fee(g),k,{}};
                for(U h=0;h<m;++h)if(!names[h].fee(g|names[k]))r.allowed.push_back(h);
                requests[i*m+j].push_back(std::move(r));
            }
        }
        Wide unique=0,all=0,reverse=0,pure=0;
        std::vector<U> prices(m);
        std::vector<Choice> best(n*m*m);
        for(U row=0;row<cases;++row){
            for(auto& v:prices)if(!(std::cin>>v)||v>32)return 3;
            std::fill(best.begin(),best.end(),Choice{});
            for(U i=0;i<m;++i)for(U j=i+1;j<m;++j){
                auto* d=best.data()+n*(i*m+j);
                for(auto& q:requests[i*m+j]){
                    int rank=q.rank(prices);
                    for(U c=q.fee;c<n;++c)if(rank<d[c].rank)d[c]={rank,q.id};
                }
                std::copy_n(d,n,best.data()+n*(j*m+i));
            }
            for(U b=0;b<m;++b)for(U x=0;x<m;++x)if(b!=x)for(U y=x+1;y<m;++y)if(b!=y){
                auto* a=best.data()+n*(b*m+x);
                auto* c=best.data()+n*(b*m+y);
                all+=n-1;
                if(a[0].rank==c[0].rank)continue;
                unique+=n-1;
                for(U h=1;h<n;++h){
                    if(a[h].rank/128!=c[h].rank/128)continue;
                    if((a[0].rank<c[0].rank&&a[h].rank>c[h].rank)||
                       (a[0].rank>c[0].rank&&a[h].rank<c[h].rank)){
                        bool same=a[0].rank/128==c[0].rank/128&&a[0].rank/128==a[h].rank/128;
                        if(!reverse||(same&&!pure))
                            std::cout<<"witness "<<row<<' '<<b<<' '<<x<<' '<<y<<' '<<h<<' '
                                     <<a[0].rank<<' '<<c[0].rank<<' '<<a[h].rank<<' '<<c[h].rank<<'\n';
                        ++reverse;
                        pure+=same;
                    }
                }
            }
        }
        std::cout<<"result "<<all<<' '<<unique<<' '<<reverse<<' '<<pure<<'\n';
    }
    return !std::cin.eof();
}
