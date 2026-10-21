#include "retained_subdag_fixture.hpp"
#include "fragment_spr_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace rt=retained_test;
namespace sf=subdags_test;
namespace sd=subdag_test;
namespace fs=fragment_spr_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resident fragment merger assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
constexpr larch3::object_handle sentinel{99,777,nullptr};
bool equal(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
struct charge{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same(larch3::resident_merge_budget a,larch3::resident_merge_budget b){return a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes;}
bool same(retained_subdag_state a,retained_subdag_state b){return a.intent_count==b.intent_count&&a.matched_intents==b.matched_intents&&a.reconciled_prefix_nodes==b.reconciled_prefix_nodes&&a.dirty==b.dirty;}
bool same_native(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&same(a.retained,b.retained)&&same(a.merger,b.merger)&&a.problem==b.problem&&a.problem_offset==b.problem_offset;}
bool kind(const larch3::workspace& w,larch3::object_handle handle,larch3::object_kind wanted){error err{};larch3::workspace_snapshot all{};if(!w.list_objects(all,err))return false;for(uint64_t i=0;i<all.graph_count;++i)if(equal(all.graphs[i].handle,handle))return all.graphs[i].kind==wanted;return false;}
sd::model whole(){auto value=rt::abc();value.arcs[3].weight=11;value.arcs[5].weight=14;value.arcs[28].weight=-3.5f;return value;}
bool begin(larch3::workspace& w,larch3::object_handle base,larch3::merger_handle& h,error& err){larch3::resident_merger_begin_report report{};return w.begin_merger("builder",base,h,report,err);}
uint64_t root(const graph& tree){for(uint64_t n=1;n<tree.nodes.size();++n)if(tree.nodes[n].kind==node_kind::inner&&fitch_test::base(tree,n,1)==0&&fitch_test::base(tree,n,2)==0&&fitch_test::base(tree,n,3)==3)return n;return sd::none;}
uint64_t b_edge(const graph& source){for(uint64_t e=0;e<source.edges.size();++e){const auto n=source.edges[e].child;if(fitch_test::base(source,n,1)==0&&fitch_test::base(source,n,2)==1&&fitch_test::base(source,n,3)==0)return e;}return sd::none;}
struct inputs{larch3::object_handle base{},source{},parent{},fragment{},b{},c{};};
bool prepare(larch3::workspace& w,const char* const* paths,inputs& in,error& err,bool empty=false){larch3::resident_extraction_report extracted{};
  if(!w.load("base",paths[0],in.base,err)||!w.load("source",paths[empty?4:1],in.source,err)||!w.sample("parent",in.source,1979,12,in.parent,err))return false;
  const auto* tree=w.graph_view(in.parent,err);if(!tree)return false;const auto n=root(*tree);
  if(n==sd::none||!w.extract_clade("fragment",in.parent,n,in.fragment,extracted,err))return false;
  const auto* fragment=w.graph_view(in.fragment,err);if(!fragment)return false;
  CHECK(n==6&&extracted.source_node==6&&extracted.source_parent==4&&extracted.output_nodes==4&&extracted.output_edges==3&&extracted.output_mutations==(empty?3u:4u)&&
    extracted.boundary_entries==(empty?0u:1u)&&fragment->nodes[0].genome.count==(empty?0u:1u)&&kind(w,in.fragment,larch3::object_kind::anchored_fragment));
  return w.load("b",paths[2],in.b,err)&&w.load("c",paths[3],in.c,err);
}
bool stage(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,larch3::object_handle fragment,larch3::resident_merger_fragment_report& report,error& err){
  const auto* source=w.graph_view(fragment,err);if(!source)return false;fitch_test::frozen frozen{*source};const auto history=observe(main);const auto count=w.object_count(),reserved=w.reserved_bytes();
  const auto okay=w.stage_merger_fragment(h,fragment,report,err);CHECK(frozen.unchanged(*source)&&same(history,observe(main))&&w.object_count()==count&&w.reserved_bytes()==reserved);
  if(okay)CHECK(equal(report.source,fragment)&&report.stage.attempted&&report.stage.local_staged&&report.stage.retained&&report.stage.source_nodes==4&&report.stage.source_edges==3&&
    report.stage.work.local_nodes==3&&report.stage.work.internal_edges==2&&report.stage.work.projection.edges==3&&report.stage.intent_count==report.stage.intent_index+1&&
    report.stage.problem==errc::none&&!report.cancelled&&report.status.phase==larch3::merger_phase::staged&&report.stage.total_ns<=report.total_ns);return okay;
}
void inventory(larch3::workspace& w,larch3::merger_handle h){error err{};larch3::workspace_snapshot all{};larch3::merger_stats status{};REQUIRE(w.list_objects(all,err)&&w.inspect_merger(h,status,err));
  CHECK(all.has_merger&&same_native(all.merger.status,status)&&all.graph_count==w.object_count()&&all.owned_bytes==all.main_owned_bytes+all.private_owned_bytes+all.run_owned_bytes+status.merger.current_bytes&&
    all.reserved_bytes==all.main_reserved_bytes+all.private_reserved_bytes+all.run_reserved_bytes+status.merger.limit_bytes&&status.owned_bytes==all.owned_bytes&&status.reserved_bytes==all.reserved_bytes);}
void publication(larch3::workspace& w,larch3::object_handle out,const larch3::resident_merger_prepared_publish_report& r,bool hit,bool grown){error err{};const auto* graph=w.graph_view(out,err);REQUIRE(graph);const auto& c=r.common;
  CHECK(c.published&&c.snapshot_attempted&&c.snapshot_complete&&c.validated&&c.reconciliation.ready&&!c.reconciliation.waiting&&c.status.phase==larch3::merger_phase::ready&&c.status.retained.intent_count==2&&
    c.output_nodes==(grown?17u:15u)&&c.output_edges==(grown?32u:23u)&&c.output_mutations==(grown?38u:23u)&&c.output_alleles==c.output_mutations&&c.validation.nodes_checked==c.output_nodes&&c.validation.edges_checked==c.output_edges&&
    c.output.current_bytes==graph->memory->current()&&c.merge.graphs_added==(grown?2u:1u)&&c.merge.source_nodes==(grown?23u:11u)&&c.merge.source_edges==(grown?27u:12u)&&!c.merge.fragment_calls&&
    r.plan.attempted&&r.plan.valid&&r.plan.hit==hit&&r.plan.built==!hit&&r.plan.source_nodes==c.output_nodes&&r.plan.source_edges==c.output_edges&&r.plan.plan_bytes>0);
}
void science(const char* const* paths,storage_backend pool,uint32_t workers,bool empty){auto options=larch3_test::options(pool,workers);memory_budget main{64*sd::mib},scratch{32*sd::mib};error err{};
  {larch3::workspace w{main,options};inputs in{};REQUIRE(prepare(w,paths,in,err,empty));larch3::merger_handle h{};REQUIRE(begin(w,in.base,h,err)&&w.drop_graph(in.base,err)&&w.drop_graph(in.source,err)&&w.drop_graph(in.parent,err));
    larch3::resident_merger_fragment_report staged{};REQUIRE(stage(w,main,h,in.fragment,staged,err)&&w.drop_graph(in.fragment,err));CHECK(staged.stage.intent_index==0&&staged.status.retained.intent_count==1);
    const auto history=observe(main);const auto reserved=w.reserved_bytes();auto untouched=sentinel;larch3::resident_merger_prepared_publish_report waiting{};REQUIRE(w.publish_merger_prepared("first",h,untouched,waiting,err));
    CHECK(equal(untouched,sentinel)&&waiting.common.reconciliation.waiting&&!waiting.common.published&&!waiting.common.snapshot_attempted&&!waiting.plan.attempted&&!waiting.common.output.current_bytes&&
      !waiting.common.reconciliation.work.context_attachments&&same(history,observe(main))&&w.reserved_bytes()==reserved);larch3::object_handle absent{};CHECK(!w.lookup("first",absent,err));
    larch3::resident_merger_stage_report b{};REQUIRE(w.stage_merger(h,in.b,b_edge(*w.graph_view(in.b,err)),b,err)&&w.drop_graph(in.b,err));CHECK(b.stage.intent_index==1&&b.stage.intent_count==2);
    larch3::object_handle first{};larch3::resident_merger_prepared_publish_report initial{};REQUIRE(w.publish_merger_prepared("first",h,first,initial,err));publication(w,first,initial,false,false);
    CHECK(initial.common.reconciliation.work.context_attachments==2);fitch_test::frozen frozen{*w.graph_view(first,err)};
    larch3::object_handle twin{};larch3::resident_merger_prepared_publish_report hit{};REQUIRE(w.publish_merger_prepared("twin",h,twin,hit,err));publication(w,twin,hit,true,false);
    CHECK(hit.plan.plan_bytes==initial.plan.plan_bytes&&frozen.unchanged(*w.graph_view(first,err))&&sd::science(*w.graph_view(twin,err),rt::ab(),scratch,err));REQUIRE(w.drop_graph(twin,err));
    larch3::resident_merger_add_report added{};REQUIRE(w.add_merger(h,in.c,added,err)&&w.drop_graph(in.c,err));CHECK(added.status.nodes==17&&added.status.edges==30&&added.status.retained.dirty);
    larch3::object_handle last{};larch3::resident_merger_prepared_publish_report grown{};REQUIRE(w.publish_merger_prepared("last",h,last,grown,err));publication(w,last,grown,false,true);
    CHECK(grown.plan.invalidated&&grown.common.reconciliation.processed_intents==2&&grown.common.reconciliation.work.context_attachments==2&&frozen.unchanged(*w.graph_view(first,err)));fitch_test::frozen last_frozen{*w.graph_view(last,err)};inventory(w,h);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));CHECK(!retired.released.current_bytes&&retired.status.merger.current_bytes>=grown.plan.plan_bytes&&
      frozen.unchanged(*w.graph_view(first,err))&&last_frozen.unchanged(*w.graph_view(last,err)));
    // Check both exclusive OUTPUT ledgers before the dense oracle charges copies.
    CHECK(sd::science(*w.graph_view(first,err),rt::ab(),scratch,err)&&sd::science(*w.graph_view(last,err),whole(),scratch,err));w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void rejected(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,larch3::object_handle source,bool cancelled=false){error err{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,err));const auto history=observe(main);const auto reserved=w.reserved_bytes(),count=w.object_count();larch3::resident_merger_fragment_report report{};
  CHECK(!w.stage_merger_fragment(h,source,report,err)&&equal(report.source,source)&&!report.stage.attempted&&!report.stage.local_staged&&!report.stage.retained&&report.cancelled==cancelled&&
    same(history,observe(main))&&w.reserved_bytes()==reserved&&w.object_count()==count);REQUIRE(w.inspect_merger(h,after,err));CHECK(same_native(before,after));}
void cheap_slots_stop(const char* const* paths){auto options=larch3_test::options(storage_backend::chain,1);ogi::stop_source stop{};options.cancellation=stop.get_token();memory_budget main{64*sd::mib};error err{};
  {larch3::workspace w{main,options};inputs in{};REQUIRE(prepare(w,paths,in,err,true));larch3::merger_handle h{};REQUIRE(begin(w,in.base,h,err));
    larch3::object_handle compact{};REQUIRE(w.load("loaded_compact",paths[5],compact,err));rejected(w,main,h,compact);rejected(w,main,h,in.parent);rejected(w,main,h,in.base);
    larch3::object_handle stale{};REQUIRE(w.load("stale",paths[0],stale,err)&&w.drop_graph(stale,err));rejected(w,main,h,stale);rejected(w,main,h,{});
    // Empty UA remains anchored: the ordinary API cannot silently accept it.
    larch3::resident_merger_add_report ordinary{};CHECK(!w.add_merger(h,in.fragment,ordinary,err)&&!ordinary.input.attempted);
    larch3::object_handle filler{};while(w.object_count()<16){char name[32]{};snprintf(name,sizeof name,"fill_%llu",(unsigned long long)w.object_count());REQUIRE(w.load(name,paths[0],filler,err));}
    larch3::resident_merger_fragment_report staged{};REQUIRE(stage(w,main,h,in.fragment,staged,err));CHECK(w.object_count()==16);REQUIRE(w.drop_graph(filler,err));const auto old=filler;
    REQUIRE(w.load("reused",paths[0],filler,err));CHECK(filler.slot==old.slot&&filler.generation>old.generation);rejected(w,main,h,old);
    REQUIRE(stop.request_stop());rejected(w,main,h,in.fragment,true);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));const auto history=observe(main);larch3::resident_merger_fragment_report dead{};
    CHECK(!w.stage_merger_fragment(h,in.fragment,dead,err)&&!dead.stage.attempted&&same(history,observe(main)));w.clear();
  }CHECK(!main.current());
}
void quota_and_poison(const char* const* paths,bool enough){auto options=larch3_test::options(storage_backend::cdra,4);options.controller_bytes=16*sd::mib;options.aggregate_bytes=128*sd::mib-!enough;memory_budget main{64*sd::mib};error err{};
  {larch3::workspace w{main,options};inputs in{};REQUIRE(prepare(w,paths,in,err)&&w.drop_graph(in.source,err)&&w.drop_graph(in.parent,err));CHECK(w.reserved_bytes()==96*sd::mib);
    larch3::merger_handle h{777,nullptr};larch3::resident_merger_begin_report opened{};const auto history=observe(main);
    if(!enough){CHECK(!w.begin_merger("builder",in.base,h,opened,err)&&err.code==errc::resource_limit&&h.generation==777&&!h.owner&&!opened.initialized&&same(history,observe(main)));}
    else{REQUIRE(w.begin_merger("builder",in.base,h,opened,err));CHECK(w.reserved_bytes()==128*sd::mib);larch3::resident_merger_fragment_report staged{};REQUIRE(stage(w,main,h,in.fragment,staged,err));
      auto out=sentinel;larch3::resident_merger_prepared_publish_report refused{};CHECK(!w.publish_merger_prepared("out",h,out,refused,err)&&err.code==errc::resource_limit&&equal(out,sentinel)&&!refused.common.reconciliation.attempted&&!refused.plan.attempted&&w.reserved_bytes()==128*sd::mib);}
    w.clear();
  }CHECK(!main.current());
  if(!enough)return;options.aggregate_bytes=512*sd::mib;options.max_nodes=11;memory_budget scratch{32*sd::mib};
  {larch3::workspace w{main,options};inputs in{};REQUIRE(w.load("base",paths[0],in.base,err)&&w.load("source",paths[1],in.source,err)&&w.sample("parent",in.source,1979,12,in.parent,err));larch3::resident_extraction_report extracted{};
    REQUIRE(w.extract_clade("fragment",in.parent,root(*w.graph_view(in.parent,err)),in.fragment,extracted,err));larch3::merger_handle h{};REQUIRE(begin(w,in.base,h,err));larch3::object_handle old{};larch3::resident_merger_prepared_publish_report initial{};REQUIRE(w.publish_merger_prepared("old",h,old,initial,err));fitch_test::frozen frozen{*w.graph_view(old,err)};
    larch3::resident_merger_fragment_report failed{};CHECK(!w.stage_merger_fragment(h,in.fragment,failed,err)&&err.code==errc::resource_limit&&failed.stage.attempted&&!failed.stage.local_staged&&!failed.stage.retained&&failed.stage.problem==err.code&&failed.status.phase==larch3::merger_phase::failed);
    rejected(w,main,h,in.fragment);larch3::resident_merger_retire_report retired{};const auto stale=h;REQUIRE(w.retire_merger(h,retired,err));CHECK(!retired.released.current_bytes&&frozen.unchanged(*w.graph_view(old,err))&&sd::science(*w.graph_view(old,err),sd::base(),scratch,err));
    REQUIRE(begin(w,in.base,h,err));CHECK(h.generation>stale.generation);larch3::resident_merger_fragment_report stale_stage{};CHECK(!w.stage_merger_fragment(stale,in.fragment,stale_stage,err)&&!stale_stage.stage.attempted);w.clear();
  }CHECK(!main.current()&&!scratch.current());
}
void held_run(const char* const* paths){auto options=larch3_test::options(storage_backend::cdra,4);memory_budget main{64*sd::mib};error err{};
  {larch3::workspace w{main,options};inputs in{};REQUIRE(prepare(w,paths,in,err));constexpr uint64_t roots[]{1,1,1,1};larch3::run_handle run{};REQUIRE(w.begin_run("run",in.parent,roots,4,2,1,2718,run,err));const auto* view=w.search_view(run,err);REQUIRE(view&&view->atlas());
    larch3::run_stats before{},after{};REQUIRE(w.inspect(run,before,err));charge history[14]{};const graph* projections[4]{},*outputs[4]{};history[0]=observe(*view->atlas()->memory());history[1]=observe(view->metrics().merge_budget);
    for(unsigned i=0;i<4;++i){projections[i]=view->projection(i);outputs[i]=view->output(i);for(unsigned p=0;p<3;++p)history[2+i*3+p]=observe(view->graph_budget(i,p));}
    const auto current=main.current();larch3::merger_handle h{};REQUIRE(begin(w,in.base,h,err));larch3::resident_merger_fragment_report staged{};larch3::resident_merger_stage_report b{};
    REQUIRE(stage(w,main,h,in.fragment,staged,err)&&w.stage_merger(h,in.b,b_edge(*w.graph_view(in.b,err)),b,err));larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};REQUIRE(w.publish_merger_prepared("out",h,out,published,err));
    REQUIRE(w.inspect(run,after,err));CHECK(w.search_view(run,err)==view&&before.phase==after.phase&&before.completed_waves==after.completed_waves&&before.completed_trials==after.completed_trials&&before.query_count==after.query_count&&
      after.reserved_bytes==before.reserved_bytes+options.merge_bytes+options.output_bytes&&after.owned_bytes==before.owned_bytes+(main.current()-current)+published.common.status.merger.current_bytes+published.common.output.current_bytes);
    CHECK(same(history[0],observe(*view->atlas()->memory()))&&same(history[1],observe(view->metrics().merge_budget)));for(unsigned i=0;i<4;++i){CHECK(projections[i]==view->projection(i)&&outputs[i]==view->output(i));for(unsigned p=0;p<3;++p)CHECK(same(history[2+i*3+p],observe(view->graph_budget(i,p))));}inventory(w,h);w.clear();
  }CHECK(!main.current());
}
void producers(const char* path,storage_backend pool,uint32_t workers){auto options=larch3_test::options(pool,workers);memory_budget main{64*sd::mib};error err{};
  {larch3::workspace w{main,options};larch3::object_handle base{},parent{},fragment{};REQUIRE(w.load("base",path,base,err)&&w.sample("parent",base,1979,12,parent,err));larch3::resident_extraction_report extracted{};REQUIRE(w.extract_clade("fragment",parent,2,fragment,extracted,err));const auto* source=w.graph_view(fragment,err);REQUIRE(source);fitch_test::frozen original{*source};
    const larch3::object_handle requests[]{fragment,fragment};larch3::object_handle moved[4]{},assigned[4]{};larch3::resident_spr_report spr{};REQUIRE(w.spr_trees("moved",requests,2,2718,12,1,moved,spr,err));CHECK(spr.published==2&&spr.search.workers_used==(workers==1?1u:2u));
    fs::model models[2]{};for(unsigned i=0;i<2;++i)CHECK(fs::replay(*source,2718,12+i,1,options.attempts,spr.jobs[i],models[i])&&fs::exact_output(*source,models[i],*w.graph_view(moved[i],err),spr.jobs[i].final_score,spr.jobs[i].final_ua_score)&&kind(w,moved[i],larch3::object_kind::anchored_fragment));CHECK(original.unchanged(*source));
    const larch3::resident_fitch_request fitch_requests[]={{moved[0],"assigned0"},{moved[1],"assigned1"}};larch3::resident_fitch_report fitch{};REQUIRE(w.fitch_trees(fitch_requests,2,assigned,fitch,err));CHECK(fitch.count==2&&fitch.published==2&&!fitch.controller.current_bytes);
    for(unsigned i=0;i<2;++i)CHECK(kind(w,assigned[i],larch3::object_kind::anchored_fragment)&&larch3_test::exact_assignment(*w.graph_view(moved[i],err),*w.graph_view(assigned[i],err))&&fs::exact_output(*source,models[i],*w.graph_view(assigned[i],err),spr.jobs[i].final_score,spr.jobs[i].final_ua_score));
    // This is an integration comparison; the independent replay above owns
    // move/score/assignment science, and literal A/B/C tests own merge science.
    larch3::object_handle control{};larch3::resident_fragment_final_report final{};REQUIRE(w.merge_fragments_final("control",base,assigned,2,control,final,err));fitch_test::frozen control_frozen{*w.graph_view(control,err)};
    larch3::merger_handle h{};REQUIRE(begin(w,base,h,err));for(unsigned i=0;i<2;++i){larch3::resident_merger_fragment_report report{};REQUIRE(w.stage_merger_fragment(h,assigned[i],report,err));CHECK(report.stage.retained&&report.stage.intent_index==i);}
    REQUIRE(w.drop_graph(base,err)&&w.drop_graph(parent,err)&&w.drop_graph(fragment,err));for(unsigned i=0;i<2;++i)REQUIRE(w.drop_graph(moved[i],err)&&w.drop_graph(assigned[i],err));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report published{};REQUIRE(w.publish_merger_prepared("out",h,out,published,err));CHECK(published.common.validated&&published.common.published&&published.common.status.retained.intent_count==2&&
      control_frozen.unchanged(*w.graph_view(control,err))&&larch3_test::same_graph(*w.graph_view(control,err),*w.graph_view(out,err)));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,err));CHECK(!retired.released.current_bytes&&control_frozen.unchanged(*w.graph_view(control,err)));w.clear();
  }CHECK(!main.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-merger-fragment-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char names[7][512]{};const char* paths[7]{};
  for(unsigned i=0;i<7;++i){snprintf(names[i],sizeof names[i],"%s/input%u.pb",directory,i);paths[i]=names[i];memory_budget memory{32*sd::mib};graph source{};error err{};
    if(i==6){if(!fs::fixture(source,{.memory=&memory},err)||!save_native(source,paths[i],memory,err))return 1;continue;}
    auto first=sf::first();if(i==4||i==5)first.state[4][0]=0;auto literal=i==0?sd::base():i==1||i==4?sd::without_second_parent(first):i==2?sf::second():i==3?rt::third():sd::selected(first,8);
    if(!sd::tiny::emit(literal,source,{.memory=&memory},err)||!save_native(source,paths[i],memory,err))return 1;
  }
  science(paths,storage_backend::chain,1,false);science(paths,storage_backend::cdra,4,true);cheap_slots_stop(paths);quota_and_poison(paths,false);quota_and_poison(paths,true);held_run(paths);
  producers(paths[6],storage_backend::chain,1);producers(paths[6],storage_backend::cdra,4);for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("resident compact fragment retained handoff/science/lifetime/admission/producer tests passed");return failures?1:0;
}
