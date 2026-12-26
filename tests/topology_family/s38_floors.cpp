// Independent positive count. The cube calculation has no tree counts.
// Preserve all ties for the cheapest profile at each number of tight sites.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using U=unsigned;
using N=std::uint64_t;
struct Amount {
    N total=0,best=0;
    U price=99;
    void add(U p,N volume,N winners){
        total+=volume;
        if(p<price){
            price=p;
            best=0;
        }
        if(p==price)best+=winners;
    }
};
struct Entry {
    U a,b,hit;
    Amount stats;
};
void require(bool ok){
    if(!ok)throw std::runtime_error("invalid binary-floor chart");
}
void solve(U support){
    U n=std::popcount(support)-1;
    require(n>=2&&n<=10&&(support&1)&&support<65536);
    std::array<U,4> clades{};
    U whole=(1u<<n)-1;
    std::vector<std::vector<Entry>> dp(whole+1);
    U i=0;
    for(U v=support-1;v;v&=v-1){
        U word=std::countr_zero(v);
        for(U j=0;j<4;++j)if(word>>j&1)clades[j]|=1u<<i;
        dp[1u<<i].push_back({15u^word,word,0,{1,1,0}});
        ++i;
    }
    for(U x:clades)require(x>0);
    N joins=0;
    for(U m=1;m<=whole;++m){
        U hits=0;
        for(U x:clades)hits+=m==x;
        auto& table=dp[m];
        if(std::has_single_bit(m)){
            table.front().hit=hits;
            continue;
        }
        std::array<U,256*5> slot{};
        U others=m&(m-1);
        for(U t=others;t;t=(t-1)&others){
            for(auto& x:dp[t])for(auto& y:dp[m^t]){
                ++joins;
                U h=hits+x.hit+y.hit;
                U a=x.a&y.a,b=x.b&y.b,flip=15u^(a|b);
                a|=flip;
                b|=flip;
                require(h<=4);
                U& key=slot[h*256+a*16+b];
                if(!key){
                    table.push_back({a,b,h,{}});
                    key=U(table.size());
                }
                table[key-1].stats.add(x.stats.price+y.stats.price+std::popcount(flip),
                    x.stats.total*y.stats.total,x.stats.best*y.stats.best);
            }
        }
        N volume=0,expected=1;
        for(auto& e:table)volume+=e.stats.total;
        for(int z=3;z<=2*std::popcount(m)-3;z+=2)expected*=z;
        require(volume==expected);
    }
    std::array<Amount,5> bins{};
    for(auto& e:dp.back())
        bins[e.hit].add(e.stats.price+std::popcount(15u^e.a),e.stats.total,e.stats.best);
    for(U h=0;h<=4;++h)if(bins[h].total){
        auto& x=bins[h];
        std::cout<<support<<' '<<n<<' '<<h<<' '<<x.total<<' '<<x.price<<' '
                 <<x.best<<' '<<joins<<'\n';
    }
}
// Share each tip subset across all terminal supports. Unlike the
// input-specific hit count above, bad keeps the identity of each site
// whose C tips no longer form a clade. Column permutations preserve it.
struct Term { U a,b,bad; Amount stats; };
using Perm=std::array<U,16>;
struct Row {
    U one{},zero{},source{};
    Perm transfer{};
    std::vector<Term> cells;
    N work{};
};
U translate(U set,const Perm& perm){
    U r=0;
    for(;set;set&=set-1)r|=1u<<(perm[1+std::countr_zero(set)]-1);
    return r;
}
void atlas(){
    std::vector<Perm> maps;
    std::array<U,4> sigma={0,1,2,3};
    do {
        Perm p{};
        for(U j=1;j<16;++j)p[j]=p[j&(j-1)]|(1u<<sigma[std::countr_zero(j)]);
        maps.push_back(p);
    }while(std::next_permutation(sigma.begin(),sigma.end()));
    std::vector<Row> dp(1<<15);
    N fresh=0,images=0,ops=0,states=0;
    for(U m=1;m<dp.size();++m){
        auto& row=dp[m];
        U word=1+std::countr_zero(m),other=m&(m-1);
        row.one=word|dp[other].one;
        row.zero=(word^15u)|dp[other].zero;
        if(row.source){
            const auto& p=row.transfer;
            require(row.source<m&&translate(row.source,p)==m);
            for(auto& x:dp[row.source].cells)
                row.cells.push_back({p[x.a],p[x.b],p[x.bad],x.stats});
            ++images;
        }else{
            for(auto& p:maps){
                U x=translate(m,p);
                require(x>=m);
                if(x>m&&!dp[x].source){
                    dp[x].source=m;
                    dp[x].transfer=p;
                }
            }
            ++fresh;
            if(!other)row.cells.push_back({word^15u,word,0,{1,1,0}});
            std::array<U,4096> index{};
            for(U t=other;t;t=(t-1)&other){
                const auto& l=dp[t];
                const auto& r=dp[m^t];
                // At a split containing at least one A tip, a C clade
                // is impossible if both children contain C.
                U crossing=l.one&r.one&row.zero;
                for(auto& x:l.cells)for(auto& y:r.cells){
                    U a=x.a&y.a,b=x.b&y.b,flip=15u^(a|b);
                    a|=flip;
                    b|=flip;
                    U bad=x.bad|y.bad|crossing;
                    U& key=index[bad*256+a*16+b];
                    if(!key){
                        row.cells.push_back({a,b,bad,{}});
                        key=U(row.cells.size());
                    }
                    row.cells[key-1].stats.add(x.stats.price+y.stats.price+std::popcount(flip),
                        x.stats.total*y.stats.total,x.stats.best*y.stats.best);
                }
                row.work+=l.cells.size()*r.cells.size();
            }
        }
        ops+=row.work;
        states+=row.cells.size();
        U k=std::bit_width(row.one);
        std::array<Amount,5> bins{};
        N volume=0,expected=1;
        for(auto& x:row.cells){
            require(!(x.bad&~row.one));
            volume+=x.stats.total;
            U h=std::popcount(row.one^x.bad);
            bins[h].add(x.stats.price+std::popcount(x.a^15u),x.stats.total,x.stats.best);
        }
        for(int z=3;z<=2*std::popcount(m)-3;z+=2)expected*=z;
        require(expected==volume);
        if(row.one!=(1u<<k)-1)continue;
        std::cout<<k<<' '<<1+2*m;
        for(auto& x:bins)std::cout<<' '<<x.total<<' '<<x.price<<' '<<x.best;
        std::cout<<'\n';
    }
    std::cout<<"0 "<<fresh<<' '<<images<<' '<<ops<<' '<<states<<'\n';
}
}
int main(int argc,char** argv) try {
    if(argc==2&&std::string(argv[1])=="atlas"){
        atlas();
        return 0;
    }
    require(argc==1);
    U support;
    while(std::cin>>support)solve(support);
    require(std::cin.eof());
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
