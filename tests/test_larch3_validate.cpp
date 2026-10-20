#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/validation_batch.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"resident validation assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source)};}
bool metrics_equal(const validation_metrics& a,const validation_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(tree_fast_path);FIELD(nodes_checked);FIELD(edges_checked);FIELD(leaf_set_nodes);FIELD(leaf_set_index_bytes);FIELD(leaf_union_visits);
  FIELD(leaf_multiway_calls);FIELD(leaf_multiway_operands);FIELD(leaf_multiway_node_visits);FIELD(leaf_multiway_new_branches);FIELD(leaf_multiway_workspace_bytes);
  FIELD(genome_branch_visits);FIELD(genome_leaf_visits);FIELD(genome_shared_subtrees_skipped);FIELD(genome_shared_entries_skipped);
#undef FIELD
  return true;
}
load_options frozen(const graph& source,memory_budget& memory,storage_backend backing){return {.memory=&memory,.storage=backing,.workers=1,
  .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};}
// Independent bounded dense runtime-leaf sets and full-reference edge
// projection. No scalable/dense validator is called inside this tiny oracle.
bool tiny_semantics(const graph& source){
  if(source.nodes.size()>64||source.reference_sequence.size>16)return false;uint64_t leaves[64]{};
  for(uint64_t at=source.topological.size();at-- >0;){const auto n=source.topological[at];const auto& node=source.nodes[n];
    if(!node.outgoing_count){leaves[n]=uint64_t{1}<<n;continue;}uint64_t result{},previous=__UINT64_MAX__,group{};
    for(uint64_t j=0;j<node.outgoing_count;++j){const auto& edge=source.edges[source.outgoing[node.outgoing_begin+j]];const auto set=leaves[edge.child];
      if(edge.clade==previous){if(set!=group)return false;}else{if(result&set)return false;result|=set;group=set;previous=edge.clade;}}
    leaves[n]=result;}
  for(uint64_t e=0;e<source.edges.size();++e)for(int32_t position=1;uint64_t(position)<=source.reference_sequence.size;++position){const auto& edge=source.edges[e];
    auto expected=larch3_test::base(source,edge.parent,position);
    for(uint64_t j=0;j<edge.mutation_count;++j){const auto& m=source.mutations[edge.mutation_begin+j];if(m.position==position)expected=m.allele_count?source.alleles[m.alleles_begin]:0;}
    if(expected!=larch3_test::base(source,edge.child,position))return false;}
  return true;
}
bool small_fixture(graph& g,const load_options& o,error& err,unsigned kind){
  // kind0: valid unary reference tree. kind1: incompatible UA alternative
  // leafsets {3,4}!={3,5}. kind2: equal leafsets, conflicting incoming C/G.
  const uint64_t nodes=kind==1?6:kind==2?4:3,edges=kind==1?6:kind==2?4:2,leaves=kind==1?3:1;
  if(!g.initialize({.nodes=nodes,.edges=edges,.mutations=kind==2?uint64_t{2}:0,.alleles=kind==2?uint64_t{2}:0,.strings=4,.samples=leaves},o,err))return false;
  g.strings[0]='A';g.strings[1]='x';g.strings[2]='y';g.strings[3]='z';g.reference_sequence={0,1};
  for(uint64_t i=0;i<nodes;++i)g.nodes[i].source_id=int64_t(i);
  for(uint64_t i=0;i<leaves;++i){auto& n=g.nodes[nodes-leaves+i];g.samples[i]={1+i,1};n.samples_begin=i;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[i];}
  if(kind==1){constexpr uint64_t parents[]{0,0,1,1,2,2},children[]{1,2,3,4,3,5},clades[]{0,0,0,1,0,1};
    for(unsigned i=0;i<6;++i)g.edges[i]={.parent=parents[i],.child=children[i],.clade=clades[i]};}
  else if(kind==2){g.edges[0]={.parent=0,.child=1,.mutation_count=1};g.edges[1]={.parent=0,.child=2,.mutation_begin=1,.mutation_count=1};
    g.edges[2]={.parent=1,.child=3};g.edges[3]={.parent=2,.child=3};
    for(unsigned i=0;i<2;++i){g.mutations[i]={.position=1,.parent=0,.alleles_begin=i,.allele_count=1};g.alleles[i]=int32_t(i+1);}}
  else{g.edges[0]={.parent=0,.child=1};g.edges[1]={.parent=1,.child=2};}
  return finalize_graph(g,o,err);
}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_graph_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);FIELD(source_records);
  FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
struct graph_stamp {const graph* pointer{};graph_metrics graph_observation{},pool{};genome_metrics genome{};uint64_t index{},nodes{},entries{};};
graph_stamp observe(const graph* p){return {p,p->metrics,p->pool.metrics,p->genome_storage.metrics(),p->genome_storage.index_bytes(),p->genome_storage.stored_nodes(),p->genome_storage.stored_entries()};}
bool same(const graph_stamp& a,const graph_stamp& b){return a.pointer==b.pointer&&same_graph_metrics(a.graph_observation,b.graph_observation)&&same_graph_metrics(a.pool,b.pool)&&
  a.genome.updates==b.genome.updates&&a.genome.unchanged_updates==b.genome.unchanged_updates&&a.genome.intern_hits==b.genome.intern_hits&&a.index==b.index&&a.nodes==b.nodes&&a.entries==b.entries;}
struct snapshot {larch3::workspace_snapshot objects{};charge budgets[32]{};graph_stamp graphs[32]{};size_t budget_count{},graph_count{};};
snapshot capture(larch3::workspace& w,memory_budget& memory,const anchored_retained_session* run=nullptr){
  snapshot s{};error err{};CHECK(w.list_objects(s.objects,err));s.budgets[s.budget_count++]=observe(memory);
  for(uint64_t i=0;i<s.objects.graph_count;++i){const auto* g=w.graph_view(s.objects.graphs[i].handle,err);CHECK(g);if(g){s.graphs[s.graph_count++]=observe(g);if(g->memory!=&memory)s.budgets[s.budget_count++]=observe(*g->memory);}}
  if(run){s.budgets[s.budget_count++]=observe(*run->atlas()->memory());s.budgets[s.budget_count++]=observe(run->metrics().merge_budget);
    for(unsigned i=0;i<4;++i){for(unsigned phase=0;phase<3;++phase)s.budgets[s.budget_count++]=observe(run->graph_budget(i,phase));
      if(run->projection(i))s.graphs[s.graph_count++]=observe(run->projection(i));if(run->output(i))s.graphs[s.graph_count++]=observe(run->output(i));}}
  return s;
}
bool same(const snapshot& a,const snapshot& b){
  if(a.budget_count!=b.budget_count||a.graph_count!=b.graph_count)return false;for(size_t i=0;i<a.budget_count;++i)if(!same(a.budgets[i],b.budgets[i]))return false;
  for(size_t i=0;i<a.graph_count;++i)if(!same(a.graphs[i],b.graphs[i]))return false;
  const auto& x=a.objects;const auto& y=b.objects;
#define FIELD(f) if(x.f!=y.f)return false
  FIELD(graph_count);FIELD(has_run);FIELD(main_owned_bytes);FIELD(main_reserved_bytes);FIELD(private_owned_bytes);FIELD(private_reserved_bytes);
  FIELD(run_owned_bytes);FIELD(run_reserved_bytes);FIELD(owned_bytes);FIELD(reserved_bytes);FIELD(aggregate_limit_bytes);FIELD(load_count);FIELD(inspection_count);
#undef FIELD
  for(uint64_t i=0;i<x.graph_count;++i){const auto& m=x.graphs[i];const auto& n=y.graphs[i];if(strcmp(m.name,n.name)||m.handle.owner!=n.handle.owner||m.handle.slot!=n.handle.slot||m.handle.generation!=n.handle.generation||
    m.kind!=n.kind||m.nodes!=n.nodes||m.edges!=n.edges||m.mutations!=n.mutations||m.load_number!=n.load_number||m.private_budget!=n.private_budget||m.private_owned_bytes!=n.private_owned_bytes||m.private_reserved_bytes!=n.private_reserved_bytes)return false;}
  return !x.has_run||(!strcmp(x.run.name,y.run.name)&&x.run.handle.owner==y.run.handle.owner&&x.run.handle.generation==y.run.handle.generation&&x.run.phase==y.run.phase&&
    x.run.source.owner==y.run.source.owner&&x.run.source.slot==y.run.source.slot&&x.run.source.generation==y.run.source.generation);
}
void compare_direct(const graph& source,const larch3::resident_validation_job_report& job,storage_backend backing,uint64_t limit,bool valid){
  memory_budget scratch{limit};error err{};validation_metrics m{};const bool accepted=validate_semantics(source,frozen(source,scratch,backing),err,&m);
  CHECK(accepted==valid&&job.status==(valid?validation_job_status::succeeded:validation_job_status::failed)&&job.problem==err.code&&job.problem_offset==err.offset&&metrics_equal(m,job.validation));
  CHECK(job.scratch.current_bytes==0&&job.scratch.limit_bytes==limit&&job.scratch.peak_bytes==scratch.peak()&&job.scratch.scratch_peak_bytes==scratch.scratch_peak()&&
    job.scratch.allocations==scratch.allocation_count()&&job.scratch.tracked_copy_bytes==scratch.tracked_copy_bytes()&&!scratch.current());
  if(limit>(uint64_t{1}<<20))CHECK(tiny_semantics(source)==valid);
}
void dense_before_snapshot(const graph& source,storage_backend backing,bool valid){
  // The independent legacy dense oracle materializes genomes and intentionally
  // notes copies in the SOURCE budget. Run it BEFORE the first frozen-history
  // snapshot; never let this control contaminate the operation-under-test span.
  memory_budget dense{uint64_t{16}<<20};error err{};
  CHECK(tiny_semantics(source)==valid&&validate_semantics_dense(source,frozen(source,dense,backing),err)==valid&&!dense.current());
}
bool make_kinds(larch3::workspace& w,const char* path,const char* tiny,larch3::object_handle (&handles)[4],error& err){
  larch3::object_handle small{},sample{};larch3::object_handle outputs[4]{};larch3::resident_fitch_report f{};larch3::resident_merge_report m{};
  if(!w.load("dag",path,handles[0],err)||!w.sample("tree",handles[0],1979,12,handles[1],err)||!w.load("tiny",tiny,small,err)||!w.sample("tiny_tree",small,1979,12,sample,err))return false;
  const larch3::resident_fitch_request request{sample,"assigned"};if(!w.fitch_trees(&request,1,outputs,f,err))return false;handles[2]=outputs[0];
  return w.merge_graphs("merged",handles+1,1,handles[3],m,err);
}

void retained(const char* path,const char* tiny,storage_backend backing,uint32_t workers,larch3::run_phase phase){
  memory_budget memory{uint64_t{64}<<20},control_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);if(phase==larch3::run_phase::failed)o.max_node_site_work=30;error err{};
  {larch3::workspace w{memory,o},control{control_memory,o};larch3::object_handle handles[4]{},expected[4]{};REQUIRE(make_kinds(w,path,tiny,handles,err)&&make_kinds(control,path,tiny,expected,err));
    larch3::run_handle run{},reference{};REQUIRE(w.begin_run("run",handles[1],larch3_test::roots,4,2,1,2718,run,err)&&control.begin_run("run",expected[1],larch3_test::roots,4,2,1,2718,reference,err));
    if(phase==larch3::run_phase::failed){CHECK(!w.advance(run,err)&&!control.advance(reference,err));}
    else if(phase!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&control.advance(reference,err));if(phase==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&control.advance(reference,err));
      if(phase==larch3::run_phase::finalized){larch3::object_handle a{},b{};REQUIRE(w.finish("result",run,a,err)&&control.finish("result",reference,b,err));}}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==phase);const auto* resident=w.search_view(run,err);const auto* direct=control.search_view(reference,err);REQUIRE(resident&&direct);
    for(unsigned i=0;i<4;++i)dense_before_snapshot(*w.graph_view(handles[i],err),backing,true);
    const auto before=capture(w,memory,resident);larch3::resident_validation_report report{};const larch3::workspace& readonly=w;
    REQUIRE(readonly.validate_graphs(handles,4,report,err));CHECK(report.count==4&&report.batch.submitted==4&&report.batch.succeeded==4&&!report.batch.failed&&!report.batch.cancelled&&
      report.batch.workers_used==workers&&report.batch.peak_active_job_lifetimes>=1&&report.batch.peak_active_job_lifetimes<=workers&&report.controller.current_bytes==0&&
      report.reserved_bytes==before.objects.reserved_bytes+o.controller_bytes+4*o.score_bytes&&same(before,capture(w,memory,resident)));
    for(unsigned i=0;i<4;++i){compare_direct(*w.graph_view(handles[i],err),report.jobs[i],backing,o.score_bytes,true);CHECK(larch3_test::same_graph(*w.graph_view(handles[i],err),*control.graph_view(expected[i],err)));}
    CHECK(larch3_test::same_session(*resident,*direct));
    for(uint64_t i=0;i<before.objects.graph_count;++i){larch3::object_handle other{};REQUIRE(control.lookup(before.objects.graphs[i].name,other,err));
      CHECK(larch3_test::same_graph(*w.graph_view(before.objects.graphs[i].handle,err),*control.graph_view(other,err)));}
    for(unsigned i=0;i<4;++i){if(resident->projection(i)){REQUIRE(direct->projection(i));CHECK(larch3_test::same_graph(*resident->projection(i),*direct->projection(i)));}
      if(resident->output(i)){REQUIRE(direct->output(i));CHECK(larch3_test::same_graph(*resident->output(i),*direct->output(i)));}}
    // A natural report-reuse input aliases its output storage. Handles must
    // be captured before the API resets that report, not silently zeroed.
    REQUIRE(w.validate_graphs(&report.jobs[0].source,1,report,err));CHECK(report.count==1&&report.batch.succeeded==1&&report.batch.workers_used==1&&
      report.jobs[0].source.owner==handles[0].owner&&report.jobs[0].source.slot==handles[0].slot&&report.jobs[0].source.generation==handles[0].generation&&same(before,capture(w,memory,resident)));
    const larch3::object_handle repeats[4]{handles[0],handles[0],handles[1],handles[1]};REQUIRE(w.validate_graphs(repeats,4,report,err));
    CHECK(metrics_equal(report.jobs[0].validation,report.jobs[1].validation)&&metrics_equal(report.jobs[2].validation,report.jobs[3].validation)&&same(before,capture(w,memory,resident)));
    // Actual nonreference-UA graphs are reachable as retained fragment views,
    // not as adopted workspace objects. Test the native boundary explicitly.
    if(phase==larch3::run_phase::active){memory_budget runtime{uint64_t{32}<<20};memory_budget scratch[4]{memory_budget{o.score_bytes},memory_budget{o.score_bytes},memory_budget{o.score_bytes},memory_budget{o.score_bytes}};
      validation_job jobs[4]{};bool nonreference{};for(unsigned i=0;i<4;++i){jobs[i].source=resident->projection(i);REQUIRE(jobs[i].source);jobs[i].options=frozen(*jobs[i].source,scratch[i],backing);
        if(jobs[i].source->nodes[jobs[i].source->root].genome.count){nonreference=true;memory_budget wrong{uint64_t{16}<<20};CHECK(!validate_semantics(*jobs[i].source,{.memory=&wrong,.storage=backing},err));}}
      validation_batch_metrics batch{};REQUIRE(validation_batch(jobs,4,{.memory=&runtime,.workers=workers},batch,err));CHECK(nonreference&&!runtime.current());
      for(unsigned i=0;i<4;++i)CHECK(jobs[i].status==validation_job_status::succeeded&&!scratch[i].current()&&tiny_semantics(*jobs[i].source));CHECK(same(before,capture(w,memory,resident)));}
    w.clear();control.clear();
  }CHECK(!memory.current()&&!control_memory.current());
}

void failures_and_limits(const char* path,const char* tiny,const char* bad_clades,const char* bad_genomes,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o},foreign{memory,o};larch3::object_handle h[4]{};REQUIRE(w.load("good",path,h[0],err)&&w.load("clades",bad_clades,h[1],err)&&w.load("genomes",bad_genomes,h[2],err));h[3]=h[0];
    for(unsigned i=0;i<3;++i)dense_before_snapshot(*w.graph_view(h[i],err),backing,i==0);
    const auto before=capture(w,memory);larch3::resident_validation_report report{};CHECK(!w.validate_graphs(h,4,report,err)&&err.code==errc::invalid_graph&&report.batch.succeeded==2&&report.batch.failed==2&&report.controller.current_bytes==0);
    const auto first_code=report.jobs[1].problem;const auto first_offset=report.jobs[1].problem_offset;CHECK(err.code==first_code&&err.offset==first_offset);
    for(unsigned i=0;i<4;++i)compare_direct(*w.graph_view(h[i],err),report.jobs[i],backing,o.score_bytes,i==0||i==3);CHECK(same(before,capture(w,memory)));
    auto stale=h[0];++stale.generation;auto other=h[0];other.owner=&foreign;const larch3::object_handle invalids[]{stale,other,{}};
    for(auto bad:invalids){const larch3::object_handle request[]{h[0],bad};report.count=999;report.batch.succeeded=999;
      CHECK(!w.validate_graphs(request,2,report,err)&&err.offset==1&&!report.batch.submitted&&!report.batch.succeeded&&same(before,capture(w,memory)));}
    CHECK(!w.validate_graphs(nullptr,1,report,err)&&!report.batch.submitted);CHECK(!w.validate_graphs(h,0,report,err)&&!report.batch.submitted);
    CHECK(!w.validate_graphs(h,5,report,err)&&!report.batch.submitted&&same(before,capture(w,memory)));w.clear();
  }CHECK(!memory.current());
  // Uniform real scratch limits can retain successful siblings even when
  // larger DAG validation fails. Calibrate WHOLE direct-query peaks freshly.
  uint64_t small_peak{},large_peak{};
  {larch3::workspace w{memory,o};larch3::object_handle small{},large{};REQUIRE(w.load("small",tiny,small,err)&&w.load("large",path,large,err));
    {memory_budget a{o.score_bytes},b{o.score_bytes};const auto* s=w.graph_view(small,err);const auto* l=w.graph_view(large,err);REQUIRE(s&&l&&validate_semantics(*s,frozen(*s,a,backing),err)&&validate_semantics(*l,frozen(*l,b,backing),err));small_peak=a.peak();large_peak=b.peak();}}
  REQUIRE(small_peak>0&&small_peak<large_peak);o.score_bytes=small_peak;
  {larch3::workspace w{memory,o};larch3::object_handle small{},large{};REQUIRE(w.load("small",tiny,small,err)&&w.load("large",path,large,err));const larch3::object_handle h[]{small,large,small,large};
    const auto before=capture(w,memory);larch3::resident_validation_report report{};CHECK(!w.validate_graphs(h,4,report,err)&&err.code==errc::resource_limit&&report.batch.succeeded==2&&report.batch.failed==2);
    for(unsigned i=0;i<4;++i)compare_direct(*w.graph_view(h[i],err),report.jobs[i],backing,small_peak,(i%2)==0);CHECK(!report.controller.current_bytes&&same(before,capture(w,memory)));}
  for(unsigned variant=0;variant<7;++variant){o=larch3_test::options(backing,workers);o.aggregate_bytes=__UINT64_MAX__;
    if(variant==0)o.score_bytes=0;if(variant==1)o.controller_bytes=0;if(variant==2)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.score_bytes-1;
    if(variant==3)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.score_bytes;
    if(variant==4)o.controller_bytes=__UINT64_MAX__-memory.limit()-o.score_bytes;
    if(variant==5)o.controller_bytes=__UINT64_MAX__-memory.limit()-o.score_bytes+1;
    if(variant==6)o.score_bytes=1;
    {larch3::workspace w{memory,o};larch3::object_handle good{};REQUIRE(w.load("good",path,good,err));const auto before=capture(w,memory);larch3::resident_validation_report report{};
      const bool accepted=w.validate_graphs(&good,1,report,err);CHECK(accepted==(variant==3||variant==4));if(variant==4)CHECK(report.reserved_bytes==__UINT64_MAX__);
      if(variant==5)CHECK(err.code==errc::overflow);if(variant==6)CHECK(report.batch.failed==1&&report.jobs[0].scratch.current_bytes==0);
      CHECK(report.controller.current_bytes==0&&same(before,capture(w,memory)));}}
  ogi::stop_source stop{};o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();
  {larch3::workspace w{memory,o};larch3::object_handle good{};REQUIRE(w.load("good",path,good,err)&&stop.request_stop());const larch3::object_handle h[]{good,good,good,good};const auto before=capture(w,memory);larch3::resident_validation_report report{};
    CHECK(!w.validate_graphs(h,4,report,err)&&report.batch.cancelled==4&&!report.batch.succeeded&&!report.batch.failed&&!report.batch.peak_active_job_lifetimes&&!report.controller.allocations&&!report.controller.current_bytes);
    for(unsigned i=0;i<4;++i)CHECK(report.jobs[i].status==validation_job_status::cancelled&&!report.jobs[i].scratch.allocations&&!report.jobs[i].scratch.current_bytes);CHECK(same(before,capture(w,memory)));}
  CHECK(!memory.current());
}

void commands(const char* path,const char* bad,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o};larch3::command_frontend frontend{arena};larch3::object_handle good{},wrong{};REQUIRE(w.load("good",path,good,err)&&w.load("bad",bad,wrong,err));larch3::dispatch_result result{};
    const char* malformed[]{"validate;","validate();","validate(a,b,c,d,e);","validate(1);","validate(\"good\");","validate(good+1);","validate(good,);"};
    for(const auto* source:malformed){const auto before=capture(w,memory);REQUIRE(frontend.begin(text(source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(before,capture(w,memory)));}
    REQUIRE(frontend.begin(text("validate(\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);REQUIRE(frontend.append(text("good);"),err));
    CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);const auto before=capture(w,memory);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1&&same(before,capture(w,memory)));
    REQUIRE(frontend.begin(text("const good=1; validate(good,good,good,good);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);auto* output=tmpfile();REQUIRE(output);
    REQUIRE(frontend.dispatch(w,output,result,err));CHECK(result.committed_commands==1&&ftell(output)>0&&same(before,capture(w,memory)));CHECK(!fclose(output));
    REQUIRE(w.drop_graph(good,err));
    REQUIRE(w.load("good",path,good,err));const auto replay=capture(w,memory);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1&&same(replay,capture(w,memory)));
    REQUIRE(frontend.begin(text("validate(good,bad); drop(good);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&w.graph_view(good,err));
    const auto code=err.code;const auto offset=err.offset;REQUIRE(w.drop_graph(wrong,err)&&w.sample("bad",good,1979,12,wrong,err));const auto failed_replay=capture(w,memory);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&err.code==code&&err.offset==offset&&same(failed_replay,capture(w,memory)));
    REQUIRE(frontend.begin(text("validate(good); drop(good);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);output=fopen("/dev/full","w");REQUIRE(output);CHECK(!setvbuf(output,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&err.code==errc::io&&w.graph_view(good,err));fclose(output);
    REQUIRE(w.drop_graph(good,err)&&w.sample("good",wrong,1979,12,good,err));const auto output_replay=capture(w,memory);
    CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&same(output_replay,capture(w,memory)));w.clear();
  }CHECK(!memory.current()&&!arena.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-validate-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char paths[4][512]{};for(unsigned i=0;i<4;++i)snprintf(paths[i],sizeof(paths[i]),"%s/%u.pb",directory,i);
  {memory_budget memory{uint64_t{32}<<20};error err{};for(unsigned i=0;i<4;++i){graph source{};if(!(i?small_fixture(source,{.memory=&memory},err,i-1):larch3_test::fixture(source,{.memory=&memory},err))||!save_native(source,paths[i],memory,err)){
      fprintf(stderr,"validation fixture: %s\n",err.message);return 1;}}}
  constexpr uint32_t workers[]{1,4};constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){for(auto phase:phases)retained(paths[0],paths[1],backing,count,phase);failures_and_limits(paths[0],paths[1],paths[2],paths[3],backing,count);commands(paths[0],paths[2],backing,count);}
  for(auto& path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)printf("resident validation exact-work/dense/read-only/retained/typed/failure tests passed\n");return failures?1:0;
}
