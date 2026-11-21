#include "native_context_joint_profiles.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
bool add(uint64_t& a,uint64_t b,error& err) noexcept {return checked_add(a,b,a)||fail(err,errc::overflow,0,"joint profile count overflows");}
uint64_t hash_byte(uint64_t h,uint8_t b) noexcept {return (h^b)*1099511628211ULL;}
}
bool joint_profiles::append(const active_class_view& row,error& err) noexcept {
 context_work work{policy.profile_work,report.profile_work,err,stop};
 const auto terminals=plan.terminal_source_nodes.size();
 if(!row.weight||row.reference>3||!row.representative_site||row.count!=terminals||
    (terminals&&(!row.minima||!row.masks)))return fail(err,errc::invalid_graph,0,"joint active profile row is invalid");
 uint64_t minima{},hash=hash_byte(1469598103934665603ULL,row.reference);
 for(size_t t=0;t<terminals;++t){if(!work.take())return false;
  if(!row.masks[t]||row.masks[t]>15)return fail(err,errc::invalid_graph,t,"joint active terminal mask is invalid");
  if(!add(minima,row.minima[t],err))return false;hash=hash_byte(hash,row.masks[t]);
 }
 uint64_t weighted{};
 if(!checked_mul(minima,row.weight,weighted)||!add(fringe_minima,weighted,err)||
    !checked_mul(row.whole_identity_cost,row.weight,weighted)||!add(active_identity,weighted,err)||!add(active_columns,row.weight,err))
  return err.code!=errc::none?false:fail(err,errc::overflow,0,"joint weighted profile cost overflows");
 if(index.empty()||patterns.size()+1>index.size()/2){
  const auto old=index.size();if(old>__SIZE_MAX__/2)return fail(err,errc::overflow,0,"joint profile index overflows");
  buffer<uint64_t> grown{memory};if(!grown.resize(old?old*2:16,err))return false;
  for(size_t p=0;p<patterns.size();++p){if(!work.take())return false;auto at=hashes[p]&(grown.size()-1);
   while(grown[at]){if(!work.take())return false;at=(at+1)&(grown.size()-1);}grown[at]=p+1;
  }
  index=static_cast<buffer<uint64_t>&&>(grown);
 }
 auto slot=hash&(index.size()-1);
 while(index[slot]){
  if(!work.take())return false;const auto id=index[slot]-1;bool equal=patterns[size_t(id)].reference==row.reference;
  for(size_t t=0;equal&&t<terminals;++t){if(!work.take())return false;equal=masks[size_t(id)*terminals+t]==row.masks[t];}
  if(equal)return add(patterns[size_t(id)].weight,row.weight,err);
  slot=(slot+1)&(index.size()-1);
 }
 if(patterns.size()==policy.chart.max_patterns)return fail(err,errc::resource_limit,patterns.size(),"joint profile pattern cap reached");
 const auto id=patterns.size();
 for(size_t t=0;t<terminals;++t){if(!work.take()||!masks.push(row.masks[t],err))return false;memory.note_copy(1);}
 if(!patterns.push({id,row.representative_site,row.weight,row.reference},err)||!hashes.push(hash,err))return false;
 memory.note_copy(sizeof(dag_fitch_chart_pattern_descriptor)+sizeof(uint64_t));index[slot]=id+1;return true;
}
} // namespace ogi_phylo::native_context_detail
