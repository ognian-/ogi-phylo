// Cheap gates for the optional shortlist. A failed transfer is
// insufficient evidence for exclusion, never evidence of a better tree.
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"
int main(int argc,char** argv)try{
    check(argc>=8&&(argc-2)%6==0,"OBS STATE MASK OLD N NEW N ...");
    std::cout<<"state\ttips\ttrees\tadded\toriginal_exposed\tminimal_floor\tmiss\tprior_profiles\tnew_profiles\tliteral\tsupport_misses\tcolumns\tmissing\teligible\n";
    for(int k=2;k<argc;k+=6) {
        Graph a,b;
        a.read(argv[k+2],N(argv[k+3]));a.reverse();
        b.read(argv[k+4],N(argv[k+5]));b.reverse();
        Projected s(argv[1],mask(argv[k+1]));
        U x=compulsory(a,s.mask),y=compulsory(b,s.mask);
        same_exterior(a,b,s.mask,x,y);
        Shell out(a,s.obs,s.offset,x,true);
        collapse(out);
        out.compute(0);
        U low=629,miss=0;
        for(auto& [key,price]:out.terminal[0]){
            U v=s.offset+s.strong(s.translate(out.s.bank,key),price);
            low=std::min(low,v);miss+=v<629;
        }
        if(!miss)s.original(a,b,x,y);
        std::cout<<argv[k]<<'\t'<<bits(s.mask)<<'\t'<<b.total<<'\t'<<b.total-a.total<<'\t'
                 <<out.terminal[0].size()<<'\t'<<low<<'\t'<<miss<<'\t'
                 <<s.old_count<<'\t'<<s.comparisons<<'\t'<<s.literal<<'\t'<<s.support_misses<<'\t'<<s.columns<<'\t'
                 <<s.unmatched<<'\t'<<(!miss&&!s.unmatched)<<std::endl;
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"optional gates: "<<e.what()<<'\n';return 1;}
