// Adjacent NNIs with an exact four-common-port shortcut. Keep each
// named state and exterior projection. Report the first and final
// prices in one coherent old exterior alongside the joint lower bound.
#define main a18_distance_main
#include "a18_expand_screen.cpp"
#undef main

namespace {
constexpr Wide low_bits=0x1111111111111111ULL;
Wide four(Wide a,Wide b,Wide c,Wide d,Wide e) {
    // At least four ports allow a common base. Then every resolution
    // has cost zero (all five) or one (otherwise). e is the intersection
    // of all exterior masks still possible at this site.
    const Wide ab=a&b, cd=c&d;
    return (ab&cd) | (e & ((ab&(c|d)) | (cd&(a|b))));
}
Wide missing(Wide v) {
    return ~(v | v>>1 | v>>2 | v>>3)&low_bits;
}
static std::array<int8_t,4> first_cost[1<<20];
// Sankoff at the central vertex. A fixed center base separates the
// two cherry vertices. No Fitch recurrence enters this calculation.
static int link_cost[16][16][4]{};
int exact(std::array<U,5> ports) {
    int answer=8;
    for(U h=0;h<4;++h)
        answer=std::min(answer,link_cost[ports[0]][ports[1]][h]
            +link_cost[ports[2]][ports[3]][h]+!(ports[4]&(1u<<h)));
    return answer;
}
void setup(bool verify) {
    prepare();
    if(verify)for(U a=1;a<16;++a)for(U b=1;b<16;++b)for(U h=0;h<4;++h){
        int cost=4;
        for(U j=0;j<4;++j)
            cost=std::min(cost,int(j!=h)+!(a&(1u<<j))+!(b&(1u<<j)));
        link_cost[a][b][h]=cost;
    }
    Wide count=0,safe=0;
    for(U t=0;t<(1<<20);++t) {
        U a=t>>16,b=(t>>12)&15,c=(t>>8)&15,d=(t>>4)&15,e=t&15;
        if(!a||!b||!c||!d||!e)continue;
        int old=price(a,b,c,d,e);
        auto& step=first_cost[t];
        step[0]=int8_t(price(a,e,c,d,b)-old);
        step[1]=int8_t(price(b,e,c,d,a)-old);
        step[2]=int8_t(price(c,e,a,b,d)-old);
        step[3]=int8_t(price(d,e,a,b,c)-old);
        if(!verify)continue;
        ++count;
        const std::array<U,5> ports{a,b,c,d,e};
        check(old==exact(ports),"wrong starting price");
        for(U side=0;side<2;++side)for(U j=0;j<2;++j){
            auto u=ports;
            std::swap(u[2*side+1-j],u[4]);
            check(step[2*side+j]==exact(u)-old,"wrong first-step change");
            for(U k=0;k<2;++k){
                auto v=u;
                std::swap(v[2*(1-side)+1-k],v[4]);
                check(table[t].change[4*side+2*j+k]==exact(v)-old,"wrong double-step change");
            }
        }
        U common=0;
        for(U base:{1,2,4,8})
            if(!!(a&base)+!!(b&base)+!!(c&base)+!!(d&base)+!!(e&base)>=4)common|=base;
        check(common==four(a,b,c,d,e),"wrong intersection");
        if(!common)continue;
        ++safe;
        for(auto v:step)check(v==0,"hidden first-step change");
        for(auto v:table[t].change)check(v==0,"hidden double-step change");
    }
    if(verify){
        // Exercise all 16 bit offsets including the boundary between
        // neighboring packed sites.
        Wide trials=0;
        for(U lane=0;lane<16;++lane)for(U value=0;value<16;++value){
            Wide packed=~(Wide(15)<<(4*lane))|(Wide(value)<<(4*lane));
            check(missing(packed)==(Wide(!value)<<(4*lane)),"packed cross-talk");
            ++trials;
        }
        check(count==759375&&safe>0&&safe<count,"port coverage");
        std::cout<<"tuples\tendpoint_deltas\tfirst_deltas\tcommon\tlanes\n"
                 <<count<<'\t'<<count*8<<'\t'<<count*4<<'\t'<<safe<<'\t'<<trials<<'\n';
    }
}

struct Summary {
    Wide windows{},survivors{},hits{},full{},active{},all{},negative{},zero{};
    Wide stable{},literal{},up_one{},up_many{},up_peak{},strict{};
};
struct Sweep : Screen {
    vector<Profile> universal;
    Summary balanced,long_path;
    explicit Sweep(const Audit& a):Screen(a),universal(g.nodes.size()){
        for(U i=0;i<in.size();++i){
            auto& e=universal[i];
            e=source.out[i].sets;
            for(U k=0;k<source.obs.width;++k){
                U options=outside[i][k];
                check(options&&(options&(1u<<digit(source.out[i],k))),"missing chosen outside");
                if(std::has_single_bit(options))continue;
                U intersection=15;
                for(;options;options&=options-1)intersection&=std::countr_zero(options);
                e[k/16]&=~(Wide(15^intersection)<<(4*(k%16)));
            }
        }
    }
    template<bool chain>
    void score_window(U i,U y,Arc ab,Arc cd,U k,Summary& r) {
        const auto& A=in[ab.x].sets;
        const auto& B=in[ab.y].sets;
        const auto& C=in[chain?cd.y:cd.x].sets;
        const auto& D=in[chain?y:cd.y].sets;
        const U ext=chain?cd.x:i;
        const auto& E=universal[ext];
        std::array<int,8> lower{},upper{},sample{};
        std::array<int,4> first{};
        U visited=0;
        ++r.hits;
        for(U w=0;w<A.size();++w) {
            Wide todo=missing(four(A[w],B[w],C[w],D[w],E[w]));
            for(;todo;todo&=todo-1){
                U shift=std::countr_zero(todo),t=16*w+shift/4;
                // All padding lanes have mask 1 by the input contract.
                check(t<source.obs.width,"nontrivial padding");
                ++visited;
                U a=(A[w]>>shift)&15,b=(B[w]>>shift)&15;
                U c=(C[w]>>shift)&15,d=(D[w]>>shift)&15;
                const U base=(a<<16)|(b<<12)|(c<<8)|(chain?d:d<<4);
                const U chosen=digit(source.out[ext],t);
                const U code=base|(chain?chosen<<4:chosen);
                const auto& at=table[code];
                if(t<k&&at.gain)return;
                for(U j=0;j<4;++j)first[j]+=first_cost[code][j];
                auto lo=at.change,hi=at.change;
                for(U m=outside[ext][t]^(1u<<chosen);m;m&=m-1){
                    U v=std::countr_zero(m);
                    auto& cell=table[base|(chain?v<<4:v)];
                    if(t<k&&cell.gain)return;
                    for(U j=0;j<8;++j){
                        lo[j]=std::min(lo[j],cell.change[j]);
                        hi[j]=std::max(hi[j],cell.change[j]);
                    }
                }
                for(U j=0;j<8;++j){
                    lower[j]+=lo[j];
                    upper[j]+=hi[j];
                    sample[j]+=at.change[j];
                }
            }
        }
        check(visited>0,"all candidates erased");
        ++r.full;
        r.active+=visited;
        r.all+=source.obs.width;
        for(U j=0;j<8;++j) {
            check(lower[j]<=sample[j]&&sample[j]<=upper[j],"outside price interval");
            r.negative+=lower[j]<0;
            r.zero+=lower[j]==0;
            r.stable+=lower[j]==0&&upper[j]==0;
            r.strict+=sample[j]<0;
            if(sample[j]==0){
                ++r.literal;
                int mid=first[j/2];
                r.up_one+=mid==1;
                r.up_many+=mid>=2;
                if(mid>0)r.up_peak=std::max(r.up_peak,Wide(mid));
            }
        }
    }
    template<bool chain>
    void scan(U i,U x,U y,Summary& r) {
        const auto& row=records[record_index[slot(x,y)]];
        const auto& sites=chain?row.chain:row.balanced;
        Wide count=Wide(g.nodes[x].stop-g.nodes[x].start)*
             (chain?incoming[i].size():size_t(g.nodes[y].stop-g.nodes[y].start));
        check(count<=UINT64_MAX/8 - trials,"orientation count overflow");
        trials+=count;
        r.windows+=count;
        if(!count || sites.empty())return;
        r.survivors+=count;
        for(U k:sites) {
            auto& left=get(x,k,false);
            auto& right=get(chain?i:y,k,chain);
            for(auto& l:left) for(auto& v:right) {
                U a=l.code>>4,b=l.code&15,c=chain?v.code>>16:v.code>>4,d=chain?digit(in[y],k):v.code&15;
                bool hit=false;
                for(U m=chain?v.code&65535:outside[i][k];m;m&=m-1) {
                    U e=std::countr_zero(m);
                    if((chain?delta(a,b,c,e,d):delta(a,b,c,d,e)).gain){hit=true;break;}
                }
                if(!hit) continue;
                for(auto ab:l.entries) for(auto cd:v.entries)score_window<chain>(i,y,ab,cd,k,r);
            }
            if(cached>flush_at){index.clear();flush_at=cached+70000000;}
        }
    }
    void execute(const string& path) {
        watches();
        for(U i=0;i<in.size();++i) {
            if(i%50000==0)std::cerr<<i<<" trials "<<trials<<" cache "<<cached
                <<" full "<<balanced.full+long_path.full<<" neg "<<balanced.negative+long_path.negative<<'\n';
            for(U j=g.nodes[i].start;j<g.nodes[i].stop;++j) {
                auto [x,y]=g.arcs[j];
                scan<false>(i,x,y,balanced);
                scan<true>(i,x,y,long_path);
                scan<true>(i,y,x,long_path);
            }
        }
        std::ofstream out(path);
        out<<"shape\twindows\tclass_survivors\thits\tfull\tactive\tall\tnegative\tzero\tstable_zero\tsample_zero\tvia_630\tvia_631plus\tpeak_excess\tsample_negative\n";
        auto emit=[&](const char* name,const Summary& r){
            out<<name<<'\t'<<r.windows<<'\t'<<r.survivors<<'\t'<<r.hits<<'\t'<<r.full
               <<'\t'<<r.active<<'\t'<<r.all<<'\t'<<r.negative<<'\t'<<r.zero<<'\t'<<r.stable<<'\t'<<r.literal
               <<'\t'<<r.up_one<<'\t'<<r.up_many<<'\t'<<r.up_peak<<'\t'<<r.strict<<'\n';
        };
        emit("balanced",balanced);
        emit("chain",long_path);
        check(bool(out.flush()),"could not write shape report");
        auto& q=long_path;
        std::cout<<"profile_vectors\tordered_pairs\twindows\torientations\tclass_survivors\tcached_entries\tfull_windows\tzero_bounds\tnegative_bounds\n"
                 <<profiles.size()<<'\t'<<records.size()<<'\t'<<trials<<'\t'<<8*trials<<'\t'<<balanced.survivors+q.survivors
                 <<'\t'<<cached<<'\t'<<balanced.full+q.full<<'\t'<<balanced.zero+q.zero<<'\t'<<balanced.negative+q.negative<<'\n';
        check(bool(std::cout.flush()),"could not write window totals");
    }

};
}
int main(int argc,char** argv)try{
    check(argc==1||argc==5,"expected [OBS RAW COUNT SHAPES]");
    setup(argc==1);
    if(argc==1)return 0;
    Observations obs(argv[1]);
    Graph g;
    vector<Response> profiles;
    g.read(argv[2],N{argv[3]},&obs,629,&profiles);
    Audit audit(g,obs,profiles,629);
    Sweep(audit).execute(argv[4]);
    return 0;
}catch(const std::exception& e){
    std::cerr<<"packed sweep: "<<e.what()<<'\n';return 1;
}
