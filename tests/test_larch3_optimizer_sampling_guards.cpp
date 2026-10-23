#include "automatic_rounds_drift_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace dt=automatic_rounds_drift_test;
namespace fc=final_context_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using policy=minimum_sampling_policy;
using report_type=larch3::resident_merger_auto_rounds_report;
int failures{};void check(bool good,int line){if(!good){fprintf(stderr,"optimizer sampling guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;
  o.max_nodes=512;o.max_edges=2048;o.max_search_nodes=512;o.max_search_leaves=256;o.aggregate_bytes=512*mib;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;return o;}
larch3::automatic_round_options normal(){larch3::automatic_round_options n{};n.selection.switch_after=100;n.selection.min_leaves=2;n.selection.max_leaves=256;
  n.selection.radius=2;n.selection.pair_cap=64;n.sample_seed=1979;n.max_iterations=2;n.patience=1;n.source_bytes=n.initial_tree_bytes=16*mib;
  n.radii.scoring.query_bytes=0;return n;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;
  m.name[3]='c';m.name[4]='a';m.name[5]='b';fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);
  fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
// 64 independent CAA/GAA binary alternatives over distinct named leaf pairs.
// Both cost3 (incoming1 + two outgoing1); canonical leaf partitions distinguish
// pairs and the two genomes distinguish alternatives: all2^64 survive MERGE.
bool binary_overflow(graph& g,const load_options& o,error& e){constexpr uint64_t pairs=64,leaf=130,nodes=258,edges=385,mutations=384;
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=mutations,.alleles=mutations,.strings=515,.samples=128},o,e))return false;
  g.strings[0]=g.strings[1]=g.strings[2]='A';g.reference_sequence={0,3};
  for(uint64_t n=0;n<nodes;++n)g.nodes[n].source_id=int64_t(n);
  for(uint64_t i=0;i<128;++i){const auto at=3+4*i;g.strings[at]='L';g.strings[at+1]=uint8_t('0'+i/100);
    g.strings[at+2]=uint8_t('0'+i/10%10);g.strings[at+3]=uint8_t('0'+i%10);g.samples[i]={at,4};
    auto& n=g.nodes[leaf+i];n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[i];}
  uint64_t edge_id{},mutation{};const auto state=[](uint64_t n){return n>=2&&n<leaf?int32_t(1+(n-2)%2):0;};
  const auto add=[&](uint64_t p,uint64_t c,uint64_t clade){const auto id=edge_id++;auto& out=g.edges[id];
    out={.source_id=int64_t(id),.parent=p,.child=c,.clade=clade,.mutation_begin=mutation,.weight=id?float(id):-0.0f};
    if(state(p)!=state(c)){g.mutations[mutation]={.position=1,.parent=state(p),.reference=0,.has_reference=true,.alleles_begin=mutation,.allele_count=1};
      g.alleles[mutation++]=state(c);out.mutation_count=1;}};
  add(0,1,0);for(uint64_t i=0;i<pairs;++i){add(1,2+2*i,i);add(1,3+2*i,i);}
  for(uint64_t i=0;i<pairs;++i)for(uint64_t a=0;a<2;++a){add(2+2*i+a,leaf+2*i,0);add(2+2*i+a,leaf+2*i+1,1);}
  return edge_id==edges&&mutation==mutations&&finalize_graph(g,o,e);
}
bool setup(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle raw{};larch3::resident_merger_begin_report b{};
  return w.load("raw",path,raw,e)&&w.begin_merger("builder",raw,h,b,e)&&w.drop_graph(raw,e);}
void released(const report_type& r){const auto& c=r.last.last.common;CHECK(!r.initial_source.current_bytes&&!r.last.refresh_source.current_bytes&&!c.controller.current_bytes);
  for(unsigned i=0;i<4;++i)CHECK(!r.initial_trees[i].current_bytes&&!c.extracted[i].current_bytes&&!c.working[i].current_bytes&&!c.assigned[i].current_bytes&&!r.last.last.query[i].current_bytes);}
void cheap(const char* path){memory_budget main{64*mib};error e{};ogi::stop_source stop{};auto o=options();o.cancellation=stop.get_token();
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.sampling_policy=static_cast<policy>(255);
    const auto before=observe(main);report_type r{};CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::invalid_graph&&
      !r.initial.snapshot.attempted&&!r.attempted_iterations&&!r.public_add_attempts&&same(before,observe(main)));released(r);
    larch3::automatic_drift_options d{};d.enabled=false;d.walk.radius=0;d.max_attempts=0;larch3::resident_merger_auto_drift_report extended{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,d,extended,e)&&e.code==errc::invalid_graph&&!extended.attempted_drifts&&
      !extended.rounds.initial.snapshot.attempted&&same(before,observe(main)));
    n.sampling_policy=policy::full_minimum_trees;n.max_iterations=1;
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,d,extended,e));
    CHECK(extended.rounds.initial.preparation.policy==policy::full_minimum_trees&&extended.rounds.initial.preparation.minimum_trees==1&&
      !extended.attempted_drifts&&!extended.objective.attempted);
    const auto stopped=observe(main);REQUIRE(stop.request_stop());
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&r.cancelled&&!r.initial.snapshot.attempted&&!r.attempted_iterations&&
      !r.public_add_attempts&&same(stopped,observe(main)));released(r);
  }CHECK(!main.current());
}
void default_and_aliases(const char* path,bool counted){memory_budget old_memory{64*mib},fresh_memory{64*mib},scratch{16*mib};error e{};
  {larch3::workspace old{old_memory,options()},fresh{fresh_memory,options()};larch3::merger_handle x{},y{};REQUIRE(setup(old,path,x,e)&&setup(fresh,path,y,e));
    auto n=normal();CHECK(n.sampling_policy==policy::local_edges);report_type control{},r{};
    REQUIRE(old.collect_merger_auto_rounds(x,12,2,n,control,e));larch3::object_handle held[16]{};
    for(unsigned i=0;i<16;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(fresh.load(name,path,held[i],e));}
    r.before.handle=y;r.start=12;r.count=2;r.operation=n;r.operation.sampling_policy=counted?policy::full_minimum_trees:policy::local_edges;
    const auto current=fresh_memory.current(),held_bytes=fresh.reserved_bytes();
    REQUIRE(fresh.collect_merger_auto_rounds(r.before.handle,r.start,size_t(r.count),r.operation,r,e));
    CHECK(control.completed&&r.completed&&r.completed_iterations==2&&r.public_add_attempts==4&&r.merge.graphs_added==5&&
      r.best_observed_objective==1&&r.idle_iterations==1&&r.reserved_bytes==240*mib&&control.reserved_bytes==r.reserved_bytes&&
      fresh.object_count()==16&&fresh_memory.current()==current&&fresh.reserved_bytes()==held_bytes&&r.caller_report_bytes==sizeof r&&
      r.initial.preparation.policy==r.operation.sampling_policy&&r.initial.preparation.minimum_trees==uint64_t(counted)&&
      bool(r.initial.preparation.count_payload_bytes)==counted&&!control.initial.preparation.count_payload_bytes);
    for(unsigned i=0;i<2;++i)CHECK(r.iterations[i].initial_minimum_trees==uint64_t(counted)&&
      bool(r.iterations[i].initial_count_payload_bytes)==counted&&r.iterations[i].reserved_bytes==240*mib);
    released(control);released(r);for(auto h:held)REQUIRE(fresh.drop_graph(h,e));
    larch3::object_handle a{},b{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(old.publish_merger_prepared("old",x,a,p,e)&&fresh.publish_merger_prepared("fresh",y,b,p,e)&&old.retire_merger(x,retired,e)&&fresh.retire_merger(y,retired,e));
    const auto* left=old.graph_view(a,e);const auto* right=fresh.graph_view(b,e);REQUIRE(left&&right);
    CHECK(larch3_test::same_graph(*left,*right)&&validate_semantics(*right,{.memory=&scratch},e)&&validate_semantics_dense(*right,{.memory=&scratch},e));
  }CHECK(!old_memory.current()&&!fresh_memory.current()&&!scratch.current());
}
void proper_fixed(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;
    n.sampling_policy=policy::full_minimum_trees;n.selection.switch_after=0;n.selection.min_leaves=n.selection.max_leaves=2;
    n.radii.max_stages=2;n.radii.refresh_whole=true;n.radii.refresh_source_bytes=16*mib;report_type r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,r,e));const auto& c=r.last.last.common;
    CHECK(r.initial.preparation.policy==policy::full_minimum_trees&&r.initial.preparation.minimum_trees==1&&
      r.initial.preparation.count_payload_bytes&&c.rows[0].proper&&!c.rows[0].whole&&c.rows[0].boundary_entries==1&&
      !r.last.refresh_attempts&&!r.last.refresh_completed&&!r.last.refresh_source.allocations&&
      !r.last.source_generation[0]&&!r.last.private_whole_source[0]&&r.last.working_initializations[0]==1);released(r);
  }CHECK(!main.current());
}
void initial_tree_quota(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();
    n.sampling_policy=policy::full_minimum_trees;n.initial_tree_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.snapshot.complete&&
      r.initial.preparation.prepared&&r.initial.preparation.minimum_trees==1&&r.initial.preparation.count_payload_bytes&&
      r.iterations[0].initial_minimum_trees==1&&!r.iterations[0].collector_entered&&!r.public_add_attempts&&
      !r.completed_iterations&&!r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&r.merge.graphs_added==1);released(r);
  }CHECK(!main.current());
}
void canonical_overflow(const char* path){memory_budget main{64*mib},scratch{32*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));
    larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report p{};REQUIRE(w.publish_merger_prepared("prior",h,prior,p,e));
    const auto* g=w.graph_view(prior,e);REQUIRE(g);CHECK(g->nodes.size()==258&&g->edges.size()==385&&g->mutations.size()==384);
    fitch_test::frozen frozen{*g};auto n=normal();n.max_iterations=1;n.sampling_policy=policy::full_minimum_trees;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::overflow&&r.initial.attempted&&r.initial.snapshot.complete&&
      r.initial.snapshot.nodes==258&&r.initial.snapshot.edges==385&&r.initial.preparation.policy==policy::full_minimum_trees&&
      !r.initial.preparation.prepared&&!r.initial.preparation.minimum_trees&&r.initial.preparation.count_payload_bytes&&
      r.iterations[0].initial_count_payload_bytes==r.initial.preparation.count_payload_bytes&&
      !r.initial.sampling.submitted&&!r.iterations[0].collector_entered&&!r.public_add_attempts&&!r.baseline_added&&
      !r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&r.merge.graphs_added==1&&r.merge.add_calls==1&&
      r.status.phase==larch3::merger_phase::ready&&w.object_count()==1&&frozen.unchanged(*g));released(r);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(frozen.unchanged(*w.graph_view(prior,e))&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
void held_boundary(const char* path,bool enough){auto o=options();o.aggregate_bytes=184*mib-!enough;memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;n.sampling_policy=policy::full_minimum_trees;
    const auto before=observe(main);report_type r{};CHECK(w.collect_merger_auto_rounds(h,12,1,n,r,e)==enough&&r.reserved_bytes==184*mib);
    if(enough)CHECK(r.completed&&r.initial.preparation.minimum_trees==1&&r.initial.preparation.count_payload_bytes);
    else CHECK(e.code==errc::resource_limit&&!r.initial.snapshot.attempted&&!r.public_add_attempts&&same(before,observe(main)));released(r);
  }CHECK(!main.current());
}
void objective_count_free(const char* path,bool checkpoints){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=3;n.sampling_policy=policy::full_minimum_trees;
    larch3::automatic_drift_options d{};d.enabled=true;d.every_step=checkpoints;d.sample_seed=1979;d.objective_source_bytes=16*mib;
    d.walk={2,64,1,2718,0,0};d.fanout={2,64,1};larch3::resident_merger_auto_drift_report r{};
    REQUIRE(w.collect_merger_auto_rounds(h,12,1,n,d,r,e));const auto& t=r.attempts[1][0];const auto& p=r.objective.preparation;
    CHECK(r.rounds.completed_iterations==2&&r.attempted_drifts==1&&r.completed_drifts==1&&!r.escapes&&!r.resumed_iterations&&
      t.completed&&t.entry_objective==1&&t.post_objective==1&&!t.escaped&&t.sampling_policy==policy::full_minimum_trees&&
      t.minimum_trees==1&&t.count_payload_bytes&&t.count_nodes&&t.count_edges&&r.last[0].sample_rng_draws==0&&
      r.last[0].sample_selection_signature==r.rounds.initial.rows[0].sampling.selection_signature&&
      r.objective.completed&&p.prepared&&p.policy==policy::local_edges&&p.minimum_mutations==1&&
      !p.minimum_trees&&!p.count_payload_bytes&&!p.count_mark_nodes&&!p.count_mark_edges&&!p.count_nodes&&!p.count_edges&&!p.count_clades&&
      !r.objective.source.current_bytes&&!r.objective.controller.current_bytes);
    CHECK(t.baseline_added==1&&t.endpoint_added==uint64_t(!checkpoints)&&t.checkpoint_added==uint64_t(checkpoints));released(r.rounds);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("objective",h,out,pub,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    // Two distinct CAA three-leaf topologies now coexist. The objective probe
    // deliberately did not build this count table despite outer FULL mode.
    minimum_mutation_plan counted{};minimum_mutation_report full{};
    REQUIRE(counted.initialize(*g,{.memory=&scratch},policy::full_minimum_trees,full,e));CHECK(full.minimum_trees==2&&full.minimum_mutations==1);
  }CHECK(!main.current()&&!scratch.current());
}
void refresh_prefix(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(setup(w,path,h,e));auto n=normal();n.max_iterations=1;n.sampling_policy=policy::full_minimum_trees;
    n.radii.max_stages=2;n.radii.refresh_whole=true;n.radii.refresh_seed=1979;n.radii.refresh_source_bytes=1;report_type r{};
    CHECK(!w.collect_merger_auto_rounds(h,12,1,n,r,e)&&e.code==errc::resource_limit&&r.initial.complete&&
      r.initial.preparation.policy==policy::full_minimum_trees&&r.initial.preparation.minimum_trees==1&&
      r.initial.preparation.count_payload_bytes&&r.iterations[0].collector_entered&&!r.iterations[0].completed&&
      r.public_add_attempts==2&&r.baseline_added==1&&r.alternatives_added==1&&r.completed_stages==1&&
      r.last.refresh_attempts==1&&!r.last.refresh_completed&&r.last.last_refresh.snapshot.attempted&&!r.last.last_refresh.snapshot.complete&&
      !r.last.last_refresh.preparation.attempted&&!r.last.last_refresh.preparation.count_payload_bytes&&
      !r.completed_iterations&&!r.objective_observed&&!r.best_observed_objective&&!r.idle_iterations&&
      r.status.phase==larch3::merger_phase::ready&&r.merge.graphs_added==3&&r.merge.add_calls==3);released(r);
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    CHECK(g->nodes.size()==17&&g->edges.size()==26&&g->mutations.size()==18&&validate_semantics(*g,{.memory=&scratch},e)&&validate_semantics_dense(*g,{.memory=&scratch},e));
  }CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-optimizer-sampling-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[3][512]{};
  for(unsigned i=0;i<3;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget source{64*mib},writer{16*mib};graph g{};error e{};
    const load_options o{.memory=&source,.max_nodes=512,.max_edges=2048};
    if(!(i==0?fc::emit(constant(),g,o,e):i==1?dt::ac::ct::emit(g,o,e):binary_overflow(g,o,e))||!save_native(g,paths[i],writer,e))return 1;}
  cheap(paths[0]);default_and_aliases(paths[0],false);default_and_aliases(paths[0],true);proper_fixed(paths[0]);initial_tree_quota(paths[0]);
  canonical_overflow(paths[2]);held_boundary(paths[0],false);held_boundary(paths[0],true);objective_count_free(paths[0],false);objective_count_free(paths[0],true);refresh_prefix(paths[1]);
  for(auto p:paths)CHECK(!unlink(p));CHECK(!rmdir(directory));if(!failures)puts("optimizer sampling guards pass: default/enum/aliases/registry/quota/fixed proper/canonical2^64/count-free objective and true refresh prefix");return failures?1:0;
}
