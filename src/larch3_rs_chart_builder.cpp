#include <ogi_phylo/larch3_workspace.hpp>
#include "rs_chart_builder_internal.hpp"
#include <ogi/new.hpp>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {
bool builder_name(const char* name) noexcept {
  if(!name||!*name)return false;
  const auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!letter(static_cast<unsigned char>(*name)))return false;
  for(size_t i=0;name[i];++i)
    if(i>=63||(!letter(static_cast<unsigned char>(name[i]))&&!(name[i]>='0'&&name[i]<='9')))return false;
  return true;
}
resident_sample_budget observed_budget(const memory_budget& b) noexcept {
  return {b.limit(),b.current(),b.peak(),b.scratch_peak(),b.allocation_count(),b.tracked_copy_bytes()};
}
struct builder_timer {uint64_t& out;uint64_t start{clock_ns()};~builder_timer(){out=clock_ns()-start;}};
void clamp_kernel(rs_context_limits& k,const workspace_options& w,const rs_context_limits* ceiling=nullptr) noexcept {
  if(k.work.max_work>w.max_node_site_work)k.work.max_work=w.max_node_site_work;
  if(k.max_classes>w.max_active_sites)k.max_classes=w.max_active_sites;
  if(k.tile_classes>w.tile_sites)k.tile_classes=w.tile_sites;
  if(ceiling){
    if(k.work.max_work>ceiling->work.max_work)k.work=ceiling->work;
    if(k.max_classes>ceiling->max_classes)k.max_classes=ceiling->max_classes;
    if(k.tile_classes>ceiling->tile_classes)k.tile_classes=ceiling->tile_classes;
  }
}
void clamp_family(rs_part_family_limits& l,const workspace_options& w,const rs_part_family_limits* ceiling=nullptr) noexcept {
  clamp_kernel(l.kernel,w,ceiling?&ceiling->kernel:nullptr);
  if(ceiling){
    if(l.max_sources>ceiling->max_sources)l.max_sources=ceiling->max_sources;
    if(l.max_options>ceiling->max_options)l.max_options=ceiling->max_options;
    if(l.max_derivations>ceiling->max_derivations)l.max_derivations=ceiling->max_derivations;
  }
}
void clamp_persistence(rs_chart_persistence_limits& l,const workspace_options& w) noexcept {
  if(l.work.max_work>w.max_node_site_work)l.work.max_work=w.max_node_site_work;
}
}

struct workspace::rs_chart_builder_owner {
  char name[64]{};
  rs_part_bank_handle bank{};
  rs_budget_holder* domain{};
  rs_chart_band band{};
  rs_part_family_limits limits{};
  rs_chart_builder value;
};
const char* workspace::rs_chart_builder_name() const noexcept {return chart_builder_?chart_builder_->name:rs_conditional_chart_builder_name();}
bool workspace::valid_rs_chart_builder(rs_chart_builder_handle h,error& err) const noexcept {
  return (h.owner==this&&chart_builder_&&h.generation==chart_builder_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS chart builder handle");
}
bool workspace::lookup_rs_chart_builder(const char* name,rs_chart_builder_handle& out,error& err) const noexcept {
  if(!builder_name(name))return fail(err,errc::malformed,0,"invalid RS chart builder name");
  if(!chart_builder_||strcmp(chart_builder_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS chart builder");
  out={chart_builder_generation_,this};return true;
}
void workspace::clear_rs_chart_builder() noexcept {
  if(conditional_chart_builder_){clear_rs_conditional_chart_builder();return;}
  if(chart_builder_){auto* owner=chart_builder_;chart_builder_=nullptr;owner->~rs_chart_builder_owner();memory_->deallocate(owner);}
  if(chart_builder_generation_!=__UINT64_MAX__)++chart_builder_generation_;
  // A search's immutable-version pin keeps DOMAIN.current()>0. Reclamation
  // therefore happens after the last version, even if its builder was dropped.
  reclaim_rs_budgets();
}
bool workspace::drop_rs_chart_builder(rs_chart_builder_handle h,error& err) noexcept {
  if(!valid_rs_chart_builder(h,err))return false;
  clear_rs_chart_builder();return true;
}
bool workspace::inspect_rs_chart_builder(rs_chart_builder_handle h,rs_chart_builder_metrics& out,error& err) const noexcept {
  return valid_rs_chart_builder(h,err)&&chart_builder_->value.inspect(out,err);
}
bool workspace::inspect_rs_chart_builder_port(rs_chart_builder_handle h,uint64_t ordinal,
    rs_chart_builder_port_metrics& out,error& err) const noexcept {
  return valid_rs_chart_builder(h,err)&&chart_builder_->value.inspect_port(ordinal,out,err);
}
bool workspace::begin_rs_chart_builder(const char* name,rs_part_bank_handle bank,rs_chart_band band,
    rs_part_family_limits limits,rs_chart_builder_handle& out,resident_rs_chart_builder_report& report,error& err) noexcept {
  if(chart_builder_||conditional_chart_builder_)return fail(err,errc::invalid_graph,0,"an RS chart builder already exists; drop it before begin");
  if(chart_builder_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart builder generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const rs_fold* sources[65]{};size_t count{};
  if(!copy_rs_chart_builder_sources(bank,sources,65,count,err))return false;
  if(count<2)return fail(err,errc::unsupported,0,"RS chart builder needs a carrier and at least one donor");
  if(!band.min_leaves||band.min_leaves>band.max_leaves)return fail(err,errc::malformed,0,"invalid RS chart builder leaf band");
  if(!options_.controller_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS chart builder needs positive domain and query limits");
  uint64_t extra{};if(!checked_add(options_.controller_bytes,options_.score_bytes,extra))
    return fail(err,errc::overflow,0,"RS chart builder reservation overflows");
  if(!admission(extra,false,err))return false;
  clamp_family(limits,options_);
  if(!clamp_rs_chart_builder_source_limits(bank,limits,err))return false;
  if(!limits.max_sources||limits.max_sources>64||count-1>limits.max_sources||
      !limits.max_options||limits.max_options>64||!limits.max_derivations||limits.max_derivations>100000||!limits.kernel.tile_classes)
    return fail(err,errc::invalid_graph,0,"invalid retained chart construction limits");
  report={};report.bank=bank;report.attempted=true;builder_timer timer{report.total_ns};
  memory_budget query{options_.score_bytes};
  auto* storage=memory_->allocate(sizeof(rs_budget_holder),err);if(!storage)return false;
  auto* backing=::new(storage) rs_budget_holder{options_.controller_bytes,rs_budgets_};rs_budgets_=backing;
  auto* allocation=memory_->allocate(sizeof(rs_chart_builder_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_chart_builder_owner{};
  owner->bank=bank;owner->domain=backing;owner->band=band;owner->limits=limits;
  owner->limits.kernel.cancellation={};memcpy(owner->name,name,strlen(name)+1);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.kernel.cancellation=cancellation.get_token();
  const bool begun=owner->value.initialize(*sources[0],sources+1,count-1,band,backing->budget,query,limits,report.update,err);
  report.domain=observed_budget(backing->budget);report.query=observed_budget(query);
  if(!begun){owner->~rs_chart_builder_owner();memory_->deallocate(owner);reclaim_rs_budgets();report.domain.current_bytes=0;return false;}
  chart_builder_=owner;out={chart_builder_generation_,this};report.builder=out;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
bool workspace::add_rs_chart_builder(rs_chart_builder_handle h,rs_fold_handle source,rs_context_limits limits,
    resident_rs_chart_builder_report& report,error& err) noexcept {
  if(!valid_rs_chart_builder(h,err))return false;
  const auto* donor=rs_fold_view(source,err);if(!donor)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS chart builder needs a positive query limit");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_kernel(limits,options_,&chart_builder_->limits.kernel);
  report={};report.builder=h;report.source=source;report.bank=chart_builder_->bank;report.attempted=true;
  builder_timer timer{report.total_ns};memory_budget query{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool added=chart_builder_->value.add(*donor,query,limits,report.update,err);
  report.domain=observed_budget(chart_builder_->domain->budget);report.query=observed_budget(query);
  report.reserved_bytes=reserved_bytes();report.published=added&&report.update.changed;return added;
}
bool workspace::begin_rs_chart_builder_search(const char* name,rs_chart_builder_handle h,rs_chart_session_limits limits,
    rs_chart_session_handle& out,resident_rs_chart_builder_search_report& report,error& err) noexcept {
  if(!valid_rs_chart_builder(h,err))return false;
  clamp_family(limits.family,options_,&chart_builder_->limits);
  resident_rs_chart_builder_search_report observed{};observed.builder=h;rs_chart_builder_search_metrics low{};
  const bool begun=begin_rs_chart_builder_search_impl(name,chart_builder_->value,chart_builder_->bank,
    chart_builder_->band,limits,out,observed.session,low,err);
  // The bridge preserves all caller reports on namespace/admission failure.
  if(!begun&&!low.attempted&&!observed.session.attempted)return false;
  observed.version=low.version;observed.projection_work=low.projection_work;
  observed.projection_copy_bytes=low.projection_copy_bytes;observed.shared_domain_bytes=low.shared_domain_bytes;
  report=observed;return begun;
}
bool workspace::checkpoint_rs_chart_builder(rs_chart_builder_handle h,const char* path,rs_chart_persistence_limits limits,
    resident_rs_chart_builder_persistence_report& report,error& err) const noexcept {
  if(!valid_rs_chart_builder(h,err))return false;
  if(!path||!*path)return fail(err,errc::malformed,0,"empty RS chart builder checkpoint path");
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS chart builder checkpoint needs an IO limit");
  if(!admission(options_.score_bytes,false,err))return false;
  clamp_persistence(limits,options_);report={};report.builder=h;report.bank=chart_builder_->bank;
  report.attempted=true;builder_timer timer{report.total_ns};memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool saved=chart_builder_->value.checkpoint(path,io,limits,report.persistence,err);
  report.domain=observed_budget(chart_builder_->domain->budget);report.io=observed_budget(io);
  report.reserved_bytes=reserved_bytes();report.published=saved&&report.persistence.published;return saved;
}
bool workspace::restore_rs_chart_builder(const char* name,rs_part_bank_handle bank,const char* path,
    rs_chart_persistence_limits limits,rs_chart_builder_handle& out,resident_rs_chart_builder_persistence_report& report,error& err) noexcept {
  if(chart_builder_||conditional_chart_builder_)return fail(err,errc::invalid_graph,0,"an RS chart builder already exists; drop it before restore");
  if(chart_builder_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart builder generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const rs_fold* sources[65]{};size_t count{};if(!copy_rs_chart_builder_sources(bank,sources,65,count,err))return false;
  if(count<2)return fail(err,errc::unsupported,0,"RS chart builder needs a carrier and at least one donor");
  if(!path||!*path)return fail(err,errc::malformed,0,"empty RS chart builder restore path");
  if(!options_.controller_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS chart builder needs positive domain, query and IO limits");
  uint64_t extra{};if(!checked_mul(options_.score_bytes,2,extra)||!checked_add(extra,options_.controller_bytes,extra))
    return fail(err,errc::overflow,0,"RS chart builder restore reservation overflows");
  if(!admission(extra,false,err))return false;
  clamp_persistence(limits,options_);report={};report.bank=bank;report.attempted=true;builder_timer timer{report.total_ns};
  memory_budget query{options_.score_bytes},io{options_.score_bytes};
  auto* storage=memory_->allocate(sizeof(rs_budget_holder),err);if(!storage)return false;
  auto* backing=::new(storage) rs_budget_holder{options_.controller_bytes,rs_budgets_};rs_budgets_=backing;
  auto* allocation=memory_->allocate(sizeof(rs_chart_builder_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_chart_builder_owner{};owner->bank=bank;owner->domain=backing;
  clamp_family(owner->limits,options_);memcpy(owner->name,name,strlen(name)+1);
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  const bool restored=owner->value.restore(*sources[0],sources+1,count-1,path,backing->budget,query,io,limits,report.persistence,err);
  const bool configured=restored&&rs_chart_builder_detail::configuration_access::inspect(
    owner->value,owner->band,owner->limits,err);
  if(configured){clamp_family(owner->limits,options_);owner->limits.kernel.cancellation={};}
  report.domain=observed_budget(backing->budget);report.query=observed_budget(query);report.io=observed_budget(io);
  if(!configured){owner->~rs_chart_builder_owner();memory_->deallocate(owner);reclaim_rs_budgets();report.domain.current_bytes=0;return false;}
  chart_builder_=owner;out={chart_builder_generation_,this};report.builder=out;
  report.reserved_bytes=reserved_bytes();report.published=true;return true;
}
}
