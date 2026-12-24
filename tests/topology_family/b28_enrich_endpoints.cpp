// Attribute union winners to named permissions, never to donor occurrences.
// Baseline derivatives count trees with exactly the marked new rights. The
// derivatives in the full grammar also count trees using further rights.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <map>
namespace {
struct Witness {
    U offers{},first{none};
    void add(U probe){
        ++offers;
        first=std::min(first,probe);
    }
};
void audit(Pricer& p, const N& old) {
    Rights empty(p.head.size());empty[0]=1;
    auto basis=p.evaluate(empty,true);
    auto all=p.evaluate(Rights(p.head.size(),1),true);
    check(basis.total==old&&all.total==p.g.total,"wrong endpoints");
    vector<Witness> single(p.head.size());
    std::map<Pair,Witness> pairs;
    for(auto& packet:p.packets){
        Pair q=packet.q;
        if(q.both())pairs[q].add(packet.probe);
        else single[q.l+q.u].add(packet.probe);
    }
    std::ofstream singles(p.root+"../endpoints.tsv"),doubles(p.root+"../interactions.tsv");
    singles<<"right\tplacements\tsingles\tfirst\tgain\tunion_hits\n";
    doubles<<"lower\tupper\tcopies\tfirst\tjoint\tgain\tunion_joint\n";
    vector<N> values(p.head.size()),incidence(p.head.size());
    N one=0,two=0,marks=0,peak=0,extra=all.total-old;
    U direct=0,missing=0;
    for(U r=1;r<p.head.size();++r){
        U places=0;
        for(U k=p.head[r];k!=none;k=p.places[k].next)++places;
        N& value=values[r];N& hits=incidence[r];
        value=p.single(basis,r);hits=p.single(all,r);
        auto [offers,j]=single[r];
        check(hits>=value&&hits>0&&hits<=extra&&(!offers||value>0),"bad marginal");
        one+=value;marks+=hits;direct+=bool(offers);missing+=!value;
        singles<<r<<'\t'<<places<<'\t'<<offers<<'\t'<<(offers?long(j):-1)<<'\t'
               <<value<<'\t'<<hits<<'\n';
    }
    Pair top;
    for(auto [q,witness]:pairs){
        auto [l,u]=q;
        N joint=p.interaction(basis,q),combined=p.interaction(all,q);
        N value=values[l]+values[u]+joint;
        check(joint>0&&joint<=combined&&combined<=incidence[l]&&combined<=incidence[u]
              &&value<=extra,"bad joint");
        if(joint>peak){peak=joint;top=q;}
        two+=joint;
        doubles<<l<<'\t'<<u<<'\t'<<witness.offers<<'\t'<<witness.first<<'\t'<<joint<<'\t'
               <<value<<'\t'<<combined<<'\n';
    }
    check(peak>0&&singles.flush()&&doubles.flush(),"endpoint output");
    check(one+two<=extra&&marks>=2*extra-one&&marks<=296*extra,"mark partition");
    // Three direct recounts on the strongest double check both marginal
    // and joint increments without a reverse pass.
    for(Pair q:{Pair{top.l,0},Pair{0,top.u},top}){
        auto selected=empty;
        p.buy(selected,q);
        N observed=p.evaluate(selected).total;
        check(observed==old+values[q.l]+values[q.u]+(q.both()?peak:N{0}),"direct endpoint recount");
    }
    std::cout<<"rights\tsingle_donors\tzero_marginal\tdoubles\tone\toffered_two\tother\tmarks"
               "\tpeak_lower\tpeak_upper\tpeak_joint\tforward\treverse\n"
             <<single.size()-1<<'\t'<<direct<<'\t'<<missing<<'\t'<<pairs.size()<<'\t'
             <<one<<'\t'<<two<<'\t'<<extra-one-two<<'\t'<<marks<<'\t'
             <<top.l<<'\t'<<top.u<<'\t'<<peak<<"\t5\t2\n"<<std::flush;
}
}
int main(int argc,char** argv) try {
    check(argc==5,"N0 NEW N1 PREFIX");
    Graph g;g.read(argv[2],N{argv[3]});
    Pricer p{g,argv[4]};
    p.read();
    audit(p,N{argv[1]});
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
