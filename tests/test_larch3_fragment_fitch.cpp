#include "larch3_science_fixture.hpp"
#include "fitch_fixture.hpp"
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool okay,int line){if(!okay){fprintf(stderr,"fragment Fitch assertion failed at %d\n",line);++failures;}}
#define CHECK(value) check(bool(value),__LINE__)
#define REQUIRE(value) do{if(!(value)){check(false,__LINE__);return;}}while(false)
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool equal(larch3::object_handle a,larch3::object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
larch3::object_handle sentinel(unsigned i=0){return {uint32_t(90+i),700+i,nullptr};}
void reset(larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)out[i]=sentinel(i);}
bool untouched(const larch3::object_handle (&out)[4]){for(unsigned i=0;i<4;++i)if(!equal(out[i],sentinel(i)))return false;return true;}
struct charge{uint64_t current{},peak{},allocations{},copies{},scratch{},scratch_peak{};};
charge observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
charge observe(anchored_budget_observation m){return {m.current,m.peak,m.allocations,m.copies,0,m.scratch_peak};}
bool same(charge a,charge b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
bool same_metrics(const graph_metrics& a,const graph_metrics& b){
#define FIELD(f) if(a.f!=b.f)return false
  FIELD(workers_used);FIELD(worker_stack_bytes);FIELD(scan_ns);FIELD(materialize_ns);FIELD(validation_ns);FIELD(genome_ns);FIELD(source_records);
  FIELD(copied_bytes);FIELD(planned_bytes);FIELD(reserved_bytes);FIELD(metadata_bytes);FIELD(virtual_bytes);
#undef FIELD
  return true;
}
struct records{graph_metrics graph_observation{},pool{};genome_metrics genomes{};uint64_t index{};};
records observe(const graph& g){return {g.metrics,g.pool.metrics,g.genome_storage.metrics(),g.genome_storage.index_bytes()};}
bool unchanged(records a,const graph& g){const auto b=observe(g);return same_metrics(a.graph_observation,b.graph_observation)&&same_metrics(a.pool,b.pool)&&a.index==b.index&&
  a.genomes.updates==b.genomes.updates&&a.genomes.unchanged_updates==b.genomes.unchanged_updates&&a.genomes.intern_hits==b.genomes.intern_hits;}
bool kind(const larch3::workspace& w,larch3::object_handle h,larch3::object_kind expected){error err{};larch3::workspace_snapshot s{};if(!w.list_objects(s,err))return false;
  for(size_t i=0;i<s.graph_count;++i)if(equal(s.graphs[i].handle,h))return s.graphs[i].kind==expected;return false;}
load_options load(memory_budget& m,const larch3::workspace_options& o){return {.memory=&m,.storage=o.storage,.workers=1,.max_nodes=o.max_nodes,.max_edges=o.max_edges};}
fitch_options algorithm(const larch3::workspace_options& o){return {o.tile_sites,o.max_active_sites,o.max_node_site_work,o.genome_access,o.emission,o.max_journal_entries};}
bool direct_sample(const char* path,graph& raw,graph& sample,memory_budget& rm,memory_budget& sm,const larch3::workspace_options& o,error& err){
  input_source input{};tree_sampler owner{};sampling_metrics m{};return input.open(path,{},rm,err)&&load_native(input.view(),load(rm,o),raw,err)&&finalize_graph(raw,load(rm,o),err)&&
    owner.initialize(raw,load(rm,o),err)&&owner.sample(1979,12,sample,load(sm,o),m,err)&&owner.verify(sample,load(sm,o),err);
}
bool sources(larch3::workspace& w,const char* path,larch3::object_handle (&h)[5],error& err){
  if(!w.load("source",path,h[0],err)||!w.sample("parent",h[0],1979,12,h[1],err))return false;
  const char* names[]{"reference","inner","leaf"};constexpr uint64_t nodes[]{1,2,9};larch3::resident_extraction_report r{};
  for(unsigned i=0;i<3;++i)if(!w.extract_clade(names[i],h[1],nodes[i],h[i+2],r,err))return false;return true;
}

// Independently traverse raw edges, then solve four conditional costs over
// EVERY reference position. No native active-site discovery/masks/Fitch calls.
struct model{uint64_t nodes{},sites{},score{},ua{},source_score{},source_ua{};int32_t assigned[64][8]{};};
bool dense(const graph& source,model& out){
  out={};out.nodes=source.nodes.size();out.sites=source.reference_sequence.size;if(out.nodes>64||out.sites>8)return false;
  uint64_t order[64]{source.root},parents[64]{},count=1;
  for(uint64_t k=0;k<count;++k)for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==order[k]){if(count==64)return false;const auto child=source.edges[e].child;order[count++]=child;parents[child]=order[k];}
  if(count!=out.nodes)return false;uint64_t costs[64][4]{};uint8_t masks[64]{};
  for(uint64_t p=0;p<out.sites;++p){
    for(uint64_t k=count;k-- >0;){const auto n=order[k];uint64_t minimum=__UINT64_MAX__;uint8_t mask{};
      for(int32_t b=0;b<4;++b){uint64_t cost{};if(source.nodes[n].kind==node_kind::leaf)cost=fitch_test::base(source,n,int32_t(p+1))==b?0:1000000;
        else for(uint64_t e=0;e<source.edges.size();++e)if(source.edges[e].parent==n){uint64_t best=__UINT64_MAX__;const auto child=source.edges[e].child;
          for(int32_t c=0;c<4;++c){const auto v=costs[child][c]+uint64_t(b!=c);if(v<best)best=v;}cost+=best;}
        costs[n][b]=cost;if(cost<minimum){minimum=cost;mask=uint8_t(1u<<b);}else if(cost==minimum)mask|=uint8_t(1u<<b);}
      masks[n]=mask;}
    const auto fixed=fitch_test::base(source,source.root,int32_t(p+1));out.score+=costs[source.root][fixed];
    for(uint64_t k=0;k<count;++k){const auto n=order[k];int32_t b=fixed;if(n!=source.root){b=out.assigned[parents[n]][p];if(!(masks[n]&(1u<<b))){b=0;while(!(masks[n]&(1u<<b)))++b;}}
      out.assigned[n][p]=b;if(n!=source.root&&parents[n]==source.root)out.ua+=uint64_t(b!=fixed);}
    for(uint64_t e=0;e<source.edges.size();++e){const auto& edge=source.edges[e];const auto change=uint64_t(fitch_test::base(source,edge.parent,int32_t(p+1))!=fitch_test::base(source,edge.child,int32_t(p+1)));
      out.source_score+=change;if(edge.parent==source.root)out.source_ua+=change;}
  }return out.score<=out.source_score;
}
bool exact(const graph& source,const graph& output,const model& expected){
  if(!fitch_test::payload(source,output)||output.format!=source.format||source.strings.size()!=output.strings.size())return false;
  for(uint64_t i=0;i<source.strings.size();++i)if(source.strings[i]!=output.strings[i])return false;
  for(uint64_t n=0;n<expected.nodes;++n)for(uint64_t p=0;p<expected.sites;++p)if(fitch_test::base(output,n,int32_t(p+1))!=expected.assigned[n][p])return false;
  uint64_t at{};for(uint64_t e=0;e<output.edges.size();++e){const auto& edge=output.edges[e];if(edge.mutation_begin!=at)return false;uint64_t count{};
    for(uint64_t p=0;p<expected.sites;++p){const auto a=expected.assigned[edge.parent][p],b=expected.assigned[edge.child][p];if(a==b)continue;
      if(count==edge.mutation_count||at==output.mutations.size())return false;const auto& m=output.mutations[at];
      if(m.position!=int32_t(p+1)||m.parent!=a||!m.has_reference||m.reference!=fitch_test::reference(output.strings[output.reference_sequence.offset+p])||
        m.alleles_begin!=at||m.allele_count!=1||m.chromosome.size||output.alleles[at]!=b)return false;++at;++count;}
    if(count!=edge.mutation_count)return false;}
  return at==expected.score&&at==output.mutations.size()&&at==output.alleles.size();
}
bool native(const graph& source,graph& out,memory_budget& output,const larch3::workspace_options& o,error& err){
  memory_budget setup{uint64_t{8}<<20};auto init=load(setup,o);init.root_boundary={&source.genome_storage,source.nodes[source.root].genome};tree_fitch owner{};fitch_metrics m{};
  // Deliberate default point/two-pass scientific control, not tested policy.
  return owner.initialize(source,init,err)&&owner.reassign(out,load(output,o),{},m,err)&&owner.verify(out,load(output,o),{},err);
}
void reported(const larch3::resident_fitch_report& r,size_t count,uint32_t workers){
  CHECK(r.count==count&&r.published==count&&r.batch.submitted==count&&r.batch.succeeded==count&&!r.batch.failed&&!r.batch.cancelled&&r.batch.workers_used==workers);
  CHECK(r.batch.peak_active_job_lifetimes>=1&&r.batch.peak_active_job_lifetimes<=(count<workers?count:workers)&&!r.controller.current_bytes);
  for(size_t i=0;i<count;++i)CHECK(r.jobs[i].status==fitch_job_status::succeeded&&r.jobs[i].problem==errc::none&&r.jobs[i].output.current_bytes>0&&r.jobs[i].output.peak_bytes>=r.jobs[i].output.current_bytes);
}
void forbidden(larch3::workspace& w,memory_budget& main,larch3::object_handle source,const char* path){
  error err{};const auto before=observe(main);const auto reservation=w.reserved_bytes(),count=w.object_count(),loads=w.load_count(),inspections=w.inspection_count();
  larch3::object_handle output=sentinel(),outputs[4]{};reset(outputs);larch3::resident_sample_report sampled{};larch3::resident_merge_report merged{};larch3::resident_extraction_report extracted{};
  CHECK(!w.sample("bad_sample",source,1979,12,output,err)&&equal(output,sentinel()));CHECK(!w.sample_trees("bad_batch",source,1979,12,1,outputs,sampled,err)&&untouched(outputs)&&!sampled.source_prepared);
  CHECK(!w.merge_graphs("bad_merge",&source,1,output,merged,err)&&!merged.added&&equal(output,sentinel()));memory_budget writer{uint64_t{128}<<10};native_save_metrics saved{};
  CHECK(!w.save_graph(source,path,writer,err,saved)&&!writer.allocation_count()&&!saved.bytes_written&&access(path,F_OK)!=0);
  larch3::run_handle run{};CHECK(!w.begin_run("bad_run",source,larch3_test::roots,4,1,1,2718,run,err));larch3::clade_row row{};row.node=99;larch3::clade_page page{};page.examined=99;
  CHECK(!w.inventory(source,{.limit=1},&row,1,page,err)&&row.node==99&&page.examined==99);CHECK(!w.extract_clade("bad_extract",source,1,output,extracted,err)&&!extracted.atlas_prepared&&equal(output,sentinel()));
  larch3::resident_spr_report spr{};CHECK(!w.spr_trees("bad_spr",&source,1,2718,12,1,outputs,spr,err)&&untouched(outputs)&&!spr.jobs[0].initialized);
  CHECK(same(before,observe(main))&&reservation==w.reserved_bytes()&&count==w.object_count()&&loads==w.load_count()&&inspections==w.inspection_count());
}

void science(const char* path,const char* rejected,storage_backend backing,uint32_t workers,bool bulk){
  auto o=larch3_test::options(backing,workers);if(bulk){o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;}
  memory_budget main{uint64_t{64}<<20},rm{uint64_t{32}<<20},sm{uint64_t{32}<<20},am{uint64_t{16}<<20};graph raw{},sample{},fragments[3]{},expected[4]{};error err{};
  memory_budget fragment_memory[3]{memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20}};
  memory_budget expected_memory[4]{memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20},memory_budget{uint64_t{32}<<20}};
  REQUIRE(direct_sample(path,raw,sample,rm,sm,o,err));constexpr uint64_t anchors[]{1,2,9},scores[]{7,5,2},uas[]{1,2,2},boundaries[]{0,3,3};model models[4]{};
  {anchored_source atlas{};REQUIRE(atlas.initialize(sample,1,load(am,o),err));for(unsigned i=0;i<3;++i){anchor_handle anchor{};anchored_extraction_metrics m{};
      REQUIRE(atlas.prepare_anchor(anchors[i],anchor,err)&&atlas.extract(anchor,fragments[i],load(fragment_memory[i],o),m,err));
      REQUIRE(dense(fragments[i],models[i])&&native(fragments[i],expected[i],expected_memory[i],o,err));CHECK(models[i].score==scores[i]&&models[i].ua==uas[i]&&fragments[i].nodes[fragments[i].root].genome.count==boundaries[i]&&exact(fragments[i],expected[i],models[i]));}}
  REQUIRE(dense(sample,models[3])&&native(sample,expected[3],expected_memory[3],o,err));CHECK(models[3].score==7&&models[3].ua==1&&!am.current());
  {larch3::workspace w{main,o};larch3::object_handle h[5]{};REQUIRE(sources(w,path,h,err));for(unsigned i=0;i<3;++i)CHECK(larch3_test::same_graph(*w.graph_view(h[i+2],err),fragments[i]));
    records stamps[5]{};charge private_stamps[3]{};for(unsigned i=0;i<5;++i)stamps[i]=observe(*w.graph_view(h[i],err));for(unsigned i=0;i<3;++i)private_stamps[i]=observe(*w.graph_view(h[i+2],err)->memory);
    const unsigned indices[]{1,3,0,1};larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};
    for(size_t count=1;count<=4;++count){larch3::resident_fitch_request requests[4]{};const char* names[]{"a","b","c","d"};for(size_t i=0;i<count;++i)requests[i]={indices[i]==3?h[1]:h[indices[i]+2],names[i]};reset(outputs);
      const auto reservation=w.reserved_bytes();REQUIRE(w.fitch_trees(requests,count,outputs,report,err));reported(report,count,workers);CHECK(report.initialized_sources==(count<4?count:3)&&report.reserved_bytes==reservation+o.controller_bytes+count*o.output_bytes);
      for(size_t i=0;i<count;++i){const auto index=indices[i];const auto* actual=w.graph_view(outputs[i],err);REQUIRE(actual);CHECK(exact(index==3?sample:fragments[index],*actual,models[index])&&larch3_test::same_graph(*actual,expected[index])&&kind(w,outputs[i],index==3?larch3::object_kind::fitch_tree:larch3::object_kind::anchored_fragment));
        const auto& m=report.jobs[i].reassignment;CHECK(m.score==models[index].score&&m.ua_score==models[index].ua&&m.source_score==models[index].source_score&&m.source_ua_score==models[index].source_ua&&m.dp_passes==(bulk?1:2));}
      for(unsigned i=0;i<5;++i)CHECK(unchanged(stamps[i],*w.graph_view(h[i],err)));for(unsigned i=0;i<3;++i)CHECK(same(private_stamps[i],observe(*w.graph_view(h[i+2],err)->memory)));
      if(count<4)for(size_t i=0;i<count;++i)REQUIRE(w.drop_graph(outputs[i],err));}
    // Actual singleton input, rather than inferring singleton support from a DP.
    larch3::resident_fitch_request leaf{h[4],"single"};larch3::object_handle singleton[4]{};REQUIRE(w.fitch_trees(&leaf,1,singleton,report,err));CHECK(exact(fragments[2],*w.graph_view(singleton[0],err),models[2])&&kind(w,singleton[0],larch3::object_kind::anchored_fragment));REQUIRE(w.drop_graph(singleton[0],err));
    for(auto handle:h)REQUIRE(w.drop_graph(handle,err));for(unsigned i=0;i<4;++i)CHECK(larch3_test::same_graph(*w.graph_view(outputs[i],err),expected[indices[i]]));
    forbidden(w,main,outputs[0],rejected);forbidden(w,main,outputs[2],rejected);
    larch3::resident_fitch_request again[4]{};const char* names[]{"again0","again1","again2","again3"};for(unsigned i=0;i<4;++i)again[i]={outputs[i],names[i]};
    // Request handles are values captured before the caller output array is overwritten.
    const auto old=outputs[0];REQUIRE(w.fitch_trees(again,4,outputs,report,err));reported(report,4,workers);
    for(unsigned i=0;i<4;++i)CHECK(larch3_test::same_graph(*w.graph_view(outputs[i],err),expected[indices[i]])&&kind(w,outputs[i],indices[i]==3?larch3::object_kind::fitch_tree:larch3::object_kind::anchored_fragment));
    REQUIRE(w.drop_graph(old,err));CHECK(!w.graph_view(old,err));forbidden(w,main,outputs[0],rejected);forbidden(w,main,outputs[2],rejected);
    CHECK(w.load_count()==1&&w.inspection_count()==0);w.clear();CHECK(!main.current()&&w.reserved_bytes()==main.limit());
  }
}

bool uniform_source(graph& g,const load_options& options,error& err){
  if(!g.initialize({.nodes=6,.edges=5,.mutations=1,.alleles=1,.strings=6,.samples=3},options,err))return false;
  for(unsigned i=0;i<6;++i)g.strings[i]=uint8_t("AAAxyz"[i]);g.reference_sequence={0,3};for(unsigned i=0;i<3;++i)g.samples[i]={3+i,1};
  constexpr uint64_t parent[]{0,1,1,2,2};for(uint64_t e=0;e<5;++e)g.edges[e]={.source_id=int64_t(19+e),.parent=parent[e],.child=e+1,.clade=e==2||e==4?1u:0u,.weight=e?float(e):-0.0f};
  g.edges[0].mutation_count=1;g.mutations[0]={.position=2,.parent=0,.reference=0,.has_reference=true,.allele_count=1};g.alleles[0]=1;
  for(uint64_t n=3;n<6;++n){g.nodes[n].samples_begin=n-3;g.nodes[n].sample_count=1;}return finalize_graph(g,options,err);
}
void ua_only(const char* path,storage_backend backing,uint32_t workers,bool bulk){
  memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);if(bulk){o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;o.max_journal_entries=0;}
  error err{};{larch3::workspace w{main,o};larch3::object_handle source{},parent{},fragment{};larch3::resident_extraction_report extraction{};
    REQUIRE(w.load("source",path,source,err)&&w.sample("parent",source,1979,12,parent,err)&&w.extract_clade("fragment",parent,2,fragment,extraction,err));const auto* input=w.graph_view(fragment,err);REQUIRE(input);model expected{};
    CHECK(input->nodes.size()==4&&input->edges.size()==3&&!input->mutations.size()&&input->nodes[input->root].genome.count==1&&dense(*input,expected)&&expected.score==0&&expected.ua==0);
    larch3::resident_fitch_request requests[4]{{fragment,"one"},{fragment,"two"},{fragment,"three"},{fragment,"four"}};larch3::object_handle outputs[4]{};larch3::resident_fitch_report report{};const auto history=observe(*input->memory);
    REQUIRE(w.fitch_trees(requests,4,outputs,report,err));reported(report,4,workers);CHECK(report.initialized_sources==1&&same(history,observe(*input->memory)));
    for(unsigned i=0;i<4;++i)CHECK(report.jobs[i].reassignment.active_sites==1&&!report.jobs[i].reassignment.score&&!report.jobs[i].reassignment.source_score&&exact(*input,*w.graph_view(outputs[i],err),expected)&&kind(w,outputs[i],larch3::object_kind::anchored_fragment));
    REQUIRE(w.drop_graph(source,err)&&w.drop_graph(parent,err)&&w.drop_graph(fragment,err));for(unsigned i=0;i<4;++i){const auto* output=w.graph_view(outputs[i],err);REQUIRE(output);CHECK(output->nodes.size()==4&&output->edges.size()==3&&!output->mutations.size());
      for(uint64_t n=0;n<4;++n)for(int32_t p=1;p<=3;++p)CHECK(fitch_test::base(*output,n,p)==(p==2?1:0));}
    larch3::resident_fitch_request again{outputs[0],"again"};larch3::object_handle next[4]{};REQUIRE(w.fitch_trees(&again,1,next,report,err));CHECK(larch3_test::same_graph(*w.graph_view(outputs[0],err),*w.graph_view(next[0],err))&&kind(w,next[0],larch3::object_kind::anchored_fragment));w.clear();
  }CHECK(!main.current());
}

void failed_batch(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.max_node_site_work=30;error err{};
  {larch3::workspace w{main,o};larch3::object_handle h[5]{},out[4]{};REQUIRE(sources(w,path,h,err));larch3::resident_fitch_request requests[4]{{h[3],"a"},{h[4],"b"},{h[2],"c"},{h[3],"d"}};
    const auto owned=main.current(),reservation=w.reserved_bytes();charge stamps[3]{};for(unsigned i=0;i<3;++i)stamps[i]=observe(*w.graph_view(h[i+2],err)->memory);reset(out);larch3::resident_fitch_report report{};
    CHECK(!w.fitch_trees(requests,4,out,report,err)&&untouched(out)&&!report.published&&report.batch.succeeded==3&&report.batch.failed==1&&report.initialized_sources==3&&!report.controller.current_bytes);
    for(unsigned i=0;i<4;++i){CHECK(report.jobs[i].status==(i==2?fitch_job_status::failed:fitch_job_status::succeeded)&&!report.jobs[i].output.current_bytes);larch3::object_handle missing{};CHECK(!w.lookup(requests[i].destination,missing,err));}
    CHECK(main.current()==owned&&w.reserved_bytes()==reservation&&w.object_count()==5);for(unsigned i=0;i<3;++i)CHECK(same(stamps[i],observe(*w.graph_view(h[i+2],err)->memory)));
    requests[2].source=h[3];REQUIRE(w.fitch_trees(requests,4,out,report,err));reported(report,4,workers);for(auto handle:out)CHECK(kind(w,handle,larch3::object_kind::anchored_fragment));w.clear();
  }CHECK(!main.current());
}
void journal_failure(const char* path,const char* uniform_path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);o.genome_access=fitch_genome_access::stream_bulk;o.emission=fitch_emission::transition_journal;o.max_journal_entries=0;error err{};
  {larch3::workspace w{main,o};larch3::object_handle h[5]{},raw{},parent{},zero{},out[4]{};larch3::resident_extraction_report extraction{};
    REQUIRE(sources(w,path,h,err)&&w.load("uniform",uniform_path,raw,err)&&w.sample("uniform_parent",raw,1979,12,parent,err)&&w.extract_clade("zero",parent,2,zero,extraction,err));
    larch3::resident_fitch_request requests[4]{{zero,"a"},{zero,"b"},{h[3],"c"},{zero,"d"}};const auto owned=main.current(),reservation=w.reserved_bytes();larch3::resident_fitch_report report{};reset(out);
    CHECK(!w.fitch_trees(requests,4,out,report,err)&&untouched(out)&&!report.published&&report.batch.succeeded==3&&report.batch.failed==1&&!report.controller.current_bytes);
    for(unsigned i=0;i<4;++i){CHECK(report.jobs[i].status==(i==2?fitch_job_status::failed:fitch_job_status::succeeded)&&!report.jobs[i].output.current_bytes);larch3::object_handle missing{};CHECK(!w.lookup(requests[i].destination,missing,err));}
    CHECK(main.current()==owned&&w.reserved_bytes()==reservation&&w.object_count()==8);requests[2].source=zero;REQUIRE(w.fitch_trees(requests,4,out,report,err));reported(report,4,workers);CHECK(report.initialized_sources==1);w.clear();
  }CHECK(!main.current());
}

void limits_and_preflight(const char* path,storage_backend backing,uint32_t workers){
  // One retained fragment LIMIT plus one new output LIMIT are BOTH admitted.
  for(unsigned variant=0;variant<4;++variant){memory_budget main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);
    o.aggregate_bytes=main.limit()+o.controller_bytes+2*o.output_bytes-uint64_t(variant==1);
    if(variant>=2){o.aggregate_bytes=__UINT64_MAX__;o.controller_bytes+=1;o.output_bytes=(__UINT64_MAX__-main.limit()-o.controller_bytes)/2+uint64_t(variant==3);}error err{};
    {larch3::workspace w{main,o};larch3::object_handle source{},parent{},fragment{};larch3::resident_extraction_report e{};
      REQUIRE(w.load("source",path,source,err)&&w.sample("parent",source,1979,12,parent,err)&&w.extract_clade("fragment",parent,2,fragment,e,err));
      larch3::resident_fitch_request r{fragment,"assigned"};larch3::object_handle out[4]{};reset(out);larch3::resident_fitch_report report{};const auto before=observe(main);const auto reservation=w.reserved_bytes();
      if(variant==1||variant==3){CHECK(!w.fitch_trees(&r,1,out,report,err)&&untouched(out)&&!report.published&&!report.controller.allocations&&same(before,observe(main))&&err.code==(variant==1?errc::resource_limit:errc::overflow));}
      else {REQUIRE(w.fitch_trees(&r,1,out,report,err));CHECK(report.reserved_bytes==o.aggregate_bytes&&kind(w,out[0],larch3::object_kind::anchored_fragment));const auto old=out[0];
        r.destination="next";CHECK(!w.fitch_trees(&r,1,out,report,err)&&!report.published);REQUIRE(w.drop_graph(old,err));CHECK(w.reserved_bytes()==reservation);
        REQUIRE(w.fitch_trees(&r,1,out,report,err));CHECK(out[0].slot==old.slot&&out[0].generation>old.generation&&!w.graph_view(old,err));}
      w.clear();}CHECK(!main.current());}
  memory_budget main{uint64_t{64}<<20},foreign_main{uint64_t{64}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o},foreign{foreign_main,o};larch3::object_handle h[5]{},other[5]{};REQUIRE(sources(w,path,h,err)&&sources(foreign,path,other,err));const auto stale=h[4];REQUIRE(w.drop_graph(stale,err));
    const auto before=observe(main);const auto reservation=w.reserved_bytes();const larch3::object_handle invalid[]{h[0],other[3],stale,{}, {h[3].slot,h[3].generation+1,&w}};
    larch3::object_handle out[4]{};larch3::resident_fitch_report report{};for(auto source:invalid){reset(out);larch3::resident_fitch_request r{source,"bad"};CHECK(!w.fitch_trees(&r,1,out,report,err)&&untouched(out)&&!report.published&&!report.controller.allocations&&same(before,observe(main)));}
    larch3::resident_fitch_request requests[4]{{h[3],"a"},{h[3],"a"},{h[3],"c"},{h[3],"d"}};reset(out);
    CHECK(!w.fitch_trees(nullptr,1,out,report,err)&&untouched(out)&&same(before,observe(main)));CHECK(!w.fitch_trees(requests,0,out,report,err)&&untouched(out)&&same(before,observe(main)));CHECK(!w.fitch_trees(requests,5,out,report,err)&&untouched(out)&&same(before,observe(main)));
    char long_name[65]{};memset(long_name,'x',64);const char* bad_names[]{nullptr,"","bad-name","inner",long_name};
    for(auto name:bad_names){requests[0].destination=name;reset(out);CHECK(!w.fitch_trees(requests,1,out,report,err)&&untouched(out)&&same(before,observe(main)));}requests[0].destination="a";
    reset(out);CHECK(!w.fitch_trees(requests,2,out,report,err)&&untouched(out)&&same(before,observe(main)));CHECK(w.reserved_bytes()==reservation&&w.load_count()==1&&!w.inspection_count());w.clear();foreign.clear();
  }CHECK(!main.current()&&!foreign_main.current());
}

void retained(const char* path,storage_backend backing,uint32_t workers,larch3::run_phase phase){
  memory_budget main{uint64_t{64}<<20},rm{uint64_t{32}<<20},sm{uint64_t{32}<<20},control{uint64_t{64}<<20},result_memory{uint64_t{32}<<20};auto o=larch3_test::options(backing,workers);
  if(phase==larch3::run_phase::failed)o.max_node_site_work=40;error err{};graph raw{},sample{},saved{};REQUIRE(direct_sample(path,raw,sample,rm,sm,o,err));
  {larch3::workspace w{main,o};larch3::object_handle h[5]{},result{};REQUIRE(sources(w,path,h,err));larch3::run_handle run{};REQUIRE(w.begin_run("run",h[1],larch3_test::roots,4,2,1,2718,run,err));
    anchored_retained_session direct{};auto options=larch3_test::session_options(control,o,h[1].generation);options.operation.trials=1;REQUIRE(direct.initialize(sample,options,err));
    if(phase==larch3::run_phase::failed){CHECK(!w.advance(run,err)&&!direct.run_wave(err));}else if(phase!=larch3::run_phase::ready){REQUIRE(w.advance(run,err)&&direct.run_wave(err));
      if(phase==larch3::run_phase::exhausted)REQUIRE(w.advance(run,err)&&direct.run_wave(err));if(phase==larch3::run_phase::finalized)REQUIRE(w.finish("saved",run,result,err)&&direct.snapshot_merged(saved,load(result_memory,o),err));}
    larch3::run_stats state{};REQUIRE(w.inspect(run,state,err));CHECK(state.phase==phase);const auto* active=w.search_view(run,err);REQUIRE(active);charge stamps[14]{};
    stamps[0]=observe(*active->atlas()->memory());stamps[1]=observe(active->metrics().merge_budget);const graph* held[8]{};
    for(unsigned i=0;i<4;++i){held[i]=active->projection(i);held[i+4]=active->output(i);for(unsigned p=0;p<3;++p)stamps[2+i*3+p]=observe(active->graph_budget(i,p));}
    const auto source_history=observe(*w.graph_view(h[3],err)->memory);larch3::resident_fitch_request request{h[3],"assigned"};larch3::resident_fitch_report report{};larch3::object_handle out[4]{};
    REQUIRE(w.fitch_trees(&request,1,out,report,err));CHECK(kind(w,out[0],larch3::object_kind::anchored_fragment)&&same(source_history,observe(*w.graph_view(h[3],err)->memory))&&w.search_view(run,err)==active&&larch3_test::same_session(*active,direct));
    CHECK(same(stamps[0],observe(*active->atlas()->memory()))&&same(stamps[1],observe(active->metrics().merge_budget)));
    for(unsigned i=0;i<4;++i){CHECK(active->projection(i)==held[i]&&active->output(i)==held[i+4]&&larch3_test::same_graph(*held[i],*direct.projection(i))&&larch3_test::same_graph(*held[i+4],*direct.output(i)));
      for(unsigned p=0;p<3;++p)CHECK(same(stamps[2+i*3+p],observe(active->graph_budget(i,p))));}
    CHECK(larch3_test::same_graph(*w.graph_view(h[1],err),sample));if(result.owner)CHECK(larch3_test::same_graph(*w.graph_view(result,err),saved));REQUIRE(w.retire_run(run,err));w.clear();
  }CHECK(!main.current()&&!control.current());
}
void stopped(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20};ogi::stop_source stop{};auto o=larch3_test::options(backing,workers);o.cancellation=stop.get_token();error err{};
  {larch3::workspace w{main,o};larch3::object_handle h[5]{},out[4]{};REQUIRE(sources(w,path,h,err)&&stop.request_stop());const auto owned=main.current(),reservation=w.reserved_bytes();const auto history=observe(*w.graph_view(h[3],err)->memory);
    larch3::resident_fitch_request requests[4]{{h[3],"a"},{h[2],"b"},{h[3],"c"},{h[4],"d"}};larch3::resident_fitch_report report{};reset(out);
    CHECK(!w.fitch_trees(requests,4,out,report,err)&&untouched(out)&&!report.published&&report.batch.cancelled==4&&!report.batch.peak_active_job_lifetimes&&!report.controller.current_bytes);
    for(unsigned i=0;i<4;++i)CHECK(report.jobs[i].status==fitch_job_status::cancelled&&!report.jobs[i].output.current_bytes);
    // Existing synchronous joined cancellation may perform setup allocations.
    CHECK(main.current()==owned&&w.reserved_bytes()==reservation&&same(history,observe(*w.graph_view(h[3],err)->memory))&&w.object_count()==5);w.clear();CHECK(stop.stop_requested());
  }CHECK(!main.current());
}
void commands(const char* path,storage_backend backing,uint32_t workers){
  memory_budget main{uint64_t{64}<<20},arena{uint64_t{16}<<20};auto o=larch3_test::options(backing,workers);error err{};
  {larch3::workspace w{main,o};larch3::object_handle h[5]{};REQUIRE(sources(w,path,h,err));larch3::command_frontend frontend{arena};larch3::dispatch_result result{};
    REQUIRE(frontend.begin(text("fitch(result,inner);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1);
    larch3::object_handle assigned{};REQUIRE(w.lookup("result_0",assigned,err));CHECK(kind(w,assigned,larch3::object_kind::anchored_fragment));const auto old=assigned;REQUIRE(w.drop_graph(assigned,err));
    larch3::resident_fitch_request request{h[3],"result_0"};larch3::object_handle out[4]{};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&request,1,out,report,err));CHECK(out[0].slot==old.slot&&out[0].generation>old.generation&&!w.graph_view(old,err));
    const auto replay=observe(main);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1&&same(replay,observe(main)));
    REQUIRE(frontend.begin(text("fitch(result,inner); drop(inner);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready&&!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands);
    REQUIRE(w.drop_graph(out[0],err));const auto failed=observe(main);CHECK(!frontend.dispatch(w,nullptr,result,err)&&!result.committed_commands&&same(failed,observe(main))&&w.graph_view(h[3],err));
    REQUIRE(frontend.begin(text("fitch(result,inner);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);REQUIRE(frontend.dispatch(w,nullptr,result,err));CHECK(result.committed_commands==1);
    REQUIRE(frontend.begin(text("fitch(written,reference); drop(leaf);"),err));CHECK(frontend.refine(workers,err)==larch3::parse_status::ready);auto* file=fopen("/dev/full","w");REQUIRE(file);CHECK(!setvbuf(file,nullptr,_IONBF,0));
    CHECK(!frontend.dispatch(w,file,result,err)&&result.committed_commands==1&&err.code==errc::io&&w.graph_view(h[4],err));fclose(file);REQUIRE(w.lookup("written_0",assigned,err));CHECK(kind(w,assigned,larch3::object_kind::anchored_fragment));
    REQUIRE(w.drop_graph(assigned,err));const auto failed_output=observe(main);CHECK(!frontend.dispatch(w,nullptr,result,err)&&result.committed_commands==1&&same(failed_output,observe(main))&&!w.lookup("written_0",assigned,err));w.clear();
  }CHECK(!main.current()&&!arena.current());
}
} // namespace
int main(){
  char directory[]="/tmp/ogi-fragment-fitch-XXXXXX";if(!mkdtemp(directory)){perror("mkdtemp");return 1;}char path[512]{},uniform_path[512]{},rejected[512]{};
  snprintf(path,sizeof(path),"%s/choices.pb",directory);snprintf(uniform_path,sizeof(uniform_path),"%s/uniform.pb",directory);snprintf(rejected,sizeof(rejected),"%s/must-not-exist.pb",directory);
  {memory_budget memory{uint64_t{32}<<20};graph rich{},uniform{};error err{};if(!larch3_test::fixture(rich,{.memory=&memory},err)||!uniform_source(uniform,{.memory=&memory},err)||!save_native(rich,path,memory,err)||!save_native(uniform,uniform_path,memory,err)){fprintf(stderr,"fragment Fitch fixture: %s\n",err.message);return 1;}}
  constexpr storage_backend backings[]{storage_backend::chain,storage_backend::cdra};constexpr uint32_t workers[]{1,4};constexpr bool policies[]{false,true};
  constexpr larch3::run_phase phases[]{larch3::run_phase::ready,larch3::run_phase::active,larch3::run_phase::exhausted,larch3::run_phase::failed,larch3::run_phase::finalized};
  for(auto backing:backings)for(auto count:workers){for(auto bulk:policies){science(path,rejected,backing,count,bulk);ua_only(uniform_path,backing,count,bulk);}failed_batch(path,backing,count);journal_failure(path,uniform_path,backing,count);limits_and_preflight(path,backing,count);
    for(auto phase:phases)retained(path,backing,count,phase);stopped(path,backing,count);commands(path,backing,count);}
  CHECK(!unlink(path)&&!unlink(uniform_path)&&!rmdir(directory));if(!failures)printf("fragment-local fixed-UA Fitch exact science/kinds/lifetimes/cleanup tests passed\n");return failures?1:0;
}
