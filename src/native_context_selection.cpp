#include <ogi_phylo/native_context_selection.hpp>
#include <ogi_phylo/native_witness.hpp>
#include "native_chart_part_internal.hpp"
#include "native_context_selection_internal.hpp"
#include "native_context_checked.hpp"
#include "native_context_witness_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool valid(const native_context_selection_limits& p) noexcept {
 const auto& c=p.candidates;const auto& e=p.extraction;
 return finite(c.min_leaves)&&finite(c.max_leaves)&&c.min_leaves<=c.max_leaves&&c.max_parts&&c.max_parts<=native_chart_part_ranked_capacity&&
  finite(c.max_source_nodes)&&finite(c.max_source_edges)&&finite(c.max_work)&&finite(c.multiplicity_cap)&&
  finite(e.max_source_nodes)&&finite(e.max_source_edges)&&finite(e.max_part_nodes)&&finite(e.max_part_edges)&&finite(e.max_part_leaves)&&finite(e.max_work)&&
  p.max_selected&&p.max_selected<=native_chart_part_capacity&&p.max_attempts&&p.max_attempts<=native_chart_part_ranked_capacity&&
  finite(p.max_matching_work)&&finite(p.max_work)&&p.preferences.count<=native_chart_part_capacity&&
  p.preferences.exploration_slots<=native_chart_part_capacity&&(!p.preferences.count||p.preferences.source)&&
  p.preferences.parent_count<=native_chart_part_parent_capacity&&(!p.preferences.parent_count||(p.preferences.source&&finite(p.preferences.max_parent_leaves)));
}
struct meter {
 native_context_selection_report& report;uint64_t limit;error& problem;ogi::stop_token stop;
 bool account(uint64_t n,uint64_t& phase) noexcept {
  if(n>limit-report.work){report.work_limited=true;return fail(problem,errc::resource_limit,report.work,"context selection WORK exhausted");}
  report.work+=n;phase+=n;
  if(stop.stop_requested()){report.cancelled=true;return fail(problem,errc::unsupported,report.work,"context selection cancelled");}
  return true;
 }
 bool take(uint64_t n=1) noexcept {return account(n,report.ordering_work);}
 uint64_t remaining() const noexcept {return limit-report.work;}
 bool available() noexcept {
  if(!take(0))return false;
  if(remaining())return true;report.work_limited=true;
  return fail(problem,errc::resource_limit,report.work,"context selection WORK exhausted");
 }
};
uint64_t random_word(uint64_t& state) noexcept {
 auto x=(state+=0x9e3779b97f4a7c15ULL);x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);
}
bool select_impl(const graph& source,const native_context_witness& shared,bool observations_reused,
 memory_budget& query,memory_budget& part_owner,native_context_selection_limits limits,
 native_context_selection_report& report,error& problem,ogi::stop_token stop) noexcept {
 const auto* data=native_context_detail::checked_context_access::data(shared);
 if(!data||!valid(limits)||!source.finalized||!source.memory||!finite(query.limit())||!finite(part_owner.limit())||
    &query==&part_owner||&query==source.memory||&part_owner==source.memory||&query==data->whole.memory||&part_owner==data->whole.memory||
    &query==&data->owner||&part_owner==&data->owner)
  return fail(problem,errc::invalid_graph,0,"context selection needs prepared original W, finite caps and distinct providers");
 if(limits.preferences.source&&limits.preferences.source!=&source)
  return fail(problem,errc::invalid_graph,0,"context selection preferences name a different Source graph");
 for(uint64_t i=0;i<limits.preferences.count;++i){
  if(limits.preferences.roots[i]>=source.nodes.size())
   return fail(problem,errc::invalid_graph,i,"context selection preference root is outside Source");
  for(uint64_t j=0;j<i;++j)if(limits.preferences.roots[j]==limits.preferences.roots[i])
   return fail(problem,errc::invalid_graph,i,"context selection preference roots are duplicated");
 }
 report=native_context_selection_report{};problem={};report.attempted=true;report.requested=limits.max_selected;report.explore_first=limits.explore_first;
 report.semantic_requested=limits.preferences.count;report.preferences_source_bound=limits.preferences.source==&source;
 report.parent_requested=limits.preferences.parent_count;report.parent_source_bound=limits.preferences.parent_count&&limits.preferences.source==&source;
 const bool parent_focus=limits.preferences.parent_count&&!limits.explore_first&&limits.max_selected>1&&limits.candidates.max_parts>1&&limits.max_attempts>1;
 report.parent_focus_active=parent_focus;report.parent_focus_bypassed=limits.preferences.parent_count&&limits.explore_first;
 report.parent_focus_inactive=limits.preferences.parent_count&&!limits.explore_first&&!parent_focus;
 const auto began=clock_ns();meter work{report,limits.max_work,problem,stop};
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  if(source.nodes.size()>limits.extraction.max_source_nodes||source.edges.size()>limits.extraction.max_source_edges)
   return fail(problem,errc::resource_limit,source.nodes.size(),"context selection extraction Source cap exhausted");
  auto candidates=limits.candidates;if(candidates.max_work>work.remaining())candidates.max_work=work.remaining();
  native_chart_part_parent_requests parents{};
  if(parent_focus){parents.source=limits.preferences.source;parents.count=limits.preferences.parent_count;
   parents.protected_roots=limits.preferences.roots;parents.protected_count=limits.preferences.count;
   parents.max_leaves=limits.preferences.max_parent_leaves<limits.extraction.max_part_leaves?limits.preferences.max_parent_leaves:limits.extraction.max_part_leaves;
   for(uint64_t i=0;i<parents.count;++i){if(!work.take())return false;parents.requests[i]=limits.preferences.parents[i];}
   if(!work.available())return false;if(candidates.max_work>work.remaining())candidates.max_work=work.remaining();}
  error cause{};const bool ranked=rank_native_chart_part_candidates(source,query,candidates,report.ranking,cause,stop,parent_focus?&parents:nullptr);
  if(!work.account(report.ranking.work,report.ranking_work))return false;
  if(!ranked){report.work_limited=report.ranking.stop==native_chart_part_stop::work_limit;problem=cause;return false;}
  report.candidate_count=report.ranking.count;report.source_validation_reused=true;
  report.parent_eligible=report.ranking.parent_eligible;report.parent_in_prefix=report.ranking.parent_in_prefix;
  report.parent_caps=report.ranking.parent_leaf_caps+report.ranking.parent_prefix_caps;report.parent_prefix_evictions=report.ranking.parent_prefix_evictions;
  if(!observations_reused){
   const auto check_began=clock_ns();const bool checked=check_native_observations(source,data->whole,query,cause);
   report.observation_validation_ns=clock_ns()-check_began;
   if(!work.take(0))return false;if(!checked){problem=cause;return false;}
  }
  report.source_observations_verified=true;report.source_observations_reused=observations_reused;
  bool attempted[native_chart_part_ranked_capacity]{};uint64_t selected_carriers[native_chart_part_capacity]{};
  const auto attempt=[&](uint64_t rank,native_context_selection_origin origin) noexcept {
   if(!work.available()||!work.take())return false;
   attempted[rank]=true;const auto ordinal=report.attempted_candidates++;auto& row=report.attempts[ordinal];
   const auto& candidate=report.ranking.selected[rank];row.source_root=candidate.source_root;row.candidate_rank=rank;row.origin=origin;
   const bool parent=candidate.kind==native_chart_part_kind::parent_context;
   row.kind=candidate.kind;row.trigger_child=candidate.trigger_child;row.trigger_clade=candidate.trigger_clade;row.trigger_slot=candidate.trigger_slot;
   if(parent)++report.parent_attempted;
   graph part;native_chart_part_extraction_report extracted{};auto extraction=limits.extraction;
   if(parent&&extraction.max_part_leaves>parents.max_leaves)extraction.max_part_leaves=parents.max_leaves;
   const bool extraction_global=work.remaining()<=extraction.max_work;
   if(extraction.max_work>work.remaining())extraction.max_work=work.remaining();
   if(!extraction.max_work)return work.available();
   const load_options options{.memory=&part_owner,.max_nodes=extraction.max_part_nodes,.max_edges=extraction.max_part_edges};
   cause={};const bool emitted=native_context_detail::extract_validated_chart_part(source,candidate.source_root,part,options,query,extraction,
     report.ranking.source_validation,extracted,cause,stop);
   row.extraction_work=extracted.work;
   report.extraction_validation_ns+=extracted.source_validation_ns+extracted.part_validation_ns;
   if(!work.account(extracted.work,report.extraction_work))return false;
   if(!emitted){
    row.problem=cause;
    if(cause.code!=errc::resource_limit){problem=cause;return false;}
    row.rejection=native_context_selection_rejection::part_cap;++report.part_caps;if(parent)++report.parent_caps;
    if(extraction_global&&extracted.stop==native_chart_part_stop::work_limit){report.work_limited=true;problem=cause;return false;}
    if(!work.remaining()){report.work_limited=true;problem=cause;return false;}return true;
   }
   if(!work.available())return false;
   const bool matching_global=work.remaining()<=limits.max_matching_work;
   const auto matching_limit=limits.max_matching_work<work.remaining()?limits.max_matching_work:work.remaining();
   uint64_t carrier{},paid{};cause={};const bool matched=shared.match_clade(part,query,matching_limit,paid,carrier,cause,stop);
   row.matching_work=paid;if(!work.account(paid,report.matching_work))return false;
   if(!matched){
    row.problem=cause;
    if(cause.code==errc::unsupported){row.rejection=native_context_selection_rejection::unmatched;++report.unmatched;if(parent)++report.parent_unmatched;return true;}
    if(cause.code==errc::resource_limit){
     row.rejection=native_context_selection_rejection::matching_cap;++report.matching_caps;if(parent)++report.parent_caps;
     // This interface has no typed allocator-vs-WORK refusal. If the global
     // allowance bounded this call, conservatively withdraw completion while
     // retaining the actual cause/prefix; do not invent numerical exhaustion.
     if(matching_global){problem=cause;return false;}
     if(!work.remaining()){report.work_limited=true;problem=cause;return false;}return true;
    }
    problem=cause;return false;
   }
   row.matched=true;row.original_w_carrier=carrier;
   for(uint64_t i=0;i<report.count;++i){
    if(!work.take())return false;
    if(selected_carriers[i]==carrier){row.rejection=native_context_selection_rejection::duplicate;++report.duplicates;if(parent)++report.parent_duplicates;return true;}
   }
   if(!work.available())return false;selected_carriers[report.count]=carrier;paid=0;cause={};
   const bool disjoint=shared.disjoint_carriers(selected_carriers,size_t(report.count+1),work.remaining(),paid,cause,stop);
   row.disjoint_work=paid;if(!work.account(paid,report.disjoint_work))return false;
   if(!disjoint){
    row.problem=cause;
    if(cause.code==errc::unsupported){row.rejection=native_context_selection_rejection::overlap;++report.overlaps;if(parent)++report.parent_overlaps;return true;}
    if(cause.code==errc::resource_limit)report.work_limited=true;problem=cause;return false;
   }
   if(!work.take())return false;row.selected=true;
   report.selected[report.count++]={candidate,candidate.source_root,carrier,rank,ordinal,origin};
   if(parent)++report.parent_selected;
   if(origin==native_context_selection_origin::coverage)++report.coverage_selected;
   else if(origin==native_context_selection_origin::semantic)++report.semantic_selected;
   else if(origin==native_context_selection_origin::exploration)++report.exploration_selected;
   return true;
  };
  auto reserved=limits.max_selected>1?
   (limits.preferences.exploration_slots<limits.max_selected?limits.preferences.exploration_slots:limits.max_selected-1):0;
  if(parent_focus&&!reserved)reserved=1;
  const auto preferred_limit=limits.max_selected-reserved;
  if(!limits.explore_first&&limits.preferences.count){
   uint64_t ranks[native_chart_part_capacity]{},count{};
   for(uint64_t i=0;i<limits.preferences.count;++i){
    bool found{};
    for(uint64_t rank=0;rank<report.candidate_count;++rank){
     if(!work.take())return false;
     if(report.ranking.selected[rank].source_root==limits.preferences.roots[i]){ranks[count++]=rank;found=true;break;}
    }
    if(found)++report.semantic_in_prefix;else ++report.semantic_outside_prefix;
   }
   for(uint64_t i=0;i<count&&report.count<preferred_limit;++i){
    if(report.attempted_candidates==limits.max_attempts){report.attempt_limited=true;break;}
    if(parent_focus&&report.attempted_candidates+1>=limits.max_attempts)break;
    ++report.semantic_attempted;
    if(!attempt(ranks[i],native_context_selection_origin::semantic))return false;
   }
  }
  if(parent_focus){
   for(uint64_t rank=0;rank<report.candidate_count&&report.count<preferred_limit;++rank){
    if(!work.take())return false;
    if(attempted[rank]||report.ranking.selected[rank].kind!=native_chart_part_kind::parent_context)continue;
    // Parent hypotheses leave the final shared attempt for the ordinary pool.
    if(report.attempted_candidates+1>=limits.max_attempts)break;
    if(!attempt(rank,native_context_selection_origin::parent_context))return false;
   }
  }
  for(uint64_t rank=0;!parent_focus&&!limits.explore_first&&rank<report.candidate_count&&!report.count;++rank){
   if(attempted[rank]||report.ranking.selected[rank].kind!=native_chart_part_kind::ordinary)continue;
   if(report.attempted_candidates==limits.max_attempts){report.attempt_limited=true;break;}
   if(!attempt(rank,native_context_selection_origin::coverage))return false;
  }
  if((report.count||limits.explore_first||parent_focus)&&report.count<limits.max_selected){
   uint64_t order[native_chart_part_ranked_capacity]{},count{},rng=limits.seed;
   for(uint64_t rank=0;rank<report.candidate_count;++rank){if(!work.take())return false;
    if(!attempted[rank]&&report.ranking.selected[rank].kind==native_chart_part_kind::ordinary)order[count++]=rank;}
   for(uint64_t n=count;n>1;--n){if(!work.take(3))return false;const auto j=random_word(rng)%n;const auto swap=order[n-1];order[n-1]=order[j];order[j]=swap;}
   for(uint64_t i=0;i<count&&report.count<limits.max_selected;++i){
    if(report.attempted_candidates==limits.max_attempts){report.attempt_limited=true;break;}
    if(!attempt(order[i],native_context_selection_origin::exploration))return false;
   }
  }
  report.completed=true;return true;
 }();
 report.completed=okay;report.empty=!report.count;report.unfilled=report.requested-report.count;
 report.truncated=report.ranking.truncated||report.attempt_limited||report.attempted_candidates<report.candidate_count||report.part_caps||report.matching_caps||report.parent_caps;
 report.total_ns=clock_ns()-began;const auto excluded=report.ranking.total_ns+report.observation_validation_ns;
 report.selection_ns=excluded<report.total_ns?report.total_ns-excluded:0;
 if(okay)problem={};return okay;
}
}
bool select_native_context_carriers(const graph& source,const native_context_witness& original_w,
 memory_budget& query,memory_budget& part_owner,native_context_selection_limits limits,
 native_context_selection_report& report,error& problem,ogi::stop_token stop) noexcept {
 return select_impl(source,original_w,false,query,part_owner,limits,report,problem,stop);
}
namespace native_context_detail {
bool select_checked_context_carriers(const graph& source,const checked_context_session& session,
 memory_budget& query,memory_budget& part_owner,native_context_selection_limits limits,
 native_context_selection_report& report,error& problem,ogi::stop_token stop) noexcept {
 if(!session.usable()||!session.source_is(source)||!session.shared()||
    session.owns_provider(&query)||session.owns_provider(&part_owner))
  return fail(problem,errc::invalid_graph,0,"context selection needs this actual checked Source binding");
 return select_impl(source,*session.shared(),true,query,part_owner,limits,report,problem,stop);
}
}
} // namespace ogi_phylo
