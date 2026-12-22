// External audit adapted from b21_enrich_audit.cpp. The accepting chart
// is restricted only after establishing equal-price monotonicity.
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
    void read() {
        // A named split can belong to several policies. Retaining any of
        // those policies licenses it. Untagged products come from the old B21 menu.
        std::unordered_map<Wide,U> licenses;
        U bit=1;
        vector<string> files{"P/A","P/B","U/A","U/B","N/A","N/B","B/A","B/B","L","R","J","D","E"};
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
    // Keep an explicit overlap category. Menus can independently acquire
    // the same rule, and either license then suffices for that rule.
    void bins(std::ofstream& table,std::ofstream& samples,string name,U left,U right,
              const N& old,const N& one,const N& two,const N& both) const {
        vector<std::array<N,4>> inside(g.nodes.size());
        struct Step {U slot{},x{},y{};};
        vector<std::array<Step,4>> steps(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            if(n.start==n.stop)inside[i][0]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto tag=tags[j];
                if(tag&&!(tag&(left|right)))continue;
                U mark=tag==0?0:((tag&left)?0:2)|((tag&right)?0:1);
                auto [a,b]=g.arcs[j];
                for(U x=0;x<4;++x)if(inside[a][x])
                    for(U y=0;y<4;++y)if(inside[b][y]) {
                        U q=x|y|mark;
                        addmul(inside[i][q],inside[a][x],inside[b][y]);
                        steps[i][q]={j,x,y};
                    }
            }
        }
        auto& m=inside.back();
        check(m[0]+m[1]+m[2]+m[3]==both&&m[0]>=old&&m[0]+m[1]==one&&m[0]+m[2]==two,
              "inconsistent decomposition");
        table<<name<<'\t'<<old<<'\t'<<m[0]-old<<'\t'<<m[1]<<'\t'<<m[2]<<'\t'<<m[3]<<'\n';
        Audit helper{g,root};
        for(U k=1;k<4;++k)if(m[k]) {
            Audit::Tree tree;
            auto walk=[&](auto self,U i,U bits)->void {
                if(g.nodes[i].start==g.nodes[i].stop)return;
                helper.add(tree,i);
                auto w=steps[i][bits];
                auto [l,r]=g.arcs[w.slot];
                self(self,l,w.x);self(self,r,w.y);
            };
            walk(walk,id(g.nodes.size()-1),k);
            helper.emit(samples,name+"-"+std::to_string(k),k,tree);
        }
    }
    // Test a traceback-discovered cross-package dependence. Replace all
    // permissions for these two rules so that each can be omitted even
    // when several policies bought the same split.
    void isolate() {
        std::ifstream in(root+"switch/two.tsv");
        string p,a,b;
        std::getline(in,p);
        check(p=="parent\tleft\tright","switch header");
        Wide goals[2]{};
        for(auto& goal:goals) {
            check(bool(in>>p>>a>>b),"switch row");
            auto parent=rank(mask(p)),child=rank(mask(a));
            check(parent!=none&&child!=none,"unknown switch split");
            goal=Audit::edge(parent,child);
        }
        check(!(in>>p)&&goals[0]!=goals[1],"expected two switch splits");
        constexpr U lo=1u<<16,hi=1u<<17;
        U seen=0;
        for(const auto& n:g.nodes)for(U j=n.start;j<n.stop;++j) {
            const auto code=Audit::edge(n.span,g.nodes[g.arcs[j].x].span);
            U bit=code==goals[0]?lo:code==goals[1]?hi:0;
            if(!bit)continue;
            check(tags[j]&(bit==lo?64:128),"bad switch ownership");
            tags[j]=bit;
            seen|=bit;
        }
        check(seen==(lo|hi),"unavailable switch rule");
        std::ofstream out(root+"switch/counts.tsv");
        out<<"context\tmenu\tcount\n";
        for(U context:{0u,192u,8191u}) {
            const string label=context==0?"old":context==192?"broad":"full";
            for(U choice:{0u,lo,hi,lo|hi}) {
                string arm=choice==0?"base":choice==lo?"lower":choice==hi?"upper":"both";
                out<<label<<'\t'<<arm<<'\t'<<select(context|choice)<<'\n'<<std::flush;
            }
        }
        check(bool(out.flush()),"isolation output");
    }

    void run(const N& old) const {
        std::ofstream out(root+"counts.tsv");
        out<<"arm\tmask\tcount\tgain\n";
        auto log=[&](const string& arm,U mask,Graph* dst=nullptr) {
            auto count=select(mask,dst);
            check(count>=old&&count<=g.total,"unlicensed count");
            out<<arm<<'\t'<<mask<<'\t'<<count<<'\t'<<count-old<<'\n'<<std::flush;
            return count;
        };
        check(log("old",0)==old,"old menu");
        constexpr U all=8191,extra=4096, ranked=15<<8, hist=2<<8, future=4<<8;
        out<<"full\t"<<all<<'\t'<<g.total<<'\t'<<g.total-old<<'\n';
        U bit=3;
        for(const string name:{"P","U","N","B"}) {
            Graph h;
            log(name,bit,&h);
            Audit a{h,root+name+"/"};
            a.read();
            a.colours();
            check(a.inside.back()[0]==old,"arm base");
            a.report();
            bit<<=2;
        }
        log("all-pairs",255);
        log("matched",63);
        std::array<N,4> mass;
        U i=0;
        for(const string name:{"L","R","J","D"}) {
            mass[i]=log(name,256<<i);
            log("ranked-without-"+name,ranked^(256<<i));
            ++i;
        }
        auto total=log("ranked",ranked);
        auto pair=log("RJ",hist|future);
        auto more=log("extra",extra);
        auto coverage=log("ranked-and-pairs",all^extra);
        auto neutral=log("neutral",ranked|extra);
        check(neutral>=total,"bad inclusion");
        std::ofstream bin(root+"bins.tsv"),samples(root+"samples.tsv");
        bin<<"menu\tbase\tshared_growth\tleft\tright\tjoint\n";
        samples<<"kind\tpackage\tclades\n";
        bins(bin,samples,"RJ",hist,future,old,mass[1],mass[2],pair);
        bins(bin,samples,"extra",all^extra,extra,old,coverage,more,g.total);
        check(bin.flush()&&samples.flush()&&out.flush(),"count output");
    }
};
}
int main(int argc,char** argv) try {
    if(argc==5&&string(argv[1])=="isolate") {
        Graph g;
        g.read(argv[2],N{argv[3]});
        Restrict x{g,argv[4]};
        x.read();
        x.isolate();
        return 0;
    }
    check(argc==6,"expected OLD N0 NEW N1 PREFIX");
    Graph a,b;
    a.read(argv[1],N{argv[2]}); b.read(argv[3],N{argv[4]});
    a.reverse(); b.reverse();
    {
        Product product(a,b);
        product.intersect();
        product.changes();
        check(product.matches.back().inside==a.total,"B21 wave language loss");
        std::cout<<'\n'<<std::flush;
    }
    Restrict x{b,argv[5]};
    x.read();
    x.run(a.total);
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
