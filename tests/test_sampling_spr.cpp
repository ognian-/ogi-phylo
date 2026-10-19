#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
int failures{};
void check(bool value, int line) { if (!value) { printf("sampled SPR assertion failed at %d\n", line); ++failures; } }
#define CHECK(value) check(bool(value), __LINE__)
constexpr storage_backend pools[]{storage_backend::chain, storage_backend::cdra};
constexpr genome_mode genomes[]{genome_mode::shared, genome_mode::copied};
constexpr uint32_t worker_counts[]{1,4};
constexpr bool cancellations[]{false,true};
constexpr sampling_output_mode modes[]{sampling_output_mode::owned, sampling_output_mode::source_view,
                                      sampling_output_mode::view_materialized};
bool fixture(graph& g, memory_budget& memory, error& err) {
  load_options options{.memory=&memory};
  if (!g.initialize({.nodes=5,.edges=4,.mutations=4,.alleles=4,.strings=7,.samples=3},options,err)) return false;
  for (uint64_t i=0;i<7;++i) g.strings[i]=uint8_t("ACGTabc"[i]);
  g.reference_sequence={0,4};
  for (uint64_t i=0;i<5;++i) {
    g.nodes[i].source_id=int64_t(900+13*i);
    if (i>=2) {
      g.samples[i-2]={i+2,1}; g.nodes[i].samples_begin=i-2; g.nodes[i].sample_count=1;
      g.nodes[i].compat_sample_present=true; g.nodes[i].compat_sample={i+2,1};
    }
  }
  for (uint64_t e=0;e<4;++e) {
    g.edges[e]={.source_id=int64_t(700+e),.parent=e?uint64_t{1}:uint64_t{0},.child=e+1,.clade=e?e-1:0,
      .mutation_begin=e,.mutation_count=1,.weight=float(e+1)};
    g.mutations[e]={.position=int32_t(e+1),.parent=int32_t(e),.alleles_begin=e,.allele_count=1};
    g.alleles[e]=int32_t((e+1)%4);
  }
  return finalize_graph(g,options,err);
}
sampling_session_options options(memory_budget& controller, storage_backend backing,
                                  genome_mode genome, sampling_output_mode mode, uint32_t workers=4) {
  return {.graphs={.storage=backing,.genomes=genome},
    .batch={.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20},
    .waves=2,.width=4,.start=12,.seed=1979,.job_bytes=uint64_t{8}<<20,
    .mode=mode,.consume=true,.spr_enabled=true};
}
void destroy(graph* graphs, size_t count) {
  for (size_t i=0;i<count;++i) { graphs[i].~graph(); ::new (static_cast<void*>(graphs+i)) graph{}; }
}
bool same_move(const spr_result& a, const spr_result& b) {
  if (a.src!=b.src || a.dst!=b.dst || a.old_parent!=b.old_parent ||
      a.old_destination_parent!=b.old_destination_parent || a.new_parent!=b.new_parent ||
      a.bridge_child!=b.bridge_child || a.suppressed!=b.suppressed ||
      a.removed_count!=b.removed_count || a.new_count!=b.new_count) return false;
  for (uint32_t i=0;i<a.removed_count;++i) if (a.removed_edges[i]!=b.removed_edges[i]) return false;
  for (uint32_t i=0;i<a.new_count;++i) if (a.new_edges[i]!=b.new_edges[i]) return false;
  return true;
}
uint64_t expected_consumer[2][4]{};
spr_result expected_moves[2][4][4]{};
uint64_t expected_rng[2][4]{};
void identity(storage_backend backing, genome_mode genome, sampling_output_mode mode, uint32_t workers,
              bool reference) {
  memory_budget source_memory{uint64_t{16}<<20}, controller{uint64_t{64}<<20};
  {
    graph source{}; error err{}; CHECK(fixture(source,source_memory,err));
    const auto source_live=source_memory.current(), source_allocations=source_memory.allocation_count();
    const auto source_copies=source_memory.tracked_copy_bytes(); sampling_consumer_metrics before{},after{};
    CHECK(consume_sample(source,before,err));
    sampling_session session{}; graph outputs[4]{}; spr_result moves[4][4]{}; sampling_spr_job records[4]{};
    CHECK(session.initialize(source,options(controller,backing,genome,mode,workers),err));
    const auto allocated=controller.allocation_count(), control_live=controller.current();
    const auto runtime=session.metrics().executor;
    sampling_spr_options algorithm{}; sampling_spr_batch_metrics batch{};
    records[0].allocation_delta=777;
    CHECK(!session.spr_wave(algorithm,records,4,batch,err)); CHECK(!batch.started&&records[0].allocation_delta==777);
    for (uint64_t wave=0;wave<2;++wave) {
      CHECK(session.run_wave(err)); size_t count{},journal_count{};
      const auto* jobs=session.last_wave(count); const auto* journal=session.job_journal(journal_count);
      CHECK(count==4&&journal_count==(wave+1)*4); const auto first_record=journal[wave*4];
      if (!wave) { CHECK(!session.run_wave(err)); CHECK(!session.terminal()); }
      uint64_t baseline[4]{};
      for (size_t i=0;i<4;++i) {
        records[i]={.snapshot=outputs+i,.moves=moves[i],.move_capacity=4};
        baseline[i]=jobs[i].options.memory->current();
      }
      records[0].allocation_delta=777;
      auto invalid=algorithm; invalid.moves=65;
      CHECK(!session.spr_wave(invalid,records,4,batch,err)); CHECK(!batch.started&&records[0].allocation_delta==777);
      CHECK(session.spr_wave(algorithm,records,4,batch,err));
      CHECK(batch.started&&batch.workers_requested==workers&&batch.workers_used==workers&&
        batch.submitted==4&&batch.succeeded==4&&!batch.failed&&!batch.cancelled&&batch.total_ns);
      for (size_t i=0;i<4;++i) {
        const auto& record=records[i]; CHECK(record.sample==jobs+i&&record.status==sampling_job_status::succeeded);
        CHECK(record.completed_moves==4&&record.spr.accepted==4&&record.snapshot->finalized&&record.total_ns);
        CHECK(record.consumer.nodes==outputs[i].nodes.size()&&record.consumer.leaves==3);
        CHECK(record.initialize_ns+record.moves_ns+record.validation_ns+record.snapshot_ns+
          record.verification_ns+record.consumer_ns<=record.total_ns);
        CHECK(record.allocation_delta&&!jobs[i].options.memory->scratch_current());
        if (reference) {
          expected_consumer[wave][i]=record.consumer.signature; expected_rng[wave][i]=record.final_rng_state;
          for (size_t m=0;m<4;++m) expected_moves[wave][i][m]=moves[i][m];
        } else {
          CHECK(record.consumer.signature==expected_consumer[wave][i]&&record.final_rng_state==expected_rng[wave][i]);
          for (size_t m=0;m<4;++m) CHECK(same_move(moves[i][m],expected_moves[wave][i][m]));
        }
      }
      CHECK(!memcmp(journal+wave*4,&first_record,sizeof(first_record)));
      const auto completed=records[0]; CHECK(!session.spr_wave(algorithm,records,4,batch,err));
      CHECK(!batch.started&&records[0].total_ns==completed.total_ns);
      destroy(outputs,4);
      for (size_t i=0;i<4;++i) CHECK(jobs[i].options.memory->current()==baseline[i]);
      const auto metrics=session.metrics(); CHECK(metrics.source_preparations==1&&metrics.executor_preparations==1);
      CHECK(metrics.executor.control_bytes==runtime.control_bytes&&metrics.executor.frame_bytes==runtime.frame_bytes&&
        metrics.executor.scope_bytes==runtime.scope_bytes&&metrics.executor.virtual_bytes==runtime.virtual_bytes);
      CHECK(controller.allocation_count()==allocated&&controller.current()==control_live);
    }
    CHECK(session.terminal()); CHECK(consume_sample(source,after,err)); CHECK(before.signature==after.signature);
    CHECK(source_memory.current()==source_live&&source_memory.allocation_count()==source_allocations&&
      source_memory.tracked_copy_bytes()==source_copies);
  }
  CHECK(!source_memory.current()&&!controller.current());
}
void preflight() {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{64}<<20};
  graph source{}; error err{}; CHECK(fixture(source,source_memory,err));
  sampling_session session{}; graph output[4]{}; spr_result moves[4][4]{}; sampling_spr_job records[4]{};
  auto requested=options(controller,storage_backend::chain,genome_mode::shared,sampling_output_mode::source_view);
  requested.batch.aggregate_owned_bytes=uint64_t{48}<<20;
  CHECK(session.initialize(source,requested,err)); CHECK(session.run_wave(err));
  size_t count{},jc{},wc{}; const auto* jobs=session.last_wave(count);
  const auto* journal=session.job_journal(jc); const auto* waves=session.wave_journal(wc);
  const auto job_copy=journal[0]; const auto wave_copy=waves[0];
  sampling_spr_options algorithm{}; sampling_spr_batch_metrics batch{};
  auto reset=[&] { for (size_t i=0;i<4;++i) records[i]={.snapshot=output+i,.moves=moves[i],.move_capacity=4};
    records[0].allocation_delta=777; };
  reset();
  CHECK(!session.spr_wave(algorithm,reinterpret_cast<sampling_spr_job*>(const_cast<sampling_job*>(jobs)),4,batch,err));
  CHECK(!batch.started&&!session.terminal());
  CHECK(!session.spr_wave(algorithm,reinterpret_cast<sampling_spr_job*>(const_cast<sampling_session_job_record*>(journal)),4,batch,err));
  CHECK(!session.spr_wave(algorithm,reinterpret_cast<sampling_spr_job*>(const_cast<sampling_session_wave_record*>(waves)),4,batch,err));
  CHECK(!memcmp(journal,&job_copy,sizeof(job_copy))&&!memcmp(waves,&wave_copy,sizeof(wave_copy)));
  records[0].snapshot=&source; CHECK(!session.spr_wave(algorithm,records,4,batch,err));
  CHECK(!batch.started&&records[0].allocation_delta==777); reset();
  records[1].snapshot=records[0].snapshot; CHECK(!session.spr_wave(algorithm,records,4,batch,err)); reset();
  records[1].moves=records[0].moves; CHECK(!session.spr_wave(algorithm,records,4,batch,err)); reset();
  records[0].moves=reinterpret_cast<spr_result*>(records); CHECK(!session.spr_wave(algorithm,records,4,batch,err)); reset();
  records[0].moves=reinterpret_cast<spr_result*>(const_cast<sampling_session_job_record*>(journal));
  CHECK(!session.spr_wave(algorithm,records,4,batch,err)); reset();
  records[0].move_capacity=__SIZE_MAX__; CHECK(!session.spr_wave(algorithm,records,4,batch,err));
  CHECK(err.code==errc::overflow&&!batch.started); reset();
  auto* held=controller.allocate(size_t(uint64_t{20}<<20),err); CHECK(held);
  CHECK(!session.spr_wave(algorithm,records,4,batch,err));
  CHECK(err.code==errc::resource_limit&&!batch.started&&records[0].allocation_delta==777&&!session.terminal());
  controller.deallocate(held); CHECK(session.spr_wave(algorithm,records,4,batch,err)); destroy(output,4);
  CHECK(session.run_wave(err)); reset(); auto zero=algorithm; zero.moves=0;
  for (auto& record:records) { record.moves=nullptr; record.move_capacity=0; }
  CHECK(session.spr_wave(zero,records,4,batch,err));
  for (const auto& record:records) CHECK(!record.completed_moves&&record.spr.accepted==0&&record.consumer.leaves==3);
  destroy(output,4);
}
void failures_and_cancel(storage_backend backing, bool cancel) {
  memory_budget source_memory{uint64_t{16}<<20},controller{uint64_t{64}<<20}; graph source{}; error err{};
  CHECK(fixture(source,source_memory,err)); ogi::stop_source stopping{};
  sampling_session session{}; graph output[4]{}; spr_result moves[4][4]{}; sampling_spr_job records[4]{};
  auto requested=options(controller,backing,genome_mode::shared,sampling_output_mode::source_view);
  requested.batch.cancellation=stopping.get_token(); CHECK(session.initialize(source,requested,err)); CHECK(session.run_wave(err));
  size_t count{}; const auto* jobs=session.last_wave(count); void* held{};
  for (size_t i=0;i<4;++i) records[i]={.snapshot=output+i,.moves=moves[i],.move_capacity=4};
  records[3].total_ns=888; records[3].copy_delta=999;
  if (cancel) CHECK(stopping.request_stop());
  else { auto& memory=*jobs[0].options.memory; held=memory.allocate(size_t(memory.limit()-memory.current()-32),err); CHECK(held); }
  sampling_spr_options algorithm{}; sampling_spr_batch_metrics batch{};
  CHECK(!session.spr_wave(algorithm,records,4,batch,err)); CHECK(batch.started&&session.terminal());
  if (cancel) {
    CHECK(!batch.succeeded&&!batch.failed&&batch.cancelled==4);
    for (const auto& record:records) CHECK(record.status==sampling_job_status::cancelled&&!record.total_ns&&!record.copy_delta);
  } else {
    CHECK(batch.failed==1&&batch.succeeded==3&&!batch.cancelled&&batch.submitted==4);
    CHECK(records[0].status==sampling_job_status::failed&&records[0].problem.code==errc::resource_limit);
    CHECK(err.code==records[0].problem.code);
    for (size_t i=1;i<4;++i) CHECK(records[i].status==sampling_job_status::succeeded&&output[i].finalized);
    jobs[0].options.memory->deallocate(held);
  }
  for (size_t i=0;i<4;++i) CHECK(jobs[i].status==sampling_job_status::succeeded&&!jobs[i].options.memory->scratch_current());
  CHECK(!session.run_wave(err)&&!session.spr_wave(algorithm,records,4,batch,err)); destroy(output,4);
}
} // namespace
int main() {
  identity(storage_backend::chain,genome_mode::shared,sampling_output_mode::owned,1,true);
  for (auto backing:pools) for (auto genome:genomes) for (auto mode:modes) for (auto workers:worker_counts)
    identity(backing,genome,mode,workers,false);
  preflight(); for (auto backing:pools) for (bool cancel:cancellations) failures_and_cancel(backing,cancel);
  return failures?1:0;
}
