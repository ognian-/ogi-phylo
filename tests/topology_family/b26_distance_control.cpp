// Expose every frontier on both sides of the three-tip cut. On the
// unpadded six-tip control tree at most two proper internal edges lie
// strictly on either side. No anchor certificate enters this test.
#define B26_SHELL_CONTROL
#include "b26_distance_proof.cpp"

int main(int argc,char** argv)try{
    check(argc==4,"OBS GRAMMAR COUNT");
    Graph g;
    g.read(argv[2],N(argv[3]));g.reverse();
    Study s(argv[1],mask("7"));
    U i=compulsory(g,s.mask);
    same_exterior(g,g,s.mask,i,i);
    Shell in(g,s.obs,s.offset,i,false),out(g,s.obs,s.offset,i,true);
    Layer open,closed;
    s.project(in,open,closed);
    s.depth=2;
    s.mixed(out,open,closed,0);
    std::cout<<s.best+s.offset<<'\t'<<s.open_trials<<'\t'<<s.closed_trials<<'\t'<<s.scored<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<"control: "<<e.what()<<'\n';return 1;}
