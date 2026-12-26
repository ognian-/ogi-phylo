// Census the word supports of all physical binary site quartets. The two
// halves overlap in their arrays of masks, never in the chosen site tuple.
#include "a38_vectors.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U=unsigned;
using N=std::uint64_t;
struct Bin {
    N total{};
    std::array<U,4> first{};
};
template<U K>
void run(U n,U m,U plans,const cube38::Catalogue* catalogue){
    using Mask=std::array<N,K>;
    using Pair=std::array<Mask,4>;
    std::vector<Mask> sets(m);
    std::vector<Pair> both(m*m);
    std::vector<Bin> bins(1<<16);
    std::vector<U> sites(m);
    for(U i=0;i<m;++i){
        std::string letters;
        if(!(std::cin>>sites[i]>>letters)||letters.size()!=n||letters.front()!='0'
           ||(i&&sites[i-1]>=sites[i]))throw std::runtime_error("physical site");
        U ones=0;
        for(U j=0;j<n;++j){
            if(letters[j]=='1'){
                sets[i][j/64]|=N(1)<<(j%64);
                ++ones;
            }else if(letters[j]!='0')throw std::runtime_error("bad state");
        }
        if(ones<2||ones+2>n)throw std::runtime_error("trivial split");
        for(U j=0;j<i;++j){
            auto& p=both[j*m+i];
            for(U w=0;w<K;++w){
                N a=sets[j][w],b=sets[i][w];
                p[0][w]=~(a|b);
                p[1][w]=a&~b;
                p[2][w]=b&~a;
                p[3][w]=a&b;
            }
        }
    }
    using Plan=std::vector<U>;
    std::vector<Plan> prices(m,Plan(plans));
    struct Record {
        std::array<N,6> counts{};
        std::array<std::array<U,5>,6> first{};
    };
    std::vector<Record> methods(plans);
    // Retain every physical failure after the complete and floor controls.
    std::vector<std::array<U,7>> bad;
    for(U k=0;k<plans;++k)for(U i=0;i<m;++i){
        auto& p=prices[i][k];
        if(!(std::cin>>p)||p<1||p>n)throw std::runtime_error("budget");
    }
    for(U a=0;a<m;++a)for(U b=a+1;b<m;++b){
        auto& p=both[a*m+b];
        for(U c=b+1;c<m;++c)for(U d=c+1;d<m;++d){
            auto& q=both[c*m+d];
            // Padding has pattern zero, which is already the reference.
            U support=1;
            for(U y=0;y<4;++y)for(U x=0;x<4;++x){
                if(!x&&!y)continue;
                N hit=0;
                for(U w=0;w<K;++w)hit|=p[x][w]&q[y][w];
                if(hit)support|=1u<<(x+4*y);
            }
            auto& r=bins[support];
            if(!r.total)r.first={sites[a],sites[b],sites[c],sites[d]};
            ++r.total;
            for(U k=0;k<plans;++k){
                auto& plan=methods[k];
                U stage=catalogue->failure(support,prices[a][k],prices[b][k],prices[c][k],prices[d][k]);
                if(!plan.counts[stage]++)plan.first[stage]={support,sites[a],sites[b],sites[c],sites[d]};
                if(k>=2&&stage){
                    if(bad.size()>=100000)throw std::runtime_error("physical counterexample budget");
                    bad.push_back({k,stage,support,sites[a],sites[b],sites[c],sites[d]});
                }
            }
        }
    }
    if(plans){
        for(U k=0;k<plans;++k){
            const auto& plan=methods[k];
            for(U s=0;s<6;++s){
                std::cout<<k<<'\t'<<s<<'\t'<<plan.counts[s];
                for(U j:plan.first[s])std::cout<<'\t'<<j;
                std::cout<<'\n';
            }
        }
        for(const auto& item:bad){
            std::cout<<"failure";
            for(U v:item)std::cout<<'\t'<<v;
            std::cout<<'\n';
        }
        return;
    }
    std::cout<<"support\tcases\ta\tb\tc\td\n";
    for(U i=0;i<bins.size();++i)if(bins[i].total){
        auto& t=bins[i];
        std::cout<<i<<'\t'<<t.total;
        for(U j:t.first)std::cout<<'\t'<<j;
        std::cout<<'\n';
    }
}
}
int main(int argc,char** argv) try {
    std::string mode=argc>1?argv[1]:"sites";
    if(argc>2||(mode!="sites"&&mode!="fronts"&&mode!="paid"))throw std::runtime_error("mode");
    if(mode=="fronts"){
        cube38::Catalogue().report(std::cout);
        return 0;
    }
    U n,m;
    if(!(std::cin>>n>>m)||n<4||n>320||m<4||m>512)throw std::runtime_error("panel");
    if(mode=="paid"){
        U plans;
        if(!(std::cin>>plans)||!plans||plans>256)throw std::runtime_error("plans");
        cube38::Catalogue check;
        run<5>(n,m,plans,&check);
    }
    else if(n<=192)run<3>(n,m,0,nullptr);
    else if(n<=256)run<4>(n,m,0,nullptr);
    else run<5>(n,m,0,nullptr);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
