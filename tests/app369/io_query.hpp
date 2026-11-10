#pragma once
#include "io_native.hpp"
#include "io_wire.hpp"

namespace app369_io {
inline rs_chart_session_limits query_limits(uint64_t prefixes=4096,uint64_t witnesses=8,uint64_t work=old::work){
  rs_chart_session_limits out{};out.family=old::family();out.family.kernel.work.max_work=work;out.max_prefixes=prefixes;out.max_extra_witnesses=witnesses;return out;
}
inline rs_chart_session_limits narrow_query_limits(){auto out=query_limits(0,0,old::work/2);out.family.kernel.max_classes=32;out.family.kernel.tile_classes=2;out.family.max_sources=32;out.family.max_options=32;out.family.max_derivations=10000;return out;}
inline rs_local_query_basis basis(const rs_local_domain& owner){rs_local_query_basis out{};error e{};IO369(owner.query_basis(out,e)&&out.owner==&owner&&out.generation&&out.revision==old::inspect(owner).revision);return out;}
inline rs_local_query_summary summary(const rs_local_domain& owner){rs_local_query_summary out{};error e{};IO369(owner.inspect_query(out,e));return out;}
inline void summary_cells(const rs_local_query_summary& value,uint64_t (&out)[27]){
  const auto& x=value.last;const uint64_t cells[]{value.attempts,value.finished,value.failures,value.adoptions,value.work,
    x.ordinal,x.input_revision,x.result_revision,x.loci,x.before_work,x.after_work,x.work,x.before_total,x.before_ua,x.after_total,x.after_ua,
    x.candidate_total,x.candidate_ua,x.rank,uint64_t(x.outcome),uint64_t(x.stop),uint64_t(x.verified),uint64_t(x.rank_available),uint64_t(x.search_completed),uint64_t(x.optimal),uint64_t(x.adopted),uint64_t(x.cancelled)};
  for(unsigned n=0;n<27;++n)out[n]=cells[n];
}
inline void summary_equal(const rs_local_query_summary& a,const rs_local_query_summary& b){uint64_t x[27]{},y[27]{};summary_cells(a,x);summary_cells(b,y);for(unsigned n=0;n<27;++n)IO369(x[n]==y[n]);}
inline void wire_summary(const layout& wire,const rs_local_query_summary& value){uint64_t expected[27]{};summary_cells(value,expected);for(unsigned n=0;n<27;++n)IO369(wire.query[10+n]==expected[n]);}
inline void wire_policy(const layout& wire,const rs_chart_session_limits& limits){
  const uint64_t expected[]{limits.family.kernel.work.max_work,limits.family.kernel.max_classes,limits.family.kernel.tile_classes,limits.family.max_sources,limits.family.max_options,limits.family.max_derivations,limits.max_prefixes,limits.max_extra_witnesses};
  IO369(wire.query[1]==1);for(unsigned n=0;n<8;++n)IO369(wire.query[2+n]==expected[n]);
}
inline rs_local_query_metrics query(rs_local_domain& owner,rs_chart_session_limits limits=query_limits(),unsigned raw_mode=1){
  const auto before=snapshot(owner);const auto old_summary=summary(owner);error e{};rs_local_query_metrics m{};
  const auto outcome=owner.query_and_adopt(basis(owner),limits,m,e);
  if(outcome==rs_scaffold_outcome::unavailable)fprintf(stderr,"App369 query unavailable code=%u message=%s attempted=%u finished=%u stale=%u work=%llu\n",unsigned(e.code),e.message?e.message:"",unsigned(m.attempted),unsigned(m.finished),unsigned(m.stale),(unsigned long long)m.work);
  IO369(outcome!=rs_scaffold_outcome::unavailable&&m.attempted&&m.finished&&m.retained&&!m.cancelled&&!m.stale&&e.code==errc::none);
  const auto after=snapshot(owner);history_equal(before,after);IO369(after.summary[3]==before.summary[3]);
  const uint64_t phases[]{m.search_work,m.transfer_work,m.identity_work,m.rebase_work,m.compile_work,m.inventory_work,m.verification_work,m.control_work};uint64_t total{};for(auto work:phases)total=plus(total,work);
  IO369(m.work==total&&m.work&&m.work<=limits.family.kernel.work.max_work&&after.summary[1]==plus(before.summary[1],m.work)&&after.summary[1]<=after.summary[0]&&after.summary[3]<=after.summary[2]);
  IO369(m.summary.attempts==plus(old_summary.attempts,1)&&m.summary.finished==plus(old_summary.finished,1)&&m.summary.failures==old_summary.failures&&m.summary.work==plus(old_summary.work,m.work));
  IO369(m.summary.last.ordinal==m.summary.attempts&&m.summary.last.input_revision==before.summary[4]&&m.summary.last.result_revision==after.summary[4]&&m.summary.last.loci==before.summary[5]);
  IO369(m.summary.last.before_work==before.summary[1]&&m.summary.last.after_work==after.summary[1]&&m.summary.last.work==m.work&&m.summary.last.outcome==outcome);
  IO369(m.source.completed&&m.source.score==before.summary[10]&&m.source.ua_score==before.summary[11]);
  IO369(m.secondary.limit==64*old::mib&&!m.secondary.current&&m.secondary.peak<=m.secondary.limit&&m.secondary.scratch_peak<=m.secondary.peak);
  IO369(m.search.work<=m.search_work&&m.winner.work<=m.transfer_work);
  IO369(m.adopted==m.published&&m.adopted==m.summary.last.adopted);
  if(m.adopted){IO369(after.summary[10]<before.summary[10]&&after.summary[4]>before.summary[4]&&m.summary.adoptions==plus(old_summary.adoptions,1));IO369(m.round.completed&&m.final.completed&&m.winner.completed&&m.final.score==after.summary[10]&&m.final.ua_score==after.summary[11]);}
  else IO369(after.summary[4]==before.summary[4]&&after.summary[10]==before.summary[10]&&after.summary[11]==before.summary[11]&&m.summary.adoptions==old_summary.adoptions);
  IO369(m.summary.last.search_completed==m.summary.last.optimal&&((outcome==rs_scaffold_outcome::complete)==m.summary.last.search_completed));
  summary_equal(m.summary,summary(owner));verify(owner,raw_mode);return m;
}
inline void guard_refusal(rs_local_domain& owner,rs_local_query_basis stale){
  const auto before=snapshot(owner);const auto previous=summary(owner);error e{};rs_local_query_metrics m{};
  IO369(owner.query_and_adopt(stale,query_limits(),m,e)==rs_scaffold_outcome::unavailable&&m.stale&&!m.attempted&&!m.work&&e.code!=errc::none);
  same_durable(before,owner);summary_equal(previous,summary(owner));
}
} // namespace app369_io
