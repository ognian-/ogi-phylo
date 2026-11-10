#pragma once
#include "io_values.hpp"
#include "../app368/io_fault.hpp"

namespace app369_io {
using namespace ogi_phylo;
namespace faults=app368_io;
struct transient {
  memory_budget writer{64*old::mib},reload_graph{64*old::mib},reload_fold{64*old::mib},io{64*old::mib};
  rs_checkpoint_budgets budgets(memory_budget& scratch){return {&writer,&reload_graph,&reload_fold,&scratch};}
  void empty()const{IO369(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!io.current());}
};
inline rs_chart_persistence_limits persistence(){rs_chart_persistence_limits out{};out.work.max_work=old::work;out.max_bytes=32*old::mib;out.max_record_bytes=4*old::mib;return out;}
inline rs_local_domain_persistence_metrics save(rs_local_domain& owner,old::memory_roles& roles,transient& temporary,const char* name,rs_chart_persistence_limits limits=persistence(),faults::fault fault=faults::fault::none){
  const auto before=snapshot(owner);error e{};rs_local_domain_persistence_metrics m{};faults::arm(fault);
  const bool ok=owner.checkpoint(name,temporary.budgets(roles.scratch),temporary.io,limits,m,e);const auto seen=faults::disarm();
  if(!ok)fprintf(stderr,"App369 save error=%u message=%s work=%llu limit=%llu\n",unsigned(e.code),e.message?e.message:"",(unsigned long long)m.work,(unsigned long long)limits.work.max_work);
  IO369(ok&&m.attempted&&m.completed&&m.published&&!m.restored&&m.temporary_created&&m.temporary_cleaned);
  IO369(m.carrier.verified&&m.carrier.source_score.completed&&m.carrier.reload_score.completed&&!m.carrier.source_score_reused&&m.work&&m.work<=limits.work.max_work);
  same_durable(before,owner,m.work);IO369(!seen.active_mappings&&seen.maps==seen.unmaps);
  if(fault==faults::fault::short_writes)IO369(seen.interrupts==1&&seen.partials&&seen.written>=m.bytes);
  temporary.empty();return m;
}
inline rs_local_domain_persistence_metrics failed_save(rs_local_domain& owner,old::memory_roles& roles,transient& temporary,const char* name,rs_chart_persistence_limits limits=persistence(),faults::fault fault=faults::fault::none){
  const auto before=snapshot(owner);bytes pinned;const bool occupied=exists(name);if(occupied)pinned.read(name);
  error e{};rs_local_domain_persistence_metrics m{};faults::arm(fault);const bool ok=owner.checkpoint(name,temporary.budgets(roles.scratch),temporary.io,limits,m,e);const auto seen=faults::disarm();
  IO369(!ok&&!m.completed&&!m.published&&e.code!=errc::none&&m.work<=limits.work.max_work&&!seen.active_mappings&&seen.maps==seen.unmaps);
  same_durable(before,owner,m.work);if(occupied){bytes after;after.read(name);IO369(after.size==pinned.size&&!memcmp(after.data,pinned.data,pinned.size));}else IO369(!exists(name));
  if(fault==faults::fault::write_error)IO369(seen.triggered&&seen.written==17&&seen.interrupts==1);
  if(m.temporary_created)IO369(m.temporary_cleaned);temporary.empty();return m;
}
inline rs_local_domain_persistence_metrics restore(rs_local_domain& owner,old::memory_roles& roles,transient& temporary,const char* name,uint64_t& extra,rs_chart_persistence_limits limits=persistence(),faults::fault fault=faults::fault::none,const load_options* override_output=nullptr){
  error e{};rs_local_domain_persistence_metrics m{};const auto before=extra;faults::arm(fault,name);auto output=roles.output();if(override_output){output=*override_output;output.memory=&roles.primary;}
  const bool ok=owner.restore(name,roles.budgets(),output,temporary.budgets(roles.scratch),temporary.io,limits,extra,m,e);const auto seen=faults::disarm();
  if(!ok)fprintf(stderr,"App369 restore error=%u message=%s work=%llu limit=%llu incoming_extra=%llu\n",unsigned(e.code),e.message?e.message:"",(unsigned long long)m.work,(unsigned long long)limits.work.max_work,(unsigned long long)before);
  IO369(ok&&m.attempted&&m.completed&&m.published&&m.restored&&m.carrier.verified&&m.carrier.reload_score.completed&&!m.carrier.source_score_reused);
  IO369(extra==plus(before,m.work)&&m.work&&m.work<=limits.work.max_work&&seen.maps&&seen.maps==seen.unmaps&&!seen.active_mappings);temporary.empty();return m;
}
inline uint64_t failed_restore(const char* name,uint64_t extra=0,rs_chart_persistence_limits limits=persistence(),faults::fault fault=faults::fault::none,bool semantic=false,rs_local_domain_persistence_metrics* observed=nullptr,const load_options* override_output=nullptr,errc expected_error=errc::none){
  old::memory_roles roles{};transient temporary{};rs_local_domain owner{};error e{};rs_local_domain_persistence_metrics m{};const auto before=extra;faults::arm(fault,name);
  auto output=roles.output();if(override_output){output=*override_output;output.memory=&roles.primary;}const bool ok=owner.restore(name,roles.budgets(),output,temporary.budgets(roles.scratch),temporary.io,limits,extra,m,e);const auto seen=faults::disarm();
  if(ok||m.published||extra!=plus(before,m.work))fprintf(stderr,"App369 expected refusal path=%s ok=%u code=%u message=%s work=%llu extra=%llu\n",name,unsigned(ok),unsigned(e.code),e.message?e.message:"",(unsigned long long)m.work,(unsigned long long)extra);
  IO369(!ok&&!m.completed&&!m.published&&!m.restored&&e.code!=errc::none&&extra==plus(before,m.work)&&m.work<=limits.work.max_work&&seen.maps==seen.unmaps&&!seen.active_mappings);
  if(semantic)IO369(seen.maps&&m.work&&!m.cancelled&&e.code!=errc::io);
  if(expected_error!=errc::none)IO369(e.code==expected_error);
  if(fault==faults::fault::read_close_error)IO369(seen.triggered&&seen.maps&&seen.closes);
  rs_local_domain_metrics absent{};IO369(!owner.inspect(absent,e));temporary.empty();IO369(roles.empty());if(observed)*observed=m;return extra;
}
} // namespace app369_io
