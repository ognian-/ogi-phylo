// Equal selection sizes on successive menus need not identify the same
// starts. Compare the projected named families without using state IDs.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include "b29_distance_product.hpp"

int main(int argc,char** argv) try {
    constexpr U n=5;
    check(argc==1+3*n,"five (PANEL PATH COUNT) triples");
    std::array<Graph,n> panels;
    for (U j=0;j<n;++j) panels[j].read(argv[2+3*j],N(argv[3+3*j]));
    std::cout << "first\tsecond\tcommon\tfirst_only\tsecond_only\tcombined\n";
    for (U i=0;i<n;++i) for (U j=i+1;j<n;++j) {
        const auto &a=panels[i], &b=panels[j];
        N common=named_intersection(a,b);
        check(common>0 && common<=a.total && common<=b.total,"invalid joint volume");
        std::cout << argv[1+3*i] << '\t' << argv[1+3*j] << '\t' << common << '\t' << a.total-common
                  << '\t' << b.total-common << '\t' << a.total+b.total-common << std::endl;
    }
    check(bool(std::cout.flush()),"comparison output");
    return 0;
} catch(const std::exception& e) {
    std::cerr << "B33 alternative intersection: " << e.what() << '\n';
    return 1;
}
