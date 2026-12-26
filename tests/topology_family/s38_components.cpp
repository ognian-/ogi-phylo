// Independent lower check for the four-site Pareto census. In a connected
// cube superset W, deleting every edge in directions D leaves c components.
// Every tree spanning W must pay at least c-1 edges in those directions.
// Compare the resulting necessary conditions to the leaf-addition chart.
#include "a38_vectors.hpp"

namespace {
using U=unsigned;
using N=std::uint64_t;
struct Lower {
    std::array<std::uint8_t,512> cost;
    U sum=40;
};
constexpr U side[4]={0xaaaa,0xcccc,0xf0f0,0xff00};
U component_count(U w,U removed){
    U n=0;
    while(w){
        U seen=w&-w;
        while(true){
            U fresh=seen;
            for(U i=0;i<4;++i)if(!(removed>>i&1)){
                U d=1u<<i;
                fresh|=((seen&side[i])>>d)|((seen&~side[i])<<d);
            }
            fresh&=w;
            if(fresh==seen)break;
            seen=fresh;
        }
        w^=seen;
        ++n;
    }
    return n;
}
U index(U a,U b,U c){
    return 64*(a-1)+8*(b-1)+(c-1);
}
U projected(U w,U k){
    U answer=0;
    for(U t=w;t;t&=t-1)answer|=1u<<(std::countr_zero(t)&k);
    return answer>>1;
}
struct Record {
    N supports{},connected{},entries{},possible{},below{},joint{};
};
void compare(){
    cube38::Catalogue reference;
    std::vector<Lower> bounds(32768);
    std::array<Record,5> counts{};
    for(int u=32767;u>=0;--u){
        U w=2*u+1,active=0;
        for(U i=0;i<4;++i)if(w&side[i])active|=1<<i;
        U k=std::popcount(active);
        Record& stats=counts[k];
        ++stats.supports;
        Lower& v=bounds[u];
        v.cost.fill(9);
        if(component_count(w,0)==1){
            ++stats.connected;
            int rhs[16];
            for(U s=0;s<16;++s)rhs[s]=int(component_count(w,s))-1;
            for(int a=1;a<=8;++a)for(int b=1;b<=8;++b)for(int c=1;c<=8;++c){
                int left[]={0,a,b,a+b,c,a+c,b+c,a+b+c};
                int other=1;
                for(U q=0;q<8;++q){
                    if(left[q]<rhs[q]){other=9;break;}
                    other=std::max(other,rhs[q+8]-left[q]);
                }
                if(other<=8)v.cost[index(a,b,c)]=other;
            }
        }
        // Minimize the necessary condition over all connected supersets.
        for(U more=32767^u;more;more&=more-1){
            auto& sup=bounds[u|(more&-more)];
            for(U i=0;i<512;++i)v.cost[i]=std::min(v.cost[i],sup.cost[i]);
        }
        for(U a=1;a<=8;++a)for(U b=1;b<=8;++b)for(U c=1;c<=8;++c){
            U i=index(a,b,c),d=v.cost[i];
            if(d!=std::max(1u,U(reference.cap[u].need[i])))throw std::runtime_error("budget discrepancy");
            stats.entries+=8;
            stats.possible+=9-d;
            if(d<=8)v.sum=std::min(v.sum,a+b+c+d+k-4);
        }
        if(v.sum!=reference.cap[u].price)throw std::runtime_error("scalar discrepancy");
    }
    // A triple is the projection onto all but one coordinate. Check all
    // four projections using independent bit reindexing and the new table.
    for(U u=0;u<bounds.size();++u){
        U w=2*u+1;
        if(std::any_of(side,side+4,[w](U x){return !(w&x);}))continue;
        U sub[4];
        for(U j=0;j<4;++j)sub[j]=projected(w,15^(1u<<j));
        auto& v=bounds[u];
        for(U a=1;a<=8;++a)for(U b=1;b<=8;++b)for(U c=1;c<=8;++c){
            U i=index(a,b,c),first=1;
            for(U t:sub)first=std::max(first,U(bounds[t].cost[i]));
            if(first>v.cost[i])throw std::runtime_error("projection discrepancy");
            // A threshold of nine means this prefix is impossible,
            // including when a larger tree pays more than eight at d.
            bool admitted=v.cost[i]<=8;
            for(U d:{8u,9u,320u})
                if((reference.failure(w,a,b,c,d)==0)!=admitted)
                    throw std::runtime_error("oversized physical charge");
            for(U d=first;d<v.cost[i];++d){
                U stage=4+(a+b+c+d>=v.sum);
                if(reference.failure(w,a,b,c,d)!=stage)throw std::runtime_error("stage discrepancy");
                if(stage==4)++counts[4].below;
                else ++counts[4].joint;
            }
        }
    }
    if(counts[4].joint!=55863||counts[4].below!=122058)throw std::runtime_error("different census");
    std::cout<<"active\tsupports\tconnected\tbudgets\tfeasible\tbelow_price\tjoint\n";
    for(U k=0;k<=4;++k){
        auto v=counts[k];
        std::cout<<k<<'\t'<<v.supports<<'\t'<<v.connected<<'\t'<<v.entries<<'\t'<<v.possible
                 <<'\t'<<v.below<<'\t'<<v.joint<<'\n';
    }
}
}
int main() try {
    compare();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
