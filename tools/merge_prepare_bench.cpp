// One bounded equivalent-order merge observation. No preparation/warmup child,
// resident-language command, hidden retry or alternative scientific merger.
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/save_native.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
constexpr uint64_t mib = uint64_t{1} << 20;
constexpr size_t count = 3;
constexpr uint64_t source_limit = 512*mib, merge_limit = 256*mib;
constexpr uint64_t preparation_limit = 128*mib, controller_limit = 32*mib;
constexpr uint64_t output_limit = 128*mib, validation_limit = 128*mib;
constexpr uint64_t aggregate_limit = 1536*mib;
struct configuration { const char* input{}; const char* output{}; bool prepared{}; uint32_t workers{1}; };
struct charge { uint64_t current{}, peak{}, scratch_peak{}, allocations{}, copies{}; };
charge observe(const memory_budget& b) noexcept {
  return {b.current(), b.peak(), b.scratch_peak(), b.allocation_count(), b.tracked_copy_bytes()};
}
bool same(charge a, charge b) noexcept {
  return a.current==b.current && a.peak==b.peak && a.scratch_peak==b.scratch_peak &&
    a.allocations==b.allocations && a.copies==b.copies;
}
load_options options(memory_budget& b) noexcept { return {.memory=&b}; }
void integer(const char* key, uint64_t value) noexcept {
  printf(" %s=%llu", key, (unsigned long long)value);
}
void budget(const char* name, const memory_budget& b) noexcept {
  printf("budget %s", name);
  integer("limit_bytes",b.limit()); integer("current_bytes",b.current()); integer("peak_bytes",b.peak());
  integer("scratch_peak_bytes",b.scratch_peak()); integer("allocations",b.allocation_count());
  integer("tracked_copy_bytes",b.tracked_copy_bytes()); putchar('\n');
}
void projection(const char* name, const merge_add_projection_work& w) noexcept {
  printf("projection %s",name);
  integer("edges",w.edges); integer("mutation_records",w.mutation_records); integer("allele_values",w.allele_values);
  integer("shared_updates",w.shared_updates); integer("copied_materializations",w.copied_materializations);
  integer("copied_builds",w.copied_builds); putchar('\n');
}
bool parse(int argc, char** argv, configuration& out) noexcept {
  bool mode{}, workers{};
  for (int i=1;i<argc;++i) {
    if (i+1==argc) return false;
    const auto* key=argv[i++]; const auto* value=argv[i];
    if (!strcmp(key,"--mode") && !mode) {
      if (strcmp(value,"serial") && strcmp(value,"prepared")) return false;
      out.prepared=!strcmp(value,"prepared"); mode=true;
    } else if (!strcmp(key,"--workers") && !workers) {
      if (strcmp(value,"1") && strcmp(value,"4")) return false;
      out.workers=!strcmp(value,"4")?4:1; workers=true;
    } else if (!strcmp(key,"--input") && !out.input && *value) out.input=value;
    else if (!strcmp(key,"--output") && !out.output && *value) out.output=value;
    else return false;
  }
  return mode && workers && out.input && out.output && (out.prepared || out.workers==1);
}
int run(const configuration& c) noexcept {
  error err{};
  const auto failed=[&]() noexcept {
    fprintf(stderr,"merge_prepare_bench: %s (code%u offset%llu)\n",err.message,
      unsigned(err.code),(unsigned long long)err.offset); return 1;
  };
  memory_budget source_memory{source_limit}, merge_memory{merge_limit};
  memory_budget preparation_memory[count]{memory_budget{preparation_limit},memory_budget{preparation_limit},memory_budget{preparation_limit}};
  memory_budget controller{controller_limit}, output_memory{output_limit}, validation_memory{validation_limit}, writer{128*1024};
  merge_preparation_report prepared[count]{}; merge_prepared_add_report imported[count]{};
  merge_preparation_batch_metrics batch{}; sampling_executor_plan runtime_plan{};
  merge_metrics merged{}; validation_metrics validated{}; native_save_metrics saved{};
  uint64_t load_ns{},initialize_ns{},runtime_prepare_ns{},preparation_ns{},ordered_add_ns{},retire_preparation_ns{};
  uint64_t retire_source_ns{},snapshot_ns{},retire_merge_ns{},validation_ns{},compute_ns{},input_ns[count]{};
  uint64_t source_nodes{},source_edges{},source_mutations{},source_current{},controller_current{},native_admission{};
  uint64_t compute_start{},retire_source_start{},retire_merge_start{};
  graph output{};
  {
    merge_dag destination{};
    {
      graph source{};
      auto start=clock_ns();
      {
        input_source input{};
        if (!input.open(c.input,{},source_memory,err) || !load_native(input.view(),options(source_memory),source,err) ||
            !finalize_graph(source,options(source_memory),err)) return failed();
      }
      load_ns=clock_ns()-start;
      source_nodes=source.nodes.size(); source_edges=source.edges.size(); source_mutations=source.mutations.size();
      const auto frozen=observe(source_memory); source_current=frozen.current;
      compute_start=clock_ns(); start=clock_ns();
      if (!destination.initialize(options(merge_memory),err)) return failed();
      initialize_ns=clock_ns()-start;
      if (c.prepared) {
        uint64_t retire_start{};
        {
          merge_preparation artifacts[count]{}; sampling_executor executor{};
          merge_preparation_job jobs[count]{};
          const sampling_batch_options plan{.memory=&controller,.workers=c.workers,.aggregate_owned_bytes=aggregate_limit};
          start=clock_ns();
          if (!sampling_executor::requirements(count,plan,runtime_plan,err) ||
              !executor.initialize(count,plan,err)) return failed();
          runtime_prepare_ns=clock_ns()-start;
          controller_current=controller.current();
          if (controller_current!=runtime_plan.owned_bytes)
            return fail(err,errc::invalid_graph,0,"runtime CURRENT differs from public requirements"),failed();
          for (size_t i=0;i<count;++i) {
            jobs[i].id=i; jobs[i].source=&source; jobs[i].output=&artifacts[i];
            jobs[i].options=options(preparation_memory[i]);
          }
          start=clock_ns();
          if (!executor.run_merge_preparation(jobs,count,batch,err)) return failed();
          preparation_ns=clock_ns()-start;
          if (!checked_add(source_current,controller_current,native_admission) ||
              !checked_add(native_admission,count*preparation_limit,native_admission) ||
              batch.aggregate_reserved_bytes!=native_admission || batch.succeeded!=count || batch.failed || batch.cancelled)
            return fail(err,errc::invalid_graph,0,"preparation CURRENT admission or joined success differs"),failed();
          start=clock_ns();
          for (size_t i=0;i<count;++i) {
            prepared[i]=jobs[i].report;
            if (!destination.add_prepared(artifacts[i],imported[i],err)) return failed();
          }
          ordered_add_ns=clock_ns()-start;
          if (!same(frozen,observe(source_memory)))
            return fail(err,errc::invalid_graph,0,"preparation/import changed frozen source ledger"),failed();
          retire_start=clock_ns();
        }
        retire_preparation_ns=clock_ns()-retire_start;
      } else {
        const auto start_all=clock_ns();
        for (size_t i=0;i<count;++i) {
          start=clock_ns(); if (!destination.add(source,err)) return failed(); input_ns[i]=clock_ns()-start;
        }
        ordered_add_ns=clock_ns()-start_all;
        if (!same(frozen,observe(source_memory)))
          return fail(err,errc::invalid_graph,0,"serial ingestion changed frozen source ledger"),failed();
      }
      retire_source_start=clock_ns();
    }
    retire_source_ns=clock_ns()-retire_source_start;
    if (source_memory.current() || controller.current() || preparation_memory[0].current() ||
        preparation_memory[1].current() || preparation_memory[2].current())
      return fail(err,errc::invalid_graph,0,"borrowed source/preparation/runtime did not retire before snapshot"),failed();
    const auto start=clock_ns();
    if (!destination.snapshot(output,options(output_memory),err)) return failed();
    snapshot_ns=clock_ns()-start; merged=destination.metrics;
    if (merged.graphs_added!=count || merged.source_nodes!=count*source_nodes || merged.source_edges!=count*source_edges)
      return fail(err,errc::invalid_graph,0,"ordered input occurrence history differs"),failed();
    retire_merge_start=clock_ns();
  }
  retire_merge_ns=clock_ns()-retire_merge_start;
  if (merge_memory.current()) return fail(err,errc::invalid_graph,0,"merger did not retire before survivor validation"),failed();
  const auto start=clock_ns();
  if (!validate_semantics(output,options(validation_memory),err,&validated)) return failed();
  validation_ns=clock_ns()-start; compute_ns=clock_ns()-compute_start;
  if (!save_native(output,c.output,writer,err,saved)) return failed();
  printf("benchmark mode=%s workers=%u count=3 storage=chain genomes=shared\n",c.prepared?"prepared":"serial",c.workers);
  printf("geometry"); integer("source_nodes",source_nodes); integer("source_edges",source_edges); integer("source_mutations",source_mutations);
  integer("output_nodes",output.nodes.size()); integer("output_edges",output.edges.size()); integer("output_mutations",output.mutations.size());
  integer("output_alleles",output.alleles.size()); integer("validated_nodes",validated.nodes_checked); integer("validated_edges",validated.edges_checked); putchar('\n');
  printf("history"); integer("graphs_added",merged.graphs_added); integer("source_nodes",merged.source_nodes); integer("source_edges",merged.source_edges);
  integer("duplicate_nodes",merged.duplicate_nodes); integer("duplicate_edges",merged.duplicate_edges); integer("add_calls",merged.add_calls);
  integer("add_successes",merged.add_successes); integer("add_failures",merged.add_failures); integer("snapshot_calls",merged.snapshot_calls); putchar('\n');
  printf("phases"); integer("load_ns",load_ns); integer("compute_ns",compute_ns); integer("initialize_ns",initialize_ns);
  integer("runtime_prepare_ns",runtime_prepare_ns); integer("preparation_ns",preparation_ns); integer("ordered_add_ns",ordered_add_ns);
  integer("retire_preparation_ns",retire_preparation_ns); integer("retire_source_ns",retire_source_ns); integer("snapshot_ns",snapshot_ns);
  integer("retire_merge_ns",retire_merge_ns); integer("validation_ns",validation_ns); integer("export_ns",saved.total_ns); putchar('\n');
  printf("admission"); integer("maximum_active_limit_bytes",source_limit+merge_limit+(c.prepared?count*preparation_limit+controller_limit:0));
  integer("aggregate_limit_bytes",aggregate_limit); integer("native_source_current_bytes",source_current);
  integer("native_controller_current_bytes",controller_current); integer("native_preparation_reserved_bytes",native_admission);
  integer("runtime_owned_bytes",runtime_plan.owned_bytes); putchar('\n');
  printf("ingestion"); integer("setup_ns",merged.add_setup_ns); integer("projection_ns",merged.add_projection_ns);
  integer("alternative_ns",merged.add_alternative_ns); integer("samples_ns",merged.add_samples_ns); integer("ranks_ns",merged.add_ranks_ns);
  integer("canonical_ns",merged.add_canonical_ns); integer("edges_ns",merged.add_edges_ns); integer("cycle_ns",merged.add_cycle_ns);
  integer("statistics_ns",merged.add_statistics_ns); integer("alternative_scanned_edges",merged.add_alternative_scanned_edges);
  integer("alternative_checks",merged.add_alternative_checks); putchar('\n');
  projection("ingest_primary",merged.add_projection_work); projection("ingest_alternative",merged.add_alternative_work);
  if (c.prepared) {
    printf("batch"); integer("workers_requested",batch.workers_requested); integer("workers_used",batch.workers_used);
    integer("submitted",batch.submitted); integer("succeeded",batch.succeeded); integer("failed",batch.failed);
    integer("cancelled",batch.cancelled); integer("reserved_bytes",batch.aggregate_reserved_bytes); integer("total_ns",batch.total_ns); putchar('\n');
  }
  for (size_t i=0;i<count;++i) {
    if (!c.prepared) { printf("serial_input"); integer("index",i); integer("total_ns",input_ns[i]); putchar('\n'); continue; }
    const auto& p=prepared[i]; const auto& a=imported[i];
    printf("prepared_input"); integer("index",i); integer("attempted",p.attempted); integer("prepared",p.prepared); integer("cancelled",p.cancelled);
    integer("source_nodes",p.source_nodes); integer("source_edges",p.source_edges); integer("alternative_scanned_edges",p.alternative_scanned_edges);
    integer("alternative_checks",p.alternative_checks); integer("projection_ns",p.projection_ns); integer("alternative_ns",p.alternative_ns);
    integer("total_ns",p.total_ns); integer("handle_payload_bytes",p.payload_bytes); integer("budget_current_bytes",p.budget_current_bytes);
    integer("budget_peak_bytes",p.budget_peak_bytes); integer("problem",uint64_t(p.problem)); integer("problem_offset",p.problem_offset); putchar('\n');
    char name[48]{}; snprintf(name,sizeof(name),"prepared%zu_primary",i); projection(name,p.projection_work);
    snprintf(name,sizeof(name),"prepared%zu_alternative",i); projection(name,p.alternative_work);
    printf("import"); integer("index",i); integer("attempted",a.attempted); integer("added",a.added);
    integer("source_nodes",a.source_nodes); integer("source_edges",a.source_edges); integer("transfer_roots",a.transfer_roots);
    integer("transfer_map_bytes",a.transfer_map_bytes); integer("transfer_ns",a.transfer_ns); integer("total_ns",a.total_ns);
    integer("problem",uint64_t(a.problem)); integer("problem_offset",a.problem_offset); putchar('\n');
  }
  budget("source",source_memory); budget("merge",merge_memory); budget("controller",controller);
  for (size_t i=0;i<count;++i) { char name[32]{}; snprintf(name,sizeof(name),"preparation%zu",i); budget(name,preparation_memory[i]); }
  budget("output",output_memory); budget("validation",validation_memory); budget("writer",writer);
  printf("export"); integer("encoded_bytes",saved.encoded_bytes); integer("bytes_written",saved.bytes_written); putchar('\n');
  return ferror(stdout)?1:0;
}
} // namespace

int main(int argc, char** argv) {
  configuration config{};
  if (!parse(argc,argv,config)) {
    fprintf(stderr,"usage: ogi_phylo_merge_prepare_bench --mode serial|prepared --workers 1|4 --input PATH --output EXCLUSIVE.pb\n");
    return 2;
  }
  return run(config);
}
