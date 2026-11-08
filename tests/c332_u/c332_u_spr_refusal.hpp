#pragma once
#include "c332_u_spr_cases.hpp"
// The parent provides the real controller-thread malloc interposer. Ordinal0
// records a successful call; positive ordinals refuse exactly one acquisition.
namespace u332 {namespace fault {
void begin(uint64_t);uint64_t end();uint64_t calls();
void arm_worker_mask();uint64_t mask_hits();void disarm_worker_mask();
}}
namespace u332 {namespace spr_refusal_detail {
using namespace spr_detail;
using spr_detail::pool;using spr_detail::work;using spr_detail::mib;
using spr_detail::retire;using spr_detail::output;using spr_detail::limits;
using spr_detail::bytes;using spr_detail::none;
struct observed {uint64_t calls{},hits{},jobs{},failed{},joins{},drains{},query_after{},runtime_after{};};
inline observed sweep_once(uint64_t ordinal,bool warm){
 observed got{};memory_budget source_mem{bytes},query{bytes},owned{bytes};
 {rs_fold source{};build(source,source_mem);pool runtime(4);rs_spr_session s{};rs_spr_session_metrics m{};error e{};
  U332_SPR_CHECK(s.begin(source,query,limits(4),m,e));retire(source);
  if(warm){rs_spr_execution_metrics previous{};const auto before=m.sweep.work;U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,previous,e));checked_execution(previous,m.sweep.work-before,4);U332_SPR_CHECK(previous.submitted&&previous.joined&&previous.drained);}
  const auto before=m.sweep.work;rs_spr_execution_metrics x{};fault::begin(ordinal);
  const bool ok=s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e);
  got.hits=fault::end();got.calls=fault::calls();
  U332_SPR_CHECK(ok&&x.attempted&&x.completed&&m.sweep.work>=before&&m.sweep.work<=work);
  U332_SPR_CHECK(got.hits==(ordinal?1u:0u));
  U332_SPR_CHECK(x.succeeded+x.failed==x.submitted);if(x.submitted)U332_SPR_CHECK(x.joined&&x.drained&&x.joins&&x.drains);
  U332_SPR_CHECK(runtime.memory.current()==runtime.plan.owned_bytes);
  got.jobs=x.submitted;got.failed=x.failed;got.joins=x.joins;got.drains=x.drains;got.query_after=query.current();got.runtime_after=runtime.memory.current();
  if(m.phase==rs_spr_session_phase::stopped)U332_SPR_CHECK(m.stop==rs_spr_session_stop::resource_limit&&m.stop_error.code==errc::resource_limit);
  else U332_SPR_CHECK(m.phase==rs_spr_session_phase::paused||m.phase==rs_spr_session_phase::scanned);
  rs_fold result{};U332_SPR_CHECK(s.finish(result,output(owned),m,e)&&m.retained&&m.retained_ua_score==0);
  const auto expected=scaffold::authored_tree("((a,b),(c,d))");const auto truth=neighborhood(expected,datum());
  U332_SPR_CHECK(m.retained_score==(m.retained_is_seed?15u:8u));s.reset();U332_SPR_CHECK(!query.current());
  witness(result,m.retained_is_seed?expected:truth.winner,m.retained_is_seed?truth.seed:truth.score);retire(result);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!owned.current());
 printf("C332 SPR sweep refusal warm=%u ordinal=%llu calls=%llu hit=%llu submitted=%llu failed=%llu joins=%llu drains=%llu observed_provider_query_after_call=%llu observed_provider_runtime_after_call=%llu final_query_current=0 final_source_current=0 final_output_current=0 final_runtime_provider_current=0\n",unsigned(warm),(unsigned long long)ordinal,(unsigned long long)got.calls,(unsigned long long)got.hits,(unsigned long long)got.jobs,(unsigned long long)got.failed,(unsigned long long)got.joins,(unsigned long long)got.drains,(unsigned long long)got.query_after,(unsigned long long)got.runtime_after);return got;
}
inline observed descent_once(uint64_t ordinal,bool warm){
 observed got{};memory_budget source_mem{bytes},query{bytes},primary{bytes},alternate{bytes};
 {rs_fold source{};build(source,source_mem);pool runtime(4);rs_spr_descent_session s{};rs_spr_descent_session_metrics m{};error e{};
  rs_spr_descent_limits l{};l.sweep=limits(4);l.max_sweeps=4;U332_SPR_CHECK(s.begin(source,output(primary),alternate,query,l,m,e));retire(source);
  if(warm){const auto before=m.descent.work;rs_spr_execution_metrics previous{};U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,previous,e));checked_execution(previous,m.descent.work-before,4);U332_SPR_CHECK(previous.submitted&&previous.joined&&previous.drained);}
  const auto before=m.descent.work;rs_spr_execution_metrics x{};fault::begin(ordinal);
  const bool ok=s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e);
  got.hits=fault::end();got.calls=fault::calls();
  U332_SPR_CHECK(ok&&x.attempted&&x.completed&&m.descent.work>=before&&m.descent.work<=work&&got.hits==(ordinal?1u:0u));
  U332_SPR_CHECK(x.succeeded+x.failed==x.submitted);if(x.submitted)U332_SPR_CHECK(x.joined&&x.drained&&x.joins&&x.drains);
  U332_SPR_CHECK(runtime.memory.current()==runtime.plan.owned_bytes&&m.descent.retained&&m.descent.seed_verified&&m.descent.score==15&&m.descent.ua_score==0);
  got.jobs=x.submitted;got.failed=x.failed;got.joins=x.joins;got.drains=x.drains;got.query_after=query.current();got.runtime_after=runtime.memory.current();
  if(m.phase==rs_spr_descent_session_phase::stopped)U332_SPR_CHECK(m.descent.stop==rs_spr_descent_stop::resource_limit&&m.descent.stop_error.code==errc::resource_limit&&m.descent.outcome==rs_spr_descent_outcome::retained_incomplete);
  else U332_SPR_CHECK(m.phase==rs_spr_descent_session_phase::paused);
  rs_fold result{};U332_SPR_CHECK(s.finish(result,m,e)&&m.descent.retained&&m.descent.retained_is_seed&&m.descent.score==15);s.reset();U332_SPR_CHECK(!query.current());
  witness(result,scaffold::authored_tree("((a,b),(c,d))"),{15,0});retire(result);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!primary.current()&&!alternate.current());
 printf("C332 SPR descent refusal warm=%u ordinal=%llu calls=%llu hit=%llu submitted=%llu failed=%llu joins=%llu drains=%llu observed_provider_query_after_call=%llu observed_provider_runtime_after_call=%llu final_query_current=0 final_source_current=0 final_primary_current=0 final_alternate_current=0 final_runtime_provider_current=0\n",unsigned(warm),(unsigned long long)ordinal,(unsigned long long)got.calls,(unsigned long long)got.hits,(unsigned long long)got.jobs,(unsigned long long)got.failed,(unsigned long long)got.joins,(unsigned long long)got.drains,(unsigned long long)got.query_after,(unsigned long long)got.runtime_after);return got;
}
inline void cancellation(bool descent_mode,bool warm){
 memory_budget source_mem{bytes},query{bytes},primary{bytes},alternate{bytes};
 {rs_fold source{};build(source,source_mem);pool runtime(4);ogi::stop_source stop{};error e{};
  if(!descent_mode){rs_spr_session s{};rs_spr_session_metrics m{};U332_SPR_CHECK(s.begin(source,query,limits(4),m,e));retire(source);
   if(warm){rs_spr_execution_metrics x{};U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e)&&x.submitted&&x.joined&&x.drained);}
   U332_SPR_CHECK(stop.request_stop());rs_spr_execution_metrics x{};const auto before=m.sweep.work;
   U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e,stop.get_token())&&m.phase==rs_spr_session_phase::stopped&&m.stop==rs_spr_session_stop::cancelled&&m.stop_error.code==errc::resource_limit&&x.cancelled&&x.completed&&!x.submitted&&m.sweep.work>=before);
   rs_fold result{};U332_SPR_CHECK(s.finish(result,output(primary),m,e)&&m.retained_is_seed&&m.retained_score==15);s.reset();U332_SPR_CHECK(!query.current());witness(result,scaffold::authored_tree("((a,b),(c,d))"),{15,0});retire(result);
  }else{rs_spr_descent_session s{};rs_spr_descent_session_metrics m{};rs_spr_descent_limits l{};l.sweep=limits(4);l.max_sweeps=4;
   U332_SPR_CHECK(s.begin(source,output(primary),alternate,query,l,m,e));retire(source);
   if(warm){rs_spr_execution_metrics x{};U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e)&&x.submitted&&x.joined&&x.drained);}
   U332_SPR_CHECK(stop.request_stop());rs_spr_execution_metrics x{};const auto before=m.descent.work;
   U332_SPR_CHECK(s.advance_parallel(1,runtime.executor,{4,128*mib},m,x,e,stop.get_token())&&m.phase==rs_spr_descent_session_phase::stopped&&m.descent.stop==rs_spr_descent_stop::cancelled&&m.descent.stop_error.code==errc::resource_limit&&x.cancelled&&x.completed&&!x.submitted&&m.descent.work>=before);
   rs_fold result{};U332_SPR_CHECK(s.finish(result,m,e)&&m.descent.retained_is_seed&&m.descent.score==15);s.reset();U332_SPR_CHECK(!query.current());witness(result,scaffold::authored_tree("((a,b),(c,d))"),{15,0});retire(result);
  }U332_SPR_CHECK(runtime.memory.current()==runtime.plan.owned_bytes);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!primary.current()&&!alternate.current());
 printf("C332 SPR public cancellation descent=%u warm=%u retained15/0 provider_query_current=0 provider_source_current=0 provider_primary_current=0 provider_alternate_current=0\n",unsigned(descent_mode),unsigned(warm));
}
inline void frozen_work_stop(){
 uint64_t preparation{};
 {memory_budget source_mem{bytes},q{bytes};{rs_fold source{};build(source,source_mem);rs_spr_session s{};rs_spr_session_metrics m{};error e{};U332_SPR_CHECK(s.begin(source,q,limits(4),m,e));preparation=m.sweep.work;s.reset();retire(source);}U332_SPR_CHECK(!source_mem.current()&&!q.current());}
 for(uint64_t extra=0;extra<2;++extra){memory_budget source_mem{bytes},query{bytes},owned{bytes};
  {rs_fold source{};build(source,source_mem);pool runtime(4);rs_spr_session s{};rs_spr_session_metrics m{};error e{};auto l=limits(4);l.work.max_work=preparation+extra;U332_SPR_CHECK(s.begin(source,query,l,m,e));retire(source);
   rs_spr_execution_metrics x{};U332_SPR_CHECK(s.advance_parallel(none,runtime.executor,{4,128*mib},m,x,e)&&m.phase==rs_spr_session_phase::stopped&&m.stop==rs_spr_session_stop::resource_limit&&m.stop_error.code==errc::resource_limit&&m.sweep.work<=preparation+extra);
   U332_SPR_CHECK(x.succeeded+x.failed==x.submitted);if(x.submitted)U332_SPR_CHECK(x.joined&&x.drained);
   rs_fold result{};U332_SPR_CHECK(s.finish(result,output(owned),m,e)&&m.retained_is_seed&&m.retained_score==15);s.reset();U332_SPR_CHECK(!query.current());witness(result,scaffold::authored_tree("((a,b),(c,d))"),{15,0});retire(result);
  }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!owned.current());
 }
}
// Induced failure of an existing public observation getter on ONE worker.
// The interposer does not alter data or private producer state. Other worker
// reads call the real getter, so accepted siblings can finish independently.
inline uint64_t worker_failure(bool descent_mode){
 uint64_t hits{};memory_budget source_mem{bytes},query{bytes},primary{bytes},alternate{bytes};
 {rs_fold source{},incumbent{};build(source,source_mem);error e{};U332_SPR_CHECK(incumbent.share_from(source,e));pool runtime(4);
  if(!descent_mode){rs_spr_session s{};rs_spr_session_metrics m{};U332_SPR_CHECK(s.begin(source,query,limits(4),m,e));retire(source);
   rs_spr_execution_metrics x{};fault::arm_worker_mask();const bool ok=s.advance_parallel(none,runtime.executor,{4,128*mib},m,x,e);fault::disarm_worker_mask();hits=fault::mask_hits();
   if(hits){U332_SPR_CHECK(hits==1&&!ok&&e.code==errc::invalid_graph&&x.submitted>1&&x.succeeded&&x.failed&&x.succeeded+x.failed==x.submitted&&x.joined&&x.drained&&x.joins&&x.drains);}
   else U332_SPR_CHECK(ok&&m.phase==rs_spr_session_phase::scanned);
   printf("C332 SPR induced public-getter failure descent=0 hits=%llu submitted=%llu succeeded=%llu failed=%llu joined=%u drained=%u\n",(unsigned long long)hits,(unsigned long long)x.submitted,(unsigned long long)x.succeeded,(unsigned long long)x.failed,unsigned(x.joined),unsigned(x.drained));s.reset();
  }else{rs_spr_descent_session s{};rs_spr_descent_session_metrics m{};rs_spr_descent_limits l{};l.sweep=limits(4);l.max_sweeps=4;U332_SPR_CHECK(s.begin(source,output(primary),alternate,query,l,m,e));retire(source);
   rs_spr_execution_metrics x{};fault::arm_worker_mask();const bool ok=s.advance_parallel(none,runtime.executor,{4,128*mib},m,x,e);fault::disarm_worker_mask();hits=fault::mask_hits();
   if(hits){U332_SPR_CHECK(hits==1&&!ok&&e.code==errc::invalid_graph&&x.submitted>1&&x.succeeded&&x.failed&&x.succeeded+x.failed==x.submitted&&x.joined&&x.drained&&x.joins&&x.drains);}
   else U332_SPR_CHECK(ok&&m.phase==rs_spr_descent_session_phase::complete);
   printf("C332 SPR induced public-getter failure descent=1 hits=%llu submitted=%llu succeeded=%llu failed=%llu joined=%u drained=%u\n",(unsigned long long)hits,(unsigned long long)x.submitted,(unsigned long long)x.succeeded,(unsigned long long)x.failed,unsigned(x.joined),unsigned(x.drained));s.reset();
  }
  U332_SPR_CHECK(!query.current()&&!primary.current()&&!alternate.current()&&runtime.memory.current()==runtime.plan.owned_bytes);
  // This separately owned immutable incumbent proves its own provider, and
  // survives joined failed controller destruction. It does not stand in for
  // any already departed allocation provider or copied report snapshot.
  witness(incumbent,scaffold::authored_tree("((a,b),(c,d))"),{15,0});retire(incumbent);
 }U332_SPR_CHECK(!source_mem.current()&&!query.current()&&!primary.current()&&!alternate.current());return hits;
}
} // namespace spr_refusal_detail
inline bool spr_refusal_cases(){
 using namespace spr_refusal_detail;uint64_t points{},joined_refusals{},reported_failed{};
 for(unsigned warm=0;warm<2;++warm){const auto sweep_base=sweep_once(0,warm);const auto descent_base=descent_once(0,warm);U332_SPR_CHECK(sweep_base.calls>=18&&descent_base.calls>=18);
  // Frozen L4 bank+jobs+four-buffers-per-lane has18 requests. Enumerating
  // EVERY actual call also covers optional/preparation requests surrounding
  // these18, without guessing threshold sizes or whole-operation phase peaks.
  for(uint64_t n=1;n<=sweep_base.calls;++n){const auto x=sweep_once(n,warm);++points;joined_refusals+=!!x.jobs;reported_failed+=x.failed;}
  for(uint64_t n=1;n<=descent_base.calls;++n){const auto x=descent_once(n,warm);++points;joined_refusals+=!!x.jobs;reported_failed+=x.failed;}
  cancellation(false,warm);cancellation(true,warm);
 }
 frozen_work_stop();const auto sweep_worker_hits=worker_failure(false),descent_worker_hits=worker_failure(true);U332_SPR_CHECK(points>0);
 printf("C332 SPR getter seam reached sweep=%llu descent=%llu (zero explicitly means this induced-worker route was unexercised)\n",(unsigned long long)sweep_worker_hits,(unsigned long long)descent_worker_hits);
 // A pre-admission resource stop may correctly accept no work at every point.
 printf("C332 SPR join-after-refusal path=%s actual-joined-calls=%llu\n",joined_refusals?"exercised":"unexercised (no jobs accepted after actual refusals)",(unsigned long long)joined_refusals);
 printf("C332 SPR all-controller-acquisition refusal points=%llu joined-calls-after-refusal=%llu reported-failed-siblings=%llu; source/query/output providers fully drained: PASS\n",(unsigned long long)points,(unsigned long long)joined_refusals,(unsigned long long)reported_failed);return true;
}
} // namespace u332
