// Locked d10 prospective offers. No enlarged charts can enter this process.
#include "b22_enrich_targets.hpp"
namespace {
struct Item {
    U probe{},root{},branch{},anchor{},mate{},evidence{none},depth{},approx_a{},approx_b{};
    bool reverse{};
    Tripod a{},b{};
    std::array<U,6> spine{};
    const Tripod& first() const {return reverse?b:a;}
    const Tripod& second() const {return reverse?a:b;}
    std::array<U,2> group() const {return {U(std::popcount(anchor)),U(std::popcount(mate))};}
};
struct Panel {
    Basis& basis;
    Search& s;
    const Graph& g;
    std::map<std::array<U,3>,U> outcomes;
    vector<Arc> up;
    vector<U> in,out;
    using Arms=std::array<vector<Item>,4>;
    Arms selected;
    vector<Item> pool[3];
    Panel(Basis& b):basis(b),s(b.s),g(b.g) {
        up.assign(g.nodes.size(),Arc{none,none});
        for(U i=id(g.nodes.size());i--;) {
            const auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j) {
                auto [a,c]=g.arcs[j];
                if(up[a].x==none)up[a]={i,c};
                if(up[c].x==none)up[c]={i,a};
            }
        }
        for(const auto& n:g.nodes) {
            in.push_back(mpz_sizeinbase(n.inside.get_mpz_t(),2));
            out.push_back(mpz_sizeinbase(n.outside.get_mpz_t(),2));
        }
    }
    U volume(const Tripod& t) const {return out[t.p]+in[t.x]+in[t.y]+in[t.z];}
    void draw(U count) {
        s.rng.state=0x45f247df93048b3aULL;
        Draw d;
        const auto& v=s.in;
        for(U j=0;j<count;++j) {
            if(!s.generate(d))continue;
            auto& t=d.b;
            auto inner=join(join(v[t.x],v[t.y]),v[t.z]);
            for(auto it=d.spine.rbegin();it!=d.spine.rend();++it)inner=join(inner,v[*it]);
            auto x=v[d.a.x],y=v[d.a.y],z=v[d.a.z];
            if(d.branch==0)x=inner;
            if(d.branch==1)y=inner;
            if(d.branch==2)z=inner;
            auto base=join(join(x,y),z);
            auto first=join(join(x,z),y);
            auto second=d.right;
            // For a fork, A's chosen child realization is required even
            // when only B rotates. d.right would use the default A row.
            if(d.branch==3) {
                auto rotated=s.rotated(t);
                for(auto it=d.spine.rbegin();it!=d.spine.rend();++it)rotated=join(rotated,v[*it]);
                second=join(base,rotated);
                base=join(base,inner);first=join(first,inner);
            }
            auto price=[&](const Response& p){return join(p,s.out[d.root]).cost;};
            check(price(base)==629,"broken donor");
            U a=price(first),b=price(second),p=price(d.both);
            ++outcomes[{a,b,p}];
            check(std::min({a,b,p})>=629,"strict improvement requires its own chart");
            if(p>630||std::min(a,b)!=629||std::max(a,b)!=p)continue;
            U dummy{};
            U right=basis.charge(d.b,dummy);
            if(!right)continue;
            U left=basis.charge(d.a,dummy);
            if(!left)continue;
            Item e{};
            e.probe=j;e.root=d.root;e.branch=d.branch;e.a=d.a;e.b=d.b;e.reverse=a==630;
            e.depth=id(d.spine.size());
            check(e.depth<=e.spine.size(),"too deep");
            std::copy(d.spine.begin(),d.spine.end(),e.spine.begin());
            e.anchor=e.reverse?right:left;e.mate=e.reverse?left:right;
            e.approx_a=volume(e.first());e.approx_b=volume(e.second());
            if(p==630)e.evidence=basis.find(e.second());
            pool[p==629?2:e.evidence==none?1:0].push_back(e);
        }
    }
    vector<Rule> fresh(const Item& q) const {
        vector<Rule> f;
        basis.append(f,q.first(),q.anchor);basis.append(f,q.second(),q.mate);
        return f;
    }
    void select() {
        std::map<std::array<U,2>,vector<Item>> groups[3];
        std::ofstream outlog(basis.folder+"selection.tsv");
        outlog<<"arm\ta\tb\tcandidates\tdisjoint\ttaken\n";
        string names="PUNB";
        std::map<std::array<U,2>,U> counts[3];
        for(U k=0;k<3;++k) {
            std::set<Rule> seen;
            for(auto& q:pool[k]) {
                ++counts[k][q.group()];
                auto f=fresh(q);
                if(std::any_of(f.begin(),f.end(),[&](auto& r){return seen.contains(r);}))continue;
                seen.insert(f.begin(),f.end());
                groups[k][q.group()].push_back(q);
                if(k==1&&selected[3].size()<20000)selected[3].push_back(q);
            }
        }
        auto diff=[](U a,U b){return std::max(a,b)-std::min(a,b);};
        auto distance=[&](const Item& q,const Item& z){
            return std::array<U,5>{U(q.anchor!=z.anchor)+U(q.mate!=z.mate),
                U(q.reverse!=z.reverse),U((q.branch==3)!=(z.branch==3)),
                diff(q.approx_a,z.approx_a)+diff(q.approx_b,z.approx_b),diff(q.depth,z.depth)};
        };
        for(U a:{1u,2u})for(U b:{1u,2u}) {
            std::array<U,2> key{a,b};
            U n=none;
            for(auto& x:groups)n=std::min(n,id(x[key].size()));
            for(U k=0;k<3;++k)
                outlog<<names[k]<<'\t'<<a<<'\t'<<b<<'\t'<<counts[k][key]<<'\t'
                      <<groups[k][key].size()<<'\t'<<n<<'\n';
            for(U j=0;j<n;++j) {
                auto& q=groups[0][key][j];
                selected[0].push_back(q);
                for(U k=1;k<3;++k) {
                    auto& row=groups[k][key];
                    auto pos=std::min_element(row.begin()+j,row.end(),[&](auto& x,auto& y){
                        return distance(q,x)<distance(q,y);
                    });
                    std::swap(row[j],*pos);selected[k].push_back(row[j]);
                }
            }
        }
        check(bool(outlog.flush()),"selection");
    }
    string tree(const Item& q,bool a,bool b,bool alt) const {
        vector<Mask> spans;
        auto pair=[&](Mask l,Mask r){auto m=unite(l,r);spans.push_back(m);return m;};
        auto inside=[&](auto self,U i)->Mask {
            auto& n=g.nodes[i];
            if(n.start==n.stop)return s.label(i);
            auto [l,r]=g.arcs[n.start];
            return pair(self(self,l),self(self,r));
        };
        auto get=[&](U i){return inside(inside,i);};
        auto act=[&](Mask x,Mask y,Mask z,bool on){return pair(pair(x,on?z:y),on?y:z);};
        U top=q.root;
        Mask m{};
        if(alt) {
            auto& t=basis.bank[q.evidence].t;
            top=t.p;m=act(get(t.x),get(t.y),get(t.z),b);
        } else {
            if(q.reverse)std::swap(a,b);
            m=act(get(q.b.x),get(q.b.y),get(q.b.z),b);
            for(U j=q.depth;j--;)m=pair(m,get(q.spine[j]));
            auto first=act(q.branch==0?m:get(q.a.x),q.branch==1?m:get(q.a.y),q.branch==2?m:get(q.a.z),a);
            m=q.branch==3?pair(first,m):first;
        }
        check(m==s.label(top),"bad local tree");
        for(U i=top;up[i].x!=none;) {
            auto [p,b]=up[i];
            m=pair(m,get(b));i=p;
        }
        check(m==g.spans.back().m&&spans.size()==296,"missing leaves");
        spans.pop_back();std::sort(spans.begin(),spans.end());
        std::ostringstream line;
        for(U i=0;i<spans.size();++i)line<<(i?",":"")<<name(spans[i]);
        return line.str();
    }
    void save() {
        const auto& root=basis.folder;
        std::ofstream examples(root+"physical.tsv"),all(root+"matched.tsv"),quotes(root+"prices.tsv");
        examples<<"arm\trow\told\ta\tb\tab\tbank_old\tbank_b\n";
        all<<"arm\trow\tprobe\treverse\tbranch\tdepth\tanchor\tmate\ta_bits\tb_bits\tbank_probe\n";
        quotes<<"left\tright\tjoint\tdraws\n";
        for(auto& [key,v]:outcomes)quotes<<key[0]<<'\t'<<key[1]<<'\t'<<key[2]<<'\t'<<v<<'\n';
        string names="PUNB";
        for(U k=0;k<4;++k) {
            auto dir=root+names[k]+"/";
            std::ofstream a(dir+"A.tsv"),b(dir+"B.tsv"),log(dir+"paths.tsv");
            for(auto o:{&a,&b})*o<<"parent\tleft\tright\n";
            log<<"probe\tparent\tbranch\tsiblings\tA\tAc\tAx\tAy\tAz\tB\tBc\tBx\tBy\tBz"
               <<"\tprice_a\tprice_b\tprice_joint\tnew_a\tnew_b\n";
            U j=0;
            for(auto& q:selected[k]) {
                auto f=fresh(q);
                auto count=q.group();
                for(U i=0;i<f.size();++i)f[i].print(i<count[0]?a:b);
                U price=k==2?629:630;
                log<<q.probe<<'\t'<<q.root<<'\t'<<q.branch<<'\t';
                if(!q.depth)log<<'-';
                for(U i=0;i<q.depth;++i)log<<(i?",":"")<<q.spine[i];
                log<<'\t';q.a.print(log);log<<'\t';q.b.print(log);
                log<<"\t629\t"<<price<<'\t'<<price<<'\t'<<count[0]<<'\t'<<count[1]<<'\n';
                all<<names[k]<<'\t'<<j<<'\t'<<q.probe<<'\t'<<q.reverse<<'\t'<<q.branch
                   <<'\t'<<q.depth<<'\t'<<q.anchor<<'\t'<<q.mate<<'\t'<<q.approx_a<<'\t'<<q.approx_b
                   <<'\t'<<(q.evidence==none?none:basis.bank[q.evidence].probe)<<'\n';
                if(j<(k==0?64u:k<3?4u:0u)) {
                    examples<<names[k]<<'\t'<<j<<'\t'<<tree(q,0,0,0)<<'\t'<<tree(q,1,0,0)
                            <<'\t'<<tree(q,0,1,0)<<'\t'<<tree(q,1,1,0);
                    if(k==0)examples<<'\t'<<tree(q,0,0,1)<<'\t'<<tree(q,0,1,1);
                    else examples<<"\t-\t-";
                    examples<<'\n';
                }
                ++j;
            }
            check(a.flush()&&b.flush()&&log.flush(),"arm writes");
        }
        check(examples.flush()&&all.flush()&&quotes.flush(),"panel writes");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==8,"OBS GRAMMAR COUNT A20/ A21/ OUTPUT/ DRAWS");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Basis b(h,argv[4],argv[5],argv[6]);
    Panel panel(b);
    panel.draw(std::stoul(argv[7]));
    panel.select();panel.save();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
