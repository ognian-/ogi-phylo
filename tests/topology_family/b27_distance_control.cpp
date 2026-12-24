// All six-tip test starts contain the same four-tip interior. The
// nonconstant part has at most two proper edges strictly inside, and
// one strictly outside. The stem itself is the fourth proper edge.
#define B27_DISTANCE_CONTROL
#define B27_DISTANCE_LIBRARY
#include "b27_distance_optional.cpp"
int main(int argc,char** argv)try{
    check(argc==4,"OBS GRAMMAR COUNT");
    Graph g;
    g.read(argv[2],N(argv[3]));g.reverse();
    Projected s(argv[1],mask("f"));
    U i=compulsory(g,s.mask);
    same_exterior(g,g,s.mask,i,i);
    Shell in(g,s.obs,s.offset,i,false),out(g,s.obs,s.offset,i,true);
    collapse(in);collapse(out);
    Layer open,closed;
    s.project(in,open,closed);
    // Expose all three remaining terminals directly. This bound applies
    // to the entire six-tip language, including trees outside the ball.
    Key visible;
    visible.fill(none);
    visible[0]=s.bank.intern(s.obs.tips[0]);
    visible[1]=s.bank.intern(s.obs.tips[5]);
    visible[2]=s.bank.intern(s.obs.tips[6]);
    U universal=s.offset+s.strong(visible,0);
    U original=s.offset+s.floor.lower(s.bank,visible,0);
    Projection domain(out);
    for(U t=0;t<s.obs.width;++t) {
        auto join_mask=[](U a,U b){return (a&b)?a&b:a|b;};
        U a=digit(s.obs.tips[0],t),b=digit(s.obs.tips[5],t),c=digit(s.obs.tips[6],t);
        if(a==b&&b==c)continue;
        // The three unpadded exterior arrangements all occur within one
        // NNI. Padding may introduce additional equal-price arrangements.
        for(int j=0;j<3;++j) {
            U v=join_mask(join_mask(a,b),c);
            check(domain.projected(t)&(1u<<v),"missing projected mask");
            std::swap(a,c);std::swap(a,b);
        }
    }
    out.compute(2);
    U screened=0;
    for(U d=0;d<=2;++d)for(auto& [key,price]:out.terminal[d]){
        auto q=s.translate(out.s.bank,key);
        if(s.strong(q,price)>=s.goal){++screened;continue;}
        for(U h=0;h+d<=2;++h)
            for(auto& [k,c]:open[h])s.crossing(q,k,price+c);
        for(auto v:s.bank.resolve(q))
            for(U h=0;h<=2&&h+d<=3;++h)for(auto& [k,c]:closed[h]){
                ++s.closed_trials;
                s.best=std::min(s.best,price+c+v.cost+s.bank.combine(k[0],v.label).cost);
            }
    }
    std::cout<<s.best+s.offset<<'\t'<<s.open_trials<<'\t'<<s.closed_trials<<'\t'
             <<s.scored<<'\t'<<screened<<'\t'<<s.floor.pairs.size()<<'\t'<<domain.columns
             <<'\t'<<original<<'\t'<<universal<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<"cut control: "<<e.what()<<'\n';return 1;}
