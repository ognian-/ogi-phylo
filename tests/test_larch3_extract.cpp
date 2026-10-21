#include "larch3_science_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"resident extraction assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* source){return {reinterpret_cast<const uint8_t*>(source),strlen(source)};}
bool handle_equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
larch3::object_handle sentinel(){return {99,777,nullptr};}
struct charge {uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool exists(const char* path){struct stat st{};return lstat(path,&st)==0;}
bool files_equal(const char* first,const char* second){auto* a=fopen(first,"rb");auto* b=fopen(second,"rb");bool okay=a&&b;
  if(okay)for(;;){const int x=fgetc(a),y=fgetc(b);if(x!=y){okay=false;break;}if(x==EOF){okay=!ferror(a)&&!ferror(b);break;}}
  if(a&&fclose(a))okay=false;if(b&&fclose(b))okay=false;return okay;}
load_options frozen(const graph& source,memory_budget& memory,storage_backend backing){return {.memory=&memory,.storage=backing,.workers=1,
  .root_boundary={&source.genome_storage,source.nodes[source.root].genome}};}
uint64_t dfs(const graph& source,uint64_t root,uint64_t (&order)[64]){uint64_t stack[64]{root},used=1,count{};
  while(used){if(count==64)return 0;const auto n=stack[--used];order[count++]=n;const auto& node=source.nodes[n];
    for(uint64_t j=node.outgoing_count;j-- >0;){if(used==64)return 0;stack[used++]=source.edges[source.outgoing[node.outgoing_begin+j]].child;}}
  return count;
}
bool edge_payload(const graph& source,uint64_t edge_id,const graph& fragment,uint64_t local,bool attachment){
  const auto& a=source.edges[edge_id];const auto& b=fragment.edges[local];
  if(a.source_id!=b.source_id||b.clade!=(attachment?0:a.clade)||a.mutation_count!=b.mutation_count||larch3_test::float_bits(a.weight)!=larch3_test::float_bits(b.weight))return false;
  for(uint64_t i=0;i<a.mutation_count;++i){const auto& x=source.mutations[a.mutation_begin+i];const auto& y=fragment.mutations[b.mutation_begin+i];
    if(x.position!=y.position||x.parent!=y.parent||x.reference!=y.reference||x.has_reference!=y.has_reference||x.allele_count!=y.allele_count||!larch3_test::same_text(source,x.chromosome,fragment,y.chromosome))return false;
    for(uint64_t k=0;k<x.allele_count;++k)if(source.alleles[x.alleles_begin+k]!=fragment.alleles[y.alleles_begin+k])return false;}
  return true;
}
// Literal topology construction: DFS from SOURCE records, not native atlas
// ranks/extraction/verify. Full sparse genomes and every retained payload field
// are compared explicitly, including the attachment parent's synthetic UA.
bool exact_fragment(const graph& source,uint64_t node,const graph& fragment,const larch3::resident_extraction_report* report=nullptr){
  uint64_t order[64]{},whole[64]{},map[64]{},queue[64]{};const auto count=dfs(source,node,order),all=dfs(source,source.root,whole);
  if(!count||all!=source.nodes.size()||fragment.nodes.size()!=count+1||fragment.edges.size()!=count||fragment.root||fragment.newick.size||fragment.format!=source.format)return false;
  for(unsigned i=0;i<64;++i)map[i]=__UINT64_MAX__;uint64_t begin{},leaves{};while(begin<all&&whole[begin]!=node)++begin;
  const auto source_edge=source.incoming[source.nodes[node].incoming_begin],parent=source.edges[source_edge].parent;
  if(!larch3_test::same_text(source,source.reference_sequence,fragment,fragment.reference_sequence)||!larch3_test::same_text(source,source.reference_id,fragment,fragment.reference_id)||
    !larch3_test::same_genome(source,parent,fragment,0))return false;
  const auto& ua=fragment.nodes[0];if(ua.source_id!=-1||ua.kind!=node_kind::ua||ua.label.size||ua.compat_sample.size||ua.compat_sample_present||ua.sample_count||ua.annotation_count||ua.incoming_count||ua.outgoing_count!=1||fragment.outgoing[ua.outgoing_begin]!=0)return false;
  for(uint64_t i=0;i<count;++i)map[order[i]]=i+1;
  for(uint64_t i=0;i<count;++i){const auto old=order[i],local=i+1;const auto& n=source.nodes[old];const auto& copied=fragment.nodes[local];
    if(!larch3_test::same_node_payload(source,old,fragment,local)||copied.incoming_count!=1||fragment.incoming[copied.incoming_begin]!=i||copied.outgoing_count!=n.outgoing_count)return false;
    leaves+=n.kind==node_kind::leaf;const auto incoming=source.incoming[n.incoming_begin];const auto& e=fragment.edges[i];
    if(e.parent!=(i?map[source.edges[incoming].parent]:0)||e.child!=local||!edge_payload(source,incoming,fragment,i,!i))return false;
    for(uint64_t j=0;j<n.outgoing_count;++j)if(fragment.outgoing[copied.outgoing_begin+j]!=map[source.edges[source.outgoing[n.outgoing_begin+j]].child]-1)return false;
  }
  queue[0]=0;queue[1]=1;uint64_t queued=2;for(uint64_t head=1;head<queued;++head){const auto old=order[queue[head]-1];const auto& n=source.nodes[old];
    for(uint64_t j=0;j<n.outgoing_count;++j)queue[queued++]=map[source.edges[source.outgoing[n.outgoing_begin+j]].child];}
  if(queued!=count+1)return false;for(uint64_t i=0;i<queued;++i)if(fragment.topological[i]!=queue[i])return false;
  if(report&&(report->source_node!=node||report->source_parent!=parent||report->source_edge!=source_edge||report->preorder_begin!=begin||report->preorder_end!=begin+count||
    report->subtree_nodes!=count||report->subtree_leaves!=leaves||report->boundary_entries!=source.nodes[parent].genome.count||report->output_nodes!=count+1||report->output_edges!=count||
    report->output_mutations!=fragment.mutations.size()||report->output_alleles!=fragment.alleles.size()))return false;
  return true;
}
bool load_sample(const char* path,graph& raw,graph& sample,memory_budget& raw_memory,memory_budget& sample_memory,storage_backend backing,error& err){
  input_source input{};load_options a{.memory=&raw_memory,.storage=backing,.workers=1},b{.memory=&sample_memory,.storage=backing,.workers=1};tree_sampler sampler{};sampling_metrics m{};
  return input.open(path,{},raw_memory,err)&&load_native(input.view(),a,raw,err)&&finalize_graph(raw,a,err)&&sampler.initialize(raw,a,err)&&sampler.sample(1979,12,sample,b,m,err)&&sampler.verify(sample,b,err);
}
bool parents(larch3::workspace& w,const char* path,larch3::object_handle& raw,larch3::object_handle& parent,error& err,bool private_parent=true){
  if(!w.load("source",path,raw,err))return false;if(!private_parent)return w.sample("parent",raw,1979,12,parent,err);
  larch3::object_handle outputs[4]{};larch3::resident_sample_report report{};if(!w.sample_trees("parent",raw,1979,12,1,outputs,report,err))return false;parent=outputs[0];return true;
}
void dense_control(const graph& value,storage_backend backing){memory_budget scratch{uint64_t{16}<<20};error err{};
  // Only independent controls reach this legacy materializing oracle. It may
  // note SOURCE copies; never call it inside actual frozen-history spans.
  CHECK(validate_semantics_dense(value,frozen(value,scratch,backing),err)&&!scratch.current());}
bool zero_writer(const native_save_metrics& m){return !m.nodes&&!m.edges&&!m.mutations&&!m.alleles&&!m.encoded_bytes&&!m.bytes_written&&!m.write_calls&&!m.buffer_bytes&&!m.scratch_charge_bytes&&!m.allocations&&!m.tracked_copy_bytes;}
// The PB is a projection plus a separately retained seed, NOT a standalone
// fixed-UA archive. Source provenance/annotations and MAT reference flags are
// not encoded; every projected payload and actual sparse genome is checked.
bool seeded_projection(const graph& source,const graph& loaded){
  if(source.nodes.size()!=loaded.nodes.size()||source.edges.size()!=loaded.edges.size()||source.root!=loaded.root||source.mutations.size()!=loaded.mutations.size()||source.alleles.size()!=loaded.alleles.size()||loaded.newick.size||
    !larch3_test::same_text(source,source.reference_sequence,loaded,loaded.reference_sequence)||!larch3_test::same_text(source,source.reference_id,loaded,loaded.reference_id))return false;
  for(uint64_t i=0;i<source.nodes.size();++i){const auto& a=source.nodes[i];const auto& b=loaded.nodes[i];text_ref primary{};
    if(a.kind==node_kind::leaf)primary=a.compat_sample_present?a.compat_sample:a.sample_count?source.samples[a.samples_begin]:text_ref{};
    if(b.source_id!=int64_t(i)||a.kind!=b.kind||b.label.size||b.annotation_count||b.compat_sample_present!=(a.kind==node_kind::leaf)||b.sample_count!=uint64_t(a.kind==node_kind::leaf)||
      !larch3_test::same_text(source,primary,loaded,b.compat_sample)||!larch3_test::same_genome(source,i,loaded,i))return false;}
  for(uint64_t i=0;i<source.edges.size();++i){const auto& a=source.edges[i];const auto& b=loaded.edges[i];
    if(b.source_id!=int64_t(i)||a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||a.mutation_count!=b.mutation_count||larch3_test::float_bits(a.weight)!=larch3_test::float_bits(b.weight))return false;
    for(uint64_t j=0;j<a.mutation_count;++j){const auto& x=source.mutations[a.mutation_begin+j];const auto& y=loaded.mutations[b.mutation_begin+j];
      if(x.position!=y.position||x.parent!=y.parent||x.allele_count!=y.allele_count||!larch3_test::same_text(source,x.chromosome,loaded,y.chromosome))return false;
      for(uint64_t k=0;k<x.allele_count;++k)if(source.alleles[x.alleles_begin+k]!=loaded.alleles[y.alleles_begin+k])return false;}}
  return true;
}
void external_boundary_guards(const graph& fragment,const char* directory,const char* existing,const char* existing_control,storage_backend backing,unsigned ordinal){
  error err{};char own_path[512]{},cross_path[512]{},rejected[512]{};
  snprintf(own_path,sizeof(own_path),"%s/external-own-%u.pb",directory,ordinal);snprintf(cross_path,sizeof(cross_path),"%s/external-cross-%u.pb",directory,ordinal);snprintf(rejected,sizeof(rejected),"%s/external-rejected-%u.pb",directory,ordinal);
  memory_budget seed_memory{uint64_t{8}<<20},writer{uint64_t{128}<<10},own_writer{uint64_t{128}<<10};
  {graph seed{};REQUIRE(seed.initialize({.nodes=1},{.memory=&seed_memory,.storage=backing,.genomes=genome_mode::shared},err));
    // Do not materialize/import the subject: materialize intentionally notes
    // source copies. This allocation-free scan leaves its history unchanged.
    const auto source_before=observe(*fragment.memory);genome_entry entries[64]{},entry{};uint64_t count{};auto cursor=fragment.genome_storage.begin(fragment.nodes[fragment.root].genome);
    while(fragment.genome_storage.next(cursor,entry)){REQUIRE(count<64);entries[count++]=entry;}REQUIRE(count>1);
    genome_handle equal{},wrong{},wrong_base{};REQUIRE(seed.genome_storage.from_entries(entries,count,equal,err)&&seed.genome_storage.from_entries(entries,count-1,wrong,err));
    // The fixture's original reference is AAA: 1 and 2 are both nonreference.
    entries[0].base=entries[0].base==1?2:1;REQUIRE(seed.genome_storage.from_entries(entries,count,wrong_base,err));
    const root_genome_boundary matching{&seed.genome_storage,equal};const auto seed_before=observe(seed_memory),writer_before=observe(writer);
    const root_genome_boundary invalid[]{ {},{nullptr,equal},{&seed.genome_storage,{}},{&seed.genome_storage,wrong},{&seed.genome_storage,wrong_base},
      {&seed.genome_storage,{__UINT64_MAX__,1}},{&seed.genome_storage,{equal.id,__UINT64_MAX__}} };
    const char* paths[]{rejected,existing};
    for(auto boundary:invalid)for(auto* path:paths){native_save_metrics metrics{};metrics.nodes=99;metrics.bytes_written=99;
      CHECK(!save_native_with_external_boundary(fragment,boundary,path,writer,err,metrics)&&err.code==errc::invalid_graph&&zero_writer(metrics)&&
        same(writer_before,observe(writer))&&same(source_before,observe(*fragment.memory))&&same(seed_before,observe(seed_memory))&&!exists(rejected)&&files_equal(existing,existing_control));}
    native_save_metrics metrics{};REQUIRE(save_native_with_external_boundary(fragment,matching,cross_path,writer,err,metrics));
    REQUIRE(save_native_with_external_boundary(fragment,{&fragment.genome_storage,fragment.nodes[fragment.root].genome},own_path,own_writer,err));
    CHECK(files_equal(cross_path,own_path)&&metrics.nodes==fragment.nodes.size()&&metrics.edges==fragment.edges.size()&&metrics.bytes_written==metrics.encoded_bytes&&metrics.bytes_written>0&&metrics.allocations==1&&!writer.current()&&!writer.scratch_current()&&!own_writer.current());
    {memory_budget input_memory{uint64_t{8}<<20},reload_memory{uint64_t{8}<<20};input_source input{};graph loaded{};load_options options{.memory=&reload_memory,.storage=backing,.root_boundary=matching};
      REQUIRE(input.open(cross_path,{},input_memory,err)&&load_native(input.view(),options,loaded,err)&&finalize_graph(loaded,options,err));
      CHECK(seeded_projection(fragment,loaded)&&validate_semantics(loaded,options,err));}
    CHECK(same(source_before,observe(*fragment.memory))&&same(seed_before,observe(seed_memory))&&files_equal(existing,existing_control)&&!exists(rejected));
    CHECK(!unlink(own_path)&&!unlink(cross_path));
  }CHECK(!seed_memory.current()&&!writer.current()&&!own_writer.current());
}
void writer_guards(const graph& fragment,const graph& ordinary,const char* directory,storage_backend backing,unsigned ordinal){
  error err{};char owned_path[512]{},view_path[512]{},rejected[512]{};snprintf(owned_path,sizeof(owned_path),"%s/owned-%u.pb",directory,ordinal);snprintf(view_path,sizeof(view_path),"%s/view-%u.pb",directory,ordinal);snprintf(rejected,sizeof(rejected),"%s/rejected-%u.pb",directory,ordinal);
  memory_budget control{uint64_t{8}<<20},view_memory{uint64_t{8}<<20},a{uint64_t{128}<<10},b{uint64_t{128}<<10};
  {tree_sampler sampler{};sampled_tree_view view{};sampling_metrics m{};REQUIRE(sampler.initialize(ordinary,frozen(ordinary,control,backing),err)&&sampler.sample_view(1979,12,view,{.memory=&view_memory,.storage=backing},m,err));
    REQUIRE(save_native(ordinary,owned_path,a,err)&&save_native(view,view_path,b,err));CHECK(files_equal(owned_path,view_path));}
  REQUIRE(fragment.nodes[fragment.root].genome.count>0);memory_budget writer{uint64_t{128}<<10};const auto before=observe(writer),source_before=observe(*fragment.memory);
  const char* paths[]{rejected,owned_path};
  for(const auto* path:paths){native_save_metrics m{};m.allocations=99;m.nodes=99;CHECK(!save_native(fragment,path,writer,err,m)&&err.code==errc::unsupported&&zero_writer(m)&&same(before,observe(writer))&&same(source_before,observe(*fragment.memory)));}
  {tree_sampler sampler{};sampled_tree_view view{};sampling_metrics m{};REQUIRE(sampler.initialize(fragment,frozen(fragment,control,backing),err)&&sampler.sample_view(1979,12,view,{.memory=&view_memory,.storage=backing},m,err));
    for(const auto* path:paths){native_save_metrics saved{};saved.bytes_written=99;CHECK(!save_native(view,path,writer,err,saved)&&err.code==errc::unsupported&&zero_writer(saved)&&same(before,observe(writer)));}}
  external_boundary_guards(fragment,directory,owned_path,view_path,backing,ordinal);
  CHECK(!exists(rejected)&&files_equal(owned_path,view_path)&&!unlink(owned_path)&&!unlink(view_path));
}

void rich_native(storage_backend backing){
  memory_budget output_memory{uint64_t{32}<<20};graph survivor{};error err{};
  {memory_budget raw_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},atlas_memory{uint64_t{16}<<20};graph raw{},sample{};tree_sampler sampler{};sampling_metrics m{};
    REQUIRE(larch3_test::fixture(raw,{.memory=&raw_memory,.storage=backing},err)&&sampler.initialize(raw,{.memory=&raw_memory,.storage=backing},err)&&
      sampler.sample(1979,12,sample,{.memory=&sample_memory,.storage=backing},m,err));
    anchored_source atlas{};anchor_handle anchor{};anchored_extraction_metrics extraction{};
    REQUIRE(atlas.initialize(sample,1,{.memory=&atlas_memory,.storage=backing},err)&&atlas.prepare_anchor(2,anchor,err)&&atlas.extract(anchor,survivor,{.memory=&output_memory,.storage=backing},extraction,err)&&atlas.verify(anchor,survivor,{.memory=&output_memory,.storage=backing},err));
    CHECK(exact_fragment(sample,2,survivor)&&survivor.annotations.size()>0&&survivor.nodes[1].label.size>0&&survivor.reference_id.size==4&&survivor.nodes[0].genome.count==3);dense_control(survivor,backing);
  }
  // All actual rich source, sampler AND atlas owners are destroyed here.
  memory_budget scratch{uint64_t{16}<<20};CHECK(survivor.nodes.size()==8&&survivor.edges.size()==7&&validate_semantics(survivor,frozen(survivor,scratch,backing),err));
}

void unsupported(larch3::workspace& w,memory_budget& main,larch3::object_handle fragment,const char* path,error& err){
  const auto before=observe(main);const auto count=w.object_count(),reserved=w.reserved_bytes(),loads=w.load_count(),inspections=w.inspection_count();
  larch3::object_handle out=sentinel(),outputs[4]{sentinel(),sentinel(),sentinel(),sentinel()};larch3::resident_sample_report sampled{};larch3::resident_merge_report merged{};larch3::resident_extraction_report extracted{};
  CHECK(!w.sample("bad_sample",fragment,1979,12,out,err)&&handle_equal(out,sentinel()));CHECK(!w.sample_trees("bad_batch",fragment,1979,12,1,outputs,sampled,err)&&!sampled.source_prepared);
  CHECK(!w.merge_graphs("bad_merge",&fragment,1,out,merged,err)&&!merged.added&&handle_equal(out,sentinel()));
  memory_budget writer{uint64_t{128}<<10};native_save_metrics saved{};CHECK(!w.save_graph(fragment,path,writer,err,saved)&&!writer.allocation_count()&&!exists(path));
  larch3::run_handle run{};CHECK(!w.begin_run("bad_run",fragment,larch3_test::roots,4,1,1,2718,run,err));
  larch3::clade_row row{};row.node=999;larch3::clade_page page{};page.examined=999;CHECK(!w.inventory(fragment,{.limit=1},&row,1,page,err)&&row.node==999&&page.examined==999);
  CHECK(!w.extract_clade("bad_extract",fragment,1,out,extracted,err)&&!extracted.atlas_prepared&&!extracted.published&&handle_equal(out,sentinel()));
  larch3::resident_fitch_request request{fragment,"bad_fitch"};larch3::resident_fitch_report f{};CHECK(!w.fitch_trees(&request,1,outputs,f,err)&&!f.initialized_sources);
  larch3::resident_spr_report spr{};CHECK(!w.spr_trees("bad_spr",&fragment,1,2718,12,1,outputs,spr,err)&&!spr.jobs[0].initialized);
  for(auto handle:outputs)CHECK(handle_equal(handle,sentinel()));CHECK(same(before,observe(main))&&w.object_count()==count&&w.reserved_bytes()==reserved&&w.load_count()==loads&&w.inspection_count()==inspections);
}

void successful(const char* path,const char* directory,storage_backend backing,uint32_t workers,unsigned ordinal){
  memory_budget memory{uint64_t{64}<<20},raw_memory{uint64_t{32}<<20},sample_memory{uint64_t{32}<<20},atlas_memory{uint64_t{16}<<20},run_control{uint64_t{64}<<20};
  memory_budget expected_memory[3]{memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20}};graph raw{},sample{},expected[3]{};auto o=larch3_test::options(backing,workers);error err{};
  REQUIRE(load_sample(path,raw,sample,raw_memory,sample_memory,backing,err));constexpr uint64_t nodes[]{1,2,9},sizes[]{16,8,2},leaves[]{8,4,1},begins[]{1,2,5},ends[]{16,9,6},parents_ids[]{0,1,4},edges[]{0,1,8};
  {anchored_source atlas{};REQUIRE(atlas.initialize(sample,1,{.memory=&atlas_memory,.storage=backing},err));
    for(unsigned i=0;i<3;++i){anchor_handle a{};anchored_extraction_metrics m{};REQUIRE(atlas.prepare_anchor(nodes[i],a,err)&&atlas.extract(a,expected[i],{.memory=&expected_memory[i],.storage=backing},m,err)&&atlas.verify(a,expected[i],{.memory=&expected_memory[i],.storage=backing},err));
      CHECK(exact_fragment(sample,nodes[i],expected[i]));dense_control(expected[i],backing);}}
  CHECK(!atlas_memory.current());
  {larch3::workspace w{memory,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err));const auto* actual_parent=w.graph_view(parent,err);REQUIRE(actual_parent&&larch3_test::same_graph(sample,*actual_parent));
    larch3::run_handle run{};REQUIRE(w.begin_run("run",parent,larch3_test::roots,4,2,1,2718,run,err)&&w.advance(run,err));
    anchored_retained_session direct{};auto run_options=larch3_test::session_options(run_control,o,parent.generation);run_options.operation.trials=1;
    REQUIRE(direct.initialize(sample,run_options,err)&&direct.run_wave(err));const auto* active=w.search_view(run,err);REQUIRE(active);
    charge private_run[14]{};const graph* held_projection[4]{},*held_output[4]{};for(unsigned slot=0;slot<4;++slot){held_projection[slot]=active->projection(slot);held_output[slot]=active->output(slot);}
    private_run[0]=observe(*active->atlas()->memory());private_run[1]=observe(active->metrics().merge_budget);
    for(unsigned slot=0;slot<4;++slot)for(unsigned phase=0;phase<3;++phase)private_run[2+slot*3+phase]=observe(active->graph_budget(slot,phase));
    const auto parent_budget=observe(*actual_parent->memory);const auto loads=w.load_count(),inspections=w.inspection_count();larch3::object_handle fragments[3]{};
    for(unsigned i=0;i<3;++i){char name[16]{};snprintf(name,sizeof(name),"fragment%u",i);larch3::resident_extraction_report report{};const auto reservation=w.reserved_bytes();
      REQUIRE(w.extract_clade(name,parent,nodes[i],fragments[i],report,err));const auto* value=w.graph_view(fragments[i],err);REQUIRE(value);
      CHECK(report.published&&report.atlas_prepared&&report.anchor_prepared&&report.extracted&&report.verified&&!report.cancelled&&!report.controller.current_bytes&&
        report.controller.peak_bytes>0&&report.atlas.nodes==16&&report.atlas.edges==15&&report.atlas.leaves==8&&report.atlas.index_bytes==16*4*sizeof(uint64_t)&&
        report.reserved_bytes==reservation+o.controller_bytes+o.output_bytes&&w.reserved_bytes()==reservation+o.output_bytes&&report.output.current_bytes==value->memory->current()&&
        report.output.limit_bytes==o.output_bytes&&value->memory!=actual_parent->memory&&value->memory!=&memory&&report.output_nodes==sizes[i]&&report.subtree_leaves==leaves[i]&&
        report.preorder_begin==begins[i]&&report.preorder_end==ends[i]&&report.source_parent==parents_ids[i]&&report.source_edge==edges[i]&&report.boundary_entries==(i?3:0)&&
        exact_fragment(sample,nodes[i],*value,&report)&&larch3_test::same_graph(*value,expected[i])&&same(parent_budget,observe(*actual_parent->memory)));
      char rejected[512]{};snprintf(rejected,sizeof(rejected),"%s/unsupported-%u-%u.pb",directory,ordinal,i);unsupported(w,memory,fragments[i],rejected,err);
      CHECK(larch3_test::same_session(*active,direct)&&same(private_run[0],observe(*active->atlas()->memory()))&&same(private_run[1],observe(active->metrics().merge_budget)));
      for(unsigned slot=0;slot<4;++slot){for(unsigned phase=0;phase<3;++phase)CHECK(same(private_run[2+slot*3+phase],observe(active->graph_budget(slot,phase))));
        CHECK(active->projection(slot)==held_projection[slot]&&active->output(slot)==held_output[slot]&&larch3_test::same_graph(*active->projection(slot),*direct.projection(slot))&&larch3_test::same_graph(*active->output(slot),*direct.output(slot)));}}
    writer_guards(*w.graph_view(fragments[1],err),*actual_parent,directory,backing,ordinal);
    CHECK(w.load_count()==loads&&w.inspection_count()==inspections&&larch3_test::same_graph(*actual_parent,sample));REQUIRE(w.retire_run(run,err));
    char rejected[512]{};snprintf(rejected,sizeof(rejected),"%s/unsupported-retired-%u.pb",directory,ordinal);unsupported(w,memory,fragments[0],rejected,err);
    REQUIRE(w.drop_graph(source,err)&&w.drop_graph(parent,err));
    larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(fragments,3,validation,err));
    for(unsigned i=0;i<3;++i){CHECK(larch3_test::same_graph(*w.graph_view(fragments[i],err),expected[i]));larch3::object_stats stats{};REQUIRE(w.inspect(fragments[i],stats,err));CHECK(stats.kind==larch3::object_kind::anchored_fragment&&stats.nodes==sizes[i]);}
    w.clear();CHECK(memory.current()==0&&w.reserved_bytes()==memory.limit());
  }CHECK(!memory.current()&&!run_control.current());
}

void failures_aliases(const char* path,const char* directory,storage_backend backing,uint32_t workers,unsigned ordinal){
  memory_budget memory{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o},foreign{memory,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err,false));
    const auto before=observe(memory);const auto reservation=w.reserved_bytes();const auto objects=w.object_count();larch3::resident_extraction_report report{};
    auto stale=parent;++stale.generation;auto other=parent;other.owner=&foreign;const larch3::object_handle bad[]{source,stale,other,{}};
    for(auto handle:bad){auto out=sentinel();report.published=true;CHECK(!w.extract_clade("bad",handle,2,out,report,err)&&handle_equal(out,sentinel())&&!report.published&&!report.controller.allocations&&!report.output.allocations&&same(before,observe(memory)));}
    const uint64_t bad_nodes[]{0,16,__UINT64_MAX__};for(auto node:bad_nodes){auto out=sentinel();CHECK(!w.extract_clade("bad",parent,node,out,report,err)&&handle_equal(out,sentinel())&&!report.atlas_prepared&&same(before,observe(memory)));}
    char too_long[65]{};memset(too_long,'n',64);const char* names[]{nullptr,"","bad-name","parent","source",too_long};for(auto name:names){auto out=sentinel();CHECK(!w.extract_clade(name,parent,2,out,report,err)&&handle_equal(out,sentinel())&&!report.atlas_prepared&&same(before,observe(memory)));}
    CHECK(w.object_count()==objects&&w.reserved_bytes()==reservation);
    char longest[64]{};memset(longest,'n',63);larch3::object_handle output{};REQUIRE(w.extract_clade(longest,parent,8,output,report,err)&&w.drop_graph(output,err));
    report.source=parent;report.source_node=2;auto* destination=reinterpret_cast<char*>(&report.extraction);memcpy(destination,"copied_name",12);
    REQUIRE(w.extract_clade(destination,report.source,report.source_node,output,report,err));larch3::object_handle looked{};REQUIRE(w.lookup("copied_name",looked,err));CHECK(handle_equal(output,looked)&&handle_equal(report.source,parent));
    REQUIRE(w.drop_graph(output,err));auto reused=parent;REQUIRE(w.extract_clade("reused",reused,8,reused,report,err));CHECK(handle_equal(report.source,parent)&&!handle_equal(reused,parent)&&w.graph_view(parent,err));REQUIRE(w.drop_graph(reused,err));
    // Accepted Fitch tags use the SAME native tree contract, not DAG laundering.
    larch3::resident_fitch_request request{parent,"assigned"};larch3::resident_fitch_report assigned{};larch3::object_handle outputs[4]{};REQUIRE(w.fitch_trees(&request,1,outputs,assigned,err));
    REQUIRE(w.extract_clade("fitch_fragment",outputs[0],2,output,report,err));CHECK(exact_fragment(*w.graph_view(outputs[0],err),2,*w.graph_view(output,err),&report));
    w.clear();
  }CHECK(!memory.current());
  for(unsigned variant=0;variant<9;++variant){o=larch3_test::options(backing,workers);o.aggregate_bytes=__UINT64_MAX__;
    if(variant==0)o.controller_bytes=1;if(variant==1)o.output_bytes=1;if(variant==2)o.max_search_nodes=1;if(variant==3)o.max_search_leaves=1;
    if(variant==4)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.output_bytes-1;if(variant==5)o.aggregate_bytes=memory.limit()+o.controller_bytes+o.output_bytes;
    if(variant==6)o.controller_bytes=__UINT64_MAX__-memory.limit()-o.output_bytes;if(variant==7)o.controller_bytes=__UINT64_MAX__-memory.limit()-o.output_bytes+1;
    if(variant==8){o.max_search_nodes=2;o.max_search_leaves=1;}
    {larch3::workspace w{memory,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err,false));auto out=sentinel();larch3::resident_extraction_report report{};
      const auto owned=memory.current(),reserved=w.reserved_bytes();const auto count=w.object_count();const bool okay=w.extract_clade("limited",parent,variant==8?8:2,out,report,err);
      CHECK(okay==(variant==5||variant==6||variant==8));if(variant==6)CHECK(report.reserved_bytes==__UINT64_MAX__);if(variant==7)CHECK(err.code==errc::overflow&&!report.controller.allocations);
      CHECK(!report.controller.current_bytes);if(okay){REQUIRE(w.drop_graph(out,err));}else CHECK(handle_equal(out,sentinel())&&!report.published&&!report.output.current_bytes);
      CHECK(memory.current()==owned&&w.object_count()==count&&w.reserved_bytes()==reserved);if(variant==3){REQUIRE(w.extract_clade("limited",parent,8,out,report,err)&&w.drop_graph(out,err));CHECK(memory.current()==owned&&w.reserved_bytes()==reserved);}}}
  ogi::stop_source stop{};o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();
  {larch3::workspace w{memory,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err,false)&&stop.request_stop());auto out=sentinel();larch3::resident_extraction_report report{};const auto before=observe(memory);
    CHECK(!w.extract_clade("cancelled",parent,2,out,report,err)&&report.cancelled&&!report.atlas_prepared&&!report.controller.allocations&&!report.output.allocations&&handle_equal(out,sentinel())&&same(before,observe(memory)));}
  CHECK(!memory.current());(void)directory;(void)ordinal;
}

void commands(const char* path,storage_backend backing,uint32_t workers){
  memory_budget memory{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{memory,o};larch3::object_handle source{},parent{},fragment{};REQUIRE(parents(w,path,source,parent,err,false));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    const char* malformed[]{"extract();","extract(a,b);","extract(a,b,1,2);","extract(a,b,-1);","extract(a+1,b,1);"};
    for(auto* text_source:malformed){const auto before=observe(memory);REQUIRE(frontend.begin(text(text_source),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(before,observe(memory)));}
    REQUIRE(frontend.begin(text("const node=1+1; extract(fragment,parent,(\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);REQUIRE(frontend.append(text("node));"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);
    REQUIRE(frontend.dispatch(w,nullptr,result,err)&&w.lookup("fragment",fragment,err));CHECK(result.committed_commands==1&&exact_fragment(*w.graph_view(parent,err),2,*w.graph_view(fragment,err)));
    const auto old_parent=parent,old_fragment=fragment;larch3::resident_extraction_report replacement{};REQUIRE(w.drop_graph(parent,err)&&w.drop_graph(fragment,err)&&w.sample("parent",source,1979,14,parent,err)&&w.extract_clade("fragment",parent,8,fragment,replacement,err));
    const auto before_replay=observe(memory);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1&&same(before_replay,observe(memory))&&!w.graph_view(old_parent,err)&&!w.graph_view(old_fragment,err));
    REQUIRE(frontend.begin(text("extract(failed,parent,0); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&w.graph_view(parent,err));
    const auto failed=observe(memory);CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(failed,observe(memory)));
    REQUIRE(frontend.begin(text("extract(written,parent,2); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);auto* output=fopen("/dev/full","w");REQUIRE(output);CHECK(!setvbuf(output,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&err.code==errc::io&&w.graph_view(parent,err));fclose(output);larch3::object_handle written{};REQUIRE(w.lookup("written",written,err));
    REQUIRE(w.drop_graph(written,err));const auto output_replay=observe(memory);CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&err.code==errc::io&&same(output_replay,observe(memory))&&!w.lookup("written",written,err));w.clear();
  }CHECK(!memory.current()&&!arena.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-extract-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char path[512]{};snprintf(path,sizeof(path),"%s/source.pb",directory);
  {memory_budget memory{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&memory},err)||!save_native(source,path,memory,err)){fprintf(stderr,"extraction fixture: %s\n",err.message);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};unsigned ordinal{};
  for(auto backing:backings){rich_native(backing);for(auto count:workers){successful(path,directory,backing,count,ordinal);failures_aliases(path,directory,backing,count,ordinal++);commands(path,backing,count);}}
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)printf("resident extraction literal-DFS/payload/UA/ownership/guards/limits/replay tests passed\n");return failures?1:0;
}
