#pragma once
// Source-OFF Original public selector/identity transport. This header performs
// no scientific scoring and never interprets an ordinary dense ID as an RS
// logical rank or fixed-form ID. All WORK below is external observation work.
#include <ogi_phylo/rs_local_contributors.hpp>
#include <ogi_phylo/input.hpp>
#include <string.h>

namespace app385_measure_selection {
using namespace ogi_phylo;
inline constexpr uint64_t no_id=__UINT64_MAX__;
struct members {
 memory_budget* provider{};
 buffer<uint64_t> ranks;
 explicit members(memory_budget& memory) noexcept:provider{&memory},ranks{memory}{}
 members(const members&)=delete;members& operator=(const members&)=delete;
};
// Explicit caller-declared protection sets. offsets has cuts.size()+1 cells;
// ranks[offsets[i]..offsets[i+1]) is one sorted, unique original-rank set.
// cuts are source-carrier form IDs for fresh initialization/diagnostics only:
// they are historical after adoption and never current binding authority.
struct protections {
 memory_budget* provider{};
 buffer<uint64_t> cuts,offsets,ranks;
 explicit protections(memory_budget& memory) noexcept:provider{&memory},cuts{memory},offsets{memory},ranks{memory}{}
 protections(const protections&)=delete;protections& operator=(const protections&)=delete;
};
struct report {
 bool complete{};
 uint64_t work_limit{},work{},names_bytes{},selected_leaves{},carrier_cut{no_id};
};
struct identity_result {
 memory_budget* provider{};
 buffer<uint64_t> full,outside;
 explicit identity_result(memory_budget& memory) noexcept:provider{&memory},full{memory},outside{memory}{}
 identity_result(const identity_result&)=delete;identity_result& operator=(const identity_result&)=delete;
};

namespace detail {
struct meter {
 report& observed;error& problem;
 bool tick(uint64_t amount=1) noexcept {
  if(observed.work>observed.work_limit||amount>observed.work_limit-observed.work)
   return fail(problem,errc::resource_limit,observed.work,"explicit selection/identity WORK exhausted");
  observed.work+=amount;return true;
 }
};
inline bool malformed(error& e,const char* message) noexcept {return fail(e,errc::malformed,0,message);}
inline bool unsupported(error& e,const char* message) noexcept {return fail(e,errc::unsupported,0,message);}
inline bool start(uint64_t cap,report& out,error& e) noexcept {
 out={};out.work_limit=cap;e={};
 return cap||unsupported(e,"positive external selection/identity WORK is required");
}
template<class T> bool resize(buffer<T>& out,uint64_t count,meter& paid) noexcept {
 uint64_t bytes{};
 if(!checked_mul(count,sizeof(T),bytes)||bytes>__SIZE_MAX__)
  return fail(paid.problem,errc::overflow,count,"selection/identity extent overflow");
 if(!paid.tick(count))return false;
 return out.resize(size_t(count),paid.problem);
}
inline bool equal(byte_view a,byte_view b,meter& paid,bool& same) noexcept {
 same=false;if(!paid.tick())return false;
 if(a.size!=b.size)return true;
 if((a.size&&!a.data)||(b.size&&!b.data))return malformed(paid.problem,"missing full-name bytes");
 for(size_t n=0;n<a.size;++n){if(!paid.tick())return false;if(a.data[n]!=b.data[n])return true;}
 same=true;return true;
}
inline bool rank_for_name(const rs_fold& carrier,byte_view name,uint64_t& rank,meter& paid) noexcept {
 if(!name.size)return malformed(paid.problem,"full selector names must be nonempty");
 rank=no_id;
 for(uint64_t n=0;n<carrier.observations().leaf_count();++n){
  bool same{};if(!equal(name,carrier.observations().name(n),paid,same))return false;
  if(same){if(rank!=no_id)return malformed(paid.problem,"full name is not unique in original logical ranks");rank=n;}
 }
 return rank!=no_id||malformed(paid.problem,"selector full name is absent from original logical ranks");
}
inline bool sort_unique(buffer<uint64_t>& ranks,meter& paid) noexcept {
 for(size_t n=1;n<ranks.size();++n){const auto held=ranks[n];size_t at=n;
  while(at){if(!paid.tick())return false;if(ranks[at-1]<held)break;
   if(ranks[at-1]==held)return malformed(paid.problem,"selector contains a duplicate logical leaf");
   ranks[at]=ranks[at-1];--at;}ranks[at]=held;}
 return true;
}
inline bool sorted(const members& set,meter& paid) noexcept {
 if(set.ranks.size()<2)return unsupported(paid.problem,"each selected part needs at least two logical leaves");
 for(size_t n=1;n<set.ranks.size();++n){if(!paid.tick())return false;
  if(set.ranks[n]<=set.ranks[n-1])return malformed(paid.problem,"member key must be sorted and unique");}
 return true;
}
inline bool locate(const buffer<uint64_t>& ranks,uint64_t rank,size_t& at,meter& paid) noexcept {
 size_t lo{},hi=ranks.size();
 while(lo<hi){if(!paid.tick())return false;const auto mid=lo+(hi-lo)/2;
  if(ranks[mid]<rank)lo=mid+1;else hi=mid;}
 at=lo;return true;
}
struct fixed_node {uint64_t rank{no_id},left{no_id},right{no_id};};
struct fixed_tree {
 memory_budget& memory;
 buffer<fixed_node> nodes;
 buffer<uint64_t> incoming,order,minima,cardinality,selected,stack;
 buffer<uint8_t> marks,leaves_seen;
 uint64_t root{},leaves{},count{};
 explicit fixed_tree(memory_budget& provider) noexcept:memory{provider},nodes{provider},incoming{provider},
  order{provider},minima{provider},cardinality{provider},selected{provider},stack{provider},
  marks{provider},leaves_seen{provider}{}
};
inline bool fixed(const rs_fold& fold,fixed_tree& out,meter& paid) noexcept {
 if(!fold.usable())return unsupported(paid.problem,"usable fixed original fold required");
 out.leaves=fold.observations().leaf_count();out.count=fold.node_count();out.root=fold.root();
 uint64_t twice{},stack_count{};
 if(!out.leaves||!checked_mul(out.leaves,2,twice)||out.count!=twice-1||
    out.root>=out.count||!checked_mul(out.count,2,stack_count))
  return unsupported(paid.problem,"fixed binary noncondensed fold geometry required");
 if(!resize(out.nodes,out.count,paid)||!resize(out.incoming,out.count,paid)||
    !resize(out.order,out.count,paid)||!resize(out.minima,out.count,paid)||
    !resize(out.cardinality,out.count,paid)||!resize(out.selected,out.count,paid)||
    !resize(out.stack,stack_count,paid)||!resize(out.marks,out.count,paid)||
    !resize(out.leaves_seen,out.leaves,paid))return false;
 for(uint64_t n=0;n<out.count;++n){
  if(!paid.tick())return false;const auto* source=fold.node(n);if(!source)return malformed(paid.problem,"fixed node is unavailable");
  auto& node=out.nodes[size_t(n)];node={no_id,no_id,no_id};
  if(source->logical_leaf!=no_id){
   if(source->logical_leaf>=out.leaves||source->partition_count||out.leaves_seen[size_t(source->logical_leaf)])
    return malformed(paid.problem,"fixed fold has duplicate/invalid logical leaves");
   node.rank=source->logical_leaf;out.leaves_seen[size_t(node.rank)]=1;
  }else{
   if(source->partition_count!=1)return unsupported(paid.problem,"fixed fold contains a root/descendant choice");
   if(!paid.tick())return false;const auto* partition=fold.partition(source->partitions_begin);
   if(!partition||partition->slot_count!=2)return unsupported(paid.problem,"fixed fold has a nonbinary partition");
   uint64_t child[2]{};
   for(unsigned side=0;side<2;++side){
    if(!paid.tick())return false;const auto* slot=fold.slot(partition->slots_begin+side);
    if(!slot||slot->alternative_count!=1)return unsupported(paid.problem,"fixed fold has a nonfixed slot");
    if(!paid.tick())return false;child[side]=fold.alternative(slot->alternatives_begin);
    if(child[side]>=out.count)return malformed(paid.problem,"fixed child index is out of bounds");
   }
   if(child[0]==child[1])return malformed(paid.problem,"fixed children alias");
   node.left=child[0];node.right=child[1];
   if(++out.incoming[size_t(node.left)]!=1||++out.incoming[size_t(node.right)]!=1)
    return unsupported(paid.problem,"fixed fold is a shared DAG rather than a hard tree");
  }
 }
 for(uint64_t n=0;n<out.leaves;++n){if(!paid.tick())return false;
  if(!out.leaves_seen[size_t(n)])return malformed(paid.problem,"fixed fold omits a logical leaf");}
 for(uint64_t n=0;n<out.count;++n){if(!paid.tick())return false;
  if(out.incoming[size_t(n)]!=(n==out.root?0:1))return malformed(paid.problem,"fixed tree has multiple roots or unreachable forms");}
 uint64_t pending{},visited{};out.stack[size_t(pending++)]=out.root*2;
 while(pending){
  if(!paid.tick())return false;const auto frame=out.stack[size_t(--pending)],n=frame/2;const auto& node=out.nodes[size_t(n)];
  if(!(frame&1)){
   if(out.marks[size_t(n)])return malformed(paid.problem,"fixed tree has a cycle or repeated form");
   out.marks[size_t(n)]=1;out.stack[size_t(pending++)]=n*2+1;
   if(node.rank==no_id){
    if(pending+2>stack_count)return malformed(paid.problem,"fixed traversal exceeds geometry");
    out.stack[size_t(pending++)]=node.right*2;out.stack[size_t(pending++)]=node.left*2;
   }
  }else{
   out.marks[size_t(n)]=2;out.order[size_t(visited++)]=n;
   if(node.rank!=no_id){out.minima[size_t(n)]=node.rank;out.cardinality[size_t(n)]=1;}
   else{
    const auto a=out.minima[size_t(node.left)],b=out.minima[size_t(node.right)];
    out.minima[size_t(n)]=a<b?a:b;
    if(!checked_add(out.cardinality[size_t(node.left)],out.cardinality[size_t(node.right)],out.cardinality[size_t(n)]))
     return fail(paid.problem,errc::overflow,n,"fixed descendant count overflow");
   }
  }
 }
 return visited==out.count||malformed(paid.problem,"fixed tree has unreachable cyclic forms");
}
inline bool clade(fixed_tree& tree,const buffer<uint64_t>& wanted,uint64_t& cut,meter& paid) noexcept {
 if(wanted.size()<2||wanted.size()>=tree.leaves)return unsupported(paid.problem,"complete proper part of at least two leaves required");
 for(size_t n=0;n<wanted.size();++n){if(!paid.tick())return false;
  if(wanted[n]>=tree.leaves||(n&&wanted[n]<=wanted[n-1]))return malformed(paid.problem,"invalid sorted original member key");}
 cut=no_id;
 for(uint64_t at=0;at<tree.count;++at){
  if(!paid.tick())return false;const auto n=tree.order[size_t(at)];const auto& node=tree.nodes[size_t(n)];
  if(node.rank!=no_id){size_t position{};if(!locate(wanted,node.rank,position,paid))return false;
   tree.selected[size_t(n)]=position<wanted.size()&&wanted[position]==node.rank?1:0;
  }else if(!checked_add(tree.selected[size_t(node.left)],tree.selected[size_t(node.right)],tree.selected[size_t(n)]))
   return fail(paid.problem,errc::overflow,n,"selected descendant count overflow");
  if(tree.cardinality[size_t(n)]==wanted.size()&&tree.selected[size_t(n)]==wanted.size()){
   if(cut!=no_id)return malformed(paid.problem,"member key binds more than one complete fixed clade");cut=n;
  }
 }
 return cut!=no_id||unsupported(paid.problem,"selected named ranks are not one complete current fixed clade");
}
inline bool graph_name(const graph& source,const ogi_phylo::node& node,text_ref& name,meter& paid) noexcept {
 if(node.sample_count!=1||node.samples_begin>=source.plan.samples)
  return unsupported(paid.problem,"ordinary selector leaf is condensed or has no single full sample");
 const auto ref=source.samples[node.samples_begin];
 if(!ref.size||ref.offset>source.plan.strings||ref.size>source.plan.strings-ref.offset)
  return malformed(paid.problem,"ordinary full sample bytes are out of bounds");
 name=ref;
 if(node.compat_sample_present){
  const auto compat=node.compat_sample;
  if(compat.offset>source.plan.strings||compat.size>source.plan.strings-compat.offset)
   return malformed(paid.problem,"ordinary compatibility sample is out of bounds");
  if(compat.size!=ref.size)return malformed(paid.problem,"retained and compatibility full sample names disagree");
  for(uint64_t n=0;n<ref.size;++n){if(!paid.tick())return false;
   if(source.strings[ref.offset+n]!=source.strings[compat.offset+n])
    return malformed(paid.problem,"retained and compatibility full sample names disagree");}
 }
 return true;
}
inline bool rank_for_graph_name(const graph& source,text_ref name,const rs_fold& carrier,
                                uint64_t& rank,meter& paid) noexcept {
 rank=no_id;
 for(uint64_t n=0;n<carrier.observations().leaf_count();++n){
  if(!paid.tick())return false;const auto candidate=carrier.observations().name(n);
  if(candidate.size!=name.size)continue;
  if(candidate.size&&!candidate.data)return malformed(paid.problem,"missing original full-name bytes");
  bool same=true;
  for(uint64_t j=0;j<name.size;++j){if(!paid.tick())return false;
   if(source.strings[name.offset+j]!=candidate.data[j]){same=false;break;}}
  if(same){if(rank!=no_id)return malformed(paid.problem,"full name is not unique in original logical ranks");rank=n;}
 }
 return rank!=no_id||malformed(paid.problem,"ordinary full name is absent from original logical ranks");
}
inline bool decimal(const char* text,uint64_t& value,meter& paid) noexcept {
 value=0;if(!*text)return malformed(paid.problem,"node selector needs a decimal dense ordinary ID");
 for(const char* p=text;*p;++p){
  if(!paid.tick())return false;if(*p<'0'||*p>'9')return malformed(paid.problem,"node selector is not decimal");
  const auto digit=uint64_t(*p-'0');
  if(value>(no_id-digit)/10)return fail(paid.problem,errc::overflow,0,"ordinary dense node ID overflows uint64");
  value=value*10+digit;
 }
 return true;
}
inline bool graph_members(const graph& source,const rs_fold& carrier,uint64_t root,
                          memory_budget& scratch,buffer<uint64_t>& ranks,meter& paid) noexcept {
 if(!source.finalized||source.plan.nodes!=source.nodes.size()||source.plan.edges!=source.edges.size()||
    source.plan.edges!=source.outgoing.size()||source.plan.samples!=source.samples.size()||
    source.plan.strings!=source.strings.size()||
    source.root>=source.plan.nodes||root>=source.plan.nodes||
    source.nodes[source.root].kind!=node_kind::ua||source.nodes[root].kind==node_kind::ua)
  return unsupported(paid.problem,"node selector requires a finalized ordinary dense non-UA node");
 buffer<uint8_t> marks{scratch};buffer<uint64_t> stack{scratch};
 if(!resize(marks,source.plan.nodes,paid)||!resize(stack,source.plan.nodes,paid))return false;
 uint64_t pending{},visited{};stack[size_t(pending++)]=root;
 while(pending){
  if(!paid.tick())return false;const auto id=stack[size_t(--pending)];
  if(id>=source.plan.nodes||marks[size_t(id)])return unsupported(paid.problem,"ordinary selected descendants form a cycle/shared DAG");
  marks[size_t(id)]=1;++visited;const auto& node=source.nodes[id];
  if(node.incoming_count!=1)return unsupported(paid.problem,"ordinary selected node has non-tree ancestry");
  if(node.kind==node_kind::leaf){
   if(node.outgoing_count)return malformed(paid.problem,"ordinary terminal has outgoing edges");
   text_ref name{};if(!graph_name(source,node,name,paid))return false;
   uint64_t rank{};if(!rank_for_graph_name(source,name,carrier,rank,paid))return false;
   if(!paid.tick()||!ranks.push(rank,paid.problem))return false;
   if(!checked_add(paid.observed.names_bytes,name.size,paid.observed.names_bytes))
    return fail(paid.problem,errc::overflow,id,"selected name-byte count overflow");
  }else{
   if(node.kind!=node_kind::inner||node.outgoing_count!=2||node.sample_count||
      node.outgoing_begin>source.plan.edges||node.outgoing_count>source.plan.edges-node.outgoing_begin)
    return unsupported(paid.problem,"ordinary selected descendants are not fixed binary uncondensed nodes");
   if(pending+2>source.plan.nodes)return malformed(paid.problem,"ordinary selected traversal exceeds geometry");
   for(unsigned side=0;side<2;++side){
    if(!paid.tick())return false;const auto edge_id=source.outgoing[node.outgoing_begin+side];
    if(edge_id>=source.plan.edges)return malformed(paid.problem,"ordinary outgoing edge is out of bounds");
    const auto& edge=source.edges[edge_id];
    if(edge.parent!=id||edge.child>=source.plan.nodes)
     return malformed(paid.problem,"ordinary adjacency does not match its dense node");
    stack[size_t(pending++)]=edge.child;
   }
  }
 }
 uint64_t twice{};if(!checked_mul(ranks.size(),2,twice)||!twice||visited!=twice-1)
  return unsupported(paid.problem,"ordinary selected descendants are not one complete hard binary subtree");
 return true;
}
inline bool name_file(const rs_fold& carrier,const char* path,uint64_t max_bytes,
                      memory_budget& input,buffer<uint64_t>& ranks,meter& paid) noexcept {
 if(!*path||!max_bytes||max_bytes>__SIZE_MAX__)return unsupported(paid.problem,"names selector needs a path and finite positive input-byte bound");
 input_limits cap{};cap.max_input_bytes=max_bytes;cap.max_spool_bytes=max_bytes;
 cap.buffer_bytes=size_t(max_bytes<65536?max_bytes:65536);
 input_source source{};if(!paid.tick()||!source.open(path,cap,input,paid.problem))return false;
 const auto text=source.view();paid.observed.names_bytes=text.size;
 if(!text.size||!text.data||text.size>max_bytes)return malformed(paid.problem,"name list is empty or exceeds explicit input bound");
 if(text.size==__SIZE_MAX__)return fail(paid.problem,errc::overflow,0,"name list exceeds safe line-index range");
 size_t start{};
 for(size_t end=0;end<=text.size;++end){
  if(!paid.tick())return false;
  if(end<text.size&&text.data[end]==0)return malformed(paid.problem,"name list contains an embedded NUL");
  if(end<text.size&&text.data[end]!='\n')continue;
  if(end==start){
   if(end==text.size&&start==text.size)break; // one final newline is accepted
   return malformed(paid.problem,"name list contains an empty full name");
  }
  uint64_t rank{};const byte_view name{text.data+start,end-start,start};
  if(!rank_for_name(carrier,name,rank,paid)||!paid.tick()||!ranks.push(rank,paid.problem))return false;
  if(ranks.size()>carrier.observations().leaf_count())return malformed(paid.problem,"name list exceeds original logical leaf universe");
  start=end+1;
 }
 return true;
}
} // namespace detail

// node:DECIMAL is an ordinary graph DENSE node ID. names:PATH is a byte-exact
// LF-delimited full-name list (optional final LF, no empty lines/NUL, no CR
// trimming). Only runtime callers open the explicit future path.
inline bool select(const graph& ordinary,const rs_fold& carrier,const char* selector,
                    uint64_t work_limit,uint64_t max_names_bytes,memory_budget& scratch,
                    memory_budget& input,members& out,report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(!selector||!carrier.usable())return detail::unsupported(e,"selector and usable original fixed carrier are required");
 buffer<uint64_t> chosen{*out.provider};
 if(!::strncmp(selector,"node:",5)){
  uint64_t id{};if(!detail::decimal(selector+5,id,paid)||
     !detail::graph_members(ordinary,carrier,id,scratch,chosen,paid))return false;
 }else if(!::strncmp(selector,"names:",6)){
  if(!detail::name_file(carrier,selector+6,max_names_bytes,input,chosen,paid))return false;
 }else return detail::malformed(e,"selector must be node:DECIMAL or names:PATH");
 if(!detail::sort_unique(chosen,paid))return false;
 detail::fixed_tree tree{scratch};uint64_t cut{};
 if(!detail::fixed(carrier,tree,paid)||!detail::clade(tree,chosen,cut,paid))return false;
 out.ranks=static_cast<buffer<uint64_t>&&>(chosen);
 observed.selected_leaves=out.ranks.size();observed.carrier_cut=cut;observed.complete=true;return true;
}

// Set-only validation. Proper/current complete-clade binding is additionally
// checked by select() and identity() against their explicit fixed carrier.
inline bool validate_pair(const members (&parts)[2],report& observed,error& e) noexcept {
 const auto cap=observed.work_limit;if(!detail::start(cap,observed,e))return false;
 detail::meter paid{observed,e};
 if(!detail::sorted(parts[0],paid)||!detail::sorted(parts[1],paid))return false;
 size_t a{},b{};while(a<parts[0].ranks.size()&&b<parts[1].ranks.size()){
  if(!paid.tick())return false;const auto x=parts[0].ranks[a],y=parts[1].ranks[b];
  if(x==y)return detail::unsupported(e,"selected complete parts must be disjoint");
  if(x<y)++a;else ++b;
 }
 if(!checked_add(parts[0].ranks.size(),parts[1].ranks.size(),observed.selected_leaves))
  return fail(e,errc::overflow,0,"selected member count overflow");
 observed.complete=true;return true;
}

inline bool find_owned_port(const rs_local_domain& owner,const members& selected,uint64_t work_limit,
                            uint64_t& ordinal,report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(!detail::sorted(selected,paid))return false;
 const auto* chart=owner.language_view(e);if(!chart)return false;
 rs_conditional_chart_metrics aggregate{};if(!paid.tick()||!chart->inspect(aggregate,e))return false;
 if(!aggregate.owner.ready||aggregate.owner.ports!=2||aggregate.mandatory_ports!=2||aggregate.optional_ports)
  return detail::unsupported(e,"owned language must contain exactly two mandatory PLAN ports");
 buffer<uint8_t> seen{*selected.provider};if(!detail::resize(seen,selected.ranks.size(),paid))return false;
 uint64_t found=no_id,found_cut=no_id;
 for(uint64_t port=0;port<2;++port){
  rs_conditional_port_metrics m{};if(!paid.tick()||!chart->inspect_port(port,m,e))return false;
  if(m.role!=rs_conditional_port_role::mandatory||m.parent!=no_id)
   return detail::unsupported(e,"owned PLAN ports are not disjoint mandatory roots");
  if(m.leaves!=selected.ranks.size())continue;
  for(size_t n=0;n<seen.size();++n){if(!paid.tick())return false;seen[n]=0;}
  bool match=true;
  for(uint64_t n=0;n<m.leaves;++n){
   uint64_t rank{};if(!paid.tick()||!chart->inspect_member(port,n,rank,e))return false;
   size_t at{};if(!detail::locate(selected.ranks,rank,at,paid))return false;
   if(at==selected.ranks.size()||selected.ranks[at]!=rank||seen[at])match=false;
   else seen[at]=1;
  }
  if(match){if(found!=no_id)return detail::malformed(e,"member key binds more than one owned PLAN port");found=port;found_cut=m.carrier_cut;}
 }
 if(found==no_id)return detail::unsupported(e,"complete member key is absent from owned PLAN");
 ordinal=found;observed.carrier_cut=found_cut;observed.selected_leaves=selected.ranks.size();observed.complete=true;return true;
}

// Prefix key tokens are (0,logical-rank) for a leaf and (1,0) for a binary.
// The outside key replaces selected complete parts by (2,0)/(3,0), preserving
// their exact seams. Child commutation is canonicalized by minimum original
// logical rank, including each placeholder's complete member set.
inline bool identity(const rs_fold& carrier,const members (&parts)[2],uint64_t work_limit,
                      identity_result& out,report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(!detail::sorted(parts[0],paid)||!detail::sorted(parts[1],paid))return false;
 size_t a{},b{};while(a<parts[0].ranks.size()&&b<parts[1].ranks.size()){
  if(!paid.tick())return false;const auto x=parts[0].ranks[a],y=parts[1].ranks[b];
  if(x==y)return detail::unsupported(e,"identity parts overlap");if(x<y)++a;else ++b;
 }
 detail::fixed_tree tree{*out.provider};uint64_t cut[2]{};
 if(!detail::fixed(carrier,tree,paid)||!detail::clade(tree,parts[0].ranks,cut[0],paid)||
    !detail::clade(tree,parts[1].ranks,cut[1],paid))return false;
 uint64_t full_words{},removed_a{},removed_b{},outside_nodes{},outside_words{};
 if(!checked_mul(tree.count,2,full_words)||!checked_mul(parts[0].ranks.size(),2,removed_a)||
    !checked_mul(parts[1].ranks.size(),2,removed_b)||!removed_a||!removed_b)
  return fail(e,errc::overflow,0,"identity key extent overflow");
 --removed_a;--removed_b;
 if(removed_a>tree.count||removed_b>tree.count-removed_a||
    !checked_add(tree.count-removed_a-removed_b,2,outside_nodes)||!checked_mul(outside_nodes,2,outside_words))
  return fail(e,errc::overflow,0,"outside collapsed key extent overflow");
 buffer<uint64_t> full{*out.provider},outside{*out.provider};
 if(!detail::resize(full,full_words,paid)||!detail::resize(outside,outside_words,paid))return false;
 for(unsigned pass=0;pass<2;++pass){
  uint64_t pending{},written{};tree.stack[size_t(pending++)]=tree.root;
  auto& words=pass?outside:full;
  while(pending){
   if(!paid.tick(2))return false;const auto id=tree.stack[size_t(--pending)];const auto& node=tree.nodes[size_t(id)];
   if(pass&&(id==cut[0]||id==cut[1])){words[size_t(written++)]=id==cut[0]?2:3;words[size_t(written++)]=0;continue;}
   words[size_t(written++)]=node.rank==no_id?1:0;words[size_t(written++)]=node.rank==no_id?0:node.rank;
   if(node.rank==no_id){const bool swap=tree.minima[size_t(node.right)]<tree.minima[size_t(node.left)];
    tree.stack[size_t(pending++)]=swap?node.left:node.right;tree.stack[size_t(pending++)]=swap?node.right:node.left;}
  }
  if(written!=words.size())return detail::malformed(e,"identity key did not match exact binary geometry");
 }
 out.full=static_cast<buffer<uint64_t>&&>(full);out.outside=static_cast<buffer<uint64_t>&&>(outside);
 if(!checked_add(parts[0].ranks.size(),parts[1].ranks.size(),observed.selected_leaves))
  return fail(e,errc::overflow,0,"identity selected-member count overflow");
 observed.complete=true;return true;
}

// Independently bind an explicit ordinary whole to original logical ranks by
// exact full names. No export-builder/native-ID ordering is an identity key.
// The fresh caller buffer temporarily holds iterative workspace; success
// shrinks its logical size to the exact key (capacity remains caller-owned),
// and failure leaves it logically empty. This does not verify leaf observations
// or reference states; the separate transport verifier still owns those checks.
inline bool ordinary_identity(const graph& source,const rs_fold& binding,uint64_t work_limit,
                               buffer<uint64_t>& full,report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(full.size())return detail::unsupported(e,"ordinary identity needs a fresh empty caller buffer");
 struct output_guard {
  buffer<uint64_t>& value;bool accepted{};
  ~output_guard(){if(!accepted){error ignored{};value.resize(0,ignored);}}
 } guard{full};
 const uint64_t leaves=binding.observations().leaf_count();
 uint64_t expected_nodes{},key_words{},workspace{},extent{},stack_count{};
 if(!binding.usable()||!leaves||!checked_mul(leaves,2,expected_nodes)||
    !source.finalized||source.plan.nodes!=expected_nodes||source.plan.edges!=expected_nodes-1||
    source.nodes.size()!=source.plan.nodes||source.edges.size()!=source.plan.edges||
    source.outgoing.size()!=source.plan.edges||source.samples.size()!=source.plan.samples||
    source.strings.size()!=source.plan.strings||source.root>=source.plan.nodes)
  return detail::unsupported(e,"ordinary whole is not the complete finalized original binary leaf universe");
 const uint64_t nodes=source.plan.nodes,edges=source.plan.edges,ua=source.root;
 const auto& reference=source.nodes[ua];
 if(reference.kind!=node_kind::ua||reference.incoming_count||reference.outgoing_count!=1||
    reference.sample_count||reference.outgoing_begin>=edges)
  return detail::unsupported(e,"ordinary whole needs one unsampled UA with one attachment child");
 if(!checked_mul(nodes-1,2,key_words)||!checked_mul(nodes,7,workspace)||
    !checked_add(key_words,workspace,extent)||!checked_add(extent,leaves,extent)||
    !checked_mul(nodes,2,stack_count))
  return fail(e,errc::overflow,0,"ordinary identity workspace extent overflow");
 if(!detail::resize(full,extent,paid))return false;
 const uint64_t left_at=key_words,right_at=left_at+nodes,rank_at=right_at+nodes;
 const uint64_t minimum_at=rank_at+nodes,mark_at=minimum_at+nodes,stack_at=mark_at+nodes;
 const uint64_t seen_at=stack_at+stack_count;
 full[size_t(mark_at+ua)]=2;
 const uint64_t root_edge_id=source.outgoing[reference.outgoing_begin];
 if(root_edge_id>=edges)return detail::malformed(e,"ordinary UA edge is out of bounds");
 const auto& attachment=source.edges[root_edge_id];
 if(attachment.parent!=ua||attachment.child>=nodes||attachment.child==ua)
  return detail::malformed(e,"ordinary UA adjacency is invalid");
 const uint64_t root=attachment.child;
 uint64_t pending{},visited{},leaf_count{};
 full[size_t(stack_at+pending++)]=root*2;
 while(pending){
  if(!paid.tick())return false;const uint64_t frame=full[size_t(stack_at+--pending)],id=frame/2;
  if(id>=nodes)return detail::malformed(e,"ordinary traversal node is out of bounds");
  if(!(frame&1)){
   if(full[size_t(mark_at+id)])return detail::unsupported(e,"ordinary whole has a cycle/shared node");
   full[size_t(mark_at+id)]=1;full[size_t(rank_at+id)]=no_id;
   const auto& node=source.nodes[id];
   if(node.incoming_count!=1)return detail::unsupported(e,"ordinary non-UA node has non-tree ancestry");
   if(pending+3>stack_count)return detail::malformed(e,"ordinary traversal exceeds planned geometry");
   full[size_t(stack_at+pending++)]=id*2+1;
   if(node.kind==node_kind::leaf){
    if(node.outgoing_count)return detail::malformed(e,"ordinary terminal has outgoing edges");
    text_ref name{};uint64_t rank{};
    if(!detail::graph_name(source,node,name,paid)||!detail::rank_for_graph_name(source,name,binding,rank,paid))return false;
    if(rank>=leaves||full[size_t(seen_at+rank)])
     return detail::malformed(e,"ordinary full names do not bind each original logical rank once");
    full[size_t(seen_at+rank)]=1;full[size_t(rank_at+id)]=rank;++leaf_count;
    if(!checked_add(observed.names_bytes,name.size,observed.names_bytes))
     return fail(e,errc::overflow,id,"ordinary full-name byte count overflow");
   }else{
    if(node.kind!=node_kind::inner||node.outgoing_count!=2||node.sample_count||
       node.outgoing_begin>edges||node.outgoing_count>edges-node.outgoing_begin)
     return detail::unsupported(e,"ordinary whole has a condensed/nonbinary internal node");
    uint64_t child[2]{};
    for(unsigned side=0;side<2;++side){
     if(!paid.tick())return false;const auto edge_id=source.outgoing[node.outgoing_begin+side];
     if(edge_id>=edges)return detail::malformed(e,"ordinary outgoing edge is out of bounds");
     const auto& edge=source.edges[edge_id];
     if(edge.parent!=id||edge.child>=nodes)return detail::malformed(e,"ordinary whole adjacency is invalid");
     child[side]=edge.child;
    }
    if(child[0]==child[1])return detail::malformed(e,"ordinary whole aliases two children");
    full[size_t(left_at+id)]=child[0];full[size_t(right_at+id)]=child[1];
    full[size_t(stack_at+pending++)]=child[1]*2;full[size_t(stack_at+pending++)]=child[0]*2;
   }
  }else{
   full[size_t(mark_at+id)]=2;++visited;const auto rank=full[size_t(rank_at+id)];
   if(rank!=no_id)full[size_t(minimum_at+id)]=rank;
   else{
    const auto a=full[size_t(minimum_at+full[size_t(left_at+id)])];
    const auto b=full[size_t(minimum_at+full[size_t(right_at+id)])];
    full[size_t(minimum_at+id)]=a<b?a:b;
   }
  }
 }
 if(visited!=nodes-1||leaf_count!=leaves)
  return detail::unsupported(e,"ordinary whole omits nodes or original named terminals");
 for(uint64_t rank=0;rank<leaves;++rank){if(!paid.tick())return false;
  if(full[size_t(seen_at+rank)]!=1)return detail::malformed(e,"ordinary whole omits an original named rank");}
 pending=0;uint64_t written{};full[size_t(stack_at+pending++)]=root;
 while(pending){
  if(!paid.tick(2))return false;const auto id=full[size_t(stack_at+--pending)],rank=full[size_t(rank_at+id)];
  if(written+2>key_words)return detail::malformed(e,"ordinary canonical key exceeds complete geometry");
  full[size_t(written++)]=rank==no_id?1:0;full[size_t(written++)]=rank==no_id?0:rank;
  if(rank==no_id){
   const auto a=full[size_t(left_at+id)],b=full[size_t(right_at+id)];
   const bool swap=full[size_t(minimum_at+b)]<full[size_t(minimum_at+a)];
   full[size_t(stack_at+pending++)]=swap?a:b;full[size_t(stack_at+pending++)]=swap?b:a;
  }
 }
 if(written!=key_words)return detail::malformed(e,"ordinary canonical key has incomplete geometry");
 if(!full.resize(size_t(key_words),e))return false;
 observed.selected_leaves=leaves;observed.complete=true;guard.accepted=true;return true;
}

namespace detail {
inline bool same_protection(const protections& source,uint64_t a,uint64_t b,meter& paid,bool& same) noexcept {
 same=false;if(!paid.tick())return false;
 const auto first=source.offsets[size_t(a)],last=source.offsets[size_t(a+1)];
 const auto other=source.offsets[size_t(b)],other_last=source.offsets[size_t(b+1)];
 if(last-first!=other_last-other)return true;
 for(uint64_t n=0;n<last-first;++n){if(!paid.tick())return false;
  if(source.ranks[size_t(first+n)]!=source.ranks[size_t(other+n)])return true;}
 same=true;return true;
}
inline bool protection_shape(const protections& source,meter& paid) noexcept {
 uint64_t expected{};
 if(!checked_add(source.cuts.size(),1,expected)||source.offsets.size()!=expected||
    !source.offsets.size()||source.offsets[0]!=0||source.offsets[source.offsets.size()-1]!=source.ranks.size())
  return malformed(paid.problem,"protection offsets do not exactly frame the declared rank sets");
 for(uint64_t i=0;i<source.cuts.size();++i){
  if(!paid.tick())return false;const auto first=source.offsets[size_t(i)],last=source.offsets[size_t(i+1)];
  if(first>last||last>source.ranks.size()||last-first<2)
   return malformed(paid.problem,"each declared protection needs at least two exact ranks");
  for(uint64_t n=first+1;n<last;++n){if(!paid.tick())return false;
   if(source.ranks[size_t(n)]<=source.ranks[size_t(n-1)])
    return malformed(paid.problem,"declared protection ranks are not sorted and unique");}
  for(uint64_t old=0;old<i;++old){bool same{};
   if(!same_protection(source,old,i,paid,same))return false;
   if(same)return malformed(paid.problem,"duplicate declared protection member sets");}
 }
 return true;
}
} // namespace detail

// The supplied empty string with count0 is the explicit-none declaration; a
// null path is never guessed as none. Nonzero lists are opened ONLY by runtime
// callers, with the same finite per-input byte ceiling as nested names: files.
// Exactly count nonempty LF-delimited selector lines are accepted, with an
// optional final LF. CR is literal data; no whitespace/comment normalization.
// Every nested select() receives the remaining TOTAL WORK, never a refill.
inline bool select_protections(const graph& ordinary,const rs_fold& carrier,const char* selector_list_path,
                               uint64_t count,uint64_t work_limit,uint64_t max_names_bytes,
                               memory_budget& scratch,memory_budget& input,protections& out,
                               report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(!selector_list_path)return detail::malformed(e,"explicit protection selector path/none declaration is required");
 if(!carrier.usable())return detail::unsupported(e,"protections require a usable current fixed carrier");
 if((!count&&*selector_list_path)||(count&&!*selector_list_path))
  return detail::malformed(e,"count0 requires explicit empty protection path; positive count requires a list path");
 if(count>carrier.node_count())return detail::unsupported(e,"declared protection count exceeds fixed carrier forms");
 protections pending{*out.provider};uint64_t offsets_count{};
 if(!checked_add(count,1,offsets_count))
  return fail(e,errc::overflow,count,"declared protection offset count overflow");
 if(!detail::resize(pending.cuts,count,paid)||
    !detail::resize(pending.offsets,offsets_count,paid))return false;
 pending.offsets[0]=0;
 if(count){
  if(!max_names_bytes||max_names_bytes>__SIZE_MAX__)
   return detail::unsupported(e,"positive finite protection-list byte ceiling is required");
  input_limits cap{};cap.max_input_bytes=max_names_bytes;cap.max_spool_bytes=max_names_bytes;
  cap.buffer_bytes=size_t(max_names_bytes<65536?max_names_bytes:65536);
  input_source list{};if(!paid.tick()||!list.open(selector_list_path,cap,input,e))return false;
  const auto text=list.view();observed.names_bytes=text.size;
  if(!text.size||!text.data||text.size>max_names_bytes)
   return detail::malformed(e,"protection selector list is empty or exceeds its explicit byte ceiling");
  if(text.size==__SIZE_MAX__)return fail(e,errc::overflow,0,"protection list exceeds safe line-index range");
  uint64_t selected{};size_t start{};buffer<char> line{scratch};
  for(size_t end=0;end<=text.size;++end){
   if(!paid.tick())return false;
   if(end<text.size&&text.data[end]==0)return detail::malformed(e,"protection list contains an embedded NUL");
   if(end<text.size&&text.data[end]!='\n')continue;
   if(end==start){
    if(end==text.size&&start==text.size)break;
    return detail::malformed(e,"protection list contains an empty selector line");
   }
   if(selected==count)return detail::malformed(e,"protection list has more selectors than the explicit count");
   const uint64_t length=end-start;
   if(!detail::resize(line,length+1,paid)||!paid.tick(length+1))return false;
   for(uint64_t n=0;n<length;++n)line[size_t(n)]=char(text.data[start+size_t(n)]);
   line[size_t(length)]=0;scratch.note_copy(length);
   if(observed.work==observed.work_limit)
    return fail(e,errc::resource_limit,observed.work,"total protection selection WORK exhausted");
   members chosen{scratch};report child{};
   const bool okay=select(ordinary,carrier,line.data(),observed.work_limit-observed.work,max_names_bytes,
                           scratch,input,chosen,child,e);
   // Child WORK is a paid prefix even when that selector fails.
   if(!checked_add(observed.work,child.work,observed.work)||observed.work>observed.work_limit)
    return fail(e,errc::overflow,0,"nested protection selection WORK overflow");
   if(!checked_add(observed.names_bytes,child.names_bytes,observed.names_bytes))
    return fail(e,errc::overflow,0,"protection name/input byte count overflow");
   if(!okay||!child.complete)return false;
   pending.cuts[size_t(selected)]=child.carrier_cut;
   for(size_t n=0;n<chosen.ranks.size();++n){
    if(!paid.tick()||!pending.ranks.push(chosen.ranks[n],e))return false;
   }
   pending.offsets[size_t(selected+1)]=pending.ranks.size();
   if(!checked_add(observed.selected_leaves,chosen.ranks.size(),observed.selected_leaves))
    return fail(e,errc::overflow,0,"declared protection member count overflow");
   for(uint64_t old=0;old<selected;++old){bool same{};
    if(!detail::same_protection(pending,old,selected,paid,same))return false;
    if(same)return detail::malformed(e,"duplicate declared protection member sets");}
   ++selected;start=end+1;
  }
  if(selected!=count)return detail::malformed(e,"protection list has fewer selectors than the explicit count");
 }
 if(!detail::protection_shape(pending,paid))return false;
 out.cuts=static_cast<buffer<uint64_t>&&>(pending.cuts);
 out.offsets=static_cast<buffer<uint64_t>&&>(pending.offsets);
 out.ranks=static_cast<buffer<uint64_t>&&>(pending.ranks);
 observed.complete=true;return true;
}

// Rebind only the declared exact member sets in the CURRENT fixed fold.
// Historical cuts are deliberately ignored. A protected clade remains a
// complete seam; its internal topology is free to change.
inline bool validate_protections(const rs_fold& carrier,const protections& declared,uint64_t work_limit,
                                 report& observed,error& e) noexcept {
 if(!detail::start(work_limit,observed,e))return false;detail::meter paid{observed,e};
 if(!carrier.usable())return detail::unsupported(e,"protection validation requires a usable current fixed carrier");
 if(!detail::protection_shape(declared,paid))return false;
 if(!declared.cuts.size()){observed.complete=true;return true;}
 detail::fixed_tree tree{*declared.provider};if(!detail::fixed(carrier,tree,paid))return false;
 buffer<uint64_t> key{*declared.provider};
 for(uint64_t i=0;i<declared.cuts.size();++i){
  const auto first=declared.offsets[size_t(i)],last=declared.offsets[size_t(i+1)],count=last-first;
  if(!detail::resize(key,count,paid))return false;
  for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;key[size_t(n)]=declared.ranks[size_t(first+n)];}
  uint64_t current_cut{};if(!detail::clade(tree,key,current_cut,paid))return false;
  if(!checked_add(observed.selected_leaves,count,observed.selected_leaves))
   return fail(e,errc::overflow,0,"validated protection member count overflow");
 }
 observed.complete=true;return true;
}
} // namespace app385_measure_selection
