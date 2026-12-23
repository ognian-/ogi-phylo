// Fixed-width action ledgers over one independently reconstructed chart.
// The products retain the native grammar's deterministic named supports.
#define main archived_package_driver
#include "b20_enrich_audit.cpp"
#undef main
namespace {
struct HashLabel {
    size_t operator()(const Mask& m) const {
        Wide v=0x9e3779b97f4a7c15ull;
        for(auto w:m)v=(v^w)*0xa24baed4963ee407ull;
        return v^(v>>32);
    }
};
struct Auditor {
    const Graph& g;
    const string root;
    static constexpr U S=1,V=2,L=4,G=8,P=16,C=32,F=64,M=128,X=256,E=512,All=1023;
    vector<U> tags;
    std::array<Wide,1024> offered{},active{};
    void read() {
        std::unordered_map<Mask,U,HashLabel> ids;
        ids.reserve(g.spans.size());
        for(U j=0;j<g.spans.size();++j)ids.emplace(g.spans[j].m,j);
        std::unordered_map<Wide,U> licenses;
        licenses.reserve(6500000);
        std::ifstream rules(root+"claims.tsv"),rights(root+"rights.tsv");
        string row;
        std::getline(rules,row);check(row=="parent\tleft\tright","menu header");
        std::getline(rights,row);check(row=="policies","permission header");
        U tag=0;
        while(std::getline(rules,row)) {
            check((rights>>tag)&&tag>0&&tag<=All,"rights row");
            ++offered[tag];
            const char *p=row.data(),*end=p+row.size();
            auto parent=ids.find(mask(field(p,end)));
            auto child=ids.find(mask(field(p,end)));
            if(parent==ids.end()||child==ids.end())continue;
            check(licenses.emplace(Audit::edge(parent->second,child->second),tag).second,"repeated claim");
        }
        check(rules.eof()&&!(rights>>row),"claims parse");
        tags.resize(g.arcs.size());
        for(auto& n:g.nodes)for(U j=n.start;j<n.stop;++j) {
            auto k=Audit::edge(n.span,g.nodes[g.arcs[j].x].span);
            auto it=licenses.find(k);
            if(it!=licenses.end()) {
                auto& mask=it->second;
                tags[j]=mask&All;
                if(mask<=All)++active[mask];
                mask|=1u<<10;
            }
        }
        std::ofstream out(root+"ownership.tsv");
        out<<"policies\tpaid\tactive\n";
        for(U i=1;i<=All;++i)if(offered[i]) {
            if(i&~F)check(offered[i]==active[i],"activated neutral split absent");
            out<<i<<'\t'<<offered[i]<<'\t'<<active[i]<<'\n';
        }
        check(bool(out.flush()),"claim coverage");
    }
    N count(U allowed,U also=0) const {
        vector<N> in(g.nodes.size());
        const N zero=0;
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            if(n.start==n.stop)in[i]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                bool permitted=!tags[j]||((tags[j]&allowed)&&(!also||(tags[j]&also)));
                // Charge exactly one multiply-add per chart product.
                // GMP may finish a zero input more quickly.
                addmul(in[i],permitted?in[a]:zero,in[b]);
            }
        }
        check(g.spans.back().first+1==g.nodes.size()&&in.back()>0,"root");
        return in.back();
    }
    void run(const N& old) {
        std::ofstream prices(root+"counts.tsv"),bins(root+"bins.tsv");
        prices<<"arm\tmask\tpaid\tactive\tstates\tproducts\tcount\tgain\n";
        bins<<"menu\tleft_name\tright_name\tshared_growth\tleft\tright\tjoint\tadd_left\tadd_right\n";
        std::map<U,N> mass;
        std::map<U,string> names;
        auto log=[&](const string& arm,U mask) {
            N n=count(mask);
            check(n>=old&&n<=g.total,"unlicensed count");
            Wide slots=0,live=0;
            for(U k=1;k<=All;++k)if(mask&k){slots+=offered[k];live+=active[k];}
            prices<<arm<<'\t'<<mask<<'\t'<<slots<<'\t'<<live<<'\t'<<g.nodes.size()<<'\t'<<g.arcs.size()
                  <<'\t'<<n<<'\t'<<n-old<<'\n'<<std::flush;
            mass[mask]=n;names[mask]=arm;
            return n;
        };
        check(log("old",0)==old&&log("full",All)==g.total,"endpoints");
        log("S",S);log("V",V);log("L",L);log("G",G);
        log("P",G|P);log("C",G|C);log("F",G|F);log("M",G|M);
        for(auto [key,label]:std::array<std::pair<U,string>,4>{{{P,"P-tail"},{C,"C-tail"},{F,"F-tail"},{M,"M-tail"}}})
            log(label,key);
        log("X",X);log("E",E);
        auto compare=[&](const string& tag,U l,U r) {
            N joint=mass.contains(l|r)?mass.at(l|r):log(tag,l|r);
            N common=count(l,r),a=mass.at(l),b=mass.at(r);
            check(common>=old&&common<=a&&common<=b&&joint+common>=a+b,"policy intersection");
            bins<<tag<<'\t'<<names.at(l)<<'\t'<<names.at(r)<<'\t'<<common-old<<'\t'
                <<a-common<<'\t'<<b-common<<'\t'<<joint+common-a-b<<'\t'<<joint-b<<'\t'<<joint-a<<'\n';
        };
        compare("SV",S,V);
        compare("CP",G|C,G|P);
        compare("CF",G|C,G|F);
        compare("CM",G|C,G|M);
        compare("C-in-market",C,G);
        compare("M-in-market",M,G);
        compare("P-in-market",P,G);
        constexpr U direct=S|V|L|G|P;
        log("direct",direct);
        log("direct-expanded",direct|E);
        compare("crossed-direct",X,direct);
        compare("crossed-expanded",X,direct|E);
        log("panels",All^E);
        compare("extension",All^E,E);
        check(prices.flush()&&bins.flush(),"portfolio audit");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==6,"expected OLD N0 NEW N1 PREFIX");
    Graph a,b;
    a.read(argv[1],N{argv[2]}); b.read(argv[3],N{argv[4]});
    a.reverse(); b.reverse();
    {
        Product product(a,b);product.intersect();product.changes();
        check(product.matches.back().inside==a.total,"live language loss");
        std::cout<<'\n'<<std::flush;
    }
    Auditor x{b,argv[5]};
    x.read();x.run(a.total);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
