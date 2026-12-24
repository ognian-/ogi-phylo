// Map a certified named sublanguage into one deterministic parent chart.
// Candidate mass counts completions changing one reached state at a time.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"
int main(int argc,char** argv)try{
    check(argc==5,"OLD COUNT SOURCE COUNT");
    Graph a,b;
    a.read(argv[1],N(argv[2]));
    b.read(argv[3],N(argv[4]));
    a.reverse();
    NamedProduct pairs(a,b);
    pairs.intersect();
    check(pairs.matches.back().inside==a.total,"panel outside source grammar");
    vector<U> image(a.nodes.size(),none);
    for(const auto& v:pairs.matches) {
        const auto& p=a.nodes[v.i];
        if(v.inside!=p.inside||v.outside!=p.outside)continue;
        check(image[v.i]==none,"ambiguous full image");
        image[v.i]=v.j;
    }
    std::cout<<"state\timage\ttips\tmask\tinside\tfull\texterior\trules\tmandatory_state\tmandatory_span\tgain\n";
    for(U i=0;i<a.nodes.size();++i) {
        U j=image[i];
        if(j==none)continue;
        auto& p=a.nodes[i];
        auto& q=b.nodes[j];
        const auto& s=a.spans[p.span];
        check(p.inside<=q.inside,"too many old interiors");
        if(p.inside==q.inside)continue;
        std::cout<<i<<'\t'<<j<<'\t'<<bits(s.m)<<'\t'<<s.label<<'\t'<<p.inside<<'\t'
                 <<q.inside<<'\t'<<p.outside<<'\t'<<q.stop-q.start<<'\t'<<(p.inside*p.outside==a.total)
                 <<'\t'<<(s.support==a.total)<<'\t'<<(q.inside-p.inside)*p.outside<<'\n';
    }
    check(bool(std::cout.flush()),"selection report");
    return 0;
}catch(const std::exception& e){std::cerr<<"cut candidates: "<<e.what()<<'\n';return 1;}
