#include "auto_clade_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace at=auto_clade_test;
namespace pf=prepared_fragment_test;
namespace ac=all_collect_test;
namespace {
int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"automatic clade science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m,uint32_t workers=1){return {.memory=&m,.force_hash_collisions=true,.workers=workers,.max_nodes=64,.max_edges=128};}
constexpr uint64_t golden=0x9e3779b97f4a7c15ULL;
uint64_t scramble(uint64_t v){v=(v^(v>>30))*0xbf58476d1ce4e5b9ULL;v=(v^(v>>27))*0x94d049bb133111ebULL;return v^(v>>31);}
struct draw{uint64_t initial{},final{},ticket{},draws{};};
draw reference(uint64_t seed,uint64_t id,uint64_t total,bool choose=true){draw r{};r.initial=r.final=scramble(seed+golden*(id+1));if(!choose)return r;
  const auto threshold=(uint64_t{0}-total)%total;uint64_t raw{};do{r.final+=golden;raw=scramble(r.final);++r.draws;}while(raw<threshold);r.ticket=raw%total;return r;}
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
void selector(uint32_t workers){
  memory_budget source_memory{16*at::mib},atlas_memory{16*at::mib};graph g{};error e{};REQUIRE(at::emit(at::selector_tree(),g,options(source_memory),e));
  fitch_test::frozen frozen{g};anchored_source atlas{};REQUIRE(atlas.initialize(g,42,options(atlas_memory,workers),e));
  const uint64_t tickets[]{9,15,6,11,12,12,5,2},ordinals[]{3,3,2,3,3,3,2,1};
  for(uint64_t id=0;id<8;++id){anchor_handle selected{};anchored_clade_selection_report r{};const auto want=reference(1979,id,18);
    REQUIRE(atlas.select_clade(1979,id,2,5,selected,r,e));const auto k=ordinals[id];
    CHECK(want.ticket==tickets[id]&&want.draws==1&&r.attempted&&r.selected&&!r.no_eligible&&r.eligible==4&&r.total_weight==18&&
      r.selected_node==at::eligible_nodes[k]&&selected.source_node()==r.selected_node&&r.selected_leaves==at::eligible_leaves[k]&&
      r.selected_weight==at::eligible_weights[k]&&r.selected_mutations==k&&r.ticket==want.ticket&&r.initial_rng_state==want.initial&&
      r.final_rng_state==want.final&&r.rng_draws==want.draws&&r.full_tree==(k==0));}
  anchor_handle full{};anchored_clade_selection_report one{};const auto key=reference(1979,12,1,false);
  REQUIRE(atlas.select_clade(1979,12,5,5,full,one,e));CHECK(one.selected&&one.full_tree&&one.eligible==1&&one.total_weight==1&&one.selected_node==1&&
    one.selected_mutations==0&&one.selected_weight==1&&!one.ticket&&!one.rng_draws&&one.initial_rng_state==key.initial&&one.final_rng_state==key.final);
  auto unchanged=full;anchored_clade_selection_report empty{};REQUIRE(atlas.select_clade(1979,12,6,8,unchanged,empty,e));
  CHECK(empty.attempted&&!empty.selected&&empty.no_eligible&&!empty.eligible&&!empty.total_weight&&!empty.rng_draws&&
    empty.initial_rng_state==key.initial&&empty.final_rng_state==key.final&&unchanged.source_node()==full.source_node()&&frozen.unchanged(g));
}
struct inventory{larch3::object_handle handles[16]{};size_t count{};void add(larch3::object_handle h){handles[count++]=h;}};
bool load(larch3::workspace& w,const char* name,const char* path,inventory& held,larch3::object_handle& h,error& e){if(!w.load(name,path,h,e))return false;held.add(h);return true;}
bool assigned(larch3::workspace& w,const char* path,const char* prefix,inventory& held,larch3::object_handle& tree,larch3::object_handle& raw,error& e,bool minimum=false){
  char name[32]{};larch3::object_handle source{};snprintf(name,sizeof name,"%s_source",prefix);if(!load(w,name,path,held,source,e))return false;
  snprintf(name,sizeof name,"%s_sample",prefix);
  if(minimum){larch3::object_handle outputs[4]{};larch3::resident_minimum_sample_report r{};if(!w.sample_min_trees(name,source,1979,12,1,outputs,r,e))return false;
    raw=outputs[0];if(!r.preparation.prepared||r.preparation.minimum_mutations!=5)return false;}
  else if(!w.sample(name,source,1979,12,raw,e))return false;held.add(raw);
  snprintf(name,sizeof name,"%s_fitch",prefix);const larch3::resident_fitch_request request{raw,name};larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};
  if(!w.fitch_trees(&request,1,outputs,report,e))return false;tree=outputs[0];held.add(tree);return true;
}
bool fill(larch3::workspace& w,const char* path,inventory& held,error& e){while(held.count<16){char name[32]{};snprintf(name,sizeof name,"held%u",unsigned(held.count));
  larch3::object_handle h{};if(!load(w,name,path,held,h,e))return false;}return w.object_count()==16;}
void drained(const larch3::resident_merger_auto_all_report& r,const larch3::workspace_options& o,uint64_t held){
  CHECK(r.attempted&&r.completed&&!r.cancelled&&r.problem==errc::none&&r.caller_report_bytes==sizeof(r)&&
    r.reserved_bytes==held+o.controller_bytes+r.count*(o.working_bytes+2*o.output_bytes)&&!r.controller.current_bytes&&
    !r.phase.preparation.prepared&&!r.phase.sampling.submitted&&!r.phase.sample_seed&&!r.phase.sampling_ns&&!r.phase.max_moves&&!r.phase.published);
  for(uint64_t i=0;i<r.count;++i)CHECK(!r.extracted[i].current_bytes&&!r.working[i].current_bytes&&!r.assigned[i].current_bytes&&
    r.baseline[i].attempted&&r.baseline[i].verified&&r.baseline[i].add_attempted&&r.baseline[i].added&&
    r.baseline_score_status[i]==sampling_job_status::succeeded);
}
void selection(const anchored_clade_selection_report& r,uint64_t seed,uint64_t id,uint64_t total,uint64_t eligible,uint64_t node,uint64_t weight,uint64_t mutations,bool full){
  const auto want=reference(seed,id,total,eligible>1);CHECK(r.attempted&&r.selected&&!r.no_eligible&&r.eligible==eligible&&r.total_weight==total&&
    r.selected_node==node&&r.selected_weight==weight&&r.selected_mutations==mutations&&r.full_tree==full&&r.ticket==want.ticket&&
    r.initial_rng_state==want.initial&&r.final_rng_state==want.final&&r.rng_draws==want.draws);}
bool publish(larch3::workspace& w,larch3::merger_handle h,inventory& held,larch3::object_handle& out,error& e){
  for(size_t i=0;i<held.count;++i)if(!w.drop_graph(held.handles[i],e))return false;CHECK(!w.object_count());larch3::resident_merger_publish_report r{};
  if(!w.publish_merger("survivor",h,out,r,e))return false;larch3::resident_merger_retire_report retired{};return w.retire_merger(h,retired,e);
}
void whole(const char* path,storage_backend backing,uint32_t workers,unsigned mode){
  memory_budget main{64*at::mib},scratch{16*at::mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*at::mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle source{},tree{},raw{};REQUIRE(load(w,"base",path,held,source,e));
    larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",source,h,begin,e));
    REQUIRE(assigned(w,path,"input",held,tree,raw,e,true));const auto* input=w.graph_view(tree,e);const auto* sampled=w.graph_view(raw,e);REQUIRE(input&&sampled);
    CHECK(sampled->mutations.size()==5&&input->mutations.size()==4);ac::projection expected_tree{};for(auto a:ac::baseline)expected_tree.add(a);expected_tree.finish();
    CHECK(ac::science(*input,expected_tree,false));REQUIRE(fill(w,path,held,e));fitch_test::frozen frozen{*input};const auto reserved=w.reserved_bytes();
    larch3::automatic_clade_options operation{.iteration=mode?1u:0u,.switch_after=1,.min_leaves=mode==2?6u:5u,.max_leaves=mode==2?6u:5u,
      .selection_seed=1979,.radius=3,.pair_cap=28};larch3::resident_merger_auto_all_report r{};
    REQUIRE(w.collect_merger_auto_all(h,&tree,1,12,operation,r,e));drained(r,o,reserved);const auto& row=r.rows[0];
    CHECK(w.object_count()==16&&equal(r.sources[0],tree)&&equal(row.tree,tree)&&row.whole&&!row.proper&&!row.extracted&&
      !r.extracted[0].allocations&&!r.extracted[0].peak_bytes&&r.whole_baselines_added==1&&!r.fragment_baselines_added&&
      r.whole_alternatives_added==6&&!r.fragment_alternatives_added&&r.baseline_added==1&&r.alternatives_added==6&&
      r.phase.jobs[0].search.baseline_score==4&&!r.phase.jobs[0].search.baseline_ua_score&&r.baseline[0].compact_mutations==4&&
      r.baseline[0].mutations==4&&r.baseline_score[0].score==4&&r.merge.graphs_added==8&&r.merge.source_nodes==81&&r.merge.source_edges==75&&
      r.merge.duplicate_nodes==49&&r.merge.duplicate_edges==29&&r.status.nodes==25&&r.status.edges==46&&frozen.unchanged(*input));
    if(!mode)CHECK(row.before_switch&&row.atlas_prepared&&!row.selection.attempted&&!row.selection.rng_draws&&!row.selection.initial_rng_state);
    else if(mode==1){CHECK(!row.before_switch&&row.atlas_prepared);selection(row.selection,1979,12,1,1,1,1,0,true);}
    else{const auto key=reference(1979,12,1,false);CHECK(row.atlas_prepared&&row.no_eligible&&row.selection.no_eligible&&!row.selection.selected&&
      !row.selection.eligible&&!row.selection.rng_draws&&row.selection.initial_rng_state==key.initial&&row.selection.final_rng_state==key.final);}
    larch3::object_handle output{};REQUIRE(publish(w,h,held,output,e));CHECK(ac::science(*w.graph_view(output,e),ac::prefix(6)));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&output,1,validation,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void proper_or_mixed(const char* const* paths,storage_backend backing,uint32_t workers,bool mixed){
  memory_budget main{64*at::mib},scratch{16*at::mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*at::mib;
  {larch3::workspace w{main,o};inventory held{};larch3::object_handle c{},g{},constant{},constant_raw{},compatible{},compatible_raw{};
    REQUIRE(load(w,"baseC",paths[1],held,c,e)&&load(w,"baseG",paths[2],held,g,e));larch3::merger_handle h{};larch3::resident_merger_begin_report begin{};
    larch3::resident_merger_add_report added{};REQUIRE(w.begin_merger("builder",c,h,begin,e)&&w.add_merger(h,g,added,e));
    REQUIRE(assigned(w,paths[3],"constant",held,constant,constant_raw,e));CHECK(w.graph_view(constant,e)->mutations.size()==1);
    if(mixed){REQUIRE(assigned(w,paths[4],"compatible",held,compatible,compatible_raw,e));CHECK(w.graph_view(compatible,e)->mutations.size()==1);}
    REQUIRE(fill(w,paths[1],held,e));const auto* constant_graph=w.graph_view(constant,e);REQUIRE(constant_graph);fitch_test::frozen frozen{*constant_graph};
    const larch3::object_handle trees[]{mixed?compatible:constant,constant};const auto reserved=w.reserved_bytes();
    const larch3::automatic_clade_options operation{.iteration=1,.switch_after=1,.min_leaves=3,.max_leaves=mixed?6u:3u,.selection_seed=1,.radius=1,.pair_cap=64};
    larch3::resident_merger_auto_all_report r{};const uint64_t start=mixed?1:0;REQUIRE(w.collect_merger_auto_all(h,trees,2,start,operation,r,e));drained(r,o,reserved);
    CHECK(w.object_count()==16&&r.count==2&&r.baseline_added==2&&!r.alternatives_added&&!r.replay_batches_attempted&&
      r.whole_baselines_added==uint64_t(mixed)&&r.fragment_baselines_added==(mixed?1u:2u)&&!r.whole_alternatives_added&&!r.fragment_alternatives_added&&
      r.status.nodes==(mixed?16u:15u)&&r.status.edges==(mixed?23u:20u)&&r.merge.graphs_added==(mixed?3u:2u)&&
      r.merge.source_nodes==(mixed?36u:24u)&&r.merge.source_edges==(mixed?33u:22u)&&r.merge.duplicate_nodes==(mixed?23u:18u)&&
      r.merge.duplicate_edges==(mixed?17u:14u)&&r.merge.fragment_calls==(mixed?1u:2u)&&r.merge.fragment_context_attachments==(mixed?3u:4u)&&
      r.merge.fragment_context_node_scans==(mixed?15u:26u)&&frozen.unchanged(*constant_graph));
    for(unsigned i=0;i<2;++i){const bool whole_row=mixed&&i==0;const auto& row=r.rows[i];CHECK(equal(row.tree,trees[i])&&row.whole==whole_row&&row.proper!=whole_row&&
        row.atlas_prepared&&!row.before_switch&&!row.no_eligible&&row.extracted!=whole_row&&row.validated!=whole_row&&r.phase.jobs[i].search.ranked_moves==0&&
        r.baseline_score[i].score==uint64_t(whole_row)&&!r.baseline_score[i].ua_score&&r.baseline[i].mutations==uint64_t(whole_row));
      if(whole_row){selection(row.selection,1,start+i,4,3,1,1,0,true);CHECK(!r.extracted[i].allocations&&!r.extracted[i].peak_bytes);}
      else{selection(row.selection,1,start+i,mixed?4:2,mixed?3:2,2,1,0,false);CHECK(row.boundary_entries==1&&row.extraction.nodes==6&&
        row.extraction.edges==5&&row.selection.selected_leaves==3&&r.extracted[i].allocations&&r.extracted[i].peak_bytes&&r.baseline[i].nodes==6&&r.baseline[i].edges==5);}}
    larch3::object_handle output{};REQUIRE(publish(w,h,held,output,e));const auto* result=w.graph_view(output,e);REQUIRE(result);
    CHECK(pf::science(*result,mixed?at::mixed_expected():at::proper_expected(2),scratch,e));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(&output,1,validation,e));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){
  CHECK(pf::mutations(at::constant_source())==1&&pf::mutations(at::proper_expected())==10&&pf::mutations(at::mixed_expected())==11);
  selector(1);selector(4);char directory[]="/tmp/ogi-auto-clades-XXXXXX";if(!mkdtemp(directory))return 1;char paths[5][512]{};const char* names[5]{};
  for(unsigned i=0;i<5;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);names[i]=paths[i];memory_budget memory{32*at::mib},writer{8*at::mib};graph source{};error e{};
    const bool emitted=i==0?collect_test::emit(source,options(memory),e):at::emit(i==1?pf::whole(1):i==2?pf::whole(2):i==3?at::constant_source():at::compatible_source(),source,options(memory),e);
    if(!emitted||!save_native(source,paths[i],writer,e)){fprintf(stderr,"automatic clade fixture: %s\n",e.message);return 1;}}
  for(unsigned mode=0;mode<3;++mode){whole(names[0],storage_backend::chain,1,mode);whole(names[0],storage_backend::cdra,4,mode);}
  proper_or_mixed(names,storage_backend::chain,1,false);proper_or_mixed(names,storage_backend::cdra,4,false);
  proper_or_mixed(names,storage_backend::chain,1,true);proper_or_mixed(names,storage_backend::cdra,4,true);
  for(auto path:names)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("weighted clade CDF, SAME Fitch trees, mixed contexts and owned source-free science pass");return failures?1:0;
}
