#include "anchored_cli.hpp"
#include "scored_spr_cli.hpp"
#include "ingestion_metrics.hpp"
#include "snapshot_metrics.hpp"
#include <ogi_phylo/anchored_session.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/buffered_fd_sink.hpp>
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
const char* publication_kind(anchored_publication_kind kind){switch(kind){case anchored_publication_kind::none:return "none";case anchored_publication_kind::normalized:return "normalized";case anchored_publication_kind::scored_candidate:return "scored_candidate";}return "invalid";}
const char* publication_artifact(anchored_publication_kind kind){switch(kind){case anchored_publication_kind::none:return "none";case anchored_publication_kind::normalized:return ".normalized.pb";case anchored_publication_kind::scored_candidate:return ".fitch.pb";}return "invalid";}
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
  if(!path.resize(a+b+1,err))return false;
  const ogi::string_view fragments[]{{prefix,a},{suffix,b}};
  if(!ogi::try_build_c_string(path.data(),path.size(),fragments,2))
    return fail(err,errc::overflow,0,"anchored export path overflow");
  return true;
}
struct text_file {
  FILE* value{};~text_file(){if(value)fclose(value);}
  bool open(const char* path,error& err){value=fopen(path,"wx");return value||fail(err,errc::io,0,"cannot exclusively create anchored ledger");}
  bool finish(error& err){const bool bad=ferror(value);auto* file=value;value=nullptr;const auto result=fclose(file);return (!bad&&!result)||fail(err,errc::io,0,"anchored ledger write failed");}
};
class map_writer {
  int fd_{-1};buffer<uint8_t> data_;ogi::io::buffered_fd_sink sink_{};error& err_;
 public:
  map_writer(memory_budget& memory,error& err):data_{memory,true},err_{err}{}
  ~map_writer(){if(fd_>=0)close(fd_);}
  bool open(const char* path){if(!data_.resize(65536,err_))return false;fd_=::open(path,O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0666);if(fd_<0)return fail(err_,errc::io,0,"cannot exclusively create anchor map");return !sink_.bind(fd_,{data_.data(),data_.size()})||fail(err_,errc::io,0,"anchor map write failed");}
  bool flush(){return !sink_.flush()||fail(err_,errc::io,0,"anchor map write failed");}
  bool byte(uint8_t value){return !sink_.byte(value)||fail(err_,errc::io,0,"anchor map write failed");}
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
void jobs_header(FILE* out){
  fprintf(out,"id\tanchor\tgeneration\tstatus\tcandidate_status\toriginal_score\tnormalized_score\tcandidate_score\tselected_score\tselected_candidate\timproved\tcommitted\tinitial_state\tfinal_state\tattempted\trejected\taccepted\tsrc\tdst\n");
}
bool save_jobs(const anchored_source& atlas,const anchored_job* jobs,size_t count,FILE* ledger,
               const char* prefix,memory_budget& memory,error& err,
               const anchored_session_job_record* history=nullptr){
  buffer<char> path{memory,true};char suffix[128]{};
  for(size_t i=0;i<count;++i){const auto& job=jobs[i];const auto& c=job.candidate;
    fprintf(ledger,"%llu\t%llu\t%llu\t%s\t%s\t%llu\t%llu\t%llu\t%llu\t%u\t%u\t%u\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\n",
      (unsigned long long)job.id,(unsigned long long)job.anchor->source_node(),(unsigned long long)job.anchor->generation(),status(job.status),candidate_status(job.candidate_status),
      (unsigned long long)job.original_score,(unsigned long long)job.normalized_score,(unsigned long long)c.reassignment.score,(unsigned long long)job.selected_score,
      unsigned(job.selected_candidate),unsigned(job.improved),unsigned(history?history[i].committed:job.improved),(unsigned long long)c.initial_state,(unsigned long long)c.final_state,
      (unsigned long long)c.attempted,(unsigned long long)c.rejected,(unsigned long long)c.accepted,(unsigned long long)c.move.src,(unsigned long long)c.move.dst);
    const auto boundary=atlas.boundary(*job.anchor);
    auto save=[&](const char* kind,const graph& g){snprintf(suffix,sizeof(suffix),".job-%llu.%s.pb",(unsigned long long)job.id,kind);return path_for(path,prefix,suffix,err)&&save_native_with_external_boundary(g,boundary,path.data(),memory,err);};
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
  return !ferror(ledger)||fail(err,errc::io,0,"anchored jobs ledger write failed");
}
bool save_publications(FILE* ledger,const anchored_session_job_record* history,size_t count,error& err){
  for(size_t i=0;i<count;++i){const auto& record=history[i];
    fprintf(ledger,"%llu\t%llu\tcollect_scored_variant\t%s\t%llu\t%u\t%s\n",
      (unsigned long long)record.id,(unsigned long long)record.wave,publication_kind(record.publication_kind),
      (unsigned long long)record.publication_score,unsigned(record.committed),publication_artifact(record.publication_kind));
  }
  return !ferror(ledger)||fail(err,errc::io,0,"anchored publication ledger write failed");
}
bool save_proofs(const anchored_source& atlas,const anchored_job* jobs,size_t count,const graph& merged,
                 const char* prefix,memory_budget& memory,error& err){
  if(!prefix)return true;
  buffer<char> path{memory,true};
  if(!path_for(path,prefix,".jobs.tsv",err))return false;
  text_file ledger{};if(!ledger.open(path.data(),err))return false;
  jobs_header(ledger.value);
  return save_jobs(atlas,jobs,count,ledger.value,prefix,memory,err)&&ledger.finish(err)&&
    path_for(path,prefix,".merged.pb",err)&&save_native(merged,path.data(),memory,err);
}
void report_job(FILE* out,const anchored_job& job,bool committed){
  const memory_budget* budgets[]{job.fragment_options.memory,job.normalization_options.memory,
    job.candidate_options.snapshot.memory,job.candidate_options.output.memory};
  const graph* graphs[]{job.fragment,job.normalized,job.snapshot,job.output};
  char prefix[96]{},key[192]{};
  snprintf(prefix,sizeof(prefix),"anchor_job_%llu_",(unsigned long long)job.id);
  auto number=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,field);integer(out,key,value);};
  auto time=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s_seconds",prefix,field);seconds(out,key,value);};
  snprintf(key,sizeof(key),"%sstatus",prefix);fprintf(out,"%s\t%s\n",key,status(job.status));
  number("anchor",job.anchor->source_node());number("parent",job.anchor->source_parent());
  number("edge",job.anchor->source_edge());number("generation",job.anchor->generation());
  number("preorder_begin",job.anchor->preorder_begin());number("preorder_end",job.anchor->preorder_end());
  number("original_score",job.original_score);number("normalized_score",job.normalized_score);
  number("selected_score",job.selected_score);number("improved",job.improved);
  number("committed",committed);number("selected_candidate",job.selected_candidate);
  number("extraction_nodes",job.extraction.nodes);number("extraction_edges",job.extraction.edges);
  number("extraction_leaves",job.extraction.leaves);number("extraction_workspace_bytes",job.extraction.workspace_bytes);
  number("extraction_payload_copied_bytes",job.extraction.payload_copied_bytes);
  time("extraction",job.extraction_ns);time("normalization",job.normalization_ns);time("total",job.total_ns);
  const char* names[]{"fragment_","normalized_","snapshot_","output_"};
  for(unsigned k=0;k<4;++k){
    char nested[128]{};snprintf(nested,sizeof(nested),"%s%s",prefix,names[k]);
    geometry(out,nested,*graphs[k]);budget(out,nested,*budgets[k]);
  }
  char normalization[128]{};snprintf(normalization,sizeof(normalization),"%snormalization_",prefix);
  report_fitch_result(out,normalization,job.normalization,job.normalization_validation);
  scored_spr_job candidate{};candidate.id=job.id;candidate.incumbent=job.normalized;
  candidate.snapshot=job.snapshot;candidate.output=job.output;candidate.options=job.candidate_options;
  candidate.proposals=job.proposals;candidate.proposal_capacity=job.proposal_capacity;
  candidate.metrics=job.candidate;candidate.status=job.candidate_status;candidate.problem=job.problem;
  report_scored_candidate(out,candidate,"anchor_");
}
void report_merge(FILE* out,const merge_metrics& m){
#define NUMBER(field) integer(out,"merge_" #field,m.field)
  NUMBER(graphs_added);NUMBER(source_nodes);NUMBER(source_edges);NUMBER(duplicate_nodes);NUMBER(duplicate_edges);
  NUMBER(anchored_calls);NUMBER(anchored_successes);NUMBER(anchored_failures);NUMBER(anchored_map_bytes);
  NUMBER(anchored_local_nodes);NUMBER(anchored_local_edges);NUMBER(anchored_clade_edges);
  NUMBER(anchored_outside_node_scans);NUMBER(anchored_outside_edge_scans);
  NUMBER(anchored_outside_nodes);NUMBER(anchored_outside_edges);
  NUMBER(anchored_logical_nodes);NUMBER(anchored_logical_edges);NUMBER(anchored_statistics_leaf_sets);
#undef NUMBER
#define TIME(field) seconds(out,"merge_anchored_" #field "_seconds",m.anchored_##field##_ns)
  TIME(bind);TIME(mapping);TIME(attempt);TIME(setup);TIME(validation);TIME(local);TIME(count);TIME(statistics);
#undef TIME
  integer(out,"merge_anchored_projection_edges",m.anchored_projection_work.edges);
  integer(out,"merge_anchored_projection_mutation_records",m.anchored_projection_work.mutation_records);
  integer(out,"merge_anchored_projection_allele_values",m.anchored_projection_work.allele_values);
  report_ingestion_metrics(out,m);report_snapshot_metrics(out,m);
}
void budget(FILE* out,const char* prefix,const anchored_budget_observation& memory){
  char key[192]{};
  auto number=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,field);integer(out,key,value);};
  number("limit_bytes",memory.limit);number("owned_live_bytes",memory.current);
  number("owned_peak_bytes",memory.peak);number("scratch_owned_peak_bytes",memory.scratch_peak);
  number("allocation_count",memory.allocations);number("tracked_copy_bytes",memory.copies);
}
void report_wave(FILE* out,const anchored_session_wave_record& wave,uint64_t generation,uint64_t first_id){
  char prefix[96]{},key[192]{};
  snprintf(prefix,sizeof(prefix),"session_wave_%llu_",(unsigned long long)wave.wave);
  auto number=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s",prefix,field);integer(out,key,value);};
  auto time=[&](const char* field,uint64_t value){snprintf(key,sizeof(key),"%s%s_seconds",prefix,field);seconds(out,key,value);};
  number("generation",generation);number("first_job",first_id);number("job_count",wave.job_count);
  number("completed",wave.completed);number("committed",wave.committed);
  number("merge_graphs_before",wave.merge_graphs_before);number("merge_graphs_after",wave.merge_graphs_after);
  number("error_code",unsigned(wave.problem.code));number("error_offset",wave.problem.offset);
  number("aggregate_reserved_bytes",wave.aggregate_admission_bytes);
  number("batch_aggregate_reserved_bytes",wave.batch.aggregate_reserved_bytes);
  number("owned_live_bytes",wave.owned_live_bytes);number("retained_virtual_bytes",wave.retained_virtual_bytes);
#define BATCH(field) number(#field,wave.batch.field)
  BATCH(workers_requested);BATCH(workers_used);BATCH(submitted);BATCH(succeeded);BATCH(failed);BATCH(cancelled);
  BATCH(improved);BATCH(exhausted);BATCH(queue_capacity);BATCH(queue_bytes);BATCH(stack_bytes);
  BATCH(frame_bytes);BATCH(scope_bytes);BATCH(control_bytes);BATCH(planned_bytes);BATCH(reserved_bytes);
  BATCH(metadata_bytes);BATCH(index_bytes);BATCH(virtual_bytes);
#undef BATCH
  time("retirement",wave.retirement_ns);time("dispatch",wave.dispatch_ns);
  time("commit",wave.commit_ns);time("total",wave.total_ns);
  time("prepare",wave.batch.prepare_ns);time("batch",wave.batch.batch_ns);
}
void report_job_history(FILE* out,const anchored_session_job_record& record){
  const char* phases[]{"fragment","normalized","snapshot","output"};char key[192]{};
  for(unsigned phase=0;phase<4;++phase){
    snprintf(key,sizeof(key),"anchor_job_%llu_%s_allocation_delta",(unsigned long long)record.id,phases[phase]);
    integer(out,key,record.allocation_delta[phase]);
    snprintf(key,sizeof(key),"anchor_job_%llu_%s_tracked_copy_delta_bytes",(unsigned long long)record.id,phases[phase]);
    integer(out,key,record.copy_delta[phase]);
  }
}
void report_publication(FILE* out,const anchored_session_job_record& record){
  fprintf(out,"anchor_job_%llu_publication_kind\t%s\nanchor_job_%llu_publication_score\t%llu\n",
    (unsigned long long)record.id,publication_kind(record.publication_kind),
    (unsigned long long)record.id,(unsigned long long)record.publication_score);
}
int run_session(const char* input_path,const char* format,const char* reference_path,
                const load_options& options,const input_limits& limits,memory_budget& memory,
                const anchored_run_options& run,bool dump){
  error err{};
  auto failed=[&](){
    fprintf(stderr,"ogi-phylo anchored session: %s (code %u, offset %llu)\n",
      err.message,unsigned(err.code),(unsigned long long)err.offset);
    return 1;
  };
  uint64_t total_jobs{};
  const bool scheduled=run.schedule_node_count!=0;
  const auto* requested_nodes=scheduled?run.schedule_nodes:run.nodes;
  const auto requested_count=scheduled?run.schedule_node_count:run.node_count;
  if(!run.jobs||run.jobs>64||!run.waves||run.waves>64||!run.workers||run.workers>64||
     !run.job_bytes||!run.merge_bytes||!run.attempts||
     !checked_mul(run.waves,run.jobs,total_jobs)||total_jobs>4096||
     (scheduled?(run.node_count||requested_count!=total_jobs):requested_count!=run.jobs)||
     run.job_start>__UINT64_MAX__-(total_jobs-1)){
    fail(err,errc::resource_limit,0,"anchored session needs bounded waves, explicit roots and valid global IDs");
    return failed();
  }
  const auto started=clock_ns();
  input_source input{},reference_input{};buffer<uint8_t> reference{memory};graph source{};
  if(!input.open(input_path,limits,memory,err))return failed();
  if(reference_path&&(!reference_input.open(reference_path,limits,memory,err)||
      !reference_bytes(reference_input.view(),reference,err)))return failed();
  const auto input_done=clock_ns();
  if(!(strcmp(format,"native")==0?load_native(input.view(),options,source,err):
      load_usher(input.view(),{reference.data(),reference.size(),0},options,source,err))||
      !finalize_graph(source,options,err))return failed();
  const auto load_done=clock_ns();
  anchored_session_options requested{};
  requested.graphs=options;requested.algorithm=run.algorithm;
  requested.batch.memory=&memory;requested.batch.workers=uint32_t(run.workers);
  requested.batch.aggregate_owned_bytes=memory.limit();
  requested.roots=requested_nodes;requested.root_count=size_t(requested_count);
  requested.root_schedule=scheduled?anchored_root_schedule::wave_major:anchored_root_schedule::repeated;
  requested.waves=run.waves;requested.width=run.jobs;requested.job_start=run.job_start;
  requested.generation=run.generation;requested.seed=run.seed;requested.max_attempts=run.attempts;
  requested.job_bytes=run.job_bytes;requested.merge_bytes=run.merge_bytes;
  requested.publication_policy=run.collect_scored?anchored_publication_policy::collect_scored_variant:
    anchored_publication_policy::strict_improvement;
  anchored_session session{};
  if(!session.initialize(source,requested,err))return failed();
  const auto source_done=clock_ns();
  const auto* atlas=session.atlas();
  if(!atlas){fail(err,errc::invalid_graph,0,"initialized anchored session has no atlas");return failed();}

  // Export budgets are fresh, serial phases. Their peaks use MAX; cumulative
  // allocations/copies use SUM. No export live allocation survives a phase.
  anchored_budget_observation exports{};uint64_t export_ns{},wave_total_ns{},used_workers{};
  auto account_export=[&](const memory_budget& phase){
    if(phase.limit()>exports.limit)exports.limit=phase.limit();
    exports.current=add(exports.current,phase.current());
    if(phase.peak()>exports.peak)exports.peak=phase.peak();
    if(phase.scratch_peak()>exports.scratch_peak)exports.scratch_peak=phase.scratch_peak();
    exports.allocations=add(exports.allocations,phase.allocation_count());
    exports.copies=add(exports.copies,phase.tracked_copy_bytes());
  };
  text_file jobs_ledger{},waves_ledger{},publications_ledger{};
  if(run.save_prefix){
    const auto live=session.metrics().owned_live_bytes;
    memory_budget phase{live<memory.limit()?memory.limit()-live:0};
    const auto export_started=clock_ns();
    {
      buffer<char> path{phase,true};
      if(!path_for(path,run.save_prefix,".jobs.tsv",err)||!jobs_ledger.open(path.data(),err)||
         !path_for(path,run.save_prefix,".waves.tsv",err)||!waves_ledger.open(path.data(),err))return failed();
      if(run.collect_scored&&(!path_for(path,run.save_prefix,".publications.tsv",err)||
          !publications_ledger.open(path.data(),err)))return failed();
      jobs_header(jobs_ledger.value);
      fprintf(waves_ledger.value,"wave\tgeneration\tfirst_job\tjob_count\tcompleted\tcommitted\tmerge_graphs_before\tmerge_graphs_after\terror_code\terror_offset\n");
      if(publications_ledger.value)fprintf(publications_ledger.value,"id\twave\tpolicy\tkind\tscore\tcommitted\tartifact\n");
    }
    export_ns=add(export_ns,clock_ns()-export_started);account_export(phase);
  }
  FILE* out=dump?stderr:stdout;
  fprintf(out,"operation\tanchored_spr_session\nstorage\t%s\ngenomes\t%s\n",
    options.storage==storage_backend::chain?"chain":"cdra",options.genomes==genome_mode::shared?"shared":"copied");
  if(run.collect_scored)fprintf(out,"anchor_publication_policy\tcollect_scored_variant\n");
  if(scheduled){
    fprintf(out,"anchor_root_mode\twave_major_schedule\n");
    integer(out,"anchor_schedule_entries",requested_count);
  }
  integer(out,"source_nodes",source.nodes.size());integer(out,"source_edges",source.edges.size());
  integer(out,"source_leaves",atlas->metrics().leaves);integer(out,"reference_length",source.reference_sequence.size);
  for(uint64_t wave=0;wave<run.waves;++wave){
    const bool ok=session.run_wave(err);const auto wave_error=err;
    size_t wave_count{},job_count{},history_count{};
    const auto* records=session.wave_journal(wave_count);
    const auto* jobs=session.last_wave(job_count);
    const auto* history=session.job_journal(history_count);
    if(wave_count){
      const auto& record=records[wave_count-1];
      if(record.batch.workers_used>used_workers)used_workers=record.batch.workers_used;
      const auto first_id=run.job_start+record.wave*run.jobs;
      wave_total_ns=add(wave_total_ns,record.total_ns);
      report_wave(out,record,run.generation,first_id);
      if(record.job_begin>history_count||job_count>history_count-record.job_begin){
        fail(err,errc::invalid_graph,record.job_begin,"anchored wave history is incomplete");return failed();
      }
      for(size_t i=0;i<job_count;++i){
        const auto offset=record.job_begin+i;
        const auto* historical=offset<history_count?history+offset:nullptr;
        if(jobs[i].anchor&&jobs[i].fragment&&jobs[i].normalized&&jobs[i].snapshot&&jobs[i].output){
          report_job(out,jobs[i],historical&&historical->committed);
          if(historical)report_job_history(out,*historical);
          if(run.collect_scored&&historical)report_publication(out,*historical);
        }
      }
      if(waves_ledger.value){
        const auto export_started=clock_ns();
        fprintf(waves_ledger.value,"%llu\t%llu\t%llu\t%llu\t%u\t%llu\t%llu\t%llu\t%u\t%llu\n",
          (unsigned long long)record.wave,(unsigned long long)run.generation,(unsigned long long)first_id,
          (unsigned long long)record.job_count,unsigned(record.completed),(unsigned long long)record.committed,
          (unsigned long long)record.merge_graphs_before,(unsigned long long)record.merge_graphs_after,
          unsigned(record.problem.code),(unsigned long long)record.problem.offset);
        if(publications_ledger.value&&!save_publications(publications_ledger.value,
            history+record.job_begin,job_count,err))return failed();
        export_ns=add(export_ns,clock_ns()-export_started);
      }
      if(ok&&run.save_prefix){
        const auto live=session.metrics().owned_live_bytes;
        memory_budget phase{live<memory.limit()?memory.limit()-live:0};
        const auto export_started=clock_ns();
        if(!save_jobs(*atlas,jobs,job_count,jobs_ledger.value,run.save_prefix,phase,err,
            history+record.job_begin))return failed();
        export_ns=add(export_ns,clock_ns()-export_started);account_export(phase);
      }
    }
    if(!ok){err=wave_error;return failed();}
  }

  const auto before_final=session.metrics().owned_live_bytes;
  if(before_final>=memory.limit()){
    fail(err,errc::resource_limit,0,"anchored session final snapshot has no remaining quota");return failed();
  }
  memory_budget final_memory{memory.limit()-before_final};graph final{};
  auto final_options=options;final_options.memory=&final_memory;
  if(!session.snapshot_merged(final,final_options,err))return failed();
  const auto leaf_started=clock_ns();uint64_t leaf_count{};
  for(uint64_t i=0;i<final.nodes.size();++i)leaf_count+=final.nodes[i].kind==node_kind::leaf;
  if(leaf_count!=atlas->metrics().leaves){
    fail(err,errc::invalid_graph,leaf_count,"anchored session final sample universe changed");return failed();
  }
  const auto leaf_ns=clock_ns()-leaf_started;
  if(run.save_prefix){
    const auto live=add(session.metrics().owned_live_bytes,final_memory.current());
    memory_budget phase{live<memory.limit()?memory.limit()-live:0};
    const auto export_started=clock_ns();
    {
      buffer<char> path{phase,true};
      if(!path_for(path,run.save_prefix,".merged.pb",err)||!save_native(final,path.data(),phase,err)||
         !jobs_ledger.finish(err)||!waves_ledger.finish(err))return failed();
      if(publications_ledger.value&&!publications_ledger.finish(err))return failed();
    }
    export_ns=add(export_ns,clock_ns()-export_started);account_export(phase);
  }
  const auto done=clock_ns();const auto m=session.metrics();
  uint64_t partition=add(source_done-started,add(wave_total_ns,add(m.final_snapshot_ns,
    add(m.final_validation_ns,add(leaf_ns,export_ns)))));
  if(partition>done-started){
    fail(err,errc::invalid_graph,0,"anchored session disjoint phases exceed total wall time");return failed();
  }
  integer(out,"nodes",final.nodes.size());integer(out,"edges",final.edges.size());integer(out,"leaves",leaf_count);
  integer(out,"anchor_jobs",total_jobs);integer(out,"anchor_requested_entries",requested_count);
  uint64_t distinct{};
  for(uint64_t i=0;i<requested_count;++i){bool first=true;for(uint64_t j=0;j<i;++j)if(requested_nodes[i]==requested_nodes[j])first=false;distinct+=first;}
  integer(out,"anchor_distinct_requested",distinct);integer(out,"anchor_workers_requested",run.workers);
  integer(out,"anchor_workers_used",used_workers);
  integer(out,"anchor_generation",run.generation);integer(out,"anchor_seed",run.seed);integer(out,"anchor_attempts",run.attempts);
  integer(out,"anchor_job_start",run.job_start);integer(out,"anchor_job_bytes",run.job_bytes);integer(out,"anchor_merge_bytes",run.merge_bytes);
  integer(out,"anchor_improved",m.improved);integer(out,"anchor_committed",m.committed);integer(out,"anchor_exhausted",m.exhausted);
  integer(out,"anchor_succeeded",m.succeeded);integer(out,"anchor_failed",m.failed);integer(out,"anchor_cancelled",m.cancelled);
  if(run.collect_scored){
    integer(out,"anchor_publication_eligible",m.publication_eligible);
    integer(out,"anchor_published_better",m.published_better);integer(out,"anchor_published_equal",m.published_equal);
    integer(out,"anchor_published_worse",m.published_worse);integer(out,"anchor_skipped_exhausted",m.skipped_exhausted);
  }
  integer(out,"anchor_tile_sites",run.algorithm.tile_sites);integer(out,"anchor_max_active_sites",run.algorithm.max_active_sites);
  integer(out,"anchor_max_node_site_work",run.algorithm.max_node_site_work);
  integer(out,"session_waves",run.waves);integer(out,"session_width",run.jobs);
  integer(out,"session_jobs",total_jobs);integer(out,"session_job_start",run.job_start);
  integer(out,"session_final_budget_bytes",final_memory.limit());
#define SESSION(field) integer(out,"session_" #field,m.field)
  SESSION(attempted_waves);SESSION(completed_waves);SESSION(evaluated_jobs);SESSION(succeeded);
  SESSION(failed);SESSION(cancelled);SESSION(improved);SESSION(committed);SESSION(exhausted);SESSION(generation);
  if(run.collect_scored){
    SESSION(publication_eligible);SESSION(published_better);SESSION(published_equal);SESSION(published_worse);SESSION(skipped_exhausted);
  }
  SESSION(owned_live_bytes);SESSION(owned_peak_upper_bound_bytes);SESSION(scratch_peak_upper_bound_bytes);
  SESSION(allocation_count);SESSION(tracked_copy_bytes);SESSION(aggregate_admission_bytes);
  SESSION(retained_virtual_bytes);SESSION(retained_index_bytes);SESSION(acquired_planned_bytes);
  SESSION(acquired_reserved_bytes);SESSION(acquired_metadata_bytes);SESSION(acquired_index_bytes);
  SESSION(acquired_working_index_bytes);SESSION(acquired_virtual_bytes);SESSION(virtual_peak_upper_bound_bytes);SESSION(runtime_virtual_bytes);
#undef SESSION
  seconds(out,"input_seconds",input_done-started);seconds(out,"load_seconds",load_done-input_done);
  seconds(out,"source_stage_seconds",source_done-started);seconds(out,"session_initialize_seconds",m.initialize_ns);
  seconds(out,"anchor_atlas_validation_seconds",atlas->metrics().validation_ns);
  seconds(out,"anchor_atlas_plan_seconds",atlas->metrics().plan_ns);integer(out,"anchor_atlas_index_bytes",atlas->metrics().index_bytes);
  seconds(out,"session_waves_seconds",wave_total_ns);seconds(out,"anchor_dispatch_seconds",m.dispatch_ns);
  seconds(out,"anchor_commit_seconds",m.commit_ns);seconds(out,"session_retirement_seconds",m.retirement_ns);
  seconds(out,"anchor_final_snapshot_seconds",m.final_snapshot_ns);seconds(out,"anchor_final_validation_seconds",m.final_validation_ns);
  seconds(out,"anchor_leaf_check_seconds",leaf_ns);seconds(out,"export_seconds",export_ns);
  seconds(out,"controller_seconds",done-started-partition);seconds(out,"total_seconds",done-started);
  integer(out,"owned_live_bytes",add(m.owned_live_bytes,add(final_memory.current(),exports.current)));
  integer(out,"owned_peak_upper_bound_bytes",add(m.owned_peak_upper_bound_bytes,add(final_memory.peak(),exports.peak)));
  integer(out,"scratch_peak_upper_bound_bytes",add(m.scratch_peak_upper_bound_bytes,add(final_memory.scratch_peak(),exports.scratch_peak)));
  integer(out,"allocation_count",add(m.allocation_count,add(final_memory.allocation_count(),exports.allocations)));
  integer(out,"tracked_copy_bytes",add(m.tracked_copy_bytes,add(final_memory.tracked_copy_bytes(),exports.copies)));
  integer(out,"planned_bytes",add(m.acquired_planned_bytes,final.pool.metrics.planned_bytes));
  integer(out,"reserved_bytes",add(m.acquired_reserved_bytes,final.pool.metrics.reserved_bytes));
  integer(out,"metadata_bytes",add(m.acquired_metadata_bytes,final.pool.metrics.metadata_bytes));
  integer(out,"index_bytes",add(m.retained_index_bytes,final.genome_storage.index_bytes()));
  integer(out,"acquired_index_bytes",add(m.acquired_index_bytes,final.genome_storage.index_bytes()));
  integer(out,"acquired_working_index_bytes",m.acquired_working_index_bytes);
  const auto retained_virtual=add(m.retained_virtual_bytes,final.pool.metrics.virtual_bytes);
  integer(out,"virtual_arena_bytes",retained_virtual);
  integer(out,"acquired_virtual_arena_bytes",add(m.acquired_virtual_bytes,final.pool.metrics.virtual_bytes));
  integer(out,"virtual_arena_peak_upper_bound_bytes",m.virtual_peak_upper_bound_bytes>retained_virtual?m.virtual_peak_upper_bound_bytes:retained_virtual);
  integer(out,"aggregate_reserved_bytes",memory.limit());integer(out,"anchor_aggregate_admission_bytes",memory.limit());
  budget(out,"session_controller_",memory);budget(out,"session_merge_",m.merge_budget);
  budget(out,"session_final_",final_memory);budget(out,"session_export_",exports);
  const char* phases[]{"fragment","normalized","snapshot","output"};
  for(size_t slot=0;slot<size_t(run.jobs);++slot)for(unsigned phase=0;phase<4;++phase){
    char prefix[128]{};snprintf(prefix,sizeof(prefix),"session_slot_%llu_%s_",(unsigned long long)slot,phases[phase]);
    budget(out,prefix,session.graph_budget(slot,phase));
  }
  geometry(out,"source_graph_",source);geometry(out,"final_graph_",final);
  report_merge(out,session.merge_observations());
  integer(out,"input_source_bytes",input.metrics().source_bytes);integer(out,"input_mapped_bytes",input.metrics().mapped_bytes);
  if(dump&&!dump_graph(final,STDOUT_FILENO,err))return failed();
  return ferror(out)?1:0;
}
}  // namespace

int run_anchored(const char* input_path,const char* format,const char* reference_path,
                 const load_options& options,const input_limits& limits,memory_budget& memory,
                 const anchored_run_options& run,bool dump){
  if(run.session||run.collect_scored||run.schedule_node_count)return run_session(input_path,format,reference_path,options,limits,memory,run,dump);
  const auto started=clock_ns();error err{};anchored_job* report_jobs{};size_t report_count{};
  auto failed=[&](){
    fprintf(stderr,"ogi-phylo anchored: %s (code %u, offset %llu)\n",err.message,unsigned(err.code),(unsigned long long)err.offset);
    for(size_t i=0;i<report_count;++i)fprintf(stderr,"anchor job %llu: %s / %s, code %u, offset %llu, attempts %llu\n",(unsigned long long)report_jobs[i].id,status(report_jobs[i].status),candidate_status(report_jobs[i].candidate_status),unsigned(report_jobs[i].problem.code),(unsigned long long)report_jobs[i].problem.offset,(unsigned long long)report_jobs[i].candidate.attempted);
    return 1;
  };
  if(!run.jobs||run.jobs>64||!run.workers||run.workers>64||!run.job_bytes||!run.merge_bytes||!run.attempts||run.node_count>run.jobs||run.min_leaves>run.max_leaves||run.job_start>__UINT64_MAX__-(run.jobs-1)){fail(err,errc::resource_limit,0,"invalid anchored campaign bounds");return failed();}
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
    auto& job=jobs[i];job.id=run.job_start+i;job.anchor=&anchors[i];job.fragment=&owned.fragment;job.normalized=&owned.normalized;job.snapshot=&owned.snapshot;job.output=&owned.output;
    job.fragment_options=options;job.fragment_options.memory=&owned.fragment_memory;job.normalization_options=options;job.normalization_options.memory=&owned.normalization_memory;
    job.candidate_options.snapshot=options;job.candidate_options.snapshot.memory=&owned.work_memory;job.candidate_options.output=options;job.candidate_options.output.memory=&owned.output_memory;
    job.candidate_options.algorithm=run.algorithm;job.candidate_options.seed=scored_spr_seed(run.seed,job.id);job.candidate_options.max_attempts=run.attempts;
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
  integer(out,"anchor_job_start",run.job_start);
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
    report_job(out,job,job.improved);
  }
  integer(out,"owned_live_bytes",live);integer(out,"owned_peak_upper_bound_bytes",peak);integer(out,"scratch_peak_upper_bound_bytes",scratch);integer(out,"tracked_copy_bytes",copies);integer(out,"allocation_count",allocations);
  integer(out,"planned_bytes",add(batch.planned_bytes,add(merger.metrics.planned_bytes,final.pool.metrics.planned_bytes)));integer(out,"reserved_bytes",add(batch.reserved_bytes,add(merger.metrics.reserved_bytes,final.pool.metrics.reserved_bytes)));integer(out,"metadata_bytes",add(batch.metadata_bytes,add(merger.metrics.metadata_bytes,final.pool.metrics.metadata_bytes)));
  integer(out,"index_bytes",retained_indexes);integer(out,"acquired_working_index_bytes",working_indexes);integer(out,"acquired_index_bytes",add(working_indexes,add(batch.index_bytes,add(merger.metrics.index_bytes,final.genome_storage.index_bytes()))));integer(out,"virtual_arena_bytes",retained_virtual);
  integer(out,"acquired_virtual_arena_bytes",add(batch.virtual_bytes,add(merger.metrics.virtual_bytes,final.pool.metrics.virtual_bytes)));
  const auto candidate_stage=add(retained_virtual-final.pool.metrics.virtual_bytes,add(working_virtual,batch.queue_bytes));integer(out,"virtual_arena_peak_upper_bound_bytes",candidate_stage>retained_virtual?candidate_stage:retained_virtual);
  budget(out,"anchor_controller_",memory);budget(out,"anchor_merge_",merge_memory);budget(out,"anchor_final_",final_memory);budget(out,"anchor_export_",export_memory);
  geometry(out,"source_graph_",source);geometry(out,"final_graph_",final);
  report_merge(out,merger.metrics);
  integer(out,"input_source_bytes",input.metrics().source_bytes);integer(out,"input_mapped_bytes",input.metrics().mapped_bytes);
  if(dump&&!dump_graph(final,STDOUT_FILENO,err))return failed();
  return ferror(out)?1:0;
}
