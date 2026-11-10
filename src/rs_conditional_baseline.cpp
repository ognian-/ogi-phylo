#include "rs_conditional_baseline_internal.hpp"

namespace ogi_phylo::rs_conditional_chart_detail {
namespace {
bool step(rs_envelope_detail::meter& work,uint64_t& counter,error& err) noexcept {
  const auto before=work.work;const bool ok=work.take();
  if(!checked_add(counter,work.work-before,counter))return fail(err,errc::overflow,0,"conditional baseline WORK counter overflows");
  return ok;
}
}
bool pattern_baseline::prepare(const void* version,const rs_tree& observed,rs_envelope_detail::meter& work,
    rs_conditional_pruning_metrics& report,error& err) noexcept {
  if(attempted_)return fail(err,errc::invalid_graph,0,"conditional baseline initialized twice");
  attempted_=true;
  ready_=capturing_=false;classes_=captured_=next_=total_=0;version_=nullptr;observations_=nullptr;
  report.requested=true;report.baseline_ready=false;
  if(!step(work,report.capture_work,err))return false;
  const auto classes=observed.class_count();uint64_t bytes{};
  if(!version||!observed.usable()||!classes)return fail(err,errc::invalid_graph,classes,"conditional baseline input is unavailable");
  if(!checked_mul(classes,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__)
    return fail(err,errc::overflow,classes,"conditional baseline extent overflows");
  // Mandatory projection/plane storage is already admitted by the caller.
  // Only this optional allocation's resource refusal chooses full fallback.
  error allocation{};const auto before=memory_.current();
  if(!values_.reserve(size_t(classes),allocation)){
    values_=buffer<uint64_t>{memory_,true};report.fallback=true;
    if(allocation.code==errc::resource_limit)return true;
    err=allocation;return false;
  }
  report.capacity_bytes=bytes;report.charge_bytes=memory_.current()-before;
  classes_=classes;version_=version;observations_=&observed;capturing_=true;return true;
}
bool pattern_baseline::capture(uint64_t cls,uint64_t weighted,rs_envelope_detail::meter& work,
    rs_conditional_pruning_metrics& report,error& err) noexcept {
  if(!capturing_)return true;
  if(cls!=captured_||cls>=classes_||values_.size()!=captured_||values_.capacity()<classes_)
    return fail(err,errc::invalid_graph,cls,"conditional baseline capture order differs");
  if(!step(work,report.capture_work,err))return false;
  // Exact capacity was admitted before the root pass. This append cannot
  // allocate or initialize any uncaptured class cell.
  if(!values_.push(weighted,err))return false;
  memory_.note_copy(sizeof(uint64_t));
  if(!checked_add(report.copy_bytes,sizeof(uint64_t),report.copy_bytes))return fail(err,errc::overflow,cls,"conditional baseline copy count overflows");
  ++captured_;report.baseline_classes=captured_;return true;
}
bool pattern_baseline::publish(uint64_t bound,rs_envelope_detail::meter& work,
    rs_conditional_pruning_metrics& report,error& err) noexcept {
  if(!capturing_)return true;
  if(captured_!=classes_||values_.size()!=classes_)
    return fail(err,errc::invalid_graph,captured_,"conditional baseline is incomplete");
  uint64_t sum{};
  for(size_t i=0;i<values_.size();++i){
    if(!step(work,report.capture_work,err))return false;
    if(!checked_add(sum,values_[i],sum))return fail(err,errc::overflow,i,"conditional baseline sum overflows");
  }
  if(!work.take(0))return false;
  if(sum!=bound)return fail(err,errc::invalid_graph,0,"conditional baseline sum differs from unconditional root");
  total_=sum;capturing_=false;ready_=true;report.baseline_ready=true;return true;
}
bool pattern_baseline::initialize_prefix(const void* version,const rs_tree& observed,uint64_t& total,
    rs_envelope_detail::meter& work,rs_conditional_pruning_metrics& report,error& err) noexcept {
  if(!step(work,report.lookup_work,err))return false;
  if(!ready_||version!=version_||&observed!=observations_||observed.class_count()!=classes_||values_.size()!=classes_)
    return fail(err,errc::invalid_graph,0,"conditional baseline immutable binding differs");
  next_=0;total=total_;return true;
}
bool pattern_baseline::accumulate(uint64_t cls,uint64_t weighted,uint64_t& total,
    rs_envelope_detail::meter& work,rs_conditional_pruning_metrics& report,error& err) noexcept {
  if(!ready_||cls!=next_||cls>=values_.size())return fail(err,errc::invalid_graph,cls,"conditional baseline lookup order differs");
  if(!step(work,report.lookup_work,err))return false;
  const auto base=values_[size_t(cls)];
  if(!checked_add(report.lookups,1,report.lookups))return fail(err,errc::overflow,cls,"conditional baseline lookup count overflows");
  if(weighted<base)return fail(err,errc::invalid_graph,cls,"conditional pattern bound decreased below its unconditional baseline");
  if(!checked_add(total,weighted-base,total))return fail(err,errc::overflow,cls,"conditional sufficient bound overflows");
  ++next_;return true;
}
} // namespace ogi_phylo::rs_conditional_chart_detail
