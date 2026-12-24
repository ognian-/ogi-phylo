// Persist a price frontier only. No count depends on quotient multiplicity.
#include "b27_distance_shell.hpp"
#include <set>
int main(int argc,char** argv)try{
    check(argc==6,"OBS MASK OLD COUNT DIR");
    Study s(argv[1],mask(argv[2]));
    check(s.offset==149,"unexpected private offset");
    Graph a;
    a.read(argv[3],N(argv[4]));a.reverse();
    U x=compulsory(a,s.mask);
    same_exterior(a,a,s.mask,x,x);
    Shell shell(a,s.obs,s.offset,x,true);
    U n=id(shell.g.nodes.size()),r=id(shell.g.arcs.size());
    collapse(shell);
    shell.compute(2);
    std::cerr<<"work "<<shell.s.products<<'\n';
    std::ofstream terms(string(argv[5])+"/exterior.tsv");
    std::ofstream labels(string(argv[5])+"/profiles.tsv");
    std::set<U> used;
    terms<<"budget\tcharge\tports\n";
    labels<<"id\twords\n";
    std::cout<<"sites\tpair_bonus\tstates\trules\tclasses\tproducts\twork\tpeak\tbudget\tfrontier\tfloor\tmiss\tclosed\tclosed_floor\tclosed_miss\n";
    for(U d=0;d<3;++d) {
        vector<std::pair<Key,U>> sorted(shell.terminal[d].begin(),shell.terminal[d].end());
        std::sort(sorted.begin(),sorted.end());
        U low=629,miss=0,clow=629,cmiss=0;
        CostMap actual;
        for(auto& [key,price]:sorted){
            U v=s.offset+s.floor.lower(shell.s.bank,key,price);
            low=std::min(low,v);miss+=v<629;
            terms<<d<<'\t'<<price<<'\t';
            for(U j=0;j<key.size()&&key[j]!=none;++j){
                used.insert(key[j]);
                if(j)terms<<',';
                terms<<key[j];
            }
            terms<<'\n';
            if(v<629)for(auto q:shell.s.bank.resolve(key))minimize(actual,q.label,price+q.cost);
            shell.s.bank.trim();
        }
        for(auto [k,c]:actual){
            U v=s.offset+s.floor.lower(shell.s.bank,single(k),c);
            clow=std::min(clow,v);cmiss+=v<629;
        }
        std::cout<<s.floor.sites<<'\t'<<s.floor.pairs.size()<<'\t'<<n<<'\t'<<r<<'\t'
                 <<shell.g.nodes.size()<<'\t'<<shell.g.arcs.size()<<'\t'<<shell.s.products<<'\t'
                 <<shell.s.peak<<'\t'<<d<<'\t'<<sorted.size()<<'\t'<<low<<'\t'<<miss<<'\t'
                 <<actual.size()<<'\t'<<clow<<'\t'<<cmiss<<std::endl;
    }
    for(U k:used) {
        labels<<k<<'\t';
        bool first=true;
        for(auto w:shell.s.bank.profiles[k].sets){
            if(!first)labels<<',';
            first=false;
            labels<<std::hex<<w<<std::dec;
        }
        labels<<'\n';
    }
    check(terms.flush()&&labels.flush()&&std::cout.flush(),"frontier output");
    return 0;
}catch(const std::exception& e){std::cerr<<"exterior pricing: "<<e.what()<<'\n';return 1;}
