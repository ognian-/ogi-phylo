// Fixed-supergrammar replay. Each right enables every matching physical
// product. Removing all new rights recovers B24 exactly.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <unordered_map>
#include <tuple>
namespace {
struct HashLabel {
    size_t operator()(const Mask& m) const {
        Wide v=0x9e3779b97f4a7c15ull;
        for(auto w:m)v=(v^w)*0xa24baed4963ee407ull;
        return v^(v>>32);
    }
};
Wide price_key(const N& n) {
    if(!n)return 0;
    long exponent{};
    const auto m=mpz_get_d_2exp(&exponent,n.get_mpz_t());
    check(n>0&&exponent>0&&exponent<4096,"route mass");
    return (Wide(exponent)<<52)|Wide(m*(Wide(1)<<52));
}
Wide edge(U p,U a){return (Wide(p)<<32)|a;}
struct Pair {
    U l{},u{};
    bool both() const {return l&&u;}
    auto operator<=>(const Pair&)const=default;
};
struct Packet {
    Pair q;
    U source{},probe{};
    Wide proxy{},initial{},current{},plain{};
};
struct Place {U p,j,next;};
using Rights=vector<uint8_t>;
struct Snapshot {
    vector<N> in,out;
    N total;
};
struct Pricer {
    const Graph& g;
    string root;
    vector<U> tags,head{none};
    vector<Place> places;
    vector<Packet> packets;
    std::ofstream counts{root+"counts.tsv"},buys{root+"buys.tsv"},prices{root+"prices.tsv"};
    void read() {
        std::unordered_map<Mask,U,HashLabel> ids;
        ids.reserve(g.spans.size());
        for(U j=0;j<g.spans.size();++j)ids.emplace(g.spans[j].m,j);
        std::unordered_map<Wide,U> licenses;
        licenses.reserve(6000000);
        std::ifstream rules(root+"claims.tsv"),input(root+"packets.tsv");
        string row;
        std::getline(rules,row);check(row=="parent\tleft\tright","menu header");
        while(std::getline(rules,row)) {
            const char *p=row.data(),*end=p+row.size();
            U parent=ids.at(mask(field(p,end))),child=ids.at(mask(field(p,end)));
            check(licenses.emplace(edge(parent,child),id(head.size())).second,"repeated claim");
            head.push_back(none);
        }
        check(rules.eof(),"claims parse");
        tags.resize(g.arcs.size());places.reserve(head.size()+100000);
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            for(U j=n.start;j<n.stop;++j) {
                auto k=edge(n.span,g.nodes[g.arcs[j].x].span);
                auto it=licenses.find(k);
                if(it==licenses.end())continue;
                U t=tags[j]=it->second;
                places.push_back({i,j,head[t]});
                head[t]=id(places.size()-1);
            }
        }
        check(std::count(head.begin(),head.end(),none)==1,"inactive neutral claim");
        std::getline(input,row);
        check(row=="source\tprobe\tlower\tupper\tproxy","packet header");
        packets.reserve(6500000);
        while(std::getline(input,row)){
            const char *p=row.data(),*end=p+row.size();
            auto next=[&]{
                U v=number(p,end);
                check(p!=end&&*p++=='\t',"packet field");
                return v;
            };
            Packet r;
            r.source=next();r.probe=next();r.q={next(),next()};
            auto result=std::from_chars(p,end,r.proxy);
            check(result.ec==std::errc{}&&result.ptr==end&&r.proxy&&r.source<3,"packet parse");
            auto [l,u]=r.q;
            check(l<head.size()&&u<head.size()&&l!=u,"packet rights");
            if(l&&u){
                auto m=g.nodes[places[head[l]].p].span;
                auto [a,b]=g.arcs[places[head[u]].j];
                check(g.nodes[a].span==m||g.nodes[b].span==m,"inconsistent middle");
            }
            packets.push_back(r);
        }
        check(input.eof(),"packet read");
        std::ofstream out(root+"scope.tsv");
        out<<"states\tproducts\tspans\tpackets\trights\tplacements\tcount\n"
           <<g.nodes.size()<<'\t'<<g.arcs.size()<<'\t'<<g.spans.size()<<'\t'<<packets.size()
           <<'\t'<<head.size()-1<<'\t'<<places.size()<<'\t'<<g.total<<'\n';
        check(bool(out.flush()),"scope");
    }
    Snapshot evaluate(const Rights& owned,bool reverse=false) const {
        Snapshot s;
        const N zero=0;
        check(g.spans.back().first+1==g.nodes.size()&&owned[0],"root or paid inventory");
        s.in.resize(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i){
            auto& n=g.nodes[i];
            if(n.start==n.stop)s.in[i]=1;
            for(U j=n.start;j<n.stop;++j){
                auto [a,b]=g.arcs[j];
                addmul(s.in[i],owned[tags[j]]?s.in[a]:zero,s.in[b]);
            }
        }
        s.total=s.in.back();
        if(reverse){
            s.out.resize(g.nodes.size());
            s.out.back()=1;
            for(U i=id(g.nodes.size());i--;){
                auto& n=g.nodes[i];
                for(U j=n.start;j<n.stop;++j)if(owned[tags[j]]){
                    auto [a,b]=g.arcs[j];
                    addmul(s.out[a],s.out[i],s.in[b]);
                    addmul(s.out[b],s.out[i],s.in[a]);
                }
            }
        }
        return s;
    }
    // A named split occurs at most once in a named tree. For two offers
    // adjacent at m, a tree using both has exactly one matching state at m.
    // These two cases partition the newly admitted trees.
    N single(const Snapshot& s,U right) const {
        N result=0;
        for(U k=head[right];k!=none;k=places[k].next){
            auto& pos=places[k];auto [a,b]=g.arcs[pos.j];
            addmul(result,s.out[pos.p],s.in[a]*s.in[b]);
        }
        return result;
    }
    N interaction(const Snapshot& s,Pair q) const {
        N result=0;
        if(!q.both())return result;
        for(U k=head[q.l];k!=none;k=places[k].next){
            auto& lower=places[k];auto [x,z]=g.arcs[lower.j];
            for(U t=head[q.u];t!=none;t=places[t].next){
                auto& upper=places[t];auto [a,b]=g.arcs[upper.j];
                if(a!=lower.p&&b!=lower.p)continue;
                U y=(a==lower.p)?b:a;
                addmul(result,s.out[upper.p]*s.in[y],s.in[x]*s.in[z]);
            }
        }
        return result;
    }
    static bool free(const Rights& owned,Pair q){
        return (!q.l||!owned[q.l])&&(!q.u||!owned[q.u]);
    }
    static void buy(Rights& owned,Pair q){
        check(free(owned,q),"duplicate charge");
        owned[q.l]=owned[q.u]=1;
    }
    void price(const Rights& owned,const Snapshot& s,bool initial) {
        U singles=0,pairs=0,isolated=0,positive=0;
        Pair example;N best=0;
        for(auto& packet:packets)if(free(owned,packet.q)){
            Pair q=packet.q;
            N plain=single(s,q.l)+single(s,q.u),bonus=interaction(s,q);
            N increment=plain+bonus;
            check(increment>0,"neutral packet missing from licensed grammar");
            if(initial)packet.initial=price_key(increment);
            else {packet.current=price_key(increment);packet.plain=price_key(plain);}
            if(q.both()){
                ++pairs;isolated+=!plain;positive+=bonus>0;
                if(bonus>best){best=bonus;example=q;}
            }else ++singles;
        }
        // Direct subtraction is independent of the local marginal formula.
        check(best>0,"no interacting pair");
        auto diff=[&](Pair q)->N{
            auto with=owned;buy(with,q);
            return evaluate(with).total-s.total;
        };
        N l=diff({example.l,0}),u=diff({0,example.u}),both=diff(example);
        check(l==single(s,example.l)&&u==single(s,example.u)&&both-l-u==best,"marginal recount");
        prices<<(initial?"old":"prefix")<<'\t'<<singles<<'\t'<<pairs<<'\t'<<isolated<<'\t'<<positive
              <<'\t'<<example.l<<'\t'<<example.u<<'\t'<<l<<'\t'<<u<<'\t'<<best<<'\t'<<both<<'\n'<<std::flush;
    }
    struct Order {
        vector<U> pooled,by[3];
    };
    Order order(Wide Packet::*key,const Rights& base) const {
        vector<std::pair<Wide,U>> rank;
        rank.reserve(packets.size());
        for(U i=0;i<packets.size();++i)if(free(base,packets[i].q))
            rank.emplace_back(~(packets[i].*key),i);
        std::sort(rank.begin(),rank.end());
        Order result;
        result.pooled.reserve(rank.size());
        for(auto [_,i]:rank){
            result.pooled.push_back(i);result.by[packets[i].source].push_back(i);
        }
        return result;
    }
    struct Menu {
        Rights owned;
        vector<Pair> purchases;
        std::array<U,3> by{};
        U visited{};
    };
    enum Mode {S,V,T,Pool,Alternate,Expanded};
    Menu select(const string& label,const Order& rank,Mode mode,const Rights& base,U singles,U pairs){
        Menu m{base};
        for(bool two:{false,true}){
            U pos[4]{};
            for(U j=0;j<(two?pairs:singles);++j){
                U source=mode==Alternate?(j&1):mode>=Pool?3:U(mode);
                auto& queue=source==3?rank.pooled:rank.by[source];
                for(;;){
                    check(pos[source]<queue.size(),"exhausted candidate queue");
                    U i=queue[pos[source]++];
                    auto& p=packets[i];++m.visited;
                    if((mode==Pool&&p.source==2)||p.q.both()!=two||!free(m.owned,p.q))continue;
                    buy(m.owned,p.q);m.purchases.push_back(p.q);++m.by[p.source];
                    buys<<label<<'\t'<<p.source<<'\t'<<p.probe<<'\t'<<p.q.l<<'\t'<<p.q.u<<'\n';
                    break;
                }
            }
        }
        return m;
    }
    void report(const string& label,const Snapshot& s,const Menu& menu){
        U pairs=0;N plain=0,bonus=0;
        for(auto q:menu.purchases){
            plain+=single(s,q.l)+single(s,q.u);bonus+=interaction(s,q);
            pairs+=q.both();
        }
        auto actual=evaluate(menu.owned).total;
        N residual=actual-s.total-plain-bonus;
        check(residual>=0&&actual<=g.total,"supermodular portfolio bound");
        counts<<label<<'\t'<<std::count(menu.owned.begin(),menu.owned.end(),1)-1
              <<'\t'<<menu.purchases.size()-pairs<<'\t'<<pairs;
        for(U n:menu.by)counts<<'\t'<<n;
        counts<<'\t'<<menu.visited<<'\t'<<s.total<<'\t'<<plain<<'\t'<<bonus<<'\t'<<residual
              <<'\t'<<actual-s.total<<'\t'<<actual<<'\n'<<std::flush;
    }
    void bundles(const Rights&);
    void run(const N& old){
        counts<<"arm\tslots\tsingles\tpairs\tstale\tfresh\ttempered\tvisited\tbase\tindividual"
                "\twithin_pair\tacross_packets\tgain\tcount\n";
        buys<<"arm\tsource\tprobe\tlower\tupper\n";
        prices<<"basis\tsingles\tpairs\tno_single_gain\tpositive_interaction\tlower\tupper\tlower_gain"
                "\tupper_gain\tinteraction\tcombined\n";
        Rights empty(head.size());empty[0]=1;
        Snapshot s=evaluate(empty,true);
        check(s.total==old&&evaluate(Rights(head.size(),1)).total==g.total,"endpoints");
        price(empty,s,true);
        auto rank=order(&Packet::proxy,empty);
        // Exploratory control for depletion of the uniform histories by
        // the prefix. Give each source the same budget on B24 directly.
        auto opening=[&](const string& label,const Order& o){
            for(auto source:{S,V,T}){
                string arm="open-"+label+"-"+std::to_string(source);
                report(arm,s,select(arm,o,source,empty,150000,25000));
            }
        };
        opening("proxy",rank);
        opening("exact",order(&Packet::initial,empty));
        auto prefix=select("prefix",rank,Alternate,empty,300000,50000);
        report("prefix",s,prefix);
        auto& base=prefix.owned;
        s=evaluate(base,true);price(base,s,false);
        auto run=[&](const string& label,Mode mode){
            report(label,s,select(label,rank,mode,base,150000,25000));
        };
        run("proxy-pool",Pool);run("proxy-alt",Alternate);
        rank=order(&Packet::initial,base);
        run("old-pool",Pool);run("old-alt",Alternate);
        rank=order(&Packet::plain,base);
        run("plain-pool",Pool);run("plain-alt",Alternate);
        rank=order(&Packet::current,base);
        run("live-pool",Pool);run("live-alt",Alternate);
        run("stale",S);run("fresh",V);run("tempered",T);run("expanded",Expanded);
        auto first=select("singles",rank,Pool,base,150000,0);
        report("singles",s,first);
        bundles(first.owned);
        check(prices.flush()&&buys.flush()&&counts.flush(),"audit tables");
    }
};
#include "b25_enrich_bundles.hpp"
}
int main(int argc,char** argv) try {
    check(argc==6,"expected OLD N0 NEW N1 PREFIX");
    Graph b;
    N old{argv[2]};
    b.read(argv[3],N{argv[4]});b.reverse();
    {
        Graph a;
        a.read(argv[1],old);a.reverse();
        Product product(a,b);product.intersect();product.changes();
        check(product.matches.back().inside==a.total,"live language loss");
        std::cout<<'\n'<<std::flush;
    }
    Pricer p{b,argv[5]};
    p.read();p.run(old);
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
