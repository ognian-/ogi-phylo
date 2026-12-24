// The unedited-interior comparison uses exact one-column reachability.
// All genuinely mixed prices still use a single complete refinement.
#include "b27_distance_shell.hpp"
#include <sstream>
namespace {
// Exact single-column projection on the charged exterior. Each packed
// nibble is a whole detached branch mask. Only the final comparison
// relaxes the demand for a common exterior across different sites.
struct Projection {
    const Shell& tree;
    std::unordered_map<U,U> refinements;
    std::array<U,320> domain{};
    U columns{};
    explicit Projection(const Shell& t):tree(t){}
    U resolve(U key) {
        if(key<16)return 1u<<key;
        if(auto it=refinements.find(key);it!=refinements.end())return it->second;
        U values=0;
        for(U a=1;a<=key;a<<=4)for(U b=a<<4;b<=key;b<<=4) {
            U l=key/a%16,r=key/b%16;
            U merged=(l&r)?l&r:l|r;
            for(U k=1;k<=key;k<<=4)if(k!=a&&k!=b)merged=(merged<<4)|(key/k%16);
            values|=resolve(merged);
        }
        check(values,"empty refinement");
        refinements.emplace(key,values);
        return values;
    }
    U projected(U t) {
        if(domain[t])return domain[t];
        ++columns;
        using Terms=std::array<vector<U>,4>;
        vector<Terms> states(tree.g.nodes.size());
        for(U i=0;i<states.size();++i) {
            auto& current=states[i];
            if(tree.tips[i]!=none) {
                current[0].push_back(digit(tree.s.obs.tips[tree.tips[i]],t));
                continue;
            }
            const auto& p=tree.g.nodes[i];
            for(U d=0;d<=3;++d) {
                U masks=0;
                for(U k=p.start;k<p.stop;++k) {
                    auto [l,r]=tree.g.arcs[k];
                    for(U h=0;h<=d;++h)
                        for(U a:states[l][h])for(U b:states[r][d-h]) {
                            U packed=(a<<(4*((std::bit_width(b)+3)/4)))|b;
                            check(packed<(1u<<20),"too many projected branches");
                            masks|=resolve(packed);
                            if(d<3)current[d+1].push_back(packed);
                        }
                }
                for(U x=masks;x;x&=x-1)current[d].push_back(std::countr_zero(x));
                if(d<3) {
                    auto& row=current[d+1];
                    std::sort(row.begin(),row.end());
                    row.erase(std::unique(row.begin(),row.end()),row.end());
                }
            }
        }
        for(const auto& row:states.back())for(U key:row)if(key<16)domain[t]|=1u<<key;
        check(domain[t],"no exterior response");
        return domain[t];
    }
    bool covered(const Bank& new_bank,const Item& p,const Bank& old_bank,const Offers& old) {
        const auto& P=new_bank.profiles[p.key[0]];
        for(auto& q:old) {
            const auto& Q=old_bank.profiles[q.key[0]];
            if(q.cost>p.cost)continue;
            U cost=q.cost;
            for(U t=0;t<tree.s.obs.width&&cost<=p.cost;++t) {
                U a=digit(P,t),b=digit(Q,t);
                if(!(a&~b))continue;
                for(U m=projected(t);m;m&=m-1) {
                    U e=std::countr_zero(m);
                    if((a&e)&&!(b&e)){++cost;break;}
                }
            }
            if(cost<=p.cost)return true;
        }
        return false;
    }
};

struct Projected : Study {
    U comparisons{},literal{},old_count{},support_misses{},columns{},unmatched{},degree{};
    Layer outer,inside,retained,opened,closed;
    std::array<Wide,3> charged{},floor_miss{},strength_miss{},resolved_miss{};
    Projected(const char* path,const Mask& cut):Study(path,cut){
#ifndef B27_DISTANCE_CONTROL
        check(offset==149,"unexpected private offset");
#endif
    }
    void original(Graph& a,Graph& b,U x,U y) {
        same_exterior(a,b,mask,x,y);
        check(a.nodes[x].outside==b.nodes[y].outside&&a.total<b.total,"changed exterior count");
        Shell p(a,obs,offset,x,false),q(b,obs,offset,y,false),out(a,obs,offset,x,true);
        collapse(p);collapse(q);collapse(out);
        p.compute(0);q.compute(0);
        Projection test(out);
        // Control for the topology-aware projection. If we only know
        // which exterior bases occur, a single adverse base can cost one.
        std::array<U,320> support{};
        for(auto tip:out.tips)if(tip!=none)
            for(U t=0;t<obs.width;++t)support[t]|=digit(obs.tips[tip],t);
        auto& old=p.s.cells.back().open[0];
        old_count=id(old.size());
        for(const auto& l:q.s.cells.back().open[0]) {
            ++comparisons;
            const auto& v=q.s.bank.profiles[l.key[0]];
            bool hit=false;
            for(const auto& j:old)
                if(j.cost<=l.cost&&v==p.s.bank.profiles[j.key[0]]){hit=true;break;}
            if(hit){++literal;continue;}
            bool simple=false;
            for(const auto& j:old) {
                U price=j.cost;
                const auto& w=p.s.bank.profiles[j.key[0]];
                for(U t=0;t<obs.width&&price<=l.cost;++t)
                    if(digit(v,t)&~digit(w,t)&support[t])++price;
                if(price<=l.cost){simple=true;break;}
            }
            if(!simple)++support_misses;
            if(!test.covered(q.s.bank,l,p.s.bank,old))++unmatched;
        }
        columns=test.columns;
    }
    void read(const string& path) {
        std::ifstream input(path+"/profiles.tsv"),terms(path+"/exterior.tsv");
        string line;
        std::getline(input,line);
        check(line=="id\twords","profile header");
        std::unordered_map<U,U> map;
        while(std::getline(input,line)) {
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream parser(line);
            U k;
            Response p{};
            parser>>k>>std::hex;
            for(auto& w:p.sets)parser>>w;
            check(bool(parser)&&parser.eof()&&map.emplace(k,bank.intern(p)).second,"profile record");
        }
        std::getline(terms,line);
        check(line=="budget\tcharge\tports","terminal header");
        while(std::getline(terms,line)) {
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream parser(line);
            U d,price,k,n=0;
            Key key;key.fill(none);
            parser>>d>>price;
            while(parser>>k)key.at(n++)=map.at(k);
            check(parser.eof()&&d<=2&&n>=1&&n<=2+d,"terminal arity");
            std::sort(key.begin(),key.end());
            check(outer[d].emplace(key,price).second,"duplicate terminal");
        }
        check(input.eof()&&terms.eof(),"incomplete terminal file");
    }
    // A site needs a distinct base set containing every forced base and
    // meeting every port mask. Convex extensions of two incompatible
    // biallelic columns stay impossible when extra bases are introduced.
    U strong(const Key& key,U price)const{
        U v=price+id(floor.pairs.size());
        for(U t=0;t<obs.width;++t) {
            U forced=floor.forced[t],extra=0;
            for(U k:key)if(k!=none) {
                U m=digit(bank.profiles[k],t);
                if(!(m&forced))extra|=1u<<m;
            }
            U least=5;
            if(!extra&&forced)least=std::popcount(forced);
            else for(U m=1;m<=15;++m)if((m&forced)==forced) {
                U size=std::popcount(m);
                if(size>=least)continue;
                bool ok=true;
                for(U q=extra;q;q&=q-1)if(!(m&std::countr_zero(q))){ok=false;break;}
                if(ok)least=size;
            }
            check(least>=1&&least<=4,"impossible site");
            v+=least-1;
        }
        return v;
    }
    void screen() {
        for(U d=0;d<3;++d) {
            for(auto& [key,price]:outer[d]){
                ++charged[d];
                if(floor.lower(bank,key,price)>=goal)continue;
                ++floor_miss[d];
                if(strong(key,price)>=goal)continue;
                ++strength_miss[d];
                maximize(2-d);
                minimize(opened[d],key,price);
                for(auto v:bank.resolve(key)){
                    if(strong(single(v.label),price+v.cost)>=goal)continue;
                    minimize(closed[d],single(v.label),price+v.cost);
                }
                bank.trim();
            }
            resolved_miss[d]=closed[d].size();
            if(resolved_miss[d])maximize(3-d);
            std::cerr<<"layer "<<d<<" candidates "<<charged[d]<<" loose "<<floor_miss[d]
                     <<" strong "<<strength_miss[d]<<" closed "<<resolved_miss[d]<<'\n';
        }
    }
    void maximize(U h){
        check(h<=2,"full interior needs an additional proof");
        degree=std::max(degree,h);
    }
    void price(Graph& b,U y) {
        Shell q(b,obs,offset,y,false);
        collapse(q);
        q.compute(degree);
        work_inside=q.s.products;
        for(U h=0;h<=degree;++h){
            for(auto& [key,c]:q.terminal[h]) {
                auto k=translate(q.s.bank,key);
                minimize(inside[h],k,c);
                if(h)for(auto v:bank.resolve(k))minimize(retained[h],single(v.label),c+v.cost);
                bank.trim();
            }
            std::cerr<<"budget "<<h<<" exposed "<<inside[h].size()<<" retained "<<retained[h].size()<<'\n';
        }
        for(U d=0;d<3;++d){
            for(auto& [key,c]:opened[d])
                for(U h=0;h+d<=2;++h)
                    for(auto& [k,p]:inside[h])crossing(key,k,c+p);
            for(auto& [key,c]:closed[d])
                for(U h=1;h<=2&&h+d<=3;++h)
                    for(auto& [k,p]:retained[h]){
                        ++closed_trials;
                        best=std::min(best,c+p+bank.combine(key[0],k[0]).cost);
                    }
            std::cerr<<"depth "<<d<<" checks "<<open_trials<<" retained "<<closed_trials
                     <<" unresolved "<<remaining<<" minimum "<<offset+best<<'\n';
        }
    }
    void report(const Graph& a,const Graph& b,const string& path) {
        std::ofstream out(path+"/mixed.tsv");
        out<<"budget\tfrontier\tloose\tstrong\tclosed\tinterior_open\tinterior_closed\n";
        for(U d=0;d<3;++d)out<<d<<'\t'<<charged[d]<<'\t'<<floor_miss[d]<<'\t'<<strength_miss[d]
                          <<'\t'<<resolved_miss[d]<<'\t'<<inside[d].size()<<'\t'<<retained[d].size()<<'\n';
        std::cout<<"tips\tbefore\tafter\tprior_profiles\tnew_profiles\tliteral\tcolumns\tmissing\tdepth"
                 <<"\tinside_products\topen_trials\tremaining\tresolved\tclosed_trials\tbest\n"
                 <<bits(mask)<<'\t'<<a.total<<'\t'<<b.total<<'\t'<<old_count<<'\t'<<comparisons<<'\t'<<literal
                 <<'\t'<<columns<<'\t'<<unmatched<<'\t'<<degree<<'\t'<<work_inside<<'\t'<<open_trials<<'\t'
                 <<remaining<<'\t'<<scored<<'\t'<<closed_trials<<'\t'<<offset+best<<'\n';
        check(bool(std::cout.flush())&&out.flush()&&best==goal,"unresolved graft");
    }
};
}
#ifndef B27_DISTANCE_LIBRARY
int main(int argc,char** argv)try{
    check(argc==8,"OBS MASK OLD COUNT NEW COUNT DIR");
    Graph a,b;
    a.read(argv[3],N(argv[4]));a.reverse();
    b.read(argv[5],N(argv[6]));b.reverse();
    Projected s(argv[1],mask(argv[2]));
    U x=compulsory(a,s.mask),y=compulsory(b,s.mask);
    s.original(a,b,x,y);
    check(!s.unmatched,"uncovered unchanged branch");
    s.read(argv[7]);
    s.screen();
    s.price(b,y);
    s.report(a,b,argv[7]);
    return 0;
}catch(const std::exception& e){std::cerr<<"optional proof: "<<e.what()<<'\n';return 1;}
#endif
