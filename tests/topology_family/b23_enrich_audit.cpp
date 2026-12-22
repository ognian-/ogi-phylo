// Named-language audit independent of the preceding forecasts. Once
// both endpoint scores are 629, permission filtering computes every
// intermediate menu exactly on the final, deterministic chart.
#define main archived_package_driver
#include "b20_enrich_audit.cpp"
#undef main
namespace {
struct Restrict {
    const Graph& g;
    const string root;
    using Pair=std::array<Wide,2>;
    const string letters="CWFADHXILRETZO";
    static constexpr U cohorts=8;
    static constexpr U C=1,W=2,F=4,A=8,D=16,H=32,X=64,I=128,L=256,R=512,E=1024,T=2048,Z=4096,O=8192;
    static constexpr U paired=C|W|F|A|D|H|X|I;
    vector<U> tags;
    vector<N> in,out;
    struct Offer {U span;Pair keys;Mask m;N solo,context;};
    std::array<vector<Offer>,8> offers;
    using Inventory=std::unordered_map<Wide,U>;
    U rank(const Mask& key) const {
        auto i=std::lower_bound(g.spans.begin(),g.spans.end(),key,
            [](const Span& a,const Mask& b){return a.m<b;});
        return i==g.spans.end()||i->m!=key?none:id(i-g.spans.begin());
    }
    void install(const Inventory& licenses,bool extend=false) {
        if(!extend)tags.resize(g.arcs.size());
        for(const auto& n:g.nodes)for(U j=n.start;j<n.stop;++j) {
            if(extend&&!(tags[j]&(C|W|X)))continue;
            auto edge=Audit::edge(n.span,g.nodes[g.arcs[j].x].span);
            auto it=licenses.find(edge);
            if(it!=licenses.end())tags[j]|=it->second;
        }
    }
    void read() {
        Inventory licenses;
        licenses.reserve(4000000);
        for(U k=0;k<11;++k) {
            U bit=1u<<k;
            std::ifstream file(root+letters[k]+".tsv");
            string p,a,b;
            std::getline(file,p);
            check(p=="parent\tleft\tright","menu header");
            U i{};
            while(file>>p>>a>>b) {
                auto parent=mask(p),left=mask(a);
                auto x=rank(parent),y=rank(left);
                Wide key=Audit::edge(x,y);
                if(x!=none&&y!=none) {
                    auto& acquired=licenses[key];
                    check(!(acquired&bit),"repeated purchase");
                    acquired|=bit;
                }
                if(k<cohorts) {
                    auto& panel=offers[k];
                    if(i%2==0)panel.push_back({x,{key,0},parent});
                    else {
                        check(left==panel.back().m||mask(b)==panel.back().m,"detached purchased rules");
                        panel.back().keys[1]=key;
                    }
                }
                ++i;
            }
            check(file.eof()&&i&&(!(i%2)||k>=cohorts),"menu parse");
        }
        install(licenses);
    }
    bool use(U j,U permitted,U also) const {
        return !tags[j]||((tags[j]&permitted)&&(!also||(tags[j]&also)));
    }
    N select(U allowed,bool reverse=false,U also=0) {
        in.assign(g.nodes.size(),N(0));
        for(U i=0;i<g.nodes.size();++i) {
            const auto& n=g.nodes[i];
            if(n.start==n.stop)in[i]=1;
            for(U j=n.start;j<n.stop;++j)if(use(j,allowed,also)) {
                auto [a,b]=g.arcs[j];
                if(in[a]&&in[b])addmul(in[i],in[a],in[b]);
            }
        }
        check(g.spans.back().first+1==g.nodes.size()&&in.back()>0,"root");
        if(reverse) {
            out.assign(g.nodes.size(),N(0));out.back()=1;
            for(U i=id(g.nodes.size());i--;)if(out[i]) {
                const auto& n=g.nodes[i];
                for(U j=n.start;j<n.stop;++j)if(use(j,allowed,also)) {
                    auto [a,b]=g.arcs[j];
                    // Child may have zero old inside mass. The outside
                    // still includes its paths to old-only siblings.
                    if(in[b])addmul(out[a],out[i],in[b]);
                    if(in[a])addmul(out[b],out[i],in[a]);
                }
            }
        }
        return in.back();
    }
    // A selected package has one incoming and one outgoing split at
    // a previously absent span. No other fresh rule may appear in an
    // isolated trial. Compute all isolated trials in a single pass.
    void isolated() {
        vector<std::array<U,cohorts>> location(g.spans.size());
        for(U k=0;k<cohorts;++k)for(U j=0;j<offers[k].size();++j) {
            U span=offers[k][j].span;
            if(span==none)continue;
            check(!location[span][k],"multiple purchases at one middle");
            location[span][k]=j+1;
        }
        auto extend=[&](U i,U j,U m,U sibling) {
            const auto& row=g.nodes[m];
            if(!in[sibling])return;
            for(U t=row.start;t<row.stop;++t) {
                U mask=tags[j]&tags[t]&paired;
                if(!mask)continue;
                auto [x,z]=g.arcs[t];
                if(!in[x]||!in[z])continue;
                N contribution=out[i]*in[sibling]*in[x]*in[z];
                while(mask) {
                    U k=std::countr_zero(mask);mask&=mask-1;
                    auto slot=location[row.span][k];
                    check(slot>0,"unknown midpoint");
                    auto& p=offers[k][slot-1];
                    check(p.keys[0]==Audit::edge(row.span,g.nodes[x].span)&&
                        p.keys[1]==Audit::edge(g.nodes[i].span,g.nodes[g.arcs[j].x].span),"wrong pair");
                    p.solo+=contribution;
                }
            }
        };
        for(U i=0;i<g.nodes.size();++i)if(out[i]) {
            auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j)if(tags[j]&paired) {
                auto [a,b]=g.arcs[j];
                extend(i,j,a,b);extend(i,j,b,a);
            }
        }
    }
    void alternatives() {
        Inventory extra;
        auto& c=offers[0];auto& w=offers[1];auto& x=offers[6];auto& neg=offers[7];
        auto add=[&](const Offer& o,U arm){
            check(o.span!=none&&o.solo,"missing oracle response");
            for(auto key:o.keys)extra[key]|=arm;
        };
        // Diagnostic hindsight selector. No budget or ranking in the
        // acquisition process observes these isolated measured volumes.
        check(c.size()==w.size(),"unpaired arms");
        for(U i=0;i<c.size();++i) {
            check(c[i].m==w[i].m&&c[i].keys!=w[i].keys,"whole and cross");
            add(c[i].solo>w[i].solo?c[i]:w[i],O);
        }
        U ic=0,incompatible=0;
        for(auto& q:x) {
            if(ic<c.size()&&c[ic].m==q.m)++ic;
            else add(q,Z);
            if(incompatible<neg.size()&&neg[incompatible].m==q.m) {
                ++incompatible;
                add(q,T);
            }
        }
        check(ic==c.size()&&incompatible==neg.size(),"matched combinations");
        install(extra,true);
    }
    void follow(const N& old) {
        const string names="SVJKM";
        Inventory licenses;
        licenses.reserve(2500000);
        for(U k=0;k<names.size();++k) {
            std::ifstream file(root+names[k]+".tsv");
            string p,a,b;
            std::getline(file,p);
            check(p=="parent\tleft\tright","menu header");
            while(file>>p>>a>>b) {
                auto parent=rank(mask(p)),child=rank(mask(a));
                // Every selected purchase came from a literal neutral
                // tree. No selected split can vanish at equal price.
                check(parent!=none&&child!=none,"missing purchased span");
                auto& tag=licenses[Audit::edge(parent,child)];
                check(!(tag&(1u<<k)),"repeated purchase");
                tag|=1u<<k;
            }
            check(file.eof(),"input");
        }
        install(licenses);
        for(auto& n:g.nodes)for(U j=n.start;j<n.stop;++j)if(tags[j])
            licenses.erase(Audit::edge(n.span,g.nodes[g.arcs[j].x].span));
        check(licenses.empty(),"missing neutral offer");
        std::ofstream prices(root+"wave-counts.tsv"),bins(root+"wave-bins.tsv");
        prices<<"arm\tmask\tcount\tgain\n";
        bins<<"menu\tbase\tshared_growth\tleft\tright\tjoint\n";
        std::map<U,N> mass;
        auto log=[&](const string& arm,U mask) {
            auto n=select(mask);
            check(n>=old&&n<=g.total,"unlicensed wave");
            prices<<arm<<'\t'<<mask<<'\t'<<n<<'\t'<<n-old<<'\n'<<std::flush;
            mass[mask]=n;
            return n;
        };
        check(log("first",0)==old&&log("wave",31)==g.total,"wave endpoints");
        for(U k=0;k<names.size();++k)log(string(1,names[k]),1u<<k);
        auto compare=[&](const string& arm,U l,U r) {
            N joint=mass.contains(l|r)?mass.at(l|r):log(arm,l|r);
            N common=select(l,false,r),a=mass.at(l),b=mass.at(r);
            check(common>=old&&common<=a&&common<=b&&joint+common>=a+b,"wave intersection");
            bins<<arm<<'\t'<<old<<'\t'<<common-old<<'\t'<<a-common<<'\t'<<b-common<<'\t'<<joint+common-a-b<<'\n';
        };
        compare("SV",1,2);compare("JK",4,8);compare("controls",3,12);compare("expanded",15,16);
        for(U k=0;k<4;++k)log("omit-"+string(1,names[k]),31^(1u<<k));
        check(prices.flush()&&bins.flush(),"wave receipts");
    }
    void run(const N& old) {
        std::ofstream prices(root+"counts.tsv"),cases(root+"individual.tsv"),summary(root+"activation.tsv");
        std::map<U,N> mass;
        prices<<"arm\tmask\tcount\tgain\n";
        cases<<"arm\ti\tsolo\tcontext\n";
        summary<<"arm\tpurchases\tactive_alone\tactive_pooled\talone\tpooled\tmultiple\n";
        auto log=[&](const string& arm,U mask,bool outside=false) {
            N count=select(mask,outside);
            check(count>=old&&count<=g.total,"unlicensed count");
            prices<<arm<<'\t'<<mask<<'\t'<<count<<'\t'<<count-old<<'\n'<<std::flush;
            mass[mask]=count;
            return count;
        };
        check(log("old",0,true)==old,"old menu");
        isolated();
        alternatives();
        constexpr U all=(E<<1)-1;
        check(log("full",all)==g.total,"full menu");
        for(U k=0;k<letters.size();++k) {
            U bit=1u<<k;
            N growth=log(string(1,letters[k]),bit,k<cohorts)-old;
            if(k>=cohorts)continue;
            U active{},pooled{};
            N solo;
            for(U i=0;i<offers[k].size();++i) {
                auto& q=offers[k][i];
                if(q.span!=none) {
                    auto& span=g.spans[q.span];
                    for(U j=span.first;j<span.end;++j)addmul(q.context,in[j],out[j]);
                }
                check(q.solo<=q.context&&q.context<=growth,"invalid support");
                if(bit==C||bit==W||bit==A||bit==D||bit==X)check(q.solo>0,"coherent trial absent");
                cases<<letters[k]<<'\t'<<i<<'\t'<<q.solo<<'\t'<<q.context<<'\n';
                active+=q.solo!=0;pooled+=q.context!=0;solo+=q.solo;
            }
            check(solo<=growth,"negative interaction");
            summary<<letters[k]<<'\t'<<offers[k].size()<<'\t'<<active<<'\t'<<pooled<<'\t'<<solo<<'\t'<<growth<<'\t'<<growth-solo<<'\n'<<std::flush;
        }
        // Inclusion-exclusion separates trees obtainable by both,
        // either alone and only the combined policy.
        std::ofstream bins(root+"bins.tsv");
        bins<<"menu\tbase\tshared_growth\tleft\tright\tjoint\n";
        auto compare=[&](const string& arm,U left,U right) {
            N joint=mass.contains(left|right)?mass.at(left|right):log(arm,left|right);
            N common=select(left,false,right);
            auto& l=mass.at(left);auto& r=mass.at(right);
            check(old<=common&&common<=l&&common<=r&&joint+common>=l+r,"menu intersection");
            bins<<arm<<'\t'<<old<<'\t'<<common-old<<'\t'<<l-common<<'\t'<<r-common<<'\t'<<joint+common-l-r<<'\n';
        };
        compare("CW",C,W);compare("CF",C,F);compare("DH",D,H);
        compare("LR",L,R);
        compare("CR",C,R);compare("WR",W,R);compare("AR",A,R);
        compare("CR-versus-WR",C|R,W|R);
        log("RE",R|E);
        compare("CRE",C,R|E);compare("WRE",W,R|E);compare("ARE",A,R|E);
        compare("CRE-versus-WRE",C|R|E,W|R|E);
        log("crossed",X|D);
        log("whole",W|L|R|H);
        compare("crossed-and-whole",X|D,W|L|R|H);
        log("controls",all^E);
        compare("expanded",all^E,E);
        log("without-rescue",all^D);
        log("without-cross-policies",E|L|R|H|W);
        check(prices.flush()&&cases.flush()&&summary.flush()&&bins.flush(),"audit receipts");
    }
};
}
int main(int argc,char** argv) try {
    bool wave=argc==7&&string(argv[6])=="wave";
    check(argc==6||wave,"expected OLD N0 NEW N1 PREFIX [wave]");
    Graph a,b;
    a.read(argv[1],N{argv[2]}); b.read(argv[3],N{argv[4]});
    a.reverse(); b.reverse();
    {
        Product product(a,b);
        product.intersect();
        product.changes();
        check(product.matches.back().inside==a.total,"old language loss");
        std::cout<<'\n'<<std::flush;
    }
    Restrict x{b,argv[5]};
    if(wave)x.follow(a.total);
    else {x.read();x.run(a.total);}
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
