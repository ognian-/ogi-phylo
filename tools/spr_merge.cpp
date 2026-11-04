#include <ogi_phylo/input.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/spr_merge.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include "ingestion_metrics.hpp"
#include "snapshot_metrics.hpp"
#include <stdio.h>
#include <sys/resource.h>

using namespace ogi_phylo;
namespace {
struct configuration {
  const char* input{}; const char* prefix{};
  spr_merge_options operation{};
  storage_backend storage{storage_backend::chain}; genome_mode genomes{genome_mode::shared};
  uint64_t count{4},start{12},seed{1979}; uint32_t workers{1};
  uint64_t source_bytes{uint64_t{2}<<30},job_bytes{uint64_t{2}<<30};
  uint64_t merge_bytes{uint64_t{4}<<30},output_bytes{uint64_t{4}<<30};
  uint64_t controller_bytes{uint64_t{128}<<20},aggregate_bytes{uint64_t{24}<<30};
};
void usage(FILE* out) {
  fprintf(out,"usage: ogi_phylo_spr_merge [options] NATIVE.pb\n"
    "  --mode direct|snapshot   typed working ingestion or owned graph control\n"
    "  --storage chain|cdra --genomes shared|copied --workers N (1..64)\n"
    "  --samples N (1..64; default4) --sample-start N (12) --sample-seed N (1979)\n"
    "  --moves N (0..64; default4) --spr-seed N (2718) --attempts N (1000)\n"
    "  --source-bytes N --job-bytes N --merge-bytes N --output-bytes N\n"
    "  --controller-bytes N --aggregate-bytes N\n"
    "  --save-prefix PATH  exclusive PATH.merged.pb and PATH.moves.tsv AFTER timers\n");
}
bool number(const char* text,uint64_t& out) {
  if (!text||!*text) return false;
  return ogi::parse_decimal_u64(ogi::string_view{text},out);
}
bool parse(int argc,char** argv,configuration& c) {
  for (int i=1;i<argc;++i) {
    const char* key=argv[i];
    if (*key!='-') { if (c.input) return false; c.input=key; continue; }
    if (i+1>=argc) return false;
    const char* value=argv[++i];
    if (!strcmp(key,"--mode")) {
      if (!strcmp(value,"direct")) c.operation.mode=spr_merge_mode::direct;
      else if (!strcmp(value,"snapshot")) c.operation.mode=spr_merge_mode::snapshot; else return false;
    } else if (!strcmp(key,"--storage")) {
      if (!strcmp(value,"chain")) c.storage=storage_backend::chain;
      else if (!strcmp(value,"cdra")) c.storage=storage_backend::cdra; else return false;
    } else if (!strcmp(key,"--genomes")) {
      if (!strcmp(value,"shared")) c.genomes=genome_mode::shared;
      else if (!strcmp(value,"copied")) c.genomes=genome_mode::copied; else return false;
    } else if (!strcmp(key,"--save-prefix")) { if (c.prefix||!*value) return false; c.prefix=value;
    } else {
      uint64_t n{}; if (!number(value,n)) return false;
      if (!strcmp(key,"--workers")) { if (!n||n>64) return false; c.workers=uint32_t(n); }
      else if (!strcmp(key,"--samples")) c.count=n;
      else if (!strcmp(key,"--sample-start")) c.start=n;
      else if (!strcmp(key,"--sample-seed")) c.seed=n;
      else if (!strcmp(key,"--moves")) c.operation.spr.moves=n;
      else if (!strcmp(key,"--spr-seed")) c.operation.spr.seed=n;
      else if (!strcmp(key,"--attempts")) c.operation.spr.attempts=n;
      else if (!strcmp(key,"--source-bytes")) c.source_bytes=n;
      else if (!strcmp(key,"--job-bytes")) c.job_bytes=n;
      else if (!strcmp(key,"--merge-bytes")) c.merge_bytes=n;
      else if (!strcmp(key,"--output-bytes")) c.output_bytes=n;
      else if (!strcmp(key,"--controller-bytes")) c.controller_bytes=n;
      else if (!strcmp(key,"--aggregate-bytes")) c.aggregate_bytes=n;
      else return false;
    }
  }
  uint64_t end{};
  return c.input&&c.count&&c.count<=64&&c.operation.spr.moves<=64&&c.operation.spr.attempts&&
    c.source_bytes&&c.job_bytes&&c.merge_bytes&&c.output_bytes&&c.controller_bytes&&c.aggregate_bytes&&
    checked_add(c.start,c.count-1,end);
}
void integer(const char* key,uint64_t n) { printf("spr_merge_%s\t%llu\n",key,(unsigned long long)n); }
void seconds(const char* key,uint64_t ns) { printf("spr_merge_%s_seconds\t%.9f\n",key,double(ns)/1e9); }
struct slot {
  memory_budget memory;
  sampled_tree_view view{}; working_tree working{}; graph projection{};
  spr_result moves[64]{};
  explicit slot(uint64_t bytes):memory{bytes} {}
};
struct slot_owner {
  memory_budget& controller; slot* values{}; size_t count{};
  ~slot_owner() { if (values) { for (size_t i=count;i;i--) values[i-1].~slot(); controller.deallocate(values); } }
  bool initialize(size_t n,uint64_t bytes,error& err) {
    uint64_t span{}; if (!checked_mul(n,sizeof(slot),span)||span>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"SPR merge owner span overflow");
    values=static_cast<slot*>(controller.allocate(size_t(span),err)); if (!values) return false;
    for (;count<n;++count) ::new(static_cast<void*>(values+count)) slot{bytes};
    return true;
  }
};
bool path(buffer<char>& out,const char* prefix,const char* suffix,error& err) {
  const auto prefix_size=strlen(prefix),suffix_size=strlen(suffix);
  uint64_t size{};
  if (!checked_add(prefix_size,suffix_size+1,size)||size>__SIZE_MAX__)
    return fail(err,errc::overflow,0,"SPR merge export path overflow");
  if (!out.resize(size_t(size),err)) return false;
  const ogi::string_view fragments[]{{prefix,prefix_size},{suffix,suffix_size}};
  if (!ogi::try_build_c_string(out.data(),out.size(),fragments,2))
    return fail(err,errc::overflow,0,"SPR merge export path overflow");
  return true;
}
bool export_results(const configuration& c,const graph& output,const spr_merge_job* jobs,
                    memory_budget& memory,error& err) {
  if (!c.prefix) return true;
  buffer<char> name{memory,true};
  if (!path(name,c.prefix,".merged.pb",err)||!save_native(output,name.data(),memory,err)||
      !path(name,c.prefix,".moves.tsv",err)) return false;
  FILE* file=fopen(name.data(),"wx");
  if (!file) return fail(err,errc::io,0,"cannot exclusively create SPR merge transcript");
  bool ok=fprintf(file,"id\tstep\tsrc\tdst\told_parent\told_destination_parent\tnew_parent\tbridge_child\tsuppressed\n")>=0;
  for (size_t i=0;i<c.count&&ok;++i) for (uint64_t step=0;step<jobs[i].completed_moves&&ok;++step) {
    const auto& m=jobs[i].moves[step];
    ok=fprintf(file,"%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%llu\t%u\n",
      (unsigned long long)jobs[i].sample->id,(unsigned long long)(step+1),(unsigned long long)m.src,
      (unsigned long long)m.dst,(unsigned long long)m.old_parent,(unsigned long long)m.old_destination_parent,
      (unsigned long long)m.new_parent,(unsigned long long)m.bridge_child,unsigned(m.suppressed))>=0;
  }
  if (fclose(file)) ok=false;
  return ok||fail(err,errc::io,0,"cannot write SPR merge transcript");
}
int run(const configuration& c) {
  error err{};
  auto failed=[&] { fprintf(stderr,"ogi_phylo_spr_merge: %s (code %u, offset %llu)\n",
    err.message,unsigned(err.code),(unsigned long long)err.offset); return 1; };
  uint64_t reserve{},private_reserve{};
  if (!checked_mul(c.count,c.job_bytes,private_reserve)||
      !checked_add(c.source_bytes,c.controller_bytes,reserve)||!checked_add(reserve,private_reserve,reserve)||
      !checked_add(reserve,c.merge_bytes,reserve)||!checked_add(reserve,c.output_bytes,reserve)) {
    fail(err,errc::overflow,0,"SPR merge aggregate quota overflow"); return failed();
  }
  if (reserve>c.aggregate_bytes) {
    fail(err,errc::resource_limit,0,"SPR merge complete-workload aggregate quota exceeded"); return failed();
  }
  memory_budget source_memory{c.source_bytes},controller{c.controller_bytes};
  memory_budget merge_memory{c.merge_bytes},output_memory{c.output_bytes};
  const auto started=clock_ns(); input_source input{}; graph source{};
  load_options source_options{.memory=&source_memory,.storage=c.storage,.genomes=c.genomes,.workers=1};
  if (!input.open(c.input,{},source_memory,err)||!load_native(input.view(),source_options,source,err)||
      !finalize_graph(source,source_options,err)) return failed();
  const auto loaded=clock_ns();
  tree_sampler sampler{}; if (!sampler.initialize(source,source_options,err)) return failed();
  const auto source_prepared=clock_ns();
  slot_owner slots{controller}; if (!slots.initialize(size_t(c.count),c.job_bytes,err)) return failed();
  // Stable job records/transcripts and owner objects are planned before pool
  // preparation. The records are ordinary bounded controller storage, not a
  // second per-wave journal or hidden worker allocation.
  buffer<sampling_job> samples{controller}; buffer<spr_merge_job> jobs{controller};
  if (!samples.resize(size_t(c.count),err)||!jobs.resize(size_t(c.count),err)) return failed();
  sampling_batch_options batch_options{.memory=&controller,.workers=c.workers,
    .aggregate_owned_bytes=c.aggregate_bytes};
  sampling_executor executor{};
  if (!executor.initialize(size_t(c.count),batch_options,err)) return failed();
  const auto prepared=clock_ns();
  for (size_t i=0;i<c.count;++i) {
    auto& owner=slots.values[i];
    samples[i]={.id=c.start+i,.options={.memory=&owner.memory,.storage=c.storage,.genomes=c.genomes},
      .view=&owner.view,.mode=sampling_output_mode::source_view,.consume=true};
    jobs[i]={.sample=samples.data()+i,.working=&owner.working,
      .projection=c.operation.mode==spr_merge_mode::snapshot?&owner.projection:nullptr,
      .moves=owner.moves,.move_capacity=size_t(c.operation.spr.moves)};
  }
  sampling_batch_metrics sampling{};
  if (!executor.run(sampler,c.seed,samples.data(),size_t(c.count),sampling,err)) return failed();
  const auto sampled=clock_ns(); sampling_spr_batch_metrics variants{};
  if (!executor.run_spr_merge(sampler,c.operation,jobs.data(),size_t(c.count),variants,err)) {
    // All accepted siblings are joined/drained even when one private quota
    // fails; report each result rather than concealing successful siblings.
    for (size_t i=0;i<c.count;++i) printf("spr_merge_job_failure\t%llu\t%u\t%u\n",
      (unsigned long long)samples[i].id,unsigned(jobs[i].status),unsigned(jobs[i].problem.code));
    return failed();
  }
  const auto variants_done=clock_ns();
  merge_dag merged{}; load_options merge_options{.memory=&merge_memory,.storage=c.storage,.genomes=c.genomes};
  if (!merged.initialize(merge_options,err)) return failed();
  for (size_t i=0;i<c.count;++i) {
    // IDs are monotonically increasing here; admission never depends on worker
    // completion order. The mutable merge owner is deliberately serial.
    const bool added=c.operation.mode==spr_merge_mode::direct?
      merged.add(*jobs[i].working,err):merged.add(*jobs[i].projection,err);
    if (!added) return failed();
  }
  const auto merged_done=clock_ns();
  graph output{}; load_options output_options{.memory=&output_memory,.storage=c.storage,.genomes=c.genomes};
  if (!merged.snapshot(output,output_options,err)) return failed();
  const auto snapshot_done=clock_ns();
  if (!validate_semantics(output,output_options,err)) return failed();
  const auto validated=clock_ns(); sampling_consumer_metrics consumer{};
  if (!consume_graph(output,consumer,err)) return failed();
  const auto completed=clock_ns();
  printf("spr_merge_mode\t%s\nspr_merge_storage\t%s\nspr_merge_genomes\t%s\n",
    c.operation.mode==spr_merge_mode::direct?"direct":"snapshot",
    c.storage==storage_backend::chain?"chain":"cdra",c.genomes==genome_mode::shared?"shared":"copied");
  integer("workers_requested",c.workers); integer("workers_used",variants.workers_used);
  integer("samples",c.count); integer("sample_start",c.start); integer("sample_seed",c.seed);
  integer("moves_per_sample",c.operation.spr.moves); integer("spr_seed",c.operation.spr.seed);
  integer("attempts",c.operation.spr.attempts); integer("decoder_workers",1);
  integer("source_nodes",source.nodes.size()); integer("source_edges",source.edges.size());
  integer("source_leaves",[&] {uint64_t n{};for(uint64_t i=0;i<source.nodes.size();++i)n+=source.nodes[i].kind==node_kind::leaf;return n;}());
  integer("source_encoded_bytes",input.metrics().source_bytes); integer("source_decoded_bytes",input.metrics().decoded_bytes);
  integer("aggregate_reserved_bytes",reserve); integer("aggregate_limit_bytes",c.aggregate_bytes);
  integer("source_limit_bytes",c.source_bytes); integer("controller_limit_bytes",c.controller_bytes);
  integer("job_limit_bytes",c.job_bytes); integer("merge_limit_bytes",c.merge_bytes); integer("output_limit_bytes",c.output_bytes);
  integer("executor_preparations",1); integer("source_preparations",1);
  integer("queue_bytes",sampling.queue_bytes); integer("worker_stack_bytes",sampling.stack_bytes);
  integer("frame_bytes",sampling.frame_bytes); integer("scope_bytes",sampling.scope_bytes);
  integer("runtime_control_bytes",sampling.control_bytes); integer("runtime_virtual_bytes",executor.metrics().virtual_bytes);
  integer("variant_submitted",variants.submitted); integer("variant_succeeded",variants.succeeded);
  integer("variant_failed",variants.failed); integer("variant_cancelled",variants.cancelled);
  uint64_t initialize_ns{},moves_ns{},validation_ns{},projection_ns{},verification_ns{},work_ns{};
  uint64_t working_planned{},working_reserved{},working_metadata{},working_index{},working_virtual{};
  uint64_t projection_planned{},projection_reserved{},projection_metadata{},projection_index{},projection_virtual{};
  uint64_t view_planned{},view_reserved{},view_metadata{},view_virtual{};
  uint64_t current{},peak{},scratch_peak{},allocations{},copies{};
  auto budget=[&](const char* prefix,const memory_budget& m) {
    current+=m.current();peak+=m.peak();scratch_peak+=m.scratch_peak();
    allocations+=m.allocation_count();copies+=m.tracked_copy_bytes();
    char key[128]{};
    auto field=[&](const char* name,uint64_t value) {snprintf(key,sizeof(key),"%s_%s",prefix,name);integer(key,value);};
    field("limit_bytes",m.limit());field("owned_live_bytes",m.current());field("owned_peak_bytes",m.peak());
    field("scratch_peak_bytes",m.scratch_peak());field("allocation_count",m.allocation_count());field("tracked_copy_bytes",m.tracked_copy_bytes());
  };
  budget("source_budget",source_memory);budget("controller_budget",controller);
  budget("merge_budget",merge_memory);budget("output_budget",output_memory);
  for (size_t i=0;i<c.count;++i) {
    const auto& j=jobs[i]; const auto& m=j.spr; const auto& p=slots.values[i].projection;
    char budget_prefix[64]{};snprintf(budget_prefix,sizeof(budget_prefix),"job_%llu_budget",(unsigned long long)j.sample->id);
    budget(budget_prefix,slots.values[i].memory);
    initialize_ns+=j.initialize_ns;moves_ns+=j.moves_ns;validation_ns+=j.validation_ns;
    projection_ns+=j.snapshot_ns;verification_ns+=j.verification_ns;work_ns+=j.total_ns;
    working_planned+=m.planned_bytes;working_reserved+=m.reserved_bytes;working_metadata+=m.metadata_bytes;
    working_index+=m.working_index_bytes;working_virtual+=m.virtual_bytes;
    const auto view=slots.values[i].view.pool_metrics();view_planned+=view.planned_bytes;
    view_reserved+=view.reserved_bytes;view_metadata+=view.metadata_bytes;view_virtual+=view.virtual_bytes;
    if (j.projection) { projection_planned+=p.metrics.planned_bytes;projection_reserved+=p.metrics.reserved_bytes;
      projection_metadata+=p.metrics.metadata_bytes;projection_index+=p.genome_storage.index_bytes();projection_virtual+=p.metrics.virtual_bytes; }
    char key[192]{},prefix[128]{};
    auto scalar=[&](const char* field,uint64_t value) {
      snprintf(key,sizeof(key),"%s%s",prefix,field);printf("%s\t%llu\n",key,(unsigned long long)value);
    };
    snprintf(prefix,sizeof(prefix),"sample_%llu_",(unsigned long long)j.sample->id);
    snprintf(key,sizeof(key),"%sstatus",prefix);printf("%s\tsucceeded\n",key);
#define SAMPLE(field) scalar(#field,j.sample->sampling.field)
    SAMPLE(selected_nodes);SAMPLE(selected_edges);SAMPLE(selected_mutations);SAMPLE(selected_alleles);
    SAMPLE(clades);SAMPLE(choice_groups);SAMPLE(rng_draws);SAMPLE(source_edges_examined);SAMPLE(selection_signature);
#undef SAMPLE
#define SAMPLE_VALIDATION(field) scalar("validation_" #field,j.sample->validation.field)
    SAMPLE_VALIDATION(nodes);SAMPLE_VALIDATION(edges);SAMPLE_VALIDATION(clades);SAMPLE_VALIDATION(leaves);
#undef SAMPLE_VALIDATION
#define SAMPLE_CONSUMER(field) scalar("consumer_" #field,j.sample->consumer.field)
    SAMPLE_CONSUMER(nodes);SAMPLE_CONSUMER(edges);SAMPLE_CONSUMER(leaves);SAMPLE_CONSUMER(samples);SAMPLE_CONSUMER(annotations);
    SAMPLE_CONSUMER(mutations);SAMPLE_CONSUMER(alleles);SAMPLE_CONSUMER(text_bytes);SAMPLE_CONSUMER(genome_entries);SAMPLE_CONSUMER(signature);
#undef SAMPLE_CONSUMER
    snprintf(prefix,sizeof(prefix),"sample_%llu_spr_",(unsigned long long)j.sample->id);
    snprintf(key,sizeof(key),"%sstatus",prefix);printf("%s\tsucceeded\n",key);
    scalar("initial_rng_state",j.initial_rng_state);scalar("final_rng_state",j.final_rng_state);
    scalar("completed_moves",j.completed_moves);scalar("allocation_delta",j.allocation_delta);
    scalar("tracked_copy_delta_bytes",j.copy_delta);scalar("working_released",0);
    auto duration=[&](const char* field,uint64_t ns) {snprintf(key,sizeof(key),"%s%s_seconds",prefix,field);printf("%s\t%.9f\n",key,double(ns)/1e9);};
    duration("initialize",j.initialize_ns);duration("moves",j.moves_ns);duration("validation",j.validation_ns);
    duration("snapshot",j.snapshot_ns);duration("verification",j.verification_ns);duration("total",j.total_ns);
#define WORKING(field) scalar("working_" #field,m.field)
    WORKING(attempted);WORKING(accepted);WORKING(rejected);WORKING(budget_failures);WORKING(exhausted);
    WORKING(local_checks);WORKING(ancestor_steps);WORKING(initial_nodes);WORKING(initial_edges);
    WORKING(live_nodes);WORKING(live_edges);WORKING(node_slots);WORKING(edge_slots);
    WORKING(planned_additional_node_slots);WORKING(inventory_growths);WORKING(inventory_copied_bytes);
    WORKING(planned_bytes);WORKING(reserved_bytes);WORKING(metadata_bytes);WORKING(virtual_bytes);
    WORKING(snapshot_calls);WORKING(snapshot_failures);WORKING(snapshot_plan_bytes);
#undef WORKING
    for (uint64_t step=0;step<j.completed_moves;++step) {
      const auto& move=j.moves[step];
      snprintf(prefix,sizeof(prefix),"sample_%llu_spr_move_%llu_",(unsigned long long)j.sample->id,
        (unsigned long long)(step+1));
#define MOVE(field) scalar(#field,move.field)
      MOVE(src);MOVE(dst);MOVE(old_parent);MOVE(old_destination_parent);MOVE(new_parent);
      MOVE(bridge_child);MOVE(suppressed);MOVE(removed_count);MOVE(new_count);
#undef MOVE
      char field[48]{};
      for (unsigned k=0;k<move.removed_count;++k) {snprintf(field,sizeof(field),"removed_edge_%u",k);scalar(field,move.removed_edges[k]);}
      for (unsigned k=0;k<move.new_count;++k) {snprintf(field,sizeof(field),"new_edge_%u",k);scalar(field,move.new_edges[k]);}
    }
  }
  integer("owned_live_bytes",current);integer("owned_peak_upper_bound_bytes",peak);
  integer("scratch_peak_upper_bound_bytes",scratch_peak);integer("allocation_count",allocations);integer("tracked_copy_bytes",copies);
  integer("working_planned_bytes",working_planned);integer("working_reserved_bytes",working_reserved);
  integer("working_metadata_bytes",working_metadata);integer("working_index_bytes",working_index);integer("working_virtual_bytes",working_virtual);
  integer("projection_planned_bytes",projection_planned);integer("projection_reserved_bytes",projection_reserved);
  integer("projection_metadata_bytes",projection_metadata);integer("projection_index_bytes",projection_index);integer("projection_virtual_bytes",projection_virtual);
  integer("view_planned_bytes",view_planned);integer("view_reserved_bytes",view_reserved);
  integer("view_metadata_bytes",view_metadata);integer("view_virtual_bytes",view_virtual);
  integer("source_planned_bytes",source.metrics.planned_bytes);integer("source_reserved_bytes",source.metrics.reserved_bytes);
  integer("source_virtual_bytes",source.metrics.virtual_bytes);integer("source_index_bytes",source.genome_storage.index_bytes());
  integer("merged_planned_bytes",merged.metrics.planned_bytes);integer("merged_reserved_bytes",merged.metrics.reserved_bytes);
  integer("merged_virtual_bytes",merged.metrics.virtual_bytes);integer("merged_index_bytes",merged.metrics.index_bytes);
  integer("output_planned_bytes",output.metrics.planned_bytes);integer("output_reserved_bytes",output.metrics.reserved_bytes);
  integer("output_virtual_bytes",output.metrics.virtual_bytes);integer("output_index_bytes",output.genome_storage.index_bytes());
#define CONSUMER(field) integer("consumer_" #field,consumer.field)
  CONSUMER(nodes);CONSUMER(edges);CONSUMER(leaves);CONSUMER(samples);CONSUMER(annotations);
  CONSUMER(mutations);CONSUMER(alleles);CONSUMER(text_bytes);CONSUMER(genome_entries);CONSUMER(signature);
#undef CONSUMER
  integer("graphs_added",merged.metrics.graphs_added);integer("merge_nodes",merged.node_count());integer("merge_edges",merged.edge_count());
  seconds("load",loaded-started);seconds("source_prepare",source_prepared-loaded);seconds("runtime_prepare",prepared-source_prepared);
  seconds("sample_wall",sampled-prepared);seconds("variant_wall",variants_done-sampled);
  seconds("variant_joined",variants.total_ns);seconds("merge_wall",merged_done-variants_done);
  seconds("snapshot",snapshot_done-merged_done);seconds("validation",validated-snapshot_done);
  seconds("consumer",completed-validated);seconds("total",completed-started);
  seconds("job_initialize_sum",initialize_ns);seconds("job_moves_sum",moves_ns);seconds("job_validation_sum",validation_ns);
  seconds("job_snapshot_sum",projection_ns);seconds("job_verification_sum",verification_ns);seconds("job_work_sum",work_ns);
  report_ingestion_metrics(stdout,merged.metrics);report_snapshot_metrics(stdout,merged.metrics);
  rusage resources{};if (!getrusage(RUSAGE_SELF,&resources))integer("peak_rss_kib",uint64_t(resources.ru_maxrss));
  // Reporting/export and final owner/runtime teardown are explicitly outside
  // spr_merge_total_seconds. The external process runner includes them.
  if (!export_results(c,output,jobs.data(),controller,err)) return failed();
  return 0;
}
}
int main(int argc,char** argv) {
  if (argc==2&&!strcmp(argv[1],"--help")) {usage(stdout);return 0;}
  configuration c{};if (!parse(argc,argv,c)) {usage(stderr);return 2;}
  return run(c);
}
