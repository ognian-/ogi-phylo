#include "larch3_science_fixture.hpp"
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident merge assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
#define REQUIRE(x) do{if(!(x)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t smaller_roots[4]{2,3,2,3};
bool same_handle(larch3::object_handle a,larch3::object_handle b){return a.slot==b.slot&&a.generation==b.generation&&a.owner==b.owner;}
constexpr larch3::object_handle sentinel{99,777,nullptr};
load_options options_for(memory_budget& memory,const larch3::workspace_options& o){return {.memory=&memory,.storage=o.storage,.workers=o.workers,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
bool read_source(const char* path,graph& out,memory_budget& memory,const larch3::workspace_options& o,error& err){
  input_source input{};auto options=options_for(memory,o);return input.open(path,{},memory,err)&&load_native(input.view(),options,out,err)&&finalize_graph(out,options,err);
}
// Three fixed A leaves; two genuine rooted groupings, not duplicate copies.
// Variants: AB|-0, AC|1.25, AB|+0, different reference, different sample,
// conflicting leaf genome, AB|2.5. Every variant is semantically valid.
bool fixture(graph& g,const load_options& o,error& err,unsigned variant){
  constexpr uint64_t parents[5]{0,1,1,2,2},normal[5]{1,2,5,3,4},alternate[5]{1,2,4,3,5},clades[5]{0,0,1,0,1};
  const auto* children=variant==1?alternate:normal;int32_t states[6]{variant==3?1:0,1,2,variant==5?1:0,0,0};uint64_t changes{};
  for(unsigned e=0;e<5;++e)changes+=states[parents[e]]!=states[children[e]];
  if(!g.initialize({.nodes=6,.edges=5,.mutations=changes,.alleles=changes,.strings=10,.samples=3,.annotations=1},o,err))return false;
  g.strings[0]=variant==3?'C':'A';g.strings[1]='a';g.strings[2]='b';g.strings[3]=variant==4?'d':'c';g.strings[4]='r';g.strings[5]=0;g.strings[6]='x';g.strings[7]='n';g.strings[8]='w';g.strings[9]='k';
  g.reference_sequence={0,1};g.reference_id={4,3};g.newick={7,3};g.annotations[0]={4,3};
  for(unsigned n=0;n<6;++n){g.nodes[n].source_id=n%2?-17:991;g.nodes[n].label={4,3};g.nodes[n].annotation_count=1;
    if(n>=3){auto& node=g.nodes[n];node.samples_begin=n-3;node.sample_count=1;node.compat_sample_present=true;node.compat_sample={n-2,1};g.samples[n-3]=node.compat_sample;}}
  uint64_t at{};
  for(unsigned e=0;e<5;++e){auto& edge=g.edges[e];edge={.source_id=e%2?-31:812,.parent=parents[e],.child=children[e],.clade=clades[e],.mutation_begin=at,.weight=variant==1?1.25f:variant==2?0.0f:variant==6?2.5f:-0.0f};
    if(states[edge.parent]!=states[edge.child]){g.mutations[at]={.position=1,.parent=states[edge.parent],.reference=states[0],.has_reference=true,.alleles_begin=at,.allele_count=1,.chromosome={4,3}};
      g.alleles[at++]=states[edge.child];edge.mutation_count=1;}}
  return at==changes&&finalize_graph(g,o,err)&&validate_semantics(g,o,err);
}
// Independent literal union: role IDs are conceptual, NOT native runtime IDs.
// UA, rootAB, innerAB, rootAC, innerAC, a, b, c =>8 nodes and10 edges.
bool literal_union(const graph& g,uint32_t first_zero){
  if(!g.finalized||g.nodes.size()!=8||g.edges.size()!=10||g.mutations.size()!=10||g.alleles.size()!=10||g.reference_sequence.size!=1||g.strings[g.reference_sequence.offset]!='A'||g.reference_id.size||g.newick.size||g.annotations.size()||g.samples.size()!=3)return false;
  uint64_t masks[8]{},role[8]{},seen{};constexpr int32_t states[8]{0,1,2,1,2,0,0,0};
  for(uint64_t k=g.nodes.size();k-- >0;){const auto n=g.topological[k];const auto& node=g.nodes[n];uint64_t r=99;
    if(node.kind==node_kind::leaf){if(!node.compat_sample_present||node.compat_sample.size!=1||node.sample_count!=1)return false;
      const auto name=g.strings[node.compat_sample.offset];if(name<'a'||name>'c')return false;r=5+name-'a';masks[n]=uint64_t{1}<<(name-'a');}
    else {for(uint64_t e=0;e<node.outgoing_count;++e)masks[n]|=masks[g.edges[g.outgoing[node.outgoing_begin+e]].child];
      if(node.kind==node_kind::ua)r=0;
      else {const auto base=larch3_test::base(g,n,1);if(base==2&&masks[n]==3)r=2;else if(base==2&&masks[n]==5)r=4;
        else if(base==1&&masks[n]==7){uint64_t part[2]{};for(uint64_t e=0;e<node.outgoing_count;++e){const auto& edge=g.edges[g.outgoing[node.outgoing_begin+e]];if(edge.clade>1)return false;part[edge.clade]|=masks[edge.child];}
          if(part[0]==3&&part[1]==4)r=1;else if(part[0]==5&&part[1]==2)r=3;}}}
    if(r>=8||(seen&(uint64_t{1}<<r))||node.source_id!=int64_t(n)||node.label.size||node.annotation_count||larch3_test::base(g,n,1)!=states[r])return false;
    role[n]=r;seen|=uint64_t{1}<<r;}
  if(seen!=255||role[g.root]!=0||masks[g.root]!=7)return false;
  constexpr uint64_t parents[10]{0,0,1,1,2,2,3,3,4,4},children[10]{1,3,2,7,5,6,4,6,5,7},clades[10]{0,0,0,1,0,1,0,1,0,1};
  uint64_t found{};
  for(uint64_t e=0;e<g.edges.size();++e){const auto& edge=g.edges[e];uint64_t expected=10;
    for(uint64_t i=0;i<10;++i)if(role[edge.parent]==parents[i]&&role[edge.child]==children[i])expected=i;
    if(expected==10||(found&(uint64_t{1}<<expected))||edge.clade!=clades[expected]||edge.source_id!=int64_t(e)||edge.mutation_count!=1)return false;found|=uint64_t{1}<<expected;
    const bool from_b=expected==1||expected>=6;if(larch3_test::float_bits(edge.weight)!=(from_b?larch3_test::float_bits(1.25f):first_zero))return false;
    const auto& m=g.mutations[edge.mutation_begin];if(m.position!=1||m.parent!=states[parents[expected]]||m.has_reference||m.allele_count!=1||m.chromosome.size||g.alleles[m.alleles_begin]!=states[children[expected]])return false;}
  return found==1023;
}
bool direct_merge(const graph* const* inputs,size_t count,graph& output,memory_budget& output_memory,const larch3::workspace_options& o,error& err){
  memory_budget memory{uint64_t{32}<<20};merge_dag direct{};auto options=options_for(memory,o);options.workers=1;
  if(!direct.initialize(options,err))return false;for(size_t i=0;i<count;++i)if(!direct.add(*inputs[i],err))return false;
  auto out=options_for(output_memory,o);out.workers=1;return direct.snapshot(output,out,err)&&validate_semantics(output,out,err);
}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same_charge(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_charge(anchored_budget_observation a,anchored_budget_observation b){return a.limit==b.limit&&a.current==b.current&&a.peak==b.peak&&a.scratch_peak==b.scratch_peak&&a.allocations==b.allocations&&a.copies==b.copies;}
struct graph_stamp {graph_metrics graph{},pool{};genome_metrics genome{};uint64_t index{};};
graph_stamp observe(const graph& g){return {g.metrics,g.pool.metrics,g.genome_storage.metrics(),g.genome_storage.index_bytes()};}
bool same_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);FIELD(source_records);FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
bool unchanged(graph_stamp a,const graph& g){const auto b=observe(g);return same_metrics(a.graph,b.graph)&&same_metrics(a.pool,b.pool)&&a.genome.updates==b.genome.updates&&a.genome.unchanged_updates==b.genome.unchanged_updates&&a.genome.intern_hits==b.genome.intern_hits&&a.index==b.index;}
void success_report(larch3::workspace& w,larch3::object_handle out,const larch3::resident_merge_report& r,size_t count,uint32_t workers){
  error err{};const auto* g=w.graph_view(out,err);REQUIRE(g);CHECK(r.count==count&&r.added==count&&r.published==1&&r.workers_requested==workers&&r.workers_used==1&&r.snapshot_attempted&&r.snapshot_complete&&r.validated&&!r.cancelled);
  CHECK(r.merge.graphs_added==count&&r.merge.add_calls==count&&r.merge.add_successes==count&&r.merge.add_failures==0&&r.merger.current_bytes==0&&r.merger.peak_bytes>0&&r.output.current_bytes==g->memory->current()&&r.output.limit_bytes==g->memory->limit()&&r.output.peak_bytes>=r.output.current_bytes);
  CHECK(r.validation.nodes_checked==g->nodes.size()&&r.validation.edges_checked==g->edges.size());for(size_t i=0;i<count;++i)CHECK(r.inputs[i].attempted&&r.inputs[i].added&&r.inputs[i].problem==errc::none);
  CHECK(r.output_nodes==g->nodes.size()&&r.output_edges==g->edges.size()&&r.output_mutations==g->mutations.size()&&r.output_alleles==g->alleles.size());
  larch3::workspace_snapshot snapshot{};REQUIRE(w.list_objects(snapshot,err));bool found{};for(uint64_t i=0;i<snapshot.graph_count;++i)if(same_handle(snapshot.graphs[i].handle,out)){found=true;CHECK(snapshot.graphs[i].kind==larch3::object_kind::merged_result&&snapshot.graphs[i].private_budget&&snapshot.graphs[i].load_number==0);}CHECK(found);
}
void diverse(const char* const* paths,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},expected_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);error err{};graph refs[3]{},expected{};
  for(unsigned i=0;i<3;++i)REQUIRE(read_source(paths[i],refs[i],reference_memory,o,err));const graph* control[4]{&refs[0],&refs[2],&refs[1],&refs[0]};REQUIRE(direct_merge(control,4,expected,expected_memory,o,err));CHECK(literal_union(expected,0x80000000U));
  {
    larch3::workspace w{memory,o};larch3::object_handle source[3]{},out{};for(unsigned i=0;i<3;++i){char name[16]{};snprintf(name,sizeof(name),"input_%u",i);REQUIRE(w.load(name,paths[i],source[i],err));}
    const larch3::object_handle inputs[4]{source[0],source[2],source[1],source[0]};graph_stamp stamps[3]{};for(unsigned i=0;i<3;++i)stamps[i]=observe(*w.graph_view(source[i],err));
    larch3::resident_merge_report report{};REQUIRE(w.merge_graphs("joined",inputs,4,out,report,err));success_report(w,out,report,4,workers);
    CHECK(report.reserved_bytes==memory.limit()+o.merge_bytes+o.output_bytes&&w.reserved_bytes()==memory.limit()+o.output_bytes&&report.merge.source_nodes==24&&report.merge.source_edges==20&&report.merge.duplicate_nodes==13&&report.merge.duplicate_edges==10);
    CHECK(literal_union(*w.graph_view(out,err),0x80000000U)&&larch3_test::same_graph(*w.graph_view(out,err),expected));for(unsigned i=0;i<3;++i)CHECK(unchanged(stamps[i],*w.graph_view(source[i],err))&&larch3_test::same_graph(*w.graph_view(source[i],err),refs[i]));
    // Swapping only equal zero weights preserves canonical topology but changes
    // the retained sign on the first occurrence of each duplicated A edge.
    const larch3::object_handle reversed[3]{source[2],source[0],source[1]};larch3::object_handle positive{};REQUIRE(w.merge_graphs("positive",reversed,3,positive,report,err));CHECK(literal_union(*w.graph_view(positive,err),0));
    // Native duplicate weights are minima, not last/max. A larger finite first
    // value is replaced by+0, then the equal -0 preserves that+0 sign.
    larch3::object_handle higher{},minimum{};REQUIRE(w.load("higher",paths[6],higher,err));const larch3::object_handle descending[4]{higher,source[2],source[0],source[1]};REQUIRE(w.merge_graphs("minimum",descending,4,minimum,report,err));CHECK(literal_union(*w.graph_view(minimum,err),0));REQUIRE(w.drop_graph(higher,err)&&w.drop_graph(minimum,err));
    larch3::object_handle copies[2]{out,out},copy{};REQUIRE(w.merge_graphs("copy",copies,2,copy,report,err));CHECK(report.merge.graphs_added==2&&report.merge.source_nodes==16&&report.merge.source_edges==20&&report.merge.duplicate_nodes==7&&report.merge.duplicate_edges==10&&literal_union(*w.graph_view(copy,err),0x80000000U));
    for(auto handle:source)REQUIRE(w.drop_graph(handle,err));CHECK(larch3_test::same_graph(*w.graph_view(out,err),expected));
    // Sample actual alternate roots, and prove every copied payload/genome
    // against a separate literal sampler, not only the native verify routine.
    unsigned choices{};larch3::object_handle retained_sample{};
    for(uint64_t id=0;id<32;++id){larch3::object_handle sample{};REQUIRE(w.sample("sample",out,1979,id,sample,err));const auto* g=w.graph_view(sample,err);REQUIRE(g);
      CHECK(larch3_test::independent_sample(expected,*g,1979,id)&&g->nodes.size()==6&&g->edges.size()==5);const auto root=uint64_t(g->nodes[1].source_id);CHECK(root<expected.nodes.size());
      const auto& n=expected.nodes[root];for(uint64_t e=0;e<n.outgoing_count;++e){const auto& edge=expected.edges[expected.outgoing[n.outgoing_begin+e]];if(expected.nodes[edge.child].kind==node_kind::leaf){const auto name=expected.strings[expected.nodes[edge.child].compat_sample.offset];choices|=name=='c'?1U:name=='b'?2U:0U;}}
      if(id==31)retained_sample=sample;else REQUIRE(w.drop_graph(sample,err));}
    CHECK(choices==3);larch3::object_handle invalid_fitch[4]{};larch3::resident_fitch_report fr{};larch3::resident_fitch_request bad{out,"bad"};CHECK(!w.fitch_trees(&bad,1,invalid_fitch,fr,err));larch3::run_handle run{};CHECK(!w.begin_run("bad_run",out,smaller_roots,4,1,1,2718,run,err));
    if(backing==storage_backend::chain&&workers==1){char path[]="/tmp/ogi-resident-merge-save-XXXXXX";const auto fd=mkstemp(path);REQUIRE(fd>=0);close(fd);unlink(path);memory_budget writer{uint64_t{128}<<10},reload_memory{uint64_t{32}<<20};native_save_metrics metrics{};graph reloaded{};
      REQUIRE(w.save_graph(out,path,writer,err,metrics));CHECK(writer.current()==0&&writer.scratch_current()==0&&metrics.bytes_written==metrics.encoded_bytes);REQUIRE(read_source(path,reloaded,reload_memory,o,err));CHECK(larch3_test::same_graph(expected,reloaded));CHECK(unlink(path)==0);}
    const auto stale=out;REQUIRE(w.drop_graph(out,err));const auto* child=w.graph_view(retained_sample,err);REQUIRE(child);CHECK(larch3_test::independent_sample(expected,*child,1979,31));
    larch3::object_handle retry_inputs[1]{copy},reused{};REQUIRE(w.merge_graphs("joined",retry_inputs,1,reused,report,err));CHECK(!w.graph_view(stale,err)&&literal_union(*w.graph_view(reused,err),0x80000000U));
    CHECK(w.load_count()==4&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&w.reserved_bytes()==memory.limit());
  }
  printf("resident_merge backing=%s requested_workers=%u actual_workers=1 independent_union=8N10E choices=2\n",backing==storage_backend::chain?"chain":"cdra",workers);
}
void all_kinds(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},expected_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle loaded{},sample{},fitch[4]{},merged{};REQUIRE(w.load("loaded",path,loaded,err)&&w.sample("sample",loaded,1979,12,sample,err));
    larch3::resident_fitch_request request{sample,"fitch"};larch3::resident_fitch_report fitch_report{};REQUIRE(w.fitch_trees(&request,1,fitch,fitch_report,err));larch3::resident_merge_report report{};REQUIRE(w.merge_graphs("merged",&loaded,1,merged,report,err));
    const larch3::object_handle inputs[4]{loaded,sample,fitch[0],merged};const graph* controls[4]{};graph_stamp stamps[4]{};charge private_before[4]{};for(unsigned i=0;i<4;++i){controls[i]=w.graph_view(inputs[i],err);REQUIRE(controls[i]);stamps[i]=observe(*controls[i]);private_before[i]=observe(*controls[i]->memory);}
    graph expected{};REQUIRE(direct_merge(controls,4,expected,expected_memory,o,err));larch3::object_handle out{};REQUIRE(w.merge_graphs("all_kinds",inputs,4,out,report,err));success_report(w,out,report,4,workers);CHECK(larch3_test::same_graph(*w.graph_view(out,err),expected));
    for(unsigned i=0;i<4;++i){CHECK(unchanged(stamps[i],*controls[i]));if(controls[i]->memory!=&memory)CHECK(same_charge(private_before[i],observe(*controls[i]->memory)));REQUIRE(w.drop_graph(inputs[i],err));}CHECK(larch3_test::same_graph(*w.graph_view(out,err),expected));w.clear();CHECK(memory.current()==0);
  }
}
errc rejected(larch3::workspace& w,memory_budget& memory,const char* name,const larch3::object_handle* sources,size_t count){
  const auto before=observe(memory);const auto owned=w.owned_bytes(),reserved=w.reserved_bytes(),objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();larch3::object_handle out=sentinel;larch3::resident_merge_report report{};report.published=99;report.added=99;report.workers_used=99;report.merger.current_bytes=99;error err{};
  CHECK(!w.merge_graphs(name,sources,count,out,report,err)&&same_handle(out,sentinel)&&report.published==0&&report.added==0&&report.workers_used==0&&!report.snapshot_attempted&&!report.validated&&report.merger.current_bytes==0);
  CHECK(same_charge(before,observe(memory))&&w.owned_bytes()==owned&&w.reserved_bytes()==reserved&&w.object_count()==objects&&w.load_count()==loads&&w.inspection_count()==inspections);return err.code;
}
void failures_and_preflight(const char* const* paths,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},foreign_memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {
    larch3::workspace w{memory,o},foreign{foreign_memory,o};larch3::object_handle a{},b{},stale{},other{};REQUIRE(w.load("a",paths[0],a,err)&&w.load("b",paths[1],b,err)&&w.load("stale",paths[0],stale,err)&&w.drop_graph(stale,err)&&foreign.load("a",paths[0],other,err));
    const larch3::object_handle inputs[4]{a,b,a,b};rejected(w,memory,"out",nullptr,1);rejected(w,memory,"out",inputs,0);rejected(w,memory,"out",inputs,5);
    const char* names[]{nullptr,"","bad-name","a"};for(auto name:names)rejected(w,memory,name,inputs,2);char too_long[65]{};memset(too_long,'x',64);rejected(w,memory,too_long,inputs,2);
    const larch3::object_handle invalid[]{stale,other,{}, {99,1,&w},{a.slot,a.generation+1,&w}};for(auto bad:invalid)rejected(w,memory,"out",&bad,1);
    for(unsigned variant=3;variant<6;++variant){larch3::object_handle incompatible{};REQUIRE(w.load("incompatible",paths[variant],incompatible,err));const auto before=memory.current(),reserve=w.reserved_bytes();const auto sa=observe(*w.graph_view(a,err)),sb=observe(*w.graph_view(incompatible,err));
      const larch3::object_handle ordered[3]{a,incompatible,b};larch3::object_handle out=sentinel;larch3::resident_merge_report report{};
      CHECK(!w.merge_graphs("failed",ordered,3,out,report,err)&&same_handle(out,sentinel)&&report.published==0&&report.added==1&&report.workers_used==1&&!report.snapshot_attempted&&report.merger.current_bytes==0&&report.output.current_bytes==0);
      CHECK(report.inputs[0].attempted&&report.inputs[0].added&&report.inputs[1].attempted&&!report.inputs[1].added&&report.inputs[1].problem!=errc::none&&!report.inputs[2].attempted&&report.merge.graphs_added==1&&report.merge.add_calls==2&&report.merge.add_successes==1&&report.merge.add_failures==1);
      larch3::object_handle absent{};CHECK(!w.lookup("failed",absent,err)&&memory.current()==before&&w.reserved_bytes()==reserve&&unchanged(sa,*w.graph_view(a,err))&&unchanged(sb,*w.graph_view(incompatible,err)));
      REQUIRE(w.drop_graph(incompatible,err));REQUIRE(w.merge_graphs("failed",inputs,2,out,report,err));CHECK(literal_union(*w.graph_view(out,err),0x80000000U));REQUIRE(w.drop_graph(out,err));}
    // Full slots and old generations reject before any native owner exists.
    while(w.object_count()<16){char name[32]{};snprintf(name,sizeof(name),"copy_%llu",(unsigned long long)w.object_count());larch3::object_handle h{};REQUIRE(w.sample(name,a,1979,12,h,err));}rejected(w,memory,"full",inputs,2);
    w.clear();foreign.clear();CHECK(memory.current()==0&&foreign_memory.current()==0);
  }
}
bool same_working(const working_tree& a,const working_tree& b){
  if(a.node_slots()!=b.node_slots()||a.edge_slots()!=b.edge_slots()||a.live_node_count()!=b.live_node_count()||a.live_edge_count()!=b.live_edge_count()||a.trial_pending()!=b.trial_pending())return false;
  for(uint64_t i=0;i<a.node_slots();++i){const auto& x=a.node_at(i);const auto& y=b.node_at(i);if(x.source_node!=y.source_node||x.parent_edge!=y.parent_edge||x.first_child!=y.first_child||x.last_child!=y.last_child||x.child_count!=y.child_count||x.kind!=y.kind||x.active!=y.active)return false;
    auto ac=a.source()->genome_storage.begin(x.genome),bc=b.source()->genome_storage.begin(y.genome);for(;;){genome_entry u{},v{};const auto ah=a.source()->genome_storage.next(ac,u),bh=b.source()->genome_storage.next(bc,v);if(ah!=bh)return false;if(!ah)break;if(u.position!=v.position||u.base!=v.base)return false;}}
  for(uint64_t i=0;i<a.edge_slots();++i){const auto& x=a.edge_at(i);const auto& y=b.edge_at(i);if(x.parent!=y.parent||x.child!=y.child||x.previous!=y.previous||x.next!=y.next||x.active!=y.active||larch3_test::float_bits(x.weight)!=larch3_test::float_bits(y.weight))return false;}return true;
}
void retained(const char* large_path,const char* const* paths,storage_backend backing,uint32_t workers,larch3::run_phase phase){
  memory_budget memory{uint64_t{64}<<20},reference_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},control{uint64_t{64}<<20},saved_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);if(phase==larch3::run_phase::failed)o.max_node_site_work=30;
  error err{};graph reference{},sample{},saved{};REQUIRE(read_source(large_path,reference,reference_memory,o,err));{tree_sampler sampler{};sampling_metrics metrics{};auto options=options_for(sample_memory,o);REQUIRE(sampler.initialize(reference,options,err)&&sampler.sample(1979,12,sample,options,metrics,err));}
  {
    larch3::workspace w{memory,o};larch3::object_handle parent{},tree{},a{},b{},result{};larch3::run_handle run{};REQUIRE(w.load("parent",large_path,parent,err)&&w.sample("tree",parent,1979,12,tree,err)&&w.load("a",paths[0],a,err)&&w.load("b",paths[1],b,err)&&w.begin_run("run",tree,larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto d=larch3_test::session_options(control,o,tree.generation);d.operation.trials=1;REQUIRE(direct.initialize(sample,d,err));
    if(phase==larch3::run_phase::failed){CHECK(!w.advance(run,err));CHECK(!direct.run_wave(err));}
    else if(phase!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::finalized)REQUIRE(w.finish("saved",run,result,err)&&direct.snapshot_merged(saved,options_for(saved_memory,o),err));}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==phase);const auto* resident=w.search_view(run,err);REQUIRE(resident);const graph* views[8]{};anchored_budget_observation private_before[12]{};
    for(unsigned i=0;i<4;++i){views[i]=resident->projection(i);views[4+i]=resident->output(i);for(unsigned p=0;p<3;++p)private_before[i*3+p]=resident->graph_budget(i,p);}
    const auto controller_before=observe(*resident->atlas()->memory());const auto merge_before=resident->metrics().merge_budget;const larch3::object_handle sources[4]{parent,tree,a,b};graph_stamp stamps[4]{};for(unsigned i=0;i<4;++i)stamps[i]=observe(*w.graph_view(sources[i],err));
    const larch3::object_handle inputs[2]{a,b};larch3::object_handle output{};larch3::resident_merge_report report{};rejected(w,memory,"run",inputs,2);REQUIRE(w.merge_graphs("joined",inputs,2,output,report,err));success_report(w,output,report,2,workers);CHECK(literal_union(*w.graph_view(output,err),0x80000000U));
    CHECK(w.search_view(run,err)==resident&&larch3_test::same_session(*resident,direct)&&same_charge(controller_before,observe(*resident->atlas()->memory()))&&same_charge(merge_before,resident->metrics().merge_budget));
    CHECK(larch3_test::same_graph(*w.graph_view(parent,err),reference)&&larch3_test::same_graph(*w.graph_view(tree,err),sample)&&w.load_count()==3&&w.inspection_count()==0);for(unsigned i=0;i<4;++i)CHECK(unchanged(stamps[i],*w.graph_view(sources[i],err)));
    for(unsigned i=0;i<4;++i){CHECK(resident->projection(i)==views[i]&&resident->output(i)==views[4+i]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[4+i],*direct.output(i))&&same_working(*resident->working(i),*direct.working(i)));for(unsigned p=0;p<3;++p)CHECK(same_charge(private_before[i*3+p],resident->graph_budget(i,p)));}
    if(result.owner)CHECK(larch3_test::same_graph(*w.graph_view(result,err),saved));REQUIRE(w.retire_run(run,err));w.clear();CHECK(memory.current()==0);
  }CHECK(control.current()==0);
}
void limits(const char* const* paths,storage_backend backing,uint32_t workers){
  for(unsigned mode=0;mode<9;++mode){memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
    if(mode<2)o.aggregate_bytes=memory.limit()+o.merge_bytes+o.output_bytes-uint64_t(mode==1);if(mode==2){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.merge_bytes;}if(mode==3){o.aggregate_bytes=__UINT64_MAX__;o.output_bytes=__UINT64_MAX__-memory.limit()-o.merge_bytes+1;}if(mode==4)o.merge_bytes=0;if(mode==5)o.output_bytes=1;if(mode==6)o.merge_bytes=1;if(mode==7)o.max_nodes=7;if(mode==8)o.max_edges=9;
    {
      larch3::workspace w{memory,o};larch3::object_handle inputs[2]{},out{};REQUIRE(w.load("a",paths[0],inputs[0],err)&&w.load("b",paths[1],inputs[1],err));larch3::resident_merge_report report{};
      if(mode==1||mode==3||mode==4)CHECK(rejected(w,memory,"joined",inputs,2)==(mode==3?errc::overflow:errc::resource_limit));
      else if(mode>=5){const auto current=memory.current(),reserve=w.reserved_bytes();out=sentinel;CHECK(!w.merge_graphs("joined",inputs,2,out,report,err)&&same_handle(out,sentinel)&&report.published==0&&report.merger.current_bytes==0&&report.output.current_bytes==0&&!report.validated&&memory.current()==current&&w.reserved_bytes()==reserve);if(mode==5)CHECK(report.added==2&&report.snapshot_attempted&&!report.snapshot_complete);}
      else {REQUIRE(w.merge_graphs("joined",inputs,2,out,report,err));success_report(w,out,report,2,workers);CHECK(report.reserved_bytes==o.aggregate_bytes&&literal_union(*w.graph_view(out,err),0x80000000U));
        rejected(w,memory,"held_quota",inputs,2);const auto old=out;const auto owned=w.owned_bytes(),main_before=memory.current(),private_bytes=w.graph_view(out,err)->memory->current();REQUIRE(w.drop_graph(out,err));CHECK(w.owned_bytes()<owned-private_bytes&&memory.current()<main_before&&w.reserved_bytes()==memory.limit());
        REQUIRE(w.merge_graphs("joined",inputs,2,out,report,err));CHECK(out.slot==old.slot&&out.generation>old.generation&&!w.graph_view(old,err));}
      w.clear();CHECK(memory.current()==0);
    }
  }
}
void stopped(const char* const* paths,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {
    larch3::workspace w{memory,o};larch3::object_handle inputs[2]{};REQUIRE(w.load("a",paths[0],inputs[0],err)&&w.load("b",paths[1],inputs[1],err)&&stop.request_stop());const auto before=observe(memory);const auto reserve=w.reserved_bytes();larch3::object_handle out=sentinel;larch3::resident_merge_report report{};
    CHECK(!w.merge_graphs("joined",inputs,2,out,report,err)&&same_handle(out,sentinel)&&report.cancelled&&report.workers_used==0&&report.initialize_ns==0&&report.added==0&&report.published==0&&!report.inputs[0].attempted&&!report.inputs[1].attempted&&!report.snapshot_attempted&&report.merger.current_bytes==0&&report.output.current_bytes==0);
    CHECK(same_charge(before,observe(memory))&&w.object_count()==2&&w.reserved_bytes()==reserve&&w.load_count()==2&&w.inspection_count()==0);w.clear();CHECK(memory.current()==0&&stop.stop_requested());
  }
}
void nonreference_ua(storage_backend backing,uint32_t workers){
  // Normal workspace construction imports ordinary reference-UA graphs. Test
  // the native compatibility rule directly; never mutate a const resident view.
  memory_budget memory{uint64_t{32}<<20},merge_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);error err{};graph source{};REQUIRE(fixture(source,options_for(memory,o),err,0));
  genome_handle changed{};REQUIRE(source.genome_storage.update({},1,1,0,changed,err));source.nodes[source.root].genome=changed;merge_dag owner{};REQUIRE(owner.initialize(options_for(merge_memory,o),err));CHECK(!owner.add(source,err)&&!owner.usable()&&owner.metrics.add_failures==1);
}
} // namespace

int main(){
  char directory[]="/tmp/ogi-resident-merge-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char names[8][160]{};const char* paths[8]{};for(unsigned i=0;i<8;++i){snprintf(names[i],sizeof(names[i]),"%s/input-%u.pb",directory,i);paths[i]=names[i];}
  {memory_budget memory{uint64_t{64}<<20};error err{};bool okay=true;for(unsigned i=0;i<7&&okay;++i){graph input{};okay=fixture(input,{.memory=&memory},err,i)&&save_native(input,paths[i],memory,err);}graph large{};okay=okay&&larch3_test::fixture(large,{.memory=&memory},err)&&save_native(large,paths[7],memory,err);if(!okay){fprintf(stderr,"cannot create resident merge fixtures: %s\n",err.message);for(auto path:paths)unlink(path);rmdir(directory);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){diverse(paths,backing,count);all_kinds(paths[0],backing,count);failures_and_preflight(paths,backing,count);for(auto phase:phases)retained(paths[7],paths,backing,count,phase);limits(paths,backing,count);stopped(paths,backing,count);nonreference_ua(backing,count);}
  for(auto path:paths)unlink(path);rmdir(directory);return failures?1:0;
}
