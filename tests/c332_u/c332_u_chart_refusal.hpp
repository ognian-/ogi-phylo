#pragma once
#include "c332_u_chart_cases.hpp"
#include "c332_u_fault.hpp"
namespace u332::chart_refusal_detail {
inline void query_lifetime(const char* workflow,uint64_t before,uint64_t before_scratch,
    memory_budget& query,rs_chart_session_phase public_phase,bool retains_search=false) {
  const auto after=query.current(),after_scratch=query.scratch_current();
  printf("C332 %s QUERY before=%llu scratch_before=%llu after=%llu scratch_after=%llu public_phase=%u\n",
    workflow,(unsigned long long)before,(unsigned long long)before_scratch,
    (unsigned long long)after,(unsigned long long)after_scratch,unsigned(public_phase));
  if(retains_search||public_phase==rs_chart_session_phase::paused)U332_CHECK(after==before&&after_scratch==before_scratch);
  else {
    U332_CHECK(public_phase==rs_chart_session_phase::stopped||public_phase==rs_chart_session_phase::complete);
    U332_CHECK(!after&&!after_scratch);
  }
}
inline uint64_t ordinary_attempt(uint64_t deny,bool induced=false,unsigned cancel=0,uint64_t scratch=cap) {
  phase="ordinary every observed allocation, accepted getter failure, cancel and drains";
  chart_detail::ordinary_oracle truth;memory_budget source{cap},a{cap},z{cap},d{cap},q{cap};
  rs_fold carrier{},donor{},held{};initialize(carrier,source,b::display(15),truth.observations);initialize(donor,source,b::display(),truth.observations);
  const rs_fold* roster[]{&donor};rs_chart_session session{};rs_chart_session_metrics m{};error e{};
  U332_CHECK(session.begin(carrier,roster,1,{3,6},output(a),z,d,q,limits(),m,e));
  if(induced)U332_CHECK(held.share_from(carrier,e));
  const auto seed=m;uint64_t acquisitions{};
  {
    pool runtime(4);rs_chart_execution_metrics x{};ogi::stop_source stop{};
    if(cancel==1)U332_CHECK(stop.request_stop());
    const auto current=q.current(),scratch_current=q.scratch_current(),controller=runtime.memory.current();
    if(induced)fault::arm_worker_mask();else fault::begin(deny);
    const bool ok=session.advance_parallel(1,runtime.executor,{4,scratch},m,x,e,stop.get_token());
    uint64_t hits{};if(induced){fault::disarm_worker_mask();hits=fault::mask_hits();}else{hits=fault::end();acquisitions=fault::calls();}
    U332_CHECK(runtime.memory.current()==controller);
    if(deny)U332_CHECK(hits==1);else if(!induced)U332_CHECK(!hits);
    if(induced) {
      U332_CHECK(hits==1&&!ok&&e.code!=errc::none&&x.failed&&x.succeeded&&x.submitted>=2);
      U332_CHECK(x.joined&&x.drained&&x.joins>0&&x.succeeded+x.failed==x.submitted&&x.joins==x.drains);
      printf("C332 ordinary induced QUERY before=%llu scratch_before=%llu after=%llu scratch_after=%llu phase_output=%u\n",
        (unsigned long long)current,(unsigned long long)scratch_current,
        (unsigned long long)q.current(),(unsigned long long)q.scratch_current(),unsigned(m.phase));
      session.reset();retire(carrier);retire(donor);
      U332_CHECK(!d.current()&&!q.current()&&!q.scratch_current()&&!a.current()&&!z.current());
      verify(held,b::display(15),truth.observations);retire(held);U332_CHECK(!source.current());
      puts("C332 ordinary induced getter failure: accepted successful sibling joined/drained; separate immutable incumbent retained; CURRENT=0");
      return 0;
    } else if(!deny&&!cancel&&scratch==cap) {
      U332_CHECK(ok&&acquisitions>=10&&x.parallel_tiles&&x.lanes_peak==4);chart_execution(x,4);
    }
    if(!ok)U332_CHECK(e.code!=errc::none);
    if(x.submitted)U332_CHECK(x.joined&&x.drained&&x.joins&&x.drains==x.joins&&x.succeeded+x.failed==x.submitted);
    m=chart_detail::inspect(session);query_lifetime("ordinary",current,scratch_current,q,m.phase);
    U332_CHECK(m.search.upper_bound==seed.search.upper_bound&&m.search.verification.ua_score==seed.search.verification.ua_score);
    U332_CHECK(m.prefixes_completed<=1&&m.work<=work);
    if(cancel==1)U332_CHECK(m.search.cancelled&&!m.search.completed&&!x.submitted);
    if(cancel==2) {
      U332_CHECK(ok&&x.submitted&&x.joined&&x.drained);const auto prefix=m.prefixes_completed;
      const auto before_cancel=q.current(),scratch_before_cancel=q.scratch_current();
      U332_CHECK(stop.request_stop());U332_CHECK(session.advance_parallel(all,runtime.executor,{4,cap},m,x,e,stop.get_token()));
      U332_CHECK(m.search.cancelled&&!m.search.completed&&m.prefixes_completed==prefix&&!x.submitted);
      U332_CHECK(runtime.memory.current()==controller);
      query_lifetime("ordinary cancellation after joined work",before_cancel,scratch_before_cancel,q,m.phase);
    }
    if(scratch==1){U332_CHECK(ok&&!x.submitted&&!x.parallel_tiles);if(x.serial_tiles||x.serial_tail_tiles||x.kernel_work)U332_CHECK(x.serial_fallback);}
    retire(carrier);retire(donor);U332_CHECK(source.current());
  }
  rs_fold result{};m=chart_detail::inspect(session);U332_CHECK(session.finish(result,m,e));session.reset();
  U332_CHECK(!d.current()&&!q.current()&&!q.scratch_current());verify(result,b::display(15),truth.observations);retire(result);
  U332_CHECK(!source.current()&&!a.current()&&!z.current());
  printf("C332 chart refusal ordinal=%llu induced=%u cancel=%u scratch=%llu observed=%llu CURRENT=0\n",
    (unsigned long long)deny,unsigned(induced),cancel,(unsigned long long)scratch,(unsigned long long)acquisitions);
  return acquisitions;
}
inline uint64_t conditional_attempt(uint64_t deny,bool induced=false,unsigned cancel=0) {
  phase="conditional every observed allocation and pinned grammar teardown";
  const auto observations=chart_detail::conditional_data();memory_budget source{cap},bd{cap},bq{cap},a{cap},z{cap},d{cap},q{cap};
  rs_fold sources[4]{},held{};for(unsigned i=0;i<4;++i)initialize(sources[i],source,chart_detail::conditional_source(i),observations);
  rs_conditional_port_spec rows[7]{};chart_detail::conditional_plan(sources[0],rows);const rs_fold* donors[]{&sources[1]};
  auto family=limits().family;rs_conditional_chart_builder builder{};rs_conditional_chart_update_metrics update{};error e{};
  U332_CHECK(builder.initialize(sources[0],donors,1,rows,7,{3,12},bd,bq,family,update,e));
  U332_CHECK(builder.add(sources[2],bq,family.kernel,update,e)&&builder.add(sources[3],bq,family.kernel,update,e));
  rs_conditional_chart_session session{};rs_conditional_chart_search_metrics start{};
  U332_CHECK(builder.begin_search(session,output(a),z,d,q,limits(),start,e));auto m=chart_detail::inspect(session);const auto seed=m;
  if(induced)U332_CHECK(held.share_from(sources[0],e));
  builder.reset();for(auto& value:sources)retire(value);U332_CHECK(source.current()&&bd.current());uint64_t acquisitions{};
  {
    pool runtime(4);rs_chart_execution_metrics x{};ogi::stop_source stop{};if(cancel==1)U332_CHECK(stop.request_stop());
    const auto before=q.current(),scratch_before=q.scratch_current(),controller=runtime.memory.current();
    if(induced)fault::arm_worker_mask();else fault::begin(deny);
    const bool ok=session.advance_parallel(1,runtime.executor,{4,cap},m,x,e,stop.get_token());
    uint64_t hits{};if(induced){fault::disarm_worker_mask();hits=fault::mask_hits();}else{hits=fault::end();acquisitions=fault::calls();}
    U332_CHECK(runtime.memory.current()==controller);
    if(deny)U332_CHECK(hits==1);else if(!induced)U332_CHECK(!hits);
    if(induced) {
      U332_CHECK(hits==1&&!ok&&e.code!=errc::none&&x.failed&&x.succeeded&&x.submitted>=2);
      U332_CHECK(x.joined&&x.drained&&x.joins>0&&x.succeeded+x.failed==x.submitted&&x.joins==x.drains);
      printf("C332 conditional induced QUERY before=%llu scratch_before=%llu after=%llu scratch_after=%llu phase_output=%u\n",
        (unsigned long long)before,(unsigned long long)scratch_before,
        (unsigned long long)q.current(),(unsigned long long)q.scratch_current(),unsigned(m.phase));
      U332_CHECK(q.current()==before&&q.scratch_current()==scratch_before);
      session.reset();U332_CHECK(!d.current()&&!q.current()&&!q.scratch_current()&&!bd.current()&&!bq.current()&&!a.current()&&!z.current());
      verify(held,chart_detail::conditional_tree(1,0),observations);retire(held);U332_CHECK(!source.current());
      puts("C332 conditional induced getter failure: accepted successful sibling joined/drained; separate immutable incumbent retained; CURRENT=0");
      return 0;
    }
    if(!deny&&!induced&&!cancel)U332_CHECK(ok&&acquisitions>=10&&x.parallel_tiles&&x.lanes_peak==4);
    if(x.submitted)U332_CHECK(x.joined&&x.drained&&x.succeeded+x.failed==x.submitted&&x.joins==x.drains);
    m=chart_detail::inspect(session);query_lifetime("conditional",before,scratch_before,q,m.phase,true);
    U332_CHECK(m.search.upper_bound==seed.search.upper_bound&&m.search.verification.ua_score==seed.search.verification.ua_score);
    if(cancel==1)U332_CHECK(m.search.cancelled&&!x.submitted&&!m.search.completed);
  }
  rs_fold result{};U332_CHECK(session.finish(result,m,e));session.reset();
  U332_CHECK(!d.current()&&!q.current()&&!q.scratch_current()&&!bd.current()&&!bq.current());verify(result,chart_detail::conditional_tree(1,0),observations);retire(result);
  U332_CHECK(!source.current()&&!a.current()&&!z.current());
  printf("C332 conditional refusal ordinal=%llu induced=%u cancel=%u observed=%llu CURRENT=0\n",
    (unsigned long long)deny,unsigned(induced),cancel,(unsigned long long)acquisitions);return acquisitions;
}
} // namespace u332::chart_refusal_detail
namespace u332 {
inline bool chart_refusal_cases() {
  const auto ordinary=chart_refusal_detail::ordinary_attempt(0);
  U332_CHECK(ordinary<=32768);for(uint64_t at=1;at<=ordinary;++at)chart_refusal_detail::ordinary_attempt(at);
  const auto conditional=chart_refusal_detail::conditional_attempt(0);
  U332_CHECK(conditional<=32768);for(uint64_t at=1;at<=conditional;++at)chart_refusal_detail::conditional_attempt(at);
  chart_refusal_detail::ordinary_attempt(0,true);chart_refusal_detail::conditional_attempt(0,true);
  chart_refusal_detail::ordinary_attempt(0,false,1);chart_refusal_detail::ordinary_attempt(0,false,2);
  chart_refusal_detail::conditional_attempt(0,false,1);chart_refusal_detail::ordinary_attempt(0,false,0,1);
  return true;
}
}
