// Preprice interactions at the proposed intermediate clade. The counts
// rank options. Only the subsequent full native chart proves a price.
#include "b22_enrich_targets.hpp"
namespace {
struct Receiver {
    Basis& b;
    const Graph& g;
    struct Offer {
        Mask middle;
        U row{},span{},charge{};
        std::array<Wide,4> score{};
    };
    vector<Offer> offers;
    using Index=vector<U>;
    std::array<Index,4> order;
    U groups{},virgin{};
    static Wide encode(const N& n) {
        long exponent{};
        const auto m=mpz_get_d_2exp(&exponent,n.get_mpz_t());
        check(n>0&&exponent>0&&exponent<4096,"bad route mass");
        return (Wide(exponent)<<52)|Wide(m*(Wide(1)<<52));
    }
    void prepare() {
        offers.reserve(b.bank.size());
        for(U j=0;j<b.bank.size();++j) {
            const auto& t=b.bank[j].t;
            U span{};
            U fresh=b.charge(t,span);
            if(!fresh)continue;
            offers.push_back({unite(b.s.label(t.x),b.s.label(t.z)),j,span,fresh});
        }
        std::sort(offers.begin(),offers.end(),[](auto& a,auto& b){
            return a.middle==b.middle?a.row<b.row:a.middle<b.middle;
        });
        U n=id(offers.size());
        for(U a=0;a<n;) {
            U end=a+1;
            while(end<n&&offers[end].middle==offers[a].middle)++end;
            ++groups;
            U span=offers[a].span;
            N I,O;
            if(span==none)++virgin;
            else for(U j=g.spans[span].first;j<g.spans[span].end;++j) {
                I+=g.nodes[j].inside;
                O+=g.nodes[j].outside;
            }
            // At a fixed middle mask, the lesser lower operand identifies
            // the entire lower production. The upper sibling determines
            // the enclosing parent. Treat repeated sightings once.
            std::map<U,N> observedL,observedU;
            N nextI,nextO;
            const auto& v=g.nodes;
            for(U j=a;j<end;++j) {
                auto& q=offers[j];
                auto& r=b.bank[q.row];
                auto& t=r.t;
                if(q.charge&1) {
                    N m=v[t.x].inside*v[t.z].inside;
                    auto& high=observedL[r.key[0]];
                    if(m>high){nextI+=m-high;high=m;}
                }
                if(q.charge&2) {
                    N m=v[t.p].outside*v[t.y].inside;
                    auto& high=observedU[r.key[2]];
                    if(m>high){nextO+=m-high;high=m;}
                }
            }
            for(U j=a;j<end;++j) {
                auto& q=offers[j];auto& r=b.bank[q.row];auto& t=r.t;
                N L=v[t.x].inside*v[t.z].inside;
                N Ux=v[t.p].outside*v[t.y].inside;
                N base=L*Ux;
                N historic=base,other=0;
                if(q.charge&1) {
                    historic+=L*O;
                    other+=L*(nextO-((q.charge&2)?observedU[r.key[2]]:N(0)));
                }
                if(q.charge&2) {
                    historic+=Ux*I;
                    other+=Ux*(nextI-((q.charge&1)?observedL[r.key[0]]:N(0)));
                }
                check(other>=0,"negative new route count");
                q.score={encode(base),encode(historic),encode(historic+other),encode(16*historic+other)};
                for(auto& sequence:order)sequence.push_back(j);
            }
            a=end;
        }
    }
    void select(U cap,U extra) {
        std::ofstream counts(b.folder+"ranks.tsv"),links(b.folder+"purchases.tsv");
        counts<<"arm\teligible\tmiddles\tnew_middles\tone\ttwo\tnew_middle\tcomplements\n";
        links<<"arm\tprobe\tcharge\tnew_middle\tlocal\thistory\tforecast\tshrunk\n";
        std::set<Rule> pooled;
        vector<Rule> f;
        const string names="LRJD";
        const auto output=[&](U arm,U limit,std::ofstream& stream,auto& seen){
            U sizes[2]{},missing{},positive{};
            auto submit=[&](U j) {
                auto& q=offers[j];auto& record=b.bank[q.row];
                U index=q.charge==3;
                if(arm<4&&sizes[index]>=limit)return;
                f.clear();b.append(f,record.t,q.charge);
                for(auto& r:f)if(seen.contains(r))return;
                for(auto& r:f){r.print(stream);seen.insert(r);pooled.insert(r);}
                ++sizes[index];
                missing+=q.span==none;
                positive+=q.score[2]>q.score[1];
                if(arm<4) {
                    links<<names[arm]<<'\t'<<record.probe<<'\t'<<q.charge<<'\t'<<(q.span==none);
                    for(auto n:q.score)links<<'\t'<<n;
                    links<<'\n';
                }
            };
            for(U j=0;j<offers.size();++j) {
                if(arm<4) {
                    submit(order[arm][j]);
                    if(sizes[0]==limit&&sizes[1]==limit)break;
                } else {
                    for(auto k : {1,2})if(sizes[0]+sizes[1]<limit)submit(order[k][j]);
                    if(sizes[0]+sizes[1]>=limit)break;
                }
            }
            if(arm<4)check(sizes[0]==limit&&sizes[1]==limit,"unmatched quota");
            counts<<(arm<4?names[arm]:'E')<<'\t'<<offers.size()<<'\t'<<groups<<'\t'<<virgin
                  <<'\t'<<sizes[0]<<'\t'<<sizes[1]<<'\t'<<missing<<'\t'<<positive<<'\n'<<std::flush;
            check(bool(stream.flush()),"selection");
        };
        for(U arm=0;arm<4;++arm) {
            std::sort(order[arm].begin(),order[arm].end(),[&](U i,U j){
                auto& a=offers[i];auto& z=offers[j];
                if(a.score[arm]!=z.score[arm])return a.score[arm]>z.score[arm];
                return b.bank[a.row].probe<b.bank[z.row].probe;
            });
            std::ofstream file(b.folder+names[arm]+".tsv");
            file<<"parent\tleft\tright\n";
            std::set<Rule> used;
            output(arm,cap,file,used);
        }
        std::ofstream more(b.folder+"E.tsv");
        more<<"parent\tleft\tright\n";
        output(4,extra,more,pooled);
        check(counts.flush()&&links.flush(),"purchase receipts");
    }
};
}
int main(int argc,char** argv) try {
    check(argc==9,"OBS GRAMMAR COUNT A20/ A21/ OUTPUT/ LIMIT EXTRA");
    Observations obs(argv[1]);
    History h(obs,argv[2],argv[3]);
    Basis b(h,argv[4],argv[5],argv[6]);
    Receiver r{b,h.g};
    r.prepare();
    r.select(std::stoul(argv[7]),std::stoul(argv[8]));
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
