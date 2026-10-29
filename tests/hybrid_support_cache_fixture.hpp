#pragma once
#include "final_context_fixture.hpp"
#include "radius_spr_fixture.hpp"
#include <ogi_phylo/radius_spr_collect.hpp>
#include <ogi_phylo/sampling_spr.hpp>

namespace hybrid_cache_test {
using namespace ogi_phylo;
namespace fc=final_context_test;
constexpr uint64_t mib=uint64_t{1}<<20;
inline load_options options(memory_budget* memory=nullptr,const graph* source=nullptr) {
  load_options out{.memory=memory,.storage=storage_backend::cdra,.genomes=genome_mode::shared,
    .force_hash_collisions=true,.workers=1,.max_nodes=128,.max_edges=512};
  if(source)out.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return out;
}
inline fitch_options algorithm(uint64_t rows=0) {fitch_options out{2,8,1000000};out.support_cache_rows=rows;return out;}
// Two clades have degrees6/8. Three-clade variants have degrees4/6/5 or
// 4/6/4. The first five pairs see only the second clade's support counts;
// the remaining clades distinguish global degree order and runtime-ID ties.
// The tie variant also fixes one nonreference UA base, adding a real UA cost.
inline fc::model fixture(unsigned variant=0) {
  fc::model out{};fc::add(out,0,1,0,-0.0f);
  const unsigned clades=variant?3:2,first=2+clades;
  const unsigned degrees[]{variant?4u:6u,variant?6u:8u,variant==1?5u:4u};
  unsigned leaf=first;
  for(unsigned c=0;c<clades;++c){fc::add(out,1,2+c,c,float(2+c));
    for(unsigned i=0;i<degrees[c];++i,++leaf){out.name[leaf]=uint8_t('a'+leaf-first);
      for(unsigned p=0;p<3;++p)out.state[leaf][p]=uint8_t(leaf<first+2);
      fc::add(out,2+c,leaf,i,float(leaf));}}
  out.nodes=leaf;if(variant==2)out.state[0][2]=1;return out;
}
struct bank {
  memory_budget work[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  memory_budget score[4]{memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib},memory_budget{8*mib}};
  working_tree trees[4]{};radius_spr_parallel_lane lanes[4]{};
  radius_spr_candidate pairs[129]{};radius_spr_rank ranks[2]{};
  bank(){for(unsigned i=0;i<4;++i)lanes[i]={.working=trees+i,.working_memory=work+i,.memory=score+i};pairs[128].src=917;ranks[1].src=918;}
  radius_spr_ranked_packet_job job(const graph& source,unsigned workers,uint64_t rows,size_t packet=5) {
    radius_spr_ranked_packet_job out{};auto& scan=out.scan;scan.source=&source;scan.options=options(nullptr,&source);
    scan.algorithm=algorithm(rows);scan.operation={2,128,working_fitch_scoring::affected_ancestors};scan.max_moves=1;
    scan.lanes=lanes;scan.lane_count=workers;scan.candidates=pairs;scan.candidate_capacity=packet;
    scan.ranks=ranks;scan.rank_capacity=1;scan.trial_history=spr_trial_history::reuse_scratch;return out;
  }
};
}
