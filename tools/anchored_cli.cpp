#include "anchored_cli.hpp"
#include "scored_spr_cli.hpp"
#include "ingestion_metrics.hpp"
#include "snapshot_metrics.hpp"
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/resource.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
uint64_t add(uint64_t a,uint64_t b) { return b>__UINT64_MAX__-a?__UINT64_MAX__:a+b; }
void integer(FILE* out,const char* key,uint64_t value){fprintf(out,"%s\t%llu\n",key,(unsigned long long)value);}
void seconds(FILE* out,const char* key,uint64_t value){fprintf(out,"%s\t%.9f\n",key,double(value)/1e9);}
const char* status(anchored_job_status s){switch(s){case anchored_job_status::pending:return "pending";case anchored_job_status::running:return "running";case anchored_job_status::succeeded:return "succeeded";case anchored_job_status::failed:return "failed";case anchored_job_status::cancelled:return "cancelled";}return "invalid";}
const char* candidate_status(scored_spr_status s){switch(s){case scored_spr_status::pending:return "pending";case scored_spr_status::running:return "running";case scored_spr_status::scored:return "scored";case scored_spr_status::exhausted:return "exhausted";case scored_spr_status::failed:return "failed";case scored_spr_status::cancelled:return "cancelled";}return "invalid";}
bool reference_bytes(byte_view view,buffer<uint8_t>& out,error& err){
  bool header{},skip{},start=true;
  for(size_t i=0;i<view.size;++i){const auto c=view.data[i];
    if(start&&c=='>'){if(header||out.size())return fail(err,errc::malformed,i,"reference must have one FASTA sequence");header=true;skip=true;}
    if(c=='\n'||c=='\r'){skip=false;start=true;continue;}start=false;
    if(!skip&&c!=' '&&c!='\t'&&!out.push(c,err))return false;
  }return !out.empty()||fail(err,errc::malformed,0,"empty reference");
}
struct owned_job {
  memory_budget fragment_memory,normalization_memory,work_memory,output_memory;
  graph fragment{},normalized{},snapshot{},output{};
  explicit owned_job(uint64_t limit):fragment_memory{limit},normalization_memory{limit},work_memory{limit},output_memory{limit}{}
};
struct owner_array {
  memory_budget& memory;void* allocation{};owned_job* values{};size_t count{};
  ~owner_array(){while(count)values[--count].~owned_job();memory.deallocate(allocation);}
};
void budget(FILE* out,const char* prefix,const memory_budget& m){
  char key[192]{};auto n=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,field);integer(out,key,value);};
  n("limit_bytes",m.limit());n("owned_live_bytes",m.current());n("owned_peak_bytes",m.peak());
  n("scratch_owned_peak_bytes",m.scratch_peak());n("allocation_count",m.allocation_count());n("tracked_copy_bytes",m.tracked_copy_bytes());
}
void geometry(FILE* out,const char* prefix,const graph& g){
  char key[192]{};auto n=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,field);integer(out,key,value);};
  n("nodes",g.nodes.size());n("edges",g.edges.size());n("mutations",g.mutations.size());n("alleles",g.alleles.size());
  n("planned_bytes",g.pool.metrics.planned_bytes);n("reserved_bytes",g.pool.metrics.reserved_bytes);
  n("metadata_bytes",g.pool.metrics.metadata_bytes);n("virtual_bytes",g.pool.metrics.virtual_bytes);n("index_bytes",g.genome_storage.index_bytes());
}
bool path_for(buffer<char>& path,const char* prefix,const char* suffix,error& err){
  const auto a=strlen(prefix),b=strlen(suffix);
  if(a>__SIZE_MAX__-b-1)return fail(err,errc::overflow,0,"anchored export path overflow");
  if(!path.resize(a+b+1,err))return false;memcpy(path.data(),prefix,a);memcpy(path.data()+a,suffix,b+1);return true;
}
struct text_file {
  FILE* value{};~text_file(){if(value)fclose(value);}
  bool open(const char* path,error& err){value=fopen(path,"wx");return value||fail(err,errc::io,0,"cannot exclusively create anchored ledger");}
  bool finish(error& err){const bool bad=ferror(value);auto* file=value;value=nullptr;const auto result=fclose(file);return (!bad&&!result)||fail(err,errc::io,0,"anchored ledger write failed");}
};
class map_writer {
  int fd_{-1};buffer<uint8_t> data_;size_t used_{};error& err_;
 public:
  map_writer(memory_budget& memory,error& err):data_{memory,true},err_{err}{}
  ~map_writer(){if(fd_>=0)close(fd_);}
  bool open(const char* path){if(!data_.resize(65536,err_))return false;fd_=::open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);return fd_>=0||fail(err_,errc::io,0,"cannot exclusively create anchor map");}
  bool flush(){size_t at{};while(at<used_){const auto n=write(fd_,data_.data()+at,used_-at);if(n<0&&errno==EINTR)continue;if(n<=0)return fail(err_,errc::io,0,"anchor map write failed");at+=size_t(n);}used_=0;return true;}
  bool byte(uint8_t value){if(used_==data_.size()&&!flush())return false;data_[used_++]=value;return true;}
  bool number(uint64_t value){for(unsigned shift=0;shift<64;shift+=8)if(!byte(uint8_t(value>>shift)))return false;return true;}
  bool finish(){if(!flush())return false;const auto fd=fd_;fd_=-1;return !close(fd)||fail(err_,errc::io,0,"anchor map close failed");}
};
bool save_map(const anchored_source& source,const anchored_job& job,const char* path,memory_budget& memory,error& err){
  map_writer out{memory,err};if(!out.open(path))return false;
  const uint8_t magic[]{'O','G','I','A','M','A','P','1'};
  for(uint8_t c:magic)if(!out.byte(c))return false;
  const auto& a=*job.anchor;const auto& g=*source.source();
  const uint64_t fields[]{job.id,a.generation(),g.nodes.size(),g.edges.size(),a.source_node(),a.source_parent(),a.source_edge(),a.preorder_begin(),a.preorder_end(),job.fragment->nodes.size(),job.fragment->edges.size()};
  for(auto value:fields)if(!out.number(value))return false;
  if(!out.number(a.source_parent()))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank)if(!out.number(source.preorder_node(rank)))return false;
  for(uint64_t rank=a.preorder_begin();rank<a.preorder_end();++rank){const auto& n=g.nodes[source.preorder_node(rank)];if(!out.number(g.incoming[n.incoming_begin]))return false;}
  return out.finish();
}
bool save_proofs(const anchored_source& atlas,const anchored_job* jobs,size_t count,const graph& merged,
                 const char* prefix,memory_budget& memory,error& err){
  if(!prefix)return true;
  buffer<char> path{memory,true};char suffix[128]{};
  if(!path_for(path,prefix,".jobs.tsv",err))return false;
  text_file ledger{};if(!ledger.open(path.data(),err))return false;
  fprintf(ledger.value,"id\tanchor\tgeneration\tstatus\tcandidate_status\toriginal_score\tnormalized_score\tcandidate_score\tselected_score\tselected_candidate\timproved\tcommitted\tinitial_state\tfinal_state\tattempted\trejected\taccepted\tsrc\tdst\n");
  for(size_t i=0;i<count;++i){const auto& job=jobs[i];const auto& c=job.candidate;
    fprintf(ledger.value,"%llu\t%llu\t%llu\t%s\t%s\t%llu\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
      (unsigned long long)job.id,(unsigned long long)job.anchor->source_node(),(unsigned long long)job.anchor->generation(),status(job.status),candidate_status(job.candidate_status),
      (unsigned long long)job.original_score,(unsigned long long)job.normalized_score,(unsigned long long)c.reassignment.score,(unsigned long long)job.selected_score,
      unsigned(job.selected_candidate),unsigned(job.improved),unsigned(job.improved),(unsigned long long)c.initial_state,(unsigned long long)c.final_state,
      (unsigned long long)c.attempted,(unsigned long long)c.rejected,(unsigned long long)c.accepted,(unsigned long long)c.move.src,(unsigned long long)c.move.dst);
    auto save=[&](const char* kind,const graph& g){snprintf(suffix,sizeof(suffix),".job-%llu.%s.pb",(unsigned long long)job.id,kind);return path_for(path,prefix,suffix,err)&&save_native(g,path.data(),memory,err);};
    if(!save("fragment",*job.fragment)||!save("normalized",*job.normalized))return false;
    snprintf(suffix,sizeof(suffix),".job-%llu.anchor.map",(unsigned long long)job.id);
    if(!path_for(path,prefix,suffix,err)||!save_map(atlas,job,path.data(),memory,err))return false;
    if(job.candidate_status==scored_spr_status::scored){
      if(!save("snapshot",*job.snapshot)||!save("fitch",*job.output))return false;
      snprintf(suffix,sizeof(suffix),".job-%llu.spr.tsv",(unsigned long long)job.id);text_file log{};
      if(!path_for(path,prefix,suffix,err)||!log.open(path.data(),err))return false;
      const auto& m=c.move;
      fprintf(log.value,"step\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n1\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",
        (unsigned long long)m.src,(unsigned long long)m.dst,(unsigned long long)m.old_parent,(unsigned long long)m.old_destination_parent,(unsigned long long)m.new_parent,(unsigned long long)m.bridge_child,unsigned(m.suppressed));
      if(!log.finish(err))return false;
    }
  }
  return ledger.finish(err)&&path_for(path,prefix,".merged.pb",err)&&save_native(merged,path.data(),memory,err);
}
}  // namespace

int run_anchored(const char* input_path,const char* format,const char* reference_path,
                 const load_options& options,const input_limits& limits,memory_budget& memory,
                 const anchored_run_options& run,bool dump){
  const auto started=clock_ns();error err{};anchored_job* report_jobs{};size_t report_count{};
  auto failed=[&](){
    fprintf(stderr,"ogi-phylo anchored: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);
    for(size_t i=0;i<report_count;++i)fprintf(stderr,"anchor job %llu: %s / %s, code %u, offset %llu, attempts %llu\n",(unsigned long long)report_jobs[i].id,status(report_jobs[i].status),candidate_status(report_jobs[i].candidate_status),unsigned(report_jobs[i].problem.code),(unsigned long long)report_jobs[i].problem.offset,(unsigned long long)report_jobs[i].candidate.attempted);
    return 1;
  };
  if(!run.jobs||run.jobs>64||!run.workers||run.workers>64||!run.job_bytes||!run.merge_bytes||!run.attempts||run.node_count>run.jobs||run.min_leaves>run.max_leaves){fail(err,errc::resource_limit,0,"invalid anchored campaign bounds");return failed();}
  input_source input{},reference_input{};buffer<uint8_t> reference{memory};
  if(!input.open(input_path,limits,memory,err))return failed();
  if(reference_path&&(!reference_input.open(reference_path,limits,memory,err)||!reference_bytes(reference_input.view(),reference,err)))return failed();
  const auto input_done=clock_ns();graph source{};
  if(!(strcmp(format,"native")==0?load_native(input.view(),options,source,err):load_usher(input.view(),{reference.data(),reference.size(),0},options,source,err))||!finalize_graph(source,options,err))return failed();
  const auto load_done=clock_ns();anchored_source atlas{};
  if(!atlas.initialize(source,run.generation,options,err))return failed();
  if(run.merge_bytes>memory.limit()||memory.current()>memory.limit()-run.merge_bytes){fail(err,errc::resource_limit,0,"source/atlas and merge quota exceed aggregate");return failed();}
  memory_budget merge_memory{run.merge_bytes};auto merge_options=options;merge_options.memory=&merge_memory;
  merge_dag merger{};if(!merger.initialize(merge_options,err)||!merger.bind_source(atlas,err))return failed();
  uint64_t selected_nodes[64]{},selected_count{};
  if(run.node_count){for(uint64_t i=0;i<run.node_count;++i)selected_nodes[selected_count++]=run.nodes[i];}
  else{
    for(uint64_t id=0;id<source.nodes.size()&&selected_count<run.jobs;++id){
      const auto leaves=atlas.subtree_leaves(id);if(id==source.root||!source.nodes[id].outgoing_count||leaves<run.min_leaves||leaves>run.max_leaves)continue;
      const auto begin=atlas.preorder_rank(id),end=begin+atlas.subtree_nodes(id);bool disjoint=true;
      for(uint64_t j=0;j<selected_count;++j){const auto a=atlas.preorder_rank(selected_nodes[j]),b=a+atlas.subtree_nodes(selected_nodes[j]);if(begin<b&&a<end)disjoint=false;}
      if(disjoint)selected_nodes[selected_count++]=id;
    }
  }
  if(!selected_count){fail(err,errc::unsupported,0,"no complete clade in requested leaf range");return failed();}
  uint64_t log_count{},owner_bytes{},job_bytes{},handle_bytes{},log_bytes{},controller_charge{};
  if(!checked_mul(run.jobs,run.attempts,log_count)||log_count>__SIZE_MAX__||!checked_mul(run.jobs,sizeof(owned_job),owner_bytes)||
     !checked_mul(run.jobs,sizeof(anchored_job),job_bytes)||!checked_mul(run.jobs,sizeof(anchor_handle),handle_bytes)||
     !checked_mul(log_count,sizeof(scored_spr_proposal),log_bytes)||!checked_add(owner_bytes,job_bytes,controller_charge)||
     !checked_add(controller_charge,handle_bytes,controller_charge)||!checked_add(controller_charge,log_bytes,controller_charge)||
     !checked_add(controller_charge,4*16,controller_charge)||owner_bytes>__SIZE_MAX__||controller_charge>memory.limit()-run.merge_bytes||
     memory.current()>memory.limit()-run.merge_bytes-controller_charge){fail(err,errc::resource_limit,0,"anchored descriptor/log plan exceeds aggregate");return failed();}
  owner_array owners{memory};owners.allocation=memory.allocate(size_t(owner_bytes),err);if(!owners.allocation)return failed();owners.values=static_cast<owned_job*>(owners.allocation);
  buffer<anchored_job> jobs{memory};buffer<anchor_handle> anchors{memory};buffer<scored_spr_proposal> proposals{memory};
  if(!jobs.resize(size_t(run.jobs),err)||!anchors.resize(size_t(run.jobs),err)||!proposals.resize(size_t(log_count),err))return failed();
  for(size_t i=0;i<size_t(run.jobs);++i){auto& owned=*::new(static_cast<void*>(owners.values+i))owned_job{run.job_bytes};++owners.count;
    if(!merger.prepare_anchor(selected_nodes[i%size_t(selected_count)],anchors[i],err))return failed();
    auto& job=jobs[i];job.id=i;job.anchor=&anchors[i];job.fragment=&owned.fragment;job.normalized=&owned.normalized;job.snapshot=&owned.snapshot;job.output=&owned.output;
    job.fragment_options=options;job.fragment_options.memory=&owned.fragment_memory;job.normalization_options=options;job.normalization_options.memory=&owned.normalization_memory;
    job.candidate_options.snapshot=options;job.candidate_options.snapshot.memory=&owned.work_memory;job.candidate_options.output=options;job.candidate_options.output.memory=&owned.output_memory;
    job.candidate_options.algorithm=run.algorithm;job.candidate_options.seed=scored_spr_seed(run.seed,i);job.candidate_options.max_attempts=run.attempts;
    job.proposals=proposals.data()+i*size_t(run.attempts);job.proposal_capacity=size_t(run.attempts);
  }
  report_jobs=jobs.data();report_count=jobs.size();
  const auto source_done=clock_ns();anchored_batch_options batch_options{};batch_options.memory=&memory;batch_options.workers=uint32_t(run.workers);batch_options.aggregate_owned_bytes=memory.limit()-run.merge_bytes;
  anchored_batch_metrics batch{};if(!anchored_batch(atlas,jobs.data(),jobs.size(),batch_options,batch,err))return failed();
  const auto dispatch_done=clock_ns();uint64_t committed{};
  for(const auto& job:jobs)if(job.improved){if(!merger.add_anchored(*job.anchor,*job.selected,err))return failed();++committed;}
  const auto commit_done=clock_ns();
  auto retained=[&](){uint64_t value=add(memory.current(),merge_memory.current());for(size_t i=0;i<owners.count;++i){const auto& o=owners.values[i];value=add(value,add(add(o.fragment_memory.current(),o.normalization_memory.current()),add(o.work_memory.current(),o.output_memory.current())));}return value;};
  const auto before_final=retained();if(before_final>=memory.limit()){fail(err,errc::resource_limit,0,"anchored final snapshot has no remaining quota");return failed();}
  memory_budget final_memory{memory.limit()-before_final};auto final_options=options;final_options.memory=&final_memory;graph final{};
  if(!merger.snapshot(final,final_options,err))return failed();const auto snapshot_done=clock_ns();
  validation_metrics validation{};if(!validate_semantics(final,final_options,err,&validation))return failed();
  uint64_t leaf_count{};for(uint64_t i=0;i<final.nodes.size();++i)leaf_count+=final.nodes[i].kind==node_kind::leaf;
  if(leaf_count!=atlas.metrics().leaves){fail(err,errc::invalid_graph,leaf_count,"anchored final sample universe changed");return failed();}
  const auto validation_done=clock_ns();const auto live_before_export=add(retained(),final_memory.current());
  memory_budget export_memory{run.save_prefix&&live_before_export<memory.limit()?memory.limit()-live_before_export:0};
  if(!save_proofs(atlas,jobs.data(),jobs.size(),final,run.save_prefix,export_memory,err))return failed();
  const auto done=clock_ns();FILE* out=dump?stderr:stdout;
  fprintf(out,"operation\tanchored_spr\nstorage\t%s\ngenomes\t%s\n",options.storage==storage_backend::chain?"chain":"cdra",options.genomes==genome_mode::shared?"shared":"copied");
  integer(out,"source_nodes",source.nodes.size());integer(out,"source_edges",source.edges.size());integer(out,"source_leaves",atlas.metrics().leaves);integer(out,"reference_length",source.reference_sequence.size);
  integer(out,"nodes",final.nodes.size());integer(out,"edges",final.edges.size());integer(out,"leaves",leaf_count);
  uint64_t distinct_count{};
  for(uint64_t i=0;i<selected_count;++i){bool first=true;for(uint64_t j=0;j<i;++j)if(selected_nodes[i]==selected_nodes[j])first=false;distinct_count+=first;}
  integer(out,"anchor_jobs",run.jobs);integer(out,"anchor_requested_entries",selected_count);integer(out,"anchor_distinct_requested",distinct_count);integer(out,"anchor_workers_requested",run.workers);integer(out,"anchor_workers_used",batch.workers_used);
  integer(out,"anchor_generation",run.generation);integer(out,"anchor_seed",run.seed);integer(out,"anchor_attempts",run.attempts);integer(out,"anchor_job_bytes",run.job_bytes);integer(out,"anchor_merge_bytes",run.merge_bytes);
  integer(out,"anchor_improved",batch.improved);integer(out,"anchor_committed",committed);integer(out,"anchor_exhausted",batch.exhausted);integer(out,"anchor_succeeded",batch.succeeded);integer(out,"anchor_failed",batch.failed);integer(out,"anchor_cancelled",batch.cancelled);
  integer(out,"anchor_tile_sites",run.algorithm.tile_sites);integer(out,"anchor_max_active_sites",run.algorithm.max_active_sites);integer(out,"anchor_max_node_site_work",run.algorithm.max_node_site_work);
  seconds(out,"input_seconds",input_done-started);seconds(out,"load_seconds",load_done-input_done);seconds(out,"source_stage_seconds",source_done-started);
  seconds(out,"anchor_atlas_validation_seconds",atlas.metrics().validation_ns);seconds(out,"anchor_atlas_plan_seconds",atlas.metrics().plan_ns);integer(out,"anchor_atlas_index_bytes",atlas.metrics().index_bytes);
  seconds(out,"anchor_dispatch_seconds",dispatch_done-source_done);seconds(out,"anchor_batch_seconds",batch.batch_ns);seconds(out,"anchor_prepare_seconds",batch.prepare_ns);
  seconds(out,"anchor_commit_seconds",commit_done-dispatch_done);seconds(out,"anchor_final_snapshot_seconds",snapshot_done-commit_done);seconds(out,"anchor_final_validation_seconds",validation_done-snapshot_done);seconds(out,"export_seconds",done-validation_done);seconds(out,"total_seconds",done-started);
  integer(out,"anchor_batch_aggregate_reserved_bytes",batch.aggregate_reserved_bytes);integer(out,"anchor_aggregate_admission_bytes",memory.limit());integer(out,"aggregate_reserved_bytes",memory.limit());
  integer(out,"anchor_queue_capacity",batch.queue_capacity);integer(out,"anchor_queue_bytes",batch.queue_bytes);integer(out,"anchor_stack_bytes",batch.stack_bytes);integer(out,"anchor_frame_bytes",batch.frame_bytes);integer(out,"anchor_scope_bytes",batch.scope_bytes);integer(out,"anchor_control_bytes",batch.control_bytes);
  uint64_t live{},peak{},scratch{},copies{},allocations{};
  auto account=[&](const memory_budget& b){live=add(live,b.current());peak=add(peak,b.peak());scratch=add(scratch,b.scratch_peak());copies=add(copies,b.tracked_copy_bytes());allocations=add(allocations,b.allocation_count());};
  account(memory);account(merge_memory);account(final_memory);account(export_memory);
  uint64_t retained_virtual=add(source.pool.metrics.virtual_bytes,add(merger.metrics.virtual_bytes,final.pool.metrics.virtual_bytes));
  uint64_t retained_indexes=add(atlas.metrics().index_bytes,add(source.genome_storage.index_bytes(),add(merger.metrics.index_bytes,final.genome_storage.index_bytes()))),working_virtual{},working_indexes{};
  for(size_t i=0;i<jobs.size();++i){const auto& job=jobs[i];const auto& o=owners.values[i];const memory_budget* budgets[]{&o.fragment_memory,&o.normalization_memory,&o.work_memory,&o.output_memory};const graph* graphs[]{job.fragment,job.normalized,job.snapshot,job.output};
    for(unsigned k=0;k<4;++k){account(*budgets[k]);retained_virtual=add(retained_virtual,graphs[k]->pool.metrics.virtual_bytes);retained_indexes=add(retained_indexes,graphs[k]->genome_storage.index_bytes());}
    working_virtual=add(working_virtual,job.candidate.working.virtual_bytes);
    working_indexes=add(working_indexes,job.candidate.working.working_index_bytes);
    char p[96]{},key[192]{};snprintf(p,sizeof(p),"anchor_job_%llu_",(unsigned long long)job.id);
    auto n=[&](const char* name,uint64_t value){snprintf(key,sizeof(key),"%s%s",p,name);integer(out,key,value);};
    auto t=[&](const char* name,uint64_t value){snprintf(key,sizeof(key),"%s%s_seconds",p,name);seconds(out,key,value);};
    snprintf(key,sizeof(key),"%sstatus",p);fprintf(out,"%s\t%s\n",key,status(job.status));
    n("anchor",job.anchor->source_node());n("parent",job.anchor->source_parent());n("edge",job.anchor->source_edge());n("generation",job.anchor->generation());n("preorder_begin",job.anchor->preorder_begin());n("preorder_end",job.anchor->preorder_end());
    n("original_score",job.original_score);n("normalized_score",job.normalized_score);n("selected_score",job.selected_score);n("improved",job.improved);n("committed",job.improved);n("selected_candidate",job.selected_candidate);
    n("extraction_nodes",job.extraction.nodes);n("extraction_edges",job.extraction.edges);n("extraction_leaves",job.extraction.leaves);n("extraction_workspace_bytes",job.extraction.workspace_bytes);n("extraction_payload_copied_bytes",job.extraction.payload_copied_bytes);
    t("extraction",job.extraction_ns);t("normalization",job.normalization_ns);t("total",job.total_ns);
    const char* names[]{"fragment_","normalized_","snapshot_","output_"};
    for(unsigned k=0;k<4;++k){char nested[128]{};snprintf(nested,sizeof(nested),"%s%s",p,names[k]);geometry(out,nested,*graphs[k]);budget(out,nested,*budgets[k]);}
    char norm[128]{};snprintf(norm,sizeof(norm),"%snormalization_",p);report_fitch_result(out,norm,job.normalization,job.normalization_validation);
    scored_spr_job candidate{};candidate.id=job.id;candidate.incumbent=job.normalized;candidate.snapshot=job.snapshot;candidate.output=job.output;candidate.options=job.candidate_options;candidate.proposals=job.proposals;candidate.proposal_capacity=job.proposal_capacity;candidate.metrics=job.candidate;candidate.status=job.candidate_status;candidate.problem=job.problem;
    report_scored_candidate(out,candidate,"anchor_");
  }
  integer(out,"owned_live_bytes",live);integer(out,"owned_peak_upper_bound_bytes",peak);integer(out,"scratch_peak_upper_bound_bytes",scratch);integer(out,"tracked_copy_bytes",copies);integer(out,"allocation_count",allocations);
  integer(out,"planned_bytes",add(batch.planned_bytes,add(merger.metrics.planned_bytes,final.pool.metrics.planned_bytes)));integer(out,"reserved_bytes",add(batch.reserved_bytes,add(merger.metrics.reserved_bytes,final.pool.metrics.reserved_bytes)));integer(out,"metadata_bytes",add(batch.metadata_bytes,add(merger.metrics.metadata_bytes,final.pool.metrics.metadata_bytes)));
  integer(out,"index_bytes",retained_indexes);integer(out,"acquired_working_index_bytes",working_indexes);integer(out,"acquired_index_bytes",add(working_indexes,add(batch.index_bytes,add(merger.metrics.index_bytes,final.genome_storage.index_bytes()))));integer(out,"virtual_arena_bytes",retained_virtual);
  integer(out,"acquired_virtual_arena_bytes",add(batch.virtual_bytes,add(merger.metrics.virtual_bytes,final.pool.metrics.virtual_bytes)));
  const auto candidate_stage=add(retained_virtual-final.pool.metrics.virtual_bytes,add(working_virtual,batch.queue_bytes));integer(out,"virtual_arena_peak_upper_bound_bytes",candidate_stage>retained_virtual?candidate_stage:retained_virtual);
  budget(out,"anchor_controller_",memory);budget(out,"anchor_merge_",merge_memory);budget(out,"anchor_final_",final_memory);budget(out,"anchor_export_",export_memory);
  geometry(out,"source_graph_",source);geometry(out,"final_graph_",final);
  const auto& m=merger.metrics;
#define NUMBER(field) integer(out,"merge_" #field,m.field)
  NUMBER(graphs_added);NUMBER(source_nodes);NUMBER(source_edges);NUMBER(duplicate_nodes);NUMBER(duplicate_edges);NUMBER(anchored_calls);NUMBER(anchored_successes);NUMBER(anchored_failures);NUMBER(anchored_map_bytes);NUMBER(anchored_local_nodes);NUMBER(anchored_local_edges);NUMBER(anchored_clade_edges);NUMBER(anchored_outside_node_scans);NUMBER(anchored_outside_edge_scans);NUMBER(anchored_outside_nodes);NUMBER(anchored_outside_edges);NUMBER(anchored_logical_nodes);NUMBER(anchored_logical_edges);NUMBER(anchored_statistics_leaf_sets);
#undef NUMBER
#define TIME(field) seconds(out,"merge_anchored_" #field "_seconds",m.anchored_##field##_ns)
  TIME(bind);TIME(mapping);TIME(attempt);TIME(setup);TIME(validation);TIME(local);TIME(count);TIME(statistics);
#undef TIME
  integer(out,"merge_anchored_projection_edges",m.anchored_projection_work.edges);integer(out,"merge_anchored_projection_mutation_records",m.anchored_projection_work.mutation_records);integer(out,"merge_anchored_projection_allele_values",m.anchored_projection_work.allele_values);
  report_ingestion_metrics(out,m);report_snapshot_metrics(out,m);
  integer(out,"input_source_bytes",input.metrics().source_bytes);integer(out,"input_mapped_bytes",input.metrics().mapped_bytes);
  if(dump&&!dump_graph(final,STDOUT_FILENO,err))return failed();
  return ferror(out)?1:0;
}
