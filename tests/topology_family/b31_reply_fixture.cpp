// Verify the projected integer example with the same guarded query as deployment.
#define main archived_b25_enrichment
#include "b25_enrich_audit.cpp"
#undef main
#include "b29_reply_flow.hpp"
#include "b29_reply_menus.hpp"
#include "b29_reply_prices.hpp"
#include "b30_reply_markets.hpp"
#include "b30_reply_engine.hpp"
#include "b31_reply_menus.hpp"
#include "b31_reply_policy.hpp"

// The one-state projection independently enumerated in b31_reply_fixture.py.
// The three lower terms have masses 5,2,1 before the grant and 5,2,4
// afterwards. The three upper terms all have weight one.
static void obstruction31(){
    Graph g;
    g.spans.resize(1);
    g.spans.front().first=0;g.spans.front().end=1;
    Market m(Live,0,g);
    m.initialize({Pair{1,4},Pair{2,5},Pair{3,6}});
    for(U i=0;i<6;++i)m.slots[i].terms.push_back({i<3?i+1:4,4,0,i+1});
    Markets list{m};
    Epoch before;
    before.owned.assign(8,0);before.active.assign(8,0);
    before.count.in={1,5,2,1,1};
    before.count.out={1,1,1,1,1};
    before.count.total=15;
    auto after=before;
    after.active[7]=after.owned[7]=1;
    after.count.in[3]=4;after.count.total=18;
    Charges charge{};
    Reuse decision{};
    auto a=evaluate(list,before,charge,decision),b=evaluate(list,after,charge,decision);
    auto& p=a.actions.at(0)->trials.at(0);
    auto& q=b.actions.at(0)->trials.at(0);
    check(p.lead[0]==0&&p.lead[1]==1&&q.lead[0]==0&&q.lead[1]==1,"fixture leads");
    check(p.winners==vector<std::pair<U,U>>{{0,4}}&&
          q.winners==vector<std::pair<U,U>>{{0,8},{1,8}},"fixture optimum");
    check(joint(m,a.values[0],0,4)==23&&joint(m,b.values[0],0,4)==23&&
          joint(m,b.values[0],0,8)==29,"fixture prices");
    Book31 old;
    old.values.push_back(std::make_shared<Table>(a.values[0]));
    old.actions=a.actions;old.order=a.order;old.reserved=a.reserved;
    Bill31 effort;
    auto guarded=query31<Guard31>(list,after,before,old,effort);
    check(!effort.unchanged&&effort.probes,"unpaid fixture guard");
    guarded.compare(b);
}

int main()try{
    obstruction31();
    std::cout<<"The unpaid fixture retained both new winners."<<std::endl;
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
