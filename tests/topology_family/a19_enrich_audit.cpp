// Reconstruct every chosen path with the original component prices, then
// grade frozen ranks on the exact enlarged grammar with Boolean rule gates.
#define A17_ACCEPT_NO_MAIN
#include "a17_accept.cpp"
#include <numeric>
#include <sstream>
#include <set>
#include <unordered_map>
#include <unordered_set>
namespace {
struct Choice {
    U id{},group{},shuffle{};
    N local,direct,top,bottom,guaranteed;
    vector<U> rules;
};
struct Event { U p,c,x,y,z; };
Mask merge(Mask a,const Mask& b) {
    for(U i=0;i<5;++i){check(!(a[i]&b[i]),"overlap");a[i]|=b[i];}
    return a;
}
Wide key(U a,U b){return (Wide(a)<<32)|b;}
struct Study {
    string pre;
    Graph m,g;
    vector<Response> profiles, outside;
    vector<N> weights;
    std::map<Mask,U> label;
    vector<Choice> proposals;
    std::unordered_map<Wide,U> ids;
    std::unordered_set<Wide> prior;
    vector<U> gate,group;
    N baseline,total;
    const std::array<string,4> title{"flat","recovered","dormant","uphill"};
    Wide products{};
    explicit Study(string folder,N base,N final) :pre(folder),baseline(base),total(final){}
    U span(U i)const{return m.nodes.at(i).span;}
    const Mask& clade(U i)const{return m.spans[span(i)].m;}
    U assign(const Mask& t){return label.try_emplace(t,id(label.size())).first->second;}
    Wide split(const Mask& a,const Mask& b){
        return a<b?key(assign(a),assign(b)):key(assign(b),assign(a));
    }
    void prior_weights(const Observations& obs,const string& path) {
        m.read(path,baseline,&obs,629,&profiles);
        m.reverse();
        prior.reserve(4000000);
        for(auto& s:m.spans)assign(s.m);
        weights.resize(m.spans.size());
        outside.resize(m.nodes.size());
        vector<bool> seen(m.nodes.size());
        for(U i=id(m.nodes.size());i--;) {
            auto& row=m.nodes[i];
            weights[row.span]+=row.inside;
            if(row.span==m.root()){seen[i]=true;outside[i]=obs.tips[0];}
            check(seen[i]&&join(profiles[i],outside[i]).cost==629,"bad accepting context");
            for(U j=row.start;j<row.stop;++j) {
                auto [x,y]=m.arcs[j];
                prior.insert(key(span(x),span(y)));
                if(!seen[x]){seen[x]=true;outside[x]=join(profiles[y],outside[i]);}
                if(!seen[y]){seen[y]=true;outside[y]=join(profiles[x],outside[i]);}
            }
        }
        check(prior.size()==3907903,"wrong starting menu");
    }
    void production(U parent,U a,U b)const{
        auto& p=m.nodes.at(parent);
        if(a>b)std::swap(a,b);
        check(std::binary_search(m.arcs.begin()+p.start,m.arcs.begin()+p.stop,Arc{a,b}),"illegal production");
    }
    Response rotated(Event e)const{
        production(e.p,e.c,e.z);
        production(e.c,e.x,e.y);
        return join(join(profiles[e.x],profiles[e.z]),profiles[e.y]);
    }
    void paths() {
        std::array<std::ifstream,4> menus;
        string line;
        for(U i=0;i<4;++i){
            menus[i].open(pre+title[i]+".tsv");
            std::getline(menus[i],line);
            check(line=="parent\tleft\tright","menu header");
        }
        std::ifstream input(pre+"offers.tsv");
        std::getline(input,line);
        while(std::getline(input,line)) {
            std::istringstream read(line);
            Choice offer;
            U root,port,a,b,price,l,r;
            Event x,y;
            N weight,ext,marked;
            string section,spine;
            check(bool(read>>offer.id>>section>>root>>port>>spine>>x.p>>x.c>>x.x>>x.y>>x.z>>
                y.p>>y.c>>y.x>>y.y>>y.z>>a>>b>>price>>l>>r>>weight>>ext>>marked>>offer.direct>>offer.guaranteed),
                "bad receipt");
            auto it=std::find(title.begin(),title.end(),section);
            check(it!=title.end() && port<=3,"bad panel");
            offer.group=id(it-title.begin());
            std::array<U,3> ends{x.x,x.y,x.z};
            vector<U> atoms{y.x,y.y,y.z};
            U lower=y.p;
            auto left=rotated(x),right=rotated(y);
            if(spine!="-") {
                std::replace(spine.begin(),spine.end(),',',' ');
                vector<U> list;
                std::istringstream seq(spine);
                for(U id;seq>>id;)list.push_back(id);
                for(auto j=list.rbegin();j!=list.rend();++j) {
                    const auto above=merge(clade(lower),clade(*j));
                    U parent=label.at(above);
                    const auto& s=m.spans.at(parent);
                    auto old=join(profiles[lower],profiles[*j]);
                    U match=none;
                    for(U k=s.first;k<s.end;++k) if(profiles[k]==old)match=k;
                    check(match!=none,"missing original spine");
                    production(match,lower,*j);
                    atoms.push_back(*j);
                    right=join(right,profiles[*j]);
                    lower=match;
                }
            }
            Response both{};
            if(port==3) {
                production(root,x.p,lower);
                both=join(left,right);
                left=join(left,profiles[lower]);
                right=join(right,profiles[x.p]);
                for(U i:ends)atoms.push_back(i);
            } else {
                check(root==x.p&&ends[port]==lower,"bad rotation boundary");
                for(U i:ends)if(i!=lower)atoms.push_back(i);
                auto val=[&](U i)->const Response& {return i==lower?right:profiles[i];};
                both=join(join(val(x.x),val(x.z)),val(x.y));
                right=join(join(val(x.x),val(x.y)),val(x.z));
            }
            check(join(left,outside[root]).cost==a && join(right,outside[root]).cost==b &&
                  join(both,outside[root]).cost==price,"wrong physical prices");
            N direct=1;
            Mask cover{};
            offer.local=1;
            for(U i:atoms) {
                direct*=m.nodes[i].inside;
                offer.local*=weights[span(i)];
                cover=merge(cover,clade(i));
            }
            check(cover==clade(root)&&weight==direct&&ext==m.nodes[root].outside&&
                    marked==m.spans[span(root)].support&&offer.direct==direct*ext,"bad features");
            N bound=price==629?(both==profiles[root]?offer.direct:weight):N(0);
            check(bound==offer.guaranteed,"wrong guarantee");
            offer.top=offer.local*marked;
            offer.bottom=weights[span(root)];
            Wide z=offer.id+0x9e3779b97f4a7c15ull;
            z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;
            z=(z^(z>>27))*0x94d049bb133111ebull;
            offer.shuffle=U(z^(z>>31));
            auto rule=[&](Mask u,Mask v){
                if(v<u)std::swap(u,v);
                Wide sign=split(u,v);
                if(prior.contains(sign))return;
                string p,s,t;
                check(bool(menus[offer.group]>>p>>s>>t)&&mask(p)==merge(u,v)&&mask(s)==u&&mask(t)==v,"wrong purchase");
                U j=ids.try_emplace(sign,id(ids.size())+1).first->second;
                if(j>group.size())group.push_back(0);
                group[j-1]|=1u<<offer.group;
                offer.rules.push_back(j);
            };
            for(auto e:{x,y}) {
                rule(clade(e.x),clade(e.z));
                rule(merge(clade(e.x),clade(e.z)),clade(e.y));
                if(e.p==x.p)check(offer.rules.size()==l,"wrong first end");
            }
            check(offer.rules.size()==l+r,"wrong second end");
            proposals.push_back(std::move(offer));
        }
        for(auto& menu:menus)check(!(menu>>line),"unused splits");
        check(input.eof(),"input error");
    }
    void compile() {
        g.read(pre+"compact/restricted.tsv",total);
        vector<U> ranks;
        for(auto& s:g.spans)ranks.push_back(label.at(s.m));
        gate.reserve(g.arcs.size());
        for(auto [a,b]:g.arcs) {
            Wide sign=key(ranks[g.nodes[a].span],ranks[g.nodes[b].span]);
            gate.push_back(prior.contains(sign)?0:ids.at(sign));
        }
    }
    N count(const vector<uint8_t>& active) {
        vector<N> ways(g.nodes.size());
        for(U i=0;i<g.nodes.size();++i) {
            auto& n=g.nodes[i];
            if(n.start==n.stop)ways[i]=1;
            for(U j=n.start;j<n.stop;++j) {
                auto [x,y]=g.arcs[j];
                if(active[gate[j]])mpz_addmul(ways[i].get_mpz_t(),ways[x].get_mpz_t(),ways[y].get_mpz_t());
            }
        }
        products+=g.arcs.size();
        check(ways.back()>=baseline&&ways.back()<=total,"subpanel containment");
        return ways.back();
    }
    void run() {
        std::ofstream out(pre+"d10-enrich-orders.tsv"),individual(pre+"frozen.tsv");
        individual<<"probe\ttype\tinside\tmarked_inside\tdenominator\tdirect\tguaranteed\tshuffle\n";
        for(auto& r:proposals)
            individual<<r.id<<'\t'<<title[r.group]<<'\t'<<r.local<<'\t'<<r.top<<'\t'<<r.bottom<<'\t'
                      <<r.direct<<'\t'<<r.guaranteed<<'\t'<<r.shuffle<<'\n';
        check(bool(individual.flush()),"rank lock write");
        compile();
        out<<"policy\tbudget\trules\tcount\tadded\tproducts\n";
        vector<uint8_t> active(ids.size()+1);
        auto report=[&](const string& policy,U n) {
            U used=std::count(active.begin()+1,active.end(),1);
            auto value=count(active);
            if(!used)check(value==baseline,"incumbent changed");
            if(used==ids.size())check(value==total,"incomplete reprice");
            out<<policy<<'\t'<<n<<'\t'<<used<<'\t'<<value<<'\t'<<value-baseline<<'\t'<<products<<std::endl;
        };
        active[0]=1;
        for(U set:{0,1,2,4,8,3,12,15}) {
            for(U i=0;i<group.size();++i)active[i+1]=bool(group[i]&set);
            report("mask_"+std::to_string(set),std::count_if(proposals.begin(),proposals.end(),
                            [&](const auto& v){return (1u<<v.group)&set;}));
        }
        for(string policy:{"first","shuffle","inside","direct","joint","guaranteed"}) {
            vector<U> order(proposals.size());
            std::iota(order.begin(),order.end(),0);
            std::stable_sort(order.begin(),order.end(),[&](U a,U b){
                const auto& x=proposals[a];const auto& y=proposals[b];
                if(policy=="first")return x.id<y.id;
                if(policy=="shuffle")return x.shuffle<y.shuffle;
                if(policy=="inside")return x.local>y.local;
                if(policy=="direct")return x.direct>y.direct;
                if(policy=="guaranteed")return x.guaranteed>y.guaranteed;
                return x.top*y.bottom>y.top*x.bottom;
            });
            std::fill(active.begin()+1,active.end(),0);
            for(U i=0;i<4096;++i) {
                for(U j:proposals[order[i]].rules) active[j]=1;
                if(i==15||i==63||i==255||i==1023||i==4095)report(policy,i+1);
            }
        }
        check(bool(out.flush()),"audit write");
    }
};
}
int main(int argc,char** argv)try{
    check(argc==6,"expected OBS M PRIOR FINAL PREFIX");
    Study s(argv[5],N{argv[3]},N{argv[4]});
    s.prior_weights(Observations(argv[1]),argv[2]);
    s.paths();
    s.run();
    return 0;
}catch(const std::exception& e){std::cerr<<"menu audit: "<<e.what()<<'\n';return 1;}
