#pragma once
#include "app368_oracle.hpp"
#include "io_wire.hpp"

namespace app368_io {
using ogi_phylo::rs_conditional_annotation_kind;
// Independent normative wire adapter. Outside references become complete
// member sets, exactly as the original port-value adapter does for contexts.
inline app368::context_value outside_value(const bytes& file,const archive_layout& layout){
  namespace q=app368;q::context_value out{};q::value_sequence<uint64_t> sets{};for(uint64_t n=0;n<layout.bank_count[1];++n)sets.push_back(uint64_t{});
  for(uint64_t port=0;port<layout.bank_count[1];++port){const auto at=layout.bank[1]+port*10*8;const auto first=word(file.data+at),count=word(file.data+at+8);IO368(first<=layout.bank_count[6]&&count<=layout.bank_count[6]-first);uint64_t members{};for(uint64_t n=0;n<count;++n){const auto leaf=word(file.data+layout.bank[6]+(first+n)*8);IO368(leaf<32&&!(members&(uint64_t{1}<<leaf)));members|=uint64_t{1}<<leaf;}sets[size_t(port)]=members;}
  IO368(layout.bank_count[5]&&layout.bank_count[5]<=127);
  for(uint64_t node=0;node<layout.bank_count[5];++node){const auto at=layout.bank[5]+node*4*8;const auto kind=word(file.data+at);IO368(kind<=2);q::annotation_value value{rs_conditional_annotation_kind(kind),word(file.data+at+8),word(file.data+at+16),word(file.data+at+24)};if(value.kind==rs_conditional_annotation_kind::selected_reference){IO368(value.value<sets.size());value.value=sets[size_t(value.value)];}out.nodes.push_back(value);}
  out.members=q::annotation_members(out,out.nodes.size()-1);return out;
}
// Derive the fixed outside independently from the current ordered whole
// carrier, replacing each top-level represented region by its exact members.
inline app368::context_value literal_outside(const app368::tree& tree,const app368::language_value& language){
  namespace q=app368;q::context_value out{};
  auto visit=[&](auto&& self,int id)->uint64_t{const auto set=q::members(tree,id);for(const auto& port:language.ports)if(port.parent_members==q::none&&port.members==set){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::selected_reference,set,0,0});return at;}const auto& node=tree.nodes[unsigned(id)];if(node.leaf>=0){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,uint64_t(node.leaf),0,0});return at;}const auto left=self(self,node.left),right=self(self,node.right);const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::binary,0,left,right});return at;};
  visit(visit,tree.root);out.members=q::annotation_members(out,out.nodes.size()-1);return out;
}
} // namespace app368_io
