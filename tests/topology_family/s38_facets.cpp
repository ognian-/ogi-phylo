// Check a finite H-representation for every binary support on one to
// four sites. Each retained inequality is sharp on k independent points.
// Every vertex of the proposed outer region is attained by a cube tree.
#include "a38_vectors.hpp"
#include <set>
#include <string>

namespace {
using U=unsigned;
using N=std::uint64_t;
using Row=std::array<int,4>;
struct Rate {
    Row p;
    int rhs;
};
using Bank=std::vector<std::vector<Rate>>;
struct Counts {
    N supports{},facets{},constraints{},systems{},independent{},feasible{},vertices{},minimal{};
};

Row vector(U v) {
    return {int(cube38::get(v,0)),int(cube38::get(v,1)),
            int(cube38::get(v,2)),int(cube38::get(v,3))};
}
Row delta(U v,U x){
    Row r{};
    for(U i=0;i<4;++i)r[i]=int(cube38::get(v,i))-int(cube38::get(x,i));
    return r;
}
int dot(Row p,Row q){
    return std::inner_product(p.begin(),p.end(),q.begin(),0);
}
Row primitive(Row p){
    int g=0;
    for(int r:p)g=std::gcd(g,r);
    if(!g)throw std::runtime_error("zero normal");
    for(int& v:p)v/=g;
    return p;
}
// The first witness gives the intercept. Every additional witness
// increases the rank of the differences by one.
std::pair<int,cube38::V> witnesses(const cube38::V& front,Row p,U k){
    int rhs=1<<25;
    for(U v:front)rhs=std::min(rhs,dot(p,vector(v)));
    cube38::V terms;
    std::array<Row,4> basis{};
    for(U v:front){
        if(dot(p,vector(v))!=rhs)continue;
        if(terms.empty()){terms.push_back(v);continue;}
        Row r=delta(v,terms.front());
        for(U j=0;j<k;++j){
            if(!r[j])continue;
            if(!basis[j][j]){
                basis[j]=primitive(r);
                terms.push_back(v);
                break;
            }
            int q=r[j];
            for(U h=j;h<k;++h)r[h]=basis[j][j]*r[h]-q*basis[j][h];
        }
        if(terms.size()==k)break;
    }
    return {rhs,terms};
}

std::set<Row> menu(U k){
    const std::vector<std::vector<std::string>> shapes={
        {},{"1"},{"11"},{"111","112"},
        {"1111","1112","1113","1122","1123","1124","2223","2233"}};
    std::set<Row> rates;
    for(const auto& item:shapes[k]){
        Row p{};
        for(U j=0;j<k;++j)p[j]=item[j]-'0';
        do {rates.insert(p);}while(std::next_permutation(p.begin(),p.begin()+k));
    }
    return rates;
}

// Inputs have weights at most four, and at most one column of prices at
// most 4*15. The determinant and all subsequent tests fit signed int.
int det(Row a,Row b,Row c,Row d){
    return (a[0]*b[1]-a[1]*b[0])*(c[2]*d[3]-c[3]*d[2])
          -(a[0]*b[2]-a[2]*b[0])*(c[1]*d[3]-c[3]*d[1])
          +(a[0]*b[3]-a[3]*b[0])*(c[1]*d[2]-c[2]*d[1])
          +(a[1]*b[2]-a[2]*b[1])*(c[0]*d[3]-c[3]*d[0])
          -(a[1]*b[3]-a[3]*b[1])*(c[0]*d[2]-c[2]*d[0])
          +(a[2]*b[3]-a[3]*b[2])*(c[0]*d[1]-c[1]*d[0]);
}
struct Vertices {
    const std::vector<Rate>& rows;
    const cube38::V& front;
    Counts& counts;
    U k;
    std::set<U> found;
    Row column[4]{};
    Row costs{};

    void systems(U level,U start){
        if(k>4)throw std::runtime_error("arity");
        if(level<k){
            for(U i=start;i+k-level<=rows.size();++i){
                for(U j=0;j<k;++j)column[j][level]=rows[i].p[j];
                costs[level]=rows[i].rhs;
                systems(level+1,i+1);
            }
            return;
        }
        ++counts.systems;
        const auto& [a,b,c,d]=column;
        int divisor=det(a,b,c,d);
        if(!divisor)return;
        ++counts.independent;
        Row v={det(costs,b,c,d),det(a,costs,c,d),det(a,b,costs,d),det(a,b,c,costs)};
        int sign=divisor<0?-1:1;
        divisor*=sign;
        for(U j=0;j<4;++j)v[j]*=sign;
        for(const Rate& r:rows)if(dot(v,r.p)<divisor*r.rhs)return;
        ++counts.feasible;
        U code=0;
        for(U j=0;j<4;++j){
            if(j>=k){
                if(v[j]!=0)throw std::runtime_error("nonzero padding");
                continue;
            }
            if(v[j]%divisor||v[j]<divisor||v[j]>8*divisor)
                throw std::runtime_error("unattained fractional corner");
            code+=U(v[j]/divisor)<<(4*j);
        }
        if(found.insert(code).second&&!std::binary_search(front.begin(),front.end(),code))
            throw std::runtime_error("missing spanning vector");
    }
    void check(){
        for(U j=k;j<4;++j)column[j][j]=1;
        systems(0,0);
        if(found.empty())throw std::runtime_error("empty convex region");
        counts.vertices+=found.size();
    }
};

U compress(U word,U mask){
    U result=0,place=1;
    for(U t=mask;t;t&=t-1){
        if(word&(t&-t))result|=place;
        place<<=1;
    }
    return result;
}
void project(U w,U mask,const Bank& prices,std::vector<Rate>& rows){
    U support=0;
    for(U t=w;t;t&=t-1)support|=1u<<compress(std::countr_zero(t),mask);
    for(const auto& [rate,rhs]:prices[support]){
        Row p{};
        U j=0;
        for(U t=mask;t;t&=t-1)p[std::countr_zero(t)]=rate[j++];
        rows.push_back({p,rhs});
    }
}
void run(){
    cube38::Catalogue cat;
    Bank all(65536);
    for(U k=1;k<=4;++k){
        Counts c;
        auto candidates=menu(k);
        for(U w=1;w<(1u<<(1u<<k));w+=2){
            bool active=true;
            for(U i=0;i<k;++i)if(cube38::drop(w,i)==w)active=false;
            if(!active)continue;
            ++c.supports;
            const auto& f=cat.front[w/2];
            if(k<4)for(U v:f)if(v>>(4*k))throw std::runtime_error("inactive direction");
            c.minimal+=f.size();
            for(auto p:candidates){
                auto [rhs,b]=witnesses(f,p,k);
                if(b.size()!=k)continue;
                all[w].push_back({p,rhs});
                ++c.facets;
                std::cout<<"facet "<<k<<" "<<w;
                for(auto v:p)std::cout<<" "<<v;
                std::cout<<" "<<rhs;
                for(auto t:b)std::cout<<" "<<t;
                std::cout<<'\n';
            }
            std::vector<Rate> rows;
            for(U mask=1;mask<(1u<<k);++mask)project(w,mask,all,rows);
            c.constraints+=rows.size();
            Vertices{rows,f,c,k,{}}.check();
        }
        std::cout<<"census "<<k<<" "<<c.supports<<" "<<c.minimal<<" "<<c.facets
                 <<" "<<c.constraints<<" "<<c.systems<<" "<<c.independent
                 <<" "<<c.feasible<<" "<<c.vertices<<'\n';
    }
}
}
int main() try {
    run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
