#include "larch3_science_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident Fitch assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t smaller_roots[4]{2,3,2,3};
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
void sentinels(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]={uint32_t(90+i),700+i,nullptr};}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!same_handle(out[i],{uint32_t(90+i),700+i,nullptr}))return false;return true;}
load_options load_options_for(memory_budget& memory,const larch3::workspace_options& o){return {.memory=&memory,.storage=o.storage,.workers=o.workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
fitch_options algorithm_for(const larch3::workspace_options& o){return {o.tile_sites,o.max_active_sites,o.max_node_site_work};}
bool read_source(const char* path,graph& source,memory_budget& memory,const larch3::workspace_options& o,error& err){
  input_source input{};auto options=load_options_for(memory,o);return input.open(path,{},memory,err)&&load_native(input.view(),options,source,err)&&finalize_graph(source,options,err);
}
bool reference_sample(const graph& source,graph& out,memory_budget& memory,const larch3::workspace_options& o,uint64_t id,error& err){
  tree_sampler sampler{};sampling_metrics observed{};auto options=load_options_for(memory,o);
  return sampler.initialize(source,options,err)&&sampler.sample(1979,id,out,options,observed,err)&&larch3_test::independent_sample(source,out,1979,id);
}
bool direct_fitch(const graph& source,graph& out,memory_budget& memory,const larch3::workspace_options& o,fitch_metrics& m,error& err){
  memory_budget setup{uint64_t{8}<<20};auto init=load_options_for(setup,o);
  init.root_boundary={&source.genome_storage,source.nodes[source.root].genome};
  tree_fitch owner{};auto options=load_options_for(memory,o);
  return owner.initialize(source,init,err)&&owner.reassign(out,options,algorithm_for(o),m,err)&&owner.verify(out,options,algorithm_for(o),err);
}
// Independent full-reference assignment pins the ACTUAL source UA, not an
// assumed reference UA. Also inspect every emitted canonical endpoint record.
bool exact(const graph& source,const graph& out,uint64_t& score,uint64_t& ua){
  if(!fitch_test::payload(source,out)||!larch3_test::exact_assignment(source,out))return false;
  score=ua=0;
  for(uint64_t e=0;e<out.edges.size();++e){const auto& edge=out.edges[e];uint64_t cursor{};
    for(int32_t p=1;uint64_t(p)<=out.reference_sequence.size;++p){const auto a=fitch_test::base(out,edge.parent,p),b=fitch_test::base(out,edge.child,p);if(a==b)continue;
      if(cursor>=edge.mutation_count)return false;const auto& m=out.mutations[edge.mutation_begin+cursor++];
      if(m.position!=p||m.parent!=a||!m.has_reference||m.reference!=fitch_test::reference(out.strings[out.reference_sequence.offset+uint64_t(p-1)])||
        m.allele_count!=1||out.alleles[m.alleles_begin]!=b||m.chromosome.size)return false;
      ++score;if(edge.parent==out.root)++ua;}
    if(cursor!=edge.mutation_count)return false;}
  return score==out.mutations.size()&&score==out.alleles.size();
}
bool same_graph_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);
  FIELD(source_records);FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
struct graph_stamp {graph_metrics records{},pool{};genome_metrics genomes{};uint64_t index{};};
graph_stamp observe(const graph& g){return {g.metrics,g.pool.metrics,g.genome_storage.metrics(),g.genome_storage.index_bytes()};}
bool unchanged(graph_stamp a,const graph& g){const auto b=observe(g);return same_graph_metrics(a.records,b.records)&&same_graph_metrics(a.pool,b.pool)&&
  a.genomes.updates==b.genomes.updates&&a.genomes.unchanged_updates==b.genomes.unchanged_updates&&a.genomes.intern_hits==b.genomes.intern_hits&&a.index==b.index;}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_charge(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_charge(anchored_budget_observation a,anchored_budget_observation b){return a.limit==b.limit&&a.current==b.current&&a.peak==b.peak&&a.scratch_peak==b.scratch_peak&&a.allocations==b.allocations&&a.copies==b.copies;}
// Native wire projection, not an archival round trip: source IDs, labels,
// annotations/aliases and per-mutation reference flags are not represented.
bool projection(const graph& a,const graph& b){
  if(a.root!=b.root||a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||b.newick.size||
    !larch3_test::same_text(a,a.reference_sequence,b,b.reference_sequence)||!larch3_test::same_text(a,a.reference_id,b,b.reference_id))return false;
  for(uint64_t n=0;n<a.nodes.size();++n){const auto& x=a.nodes[n];const auto& y=b.nodes[n];if(x.kind!=y.kind||!larch3_test::same_genome(a,n,b,n))return false;
    if(x.kind==node_kind::leaf){const auto name=x.compat_sample_present?x.compat_sample:a.samples[x.samples_begin];if(!y.compat_sample_present||!larch3_test::same_text(a,name,b,y.compat_sample))return false;}}
  for(uint64_t e=0;e<a.edges.size();++e){const auto& x=a.edges[e];const auto& y=b.edges[e];if(x.parent!=y.parent||x.child!=y.child||x.clade!=y.clade||x.mutation_count!=y.mutation_count||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;
    for(uint64_t k=0;k<x.mutation_count;++k){const auto& m=a.mutations[x.mutation_begin+k];const auto& n=b.mutations[y.mutation_begin+k];if(m.position!=n.position||m.parent!=n.parent||m.allele_count!=n.allele_count||!larch3_test::same_text(a,m.chromosome,b,n.chromosome))return false;
      for(uint64_t j=0;j<m.allele_count;++j)if(a.alleles[m.alleles_begin+j]!=b.alleles[n.alleles_begin+j])return false;}}
  return true;
}
bool same_working(const working_tree& a,const working_tree& b){
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);
    if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);
    for(;;){genome_entry u{},v{};const auto ah=a.source()->genome_storage.next(ac,u),bh=b.source()->genome_storage.next(bc,v);if(ah!=bh)return false;if(!ah)break;if(u.position!=v.position||u.base!=v.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}
  return true;
}
void success_report(larch3::workspace& w,const larch3::resident_fitch_report& report,const larch3::object_handle (&out)[4],size_t count,uint32_t workers){
  CHECK(report.count==count&&report.published==count&&report.batch.submitted==count&&report.batch.succeeded==count&&report.batch.failed==0&&report.batch.cancelled==0);
  CHECK(report.batch.workers_used==workers&&report.batch.peak_active_job_lifetimes>=1&&report.batch.peak_active_job_lifetimes<=(count<workers?count:workers));
  CHECK(report.controller.current_bytes==0&&report.controller.peak_bytes>0);error err{};
  for(size_t i=0;i<count;++i){const auto* g=w.graph_view(out[i],err);REQUIRE(g);const auto& j=report.jobs[i];
    CHECK(j.status==fitch_job_status::succeeded&&j.problem==errc::none&&j.output.current_bytes==g->memory->current()&&j.output.limit_bytes==g->memory->limit()&&j.output.peak_bytes>=j.output.current_bytes);
    uint64_t score{},ua{};CHECK(exact(*g,*g,score,ua));CHECK(j.reassignment.score==score&&j.reassignment.ua_score==ua&&j.validation.score==score&&j.validation.ua_score==ua);
    larch3::workspace_snapshot snapshot{};REQUIRE(w.list_objects(snapshot,err));bool found{};for(uint64_t n=0;n<snapshot.graph_count;++n)if(same_handle(snapshot.graphs[n].handle,out[i])){
      found=true;CHECK(snapshot.graphs[n].kind==larch3::object_kind::fitch_tree&&snapshot.graphs[n].private_budget&&snapshot.graphs[n].load_number==0);}CHECK(found);}
}
void diverse_success(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},expected_memory{uint64_t{64}<<20};
  auto o=larch3_test::options(backing,workers);error err{};graph reference{},samples[2]{},expected[2]{};
  REQUIRE(read_source(path,reference,reference_memory,o,err));
  for(unsigned i=0;i<2;++i){fitch_metrics m{};REQUIRE(reference_sample(reference,samples[i],sample_memory,o,i?14:12,err)&&direct_fitch(samples[i],expected[i],expected_memory,o,m,err));uint64_t score{},ua{};CHECK(exact(samples[i],expected[i],score,ua));}
  REQUIRE(!larch3_test::same_graph(samples[0],samples[1]));CHECK(samples[0].nodes[1].source_id==8&&samples[1].nodes[1].source_id==1);
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},trees[2]{},out[4]{};larch3::resident_fitch_report report{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree_a",parent,1979,12,trees[0],err)&&w.sample("tree_b",parent,1979,14,trees[1],err));
    larch3::resident_fitch_request requests[4]{{trees[0],"first"},{trees[1],"second"},{trees[0],"third"},{trees[1],"fourth"}};
    const auto before=memory.current();REQUIRE(w.fitch_trees(requests,4,out,report,err));success_report(w,report,out,4,workers);
    CHECK(report.initialized_sources==2&&report.reserved_bytes==memory.limit()+o.controller_bytes+4*o.output_bytes&&memory.current()>before);
    CHECK(w.load_count()==1&&w.inspection_count()==0&&w.object_count()==7&&w.reserved_bytes()==memory.limit()+4*o.output_bytes);
    for(unsigned i=0;i<4;++i){const auto* g=w.graph_view(out[i],err);REQUIRE(g);CHECK(g->memory!=&memory&&larch3_test::same_graph(*g,expected[i%2]));uint64_t score{},ua{};CHECK(exact(samples[i%2],*g,score,ua));for(unsigned j=0;j<i;++j)CHECK(g->memory!=w.graph_view(out[j],err)->memory);}
    if(backing==storage_backend::chain&&workers==1){char saved_path[]="/tmp/ogi-resident-fitch-save-XXXXXX";const auto fd=mkstemp(saved_path);REQUIRE(fd>=0);close(fd);unlink(saved_path);
      memory_budget writer{uint64_t{128}<<10},reload_memory{uint64_t{32}<<20};graph reloaded{};native_save_metrics saved{};const auto main_before=observe(memory),output_before=observe(*w.graph_view(out[0],err)->memory);const auto reserve=w.reserved_bytes();
      const bool saved_ok=w.save_graph(out[0],saved_path,writer,err,saved);CHECK(saved_ok&&writer.current()==0&&writer.scratch_current()==0&&saved.bytes_written==saved.encoded_bytes&&saved.bytes_written>0);
      if(saved_ok){CHECK(read_source(saved_path,reloaded,reload_memory,o,err));if(reloaded.finalized)CHECK(projection(expected[0],reloaded));}
      CHECK(same_charge(main_before,observe(memory))&&same_charge(output_before,observe(*w.graph_view(out[0],err)->memory))&&w.reserved_bytes()==reserve&&w.load_count()==1&&w.inspection_count()==0);CHECK(unlink(saved_path)==0);}
    CHECK(larch3_test::same_graph(*w.graph_view(parent,err),reference));for(unsigned i=0;i<2;++i)CHECK(larch3_test::same_graph(*w.graph_view(trees[i],err),samples[i]));
    REQUIRE(w.drop_graph(parent,err)&&w.drop_graph(trees[0],err)&&w.drop_graph(trees[1],err));
    for(unsigned i=0;i<4;++i)CHECK(larch3_test::same_graph(*w.graph_view(out[i],err),expected[i%2]));
    // Fitch outputs are first-class independently owned sources, not DAGs.
    larch3::object_handle again[4]{};sentinels(again);larch3::resident_fitch_request repeated{out[0],"again"};
    REQUIRE(w.fitch_trees(&repeated,1,again,report,err));CHECK(again[1].slot==91&&again[2].generation==702&&again[3].owner==nullptr);success_report(w,report,again,1,workers);
    CHECK(larch3_test::same_graph(*w.graph_view(again[0],err),expected[0]));
    larch3::clade_row rows[16]{};larch3::clade_page page{};REQUIRE(w.inventory(out[0],{},rows,16,page,err));CHECK(page.row_count>0);
    larch3::run_handle run{};REQUIRE(w.begin_run("run",out[0],smaller_roots,4,1,1,2718,run,err)&&w.advance(run,err)&&w.retire_run(run,err));
    const auto stale=again[0];REQUIRE(w.drop_graph(stale,err));CHECK(!w.graph_view(stale,err));
    repeated={out[2],"again"};larch3::object_handle reused[4]{};REQUIRE(w.fitch_trees(&repeated,1,reused,report,err));
    CHECK(reused[0].slot==stale.slot&&reused[0].generation>stale.generation&&!w.graph_view(stale,err));
    REQUIRE(w.drop_graph(out[2],err));CHECK(larch3_test::same_graph(*w.graph_view(reused[0],err),expected[0]));
    w.clear();CHECK(memory.current()==0&&w.reserved_bytes()==memory.limit()&&w.load_count()==1&&w.inspection_count()==0);
  }
  printf("resident_fitch backing=%s workers=%u diverse_inputs=2 all_or_none=1 exact_oracle=1\n",backing==storage_backend::chain?"chain":"cdra",workers);
}

void retained_phase(const char* path,const char* small_path,storage_backend backing,uint32_t workers,larch3::run_phase wanted){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},saved_memory{uint64_t{32}<<20};
  auto o=larch3_test::options(backing,workers);if(wanted==larch3::run_phase::failed)o.max_node_site_work=40;
  error err{};graph reference{},sample{},saved{};REQUIRE(read_source(path,reference,reference_memory,o,err)&&reference_sample(reference,sample,sample_memory,o,12,err));
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},small_parent{},small{},result{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.load("small_parent",small_path,small_parent,err)&&w.sample("small",small_parent,1979,12,small,err));
    REQUIRE(w.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));
    if(wanted==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}
    else if(wanted!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(wanted==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(wanted==larch3::run_phase::finalized){REQUIRE(w.finish("saved",run,result,err)&&direct.snapshot_merged(saved,load_options_for(saved_memory,o),err));}}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==wanted);const auto* resident=w.search_view(run,err);REQUIRE(resident);
    const graph* views[8]{};for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);}
    anchored_budget_observation private_before[12]{};for(unsigned i=0;i<4;++i)for(unsigned p=0;p<3;++p)private_before[i*3+p]=resident->graph_budget(i,p);
    const auto controller_before=observe(*resident->atlas()->memory());const auto merge_before=resident->metrics().merge_budget;
    const larch3::object_handle sources[4]{parent,tree,small_parent,small};graph_stamp source_before[4]{};for(unsigned i=0;i<4;++i)source_before[i]=observe(*w.graph_view(sources[i],err));
    larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};larch3::resident_fitch_request request{wanted==larch3::run_phase::failed?small:tree,"new_fitch"};
    REQUIRE(w.fitch_trees(&request,1,outputs,report,err));success_report(w,report,outputs,1,workers);
    CHECK(w.search_view(run,err)==resident&&larch3_test::same_session(*resident,direct)&&w.load_count()==2&&w.inspection_count()==0&&larch3_test::same_graph(*w.graph_view(tree,err),sample)&&larch3_test::same_graph(*w.graph_view(parent,err),reference));
    CHECK(same_charge(observe(*resident->atlas()->memory()),controller_before)&&same_charge(resident->metrics().merge_budget,merge_before));for(unsigned i=0;i<4;++i)CHECK(unchanged(source_before[i],*w.graph_view(sources[i],err)));
    for(unsigned i=0;i<4;++i){CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i))&&same_working(*resident->working(i),*direct.working(i)));
      for(unsigned p=0;p<3;++p)CHECK(same_charge(private_before[i*3+p],resident->graph_budget(i,p)));}
    if(result.owner)CHECK(larch3_test::same_graph(*w.graph_view(result,err),saved));
    REQUIRE(w.retire_run(run,err));w.clear();CHECK(memory.current()==0);
  }
  CHECK(control.current()==0);
}

void mixed_and_cleanup(const char* path,const char* small_path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.max_node_site_work=40;error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},big{},other{},small{},outputs[4]{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("big",parent,1979,12,big,err)&&w.load("other",small_path,other,err)&&w.sample("small",other,1979,12,small,err));
    const auto current=memory.current(),reserved=w.reserved_bytes(),allocations=memory.allocation_count();
    larch3::resident_fitch_request requests[4]{{small,"a"},{small,"b"},{big,"c"},{small,"d"}};larch3::resident_fitch_report report{};sentinels(outputs);
    CHECK(!w.fitch_trees(requests,4,outputs,report,err));CHECK(untouched(outputs)&&report.published==0&&report.batch.succeeded==3&&report.batch.failed==1&&report.batch.cancelled==0&&report.initialized_sources==2);
    CHECK(report.batch.peak_active_job_lifetimes>=1&&report.batch.peak_active_job_lifetimes<=(workers<4?workers:4)&&report.controller.current_bytes==0);
    for(unsigned i=0;i<4;++i){CHECK(report.jobs[i].status==(i==2?fitch_job_status::failed:fitch_job_status::succeeded)&&report.jobs[i].output.current_bytes==0);larch3::object_handle absent{};CHECK(!w.lookup(requests[i].destination,absent,err));if(i!=2)CHECK(report.jobs[i].reassignment.dp_passes==2&&report.jobs[i].validation.nodes==6&&report.jobs[i].output.peak_bytes>0);}
    CHECK(memory.current()==current&&memory.allocation_count()>allocations&&w.reserved_bytes()==reserved&&w.object_count()==4&&w.load_count()==2&&w.inspection_count()==0);
    // No poisoned names/slots after successful siblings were discarded.
    requests[2].source=small;REQUIRE(w.fitch_trees(requests,4,outputs,report,err));success_report(w,report,outputs,4,workers);
    const auto* output=w.graph_view(outputs[0],err);REQUIRE(output);uint64_t score{},ua{};CHECK(exact(*w.graph_view(small,err),*output,score,ua));
    // Duplicate primary names are legal for Fitch, not anchored SPR/clades.
    larch3::clade_row rows[16]{};larch3::clade_page page{};CHECK(!w.inventory(outputs[0],{},rows,16,page,err));larch3::run_handle run{};
    constexpr uint64_t roots[4]{1,1,1,1};CHECK(!w.begin_run("ineligible",outputs[0],roots,4,1,1,2718,run,err));
    REQUIRE(w.drop_graph(parent,err)&&w.drop_graph(big,err)&&w.drop_graph(other,err)&&w.drop_graph(small,err));
    CHECK(exact(*output,*output,score,ua));w.clear();CHECK(memory.current()==0);
  }
}

errc rejected(larch3::workspace& w,memory_budget& memory,const larch3::resident_fitch_request* requests,size_t count){
  const auto current=memory.current(),peak=memory.peak(),allocations=memory.allocation_count(),copies=memory.tracked_copy_bytes(),reserved=w.reserved_bytes(),objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();
  larch3::object_handle out[4]{};sentinels(out);larch3::resident_fitch_report report{};report.published=99;report.batch.succeeded=99;report.batch.peak_active_job_lifetimes=99;report.controller.current_bytes=99;error err{};
  CHECK(!w.fitch_trees(requests,count,out,report,err)&&untouched(out));CHECK(report.published==0&&report.batch.succeeded==0&&report.batch.peak_active_job_lifetimes==0&&report.controller.current_bytes==0);
  CHECK(memory.current()==current&&memory.peak()==peak&&memory.allocation_count()==allocations&&memory.tracked_copy_bytes()==copies&&w.reserved_bytes()==reserved&&w.object_count()==objects&&w.load_count()==loads&&w.inspection_count()==inspections);
  return err.code;
}
void preflight(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},foreign_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o},foreign{foreign_memory,o};larch3::object_handle parent{},tree{},stale{},foreign_parent{},foreign_tree{};larch3::run_handle run{};
    REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.sample("old",parent,1979,12,stale,err)&&w.drop_graph(stale,err)&&foreign.load("parent",path,foreign_parent,err)&&foreign.sample("tree",foreign_parent,1979,12,foreign_tree,err));
    larch3::resident_fitch_request r[4]{{tree,"a"},{tree,"b"},{tree,"c"},{tree,"d"}};rejected(w,memory,nullptr,1);rejected(w,memory,r,0);rejected(w,memory,r,5);
    const char* invalid[]{nullptr,"","bad-name","parent"};for(auto name:invalid){r[0].destination=name;rejected(w,memory,r,1);}char long_name[65]{};memset(long_name,'x',64);r[0].destination=long_name;rejected(w,memory,r,1);
    r[0]={tree,"a"};r[1].destination="a";rejected(w,memory,r,2);r[1].destination="b";
    const larch3::object_handle invalid_sources[]{parent,foreign_tree,stale,{}, {99,1,&w}, {tree.slot,tree.generation+1,&w}};
    for(auto source:invalid_sources){r[0].source=source;rejected(w,memory,r,1);}r[0].source=tree;
    REQUIRE(w.begin_run("reserved",tree,smaller_roots,4,1,1,2718,run,err));r[0].destination="reserved";rejected(w,memory,r,1);
    REQUIRE(w.advance(run,err));larch3::object_handle merged{};REQUIRE(w.finish("merged",run,merged,err)&&w.retire_run(run,err));r[0]={merged,"a"};rejected(w,memory,r,1);r[0]={tree,"a"};
    // Thirteen existing graphs leave only three slots, not enough for four.
    while(w.object_count()<13){char name[32]{};snprintf(name,sizeof(name),"extra_%llu",(unsigned long long)w.object_count());larch3::object_handle extra{};REQUIRE(w.sample(name,parent,1979,12,extra,err));}
    rejected(w,memory,r,4);larch3::resident_fitch_report report{};larch3::object_handle out[4]{};REQUIRE(w.fitch_trees(r,3,out,report,err));CHECK(w.object_count()==16&&report.published==3);r[0].destination="no_slot";rejected(w,memory,r,1);
    w.clear();foreign.clear();CHECK(memory.current()==0&&foreign_memory.current()==0);
  }
}

void limits(const char* path,storage_backend backing,uint32_t workers){
  // Actual LIMIT arithmetic, including valid exact UINT64_MAX, not an
  // overflow-sentinel shortcut. Huge quotas do not allocate huge buffers.
  for(unsigned mode=0;mode<6;++mode){memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
    if(mode<2)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.output_bytes-uint64_t(mode==1);
    if(mode==2){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes;}
    if(mode==3){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes+1;}
    if(mode==4){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__/2+1;}
    if(mode==5)o.output_bytes=1;
    {
      larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},out[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
      larch3::resident_fitch_request r[4]{{tree,"a"},{tree,"b"},{tree,"c"},{tree,"d"}};larch3::resident_fitch_report report{};
      if(mode==1||mode==3||mode==4)CHECK(rejected(w,memory,r,mode==4?4:1)==(mode==1?errc::resource_limit:errc::overflow));
      else if(mode==5){const auto current=memory.current();sentinels(out);CHECK(!w.fitch_trees(r,1,out,report,err)&&untouched(out)&&report.published==0&&report.jobs[0].output.current_bytes==0&&report.controller.current_bytes==0&&memory.current()==current);}
      else {REQUIRE(w.fitch_trees(r,1,out,report,err));success_report(w,report,out,1,workers);CHECK(report.reserved_bytes==o.aggregate_bytes);
        const auto private_current=w.graph_view(out[0],err)->memory->current(),main_before=memory.current();
        // Holding the first private quota leaves no room for a second batch.
        r[0].destination="next";rejected(w,memory,r,1);const auto stale=out[0];REQUIRE(w.drop_graph(stale,err));
        CHECK(memory.current()<main_before&&private_current>0&&w.reserved_bytes()==memory.limit());
        REQUIRE(w.fitch_trees(r,1,out,report,err));CHECK(out[0].slot==stale.slot&&out[0].generation>stale.generation&&!w.graph_view(stale,err));}
      w.clear();CHECK(memory.current()==0);
    }
  }
}
void stopped(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},out[4]{};REQUIRE(w.load("parent",path,parent,err)&&w.sample("tree",parent,1979,12,tree,err));
    const auto current=memory.current(),reserved=w.reserved_bytes();REQUIRE(stop.request_stop());larch3::resident_fitch_request r[4]{{tree,"a"},{tree,"b"},{tree,"c"},{tree,"d"}};
    larch3::resident_fitch_report report{};report.batch.peak_active_job_lifetimes=99;sentinels(out);
    CHECK(!w.fitch_trees(r,4,out,report,err)&&untouched(out)&&report.published==0&&report.batch.succeeded==0&&report.batch.cancelled==4&&report.batch.peak_active_job_lifetimes==0&&report.controller.current_bytes==0);
    for(unsigned i=0;i<4;++i)CHECK(report.jobs[i].status==fitch_job_status::cancelled&&report.jobs[i].output.current_bytes==0);
    CHECK(memory.current()==current&&w.reserved_bytes()==reserved&&w.object_count()==2&&w.load_count()==1&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&stop.stop_requested());
  }
}
void nonreference_boundary(storage_backend backing,uint32_t workers){
  // Component control for the nonreference-UA case: normal native imports use
  // reference UA. Do not mutate a borrowed resident graph to manufacture one.
  memory_budget memory{uint64_t{32}<<20},boundary_memory{uint64_t{8}<<20},output_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);error err{};
  graph boundary{},source{},out{};auto b=load_options_for(boundary_memory,o);REQUIRE(boundary.initialize({.nodes=1,.strings=1},b,err));boundary.strings[0]='A';boundary.reference_sequence={0,1};REQUIRE(finalize_graph(boundary,b,err));
  genome_handle changed{};REQUIRE(boundary.genome_storage.update({},1,1,0,changed,err));auto so=load_options_for(memory,o);so.root_boundary={&boundary.genome_storage,changed};
  REQUIRE(source.initialize({.nodes=2,.edges=1,.mutations=1,.alleles=1,.strings=2,.samples=1},so,err));source.strings[0]='A';source.strings[1]='x';source.reference_sequence={0,1};source.samples[0]={1,1};source.nodes[1].sample_count=1;
  source.edges[0]={.parent=0,.child=1,.mutation_count=1};source.mutations[0]={.position=1,.parent=1,.reference=0,.has_reference=true,.allele_count=1};source.alleles[0]=0;
  REQUIRE(finalize_graph(source,so,err));fitch_metrics m{};REQUIRE(direct_fitch(source,out,output_memory,o,m,err));uint64_t score{},ua{};CHECK(exact(source,out,score,ua)&&score==1&&ua==1&&m.score==1&&fitch_test::base(out,out.root,1)==1);
}
} // namespace

int main(){
  char path[]="/tmp/ogi-resident-fitch-XXXXXX",small_path[]="/tmp/ogi-resident-fitch-small-XXXXXX";const auto fd=mkstemp(path),small_fd=mkstemp(small_path);
  if(fd<0||small_fd<0){perror("mkstemp");if(fd>=0){close(fd);unlink(path);}if(small_fd>=0){close(small_fd);unlink(small_path);}return 1;}close(fd);close(small_fd);unlink(path);unlink(small_path);
  {memory_budget memory{uint64_t{64}<<20};graph source{},small{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!fitch_test::fixture(small,{.memory=&memory},err)||!save_native(source,path,memory,err)||!save_native(small,small_path,memory,err)){
    fprintf(stderr,"cannot create resident Fitch fixtures: %s\n",err.message);unlink(path);unlink(small_path);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){diverse_success(path,backing,count);for(auto phase:phases)retained_phase(path,small_path,backing,count,phase);
    mixed_and_cleanup(path,small_path,backing,count);preflight(path,backing,count);limits(path,backing,count);stopped(path,backing,count);nonreference_boundary(backing,count);}
  unlink(path);unlink(small_path);return failures?1:0;
}
