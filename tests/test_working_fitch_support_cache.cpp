#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include "../src/working_fitch_internal.hpp"
#include <stdio.h>

using namespace ogi_phylo;
namespace fc=final_context_test;
namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"support cache assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget* memory,const graph* source=nullptr){
  load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
    .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};
  if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;
}
fitch_options algorithm(uint64_t rows=0){fitch_options out{2,8,1000000};if(rows)out.support_cache_rows=rows;return out;}
fc::model star(){fc::model out{};out.nodes=10;fc::add(out,0,1,0,-0.0f);
  for(unsigned i=0;i<8;++i){const auto n=2+i;out.name[n]=uint8_t('a'+i);out.state[n][0]=uint8_t(i/2);out.state[n][1]=1;out.state[n][2]=uint8_t(i==7);
    fc::add(out,1,n,i,float(n));}return out;
}
fc::model nested(){fc::model out{};out.nodes=11;fc::add(out,0,1,0,-0.0f);fc::add(out,1,2,0,2);fc::add(out,1,3,1,3);
  fc::add(out,1,4,2,4);fc::add(out,1,5,3,5);fc::add(out,1,10,4,10);fc::add(out,2,6,0,6);fc::add(out,2,7,1,7);fc::add(out,3,8,0,8);fc::add(out,3,9,1,9);
  constexpr uint64_t leaves[]{4,5,6,7,8,9,10};constexpr uint8_t states[]{0,0,0,3,1,2,3};
  for(unsigned i=0;i<7;++i){const auto n=leaves[i];out.name[n]=uint8_t('a'+i);out.state[n][0]=states[i];out.state[n][1]=1;out.state[n][2]=uint8_t(n==10);}return out;
}
struct indexed {
  memory_budget retained{8*mib},scratch{8*mib};
  working_fitch_detail::scan_index index{retained};working_fitch_detail::scan_index::query_lane lane{};
  working_fitch_index_metrics prepared{},queries{};
  void release(){lane={};index.release();}
};
bool restored(const working_tree& tree,const rt::model& expected){
  if(!tree.usable()||tree.trial_pending()||tree.root()!=expected.root||tree.node_slots()!=expected.slots||tree.edge_slots()!=expected.edge_slots||
      tree.live_node_count()!=expected.count||tree.live_edge_count()+1!=expected.count)return false;
  for(uint64_t n=0;n<expected.slots;++n){const auto& a=tree.node_at(n);const auto& b=expected.nodes[n];if(a.active!=b.active)return false;if(!a.active)continue;
    if(a.kind!=b.kind||a.child_count!=b.degree||(n!=expected.root&&a.parent_edge!=b.incoming))return false;
    auto edge=a.first_child;for(uint64_t c=0;c<b.degree;++c){if(edge==spr_no_id||tree.edge_at(edge).child!=b.children[c])return false;edge=tree.edge_at(edge).next;}if(edge!=spr_no_id)return false;
  }
  for(uint64_t e=0;e<expected.edge_slots;++e){const auto& a=tree.edge_at(e);const auto& b=expected.edges[e];
    if(a.active!=b.active||(a.active&&(a.parent!=b.parent||a.child!=b.child||memcmp(&a.weight,&b.weight,4))))return false;
  }return true;
}
void dimensions(const indexed& owner,bool cached){const auto& p=owner.prepared;
  CHECK(p.prepared&&p.active_nodes==10&&p.active_sites==3&&p.mask_cells==30&&p.mask_bytes>=30&&
    p.baseline_node_site_cells==30&&p.baseline_edge_site_cells==27&&p.support_cache_rows==uint64_t(cached)&&
    p.support_cache_build_cells==(cached?3u:0u)&&p.support_cache_bytes==(cached?104u:0u));
  CHECK(p.workspace_bytes>=owner.index.retained_payload_bytes());
}
void literals(const rt::model& model,const rt::pair* pairs,size_t count){
  uint64_t score{},ua{},strict{},ties{},ua_changed{};int32_t assigned[rt::capacity][3]{};
  REQUIRE(model.score(score,ua,assigned));CHECK(score==8&&ua==1&&count==56);
  bool improving{},ambiguous{},boundary{};
  for(size_t i=0;i<count;++i){const auto& pair=pairs[i];CHECK(pair.valid&&pair.lca==1);strict+=pair.score<8;ties+=pair.score==8;ua_changed+=pair.ua==2;
    if(pair.src==4&&pair.dst==5){improving=true;CHECK(pair.score==7&&pair.ua==1);}
    if(pair.src==2&&pair.dst==4){ambiguous=true;CHECK(pair.score==8&&pair.ua==1);}
    if(pair.src==2&&pair.dst==3){boundary=true;CHECK(pair.score==8&&pair.ua==2);}
  }
  CHECK(improving&&ambiguous&&boundary&&strict==6&&ties==50&&ua_changed==2);
}
void high_degree(){memory_budget source_memory{16*mib},working{16*mib},full_memory{8*mib};graph source{};working_tree tree{};error e{};
  REQUIRE(fc::emit(star(),source,options(&source_memory),e)&&tree.initialize(source,options(&working,&source),e,{1}));
  rt::model model{};rt::pair pairs[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(source)&&model.enumerate(2,pairs,count));literals(model,pairs,count);
  fitch_test::frozen frozen{source};indexed indices[3]{};constexpr uint64_t rows[]{0,1,16};
  for(unsigned i=0;i<3;++i){auto& owner=indices[i];REQUIRE(owner.index.prepare(tree,algorithm(rows[i]),working_fitch_leaf_access::stream,owner.prepared,e)&&
      owner.index.bind_lane(tree,owner.scratch,owner.lane,e));dimensions(owner,i!=0);CHECK(owner.index.baseline_score()==8&&owner.index.baseline_ua_score()==1);}
  const auto payload=indices[0].index.retained_payload_bytes();CHECK(indices[1].index.retained_payload_bytes()==payload+104&&indices[2].index.retained_payload_bytes()==payload+104);
  const uint64_t currents[]{indices[0].retained.current(),indices[1].retained.current(),indices[2].retained.current()};
  for(size_t candidate=0;candidate<count;++candidate){const auto& expected=pairs[candidate];spr_result move{};spr_trial_token token{};
    REQUIRE(tree.begin_trial(expected.src,expected.dst,move,token,e));CHECK(!move.suppressed&&move.new_parent==10);
    working_fitch_metrics full{};REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));
    CHECK(full.score==expected.score&&full.ua_score==expected.ua&&full.active_sites==3&&!full_memory.current()&&!full_memory.scratch_current());
    for(unsigned i=0;i<3;++i){auto& owner=indices[i];const auto before=owner.queries;uint64_t score{},ua{};
      REQUIRE(owner.lane.score_trial(tree,move,algorithm(rows[i]),owner.queries,score,ua,e));CHECK(score==expected.score&&ua==expected.ua);
      const auto& observed=owner.queries;
      CHECK(observed.query_attempts==before.query_attempts+1&&observed.queries==before.queries+1&&observed.affected_nodes==before.affected_nodes+3&&
        observed.node_site_cells==before.node_site_cells+9&&observed.edge_site_cells==before.edge_site_cells+(i?18u:30u)&&
        observed.support_cache_query_cells==before.support_cache_query_cells+(i?3u:0u)&&observed.support_cache_delta_cells==before.support_cache_delta_cells+(i?9u:0u)&&
        owner.retained.current()==currents[i]);
    }
    REQUIRE(tree.rollback_scratch_trial(token,e));CHECK(restored(tree,model)&&frozen.unchanged(source));
  }
  const auto& control=indices[0].queries;const auto& cached=indices[1].queries;const auto& maximum=indices[2].queries;
  // Each pending star has seven parent children, two graft children and one
  // UA child. The cache reads only two removed masks and one added mask at
  // the seven-child parent; all three sites still compute the same DP rows.
  CHECK(control.queries==56&&control.node_site_cells==504&&control.edge_site_cells==1680&&cached.node_site_cells==control.node_site_cells&&
    cached.edge_site_cells==1008&&cached.support_cache_query_cells==168&&cached.support_cache_delta_cells==504&&
    maximum.node_site_cells==cached.node_site_cells&&maximum.edge_site_cells==cached.edge_site_cells&&
    maximum.support_cache_query_cells==cached.support_cache_query_cells&&maximum.support_cache_delta_cells==cached.support_cache_delta_cells);
  CHECK(tree.metrics.trial_started==56&&tree.metrics.trial_rolled_back==56&&!tree.metrics.trial_committed&&frozen.unchanged(source));
  printf("support_cache rows=1 payload=104 queries=56 edge_site_control=%llu edge_site_cached=%llu node_site_cells=%llu cached_support_cells=%llu delta_mask_cells=%llu\n",
    (unsigned long long)control.edge_site_cells,(unsigned long long)cached.edge_site_cells,(unsigned long long)cached.node_site_cells,
    (unsigned long long)cached.support_cache_query_cells,(unsigned long long)cached.support_cache_delta_cells);
  for(auto& owner:indices){owner.release();CHECK(!owner.retained.current()&&!owner.retained.scratch_current()&&!owner.scratch.current()&&!owner.scratch.scratch_current());}
}
void surviving_dirty_child(){memory_budget source_memory{16*mib},working{16*mib},full_memory{8*mib};graph source{};working_tree tree{};error e{};
  REQUIRE(fc::emit(nested(),source,options(&source_memory),e)&&tree.initialize(source,options(&working,&source),e,{1}));rt::model model{};
  REQUIRE(model.initialize(source));uint64_t baseline{},baseline_ua{},expected{},expected_ua{};int32_t before[rt::capacity][3]{},after[rt::capacity][3]{};
  REQUIRE(model.score(baseline,baseline_ua,before));auto changed=model;const auto recipe=changed.apply(6,8);REQUIRE(changed.score(expected,expected_ua,after));
  CHECK(baseline==6&&baseline_ua==1&&expected==6&&expected_ua==1&&recipe.suppressed&&recipe.old_parent==2&&recipe.bridge_child==7&&
    before[1][0]==0&&after[1][0]==0&&before[3][0]==1&&after[3][0]==0);
  // R1 loses suppressed childP2, gains bridge7 and retains its existing edge
  // to dirtyQ3. Q3's optimum mask changes from {1,2} to {0,1,2}; subtracting
  // only removed edges and adding only new edges cannot update R1 correctly.
  fitch_test::frozen frozen{source};indexed indices[2]{};constexpr uint64_t rows[]{0,1};
  for(unsigned i=0;i<2;++i){auto& owner=indices[i];REQUIRE(owner.index.prepare(tree,algorithm(rows[i]),working_fitch_leaf_access::stream,owner.prepared,e)&&owner.index.bind_lane(tree,owner.scratch,owner.lane,e));
    CHECK(owner.prepared.support_cache_rows==i&&owner.prepared.support_cache_bytes==(i?104u:0u)&&owner.prepared.support_cache_build_cells==(i?3u:0u));}
  spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(6,8,move,token,e));CHECK(move.suppressed&&move.old_parent==2&&move.bridge_child==7&&move.new_parent==11);
  working_fitch_metrics full{};REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));CHECK(full.score==expected&&full.ua_score==expected_ua);
  for(unsigned i=0;i<2;++i){auto& owner=indices[i];uint64_t score{},ua{};REQUIRE(owner.lane.score_trial(tree,move,algorithm(rows[i]),owner.queries,score,ua,e));
    CHECK(score==expected&&ua==expected_ua&&owner.queries.affected_nodes==4&&owner.queries.node_site_cells==12&&owner.queries.edge_site_cells==(i?27u:30u)&&
      owner.queries.support_cache_query_cells==(i?3u:0u)&&owner.queries.support_cache_delta_cells==(i?12u:0u));}
  REQUIRE(tree.rollback_scratch_trial(token,e));CHECK(restored(tree,model)&&frozen.unchanged(source)&&!full_memory.current());
  for(auto& owner:indices){owner.release();CHECK(!owner.retained.current()&&!owner.scratch.current());}
}
void binary_fallback(){memory_budget source_memory{16*mib},working{16*mib},full_memory{8*mib};graph source{};working_tree tree{};error e{};
  REQUIRE(rt::fixture(source,options(&source_memory),e,2)&&tree.initialize(source,options(&working,&source),e,{1}));
  rt::model model{};rt::pair pairs[rt::pair_capacity]{};size_t count{};REQUIRE(model.initialize(source)&&model.enumerate(2,pairs,count));
  size_t selected{};while(selected<count&&!pairs[selected].valid)++selected;REQUIRE(selected<count);const auto& expected=pairs[selected];
  fitch_test::frozen frozen{source};indexed indices[2]{};constexpr uint64_t rows[]{0,16};
  for(unsigned i=0;i<2;++i){auto& owner=indices[i];REQUIRE(owner.index.prepare(tree,algorithm(rows[i]),working_fitch_leaf_access::stream,owner.prepared,e)&&owner.index.bind_lane(tree,owner.scratch,owner.lane,e));
    CHECK(!owner.prepared.support_cache_rows&&!owner.prepared.support_cache_bytes&&!owner.prepared.support_cache_build_cells);}
  CHECK(indices[0].index.retained_payload_bytes()==indices[1].index.retained_payload_bytes());
  spr_result move{};spr_trial_token token{};REQUIRE(tree.begin_trial(expected.src,expected.dst,move,token,e));working_fitch_metrics full{};
  REQUIRE(score_working_tree(tree,full_memory,algorithm(),working_fitch_leaf_access::stream,full,e));CHECK(full.score==expected.score&&full.ua_score==expected.ua);
  for(unsigned i=0;i<2;++i){auto& owner=indices[i];uint64_t score{},ua{};REQUIRE(owner.lane.score_trial(tree,move,algorithm(rows[i]),owner.queries,score,ua,e));
    CHECK(score==expected.score&&ua==expected.ua&&!owner.queries.support_cache_query_cells&&!owner.queries.support_cache_delta_cells);}
  CHECK(indices[0].queries.node_site_cells==indices[1].queries.node_site_cells&&indices[0].queries.edge_site_cells==indices[1].queries.edge_site_cells);
  REQUIRE(tree.rollback_scratch_trial(token,e));CHECK(restored(tree,model)&&frozen.unchanged(source)&&!full_memory.current());
  for(auto& owner:indices){owner.release();CHECK(!owner.retained.current()&&!owner.scratch.current());}
}
} // namespace
int main(){high_degree();surviving_dirty_child();binary_fallback();if(!failures)puts("bounded high-degree child-support caching preserves exact all-move scores and fixed-UA ties while reducing real child-site reads");return failures?1:0;}
