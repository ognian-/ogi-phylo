// Includes the unmodified B36 reader, packed semantics and dense reference.
#include "dependency-core.hpp"
#include <ctime>

namespace {
auto nanos(){
    timespec t;
    check(clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t)==0,"process clock");
    return uint64_t(t.tv_sec)*1000000000+t.tv_nsec;
}
bool different(Flag a,Flag b){return a.live!=b.live||a.fresh!=b.fresh;}
bool same(const vector<Flag>& a,const vector<Flag>& b){
    return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),
        [](Flag x,Flag y){return !different(x,y);});
}

struct Subset {
    const Dependency& d;
    vector<Flag> inside,outside;
    struct Bill {
        Wide products=0,eligible=0,inside=0,outside=0,upper=0,roots=0,below=0,above=0;
    } bill;
    // The common base has only free arcs. Evaluate once or reuse the
    // pinned dense "start" price. Any additional term is monotone.
    void run(const Snapshot& start){
        auto& g=d.g;
        auto& p=d.p;
        bill={};
        const U n=id(g.nodes.size());
        inside.resize(n);outside.resize(n);
        vector<unsigned char> change(n);
        vector<U> affected,ends(n+1);
        for(U i=0;i<n;++i){
            auto& v=g.nodes[i];
            Flag raw{start.in[i]!=0?d.all:0,0};
            auto subtotal=raw;
            outside[i]={start.out[i]!=0?d.all:0,0};
            for(U k=v.start;k<v.stop;++k){
                ++bill.products;
                auto tag=p.tags[k];
                if(tag&&!d.owned[tag].live)continue;
                ++bill.eligible;
                auto [a,b]=g.arcs[k];
                if(!tag&&!change[a]&&!change[b])continue;
                affected.push_back(k);
                subtotal.add(d.owned[tag].join(inside[a]).join(inside[b]));
            }
            ends[i+1]=id(affected.size());
            change[i]=different(raw,subtotal);
            bill.below+=change[i];
            inside[i]=subtotal;
        }
        bill.inside=affected.size();
        for(U i=n;i--;){
            auto apply=[&](U k){
                ++bill.outside;
                auto tag=p.tags[k];
                if(tag&&!d.owned[tag].live)return;
                ++bill.upper;
                auto [a,b]=g.arcs[k];
                auto parent=d.owned[tag].join(outside[i]);
                outside[a].add(parent.join(inside[b]));
                outside[b].add(parent.join(inside[a]));
            };
            // A changed exterior propagates to all children. Otherwise
            // only changed grants or siblings can affect a child.
            if(different(outside[i],{start.out[i]!=0?d.all:0,0})){
                auto& node=g.nodes[i];
                ++bill.above;
                bill.roots+=node.stop-node.start;
                for(U k=node.start;k<node.stop;++k)apply(k);
            }else{
                for(U j=ends[i];j<ends[i+1];++j)apply(affected[j]);
            }
        }
        check(bill.products==g.arcs.size()&&bill.inside<=bill.eligible&&bill.outside<=bill.products,
              "sparse charge");
    }
};

void certify(Dependency& d){
    auto start=nanos();
    Rights free(d.p.head.size());
    free[0]=1;
    auto initial=d.p.evaluate(free,true);
    auto setup=nanos()-start;
    check(initial.total>0,"empty free grammar");
    Subset line{d};
    auto dense=[&]{
        d.inside.clear();d.outside.clear();
        d.solve();
    };
    std::ofstream timing(d.root+"subset-time.tsv");
    timing<<"repeat\tfirst\tsetup_ns\tdense_ns\tsubset_ns\n";
    for(U t=0;t<6;++t){
        auto a=nanos();
        if(t%2)line.run(initial);else dense();
        auto b=nanos();
        if(t%2)dense();else line.run(initial);
        auto c=nanos();
        check(same(d.inside,line.inside)&&same(d.outside,line.outside),"incomplete subset");
        auto x=b-a,y=c-b;
        if(t%2)std::swap(x,y);
        timing<<t<<'\t'<<(t%2?"subset":"dense")<<'\t'<<setup<<'\t'<<x<<'\t'<<y<<'\n';
    }
    check(bool(timing.flush()),"work timings");
    line.outside.front().fresh^=1;
    check(!same(d.outside,line.outside),"undetected damage");
    auto& q=line.bill;
    std::ofstream bill(d.root+"subset.tsv");
    bill<<"jobs\tstates\tproducts\tsetup\teligible\tinside\toutside\tupper\tpropagated\tbelow\tabove"
          "\tpacked_joins\tdense_joins\tvisits\tcold_visits\tdense_visits\tflips\n"
        <<d.jobs<<'\t'<<d.g.nodes.size()<<'\t'<<q.products<<'\t'<<2*q.products<<'\t'<<q.eligible
        <<'\t'<<q.inside<<'\t'<<q.outside<<'\t'<<q.upper<<'\t'<<q.roots<<'\t'<<q.below<<'\t'<<q.above
        <<'\t'<<2*q.inside+3*q.upper<<'\t'<<5*q.products<<'\t'<<q.products+q.outside
        <<'\t'<<3*q.products+q.outside<<'\t'<<2*q.products<<"\t1\n";
    check(bool(bill.flush()),"work receipt");
}

// After either reserved purchase, recover all physical role amounts.
// Conditioning uses the full paid grammar, including other markets.
struct Second {
    const Pricer& p;
    const Graph& g;
    string root;
    Rights grants(std::istream& f)const{
        Rights rights(p.head.size());
        rights[0]=1;
        U n;
        check(bool(f>>n)&&n>0,"missing prior payment");
        for(U i=0;i<n;++i){
            U x;
            check(bool(f>>x)&&!rights.at(x),"repeated grant");
            rights[x]=1;
        }
        return rights;
    }
    void vectors(const Snapshot& v,const string& name){
        std::ifstream f(root+"menus.txt");
        std::ofstream out(root+"after-"+name+".tsv");
        out<<"market\tmiddle\tinside\toutside\tlower\tupper\n";
        U market,l,u,expected=0;
        string m;
        while(f>>market>>m>>l>>u){
            check(market==expected++&&l&&u,"middle order");
            U state=none;
            out<<market<<'\t'<<m;
            for(U j=0;j<l+u;++j){
                U x;
                check(bool(f>>x)&&x&&x<p.head.size(),"bad role");
                if(!j){
                    state=p.places.at(p.head[x]).p;
                    auto& s=g.spans[g.nodes[state].span];
                    check(s.label==m&&s.first==state&&s.end==state+1,"middle state");
                    out<<'\t'<<v.in[state]<<'\t'<<v.out[state];
                }
                N coefficient=0;
                for(U k=p.head[x];k!=none;k=p.places[k].next){
                    auto& slot=p.places[k];
                    auto [a,b]=g.arcs[slot.j];
                    if(j<l){
                        check(slot.p==state,"lower placement");
                        addmul(coefficient,v.in[a],v.in[b]);
                    }else{
                        check((a==state)!=(b==state),"upper placement");
                        addmul(coefficient,v.out[slot.p],v.in[a==state?b:a]);
                    }
                }
                if(j==0||j==l)out<<'\t';
                out<<x<<':'<<coefficient<<'|';
            }
            out<<'\n';
        }
        check(bool(out.flush())&&f.eof(),"vectors");
    }

    void paths(const Snapshot& base,const Rights& start,const string& name){
        std::ifstream f(root+"test-"+name+".txt");
        std::ofstream out(root+"paths-"+name+".tsv");
        out<<"serial\tfirst\tsecond\ttogether\tmixed\tcount\n";
        auto price=[&](Pair q)->N{
            N cross=p.interaction(base,q);
            check(cross>0,"inactive response");
            return p.single(base,q.l)+p.single(base,q.u)+cross;
        };
        Pair a,b;
        U serial=0;
        while(f>>a.l>>a.u>>b.l>>b.u){
            auto taken=start;
            for(auto x:{a.l,a.u,b.l,b.u}){
                check(!taken.at(x),"ineligible pair");
                taken[x]=1;
            }
            N x=price(a),y=price(b),value=p.evaluate(taken).total;
            N joint=value-base.total;
            check(joint>=x+y,"lost interaction");
            out<<serial++<<'\t'<<x<<'\t'<<y<<'\t'<<joint<<'\t'<<joint-x-y<<'\t'<<value<<'\n';
        }
        check(f.eof()&&out.flush(),"sibling prices");
    }
    void run(bool price){
        std::ifstream f(root+"settled.txt");
        string name;
        N total;
        U n=0;
        while(f>>name>>total){
            auto base=grants(f);
            auto view=p.evaluate(base,true);
            check(view.total==total,"wrong prior price");
            if(price)paths(view,base,name);else vectors(view,name);
            ++n;
        }
        check(f.eof()&&n>=1,"no commitments");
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
    Second next{p,g,argv[5]};
    string mode=argv[1];
    if(mode=="test"){
        d.load();certify(d);d.menus();d.siblings();
    }else if(mode=="vectors"||mode=="paths"){
        next.run(mode=="paths");
    }else{
        check(mode=="buy","mode");
        d.budgets();
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
