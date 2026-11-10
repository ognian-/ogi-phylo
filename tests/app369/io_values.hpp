#pragma once
#include "io_files.hpp"
#include "../app368/app368_fixture.hpp"
#include "../app368/app368_oracle.hpp"
#include "../app368/io_values.hpp"

namespace app369_io {
namespace old=app368;
using expected_values=app368_io::expected_values;
inline const ogi_phylo::rs_fold& carrier(const ogi_phylo::rs_local_domain& owner){
  ogi_phylo::error e{};const auto* value=owner.carrier_view(e);IO369(value);return *value;
}
inline const ogi_phylo::rs_conditional_chart_builder& language(const ogi_phylo::rs_local_domain& owner){
  ogi_phylo::error e{};const auto* value=owner.language_view(e);IO369(value);return *value;
}
inline expected_values snapshot(const ogi_phylo::rs_local_domain& owner){
  using namespace ogi_phylo;expected_values out{};const auto m=old::inspect(owner);
  out.tree=old::old::read_tree(carrier(owner));out.language=old::capture(language(owner),m.ports);
  const uint64_t cells[]{m.allowances.work_limit,m.allowances.work_spent,m.allowances.persistence_limit,m.allowances.persistence_spent,m.revision,m.loci,m.moves,m.starts,m.adoptions,m.next_rng,m.score,m.ua,m.new_contexts,m.changed_parts,m.outside_projections,m.no_change};
  for(unsigned n=0;n<16;++n)out.summary[n]=cells[n];app368_io::default_items(out.loci,m.loci);error e{};
  for(uint64_t n=0;n<m.loci;++n){rs_local_locus_metrics value{};IO369(owner.inspect_locus(n,value,e));auto& row=out.loci[size_t(n)];
    const uint64_t fields[]{value.initial_rng,value.next_rng,value.moves,value.starts,value.new_contexts,value.changed_parts,value.member_count,value.score,value.ua,uint64_t(value.committed),uint64_t(value.adopted),uint64_t(value.outside_changed),uint64_t(value.no_change)};
    for(unsigned k=0;k<13;++k)row.durable[k]=fields[k];app368_io::default_items(row.members,value.member_count);
    for(uint64_t k=0;k<value.member_count;++k)IO369(owner.inspect_locus_member(n,k,row.members[size_t(k)],e));
    app368_io::default_items(row.changed,value.changed_parts);
    for(uint64_t p=0;p<value.changed_parts;++p){uint64_t count{};IO369(owner.changed_member_count(n,p,count,e));auto& part=row.changed[size_t(p)];app368_io::default_items(part,count);for(uint64_t k=0;k<count;++k)IO369(owner.inspect_changed_member(n,p,k,part[size_t(k)],e));}
  }
  return out;
}
inline void history_equal(const expected_values& a,const expected_values& b,bool restored=false){
  for(unsigned n:{0u,2u,5u,6u,7u,8u,9u,12u,13u,14u,15u})IO369(a.summary[n]==b.summary[n]);
  IO369(a.loci.size()==b.loci.size());
  for(size_t n=0;n<a.loci.size();++n){const auto& x=a.loci[n];const auto& y=b.loci[n];
    for(unsigned k=0;k<13;++k){if(restored&&(k==7||k==8))continue;IO369(x.durable[k]==y.durable[k]);}
    IO369(x.members.size()==y.members.size()&&x.changed.size()==y.changed.size());
    for(size_t k=0;k<x.members.size();++k)IO369(x.members[k]==y.members[k]);
    for(size_t p=0;p<x.changed.size();++p){IO369(x.changed[p].size()==y.changed[p].size());for(size_t k=0;k<x.changed[p].size();++k)IO369(x.changed[p][k]==y.changed[p][k]);}
  }
}
inline void same_durable(const expected_values& expected,const ogi_phylo::rs_local_domain& owner,uint64_t extra_p=0){
  const auto actual=snapshot(owner);history_equal(expected,actual,true);
  IO369(old::same_ordered(expected.tree,expected.tree.root,actual.tree,actual.tree.root)&&old::same_language(expected.language,actual.language));
  for(unsigned n=0;n<16;++n)IO369(actual.summary[n]==plus(expected.summary[n],n==3?extra_p:0));
}
inline void verify(const ogi_phylo::rs_local_domain& owner,unsigned mode){
  const auto& actual=carrier(owner);const auto tree=old::old::read_tree(actual);const old::data input{mode};old::verify(actual,tree,input);
  const auto expected=old::score(tree,input);const auto m=old::inspect(owner);IO369(m.score==expected.total&&m.ua==expected.ua);
  old::check_current_geometry(language(owner),actual,m.ports);
}
} // namespace app369_io
