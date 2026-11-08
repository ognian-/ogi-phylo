#pragma once
// Independent App363 original. Only public declaration-only execution seams.
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/rs_spr_execution.hpp>
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
namespace app363 {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* x,int line){fprintf(stderr,"app363:%d %s phase=%s\n",line,x,phase);abort();}
#define REQUIRE363(x) do{if(!(x))::app363::fail(#x,__LINE__);}while(false)
inline pthread_t coordinator{};
inline bool identity_ready{},tiles_active{};
inline uint64_t worker_allocations{},dispatches{},joined_jobs{};
inline bool allocation_armed{},allocation_hit{};
inline uint64_t allocation_count{},allocation_target{};
inline ogi::stop_source* cancel_after_dispatch{};
inline uint64_t cancel_batch{1},cancel_seen{};
inline void setup_thread(){coordinator=pthread_self();ogi::atomic_store(&identity_ready,true,ogi::memory_order::release);}
inline void arm(uint64_t ordinal=0){allocation_count=0;allocation_target=ordinal;allocation_hit=false;allocation_armed=true;}
inline void disarm(){allocation_armed=false;}
inline void execution(const rs_spr_execution_metrics& x,uint64_t enclosing,unsigned workers,bool full=false){
 REQUIRE363(x.planning_work<=enclosing&&x.kernel_work<=enclosing&&x.reduction_work<=enclosing);
 REQUIRE363(x.planning_work+x.kernel_work+x.reduction_work<=enclosing);
 if(workers==1){REQUIRE363(!x.attempted&&!x.prepared&&!x.submitted&&!x.succeeded&&!x.failed&&!x.workers_requested&&!x.workers_used&&!x.lanes_peak&&!x.parallel_tiles&&!x.serial_tiles&&!x.serial_tail_tiles&&!x.peak_active_jobs&&!x.planning_work&&!x.kernel_work&&!x.reduction_work&&!x.runtime_control_bytes&&!x.runtime_stack_bytes&&!x.scratch_peak_bytes&&!x.joins&&!x.drains&&!x.total_ns&&!x.completed&&!x.cancelled&&!x.serial_fallback&&!x.joined&&!x.drained);return;}
 REQUIRE363(x.workers_requested==workers||!x.attempted);
 REQUIRE363(x.workers_used<=workers&&x.lanes_peak<=workers&&x.peak_active_jobs<=x.workers_used);
 REQUIRE363(x.submitted==x.succeeded+x.failed&&x.joins==x.drains&&x.runtime_stack_bytes<=x.runtime_control_bytes);
 if(x.submitted)REQUIRE363(x.joined&&x.drained&&x.joins&&x.parallel_tiles&&x.kernel_work&&x.planning_work);
 if(full)REQUIRE363(x.attempted&&x.prepared&&x.completed&&x.submitted&&!x.failed&&x.reduction_work&&x.scratch_peak_bytes&&x.runtime_control_bytes);
}
inline void same_execution(const rs_spr_execution_metrics& a,const rs_spr_execution_metrics& z){
#define EQ363(n) REQUIRE363(a.n==z.n);
 EQ363(workers_requested) EQ363(workers_used) EQ363(lanes_peak) EQ363(parallel_tiles) EQ363(serial_tiles) EQ363(serial_tail_tiles)
 EQ363(submitted) EQ363(succeeded) EQ363(failed) EQ363(planning_work) EQ363(kernel_work) EQ363(reduction_work)
 EQ363(scratch_peak_bytes) EQ363(runtime_control_bytes) EQ363(runtime_stack_bytes) EQ363(joins) EQ363(drains)
 EQ363(attempted) EQ363(prepared) EQ363(completed) EQ363(cancelled) EQ363(serial_fallback) EQ363(joined) EQ363(drained)
#undef EQ363
 // Wall time and actual overlap are intentionally not logical equalities.
}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
 if(!ogi::atomic_load(&app363::identity_ready,ogi::memory_order::acquire))return __real_malloc(bytes);
 if(!pthread_equal(pthread_self(),app363::coordinator)){if(ogi::atomic_load(&app363::tiles_active,ogi::memory_order::acquire))ogi::atomic_fetch_add(&app363::worker_allocations,uint64_t{1},ogi::memory_order::relaxed);return __real_malloc(bytes);}
 if(app363::allocation_armed){++app363::allocation_count;if(app363::allocation_target==app363::allocation_count){app363::allocation_hit=true;errno=ENOMEM;return nullptr;}}return __real_malloc(bytes);
}
// Root-confirmed public method symbol; job representation remains opaque.
extern "C" bool app363_real_tiles(ogi_phylo::sampling_executor*,ogi_phylo::rs_local_spr_execution_detail::job*,size_t,ogi_phylo::rs_spr_execution_metrics&,ogi_phylo::error&) noexcept __asm__("__real__ZN9ogi_phylo17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE");
extern "C" bool app363_wrap_tiles(ogi_phylo::sampling_executor*,ogi_phylo::rs_local_spr_execution_detail::job*,size_t,ogi_phylo::rs_spr_execution_metrics&,ogi_phylo::error&) noexcept __asm__("__wrap__ZN9ogi_phylo17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE");
extern "C" bool app363_wrap_tiles(ogi_phylo::sampling_executor* self,ogi_phylo::rs_local_spr_execution_detail::job* jobs,size_t count,ogi_phylo::rs_spr_execution_metrics& r,ogi_phylo::error& e) noexcept{
 ogi::atomic_store(&app363::tiles_active,true,ogi::memory_order::release);const auto ok=app363_real_tiles(self,jobs,count,r,e);ogi::atomic_store(&app363::tiles_active,false,ogi::memory_order::release);
 ++app363::dispatches;app363::joined_jobs+=r.submitted;if(r.submitted&&app363::cancel_after_dispatch&&++app363::cancel_seen==app363::cancel_batch)REQUIRE363(app363::cancel_after_dispatch->request_stop());return ok;
}
