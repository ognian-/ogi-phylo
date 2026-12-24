// Reconstruct every recorded donor without reusing the sampler's price,
// registry, offer ID assignment or mutable inventory. Also check that the
// packed file contains exactly the old and new named splits, once each.
#include "b23_enrich_probe.hpp"
namespace {
struct Audit {
    History& h;
    string prefix;
    Graph& g=h.g;
    Search& s=h.s;
    std::unordered_map<Mask,U,Hash> ids;
    vector<Wide> grants{0};
    vector<N> in,out;
    U rank(const Mask& key) {
        return ids.emplace(key,id(ids.size())).first->second;
    }
    void add(bool fresh) {
        std::ifstream input(prefix+(fresh?"claims.tsv":"dormant.tsv"));
        string row;
        std::getline(input,row);check(row=="parent\tleft\tright","inventory header");
        while(std::getline(input,row)){
            const char *p=row.data(),*end=p+row.size();
            auto m=mask(field(p,end)),a=mask(field(p,end)),b=mask(std::string_view(p,end-p));
            check(a<b&&unite(a,b)==m,"bad inventory split");
            auto i=rank(a),j=rank(b);rank(m);
            Wide key=Paid::edge(i,j);
            if(fresh){
                check(!s.old.contains(key),"already paid");
                grants.push_back(key);
            }else check(s.old.insert(key).second,"duplicate dormant split");
        }
        check(input.eof(),"input grants");
    }
    void arc(U p,U a,U b)const{
        auto& v=g.nodes.at(p);
        if(a>b)std::swap(a,b);
        check(std::binary_search(g.arcs.begin()+v.start,g.arcs.begin()+v.stop,Arc{a,b}),"nonphysical donor");
    }
    void test(U a,U b,U claim)const{
        Wide key=Paid::edge(a,b);
        check(claim?grants.at(claim)==key:s.old.contains(key),"wrong permission for rotation");
    }
    void inventory(){
        ids.reserve(750000);
        for(auto& sp:g.spans)rank(sp.m);
        in.resize(g.spans.size());out.resize(g.spans.size());
        for(auto& n:g.nodes){in[n.span]+=n.inside;out[n.span]+=n.outside;}
        add(false);
        check(s.old.size()==27955687,"B27 paid inventory");
        add(true);
    }
    void donors(){
        std::ifstream input(prefix+"donors.tsv"),packets(prefix+"packets.tsv");
        string row,label;
        std::getline(input,row);std::getline(packets,label);
        check(row=="probe\tp\tc\tx\ty\tz\troute"&&label=="source\tprobe\tlower\tupper\tproxy","donor header");
        std::vector<bool> used(grants.size());
        Wide events=0,placements=0;
        N total=0;
        U source,j,k,p,c,x,y,z,l,u;
        Wide route,proxy;
        while(input>>j>>p>>c>>x>>y>>z>>route){
            check((packets>>source>>k>>l>>u>>proxy)&&source==0&&k==j&&(l||u),"offer order");
            arc(p,c,z);arc(c,x,y);
            auto lower=join(s.in[x],s.in[y]),rotated=join(s.in[x],s.in[z]);
            check(join(s.out[p],join(lower,s.in[z])).cost==629&&
                  join(s.out[p],join(rotated,s.in[y])).cost==629,"not neutral");
            auto middle=ids.at(unite(s.label(x),s.label(z)));
            test(g.nodes[x].span,g.nodes[z].span,l);
            test(middle,g.nodes[y].span,u);
            used[l]=used[u]=true;
            N low=g.nodes[x].inside*g.nodes[z].inside;
            N high=g.nodes[y].inside*g.nodes[p].outside;
            N direct=low*high;
            check(encode(direct)==route,"route multiplicity");
            total+=direct;
            if(middle<in.size()){
                if(l)direct+=low*out[middle];
                if(u)direct+=high*in[middle];
                ++placements;
            }
            check(encode(direct)==proxy,"receiver proxy");
            ++events;
        }
        check(input.eof()&&!(packets>>label)&&packets.eof(),"donor files end");
        check(std::all_of(used.begin()+1,used.end(),[](bool v){return v;}),"unsupported grant");
        std::cout<<"offers\told_middle\tnew_rights\troute_sum\tpacked\n"
                 <<events<<'\t'<<placements<<'\t'<<grants.size()-1<<'\t'<<total<<'\t';
    }
    void packed(){
        for(U i=1;i<grants.size();++i)check(s.old.insert(grants[i]).second,"duplicate claim");
        Wide expected=s.old.size();
        std::ifstream file(prefix+"packed.tsv");
        string row;
        std::getline(file,row);
        check(row=="state\tmask\tnamed_count\tchildren","packed header");
        vector<Mask> clades;
        vector<U> perm;
        while(std::getline(file,row)){
            const char *p=row.data(),*end=p+row.size();
            U i=number(p,end);
            check(i==clades.size()&&p!=end&&*p++=='\t',"packed ID");
            auto parent=mask(field(p,end));
            check((!i||clades.back()<parent)&&field(p,end)=="1","packed slot");
            clades.push_back(parent);
            perm.push_back(ids.at(parent));
            if(std::string_view(p,end-p)=="-"){check(bits(parent)==1,"empty parent");continue;}
            U prior=i;
            for(;;){
                U x=number(p,end);
                check(p!=end&&*p++=='/',"bad split");
                U y=number(p,end);
                check(x<prior&&x<y&&y<i&&unite(clades[x],clades[y])==parent,"packed children");
                check(s.old.erase(Paid::edge(perm[x],perm[y]))==1,"not in union");
                prior=x;
                if(p==end)break;
                check(*p++==',',"bad alternatives");
            }
        }
        check(file.eof()&&s.old.empty()&&clades.size()==ids.size(),"missing permission");
        std::cout<<expected<<'\n'<<std::flush;
    }
};
}
int main(int argc,char** argv) try {
    check(argc==5,"OBS B27 COUNT PREFIX");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Audit a{h,argv[4]};
    a.inventory();a.donors();a.packed();
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
