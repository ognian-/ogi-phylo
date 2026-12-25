// Batch exact payments over informative binary masks. Keep the unaltered
// U35 traversal including the final physical witness price.
#define U35_LIBRARY
#include "u35_native.cpp"

static Word solve(Gate &g,int cap,int best,Word count) {
    constexpr Word limit=1000000;
    Chart<2> chart(g.input,g,cap,limit);
    chart.solve();
    if (chart.root.count!=(cap<best ? 0 : count) || (cap>=best && chart.cap!=best))
        throw std::runtime_error("literal name count disagrees");
    return limit-chart.left;
}

int main(int argc,char **argv) {
    if (argc!=2) return 2;
    unsigned n,w;
    int optimum,top;
    Word count;
    while (std::cin>>n>>w>>optimum>>top>>count) {
        if (n<3 || n>6 || !w || w>20 || top<optimum || !count)
            throw std::runtime_error("bad census input");
        Rows rows(n+1);
        for (unsigned j=0;j<w;++j) {
            unsigned mask=0;
            if (!(std::cin>>mask) || mask>=(1u<<n)) throw std::runtime_error("mask");
            for (unsigned k=0;k<=n;++k) rows[k].push_back(1+((mask>>k)&1));
        }
        Gate plain(rows,0,argv[1]),cover(rows,2,argv[1]);
        std::cout << solve(plain,optimum-1,optimum,count);
        for (int cap=optimum;cap<=top;++cap)
            std::cout << ' ' << solve(plain,cap,optimum,count)
                      << ' ' << solve(cover,cap,optimum,count);
        std::cout << '\n';
    }
    if (!std::cin.eof()) return 1;
}
