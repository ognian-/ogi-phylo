#pragma once
#include "rs_context_fixture.hpp"
#include "rs_envelope_fixture.hpp"
#include <ogi_phylo/rs_context.hpp>
namespace rs_context_envelope_test {
using namespace ogi_phylo;namespace cf=rs_context_test;namespace ef=rs_envelope_test;namespace uf=rs_union_test;
inline cf::domain domain(const ef::configuration& input){cf::domain out{};out.sites=input.sites;out.identity=input.topology.identity;
  for(uint64_t site=0;site<input.sites&&site<8;++site){out.reference[site]=input.reference[site];for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=input.masks[leaf][site];}return out;}
inline bool slot_language(const rs_fold& fold,uint64_t partition,uint64_t slot,uf::language& out,error& err){
  rs_partition_ref p{};rs_slot_ref s{};rs_slot_view view{};if(!fold.partition_at(fold.root_form(),partition,p,err)||!fold.slot_at(p,slot,s,err)||!fold.slot_view(s,view,err))return false;
  for(uint64_t i=0;i<view.alternative_count;++i){rs_form_ref form{};if(!fold.alternative_at(s,i,form,err)||!uf::enumerate(fold,form,out,err))return false;}return out.count!=0;
}
inline uint64_t reachable(const rs_fold& fold,uint64_t partition,uint64_t slot,error& err){
  rs_partition_ref p{};rs_slot_ref s{};rs_slot_view view{};if(!fold.partition_at(fold.root_form(),partition,p,err)||!fold.slot_at(p,slot,s,err)||!fold.slot_view(s,view,err))return cf::none;
  rs_form_ref seen[128]{};uint64_t count{};const auto visit=[&](auto&& self,rs_form_ref form)->bool{
    for(uint64_t i=0;i<count;++i)if(seen[i]==form)return true;if(count==128)return false;seen[count++]=form;rs_form_view v{};if(!fold.form_view(form,v,err))return false;
    for(uint64_t pi=0;pi<v.partition_count;++pi){rs_partition_ref pr{};rs_partition_view pv{};if(!fold.partition_at(form,pi,pr,err)||!fold.partition_view(pr,pv,err))return false;
      for(uint64_t si=0;si<pv.slot_count;++si){rs_slot_ref sr{};rs_slot_view sv{};if(!fold.slot_at(pr,si,sr,err)||!fold.slot_view(sr,sv,err))return false;
        for(uint64_t ai=0;ai<sv.alternative_count;++ai){rs_form_ref next{};if(!fold.alternative_at(sr,ai,next,err)||!self(self,next))return false;}}}return true;};
  for(uint64_t i=0;i<view.alternative_count;++i){rs_form_ref form{};if(!fold.alternative_at(s,i,form,err)||!visit(visit,form))return cf::none;}return count;
}
inline bool locate_clade_slot(const rs_fold& fold,uint64_t bits,uint64_t& partition,uint64_t& slot,error& err){
  rs_form_view root{};if(!fold.form_view(fold.root_form(),root,err))return false;
  for(uint64_t pi=0;pi<root.partition_count;++pi){rs_partition_ref p{};rs_partition_view pv{};if(!fold.partition_at(fold.root_form(),pi,p,err)||!fold.partition_view(p,pv,err))return false;
    for(uint64_t si=0;si<pv.slot_count;++si){rs_slot_ref s{};rs_slot_view sv{};if(!fold.slot_at(p,si,s,err)||!fold.slot_view(s,sv,err))return false;
      if(uf::members(fold,sv.clade,err)==bits){partition=pi;slot=si;return true;}}}return false;
}
struct conditional {ef::conditional row{};uint64_t contextual{cf::none};};
inline conditional oracle(const uf::language& language,const char* carrier_shape,uint64_t cut,const ef::configuration& observations,uint64_t site){conditional out{};
  out.row=ef::envelope(language,observations,site);const auto outside=cf::context(carrier_shape,cut,domain(observations),site);
  for(unsigned state=0;state<4;++state)if(out.row.inside[state]!=cf::none&&outside.attachment[state]!=cf::none){const auto cost=out.row.inside[state]+outside.attachment[state];if(cost<out.contextual)out.contextual=cost;}return out;
}
inline uint64_t joint_splice_best(const uf::language& language,const char* carrier_shape,uint64_t cut,const ef::configuration& observations){uint64_t best=cf::none;
  for(uint64_t i=0;i<language.count;++i){char shape[128]{};if(!cf::splice(carrier_shape,cut,language.trees[i],shape))return cf::none;const auto total=cf::full_score(shape,domain(observations)).total;if(total<best)best=total;}return best;
}
} // namespace rs_context_envelope_test
