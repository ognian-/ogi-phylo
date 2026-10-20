#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident sample batch assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
void sentinels(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]={uint32_t(90+i),700+i,nullptr};}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!same_handle(out[i],{uint32_t(90+i),700+i,nullptr}))return false;return true;}
load_options options_for(memory_budget& memory,const larch3::workspace_options& o){return {.memory=&memory,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
load_options frozen_options(memory_budget& memory,const graph& source,const larch3::workspace_options& o){auto out=options_for(memory,o);out.root_boundary={&source.genome_storage,source.nodes[source.root].genome};return out;}
bool read_source(const char* path,graph& out,memory_budget& memory,const larch3::workspace_options& o,error& err){input_source input{};auto options=options_for(memory,o);return input.open(path,{},memory,err)&&load_native(input.view(),options,out,err)&&finalize_graph(out,options,err);}
// Literal C40 union: UA,rootAB,innerAB,rootAC,innerAC,a,b,c. Two real choices.
bool literal_source(graph& g,const load_options& o,error& err){
  constexpr uint64_t parents[10]{0,0,1,1,2,2,3,3,4,4},children[10]{1,3,2,7,5,6,4,6,5,7},clades[10]{0,0,0,1,0,1,0,1,0,1};constexpr int32_t states[8]{0,1,2,1,2,0,0,0};
  if(!g.initialize({.nodes=8,.edges=10,.mutations=10,.alleles=10,.strings=7,.samples=3},o,err))return false;
  g.strings[0]='A';g.strings[1]='a';g.strings[2]='b';g.strings[3]='c';g.strings[4]='r';g.strings[5]=0;g.strings[6]='x';g.reference_sequence={0,1};g.reference_id={4,3};
  for(uint64_t n=0;n<8;++n){g.nodes[n].source_id=int64_t(n);if(n>=5){auto& node=g.nodes[n];node.samples_begin=n-5;node.sample_count=1;node.compat_sample_present=true;node.compat_sample={n-4,1};g.samples[n-5]=node.compat_sample;}}
  for(uint64_t e=0;e<10;++e){const bool b=e==1||e>=6;g.edges[e]={.source_id=int64_t(e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=e,.mutation_count=1,.weight=b?1.25f:-0.0f};
    g.mutations[e]={.position=1,.parent=states[parents[e]],.reference=0,.has_reference=true,.alleles_begin=e,.allele_count=1,.chromosome={4,3}};g.alleles[e]=states[children[e]];}
  return finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
// Same three-leaf tree either directly, or below48 unary C nodes. Ordinary
// sampling permits unary nodes; this is deliberately NOT an SPR fixture.
bool variable_source(graph& g,const load_options& o,error& err){
  constexpr uint64_t nodes=54;uint64_t parents[54]{0,0,1,1,2,2},children[54]{1,6,2,5,3,4},clades[54]{0,0,0,1,0,1};
  for(uint64_t n=6;n<53;++n){parents[n]=n;children[n]=n+1;}parents[53]=53;children[53]=1;
  auto state=[](uint64_t n){return n==0||(n>=3&&n<=5)?0:n==2?2:1;};uint64_t changes{};for(uint64_t e=0;e<54;++e)changes+=state(parents[e])!=state(children[e]);
  if(!g.initialize({.nodes=nodes,.edges=54,.mutations=changes,.alleles=changes,.strings=4,.samples=3},o,err))return false;
  g.strings[0]='A';g.strings[1]='a';g.strings[2]='b';g.strings[3]='c';g.reference_sequence={0,1};
  for(uint64_t n=0;n<nodes;++n){g.nodes[n].source_id=int64_t(n);if(n>=3&&n<=5){auto& node=g.nodes[n];node.samples_begin=n-3;node.sample_count=1;node.compat_sample_present=true;node.compat_sample={n-2,1};g.samples[n-3]=node.compat_sample;}}
  uint64_t at{};for(uint64_t e=0;e<54;++e){auto& edge=g.edges[e];edge={.source_id=int64_t(e),.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=-0.0f};
    if(state(edge.parent)!=state(edge.child)){g.mutations[at]={.position=1,.parent=state(edge.parent),.alleles_begin=at,.allele_count=1};g.alleles[at++]=state(edge.child);edge.mutation_count=1;}}
  return at==changes&&finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
bool literal_sample(const graph& source,const graph& out,unsigned choice){
  constexpr uint64_t nodes[2][6]{{0,1,2,7,5,6},{0,3,4,6,5,7}},edges[2][5]{{0,2,3,4,5},{1,6,7,8,9}};
  if(choice>1||source.nodes.size()!=8||source.edges.size()!=10||out.nodes.size()!=6||out.edges.size()!=5||out.mutations.size()!=5||out.alleles.size()!=5||out.root!=0)return false;
  constexpr int32_t states[6]{0,1,2,0,0,0};for(uint64_t n=0;n<6;++n)if(out.nodes[n].source_id!=int64_t(nodes[choice][n])||larch3_test::base(out,n,1)!=states[n])return false;
  for(uint64_t e=0;e<5;++e)if(out.edges[e].source_id!=int64_t(edges[choice][e])||larch3_test::float_bits(out.edges[e].weight)!=(choice?larch3_test::float_bits(1.25f):0x80000000U))return false;
  return larch3_test::independent_sample(source,out,1979,choice?12:14);
}
bool same_metrics(const sampling_metrics& a,const sampling_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(selected_nodes);FIELD(selected_edges);FIELD(selected_mutations);FIELD(selected_alleles);FIELD(clades);FIELD(choice_groups);FIELD(rng_draws);FIELD(source_edges_examined);FIELD(selection_signature);FIELD(workspace_bytes);FIELD(payload_copied_bytes);
#undef FIELD
  return true;
}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_charge(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_charge(anchored_budget_observation a,anchored_budget_observation b){return a.limit==b.limit&&a.current==b.current&&a.peak==b.peak&&a.scratch_peak==b.scratch_peak&&a.allocations==b.allocations&&a.copies==b.copies;}
struct graph_stamp {graph_metrics graph{},pool{};genome_metrics genome{};uint64_t index{};};
graph_stamp observe(const graph& g){return {g.metrics,g.pool.metrics,g.genome_storage.metrics(),g.genome_storage.index_bytes()};}
bool same_graph_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);FIELD(source_records);FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
bool unchanged(graph_stamp a,const graph& g){const auto b=observe(g);return same_graph_metrics(a.graph,b.graph)&&same_graph_metrics(a.pool,b.pool)&&a.genome.updates==b.genome.updates&&a.genome.unchanged_updates==b.genome.unchanged_updates&&a.genome.intern_hits==b.genome.intern_hits&&a.index==b.index;}
void success_report(larch3::workspace& w,const larch3::object_handle (&outputs)[4],const larch3::resident_sample_report& r,size_t count,uint32_t workers){
  CHECK(r.count==count&&r.published==count&&r.source_prepared&&!r.cancelled&&r.controller.current_bytes==0&&r.controller.peak_bytes>0&&r.batch.submitted==count&&r.batch.succeeded==count&&r.batch.failed==0&&r.batch.cancelled==0&&r.batch.workers_requested==workers&&r.batch.workers_used==workers);
  error err{};larch3::workspace_snapshot snapshot{};REQUIRE(w.list_objects(snapshot,err));
  for(size_t i=0;i<count;++i){const auto* g=w.graph_view(outputs[i],err);REQUIRE(g);const auto& job=r.jobs[i];CHECK(job.id==r.start+i&&job.status==sampling_job_status::succeeded&&job.problem==errc::none&&job.output.current_bytes==g->memory->current()&&job.output.limit_bytes==g->memory->limit()&&job.output.peak_bytes>=job.output.current_bytes&&job.validation.nodes==g->nodes.size()&&job.validation.edges==g->edges.size()&&g->metrics.workers_used==1);
    bool found{};for(uint64_t n=0;n<snapshot.graph_count;++n)if(same_handle(snapshot.graphs[n].handle,outputs[i])){found=true;CHECK(snapshot.graphs[n].kind==larch3::object_kind::sampled_tree&&snapshot.graphs[n].private_budget&&snapshot.graphs[n].load_number==0);}CHECK(found);}
}
bool projection(const graph& a,const graph& b){
  if(a.root!=b.root||a.nodes.size()!=b.nodes.size()||a.edges.size()!=b.edges.size()||a.mutations.size()!=b.mutations.size()||a.alleles.size()!=b.alleles.size()||!larch3_test::same_text(a,a.reference_sequence,b,b.reference_sequence)||!larch3_test::same_text(a,a.reference_id,b,b.reference_id))return false;
  for(uint64_t n=0;n<a.nodes.size();++n)if(!larch3_test::same_node_payload(a,n,b,n,false))return false;
  for(uint64_t e=0;e<a.edges.size();++e)if(a.edges[e].parent!=b.edges[e].parent||a.edges[e].child!=b.edges[e].child||!larch3_test::same_edge_payload(a,e,b,e,false))return false;return true;
}
void diverse(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},expected_memory{uint64_t{128}<<20};auto o=larch3_test::options(backing,workers);error err{};graph reference{},expected[4]{};sampling_metrics metrics[4]{};
  REQUIRE(read_source(path,reference,reference_memory,o,err));{memory_budget setup{uint64_t{8}<<20};tree_sampler sampler{};REQUIRE(sampler.initialize(reference,frozen_options(setup,reference,o),err));constexpr unsigned choices[4]{1,1,0,1};
    for(unsigned i=0;i<4;++i){auto options=frozen_options(expected_memory,reference,o);REQUIRE(sampler.sample(1979,12+i,expected[i],options,metrics[i],err)&&sampler.verify(expected[i],options,err));CHECK(literal_sample(reference,expected[i],choices[i]));}}
  REQUIRE(!larch3_test::same_graph(expected[0],expected[2]));
  {
    larch3::workspace w{memory,o};larch3::object_handle source{},outputs[4]{};larch3::resident_sample_report report{};REQUIRE(w.load("source",path,source,err));const auto stamp=observe(*w.graph_view(source,err));const auto* stable=w.graph_view(source,err);
    REQUIRE(w.sample_trees("out",source,1979,12,4,outputs,report,err));success_report(w,outputs,report,4,workers);CHECK(same_handle(report.source,source)&&report.seed==1979&&report.start==12&&report.reserved_bytes==memory.limit()+o.controller_bytes+4*o.output_bytes&&w.reserved_bytes()==memory.limit()+4*o.output_bytes);
    larch3::object_handle absent{};CHECK(!w.lookup("out",absent,err)&&w.graph_view(source,err)==stable&&unchanged(stamp,*stable)&&larch3_test::same_graph(*stable,reference));
    for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"out_%u",i);larch3::object_handle named{};REQUIRE(w.lookup(name,named,err));CHECK(same_handle(named,outputs[i])&&larch3_test::same_graph(*w.graph_view(outputs[i],err),expected[i])&&same_metrics(report.jobs[i].sampling,metrics[i]));
      CHECK(report.jobs[i].sampling.choice_groups==1&&report.jobs[i].sampling.rng_draws==1&&report.jobs[i].sampling.source_edges_examined==6&&report.jobs[i].validation.leaves==3);
      for(unsigned j=0;j<i;++j)CHECK(w.graph_view(outputs[i],err)->memory!=w.graph_view(outputs[j],err)->memory);}
    REQUIRE(w.drop_graph(source,err));for(unsigned i=0;i<4;++i)CHECK(larch3_test::same_graph(*w.graph_view(outputs[i],err),expected[i]));
    larch3::resident_fitch_request requests[4]{};const char* fitch_names[4]{"f0","f1","f2","f3"};for(unsigned i=0;i<4;++i)requests[i]={outputs[i],fitch_names[i]};larch3::object_handle fitch[4]{};larch3::resident_fitch_report fr{};REQUIRE(w.fitch_trees(requests,4,fitch,fr,err));for(unsigned i=0;i<4;++i)CHECK(larch3_test::exact_assignment(expected[i],*w.graph_view(fitch[i],err)));
    memory_budget merge_memory{uint64_t{32}<<20},direct_memory{uint64_t{32}<<20};graph merged_control{};{merge_dag merger{};REQUIRE(merger.initialize(options_for(merge_memory,o),err));for(const auto& g:expected)REQUIRE(merger.add(g,err));REQUIRE(merger.snapshot(merged_control,options_for(direct_memory,o),err));}
    larch3::resident_merge_report mr{};larch3::object_handle merged{};REQUIRE(w.merge_graphs("merged",outputs,4,merged,mr,err));CHECK(larch3_test::same_graph(*w.graph_view(merged,err),merged_control)&&merged_control.nodes.size()==8&&merged_control.edges.size()==10);
    if(backing==storage_backend::chain&&workers==1){char saved_path[]="/tmp/ogi-sample-batch-save-XXXXXX";const auto fd=mkstemp(saved_path);REQUIRE(fd>=0);close(fd);unlink(saved_path);memory_budget writer{uint64_t{128}<<10},reload_memory{uint64_t{32}<<20};native_save_metrics saved{};graph loaded{};
      REQUIRE(w.save_graph(outputs[0],saved_path,writer,err,saved));REQUIRE(read_source(saved_path,loaded,reload_memory,o,err));CHECK(projection(expected[0],loaded)&&writer.current()==0&&writer.scratch_current()==0);CHECK(unlink(saved_path)==0);}
    for(auto output:outputs)REQUIRE(w.drop_graph(output,err));CHECK(larch3_test::same_graph(*w.graph_view(merged,err),merged_control));for(unsigned i=0;i<4;++i)CHECK(larch3_test::exact_assignment(expected[i],*w.graph_view(fitch[i],err)));
    CHECK(w.load_count()==1&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&w.reserved_bytes()==memory.limit());
  }
}
void all_kinds(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle loaded{},sample{},fitch[4]{},merged{};REQUIRE(w.load("loaded",path,loaded,err)&&w.sample("sample",loaded,1979,12,sample,err));larch3::resident_fitch_request request{sample,"fitch"};larch3::resident_fitch_report fr{};REQUIRE(w.fitch_trees(&request,1,fitch,fr,err));larch3::resident_merge_report mr{};REQUIRE(w.merge_graphs("merged",&loaded,1,merged,mr,err));
    const larch3::object_handle sources[4]{loaded,sample,fitch[0],merged};
    for(auto source:sources){const auto* g=w.graph_view(source,err);REQUIRE(g);const auto stamp=observe(*g);const auto private_before=observe(*g->memory);larch3::object_handle outputs[4]{};larch3::resident_sample_report report{};
      {memory_budget setup{uint64_t{8}<<20},reference_output{uint64_t{32}<<20};tree_sampler sampler{};REQUIRE(sampler.initialize(*g,frozen_options(setup,*g,o),err));REQUIRE(w.sample_trees("kind",source,1979,12,4,outputs,report,err));success_report(w,outputs,report,4,workers);
        for(unsigned i=0;i<4;++i){graph expected{};sampling_metrics metrics{};auto options=frozen_options(reference_output,*g,o);REQUIRE(sampler.sample(1979,12+i,expected,options,metrics,err)&&sampler.verify(expected,options,err));CHECK(larch3_test::same_graph(expected,*w.graph_view(outputs[i],err))&&larch3_test::independent_sample(*g,*w.graph_view(outputs[i],err),1979,12+i));}}
      CHECK(unchanged(stamp,*g));if(g->memory!=&memory)CHECK(same_charge(private_before,observe(*g->memory)));for(auto output:outputs)REQUIRE(w.drop_graph(output,err));}
    w.clear();CHECK(memory.current()==0);
  }
}
errc rejected(larch3::workspace& w,memory_budget& memory,const char* prefix,larch3::object_handle source,uint64_t start,size_t count){
  const auto before=observe(memory);const auto current=w.owned_bytes(),reserved=w.reserved_bytes(),objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();larch3::object_handle out[4]{};sentinels(out);larch3::resident_sample_report report{};report.published=99;report.source_prepared=true;report.batch.succeeded=99;report.controller.current_bytes=99;error err{};
  CHECK(!w.sample_trees(prefix,source,1979,start,count,out,report,err)&&untouched(out)&&report.published==0&&!report.source_prepared&&report.batch.succeeded==0&&report.controller.current_bytes==0);
  CHECK(same_charge(before,observe(memory))&&w.owned_bytes()==current&&w.reserved_bytes()==reserved&&w.object_count()==objects&&w.load_count()==loads&&w.inspection_count()==inspections);return err.code;
}
void preflight(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},foreign_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o},foreign{foreign_memory,o};larch3::object_handle source{},foreign_source{},stale{},occupied{};REQUIRE(w.load("source",path,source,err)&&foreign.load("source",path,foreign_source,err)&&w.sample("stale",source,1979,12,stale,err)&&w.drop_graph(stale,err));
    rejected(w,memory,"out",source,12,0);rejected(w,memory,"out",source,12,5);CHECK(rejected(w,memory,"out",source,__UINT64_MAX__,2)==errc::overflow);
    const char* names[]{nullptr,"","bad-name"};for(auto name:names)rejected(w,memory,name,source,12,4);char too_long[63]{};memset(too_long,'x',62);rejected(w,memory,too_long,source,12,4);
    const larch3::object_handle invalid[]{foreign_source,stale,{}, {99,1,&w},{source.slot,source.generation+1,&w}};for(auto bad:invalid)rejected(w,memory,"out",bad,12,4);
    REQUIRE(w.sample("occupied_2",source,1979,12,occupied,err));rejected(w,memory,"occupied",source,12,4);REQUIRE(w.drop_graph(occupied,err));
    // Prefix is a namespace recipe, not a graph owner; an unsuffixed graph may
    // coexist, and all61 prefix bytes must survive generated suffixes.
    larch3::object_handle prefix_owner{};REQUIRE(w.load("batch",path,prefix_owner,err));larch3::object_handle outputs[4]{};sentinels(outputs);larch3::resident_sample_report report{};
    REQUIRE(w.sample_trees("batch",source,__UINT64_MAX__,__UINT64_MAX__,1,outputs,report,err));success_report(w,outputs,report,1,workers);CHECK(outputs[1].slot==91&&outputs[2].generation==702&&outputs[3].owner==nullptr&&report.jobs[0].id==__UINT64_MAX__&&w.graph_view(prefix_owner,err));
    const auto old=outputs[0];REQUIRE(w.drop_graph(old,err));REQUIRE(w.sample_trees("batch",source,1979,12,1,outputs,report,err));CHECK(outputs[0].slot==old.slot&&outputs[0].generation>old.generation&&!w.graph_view(old,err));REQUIRE(w.drop_graph(outputs[0],err));
    char longest[62]{};memset(longest,'p',61);REQUIRE(w.sample_trees(longest,source,1979,__UINT64_MAX__-3,4,outputs,report,err));for(unsigned i=0;i<4;++i){char name[64]{};memcpy(name,longest,61);name[61]='_';name[62]=char('0'+i);larch3::object_handle named{};REQUIRE(w.lookup(name,named,err));CHECK(same_handle(named,outputs[i])&&report.jobs[i].id==__UINT64_MAX__-3+i);REQUIRE(w.drop_graph(outputs[i],err));}
    while(w.object_count()<13){char name[32]{};snprintf(name,sizeof(name),"extra_%llu",(unsigned long long)w.object_count());larch3::object_handle h{};REQUIRE(w.sample(name,source,1979,12,h,err));}rejected(w,memory,"full",source,12,4);REQUIRE(w.sample_trees("full",source,1979,12,3,outputs,report,err));CHECK(w.object_count()==16&&report.published==3);rejected(w,memory,"no_slot",source,12,1);
    w.clear();foreign.clear();CHECK(memory.current()==0&&foreign_memory.current()==0);
  }
}
void mixed(const char* path,storage_backend backing,uint32_t workers){
  memory_budget reference_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);error err{};graph reference{};REQUIRE(read_source(path,reference,reference_memory,o,err));uint64_t peaks[2]{};
  {memory_budget setup{uint64_t{8}<<20};tree_sampler sampler{};REQUIRE(sampler.initialize(reference,frozen_options(setup,reference,o),err));for(unsigned variant=0;variant<2;++variant){memory_budget output_memory{uint64_t{32}<<20};{graph output{};sampling_metrics metrics{};auto options=frozen_options(output_memory,reference,o);const auto id=variant?12:14;REQUIRE(sampler.sample(1979,id,output,options,metrics,err)&&sampler.verify(output,options,err));CHECK(output.nodes.size()==(variant?54:6)&&output.edges.size()==(variant?53:5)&&larch3_test::independent_sample(reference,output,1979,id));peaks[variant]=output_memory.peak();}CHECK(output_memory.current()==0);}}
  REQUIRE(peaks[1]>peaks[0]&&peaks[0]>1);o.output_bytes=peaks[0];memory_budget memory{uint64_t{64}<<20};
  {
    larch3::workspace w{memory,o};larch3::object_handle source{},outputs[4]{};REQUIRE(w.load("source",path,source,err));const auto main_before=memory.current(),reserve=w.reserved_bytes(),allocations=memory.allocation_count();const auto stamp=observe(*w.graph_view(source,err));larch3::resident_sample_report report{};sentinels(outputs);
    CHECK(!w.sample_trees("mixed",source,1979,12,4,outputs,report,err)&&untouched(outputs)&&report.source_prepared&&report.published==0&&report.batch.succeeded==1&&report.batch.failed==3&&report.batch.cancelled==0&&report.controller.current_bytes==0);
    for(unsigned i=0;i<4;++i){CHECK(report.jobs[i].id==12+i&&report.jobs[i].status==(i==2?sampling_job_status::succeeded:sampling_job_status::failed)&&report.jobs[i].output.current_bytes==0&&report.jobs[i].output.limit_bytes==peaks[0]);char name[16]{};snprintf(name,sizeof(name),"mixed_%u",i);larch3::object_handle absent{};CHECK(!w.lookup(name,absent,err));if(i==2)CHECK(report.jobs[i].validation.nodes==6&&report.jobs[i].output.peak_bytes>0);else CHECK(report.jobs[i].problem==errc::resource_limit);}
    CHECK(memory.current()==main_before&&memory.allocation_count()>allocations&&w.reserved_bytes()==reserve&&w.object_count()==1&&unchanged(stamp,*w.graph_view(source,err))&&larch3_test::same_graph(reference,*w.graph_view(source,err))&&w.load_count()==1&&w.inspection_count()==0);
    REQUIRE(w.sample_trees("mixed",source,1979,14,1,outputs,report,err));success_report(w,outputs,report,1,workers);CHECK(larch3_test::independent_sample(reference,*w.graph_view(outputs[0],err),1979,14));w.clear();CHECK(memory.current()==0);
  }
  printf("resident_sample_batch backing=%s workers=%u small_peak=%llu large_peak=%llu discarded_native_success=1\n",backing==storage_backend::chain?"chain":"cdra",workers,(unsigned long long)peaks[0],(unsigned long long)peaks[1]);
}
bool same_working(const working_tree& a,const working_tree& b){
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry u{},v{};const auto ah=a.source()->genome_storage.next(ac,u),bh=b.source()->genome_storage.next(bc,v);if(ah!=bh)return false;if(!ah)break;if(u.position!=v.position||u.base!=v.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}return true;
}
void retained(const char* path,const char* large_path,storage_backend backing,uint32_t workers,larch3::run_phase phase){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},saved_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);if(phase==larch3::run_phase::failed)o.max_node_site_work=30;error err{};graph reference{},sample{},saved{};REQUIRE(read_source(large_path,reference,reference_memory,o,err));
  {memory_budget setup{uint64_t{8}<<20};tree_sampler sampler{};REQUIRE(sampler.initialize(reference,frozen_options(setup,reference,o),err));sampling_metrics metrics{};auto options=frozen_options(sample_memory,reference,o);REQUIRE(sampler.sample(1979,12,sample,options,metrics,err));}
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},source{},saved_handle{};larch3::run_handle run{};REQUIRE(w.load("parent",large_path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.load("source",path,source,err)&&w.begin_run("reserved_0",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));if(phase==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}else if(phase!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::finalized)REQUIRE(w.finish("saved",run,saved_handle,err)&&direct.snapshot_merged(saved,options_for(saved_memory,o),err));}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==phase);const auto* resident=w.search_view(run,err);REQUIRE(resident);const graph* views[8]{};anchored_budget_observation private_before[12]{};for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);for(unsigned p=0;p<3;++p)private_before[i*3+p]=resident->graph_budget(i,p);}
    const auto controller_before=observe(*resident->atlas()->memory());const auto merge_before=resident->metrics().merge_budget;const auto stamp=observe(*w.graph_view(source,err));const larch3::object_handle sources[3]{parent,tree,source};graph_stamp stamps[3]{};for(unsigned i=0;i<3;++i)stamps[i]=observe(*w.graph_view(sources[i],err));rejected(w,memory,"reserved",source,12,4);
    larch3::object_handle outputs[4]{};larch3::resident_sample_report report{};REQUIRE(w.sample_trees("new",source,1979,12,4,outputs,report,err));success_report(w,outputs,report,4,workers);constexpr unsigned choices[4]{1,1,0,1};for(unsigned i=0;i<4;++i)CHECK(literal_sample(*w.graph_view(source,err),*w.graph_view(outputs[i],err),choices[i]));
    CHECK(w.search_view(run,err)==resident&&larch3_test::same_session(*resident,direct)&&same_charge(controller_before,observe(*resident->atlas()->memory()))&&same_charge(merge_before,resident->metrics().merge_budget)&&unchanged(stamp,*w.graph_view(source,err)));
    CHECK(larch3_test::same_graph(*w.graph_view(parent,err),reference)&&larch3_test::same_graph(*w.graph_view(tree,err),sample)&&w.load_count()==2&&w.inspection_count()==0);for(unsigned i=0;i<3;++i)CHECK(unchanged(stamps[i],*w.graph_view(sources[i],err)));
    for(unsigned i=0;i<4;++i){CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i))&&same_working(*resident->working(i),*direct.working(i)));for(unsigned p=0;p<3;++p)CHECK(same_charge(private_before[i*3+p],resident->graph_budget(i,p)));}if(saved_handle.owner)CHECK(larch3_test::same_graph(*w.graph_view(saved_handle,err),saved));REQUIRE(w.retire_run(run,err));w.clear();CHECK(memory.current()==0);
  }CHECK(control.current()==0);
}
void limits(const char* path,storage_backend backing,uint32_t workers){
  for(unsigned mode=0;mode<7;++mode){memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};if(mode<2)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.output_bytes-uint64_t(mode==1);if(mode==2){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes;}if(mode==3){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.controller_bytes+1;}if(mode==4){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__/2+1;}if(mode==5)o.output_bytes=1;if(mode==6)o.controller_bytes=1;
    {larch3::workspace w{memory,o};larch3::object_handle source{},out[4]{};REQUIRE(w.load("source",path,source,err));larch3::resident_sample_report report{};
      if(mode==1||mode==3||mode==4)CHECK(rejected(w,memory,"out",source,12,mode==4?4:1)==(mode==1?errc::resource_limit:errc::overflow));
      else if(mode>=5){const auto before=memory.current(),reserved=w.reserved_bytes();sentinels(out);CHECK(!w.sample_trees("out",source,1979,12,4,out,report,err)&&untouched(out)&&report.published==0&&report.controller.current_bytes==0&&memory.current()==before&&w.reserved_bytes()==reserved);for(const auto& j:report.jobs)CHECK(j.output.current_bytes==0);if(mode==5)CHECK(report.source_prepared&&report.batch.failed==4);else CHECK(!report.source_prepared&&report.batch.submitted==0);}
      else {sentinels(out);REQUIRE(w.sample_trees("out",source,1979,12,1,out,report,err));success_report(w,out,report,1,workers);CHECK(report.reserved_bytes==o.aggregate_bytes&&out[1].slot==91&&out[2].generation==702&&out[3].owner==nullptr);rejected(w,memory,"held",source,12,1);
        const auto old=out[0];const auto owned=w.owned_bytes(),main_before=memory.current(),private_bytes=w.graph_view(old,err)->memory->current();REQUIRE(w.drop_graph(old,err));CHECK(w.owned_bytes()<owned-private_bytes&&memory.current()<main_before&&w.reserved_bytes()==memory.limit());REQUIRE(w.sample_trees("out",source,1979,12,1,out,report,err));CHECK(out[0].slot==old.slot&&out[0].generation>old.generation&&!w.graph_view(old,err));}
      w.clear();CHECK(memory.current()==0);}
  }
}
void stopped(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {larch3::workspace w{memory,o};larch3::object_handle source{},out[4]{};REQUIRE(w.load("source",path,source,err)&&stop.request_stop());const auto before=observe(memory);const auto reserved=w.reserved_bytes();sentinels(out);larch3::resident_sample_report report{};
    CHECK(!w.sample_trees("out",source,1979,12,4,out,report,err)&&untouched(out)&&report.cancelled&&!report.source_prepared&&report.source_prepare_ns==0&&report.published==0&&report.batch.submitted==0&&report.controller.current_bytes==0&&same_charge(before,observe(memory))&&w.reserved_bytes()==reserved&&w.object_count()==1&&w.load_count()==1&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&stop.stop_requested());}
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-resident-sample-batch-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char names[3][160]{};for(unsigned i=0;i<3;++i)snprintf(names[i],sizeof(names[i]),"%s/input-%u.pb",directory,i);
  {memory_budget memory{uint64_t{64}<<20};error err{};graph literal{},variable{},large{};const bool okay=literal_source(literal,{.memory=&memory},err)&&variable_source(variable,{.memory=&memory},err)&&larch3_test::fixture(large,{.memory=&memory},err)&&save_native(literal,names[0],memory,err)&&save_native(variable,names[1],memory,err)&&save_native(large,names[2],memory,err);if(!okay){fprintf(stderr,"cannot create resident sample batch fixtures: %s\n",err.message);for(auto path:names)unlink(path);rmdir(directory);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){diverse(names[0],backing,count);all_kinds(names[0],backing,count);preflight(names[0],backing,count);mixed(names[1],backing,count);for(auto phase:phases)retained(names[0],names[2],backing,count,phase);limits(names[0],backing,count);stopped(names[0],backing,count);}
  for(auto path:names)unlink(path);rmdir(directory);return failures?1:0;
}
