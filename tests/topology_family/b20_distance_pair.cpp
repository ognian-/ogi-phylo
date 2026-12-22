// Process altered receiving profiles upwards. Every pair of vertex-disjoint
// internal edges either nests (at the altered branch or its sibling), or
// meets in the two different child subtrees of a least common ancestor.
#include "b20_distance_site.hpp"
namespace {
template<class T>
void load(std::ifstream& file,T& a){
    static_assert(std::is_trivially_copyable_v<T>);
    file.read(reinterpret_cast<char*>(&a),sizeof(T));
    check(bool(file),"short scratch stream");
}
struct Change {
    U state,origin,prev,partner;
    Response alt;
    vector<U> sites;
};
struct Pending { U change,sibling; };
struct Branch {
    vector<U> live;
    vector<Pending> pending;
};
struct Tally {
    Wide seen{},tested{},tied{},negative{};
};
struct PairScreen {
    U width{};
    vector<Response> in;
    vector<Audit::Domain> old,envelope;
    vector<Arc> spans,arcs;
    vector<Branch> branches;
    vector<Offer> seeds;
    vector<Change> changes;
    Wide launched{}, lifted{}, kept{}, merged{}, pending{}, max_live{}, max_pending{};
    Tally sibling{},chain{},fork{};
    std::ofstream output;
    explicit PairScreen(const string& path):output(path+"/unresolved.tsv") {
        std::ifstream file(path+"/cache.bin",std::ios::binary);
        U states,edges,n;
        load(file,width);load(file,states);load(file,edges);load(file,n);
        check(width&&width<=320&&states&&edges,"bad dimensions");
        in.resize(states);
        old.resize(states);
        envelope.resize(states);
        spans.resize(states);
        branches.resize(states);
        arcs.resize(edges);
        seeds.resize(n);
        for(U i=0;i<states;i++){
            load(file,spans[i]);
            check(spans[i].x<=spans[i].y&&spans[i].y<=edges&&spans[i].x==(i?spans[i-1].y:0),"wrong arc index");
            load(file,in[i]);
            Response canonical{};
            load(file,canonical);
            load(file,old[i]);
            load(file,envelope[i]);
            for(U k=0;k<width;++k){
                old[i][k]|=bit(digit(canonical,k));
                envelope[i][k]|=bit(digit(canonical,k));
            }
        }
        check(spans.back().y==edges,"trailing arc");
        file.read(reinterpret_cast<char*>(arcs.data()),sizeof(Arc)*arcs.size());
        check(bool(file),"missing arcs");
        for(U i=0;i<n;++i){
            auto& e=seeds[i];
            load(file,e);
            check(e.p<states&&e.x<e.p&&e.y<e.p&&e.z<e.p&&e.count,"wrong seed");
            auto w=join(join(in[e.x],in[e.z]),in[e.y]);
            check(w.cost==in[e.p].cost&&score(e.p,w,envelope[e.p])==e.loose&&e.loose<0&&
                  score(e.p,w,old[e.p])==e.original&&e.original>=0,"wrong seed bound");
            activate(e.p,w,i,none,none);
            launched+=e.count;
        }
        check(file.peek()==EOF,"trailing scratch stream");
        std::cerr<<"seeded "<<seeds.size()<<" groups for "<<launched<<" orientations\n";
        output<<"shape\tparent\tfirst_change\tsecond_change\tleft\tright\tside\tlower\n";
    }

    int score(U p,const Response& alt,const Audit::Domain& domain)const{
        int d=int(alt.cost)-int(in[p].cost);
        for(U k=0;k<width;++k){
            U a=digit(in[p],k), b=digit(alt,k);
            if(a!=b)d+=lower(a,b,domain[k]);
        }
        return d;
    }
    void activate(U p,const Response& v,U seed,U prev,U s){
        auto& payload=branches[p].live;
        if(prev!=none){
            int d=int(v.cost)-int(in[p].cost);
            // Any following rotation wholly outside p induces a mask
            // in the exterior envelope of p. Before it, the outside
            // rotation on the original tree costs at least the incumbent.
            for(auto k:changes[prev].sites){
                U a=digit(in[p],k),b=digit(v,k);
                if(a!=b)d+=lower(a,b,envelope[p][k]);
            }
            if(d>=0)return;
            ++kept;
            for(U i:payload)if(changes[i].alt==v){++merged;return;}
        }
        Change c{p,seed,prev,s,v,{}};
        for(U k=0;k<width;++k)
            if(digit(in[p],k)!=digit(v,k))c.sites.push_back(k);
        check(!c.sites.empty(),"changed subtree without mask difference");
        payload.push_back(id(changes.size()));
        changes.push_back(std::move(c));
    }
    void test(const char* role,Tally& t,U p,U h,U g,U a,U b,U side,const Response& v){
        ++t.tested;
        int d=score(p,v,old[p]);
        if(!d)++t.tied;
        if(d<0){
            ++t.negative;
            if(t.negative<500000)
                output<<role<<'\t'<<p<<'\t'<<h<<'\t'<<g<<'\t'<<a<<'\t'<<b<<'\t'<<side<<'\t'<<d<<'\n';
        }
    }
    // A changed branch t is one of the three interior ports of a
    // rotation at p. The altered response at t must save a unit with
    // the rerooted exterior behind the alternative edge.
    void nested(U p,U h,U a,U b,bool along){
        auto& t=along?chain:sibling;
        t.seen+=2;
        const auto& c=changes[h];
        int d0=int(c.alt.cost)-int(in[c.state].cost),d1=d0;
        for(U k:c.sites){
            const U u=digit(in[c.state],k), v=digit(c.alt,k);
            const U x=digit(in[a],k),y=digit(in[b],k);
            int l=1,r=1;
            for(U d=old[p][k];d;d&=d-1){
                const U e=std::countr_zero(d);
                // Current chain ((t,a),b) or fork (t,(a,b)).
                // First alternative ((t,b),a) for both forms.
                const U q=f(f(e,x),y);
                // Second alternative (t,(a,b)) or ((t,a),b).
                const U w=along?f(f(x,y),e):f(f(e,y),x);
                l=std::min(l,int(!(q&v))-int(!(q&u)));
                r=std::min(r,int(!(w&v))-int(!(w&u)));
            }
            d0+=l;d1+=r;
        }
        const char* role=along?"chain":"sibling";
        if(d0<0)test(role,t,p,h,none,a,b,0,join(join(c.alt,in[b]),in[a]));
        if(d1<0)test(role,t,p,h,none,a,b,1,along?join(c.alt,join(in[a],in[b])):join(join(c.alt,in[a]),in[b]));
    }
    void propagate(U p,U x,U s){
        for(U i:branches[x].live){
            ++lifted;
            auto [l,r]=spans[s];
            for(U k=l;k<r;++k)nested(p,i,arcs[k].x,arcs[k].y,false);
            // Keep the uncollapsed pair for the chain case one level
            // above, even if the changed message at p will be pruned.
            branches[p].pending.push_back({i,s});
            ++pending;
            const auto v=join(changes[i].alt,in[s]);
            activate(p,v,changes[i].origin,i,s);
        }
        for(auto [i,z]:branches[x].pending)nested(p,i,z,s,true);
    }
    void solve(){
        for(U p=0;p<in.size();++p){
            auto [l,r]=spans[p];
            for(U j=l;j<r;++j){
                auto [a,b]=arcs[j];
                check(a<p&&b<p,"non-topological arc");
                for(U h:branches[a].live)for(U k:branches[b].live){
                    ++fork.seen;
                    test("fork",fork,p,h,k,a,b,0,join(changes[h].alt,changes[k].alt));
                }
                propagate(p,a,b);
                propagate(p,b,a);
            }
            max_live=std::max(max_live,Wide(branches[p].live.size()));
            max_pending=std::max(max_pending,Wide(branches[p].pending.size()));
            if(p%50000==0)std::cerr<<"state "<<p<<" changes "<<changes.size()<<" lifted "<<lifted
                <<" windows "<<sibling.seen+chain.seen+fork.seen<<" tested "<<sibling.tested+chain.tested+fork.tested
                <<" uncertain "<<sibling.negative+chain.negative+fork.negative<<" cpu "<<double(clock())/CLOCKS_PER_SEC<<"\n";
        }
    }
    void report(const string& path){
        std::ofstream states(path+"/paths.tsv");
        states<<"id\tstate\tgroup\tprev\tsibling\tchange\n";
        for(U i=0;i<changes.size();++i){
            auto& c=changes[i];
            states<<i<<'\t'<<c.state<<'\t'<<c.origin<<'\t'<<c.prev<<'\t'<<c.partner<<'\t'
                  <<int(c.alt.cost)-int(in[c.state].cost)<<'\n';
        }
        std::ofstream work(path+"/paths-summary.tsv");
        work<<"receivers\tgroups\tlifted\tkept\tmerged\tchanges\tpending\tpeak_live\tpeak_pending\n"
            <<launched<<'\t'<<seeds.size()<<'\t'<<lifted<<'\t'<<kept<<'\t'<<merged<<'\t'<<changes.size()
            <<'\t'<<pending<<'\t'<<max_live<<'\t'<<max_pending<<'\n';
        std::ofstream costs(path+"/bounds.tsv");
        costs<<"shape\tqueries\ttested\tzero\tnegative\n";
        auto emit=[&](const char* q,Tally t){
            costs<<q<<'\t'<<t.seen<<'\t'<<t.tested<<'\t'<<t.tied<<'\t'<<t.negative<<'\n';
        };
        emit("sibling",sibling);emit("chain",chain);emit("fork",fork);
        check(output.flush()&&states.flush()&&work.flush()&&costs.flush(),"pair output failed");
        check(changes.size()+merged==seeds.size()+kept,"bad path totals");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==2,"expected OUTPUT");
    PairScreen job(argv[1]);
    job.solve();
    job.report(argv[1]);
    return 0;
}catch(const std::exception& e){
    std::cerr<<"pair screen: "<<e.what()<<'\n';
    return 1;
}
