#pragma once
#include "controller_fixture.hpp"
namespace controller_original {
// Independent public value algebra, using only the original literal outside
// scaffold and old semantic catalog. The synthetic definition adds no tree node.
inline b::catalog factor_original_whole(const b::catalog& old,const b::tree& original){
 const uint64_t universe=b::members(original,original.root);b::catalog out{};b::port root{};root.mask=universe;root.parent=b::none;root.role=rs_conditional_port_role::mandatory;out.ports.push_back(root);
 for(const auto& p:old.ports){ACONT(p.mask!=universe);auto copy=p;if(copy.parent==b::none)copy.parent=universe;out.ports.push_back(static_cast<b::port&&>(copy));}
 const auto& n=original.nodes[original.root];ACONT(n.leaf<0);b::partition partition{};partition.mask[0]=b::members(original,n.left);partition.mask[1]=b::members(original,n.right);partition.side[0].push_back(domain_original::project(original,n.left,out,0));partition.side[1].push_back(domain_original::project(original,n.right,out,0));out.ports[0].partitions.push_back(static_cast<b::partition&&>(partition));out.words_available=false;b::validate_catalog_references(out);return out;
}
inline void exact_port_value(const b::port& expected,const b::port& actual){
 ACONT(expected.mask==actual.mask&&expected.parent==actual.parent&&expected.role==actual.role&&expected.partitions.size()==actual.partitions.size());
 for(const auto& part:expected.partitions){unsigned matches{};for(const auto& observed:actual.partitions)if(part.mask[0]==observed.mask[0]&&part.mask[1]==observed.mask[1]){++matches;for(unsigned side=0;side<2;++side){ACONT(part.side[side].size()==observed.side[side].size());for(const auto& context:part.side[side]){unsigned contexts{};for(const auto& value:observed.side[side])contexts+=unsigned(b::same_context(context,value));ACONT(contexts==1);}}}ACONT(matches==1);}
}
inline bool includes_contexts(const b::sequence<b::context>& expected,const b::sequence<b::context>& actual){for(const auto& context:expected){bool found{};for(const auto& value:actual)found=found||b::same_context(context,value);if(!found)return false;}return true;}
// Every old rectangle must fit one complete actual row. Separate arrival rows
// may share the bipartition; their left/right factors are never unioned here.
inline bool includes_correlated_catalog(const b::catalog& expected,const b::catalog& actual){
 for(const auto& port:expected.ports){const b::port* observed{};for(const auto& value:actual.ports)if(value.mask==port.mask){if(observed)return false;observed=&value;}if(!observed||observed->role!=port.role||observed->parent!=port.parent)return false;
  for(const auto& row:port.partitions){bool complete_row{};for(const auto& candidate:observed->partitions)if(row.mask[0]==candidate.mask[0]&&row.mask[1]==candidate.mask[1]&&includes_contexts(row.side[0],candidate.side[0])&&includes_contexts(row.side[1],candidate.side[1])){complete_row=true;break;}if(!complete_row)return false;}
 }return true;
}
inline void correlated_matcher_examples(){
 namespace d=domain_original;const auto left_a=d::binary(d::binary(d::leaf(0),d::leaf(1)),d::leaf(2)),left_c=d::binary(d::leaf(0),d::binary(d::leaf(1),d::leaf(2)));const auto right_b=d::binary(d::binary(d::leaf(3),d::leaf(4)),d::leaf(5)),right_d=d::binary(d::leaf(3),d::binary(d::leaf(4),d::leaf(5)));
 const auto row=[](const b::context& left,const b::context& right){b::partition out{};out.mask[0]=left.mask;out.mask[1]=right.mask;out.side[0].push_back(left);out.side[1].push_back(right);return out;};b::catalog expected{};b::port port{};port.mask=(1ULL<<6)-1;port.role=rs_conditional_port_role::mandatory;port.partitions.push_back(row(left_a,right_b));expected.ports.push_back(port);
 auto positive=expected;positive.ports[0].partitions.push_back(row(left_c,right_d));ACONT(includes_correlated_catalog(expected,positive));b::catalog crossed{};auto crossed_port=port;crossed_port.partitions=b::sequence<b::partition>{};crossed_port.partitions.push_back(row(left_a,right_d));crossed_port.partitions.push_back(row(left_c,right_b));crossed.ports.push_back(crossed_port);ACONT(!includes_correlated_catalog(expected,crossed));
}
} // namespace controller_original
