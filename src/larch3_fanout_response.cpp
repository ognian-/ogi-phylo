#include "larch3_fanout_response.hpp"
#include "larch3_automatic_response.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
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
      !validate_fanout_parallel_scan(fanout.materialization,fanout.operation,fanout.parallel_scan,&fanout,count) ||
      !validate_fanout_materialization_report(fanout.materialization,fanout.operation,
        fanout.materialization_waves,&fanout,count)) return false;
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
  if(!count||count>4||!o.lanes||o.lanes>4)return false;
  if(o.source_policy!=radius_spr_source_policy::all_nodes&&o.source_policy!=radius_spr_source_policy::identical_sibling_leaves)return false;
  if(o.packet_pairs>__SIZE_MAX__/sizeof(radius_spr_candidate))return false;
  if(o.lanes==1)return !o.packet_pairs&&o.source_policy==radius_spr_source_policy::all_nodes;
  uint64_t per_lane{},reserved{};
  return o.work_bytes&&o.output_bytes&&checked_add(o.work_bytes,o.output_bytes,per_lane)&&
    checked_mul(o.lanes,per_lane,reserved);
}
bool validate_fanout_materialization_report(const fanout_materialization_options& o,
    const radius_spr_collect_options& collect,const resident_parallel_evaluation_report& w,
    const resident_walk_fanout_report* logical,uint64_t count,const uint64_t* row_selected) noexcept {
  if(!validate_fanout_materialization_options(o,count))return false;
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
     w.last_count>w.lanes||bool(w.last_count)!=bool(w.attempted)||w.last_row>=count||w.last_stage||w.last_generation||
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
  uint64_t selected[4]{},total{},first{},origin{},expected_row[4]{},expected_rank[4]{};
  for(size_t row=0;row<count;++row){
    selected[row]=logical?logical->jobs[row].search.ranked_moves:row_selected?row_selected[row]:
      count==1?w.last[0].selected_count:0;
    if(selected[row]>collect.max_moves||!checked_add(total,selected[row],total))return false;
  }
  if(!checked_mul(w.attempted-1,w.lanes,first)||first>=total||
     w.last_count!=(total-first<w.lanes?total-first:w.lanes)||w.last[0].source_id<w.last[0].row)return false;
  origin=w.last[0].source_id-w.last[0].row;
  uint64_t ordinal{},found{};
  for(uint64_t rank=0;rank<collect.max_moves;++rank)for(size_t row=0;row<count;++row)if(rank<selected[row]){
    if(ordinal>=first&&found<w.last_count){expected_row[found]=row;expected_rank[found++]=rank;}++ordinal;
  }
  if(found!=w.last_count)return false;
  for(size_t i=0;i<4;++i) {
    const auto& l=w.last[i];const auto& r=l.replay;const auto& a=r.assignment;const auto& prep=l.preparation;
    if(i>=w.last_count){if(!lane_empty(l))return false;continue;}
    uint64_t source_id{};
    if(l.row>=count||l.row!=expected_row[i]||l.rank!=expected_rank[i]||l.generation||
       !checked_add(origin,l.row,source_id)||l.source_id!=source_id||l.selected_count!=selected[l.row]||
       !l.native_pairs||l.native_pairs>collect.pair_cap||l.rank>=l.native_pairs||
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
      const auto& scan=logical->jobs[l.row].search;
      const auto& row=logical->rank[l.rank].jobs[l.row];
      if(l.source_id!=logical->jobs[l.row].id||l.selected_count!=scan.ranked_moves||l.native_pairs!=scan.pairs||r.selected.src>=scan.initial_node_slots||
         r.selected.dst>=scan.initial_node_slots||r.selected.lca>=scan.initial_node_slots||
         !recipe_equal(row.selected,r.selected)||row.eligible!=r.eligible||row.begun!=r.begun||
         row.rolled_back!=r.rolled_back||row.problem!=r.problem||row.problem_offset!=r.problem_offset||
         row.assignment.attempted!=a.attempted||row.assignment.verified!=a.verified||
         row.assignment.add_attempted!=a.add_attempted||row.assignment.added!=a.added)return false;
    }
  }
  size_t prefix{};while(prefix<w.last_count&&w.last[prefix].initialized)++prefix;
  for(size_t i=prefix;i<w.last_count;++i)if(w.last[i].initialized)return false;
  const auto context=prefix==w.last_count?prefix-1:
    prefix&&!w.last[prefix-1].replay.begun&&w.last[prefix-1].replay.problem!=errc::none?prefix-1:prefix;
  if(w.last_row!=w.last[context].row||w.last_source_id!=w.last[context].source_id)return false;
  if(logical)for(const auto& r:logical->rank)if(!batch_empty(r.batch))return false;
  return true;
}
bool write_fanout_materialization_options(FILE* output,const fanout_materialization_options& o) noexcept {
  return o.lanes==1||fprintf(output,
    " fanout_materialization_lanes=%llu fanout_materialization_work_bytes=%llu fanout_materialization_output_bytes=%llu fanout_scan_packet_pairs=%llu fanout_scan_source_policy=%u",
    static_cast<unsigned long long>(o.lanes),static_cast<unsigned long long>(o.work_bytes),
    static_cast<unsigned long long>(o.output_bytes),static_cast<unsigned long long>(o.packet_pairs),unsigned(o.source_policy))>=0;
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
bool source_policy_valid(const fanout_materialization_options& o,const radius_spr_parallel_report& n) noexcept {
  const auto& f=n.sources;uint64_t leaves{};
  if(n.source_policy!=(n.scan.attempted?o.source_policy:radius_spr_source_policy::all_nodes))return false;
  if(!n.scan.attempted||o.source_policy==radius_spr_source_policy::all_nodes)
    return !f.prepared&&!f.leaf_sources&&!f.representative_sources&&!f.condensed_sources&&!f.workspace_bytes&&!f.preparation_ns;
  return f.leaf_sources<=n.scan.initial_nodes&&f.representative_sources<=f.leaf_sources&&f.condensed_sources<=f.leaf_sources&&
    (!f.prepared||(n.scan.baseline_scored&&checked_add(f.representative_sources,f.condensed_sources,leaves)&&leaves==f.leaf_sources));
}
bool packet_empty(const radius_spr_ranked_packet_report& p) noexcept {
  return !p.enumeration_complete&&!p.attempted_packets&&!p.completed_packets&&!p.last_begin&&!p.last_end&&
    !p.peak_packet_pairs&&batch_empty(p.last_batch);
}
bool parallel_packet_valid(const fanout_materialization_options& o,const radius_spr_collect_options& collect,
    bool attempted,const radius_spr_parallel_report& n,const resident_fanout_scan_lane_report* lanes,
    const radius_spr_ranked_packet_report& p,bool retained) noexcept {
  const auto& s=n.scan;const auto& b=p.last_batch;uint64_t initialized{},invalid{},scored{},queries{},profitable{},ties{},worse{},end{};
  if(!o.packet_pairs||n.journal_complete||
     n.trial_history!=(s.attempted?spr_trial_history::reuse_scratch:spr_trial_history::retain_history)||
     n.initialized_lanes>o.lanes||n.active_lanes>n.initialized_lanes||
     s.pairs>collect.pair_cap||s.invalid_pairs>s.pairs||s.scored_pairs>s.pairs-s.invalid_pairs||
     s.ranked_moves>collect.max_moves||(s.ranked_moves&&!s.complete)||s.baseline_ua_score>s.baseline_score||
     s.node_slots||s.edge_slots||p.completed_packets>p.attempted_packets||p.attempted_packets-p.completed_packets>1||
     p.last_begin>p.last_end||p.last_end>s.pairs||p.last_end-p.last_begin>o.packet_pairs||
     p.peak_packet_pairs>o.packet_pairs||p.last_end-p.last_begin>p.peak_packet_pairs||
     (p.attempted_packets&&!p.enumeration_complete)||
     (s.complete&&(!attempted||!p.enumeration_complete||!s.baseline_scored||s.incomplete||s.cancelled||
       p.completed_packets!=p.attempted_packets||p.last_end!=s.pairs))||
     (!attempted&&(!packet_empty(p)||s.attempted||s.pairs||n.initialized_lanes||n.active_lanes)))return false;
  const auto width=p.last_end-p.last_begin;
  const auto active=width<o.lanes?width:o.lanes;
  if(n.active_lanes>active||(!p.attempted_packets&&(!packet_empty(p)&&!p.enumeration_complete))||
     (!p.attempted_packets&&(p.last_begin||p.last_end||p.peak_packet_pairs||!batch_empty(b)||n.active_lanes))||
     !batch_valid(b,n.active_lanes,b.submitted,b.succeeded,b.failed,b.cancelled))return false;
  end=p.last_begin;
  for(size_t i=0;i<4;++i){const auto& l=lanes[i];const auto& scan=l.scan;
    if(unsigned(l.status)>unsigned(sampling_job_status::cancelled)||l.status==sampling_job_status::running||
       scan.committed||scan.selected||(scan.attempted&&!l.initialized)||
       scan.invalid_pairs>scan.pairs||scan.scored_pairs>scan.pairs-scan.invalid_pairs||
       (l.status==sampling_job_status::succeeded&&!scan.complete))return false;
    initialized+=l.initialized;
    if(i<n.active_lanes){const auto count=width/n.active_lanes+uint64_t(i<width%n.active_lanes);
      if(l.begin!=end||!checked_add(end,count,end)||l.end!=end||scan.pairs>count||
         (l.status==sampling_job_status::succeeded&&scan.pairs!=count))return false;
    }else if(l.begin||l.end||scan.attempted||scan.complete||scan.pairs||scan.query_count)return false;
    if((!attempted||i>=o.lanes)&&(l.initialized||l.initialize_ns||l.allocation_delta||l.copy_delta||
       l.status!=sampling_job_status::pending||l.problem!=errc::none||l.problem_offset))return false;
    if(scan.attempted&&(scan.initial_nodes!=s.initial_nodes||scan.initial_edges!=s.initial_edges||
       scan.initial_node_slots!=(retained?s.initial_node_slots:s.initial_nodes)||
       scan.initial_edge_slots!=(retained?s.initial_edge_slots:s.initial_edges)||
       scan.live_nodes!=scan.initial_nodes||scan.live_edges!=scan.initial_edges))return false;
    if(!checked_add(invalid,scan.invalid_pairs,invalid)||!checked_add(scored,scan.scored_pairs,scored)||
       !checked_add(queries,scan.query_count,queries)||!checked_add(profitable,scan.improving,profitable)||
       !checked_add(ties,scan.ties,ties)||!checked_add(worse,scan.worse,worse))return false;
  }
  return initialized==n.initialized_lanes&&invalid<=s.invalid_pairs&&scored<=s.scored_pairs&&queries<=s.query_count&&
    profitable<=s.profitable_pairs&&ties<=s.ties&&worse<=s.worse&&
    checked_add(s.profitable_pairs,s.ties,end)&&checked_add(end,s.worse,end)&&end==s.scored_pairs&&
    (!s.complete||(checked_add(s.invalid_pairs,s.scored_pairs,end)&&end==s.pairs));
}
bool parallel_scan_valid(const fanout_materialization_options& o,const radius_spr_collect_options& collect,
    bool attempted,uint64_t source_id,const radius_spr_parallel_report& native,
    const resident_fanout_scan_lane_report* lanes,const sampling_spr_batch_metrics* batch,
    const resident_walk_fanout_report* logical,size_t logical_row=0,
    const radius_spr_ranked_packet_report* packet=nullptr,bool retained=false) noexcept {
  if(!validate_fanout_materialization_options(o,1))return false;
  const auto& n=native;const auto& s=n.scan;const sampling_spr_batch_metrics empty{};const auto& b=batch?*batch:empty;
  if(!source_policy_valid(o,n))return false;
  if(o.packet_pairs){
    if(!packet||!parallel_packet_valid(o,collect,attempted,n,lanes,*packet,retained))return false;
    if(logical&&attempted){const auto& current=logical->jobs[logical_row].search;
      if(current.complete!=s.complete||current.pairs!=s.pairs||current.scored_pairs!=s.scored_pairs||
         current.invalid_pairs!=s.invalid_pairs||current.query_count!=s.query_count||current.ranked_moves!=s.ranked_moves||
         current.baseline_score!=s.baseline_score||current.baseline_ua_score!=s.baseline_ua_score)return false;}
    return true;
  }
  if(packet&&!packet_empty(*packet))return false;
  uint64_t initialized{},invalid{},scored{},improving{},ties{},worse{},queries{},end{};
  if(n.trial_history!=(s.attempted?spr_trial_history::reuse_scratch:spr_trial_history::retain_history)||
     n.initialized_lanes>o.lanes||n.active_lanes>o.lanes||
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
    const auto& current=logical->jobs[logical_row].search;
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
    const resident_walk_fanout_report* logical,uint64_t count) noexcept {
  if(!validate_fanout_materialization_options(o,count)||r.count>4||r.attempted_scans>count||
     r.completed_scans>r.attempted_scans||r.attempted_scans-r.completed_scans>1||
     (r.count&&r.count!=count)||(r.attempted_scans&&r.count!=count)||
     r.last_row>=count||(r.attempted_scans&&r.last_row>=r.attempted_scans))return false;
  const auto& p=r.source_preparation;uint64_t remap{};
  if(!o.packet_pairs){if(p.attempted||p.completed||p.total_ns||p.allocations||p.copy_bytes||p.remap_bytes)return false;}
  else if(p.completed>p.attempted||p.attempted>count||p.attempted-p.completed>1||
      (r.attempted_scans&&p.completed!=count)||p.remap_bytes%sizeof(uint64_t)||
      (!p.attempted&&(p.total_ns||p.allocations||p.copy_bytes||p.remap_bytes))||
      !checked_mul(r.native.scan.initial_node_slots,sizeof(uint64_t),remap)||
      (r.attempted_scans&&p.remap_bytes<remap))return false;
  const auto& t=r.total_batch;uint64_t tasks{},finished{};
  uint64_t rounds=o.packet_pairs?collect.pair_cap/o.packet_pairs+uint64_t(collect.pair_cap%o.packet_pairs!=0):1;
  if(!checked_mul(rounds,o.lanes,tasks)||!checked_mul(tasks,r.attempted_scans,tasks))tasks=__UINT64_MAX__;
  if(t.workers_requested>64||
     t.workers_used>o.lanes||t.workers_used>t.workers_requested||t.submitted>tasks||
     !checked_add(t.succeeded,t.failed,finished)||finished>t.submitted||
     !checked_add(finished,t.cancelled,finished)||finished>tasks||
     (!t.started&&(t.submitted||finished))||
     r.batch.submitted>t.submitted||r.batch.succeeded>t.succeeded||r.batch.failed>t.failed||
     r.batch.cancelled>t.cancelled||r.batch.aggregate_reserved_bytes>t.aggregate_reserved_bytes||
     (!r.attempted_scans&&(r.completed_scans||r.last_row||!batch_empty(t))))return false;
  if(r.attempted&&!r.attempted_scans)return false;
  if(r.attempted_scans&&(r.completed_scans<r.last_row||r.completed_scans>r.last_row+1||
      (r.completed_scans==r.attempted_scans&&
        (!r.native.scan.complete||r.last_row+1!=r.attempted_scans||
         t.failed||t.cancelled||t.succeeded!=t.submitted))))return false;
  if(logical&&r.attempted&&r.source_id!=logical->jobs[r.last_row].id)return false;
  return parallel_scan_valid(o,collect,r.attempted,r.source_id,r.native,r.lanes,&r.batch,logical,size_t(r.last_row),&r.packets);
}
namespace {
bool packets_empty(const resident_walk_packet_metrics& p) noexcept {
  return !p.logical_queries&&!p.scan_packets&&!p.lookup_attempted&&!p.lookup_completed&&!p.lookup_packets&&
    !p.lookup_pairs&&!p.lookup_scored_pairs&&!p.lookup_queries&&!p.lookup_ns&&!p.physical_queries;
}
using cache_field=uint64_t resident_walk_cache_metrics::*;
constexpr cache_field cache_sums[]{&resident_walk_cache_metrics::calls,
  &resident_walk_cache_metrics::build_attempts,&resident_walk_cache_metrics::builds,&resident_walk_cache_metrics::reuses,
  &resident_walk_cache_metrics::promotion_attempts,&resident_walk_cache_metrics::promotions,
  &resident_walk_cache_metrics::baseline_node_site_cells,&resident_walk_cache_metrics::baseline_edge_site_cells,&resident_walk_cache_metrics::prepare_ns,
  &resident_walk_cache_metrics::dirty_nodes,&resident_walk_cache_metrics::node_site_cells,&resident_walk_cache_metrics::edge_site_cells,
  &resident_walk_cache_metrics::mask_write_bytes,&resident_walk_cache_metrics::parent_writes,&resident_walk_cache_metrics::appended_rows,
  &resident_walk_cache_metrics::reused_rows,&resident_walk_cache_metrics::maintenance_ns};
constexpr cache_field cache_maxima[]{&resident_walk_cache_metrics::prepared_nodes,&resident_walk_cache_metrics::active_sites,
  &resident_walk_cache_metrics::mask_cells,&resident_walk_cache_metrics::mask_bytes,&resident_walk_cache_metrics::workspace_bytes};
bool cache_work_empty(const resident_walk_cache_metrics& c) noexcept {
  for(const auto field:cache_sums)if(field!=&resident_walk_cache_metrics::calls&&c.*field)return false;
  for(const auto field:cache_maxima)if(c.*field)return false;
  return true;
}
bool cache_empty(const resident_walk_cache_metrics& c) noexcept {
  return !c.calls&&c.scoring==working_fitch_scoring::full_tree&&c.policy==radius_spr_walk_cache_policy::rebuild&&cache_work_empty(c);
}
bool add_cache(resident_walk_cache_metrics& a,const resident_walk_cache_metrics& b) noexcept {
  if((!b.calls&&!cache_empty(b))||(a.calls&&b.calls&&(a.scoring!=b.scoring||a.policy!=b.policy)))return false;
  if(!a.calls&&b.calls){a.scoring=b.scoring;a.policy=b.policy;}
  for(const auto field:cache_sums)if(!checked_add(a.*field,b.*field,a.*field))return false;
  for(const auto field:cache_maxima)if(b.*field>a.*field)a.*field=b.*field;
  return true;
}
bool same_cache(const resident_walk_cache_metrics& a,const resident_walk_cache_metrics& b) noexcept {
  if(a.scoring!=b.scoring||a.policy!=b.policy)return false;
  for(const auto field:cache_sums)if(a.*field!=b.*field)return false;
  for(const auto field:cache_maxima)if(a.*field!=b.*field)return false;
  return true;
}
bool cohort_empty(const resident_walk_cohort_metrics& c) noexcept {
  return !c.forks_attempted&&!c.forks_completed&&!c.fork_ns&&!c.promotions_attempted&&
    !c.promotions_completed&&!c.promoted_lanes&&!c.promotion_ns&&cache_empty(c.cache);
}
bool add_cohort(resident_walk_cohort_metrics& a,const resident_walk_cohort_metrics& b) noexcept {
  return checked_add(a.forks_attempted,b.forks_attempted,a.forks_attempted)&&
    checked_add(a.forks_completed,b.forks_completed,a.forks_completed)&&checked_add(a.fork_ns,b.fork_ns,a.fork_ns)&&
    checked_add(a.promotions_attempted,b.promotions_attempted,a.promotions_attempted)&&
    checked_add(a.promotions_completed,b.promotions_completed,a.promotions_completed)&&
    checked_add(a.promoted_lanes,b.promoted_lanes,a.promoted_lanes)&&checked_add(a.promotion_ns,b.promotion_ns,a.promotion_ns)&&add_cache(a.cache,b.cache);
}
bool same_cohort(const resident_walk_cohort_metrics& a,const resident_walk_cohort_metrics& b) noexcept {
  return a.forks_attempted==b.forks_attempted&&a.forks_completed==b.forks_completed&&a.fork_ns==b.fork_ns&&
    a.promotions_attempted==b.promotions_attempted&&a.promotions_completed==b.promotions_completed&&
    a.promoted_lanes==b.promoted_lanes&&a.promotion_ns==b.promotion_ns&&same_cache(a.cache,b.cache);
}
bool cache_valid(const fanout_materialization_options& o,uint64_t steps,const resident_walk_cohort_metrics& cohort,
    const radius_spr_walk_trajectory_metrics& e,bool complete) noexcept {
  const auto& c=cohort.cache;
  if(!o.packet_pairs)return cache_empty(c);
  if(!c.calls)return cache_empty(c)&&!complete&&!e.scan_calls&&!cohort.forks_attempted&&!cohort.promotions_attempted;
  if(c.calls!=1)return false;
  if(c.scoring==working_fitch_scoring::full_tree)return c.policy==radius_spr_walk_cache_policy::rebuild&&cache_work_empty(c);
  if(c.scoring!=working_fitch_scoring::affected_ancestors||c.policy!=radius_spr_walk_cache_policy::incremental)return false;
  uint64_t cells{},edge_cells{},rows{},planned{},writes{},parents{},observations{};
  if(c.build_attempts>1||c.build_attempts>e.scan_calls||c.builds>c.build_attempts||
     c.promotion_attempts>cohort.promotions_attempted||c.promotions>c.promotion_attempts||
     c.promotion_attempts-c.promotions>1||c.reuses>cohort.promotions_completed||
     !checked_add(c.builds,c.reuses,observations)||observations>e.scan_calls||
     ((c.reuses||c.promotion_attempts)&&!c.builds)||
     !checked_add(c.appended_rows,c.reused_rows,writes)||writes>c.promotion_attempts||
     !checked_mul(c.promotion_attempts,4,parents)||c.parent_writes>parents||
     c.mask_write_bytes>c.node_site_cells||c.workspace_bytes<c.mask_bytes||
     !checked_mul(c.prepared_nodes,c.active_sites,cells)||c.mask_cells>cells||
     !checked_mul(c.prepared_nodes?c.prepared_nodes-1:0,c.active_sites,edge_cells)||
     c.baseline_node_site_cells>c.mask_cells||c.baseline_edge_site_cells>edge_cells)return false;
  if(!c.build_attempts&&(c.prepared_nodes||c.active_sites||c.mask_cells||c.mask_bytes||c.workspace_bytes||
       c.baseline_node_site_cells||c.baseline_edge_site_cells||c.prepare_ns))return false;
  if(!c.promotion_attempts&&(c.dirty_nodes||c.node_site_cells||c.edge_site_cells||c.mask_write_bytes||
       c.parent_writes||c.appended_rows||c.reused_rows||c.maintenance_ns))return false;
  if(c.builds&&(!c.prepared_nodes||c.mask_cells!=cells||c.baseline_node_site_cells!=cells||
       c.baseline_edge_site_cells!=edge_cells||!checked_add(c.prepared_nodes,steps,rows)||
       !checked_mul(rows,c.active_sites,planned)||c.mask_bytes<planned))return false;
  return !complete||(c.build_attempts==1&&c.builds==1&&observations==e.scan_calls&&
    c.promotion_attempts==cohort.promotions_completed&&c.promotions==c.promotion_attempts&&
    c.reuses==c.promotions&&writes==c.promotions&&c.mask_write_bytes==c.node_site_cells);
}
bool cohort_valid(const fanout_materialization_options& o,uint64_t steps,const resident_walk_cohort_metrics& c,
    const radius_spr_walk_trajectory_metrics& e,bool complete) noexcept {
  if(!o.packet_pairs)return cohort_empty(c);
  uint64_t promoted{},attempted{};
  return !e.refresh_attempted&&!e.refresh_completed&&!e.refresh_ns&&!e.refresh_allocations&&!e.refresh_copy_bytes&&!e.refresh_remap_bytes&&
    c.forks_completed<=c.forks_attempted&&c.forks_attempted<=o.lanes&&c.forks_attempted-c.forks_completed<=1&&
    c.promotions_completed<=c.promotions_attempted&&c.promotions_attempted<steps&&
    c.promotions_attempted-c.promotions_completed<=1&&checked_mul(c.promotions_completed,o.lanes,promoted)&&
    checked_mul(c.promotions_attempted,o.lanes,attempted)&&c.promoted_lanes>=promoted&&c.promoted_lanes<=attempted&&
    (c.promotions_attempted==c.promotions_completed||c.promoted_lanes<attempted)&&
    (c.promotions_attempted||(!c.promotion_ns&&!c.promoted_lanes))&&
    (e.scan_calls?e.scan_calls==c.promotions_completed+1:(!c.forks_attempted&&!c.forks_completed&&!c.fork_ns&&
      !c.promotions_attempted&&!c.promotions_completed&&!c.promoted_lanes&&!c.promotion_ns))&&
    (!c.promotions_attempted||c.forks_completed==o.lanes)&&
    (!complete||(c.forks_completed==o.lanes&&c.promotions_attempted==c.promotions_completed))&&cache_valid(o,steps,c,e,complete);
}
bool add_packets(resident_walk_packet_metrics& a,const resident_walk_packet_metrics& b) noexcept {
  return checked_add(a.logical_queries,b.logical_queries,a.logical_queries)&&checked_add(a.scan_packets,b.scan_packets,a.scan_packets)&&
    checked_add(a.lookup_attempted,b.lookup_attempted,a.lookup_attempted)&&checked_add(a.lookup_completed,b.lookup_completed,a.lookup_completed)&&
    checked_add(a.lookup_packets,b.lookup_packets,a.lookup_packets)&&checked_add(a.lookup_pairs,b.lookup_pairs,a.lookup_pairs)&&
    checked_add(a.lookup_scored_pairs,b.lookup_scored_pairs,a.lookup_scored_pairs)&&checked_add(a.lookup_queries,b.lookup_queries,a.lookup_queries)&&
    checked_add(a.lookup_ns,b.lookup_ns,a.lookup_ns)&&checked_add(a.physical_queries,b.physical_queries,a.physical_queries);
}
bool same_packets(const resident_walk_packet_metrics& a,const resident_walk_packet_metrics& b) noexcept {
  return a.logical_queries==b.logical_queries&&a.scan_packets==b.scan_packets&&a.lookup_attempted==b.lookup_attempted&&
    a.lookup_completed==b.lookup_completed&&a.lookup_packets==b.lookup_packets&&a.lookup_pairs==b.lookup_pairs&&
    a.lookup_scored_pairs==b.lookup_scored_pairs&&a.lookup_queries==b.lookup_queries&&a.lookup_ns==b.lookup_ns&&
    a.physical_queries==b.physical_queries;
}
bool packets_valid(const fanout_materialization_options& o,const radius_spr_walk_options& operation,
    const resident_walk_packet_metrics& p,const radius_spr_walk_trajectory_metrics& e,bool complete) noexcept {
  if(!o.packet_pairs)return packets_empty(p);
  uint64_t queries{},tasks{},passes{};
  return operation.selection==radius_spr_walk_selection::random_uniform&&
    p.lookup_completed<=p.lookup_attempted&&p.lookup_attempted<=e.scan_calls&&p.lookup_attempted-p.lookup_completed<=1&&
    p.lookup_scored_pairs<=p.lookup_pairs&&p.lookup_queries==p.lookup_scored_pairs&&
    checked_add(p.logical_queries,p.lookup_queries,queries)&&queries==p.physical_queries&&
    checked_add(p.scan_packets,p.lookup_packets,passes)&&checked_mul(passes,o.lanes,tasks)&&e.submitted<=tasks&&
    (e.scan_calls||packets_empty(p))&&(!complete||p.lookup_completed==p.lookup_attempted);
}
bool walk_execution_empty(const radius_spr_walk_trajectory_metrics& e) noexcept {
  return !e.scan_calls&&!e.refresh_attempted&&!e.refresh_completed&&!e.workers_requested&&!e.workers_used&&
    !e.submitted&&!e.succeeded&&!e.failed&&!e.cancelled&&!e.aggregate_reserved_bytes&&!e.scan_ns&&!e.refresh_ns&&
    !e.total_ns&&!e.refresh_allocations&&!e.refresh_copy_bytes&&!e.refresh_remap_bytes;
}
bool commits_only_history(const radius_spr_walk_step& s) noexcept {
  return !s.attempted||(s.main_history==radius_spr_walk_main_history::commits_only&&
    !s.history_attempted&&!s.history_completed&&!s.history_ns&&!s.history_complete);
}
bool walk_execution_valid(const radius_spr_walk_trajectory_metrics& e,uint64_t steps,uint64_t lanes,bool complete,
    const resident_walk_packet_metrics* p=nullptr,const resident_walk_cohort_metrics* c=nullptr) noexcept {
  uint64_t tasks{},finished{};
  const auto rebuilt=c?c->promotions_completed:e.refresh_completed;
  if(p){uint64_t passes{};if(!checked_add(p->scan_packets,p->lookup_packets,passes)||!checked_mul(passes,lanes,tasks))return false;}
  else if(!checked_mul(e.scan_calls,lanes,tasks))return false;
  return e.scan_calls<=steps&&e.refresh_attempted<steps&&e.refresh_completed<=e.refresh_attempted&&
    e.refresh_attempted<=e.scan_calls&&e.scan_calls<=rebuilt+1&&e.workers_requested<=64&&
    e.workers_used<=e.workers_requested&&e.workers_used<=lanes&&
    e.submitted<=tasks&&checked_add(e.succeeded,e.failed,finished)&&finished<=e.submitted&&
    checked_add(finished,e.cancelled,finished)&&finished<=tasks&&
    (!e.scan_calls|| (e.workers_requested&&e.aggregate_reserved_bytes))&&
    (e.scan_calls||walk_execution_empty(e))&&e.scan_ns<=e.total_ns&&e.refresh_ns<=e.total_ns&&
    e.refresh_remap_bytes<=uint64_t(__INT64_MAX__)&&e.refresh_remap_bytes%sizeof(uint64_t)==0&&
    (e.refresh_attempted||(!e.refresh_ns&&!e.refresh_allocations&&!e.refresh_copy_bytes&&!e.refresh_remap_bytes))&&
    (!complete||(e.scan_calls&&!e.failed&&!e.cancelled&&e.succeeded==e.submitted&&
      e.refresh_attempted==e.refresh_completed&&e.scan_calls==rebuilt+1));
}
bool add_walk_execution(radius_spr_walk_trajectory_metrics& a,const radius_spr_walk_trajectory_metrics& b) noexcept {
  if(!checked_add(a.scan_calls,b.scan_calls,a.scan_calls)||!checked_add(a.refresh_attempted,b.refresh_attempted,a.refresh_attempted)||
     !checked_add(a.refresh_completed,b.refresh_completed,a.refresh_completed)||!checked_add(a.submitted,b.submitted,a.submitted)||
     !checked_add(a.succeeded,b.succeeded,a.succeeded)||!checked_add(a.failed,b.failed,a.failed)||!checked_add(a.cancelled,b.cancelled,a.cancelled)||
     !checked_add(a.scan_ns,b.scan_ns,a.scan_ns)||!checked_add(a.refresh_ns,b.refresh_ns,a.refresh_ns)||!checked_add(a.total_ns,b.total_ns,a.total_ns)||
     !checked_add(a.refresh_allocations,b.refresh_allocations,a.refresh_allocations)||!checked_add(a.refresh_copy_bytes,b.refresh_copy_bytes,a.refresh_copy_bytes))return false;
  if(b.workers_requested>a.workers_requested)a.workers_requested=b.workers_requested;
  if(b.workers_used>a.workers_used)a.workers_used=b.workers_used;
  if(b.aggregate_reserved_bytes>a.aggregate_reserved_bytes)a.aggregate_reserved_bytes=b.aggregate_reserved_bytes;
  if(b.refresh_remap_bytes>a.refresh_remap_bytes)a.refresh_remap_bytes=b.refresh_remap_bytes;
  return true;
}
bool same_walk_execution(const radius_spr_walk_trajectory_metrics& a,const radius_spr_walk_trajectory_metrics& b) noexcept {
  return a.scan_calls==b.scan_calls&&a.refresh_attempted==b.refresh_attempted&&a.refresh_completed==b.refresh_completed&&
    a.workers_requested==b.workers_requested&&a.workers_used==b.workers_used&&a.submitted==b.submitted&&
    a.succeeded==b.succeeded&&a.failed==b.failed&&a.cancelled==b.cancelled&&a.aggregate_reserved_bytes==b.aggregate_reserved_bytes&&
    a.scan_ns==b.scan_ns&&a.refresh_ns==b.refresh_ns&&a.total_ns==b.total_ns&&a.refresh_allocations==b.refresh_allocations&&
    a.refresh_copy_bytes==b.refresh_copy_bytes&&a.refresh_remap_bytes==b.refresh_remap_bytes;
}
}
bool validate_parallel_walk_report(const fanout_materialization_options& o,
    const radius_spr_walk_options& operation,const resident_parallel_walk_report& r,
    uint64_t start,const resident_walk_phase_report* logical,uint64_t count) noexcept {
  if(!validate_fanout_materialization_options(o,count)||!operation.radius||!operation.pair_cap||
     !operation.max_steps||operation.max_steps>final_walk_step_capacity||r.count>4||r.last_row>=count||
     r.attempted_rows>count||r.completed_rows>r.attempted_rows||r.attempted_rows-r.completed_rows>1)return false;
  if((!r.attempted&&(r.completed||r.source_id||r.count||r.attempted_rows||r.completed_rows||r.last_row||
       r.main_history!=radius_spr_walk_main_history::all_trials))||
     (r.attempted&&(o.lanes==1||r.main_history!=radius_spr_walk_main_history::commits_only||r.count!=count||!r.attempted_rows||
       r.completed!=(r.completed_rows==count)||r.last_row>=r.attempted_rows)))return false;
  radius_spr_walk_trajectory_metrics total{};resident_walk_packet_metrics packet_total{};resident_walk_cohort_metrics cohort_total{};uint64_t last_row{},source_id{};
  for(size_t row=0;row<4;++row){const auto& v=r.rows[row];const auto& e=v.execution;
    if(v.attempted!=(row<r.attempted_rows)||v.completed!=(row<r.completed_rows)||
       (!v.attempted&&!walk_execution_empty(e))||!walk_execution_valid(e,operation.max_steps,o.lanes,v.completed,o.packet_pairs?&v.packets:nullptr,o.packet_pairs?&v.cohort:nullptr)||
       !cohort_valid(o,operation.max_steps,v.cohort,e,v.completed)||!add_cohort(cohort_total,v.cohort)||
       !packets_valid(o,operation,v.packets,e,v.completed)||!add_walk_execution(total,e)||!add_packets(packet_total,v.packets))return false;
    if(e.scan_calls)last_row=row;
    if(logical&&o.lanes>1&&row<count){const auto& native=logical->jobs[row].search;
      if(!commits_only_history(native.last)||(native.attempted&&!v.attempted)||e.scan_calls>native.attempted_steps||native.attempted_steps-e.scan_calls>1||
         (o.packet_pairs&&v.packets.logical_queries!=native.query_count)||
         (v.completed&&(!native.attempted||!native.last.completed))||
         ((native.step_limit_reached||native.no_eligible||native.worsening_budget_exhausted)&&!v.completed))return false;
    }
  }
  if(!same_walk_execution(total,r.execution)||!same_packets(packet_total,r.packets)||!same_cohort(cohort_total,r.cohort)||(total.scan_calls&&r.last_row!=last_row)||
     (r.attempted&&(!checked_add(start,r.last_row,source_id)||r.source_id!=source_id)))return false;
  const auto& s=r.last_scan.scan;
  radius_spr_collect_options collect{operation.radius,operation.pair_cap,1};
  if(!parallel_scan_valid(o,collect,total.scan_calls!=0,total.scan_calls?r.source_id:0,r.last_scan,r.lanes,nullptr,nullptr,0,&r.last_packets,o.packet_pairs!=0)||
     (r.completed&&!s.complete&&(!o.packet_pairs||!r.last_lookup))||
     (r.last_lookup&&(!o.packet_pairs||!r.packets.lookup_attempted))||
     (!o.packet_pairs&&r.last_lookup))return false;
  if(logical&&r.attempted&&!r.last_lookup){const auto& last=logical->jobs[r.last_row].search.last;const auto& scan=last.scan;
    if(scan.attempted&&(scan.pairs!=s.pairs||scan.invalid_pairs!=s.invalid_pairs||scan.scored_pairs!=s.scored_pairs||
       scan.baseline_scored!=s.baseline_scored||scan.baseline_score!=s.baseline_score||scan.baseline_ua_score!=s.baseline_ua_score||
       scan.query_count!=s.query_count||last.history_completed>last.history_attempted||last.history_attempted>s.pairs))return false;
  }
  return true;
}
bool validate_parallel_checkpoint_report(const fanout_materialization_options& o,
    const radius_spr_walk_options& operation,const resident_parallel_checkpoint_report& r,
    uint64_t start,uint64_t count,const resident_merger_walk_checkpoints_report* logical) noexcept {
  if(!validate_fanout_materialization_options(o,count)||!operation.radius||!operation.pair_cap||
     !operation.max_steps||operation.max_steps>4||r.count>4||r.attempted_levels>operation.max_steps||
     r.completed_levels>r.attempted_levels||r.attempted_levels-r.completed_levels>1||
     (r.attempted&&(o.lanes==1||r.main_history!=radius_spr_walk_main_history::commits_only||r.count!=count||!r.attempted_levels))||
     (!r.attempted&&(r.completed||r.count||r.attempted_levels||r.completed_levels||
       r.main_history!=radius_spr_walk_main_history::all_trials))||
     (r.completed&&r.completed_levels!=r.attempted_levels))return false;
  radius_spr_walk_trajectory_metrics total{};resident_walk_packet_metrics packet_total{};resident_walk_cohort_metrics cohort_total{};uint64_t last_level{},last_row{};
  for(size_t k=0;k<4;++k){const auto& level=r.level[k];
    if(level.attempted!=(k<r.attempted_levels)||level.completed!=(k<r.completed_levels)||
       level.active_rows>count||level.attempted_rows>level.active_rows||
       level.completed_rows>level.attempted_rows||level.attempted_rows-level.completed_rows>1||
       (level.attempted&&(!level.active_rows||!level.attempted_rows))||
       (!level.attempted&&(level.active_rows||level.attempted_rows||level.completed_rows))||
       (level.completed&&level.completed_rows!=level.active_rows))return false;
    radius_spr_walk_trajectory_metrics sum{};resident_walk_packet_metrics packet_sum{};resident_walk_cohort_metrics cohort_sum{};uint64_t attempted{},completed{};
    for(size_t row=0;row<4;++row){const auto& v=level.rows[row];
      if((row>=count&&(v.attempted||v.completed))||(v.completed&&!v.attempted)||
         (!v.attempted&&!walk_execution_empty(v.execution))||
         !walk_execution_valid(v.execution,1,o.lanes,v.completed,o.packet_pairs?&v.packets:nullptr,o.packet_pairs?&v.cohort:nullptr)||
         !cohort_valid(o,1,v.cohort,v.execution,v.completed)||!add_cohort(cohort_sum,v.cohort)||
         !packets_valid(o,operation,v.packets,v.execution,v.completed)||!add_packets(packet_sum,v.packets)||
         !add_walk_execution(sum,v.execution))return false;
      attempted+=v.attempted;completed+=v.completed;
      if(v.execution.scan_calls){last_level=k;last_row=row;}
      if(logical&&o.lanes>1){const auto& source=logical->level[k];const auto& native=source.jobs[row].segment;
        if(!batch_empty(source.search)||!commits_only_history(native.last)||(v.attempted&&!source.jobs[row].active)||
           (o.packet_pairs&&v.packets.logical_queries!=native.query_count)||
           (native.attempted&&!v.attempted)||(v.completed&&source.jobs[row].status!=sampling_job_status::succeeded))return false;
      }
    }
    if(attempted!=level.attempted_rows||completed!=level.completed_rows||
       !same_walk_execution(sum,level.execution)||!same_packets(packet_sum,level.packets)||!same_cohort(cohort_sum,level.cohort)||
       !add_cohort(cohort_total,cohort_sum)||
       !add_packets(packet_total,packet_sum)||!add_walk_execution(total,sum))return false;
    if(logical&&o.lanes>1&&level.attempted&&
       (!logical->level[k].attempted||logical->level[k].active_rows!=level.active_rows||
        logical->level[k].successful!=level.completed))return false;
  }
  if(!same_walk_execution(total,r.execution)||!same_packets(packet_total,r.packets)||!same_cohort(cohort_total,r.cohort))return false;
  const bool scanned=total.scan_calls!=0;uint64_t source_id{};
  if(scanned){
    if(r.last_level!=last_level||r.last_row!=last_row||
       !checked_add(start,last_row,source_id)||r.source_id!=source_id)return false;
  }else if(r.last_level||r.last_row||r.source_id)return false;
  radius_spr_collect_options collect{operation.radius,operation.pair_cap,1};
  if(!parallel_scan_valid(o,collect,scanned,scanned?r.source_id:0,r.last_scan,r.lanes,nullptr,nullptr,0,&r.last_packets,o.packet_pairs!=0)||
     (r.last_lookup&&(!o.packet_pairs||!r.packets.lookup_attempted)))return false;
  if(logical&&scanned&&!r.last_lookup){const auto& last=logical->level[r.last_level].jobs[r.last_row].segment.last.scan;
    const auto& native=r.last_scan.scan;
    if(last.pairs!=native.pairs||last.scored_pairs!=native.scored_pairs||last.invalid_pairs!=native.invalid_pairs||
       last.query_count!=native.query_count||last.baseline_scored!=native.baseline_scored||
       last.baseline_score!=native.baseline_score||last.baseline_ua_score!=native.baseline_ua_score)return false;
  }
  return true;
}

namespace {
bool parallel_scan_fields(FILE* output,const char* prefix,const fanout_materialization_options& o,
    bool attempted,uint64_t source_id,const radius_spr_parallel_report& native,
    const resident_fanout_scan_lane_report* lanes,const sampling_spr_batch_metrics* batch,
    const radius_spr_ranked_packet_report* packet=nullptr,bool lookup=false) noexcept {
  if(o.lanes==1)return true;
  const auto& n=native;const auto& s=n.scan;const sampling_spr_batch_metrics empty{};const auto& b=batch?*batch:empty;
  const number fields[]{{"attempted",attempted},{"source_id",source_id},{"lanes",o.lanes},
    {"trial_history",uint64_t(n.trial_history)},
    {"journal_complete",n.journal_complete},{"initialized_lanes",n.initialized_lanes},{"active_lanes",n.active_lanes},
    {"initialize_ns",n.initialize_ns},{"enumeration_ns",n.enumeration_ns},{"source_current_bytes",n.source_current_bytes},
    {"controller_current_bytes",n.controller_current_bytes},{"reserved_bytes",n.reserved_bytes},
    {"source_policy",uint64_t(n.source_policy)},{"sources_prepared",n.sources.prepared},
    {"leaf_sources",n.sources.leaf_sources},{"representative_sources",n.sources.representative_sources},
    {"condensed_sources",n.sources.condensed_sources},{"source_workspace_bytes",n.sources.workspace_bytes},
    {"source_preparation_ns",n.sources.preparation_ns},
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
  if(o.packet_pairs&&packet){const auto& p=*packet;const auto& b=p.last_batch;
    const number fields[]{{"packet_enumeration_complete",p.enumeration_complete},{"packet_attempted",p.attempted_packets},
      {"packet_completed",p.completed_packets},{"packet_last_begin",p.last_begin},{"packet_last_end",p.last_end},
      {"packet_peak_pairs",p.peak_packet_pairs},{"last_lookup",lookup},{"packet_last_submitted",b.submitted},
      {"packet_last_succeeded",b.succeeded},{"packet_last_failed",b.failed},{"packet_last_cancelled",b.cancelled}};
    for(const auto& f:fields)if(fprintf(output," %s%s=%llu",prefix,f.name,static_cast<unsigned long long>(f.value))<0)return false;
  }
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
bool packet_fields(FILE* output,const char* prefix,const fanout_materialization_options& o,
    const resident_walk_packet_metrics& p) noexcept {
  if(!o.packet_pairs)return true;
  const number fields[]{{"logical_queries",p.logical_queries},{"scan_packets",p.scan_packets},
    {"lookup_attempted",p.lookup_attempted},{"lookup_completed",p.lookup_completed},{"lookup_packets",p.lookup_packets},
    {"lookup_pairs",p.lookup_pairs},{"lookup_scored_pairs",p.lookup_scored_pairs},{"lookup_queries",p.lookup_queries},
    {"lookup_ns",p.lookup_ns},{"physical_queries",p.physical_queries}};
  for(const auto& f:fields)if(fprintf(output," %s%s=%llu",prefix,f.name,static_cast<unsigned long long>(f.value))<0)return false;
  return true;
}
bool cohort_fields(FILE* output,const char* prefix,const fanout_materialization_options& o,
    const resident_walk_cohort_metrics& c) noexcept {
  if(!o.packet_pairs)return true;
  const number fields[]{{"forks_attempted",c.forks_attempted},{"forks_completed",c.forks_completed},{"fork_ns",c.fork_ns},
    {"promotions_attempted",c.promotions_attempted},{"promotions_completed",c.promotions_completed},
    {"promoted_lanes",c.promoted_lanes},{"promotion_ns",c.promotion_ns}};
  for(const auto& f:fields)if(fprintf(output," %scohort_%s=%llu",prefix,f.name,static_cast<unsigned long long>(f.value))<0)return false;
  const auto& ccache=c.cache;
  const number cache[]{{"calls",ccache.calls},{"scoring",uint64_t(ccache.scoring)},{"policy",uint64_t(ccache.policy)},
    {"build_attempts",ccache.build_attempts},{"builds",ccache.builds},{"reuses",ccache.reuses},
    {"promotion_attempts",ccache.promotion_attempts},{"promotions",ccache.promotions},
    {"prepared_nodes",ccache.prepared_nodes},{"active_sites",ccache.active_sites},{"mask_cells",ccache.mask_cells},
    {"mask_bytes",ccache.mask_bytes},{"workspace_bytes",ccache.workspace_bytes},
    {"baseline_node_site_cells",ccache.baseline_node_site_cells},{"baseline_edge_site_cells",ccache.baseline_edge_site_cells},
    {"prepare_ns",ccache.prepare_ns},{"dirty_nodes",ccache.dirty_nodes},{"node_site_cells",ccache.node_site_cells},
    {"edge_site_cells",ccache.edge_site_cells},{"mask_write_bytes",ccache.mask_write_bytes},{"parent_writes",ccache.parent_writes},
    {"appended_rows",ccache.appended_rows},{"reused_rows",ccache.reused_rows},{"maintenance_ns",ccache.maintenance_ns}};
  for(const auto& f:cache)if(fprintf(output," %scohort_cache_%s=%llu",prefix,f.name,static_cast<unsigned long long>(f.value))<0)return false;
  return true;
}
} // namespace
bool write_fanout_parallel_scan_fields(FILE* output,const fanout_materialization_options& o,
    const resident_fanout_scan_report& r) noexcept {
  if(o.lanes==1)return true;
  if(!parallel_scan_fields(output,"fanout_parallel_scan_",o,r.attempted,r.source_id,r.native,r.lanes,&r.batch,&r.packets))return false;
  const auto& b=r.total_batch;
  const auto& p=r.source_preparation;
  const number fields[]{{"count",r.count},{"attempted_scans",r.attempted_scans},{"completed_scans",r.completed_scans},{"last_row",r.last_row},
    {"total_started",b.started},{"total_workers_requested",b.workers_requested},{"total_workers_used",b.workers_used},
    {"total_submitted",b.submitted},{"total_succeeded",b.succeeded},{"total_failed",b.failed},{"total_cancelled",b.cancelled},
    {"total_reserved_bytes",b.aggregate_reserved_bytes},{"total_batch_ns",b.total_ns},
    {"source_preparation_attempted",p.attempted},{"source_preparation_completed",p.completed},
    {"source_preparation_total_ns",p.total_ns},{"source_preparation_allocations",p.allocations},
    {"source_preparation_copy_bytes",p.copy_bytes},{"source_preparation_remap_bytes",p.remap_bytes}};
  for(const auto& f:fields)if(fprintf(output," fanout_parallel_scan_%s=%llu",f.name,static_cast<unsigned long long>(f.value))<0)return false;
  return true;
}
bool write_parallel_walk_fields(FILE* output,const fanout_materialization_options& o,
    const resident_parallel_walk_report& r) noexcept {
  if(o.lanes==1)return true;
  const auto& e=r.execution;
  const number fields[]{{"attempted",r.attempted},{"completed",r.completed},{"source_id",r.source_id},{"lanes",o.lanes},
    {"main_history",uint64_t(r.main_history)},
    {"count",r.count},{"attempted_rows",r.attempted_rows},{"completed_rows",r.completed_rows},{"last_row",r.last_row},
    {"scan_calls",e.scan_calls},{"refresh_attempted",e.refresh_attempted},{"refresh_completed",e.refresh_completed},
    {"workers_requested",e.workers_requested},{"workers_used",e.workers_used},{"submitted",e.submitted},
    {"succeeded",e.succeeded},{"failed",e.failed},{"cancelled",e.cancelled},{"reserved_bytes",e.aggregate_reserved_bytes},
    {"scan_ns",e.scan_ns},{"refresh_ns",e.refresh_ns},{"total_ns",e.total_ns},{"refresh_allocations",e.refresh_allocations},
    {"refresh_copy_bytes",e.refresh_copy_bytes},{"refresh_remap_bytes",e.refresh_remap_bytes}};
  for(const auto& f:fields)if(fprintf(output," walk_parallel_%s=%llu",f.name,static_cast<unsigned long long>(f.value))<0)return false;
  if(!packet_fields(output,"walk_parallel_",o,r.packets))return false;
  if(!cohort_fields(output,"walk_parallel_",o,r.cohort))return false;
  for(size_t row=0;row<r.count;++row){const auto& v=r.rows[row];const auto& x=v.execution;
    const number fields[]{{"attempted",v.attempted},{"completed",v.completed},{"scan_calls",x.scan_calls},
      {"refresh_attempted",x.refresh_attempted},{"refresh_completed",x.refresh_completed},
      {"workers_requested",x.workers_requested},{"workers_used",x.workers_used},{"submitted",x.submitted},
      {"succeeded",x.succeeded},{"failed",x.failed},{"cancelled",x.cancelled},{"reserved_bytes",x.aggregate_reserved_bytes},
      {"scan_ns",x.scan_ns},{"refresh_ns",x.refresh_ns},{"total_ns",x.total_ns},{"refresh_allocations",x.refresh_allocations},
      {"refresh_copy_bytes",x.refresh_copy_bytes},{"refresh_remap_bytes",x.refresh_remap_bytes}};
    for(const auto& f:fields)if(fprintf(output," walk_parallel_row%zu_%s=%llu",row,f.name,static_cast<unsigned long long>(f.value))<0)return false;
    char prefix[64]{};snprintf(prefix,sizeof(prefix),"walk_parallel_row%zu_",row);
    if(!packet_fields(output,prefix,o,v.packets))return false;
    if(!cohort_fields(output,prefix,o,v.cohort))return false;
  }
  return parallel_scan_fields(output,"walk_parallel_scan_",o,e.scan_calls!=0,e.scan_calls?r.source_id:0,
    r.last_scan,r.lanes,nullptr,&r.last_packets,r.last_lookup);
}
bool write_parallel_checkpoint_fields(FILE* output,const fanout_materialization_options& o,
    const resident_parallel_checkpoint_report& r) noexcept {
  if(o.lanes==1)return true;
  const auto execution=[&](const char* prefix,const radius_spr_walk_trajectory_metrics& e) noexcept {
    const number fields[]{{"scan_calls",e.scan_calls},{"submitted",e.submitted},{"succeeded",e.succeeded},
      {"failed",e.failed},{"cancelled",e.cancelled},{"workers_requested",e.workers_requested},
      {"workers_used",e.workers_used},{"reserved_bytes",e.aggregate_reserved_bytes},
      {"scan_ns",e.scan_ns},{"total_ns",e.total_ns}};
    for(const auto& f:fields)if(fprintf(output," %s%s=%llu",prefix,f.name,
        static_cast<unsigned long long>(f.value))<0)return false;
    return true;
  };
  const number fields[]{{"attempted",r.attempted},{"completed",r.completed},{"count",r.count},
    {"main_history",uint64_t(r.main_history)},
    {"attempted_levels",r.attempted_levels},{"completed_levels",r.completed_levels},
    {"last_level",r.last_level},{"last_row",r.last_row},{"source_id",r.source_id},{"lanes",o.lanes}};
  for(const auto& f:fields)if(fprintf(output," checkpoint_parallel_%s=%llu",f.name,
      static_cast<unsigned long long>(f.value))<0)return false;
  if(!execution("checkpoint_parallel_",r.execution))return false;
  if(!packet_fields(output,"checkpoint_parallel_",o,r.packets))return false;
  if(!cohort_fields(output,"checkpoint_parallel_",o,r.cohort))return false;
  for(size_t k=0;k<r.attempted_levels;++k){const auto& level=r.level[k];
    const number fields[]{{"attempted",level.attempted},{"completed",level.completed},
      {"active_rows",level.active_rows},{"attempted_rows",level.attempted_rows},{"completed_rows",level.completed_rows}};
    for(const auto& f:fields)if(fprintf(output," checkpoint_parallel_level%zu_%s=%llu",k,f.name,
        static_cast<unsigned long long>(f.value))<0)return false;
    char prefix[80]{};snprintf(prefix,sizeof(prefix),"checkpoint_parallel_level%zu_",k);
    if(!execution(prefix,level.execution))return false;
    if(!packet_fields(output,prefix,o,level.packets))return false;
    if(!cohort_fields(output,prefix,o,level.cohort))return false;
    for(size_t row=0;row<r.count;++row){const auto& v=level.rows[row];
      if(fprintf(output," checkpoint_parallel_level%zu_row%zu_attempted=%u checkpoint_parallel_level%zu_row%zu_completed=%u",
          k,row,unsigned(v.attempted),k,row,unsigned(v.completed))<0)return false;
      snprintf(prefix,sizeof(prefix),"checkpoint_parallel_level%zu_row%zu_",k,row);
      if(!execution(prefix,v.execution))return false;
      if(!packet_fields(output,prefix,o,v.packets))return false;
      if(!cohort_fields(output,prefix,o,v.cohort))return false;
    }
  }
  return parallel_scan_fields(output,"checkpoint_parallel_scan_",o,r.execution.scan_calls!=0,
    r.execution.scan_calls?r.source_id:0,r.last_scan,r.lanes,nullptr,&r.last_packets,r.last_lookup);
}

bool write_merger_walk_fanout_response(FILE* output, const char* builder,
                             const resident_merger_walk_fanout_report& report) noexcept {
  const auto& common = report.common; const auto& fanout = report.fanout;
  if (!output || !builder || !*builder || !common.count || common.count > 4 ||
      !common.operation.max_steps || common.operation.max_steps > final_walk_step_capacity ||
      (fanout.materialization.lanes>1&&!batch_empty(common.phase.search)) ||
      !validate_parallel_walk_report(fanout.materialization,common.operation,common.phase.parallel_walk,
        common.start,&common.phase,common.count) ||
      !bounded_fanout(common.count,fanout) || (fanout.materialization_waves.last_count &&
        (fanout.materialization_waves.last[0].source_id<common.start||
         fanout.materialization_waves.last[0].source_id-common.start!=fanout.materialization_waves.last[0].row))) return false;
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
