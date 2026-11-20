#include "native_context_search_internal.hpp"
#include <ogi/ranges.hpp>
namespace ogi_phylo::native_context_detail {
bool state::prepare_warm() noexcept {
  report.warm_candidates=warm_plan.count;
  if(!warm_plan.count){report.random_starts=limits.starts-1;return true;}
  const auto maximum=warm_plan.max_admitted<limits.starts-1?warm_plan.max_admitted:limits.starts-1;
  uint64_t cells{};
  if(!checked_mul(maximum,slots,cells)||cells>__SIZE_MAX__||!warm_nodes.resize(size_t(cells),err))return false;
  bool duplicate{};if(!duplicate_seed(duplicate))return false;
  for(uint64_t input=0;input<warm_plan.count;++input){
    auto& observation=report.warm[size_t(input)];uint64_t work{},mapped_root{},mapped_leaves{};
    context_work mapping{limits.max_work-report.work,work,err,cancellation};
    const bool mapped=map_context_tree(*this,*warm_plan.candidates[size_t(input)],nodes,mapped_root,mapped_leaves,mapping);
    report.work+=work;report.preparation_work+=work;
    if(!mapped){
      if(cancellation.stop_requested()){halted=report.cancelled=true;report.stop=native_context_stop::cancelled;}
      else if(err.code==errc::resource_limit){halted=true;report.stop=mapping.limited?native_context_stop::work_limit:native_context_stop::memory_limit;}
      return false;
    }
    observation.mapped=true;root=mapped_root;
    if(!initialize_cache())return false;
    observation.score=current_score;observation.scored=true;++report.warm_scored;
    if(!retain_best(current_score)||!duplicate_seed(duplicate))return false;
    if(duplicate){observation.duplicate=true;++report.warm_duplicates;continue;}
    uint64_t rank{};
    while(rank<warm_count&&(warm_scores[rank]<current_score||(warm_scores[rank]==current_score&&warm_inputs[rank]<input)))++rank;
    if(rank>=maximum)continue;
    const auto last=warm_count<maximum?warm_count:maximum-1;
    for(uint64_t row=last;row>rank;--row){
      if(!take(slots)||!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;
      for(uint64_t at=0;at<slots;++at)warm_nodes[size_t(row*slots+at)]=warm_nodes[size_t((row-1)*slots+at)];
      owner.note_copy(slots*sizeof(local_node));warm_roots[row]=warm_roots[row-1];warm_inputs[row]=warm_inputs[row-1];warm_scores[row]=warm_scores[row-1];
    }
    if(!take(slots)||!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;
    ogi::copy(nodes,warm_nodes.begin()+size_t(rank*slots));owner.note_copy(slots*sizeof(local_node));
    warm_roots[rank]=root;warm_inputs[rank]=input;warm_scores[rank]=current_score;
    if(warm_count<maximum)++warm_count;
  }
  const auto threshold=warm_plan.max_regret>infinity-best_score?infinity:best_score+warm_plan.max_regret;
  for(uint64_t input=0;input<warm_plan.count;++input){auto& row=report.warm[size_t(input)];if(row.scored&&!row.duplicate&&row.score>threshold){row.regret_rejected=true;++report.warm_regret_rejected;}}
  while(warm_count&&warm_scores[warm_count-1]>threshold)--warm_count;
  for(uint64_t row=0;row<warm_count;++row){auto& receipt=report.warm[size_t(warm_inputs[row])];receipt.admitted=true;receipt.start=row+1;}
  report.warm_admitted=warm_count;report.random_starts=limits.starts-1-warm_count;
  // These keys belonged only to pool admission. Actual starts have their own
  // seed-only dedup; no scored proposal is removed from a descent path.
  keys.clear();key_offsets.clear();key_counts.clear();
  if(!take(slots)||!arithmetic(report.copy_bytes,slots*sizeof(local_node)))return false;
  ogi::copy(identity,nodes.begin());owner.note_copy(slots*sizeof(local_node));root=identity_root;
  return initialize_cache();
}
} // namespace ogi_phylo::native_context_detail
