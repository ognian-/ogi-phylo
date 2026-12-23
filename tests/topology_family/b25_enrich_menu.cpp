// Merge named licenses across histories. Keep every supporting donor, and
// preserve the pairing when both sides of the NNI are new.
#include "b23_enrich_probe.hpp"
namespace {
struct Registry {
    std::unordered_map<Mask,U,Hash> lookup;
    std::unordered_map<Wide,U> licenses;
    vector<Mask> spans;
    std::ofstream claims,packets;
    explicit Registry(const string& path):claims(path+"claims.tsv"),packets(path+"packets.tsv") {
        lookup.reserve(700000);
        licenses.reserve(9000000);
        claims<<"parent\tleft\tright\n";
        packets<<"source\tprobe\tlower\tupper\tproxy\n";
    }
    U rank(Mask m){
        auto [p,ok]=lookup.emplace(m,id(spans.size()));
        if(ok)spans.push_back(m);
        return p->second;
    }
    U license(U a,U b){
        auto [p,ok]=licenses.emplace(Paid::edge(a,b),id(1+licenses.size()));
        if(ok)Rule(spans.at(a),spans.at(b)).print(claims);
        return p->second;
    }
    void add(const string& graph,const string& path,U start,U uniform) {
        vector<U> states;
        string row;
        std::ifstream in(graph);
        std::getline(in,row);
        check(row=="state\tmask\tnamed_count\tchildren","donor header");
        while(std::getline(in,row)){
            const char *p=row.data(),*end=p+row.size();
            check(number(p,end)==states.size()&&p!=end&&*p++=='\t',"state order");
            states.push_back(rank(mask(field(p,end))));
        }
        check(in.eof(),"donor read");
        Reader rd(path);Candidate q;
        U source=start,singles=0,pairs=0,last=id(licenses.size());
        auto report=[&]{
            U now=id(licenses.size());
            std::cout<<source<<'\t'<<singles<<'\t'<<pairs<<'\t'<<now-last<<'\t'<<now<<'\n';
            singles=pairs=0;last=now;
        };
        while(rd.next(q)){
            if(q.cost!=629)continue;
            if(q.probe>=uniform&&source==1){report();source=2;}
            U x=states.at(q.t.x),z=states.at(q.t.z),y=states.at(q.t.y);
            U lower=(q.fresh&1)?license(x,z):0;
            U upper=(q.fresh&2)?license(rank(unite(spans.at(x),spans.at(z))),y):0;
            check((lower||upper)&&lower!=upper,"empty packet");
            packets<<source<<'\t'<<q.probe<<'\t'<<lower<<'\t'<<upper<<'\t'<<q.receiver<<'\n';
            if(lower&&upper)++pairs;else ++singles;
        }
        report();
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"STALE CURRENT PREFIX UNIFORM");
    string path=argv[3];U uniform=std::stoul(argv[4]);
    Registry r(path);
    std::cout<<"source\tsingles\tpairs\tnew_rights\tcumulative\n";
    r.add(argv[1],path+"stale.tsv",0,uniform);
    r.add(argv[2],path+"fresh.tsv",1,uniform);
    check(r.packets.flush()&&r.claims.flush(),"menu write");
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
