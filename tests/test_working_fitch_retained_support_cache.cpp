#include "radius_spr_walk_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/radius_spr_walk.hpp>
#include <ogi_phylo/working_fitch_batch.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace rt=radius_test;namespace wt=radius_walk_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"retained support cache assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory=nullptr,const graph* source=nullptr){load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
  .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;}
fitch_options algorithm(uint64_t rows=0){fitch_options out{2,8,1000000};out.support_cache_rows=rows;return out;}
fc::model star(){fc::model m{};m.nodes=10;fc::add(m,0,1,0,-0.0f);for(unsigned i=0;i<8;++i){const auto n=2+i;m.name[n]=uint8_t('a'+i);m.state[n][0]=uint8_t(i/2);fc::add(m,1,n,i,float(n));}return m;}
fc::model nested(){fc::model m{};m.nodes=11;fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,1,4,2,4);fc::add(m,1,5,3,5);fc::add(m,1,10,4,10);
  fc::add(m,2,6,0,6);fc::add(m,2,7,1,7);fc::add(m,3,8,0,8);fc::add(m,3,9,1,9);constexpr uint64_t leaves[]{4,5,6,7,8,9,10};constexpr uint8_t states[]{0,0,0,3,1,2,3};
  for(unsigned i=0;i<7;++i){const auto n=leaves[i];m.name[n]=uint8_t('a'+i);m.state[n][0]=states[i];m.state[n][1]=1;m.state[n][2]=uint8_t(n==10);}return m;}
struct lane_owner{memory_budget work{8*mib},score{16*mib};working_tree tree{};};
struct bank{lane_owner owners[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_rank rank{};bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=&owners[i].tree,.working_memory=&owners[i].work,.memory=&owners[i].score};}};
void setup(radius_spr_walk_job& walk,radius_spr_ranked_packet_job& packet,working_tree& main,const graph& source,memory_budget& scratch,bank& b,
    radius_spr_candidate* pairs,radius_spr_walk_step* steps,unsigned workers,uint64_t count,uint64_t rows,bool condensed){
  walk.id=4;walk.working=&main;walk.memory=&scratch;walk.options=options(&scratch,&source);walk.algorithm=algorithm(rows);walk.operation={2,128,count,1979};
  walk.scoring=working_fitch_scoring::affected_ancestors;walk.main_history=radius_spr_walk_main_history::commits_only;walk.candidates=pairs;walk.candidate_capacity=5;walk.steps=steps;walk.step_capacity=size_t(count);
  auto& scan=packet.scan;scan.id=4;scan.source=&source;scan.logical_work=&main;scan.logical_score=6;scan.options=options(nullptr,&source);scan.algorithm=walk.algorithm;scan.operation={2,128,walk.scoring};
  scan.max_moves=1;scan.lanes=b.lanes;scan.lane_count=workers;scan.candidates=pairs;scan.candidate_capacity=5;scan.ranks=&b.rank;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;
  if(condensed)scan.source_policy=radius_spr_source_policy::identical_sibling_leaves;
}
void drained(const bank& b,unsigned workers){for(unsigned i=0;i<workers;++i)CHECK(!b.owners[i].tree.memory()&&!b.owners[i].work.current()&&!b.owners[i].score.current()&&!b.owners[i].score.scratch_current());}
bool fresh(const working_tree& main,const graph& source,graph& output,memory_budget& memory,uint64_t score,uint64_t ua){graph projection{};working_fitch_job fit{};
  fit.input=&main;fit.memory=&memory;fit.options=options(&memory,&source);fit.algorithm=algorithm();fit.mode=working_fitch_mode::compact_snapshot;fit.projection=&projection;fit.output=&output;
  return run_working_fitch(fit)&&fit.score==score&&fit.ua_score==ua;}
void condensed(){memory_budget output_memory[4]{memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib},memory_budget{16*mib}};graph output[4]{};rt::model expected{};error e{};
  {memory_budget source_memory{16*mib};graph source{};REQUIRE(fc::emit(star(),source,options(&source_memory),e)&&expected.initialize(source));
    constexpr uint64_t src[]{8,7,9,4},dst[]{7,9,4,5},chosen[]{26,30,42,11};for(unsigned i=0;i<4;++i){REQUIRE(expected.valid(src[i],dst[i]));const auto move=expected.apply(src[i],dst[i]);uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};
      REQUIRE(expected.score(score,ua,assigned));CHECK(score==(i==3?5u:6u)&&!ua&&move.new_parent==10+i&&move.suppressed==bool(i));}
    fitch_test::frozen frozen{source};uint64_t control_nodes{},control_edges{};
    for(unsigned mode=0;mode<4;++mode){const unsigned workers=mode==3?4:1;const uint64_t rows=mode>=2?1:0;memory_budget working{16*mib},scratch{16*mib},controller{16*mib};working_tree main{};
      REQUIRE(main.initialize(source,options(&working,&source),e,{8}));sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=512*mib},e));
      bank b{};radius_spr_candidate pairs[5]{};radius_spr_walk_step steps[4]{};radius_spr_walk_job walk{};radius_spr_ranked_packet_job packet{};setup(walk,packet,main,source,scratch,b,pairs,steps,workers,4,rows,true);
      radius_spr_walk_retained_packet_metrics report{};REQUIRE(mode?executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,radius_spr_walk_cache_policy::incremental,report,e):
        executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,report,e));const auto& r=walk.report;
      CHECK(walk.status==sampling_job_status::succeeded&&r.completed_steps==4&&r.accepted_steps==4&&r.score==5&&!r.ua_score&&r.rng_draws==4&&r.final_rng_state==6529864816666231793ULL&&
        r.pairs==184&&r.scored_pairs==178&&r.query_count==182&&main.node_slots()==14&&main.edge_slots()==24);
      uint64_t nodes{},edges{};for(unsigned i=0;i<4;++i){const auto& step=steps[i];CHECK(step.committed&&step.chosen_index==chosen[i]&&step.src==src[i]&&step.dst==dst[i]&&step.move.new_parent==10+i&&
          step.chosen_score==(i==3?5u:6u)&&!step.chosen_ua_score);nodes+=step.scan.index.node_site_cells;edges+=step.scan.index.edge_site_cells;}
      if(mode==1){control_nodes=nodes;control_edges=edges;}if(mode>=2)CHECK(nodes==control_nodes&&edges<control_edges);
      CHECK(report.cache_builds==(mode?1u:4u)&&report.cache_reuses==(mode?3u:0u)&&report.cache_promotions==(mode?3u:0u)&&report.promotions_completed==3&&report.promoted_lanes==3*workers);
      if(rows){const auto& p=report.cache_preparation;const auto& m=report.cache_maintenance;CHECK(p.support_cache_rows==1&&p.support_cache_bytes==40&&!p.support_cache_request_planned&&
          m.support_cache_old_mask_bytes&&m.support_cache_write_cells&&!m.support_cache_evicted_rows&&m.appended_rows==1&&m.reused_rows==2);}
      drained(b,workers);REQUIRE(fresh(main,source,output[mode],output_memory[mode],5,0));CHECK(rt::exact_output(source,expected,output[mode])&&frozen.unchanged(source));
    }
  }
  memory_budget scratch{16*mib};for(unsigned i=0;i<4;++i){uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};REQUIRE(expected.score(score,ua,assigned));CHECK(score==5&&!ua&&output[i].nodes.size()==11&&output[i].edges.size()==10&&output[i].mutations.size()==5&&
      fitch_test::payload(output[0],output[i])&&validate_semantics(output[i],options(&scratch,output+i),e)&&validate_semantics_dense(output[i],options(&scratch,output+i),e));uint64_t dense{};
    for(uint64_t n=0;n<expected.slots;++n)if(expected.nodes[n].active){CHECK(output[i].nodes[dense].source_id==int64_t(n));for(unsigned p=0;p<3;++p)CHECK(fitch_test::base(output[i],dense,int32_t(p+1))==assigned[n][p]);++dense;}}
}
void all_nodes(unsigned workers){memory_budget source_memory{16*mib},working{16*mib},scratch{16*mib},controller{16*mib};graph source{};working_tree main{};error e{};
  REQUIRE(fc::emit(star(),source,options(&source_memory),e)&&main.initialize(source,options(&working,&source),e,{4}));wt::model expected{};REQUIRE(expected.initialize(source));uint64_t rng=wt::keyed(1979,4);wt::step gold[2]{};
  for(auto& step:gold)REQUIRE(wt::scan(expected,2,128,rng,step,false)&&step.committed);uint64_t score{},ua{};int32_t assigned[wt::capacity][3]{};REQUIRE(expected.score(score,ua,assigned));fitch_test::frozen frozen{source};
  sampling_executor executor{};REQUIRE(executor.initialize(workers,{.memory=&controller,.workers=workers,.aggregate_owned_bytes=512*mib},e));bank b{};radius_spr_candidate pairs[5]{};radius_spr_walk_step steps[2]{};
  radius_spr_walk_job walk{};radius_spr_ranked_packet_job packet{};setup(walk,packet,main,source,scratch,b,pairs,steps,workers,2,1,false);radius_spr_walk_retained_packet_metrics report{};
  REQUIRE(executor.run_radius_spr_walk_retained_uniform_packets(walk,packet,radius_spr_walk_cache_policy::incremental,report,e));CHECK(walk.report.completed_steps==2&&walk.report.accepted_steps==2&&walk.report.score==score&&walk.report.ua_score==ua&&walk.report.final_rng_state==rng);
  for(unsigned i=0;i<2;++i){const auto& actual=steps[i];const auto& want=gold[i];const auto& pair=want.pairs[want.chosen];CHECK(actual.chosen_index==want.chosen&&actual.chosen_ordinal==want.ordinal&&actual.src==pair.src&&actual.dst==pair.dst&&
    actual.chosen_score==pair.score&&actual.chosen_ua_score==pair.ua&&actual.scan.pairs==want.count&&actual.scan.scored_pairs==want.scored&&actual.final_rng_state==want.final_rng);}
  const auto& p=report.cache_preparation;CHECK(report.cache_builds==1&&report.cache_reuses==1&&report.cache_promotions==1&&p.support_cache_request_planned&&p.support_cache_plan_pairs==5&&
    p.support_cache_plan_entries==10&&p.support_cache_plan_bytes==80&&p.support_cache_plan_ancestor_visits==10&&p.support_cache_plan_weight==40&&p.support_cache_rows==1&&p.support_cache_bytes==40);
  working_fitch_metrics full{};REQUIRE(score_working_tree(main,scratch,algorithm(),working_fitch_leaf_access::stream,full,e));CHECK(full.score==score&&full.ua_score==ua&&frozen.unchanged(source));drained(b,workers);
}
void nested_promotions(){memory_budget source_memory{16*mib},working{16*mib},full_memory{8*mib},cache[2]{memory_budget{8*mib},memory_budget{8*mib}};graph source{};working_tree tree{};error e{};
  REQUIRE(fc::emit(nested(),source,options(&source_memory),e)&&tree.initialize(source,options(&working,&source),e,{4}));rt::model model{};REQUIRE(model.initialize(source));fitch_test::frozen frozen{source};
  working_fitch_detail::scan_index control{cache[0],4},cached{cache[1],4};working_fitch_detail::scan_index* indices[]{&control,&cached};
  for(unsigned i=0;i<2;++i){working_fitch_index_metrics p{};REQUIRE(indices[i]->prepare(tree,algorithm(i),working_fitch_leaf_access::stream,p,e));CHECK(p.support_cache_rows==i&&p.support_cache_bytes==(i?104u:0u));}
  constexpr uint64_t src[]{6,9},dst[]{8,7};for(unsigned step=0;step<2;++step){auto expected=model;const auto recipe=expected.apply(src[step],dst[step]);uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};
    REQUIRE(expected.score(score,ua,assigned));CHECK(score==6&&ua==1&&recipe.suppressed&&recipe.new_parent==11+step);
    memory_budget rebuild_memory{8*mib};working_fitch_detail::scan_index rebuild{rebuild_memory};working_fitch_index_metrics rebuilt{};REQUIRE(rebuild.prepare(tree,algorithm(1),working_fitch_leaf_access::stream,rebuilt,e));
    spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(src[step],dst[step],move,token,e));working_fitch_metrics full{};REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));CHECK(full.score==score&&full.ua_score==ua);
    uint64_t rebuilt_score{},rebuilt_ua{};working_fitch_index_metrics query{};REQUIRE(rebuild.score_trial(tree,move,algorithm(1),query,rebuilt_score,rebuilt_ua,e));CHECK(rebuilt_score==score&&rebuilt_ua==ua);
    for(unsigned i=0;i<2;++i){uint64_t actual{},actual_ua{};working_fitch_index_metrics q{};REQUIRE(indices[i]->score_trial(tree,move,algorithm(i),q,actual,actual_ua,e));CHECK(actual==score&&actual_ua==ua);
      working_fitch_index_promotion_metrics promoted{};REQUIRE(indices[i]->promote_trial(tree,move,algorithm(i),score,ua,promoted,e));CHECK(promoted.reused_rows==1&&!promoted.appended_rows&&!promoted.support_cache_evicted_rows);
      if(i)CHECK(promoted.support_cache_old_mask_bytes&&promoted.support_cache_write_cells);else CHECK(!promoted.support_cache_old_mask_bytes&&!promoted.support_cache_write_cells);}
    REQUIRE(tree.commit_trial(token,e));model=expected;for(unsigned i=0;i<2;++i){working_fitch_index_metrics p{};REQUIRE(indices[i]->baseline(tree,algorithm(i),working_fitch_leaf_access::stream,p,e));CHECK(indices[i]->baseline_score()==6&&indices[i]->baseline_ua_score()==1&&p.support_cache_rows==i&&p.support_cache_bytes==(i?104u:0u));}
    CHECK(frozen.unchanged(source));
  }
  // Query the promoted baseline once more; both original binary parents now
  // have reused rows, and the cached ancestor must contain the second masks.
  auto expected=model;expected.apply(6,9);uint64_t score{},ua{};int32_t assigned[rt::capacity][3]{};REQUIRE(expected.score(score,ua,assigned));spr_result move{};spr_trial_token token{};
  REQUIRE(tree.begin_trial(6,9,move,token,e));for(unsigned i=0;i<2;++i){uint64_t actual{},actual_ua{};working_fitch_index_metrics q{};REQUIRE(indices[i]->score_trial(tree,move,algorithm(i),q,actual,actual_ua,e));CHECK(actual==score&&actual_ua==ua);}
  REQUIRE(tree.rollback_scratch_trial(token,e));control.release();cached.release();CHECK(!cache[0].current()&&!cache[1].current()&&frozen.unchanged(source));
}
// Cached clade2 falls below the admission degree while cached root1 survives
// in physical plane1. The alternatives distinguish degree priority from ID ties.
fc::model refill_fixture(bool larger){fc::model m{};m.state[0][2]=3;fc::add(m,0,1,0,-0.0f);unsigned leaf=6;
  const unsigned degrees[]{4,larger?5u:6u,6,2};
  for(unsigned c=0;c<4;++c){fc::add(m,1,2+c,c,float(2+c));for(unsigned i=0;i<degrees[c];++i,++leaf){
      m.name[leaf]=uint8_t('a'+leaf-6);m.state[leaf][0]=uint8_t(leaf%4);m.state[leaf][1]=1;m.state[leaf][2]=2;fc::add(m,2+c,leaf,i,float(leaf));}}
  m.nodes=leaf;return m;}
void future_queries(const graph& source,working_tree& tree,const rt::model& model,const fitch_test::frozen& frozen,
    working_fitch_detail::scan_index& index,working_fitch_detail::scan_index::query_lane& lane,
    uint64_t payload,uint64_t chosen_id,uint64_t alternate_id){memory_budget full_memory{8*mib},rebuilt_memory{8*mib},alternate_memory{8*mib};error e{};
  const auto a=algorithm(2);const uint64_t wanted[]{1,chosen_id},other[]{1,alternate_id};
  working_fitch_detail::support_row_plan chosen{wanted,2},rejected{other,2};
  working_fitch_detail::scan_index rebuilt{rebuilt_memory},alternate{alternate_memory};working_fitch_index_metrics rp{},ap{};
  REQUIRE(rebuilt.prepare(tree,a,working_fitch_leaf_access::stream,rp,e,&chosen)&&alternate.prepare(tree,a,working_fitch_leaf_access::stream,ap,e,&rejected));
  uint64_t queries{};bool distinguish{};
  for(uint64_t src=0;src<model.slots;++src)for(uint64_t dst=0;dst<model.slots;++dst)if(model.valid(src,dst)){
    auto expected=model;expected.apply(src,dst);int32_t assigned[rt::capacity][3]{};uint64_t score{},ua{};REQUIRE(expected.score(score,ua,assigned));
    spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(src,dst,move,token,e));working_fitch_metrics full{};
    REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));
    uint64_t actual{},actual_ua{},fresh_score{},fresh_ua{},alternate_score{},alternate_ua{};working_fitch_index_metrics q{},r{},s{};
    REQUIRE(lane.score_trial(tree,move,a,q,actual,actual_ua,e)&&rebuilt.score_trial(tree,move,a,r,fresh_score,fresh_ua,e)&&
      alternate.score_trial(tree,move,a,s,alternate_score,alternate_ua,e));
    CHECK(actual==score&&actual_ua==ua&&fresh_score==score&&fresh_ua==ua&&alternate_score==score&&alternate_ua==ua&&full.score==score&&full.ua_score==ua);
    CHECK(q.edge_site_cells==r.edge_site_cells&&q.support_cache_query_cells==r.support_cache_query_cells&&q.support_cache_delta_cells==r.support_cache_delta_cells);
    distinguish|=q.edge_site_cells!=s.edge_site_cells||q.support_cache_query_cells!=s.support_cache_query_cells;
    REQUIRE(tree.rollback_scratch_trial(token,e));++queries;CHECK(index.retained_payload_bytes()==payload&&frozen.unchanged(source));
  }
  CHECK(queries>200&&distinguish);rebuilt.release();alternate.release();
  CHECK(!rebuilt_memory.current()&&!alternate_memory.current()&&!full_memory.current());
}
void refilled_candidates(bool larger){memory_budget output_memory{16*mib};graph output{};rt::model model{};error e{};uint64_t final_score{},final_ua{};
  {memory_budget source_memory{16*mib},working{16*mib},full_memory{8*mib},retained{16*mib};graph source{};working_tree tree{};
    REQUIRE(fc::emit(refill_fixture(larger),source,options(&source_memory),e)&&model.initialize(source)&&tree.initialize(source,options(&working,&source),e,{5}));
    fitch_test::frozen frozen{source};working_fitch_detail::scan_index index{retained,5};working_fitch_detail::scan_index::query_lane lane{};
    const uint64_t initial_ids[]{2,1};working_fitch_detail::support_row_plan initial{initial_ids,2};working_fitch_index_metrics prepared{};const auto a=algorithm(2);
    REQUIRE(index.prepare(tree,a,working_fitch_leaf_access::stream,prepared,e,&initial)&&index.bind_lane(tree,retained,lane,e));
    CHECK(prepared.support_cache_rows==2&&prepared.support_cache_bytes==208&&prepared.support_cache_build_cells==6);
    const auto payload=index.retained_payload_bytes(),initial_nodes=source.nodes.size();
    // An unrelated binary suppression keeps both cached rows at degree4.
    // Their planes remain selected even with higher-degree uncached nodes.
    {auto expected=model;REQUIRE(expected.valid(initial_nodes-2,10));expected.apply(initial_nodes-2,10);
      int32_t assigned[rt::capacity][3]{};uint64_t score{},ua{};REQUIRE(expected.score(score,ua,assigned));
      spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(initial_nodes-2,10,move,token,e));uint64_t actual{},actual_ua{};working_fitch_index_metrics q{};
      REQUIRE(lane.score_trial(tree,move,a,q,actual,actual_ua,e));CHECK(actual==score&&actual_ua==ua);
      lane.retire_binding();working_fitch_index_promotion_metrics promoted{};REQUIRE(index.promote_trial(tree,move,a,score,ua,promoted,e,&lane)&&tree.commit_trial(token,e));model=expected;
      CHECK(!promoted.support_cache_evicted_rows&&!promoted.work.support_cache_build_cells&&index.retained_payload_bytes()==payload&&
        tree.node_at(2).child_count==4&&tree.node_at(1).child_count==4);
      REQUIRE(index.bind_lane(tree,retained,lane,e));const auto before=failures;
      future_queries(source,tree,model,frozen,index,lane,payload,2,larger?4:3);REQUIRE(failures==before);}
    const uint64_t moves[3][2]{{6,7},{8,9},{initial_nodes+1,10}};
    for(unsigned step=0;step<3;++step){auto expected=model;REQUIRE(expected.valid(moves[step][0],moves[step][1]));const auto recipe=expected.apply(moves[step][0],moves[step][1]);
      int32_t assigned[rt::capacity][3]{};uint64_t score{},ua{};REQUIRE(expected.score(score,ua,assigned));CHECK(ua>0&&recipe.suppressed==(step==2));
      spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(moves[step][0],moves[step][1],move,token,e));working_fitch_metrics full{};
      REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));uint64_t actual{},actual_ua{};working_fitch_index_metrics q{};
      REQUIRE(lane.score_trial(tree,move,a,q,actual,actual_ua,e));CHECK(actual==score&&actual_ua==ua&&full.score==score&&full.ua_score==ua);
      lane.retire_binding();const auto allocations=retained.allocation_count();working_fitch_index_promotion_metrics promoted{};
      REQUIRE(index.promote_trial(tree,move,a,score,ua,promoted,e,&lane)&&tree.commit_trial(token,e));model=expected;
      CHECK(index.retained_payload_bytes()==payload&&promoted.support_cache_evicted_rows==uint64_t(step==0));
      if(!step)CHECK(promoted.work.support_cache_build_cells==3&&promoted.support_cache_write_cells==9);
      else {CHECK(!promoted.work.support_cache_build_cells);if(step==1)CHECK(retained.allocation_count()==allocations);}
      working_fitch_index_metrics baseline{};REQUIRE(index.baseline(tree,a,working_fitch_leaf_access::stream,baseline,e)&&index.bind_lane(tree,retained,lane,e));
      CHECK(index.baseline_score()==score&&index.baseline_ua_score()==ua&&baseline.support_cache_rows==2&&baseline.support_cache_bytes==208&&frozen.unchanged(source));
      const auto before=failures;
      future_queries(source,tree,model,frozen,index,lane,payload,larger?4:3,larger?3:4);REQUIRE(failures==before);
    }
    lane={};index.release();CHECK(!retained.current());
    int32_t assigned[rt::capacity][3]{};REQUIRE(model.score(final_score,final_ua,assigned)&&fresh(tree,source,output,output_memory,final_score,final_ua));
    CHECK(final_ua>0&&rt::exact_output(source,model,output)&&frozen.unchanged(source));
  }
  memory_budget scratch{16*mib};CHECK(validate_semantics(output,options(&scratch,&output),e)&&validate_semantics_dense(output,options(&scratch,&output),e));
  int32_t assigned[rt::capacity][3]{};uint64_t score{},ua{},dense{};REQUIRE(model.score(score,ua,assigned));CHECK(score==final_score&&ua==final_ua);
  for(uint64_t n=0;n<model.slots;++n)if(model.nodes[n].active){CHECK(output.nodes[dense].source_id==int64_t(n));for(unsigned p=0;p<3;++p)CHECK(fitch_test::base(output,dense,int32_t(p+1))==assigned[n][p]);++dense;}
}
} // namespace
int main(){condensed();all_nodes(1);all_nodes(4);nested_promotions();refilled_candidates(false);refilled_candidates(true);if(!failures)puts("retained support caches preserve exact repeated-row promotion, dirty-child masks, initial request plans and source-free owned endpoints");return failures?1:0;}
