// Bits are simultaneous monotone permission changes on one grammar.
// Record existence of a tree and existence of one using a new grant.
// The latter is not the difference of the former two Boolean answers.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include <bit>
#include <set>
#include <array>

namespace {
struct Flag {
    Wide live{},fresh{};
    Flag join(Flag a)const{
        Wide seen=live&a.live;
        return {seen,seen&(fresh|a.fresh)};
    }
    void add(Flag a){live|=a.live;fresh|=a.fresh;}
};

struct Dependency {
    const Pricer& p;
    const Graph& g;
    string root;
    vector<Flag> inside,outside,owned;
    Wide all{},checks{},terms{},mix{};
    U jobs{};

    void load(){
        std::ifstream f(root+"changes.txt");
        check(bool(f>>jobs)&&jobs&&jobs<=63,"packed change capacity");
        all=(Wide(1)<<jobs)-1;
        owned.resize(p.head.size());
        owned[0]={all,0};
        for(U j=0;j<jobs;++j){
            U n;
            check(bool(f>>n)&&n>0,"empty transition");
            for(U k=0;k<n;++k){
                U id,bit;
                check(bool(f>>id>>bit)&&id&&bit<=1,"bad grant");
                Wide position=Wide(1)<<j;
                auto& w=owned.at(id);
                check(!(w.live&position),"duplicate grant");
                w.live|=position;
                if(bit)w.fresh|=position;
            }
        }
        f>>std::ws;check(f.eof(),"extra grants");
    }
    void solve(){
        const U n=id(g.nodes.size());
        inside.resize(n);outside.resize(n);
        for(U i=0;i<n;++i){
            auto& v=g.nodes[i];
            if(v.start==v.stop)inside[i].live=all;
            for(U k=v.start;k<v.stop;++k){
                auto [a,b]=g.arcs[k];
                auto right=owned[p.tags[k]];
                inside[i].add(right.join(inside[a]).join(inside[b]));
            }
        }
        check(inside.back().fresh==all,"no joint gain after grant");
        outside.back().live=all;
        for(U i=n;i--;){
            auto& v=g.nodes[i];
            for(U k=v.start;k<v.stop;++k){
                auto [a,b]=g.arcs[k];
                auto parent=owned[p.tags[k]].join(outside[i]);
                outside[a].add(parent.join(inside[b]));
                outside[b].add(parent.join(inside[a]));
            }
        }
    }

    // One state per offered middle on the tested charts. Reject any
    // other chart rather than merge distinct Fitch states by accident.
    void menus(){
        std::ifstream f(root+"menus.txt");
        std::ofstream out(root+"dependency.tsv");
        out<<"market\tinside\toutside\tlower\tupper\n";
        U market,l,u,expected=0;
        string m;
        while(f>>market>>m>>l>>u){
            check(market==expected++&&l&&u,"middle order");
            out<<market;
            U state=none;
            for(U j=0;j<l+u;++j){
                U x;
                check(bool(f>>x)&&x&&x<p.head.size(),"bad role");
                if(!j){
                    state=p.places.at(p.head[x]).p;
                    auto& s=g.spans[g.nodes[state].span];
                    check(s.label==m&&s.first==state&&s.end==state+1,"middle state");
                    out<<'\t'<<inside[state].fresh<<'\t'<<outside[state].fresh;
                }
                Flag changed;
                for(U k=p.head[x];k!=none;k=p.places[k].next){
                    auto& q=p.places[k];
                    auto [a,b]=g.arcs[q.j];
                    if(j<l){
                        check(q.p==state,"lower placement");
                        changed.add(inside[a].join(inside[b]));
                    }else{
                        check((a==state)!=(b==state),"upper placement");
                        changed.add(outside[q.p].join(inside[a==state?b:a]));
                    }
                    ++terms;
                }
                ++checks;
                mix+=std::popcount(changed.fresh);
                if(j==0||j==l)out<<'\t';
                out<<x<<':'<<changed.fresh<<'|';
            }
            out<<'\n';
        }
        check(f.eof()&&out.flush()&&checks>0,"menus");
        std::ofstream b(root+"dependency-bill.tsv");
        b<<"jobs\tmenus\troles\tproducts\tsweeps\tvisits\tflag_joins\trole_visits\tchanged\n"
         <<jobs<<'\t'<<expected<<'\t'<<checks<<'\t'<<g.arcs.size()<<"\t2\t"<<2*g.arcs.size()
         <<'\t'<<5*g.arcs.size()+terms<<'\t'<<terms<<'\t'<<mix<<'\n';
        check(bool(b.flush()),"work");
    }

    void siblings(){
        Rights owned(p.head.size());
        owned[0]=1;
        auto baseline=p.evaluate(owned,true);
        std::ifstream f(root+"sibling.txt");
        std::ofstream out(root+"sibling-prices.tsv");
        out<<"serial\tfirst\tsecond\ttogether\tmixed\tcount\n";
        auto price=[&](Pair q)->N{
            N gain=p.single(baseline,q.l)+p.single(baseline,q.u)+p.interaction(baseline,q);
            check(gain>0&&p.interaction(baseline,q)>0,"no contact");
            return gain;
        };
        Pair a,b;
        U serial=0;
        while(f>>a.l>>a.u>>b.l>>b.u){
            auto changed=owned;
            Pricer::buy(changed,a);Pricer::buy(changed,b);
            N x=price(a),y=price(b),value=p.evaluate(changed).total;
            N joint=value-baseline.total;
            check(joint>=x+y,"lost a disjoint gain");
            out<<serial++<<'\t'<<x<<'\t'<<y<<'\t'<<joint<<'\t'<<joint-x-y<<'\t'<<value<<'\n';
        }
        check(f.eof()&&out.flush(),"sibling prices");
    }

    void budgets(){
        std::ifstream f(root+"portfolios.txt");
        std::ofstream out(root+"budget-prices.tsv");
        out<<"portfolio\trights\tcount\n";
        string name;
        U size;
        while(f>>name>>size){
            Rights paid(p.head.size());
            paid[0]=1;
            for(U i=0;i<size;++i){
                U x;check(bool(f>>x)&&x&&!paid.at(x),"repeated grant in order");
                paid[x]=1;
            }
            out<<name<<'\t'<<size<<'\t'<<p.evaluate(paid).total<<'\n';
        }
        check(f.eof()&&out.flush(),"portfolios");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==6,"MODE FILE COUNT TMP/ PATH/");
    Graph g;
    g.read(argv[2],N(argv[3]));
    Pricer p{g,argv[4],{},{none},{},{}};
    p.read();
    Dependency d{p,g,argv[5],{},{},{}};
    if(string(argv[1])=="test"){
        d.load();d.solve();d.menus();d.siblings();
    }else{
        check(string(argv[1])=="buy","mode");
        d.budgets();
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
