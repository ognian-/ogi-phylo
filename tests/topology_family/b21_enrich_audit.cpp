// External audit. The A17 named intersection and B20 package DPs operate
// on a different state space from the final native price chart.
#define main archived_package_driver
#include "b20_enrich_audit.cpp"
#undef main
namespace {
struct Restrict {
    const Graph& g;
    const string root;
    vector<U> tags;
    U rank(const Mask& key) const {
        auto i=std::lower_bound(g.spans.begin(),g.spans.end(),key,
            [](const Span& a,const Mask& b){return a.m<b;});
        return i==g.spans.end()||i->m!=key ? none : id(i-g.spans.begin());
    }
    void read(bool wave) {
        // A named split can belong to several policies. Retaining any of
        // those policies licenses it. Untagged products come from B20.
        std::unordered_map<Wide,U> licenses;
        U bit=1;
        vector<string> files{"Na","Nb","Ua","Ub","Ra","Rb","Sa","Sb","extra"};
        if(wave)files={"F0","F1","F2","A0","A1","A2"};
        for(auto tag:files) {
            std::ifstream in(root+tag+".tsv");
            string p,a,b;
            std::getline(in,p);
            check(p=="parent\tleft\tright","menu header");
            while(in>>p>>a>>b) {
                auto i=rank(mask(p)),j=rank(mask(a));
                if(i==none||j==none)continue;
                auto& acquired=licenses[Audit::edge(i,j)];
                check(!(acquired&bit),"repeated purchase");
                acquired|=bit;
            }
            check(in.eof(),"menu parse");
            bit*=2;
        }
        tags.resize(g.arcs.size());
        for(const auto& n:g.nodes)for(U j=n.start;j<n.stop;++j) {
            auto k=Audit::edge(n.span,g.nodes[g.arcs[j].x].span);
            auto it=licenses.find(k);
            if(it!=licenses.end())tags[j]=it->second;
        }
    }

    // In a monotone addition at equal optimum every sub-menu winner
    // occurs in the final grammar. Restrict its productions and recount.
    // Forward counts suffice for aggregate controls. A second, descending
    // pass constructs only the reachable subgrammar for package queries.
    N select(U allowed, Graph* dst=nullptr) const {
        vector<N> inside(g.nodes.size());
        auto usable=[&](U j) {return !tags[j] || (tags[j]&allowed);};
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            if(n.start==n.stop)inside[i]=1;
            for(U j=n.start;j<n.stop;++j)if(usable(j)) {
                auto [a,b]=g.arcs[j];
                if(inside[a]&&inside[b])addmul(inside[i],inside[a],inside[b]);
            }
        }
        check(g.spans.back().first+1==g.nodes.size()&&inside.back(),"missing root");
        if(!dst)return inside.back();
        vector<U> mapping(g.nodes.size(),none);
        mapping.back()=0;
        auto useful=[&](U j){
            auto [a,b]=g.arcs[j];
            return usable(j)&&inside[a]&&inside[b];
        };
        for(U i=id(g.nodes.size());i--;)if(mapping[i]!=none) {
            auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j)if(useful(j)) {
                auto [a,b]=g.arcs[j];
                mapping[a]=mapping[b]=0;
            }
        }
        dst->arcs.reserve(g.arcs.size());
        dst->nodes.reserve(g.nodes.size());
        U prev=none;
        for(U i=0;i<g.nodes.size();++i)if(mapping[i]!=none) {
            const auto& n=g.nodes[i];
            if(n.span!=prev) {
                auto& v=g.spans[n.span];
                auto at=id(dst->nodes.size());
                dst->spans.push_back({v.m,v.label,at,at});
                prev=n.span;
            }
            ++dst->spans.back().end;
            const auto start=id(dst->arcs.size());
            for(U j=n.start;j<n.stop;++j)if(useful(j)) {
                auto [a,b]=g.arcs[j];
                check(mapping[a]!=none&&mapping[b]!=none,"lost child");
                dst->arcs.push_back({mapping[a],mapping[b]});
            }
            mapping[i]=id(dst->nodes.size());
            dst->nodes.push_back({dst->root(),start,id(dst->arcs.size()),inside[i]});
        }
        dst->total=inside.back();
        dst->nodes.back().outside=1;
        dst->reverse();
        return inside.back();
    }
    void controls(const N& old) const {
        std::ofstream out(root+"counts.tsv");
        out<<"arm\tmask\tcount\tgain\n";
        auto log=[&](const string& arm,U mask,Graph* dst=nullptr) {
            auto count=select(mask,dst);
            check(count>=old&&count<=g.total,"unlicensed count");
            out<<arm<<'\t'<<mask<<'\t'<<count<<'\t'<<count-old<<'\n'<<std::flush;
            return count;
        };
        check(log("old",0)==old,"old menu");
        constexpr U all=511, extra=256, uphill=8|128, neutral_bundles=3|48;
        log("extra",extra);
        log("neutral_pairs",neutral_bundles);
        log("mixed_pairs",255^neutral_bundles);
        log("matched_neutral_endpoints",255^uphill);
        log("matched",255);
        log("full_without_uphill",all^uphill);
        out<<"full\t"<<all<<'\t'<<g.total<<'\t'<<g.total-old<<'\n';
        U bit=3;
        for(const string name:{"N","U","R","S"}) {
            Graph h;
            log(name,bit,&h);
            Audit a{h,root+name+"/"};
            a.read();
            a.colours();
            check(a.inside.back()[0]==old,"arm base");
            a.report();
            bit<<=2;
        }
        check(bool(out.flush()),"count output");
    }

    void wave(const N& old) const {
        std::ofstream out(root+"wave-counts.tsv");
        out<<"arm\tmask\tcount\tgain\n";
        auto log=[&](const string& arm,U mask) {
            auto count=select(mask);
            check(count>=old&&count<=g.total,"unlicensed wave count");
            out<<arm<<'\t'<<mask<<'\t'<<count<<'\t'<<count-old<<'\n'<<std::flush;
            return count;
        };
        check(log("full",0)==old,"old menu");
        constexpr U all=63;
        U bit=1;
        for(const string name:{"F0","F1","F2","A0","A1","A2"}) {
            log(name,bit);
            log("without-"+name,all^bit);
            bit<<=1;
        }
        for(U j=0;j<3;++j)log("policy-"+std::to_string(j),9u<<j);
        const auto f=log("frozen",7),a=log("adaptive",56);
        out<<"wave\t"<<all<<'\t'<<g.total<<'\t'<<g.total-old<<'\n';
        check(bool(out.flush()),"wave output");

        // A split present in both menus does not force either donor.
        // Track the two requirements over complete trees, counting an
        // additional shared category even when it overlaps the old family.
        vector<std::array<N,4>> inside(g.nodes.size());
        struct Step {U slot{},left{},right{};};
        vector<std::array<Step,4>> steps(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            if(n.start==n.stop)inside[i][0]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto [l,r]=g.arcs[j];auto t=tags[j];
                U need=!t?0:((t&7)?0:2)|((t&56)?0:1);
                for(U x=0;x<4;++x)if(inside[l][x])
                    for(U y=0;y<4;++y)if(inside[r][y]) {
                        auto k=x|y|need;
                        addmul(inside[i][k],inside[l][x],inside[r][y]);
                        steps[i][k]={j,x,y};
                    }
            }
        }
        auto& m=inside.back();
        check(m[0]+m[1]+m[2]+m[3]==g.total&&m[0]>=old&&m[0]+m[1]==f&&m[0]+m[2]==a,
              "inconsistent wave decomposition");
        std::ofstream bins(root+"wave-bins.tsv"),samples(root+"wave-samples.tsv");
        bins<<"base\tshared_growth\tfrozen\tadaptive\tjoint\n"
            <<old<<'\t'<<m[0]-old<<'\t'<<m[1]<<'\t'<<m[2]<<'\t'<<m[3]<<'\n';
        samples<<"kind\tpackage\tclades\n";
        Audit helper{g,root};
        for(U k=1;k<4;++k)if(m[k]) {
            Audit::Tree tree;
            auto walk=[&](auto self,U i,U bits)->void {
                if(g.nodes[i].start==g.nodes[i].stop)return;
                helper.add(tree,i);
                auto w=steps[i][bits];
                auto [l,r]=g.arcs[w.slot];
                self(self,l,w.left);self(self,r,w.right);
            };
            walk(walk,id(g.nodes.size()-1),k);
            helper.emit(samples,k==1?"frozen":k==2?"adaptive":"joint",k,tree);
        }
        check(bins.flush()&&samples.flush(),"wave proof");
    }
};
}

int main(int argc,char** argv) try {
    check(argc==6||(argc==7&&string(argv[6])=="wave"),"expected OLD N0 NEW N1 PREFIX [wave]");
    Graph a,b;
    a.read(argv[1],N{argv[2]}); b.read(argv[3],N{argv[4]});
    a.reverse(); b.reverse();
    {
        Product product(a,b);
        product.intersect();
        product.changes();
        check(product.matches.back().inside==a.total,"B20 language loss");
        std::cout<<'\n'<<std::flush;
    }
    Restrict x{b,argv[5]};
    x.read(argc==7);
    if(argc==7)x.wave(a.total);
    else x.controls(a.total);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
