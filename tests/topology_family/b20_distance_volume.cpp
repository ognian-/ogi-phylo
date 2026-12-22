// Count marked perturbation choices over the physically verified raw
// grammar. No candidate or continuation filter participates in this count.
#define main a19_distance_main
#include "a19_enrich_distance.cpp"
#undef main
namespace {
template<class T> void read_exact(std::ifstream& f,T& x){
    f.read(reinterpret_cast<char*>(&x),sizeof(T));
    check(bool(f),"incomplete scratch stream");
}
struct Moment { N count{}, adjacent{}, branch{}; };
void quantify(const string& path,N expected){
    std::ifstream input(path+"/cache.bin",std::ios::binary);
    U width,n,e,groups;
    read_exact(input,width);
    read_exact(input,n);
    read_exact(input,e);
    read_exact(input,groups);
    check(width&&width<=320&&n&&e,"bad dimensions");
    vector<Arc> spans(n),arcs(e);
    vector<bool> root(n,true);
    U tips{};
    // Each state row contains two uint32_t offsets, two responses and
    // two projected domains. The signed count only needs the offsets.
    std::array<char,2*(sizeof(Response)+sizeof(Audit::Domain))> spare;
    for(U i=0;i<n;++i){
        read_exact(input,spans[i]);
        check(spans[i].x==(i?spans[i-1].y:0)&&spans[i].x<=spans[i].y&&spans[i].y<=e,"bad span");
        tips+=spans[i].x==spans[i].y;
        read_exact(input,spare);
    }
    check(tips==297&&spans.back().y==e,"wrong tip or rule count");
    input.read(reinterpret_cast<char*>(arcs.data()),arcs.size()*sizeof(Arc));
    check(bool(input),"missing arcs");
    for(auto [x,y]:arcs) {
        check(x<n&&y<n,"invalid child");
        root[x]=root[y]=false;
    }
    vector<Moment> inner(n);
    Moment total;
    N product;
    for(U i=0;i<n;++i){
        auto& next=inner[i];
        if(spans[i].x==spans[i].y)next.count=1;
        for(U j=spans[i].x;j<spans[i].y;++j){
            auto [x,y]=arcs[j];
            check(x<i&&y<i,"cycle");
            U degree=!root[i]+U(spans[x].x!=spans[x].y)+U(spans[y].x!=spans[y].y);
            const auto &a=inner[x],&b=inner[y];
            product=a.count*b.count;
            next.count+=product;
            next.adjacent+=a.count*b.adjacent+b.count*a.adjacent;
            next.branch+=a.count*b.branch+b.count*a.branch;
            if(degree==3){next.branch+=product;next.adjacent+=3*product;}
            if(degree==2)next.adjacent+=product;
        }
        if(root[i]){
            total.count+=next.count;
            total.adjacent+=next.adjacent;
            total.branch+=next.branch;
        }
    }
    const U edges=tips-2;
    check(total.count==expected&&total.adjacent==total.count*(edges-1)+total.branch,
          "inconsistent incident-edge count");
    std::cout<<"trees\tbranch_vertices\tsingle\tadjacent\tseparated\n"
             <<total.count<<'\t'<<total.branch<<'\t'<<2*edges*total.count<<'\t'<<8*total.adjacent<<'\t'
             <<4*(edges*(edges-1)/2*total.count-total.adjacent)<<'\n';
    check(bool(std::cout.flush()),"count report failed");
}
}
int main(int argc,char** argv)try{
    check(argc==3,"expected FOLDER COUNT");
    quantify(argv[1],N{argv[2]});
    return 0;
}catch(const std::exception& e){
    std::cerr<<"volume: "<<e.what()<<'\n';
    return 1;
}
