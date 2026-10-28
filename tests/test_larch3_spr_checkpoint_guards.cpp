#include "spr_min_collect_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace ct=collect_test;namespace rt=radius_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;int failures{};
void check(bool v,int line){if(!v){fprintf(stderr,"SPR checkpoint guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{uint8_t bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
load_options options(memory_budget* memory=nullptr){return {.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,.force_hash_collisions=true,.workers=1,.max_nodes=64,.max_edges=256};}
bool handle(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool payload(const fitch_test::frozen& f,const graph& g){bool equal=f.count==fitch_test::frozen::size(g);if(equal)f.transfer(g,nullptr,equal);return equal&&!memcmp(&f.metrics,&g.metrics,sizeof f.metrics)&&!memcmp(&f.genomes,&g.genome_storage.metrics(),sizeof f.genomes);}
struct bank{memory_budget work[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}},score[4]{memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib},memory_budget{4*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};radius_spr_candidate candidates[6]{};radius_spr_rank ranks[2]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};candidates[5].src=917;ranks[1].src=918;}
  radius_spr_ranked_packet_job job(const graph& source,uint64_t radius=3,uint64_t cap=28,size_t packet=5){radius_spr_ranked_packet_job p{};auto& j=p.scan;j.id=216;j.source=&source;j.options=options();j.options.root_boundary={&source.genome_storage,source.nodes[source.root].genome};j.algorithm={2,8,1000000};j.operation={radius,cap};j.max_moves=1;j.lanes=lanes;j.lane_count=4;j.candidates=candidates;j.candidate_capacity=packet;j.ranks=ranks;j.rank_capacity=2;j.trial_history=spr_trial_history::reuse_scratch;return p;}
};
void joined(const bank& b,const graph& source){for(unsigned i=0;i<4;++i){CHECK(b.lanes[i].status!=sampling_job_status::running&&!b.score[i].current()&&!b.score[i].scratch_current()&&!b.trees[i].trial_pending());if(b.lanes[i].initialized)CHECK(b.trees[i].usable()&&b.trees[i].source()==&source&&b.trees[i].root()==source.root&&b.trees[i].live_node_count()==source.nodes.size()&&b.trees[i].live_edge_count()==source.edges.size()&&b.trees[i].metrics.trial_started==b.trees[i].metrics.trial_rolled_back&&!b.trees[i].metrics.trial_committed);}CHECK(b.candidates[5].src==917&&b.ranks[1].src==918);}
void native_admission(){memory_budget sm{16*mib},control{16*mib};graph source{};error e{};REQUIRE(ct::selected_tree(source,options(&sm),e));fitch_test::frozen fs{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&control,.workers=4,.aggregate_owned_bytes=256*mib},e));
    for(unsigned kind=0;kind<9;++kind){bank b{};auto p=b.job(source);p.checkpoint.max_completed_packets=81;sampling_spr_batch_metrics batch{};batch.submitted=77;uint64_t limit=2;
      if(kind==0)limit=0;if(kind==1)p.scan.max_moves=2;if(kind==2)p.scan.mode=radius_spr_collect_mode::all_profitable;if(kind==3)p.scan.trial_history=spr_trial_history::retain_history;
      if(kind==4)p.scan.candidates=reinterpret_cast<radius_spr_candidate*>(&p.checkpoint);if(kind==5)p.scan.ranks=reinterpret_cast<radius_spr_rank*>(&p.checkpoint);if(kind==6)b.lanes[1].memory=b.lanes[0].working_memory;if(kind==7)p.scan.logical_work=reinterpret_cast<const working_tree*>(&p.checkpoint);if(kind==8)p.scan.source_policy=radius_spr_source_policy(255);
      const saved before{p};const saved old_batch{batch};const saved old_lanes{b.lanes};const saved old_candidates{b.candidates};const saved old_ranks{b.ranks};const auto memory=observe(control);e={errc::io,772,"preflight sentinel"};const saved old_error{e};CHECK(!executor.run_radius_spr_ranked_prefix(p,limit,batch,e)&&before.matches(p)&&old_batch.matches(batch)&&old_lanes.matches(b.lanes)&&old_candidates.matches(b.candidates)&&old_ranks.matches(b.ranks)&&same(memory,observe(control))&&fs.unchanged(source));if(kind<4||kind==8)CHECK(e.code==errc::invalid_graph);else CHECK(old_error.matches(e));for(unsigned i=0;i<4;++i)CHECK(!b.trees[i].memory()&&!b.work[i].current()&&!b.score[i].current());
    }
  }CHECK(!control.current());}
void cap_or_stop(bool stopped,bool strict){memory_budget sm{16*mib},control{16*mib};graph source{};error e{};REQUIRE(ct::selected_tree(source,options(&sm),e));fitch_test::frozen fs{source};ogi::stop_source stop{};if(stopped)REQUIRE(stop.request_stop());
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&control,.workers=4,.aggregate_owned_bytes=256*mib,.cancellation=stop.get_token()},e));bank b{};auto p=b.job(source,3,stopped?28:27);sampling_spr_batch_metrics batch{};const saved candidates{b.candidates};const bool okay=strict?executor.run_radius_spr_ranked_packets(p,batch,e):executor.run_radius_spr_ranked_prefix(p,2,batch,e);CHECK(!okay&&e.code==(stopped?errc::unsupported:errc::resource_limit)&&!p.checkpoint.available&&p.checkpoint.best.candidate_index==spr_no_id&&!p.scan.report.scan.ranked_moves&&b.ranks[0].candidate_index==spr_no_id&&!p.packets.completed_packets&&!p.packets.attempted_packets&&!batch.submitted&&candidates.matches(b.candidates)&&fs.unchanged(source));CHECK(p.scan.report.scan.baseline_scored==!stopped&&p.scan.report.scan.cancelled==stopped);joined(b,source);
  }CHECK(!control.current());}
void failed_packet(){memory_budget sm{16*mib},control{16*mib},tiny{1};graph source{};error e{};REQUIRE(rt::fixture(source,options(&sm),e));fitch_test::frozen fs{source};
  {sampling_executor executor{};REQUIRE(executor.initialize(4,{.memory=&control,.workers=4,.aggregate_owned_bytes=256*mib},e));bank b{};b.lanes[1].memory=&tiny;auto p=b.job(source,2,8,4);sampling_spr_batch_metrics batch{};REQUIRE(!executor.run_radius_spr_ranked_prefix(p,2,batch,e)&&e.code==errc::resource_limit);const auto& s=p.scan.report.scan;
    CHECK(s.baseline_scored&&s.baseline_score==2&&s.baseline_ua_score==1&&s.pairs==8&&s.scored_pairs==3&&s.invalid_pairs==4&&s.query_count==5&&!s.complete&&!s.ranked_moves&&!p.checkpoint.available&&p.checkpoint.best.candidate_index==spr_no_id&&p.packets.enumeration_complete&&p.packets.completed_packets==1&&p.packets.attempted_packets==2&&p.packets.last_begin==4&&p.packets.last_end==8&&batch.failed==1&&batch.succeeded==7&&!batch.cancelled&&fs.unchanged(source));
    // The first packet has no claimed strict winner. A real scored strict
    // candidate in the FAILED second packet is deliberately not salvaged.
    CHECK(b.candidates[1].attempted&&b.candidates[1].valid&&!b.candidates[1].scored&&b.candidates[1].problem==errc::resource_limit&&b.candidates[3].scored&&b.candidates[3].score==1&&!tiny.current()&&b.ranks[0].candidate_index==spr_no_id);joined(b,source);
  }CHECK(!control.current()&&!tiny.current());}

larch3::workspace_options resident_options(uint64_t output=32*mib){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=512*mib;o.controller_bytes=16*mib;o.working_bytes=o.score_bytes=8*mib;o.output_bytes=output;o.max_nodes=128;o.max_edges=512;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;o.max_active_sites=8;o.max_node_site_work=1000000;return o;}
bool drained(const larch3::resident_spr_checkpoint_report& r){if(r.controller.current_bytes||r.main_working.current_bytes)return false;for(unsigned i=0;i<4;++i)if(r.lane_working[i].current_bytes||r.lane_scoring[i].current_bytes)return false;return true;}
template<class Call>void rejected(larch3::workspace& w,memory_budget& main,larch3::object_handle source,Call call,errc code,bool cheap){error e{};larch3::workspace_snapshot before{},after{};REQUIRE(w.list_objects(before,e));const auto* graph=w.graph_view(source,e);REQUIRE(graph);fitch_test::frozen fs{*graph};const auto memory=observe(main);CHECK(!call(e)&&e.code==code);CHECK(w.list_objects(after,e)&&before.graph_count==after.graph_count&&before.load_count==after.load_count&&before.reserved_bytes==after.reserved_bytes&&before.private_owned_bytes==after.private_owned_bytes&&main.current()==memory.current&&w.graph_view(source,e)==graph&&payload(fs,*graph));if(cheap)CHECK(same(memory,observe(main)));}
void resident_guards(const char* path,const char* dag_path,uint64_t output){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,resident_options(output)},foreign{main,resident_options(output)};larch3::object_handle source{},dag{};REQUIRE(w.load("source",path,source,e)&&w.load("dag",dag_path,dag,e));
    const auto fail=[&](const char* name,larch3::object_handle input,larch3::spr_checkpoint_options operation,errc code,bool cheap){rejected(w,main,source,[&](error& err){auto out=source;larch3::resident_spr_checkpoint_report r{};const auto okay=w.spr_checkpoint(name,input,operation,out,r,err);CHECK(!r.published&&handle(out,source)&&!r.output.current_bytes&&drained(r));return okay;},code,cheap);};
    auto stale=source;++stale.generation;auto other=source;other.owner=&foreign;fail("bad",stale,{3,28,5,2},errc::invalid_graph,true);fail("bad",other,{3,28,5,2},errc::invalid_graph,true);fail("source",source,{3,28,5,2},errc::invalid_graph,true);fail("bad",source,{0,28,5,2},errc::invalid_graph,true);fail("bad",source,{3,28,5,0},errc::invalid_graph,true);fail("bad",source,{3,28,__UINT64_MAX__,2},errc::overflow,true);fail("bad",dag,{3,28,5,2},errc::unsupported,false);fail("cap",source,{3,27,5,2},errc::resource_limit,false);
    // A no-winner window succeeds even with OUTPUT1 and creates no baseline
    // substitute. The caller's existing public owner/handle stays unchanged.
    {auto out=source;larch3::resident_spr_checkpoint_report r{};const auto count=w.object_count();REQUIRE(w.spr_checkpoint("no_winner",source,{3,28,5,1},out,r,e));CHECK(r.scanned&&!r.checkpoint.available&&!r.verified&&!r.improved&&!r.published&&handle(out,source)&&w.object_count()==count&&!r.output.current_bytes&&drained(r));}
    if(output==1){rejected(w,main,source,[&](error& err){auto out=source;larch3::resident_spr_checkpoint_report r{};const auto okay=w.spr_checkpoint("quota",source,{3,28,5,2},out,r,err);CHECK(r.scanned&&r.checkpoint.available&&r.checkpoint.best.score==3&&!r.verified&&!r.published&&handle(out,source)&&!r.output.current_bytes&&drained(r));return okay;},errc::resource_limit,false);}
    else{larch3::object_handle previous{};larch3::resident_spr_checkpoint_report first{};REQUIRE(w.spr_checkpoint("previous",source,{3,28,5,2},previous,first,e));const auto* owned=w.graph_view(previous,e);REQUIRE(owned&&first.published&&first.verified);fitch_test::frozen preserved{*owned};const auto* stable=&owned->nodes[owned->root];
      for(unsigned kind=0;kind<2;++kind){auto out=previous;larch3::resident_spr_checkpoint_report r{};const bool okay=w.spr_checkpoint(kind?"next":"previous",source,kind?larch3::spr_checkpoint_options{3,27,5,2}:larch3::spr_checkpoint_options{3,28,5,2},out,r,e);CHECK(!okay&&e.code==(kind?errc::resource_limit:errc::invalid_graph)&&!r.published&&handle(out,previous)&&preserved.unchanged(*owned)&&&owned->nodes[owned->root]==stable&&w.graph_view(previous,e)==owned&&drained(r));}
      auto out=previous;larch3::resident_spr_checkpoint_report r{};REQUIRE(w.spr_checkpoint("another_no_winner",source,{3,28,5,1},out,r,e));CHECK(!r.published&&handle(out,previous)&&preserved.unchanged(*owned));REQUIRE(w.drop_graph(previous,e));
    }
  }CHECK(!main.current()&&!main.scratch_current());}
}
int main(){char directory[]="/tmp/ogi-spr-checkpoint-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{},dag[512]{};snprintf(path,sizeof path,"%s/tree.pb",directory);snprintf(dag,sizeof dag,"%s/dag.pb",directory);{memory_budget memory{32*mib},writer{mib};graph tree{},source_dag{};error e{};if(!ct::selected_tree(tree,options(&memory),e)||!ct::emit(source_dag,options(&memory),e)||!save_native(tree,path,writer,e)||!save_native(source_dag,dag,writer,e))return 1;}
  native_admission();cap_or_stop(false,false);cap_or_stop(true,false);cap_or_stop(false,true);failed_packet();resident_guards(path,dag,32*mib);resident_guards(path,dag,1);CHECK(!unlink(path)&&!unlink(dag)&&!rmdir(directory));if(!failures)puts("verified packet-prefix checkpoint guards preserve strict ranks, joined rollback and previous public owners on real failures");return failures?1:0;}
