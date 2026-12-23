// Confirm exact incompatibility-based fallback prices and measure
// the aggregate effect after named recombination, including overlap.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
namespace {
#include "b26_enrich_rights.hpp"
void test(Pricer& p, const string& path, const N& old) {
    std::ifstream in(path+"remote.tsv");
    string row;
    std::getline(in,row);
    auto empty=Rights(p.head.size());empty[0]=1;
    auto direct=empty,look=empty;
    U cases=0,switched=0,secondChanges=0;
    U index,legal,fallbackID,n,higher,reversed;
    Pair a,b,d,f;
    N first,second,exact,fallback;
    auto& out=p.prices;
    out<<"case\tdirect_first\talternative_first\trole_path\tchosen_lead\tchosen_second\n";
    p.buys<<"case\tpolicy\tlower\tupper\tother_lower\tother_upper\n";
    auto count=[&](Pair first,Pair x)->N{
        auto allow=empty;Pricer::buy(allow,first);Pricer::buy(allow,x);
        return p.evaluate(allow).total-old;
    };
    while(in>>index>>legal>>a.l>>a.u>>b.l>>b.u>>d.l>>d.u>>f.l>>f.u>>fallbackID
          >>first>>second>>exact>>fallback>>n>>higher>>reversed){
        check(legal<2&&n>=higher&&higher>=reversed&&fallback>second,"remote pair");
        auto da=count(a,f),db=count(b,f),x=count(legal?b:a,d);
        check(da==db&&da==first+fallback&&x==exact,"fallback mismatch");
        bool change=x>da;
        U leader=change?legal:0;
        Pricer::buy(direct,a);Pricer::buy(direct,f);
        Pricer::buy(look,leader?b:a);Pricer::buy(look,change?d:f);
        auto record=[&](const char* label,Pair lead,Pair tail){
            p.buys<<index<<'\t'<<label<<'\t'<<lead.l<<'\t'<<lead.u<<'\t'
                  <<tail.l<<'\t'<<tail.u<<'\n';
        };
        record("direct",a,f);record("look",leader?b:a,change?d:f);
        ++cases;switched+=leader;secondChanges+=change;
        out<<index<<'\t'<<da<<'\t'<<db<<'\t'<<x<<'\t'<<leader<<'\t'<<change<<'\n';
    }
    check(in.eof()&&cases&&size_of(direct)==4*cases&&size_of(look)==4*cases,"remote slots");
    auto a0=p.evaluate(direct).total,b0=p.evaluate(look).total;
    auto both=p.evaluate(join_rights(direct,look,true)).total;
    check(both>=old&&both<=a0&&both<=b0,"remote intersection");
    p.counts<<"cases\tslots\tchanged_lead\tchanged_second\tscans\tdirect_gain\tlook_gain"
              "\tshared_gain\tnew_vs_direct\tlost_direct\n"
            <<cases<<'\t'<<4*cases<<'\t'<<switched<<'\t'<<secondChanges<<'\t'<<3*cases+3
            <<'\t'<<a0-old<<'\t'<<b0-old<<'\t'<<both-old<<'\t'<<b0-both<<'\t'<<a0-both<<'\n';
    check(p.counts.flush()&&out.flush()&&p.buys.flush(),"remote output");
}
}
int main(int argc,char** argv) try {
    check(argc==5,"PREFIX_COUNT FULL_GRAMMAR FULL_COUNT OUTPUT");
    Graph g;g.read(argv[2],N{argv[3]});
    Pricer p{g,string(argv[4])+"remote/"};p.read();
    test(p,argv[4],N{argv[1]});
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
