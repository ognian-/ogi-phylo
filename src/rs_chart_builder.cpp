#include "rs_chart_builder_internal.hpp"
#include "rs_fold_internal.hpp"

namespace ogi_phylo {
namespace {
bool valid_limits(rs_part_family_limits limits,error& err) noexcept {
  return (limits.max_sources&&limits.max_sources<=64&&limits.max_options&&limits.max_options<=64&&
      limits.max_derivations&&limits.max_derivations<=100000&&limits.kernel.tile_classes)||
    fail(err,errc::invalid_graph,0,"invalid retained chart construction limits");
}
}
rs_chart_builder::~rs_chart_builder(){reset();}
bool rs_chart_builder_detail::configuration_access::inspect(const rs_chart_builder& owner,rs_chart_band& band,
    rs_part_family_limits& limits,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  const auto cfg=config(*owner.state_->current);band=cfg.band;limits=cfg.limits;return true;
}
void rs_chart_builder::reset() noexcept {
  if(state_){state_->~state();memory_->deallocate(state_);state_=nullptr;}
  memory_=nullptr;
}
bool rs_chart_builder::inspect(rs_chart_builder_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  rs_chart_builder_detail::describe(*state_->current,report);return true;
}
bool rs_chart_builder::inspect_port(uint64_t ordinal,rs_chart_builder_port_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  return rs_chart_builder_detail::port(*state_->current,ordinal,report,err);
}
bool rs_chart_builder::initialize(const rs_fold& carrier,const rs_fold* const* donors,size_t count,rs_chart_band band,
    memory_budget& domain,memory_budget& query,rs_part_family_limits limits,rs_chart_builder_update_metrics& report,error& err) noexcept {
  return initialize_impl(carrier,donors,count,nullptr,band,domain,query,limits,report,err);
}
bool rs_chart_builder::initialize_impl(const rs_fold& carrier,const rs_fold* const* donors,size_t count,const uint64_t* aliases,
    rs_chart_band band,memory_budget& domain,memory_budget& query,rs_part_family_limits limits,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  if(state_)return fail(err,errc::invalid_graph,0,"retained chart builder initialized twice");
  if(!band.min_leaves||band.min_leaves>band.max_leaves||!count||count>64||count>limits.max_sources||!donors||&domain==&query)
    return fail(err,errc::invalid_graph,0,"retained chart builder needs ordered donors, band and private budgets");
  if(!valid_limits(limits,err))return false;
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"retained chart builder requires fixed binary sources");
    if(&domain==source.storage_->memory_||&query==source.storage_->memory_||
       &domain==source.storage_->observation_owner_->memory_||&query==source.storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"retained chart construction budget aliases a source owner");
    return true;
  };
  if(!guard(carrier))return false;
  for(size_t i=0;i<count;++i)if(!donors[i]||!guard(*donors[i])){
    if(!donors[i])fail(err,errc::invalid_graph,i,"retained chart source is null");
    return false;
  }
  report={};report.attempted=true;
  if(limits.kernel.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::resource_limit,0,"retained chart construction cancelled");
  }
  if(limits.kernel.work.max_work<2)return fail(err,errc::resource_limit,0,"retained chart construction work limit reached");
  report.work=report.control_work=2;
  auto* allocation=domain.allocate(sizeof(state),err);if(!allocation)return false;
  auto* staged=::new(allocation) state{domain};
  if(!rs_chart_builder_detail::create(staged->current,carrier,donors,count,aliases,band,domain,query,limits,report,err)){
    staged->~state();domain.deallocate(staged);return false;
  }
  state_=staged;memory_=&domain;rs_chart_builder_detail::describe(*state_->current,report.after);
  report.completed=report.changed=report.source_added=true;return true;
}
bool rs_chart_builder::add(const rs_fold& donor,memory_budget& query,rs_context_limits limits,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  if(!donor.fixed_storage())return fail(err,errc::unsupported,0,"retained chart donor must be fixed binary");
  if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"retained chart append needs a positive tile extent");
  if(&state_->domain==donor.storage_->memory_||&state_->domain==donor.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"retained chart append domain aliases the incoming source owner");
  if(&query==&state_->domain||&query==donor.storage_->memory_||&query==donor.storage_->observation_owner_->memory_)
    return fail(err,errc::invalid_graph,0,"retained chart append needs private query storage");
  const rs_fold* const* ordered{};const uint64_t* aliases{};size_t count{};
  rs_chart_builder_detail::roster(*state_->current,ordered,aliases,count);(void)aliases;
  for(size_t i=0;i<count;++i)
    if(&query==ordered[i]->storage_->memory_||&query==ordered[i]->storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,i,"retained chart append query aliases a retained source owner");
  report={};report.attempted=true;rs_chart_builder_detail::describe(*state_->current,report.before);report.after=report.before;
  rs_chart_builder_detail::version* staged{};
  if(!rs_chart_builder_detail::append(staged,*state_->current,donor,query,limits,report,err)){
    rs_chart_builder_detail::release(staged);rs_chart_builder_detail::describe(*state_->current,report.after);return false;
  }
  if(staged){auto* old=state_->current;state_->current=staged;rs_chart_builder_detail::release(old);}
  rs_chart_builder_detail::describe(*state_->current,report.after);report.completed=true;return true;
}
bool rs_chart_builder::begin_search(rs_chart_session& fresh,const load_options& primary,memory_budget& alternate,
    memory_budget& domain,memory_budget& query,rs_chart_session_limits limits,
    rs_chart_builder_search_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  if(fresh.state_)return fail(err,errc::invalid_graph,0,"retained chart snapshot needs a fresh session");
  if(!primary.memory||primary.memory==&alternate||primary.memory==&domain||primary.memory==&query||
      &alternate==&domain||&alternate==&query||&domain==&query)
    return fail(err,errc::invalid_graph,0,"retained chart snapshot needs four private mutable budgets");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"retained chart snapshot keeps ordinary reference UA");
  if(!valid_limits(limits.family,err))return false;
  if(&domain==&state_->domain||&query==&state_->domain||primary.memory==&state_->domain||&alternate==&state_->domain)
    return fail(err,errc::invalid_graph,0,"retained chart snapshot needs private mutable budgets");
  const auto cfg=rs_chart_builder_detail::config(*state_->current);
  if(limits.family.kernel.max_classes>cfg.limits.kernel.max_classes||limits.family.kernel.tile_classes>cfg.limits.kernel.tile_classes||
      limits.family.max_sources<cfg.donors||limits.family.max_options<cfg.limits.max_options||
      limits.family.max_derivations<cfg.limits.max_derivations)
    return fail(err,errc::resource_limit,0,"retained chart snapshot limits differ from its compiled domain");
  if(limits.family.kernel.work.max_work>cfg.limits.kernel.work.max_work)limits.family.kernel.work=cfg.limits.kernel.work;
  const rs_fold* const* ordered{};const uint64_t* aliases{};size_t count{};
  rs_chart_builder_detail::roster(*state_->current,ordered,aliases,count);
  (void)aliases;
  for(size_t i=0;i<count;++i){
    const auto* backing=ordered[i]->storage_->memory_;
    const auto* observations=ordered[i]->storage_->observation_owner_->memory_;
    if(primary.memory==backing||&alternate==backing||&domain==backing||&query==backing||
        primary.memory==observations||&alternate==observations||&domain==observations||&query==observations)
      return fail(err,errc::invalid_graph,i,"retained chart snapshot budget aliases a source owner");
  }
  report={};report.attempted=true;report.version=cfg.number;report.shared_domain_bytes=state_->domain.current();
  report.completed=fresh.begin_impl(*ordered[0],ordered+1,count-1,cfg.band,primary,alternate,domain,query,limits,
    report.session,err,nullptr,state_->current,&report.projection_work,&report.projection_copy_bytes);
  return report.completed;
}
}
