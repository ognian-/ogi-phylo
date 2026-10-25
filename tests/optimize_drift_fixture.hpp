#pragma once
// Literal proper-clade plateau followed by a whole-CURRENT R2 escape. Pure
// topology/Sankoff/RNG models only; no production sampler/scorer/merge call.
#include "automatic_repeated_drift_fixture.hpp"
namespace optimize_drift_test {
using namespace ogi_phylo;namespace rt=repeated_drift_test;namespace dt=automatic_rounds_drift_test;
namespace cp=checkpoint_test;namespace ac=all_collect_test;namespace wt=radius_walk_test;namespace rf=weighted_refresh_test;
inline cp::union_model plateau(){auto out=rt::base();
  // Ordinary CDE fragment: its ACA UA is NOT imported. Existing BCDE_AAA
  // receives root CDE_ACA; the external bridge costs1, so GLOBAL min stays5.
  const uint64_t ids[]{12,13};for(auto id:ids){const auto& a=ac::roles[id];auto& b=out.roles[out.nodes++];b.kind=node_kind::inner;b.leaves=ac::mask(id);
    for(unsigned s=0;s<3;++s)b.bases[s]=a.states[s];for(auto part:a.parts)if(part)b.parts[b.degree++]=part;cp::union_model::sort(b);}
  const cp::arc edges[]{{3,11,4},{11,7,7},{11,12,6},{12,8,8},{12,9,9}};for(auto edge:edges)out.arcs[out.edges++]=edge;return out;}
inline bool escaped(cp::union_model& out){out=plateau();auto m=rf::initial();if(!rt::add_named(out,m)||dt::minimum(out)!=4)return false;
  uint64_t rng=wt::keyed(1979,17),spent{};cp::step step{};
  if(!cp::advance(m.tree,rng,spent,{2,64,1,1979,0,0},step)||!step.scan.committed||step.scan.count!=20||step.scan.scored!=12||
      step.scan.eligible!=12||step.scan.ordinal!=1||step.scan.chosen!=2||step.scan.pairs[2].src!=2||step.scan.pairs[2].dst!=5||step.score!=4||step.ua||spent||
      step.scan.initial_rng!=2071969050195431948ULL||rng!=13472683869518630433ULL||!rt::add_named(out,m)||dt::minimum(out)!=4)return false;
  dt::strict_scan scan{};if(!dt::strict(m.tree,8,scan)||scan.pairs!=32||scan.valid!=24||!scan.selected||scan.best.candidate_index!=11||
      scan.best.src!=4||scan.best.dst!=9||scan.best.score!=2||scan.best.ua_score)return false;
  m.tree.apply(scan.best.src,scan.best.dst);return rt::add_named(out,m)&&out.nodes==19&&out.edges==33&&out.mutations()==21&&dt::minimum(out)==2;
}
inline bool literals(){const auto p=plateau();cp::union_model full{};return p.nodes==13&&p.edges==17&&p.mutations()==14&&dt::minimum(p)==5&&escaped(full);}
} // namespace optimize_drift_test
