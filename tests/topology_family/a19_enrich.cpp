// Separated rooted NNI proposals on the A18 accepting response grammar.
// This standalone experiment has no access to the enlarged grammar.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <set>
#include <unordered_set>
#include <sstream>
#include <iomanip>
namespace {
struct RNG {
    Wide state{0x279f6843ac19a31eull};
    Wide draw() {
        Wide z=(state+=0x9e3779b97f4a7c15ULL);
        z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
        z=(z^(z>>27))*0x94d049bb133111ebULL;
        return z^(z>>31);
    }
    U pick(U n) { check(n,"empty draw"); return U((__uint128_t(draw())*n)>>64); }
};
Mask unite(Mask x,const Mask& y) {
    for(U i=0;i<5;++i) {
        check(!(x[i]&y[i]),"overlap");
        x[i]|=y[i];
    }
    return x;
}
string name(const Mask& m) {
    std::ostringstream s;
    s<<std::hex;
    bool started=false;
    for(Wide w:m) {
        if(started)s<<std::setfill('0')<<std::setw(16)<<w;
        else if(w){s<<w;started=true;}
    }
    return s.str();
}
struct Rule {
    Mask l,r;
    Rule(Mask a,Mask b):l(std::min(a,b)),r(std::max(a,b)){}
    auto operator<=>(const Rule&)const=default;
    void print(std::ostream& out) const {
        out<<name(unite(l,r))<<'\t'<<name(l)<<'\t'<<name(r)<<'\n';
    }
};
struct Tripod {
    U p,child,x,y,z; // ((x,y),z) -> ((x,z),y)
    void print(std::ostream& out) const {
        out<<p<<'\t'<<child<<'\t'<<x<<'\t'<<y<<'\t'<<z;
    }
};
struct Draw {
    bool fork{};
    U root{},branch{};
    Tripod a{},b{};
    vector<U> spine;
    vector<U> atoms;
    Response left{},right{},both{};
    void clear() {spine.clear();atoms.clear();}
};
struct Search {
    const Graph& g;
    const vector<Response>& in;
    vector<Response> out;
    RNG rng;
    vector<U> eligible;
    vector<U> sizes;
    std::unordered_set<Wide> old;
    vector<std::set<Rule>> offered{4};
    U size(U i) const{return sizes[g.nodes[i].span];}
    U span(const Mask& m) const{
        auto it=std::lower_bound(g.spans.begin(),g.spans.end(),m,
            [](const Span& s,const Mask& t){return s.m<t;});
        return it==g.spans.end()||it->m!=m?none:id(it-g.spans.begin());
    }
    const Mask& label(U i) const{return g.spans[g.nodes[i].span].m;}
    bool known(const Rule& q) const {
        const auto a=span(q.l),b=span(q.r);
        return a!=none&&b!=none&&old.contains((Wide(a)<<32)|b);
    }
    Arc sample(U i) {
        auto& v=g.nodes[i];
        return g.arcs[v.start+rng.pick(v.stop-v.start)];
    }
    Tripod tripod(U p) {
        auto [c,z]=sample(p);
        if(size(c)==1 || (size(z)>1&&rng.pick(2))) std::swap(c,z);
        auto [x,y]=sample(c);
        if(rng.pick(2)) std::swap(x,y);
        return {p,c,x,y,z};
    }
    Search(const Graph& grammar,const vector<Response>& data,const Observations& obs)
      :g(grammar),in(data),out(in.size()) {
        for(auto& s:g.spans)sizes.push_back(bits(s.m));
        old.reserve(4000000);
        vector<bool> seen(in.size());
        for(U i=id(in.size());i--;) {
            const auto& r=g.nodes[i];
            if(r.span==g.root()){seen[i]=true;out[i]=obs.tips[0];}
            check(seen[i] && join(in[i],out[i]).cost==629,"dead state");
            if(size(i)>=5)eligible.push_back(i);
            for(U j=r.start;j<r.stop;++j) {
                auto [a,b]=g.arcs[j];
                old.insert((Wide(g.nodes[a].span)<<32)|g.nodes[b].span);
                if(!seen[a]) {seen[a]=true; out[a]=join(out[i],in[b]);}
                if(!seen[b]) {seen[b]=true; out[b]=join(out[i],in[a]);}
            }
        }
    }
    Response rotated(Tripod q) const{return join(join(in[q.x],in[q.z]),in[q.y]);}
    std::array<Rule,2> rules(Tripod q) const{
        return {Rule(label(q.x),label(q.z)),Rule(unite(label(q.x),label(q.z)),label(q.y))};
    }
    bool generate(Draw& d) {
        d.clear();
        d.root=eligible[rng.pick(id(eligible.size()))];
        auto [l,r]=sample(d.root);
        d.fork=size(l)>=3 && size(r)>=3 && rng.pick(2);
        U port=r;
        if(d.fork) {
            if(rng.pick(2))std::swap(l,r);
            port=r;
            d.branch=3;
            d.a=tripod(l);
            for(U x:{d.a.x,d.a.y,d.a.z}) d.atoms.push_back(x);
        } else {
            d.a=tripod(d.root);
            std::array<U,3> sub{d.a.x,d.a.y,d.a.z};
            U n=0;
            for(U x:sub)n+=size(x)>=3;
            if(!n)return false;
            U j=rng.pick(n);
            for(U k=0;k<3;++k) if(size(sub[k])>=3&&!j--){d.branch=k;break;}
            port=sub[d.branch];
            for(U x:sub)if(x!=port)d.atoms.push_back(x);
        }
        // Descend through unchanged legal productions, recording each sibling.
        U i=port;
        U distance=rng.pick(7);
        while(distance-- && size(i)>3) {
            auto [x,s]=sample(i);
            if(size(x)<3 || (size(s)>=3 && rng.pick(2)))std::swap(x,s);
            if(size(x)<3)break;
            d.spine.push_back(s);
            d.atoms.push_back(s);
            i=x;
        }
        d.b=tripod(i);
        for(U x:{d.b.x,d.b.y,d.b.z})d.atoms.push_back(x);
        Response inner=rotated(d.b);
        for(auto it=d.spine.rbegin();it!=d.spine.rend();++it)inner=join(inner,in[*it]);
        if(d.fork) {
            auto q=rotated(d.a);
            d.left=join(q,in[r]);
            d.right=join(in[l],inner);
            d.both=join(q,inner);
        } else {
            auto x=d.a.x,y=d.a.y,z=d.a.z;
            auto at=[&](U k)->const Response& {return k==port?inner:in[k];};
            d.left=rotated(d.a);
            d.right=join(join(at(x),at(y)),at(z));
            d.both=join(join(at(x),at(z)),at(y));
        }
        return true;
    }
    void run(const string& prefix,U draws,U budget) {
        std::ofstream log(prefix+"offers.tsv"),totals(prefix+"prices.tsv");
        std::array<std::ofstream,4> streams;
        std::array<U,4> taken{};
        const std::array<string,4> titles{"flat","recovered","dormant","uphill"};
        for(U j=0;j<4;++j){
            streams[j].open(prefix+titles[j]+".tsv");
            streams[j]<<"parent\tleft\tright\n";
        }
        log<<"probe\ttype\troot\tport\tsiblings\tA\tAc\tAx\tAy\tAz\tB\tBc\tBx\tBy\tBz"
           <<"\ta_price\tb_price\tfinal\tA_rules\tB_rules\tinside\toutside\tmarked\tjoint\tcertified\n";
        std::map<std::array<U,5>,Wide> counts;
        Draw d;
        U legal=0;
        for(U probe=0;probe<draws;++probe) {
            if(!generate(d))continue;
            ++legal;
            U a=join(d.left,out[d.root]).cost,b=join(d.right,out[d.root]).cost;
            U price=join(d.both,out[d.root]).cost;
            check(a>=629&&b>=629,"A18 single-move bound violated");
            ++counts[{U(d.fork),id(d.spine.size()),a,b,price}];
            U category=price==629?(a==629&&b==629?0:1):(a==629||b==629?2:3);
            if(price>=629 && (price>630 || std::max(a,b)>630 || taken[category]>=budget))continue;
            auto s=rules(d.a),t=rules(d.b);
            U left=0,right=0;
            for(auto& v:s)left+=!known(v);
            for(auto& v:t)right+=!known(v);
            if(price<629) {
                std::ofstream gain(prefix+"strict.tsv");
                gain<<"parent\tleft\tright\n";
                for(auto& v:s)v.print(gain);
                for(auto& v:t)v.print(gain);
                check(false,"strict improvement; reprice strict.tsv with M");
            }
            // A live neutral bridge may expose a dormant substitution
            // at the far end. Keep those replies even if the neutral
            // half already belongs to M.
            if(category==1 ? !left&&!right : !left||!right)continue;
            auto& seen=offered[category];
            bool fresh=false;
            for(const auto& pair:{s,t}) for(auto& v:pair)if(!known(v)&&!seen.contains(v))fresh=true;
            if(!fresh)continue;
            auto& stream=streams[category];
            for(const auto& pair:{s,t})for(auto& v:pair)if(!known(v)){
                seen.insert(v);
                v.print(stream);
            }
            ++taken[category];
            N weight=1;
            for(U i:d.atoms)weight*=g.nodes[i].inside;
            const auto& root=g.nodes[d.root];
            const auto& marked=g.spans[root.span].support;
            N joint=weight*root.outside;
            N certified=price==629?(d.both==in[d.root]?joint:weight):N(0);
            log<<probe<<'\t'<<titles[category]<<'\t'<<d.root<<'\t'<<d.branch<<'\t';
            if(d.spine.empty())log<<'-';
            for(U i=0;i<d.spine.size();++i)log<<(i?",":"")<<d.spine[i];
            log<<'\t';d.a.print(log);log<<'\t';d.b.print(log);
            log<<'\t'<<a<<'\t'<<b<<'\t'<<price<<'\t'<<left<<'\t'<<right<<'\t'<<weight<<'\t'
               <<root.outside<<'\t'<<marked<<'\t'<<joint<<'\t'<<certified<<'\n';
        }
        totals<<"fork\tspine\ta_price\tb_price\tfinal\tdraws\n";
        for(auto& [key,v]:counts){for(U item:key)totals<<item<<'\t';totals<<v<<'\n';}
        check(log.flush()&&totals.flush(),"receipt write");
        std::cout<<"probes "<<draws<<" legal "<<legal<<'\n';
        for(U j=0;j<4;++j) {
            check(bool(streams[j].flush()),"offer write");
            std::cout<<titles[j]<<' '<<taken[j]<<" paths "<<offered[j].size()<<" splits\n";
        }
    }
};
}
int main(int argc,char** argv) try {
    check(argc==7,"expected OBS GRAMMAR COUNT PREFIX DRAWS LIMIT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> p;
    g.read(argv[2],N{argv[3]},&obs,629,&p);
    g.reverse();
    Search(g,p,obs).run(argv[4],std::stoul(argv[5]),std::stoul(argv[6]));
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"separated contact search: "<<e.what()<<'\n'; return 1;
}
