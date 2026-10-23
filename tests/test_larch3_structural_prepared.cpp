#include "structural_merge_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace sm=structural_merge_test;
namespace {
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"resident structural science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
bool unchanged(const graph& g,const fitch_test::frozen& before){bool same=before.count==fitch_test::frozen::size(g);
  if(same)before.transfer(g,nullptr,same);return same&&!memcmp(&before.metrics,&g.metrics,sizeof(g.metrics))&&
    !memcmp(&before.genomes,&g.genome_storage.metrics(),sizeof(genome_metrics));}
larch3::workspace_options options(storage_backend backing,uint32_t workers,bool real=false){
  larch3::workspace_options o{};o.storage=backing;o.workers=workers;o.max_nodes=real?100000:64;o.max_edges=real?400000:128;
  o.aggregate_bytes=(real?2048:512)*sm::mib;o.merge_bytes=(real?256:16)*sm::mib;o.output_bytes=(real?128:16)*sm::mib;
  o.controller_bytes=(real?32:8)*sm::mib;o.merge_preparation_bytes=(real?128:8)*sm::mib;return o;
}
void history(const merge_metrics& m){CHECK(m.graphs_added==4&&m.source_nodes==34&&m.source_edges==33&&m.duplicate_nodes==21&&m.duplicate_edges==21&&
  m.add_calls==4&&m.add_successes==4&&!m.add_failures);}
void rows(const larch3::object_handle* inputs,size_t count,size_t unique,const uint64_t* map,
          const larch3::resident_prepared_merge_job_report* jobs,const merge_prepared_add_report* imports,
          const merge_preparation_batch_metrics& batch,const larch3::resident_merge_budget& controller,
          uint64_t source_current,uint64_t controller_current,const larch3::workspace_options& o,
          merge_preparation_scope scope,bool retained){
  CHECK(batch.started&&batch.submitted==unique&&batch.succeeded==unique&&!batch.failed&&!batch.cancelled&&
    batch.workers_requested==o.workers&&batch.workers_used==(o.workers<unique?o.workers:unique)&&
    batch.aggregate_reserved_bytes==source_current+controller_current+unique*o.merge_preparation_bytes&&!controller.current_bytes);
  for(size_t i=0;i<unique;++i){const auto& j=jobs[i];CHECK(j.input_index<count&&equal(j.source,inputs[j.input_index])&&
      j.status==merge_preparation_status::succeeded&&j.preparation.scope==scope&&j.preparation.prepared&&
      !j.memory.current_bytes&&j.memory.limit_bytes==o.merge_preparation_bytes&&j.preparation.budget_current_bytes>0);
    if(scope==merge_preparation_scope::structural)CHECK(j.preparation.structural_nodes==(retained?8u:i==0?10u:8u)&&
      j.preparation.structural_names==4&&j.preparation.structural_unique_names==4&&j.preparation.structural_clade_edges==(retained?7u:i==0?12u:7u));
    else CHECK(!j.preparation.structural_nodes&&!j.preparation.structural_names&&!j.preparation.structural_payload_bytes);}
  for(size_t i=0;i<count;++i){if(map[i]>=unique){CHECK(false);continue;}const auto& a=imports[i];CHECK(a.attempted&&a.added&&a.structural==(scope==merge_preparation_scope::structural)&&
      a.source_nodes==(retained?8u:i==0?10u:8u)&&a.source_edges==(retained?7u:i==0?12u:7u));
    if(scope==merge_preparation_scope::structural)CHECK(a.structural_nodes==a.source_nodes&&a.structural_partition_entries==(!retained&&i==0?15u:7u)&&
      a.leaf_transfer_source_branches==jobs[map[i]].preparation.structural_leaf_branches&&a.leaf_transfer_branches<=a.leaf_transfer_source_branches);
    else CHECK(!a.structural_nodes&&!a.structural_partition_entries&&!a.leaf_transfer_roots);}
}
void tiny(const char* const* paths,storage_backend backing,uint32_t workers,sm::labels labels,bool retained,merge_preparation_scope scope,bool full=false){
  memory_budget main{32*sm::mib},scratch{16*sm::mib};const auto o=options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle d{},b{},c{},out{};REQUIRE(w.load("d",paths[0],d,err)&&w.load("b",paths[1],b,err)&&w.load("c",paths[2],c,err));
    const auto* dg=w.graph_view(d,err);const auto* bg=w.graph_view(b,err);const auto* cg=w.graph_view(c,err);REQUIRE(dg&&bg&&cg);
    fitch_test::frozen fd{*dg},fb{*bg},fc{*cg};larch3::object_handle held[16]{};size_t held_count{};
    if(full)while(w.object_count()<16){char name[24]{};snprintf(name,sizeof name,"held%u",unsigned(held_count));REQUIRE(w.load(name,paths[0],held[held_count],err));++held_count;}
    if(retained){larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};REQUIRE(w.begin_merger("builder",d,merger,begin,err));
      const larch3::object_handle input[]{b,c,b};const auto objects=w.object_count(),reserved=w.reserved_bytes(),current=main.current();larch3::resident_merger_prepared_add_report r{};
      if(scope==merge_preparation_scope::genomes_only)REQUIRE(w.add_merger_prepared(merger,input,3,r,err));
      else REQUIRE(w.add_merger_prepared(merger,input,3,scope,r,err));
      CHECK(r.count==3&&r.added==3&&r.unique_sources==2&&r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==0&&
        r.before.nodes==10&&r.after.nodes==10&&r.before.edges==12&&r.after.edges==12&&r.after.phase==larch3::merger_phase::ready&&
        r.reserved_bytes==reserved+o.controller_bytes+2*o.merge_preparation_bytes&&r.source_current_bytes==current&&
        w.object_count()==objects&&w.reserved_bytes()==reserved&&main.current()==current);
      rows(input,3,2,r.input_to_preparation,r.preparations,r.imports,r.batch,r.controller,r.source_current_bytes,r.controller_current_bytes,o,scope,true);
      history(r.cumulative);CHECK(!r.cumulative.snapshot_calls&&r.cumulative.add_rank_sort_calls==1&&r.cumulative.add_clade_edges==(scope==merge_preparation_scope::structural?12u:33u));
      CHECK(unchanged(*dg,fd)&&unchanged(*bg,fb)&&unchanged(*cg,fc));
      REQUIRE(w.drop_graph(d,err)&&w.drop_graph(b,err)&&w.drop_graph(c,err));for(size_t i=0;i<held_count;++i)REQUIRE(w.drop_graph(held[i],err));
      larch3::resident_merger_prepared_publish_report published{};REQUIRE(w.publish_merger_prepared("out",merger,out,published,err));
      history(published.common.merge);CHECK(published.common.merge.snapshot_calls==1);larch3::resident_merger_retire_report retired{};
      REQUIRE(w.retire_merger(merger,retired,err));CHECK(!retired.released.current_bytes);
    }else{const larch3::object_handle input[]{d,b,c,b};const auto reserved=w.reserved_bytes(),current=main.current();larch3::resident_prepared_merge_report r{};
      if(scope==merge_preparation_scope::genomes_only)REQUIRE(w.merge_graphs_prepared("out",input,4,out,r,err));
      else REQUIRE(w.merge_graphs_prepared("out",input,4,scope,out,r,err));
      const auto& m=r.common;CHECK(m.count==4&&m.added==4&&m.published==1&&m.workers_requested==workers&&m.workers_used==1&&
        m.output_nodes==10&&m.output_edges==12&&m.output_mutations==11&&m.output_alleles==11&&r.unique_sources==3&&
        m.snapshot_complete&&m.validated&&!m.merger.current_bytes&&r.source_current_bytes==current&&
        m.reserved_bytes==reserved+o.merge_bytes+o.output_bytes+o.controller_bytes+3*o.merge_preparation_bytes&&
        r.input_to_preparation[0]==0&&r.input_to_preparation[1]==1&&r.input_to_preparation[2]==2&&r.input_to_preparation[3]==1);
      rows(input,4,3,r.input_to_preparation,r.preparations,r.imports,r.batch,r.controller,r.source_current_bytes,r.controller_current_bytes,o,scope,false);
      history(m.merge);CHECK(m.merge.snapshot_calls==1&&!m.merge.add_projection_work.edges);
      if(scope==merge_preparation_scope::structural)CHECK(!m.merge.add_generated_names&&!m.merge.add_rank_sort_calls&&!m.merge.add_clade_edges&&!m.merge.leaf_multiway_calls);
      CHECK(unchanged(*dg,fd)&&unchanged(*bg,fb)&&unchanged(*cg,fc));REQUIRE(w.drop_graph(d,err)&&w.drop_graph(b,err)&&w.drop_graph(c,err));}
    const auto* result=w.graph_view(out,err);REQUIRE(result);CHECK(sm::science(*result,sm::dag(),labels,scratch,err));w.clear();}
  CHECK(!main.current()&&!scratch.current());
}
void integer(const char* key,uint64_t value){printf(" %s=%llu",key,(unsigned long long)value);}
void budget(const char* name,const larch3::resident_merge_budget& b){printf("budget %s",name);integer("limit_bytes",b.limit_bytes);integer("current_bytes",b.current_bytes);
  integer("peak_bytes",b.peak_bytes);integer("scratch_peak_bytes",b.scratch_peak_bytes);integer("allocations",b.allocations);integer("tracked_copy_bytes",b.tracked_copy_bytes);putchar('\n');}
int real(const char* mode,uint32_t workers,const char* dpath,const char* bpath,const char* cpath,const char* output){
  const auto scope=!strcmp(mode,"structural")?merge_preparation_scope::structural:merge_preparation_scope::genomes_only;
  memory_budget main{512*sm::mib},validation_memory{128*sm::mib},writer{128*1024};error err{};larch3::resident_prepared_merge_report r{};native_save_metrics saved{};
  uint64_t load_ns{},transaction_ns{},survivor_ns{},save_ns{},source_nodes{},source_edges{};const auto o=options(storage_backend::chain,workers,true);
  const auto failed=[&](){fprintf(stderr,"structural resident real: %s code=%u offset=%llu\n",err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  if(!access(output,F_OK)){fprintf(stderr,"real output already exists: %s\n",output);return 2;}
  {larch3::workspace w{main,o};larch3::object_handle d{},b{},c{},result{};auto start=clock_ns();
    if(!w.load("dag",dpath,d,err)||!w.load("tree12",bpath,b,err)||!w.load("tree13",cpath,c,err))return failed();load_ns=clock_ns()-start;
    const larch3::object_handle inputs[]{d,b,c,b};for(auto input:inputs){const auto* g=w.graph_view(input,err);if(!g)return failed();source_nodes+=g->nodes.size();source_edges+=g->edges.size();}
    start=clock_ns();const bool merged=scope==merge_preparation_scope::structural?w.merge_graphs_prepared("out",inputs,4,scope,result,r,err):w.merge_graphs_prepared("out",inputs,4,result,r,err);
    transaction_ns=clock_ns()-start;if(!merged)return failed();const auto& m=r.common;
    if(m.count!=4||m.added!=4||m.published!=1||r.unique_sources!=3||r.input_to_preparation[0]!=0||r.input_to_preparation[1]!=1||r.input_to_preparation[2]!=2||r.input_to_preparation[3]!=1||
       m.reserved_bytes!=1312*sm::mib||m.merge.graphs_added!=4||m.merge.source_nodes!=source_nodes||m.merge.source_edges!=source_edges||m.merge.add_calls!=4||m.merge.add_successes!=4||m.merge.add_failures||
       m.merge.duplicate_nodes!=source_nodes-4-(m.output_nodes-1)||m.merge.duplicate_edges!=source_edges-m.output_edges||!m.snapshot_complete||!m.validated||m.workers_used!=1||
       r.batch.succeeded!=3||r.batch.failed||r.batch.cancelled||r.batch.workers_used!=(workers<3?workers:3)||r.controller.current_bytes||m.merger.current_bytes||!m.output.current_bytes||
       r.batch.aggregate_reserved_bytes!=r.source_current_bytes+r.controller_current_bytes+384*sm::mib)
      return fail(err,errc::invalid_graph,0,"real ordered history/admission/report differs"),failed();
    for(unsigned i=0;i<3;++i)if(r.preparations[i].preparation.scope!=scope||r.preparations[i].memory.current_bytes)
      return fail(err,errc::invalid_graph,i,"real preparation scope/retirement differs"),failed();
    for(unsigned i=0;i<4;++i)if(!r.imports[i].attempted||!r.imports[i].added||r.imports[i].structural!=(scope==merge_preparation_scope::structural))
      return fail(err,errc::invalid_graph,i,"real ordered import scope differs"),failed();
    if(scope==merge_preparation_scope::structural&&(m.merge.add_generated_names||m.merge.add_rank_sort_calls||m.merge.add_clade_edges||m.merge.leaf_multiway_calls))
      return fail(err,errc::invalid_graph,0,"real structural import repeated source structure work"),failed();
    if(!w.drop_graph(d,err)||!w.drop_graph(b,err)||!w.drop_graph(c,err))return failed();const auto* g=w.graph_view(result,err);if(!g)return failed();
    start=clock_ns();if(!validate_semantics(*g,{.memory=&validation_memory},err))return failed();survivor_ns=clock_ns()-start;
    // Original compatible real10k recipe from campaigns79/80, not a biological
    // oracle inferred from this new run. Fresh exports must also match bytewise.
    if(g->nodes.size()!=13490||g->edges.size()!=17517||g->mutations.size()!=23417||g->alleles.size()!=23417)
      return fail(err,errc::invalid_graph,0,"real archived compatible-input geometry differs"),failed();
    start=clock_ns();if(!w.save_graph(result,output,writer,err,saved))return failed();save_ns=clock_ns()-start;
    printf("real mode=%s workers=%u preparation_workers_used=%u import_workers_used=%u logical_inputs=4 unique_sources=3\n",mode,workers,r.batch.workers_used,m.workers_used);
    printf("geometry");integer("nodes",g->nodes.size());integer("edges",g->edges.size());integer("mutations",g->mutations.size());integer("alleles",g->alleles.size());integer("samples",g->samples.size());integer("saved_bytes",saved.bytes_written);putchar('\n');
    printf("history");integer("graphs_added",m.merge.graphs_added);integer("source_nodes",source_nodes);integer("source_edges",source_edges);integer("duplicate_nodes",m.merge.duplicate_nodes);integer("duplicate_edges",m.merge.duplicate_edges);putchar('\n');
    printf("phases");integer("load_ns",load_ns);integer("transaction_wrapper_ns",transaction_ns);integer("transaction_report_ns",m.total_ns);integer("preparation_batch_ns",r.batch.total_ns);integer("initialize_ns",m.initialize_ns);
    integer("snapshot_ns",m.merge.snapshot_ns);integer("validation_ns",m.validation_ns);integer("sourcefree_validation_ns",survivor_ns);integer("save_ns",save_ns);putchar('\n');
    printf("layout");integer("caller_report_bytes",sizeof(r));integer("retained_caller_report_bytes",sizeof(larch3::resident_merger_prepared_add_report));integer("preparation_report_bytes",sizeof(merge_preparation_report));integer("import_report_bytes",sizeof(merge_prepared_add_report));integer("reserved_bytes",m.reserved_bytes);
    integer("source_current_bytes",r.source_current_bytes);integer("controller_current_bytes",r.controller_current_bytes);integer("native_batch_reserved_bytes",r.batch.aggregate_reserved_bytes);putchar('\n');
    for(unsigned i=0;i<3;++i){const auto& p=r.preparations[i].preparation;printf("preparation index=%u",i);integer("scope",unsigned(p.scope));integer("source_nodes",p.source_nodes);integer("source_edges",p.source_edges);integer("total_ns",p.total_ns);integer("projection_ns",p.projection_ns);integer("alternative_ns",p.alternative_ns);
      integer("names_ns",p.names_ns);integer("ranks_ns",p.ranks_ns);integer("structure_ns",p.structure_ns);integer("structural_nodes",p.structural_nodes);integer("clade_edges",p.structural_clade_edges);integer("partition_entries",p.structural_partition_entries);integer("genome_payload_bytes",p.payload_bytes);integer("structural_payload_bytes",p.structural_payload_bytes);integer("leaf_branches",p.structural_leaf_branches);integer("leaf_branch_bytes",p.structural_leaf_branch_bytes);integer("leaf_index_bytes",p.structural_leaf_index_bytes);integer("prepared_budget_current_bytes",p.budget_current_bytes);putchar('\n');char name[24]{};snprintf(name,sizeof name,"preparation%u",i);budget(name,r.preparations[i].memory);}
    for(unsigned i=0;i<4;++i){const auto& a=r.imports[i];printf("import index=%u",i);integer("preparation_index",r.input_to_preparation[i]);integer("total_ns",a.total_ns);integer("genome_transfer_ns",a.transfer_ns);integer("structure_ns",a.structure_ns);integer("leaf_transfer_ns",a.leaf_transfer_ns);
      integer("structural_nodes",a.structural_nodes);integer("partition_entries",a.structural_partition_entries);integer("leaf_transfer_roots",a.leaf_transfer_roots);integer("leaf_transfer_source_branches",a.leaf_transfer_source_branches);integer("leaf_transfer_branches",a.leaf_transfer_branches);integer("leaf_transfer_memo_hits",a.leaf_transfer_memo_hits);integer("leaf_transfer_map_bytes",a.leaf_transfer_map_bytes);putchar('\n');}
    budget("controller",r.controller);budget("merge",m.merger);budget("output",m.output);w.clear();}
  if(main.current()||validation_memory.current()||writer.current())return fail(err,errc::invalid_graph,0,"real retired budget CURRENT remains"),failed();
  budget("MAIN",{main.limit(),main.current(),main.peak(),main.scratch_peak(),main.allocation_count(),main.tracked_copy_bytes()});
  budget("sourcefree_validation",{validation_memory.limit(),validation_memory.current(),validation_memory.peak(),validation_memory.scratch_peak(),validation_memory.allocation_count(),validation_memory.tracked_copy_bytes()});
  budget("writer",{writer.limit(),writer.current(),writer.peak(),writer.scratch_peak(),writer.allocation_count(),writer.tracked_copy_bytes()});
  puts("proof sourcefree_semantics=1 archived_geometry=1 fresh_export_compare_required=1 expected_sha256=1e31ec077bc73e540dadf47c58495fc4044aa505d45d45f2a80bd7fb0c09a22f");
  return 0;
}
} // namespace
int main(int argc,char** argv){
  if(argc!=1){if(argc!=8||strcmp(argv[1],"--real")||(strcmp(argv[2],"genomes")&&strcmp(argv[2],"structural"))||(strcmp(argv[3],"1")&&strcmp(argv[3],"4"))||(!strcmp(argv[2],"genomes")&&strcmp(argv[3],"1"))){
      fputs("usage: test_larch3_structural_prepared --real genomes|structural 1|4 DAG TREE12 TREE13 OUTPUT\n",stderr);return 2;}
    return real(argv[2],!strcmp(argv[3],"4")?4:1,argv[4],argv[5],argv[6],argv[7]);}
  char directory[]="/tmp/ogi-resident-structural-XXXXXX";if(!mkdtemp(directory))return 1;char names[3][3][256]{};const char* paths[3][3]{};
  for(unsigned mode=0;mode<3;++mode)for(unsigned i=0;i<3;++i){snprintf(names[mode][i],sizeof names[mode][i],"%s/m%u-s%u.pb",directory,mode,i);paths[mode][i]=names[mode][i];
    memory_budget memory{16*sm::mib},writer{128*1024};graph g{};error err{};const auto model=i==0?sm::dag():i==1?sm::balanced():sm::caterpillar();
    if(!sm::emit(model,g,{.memory=&memory},err,sm::labels(mode),true)||!save_native(g,paths[mode][i],writer,err))return 1;}
  tiny(paths[0],storage_backend::chain,1,sm::labels::letters,false,merge_preparation_scope::genomes_only);
  tiny(paths[0],storage_backend::chain,1,sm::labels::letters,false,merge_preparation_scope::structural);
  tiny(paths[1],storage_backend::cdra,4,sm::labels::binary,false,merge_preparation_scope::structural);
  tiny(paths[0],storage_backend::chain,1,sm::labels::letters,true,merge_preparation_scope::genomes_only);
  tiny(paths[1],storage_backend::cdra,4,sm::labels::binary,true,merge_preparation_scope::structural,true);
  tiny(paths[2],storage_backend::chain,1,sm::labels::anonymous,true,merge_preparation_scope::structural);
  for(auto& group:paths)for(auto path:group)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("resident whole/retained structural scope preserves independent literal science, occurrence history and source-free publication");
  return failures?1:0;
}
