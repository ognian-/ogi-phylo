#pragma once
#include "rs_joint_fixture.hpp"
#include "rs_context_envelope_fixture.hpp"
namespace rs_context_joint_test {
using namespace ogi_phylo;namespace jf=rs_joint_test;namespace xf=rs_context_envelope_test;namespace cf=rs_context_test;
// One identity followed by every explicitly listed fixed root, with duplicate
// ordinals preserved. Each candidate is composed into the original OUTSIDE.
struct candidates {char trees[33][128]{},parts[33][128]{};uint64_t count{};
  bool add(const char* tree){if(count==33||strlen(tree)>=sizeof trees[0])return false;memcpy(trees[count++],tree,strlen(tree)+1);return true;}};
inline bool full_splices(const rs_fold& grammar,uint64_t partition,uint64_t slot,const char* carrier,uint64_t cut,candidates& out,error& err){
  if(!out.add(carrier))return false;rs_union_test::parsed_tree original{};if(!cf::parse_shape(carrier,original))return false;const auto selected=cf::find(original,cut);
  if(selected<0||!cf::emit(original,selected,-1,"",out.parts[0],sizeof out.parts[0]))return false;rs_partition_ref p{};rs_slot_ref s{};rs_slot_view view{};
  if(!grammar.partition_at(grammar.root_form(),partition,p,err)||!grammar.slot_at(p,slot,s,err)||!grammar.slot_view(s,view,err))return false;
  for(uint64_t i=0;i<view.alternative_count;++i){rs_form_ref root{};char part[128]{},tree[128]{};
    if(!grammar.alternative_at(s,i,root,err)||!jf::fixed_display(grammar,root,part,err)||!cf::splice(carrier,cut,part,tree)||!out.add(tree))return false;memcpy(out.parts[out.count-1],part,strlen(part)+1);}return true;}
inline jf::optimum exhaustive(const candidates& all,const rs_envelope_test::configuration& data){jf::optimum result{};const auto observations=jf::direct_domain(data);
  for(uint64_t i=0;i<all.count;++i){const auto score=cf::full_score(all.trees[i],observations);if(score.total<result.total)result={score.total,score.ua,i};}return result;}
inline uint64_t endpoint_join(const char* carrier,uint64_t cut,const char* part,const rs_envelope_test::configuration& data){uint64_t total{};
  for(uint64_t site=0;site<data.sites;++site){const auto inside=rs_envelope_test::exhaustive(part,data,site);const auto outside=cf::context(carrier,cut,jf::direct_domain(data),site);uint64_t best=cf::none;
    for(unsigned a=0;a<4;++a)if(inside.inside[a]!=cf::none&&outside.attachment[a]!=cf::none){const auto cost=inside.inside[a]+outside.attachment[a];if(cost<best)best=cost;}if(best==cf::none)return best;total+=best;}return total;}
} // namespace rs_context_joint_test
