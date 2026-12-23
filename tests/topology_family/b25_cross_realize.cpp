// Turn single-site projection witnesses into physical trees at a fixed
// receiving clade. Rebuild all sites together and check every full price
// with an independent scalar Sankoff traversal on the resulting trees.
#include "b24_cross_domains.hpp"
namespace {
U at(const Response& r,U k) {return (r.sets[k/16]>>(4*(k%16)))&15;}
struct Tree {
    Response response;
    vector<U> postfix;
};
Tree graft(Tree a,const Tree& b) {
    a.response=join(a.response,b.response);
    a.postfix.insert(a.postfix.end(),b.postfix.begin(),b.postfix.end());
    a.postfix.push_back(none);
    return a;
}
U sankoff(const Tree& tree,const Observations& obs) {
    // All branches, including the branch to the reference leaf, have
    // unordered unit costs. The assembly edge is subdivided to root here.
    std::array<bool,298> seen{};
    for(auto i:tree.postfix)if(i!=none) {
        check(i<seen.size()&&!seen[i],"repeated leaf");
        seen[i]=true;
    }
    check(std::count(seen.begin(),seen.end(),true)==298,"leaf coverage");
    U cost=0;
    for(U k=0;k<obs.width;++k){
        std::array<std::array<U,4>,298> stack;
        U n=0;
        for(auto i:tree.postfix){
            if(i!=none) {
                for(U h=0;h<4;++h)stack[n][h]=!(at(obs.tips[i],k)&(1u<<h));
                ++n;
            }else{
                check(n>=2,"postfix underflow");
                auto& b=stack[--n];auto& a=stack[n-1];
                for(U h=0;h<4;++h)a[h]+=b[h];
                U cap=*std::min_element(a.begin(),a.end())+1;
                for(auto& d:a)d=std::min(d,cap);
            }
        }
        check(n==1,"tree closure");
        cost+=*std::min_element(stack[0].begin(),stack[0].end());
    }
    return cost;
}
struct Record {
    U column,unseen,strict;
    string middle;
    std::array<string,4> endpoint;
    std::array<U,4> target;
    int delta;
};
struct Back {U a,b,x,y;};
struct Realizer {
    const Graph& g;
    const Observations& obs;
    U k;
    vector<Cell> in,out;
    vector<std::array<Back,16>> above;
    template<class Fun>
    static bool choices(U a,U b,Fun f) {
        for(U i=a;i;i&=i-1)for(U j=b;j;j&=j-1){
            U x=std::countr_zero(i),y=std::countr_zero(j);
            if(f(x,y,fitch(x,y)))return true;
        }
        return false;
    }
    void propagate(){
        in.resize(g.nodes.size());out.resize(g.nodes.size());above.resize(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i){
            auto& n=g.nodes[i];
            if(n.start==n.stop)in[i]=1u<<at(obs.tips[singleton(g.spans[n.span].m)+1],k);
            for(U j=n.start;j<n.stop;++j){
                auto [a,b]=g.arcs[j];
                in[i]|=merge(in[a],in[b]);
            }
        }
        for(U i=id(g.nodes.size());i--;){
            auto& n=g.nodes[i];
            if(n.span==g.root())out[i]=1u<<at(obs.tips[0],k);
            auto add=[&](U a,U b){
                choices(out[i],in[b],[&](U x,U y,U d){
                    if(!((out[a]>>d)&1))above[a][d]={i,b,x,y};
                    out[a]|=1u<<d;
                    return false;
                });
            };
            for(U j=n.start;j<n.stop;++j){
                auto [a,b]=g.arcs[j];add(a,b);add(b,a);
            }
            check(in[i]&&out[i],"dead state");
        }
    }
    Tree inside(U i,U target) const {
        auto& n=g.nodes[i];
        if(n.start==n.stop){
            U leaf=singleton(g.spans[n.span].m)+1;
            check(target==at(obs.tips[leaf],k),"tip response");
            return {obs.tips[leaf],{leaf}};
        }
        for(U j=n.start;j<n.stop;++j){
            auto [a,b]=g.arcs[j];
            Tree t;
            if(choices(in[a],in[b],[&](U x,U y,U d){
                if(target!=d)return false;
                t=graft(inside(a,x),inside(b,y));return true;
            }))return t;
        }
        throw std::runtime_error("absent inside witness");
    }
    Tree outside(U i,U target) const {
        if(g.nodes[i].span==g.root()){
            check(target==at(obs.tips[0],k),"reference response");
            return {obs.tips[0],{0}};
        }
        auto [p,b,x,y]=above[i][target];
        check(p>i&&x&&y,"missing exterior witness");
        return graft(outside(p,x),inside(b,y));
    }
    Tree endpoint(U first,U second,bool upper,U target) const {
        auto& a=g.spans.at(first);auto& b=g.spans.at(second);
        for(U i=a.first;i<a.end;++i)for(U j=b.first;j<b.end;++j) {
            Tree t;
            if(choices(in[i],upper?out[j]:in[j],[&](U x,U y,U d){
                if(target!=d)return false;
                t=graft(inside(i,x),upper?outside(j,y):inside(j,y));
                return true;
            })){
                check(at(t.response,k)==target,"realization mismatch");
                return t;
            }
        }
        throw std::runtime_error("unrealizable projected response");
    }
};
struct Work {
    History& past;
    History& live;
    const Observations& obs;
    const string root;
    vector<Record> records;
    std::map<string,Candidate> offers;
    void read(U k) {
        std::ifstream in(root+"exceptions-"+std::to_string(k)+".tsv");
        string row;
        std::getline(in,row);
        Record r;
        while(in>>r.column>>r.middle>>r.unseen>>r.strict){
            for(auto& token:r.endpoint){in>>token;offers.emplace(token,Candidate{});}
            for(auto& x:r.target)in>>x;
            check((in>>r.delta)&&r.column==k,"malformed exception");
            records.push_back(r);
        }
        check(in.eof(),"exception read");
    }
    void gather(){
        for(U i:{0u,1u}){
            std::map<U,Candidate*> needed;
            for(auto& [key,offer]:offers)if(U(key[0]-'0')==i)
                needed.emplace(std::stoul(key.substr(2)),&offer);
            Reader reader(root+(i?"fresh.tsv":"stale.tsv"));Candidate q;
            while(!needed.empty()&&reader.next(q)){
                auto it=needed.find(q.probe);
                if(it==needed.end())continue;
                *it->second=q;needed.erase(it);
            }
            check(needed.empty(),"donor missing");
        }
    }
    static int mixed_at(const std::array<Response,4>& rs,U k){
        auto lost=[&](U i,U j){return !(at(rs[i],k)&at(rs[j],k));};
        return lost(0,2)+lost(1,3)-lost(1,2)-lost(0,3);
    }
    void run(){
        read(26);read(134);gather();
        std::ofstream out(root+"physical.tsv"),trees(root+"physical-trees.tsv");
        out<<"active_column\tmiddle\tunseen\tcomplete_unseen_rectangle\tmode\tP00\tP01\tP10\tP11"
             "\tD26\tD134\tDtotal\textra_sites\n";
        trees<<"active_column\tmiddle\ti\tj\tprice\tpostfix\n";
        for(U k:{26u,134u}){
            Realizer realize{live.g,obs,k};realize.propagate();
            for(auto& r:records)if(r.column==k) {
                std::array<Tree,4> endpoints;
                std::array<Response,4> literal,actual;
                for(U i=0;i<4;++i){
                    bool up=i>=2;
                    auto& key=r.endpoint[i];
                    auto& s=(key[0]=='0'?past:live).s;
                    auto& q=offers.at(key);auto t=q.t;
                    check((q.fresh&(1u<<up))&&name(unite(s.label(t.x),s.label(t.z)))==r.middle,"wrong contact");
                    auto a=up?t.y:t.x,b=up?t.p:t.z;
                    literal[i]=join(s.in[a],up?s.out[b]:s.in[b]);
                    endpoints[i]=realize.endpoint(live.s.span(s.label(a)),live.s.span(s.label(b)),up,r.target[i]);
                    actual[i]=endpoints[i].response;
                }
                check(mixed_at(actual,k)==r.delta,"mixed obstruction");
                for(bool physical:{false,true}){
                    auto& v=physical?actual:literal;
                    out<<k<<'\t'<<r.middle<<'\t'<<r.unseen<<'\t'<<r.strict<<'\t'<<(physical?"realized":"literal");
                    int delta=0;
                    for(U i:{0u,1u})for(U j:{0u,1u}){
                        int price=join(v[i],v[2+j]).cost;
                        check(price>=629,"strict improvement in crossed tree");
                        if(physical){
                            Tree t=graft(endpoints[i],endpoints[2+j]);
                            check(sankoff(t,obs)==U(price),"independent price mismatch");
                            trees<<k<<'\t'<<r.middle<<'\t'<<i<<'\t'<<j<<'\t'<<price<<'\t';
                            for(auto w:t.postfix)if(w==none)trees<<"- ";else trees<<w<<' ';
                            trees<<'\n';
                        }
                        delta+=(i==j?price:-price);
                        out<<'\t'<<price;
                    }
                    int sum=0;U extra=0;
                    for(U h=0;h<obs.width;++h){
                        int d=mixed_at(v,h);
                        sum+=d;extra+=(h!=26&&h!=134&&d);
                    }
                    check(delta==sum,"sitewise decomposition");
                    out<<'\t'<<mixed_at(v,26)<<'\t'<<mixed_at(v,134)<<'\t'<<delta<<'\t'<<extra<<'\n';
                }
            }
        }
        check(out.flush()&&trees.flush(),"physical output");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==7,"OBS S N0 V N1 PREFIX");
    Observations obs(argv[1]);
    History past(obs,argv[2],argv[3]),live(obs,argv[4],argv[5]);
    Work{past,live,obs,argv[6]}.run();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
