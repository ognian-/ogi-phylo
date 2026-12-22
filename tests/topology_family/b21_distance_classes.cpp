// Adjacent NNIs with an overapproximation in complete interior profiles.
// This checker groups away clade names *before* looking for savings.
// A negative result is an open case. It cannot certify an improvement.
#define main a18_distance_main
#include "a18_expand_screen.cpp"
#undef main
namespace {
using Ports=std::array<U,5>;

// Independent five-port ground truth. Minimize over all center bases and
// the two adjoining internal bases. A port pays one iff its incoming
// state misses the mask. Verify every nonempty five-mask combination.
void validate_table() {
    int link[16][16][4]{};
    for(U a=1;a<16;++a)for(U b=1;b<16;++b)for(U h=0;h<4;++h) {
        int c=4;
        for(U j=0;j<4;++j)
            c=std::min(c,int(j!=h)+!(a&(1u<<j))+!(b&(1u<<j)));
        link[a][b][h]=c;
    }
    auto exact=[&](Ports t){
        int best=8;
        for(U h=0;h<4;++h)
            best=std::min(best,link[t[0]][t[1]][h]+link[t[2]][t[3]][h]+!(t[4]&(1u<<h)));
        return best;
    };
    U cases=0;
    for(U a=1;a<16;++a)for(U b=1;b<16;++b)for(U c=1;c<16;++c)
        for(U d=1;d<16;++d)for(U e=1;e<16;++e){
            Ports t{a,b,c,d,e};
            const auto& cell=delta(a,b,c,d,e);
            int base=exact(t);
            U z=0;
            bool saving=false;
            for(U order=0;order<2;++order)for(U x=0;x<2;++x)for(U y=0;y<2;++y){
                auto u=t;
                // Exchange one cherry member with the center, then swap
                // one member of the other cherry with the new center.
                std::swap(u[2*order+1-x],u[4]);
                std::swap(u[2*(1-order)+1-y],u[4]);
                int v=exact(u)-base;
                check(v==cell.change[z++],"wrong five-port score");
                saving|=v<0;
            }
            check(saving==cell.gain,"wrong five-port saving");
            ++cases;
        }
    check(cases==759375,"incomplete five-port table");
}

struct Group {
    U key;
    vector<Arc> rows;
};
struct Options {
    vector<Arc> rows;
    vector<vector<Group>> by_site;
};
struct Report {
    Wide windows{},sites{},lookups{},hits{},full{},ties{},negative{};
};
struct Coarse {
    vector<U> cls;
    vector<Response> profiles;
    vector<Audit::Domain> exterior;
    vector<Options> down, up;
    struct Rule { U p,x,y; };
    vector<Rule> rules;
    Report balanced,chain;
    U width;

    Coarse(const Graph& graph,const vector<Response>& in,const vector<Response>& base,
           const vector<Audit::Domain>& physical,U w):width(w) {
        std::unordered_map<Profile,U,Hash> labels;
        for(auto& row:in) {
            auto [it,ok]=labels.try_emplace(row.sets,id(labels.size()));
            if(ok)profiles.push_back(row);
            cls.push_back(it->second);
        }
        check(profiles.size()<4096,"class limit");
        {
            exterior.resize(profiles.size());
            for(U i=0;i<graph.nodes.size();++i)for(U k=0;k<width;++k)
                exterior[cls[i]][k]|=physical[i][k]|(1u<<digit(base[i],k));
        }
        down.resize(profiles.size());up.resize(profiles.size());
        for(auto* tab:{&down,&up})for(auto& row:*tab)row.by_site.resize(width);
        vector<U> parent(profiles.size()*profiles.size(),none);
        for(U i=0;i<graph.nodes.size();++i){
            auto& row=graph.nodes[i];
            for(U j=row.start;j<row.stop;++j){
                auto [a,b]=graph.arcs[j];
                U x=cls[a],y=cls[b],p=cls[i];
                if(y<x)std::swap(x,y);
                U& label=parent[x*profiles.size()+y];
                if(label!=none){
                    check(label==p,"nonfunctional mask join");
                    continue;
                }
                check(join(profiles[x],profiles[y]).sets==profiles[p].sets,"wrong observed mask join");
                label=p;
                rules.push_back({p,x,y});
                down[p].rows.push_back({x,y});
                up[x].rows.push_back({y,p});
                if(x!=y)up[y].rows.push_back({x,p});
            }
        }
        std::cerr<<"profiles "<<profiles.size()<<" unordered rules "<<rules.size()<<"\n";
    }

    auto& groups(bool above,U i,U k){
        auto& table=(above?up:down)[i];
        auto& set=table.by_site[k];
        if(set.empty())for(auto arc:table.rows){
            U a=digit(profiles[arc.x],k);
            U key=above?(a<<16)|exterior[arc.y][k]:(a<<4)|digit(profiles[arc.y],k);
            auto it=std::find_if(set.begin(),set.end(),[&](const Group& g){return g.key==key;});
            if(it==set.end()){
                set.push_back({key,{}});
                it=set.end()-1;
            }
            it->rows.push_back(arc);
        }
        return set;
    }
    void examine(bool long_side,U p,U y,Arc ab,Arc cd,U first,Report& report){
        std::array<int,8> bound{};
        const auto& e=exterior[long_side?cd.y:p];
        for(U k=0;k<width;++k){
            U a=digit(profiles[ab.x],k),b=digit(profiles[ab.y],k);
            U c=digit(profiles[cd.x],k),d=digit(profiles[long_side?y:cd.y],k);
            std::array<int8_t,8> best;
            best.fill(8);
            for(U mask=e[k];mask;mask&=mask-1){
                U q=std::countr_zero(mask);
                auto& cell=long_side?delta(a,b,c,q,d):delta(a,b,c,d,q);
                if(k<first&&cell.gain)return;
                for(U j=0;j<8;++j)best[j]=std::min(best[j],cell.change[j]);
            }
            for(U j=0;j<8;++j)bound[j]+=best[j];
        }
        ++report.full;
        for(int d:bound){
            report.ties+=d==0;
            report.negative+=d<0;
        }
    }
    void inspect(bool long_side,U p,U x,U y){
        auto& report=long_side?chain:balanced;
        auto& at=long_side?up[p]:down[y];
        const Wide count=Wide(down[x].rows.size())*at.rows.size();
        if(!count)return;
        check(count<=UINT64_MAX/8-report.windows,"class count overflow");
        report.windows+=count;
        for(U k=0;k<width;++k){
            auto& left=groups(false,x,k);
            auto& right=groups(long_side,long_side?p:y,k);
            ++report.sites;
            for(auto& l:left)for(auto& r:right){
                ++report.lookups;
                U a=l.key>>4,b=l.key&15;
                U c=long_side?r.key>>16:r.key>>4;
                U d=long_side?digit(profiles[y],k):r.key&15;
                bool hit=false;
                for(U mask=long_side?(r.key&0xffff):exterior[p][k];mask;mask&=mask-1){
                    U q=std::countr_zero(mask);
                    if((long_side?delta(a,b,c,q,d):delta(a,b,c,d,q)).gain){hit=true;break;}
                }
                if(!hit)continue;
                report.hits+=l.rows.size()*r.rows.size();
                for(auto ab:l.rows)for(auto cd:r.rows)
                    examine(long_side,p,y,ab,cd,k,report);
            }
        }
    }
    void run(bool pilot=false){
        U index=0;
        for(auto [p,x,y]:rules){
            inspect(false,p,x,y);
            inspect(true,p,x,y);
            if(x!=y)inspect(true,p,y,x);
            if(++index%10000==0)std::cerr<<"rules "<<index<<" windows "<<balanced.windows+chain.windows
                <<" full "<<balanced.full+chain.full<<" negative "<<balanced.negative+chain.negative<<"\n";
            // The archival AB pilot tests whether classes retain enough
            // information. It makes no claim on the unvisited suffix.
            if(pilot&&index==10000)return;
        }
        std::cout<<"shape\tprofiles\trules\twindows\torientations\tsites\tlookups\thits\tfull\tzero\tnegative\n";
        auto emit=[&](const char* name,Report r){
            std::cout<<name<<'\t'<<profiles.size()<<'\t'<<rules.size()<<'\t'<<r.windows<<'\t'<<8*r.windows
                     <<'\t'<<r.sites<<'\t'<<r.lookups<<'\t'<<r.hits<<'\t'<<r.full<<'\t'<<r.ties<<'\t'<<r.negative<<'\n';
        };
        emit("balanced",balanced);
        emit("chain",chain);
    }
};

// In the B20 arm, the immediately preceding sweep has already replayed
// every product and computed the physical outside sets. This stream is
// scratch for the same build. A fresh replay always regenerates it.
void warm(const string& path,bool pilot) {
    std::ifstream input(path,std::ios::binary);
    auto load=[&](auto& q){
        input.read(reinterpret_cast<char*>(&q),sizeof(q));
        check(bool(input),"short scratch stream");
    };
    U width,states,rules,hits;
    load(width);load(states);load(rules);load(hits);
    check(width>0&&width<=320&&states&&rules,"scratch dimensions");
    Graph g;
    g.nodes.resize(states);
    g.arcs.resize(rules);
    vector<Response> profiles(states),base(states);
    vector<Audit::Domain> physical(states);
    Audit::Domain skip{};
    U cursor=0;
    for(U i=0;i<states;++i){
        auto& node=g.nodes[i];
        load(node.start);
        load(node.stop);
        check(node.start==cursor&&node.start<=node.stop&&node.stop<=rules,"bad scratch span");
        cursor=node.stop;
        load(profiles[i]);load(base[i]);load(physical[i]);load(skip);
    }
    input.read(reinterpret_cast<char*>(g.arcs.data()),g.arcs.size()*sizeof(Arc));
    check(bool(input)&&cursor==rules,"truncated scratch");
    for(U i=0;i<states;++i)
        for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j)
            check(g.arcs[j].x<i&&g.arcs[j].y<i,"cyclic scratch arc");
    Coarse(g,profiles,base,physical,width).run(pilot);
}
}
int main(int argc,char** argv)try{
    prepare();
    validate_table();
    if(argc==1){
        std::cout<<"tuples\torientations\n759375\t6075000\n";
        return 0;
    }
    if(argc==3&&string(argv[1])=="--pilot"){warm(argv[2],true);return 0;}
    if(argc==3&&string(argv[1])=="--reuse"){warm(argv[2],false);return 0;}
    check(argc==4,"expected OBS GRAMMAR COUNT");
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    Coarse(g,profiles,audit.out,audit.exteriors(),obs.width).run();
    return 0;
}catch(const std::exception& e){
    std::cerr<<"profile projection: "<<e.what()<<'\n';return 1;
}
