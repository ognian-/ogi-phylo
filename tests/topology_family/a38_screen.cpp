// Apply the positive facets once per set of distinct binary patterns.
// Include the two- and three-site projections. A separate integer check
// handles the two d10 cases for which no four-site price suffices.
#include <array>
#include <bitset>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U=unsigned;
using N=std::uint64_t;
using Mask=std::bitset<320>;
using Group=std::array<Mask,4>;
using Four=std::array<U,4>;
using Counts=std::array<N,5>;

struct Rate {
    Four weight{};
    U rhs{};
};
struct Screen {
    std::vector<std::vector<Rate>> prices;
    std::vector<std::vector<U>> cost;
    Counts selections{},tests{};
    std::vector<Counts> failures;

    explicit Screen(const char* filename): prices(65536){
        std::ifstream input(filename);
        if(!input)throw std::runtime_error("cannot open facet file");
        std::string line;
        while(std::getline(input,line)){
            std::istringstream read(line);
            std::string name;
            U arity,w;
            if(!(read>>name)||name=="census")continue;
            if(name!="facet"||!(read>>arity>>w)||arity<1||arity>4||w>=prices.size()||!(w&1))
                throw std::runtime_error("facet header");
            Rate row;
            for(U i=0;i<4;++i){
                U x;
                if(!(read>>x)||x>4||bool(x)!=(i<arity))throw std::runtime_error("invalid rate");
                row.weight[i]=x;
            }
            if(!(read>>row.rhs)||!row.rhs||row.rhs>60)throw std::runtime_error("invalid intercept");
            prices[w].push_back(row);
        }
    }
    void apply(U k,U w,U a,U b,U c=0,U d=0){
        ++selections[k];
        tests[k]+=prices[w].size();
        for(const auto& [p,rhs]:prices[w]){
            for(U i=0;i<failures.size();++i){
                U paid=p[0]*cost[a][i]+p[1]*cost[b][i]+p[2]*cost[c][i]+p[3]*cost[d][i];
                failures[i][k]+=paid<rhs;
            }
        }
    }
    void run(){
        U n,m,plans;
        if(!(std::cin>>n>>m>>plans)||n<4||n>320||m<4||m>512||!plans||plans>256)
            throw std::runtime_error("panel");
        cost.assign(m,std::vector<U>(plans));
        failures.resize(plans);
        std::vector<Mask> sets(m);
        std::vector<Group> pairs(m*m);
        for(U i=0;i<m;++i){
            std::string s;
            if(!(std::cin>>s)||s.size()!=n||s[0]!='0')throw std::runtime_error("binary column");
            sets[i]=Mask(s);
            if(sets[i].count()<2||sets[i].count()+2>n)throw std::runtime_error("uninformative");
            for(U j=0;j<i;++j){
                const auto& a=sets[j];
                const auto& b=sets[i];
                if(a==b)throw std::runtime_error("duplicate representative");
                pairs[j*m+i]={~(a|b),a&~b,b&~a,a&b};
            }
        }
        for(U j=0;j<plans;++j)for(auto& row:cost){
            if(!(std::cin>>row[j])||row[j]<1||row[j]>n)throw std::runtime_error("physical charge");
        }
        for(U a=0;a<m;++a)for(U b=a+1;b<m;++b){
            const auto& p=pairs[a*m+b];
            U pair=1;
            for(U i=1;i<4;++i)if(p[i].any())pair|=1u<<i;
            apply(2,pair,a,b);
            for(U c=b+1;c<m;++c){
                U triple=1;
                for(U i=0;i<4;++i){
                    if((p[i]&sets[c]).any())triple|=16u<<i;
                    if((p[i]&~sets[c]).any())triple|=1u<<i;
                }
                apply(3,triple,a,b,c);
                for(U d=c+1;d<m;++d){
                    const auto& q=pairs[c*m+d];
                    U w=1;
                    for(U j=0;j<4;++j)for(U i=0;i<4;++i)
                        if((p[i]&q[j]).any())w|=1u<<(4*j+i);
                    apply(4,w,a,b,c,d);
                }
            }
        }
        for(U k=2;k<=4;++k){
            std::cout<<k<<" "<<selections[k]<<" "<<tests[k];
            for(auto& row:failures)std::cout<<" "<<row[k];
            std::cout<<'\n';
        }
    }
};
}
int main(int argc,char** argv) try {
    if(argc!=2)throw std::runtime_error("supply the checked price library");
    Screen(argv[1]).run();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
