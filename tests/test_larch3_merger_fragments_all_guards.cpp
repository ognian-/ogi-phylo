#include "fragment_collect_all_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_spr.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace fa=fragment_all_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"fragment ALL guard assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_ledger(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&
  a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool same_owner(const larch3::merger_stats& a,const larch3::merger_stats& b){return a.handle.owner==b.handle.owner&&
  a.handle.generation==b.handle.generation&&a.phase==b.phase&&a.nodes==b.nodes&&a.edges==b.edges&&
  a.problem==b.problem&&a.problem_offset==b.problem_offset&&a.retained.dirty==b.retained.dirty&&
  a.retained.intent_count==b.retained.intent_count&&a.retained.matched_intents==b.retained.matched_intents&&
  a.retained.reconciled_prefix_nodes==b.retained.reconciled_prefix_nodes&&a.merger.current_bytes==b.merger.current_bytes&&
  a.merger.peak_bytes==b.merger.peak_bytes&&a.merger.allocations==b.merger.allocations&&
  a.merger.tracked_copy_bytes==b.merger.tracked_copy_bytes&&a.merger.scratch_peak_bytes==b.merger.scratch_peak_bytes;}
bool seed(larch3::workspace& w,const char* const* paths,larch3::merger_handle& h,error& e,unsigned variant=0){
  const unsigned first=variant==1?3:variant==2?5:0;
  larch3::object_handle c{},g{};larch3::resident_merger_begin_report b{};larch3::resident_merger_add_report a{};
  return w.load("baseC",paths[first],c,e)&&w.load("baseG",paths[first+1],g,e)&&
    w.begin_merger("builder",c,h,b,e)&&w.add_merger(h,g,a,e)&&w.drop_graph(c,e)&&w.drop_graph(g,e);
}
bool extract(larch3::workspace& w,const char* path,const char* name,larch3::object_handle& fragment,error& e,bool full=false){
  larch3::object_handle source{},parent{};larch3::resident_extraction_report r{};
  return w.load("temporary",path,source,e)&&w.sample("parent",source,1979,12,parent,e)&&
    w.extract_clade(name,parent,full?1:2,fragment,r,e)&&w.drop_graph(source,e)&&w.drop_graph(parent,e);
}
void released(const larch3::resident_merger_fragments_all_report& r){
  CHECK(r.caller_report_bytes==sizeof(r)&&!r.controller.current_bytes);
  for(size_t i=0;i<r.count&&i<4;++i)CHECK(!r.working[i].current_bytes&&!r.assigned[i].current_bytes);
  CHECK(!r.phase.preparation.attempted&&!r.phase.preparation.prepared&&!r.phase.sampling.submitted&&
    !r.phase.sampling.aggregate_reserved_bytes&&!r.phase.sample_seed&&!r.phase.published);
}
void reject(larch3::workspace& w,memory_budget& main,larch3::merger_handle h,const larch3::object_handle* sources,
            size_t count,uint64_t start=12,uint64_t radius=3,uint64_t cap=28,bool cancelled=false){
  error e{};larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
  const auto saved=observe(main);const auto reservation=w.reserved_bytes();larch3::resident_merger_fragments_all_report r{};
  CHECK(!w.collect_merger_fragments_all(h,sources,count,start,radius,cap,r,e)&&!r.attempted&&!r.completed&&
    r.cancelled==cancelled&&!r.fragment_calls&&!r.baseline_added&&!r.alternatives_added&&!r.baseline_score_batch.started&&
    !r.baseline_batch.started&&!r.phase.search.started&&same_ledger(saved,observe(main))&&w.reserved_bytes()==reservation);
  REQUIRE(w.inspect_merger(h,after,e));CHECK(same_owner(before,after));released(r);
}
template<class T>struct metadata_loan{
  T& target;T original;
  metadata_loan(T& at,T value):target{at},original{at}{target=value;}
  ~metadata_loan(){target=original;}
};

void cheap_and_metadata(const char* const* paths){
  auto o=larch3_test::options(storage_backend::chain,1);memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(seed(w,paths,h,e));
    larch3::object_handle f{},ordinary{},tree{},dead{};
    REQUIRE(extract(w,paths[0],"fragment",f,e)&&w.load("ordinary",paths[0],ordinary,e)&&
      w.sample("ordinary_tree",ordinary,1979,12,tree,e)&&w.load("dead",paths[0],dead,e)&&w.drop_graph(dead,e));
    reject(w,main,h,nullptr,1);reject(w,main,h,reinterpret_cast<const larch3::object_handle*>(uintptr_t{1}),0);
    reject(w,main,h,reinterpret_cast<const larch3::object_handle*>(uintptr_t{1}),5);
    const larch3::object_handle bad[]{ordinary,tree,dead,{}};
    for(auto source:bad)reject(w,main,h,&source,1);
    const larch3::object_handle requests[]{f,f};
    reject(w,main,h,requests,2,12,0);reject(w,main,h,requests,2,12,3,0);
    reject(w,main,h,requests,2,__UINT64_MAX__);reject(w,main,h,requests,2,12,3,__UINT64_MAX__);
    reject(w,main,h,requests,2,12,3,uint64_t(__INT64_MAX__)/4);
    const auto* donor=w.graph_view(f,e);REQUIRE(donor);fitch_test::frozen original{*donor};const auto donor_ledger=observe(*donor->memory);
    // TWO explicitly labelled TEST-ONLY faults in genuinely extracted owned
    // metadata. Never forge category/counts; RAII restores before any return.
    auto& writable=*const_cast<graph*>(donor);
    {metadata_loan loan{writable.finalized,false};reject(w,main,h,&f,1);}
    {metadata_loan loan{writable.root,uint64_t{1}};reject(w,main,h,&f,1);}
    CHECK(original.unchanged(*donor)&&same_ledger(donor_ledger,observe(*donor->memory)));
    // Existing ordinary-input APIs cannot silently reinterpret the anchor.
    larch3::resident_merger_add_report old{};const auto saved=observe(main);
    CHECK(!w.add_merger(h,f,old,e)&&!old.input.attempted&&same_ledger(saved,observe(main)));
    larch3::resident_merger_fragment_report staged{};REQUIRE(w.stage_merger_fragment(h,f,staged,e));
    CHECK(staged.status.retained.dirty);reject(w,main,h,&f,1);w.clear();
  }CHECK(!main.current());
}

void prestop_and_score_guard(const char* const* paths,bool stop_case){
  auto o=larch3_test::options(storage_backend::cdra,4);ogi::stop_source stop{};o.cancellation=stop.get_token();
  if(!stop_case)o.max_node_site_work=1;
  memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle f{};
    REQUIRE(seed(w,paths,h,e)&&extract(w,paths[0],"fragment",f,e));
    if(stop_case){REQUIRE(stop.request_stop());reject(w,main,h,&f,1,12,3,28,true);}
    else{larch3::merger_stats before{},after{};REQUIRE(w.inspect_merger(h,before,e));
      const auto current=main.current();larch3::resident_merger_fragments_all_report r{};
      CHECK(!w.collect_merger_fragments_all(h,&f,1,12,3,28,r,e)&&r.attempted&&!r.completed&&
        r.baseline_score_batch.started&&r.baseline_score_batch.failed==1&&!r.baseline_batch.started&&
        !r.fragment_calls&&!r.baseline_added&&!r.alternatives_added&&!r.phase.search.started&&main.current()==current);
      REQUIRE(w.inspect_merger(h,after,e));CHECK(same_owner(before,after));released(r);}
    w.clear();
  }CHECK(!main.current());
}

void alias_empty_and_last_id(const char* const* paths,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle c{},a{};
    REQUIRE(seed(w,paths,h,e)&&extract(w,paths[0],"C",c,e)&&extract(w,paths[2],"A",a,e));
    const auto* cg=w.graph_view(c,e);const auto* ag=w.graph_view(a,e);REQUIRE(cg&&ag);
    CHECK(cg->nodes[0].genome.count==1&&!ag->nodes[0].genome.count);
    fitch_test::frozen cs{*cg},as{*ag};const auto source_current=cg->memory->current()+ag->memory->current();
    larch3::resident_merger_fragments_all_report r{};r.sources[0]=c;r.sources[1]=a;
    REQUIRE(w.collect_merger_fragments_all(h,r.sources,2,__UINT64_MAX__-1,1,8,r,e));
    CHECK(equal(r.sources[0],c)&&equal(r.sources[1],a)&&r.completed&&r.baseline_added==2&&!r.alternatives_added&&
      r.fragment_calls==2&&r.fragment_successes==2&&!r.fragment_failures&&r.context_work.context_attachments==4&&
      r.baseline_score_batch.succeeded==2&&r.baseline_batch.succeeded==2&&
      r.baseline_score[0].score==5&&r.baseline_score[0].ua_score==1&&r.baseline_score[1].score==4&&!r.baseline_score[1].ua_score&&
      r.baseline[0].score==5&&r.baseline[0].ua_score==1&&r.baseline[1].score==4&&!r.baseline[1].ua_score&&
      r.phase.jobs[1].id==__UINT64_MAX__&&r.phase.search_source_current_bytes==source_current&&
      r.baseline_source_current_bytes==source_current&&!r.last.eligible&&!r.last.batch.started&&
      r.merge.graphs_added==2&&r.merge.source_nodes==24&&r.merge.source_edges==22&&cs.unchanged(*cg)&&as.unchanged(*ag));
    for(unsigned i=0;i<2;++i)CHECK(equal(r.phase.jobs[i].source,r.sources[i])&&r.phase.jobs[i].search.query_count==1&&
      r.phase.jobs[i].search.pairs==8&&!r.phase.jobs[i].search.ranked_moves&&r.baseline[i].verified&&r.baseline[i].added);
    released(r);REQUIRE(w.drop_graph(c,e)&&w.drop_graph(a,e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("survivor",h,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(g->nodes.size()==16&&g->edges.size()==21&&g->mutations.size()==15&&validate_semantics(*g,{.memory=&scratch},e));w.clear();
  }CHECK(!main.current());
}

void incomplete_prefix(const char* const* paths,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle f{};
    REQUIRE(seed(w,paths,h,e)&&extract(w,paths[0],"fragment",f,e));const auto* donor=w.graph_view(f,e);REQUIRE(donor);
    fitch_test::frozen source{*donor};const larch3::object_handle requests[]{f,f};larch3::resident_merger_fragments_all_report r{};
    CHECK(!w.collect_merger_fragments_all(h,requests,2,12,3,27,r,e)&&r.attempted&&!r.completed&&r.baseline_added==2&&
      !r.alternatives_added&&r.fragment_calls==2&&r.fragment_successes==2&&!r.fragment_failures&&
      r.context_work.context_attachments==4&&r.phase.search.failed==2&&!r.replay_batches_attempted&&!r.last.eligible&&
      r.status.phase==larch3::merger_phase::ready&&r.merge.graphs_added==2&&r.merge.source_nodes==24&&r.merge.source_edges==22);
    for(unsigned i=0;i<2;++i)CHECK(r.baseline_score_status[i]==sampling_job_status::succeeded&&r.baseline[i].verified&&r.baseline[i].added&&
      r.phase.jobs[i].search.incomplete&&!r.phase.jobs[i].search.ranked_moves&&!r.last.jobs[i].begun);
    released(r);CHECK(source.unchanged(*donor));REQUIRE(w.drop_graph(f,e));
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("prefix",h,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(g->nodes.size()==16&&g->edges.size()==21&&g->mutations.size()==15&&validate_semantics(*g,{.memory=&scratch},e));w.clear();
  }CHECK(!main.current());
}

void native_poison(const char* const* paths,unsigned variant,uint32_t workers){
  auto o=larch3_test::options(workers==1?storage_backend::chain:storage_backend::cdra,workers);
  if(variant==4)o.max_nodes=16; // Literal baseline16 fits; first CAA alternative needs18.
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle proper{},full{};
    const unsigned sink=variant==0?1:variant==1?2:0;
    REQUIRE(seed(w,paths,h,e,sink)&&extract(w,paths[0],"proper",proper,e));
    if(variant==2||variant==3)REQUIRE(extract(w,paths[0],"full",full,e,true));
    larch3::object_handle old{};larch3::resident_merger_prepared_publish_report p{};
    REQUIRE(w.publish_merger_prepared("old",h,old,p,e));const auto* previous=w.graph_view(old,e);REQUIRE(previous);fitch_test::frozen saved{*previous};
    const larch3::object_handle requests[]{variant==2?full:proper,full};const size_t count=variant==3?2:1;
    larch3::resident_merger_fragments_all_report r{};
    const bool prefix=variant==3||variant==4;
    CHECK(!w.collect_merger_fragments_all(h,requests,count,12,variant==4?3:1,variant==4?28:8,r,e)&&r.attempted&&!r.completed&&
      r.baseline_score_batch.succeeded==count&&r.baseline_batch.succeeded==count&&
      r.baseline_added==uint64_t(prefix)&&!r.alternatives_added&&r.fragment_calls==(prefix?2u:1u)&&
      r.fragment_successes==uint64_t(prefix)&&r.fragment_failures==1&&r.status.phase==larch3::merger_phase::failed&&
      r.phase.search.started==(variant==4)&&r.merge.graphs_added==2&&r.merge.source_nodes==24&&r.merge.source_edges==22);
    for(size_t i=0;i<count;++i)CHECK(r.baseline[i].attempted&&r.baseline[i].verified&&r.baseline[i].add_attempted&&
      r.baseline[i].added==(prefix&&i==0));
    // No-match, leaf mismatch and full universe are accepted native failures,
    // not cheap guards. Variant3 retains the earlier real baseline attachment.
    if(prefix)CHECK(r.context_work.context_attachments>=2);
    if(variant==4)CHECK(r.replay_batches_attempted==1&&r.replay_batches_verified==1&&!r.replay_batches_completed&&
      r.last.rank==0&&r.last.batch.succeeded==1&&r.last.jobs[0].begun&&r.last.jobs[0].rolled_back&&
      r.last.jobs[0].selected.candidate_index==2&&r.last.jobs[0].assignment.attempted&&r.last.jobs[0].assignment.verified&&
      r.last.jobs[0].assignment.add_attempted&&!r.last.jobs[0].assignment.added);
    released(r);CHECK(saved.unchanged(*previous));const auto poisoned=r.status;const auto history=observe(main);
    CHECK(!w.collect_merger_fragments_all(h,&proper,1,12,1,8,r,e)&&!r.attempted&&!r.fragment_calls&&
      same_owner(poisoned,r.status)&&same_ledger(history,observe(main)));
    REQUIRE(w.drop_graph(proper,e));if(variant==2||variant==3)REQUIRE(w.drop_graph(full,e));
    larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
    CHECK(saved.unchanged(*previous)&&validate_semantics(*previous,{.memory=&scratch},e));w.clear();
  }CHECK(!main.current());
}

void quota_fullslots(const char* const* paths,bool enough){
  auto o=larch3_test::options(storage_backend::cdra,4);o.aggregate_bytes=272*mib-!enough;
  memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,o};larch3::merger_handle h{};larch3::object_handle f{};
    REQUIRE(seed(w,paths,h,e)&&extract(w,paths[0],"fragment",f,e));const auto* donor=w.graph_view(f,e);REQUIRE(donor);
    const auto donor_current=donor->memory->current();fitch_test::frozen original{*donor};larch3::object_handle held[15]{};
    if(enough)for(unsigned i=0;i<15;++i){char name[16]{};snprintf(name,sizeof(name),"held%u",i);REQUIRE(w.load(name,paths[0],held[i],e));}
    const auto before=observe(main);const auto reservation=w.reserved_bytes();const larch3::object_handle requests[]{f,f};
    larch3::resident_merger_fragments_all_report r{};const bool good=w.collect_merger_fragments_all(h,requests,2,12,1,8,r,e);
    CHECK(w.reserved_bytes()==reservation&&main.current()==before.current&&r.reserved_bytes==272*mib);released(r);
    if(!enough)CHECK(!good&&!r.attempted&&!r.fragment_calls&&same_ledger(before,observe(main)));
    else{CHECK(good&&r.completed&&r.baseline_added==2&&!r.alternatives_added&&r.fragment_calls==2&&
        r.context_work.context_attachments==4&&w.object_count()==16&&r.phase.native_source_current_bytes==donor_current&&
        r.phase.search_source_current_bytes==donor_current&&r.baseline_source_current_bytes==donor_current&&
        r.baseline_score_batch.aggregate_reserved_bytes==donor_current+r.phase.native_controller_current_bytes+2*(o.working_bytes+o.output_bytes)&&
        r.phase.search.aggregate_reserved_bytes==donor_current+r.phase.search_controller_current_bytes+2*(o.working_bytes+o.output_bytes));
      CHECK(original.unchanged(*donor));REQUIRE(w.drop_graph(f,e));
      larch3::object_handle out{};larch3::resident_merger_prepared_publish_report p{};
      REQUIRE(w.publish_merger_prepared("out",h,out,p,e));const auto* g=w.graph_view(out,e);REQUIRE(g);
      for(auto handle:held)REQUIRE(w.drop_graph(handle,e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
      CHECK(g->nodes.size()==16&&g->edges.size()==21&&g->mutations.size()==15&&validate_semantics(*g,{.memory=&scratch},e));}
    w.clear();
  }CHECK(!main.current());
}
} // namespace

int main(){
  char directory[]="/tmp/ogi-fragment-all-guards-XXXXXX";if(!mkdtemp(directory))return 1;
  char names[7][512]{};const char* paths[7]{};
  for(unsigned i=0;i<7;++i){snprintf(names[i],sizeof(names[i]),"%s/input%u.pb",directory,i);paths[i]=names[i];
    constexpr unsigned boundaries[]{1,2,0,1,2,1,2};
    const unsigned boundary=boundaries[i],variant=i<3?0:i<5?1:2;
    memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!fa::emit(fa::whole(boundary,variant),g,{.memory=&memory},e)||!save_native(g,paths[i],writer,e))return 1;}
  cheap_and_metadata(paths);prestop_and_score_guard(paths,true);prestop_and_score_guard(paths,false);
  constexpr uint32_t workers[]{1,4};for(auto count:workers){alias_empty_and_last_id(paths,count);incomplete_prefix(paths,count);
    for(unsigned variant=0;variant<5;++variant)native_poison(paths,variant,count);}
  quota_fullslots(paths,false);quota_fullslots(paths,true);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("fixed-boundary fragment ALL guards, genuine context poison/prefixes and donor ownership passed");
  return failures?1:0;
}
