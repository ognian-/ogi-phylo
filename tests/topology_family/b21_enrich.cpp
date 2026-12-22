// Research driver. A restricted state can mix raw responses. Use the same
// concrete child realizations for each of the four physical prices.
#define main archived_search_driver
#include "a19_enrich.cpp"
#undef main
namespace {
struct Quad {
    U probe{},root{},branch{},left{},right{},price{};
    Tripod a{},b{};
    vector<U> spine;
};
struct Half {
    vector<Rule> fresh;
    Wide mass{};
    U neutral{},uphill{};
};
struct Offer {
    U path{},n{},u{};
    bool reverse{};
};
struct Proposal {
    const Graph& g;
    Search& s;
    string folder;
    vector<Arc> upwards;
    vector<Half> halves;
    vector<Quad> paths;
    vector<Offer> candidates[2];
    std::set<Rule> dormant;
    std::map<std::array<Rule,2>,U> lookup;
    std::map<std::array<U,3>,U> observed;
    vector<Wide> inside, outside;
    Proposal(const Graph& graph,Search& donor,const string& prefix,const string& old)
        :g(graph),s(donor),folder(prefix) {
        upwards.assign(g.nodes.size(),Arc{none,none});
        for(U i=id(g.nodes.size());i--;) {
            const auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j) {
                auto [a,b]=g.arcs[j];
                if(upwards[a].x==none)upwards[a]={i,b};
                if(upwards[b].x==none)upwards[b]={i,a};
            }
        }
        // Third is contained in the old accepting grammar. Restore all
        // B20 purchases too, including rules with no winning realizations.
        for(auto tag : {"A.tsv","B.tsv"}) {
            std::ifstream in(old+tag);
            string p,a,b;
            std::getline(in,p);
            while(in>>p>>a>>b) {
                Rule r(mask(a),mask(b));
                check(unite(r.l,r.r)==mask(p),"broken old menu");
                if(!s.known(r))dormant.insert(r);
            }
            check(in.eof(),"missing B20 menu");
        }
        auto magnitude=[](const N& v) {
            long e{};
            const auto u=mpz_get_d_2exp(&e,v.get_mpz_t());
            return (Wide(e)<<16)+Wide((u-0.5)*131072);
        };
        for(auto& n:g.nodes) {
            inside.push_back(magnitude(n.inside));
            outside.push_back(magnitude(n.outside));
        }
    }
    U offer(const Tripod& t,U price) {
        auto rules=s.rules(t);
        const auto& key=rules;
        auto pos=lookup.find(key);
        if(pos==lookup.end()) {
            Half h{};
            for(auto& r:rules)if(!s.known(r)&&!dormant.contains(r))h.fresh.push_back(r);
            pos=lookup.emplace(key,h.fresh.empty()?none:id(halves.size())).first;
            if(pos->second!=none)halves.push_back(std::move(h));
        }
        if(pos->second==none)return none;
        auto& h=halves[pos->second];
        if(price==629)++h.neutral;
        else ++h.uphill;
        h.mass=std::max(h.mass,outside[t.p]+inside[t.x]+inside[t.y]+inside[t.z]);
        return pos->second;
    }
    // Restore B's selected production, the unchanged spine and the actual
    // selected production at A. The canonical realization at a parent row
    // need not be the realization that this draw just selected.
    Response local(const Quad& q,bool a,bool b) const {
        auto& v=s.in;
        const auto& t=q.b;
        auto inn=join(join(v[t.x],v[b?t.z:t.y]),v[b?t.y:t.z]);
        for(auto it=q.spine.rbegin();it!=q.spine.rend();++it)inn=join(inn,v[*it]);
        auto x=v[q.a.x],y=v[q.a.y],z=v[q.a.z];
        if(q.branch==0)x=inn;
        if(q.branch==1)y=inn;
        if(q.branch==2)z=inn;
        auto first=join(join(x,a?z:y),a?y:z);
        return q.branch==3?join(first,inn):first;
    }
    void pool(U trials) {
        Draw d;
        for(U probe=0;probe<trials;++probe) {
            if(!s.generate(d))continue;
            Quad q{probe,d.root,d.branch,0,0,0,d.a,d.b,d.spine};
            auto price=[&](bool a,bool b){return join(local(q,a,b),s.out[d.root]).cost;};
            check(price(0,0)==629,"broken donor realization");
            auto a=price(1,0),b=price(0,1),p=price(1,1);
            ++observed[{a,b,p}];
            check(std::min({a,b,p})>=629,"strict improvement requires its own chart");
            auto left=a>630?none:offer(q.a,a);
            auto right=b>630?none:offer(q.b,b);
            if(left==none||right==none||std::min(a,b)!=629||std::max(a,b)!=p)continue;
            if(a==630)std::swap(left,right);
            candidates[p-629].push_back({id(paths.size()),left,right,a==630});
            q.left=a;q.right=b;q.price=p;
            paths.push_back(std::move(q));
        }
        std::ofstream out(folder+"prices.tsv");
        out<<"left\tright\tjoint\tdraws\n";
        for(auto& [key,v]:observed)out<<key[0]<<'\t'<<key[1]<<'\t'<<key[2]<<'\t'<<v<<'\n';
        check(bool(out.flush()),"prices");
    }
    // Return the concrete tree. A state ID denotes its first production
    // except at the two exchange points, recorded spine and ancestor path.
    string literal(const Offer& o,bool n,bool u) const {
        const auto& q=paths[o.path];
        if(o.reverse)std::swap(n,u);
        vector<Mask> spans;
        auto combine=[&](Mask a,Mask b){auto m=unite(a,b);spans.push_back(m);return m;};
        auto tree=[&](auto self,U i)->Mask {
            const auto& r=g.nodes[i];
            if(r.start==r.stop)return s.label(i);
            auto [l,rhs]=g.arcs[r.start];
            return combine(self(self,l),self(self,rhs));
        };
        auto get=[&](U i){return tree(tree,i);};
        auto step=[&](Mask x,Mask y,Mask z,bool edit) {
            return combine(combine(x,edit?z:y),edit?y:z);
        };
        auto t=q.b;
        auto m=step(get(t.x),get(t.y),get(t.z),u);
        for(auto it=q.spine.rbegin();it!=q.spine.rend();++it)m=combine(m,get(*it));
        auto first=step(q.branch==0?m:get(q.a.x),q.branch==1?m:get(q.a.y),
                        q.branch==2?m:get(q.a.z),n);
        auto top=q.branch==3?combine(first,m):first;
        check(top==s.label(q.root),"bad literal root");
        for(U i=q.root;upwards[i].x!=none;) {
            auto [p,b]=upwards[i];
            top=combine(top,get(b));i=p;
        }
        check(top==g.spans.back().m&&spans.size()==296,"lost context");
        spans.pop_back();
        std::sort(spans.begin(),spans.end());
        std::ostringstream line;
        for(size_t i=0;i<spans.size();++i)line<<(i?",":"")<<name(spans[i]);
        return line.str();
    }
    using Groups=std::map<std::array<U,2>,vector<Offer>>;
    void save(U trials,U budget,U extra) const {
        const string names[]{"N","U","R","S"};
        Groups groups[4];
        std::set<Rule> acquired;
        std::ofstream tally(folder+"selection.tsv"),log(folder+"paths.tsv");
        tally<<"arm\ttrials\teligible\tsize_a\tsize_b\tavailable\ttaken\talternate\n";
        log<<"arm\tprobe\tparent\tbranch\tsiblings\tA\tAc\tAx\tAy\tAz\tB\tBc\tBx\tBy\tBz"
           <<"\tprice_a\tprice_b\tprice_joint\treverse\tnew_a\tnew_b\tseen_neutral\tmass_a\tmass_b\n";
        auto free=[&](U i,const auto& seen){
            for(auto& r:halves[i].fresh)if(seen.contains(r))return false;
            return true;
        };
        auto mark=[&](U i,auto& seen){for(auto& r:halves[i].fresh)seen.insert(r);};
        for(U arm=0;arm<4;++arm) {
            auto order=candidates[arm%2];
            std::set<Rule> seen;
            if(arm>=2) {
                auto rank=[&](const Offer& o) {
                    const auto& a=halves[o.n];const auto& b=halves[o.u];
                    return std::array<Wide,3>{b.neutral>0,std::max(a.mass,b.mass),std::min(a.mass,b.mass)};
                };
                std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return rank(a)>rank(b);});
            }
            for(auto& o:order) {
                if(!free(o.n,seen)||!free(o.u,seen))continue;
                mark(o.n,seen);mark(o.u,seen);
                groups[arm][{id(halves[o.n].fresh.size()),id(halves[o.u].fresh.size())}].push_back(o);
            }
        }
        std::ofstream physical(folder+"physical.tsv");
        physical<<"case\told\ta\tb\tab\n";
        U sample=0;
        for(U arm=0;arm<4;++arm) {
            std::ofstream a(folder+names[arm]+"a.tsv"),b(folder+names[arm]+"b.tsv");
            for(auto file:{&a,&b})*file<<"parent\tleft\tright\n";
            for(U i:{1,2})for(U j:{1,2}) {
                auto& row=groups[arm][{i,j}];
                U n=budget;
                for(auto& g:groups)n=std::min(n,id(g[{i,j}].size()));
                U alternate=0;
                for(U k=0;k<n;++k) {
                    const auto& o=row[k];auto& q=paths[o.path];
                    for(auto& rule:halves[o.n].fresh)rule.print(a);
                    for(auto& rule:halves[o.u].fresh)rule.print(b);
                    mark(o.n,acquired);mark(o.u,acquired);
                    if(arm==3&&sample<8) {
                        physical<<sample++<<'\t'<<literal(o,0,0)<<'\t'<<literal(o,1,0)
                                <<'\t'<<literal(o,0,1)<<'\t'<<literal(o,1,1)<<'\n';
                    }
                    log<<names[arm]<<'\t'<<q.probe<<'\t'<<q.root<<'\t'<<q.branch<<'\t';
                    if(q.spine.empty())log<<'-';
                    for(U k=0;k<q.spine.size();++k)log<<(k?",":"")<<q.spine[k];
                    log<<'\t';q.a.print(log);log<<'\t';q.b.print(log);
                    log<<"\t629\t"<<q.price<<'\t'<<q.price<<'\t'<<o.reverse<<'\t'<<i<<'\t'<<j
                       <<'\t'<<halves[o.u].neutral<<'\t'<<halves[o.n].mass<<'\t'<<halves[o.u].mass<<'\n';
                    alternate+=halves[o.u].neutral>0;
                }
                tally<<names[arm]<<'\t'<<trials<<'\t'<<candidates[arm%2].size()<<'\t'<<i<<'\t'<<j
                     <<'\t'<<row.size()<<'\t'<<n<<'\t'<<alternate<<'\n';
            }
            check(a.flush()&&b.flush(),"purchase receipts");
        }
        check(physical.flush()&&sample==8&&log.flush()&&tally.flush(),"bundle receipts");
        vector<U> order;
        for(U i=0;i<halves.size();++i)if(halves[i].neutral)order.push_back(i);
        std::stable_sort(order.begin(),order.end(),[&](auto a,auto b){return halves[a].mass>halves[b].mass;});
        std::ofstream out(folder+"extra.tsv");
        out<<"parent\tleft\tright\n";
        U bought=0;
        for(U i:order) {
            if(bought>=extra)break;
            if(!free(i,acquired))continue;
            for(auto& r:halves[i].fresh)r.print(out);
            ++bought;mark(i,acquired);
        }
        check(bool(out.flush()),"additional purchases");
        std::cout<<"dormant\tendpoints\teligible\textra\tdistinct_splits\n"
                 <<dormant.size()<<'\t'<<halves.size()<<'\t'<<paths.size()<<'\t'<<bought<<'\t'
                 <<acquired.size()<<'\n';
    }
};
}
int main(int argc,char** argv) try {
    check(argc==9,"OBS B20 COUNT INPUT/ OUTPUT/ DRAWS LIMIT EXTRA");
    Observations obs(argv[1]);
    Graph g;
    g.read(argv[2],N{argv[3]});
    g.reverse();
    vector<Response> profiles;
    for(auto& state:g.nodes) {
        if(state.start==state.stop)profiles.push_back(obs.tips[singleton(g.spans[state.span].m)+1]);
        else {
            auto [x,y]=g.arcs[state.start];
            profiles.push_back(join(profiles[x],profiles[y]));
        }
    }
    Search donor(g,profiles,obs);
    donor.rng.state=0x9dabf43ab9f3712fULL;
    Proposal p(g,donor,argv[5],argv[4]);
    const U trials=std::stoul(argv[6]);
    p.pool(trials);
    p.save(trials,std::stoul(argv[7]),std::stoul(argv[8]));
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
