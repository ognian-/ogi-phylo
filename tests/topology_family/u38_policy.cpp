// Two NNI purchases at six tips. Two input matrices per seed give
// observed prices and the bill at the better of that price and the
// seed price, including the seed. Return all conditional first costs.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

using I=std::int32_t;
using Vec=std::array<I,9>;
using Panel=std::array<Vec,8>;
int n=6;
constexpr int weights[5][2]={{1,1},{1,0},{0,1},{7,1},{1,7}};
struct Result {
    I seed,one,fixed,stop,adapt,perfect;
    Vec first;
};
struct Row { Panel score,bill; };
static_assert(sizeof(Row)==8*9*2*sizeof(I) && sizeof(Result)==15*sizeof(I));

Result decide(const Row &r, const int (&law)[2]) {
    const auto &s=r.score;
    const auto &b=r.bill;
    Result out{};
    for (int i=0;i<8;++i) {
        out.seed+=law[i/4]*b[i][0];
        I best=b[i][0];
        for (int j=1;j<=8;++j) best=std::min(best,b[i][j]+n);
        out.perfect+=law[i/4]*best;
    }
    out.one=out.fixed=out.stop=out.adapt=out.first[0]=out.seed;
    for (int j=1;j<=8;++j) {
        // For each observed price the optimal follow-up is either stop
        // or a different neighbor. Never condition on the unpaid chart.
        std::array<Vec,8> table{};
        int parts=0;
        int prices[8]{};
        for (int i=0;i<8;++i) {
            I mass=law[i/4];
            if (!mass) continue;
            int k=0;
            while (k<parts && s[i][j]!=prices[k]) ++k;
            if (k==parts) prices[parts++]=s[i][j];
            auto &v=table[k];
            v[0]+=mass*(b[i][j]+n);
            for (int l=1;l<=8;++l)
                v[l]+=mass*(b[i][s[i][l]<s[i][j] ? l : j]+2*n);
        }
        Vec fixed{},optional{};
        for (int k=0;k<parts;++k) {
            auto &v=table[k];
            // Repeating j is strictly dominated by stopping.
            if (v[j]<=v[0]) throw std::runtime_error("free repeat");
            out.first[j]+=*std::min_element(v.begin(),v.end());
            for (int l=0;l<=8;++l) {
                fixed[l]+=v[l];
                optional[l]+=std::min(v[l],v[0]);
            }
        }
        out.one=std::min(out.one,fixed[0]);
        out.fixed=std::min(out.fixed,*std::min_element(fixed.begin(),fixed.end()));
        out.stop=std::min(out.stop,*std::min_element(optional.begin(),optional.end()));
        out.adapt=std::min(out.adapt,out.first[j]);
    }
    return out;
}

int main(int argc, char **argv) {
    if (argc==2) n=argv[1][0]-'0';
    if (argc>2 || n<3 || n>6) return 7;
    Row r;
    while (true) {
        auto size=std::fread(&r,1,sizeof r,stdin);
        if (!size) return std::ferror(stdin) ? 2 : 0;
        if (size!=sizeof r) return 3;
        for (int i=0;i<8;++i) for (int j=0;j<=8;++j) {
            if (r.score[i][0]!=r.score[0][0] || r.score[i][j]<0 || r.bill[i][j]<=0 ||
                r.bill[i][j]>10000000) return 4;
            if (r.score[i][j]>=r.score[i][0] && r.bill[i][j]!=r.bill[i][0]) return 5;
        }
        for (auto &law:weights) {
            auto v=decide(r,law);
            if (std::fwrite(&v,sizeof v,1,stdout)!=1) return 6;
        }
    }
}
