#pragma once
// Independent literal continuation of the A(ac)/B(abc) prerequisite experiment.
// Reuses only tiny emitter/model types, never a production or historical runner.
#include "subdags_final_context_fixture.hpp"
namespace retained_test {
namespace sd=subdag_test;
namespace sf=subdags_test;
using sd::model;
using sd::add;
inline model third() { auto out=sf::second(); out.state[4][0]=2; return out; }
inline model ab(float attachment=19) { auto out=sf::expected(); out.arcs[22].weight=attachment; return out; }
inline model abc(float attachment=19) {
  auto out=ab(attachment); out.nodes=17; out.state[15][0]=3; out.state[15][1]=1; out.state[16][0]=2; out.state[16][1]=1;
  add(out,15,16,0,17); add(out,15,9,1,19); add(out,16,13,0,20); add(out,16,14,0,22); add(out,16,7,1,21);
  add(out,1,15,0,-0.0f); add(out,2,15,0,-0.0f);
  add(out,15,12,0,17); add(out,16,11,0,attachment); return out;
}
inline model with_old_root() {
  auto out=ab(); out.nodes=18; out.state[15][0]=3; out.state[15][1]=1; out.state[16][0]=1; out.state[17][0]=2;
  add(out,15,16,0,17); add(out,15,17,0,18); add(out,15,9,1,19);
  add(out,16,5,0,20); add(out,16,8,1,21); add(out,17,5,0,22); add(out,17,8,1,23);
  add(out,1,15,0,-0.0f); add(out,2,15,0,-0.0f); add(out,15,12,0,17); return out;
}
inline bool stage_timing(const ogi_phylo::retained_subdag_stage_report& report) {
  uint64_t remaining=report.total_ns;
  const uint64_t phases[]{report.work.setup_ns,report.work.validation_ns,report.work.local_ns,report.work.context_ns,report.work.statistics_ns};
  for (auto phase:phases) { if (phase>remaining) return false; remaining-=phase; }
  return true;
}
inline bool reconcile_timing(const ogi_phylo::retained_subdag_reconcile_report& report) {
  uint64_t remaining=report.total_ns;
  const uint64_t phases[]{report.preflight_ns,report.work.setup_ns,report.work.validation_ns,report.work.local_ns,report.work.context_ns,report.work.statistics_ns};
  for (auto phase:phases) { if (phase>remaining) return false; remaining-=phase; }
  return true;
}
} // namespace retained_test
