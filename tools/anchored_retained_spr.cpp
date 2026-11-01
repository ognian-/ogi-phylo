#include <ogi_phylo/anchored_retained.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi/io/buffered_fd_sink.hpp>
#include <stdio.h>
#include <sys/resource.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

using namespace ogi_phylo;
namespace {
constexpr size_t count=4;
constexpr uint64_t start_id=12;
struct configuration {
  const char* input{};const char* prefix{};
  uint64_t roots[count]{};bool roots_given{};
  anchored_working_initialization initialization{anchored_working_initialization::borrowed};
  working_fitch_leaf_access leaf_access{working_fitch_leaf_access::point};
  storage_backend storage{storage_backend::chain};genome_mode genomes{genome_mode::shared};
  retained_spr_options operation{};fitch_options algorithm{};uint32_t workers{1};uint64_t generation{1};
  uint64_t source_bytes{uint64_t{2}<<30},controller_bytes{uint64_t{256}<<20};
  uint64_t seed_bytes{uint64_t{128}<<20},working_bytes{uint64_t{128}<<20},score_bytes{uint64_t{128}<<20};
  uint64_t merge_bytes{uint64_t{2}<<30},output_bytes{uint64_t{2}<<30},aggregate_bytes{uint64_t{10}<<30};
  uint64_t source_max_nodes{1000000},source_max_leaves{600000},max_nodes{4096},max_leaves{2048};
};
void usage(FILE* out) {
  fprintf(out,"usage: ogi_phylo_anchored_retained --roots N,N,N,N [options] NATIVE.pb\n"
    "  --initialization owned|borrowed --leaf-access point|stream (default point)\n"
    "  --storage chain|cdra --genomes shared|copied --workers N (1..64)\n"
    "  --trials N (1..64; default8) --spr-seed N (2718) --attempts N (1000) --generation N (1)\n"
    "  --source-bytes N --controller-bytes N --seed-bytes N --working-bytes N --score-bytes N\n"
    "  --merge-bytes N --output-bytes N --aggregate-bytes N\n"
    "  --source-max-nodes N (1000000) --source-max-leaves N (600000)\n"
    "  --max-nodes N (4096) --max-leaves N (2048) --tile-sites N (16)\n"
    "  --max-active-sites N (1000000) --max-node-site-work N (1000000000)\n"
    "  --save-prefix PATH (22 exclusive proof artifacts, only AFTER timers/accounting)\n");
}
bool number(const char* text,uint64_t& out) {
  if(!text||!*text)return false;out=0;
  for(;*text;++text){if(*text<'0'||*text>'9'||out>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;out=out*10+uint64_t(*text-'0');}
  return true;
}
bool roots(const char* text,uint64_t* result) {
  for(size_t i=0;i<count;++i) {
    uint64_t value{};size_t digits{};
    while(*text&&*text!=','){if(*text<'0'||*text>'9'||value>(__UINT64_MAX__-uint64_t(*text-'0'))/10)return false;
      value=value*10+uint64_t(*text++-'0');++digits;}
    if(!digits||!value)return false;result[i]=value;
    if(i+1<count){if(*text++!=',')return false;}else if(*text)return false;
  }
  return true;
}
bool parse(int argc,char** argv,configuration& c) {
  for(int i=1;i<argc;++i) {
    const char* key=argv[i];if(*key!='-'){if(c.input)return false;c.input=key;continue;}
    if(i+1>=argc)return false;const char* value=argv[++i];
    if(!strcmp(key,"--roots")){if(c.roots_given||!roots(value,c.roots))return false;c.roots_given=true;}
    else if(!strcmp(key,"--initialization")) {
      if(!strcmp(value,"owned"))c.initialization=anchored_working_initialization::owned;
      else if(!strcmp(value,"borrowed"))c.initialization=anchored_working_initialization::borrowed;else return false;
    } else if(!strcmp(key,"--leaf-access")) {
      if(!strcmp(value,"point"))c.leaf_access=working_fitch_leaf_access::point;
      else if(!strcmp(value,"stream"))c.leaf_access=working_fitch_leaf_access::stream;else return false;
    } else if(!strcmp(key,"--storage")) {
      if(!strcmp(value,"chain"))c.storage=storage_backend::chain;
      else if(!strcmp(value,"cdra"))c.storage=storage_backend::cdra;else return false;
    } else if(!strcmp(key,"--genomes")) {
      if(!strcmp(value,"shared"))c.genomes=genome_mode::shared;
      else if(!strcmp(value,"copied"))c.genomes=genome_mode::copied;else return false;
    } else if(!strcmp(key,"--save-prefix")){if(c.prefix||!*value)return false;c.prefix=value;}
    else {
      uint64_t n{};if(!number(value,n))return false;
      if(!strcmp(key,"--workers")){if(!n||n>64)return false;c.workers=uint32_t(n);}
      else if(!strcmp(key,"--trials"))c.operation.trials=n;
      else if(!strcmp(key,"--spr-seed"))c.operation.seed=n;
      else if(!strcmp(key,"--attempts"))c.operation.attempts=n;
      else if(!strcmp(key,"--generation"))c.generation=n;
      else if(!strcmp(key,"--source-bytes"))c.source_bytes=n;
      else if(!strcmp(key,"--controller-bytes"))c.controller_bytes=n;
      else if(!strcmp(key,"--seed-bytes"))c.seed_bytes=n;
      else if(!strcmp(key,"--working-bytes"))c.working_bytes=n;
      else if(!strcmp(key,"--score-bytes"))c.score_bytes=n;
      else if(!strcmp(key,"--merge-bytes"))c.merge_bytes=n;
      else if(!strcmp(key,"--output-bytes"))c.output_bytes=n;
      else if(!strcmp(key,"--aggregate-bytes"))c.aggregate_bytes=n;
      else if(!strcmp(key,"--source-max-nodes"))c.source_max_nodes=n;
      else if(!strcmp(key,"--source-max-leaves"))c.source_max_leaves=n;
      else if(!strcmp(key,"--max-nodes"))c.max_nodes=n;
      else if(!strcmp(key,"--max-leaves"))c.max_leaves=n;
      else if(!strcmp(key,"--tile-sites"))c.algorithm.tile_sites=n;
      else if(!strcmp(key,"--max-active-sites"))c.algorithm.max_active_sites=n;
      else if(!strcmp(key,"--max-node-site-work"))c.algorithm.max_node_site_work=n;
      else return false;
    }
  }
  return c.input&&c.roots_given&&c.generation&&c.operation.trials&&c.operation.trials<=64&&c.operation.attempts&&
    c.source_bytes&&c.controller_bytes&&c.seed_bytes&&c.working_bytes&&c.score_bytes&&c.merge_bytes&&c.output_bytes&&c.aggregate_bytes&&
    c.source_max_nodes&&c.source_max_nodes<=1000000&&c.source_max_leaves&&c.source_max_leaves<=600000&&
    c.max_nodes&&c.max_nodes<=4096&&c.max_leaves&&c.max_leaves<=2048&&c.algorithm.tile_sites;
}
void integer(const char* key,uint64_t n){printf("anchored_retained_%s\t%llu\n",key,(unsigned long long)n);}
void seconds(const char* key,uint64_t ns){printf("anchored_retained_%s_seconds\t%.9f\n",key,double(ns)/1e9);}
struct slot {
  memory_budget seed_memory,working_memory,score_memory;
  graph seed{},projection{},output{};working_tree working{};retained_spr_trial trials[64]{};
  slot(uint64_t a,uint64_t b,uint64_t c):seed_memory{a},working_memory{b},score_memory{c}{}
};
struct slot_owner {
  memory_budget& controller;slot* values{};size_t size{};
  ~slot_owner(){if(values){for(size_t i=size;i;i--)values[i-1].~slot();controller.deallocate(values);}}
  bool initialize(const configuration& c,error& err) {
    values=static_cast<slot*>(controller.allocate(sizeof(slot)*count,err));if(!values)return false;
    for(;size<count;++size)::new(static_cast<void*>(values+size))slot{c.seed_bytes,c.working_bytes,c.score_bytes};return true;
  }
};
bool path(buffer<char>& out,const char* prefix,uint64_t id,const char* suffix,error& err) {
  uint64_t size{};if(!checked_add(strlen(prefix),strlen(suffix)+32,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"anchored retained export path overflow");
  if(!out.resize(size_t(size),err))return false;
  snprintf(out.data(),out.size(),"%s.%llu.%s",prefix,(unsigned long long)id,suffix);return true;
}
bool global_path(buffer<char>& out,const char* prefix,const char* suffix,error& err) {
  uint64_t size{};if(!checked_add(strlen(prefix),strlen(suffix)+2,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"anchored retained export path overflow");
  if(!out.resize(size_t(size),err))return false;
  snprintf(out.data(),out.size(),"%s.%s",prefix,suffix);return true;
}
class map_writer {
  int fd_{-1};buffer<uint8_t> data_;ogi::io::buffered_fd_sink sink_{};error& err_;
 public:
  map_writer(memory_budget& memory,error& err):data_{memory,true},err_{err}{}
  ~map_writer(){if(fd_>=0)close(fd_);}
  bool open(const char* name){if(!data_.resize(65536,err_))return false;fd_=::open(name,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);if(fd_<0)return fail(err_,errc::io,0,"cannot exclusively create anchor map");return !sink_.bind(fd_,{data_.data(),data_.size()})||fail(err_,errc::io,0,"anchor map write failed");}
  bool flush(){return !sink_.flush()||fail(err_,errc::io,0,"anchor map write failed");}
  bool byte(uint8_t n){return !sink_.byte(n)||fail(err_,errc::io,0,"anchor map write failed");}
  bool number(uint64_t n){for(unsigned shift=0;shift<64;shift+=8)if(!byte(uint8_t(n>>shift)))return false;return true;}
  bool finish(){if(!flush())return false;const auto fd=fd_;fd_=-1;return !close(fd)||fail(err_,errc::io,0,"anchor map close failed");}
};
bool save_map(const anchored_source& atlas,const anchored_retained_job& job,const char* name,memory_budget& memory,error& err) {
  map_writer out{memory,err};if(!out.open(name))return false;
  const uint8_t magic[]{'O','G','I','A','M','A','P','1'};for(auto c:magic)if(!out.byte(c))return false;
  const auto& a=*job.anchor;const auto& g=*atlas.source();const auto n=a.preorder_end()-a.preorder_begin()+1;
  const uint64_t fields[]{job.id,a.generation(),g.nodes.size(),g.edges.size(),a.source_node(),a.source_parent(),a.source_edge(),a.preorder_begin(),a.preorder_end(),n,n-1};
  for(auto v:fields)if(!out.number(v))return false;if(!out.number(a.source_parent()))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank)if(!out.number(atlas.preorder_node(rank)))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank) {
    const auto& node=g.nodes[atlas.preorder_node(rank)];if(!out.number(g.incoming[node.incoming_begin]))return false;
  }
  return out.finish();
}
bool save_boundary(const anchored_source& atlas,const anchor_handle& anchor,const char* name,error& err) {
  FILE* file=fopen(name,"wx");if(!file)return fail(err,errc::io,0,"cannot exclusively create anchored boundary");
  bool ok=fprintf(file,"position\tbase\n")>=0;const auto b=atlas.boundary(anchor);
  auto cursor=b.storage->begin(b.genome);genome_entry entry{};
  while(ok&&b.storage->next(cursor,entry))ok=fprintf(file,"%d\t%d\n",entry.position,entry.base)>=0;
  if(fclose(file))ok=false;return ok||fail(err,errc::io,0,"cannot write anchored boundary");
}
bool export_results(const configuration& c,const anchored_source& atlas,const slot_owner& slots,
                    const anchored_retained_job* jobs,const graph& merged,memory_budget& controller,error& err) {
  if(!c.prefix)return true;buffer<char> name{controller,true};
  for(size_t i=0;i<count;++i) {
    const auto& s=slots.values[i];const auto& job=jobs[i];const auto boundary=atlas.boundary(*job.anchor);
    if(!path(name,c.prefix,job.id,"working.pb",err)||!save_native_with_external_boundary(s.projection,boundary,name.data(),controller,err)||
       !path(name,c.prefix,job.id,"fitch.pb",err)||!save_native_with_external_boundary(s.output,boundary,name.data(),controller,err)||
       !path(name,c.prefix,job.id,"anchor.map",err)||!save_map(atlas,job,name.data(),controller,err)||
       !path(name,c.prefix,job.id,"boundary.tsv",err)||!save_boundary(atlas,*job.anchor,name.data(),err))return false;
    // Initial materialization is proof-only and never occurs in timed work.
    memory_budget proof_memory{c.seed_bytes};graph initial{};anchored_extraction_metrics metrics{};
    load_options proof{.memory=&proof_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4};
    if(!atlas.extract(*job.anchor,initial,proof,metrics,err)||!atlas.verify(*job.anchor,initial,proof,err)||
       !path(name,c.prefix,job.id,"initial.pb",err)||!save_native_with_external_boundary(initial,boundary,name.data(),controller,err))return false;
  }
  if(!global_path(name,c.prefix,"merged.pb",err)||!save_native(merged,name.data(),controller,err)||
     !global_path(name,c.prefix,"trials.tsv",err))return false;
  FILE* file=fopen(name.data(),"wx");if(!file)return fail(err,errc::io,0,"cannot exclusively create anchored retained transcript");
  bool ok=fprintf(file,"id\ttrial\tstate_before\tstate_after\tattempts\tinvalid_proposals\tincumbent_score\tincumbent_ua_score\tcandidate_score\tcandidate_ua_score\taccepted\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\tremoved_count\tnew_count\tremoved_edge_0\tremoved_edge_1\tremoved_edge_2\tremoved_edge_3\tnew_edge_0\tnew_edge_1\tnew_edge_2\tnew_edge_3\tnode_slots\tedge_slots\tcandidate_nodes\tcandidate_edges\tretained_nodes\tretained_edges\n")>=0;
  for(size_t i=0;i<count&&ok;++i)for(uint64_t k=0;k<jobs[i].search.completed_trials&&ok;++k) {
    const auto& t=jobs[i].trials[k];const auto& m=t.move;
    const uint64_t values[]{jobs[i].id,k+1,t.state_before,t.state_after,t.attempts,t.invalid_proposals,
      t.incumbent_score,t.incumbent_ua_score,t.candidate_score,t.candidate_ua_score,uint64_t(t.accepted),
      m.src,m.dst,m.old_parent,m.old_destination_parent,m.new_parent,m.bridge_child,uint64_t(m.suppressed),
      m.removed_count,m.new_count,m.removed_edges[0],m.removed_edges[1],m.removed_edges[2],m.removed_edges[3],
      m.new_edges[0],m.new_edges[1],m.new_edges[2],m.new_edges[3],t.node_slots,t.edge_slots,t.candidate_nodes,t.candidate_edges,t.retained_nodes,t.retained_edges};
    for(size_t q=0;q<sizeof(values)/sizeof(values[0])&&ok;++q)ok=fprintf(file,q?"\t%llu":"%llu",(unsigned long long)values[q])>=0;
    if(ok)ok=fputc('\n',file)!=EOF;
  }
  if(fclose(file))ok=false;return ok||fail(err,errc::io,0,"cannot write anchored retained transcript");
}
struct job_printer {
  char prefix[128]{};
  void integer(const char* key,uint64_t n) const {printf("%s%s\t%llu\n",prefix,key,(unsigned long long)n);}
  void seconds(const char* key,uint64_t ns) const {printf("%s%s_seconds\t%.9f\n",prefix,key,double(ns)/1e9);}
  void query(const retained_spr_query& q,retained_spr_mode mode) const {
    integer("score",q.score);integer("ua_score",q.ua_score);
    integer("allocation_delta",q.allocation_delta);integer("tracked_copy_delta_bytes",q.copy_delta);
#define QUERY(name) integer(#name,mode==retained_spr_mode::direct?q.direct.name:q.reassignment.name)
    QUERY(nodes);QUERY(edges);QUERY(leaves);QUERY(active_sites);QUERY(tiles);QUERY(dp_passes);
    QUERY(node_site_cells);QUERY(edge_site_cells);QUERY(leaf_lookups);QUERY(workspace_bytes);
#undef QUERY
#define LEAF(name) integer(#name,q.direct.name)
    LEAF(leaf_point_lookups);LEAF(leaf_cursor_initializations);LEAF(leaf_cursor_advances);LEAF(leaf_cursor_entries);
    LEAF(leaf_cursor_record_bytes);LEAF(leaf_cursor_capacity);LEAF(leaf_cursor_workspace_bytes);
#undef LEAF
#define GENOME(name) integer("genome_" #name,q.direct.genome.name);integer("leaf_projection_genome_" #name,q.direct.leaf_projection_genome.name)
    GENOME(branch_visits);GENOME(leaf_visits);GENOME(shared_subtrees_skipped);GENOME(shared_entries_skipped);
#undef GENOME
    seconds("snapshot",q.snapshot_ns);seconds("verification",q.verification_ns);seconds("initialize",q.initialize_ns);
    seconds("score",q.score_ns);seconds("total",q.total_ns);seconds("topology",q.direct.topology_ns);
    seconds("discovery",mode==retained_spr_mode::direct?q.direct.discovery_ns:q.reassignment.discovery_ns);
    seconds("direct_dp",q.direct.score_ns);
    seconds("leaf_projection",q.direct.leaf_projection_ns);seconds("internal_dp",q.direct.internal_dp_ns);
#define VERIFY(name) integer("verification_" #name,q.validation.name)
    VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);
    VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
#define GEOMETRY(name) integer(#name,q.name)
    GEOMETRY(projection_planned_bytes);GEOMETRY(projection_reserved_bytes);GEOMETRY(projection_index_bytes);GEOMETRY(projection_virtual_bytes);
    GEOMETRY(output_planned_bytes);GEOMETRY(output_reserved_bytes);GEOMETRY(output_index_bytes);GEOMETRY(output_virtual_bytes);
#undef GEOMETRY
  }
};

int run(const configuration& c) {
  error err{};auto failed=[&]{fprintf(stderr,"ogi_phylo_anchored_retained_spr: %s (code %u, offset %llu)\n",
    err.message,unsigned(err.code),(unsigned long long)err.offset);return 1;};
  uint64_t per_slot{},private_reserve{},reserve{};
  if(!checked_add(c.seed_bytes,c.working_bytes,per_slot)||!checked_add(per_slot,c.score_bytes,per_slot)||
     !checked_mul(count,per_slot,private_reserve)||!checked_add(c.source_bytes,c.controller_bytes,reserve)||
     !checked_add(reserve,private_reserve,reserve)||!checked_add(reserve,c.merge_bytes,reserve)||!checked_add(reserve,c.output_bytes,reserve)) {
    fail(err,errc::overflow,0,"anchored retained complete quota overflow");return failed();
  }
  if(reserve>c.aggregate_bytes){fail(err,errc::resource_limit,0,"anchored retained complete quota exceeded");return failed();}
  memory_budget source_memory{c.source_bytes},controller{c.controller_bytes},merge_memory{c.merge_bytes},output_memory{c.output_bytes};
  const auto started=clock_ns();input_source input{};graph source{};
  load_options source_options{.memory=&source_memory,.storage=c.storage,.genomes=c.genomes,
    .workers=1,.max_nodes=c.source_max_nodes,.max_edges=c.source_max_nodes*4};
  if(!input.open(c.input,{},source_memory,err)||!load_native(input.view(),source_options,source,err)||
     !finalize_graph(source,source_options,err))return failed();
  const auto loaded=clock_ns();uint64_t source_leaves{};
  for(uint64_t n=0;n<source.nodes.size();++n)source_leaves+=source.nodes[n].kind==node_kind::leaf;
  if(source_leaves>c.source_max_leaves){fail(err,errc::resource_limit,0,"anchored retained source leaf cap exceeded");return failed();}
  anchored_source atlas{};load_options atlas_options=source_options;atlas_options.memory=&controller;
  if(!atlas.initialize(source,c.generation,atlas_options,err))return failed();const auto source_prepared=clock_ns();
  merge_dag merged{};load_options merge_options{.memory=&merge_memory,.storage=c.storage,.genomes=c.genomes};
  if(!merged.initialize(merge_options,err)||!merged.bind_source(atlas,err))return failed();
  anchor_handle anchors[count]{};
  for(size_t i=0;i<count;++i) {
    if(!merged.prepare_anchor(c.roots[i],anchors[i],err))return failed();
    const auto n=atlas.subtree_nodes(c.roots[i])+1,l=atlas.subtree_leaves(c.roots[i]);
    if(n>c.max_nodes||l>c.max_leaves){fail(err,errc::resource_limit,c.roots[i],"anchored retained clade cap exceeded");return failed();}
  }
  const auto bound=clock_ns();slot_owner slots{controller};
  buffer<anchored_retained_job> jobs{controller};if(!slots.initialize(c,err)||!jobs.resize(count,err))return failed();
  sampling_batch_options options{.memory=&controller,.workers=c.workers,.aggregate_owned_bytes=c.aggregate_bytes};
  sampling_executor executor{};if(!executor.initialize(count,options,err))return failed();
  const auto prepared=clock_ns();
  for(size_t i=0;i<count;++i) {
    auto& s=slots.values[i];jobs[i]={.id=start_id+i,.anchor=anchors+i,.initialization=c.initialization,
      .seed=&s.seed,.working=&s.working,.projection=&s.projection,.output=&s.output,
      .seed_options={.memory=&s.seed_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4},
      .working_options={.memory=&s.working_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4},
      .score_options={.memory=&s.score_memory,.storage=c.storage,.genomes=c.genomes,.max_nodes=c.max_nodes,.max_edges=c.max_nodes*4},
      .algorithm=c.algorithm,.operation=c.operation,.leaf_access=c.leaf_access,.trials=s.trials,.trial_capacity=64};
  }
  sampling_spr_batch_metrics batch{};
  if(!executor.run_anchored_retained(jobs.data(),count,batch,err)) {
    for(size_t i=0;i<count;++i)printf("anchored_retained_job_failure\t%llu\t%u\t%u\t%llu\n",
      (unsigned long long)jobs[i].id,unsigned(jobs[i].status),unsigned(jobs[i].problem.code),(unsigned long long)jobs[i].search.completed_trials);
    return failed();
  }
  const auto local_done=clock_ns();
  for(size_t i=0;i<count;++i)if(!merged.add_anchored(anchors[i],slots.values[i].output,err))return failed();
  const auto merged_at=clock_ns();graph output{};
  load_options output_options{.memory=&output_memory,.storage=c.storage,.genomes=c.genomes,
    .max_nodes=c.source_max_nodes*4,.max_edges=c.source_max_nodes*16};
  if(!merged.snapshot(output,output_options,err))return failed();const auto snapshot_at=clock_ns();
  if(!validate_semantics(output,output_options,err))return failed();const auto validated=clock_ns();
  sampling_consumer_metrics consumer{};if(!consume_graph(output,consumer,err))return failed();const auto completed=clock_ns();
  struct rusage resource{};const bool have_resource=!getrusage(RUSAGE_SELF,&resource);
  printf("anchored_retained_initialization\t%s\nanchored_retained_leaf_access\t%s\nanchored_retained_storage\t%s\nanchored_retained_genomes\t%s\n",
    c.initialization==anchored_working_initialization::owned?"owned":"borrowed",c.leaf_access==working_fitch_leaf_access::point?"point":"stream",
    c.storage==storage_backend::chain?"chain":"cdra",c.genomes==genome_mode::shared?"shared":"copied");
  printf("anchored_retained_mode\tdirect\nanchored_retained_publication_policy\tall-chosen-experiment\n");
  integer("workers_requested",c.workers);integer("workers_used",batch.workers_used);integer("samples",count);integer("sample_start",start_id);
  integer("trials_per_sample",c.operation.trials);integer("spr_seed",c.operation.seed);integer("attempts",c.operation.attempts);
  integer("warmup_moves",0);integer("source_nodes",source.nodes.size());integer("source_edges",source.edges.size());integer("source_leaves",source_leaves);
  integer("source_encoded_bytes",input.metrics().source_bytes);integer("source_decoded_bytes",input.metrics().decoded_bytes);
  integer("source_preparations",1);integer("executor_preparations",1);integer("decoder_workers",1);integer("generation",atlas.generation());
  integer("source_max_nodes",c.source_max_nodes);integer("source_max_leaves",c.source_max_leaves);integer("max_nodes",c.max_nodes);integer("max_leaves",c.max_leaves);
  integer("tile_sites",c.algorithm.tile_sites);integer("max_active_sites",c.algorithm.max_active_sites);integer("max_node_site_work",c.algorithm.max_node_site_work);
  integer("aggregate_limit_bytes",c.aggregate_bytes);integer("aggregate_reserved_bytes",reserve);
  integer("batch_submitted",batch.submitted);integer("batch_succeeded",batch.succeeded);integer("batch_failed",batch.failed);integer("batch_cancelled",batch.cancelled);
  const auto runtime=executor.metrics();integer("queue_bytes",runtime.queue_bytes);integer("worker_stack_bytes",runtime.stack_bytes);
  integer("frame_bytes",runtime.frame_bytes);integer("scope_bytes",runtime.scope_bytes);integer("runtime_control_bytes",runtime.control_bytes);integer("runtime_virtual_bytes",runtime.virtual_bytes);
  integer("atlas_index_bytes",atlas.metrics().index_bytes);integer("batch_aggregate_reserved_bytes",batch.aggregate_reserved_bytes);
  uint64_t live{},peak{},scratch_peak{},allocations{},copies{};
  auto budget=[&](const char* prefix,const memory_budget& m) {
    live+=m.current();peak+=m.peak();scratch_peak+=m.scratch_peak();allocations+=m.allocation_count();copies+=m.tracked_copy_bytes();
    char key[192]{};auto field=[&](const char* name,uint64_t n){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,n);};
    field("limit_bytes",m.limit());field("owned_live_bytes",m.current());field("owned_peak_bytes",m.peak());field("scratch_peak_bytes",m.scratch_peak());
    field("allocation_count",m.allocation_count());field("tracked_copy_bytes",m.tracked_copy_bytes());
  };
  budget("source_budget",source_memory);budget("controller_budget",controller);budget("merge_budget",merge_memory);budget("output_budget",output_memory);
  uint64_t accepted{},ties{},worse{},queries{},attempts{},invalid{},score{},ua{},original{},original_ua{};
  uint64_t initialization_work{},extraction_work{},observation_work{},trajectory_work{},publication_work{},query_work{},proposal_work{},decision_work{};
  uint64_t working_planned{},working_reserved{},working_metadata{},working_index{},working_virtual{};
  uint64_t seed_planned{},seed_reserved{},seed_metadata{},seed_index{},seed_virtual{};
  uint64_t projection_planned{},projection_reserved{},projection_metadata{},projection_index{},projection_virtual{};
  uint64_t publication_planned{},publication_reserved{},publication_metadata{},publication_index{},publication_virtual{};
  for(size_t i=0;i<count;++i) {
    const auto& a=jobs[i];const auto& j=a.search;const auto& s=slots.values[i];const auto& f=a.publication;const auto& anchor=anchors[i];
    char prefix[128]{};snprintf(prefix,sizeof(prefix),"job_%llu_seed_budget",(unsigned long long)a.id);budget(prefix,s.seed_memory);
    snprintf(prefix,sizeof(prefix),"job_%llu_working_budget",(unsigned long long)a.id);budget(prefix,s.working_memory);
    snprintf(prefix,sizeof(prefix),"job_%llu_score_budget",(unsigned long long)a.id);budget(prefix,s.score_memory);
    job_printer p{};snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_",(unsigned long long)a.id);
    printf("%sstatus\tsucceeded\n",p.prefix);p.integer("original_score",a.original_score);p.integer("original_ua_score",a.original_ua_score);
    p.integer("anchor_generation",anchor.generation());p.integer("anchor_source_node",anchor.source_node());p.integer("anchor_source_parent",anchor.source_parent());
    p.integer("anchor_source_edge",anchor.source_edge());p.integer("anchor_preorder_begin",anchor.preorder_begin());p.integer("anchor_preorder_end",anchor.preorder_end());
    p.integer("generation",anchor.generation());p.integer("source_node",anchor.source_node());p.integer("source_parent",anchor.source_parent());
    p.integer("source_edge",anchor.source_edge());p.integer("preorder_begin",anchor.preorder_begin());p.integer("preorder_end",anchor.preorder_end());
    p.integer("initial_score",j.initial.score);p.integer("initial_ua_score",j.initial.ua_score);p.integer("final_score",j.final_score);p.integer("final_ua_score",j.final_ua_score);
    p.integer("completed_trials",j.completed_trials);p.integer("accepted",j.accepted);p.integer("ties",j.ties);p.integer("worse",j.worse);p.integer("query_count",j.query_count);
    p.integer("initial_rng_state",j.initial_rng_state);p.integer("final_rng_state",j.final_rng_state);p.integer("initial_node_slots",j.initial_node_slots);p.integer("initial_edge_slots",j.initial_edge_slots);
    p.integer("node_slots",s.working.node_slots());p.integer("edge_slots",s.working.edge_slots());p.integer("retained_nodes",s.working.live_node_count());p.integer("retained_edges",s.working.live_edge_count());
    p.integer("allocation_delta",j.allocation_delta);p.integer("tracked_copy_delta_bytes",j.copy_delta);p.integer("trial_pending",s.working.trial_pending());
    p.seconds("initial_score",j.initial_score_ns);p.seconds("trials",j.trials_ns);p.seconds("validation",j.validation_ns);p.seconds("total",a.total_ns);
    p.seconds("initialization",a.initialization_ns);p.seconds("extraction",a.extraction_ns);p.seconds("baseline_observation",a.original_score_ns);
    p.seconds("trajectory",a.trajectory_ns);p.seconds("publication",a.publication_ns);
    const auto& wm=s.working.metrics;
#define WORKING(name) p.integer("working_" #name,wm.name)
    WORKING(attempted);WORKING(accepted);WORKING(rejected);WORKING(budget_failures);WORKING(exhausted);
    WORKING(initial_nodes);WORKING(initial_edges);WORKING(live_nodes);WORKING(live_edges);WORKING(node_slots);WORKING(edge_slots);
    WORKING(planned_additional_node_slots);WORKING(inventory_growths);WORKING(inventory_copied_bytes);
    WORKING(planned_bytes);WORKING(reserved_bytes);WORKING(metadata_bytes);WORKING(working_index_bytes);WORKING(virtual_bytes);
    WORKING(trial_started);WORKING(trial_committed);WORKING(trial_rolled_back);WORKING(snapshot_calls);WORKING(snapshot_failures);
#undef WORKING
    p.seconds("working_trial_begin",wm.trial_begin_ns);p.seconds("working_trial_commit",wm.trial_commit_ns);p.seconds("working_trial_rollback",wm.trial_rollback_ns);
    snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_initial_query_",(unsigned long long)a.id);p.query(j.initial,retained_spr_mode::direct);query_work+=j.initial.total_ns;
    for(uint64_t k=0;k<j.completed_trials;++k) {
      const auto& t=j.trials[k];const auto& m=t.move;
      snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_trial_%llu_",(unsigned long long)a.id,(unsigned long long)(k+1));
#define TRIAL(name) p.integer(#name,t.name)
      TRIAL(state_before);TRIAL(state_after);TRIAL(attempts);TRIAL(invalid_proposals);TRIAL(incumbent_score);TRIAL(incumbent_ua_score);
      TRIAL(candidate_score);TRIAL(candidate_ua_score);TRIAL(accepted);TRIAL(node_slots);TRIAL(edge_slots);
      TRIAL(candidate_nodes);TRIAL(candidate_edges);TRIAL(retained_nodes);TRIAL(retained_edges);
#undef TRIAL
#define MOVE(name) p.integer(#name,m.name)
      MOVE(src);MOVE(dst);MOVE(old_parent);MOVE(old_destination_parent);MOVE(new_parent);MOVE(bridge_child);MOVE(suppressed);MOVE(removed_count);MOVE(new_count);
#undef MOVE
      char key[40]{};for(unsigned q=0;q<4;++q){snprintf(key,sizeof(key),"removed_edge_%u",q);p.integer(key,m.removed_edges[q]);snprintf(key,sizeof(key),"new_edge_%u",q);p.integer(key,m.new_edges[q]);}
      p.seconds("proposal",t.proposal_ns);p.seconds("decision",t.decision_ns);
      snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_trial_%llu_query_",(unsigned long long)a.id,(unsigned long long)(k+1));p.query(t.query,retained_spr_mode::direct);
      attempts+=t.attempts;invalid+=t.invalid_proposals;query_work+=t.query.total_ns;proposal_work+=t.proposal_ns;decision_work+=t.decision_ns;
    }
    snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_publication_",(unsigned long long)a.id);
    p.integer("score",f.score);p.integer("ua_score",f.ua_score);p.integer("mutations",f.reassignment.mutations);p.integer("alleles",f.reassignment.alleles);
    p.integer("active_sites",f.reassignment.active_sites);p.integer("node_site_cells",f.reassignment.node_site_cells);p.integer("edge_site_cells",f.reassignment.edge_site_cells);
    p.integer("dp_passes",f.reassignment.dp_passes);p.integer("allocation_delta",f.allocation_delta);p.integer("tracked_copy_delta_bytes",f.copy_delta);
#define VERIFY(name) p.integer("verification_" #name,f.validation.name)
    VERIFY(nodes);VERIFY(edges);VERIFY(leaves);VERIFY(active_sites);VERIFY(score);VERIFY(ua_score);VERIFY(tiles);VERIFY(node_site_cells);VERIFY(edge_site_cells);VERIFY(workspace_bytes);
#undef VERIFY
    p.seconds("snapshot",f.snapshot_ns);p.seconds("verification",f.verification_ns);p.seconds("initialize",f.initialize_ns);p.seconds("score",f.score_ns);p.seconds("total",f.total_ns);
    snprintf(p.prefix,sizeof(p.prefix),"sample_%llu_compact_",(unsigned long long)a.id);
#define COMPACT(name) p.integer(#name,f.compact.name)
    COMPACT(nodes);COMPACT(edges);COMPACT(mutations);COMPACT(strings);COMPACT(samples);COMPACT(annotations);COMPACT(remap_bytes);COMPACT(payload_copied_bytes);COMPACT(count_edges);COMPACT(write_edges);
#undef COMPACT
#define COMPACT_TIME(name) p.seconds(#name,f.compact.name##_ns)
    COMPACT_TIME(plan);COMPACT_TIME(count);COMPACT_TIME(emit);COMPACT_TIME(write);COMPACT_TIME(finalize);COMPACT_TIME(total);
#undef COMPACT_TIME
#define COMPACT_WORK(name) p.integer("count_work_" #name,f.compact.count_work.name);p.integer("write_work_" #name,f.compact.write_work.name)
    COMPACT_WORK(branch_visits);COMPACT_WORK(leaf_visits);COMPACT_WORK(shared_subtrees_skipped);COMPACT_WORK(shared_entries_skipped);
#undef COMPACT_WORK
    accepted+=j.accepted;ties+=j.ties;worse+=j.worse;queries+=j.query_count;score+=j.final_score;ua+=j.final_ua_score;original+=a.original_score;original_ua+=a.original_ua_score;
    initialization_work+=a.initialization_ns;extraction_work+=a.extraction_ns;observation_work+=a.original_score_ns;trajectory_work+=a.trajectory_ns;publication_work+=a.publication_ns;
    working_planned+=wm.planned_bytes;working_reserved+=wm.reserved_bytes;working_metadata+=wm.metadata_bytes;working_index+=wm.working_index_bytes;working_virtual+=wm.virtual_bytes;
#define ACCUMULATE(prefix,graph) prefix##_planned+=(graph).metrics.planned_bytes;prefix##_reserved+=(graph).metrics.reserved_bytes;prefix##_metadata+=(graph).metrics.metadata_bytes;prefix##_index+=(graph).genome_storage.index_bytes();prefix##_virtual+=(graph).metrics.virtual_bytes
    ACCUMULATE(seed,s.seed);ACCUMULATE(projection,s.projection);ACCUMULATE(publication,s.output);
#undef ACCUMULATE
  }
  integer("accepted",accepted);integer("ties",ties);integer("worse",worse);integer("query_count",queries);integer("valid_trials",accepted+ties+worse);
  integer("proposal_attempts",attempts);integer("invalid_proposals",invalid);integer("score",score);integer("ua_score",ua);integer("original_score",original);integer("original_ua_score",original_ua);
  integer("owned_live_bytes",live);integer("owned_peak_upper_bound_bytes",peak);integer("scratch_peak_upper_bound_bytes",scratch_peak);integer("allocation_count",allocations);integer("tracked_copy_bytes",copies);
#define GEOMETRY(prefix) integer(#prefix "_planned_bytes",prefix##_planned);integer(#prefix "_reserved_bytes",prefix##_reserved);integer(#prefix "_metadata_bytes",prefix##_metadata);integer(#prefix "_index_bytes",prefix##_index);integer(#prefix "_virtual_bytes",prefix##_virtual)
  GEOMETRY(working);GEOMETRY(seed);GEOMETRY(projection);GEOMETRY(publication);
#undef GEOMETRY
  auto graph_geometry=[&](const char* prefix,const graph& g) {
    char key[96]{};auto field=[&](const char* name,uint64_t n){snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,n);};
    field("planned_bytes",g.metrics.planned_bytes);field("reserved_bytes",g.metrics.reserved_bytes);field("metadata_bytes",g.metrics.metadata_bytes);field("index_bytes",g.genome_storage.index_bytes());field("virtual_bytes",g.metrics.virtual_bytes);
  };
  graph_geometry("source",source);graph_geometry("output",output);
  integer("merge_planned_bytes",merged.metrics.planned_bytes);integer("merge_reserved_bytes",merged.metrics.reserved_bytes);integer("merge_metadata_bytes",merged.metrics.metadata_bytes);
  integer("merge_index_bytes",merged.metrics.index_bytes);integer("merge_virtual_bytes",merged.metrics.virtual_bytes);
#define MERGE(name) integer("merge_" #name,merged.metrics.name)
  MERGE(graphs_added);MERGE(source_nodes);MERGE(source_edges);MERGE(duplicate_nodes);MERGE(duplicate_edges);MERGE(anchored_calls);MERGE(anchored_successes);MERGE(anchored_failures);
  MERGE(anchored_local_nodes);MERGE(anchored_local_edges);MERGE(anchored_outside_node_scans);MERGE(anchored_outside_edge_scans);MERGE(anchored_outside_nodes);MERGE(anchored_outside_edges);
#undef MERGE
#define CONSUMER(name) integer("consumer_" #name,consumer.name)
  CONSUMER(nodes);CONSUMER(edges);CONSUMER(leaves);CONSUMER(samples);CONSUMER(annotations);CONSUMER(mutations);CONSUMER(alleles);CONSUMER(text_bytes);CONSUMER(genome_entries);CONSUMER(signature);
#undef CONSUMER
  seconds("source_load",loaded-started);seconds("source_prepare",source_prepared-loaded);seconds("merge_bind",bound-source_prepared);seconds("runtime_prepare",prepared-bound);
  seconds("local_batch",local_done-prepared);seconds("merge",merged_at-local_done);seconds("snapshot",snapshot_at-merged_at);seconds("validation",validated-snapshot_at);seconds("consumer",completed-validated);seconds("total",completed-started);
  seconds("initialization_work",initialization_work);seconds("extraction_work",extraction_work);seconds("baseline_observation_work",observation_work);seconds("trajectory_work",trajectory_work);seconds("publication_work",publication_work);
  seconds("query_work",query_work);seconds("proposal_work",proposal_work);seconds("decision_work",decision_work);
  if(have_resource) {
    integer("peak_rss_kib",uint64_t(resource.ru_maxrss));integer("minor_faults",uint64_t(resource.ru_minflt));integer("major_faults",uint64_t(resource.ru_majflt));
    integer("voluntary_context_switches",uint64_t(resource.ru_nvcsw));integer("involuntary_context_switches",uint64_t(resource.ru_nivcsw));
    seconds("user",uint64_t(resource.ru_utime.tv_sec)*1000000000+uint64_t(resource.ru_utime.tv_usec)*1000);
    seconds("system",uint64_t(resource.ru_stime.tv_sec)*1000000000+uint64_t(resource.ru_stime.tv_usec)*1000);
  }
  if(!export_results(c,atlas,slots,jobs.data(),output,controller,err))return failed();return 0;
}
}
int main(int argc,char** argv){configuration c{};if(!parse(argc,argv,c)){usage(stderr);return 2;}return run(c);}

