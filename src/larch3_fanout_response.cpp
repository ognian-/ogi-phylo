#include "larch3_fanout_response.hpp"
#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
struct number { const char* name; uint64_t value; };
bool budget_valid(const resident_parallel_budget_totals& b,uint64_t lanes,uint64_t cap) noexcept {
  uint64_t limit{};
  return (!b.owners || b.owners==lanes)&&checked_mul(b.owners,cap,limit)&&b.limit_bytes==limit&&
    !b.current_bytes&&b.peak_upper_bound_bytes<=limit&&b.scratch_peak_upper_bound_bytes<=limit&&
    (b.owners||(!b.allocations&&!b.tracked_copy_bytes));
}
template<class B> bool batch_empty(const B& b) noexcept {
  return !b.started&&!b.workers_requested&&!b.workers_used&&!b.submitted&&!b.succeeded&&!b.failed&&
    !b.cancelled&&!b.aggregate_reserved_bytes&&!b.total_ns;
}
template<class B> bool batch_valid(const B& b,uint64_t count,uint64_t submitted,
    uint64_t succeeded,uint64_t failed,uint64_t cancelled) noexcept {
  uint64_t finished{};
  return b.workers_requested<=64&&b.workers_used<=b.workers_requested&&b.workers_used<=count&&
    b.submitted<=count&&checked_add(b.succeeded,b.failed,finished)&&finished<=b.submitted&&
    checked_add(finished,b.cancelled,finished)&&finished<=count&&
    (!b.started?(!b.submitted&&!finished):(b.workers_used&&finished==count))&&
    b.submitted<=submitted&&b.succeeded<=succeeded&&b.failed<=failed&&b.cancelled<=cancelled;
}
bool preparation_empty(const resident_evaluation_lane_report& l) noexcept {
  const auto& p=l.preparation;const auto& a=l.prepared_add;const auto& f=l.prepared_fragment;
  return l.preparation_status==merge_preparation_status::pending&&!p.attempted&&!p.prepared&&!p.cancelled&&
    !p.source_nodes&&!p.source_edges&&!p.total_ns&&!p.payload_bytes&&!p.budget_current_bytes&&!p.budget_peak_bytes&&
    p.scope==merge_preparation_scope::genomes_only&&p.kind==merge_preparation_kind::complete&&
    !p.structural_nodes&&!p.structural_partition_entries&&!p.boundary_entries&&p.problem==errc::none&&
    !a.attempted&&!a.added&&!a.source_nodes&&!a.source_edges&&!a.structural&&!a.total_ns&&a.problem==errc::none&&
    !f.attempted&&!f.local_staged&&!f.attached&&!f.source_nodes&&!f.source_edges&&!f.boundary_entries&&
    !f.total_ns&&f.problem==errc::none;
}
bool term_empty(const resident_weighted_term& t) noexcept {
  const auto& q=t.query;
  return !t.attempted&&!t.complete&&!t.negative&&!t.parsimony_delta&&!t.cost&&
    !q.attempted&&!q.complete&&!q.partition_prefix&&!q.leaves&&!q.unknown_leaves&&!q.inner_nodes&&
    !q.existing_partitions&&!q.novel_partitions&&!q.query_branches&&!q.memo_bytes&&!q.lookup_roots&&
    !q.lookup_branches&&!q.lookup_memo_hits&&!q.lookup_index_probes&&!q.lookup_missing_branches&&
    !q.total_ns&&q.problem==errc::none&&!q.problem_offset;
}
bool recipe_equal(const radius_spr_rank& a,const radius_spr_rank& b) noexcept {
  return a.candidate_index==b.candidate_index&&a.src==b.src&&a.dst==b.dst&&a.lca==b.lca&&
    a.score==b.score&&a.ua_score==b.ua_score;
}
bool lane_empty(const resident_evaluation_lane_report& l) noexcept {
  const auto& r=l.replay;const auto& a=r.assignment;
  return !l.initialized&&!l.row&&!l.source_id&&!l.generation&&!l.rank&&!l.native_pairs&&!l.selected_count&&
    !r.eligible&&!r.begun&&!r.rolled_back&&r.problem==errc::none&&!r.problem_offset&&!r.begin_ns&&!r.rollback_ns&&
    r.selected.candidate_index==spr_no_id&&r.selected.src==spr_no_id&&r.selected.dst==spr_no_id&&
    r.selected.lca==spr_no_id&&!r.selected.score&&!r.selected.ua_score&&
    a.status==sampling_job_status::pending&&!a.attempted&&!a.verified&&!a.add_attempted&&!a.added&&
    a.problem==errc::none&&!a.problem_offset&&!a.score&&!a.ua_score&&!a.compact_mutations&&
    !a.nodes&&!a.edges&&!a.mutations&&!a.alleles&&!a.assignment_ns&&!a.add_ns&&term_empty(l.term)&&preparation_empty(l);
}
bool bounded_fanout(uint64_t count,const resident_walk_fanout_report& fanout) noexcept {
  const auto capacity=fanout.operation.max_moves;
  if (!count || count>4 || !capacity || capacity>radius_spr_rank_capacity ||
      !validate_fanout_materialization_options(fanout.materialization,count) ||
      !validate_fanout_parallel_scan(fanout.materialization,fanout.operation,fanout.parallel_scan,&fanout) ||
      !validate_fanout_materialization_report(fanout.materialization,fanout.operation,
        fanout.materialization_waves,&fanout)) return false;
  uint64_t ranked{},added{};
  for (size_t i=0;i<4;++i) {
    const auto n=fanout.jobs[i].search.ranked_moves;
    if (n>capacity || (i>=count && n)) return false;
    ranked+=n;
  }
  for (size_t k=0;k<radius_spr_rank_capacity;++k) {
    const auto& rank=fanout.rank[k]; uint64_t eligible{},accepted{};
    for (size_t i=0;i<4;++i) {
      const auto& job=rank.jobs[i]; const auto& assignment=job.assignment;
      if ((i>=count || k>=capacity) && (job.eligible || assignment.add_attempted || assignment.added)) return false;
      eligible+=job.eligible; accepted+=assignment.added;
    }
    if (rank.eligible!=eligible || rank.added!=accepted || rank.added>rank.eligible) return false;
    added+=rank.added;
  }
  return ranked==fanout.ranked_moves && added==fanout.alternatives_added;
}
bool row(FILE* output, const char* tag, const char* builder,
         const number* fields, size_t count,const working_fitch_index_metrics* index=nullptr,
         const resident_spr_budget* scoring=nullptr,bool inner_walk=false,
         const resident_walk_fanout_report* fanout=nullptr,
         const resident_parallel_walk_report* walk=nullptr) noexcept {
  if (fprintf(output, "%s %s", tag, builder) < 0) return false;
  for (size_t i = 0; i < count; ++i)
    if (fprintf(output, " %s=%llu", fields[i].name,
                static_cast<unsigned long long>(fields[i].value)) < 0) return false;
  const bool written=inner_walk ? write_walk_scoring_fields(output,"last_scan_",index,scoring)
    : (!index||(scoring&&write_radius_scoring_fields(output,"",*index,*scoring)));
  return written && (!fanout||write_fanout_materialization_fields(output,fanout->materialization,
    fanout->materialization_waves)) && (!fanout||write_fanout_parallel_scan_fields(output,
      fanout->materialization,fanout->parallel_scan)) && (!walk||write_parallel_walk_fields(output,
      fanout->materialization,*walk)) && fputc('\n', output) != EOF;
}
}

bool validate_fanout_materialization_options(const fanout_materialization_options& o,uint64_t count) noexcept {
  if(!o.lanes||o.lanes>4)return false;
  if(o.lanes==1)return true; // Serial caps have always been inactive.
  uint64_t per_lane{},reserved{};
  return count==1&&o.work_bytes&&o.output_bytes&&checked_add(o.work_bytes,o.output_bytes,per_lane)&&
    checked_mul(o.lanes,per_lane,reserved);
}
bool validate_fanout_materialization_report(const fanout_materialization_options& o,
    const radius_spr_collect_options& collect,const resident_parallel_evaluation_report& w,
    const resident_walk_fanout_report* logical) noexcept {
  if(!validate_fanout_materialization_options(o,1))return false;
  const auto& b=w.last_batch;const auto& p=w.last_preparation_batch;
  if(!w.lanes) {
    if(w.lane_reserved_bytes||w.attempted||w.verified||w.completed||w.initialized_lanes||w.submitted||
       w.succeeded||w.failed||w.cancelled||w.generated||w.queries||w.evaluated||w.total_ns||
       w.last_source_id||w.last_stage||w.last_generation||w.last_count||w.last_row||
       w.preparation_attempted||w.preparation_completed||w.preparation_submitted||w.preparation_succeeded||
       w.preparation_failed||w.preparation_cancelled||w.preparation_ns||!batch_empty(b)||!batch_empty(p)||
       !budget_valid(w.working,0,0)||!budget_valid(w.assigned,0,0))return false;
    for(const auto& l:w.last)if(!lane_empty(l))return false;
    return true;
  }
  uint64_t per_lane{},reserved{},capacity{},finished{},success{},prep_capacity{},prep_finished{};
  if(o.lanes==1||w.lanes!=o.lanes||!collect.pair_cap||!collect.max_moves||
     collect.max_moves>radius_spr_rank_capacity||collect.mode!=radius_spr_collect_mode::ranked||
     collect.acceptance!=radius_spr_collect_acceptance::strict_profitable||
     !checked_add(o.work_bytes,o.output_bytes,per_lane)||!checked_mul(o.lanes,per_lane,reserved)||
     w.lane_reserved_bytes!=reserved||!budget_valid(w.working,w.lanes,o.work_bytes)||
     !budget_valid(w.assigned,w.lanes,o.output_bytes)||w.working.owners!=w.assigned.owners||
     w.completed>w.verified||w.verified>w.attempted||w.attempted-w.completed>1||
     w.last_count>w.lanes||bool(w.last_count)!=bool(w.attempted)||w.last_row||w.last_stage||w.last_generation||
     !checked_mul(w.attempted,w.lanes,capacity)||w.initialized_lanes>capacity||w.submitted>w.initialized_lanes||
     !checked_add(w.succeeded,w.failed,success)||success>w.submitted||
     !checked_add(success,w.cancelled,finished)||finished>w.initialized_lanes||w.generated>w.succeeded||
     w.queries||w.evaluated||!batch_valid(b,w.last_count,w.submitted,w.succeeded,w.failed,w.cancelled)||
     !checked_mul(w.preparation_attempted,w.lanes,prep_capacity)||w.preparation_attempted>w.verified||
     w.preparation_completed>w.preparation_attempted||w.completed>w.preparation_completed||
     w.preparation_submitted>w.generated||w.preparation_submitted>prep_capacity||
     !checked_add(w.preparation_succeeded,w.preparation_failed,success)||success>w.preparation_submitted||
     !checked_add(success,w.preparation_cancelled,prep_finished)||prep_finished>prep_capacity||
     !batch_valid(p,w.last_count,w.preparation_submitted,w.preparation_succeeded,w.preparation_failed,w.preparation_cancelled)||
     (!w.preparation_attempted&&(w.preparation_ns||!batch_empty(p))))return false;
  if(!w.last_count) {
    for(const auto& l:w.last)if(!lane_empty(l))return false;
    return !w.last_source_id&&batch_empty(b)&&batch_empty(p);
  }
  uint64_t first{};
  if(!checked_mul(w.attempted-1,w.lanes,first)||w.last[0].rank!=first)return false;
  const auto selected=w.last[0].selected_count,pairs=w.last[0].native_pairs;
  if(!selected||selected>collect.max_moves||first>=selected||
     w.last_count!=(selected-first<w.lanes?selected-first:w.lanes))return false;
  for(size_t i=0;i<4;++i) {
    const auto& l=w.last[i];const auto& r=l.replay;const auto& a=r.assignment;const auto& prep=l.preparation;
    if(i>=w.last_count){if(!lane_empty(l))return false;continue;}
    if(l.row||l.generation||l.source_id!=w.last_source_id||l.rank!=first+i||l.selected_count!=selected||
       !l.native_pairs||l.native_pairs!=pairs||l.native_pairs>collect.pair_cap||l.rank>=l.native_pairs||
       r.selected.candidate_index>=l.native_pairs||r.selected.src==spr_no_id||r.selected.dst==spr_no_id||r.selected.lca==spr_no_id||
       r.selected.ua_score>r.selected.score||!r.eligible||unsigned(a.status)>unsigned(sampling_job_status::cancelled)||
       (l.initialized&&!w.working.owners)||(r.begun&&!l.initialized)||(r.rolled_back&&!r.begun)||
       (a.attempted&&!r.begun)||(a.verified&&(!a.attempted||a.status!=sampling_job_status::succeeded||
         a.score!=r.selected.score||a.ua_score!=r.selected.ua_score))||
       (a.add_attempted&&(!a.verified||!r.rolled_back||!prep.prepared))||(a.added&&!a.add_attempted)||!term_empty(l.term)||
       unsigned(l.preparation_status)>unsigned(merge_preparation_status::cancelled)||
       l.preparation_status==merge_preparation_status::running||
       prep.prepared!=(l.preparation_status==merge_preparation_status::succeeded)||
       prep.cancelled!=(l.preparation_status==merge_preparation_status::cancelled)||
       (p.started&&(!a.verified||!r.rolled_back))||
       (prep.attempted&&(!p.started||!a.verified||!r.rolled_back||
         l.preparation_status==merge_preparation_status::pending||prep.scope!=merge_preparation_scope::structural||
         prep.kind!=merge_preparation_kind::complete||prep.source_nodes!=a.nodes||prep.source_edges!=a.edges))||
       (prep.prepared&&(!prep.attempted||prep.problem!=errc::none))||
       prep.budget_current_bytes>prep.budget_peak_bytes||prep.budget_peak_bytes>o.work_bytes||
       l.prepared_fragment.attempted||(l.prepared_add.attempted&&(!a.add_attempted||!l.prepared_add.structural||
         l.prepared_add.source_nodes!=prep.source_nodes||l.prepared_add.source_edges!=prep.source_edges))||
       (l.prepared_add.added&&!l.prepared_add.attempted)||a.added!=l.prepared_add.added||
       (a.add_attempted&&!l.prepared_add.attempted&&l.prepared_add.problem==errc::none)||
       (!p.started&&!preparation_empty(l)))return false;
    if(logical) {
      const auto& scan=logical->jobs[0].search;
      const auto& row=logical->rank[l.rank].jobs[0];
      if(selected!=scan.ranked_moves||pairs!=scan.pairs||r.selected.src>=scan.initial_node_slots||
         r.selected.dst>=scan.initial_node_slots||r.selected.lca>=scan.initial_node_slots||
         !recipe_equal(row.selected,r.selected)||row.eligible!=r.eligible||row.begun!=r.begun||
         row.rolled_back!=r.rolled_back||row.problem!=r.problem||row.problem_offset!=r.problem_offset||
         row.assignment.attempted!=a.attempted||row.assignment.verified!=a.verified||
         row.assignment.add_attempted!=a.add_attempted||row.assignment.added!=a.added)return false;
    }
  }
  if(logical)for(const auto& r:logical->rank)if(!batch_empty(r.batch))return false;
  return true;
}
bool write_fanout_materialization_options(FILE* output,const fanout_materialization_options& o) noexcept {
  return o.lanes==1||fprintf(output,
    " fanout_materialization_lanes=%llu fanout_materialization_work_bytes=%llu fanout_materialization_output_bytes=%llu",
    static_cast<unsigned long long>(o.lanes),static_cast<unsigned long long>(o.work_bytes),
    static_cast<unsigned long long>(o.output_bytes))>=0;
}
bool write_fanout_materialization_fields(FILE* output,const fanout_materialization_options& o,
    const resident_parallel_evaluation_report& w) noexcept {
  if(o.lanes==1)return true;
  if(!write_fanout_materialization_options(output,o))return false;
  const auto& b=w.last_batch;const auto& p=w.last_preparation_batch;
  const number fields[]{{"reserved_bytes",w.lane_reserved_bytes},{"attempted",w.attempted},{"verified",w.verified},
    {"completed",w.completed},{"initialized_lanes",w.initialized_lanes},{"submitted",w.submitted},
    {"succeeded",w.succeeded},{"failed",w.failed},{"cancelled",w.cancelled},{"generated",w.generated},
    {"total_ns",w.total_ns},{"source_id",w.last_source_id},{"row",w.last_row},
    {"stage",w.last_stage},{"generation",w.last_generation},{"count",w.last_count},
    {"batch_started",b.started},{"batch_workers_requested",b.workers_requested},{"batch_workers_used",b.workers_used},
    {"batch_submitted",b.submitted},{"batch_succeeded",b.succeeded},{"batch_failed",b.failed},{"batch_cancelled",b.cancelled},
    {"batch_reserved_bytes",b.aggregate_reserved_bytes},{"batch_total_ns",b.total_ns},
    {"preparation_attempted",w.preparation_attempted},{"preparation_completed",w.preparation_completed},
    {"preparation_submitted",w.preparation_submitted},{"preparation_succeeded",w.preparation_succeeded},
    {"preparation_failed",w.preparation_failed},{"preparation_cancelled",w.preparation_cancelled},{"preparation_ns",w.preparation_ns},
    {"preparation_batch_started",p.started},{"preparation_batch_workers_requested",p.workers_requested},
    {"preparation_batch_workers_used",p.workers_used},{"preparation_batch_submitted",p.submitted},
    {"preparation_batch_succeeded",p.succeeded},{"preparation_batch_failed",p.failed},
    {"preparation_batch_cancelled",p.cancelled},{"preparation_batch_reserved_bytes",p.aggregate_reserved_bytes},
    {"preparation_batch_total_ns",p.total_ns}};
  for(const auto& f:fields)if(fprintf(output," fanout_materialization_%s=%llu",f.name,
      static_cast<unsigned long long>(f.value))<0)return false;
  const auto budget=[&](const char* name,const resident_parallel_budget_totals& value) noexcept {
    const number fields[]{{"owners",value.owners},{"limit_bytes",value.limit_bytes},{"current_bytes",value.current_bytes},
      {"peak_upper_bound_bytes",value.peak_upper_bound_bytes},{"scratch_peak_upper_bound_bytes",value.scratch_peak_upper_bound_bytes},
      {"allocations",value.allocations},{"tracked_copy_bytes",value.tracked_copy_bytes}};
    for(const auto& f:fields)if(fprintf(output," fanout_materialization_%s_%s=%llu",name,f.name,
        static_cast<unsigned long long>(f.value))<0)return false;
    return true;
  };
  if(!budget("working",w.working)||!budget("output",w.assigned))return false;
  for(size_t i=0;i<w.last_count;++i) {
    const auto& l=w.last[i];const auto& r=l.replay;const auto& a=r.assignment;const auto& prep=l.preparation;
    const number fields[]{{"row",l.row},{"source_id",l.source_id},{"generation",l.generation},{"rank",l.rank},
      {"native_pairs",l.native_pairs},{"selected_count",l.selected_count},{"initialized",l.initialized},
      {"eligible",r.eligible},{"candidate_index",r.selected.candidate_index},{"src",r.selected.src},
      {"dst",r.selected.dst},{"lca",r.selected.lca},{"score",r.selected.score},{"ua_score",r.selected.ua_score},
      {"begun",r.begun},{"rolled_back",r.rolled_back},{"status",uint64_t(a.status)},{"attempted",a.attempted},
      {"verified",a.verified},{"add_attempted",a.add_attempted},{"added",a.added},
      {"problem",uint64_t(r.problem)},{"problem_offset",r.problem_offset},
      {"assignment_problem",uint64_t(a.problem)},{"assignment_problem_offset",a.problem_offset},
      {"preparation_status",uint64_t(l.preparation_status)},{"preparation_attempted",prep.attempted},
      {"prepared",prep.prepared},{"preparation_kind",uint64_t(prep.kind)},{"preparation_scope",uint64_t(prep.scope)},
      {"preparation_problem",uint64_t(prep.problem)},{"structural_nodes",prep.structural_nodes},
      {"structural_partition_entries",prep.structural_partition_entries},{"boundary_entries",prep.boundary_entries}};
    for(const auto& f:fields)if(fprintf(output," fanout_materialization_lane%zu_%s=%llu",i,f.name,
        static_cast<unsigned long long>(f.value))<0)return false;
  }
  return true;
}
namespace {
bool parallel_scan_valid(const fanout_materialization_options& o,const radius_spr_collect_options& collect,
    bool attempted,uint64_t source_id,const radius_spr_parallel_report& native,
    const resident_fanout_scan_lane_report* lanes,const sampling_spr_batch_metrics* batch,
    const resident_walk_fanout_report* logical) noexcept {
  if(!validate_fanout_materialization_options(o,1))return false;
  const auto& n=native;const auto& s=n.scan;const sampling_spr_batch_metrics empty{};const auto& b=batch?*batch:empty;
  uint64_t initialized{},invalid{},scored{},improving{},ties{},worse{},queries{},end{};
  if(n.initialized_lanes>o.lanes||n.active_lanes>o.lanes||
     ((s.complete||(batch&&b.started))&&n.active_lanes>n.initialized_lanes)||s.pairs>collect.pair_cap||
     s.ranked_moves>collect.max_moves||s.baseline_ua_score>s.baseline_score||
     s.node_slots||s.edge_slots||s.invalid_pairs>s.pairs||s.scored_pairs>s.pairs-s.invalid_pairs||
     (s.complete&&(!attempted||!n.journal_complete||!s.baseline_scored||s.incomplete||s.cancelled))||
     (s.ranked_moves&&!s.complete)||
     (batch&&!batch_valid(b,n.active_lanes,b.submitted,b.succeeded,b.failed,b.cancelled)))return false;
  if(!attempted) {
    if(source_id||n.journal_complete||n.initialized_lanes||n.active_lanes||n.initialize_ns||n.enumeration_ns||
       n.source_current_bytes||n.controller_current_bytes||n.reserved_bytes||s.attempted||s.baseline_scored||
       s.complete||s.incomplete||s.cancelled||s.pairs||s.invalid_pairs||s.scored_pairs||s.profitable_pairs||
       s.ties||s.worse||s.query_count||s.ranked_moves||s.initial_nodes||s.initial_edges||s.initial_node_slots||
       s.initial_edge_slots||s.live_nodes||s.live_edges||s.total_ns||s.baseline_ns||s.scan_ns||s.query_ns||
       !batch_empty(b))return false;
  } else if(o.lanes==1)return false;
  if(n.journal_complete) {
    const auto active=s.pairs<o.lanes?s.pairs:o.lanes;
    if(n.active_lanes!=active)return false;
  } else if(n.active_lanes||(batch&&b.started))return false;
  for(size_t i=0;i<4;++i) {
    const auto& l=lanes[i];const auto& scan=l.scan;
    if(unsigned(l.status)>unsigned(sampling_job_status::cancelled)||l.status==sampling_job_status::running||scan.committed||scan.selected||
       (l.status==sampling_job_status::succeeded&&!scan.complete)||
       (scan.attempted&&!l.initialized)||scan.baseline_ua_score>scan.baseline_score||
       scan.invalid_pairs>scan.pairs||scan.scored_pairs>scan.pairs-scan.invalid_pairs)return false;
    if((!attempted||i>=o.lanes)&&(l.initialized||l.begin||l.end||l.initialize_ns||l.allocation_delta||l.copy_delta||
       l.status!=sampling_job_status::pending||l.problem!=errc::none||l.problem_offset||scan.attempted||scan.complete||
       scan.incomplete||scan.cancelled||scan.baseline_scored||scan.pairs||scan.invalid_pairs||scan.scored_pairs||
       scan.improving||scan.ties||scan.worse||scan.query_count||scan.initial_nodes||scan.initial_edges||
       scan.initial_node_slots||scan.initial_edge_slots||scan.live_nodes||scan.live_edges||scan.node_slots||scan.edge_slots||
       scan.total_ns||scan.allocation_delta||scan.copy_delta))return false;
    initialized+=l.initialized;
    if(i<n.active_lanes) {
      const auto width=s.pairs/n.active_lanes+uint64_t(i<s.pairs%n.active_lanes);
      if(l.begin!=end||!checked_add(end,width,end)||l.end!=end||scan.pairs>width)return false;
      if(s.complete&&(l.status!=sampling_job_status::succeeded||!scan.complete||scan.pairs!=width))return false;
    } else if(l.begin||l.end)return false;
    if(((batch&&!b.started)||i>=n.active_lanes)&&(scan.attempted||scan.complete||scan.pairs||scan.invalid_pairs||
       scan.scored_pairs||scan.improving||scan.ties||scan.worse||scan.query_count))return false;
    if(scan.attempted&&(scan.initial_nodes!=s.initial_nodes||scan.initial_edges!=s.initial_edges||
       scan.initial_node_slots!=s.initial_nodes||scan.initial_edge_slots!=s.initial_edges||
       scan.live_nodes!=scan.initial_nodes||scan.live_edges!=scan.initial_edges||
       scan.node_slots<scan.initial_node_slots||scan.edge_slots<scan.initial_edge_slots))return false;
    if(!checked_add(invalid,scan.invalid_pairs,invalid)||!checked_add(scored,scan.scored_pairs,scored)||
       !checked_add(improving,scan.improving,improving)||!checked_add(ties,scan.ties,ties)||
       !checked_add(worse,scan.worse,worse)||!checked_add(queries,scan.query_count,queries))return false;
  }
  if(initialized!=n.initialized_lanes||invalid!=s.invalid_pairs||scored!=s.scored_pairs||
     improving!=s.profitable_pairs||ties!=s.ties||worse!=s.worse||
     !checked_add(improving,ties,end)||!checked_add(end,worse,end)||end!=scored)return false;
  if(s.complete&&(!checked_add(invalid,scored,end)||end!=s.pairs))return false;
  if(!batch&&(queries>s.query_count||s.query_count-queries>1||
      (s.baseline_scored&&s.query_count-queries!=1)))return false;
  if(logical&&attempted) {
    const auto& current=logical->jobs[0].search;
    if(s.attempted!=current.attempted||s.complete!=current.complete||s.incomplete!=current.incomplete||
       s.cancelled!=current.cancelled||s.pairs!=current.pairs||s.invalid_pairs!=current.invalid_pairs||
       s.scored_pairs!=current.scored_pairs||s.profitable_pairs!=current.profitable_pairs||
       s.ties!=current.ties||s.worse!=current.worse||s.query_count!=current.query_count||
       s.ranked_moves!=current.ranked_moves||s.baseline_score!=current.baseline_score||
       s.baseline_ua_score!=current.baseline_ua_score||s.initial_nodes!=current.initial_nodes||
       s.initial_edges!=current.initial_edges||s.initial_node_slots!=current.initial_node_slots||
       s.initial_edge_slots!=current.initial_edge_slots)return false;
  }
  return true;
}
} // namespace
bool validate_fanout_parallel_scan(const fanout_materialization_options& o,
    const radius_spr_collect_options& collect,const resident_fanout_scan_report& r,
    const resident_walk_fanout_report* logical) noexcept {
  return parallel_scan_valid(o,collect,r.attempted,r.source_id,r.native,r.lanes,&r.batch,logical);
}
bool validate_parallel_walk_report(const fanout_materialization_options& o,
    const radius_spr_walk_options& operation,const resident_parallel_walk_report& r,
    uint64_t id,const radius_spr_walk_report* logical) noexcept {
  if(!validate_fanout_materialization_options(o,1)||!operation.radius||!operation.pair_cap||
     !operation.max_steps||operation.max_steps>final_walk_step_capacity)return false;
  const auto& e=r.execution;const auto& s=r.last_scan.scan;
  const bool empty=!e.scan_calls&&!e.refresh_attempted&&!e.refresh_completed&&!e.workers_requested&&!e.workers_used&&
    !e.submitted&&!e.succeeded&&!e.failed&&!e.cancelled&&!e.aggregate_reserved_bytes&&!e.scan_ns&&!e.refresh_ns&&
    !e.total_ns&&!e.refresh_allocations&&!e.refresh_copy_bytes&&!e.refresh_remap_bytes;
  if((!r.attempted&&(r.completed||r.source_id||!empty))||
     (r.attempted&&(o.lanes==1||r.source_id!=id))||
     (o.lanes>1&&logical&&logical->attempted&&!r.attempted))return false;
  uint64_t tasks{},finished{};
  if(e.scan_calls>operation.max_steps||e.refresh_attempted>=operation.max_steps||
     e.refresh_completed>e.refresh_attempted||e.refresh_attempted>e.scan_calls||e.scan_calls>e.refresh_completed+1||
     e.workers_requested>64||e.workers_used>e.workers_requested||e.workers_used>o.lanes||
     !checked_mul(e.scan_calls,o.lanes,tasks)||e.submitted>tasks||
     !checked_add(e.succeeded,e.failed,finished)||finished>e.submitted||
     !checked_add(finished,e.cancelled,finished)||finished>tasks||
     (e.scan_calls&&(!e.workers_requested||!e.aggregate_reserved_bytes))||
     (!e.scan_calls&&!empty)||e.scan_ns>e.total_ns||e.refresh_ns>e.total_ns||
     e.refresh_remap_bytes>uint64_t(__INT64_MAX__)||e.refresh_remap_bytes%sizeof(uint64_t)||
     (!e.refresh_attempted&&(e.refresh_ns||e.refresh_allocations||e.refresh_copy_bytes||e.refresh_remap_bytes))||
     (r.completed&&(!r.attempted||!e.scan_calls||e.failed||e.cancelled||
       e.refresh_attempted!=e.refresh_completed||e.scan_calls!=e.refresh_completed+1||!s.complete)))return false;
  radius_spr_collect_options collect{operation.radius,operation.pair_cap,1};
  if(!parallel_scan_valid(o,collect,e.scan_calls!=0,e.scan_calls?r.source_id:0,
      r.last_scan,r.lanes,nullptr,nullptr))return false;
  if(logical&&r.attempted){
    if(e.scan_calls>logical->attempted_steps||logical->attempted_steps-e.scan_calls>1||
       (r.completed&&(!logical->attempted||!logical->last.completed))||
       ((logical->step_limit_reached||logical->no_eligible||logical->worsening_budget_exhausted)&&!r.completed))return false;
    const auto& last=logical->last;const auto& scan=last.scan;
    // A failed refresh has no new physical scan; its previous LAST remains a
    // genuine observation. Physical completion may also precede MAIN failure.
    if(scan.attempted&&(scan.pairs!=s.pairs||scan.invalid_pairs!=s.invalid_pairs||scan.scored_pairs!=s.scored_pairs||
       scan.baseline_scored!=s.baseline_scored||scan.baseline_score!=s.baseline_score||scan.baseline_ua_score!=s.baseline_ua_score||
       scan.query_count!=s.query_count||last.history_completed>last.history_attempted||last.history_attempted>s.pairs))return false;
  }
  return true;
}
namespace {
bool parallel_scan_fields(FILE* output,const char* prefix,const fanout_materialization_options& o,
    bool attempted,uint64_t source_id,const radius_spr_parallel_report& native,
    const resident_fanout_scan_lane_report* lanes,const sampling_spr_batch_metrics* batch) noexcept {
  if(o.lanes==1)return true;
  const auto& n=native;const auto& s=n.scan;const sampling_spr_batch_metrics empty{};const auto& b=batch?*batch:empty;
  const number fields[]{{"attempted",attempted},{"source_id",source_id},{"lanes",o.lanes},
    {"journal_complete",n.journal_complete},{"initialized_lanes",n.initialized_lanes},{"active_lanes",n.active_lanes},
    {"initialize_ns",n.initialize_ns},{"enumeration_ns",n.enumeration_ns},{"source_current_bytes",n.source_current_bytes},
    {"controller_current_bytes",n.controller_current_bytes},{"reserved_bytes",n.reserved_bytes},
    {"scan_attempted",s.attempted},{"complete",s.complete},{"incomplete",s.incomplete},{"cancelled",s.cancelled},
    {"baseline_scored",s.baseline_scored},{"baseline_score",s.baseline_score},{"baseline_ua_score",s.baseline_ua_score},
    {"pairs",s.pairs},{"invalid_pairs",s.invalid_pairs},{"scored_pairs",s.scored_pairs},{"profitable_pairs",s.profitable_pairs},
    {"ties",s.ties},{"worse",s.worse},{"query_count",s.query_count},{"ranked_moves",s.ranked_moves},
    {"initial_nodes",s.initial_nodes},{"initial_edges",s.initial_edges},{"initial_node_slots",s.initial_node_slots},
    {"initial_edge_slots",s.initial_edge_slots},{"live_nodes",s.live_nodes},{"live_edges",s.live_edges},
    {"node_slots",s.node_slots},{"edge_slots",s.edge_slots},{"total_ns",s.total_ns},
    {"batch_started",b.started},{"batch_workers_requested",b.workers_requested},{"batch_workers_used",b.workers_used},
    {"batch_submitted",b.submitted},{"batch_succeeded",b.succeeded},{"batch_failed",b.failed},{"batch_cancelled",b.cancelled},
    {"batch_reserved_bytes",b.aggregate_reserved_bytes},{"batch_total_ns",b.total_ns}};
  for(const auto& f:fields){if(!batch&&strncmp(f.name,"batch_",6)==0)continue;
    if(fprintf(output," %s%s=%llu",prefix,f.name,static_cast<unsigned long long>(f.value))<0)return false;}
  for(size_t i=0;i<o.lanes;++i) {
    const auto& l=lanes[i];const auto& scan=l.scan;
    const number fields[]{{"begin",l.begin},{"end",l.end},{"initialized",l.initialized},{"initialize_ns",l.initialize_ns},
      {"allocation_delta",l.allocation_delta},{"copy_delta",l.copy_delta},{"status",uint64_t(l.status)},
      {"problem",uint64_t(l.problem)},{"problem_offset",l.problem_offset},{"attempted",scan.attempted},
      {"complete",scan.complete},{"incomplete",scan.incomplete},{"cancelled",scan.cancelled},
      {"pairs",scan.pairs},{"invalid_pairs",scan.invalid_pairs},{"scored_pairs",scan.scored_pairs},
      {"improving",scan.improving},{"ties",scan.ties},{"worse",scan.worse},{"query_count",scan.query_count},
      {"initial_nodes",scan.initial_nodes},{"initial_edges",scan.initial_edges},{"initial_node_slots",scan.initial_node_slots},
      {"initial_edge_slots",scan.initial_edge_slots},{"live_nodes",scan.live_nodes},{"live_edges",scan.live_edges},
      {"node_slots",scan.node_slots},{"edge_slots",scan.edge_slots},{"allocation_work",scan.allocation_delta},
      {"copy_work",scan.copy_delta},{"total_ns",scan.total_ns}};
    for(const auto& f:fields)if(fprintf(output," %slane%zu_%s=%llu",prefix,i,f.name,
        static_cast<unsigned long long>(f.value))<0)return false;
  }
  // Global index preparation/query work only; no second budget-history alias.
  return write_walk_scoring_fields(output,prefix,&s.index,nullptr);
}
} // namespace
bool write_fanout_parallel_scan_fields(FILE* output,const fanout_materialization_options& o,
    const resident_fanout_scan_report& r) noexcept {
  return parallel_scan_fields(output,"fanout_parallel_scan_",o,r.attempted,r.source_id,r.native,r.lanes,&r.batch);
}
bool write_parallel_walk_fields(FILE* output,const fanout_materialization_options& o,
    const resident_parallel_walk_report& r) noexcept {
  if(o.lanes==1)return true;
  const auto& e=r.execution;
  const number fields[]{{"attempted",r.attempted},{"completed",r.completed},{"source_id",r.source_id},{"lanes",o.lanes},
    {"scan_calls",e.scan_calls},{"refresh_attempted",e.refresh_attempted},{"refresh_completed",e.refresh_completed},
    {"workers_requested",e.workers_requested},{"workers_used",e.workers_used},{"submitted",e.submitted},
    {"succeeded",e.succeeded},{"failed",e.failed},{"cancelled",e.cancelled},{"reserved_bytes",e.aggregate_reserved_bytes},
    {"scan_ns",e.scan_ns},{"refresh_ns",e.refresh_ns},{"total_ns",e.total_ns},{"refresh_allocations",e.refresh_allocations},
    {"refresh_copy_bytes",e.refresh_copy_bytes},{"refresh_remap_bytes",e.refresh_remap_bytes}};
  for(const auto& f:fields)if(fprintf(output," walk_parallel_%s=%llu",f.name,static_cast<unsigned long long>(f.value))<0)return false;
  return parallel_scan_fields(output,"walk_parallel_scan_",o,e.scan_calls!=0,e.scan_calls?r.source_id:0,
    r.last_scan,r.lanes,nullptr);
}

bool write_merger_walk_fanout_response(FILE* output, const char* builder,
                             const resident_merger_walk_fanout_report& report) noexcept {
  const auto& common = report.common; const auto& fanout = report.fanout;
  if (!output || !builder || !*builder || !common.count || common.count > 4 ||
      !common.operation.max_steps || common.operation.max_steps > final_walk_step_capacity ||
      (fanout.materialization.lanes>1&&!batch_empty(common.phase.search)) ||
      !validate_parallel_walk_report(fanout.materialization,common.operation,common.phase.parallel_walk,
        common.start,&common.phase.jobs[0].search) ||
      !bounded_fanout(common.count,fanout) || (fanout.materialization_waves.last_count &&
        fanout.materialization_waves.last_source_id!=common.start) ||
      (fanout.parallel_scan.attempted&&fanout.parallel_scan.source_id!=common.start)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  const auto& before = common.before; const auto& after = common.status;
  const auto& merge = common.merge;
  const number summary[]{
    {"builder_generation",after.handle.generation},{"sample_seed",common.sample_seed},
    {"move_seed",common.operation.move_seed},{"start",common.start},{"count",common.count},
    {"walk_radius",common.operation.radius},{"walk_pair_cap",common.operation.pair_cap},
    {"max_steps",common.operation.max_steps},{"accept_threshold",common.operation.accept_threshold},
    {"worsening_budget",common.operation.worsening_budget},{"fanout_radius",fanout.operation.radius},
    {"fanout_pair_cap",fanout.operation.pair_cap},{"max_moves",fanout.operation.max_moves},
    {"selection_mode",uint64_t(fanout.operation.acceptance)},{"attempted",common.attempted},
    {"completed",common.completed},{"cancelled",common.cancelled},{"problem",uint64_t(common.problem)},
    {"problem_offset",common.problem_offset},{"total_ns",common.total_ns},{"reserved_bytes",common.reserved_bytes},
    {"caller_report_bytes",sizeof(report)},{"baseline_added",common.baseline_added},
    {"endpoint_eligible",common.endpoint_eligible},{"endpoint_added",common.endpoint_added},
    {"fanout_attempted",fanout.attempted},{"fanout_completed",fanout.completed},
    {"fanout_cancelled",fanout.cancelled},{"fanout_ranked_moves",fanout.ranked_moves},
    {"alternatives_added",fanout.alternatives_added},{"fanout_total_ns",fanout.total_ns},
    {"before_phase",uint64_t(before.phase)},{"before_nodes",before.nodes},{"before_edges",before.edges},
    {"after_phase",uint64_t(after.phase)},{"after_nodes",after.nodes},{"after_edges",after.edges},
    {"after_dirty",after.retained.dirty},{"after_intent_count",after.retained.intent_count},
    {"cumulative_graphs_added",merge.graphs_added},{"cumulative_source_nodes",merge.source_nodes},
    {"cumulative_source_edges",merge.source_edges},{"cumulative_duplicate_nodes",merge.duplicate_nodes},
    {"cumulative_duplicate_edges",merge.duplicate_edges},{"cumulative_add_calls",merge.add_calls},
    {"cumulative_add_failures",merge.add_failures},{"source_current_bytes",common.source_budget.current_bytes},
    {"controller_current_bytes",common.controller.current_bytes},
    {"cumulative_merge_current_bytes",after.merger.current_bytes},{"cumulative_merge_peak_bytes",after.merger.peak_bytes},
    {"initial_source_nodes",common.initial.nodes},{"initial_source_edges",common.initial.edges},
    {"initial_source_mutations",common.initial.mutations},{"minimum_mutations",common.phase.preparation.minimum_mutations}
  };
  static_assert(sizeof(summary) / sizeof(*summary) == 54);
  if (!row(output, "merger_walk_fanout", builder, summary, 54,nullptr,nullptr,false,&fanout,&common.phase.parallel_walk)) return false;
  for (size_t i = 0; i < common.count; ++i) {
    const auto& job = common.phase.jobs[i]; const auto& walk = job.search; const auto& last = walk.last;
    const auto& baseline = common.baseline[i]; const auto& endpoint = common.endpoint[i];
    const number fields[]{
      {"index",i},{"id",job.id},{"initialized",job.initialized},{"status",uint64_t(job.status)},
      {"search_status",uint64_t(job.search_status)},{"publication_status",uint64_t(job.publication_status)},
      {"problem",uint64_t(job.problem)},{"problem_offset",job.problem_offset},{"score_known",walk.score_known},
      {"no_eligible",walk.no_eligible},{"step_limit_reached",walk.step_limit_reached},
      {"worsening_budget_exhausted",walk.worsening_budget_exhausted},{"initial_score",walk.initial_score},
      {"initial_ua_score",walk.initial_ua_score},{"score",walk.score},{"ua_score",walk.ua_score},
      {"accepted_steps",walk.accepted_steps},{"profitable_commits",walk.profitable_commits},
      {"neutral_commits",walk.neutral_commits},{"worsening_commits",walk.worsening_commits},
      {"worsening_spent",walk.worsening_spent},{"trajectory_spent_before",walk.trajectory_spent_before},
      {"trajectory_spent_after",walk.trajectory_spent_after},{"blocked_worsening",walk.blocked_worsening},
      {"initial_rng_state",walk.initial_rng_state},{"final_rng_state",walk.final_rng_state},{"rng_draws",walk.rng_draws},
      {"last_selected",last.selected},{"last_committed",last.committed},{"last_budget_blocked",last.budget_blocked},
      {"chosen_index",last.chosen_index},{"src",last.src},{"dst",last.dst},{"chosen_score",last.chosen_score},
      {"chosen_ua_score",last.chosen_ua_score},{"scan_best_index",last.scan.best_index},{"scan_best_score",last.scan.best_score},
      {"baseline_attempted",baseline.attempted},{"baseline_verified",baseline.verified},
      {"baseline_add_attempted",baseline.add_attempted},{"baseline_added",baseline.added},
      {"baseline_score",baseline.score},{"baseline_ua_score",baseline.ua_score},
      {"endpoint_attempted",endpoint.attempted},{"endpoint_verified",endpoint.verified},
      {"endpoint_add_attempted",endpoint.add_attempted},{"endpoint_added",endpoint.added},
      {"endpoint_score",endpoint.score},{"endpoint_ua_score",endpoint.ua_score},
      {"endpoint_compact_mutations",endpoint.compact_mutations},{"whole_working_attempted",job.working.attempted},
      {"whole_working_trial_started",job.working.trial_started},{"whole_working_trial_committed",job.working.trial_committed},
      {"whole_working_trial_rolled_back",job.working.trial_rolled_back},{"whole_working_node_slots",job.working.node_slots},
      {"whole_working_edge_slots",job.working.edge_slots},{"working_current_bytes",common.working[i].current_bytes},
      {"assigned_current_bytes",common.assigned[i].current_bytes},{"whole_working_allocations",common.working[i].allocations},
      {"whole_working_copy_bytes",common.working[i].tracked_copy_bytes},
      {"whole_assigned_allocations",common.assigned[i].allocations},{"whole_assigned_copy_bytes",common.assigned[i].tracked_copy_bytes},
      {"native_total_ns",walk.total_ns}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 63);
    if (!row(output, "merger_walk_fanout_walk", builder, fields, 63,
             &last.scan.index,&job.scoring_budget,true)) return false;
  }
  uint64_t ids[4]{};
  for (size_t i = 0; i < common.count; ++i) ids[i] = common.phase.jobs[i].id;
  return write_merger_walk_fanout_tail(output,builder,common.count,ids,fanout,false);
}

bool write_merger_walk_fanout_tail(FILE* output, const char* builder, uint64_t count,
    const uint64_t (&ids)[4], const resident_walk_fanout_report& fanout, bool combined) noexcept {
  if (!output || !builder || !*builder || !bounded_fanout(count,fanout)) return false;
  size_t name_size{};
  while (builder[name_size]) if (++name_size > 63) return false;
  for (size_t i = 0; i < count; ++i) {
    const auto& job = fanout.jobs[i]; const auto& scan = job.search;
    const number fields[]{
      {"index",i},{"id",job.id},{"status",uint64_t(job.status)},{"problem",uint64_t(job.problem)},
      {"problem_offset",job.problem_offset},{"attempted",scan.attempted},{"baseline_scored",scan.baseline_scored},
      {"complete",scan.complete},{"incomplete",scan.incomplete},{"cancelled",scan.cancelled},
      {"baseline_score",scan.baseline_score},{"baseline_ua_score",scan.baseline_ua_score},{"pairs",scan.pairs},
      {"invalid_pairs",scan.invalid_pairs},{"scored_pairs",scan.scored_pairs},{"profitable_pairs",scan.profitable_pairs},
      {"ties",scan.ties},{"worse",scan.worse},{"query_count",scan.query_count},{"ranked_moves",scan.ranked_moves},
      {"initial_nodes",scan.initial_nodes},{"initial_edges",scan.initial_edges},
      {"initial_node_slots",scan.initial_node_slots},{"initial_edge_slots",scan.initial_edge_slots},
      {"live_nodes",scan.live_nodes},{"live_edges",scan.live_edges},{"node_slots",scan.node_slots},
      {"edge_slots",scan.edge_slots},{"total_ns",scan.total_ns}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 29);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_scan" : "merger_walk_fanout_scan", builder, fields, 29,&scan.index,&job.scoring_budget)) return false;
  }
  for (size_t k = 0; k < fanout.operation.max_moves; ++k) {
    const auto& rank = fanout.rank[k]; const auto& batch = rank.batch;
    const number fields[]{
      {"rank",k},{"eligible",rank.eligible},{"added",rank.added},{"batch_started",batch.started},
      {"workers_requested",batch.workers_requested},{"workers_used",batch.workers_used},{"submitted",batch.submitted},
      {"succeeded",batch.succeeded},{"failed",batch.failed},{"cancelled",batch.cancelled},
      {"reserved_bytes",batch.aggregate_reserved_bytes},{"total_ns",batch.total_ns},
      {"source_current_bytes",rank.source_current_bytes},{"controller_current_bytes",rank.controller_current_bytes}
    };
    static_assert(sizeof(fields) / sizeof(*fields) == 14);
    if (!row(output, combined ? "merger_walk_checkpoints_fanout_rank" : "merger_walk_fanout_rank", builder, fields, 14)) return false;
    for (size_t i = 0; i < count; ++i) {
      const auto& move = rank.jobs[i]; const auto& selected = move.selected; const auto& assigned = move.assignment;
      const number fields[]{
        {"rank",k},{"index",i},{"id",ids[i]},{"eligible",move.eligible},
        {"begun",move.begun},{"rolled_back",move.rolled_back},{"problem",uint64_t(move.problem)},
        {"problem_offset",move.problem_offset},{"candidate_index",selected.candidate_index},
        {"src",selected.src},{"dst",selected.dst},{"lca",selected.lca},
        {"selected_score",selected.score},{"selected_ua_score",selected.ua_score},
        {"assignment_attempted",assigned.attempted},{"assignment_verified",assigned.verified},
        {"assignment_status",uint64_t(assigned.status)},{"assignment_problem",uint64_t(assigned.problem)},
        {"assignment_problem_offset",assigned.problem_offset},{"assignment_score",assigned.score},
        {"assignment_ua_score",assigned.ua_score},{"compact_mutations",assigned.compact_mutations},
        {"assigned_nodes",assigned.nodes},{"assigned_edges",assigned.edges},
        {"assigned_mutations",assigned.mutations},{"assigned_alleles",assigned.alleles},
        {"add_attempted",assigned.add_attempted},{"added",assigned.added},
        {"begin_ns",move.begin_ns},{"rollback_ns",move.rollback_ns},
        {"assignment_ns",assigned.assignment_ns},{"add_ns",assigned.add_ns}
      };
      static_assert(sizeof(fields) / sizeof(*fields) == 32);
      if (!row(output, combined ? "merger_walk_checkpoints_fanout_move" : "merger_walk_fanout_move", builder, fields, 32)) return false;
    }
  }
  return true;
}
}
