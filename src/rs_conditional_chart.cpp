#include "rs_conditional_chart_internal.hpp"

namespace ogi_phylo {
rs_conditional_chart_builder::~rs_conditional_chart_builder(){reset();}
rs_conditional_chart_session::rs_conditional_chart_session() noexcept=default;
rs_conditional_chart_session::~rs_conditional_chart_session(){reset();}
void rs_conditional_chart_builder::reset() noexcept {state::discard(state_);memory_=nullptr;}
void rs_conditional_chart_session::reset() noexcept {state::discard(state_);memory_=nullptr;}
bool rs_conditional_chart_builder::inspect(rs_conditional_chart_metrics& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::describe(*state_->current,out,err);
}
bool rs_conditional_chart_builder::inspect_port(uint64_t p,rs_conditional_port_metrics& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::port(*state_->current,p,out,err);
}
bool rs_conditional_chart_builder::inspect_member(uint64_t p,uint64_t n,uint64_t& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::member(*state_->current,p,n,out,err);
}
bool rs_conditional_chart_builder::inspect_partition(uint64_t p,uint64_t q,rs_conditional_partition_metrics& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::partition(*state_->current,p,q,out,err);
}
bool rs_conditional_chart_builder::inspect_context(uint64_t p,uint64_t q,uint64_t s,uint64_t c,rs_conditional_context_metrics& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::context(*state_->current,p,q,s,c,out,err);
}
bool rs_conditional_chart_builder::inspect_context_node(uint64_t p,uint64_t q,uint64_t s,uint64_t c,uint64_t n,rs_conditional_annotation& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::context_node(*state_->current,p,q,s,c,n,out,err);
}
bool rs_conditional_chart_builder::inspect_partition_member(uint64_t p,uint64_t q,uint64_t side,
    uint64_t ordinal,uint64_t& out,error& err) const noexcept {
  rs_conditional_chart_detail::builder_view v{};
  return rs_conditional_chart_detail::configuration_access::view(*this,v,err)&&
    rs_conditional_chart_detail::partition_member_geometry(*v.model,p,q,side,ordinal,out,err);
}
bool rs_conditional_chart_session::inspect(rs_conditional_chart_session_metrics& out,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional session is unavailable");
  rs_conditional_chart_detail::session_view view{};if(!state::io_view(*state_,view,err))return false;out=view.progress;return true;
}
} // namespace ogi_phylo
