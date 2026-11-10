#pragma once
#include "app368_fixture.hpp"
#include "app368_value_sequence.hpp"

namespace app368 {
struct four_row{uint64_t state[4]{};};
struct objective{uint64_t total{},ua{};};
inline uint64_t minimum(const four_row& r){uint64_t out=inf;for(auto v:r.state)if(v<out)out=v;return out;}
// Ordinary four-state Sankoff over the authored masks. There is no producer
// response row, invariant classification, receipt, score or pattern ID here.
inline four_row states(const tree& t,const data& d,unsigned pattern,int id){
 const auto& n=t.nodes[unsigned(id)];CHECK368(n.live);four_row out{};
 if(n.leaf>=0){for(unsigned s=0;s<4;++s)out.state[s]=(d.mask(unsigned(n.leaf),pattern)&(1u<<s))?0:inf;return out;}
 const auto a=states(t,d,pattern,n.left),b=states(t,d,pattern,n.right);
 for(unsigned s=0;s<4;++s){uint64_t left=inf,right=inf;for(unsigned child=0;child<4;++child){const auto x=a.state[child]+uint64_t(s!=child),y=b.state[child]+uint64_t(s!=child);if(x<left)left=x;if(y<right)right=y;}out.state[s]=left+right;}return out;
}
inline objective score(const tree& t,const data& d){objective out{};for(unsigned p=0;p<data::patterns;++p){const auto row=states(t,d,p,t.root);const auto free=minimum(row);uint64_t closed=inf;for(unsigned s=0;s<4;++s){const auto x=row.state[s]+uint64_t(s!=d.reference(p));if(x<closed)closed=x;}const auto ua=uint64_t(row.state[d.reference(p)]!=free);CHECK368(closed==free+ua);out.total=add(out.total,multiply(closed,d.weights[p]));out.ua=add(out.ua,multiply(ua,d.weights[p]));}return out;}
// Independently enumerate every internal state assignment for six leaves.
// This checks all four root responses, including ambiguous minimizers and UA.
inline four_row brute_states(const tree& t,const data& d,unsigned pattern){
 CHECK368(t.leaves==6);int internal[5]{},index[64]{};for(auto& i:index)i=-1;unsigned count{};
 for(unsigned n=0;n<t.count;++n)if(t.nodes[n].live&&t.nodes[n].leaf<0){CHECK368(count<5);index[n]=int(count);internal[count++]=int(n);}CHECK368(count==5);
 four_row out{};for(auto& x:out.state)x=inf;
 for(unsigned assignment=0;assignment<1024;++assignment){unsigned value[5]{},bits=assignment;for(unsigned n=0;n<count;++n){value[n]=bits&3;bits>>=2;}uint64_t cost{};for(unsigned n=0;n<count;++n){const auto& node=t.nodes[unsigned(internal[n])];for(const int child:{node.left,node.right}){const auto& c=t.nodes[unsigned(child)];if(c.leaf>=0)cost+=!(d.mask(unsigned(c.leaf),pattern)&(1u<<value[n]));else{CHECK368(index[unsigned(child)]>=0);cost+=value[n]!=value[unsigned(index[unsigned(child)])];}}}const auto root=value[unsigned(index[unsigned(t.root)])];if(cost<out.state[root])out.state[root]=cost;}return out;
}
inline void verify(const rs_fold& f,const tree& expected,const data& d){const auto actual=old::read_tree(f);CHECK368(same_ordered(actual,actual.root,expected,expected.root));observations(f,expected,d);const auto answer=score(expected,d);memory_budget query{64*mib};rs_score_metrics m{};error e{};CHECK368(f.score({work},m,e,&query)&&m.completed&&m.score==answer.total&&m.ua_score==answer.ua&&!query.current());}
struct annotation_value{rs_conditional_annotation_kind kind{};uint64_t value{},left{},right{};};
struct context_value{value_sequence<annotation_value> nodes{};uint64_t members{};};
struct partition_value{uint64_t members[2]{};value_sequence<context_value> side[2]{};};
struct port_value{uint64_t members{},parent_members{},current_cut{},current_preorder{},depth{};rs_conditional_port_role role{};value_sequence<partition_value> partitions{};};
struct language_value{value_sequence<port_value> ports{};};
inline bool same_annotation(const annotation_value& a,const annotation_value& b){if(a.kind!=b.kind)return false;return a.kind==rs_conditional_annotation_kind::binary?a.left==b.left&&a.right==b.right:a.value==b.value;}
namespace context_compare_detail {
inline bool members_at(const context_value& c,size_t node,uint8_t* seen,size_t& reached,uint64_t& result){
 if(node>=c.nodes.size()||seen[node])return false;
 seen[node]=1;++reached;const auto& n=c.nodes[node];
 if(n.kind==rs_conditional_annotation_kind::logical_leaf){if(n.value>=32)return false;result=uint64_t{1}<<n.value;return true;}
 if(n.kind==rs_conditional_annotation_kind::selected_reference){result=n.value;return result&&!(result>>32);}
 if(n.kind!=rs_conditional_annotation_kind::binary||n.left>=node||n.right>=node)return false;
 uint64_t left{},right{};
 if(!members_at(c,size_t(n.left),seen,reached,left)||!members_at(c,size_t(n.right),seen,reached,right)||(left&right))return false;
 result=left|right;return true;
}
inline bool equal_at(const context_value& a,size_t ai,const context_value& b,size_t bi){
 const auto& x=a.nodes[ai];const auto& y=b.nodes[bi];if(x.kind!=y.kind)return false;
 if(x.kind==rs_conditional_annotation_kind::binary)return equal_at(a,size_t(x.left),b,size_t(y.left))&&equal_at(a,size_t(x.right),b,size_t(y.right));
 return x.value==y.value;
}
}
inline bool valid_context(const context_value& c){
 // This original's exact member masks cover at most32 names. A complete
 // binary annotation tree therefore has at most63 nodes, including references.
 if(!c.members||(c.members>>32)||c.nodes.empty()||c.nodes.size()>2*population(c.members)-1)return false;
 uint8_t seen[old::max_nodes]{};size_t reached{};uint64_t actual{};
 return context_compare_detail::members_at(c,c.nodes.size()-1,seen,reached,actual)&&reached==c.nodes.size()&&actual==c.members;
}
inline bool same_context(const context_value& a,const context_value& b){
 if(a.members!=b.members||a.nodes.size()!=b.nodes.size()||!valid_context(a)||!valid_context(b))return false;
 return context_compare_detail::equal_at(a,a.nodes.size()-1,b,b.nodes.size()-1);
}
inline bool same_partition(const partition_value& a,const partition_value& b){for(unsigned side=0;side<2;++side){if(a.members[side]!=b.members[side]||a.side[side].size()!=b.side[side].size())return false;for(size_t c=0;c<a.side[side].size();++c)if(!same_context(a.side[side][c],b.side[side][c]))return false;}return true;}
inline bool same_port(const port_value& a,const port_value& b){if(a.members!=b.members||a.parent_members!=b.parent_members||a.role!=b.role||a.partitions.size()!=b.partitions.size())return false;for(size_t p=0;p<a.partitions.size();++p)if(!same_partition(a.partitions[p],b.partitions[p]))return false;return true;}
inline bool same_language(const language_value& a,const language_value& b){if(a.ports.size()!=b.ports.size())return false;for(size_t p=0;p<a.ports.size();++p)if(!same_port(a.ports[p],b.ports[p]))return false;return true;}
inline size_t port_at(const language_value& v,uint64_t set){for(size_t p=0;p<v.ports.size();++p)if(v.ports[p].members==set)return p;CHECK368(false);return 0;}
inline uint64_t annotation_members(const context_value& c,size_t node){CHECK368(node<c.nodes.size());const auto& n=c.nodes[node];if(n.kind==rs_conditional_annotation_kind::logical_leaf){CHECK368(n.value<32);return uint64_t{1}<<n.value;}if(n.kind==rs_conditional_annotation_kind::selected_reference)return n.value;CHECK368(n.kind==rs_conditional_annotation_kind::binary&&n.left<node&&n.right<node);const auto a=annotation_members(c,size_t(n.left)),b=annotation_members(c,size_t(n.right));CHECK368(!(a&b));return a|b;}
// Complete ordered value capture. Source ordinals/preorders are deliberately
// absent: local values own annotations and member identity, never donor maps.
template<class Language> inline language_value capture(const Language& owner,uint64_t count){
 language_value out{};
 for(uint64_t p=0;p<count;++p)out.ports.push_back(port_value{});
 error e{};
 for(uint64_t p=0;p<count;++p){
  rs_conditional_port_metrics m{};
  CHECK368(owner.inspect_port(p,m,e)&&m.ordinal==p);
  auto& dst=out.ports[size_t(p)];
  dst.current_cut=m.carrier_cut;dst.current_preorder=m.carrier_preorder;
  dst.depth=m.depth;dst.role=m.role;
  for(uint64_t n=0;n<m.leaves;++n){
   uint64_t leaf=none;
   CHECK368(owner.inspect_member(p,n,leaf,e)&&leaf<32&&!(dst.members&(uint64_t{1}<<leaf)));
   dst.members|=uint64_t{1}<<leaf;
  }
  CHECK368(population(dst.members)==m.leaves);
  for(uint64_t part=0;part<m.partitions;++part)dst.partitions.push_back(partition_value{});
 }
 for(uint64_t p=0;p<count;++p){
  rs_conditional_port_metrics m{};
  CHECK368(owner.inspect_port(p,m,e)&&(m.parent==none||m.parent<count));
  auto& dst=out.ports[size_t(p)];
  dst.parent_members=m.parent==none?none:out.ports[size_t(m.parent)].members;
  CHECK368(dst.parent_members==none||(dst.parent_members!=dst.members&&(dst.parent_members&dst.members)==dst.members));
  for(uint64_t part=0;part<m.partitions;++part){
   rs_conditional_partition_metrics pm{};
   CHECK368(owner.inspect_partition(p,part,pm,e)&&pm.ordinal==part);
   auto& dpart=dst.partitions[size_t(part)];
   for(unsigned side=0;side<2;++side){
    uint64_t exact_members{};
    for(uint64_t ordinal=0;ordinal<pm.slot_leaves[side];++ordinal){
     uint64_t leaf=none;
     CHECK368(owner.inspect_partition_member(p,part,side,ordinal,leaf,e)&&leaf<32&&!(exact_members&(uint64_t{1}<<leaf)));
     exact_members|=uint64_t{1}<<leaf;
    }
    CHECK368(pm.slot_contexts[side]&&pm.slot_contexts[side]<=64);
    for(uint64_t c=0;c<pm.slot_contexts[side];++c){
     rs_conditional_context_metrics cm{};
     CHECK368(owner.inspect_context(p,part,side,c,cm,e)&&cm.ordinal==c&&cm.nodes);
     context_value ctx{};uint64_t references{};
     for(uint64_t n=0;n<cm.nodes;++n){
      rs_conditional_annotation a{};
      CHECK368(owner.inspect_context_node(p,part,side,c,n,a,e));
      annotation_value value{a.kind,a.value,a.left,a.right};
      if(a.kind==rs_conditional_annotation_kind::selected_reference){
       CHECK368(a.value<count);
       value.value=out.ports[size_t(a.value)].members;++references;
      }
      ctx.nodes.push_back(value);
     }
     CHECK368(references==cm.child_references);
     ctx.members=annotation_members(ctx,ctx.nodes.size()-1);
     CHECK368(valid_context(ctx));
     CHECK368(ctx.members==exact_members&&population(ctx.members)==pm.slot_leaves[side]);
     if(c)CHECK368(ctx.members==dpart.members[side]);
     else dpart.members[side]=ctx.members;
     dpart.side[side].push_back(ctx);
    }
   }
   CHECK368(!(dpart.members[0]&dpart.members[1])&&(dpart.members[0]|dpart.members[1])==dst.members);
  }
 }
 return out;
}
inline language_value capture(const rs_conditional_chart_builder& v){rs_conditional_chart_metrics m{};error e{};CHECK368(v.inspect(m,e)&&m.owner.ready);return capture(v,m.owner.ports);}
template<class Language> inline void check_current_geometry(const Language& language,const rs_fold& carrier,uint64_t count){const auto value=capture(language,count);for(const auto& p:value.ports){const auto current=cut(carrier,p.members);CHECK368(p.current_cut==current&&p.current_preorder==preorder(carrier,current));const auto expected_depth=p.parent_members==none?1:value.ports[port_at(value,p.parent_members)].depth+1;CHECK368(p.depth==expected_depth);}}
inline uint64_t annotate(context_value& out,const tree& t,int node,unsigned parent){
 const auto set=members(t,node);for(unsigned p=0;p<7;++p)if(plan_parents[p]==plan_members[parent]&&set==plan_members[p]){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::selected_reference,set,0,0});return at;}
 const auto& n=t.nodes[unsigned(node)];if(n.leaf>=0){const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::logical_leaf,uint64_t(n.leaf),0,0});return at;}
 const auto a=annotate(out,t,n.left,parent),b=annotate(out,t,n.right,parent);const auto at=out.nodes.size();out.nodes.push_back({rs_conditional_annotation_kind::binary,0,a,b});return at;
}
// Independent first-contributor catalog, built from literal child/member
// geometry. Missing optional cuts are absent in that source; no BANK-primary
// raw alternative is invented outside this seven-port PLAN.
inline void append_literal(language_value& out,const tree& t){for(size_t p=0;p<out.ports.size();++p){auto& dst=out.ports[p];const int root=find(t,dst.members);if(root<0)continue;const auto& n=t.nodes[unsigned(root)];CHECK368(n.leaf<0);const int child[]{n.left,n.right};partition_value part{};for(unsigned side=0;side<2;++side){part.members[side]=members(t,child[side]);context_value c{};annotate(c,t,child[side],unsigned(p));c.members=part.members[side];CHECK368(annotation_members(c,c.nodes.size()-1)==c.members);part.side[side].push_back(c);}size_t at{};for(;at<dst.partitions.size();++at)if(dst.partitions[at].members[0]==part.members[0]&&dst.partitions[at].members[1]==part.members[1])break;if(at==dst.partitions.size())dst.partitions.push_back(part);else for(unsigned side=0;side<2;++side){auto& options=dst.partitions[at].side[side];bool present{};for(const auto& c:options)present=present||same_context(c,part.side[side][0]);if(!present)options.push_back(part.side[side][0]);}}}
inline language_value literal_language(unsigned donors=3){CHECK368(donors<=3);language_value out{};for(unsigned p=0;p<7;++p){port_value port{};port.members=plan_members[p];port.parent_members=plan_parents[p];port.role=role(p);out.ports.push_back(port);}for(unsigned source=0;source<=donors;++source)append_literal(out,make_tree(source));return out;}
struct word{value_sequence<rs_conditional_chart_choice> rows{};};
inline void references(const context_value& c,size_t node,value_sequence<uint64_t>& out){const auto& n=c.nodes[node];if(n.kind==rs_conditional_annotation_kind::selected_reference){out.push_back(n.value);return;}if(n.kind==rs_conditional_annotation_kind::binary){references(c,size_t(n.left),out);references(c,size_t(n.right),out);}}
inline value_sequence<word> port_words(const language_value& v,size_t p){value_sequence<word> all{};const auto& port=v.ports[p];for(size_t partition=0;partition<port.partitions.size();++partition){const auto& part=port.partitions[partition];for(size_t left=0;left<part.side[0].size();++left)for(size_t right=0;right<part.side[1].size();++right){value_sequence<word> partial{};partial.push_back(word{});partial[0].rows.push_back({p,partition,left,right});value_sequence<uint64_t> children{};references(part.side[0][left],part.side[0][left].nodes.size()-1,children);references(part.side[1][right],part.side[1][right].nodes.size()-1,children);for(const auto child:children){const auto tail=port_words(v,port_at(v,child));value_sequence<word> next{};for(const auto& a:partial)for(const auto& b:tail){word w=a;for(const auto& row:b.rows)w.rows.push_back(row);next.push_back(w);CHECK368(next.size()<=4096);}partial=next;}for(const auto& w:partial)all.push_back(w);CHECK368(all.size()<=4096);}}return all;}
inline value_sequence<word> words(const language_value& v){value_sequence<word> all{};all.push_back(word{});for(size_t p=0;p<v.ports.size();++p)if(v.ports[p].parent_members==none){const auto tails=port_words(v,p);value_sequence<word> next{};for(const auto& a:all)for(const auto& b:tails){word w=a;for(const auto& row:b.rows)w.rows.push_back(row);next.push_back(w);CHECK368(next.size()<=4096);}all=next;}return all;}
inline const rs_conditional_chart_choice& choice(const word& w,size_t p){for(const auto& c:w.rows)if(c.port==p)return c;CHECK368(false);return w.rows[0];}
inline int emit_port(tree&,const language_value&,size_t,const word&);
inline int emit_annotation(tree& out,const language_value& v,const context_value& c,size_t node,const word& w){const auto& n=c.nodes[node];if(n.kind==rs_conditional_annotation_kind::logical_leaf)return int(n.value);if(n.kind==rs_conditional_annotation_kind::selected_reference)return emit_port(out,v,port_at(v,n.value),w);const auto a=emit_annotation(out,v,c,size_t(n.left),w),b=emit_annotation(out,v,c,size_t(n.right),w);return old::join(out,a,b);}
inline int emit_port(tree& out,const language_value& v,size_t p,const word& w){const auto& ch=choice(w,p);const auto& part=v.ports[p].partitions[size_t(ch.partition)];const auto& a=part.side[0][size_t(ch.left)];const auto& b=part.side[1][size_t(ch.right)];return old::join(out,emit_annotation(out,v,a,a.nodes.size()-1,w),emit_annotation(out,v,b,b.nodes.size()-1,w));}
inline tree emit(const language_value& v,const tree& carrier,const word& w){tree out{};out.count=out.leaves=carrier.leaves;for(unsigned l=0;l<out.leaves;++l)out.nodes[l].leaf=int(l);auto copy=[&](auto&& self,int id)->int{const auto set=members(carrier,id);for(size_t p=0;p<v.ports.size();++p)if(v.ports[p].parent_members==none&&v.ports[p].members==set)return emit_port(out,v,p,w);const auto& n=carrier.nodes[unsigned(id)];if(n.leaf>=0)return n.leaf;return old::join(out,self(self,n.left),self(self,n.right));};out.root=copy(copy,carrier.root);out.part=find(out,0xffff);out.anchor=out.part;CHECK368(out.count==2*out.leaves-1&&members(out,out.root)==range(0,out.leaves));return out;}
inline void survivor_plan(const language_value& initial,const language_value& current){size_t next{};for(const auto& now:current.ports){while(next<initial.ports.size()&&initial.ports[next].members!=now.members){CHECK368(initial.ports[next].role==rs_conditional_port_role::optional);++next;}CHECK368(next<initial.ports.size()&&initial.ports[next].role==now.role);++next;}while(next<initial.ports.size()){CHECK368(initial.ports[next].role==rs_conditional_port_role::optional);++next;}}
}
