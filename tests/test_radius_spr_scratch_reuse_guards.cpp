#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <string.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"scratch SPR guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
load_options options(memory_budget* m=nullptr,storage_backend backend=storage_backend::chain){return {.memory=m,.storage=backend,.workers=1,.max_nodes=64,.max_edges=256};}
fc::model source(){fc::model m{};m.nodes=10;constexpr uint64_t parent[]{0,1,1,1,2,2,3,3,3};constexpr uint8_t state[]{0,0,1,2,3,1,0,2,3,0};uint64_t clade[10]{};
  for(unsigned n=0;n<10;++n){m.state[n][0]=state[n];if(n>=4)m.name[n]=uint8_t('a'+n-4);if(n)fc::add(m,parent[n-1],n,clade[parent[n-1]]++,n<=2?-0.0f:float(n+3));}return m;}
template<size_t N,size_t E>struct baseline{spr_node nodes[N]{};spr_edge edges[E]{};const spr_node* np[N]{};const spr_edge* ep[E]{};uint64_t n{},e{},root{},live_n{},live_e{};
  explicit baseline(const working_tree& w):n(w.node_slots()),e(w.edge_slots()),root(w.tree_root()),live_n(w.live_node_count()),live_e(w.live_edge_count()){CHECK(n<=N&&e<=E);for(uint64_t i=0;i<n&&i<N;++i){np[i]=&w.node_at(i);memcpy(nodes+i,np[i],sizeof(spr_node));}for(uint64_t i=0;i<e&&i<E;++i){ep[i]=&w.edge_at(i);memcpy(edges+i,ep[i],sizeof(spr_edge));}}
  bool matches(const working_tree& w,bool exact=true)const{if(n>N||e>E||w.tree_root()!=root||w.live_node_count()!=live_n||w.live_edge_count()!=live_e||w.node_slots()<n||w.edge_slots()<e||(exact&&(w.node_slots()!=n||w.edge_slots()!=e)))return false;
    for(uint64_t i=0;i<n;++i)if(&w.node_at(i)!=np[i]||memcmp(nodes+i,np[i],sizeof(spr_node)))return false;for(uint64_t i=0;i<e;++i)if(&w.edge_at(i)!=ep[i]||memcmp(edges+i,ep[i],sizeof(spr_edge)))return false;
    for(uint64_t i=n;i<w.node_slots();++i)if(w.node_at(i).active)return false;for(uint64_t i=e;i<w.edge_slots();++i)if(w.edge_at(i).active)return false;return true;}
};
void tokens(storage_backend backend){memory_budget src{16*mib},memory{16*mib},other_memory{16*mib};graph g{};error e{};REQUIRE(fc::emit(source(),g,options(&src,backend),e));fitch_test::frozen frozen{g};
  {working_tree w{},other{};REQUIRE(w.initialize(g,options(&memory,backend),e,{4})&&other.initialize(g,options(&other_memory,backend),e,{4}));baseline<16,24> original{w};spr_result first{},second{},foreign_move{};spr_trial_token a{},b{},foreign{};
    REQUIRE(w.begin_trial(5,7,first,a,e));CHECK(first.new_parent==10&&first.new_count==4&&w.node_at(10).genome.id==g.nodes[3].genome.id);const auto stale=a;REQUIRE(w.rollback_scratch_trial(a,e));CHECK(original.matches(w)&&!w.trial_pending());
    REQUIRE(w.begin_trial(5,7,second,b,e)&&other.begin_trial(5,7,foreign_move,foreign,e));CHECK(second.new_parent==first.new_parent&&!memcmp(first.new_edges,second.new_edges,sizeof(first.new_edges))&&memcmp(&a,&b,sizeof a));baseline<16,24> pending{w};const saved metrics{w.metrics};
    CHECK(!w.rollback_scratch_trial(stale,e)&&!w.commit_trial(stale,e)&&!w.rollback_trial(stale,e)&&!w.rollback_scratch_trial(foreign,e)&&pending.matches(w)&&metrics.matches(w.metrics)&&w.trial_pending());
    REQUIRE(w.rollback_scratch_trial(b,e)&&other.rollback_trial(foreign,e));CHECK(original.matches(w)&&!w.trial_pending());const saved resolved{w.metrics};CHECK(!w.rollback_scratch_trial(b,e)&&resolved.matches(w.metrics));
    // Ordinary rollback still retains append-only IDs after explicit scratch reuse.
    REQUIRE(w.begin_trial(5,7,first,a,e)&&w.rollback_trial(a,e));CHECK(first.new_parent==10&&w.node_slots()==11&&w.edge_slots()==13&&original.matches(w,false));
    REQUIRE(w.begin_trial(5,7,second,b,e)&&w.rollback_trial(b,e));CHECK(second.new_parent==11&&w.node_slots()==12&&w.edge_slots()==17&&original.matches(w,false)&&w.validate(e)&&frozen.unchanged(g));
  }CHECK(!memory.current()&&!other_memory.current());}
void boundary(storage_backend backend,bool fail){memory_budget src{16*mib},memory{16*mib};graph g{};error e{};REQUIRE(fc::emit(source(),g,options(&src,backend),e));
  {working_tree w{};REQUIRE(w.initialize(g,options(&memory,backend),e,{300}));spr_result move{};spr_trial_token token{};
    // 9+253*4=1021 edge slots. Four new edges cross the real 1024-entry chunk.
    for(unsigned i=0;i<253;++i)REQUIRE(w.begin_trial(5,7,move,token,e)&&w.rollback_trial(token,e));CHECK(w.node_slots()==263&&w.edge_slots()==1021);baseline<300,1030> original{w};
    if(fail){const auto old=token;const saved unchanged{token};const auto headroom=memory.limit()-memory.current();REQUIRE(memory.charge(headroom,e));move={.src=777,.dst=888};
      CHECK(!w.begin_trial(5,7,move,token,e)&&e.code==errc::resource_limit&&move.src==777&&move.dst==888&&unchanged.matches(token)&&!w.trial_pending()&&w.node_slots()==264&&w.edge_slots()==1024&&original.matches(w,false));
      CHECK(!w.rollback_scratch_trial(old,e)&&w.node_slots()==264&&w.edge_slots()==1024);memory.uncharge(headroom);REQUIRE(w.validate(e));
      REQUIRE(w.begin_trial(5,7,move,token,e));CHECK(move.new_parent==264&&move.new_edges[0]==1024);REQUIRE(w.rollback_scratch_trial(token,e));CHECK(w.node_slots()==264&&w.edge_slots()==1024&&original.matches(w,false)&&w.metrics.budget_failures==1&&w.validate(e));
    }else{REQUIRE(w.begin_trial(5,7,move,token,e));CHECK(move.new_parent==263&&move.new_edges[3]==1024);const auto* transient=&w.edge_at(1024);const auto stale=token;REQUIRE(w.rollback_scratch_trial(token,e));CHECK(original.matches(w)&&w.validate(e));
      const auto current=memory.current(),allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes();REQUIRE(w.begin_trial(5,7,move,token,e));CHECK(move.new_parent==263&&move.new_edges[3]==1024&& &w.edge_at(1024)==transient&&memcmp(&stale,&token,sizeof token));
      REQUIRE(w.rollback_scratch_trial(token,e));CHECK(original.matches(w)&&memory.current()==current&&memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies&&!w.trial_pending()&&w.validate(e));}
  }CHECK(!memory.current());}
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{8*mib},memory_budget{1},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[9]{};radius_spr_rank ranks[3]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[8].src=917;ranks[2].src=918;}
  radius_spr_parallel_job job(const graph& g){radius_spr_parallel_job p{};CHECK(p.trial_history==spr_trial_history::retain_history&&p.report.trial_history==spr_trial_history::retain_history);p.id=91;p.source=&g;p.options=options();p.algorithm={2,8,1000000};p.operation={2,8};p.max_moves=2;p.lanes=lanes;p.lane_count=4;p.candidates=candidates;p.candidate_capacity=9;p.ranks=ranks;p.rank_capacity=3;p.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void parallel_failure(){memory_budget src{16*mib},controller{16*mib};graph g{};error e{};REQUIRE(radius_test::fixture(g,options(&src),e));fitch_test::frozen frozen{g};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&controller,.workers=4,.aggregate_owned_bytes=128*mib},e));
    {bank b{};auto p=b.job(g);p.trial_history=spr_trial_history(255);sampling_spr_batch_metrics batch{};batch.submitted=77;const saved old_p{p};const saved old_batch{batch};const saved candidates{b.candidates};const saved ranks{b.ranks};const saved lanes{b.lanes};const auto allocations=controller.allocation_count();
      CHECK(!executor.run_radius_spr_parallel(p,batch,e)&&e.code==errc::invalid_graph&&old_p.matches(p)&&old_batch.matches(batch)&&candidates.matches(b.candidates)&&ranks.matches(b.ranks)&&lanes.matches(b.lanes)&&controller.allocation_count()==allocations&&frozen.unchanged(g));}
    {bank b{};auto p=b.job(g);sampling_spr_batch_metrics batch{};CHECK(!executor.run_radius_spr_parallel(p,batch,e)&&e.code==errc::resource_limit&&p.report.trial_history==spr_trial_history::reuse_scratch&&p.report.journal_complete&&!p.report.scan.complete&&!p.report.scan.ranked_moves&&batch.submitted==4&&batch.failed==1&&batch.succeeded==3&&
        b.candidates[2].attempted&&b.candidates[2].valid&&!b.candidates[2].scored&&b.candidates[2].problem==errc::resource_limit&&b.candidates[2].node_slots==6&&b.candidates[2].edge_slots==5&&b.candidates[8].src==917&&b.ranks[2].src==918&&frozen.unchanged(g));
      for(unsigned i=0;i<4;++i){CHECK(b.lanes[i].initialized&&b.trees[i].metrics.planned_additional_node_slots==1&&b.trees[i].node_slots()==6&&b.trees[i].edge_slots()==5&&b.trees[i].live_node_count()==6&&b.trees[i].live_edge_count()==5&&!b.trees[i].trial_pending()&&!b.trees[i].metrics.trial_committed&&
          b.trees[i].metrics.trial_started==b.trees[i].metrics.trial_rolled_back&&!b.score[i].current()&&!b.score[i].scratch_current());}
      CHECK(b.trees[1].metrics.trial_started==1&&b.trees[1].metrics.trial_rolled_back==1);}
  }CHECK(!controller.current());}
} // namespace
int main(){constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};for(auto backend:backends){tokens(backend);boundary(backend,false);boundary(backend,true);}parallel_failure();if(!failures)puts("scratch SPR token/storage/failure guards pass");return failures?1:0;}
