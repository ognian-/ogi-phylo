#include "larch3_science_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"multi-extraction assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
constexpr uint64_t ids[4]{1,2,9,2};
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
larch3::object_handle sentinel(unsigned i){return {uint32_t(90+i),700+i,nullptr};}
void reset(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]=sentinel(i);}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!equal(out[i],sentinel(i)))return false;return true;}
struct charge{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_budget(larch3::resident_extraction_budget a,larch3::resident_extraction_budget b){return a.limit_bytes==b.limit_bytes&&a.current_bytes==b.current_bytes&&a.peak_bytes==b.peak_bytes&&a.scratch_peak_bytes==b.scratch_peak_bytes&&a.allocations==b.allocations&&a.tracked_copy_bytes==b.tracked_copy_bytes;}
load_options load(memory_budget& m,const larch3::workspace_options& o){return {.memory=&m,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
bool direct_sample(const char* path,graph& raw,graph& sample,memory_budget& rm,memory_budget& sm,const larch3::workspace_options& o,error& err){
  input_source input{};tree_sampler sampler{};sampling_metrics m{};return input.open(path,{},rm,err)&&load_native(input.view(),load(rm,o),raw,err)&&finalize_graph(raw,load(rm,o),err)&&
    sampler.initialize(raw,load(rm,o),err)&&sampler.sample(1979,12,sample,load(sm,o),m,err)&&sampler.verify(sample,load(sm,o),err);
}
bool parents(larch3::workspace& w,const char* path,larch3::object_handle& source,larch3::object_handle& parent,error& err,bool private_parent=false){
  if(!w.load("source",path,source,err))return false;if(!private_parent)return w.sample("parent",source,1979,12,parent,err);
  larch3::object_handle out[4]{};larch3::resident_sample_report r{};if(!w.sample_trees("parent",source,1979,12,1,out,r,err))return false;parent=out[0];return true;
}
bool fragment_kind(const larch3::workspace& w,larch3::object_handle handle){larch3::workspace_snapshot s{};error err{};if(!w.list_objects(s,err))return false;
  for(uint64_t i=0;i<s.graph_count;++i)if(equal(s.graphs[i].handle,handle))return s.graphs[i].kind==larch3::object_kind::anchored_fragment;return false;}

// Independent source-record DFS, not atlas ranks, extraction or verification.
// Exact sparse genomes, binary text, payloads, ordered adjacency and float bits
// are compared; attachment clade0 and the PARENT genome are explicit.
uint64_t dfs(const graph& source,uint64_t root,uint64_t (&order)[64]){uint64_t stack[64]{root},used=1,count{};
  while(used){if(count==64)return 0;const auto n=stack[--used];order[count++]=n;const auto& node=source.nodes[n];for(uint64_t j=node.outgoing_count;j-- >0;){if(used==64)return 0;stack[used++]=source.edges[source.outgoing[node.outgoing_begin+j]].child;}}return count;}
bool exact(const graph& source,uint64_t root,const graph& output,const larch3::resident_extraction_job_report* report=nullptr){
  uint64_t order[64]{},all[64]{},map[64]{},queue[64]{};const auto count=dfs(source,root,order),total=dfs(source,source.root,all);
  if(!count||total!=source.nodes.size()||output.nodes.size()!=count+1||output.edges.size()!=count||output.root||output.newick.size||output.format!=source.format)return false;
  const auto incoming=source.incoming[source.nodes[root].incoming_begin],parent=source.edges[incoming].parent;
  if(!larch3_test::same_text(source,source.reference_id,output,output.reference_id)||!larch3_test::same_text(source,source.reference_sequence,output,output.reference_sequence)||!larch3_test::same_genome(source,parent,output,0))return false;
  const auto& ua=output.nodes[0];if(ua.kind!=node_kind::ua||ua.source_id!=-1||ua.label.size||ua.compat_sample.size||ua.compat_sample_present||ua.sample_count||ua.annotation_count||ua.incoming_count||ua.outgoing_count!=1||output.outgoing[ua.outgoing_begin])return false;
  for(unsigned i=0;i<64;++i)map[i]=__UINT64_MAX__;for(uint64_t i=0;i<count;++i)map[order[i]]=i+1;uint64_t leaves{};
  for(uint64_t i=0;i<count;++i){const auto old=order[i],local=i+1;const auto& a=source.nodes[old];const auto& b=output.nodes[local];
    if(!larch3_test::same_node_payload(source,old,output,local)||b.incoming_count!=1||output.incoming[b.incoming_begin]!=i||b.outgoing_count!=a.outgoing_count)return false;leaves+=a.kind==node_kind::leaf;
    const auto source_edge=source.incoming[a.incoming_begin];const auto& edge=source.edges[source_edge];const auto& copied=output.edges[i];
    if(copied.parent!=(i?map[edge.parent]:0)||copied.child!=local||copied.source_id!=edge.source_id||copied.clade!=(i?edge.clade:0)||larch3_test::float_bits(copied.weight)!=larch3_test::float_bits(edge.weight)||copied.mutation_count!=edge.mutation_count)return false;
    for(uint64_t k=0;k<edge.mutation_count;++k){const auto& x=source.mutations[edge.mutation_begin+k];const auto& y=output.mutations[copied.mutation_begin+k];
      if(x.position!=y.position||x.parent!=y.parent||x.reference!=y.reference||x.has_reference!=y.has_reference||x.allele_count!=y.allele_count||!larch3_test::same_text(source,x.chromosome,output,y.chromosome))return false;
      for(uint64_t z=0;z<x.allele_count;++z)if(source.alleles[x.alleles_begin+z]!=output.alleles[y.alleles_begin+z])return false;}
    for(uint64_t j=0;j<a.outgoing_count;++j)if(output.outgoing[b.outgoing_begin+j]!=map[source.edges[source.outgoing[a.outgoing_begin+j]].child]-1)return false;}
  queue[0]=0;queue[1]=1;uint64_t queued=2;for(uint64_t head=1;head<queued;++head){const auto old=order[queue[head]-1];const auto& n=source.nodes[old];for(uint64_t j=0;j<n.outgoing_count;++j)queue[queued++]=map[source.edges[source.outgoing[n.outgoing_begin+j]].child];}
  if(queued!=count+1)return false;for(uint64_t i=0;i<queued;++i)if(output.topological[i]!=queue[i])return false;
  uint64_t begin{};while(begin<total&&all[begin]!=root)++begin;
  return !report||(report->source_node==root&&report->source_parent==parent&&report->source_edge==incoming&&report->preorder_begin==begin&&report->preorder_end==begin+count&&report->subtree_nodes==count&&report->subtree_leaves==leaves&&report->boundary_entries==source.nodes[parent].genome.count&&report->output_nodes==count+1&&report->output_edges==count&&report->output_mutations==output.mutations.size()&&report->output_alleles==output.alleles.size());
}
void reported(const larch3::resident_extraction_batch_report& r,size_t count,larch3::object_handle source,const larch3::object_handle (&out)[4]){
  CHECK(equal(r.source,source)&&r.count==count&&r.published==count&&r.atlas_prepared&&!r.cancelled&&r.atlas.nodes==16&&r.atlas.edges==15&&r.atlas.leaves==8&&r.atlas.index_bytes==16*4*sizeof(uint64_t)&&!r.controller.current_bytes&&r.controller.peak_bytes>0);
  for(size_t i=0;i<count;++i)CHECK(equal(r.jobs[i].handle,out[i])&&r.jobs[i].anchor_prepared&&r.jobs[i].extracted&&r.jobs[i].verified&&r.jobs[i].published&&!r.jobs[i].cancelled&&r.jobs[i].problem==errc::none&&r.jobs[i].output.current_bytes>0);
  for(size_t i=count;i<4;++i)CHECK(equal(out[i],sentinel(unsigned(i)))&&!r.jobs[i].anchor_prepared&&!r.jobs[i].extracted&&!r.jobs[i].published);
}
void forbidden(larch3::workspace& w,memory_budget& main,larch3::object_handle source,const char* path){error err{};const auto before=observe(main);const auto reservation=w.reserved_bytes(),count=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();
  larch3::object_handle out=sentinel(0),outputs[4]{};reset(outputs);larch3::resident_sample_report sample{};larch3::resident_merge_report merge{};larch3::resident_extraction_report extraction{};larch3::resident_extraction_batch_report batch{};
  CHECK(!w.sample("bad_sample",source,1979,12,out,err)&&equal(out,sentinel(0)));CHECK(!w.sample_trees("bad_samples",source,1979,12,1,outputs,sample,err)&&untouched(outputs)&&!sample.source_prepared);
  CHECK(!w.merge_graphs("bad_merge",&source,1,out,merge,err)&&!merge.added);memory_budget writer{uint64_t{128}<<10};native_save_metrics saved{};CHECK(!w.save_graph(source,path,writer,err,saved)&&!writer.allocation_count()&&!saved.bytes_written&&access(path,F_OK)!=0);
  larch3::run_handle run{};CHECK(!w.begin_run("bad_run",source,larch3_test::roots,4,1,1,2718,run,err));larch3::clade_row row{};row.node=99;larch3::clade_page page{};page.examined=99;CHECK(!w.inventory(source,{.limit=1},&row,1,page,err)&&row.node==99&&page.examined==99);
  CHECK(!w.extract_clade("bad_extract",source,1,out,extraction,err)&&!extraction.atlas_prepared);CHECK(!w.extract_clades("bad_many",source,ids,4,outputs,batch,err)&&untouched(outputs)&&!batch.atlas_prepared);
  larch3::resident_spr_report spr{};CHECK(!w.spr_trees("bad_spr",&source,1,2718,12,1,outputs,spr,err)&&untouched(outputs)&&!spr.jobs[0].initialized);
  CHECK(same(before,observe(main))&&reservation==w.reserved_bytes()&&count==w.object_count()&&loads==w.load_count()&&inspections==w.inspection_count());
}

void success(const char* path,const char* rejected,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},rm{uint64_t{32}<<20},sm{uint64_t{32}<<20},am{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);graph raw{},sample{},expected[3]{};error err{};
  memory_budget expected_memory[3]{memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20}};
  REQUIRE(direct_sample(path,raw,sample,rm,sm,o,err));{anchored_source atlas{};REQUIRE(atlas.initialize(sample,1,load(am,o),err));for(unsigned i=0;i<3;++i){anchor_handle anchor{};anchored_extraction_metrics m{};
      REQUIRE(atlas.prepare_anchor(ids[i],anchor,err)&&atlas.extract(anchor,expected[i],load(expected_memory[i],o),m,err)&&atlas.verify(anchor,expected[i],load(expected_memory[i],o),err));CHECK(exact(sample,ids[i],expected[i]));
      auto validation=load(expected_memory[i],o);validation.root_boundary={&expected[i].genome_storage,expected[i].nodes[0].genome};CHECK(validate_semantics_dense(expected[i],validation,err));}}
  CHECK(!am.current());
  {larch3::workspace w{main,o};larch3::object_handle source{},parent{},outputs[4]{};REQUIRE(parents(w,path,source,parent,err,true));const auto* actual=w.graph_view(parent,err);REQUIRE(actual);CHECK(larch3_test::same_graph(*actual,sample));
    fitch_test::frozen payload_before{*actual};const auto history=observe(*actual->memory);larch3::resident_extraction_batch_report r{};larch3::resident_extraction_budget once{};
    constexpr uint64_t output_sizes[]{16,8,2,8},boundary_counts[]{0,3,3,3},begins[]{1,2,5,2},ends[]{16,9,6,9};
    for(size_t count=1;count<=4;++count){reset(outputs);const auto reservation=w.reserved_bytes();REQUIRE(w.extract_clades("batch",parent,ids,count,outputs,r,err));reported(r,count,parent,outputs);
      CHECK(r.reserved_bytes==reservation+o.controller_bytes+count*o.output_bytes&&w.reserved_bytes()==reservation+count*o.output_bytes);if(count==1)once=r.controller;else CHECK(same_budget(once,r.controller));
      for(size_t i=0;i<count;++i){const auto* value=w.graph_view(outputs[i],err);REQUIRE(value);CHECK(exact(sample,ids[i],*value,&r.jobs[i])&&larch3_test::same_graph(*value,expected[i==3?1:i])&&fragment_kind(w,outputs[i])&&value->memory!=actual->memory&&value->memory!=&main&&r.jobs[i].output_nodes==output_sizes[i]&&r.jobs[i].boundary_entries==boundary_counts[i]&&r.jobs[i].preorder_begin==begins[i]&&r.jobs[i].preorder_end==ends[i]);
        for(size_t j=0;j<i;++j){const auto* earlier=w.graph_view(outputs[j],err);CHECK(value!=earlier&&value->memory!=earlier->memory&&&value->nodes[0]!=&earlier->nodes[0]);}
        char name[32]{};snprintf(name,sizeof(name),"single_%u",unsigned(i));larch3::object_handle single{};larch3::resident_extraction_report control{};REQUIRE(w.extract_clade(name,parent,ids[i],single,control,err));CHECK(larch3_test::same_graph(*value,*w.graph_view(single,err)));REQUIRE(w.drop_graph(single,err));}
      CHECK(payload_before.unchanged(*actual)&&same(history,observe(*actual->memory))&&larch3_test::same_graph(*w.graph_view(source,err),raw)&&w.load_count()==1&&!w.inspection_count());if(count<4)for(size_t i=0;i<count;++i)REQUIRE(w.drop_graph(outputs[i],err));}
    REQUIRE(w.drop_graph(source,err)&&w.drop_graph(parent,err));for(unsigned i=0;i<4;++i)CHECK(larch3_test::same_graph(*w.graph_view(outputs[i],err),expected[i==3?1:i]));
    // A repeated clade is a separate owner, not a reference to its sibling.
    REQUIRE(w.drop_graph(outputs[1],err));CHECK(larch3_test::same_graph(*w.graph_view(outputs[3],err),expected[1]));const larch3::object_handle survivors[]{outputs[0],outputs[2],outputs[3]};larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(survivors,3,validation,err));
    forbidden(w,main,outputs[0],rejected);forbidden(w,main,outputs[3],rejected);larch3::resident_fitch_request requests[2]{{outputs[0],"assigned_reference"},{outputs[3],"assigned_inner"}};larch3::object_handle assigned[4]{};larch3::resident_fitch_report fitch{};
    REQUIRE(w.fitch_trees(requests,2,assigned,fitch,err));CHECK(fragment_kind(w,assigned[0])&&fragment_kind(w,assigned[1])&&larch3_test::exact_assignment(*w.graph_view(outputs[0],err),*w.graph_view(assigned[0],err))&&larch3_test::exact_assignment(*w.graph_view(outputs[3],err),*w.graph_view(assigned[1],err)));
    forbidden(w,main,assigned[0],rejected);forbidden(w,main,assigned[1],rejected);w.clear();CHECK(!main.current()&&w.reserved_bytes()==main.limit());
  }
}

errc rejected(larch3::workspace& w,memory_budget& main,const char* prefix,larch3::object_handle source,const uint64_t* nodes,size_t count){error err{};larch3::object_handle out[4]{};reset(out);larch3::resident_extraction_batch_report r{};r.atlas_prepared=true;r.published=99;r.controller.allocations=99;
  const auto before=observe(main);const auto reservation=w.reserved_bytes(),objects=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();
  CHECK(!w.extract_clades(prefix,source,nodes,count,out,r,err)&&untouched(out)&&!r.published&&!r.atlas_prepared&&!r.controller.allocations&&same(before,observe(main))&&reservation==w.reserved_bytes()&&objects==w.object_count()&&loads==w.load_count()&&inspections==w.inspection_count());return err.code;
}
void preflight_aliases(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o},foreign{main,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err));rejected(w,main,"bad",parent,nullptr,1);rejected(w,main,"bad",parent,ids,0);rejected(w,main,"bad",parent,ids,5);
    char long_prefix[63]{};memset(long_prefix,'x',62);const char* invalid[]{nullptr,"","bad-name",long_prefix};for(auto prefix:invalid)rejected(w,main,prefix,parent,ids,4);
    auto stale=parent;++stale.generation;auto other=parent;other.owner=&foreign;const larch3::object_handle bad[]{source,stale,other,{}, {99,1,&w}};for(auto h:bad)rejected(w,main,"bad",h,ids,4);
    const uint64_t wrong[][2]{{9,0},{9,16},{9,__UINT64_MAX__}};for(const auto& nodes:wrong)rejected(w,main,"bad",parent,nodes,2);
    larch3::object_handle collision{};REQUIRE(w.sample("collide_2",source,1979,12,collision,err));rejected(w,main,"collide",parent,ids,4);REQUIRE(w.drop_graph(collision,err));
    larch3::object_handle fragment{};larch3::resident_extraction_report single{};REQUIRE(w.extract_clade("fragment",parent,1,fragment,single,err));rejected(w,main,"nested",fragment,ids,1);REQUIRE(w.drop_graph(fragment,err));
    larch3::object_handle merged{};larch3::resident_merge_report merge{};REQUIRE(w.merge_graphs("merged",&parent,1,merged,merge,err));rejected(w,main,"from_dag",merged,ids,1);REQUIRE(w.drop_graph(merged,err));
    larch3::resident_extraction_batch_report r{};r.source=parent;r.jobs[0].source_node=9;auto* borrowed=reinterpret_cast<char*>(&r.atlas);memcpy(borrowed,"alias",6);larch3::object_handle out[4]{};reset(out);
    REQUIRE(w.extract_clades(borrowed,r.source,&r.jobs[0].source_node,1,out,r,err));CHECK(equal(r.source,parent)&&r.jobs[0].source_node==9&&equal(out[1],sentinel(1)));REQUIRE(w.drop_graph(out[0],err));
    char longest[62]{};memset(longest,'n',61);reset(out);out[0]=parent;const uint64_t leaf[]{9};REQUIRE(w.extract_clades(longest,out[0],leaf,1,out,r,err));CHECK(equal(r.source,parent)&&!equal(out[0],parent)&&equal(out[1],sentinel(1)));REQUIRE(w.drop_graph(out[0],err));
    while(w.object_count()<13){char name[32]{};snprintf(name,sizeof(name),"extra_%llu",(unsigned long long)w.object_count());larch3::object_handle h{};REQUIRE(w.sample(name,source,1979,12,h,err));}
    rejected(w,main,"full",parent,ids,4);reset(out);REQUIRE(w.extract_clades("three",parent,ids,3,out,r,err));CHECK(w.object_count()==16&&r.published==3);rejected(w,main,"no_slot",parent,ids,1);w.clear();
  }CHECK(!main.current());
}

void local_and_quota(const char* path,storage_backend backing,uint32_t workers){
  for(unsigned mode=0;mode<8;++mode){memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=__UINT64_MAX__;
    if(mode==0)o.controller_bytes=1;if(mode==1)o.output_bytes=1;if(mode==2)o.max_search_nodes=2;if(mode==3)o.max_search_leaves=1;
    if(mode==4||mode==5)o.aggregate_bytes=main.limit()+o.controller_bytes+2*o.output_bytes-uint64_t(mode==5);
    if(mode>=6){++o.controller_bytes;o.output_bytes=(__UINT64_MAX__-main.limit()-o.controller_bytes)/2+uint64_t(mode==7);}error err{};
    {larch3::workspace w{main,o};larch3::object_handle source{},parent{},out[4]{};REQUIRE(parents(w,path,source,parent,err));const uint64_t nodes[]{9,1};const auto before=observe(main);const auto reservation=w.reserved_bytes();larch3::resident_extraction_batch_report r{};reset(out);
      if(mode==5||mode==7){CHECK(rejected(w,main,"limited",parent,nodes,2)==(mode==5?errc::resource_limit:errc::overflow));}
      else if(mode==4||mode==6){REQUIRE(w.extract_clades("limited",parent,nodes,2,out,r,err));CHECK(r.reserved_bytes==o.aggregate_bytes);const auto old=out[0];
        CHECK(rejected(w,main,"held",parent,nodes,2)==(mode==4?errc::resource_limit:errc::overflow));REQUIRE(w.drop_graph(out[0],err)&&w.drop_graph(out[1],err));CHECK(w.reserved_bytes()==reservation);reset(out);
        REQUIRE(w.extract_clades("limited",parent,nodes,2,out,r,err));CHECK(out[0].slot==old.slot&&out[0].generation>old.generation&&!w.graph_view(old,err));}
      else {CHECK(!w.extract_clades("limited",parent,nodes,2,out,r,err)&&untouched(out)&&!r.published&&!r.controller.current_bytes&&main.current()==before.current&&w.reserved_bytes()==reservation&&w.object_count()==2);
        for(unsigned i=0;i<2;++i)CHECK(!r.jobs[i].published&&!r.jobs[i].output.current_bytes&&!r.jobs[i].handle.owner);
        if(mode==2||mode==3){CHECK(r.atlas_prepared&&r.jobs[0].anchor_prepared&&r.jobs[1].anchor_prepared&&!r.jobs[0].extracted&&!r.jobs[1].extracted&&r.jobs[1].problem==errc::resource_limit&&same(before,observe(main)));
          const uint64_t leaves[]{9,9};REQUIRE(w.extract_clades("limited",parent,leaves,2,out,r,err));}}
      w.clear();}CHECK(!main.current());}
}
void late_failure(const char* path,storage_backend backing,uint32_t workers){
  auto o=larch3_test::options(backing,workers);memory_budget rm{uint64_t{32}<<20},sm{uint64_t{32}<<20},am{uint64_t{16}<<20};graph raw{},sample{};error err{};REQUIRE(direct_sample(path,raw,sample,rm,sm,o,err));uint64_t peaks[2]{};
  {anchored_source atlas{};REQUIRE(atlas.initialize(sample,1,load(am,o),err));constexpr uint64_t anchors[]{9,1};for(unsigned i=0;i<2;++i){memory_budget memory{uint64_t{32}<<20};
      {graph output{};anchor_handle a{};anchored_extraction_metrics m{};REQUIRE(atlas.prepare_anchor(anchors[i],a,err)&&atlas.extract(a,output,load(memory,o),m,err)&&atlas.verify(a,output,load(memory,o),err));peaks[i]=memory.peak();}CHECK(!memory.current());}}
  REQUIRE(peaks[0]&&peaks[1]>peaks[0]);o.output_bytes=peaks[0];memory_budget main{uint64_t{64}<<20};
  {larch3::workspace w{main,o};larch3::object_handle source{},parent{},out[4]{};REQUIRE(parents(w,path,source,parent,err));const uint64_t nodes[]{9,1,9};const auto owned=main.current(),reservation=w.reserved_bytes();larch3::resident_extraction_batch_report r{};reset(out);
    CHECK(!w.extract_clades("late",parent,nodes,3,out,r,err)&&untouched(out)&&!r.published&&r.atlas_prepared&&!r.controller.current_bytes&&err.code==errc::resource_limit);
    CHECK(r.jobs[0].extracted&&r.jobs[0].verified&&!r.jobs[0].published&&r.jobs[0].output.peak_bytes==peaks[0]&&!r.jobs[0].output.current_bytes&&!r.jobs[0].handle.owner&&r.jobs[1].problem==errc::resource_limit&&!r.jobs[2].extracted);
    for(unsigned i=0;i<3;++i){CHECK(!r.jobs[i].output.current_bytes&&!r.jobs[i].handle.owner);char name[16]{};snprintf(name,sizeof(name),"late_%u",i);larch3::object_handle h{};CHECK(!w.lookup(name,h,err));}
    CHECK(main.current()==owned&&w.reserved_bytes()==reservation&&w.object_count()==2);const uint64_t leaves[]{9,9,9};REQUIRE(w.extract_clades("late",parent,leaves,3,out,r,err));CHECK(r.published==3);w.clear();
  }CHECK(!main.current());printf("extract_many quota backing=%s workers=%u leaf_peak=%llu root_peak=%llu late_discard=1\n",backing==storage_backend::chain?"chain":"cdra",workers,(unsigned long long)peaks[0],(unsigned long long)peaks[1]);
}

void retained_and_fitch_source(const char* path,storage_backend backing,uint32_t workers){
  auto o=larch3_test::options(backing,workers);memory_budget main{uint64_t{64}<<20},rm{uint64_t{32}<<20},sm{uint64_t{32}<<20},control{uint64_t{64}<<20};graph raw{},sample{};error err{};REQUIRE(direct_sample(path,raw,sample,rm,sm,o,err));
  {larch3::workspace w{main,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err,true));larch3::run_handle run{};REQUIRE(w.begin_run("run",parent,larch3_test::roots,4,2,1,2718,run,err)&&w.advance(run,err));
    anchored_retained_session direct{};auto options=larch3_test::session_options(control,o,parent.generation);options.operation.trials=1;REQUIRE(direct.initialize(sample,options,err)&&direct.run_wave(err));const auto* active=w.search_view(run,err);REQUIRE(active);
    charge histories[14]{};histories[0]=observe(*active->atlas()->memory());histories[1]=observe(active->metrics().merge_budget);const graph* views[8]{};
    for(unsigned i=0;i<4;++i){views[i]=active->projection(i);views[i+4]=active->output(i);for(unsigned p=0;p<3;++p)histories[2+i*3+p]=observe(active->graph_budget(i,p));}
    const auto source_before=observe(*w.graph_view(parent,err)->memory);larch3::object_handle out[4]{};reset(out);larch3::resident_extraction_batch_report r{};REQUIRE(w.extract_clades("active",parent,ids,4,out,r,err));
    CHECK(r.atlas_prepared&&r.controller.allocations>0&&r.controller.peak_bytes>0&&same(source_before,observe(*w.graph_view(parent,err)->memory))&&w.search_view(run,err)==active&&larch3_test::same_session(*active,direct));
    CHECK(same(histories[0],observe(*active->atlas()->memory()))&&same(histories[1],observe(active->metrics().merge_budget)));for(unsigned i=0;i<4;++i){CHECK(active->projection(i)==views[i]&&active->output(i)==views[i+4]&&larch3_test::same_graph(*views[i],*direct.projection(i))&&larch3_test::same_graph(*views[i+4],*direct.output(i)));
      for(unsigned p=0;p<3;++p)CHECK(same(histories[2+i*3+p],observe(active->graph_budget(i,p))));}
    REQUIRE(w.retire_run(run,err));for(auto h:out)REQUIRE(w.drop_graph(h,err));larch3::resident_fitch_request request{parent,"fitch_source"};larch3::resident_fitch_report assigned{};REQUIRE(w.fitch_trees(&request,1,out,assigned,err));const auto fitch=out[0];const auto* fitch_graph=w.graph_view(fitch,err);REQUIRE(fitch_graph);
    reset(out);REQUIRE(w.extract_clades("from_fitch",fitch,ids,3,out,r,err));for(unsigned i=0;i<3;++i)CHECK(exact(*fitch_graph,ids[i],*w.graph_view(out[i],err),&r.jobs[i]));
    REQUIRE(w.drop_graph(source,err)&&w.drop_graph(parent,err)&&w.drop_graph(fitch,err));larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(out,3,validation,err));CHECK(w.load_count()==1&&!w.inspection_count());w.clear();
  }CHECK(!main.current()&&!control.current());
}
void stopped(const char* path,storage_backend backing,uint32_t workers){memory_budget main{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},parent{},out[4]{};REQUIRE(parents(w,path,source,parent,err)&&stop.request_stop());reset(out);larch3::resident_extraction_batch_report r{};const auto before=observe(main);const auto reservation=w.reserved_bytes();
    CHECK(!w.extract_clades("stopped",parent,ids,4,out,r,err)&&untouched(out)&&r.cancelled&&!r.atlas_prepared&&!r.published&&!r.controller.allocations&&same(before,observe(main))&&w.reserved_bytes()==reservation);
    for(unsigned i=0;i<4;++i)CHECK(!r.jobs[i].extracted&&!r.jobs[i].output.allocations&&!r.jobs[i].output.current_bytes);w.clear();CHECK(stop.stop_requested());}CHECK(!main.current());
}
void commands(const char* path,storage_backend backing,uint32_t workers){memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle source{},parent{};REQUIRE(parents(w,path,source,parent,err));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    const char* invalid[]{"extract_many();","extract_many(a,b);","extract_many(a,b,1,2,3,4,5);","extract_many(a,b,-1);","extract_many(a,b,1,unknown);","extract_many(a,b,1,18446744073709551615+1);"};
    for(auto s:invalid){REQUIRE(frontend.begin(text(s),err));const auto before=observe(main);CHECK(frontend.refine(workers,err)==larch3::parse_status::invalid&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(before,observe(main)));}
    REQUIRE(frontend.begin(text("const node=1+1; extract_many(batch,parent,1,(\n"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::need_input);REQUIRE(frontend.append(text("node),9,node);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1);
    larch3::object_handle old[4]{};for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"batch_%u",i);REQUIRE(w.lookup(name,old[i],err));CHECK(exact(*w.graph_view(parent,err),ids[i],*w.graph_view(old[i],err)));}for(auto h:old)REQUIRE(w.drop_graph(h,err));
    larch3::object_handle replacement[4]{};larch3::resident_extraction_batch_report r{};REQUIRE(w.extract_clades("batch",parent,ids,4,replacement,r,err));CHECK(replacement[0].slot==old[0].slot&&replacement[0].generation>old[0].generation&&!w.graph_view(old[0],err));
    const auto old_parent=parent;REQUIRE(w.drop_graph(parent,err)&&w.sample("parent",source,1979,14,parent,err));CHECK(parent.slot==old_parent.slot&&parent.generation>old_parent.generation&&!w.graph_view(old_parent,err));
    const auto replay=observe(main);const auto loads=w.load_count(),inspections=w.inspection_count();REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1&&same(replay,observe(main))&&w.load_count()==loads&&w.inspection_count()==inspections);
    REQUIRE(frontend.begin(text("extract_many(failed,parent,9,0); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&w.graph_view(parent,err));const auto failed=observe(main);CHECK(!frontend.dispatch(w,nullptr,result,err)&&same(failed,observe(main)));
    REQUIRE(frontend.begin(text("extract_many(failed,parent,9,2);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1);
    REQUIRE(frontend.begin(text("extract_many(written,parent,1,2,9,2); drop(parent);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);auto* output=fopen("/dev/full","w");REQUIRE(output);CHECK(!setvbuf(output,nullptr,_IONBF,0));CHECK(!frontend.dispatch(w,output,result,err)&&result.committed_commands==1&&err.code==errc::io&&w.graph_view(parent,err));fclose(output);
    for(unsigned i=0;i<4;++i){char name[16]{};snprintf(name,sizeof(name),"written_%u",i);larch3::object_handle h{};REQUIRE(w.lookup(name,h,err)&&w.drop_graph(h,err));}const auto output_replay=observe(main);CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&same(output_replay,observe(main)));w.clear();
  }CHECK(!main.current()&&!arena.current());
}
} // namespace
int main(){char directory[]="/tmp/ogi-extract-many-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char path[512]{},rejected_path[512]{};snprintf(path,sizeof(path),"%s/source.pb",directory);snprintf(rejected_path,sizeof(rejected_path),"%s/must-not-exist.pb",directory);
  {memory_budget m{uint64_t{32}<<20};graph source{};error err{};if(!larch3_test::fixture(source,{.memory=&m},err)||!save_native(source,path,m,err)){fprintf(stderr,"multi-extraction fixture: %s\n",err.message);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};for(auto backing:backings)for(auto count:workers){success(path,rejected_path,backing,count);preflight_aliases(path,backing,count);local_and_quota(path,backing,count);late_failure(path,backing,count);retained_and_fitch_source(path,backing,count);stopped(path,backing,count);commands(path,backing,count);}
  CHECK(!unlink(path)&&!rmdir(directory));if(!failures)printf("shared-atlas multi-extraction exact science/atomicity/lifetimes tests passed\n");return failures?1:0;
}
