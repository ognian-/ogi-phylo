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
// The synthetic root production is exact while child families may grow.
// Preserve logical leaves and selected-reference MEMBER keys as distinct atoms;
// compare each complete correlated row's annotated displays before their union.
inline bool includes_display_keys(const b::sequence<b::key>& expected,const b::sequence<b::key>& actual){for(const auto& wanted:expected){bool found{};for(const auto& observed:actual)found=found||b::equal(wanted,observed);if(!found)return false;}return true;}
inline b::key annotated_context_key(const b::context& value,size_t at){ACONT(at<value.nodes.size());const auto& n=value.nodes[at];if(n.kind==rs_conditional_annotation_kind::binary){ACONT(n.left<at&&n.right<at);return b::binary_key(annotated_context_key(value,size_t(n.left)),annotated_context_key(value,size_t(n.right)));}ACONT(n.kind==rs_conditional_annotation_kind::logical_leaf||n.kind==rs_conditional_annotation_kind::selected_reference);b::key out{};out.words[out.count++]=n.kind==rs_conditional_annotation_kind::logical_leaf?0:2;out.words[out.count++]=n.value;return out;}
inline b::sequence<b::key> annotated_port_keys(const b::port& port){b::sequence<b::key> out{};for(const auto& part:port.partitions)for(const auto& left:part.side[0])for(const auto& right:part.side[1]){ACONT(left.nodes.size()&&right.nodes.size());b::unique_key(out,b::binary_key(annotated_context_key(left,left.nodes.size()-1),annotated_context_key(right,right.nodes.size()-1)));}return out;}
inline void exact_port_value(const b::port& expected,const b::port& actual){
 ACONT(expected.mask==actual.mask&&expected.parent==actual.parent&&expected.role==actual.role);const auto left=annotated_port_keys(expected),right=annotated_port_keys(actual);ACONT(left.size()==right.size()&&includes_display_keys(left,right));
}
// Complete displayed-language inclusion expands child definitions. One expected
// rectangle may be covered by several actual rows and new child arrivals.
inline bool includes_correlated_catalog(const b::catalog& expected,const b::catalog& actual){
 for(size_t p=0;p<expected.ports.size();++p){const auto& port=expected.ports[p];size_t q=actual.ports.size();for(size_t n=0;n<actual.ports.size();++n)if(actual.ports[n].mask==port.mask){if(q!=actual.ports.size())return false;q=n;}if(q==actual.ports.size()||actual.ports[q].role!=port.role||actual.ports[q].parent!=port.parent)return false;
  if(!includes_display_keys(b::displayed_port_keys(expected,p),b::displayed_port_keys(actual,q)))return false;
 }return true;
}
inline void correlated_matcher_examples(){
 namespace d=domain_original;const auto left_a=d::binary(d::binary(d::leaf(0),d::leaf(1)),d::leaf(2)),left_c=d::binary(d::leaf(0),d::binary(d::leaf(1),d::leaf(2)));const auto right_b=d::binary(d::binary(d::leaf(3),d::leaf(4)),d::leaf(5)),right_d=d::binary(d::leaf(3),d::binary(d::leaf(4),d::leaf(5)));
 const auto row=[](const b::context& left,const b::context& right){b::partition out{};out.mask[0]=left.mask;out.mask[1]=right.mask;out.side[0].push_back(left);out.side[1].push_back(right);return out;};b::catalog expected{};b::port port{};port.mask=(1ULL<<6)-1;port.role=rs_conditional_port_role::mandatory;port.partitions.push_back(row(left_a,right_b));expected.ports.push_back(port);
 auto positive=expected;positive.ports[0].partitions.push_back(row(left_c,right_d));ACONT(includes_correlated_catalog(expected,positive));b::catalog crossed{};auto crossed_port=port;crossed_port.partitions=b::sequence<b::partition>{};crossed_port.partitions.push_back(row(left_a,right_d));crossed_port.partitions.push_back(row(left_c,right_b));crossed.ports.push_back(crossed_port);ACONT(!includes_correlated_catalog(expected,crossed));
}
} // namespace controller_original
