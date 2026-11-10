#pragma once
#include "query_fixture.hpp"

namespace app369 {
struct math_counts{uint64_t mask_triples{},rows{},assignments{},ua_rows{},ambiguous{},full_words{},strict{},neutral{},worse{},inactive{},nested{};};
inline math_counts math{};
struct three_masks{uint8_t mask_value[3]{};uint8_t mask(unsigned leaf,unsigned)const{CHECK369(leaf<3);return mask_value[leaf];}};
inline void independent_math(){
 // Exhaust every nonempty raw mask on three terminals, for all three rooted
 // labelled cherries. Two internal vertices mean exactly16 colorings.
 for(unsigned cherry=0;cherry<3;++cherry){tree t{};t.count=t.leaves=3;for(unsigned i=0;i<3;++i)t.nodes[i].leaf=int(i);const unsigned a=cherry,b=(cherry+1)%3,c=(cherry+2)%3;t.root=old::old::join(t,old::old::join(t,int(a),int(b)),int(c));
  for(unsigned a_mask=1;a_mask<16;++a_mask)for(unsigned b_mask=1;b_mask<16;++b_mask)for(unsigned c_mask=1;c_mask<16;++c_mask){three_masks d{{uint8_t(a_mask),uint8_t(b_mask),uint8_t(c_mask)}};const auto dynamic=states(t,d,0,t.root),exhaustive=brute(t,d,0);const auto minimum=old::minimum(exhaustive);unsigned minimizers{};
   for(unsigned root=0;root<4;++root){CHECK369(dynamic.state[root]==exhaustive.state[root]);minimizers+=exhaustive.state[root]==minimum;uint64_t closed=inf;for(unsigned s=0;s<4;++s){const auto x=exhaustive.state[s]+uint64_t(s!=root);if(x<closed)closed=x;}CHECK369(closed==minimum+uint64_t(exhaustive.state[root]!=minimum));math.ua_rows+=exhaustive.state[root]!=minimum;++math.rows;}
   math.ambiguous+=minimizers>1;++math.mask_triples;math.assignments+=16;
  }
 }
 CHECK369(math.mask_triples==10125&&math.rows==40500&&math.assignments==162000&&math.ua_rows&&math.ambiguous);
 // Independently check larger five-internal-node shapes used to transport the
 // actual new mask patterns. This includes all four explicit data modes.
 for(unsigned mode=0;mode<4;++mode)for(unsigned variant=0;variant<3;++variant){const data d{mode};const auto t=old::small_tree(variant);for(unsigned p=0;p<data::patterns;++p){const auto dynamic=states(t,d,p,t.root),exhaustive=brute(t,d,p);for(unsigned s=0;s<4;++s)CHECK369(dynamic.state[s]==exhaustive.state[s]);}}
}
inline finite_result language_math(fixture& f,unsigned carrier_variant){
 const auto literal=expected_language(carrier_variant);const auto actual=f.values();CHECK369(old::same_language(actual,literal));const auto complete=enumerate(literal,f.literal,f.input);CHECK369(complete.words>1&&complete.neutral&&complete.inactive&&complete.nested);
 CHECK369(complete.words==25);
 // Literal pins derived by hand from raw mask states, before any execution:
 // mode0 per eight-terminal group: base97, crossed75, bypass87; the outside
 // reference closure contributes39. The minimum is75+75+39=189.
 if(f.input.mode==0){CHECK369(carrier_variant==0&&score(f.literal,f.input).total==233&&score(f.literal,f.input).ua==39&&score(old::make_tree(1),f.input).total==189&&complete.best.total==189&&complete.strict==24&&complete.neutral==1&&!complete.worse);}
 if(f.input.mode==2){CHECK369(carrier_variant==1&&complete.best.total==189&&!complete.strict&&complete.neutral==1&&complete.worse==24);}
 if(f.input.mode==3){CHECK369(score(f.literal,f.input).total==303&&complete.best.total==153&&score(f.literal,f.input).ua==3);}
 math.full_words+=complete.words;math.strict+=complete.strict;math.neutral+=complete.neutral;math.worse+=complete.worse;math.inactive+=complete.inactive;math.nested+=complete.nested;
 error e{};const auto* values=f.domain.language_view(e);const auto* carrier=f.domain.carrier_view(e);CHECK369(values&&carrier);old::check_current_geometry(*values,*carrier,7);verify(*carrier,f.literal,f.input);return complete;
}
inline bool member_of(const language& v,const tree& carrier,const tree& selected){const auto all=old::words(v);for(const auto& w:all){const auto candidate=old::emit(v,carrier,w);if(old::same_ordered(candidate,candidate.root,selected,selected.root))return true;}return false;}
inline void identity_first(const language& v,const tree& current){const auto all=old::words(v);CHECK369(!all.empty());const auto identity=old::emit(v,current,all[0]);CHECK369(old::same_ordered(identity,identity.root,current,current.root));for(const auto& selected:all[0].rows)CHECK369(!selected.partition&&!selected.left&&!selected.right);}
// Reused value-only reseeding equation from completed App368 independent math:
// prepend exact current identity, then retain other surviving values in order.
inline uint64_t annotate_plan(old::context_value& out,const language& v,const tree& t,int id,uint64_t parent){const auto members=old::members(t,id);for(const auto& p:v.ports)if(p.parent_members==parent&&p.members==members){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::selected_reference,members,0,0});return at;}const auto& n=t.nodes[unsigned(id)];if(n.leaf>=0){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,uint64_t(n.leaf),0,0});return at;}const auto left=annotate_plan(out,v,t,n.left,parent),right=annotate_plan(out,v,t,n.right,parent);const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::binary,0,left,right});return at;}
inline language reanchor(const language& previous,const tree& identity){
 language kept{};for(const auto& port:previous.ports){if(old::find(identity,port.members)<0){CHECK369(port.role==rs_conditional_port_role::optional);continue;}kept.ports.push_back(port);}auto live=[&](uint64_t set){for(const auto& p:kept.ports)if(p.members==set)return true;return false;};
 for(auto& port:kept.ports){
  old::value_sequence<old::partition_value> survivors{};
  for(const auto& part:port.partitions){old::partition_value next{};next.members[0]=part.members[0];next.members[1]=part.members[1];for(unsigned side=0;side<2;++side)for(const auto& context:part.side[side]){bool valid=true;for(const auto& node:context.nodes)if(node.kind==rs_conditional_annotation_kind::selected_reference&&!live(node.value))valid=false;if(valid)next.side[side].push_back(context);}if(!next.side[0].empty()&&!next.side[1].empty())survivors.push_back(next);}
  const int root=old::find(identity,port.members);CHECK369(root>=0);const auto& node=identity.nodes[unsigned(root)];const int children[]{node.left,node.right};old::partition_value seed{};
  for(unsigned side=0;side<2;++side){seed.members[side]=old::members(identity,children[side]);old::context_value context{};annotate_plan(context,kept,identity,children[side],port.members);context.members=seed.members[side];seed.side[side].push_back(context);}
  old::value_sequence<old::partition_value> ordered{};for(const auto& part:survivors)if(part.members[0]==seed.members[0]&&part.members[1]==seed.members[1])for(unsigned side=0;side<2;++side)for(const auto& context:part.side[side])if(!old::same_context(context,seed.side[side][0]))seed.side[side].push_back(context);
  ordered.push_back(seed);for(const auto& part:survivors)if(part.members[0]!=seed.members[0]||part.members[1]!=seed.members[1])ordered.push_back(part);port.partitions=ordered;
 }
 return kept;
}
inline bool word_contains(const word& w,uint64_t port){for(const auto& row:w.rows)if(row.port==port)return true;return false;}
inline void finite_activity(const language& v){
 const auto all=old::words(v);bool all_active{},some_inactive{},nested_active{};
 for(const auto& w:all){all_active=all_active||w.rows.size()==v.ports.size();some_inactive=some_inactive||w.rows.size()<v.ports.size();for(const auto& c:w.rows){const auto& p=v.ports[size_t(c.port)];if(p.parent_members!=none){CHECK369(word_contains(w,old::port_at(v,p.parent_members)));nested_active=true;}}}
 CHECK369(all_active&&some_inactive&&nested_active);
}
}
