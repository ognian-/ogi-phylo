#pragma once
// Independent App364 original. Only public declaration-only execution seams.
#include <ogi_phylo/sampling.hpp>
#include <ogi_phylo/rs_spr_execution.hpp>
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
namespace app364life {
using namespace ogi_phylo;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
inline const char* phase="setup";
[[noreturn]] inline void fail(const char* x,int line){fprintf(stderr,"app364life:%d %s phase=%s\n",line,x,phase);abort();}
#define REQUIRE364L(x) do{if(!(x))::app364life::fail(#x,__LINE__);}while(false)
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
inline void execution(const rs_spr_execution_metrics& x,uint64_t enclosing,unsigned workers){
 REQUIRE364L(x.planning_work<=enclosing&&x.kernel_work<=enclosing&&x.reduction_work<=enclosing);
 REQUIRE364L(x.planning_work+x.kernel_work+x.reduction_work<=enclosing);
 if(workers==1){REQUIRE364L(!x.attempted&&!x.prepared&&!x.submitted&&!x.succeeded&&!x.failed&&!x.workers_requested&&!x.workers_used&&!x.lanes_peak&&!x.parallel_tiles&&!x.serial_tiles&&!x.serial_tail_tiles&&!x.peak_active_jobs&&!x.planning_work&&!x.kernel_work&&!x.reduction_work&&!x.runtime_control_bytes&&!x.runtime_stack_bytes&&!x.scratch_peak_bytes&&!x.joins&&!x.drains&&!x.total_ns&&!x.completed&&!x.cancelled&&!x.serial_fallback&&!x.joined&&!x.drained);return;}
 REQUIRE364L(x.workers_requested==workers||!x.attempted);
 REQUIRE364L(x.workers_used<=workers&&x.lanes_peak<=workers&&x.peak_active_jobs<=x.workers_used);
 REQUIRE364L(x.submitted==x.succeeded+x.failed&&x.joins==x.drains&&x.runtime_stack_bytes<=x.runtime_control_bytes);
 if(x.submitted)REQUIRE364L(x.joined&&x.drained&&x.joins&&x.parallel_tiles&&x.kernel_work&&x.planning_work);
 // A complete operation may admit no numerical jobs and use a serial tail.
 // Validate job ownership/drain observations only when jobs actually exist.
}
inline void same_execution(const rs_spr_execution_metrics& a,const rs_spr_execution_metrics& z){
#define EQ363(n) REQUIRE364L(a.n==z.n);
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
 if(!ogi::atomic_load(&app364life::identity_ready,ogi::memory_order::acquire))return __real_malloc(bytes);
 if(!pthread_equal(pthread_self(),app364life::coordinator)){if(ogi::atomic_load(&app364life::tiles_active,ogi::memory_order::acquire))ogi::atomic_fetch_add(&app364life::worker_allocations,uint64_t{1},ogi::memory_order::relaxed);return __real_malloc(bytes);}
 if(app364life::allocation_armed){++app364life::allocation_count;if(app364life::allocation_target==app364life::allocation_count){app364life::allocation_hit=true;errno=ENOMEM;return nullptr;}}return __real_malloc(bytes);
}
// Root-confirmed public method symbol; job representation remains opaque.
extern "C" bool app364life_real_tiles(ogi_phylo::sampling_executor*,ogi_phylo::rs_local_spr_execution_detail::job*,size_t,ogi_phylo::rs_spr_execution_metrics&,ogi_phylo::error&) noexcept __asm__("__real__ZN9ogi_phylo17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE");
extern "C" bool app364life_wrap_tiles(ogi_phylo::sampling_executor*,ogi_phylo::rs_local_spr_execution_detail::job*,size_t,ogi_phylo::rs_spr_execution_metrics&,ogi_phylo::error&) noexcept __asm__("__wrap__ZN9ogi_phylo17sampling_executor22run_rs_local_spr_tilesEPNS_29rs_local_spr_execution_detail3jobEmRNS_24rs_spr_execution_metricsERNS_5errorE");
extern "C" bool app364life_wrap_tiles(ogi_phylo::sampling_executor* self,ogi_phylo::rs_local_spr_execution_detail::job* jobs,size_t count,ogi_phylo::rs_spr_execution_metrics& r,ogi_phylo::error& e) noexcept{
 ogi::atomic_store(&app364life::tiles_active,true,ogi::memory_order::release);const auto ok=app364life_real_tiles(self,jobs,count,r,e);ogi::atomic_store(&app364life::tiles_active,false,ogi::memory_order::release);
 ++app364life::dispatches;app364life::joined_jobs+=r.submitted;if(r.submitted&&app364life::cancel_after_dispatch&&++app364life::cancel_seen==app364life::cancel_batch)REQUIRE364L(app364life::cancel_after_dispatch->request_stop());return ok;
}
