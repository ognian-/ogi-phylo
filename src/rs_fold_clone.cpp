#include "rs_fold_internal.hpp"
#include "rs_context_internal.hpp"
#include "rs_envelope_internal.hpp"

namespace ogi_phylo {
bool rs_fold::detach_fixed_from(const rs_fold& source,const rs_materialize_detail::tree& selected,
    const load_options& output,memory_budget& query,rs_context_limits limits,uint64_t& work,
    bool& cancelled,uint64_t& copied,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"RS detached fixed owner initialized twice");
  attempted_=true;
  if(!output.memory)return fail(err,errc::invalid_graph,0,"RS detached fixed owner needs a private provider");
  const auto copies_before=output.memory->tracked_copy_bytes();
  const bool detached=[&]() noexcept {
    const rs_envelope_limits emission_limits{.work=limits.work,.max_classes=limits.max_classes,
      .tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
    rs_envelope_detail::meter emission{emission_limits,work,cancelled,err};rs_joint_metrics emitted{};
    if(!emit_fixed_tree(source,selected,output,query,emission,emitted,source.metrics().normalization,err))return false;
    auto* original=storage_->observation_owner_;
    if(!original||original==storage_||storage_->parents_[0]!=original||storage_->parents_[1])
      return fail(err,errc::invalid_graph,0,"RS detached fixed observation delegate differs");
    uint64_t observation_copies{};
    if(!storage_->observations_.clone_exact(original->observations_,*output.memory,limits.work,
         work,cancelled,observation_copies,err,limits.cancellation))return false;
    const auto& mapping=original->canonical_to_observation_;
    if(mapping.size()!=original->observations_.leaf_count())
      return fail(err,errc::invalid_graph,0,"RS detached fixed canonical observation map differs");
    storage_->canonical_to_observation_=buffer<uint64_t>{*output.memory};
    if(!storage_->canonical_to_observation_.resize(mapping.size(),err))return false;
    rs_context_detail::meter transfer{limits,work,cancelled,err};
    for(size_t i=0;i<mapping.size();++i){
      if(!transfer.take())return false;
      if(mapping[i]>=original->observations_.leaf_count())
        return fail(err,errc::invalid_graph,i,"RS detached fixed canonical observation rank is invalid");
      storage_->canonical_to_observation_[i]=mapping[i];output.memory->note_copy(sizeof(uint64_t));
    }
    if(!transfer.take(0))return false;
    // No alias to this private output has escaped. The old provider remains
    // pinned through every fallible copy; commit detachment only after them.
    storage_->observation_owner_=storage_;storage_->parents_[0]=nullptr;
    storage_->depth_=0;storage_->metrics_.direct_parents=0;storage_->metrics_.parent_depth=0;
    release_backing(original);return true;
  }();
  const auto actual=output.memory->tracked_copy_bytes()-copies_before;
  uint64_t total{};
  const bool accounted=checked_add(copied,actual,total);
  if(accounted)copied=total;
  else fail(err,errc::overflow,0,"RS detached fixed copy bytes overflow");
  if(!detached||!accounted){
    if(storage_){storage_->ready_=false;storage_->metrics_.prepared=false;
      storage_->metrics_.status=err.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;}
    return false;
  }
  return true;
}
} // namespace ogi_phylo
