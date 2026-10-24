#include "optimizer_sampling_fixture.hpp"
#include "optimize_command_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace os=optimizer_sampling_test;namespace oc=optimize_command_test;namespace uf=optimizer_uniform_all_test;namespace wr=weighted_radii_test;namespace fc=final_context_test;
namespace {
int failures{};void check(bool okay,int line){if(!okay){fprintf(stderr,"optimizer session science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t mib=uint64_t{1}<<20;
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
struct inventory{larch3::object_handle held[16]{};};
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& merger,inventory& held,error& e){
  larch3::object_handle input{};larch3::resident_merger_begin_report r{};if(!w.load("input",path,input,e)||!w.begin_merger("builder",input,merger,r,e)||!w.drop_graph(input,e))return false;
  for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);if(!w.load(name,path,held.held[i],e))return false;}return true;}
bool unchanged(const fitch_test::frozen& saved,const graph& g){bool same=saved.count==fitch_test::frozen::size(g);if(same)saved.transfer(g,nullptr,same);
  return same&&saved.live==g.memory->current()&&!memcmp(&saved.metrics,&g.metrics,sizeof(saved.metrics))&&!memcmp(&saved.genomes,&g.genome_storage.metrics(),sizeof(saved.genomes));}
struct ledger{uint64_t current{},peak{},allocations{},copies{};};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies;}
larch3::automatic_run_options operation(unsigned mode,uint64_t total,uint64_t minimum=0,uint64_t maximum=0){larch3::automatic_run_options out{};auto& p=out.rounds;
  p.sample_seed=1979;p.source_bytes=p.initial_tree_bytes=32*mib;p.max_iterations=1;p.patience=10;out.total_iterations=total;
  p.selection={.switch_after=minimum?0:__UINT64_MAX__,.min_leaves=minimum?minimum:2,.max_leaves=maximum?maximum:8,.selection_seed=1979,.radius=2,.pair_cap=64};
  p.radii.max_stages=1;p.radii.refresh_whole=true;p.radii.refresh_seed=1979;p.radii.refresh_source_bytes=32*mib;p.radii.scoring.delta_ceiling=-1;p.radii.scoring.query_bytes=0;
  if(mode==1)p.sampling_policy=minimum_sampling_policy::full_minimum_trees;if(mode>=2)p.sampling_domain=mode==2?tree_sampling_domain::all_local:tree_sampling_domain::all_uniform;return out;}
const graph* owned(larch3::workspace& w,larch3::merger_handle merger,const inventory& held,error& e,merge_metrics* history=nullptr){for(auto input:held.held)if(!w.drop_graph(input,e))return nullptr;
  larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
  if(!w.publish_merger_prepared("owned",merger,out,p,e)||!w.retire_merger(merger,retired,e))return nullptr;if(history)*history=p.common.merge;return w.graph_view(out,e);}
void status(larch3::workspace& w,larch3::merger_handle merger,memory_budget& main,uint64_t next,bool terminal,error& e){
  const auto before=observe(main);larch3::resident_merger_optimize_status_report r{};REQUIRE(w.inspect_merger_automatic(merger,r,e));
  CHECK(r.initialized&&!r.stale&&r.ready&&r.usable&&r.caller_report_bytes==sizeof(r)&&r.state.progress.next_iteration==next&&r.state.progress.terminal==terminal&&
    r.state.progress.mutation_revision==r.current_revision&&r.state.count==1&&r.state.start==3&&same(before,observe(main)));
}
void chunks(const char* path,storage_backend backing,uint32_t workers,unsigned mode){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source&&source->memory==&main);
    fitch_test::frozen saved{*source};const auto current=main.current();auto config=operation(mode,6);uint64_t done{},source_nodes=13,source_edges=22;constexpr uint64_t sizes[]{1,4,1};
    for(unsigned call=0;call<3;++call){const auto first=done;larch3::resident_merger_auto_chunk_report r{};
      REQUIRE(call?w.step_merger_automatic(merger,sizes[call],r,e):w.begin_merger_automatic(merger,3,config,r,e));
      CHECK(r.completed&&r.admitted&&r.first_iteration==first&&r.after.next_iteration==first+sizes[call]&&r.after.completed_iterations==first+sizes[call]&&
        r.after.public_add_attempts==first+sizes[call]&&r.run_completed==(call==2)&&!r.after.failed&&!r.after.pending_resume&&
        r.work.rounds.last.last.operation.scan_lanes==workers&&r.work.rounds.completed_iterations==sizes[call]);
      for(uint64_t i=0;i<sizes[call];++i){const auto global=first+i;const auto& t=r.work.rounds.iterations[i];CHECK(t.iteration==global&&t.start==3+global&&t.selection_iteration==global&&
          t.initial_sampled_mutations[0]==0&&t.initial_score[0]==0&&t.idle_iterations==global&&t.baseline_added==1&&!t.alternatives_added&&
          t.initial_minimum_trees==(mode==1?4u:0u)&&t.initial_all_trees==(mode==3?4u:0u)&&t.initial_count_scope==(mode==1?tree_count_scope::minimum:mode==3?tree_count_scope::all:tree_count_scope::none));
        os::mt::tree expected{};REQUIRE(os::oracle(3+global,mode%2,expected));source_nodes+=expected.node_count;source_edges+=expected.edge_count;}
      done+=sizes[call];os::mt::tree last{};REQUIRE(os::oracle(3+done-1,mode%2,last));const auto& c=r.work.rounds;
      CHECK(os::mt::observations(c.initial.rows[0].sampling,last)&&c.initial.rows[0].id==3+done-1&&c.merge.graphs_added==1+done&&
        c.merge.source_nodes==source_nodes&&c.merge.source_edges==source_edges&&c.status.nodes==13&&c.status.edges==22&&
        c.merge.duplicate_nodes==source_nodes-(1+done)-12&&c.merge.duplicate_edges==source_edges-22&&w.object_count()==16&&unchanged(saved,*source)&&main.current()==current);
      status(w,merger,main,done,call==2,e);}
    const auto* result=owned(w,merger,held,e);REQUIRE(result);CHECK(wr::science(*result,os::model(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void modes(const char* path,storage_backend backing,uint32_t workers,unsigned mode){
  uf::mt::tree expected_tree{};REQUIRE(uf::oracle(4,oc::rule(mode),expected_tree));CHECK(expected_tree.cost==(mode==3?3u:0u)&&expected_tree.draws==(mode==3?2u:mode==2?1u:0u));
  auto expected=uf::source();if(mode==3){expected.nodes=14;fc::add(expected,0,13,0,999);fc::add(expected,13,6,0,15);fc::add(expected,13,12,1,16);}
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto config=operation(mode,1);larch3::resident_merger_auto_chunk_report r{};
    REQUIRE(w.begin_merger_automatic(merger,4,config,r,e));const auto& c=r.work.rounds;CHECK(r.run_completed&&r.after.next_iteration==1&&r.after.iteration_limit_reached&&
      c.initial.preparation.minimum_mutations==0&&c.initial.rows[0].sampling.selected_mutations==(mode==3?3u:0u)&&c.initial.rows[0].score==0&&
      uf::mt::observations(c.initial.rows[0].sampling,expected_tree)&&c.initial.preparation.minimum_trees==(mode==1?1u:0u)&&c.initial.preparation.all_trees==(mode==3?4u:0u)&&
      c.merge.graphs_added==2&&c.merge.source_nodes==13+expected_tree.node_count&&c.merge.source_edges==22+expected_tree.edge_count&&
      c.status.nodes==expected.nodes&&c.status.edges==expected.edges&&c.baseline_added==1&&!c.alternatives_added&&w.object_count()==16);
    const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(wr::science(*output,expected,scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void clades(const char* path,storage_backend backing,uint32_t workers,uint64_t leaves){
  memory_budget main{64*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto config=operation(1,1,leaves,leaves);larch3::resident_merger_auto_chunk_report r{};
    REQUIRE(w.begin_merger_automatic(merger,3,config,r,e));const auto& c=r.work.rounds.last.last.common;const auto& row=c.rows[0];
    CHECK(r.run_completed&&row.selection.attempted&&!row.before_switch&&!row.selection.rng_draws&&c.baseline_added==1&&!c.alternatives_added&&w.object_count()==16);
    if(leaves==3)CHECK(row.proper&&!row.whole&&row.selection.selected_node==2&&row.selection.selected_leaves==3&&row.extracted&&row.validated&&!row.boundary_entries&&
      c.fragment_baselines_added==1&&c.merge.fragment_calls==1&&c.merge.fragment_local_nodes==5&&c.merge.fragment_internal_edges==4&&c.merge.fragment_context_attachments==1&&c.merge.graphs_added==1);
    else CHECK(row.whole&&!row.proper&&!row.extracted&&c.whole_baselines_added==1&&c.merge.graphs_added==2&&
      (leaves==4?row.selection.selected&&row.selection.full_tree&&!row.no_eligible:row.no_eligible&&row.selection.no_eligible&&!row.selection.selected));
    const auto* output=owned(w,merger,held,e);REQUIRE(output);CHECK(wr::science(*output,os::model(),scratch,e));
  }CHECK(!main.current()&&!scratch.current());
}
void submit(larch3::workspace& w,memory_budget& parse,memory_budget& main,unsigned workers,const char* command,uint64_t commands,error& e,const char* suffix=nullptr){
  larch3::command_frontend front{parse};larch3::dispatch_result dispatch{};const auto before=observe(main);REQUIRE(front.begin(text(command),e));
  if(suffix){CHECK(front.refine(workers,e)==larch3::parse_status::need_input&&same(before,observe(main)));REQUIRE(front.append(text(suffix),e));}
  CHECK(front.refine(workers,e)==larch3::parse_status::ready&&same(before,observe(main)));REQUIRE(front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==commands);
  const auto once=observe(main);REQUIRE(front.refine(workers,e)==larch3::parse_status::ready&&front.dispatch(w,nullptr,dispatch,e));CHECK(dispatch.committed_commands==commands&&same(once,observe(main)));
}
void frontend(const char* path,const char* saved,storage_backend backing,unsigned workers,unsigned mode){
  memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=2048*mib;
  {larch3::workspace w{main,o};larch3::merger_handle merger{};inventory held{};REQUIRE(open(w,path,merger,held,e));const auto* source=w.graph_view(held.held[0],e);REQUIRE(source&&source->memory==&main);
    fitch_test::frozen frozen{*source};const auto current=main.current();char command[1536]{};
    snprintf(command,sizeof command,"const unit=1048576;merger_optimize_begin(builder,(1900+79),1+2,0,sampling(%s,(2+2)",oc::modes[mode]);
    submit(w,parse,main,workers,command,1,e,"*8*unit,2*16*unit),rounds(2*3,2*5,1,8*(4+4),0));");status(w,merger,main,1,false,e);
    {larch3::resident_merger_optimize_status_report r{};REQUIRE(w.inspect_merger_automatic(merger,r,e));CHECK(r.state.operation.total_iterations==6&&r.state.operation.rounds.sample_seed==1979&&
      r.state.operation.rounds.radii.scoring.scan_lanes==workers&&r.state.operation.rounds.radii.scoring.max_moves==1&&r.state.operation.rounds.radii.scoring.delta_ceiling==-1&&
      r.state.operation.rounds.sampling_policy==(mode==1?minimum_sampling_policy::full_minimum_trees:minimum_sampling_policy::local_edges)&&
      r.state.operation.rounds.sampling_domain==(mode==3?tree_sampling_domain::all_uniform:tree_sampling_domain::minimum_records));}
    submit(w,parse,main,workers,"merger_optimize_status(builder);",0,e);status(w,merger,main,1,false,e);
    submit(w,parse,main,workers,"const cap=2*2;merger_optimize_step(builder,cap);",1,e);status(w,merger,main,5,false,e);
    submit(w,parse,main,workers,"merger_optimize_status(builder);",0,e);submit(w,parse,main,workers,"merger_optimize_step(builder,2-1);",1,e);status(w,merger,main,6,true,e);
    CHECK(w.object_count()==16&&unchanged(frozen,*source)&&main.current()==current&&main.allocation_count()>frozen.allocations&&main.tracked_copy_bytes()>=frozen.copies);
    merge_metrics history{};const auto* output=owned(w,merger,held,e,&history);REQUIRE(output);uint64_t source_nodes=13,source_edges=22;
    for(uint64_t i=0;i<6;++i){os::mt::tree t{};REQUIRE(os::oracle(3+i,true,t));source_nodes+=t.node_count;source_edges+=t.edge_count;}
    CHECK(history.graphs_added==7&&history.source_nodes==source_nodes&&history.source_edges==source_edges&&history.duplicate_nodes==42&&history.duplicate_edges==42&&wr::science(*output,os::model(),scratch,e));
    snprintf(command,sizeof command,"save(owned,\"%s\");load(restored,\"%s\");",saved,saved);submit(w,parse,main,workers,command,2,e);
    larch3::object_handle restored{};REQUIRE(w.lookup("restored",restored,e));const auto* again=w.graph_view(restored,e);REQUIRE(again);CHECK(wr::science(*again,os::model(),scratch,e)&&!unlink(saved));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());
}
} // namespace
int main(){CHECK(os::literals()&&uf::literals());char directory[]="/tmp/ogi-optimizer-session-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{},saved[512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(i?uf::source():os::model(),g,{.memory=&source},e)||!save_native(g,paths[i],writer,e))return 1;}
  snprintf(saved,sizeof saved,"%s/owned.pb",directory);
  chunks(paths[0],storage_backend::chain,1,1);chunks(paths[0],storage_backend::cdra,4,3);
  for(unsigned mode=0;mode<4;++mode)modes(paths[1],storage_backend::chain,1,mode);
  clades(paths[0],storage_backend::chain,1,3);clades(paths[0],storage_backend::cdra,4,3);clades(paths[0],storage_backend::chain,1,4);clades(paths[0],storage_backend::chain,1,5);
  frontend(paths[0],saved,storage_backend::chain,1,1);frontend(paths[0],saved,storage_backend::cdra,4,3);
  for(const auto* path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("resident scripted optimizer sessions, global keyed chunks, sampling modes, proper/root/fallback and source-free science pass");return failures?1:0;
}
