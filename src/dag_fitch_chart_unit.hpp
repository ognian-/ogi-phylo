#pragma once
#include <ogi_phylo/base.hpp>
namespace ogi_phylo::dag_fitch_chart_unit {
inline constexpr uint64_t infinity=__UINT64_MAX__;

// Exact binary unit-cost Fitch response. Masks use A/C/G/T bits1/2/4/8;
// DELTA excludes both child baselines and the caller's pattern weight.
// Outputs are preserved on refusal. The caller owns WORK/cancellation.
inline bool binary_masks(uint8_t a,uint8_t b,uint8_t& mask,uint64_t& delta,error& problem) noexcept {
 if(!a||a>15||!b||b>15)
  return fail(problem,errc::invalid_graph,0,"binary Fitch response needs masks in1..15");
 const auto shared=uint8_t(a&b);
 mask=shared?shared:uint8_t(a|b);delta=shared?0:1;return true;
}

// For each parent state s, min_t(inside[t]+[t!=s]). INFINITY denotes
// unreachable, never a finite cost. All-infinity input stays all-infinity.
// Otherwise the identity is min(inside[s], min(inside)+1); an unrepresentable
// required finite result is overflow, not an unreachable-state substitution.
// Input/output may alias; all four outputs are preserved on refusal.
// These scalar operations have no internal WORK meter or retained state.
inline bool close_unit_edge(const uint64_t (&inside)[4],uint64_t (&closed)[4],error& problem) noexcept {
 uint64_t minimum=infinity;for(unsigned s=0;s<4;++s)if(inside[s]<minimum)minimum=inside[s];
 uint64_t result[4]{infinity,infinity,infinity,infinity};
 if(minimum!=infinity){
  uint64_t crossing{};
  if(!checked_add(minimum,1,crossing))
   return fail(problem,errc::overflow,0,"unit-edge crossing cost overflows");
  for(unsigned s=0;s<4;++s){
   if(inside[s]==infinity&&crossing==infinity)
    return fail(problem,errc::overflow,s,"finite unit-edge result collides with infinity");
   result[s]=inside[s]<crossing?inside[s]:crossing;
  }
 }
 for(unsigned s=0;s<4;++s)closed[s]=result[s];return true;
}
} // namespace ogi_phylo::dag_fitch_chart_unit
