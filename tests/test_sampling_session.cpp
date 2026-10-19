#include "sampling_fixture.hpp"
#include <ogi_phylo/sampling_session.hpp>
#include <ogi_phylo/sampling_view.hpp>

using namespace sampling_test;
namespace {
int failures{};
constexpr uint32_t worker_counts[]{1,4};
void check(bool value, int line) { if (!value) { printf("sampling session assertion failed at %d\n", line); ++failures; } }
#define CHECK(value) check(bool(value), __LINE__)
bool same_sample(const graph& left, const graph& right) {
  if (left.nodes.size()!=right.nodes.size() || left.edges.size()!=right.edges.size() ||
      left.mutations.size()!=right.mutations.size() || left.alleles.size()!=right.alleles.size()) return false;
  for (uint64_t i=0;i<left.nodes.size();++i) if (left.nodes[i].source_id!=right.nodes[i].source_id) return false;
  for (uint64_t i=0;i<left.edges.size();++i) if (left.edges[i].source_id!=right.edges[i].source_id) return false;
  for (uint64_t i=0;i<left.alleles.size();++i) if (left.alleles[i]!=right.alleles[i]) return false;
  return true;
}
bool same_science(const sampling_metrics& a, const sampling_metrics& b) {
  return a.selected_nodes==b.selected_nodes && a.selected_edges==b.selected_edges &&
    a.selected_mutations==b.selected_mutations && a.selected_alleles==b.selected_alleles &&
    a.clades==b.clades && a.choice_groups==b.choice_groups && a.rng_draws==b.rng_draws &&
    a.source_edges_examined==b.source_edges_examined && a.selection_signature==b.selection_signature &&
    a.workspace_bytes==b.workspace_bytes && a.payload_copied_bytes==b.payload_copied_bytes;
}
void identity(storage_backend pool, genome_mode mode, uint32_t workers) {
  memory_budget source_memory{uint64_t{32}<<20}, controller{uint64_t{128}<<20};
  {
    graph source{}; error err{}; load_options so{.memory=&source_memory};
    CHECK(fixture(source,so,err,true)); tree_sampler ordinary{}; CHECK(ordinary.initialize(source,so,err));
    frozen_tables frozen{source}; sampling_session session{};
    sampling_session_options options{
      .graphs={.storage=pool,.genomes=mode,.force_hash_collisions=true},
      .batch={.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20},
      .waves=4,.width=4,.start=37,.seed=1979,.job_bytes=uint64_t{16}<<20};
    CHECK(session.initialize(source,options,err)); CHECK(!session.terminal()&&session.source()==&source);
    auto initial=session.metrics(); CHECK(initial.source_preparations==1&&initial.executor_preparations==1);
    CHECK(initial.preparation_budget.current==0&&initial.preparation_budget.peak>0);
    CHECK(initial.executor.workers_used==workers&&initial.executor.queue_bytes==initial.executor.queue_capacity);
    CHECK(initial.executor.control_bytes>0&&initial.runtime_virtual_bytes==initial.executor.virtual_bytes);
    const auto control_allocations=controller.allocation_count(), control_live=controller.current();
    const sampling_job* stable_jobs{}; graph* stable_graphs[4]{}; memory_budget* stable_budgets[4]{};
    uint64_t before_allocations[4]{},before_copies[4]{};
    uint64_t acquired_planned=initial.acquired_planned_bytes,acquired_reserved=initial.acquired_reserved_bytes;
    uint64_t acquired_metadata=initial.acquired_metadata_bytes,acquired_index=initial.acquired_index_bytes;
    uint64_t acquired_virtual=initial.acquired_virtual_bytes;
    for (uint64_t wave=0;wave<4;++wave) {
      CHECK(session.run_wave(err)); size_t count{}; const auto* jobs=session.last_wave(count); CHECK(count==4&&jobs);
      if (!wave) { stable_jobs=jobs; for (size_t slot=0;slot<4;++slot) {
        stable_graphs[slot]=jobs[slot].output; stable_budgets[slot]=jobs[slot].options.memory;
      }}
      CHECK(jobs==stable_jobs&&controller.allocation_count()==control_allocations&&controller.current()==control_live);
      size_t journal_count{},wave_count{}; const auto* records=session.job_journal(journal_count);
      const auto* waves=session.wave_journal(wave_count); CHECK(journal_count==(wave+1)*4&&wave_count==wave+1);
      CHECK(waves[wave].completed&&waves[wave].job_begin==wave*4&&waves[wave].job_count==4);
      CHECK(waves[wave].batch.submitted==4&&waves[wave].batch.succeeded==4&&waves[wave].batch.cancelled==0);
      for (size_t slot=0;slot<4;++slot) {
        const auto& job=jobs[slot]; const auto& record=records[wave*4+slot];
        CHECK(job.id==37+wave*4+slot&&job.status==sampling_job_status::succeeded);
        CHECK(job.output==stable_graphs[slot]&&job.options.memory==stable_budgets[slot]);
        CHECK(record.id==job.id&&record.wave==wave&&record.slot==slot&&record.status==job.status);
        CHECK(record.problem.code==errc::none&&record.output.nodes==job.output->nodes.size());
        CHECK(record.budget.current==job.options.memory->current());
        CHECK(record.budget.allocations==before_allocations[slot]+record.allocation_delta);
        CHECK(record.budget.copies==before_copies[slot]+record.copy_delta);
        memory_budget reference_memory{uint64_t{16}<<20}; graph reference{}; sampling_metrics metrics{};
        auto reference_options=job.options; reference_options.memory=&reference_memory;
        CHECK(ordinary.sample(1979,job.id,reference,reference_options,metrics,err));
        CHECK(ordinary.verify(reference,reference_options,err)&&same_sample(reference,*job.output));
        CHECK(same_science(metrics,job.sampling)&&same_science(record.sampling,job.sampling));
        CHECK(oracle_matches(source,*job.output,1979,job.id,job.sampling));
        CHECK(literal_states(*job.output,true)&&exact_payloads(source,*job.output));
        CHECK(job.validation.leaves==3&&record.validation.nodes==job.output->nodes.size());
        acquired_planned+=record.output.planned_bytes; acquired_reserved+=record.output.reserved_bytes;
        acquired_metadata+=record.output.metadata_bytes; acquired_index+=record.output.index_bytes;
        acquired_virtual+=record.output.virtual_bytes;
        // A caller consumes/export-scratches BEFORE retirement. Kernel deltas
        // exclude this work; final stable-budget observations include it once.
        { buffer<uint8_t> scratch{*job.options.memory,true}; CHECK(scratch.resize(17,err));
          memcpy(scratch.data(),"export-work-bytes",17); job.options.memory->note_copy(17); }
        before_allocations[slot]=job.options.memory->allocation_count();
        before_copies[slot]=job.options.memory->tracked_copy_bytes();
      }
      const auto m=session.metrics();
      CHECK(m.attempted_waves==wave+1&&m.completed_waves==wave+1&&m.evaluated_jobs==(wave+1)*4);
      CHECK(m.succeeded==(wave+1)*4&&m.failed==0&&m.cancelled==0);
      CHECK(m.source_preparations==1&&m.executor_preparations==1&&m.preparation_budget.current==0);
      CHECK(m.acquired_planned_bytes==acquired_planned&&m.acquired_reserved_bytes==acquired_reserved);
      CHECK(m.acquired_metadata_bytes==acquired_metadata&&m.acquired_index_bytes==acquired_index);
      CHECK(m.acquired_virtual_bytes==acquired_virtual&&m.aggregate_admission_bytes<=options.batch.aggregate_owned_bytes);
      uint64_t live=source_memory.current()+controller.current(), peaks=source_memory.peak()+controller.peak()+m.preparation_budget.peak;
      uint64_t allocations=source_memory.allocation_count()+controller.allocation_count()+m.preparation_budget.allocations;
      uint64_t copies=source_memory.tracked_copy_bytes()+controller.tracked_copy_bytes()+m.preparation_budget.copies;
      uint64_t retained_index=source.genome_storage.index_bytes(),retained_virtual=source.pool.metrics.virtual_bytes+m.runtime_virtual_bytes;
      for (size_t slot=0;slot<4;++slot) { const auto budget=session.graph_budget(slot);
        live+=budget.current;peaks+=budget.peak;allocations+=budget.allocations;copies+=budget.copies;
        retained_index+=jobs[slot].output->genome_storage.index_bytes(); retained_virtual+=jobs[slot].output->pool.metrics.virtual_bytes;
      }
      CHECK(m.owned_live_bytes==live&&m.owned_peak_upper_bound_bytes==peaks);
      CHECK(m.allocation_count==allocations&&m.tracked_copy_bytes==copies);
      CHECK(m.retained_index_bytes==retained_index&&m.retained_virtual_bytes==retained_virtual);
      CHECK(m.virtual_peak_upper_bound_bytes>=retained_virtual&&frozen.unchanged(source));
    }
    CHECK(session.terminal()); size_t before_count{}; const auto* before=session.last_wave(before_count);
    const auto* before_output=before[0].output; const auto first_node=before_output->nodes[0].source_id;
    CHECK(!session.run_wave(err)&&!session.initialize(source,options,err));
    size_t after_count{}; CHECK(session.last_wave(after_count)==before&&after_count==before_count);
    CHECK(before_output->nodes[0].source_id==first_node&&frozen.unchanged(source));
  }
  CHECK(source_memory.current()==0&&controller.current()==0&&controller.scratch_current()==0);
}
void invalid_plans_and_failure() {
  memory_budget source_memory{uint64_t{32}<<20}; graph source{}; error err{};
  load_options so{.memory=&source_memory}; CHECK(fixture(source,so,err)); frozen_tables frozen{source};
  for (unsigned variant=0;variant<15;++variant) {
    memory_budget control{uint64_t{32}<<20}; sampling_session session{};
    sampling_session_options options{.batch={.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20},
      .job_bytes=uint64_t{16}<<20};
    if(variant==0)options.width=0;
    if(variant==1)options.waves=65;
    if(variant==2)options.width=65;
    if(variant==3)options.start=__UINT64_MAX__-14;
    if(variant==4)options.batch.workers=0;
    if(variant==5)options.batch.memory=nullptr;
    if(variant==6)options.graphs.memory=&source_memory;
    if(variant==7)options.batch.aggregate_owned_bytes=1;
    if(variant==8)options.job_bytes=__UINT64_MAX__;
    if(variant==9)options.batch.maximum_frame_bytes=__UINT64_MAX__;
    if(variant==10)options.graphs.workers=0;
    if(variant==11)options.job_bytes=0;
    if(variant==12)options.batch.worker_stack_bytes=0;
    if(variant==13)options.graphs.storage=storage_backend(999);
    if(variant==14)options.graphs.genomes=genome_mode(999);
    const auto allocations=control.allocation_count(); CHECK(!session.initialize(source,options,err));
    CHECK(session.terminal()&&control.allocation_count()==allocations&&control.current()==0);
    CHECK(!session.run_wave(err)&&frozen.unchanged(source));
  }
  // Valid setup, actual kernel quota failure: outcomes are joined and terminal.
  for (uint32_t workers: worker_counts) {
    memory_budget control{uint64_t{32}<<20}; sampling_session session{};
    sampling_session_options options{.batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20},
      .job_bytes=128};
    CHECK(session.initialize(source,options,err)); CHECK(!session.run_wave(err)&&session.terminal());
    auto m=session.metrics(); CHECK(m.failed==4&&m.succeeded==0&&m.cancelled==0);
    size_t count{}; const auto* jobs=session.last_wave(count); CHECK(count==4);
    for(size_t slot=0;slot<count;++slot) CHECK(jobs[slot].status==sampling_job_status::failed&&jobs[slot].problem.code==errc::resource_limit);
    const auto* before=jobs; CHECK(!session.run_wave(err)&&session.last_wave(count)==before);
  }
  CHECK(frozen.unchanged(source));
}
void cancellation() {
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  load_options so{.memory=&source_memory};CHECK(fixture(source,so,err));frozen_tables frozen{source};
  for (bool before_initialize:booleans) {
    memory_budget control{uint64_t{32}<<20};ogi::stop_source stop{};
    sampling_session_options options{.batch={.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20,
      .cancellation=stop.get_token()},.job_bytes=uint64_t{16}<<20};
    {
      sampling_session session{};
      if(before_initialize) { CHECK(stop.request_stop());CHECK(!session.initialize(source,options,err)); }
      else {
        CHECK(session.initialize(source,options,err)&&session.run_wave(err));
        size_t prior_count{};const auto* prior=session.job_journal(prior_count);CHECK(prior_count==4);
        const auto prior_first=prior[0];CHECK(stop.request_stop());CHECK(!session.run_wave(err));
        const auto m=session.metrics();CHECK(m.attempted_waves==2&&m.completed_waves==1&&m.succeeded==4&&m.cancelled==4&&m.failed==0);
        size_t count{};const auto* records=session.job_journal(count);CHECK(count==8);
        CHECK(records[0].id==prior_first.id&&records[0].sampling.selection_signature==prior_first.sampling.selection_signature);
        for(size_t i=4;i<8;++i)CHECK(records[i].status==sampling_job_status::cancelled&&records[i].id==i);
        CHECK(!session.run_wave(err));
      }
      CHECK(session.terminal()&&frozen.unchanged(source));
    }
    CHECK(control.current()==0&&control.scratch_current()==0);
  }
}
void later_wave_quota_failure() {
  memory_budget source_memory{uint64_t{32}<<20}; graph source{}; error err{};
  load_options source_options{.memory=&source_memory}; CHECK(fixture(source,source_options,err));
  tree_sampler ordinary{}; CHECK(ordinary.initialize(source,source_options,err)); frozen_tables frozen{source};
  // Calibrate ONLY this finite unit fixture, not a benchmark recipe. The three
  // alternative tree sizes have different exact chain/copied budget peaks.
  // Find two fitting first-wave IDs, then one larger job plus a fitting sibling.
  constexpr size_t search_bound=128;
  uint64_t peaks[search_bound]{}, first=__UINT64_MAX__, quota{};
  for(size_t id=0;id<search_bound;++id) {
    memory_budget memory{uint64_t{16}<<20}; graph output{}; sampling_metrics metrics{};
    load_options options{.memory=&memory,.storage=storage_backend::chain,
      .genomes=genome_mode::copied,.force_hash_collisions=true};
    CHECK(ordinary.sample(1979,id,output,options,metrics,err));
    CHECK(ordinary.verify(output,options,err)); peaks[id]=memory.peak();
    if(id<3)continue;
    const auto begin=id-3;
    auto fitting=peaks[begin]>peaks[begin+1]?peaks[begin]:peaks[begin+1];
    if(peaks[begin+3]>fitting)fitting=peaks[begin+3];
    if(peaks[begin+2]>fitting) { first=begin;quota=fitting;break; }
  }
  CHECK(first!=__UINT64_MAX__&&quota>0);
  if(first==__UINT64_MAX__)return;
  for(uint32_t workers:worker_counts) {
    memory_budget controller{uint64_t{32}<<20};
    {
      sampling_session session{};
      sampling_session_options options{
        .graphs={.storage=storage_backend::chain,.genomes=genome_mode::copied,.force_hash_collisions=true},
        .batch={.memory=&controller,.workers=workers,.aggregate_owned_bytes=uint64_t{128}<<20},
        .waves=3,.width=2,.start=first,.seed=1979,.job_bytes=quota};
      CHECK(session.initialize(source,options,err)&&session.run_wave(err));
      size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==2);
      const auto* stable_jobs=jobs;graph* stable_outputs[2]{jobs[0].output,jobs[1].output};
      memory_budget* stable_budgets[2]{jobs[0].options.memory,jobs[1].options.memory};
      const auto* records=session.job_journal(count);CHECK(count==2);
      sampling_session_job_record prior[2]{};memcpy(prior,records,sizeof(prior));
      CHECK(!session.run_wave(err)&&err.code==errc::resource_limit&&session.terminal());
      const auto m=session.metrics();
      CHECK(m.attempted_waves==2&&m.completed_waves==1&&m.evaluated_jobs==4);
      CHECK(m.succeeded==3&&m.failed==1&&m.cancelled==0);
      records=session.job_journal(count);CHECK(count==4&&memcmp(prior,records,sizeof(prior))==0);
      CHECK(records[2].id==first+2&&records[2].status==sampling_job_status::failed);
      CHECK(records[2].problem.code==errc::resource_limit);
      CHECK(records[3].id==first+3&&records[3].status==sampling_job_status::succeeded);
      jobs=session.last_wave(count);CHECK(count==2&&jobs==stable_jobs);
      for(size_t slot=0;slot<count;++slot) {
        CHECK(jobs[slot].output==stable_outputs[slot]&&jobs[slot].options.memory==stable_budgets[slot]);
        CHECK(jobs[slot].status!=sampling_job_status::pending&&jobs[slot].status!=sampling_job_status::running);
      }
      CHECK(jobs[0].status==sampling_job_status::failed&&jobs[1].status==sampling_job_status::succeeded);
      CHECK(oracle_matches(source,*jobs[1].output,1979,first+3,jobs[1].sampling));
      CHECK(literal_states(*jobs[1].output,false)&&exact_payloads(source,*jobs[1].output));
      const auto* waves=session.wave_journal(count);CHECK(count==2&&waves[0].completed&&!waves[1].completed);
      CHECK(waves[1].batch.failed==1&&waves[1].batch.succeeded==1&&waves[1].problem.code==errc::resource_limit);
      CHECK(!session.run_wave(err)&&session.metrics().attempted_waves==2);
      records=session.job_journal(count);CHECK(count==4&&memcmp(prior,records,sizeof(prior))==0);
      CHECK(session.last_wave(count)==stable_jobs&&count==2&&frozen.unchanged(source));
    }
    CHECK(controller.current()==0&&controller.scratch_current()==0);
  }
}
bool same_consumer(const sampling_consumer_metrics& a, const sampling_consumer_metrics& b) {
  return a.nodes==b.nodes&&a.edges==b.edges&&a.leaves==b.leaves&&a.samples==b.samples&&
    a.annotations==b.annotations&&a.mutations==b.mutations&&a.alleles==b.alleles&&
    a.text_bytes==b.text_bytes&&a.genome_entries==b.genome_entries&&a.signature==b.signature;
}
void view_session_identity(storage_backend backing, genome_mode genomes, uint32_t workers,
                            sampling_output_mode mode) {
  memory_budget source_memory{uint64_t{32}<<20}, control{uint64_t{128}<<20};
  {
    graph source{};error err{};load_options source_options{.memory=&source_memory};
    CHECK(fixture(source,source_options,err,true));
    tree_sampler ordinary{};CHECK(ordinary.initialize(source,source_options,err));
    frozen_tables frozen{source};
    sampling_session session{};
    sampling_session_options options{
      .graphs={.storage=backing,.genomes=genomes,.force_hash_collisions=true},
      .batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20},
      .waves=4,.width=4,.start=37,.seed=1979,.job_bytes=uint64_t{16}<<20,.mode=mode,.consume=true};
    CHECK(session.initialize(source,options,err));
    const auto initial=session.metrics();
    uint64_t acquired_plan=initial.acquired_planned_bytes,acquired_reserved=initial.acquired_reserved_bytes;
    uint64_t acquired_metadata=initial.acquired_metadata_bytes,acquired_index=initial.acquired_index_bytes;
    uint64_t acquired_virtual=initial.acquired_virtual_bytes;
    const auto controller_allocations=control.allocation_count(),controller_live=control.current();
    const sampling_job* stable_jobs{};sampled_tree_view* stable_views[4]{};graph* stable_outputs[4]{};
    memory_budget* stable_budgets[4]{};uint64_t prior_allocations[4]{},prior_copies[4]{};
    for(uint64_t wave=0;wave<4;++wave) {
      CHECK(session.run_wave(err));size_t count{},history_count{};
      const auto* jobs=session.last_wave(count);const auto* records=session.job_journal(history_count);
      CHECK(count==4&&history_count==(wave+1)*4);
      if(!wave) { stable_jobs=jobs;for(size_t slot=0;slot<4;++slot) {
        stable_views[slot]=jobs[slot].view;stable_outputs[slot]=jobs[slot].output;
        stable_budgets[slot]=jobs[slot].options.memory;
      }}
      CHECK(jobs==stable_jobs&&control.allocation_count()==controller_allocations&&control.current()==controller_live);
      for(size_t slot=0;slot<count;++slot) {
        const auto& job=jobs[slot];const auto& record=records[wave*4+slot];
        CHECK(job.status==sampling_job_status::succeeded&&job.mode==mode&&job.consume);
        CHECK(job.view==stable_views[slot]&&job.output==stable_outputs[slot]&&job.options.memory==stable_budgets[slot]);
        CHECK(job.id==37+wave*4+slot&&record.mode==mode&&record.id==job.id);
        CHECK(record.budget.allocations==prior_allocations[slot]+record.allocation_delta);
        CHECK(record.budget.copies==prior_copies[slot]+record.copy_delta);
        memory_budget reference_memory{uint64_t{16}<<20};graph reference{};sampling_metrics metrics{};
        auto reference_options=job.options;reference_options.memory=&reference_memory;
        CHECK(ordinary.sample(1979,job.id,reference,reference_options,metrics,err));
        CHECK(ordinary.verify(reference,reference_options,err));
        sampling_consumer_metrics consumed{};CHECK(consume_sample(reference,consumed,err));
        CHECK(same_consumer(job.consumer,consumed)&&same_consumer(record.consumer,consumed));
        CHECK(job.validation.leaves==3&&job.consumer.genome_entries>0);
        if(mode==sampling_output_mode::owned) {
          CHECK(!job.view&&job.output&&same_sample(*job.output,reference));
          CHECK(record.view.nodes==0&&record.view.planned_bytes==0&&job.view_stage.owned_live_bytes==0);
        } else {
          CHECK(job.view&&job.view->usable()&&job.view->source()==&source&&job.view->memory()==job.options.memory);
          CHECK(job.view->seed()==1979&&job.view->logical_id()==job.id);
          CHECK(job.view->node_count()==reference.nodes.size()&&job.view->edge_count()==reference.edges.size());
          for(uint64_t i=0;i<reference.nodes.size();++i)
            CHECK(job.view->source_node_id(i)==uint64_t(reference.nodes[i].source_id));
          for(uint64_t i=0;i<reference.edges.size();++i)
            CHECK(job.view->source_edge_id(i)==uint64_t(reference.edges[i].source_id));
          sampling_consumer_metrics direct{};CHECK(consume_sample(*job.view,direct,err));
          CHECK(same_consumer(direct,consumed));
          CHECK(job.sampling.payload_copied_bytes==0&&job.projection_validation.leaves==3);
          CHECK(job.projection_validation.genome.branch_visits==0&&job.projection_validation.semantics_ns==0);
          CHECK(record.view.nodes==job.view->node_count()&&record.view.edges==job.view->edge_count());
          CHECK(record.view.index_bytes==0&&job.view_stage.owned_live_bytes>0);
          CHECK(job.view_stage.allocations+job.materialization_stage.allocations==record.allocation_delta);
          CHECK(job.view_stage.copies+job.materialization_stage.copies==record.copy_delta);
          CHECK(job.view_stage.owned_live_bytes+job.materialization_stage.owned_live_bytes==record.budget.current);
          if(mode==sampling_output_mode::source_view) {
            CHECK(!job.output&&record.output.nodes==0&&record.output.virtual_bytes==0);
            CHECK(record.copy_delta==0&&job.materialization.payload_copied_bytes==0);
          } else {
            CHECK(job.output&&same_sample(*job.output,reference)&&exact_payloads(source,*job.output));
            CHECK(job.materialization.payload_copied_bytes==metrics.payload_copied_bytes);
            CHECK(job.materialization_stage.owned_live_bytes>0&&record.output.nodes==reference.nodes.size());
          }
        }
        acquired_plan+=record.output.planned_bytes+record.view.planned_bytes;
        acquired_reserved+=record.output.reserved_bytes+record.view.reserved_bytes;
        acquired_metadata+=record.output.metadata_bytes+record.view.metadata_bytes;
        acquired_index+=record.output.index_bytes+record.view.index_bytes;
        acquired_virtual+=record.output.virtual_bytes+record.view.virtual_bytes;
        prior_allocations[slot]=record.budget.allocations;prior_copies[slot]=record.budget.copies;
      }
      const auto m=session.metrics();
      CHECK(m.source_preparations==1&&m.executor_preparations==1&&m.succeeded==(wave+1)*4);
      CHECK(m.acquired_planned_bytes==acquired_plan&&m.acquired_reserved_bytes==acquired_reserved);
      CHECK(m.acquired_metadata_bytes==acquired_metadata&&m.acquired_index_bytes==acquired_index);
      CHECK(m.acquired_virtual_bytes==acquired_virtual);
      uint64_t live=source_memory.current()+control.current(),virtual_live=source.pool.metrics.virtual_bytes+m.runtime_virtual_bytes;
      uint64_t copies=source_memory.tracked_copy_bytes()+control.tracked_copy_bytes()+m.preparation_budget.copies;
      for(size_t slot=0;slot<count;++slot) {
        live+=session.graph_budget(slot).current;copies+=session.graph_budget(slot).copies;
        if(jobs[slot].view)virtual_live+=jobs[slot].view->pool_metrics().virtual_bytes;
        if(jobs[slot].output)virtual_live+=jobs[slot].output->pool.metrics.virtual_bytes;
      }
      CHECK(m.owned_live_bytes==live&&m.retained_virtual_bytes==virtual_live&&m.tracked_copy_bytes==copies);
      CHECK(frozen.unchanged(source));
    }
    size_t count{};const auto* jobs=session.last_wave(count);const auto first=jobs[0].sampling.selection_signature;
    CHECK(session.terminal()&&!session.run_wave(err));
    CHECK(session.last_wave(count)==jobs&&count==4&&jobs[0].sampling.selection_signature==first);
  }
  CHECK(control.current()==0&&source_memory.current()==0);
}
void view_session_failure_and_cancel() {
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  load_options source_options{.memory=&source_memory};CHECK(fixture(source,source_options,err));frozen_tables frozen{source};
  constexpr sampling_output_mode view_modes[]{sampling_output_mode::source_view,sampling_output_mode::view_materialized};
  for(auto mode:view_modes) {
    for(bool cancel:booleans) {
      memory_budget control{uint64_t{32}<<20};ogi::stop_source stop{};
      {
        sampling_session session{};
        sampling_session_options options{
          .batch={.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20,.cancellation=stop.get_token()},
          .waves=3,.width=2,.job_bytes=cancel?uint64_t{16}<<20:128,.mode=mode};
        CHECK(session.initialize(source,options,err));
        if(cancel) { CHECK(session.run_wave(err));CHECK(stop.request_stop()); }
        CHECK(!session.run_wave(err)&&session.terminal());
        const auto m=session.metrics();CHECK(m.attempted_waves==(cancel?2u:1u));
        CHECK(m.cancelled==(cancel?2u:0u)&&m.failed==(cancel?0u:2u));
        size_t count{};const auto* jobs=session.last_wave(count);CHECK(count==2);
        for(size_t slot=0;slot<count;++slot) {
          CHECK(jobs[slot].view&&jobs[slot].mode==mode);
          CHECK(jobs[slot].status==(cancel?sampling_job_status::cancelled:sampling_job_status::failed));
        }
        const auto* before=jobs;CHECK(!session.run_wave(err)&&session.last_wave(count)==before);
      }
      CHECK(control.current()==0&&frozen.unchanged(source));
    }
  }
  memory_budget control{uint64_t{32}<<20};sampling_session session{};
  sampling_session_options options{.batch={.memory=&control,.aggregate_owned_bytes=uint64_t{128}<<20},
    .job_bytes=uint64_t{16}<<20,.mode=sampling_output_mode(99)};
  CHECK(!session.initialize(source,options,err)&&control.allocation_count()==0);
}
void view_batch_preflight() {
  memory_budget source_memory{uint64_t{32}<<20};graph source{};error err{};
  load_options source_options{.memory=&source_memory};CHECK(fixture(source,source_options,err));
  tree_sampler sampler{};CHECK(sampler.initialize(source,source_options,err));frozen_tables frozen{source};
  for(unsigned variant=0;variant<9;++variant) {
    memory_budget control{uint64_t{32}<<20},first{uint64_t{16}<<20},second{uint64_t{16}<<20};
    sampling_executor executor{};
    sampling_batch_options options{.memory=&control,.workers=4,.aggregate_owned_bytes=uint64_t{128}<<20};
    CHECK(executor.initialize(2,options,err));
    graph outputs[2]{};sampled_tree_view views[2]{};
    sampling_job jobs[2]{
      {.id=0,.output=&outputs[0],.options={.memory=&first},.view=&views[0],.mode=sampling_output_mode::view_materialized},
      {.id=1,.output=&outputs[1],.options={.memory=&second},.view=&views[1],.mode=sampling_output_mode::view_materialized}};
    if(variant==0)jobs[1].view=jobs[0].view;
    if(variant==1)jobs[1].options.memory=jobs[0].options.memory;
    if(variant==2)jobs[0].output=&source;
    if(variant==3)jobs[0].view=nullptr;
    if(variant==4)jobs[0].mode=sampling_output_mode(99);
    if(variant==5)jobs[0].mode=sampling_output_mode::source_view; // Must have null graph output.
    if(variant==6)jobs[0].mode=sampling_output_mode::owned; // Must have null view output.
    if(variant==7)jobs[0].view=reinterpret_cast<sampled_tree_view*>(&source);
    if(variant==8)jobs[0].view=reinterpret_cast<sampled_tree_view*>(&outputs[0]);
    const auto control_allocations=control.allocation_count();sampling_batch_metrics metrics{};
    CHECK(!executor.run(sampler,1979,jobs,2,metrics,err));
    CHECK(err.code==errc::invalid_graph&&metrics.submitted==0&&control.allocation_count()==control_allocations);
    CHECK(jobs[0].status==sampling_job_status::pending&&jobs[1].status==sampling_job_status::pending);
    CHECK(first.current()==0&&second.current()==0&&frozen.unchanged(source));
  }
}
}  // namespace
int main() {
  for(auto pool:pools)for(auto mode:modes)for(uint32_t workers: worker_counts)identity(pool,mode,workers);
  // Repeated pool reuse is also covered by the full TSan profile.
  for(unsigned repeat=0;repeat<12;++repeat)identity(storage_backend::chain,genome_mode::shared,4);
  invalid_plans_and_failure();cancellation();later_wave_quota_failure();
  constexpr sampling_output_mode output_modes[]{sampling_output_mode::owned,sampling_output_mode::source_view,
    sampling_output_mode::view_materialized};
  for(auto backing:pools)for(auto genomes:modes)for(auto workers:worker_counts)for(auto mode:output_modes)
    view_session_identity(backing,genomes,workers,mode);
  view_session_failure_and_cancel();view_batch_preflight();
  if(!failures)printf("sampling persistent-session identity/lifetime/admission tests passed\n");
  return failures?1:0;
}
