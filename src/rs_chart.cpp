#include "rs_scaffold_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"
#include "rs_chart_session_internal.hpp"
#include "rs_chart_execution_internal.hpp"
#include "rs_chart_compile_internal.hpp"
#include "rs_conditional_chart_internal.hpp"
#include "rs_conditional_baseline_internal.hpp"
#include "rs_conditional_compact_internal.hpp"
#include "rs_local_contributor_internal.hpp"
#include "rs_local_expression_identity_internal.hpp"
#include "rs_local_seam_factor_internal.hpp"
#include "rs_clade_remap_internal.hpp"
#include <ogi/intrusive_ref_count.hpp>
#include <ogi/utility.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint64_t external_port=uint64_t{1}<<63;
using rs_envelope_detail::meter;
using rs_envelope_detail::query;
using rs_scaffold_detail::domain;
bool add(uint64_t& value,uint64_t extra,error& err) noexcept {
  return checked_add(value,extra,value)||fail(err,errc::overflow,0,"RS chart counter overflows");
}
bool copied(memory_budget& memory,uint64_t bytes,rs_scaffold_metrics& report,error& err) noexcept {
  if(!add(report.source_copy_bytes,bytes,err))return false;
  memory.note_copy(bytes);return true;
}
bool children(const rs_fold& source,uint64_t id,uint64_t (&out)[2],meter& work) noexcept {
  if(!work.take())return false;
  const auto* node=source.node(id);
  if(!node||node->logical_leaf!=none||node->partition_count!=1)
    return fail(work.err,errc::unsupported,id,"RS chart needs fixed binary forms");
  const auto* partition=source.partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)return fail(work.err,errc::unsupported,id,"RS chart form is not binary");
  for(unsigned s=0;s<2;++s){
    if(!work.take())return false;
    const auto* slot=source.slot(partition->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(work.err,errc::unsupported,id,"RS chart source has choices");
    out[s]=source.alternative(slot->alternatives_begin);
    if(out[s]>=id||!source.node(out[s]))return fail(work.err,errc::invalid_graph,id,"RS chart child order is invalid");
  }
  return true;
}
struct rooted_tree {
  buffer<uint64_t> parent,preorder,postorder;
  explicit rooted_tree(memory_budget& memory) noexcept:parent{memory,true},preorder{memory,true},postorder{memory,true}{}
};
bool walk_tree(const rs_fold& source,rooted_tree& tree,memory_budget& memory,meter& work,rs_scaffold_metrics& report) noexcept {
  struct frame {uint64_t node{},child[2]{},count{},next{};bool initialized{};};
  buffer<frame> pending{memory,true};buffer<uint8_t> leaves{memory,true};
  if(source.root()>=source.node_count())return fail(work.err,errc::invalid_graph,0,"RS chart source root is unavailable");
  if(!tree.parent.resize(size_t(source.node_count()),work.err)||!leaves.resize(size_t(source.observations().leaf_count()),work.err))return false;
  for(auto& parent:tree.parent){if(!work.take())return false;parent=none;}
  tree.parent[size_t(source.root())]=source.root();
  if(!pending.push({source.root()},work.err)||!copied(memory,sizeof(frame),report,work.err))return false;
  uint64_t terminals{};
  while(!pending.empty()){
    if(!work.take())return false;
    auto& current=pending[pending.size()-1];
    if(!current.initialized){
      const auto* node=source.node(current.node);
      if(!node)return fail(work.err,errc::invalid_graph,current.node,"RS chart current form is unavailable");
      if(!tree.preorder.push(current.node,work.err)||!copied(memory,sizeof(uint64_t),report,work.err))return false;
      if(node->logical_leaf!=none){
        if(node->logical_leaf>=leaves.size()||leaves[size_t(node->logical_leaf)]||node->clade.count!=1)
          return fail(work.err,errc::invalid_graph,current.node,"RS chart terminal coverage is invalid");
        leaves[size_t(node->logical_leaf)]=1;++terminals;
      }else{if(!children(source,current.node,current.child,work))return false;current.count=2;}
      current.initialized=true;
    }
    if(current.next<current.count){
      const auto child=current.child[current.next++];
      if(tree.parent[size_t(child)]!=none)return fail(work.err,errc::invalid_graph,child,"RS chart current tree repeats a form");
      tree.parent[size_t(child)]=current.node;
      if(!pending.push({child},work.err)||!copied(memory,sizeof(frame),report,work.err))return false;
    }else{
      if(!tree.postorder.push(current.node,work.err)||!copied(memory,sizeof(uint64_t),report,work.err))return false;
      pending.pop();
    }
  }
  if(terminals!=source.observations().leaf_count()||source.node(source.root())->clade.count!=terminals)
    return fail(work.err,errc::invalid_graph,0,"RS chart current root does not cover the observations");
  return work.take(0);
}
bool same_clade(const rs_fold& a,uint64_t aid,const rs_fold& b,uint64_t bid,bool& equal,meter& work) noexcept {
  equal=false;if(!work.take())return false;
  const auto* an=a.node(aid);const auto* bn=b.node(bid);
  if(!an||!bn)return fail(work.err,errc::invalid_graph,0,"RS chart clade is unavailable");
  if(an->clade.count!=bn->clade.count)return true;
  auto ac=a.begin_clade(aid),bc=b.begin_clade(bid);uint64_t seen{};
  for(;;){
    if(!work.take())return false;
    uint64_t av{},bv{};const bool ar=a.next_clade(ac,av),br=b.next_clade(bc,bv);
    if(ar!=br)return true;
    if(!ar){
      if(seen!=an->clade.count)return fail(work.err,errc::invalid_graph,aid,"RS chart clade count is invalid");
      equal=true;return true;
    }
    if(av!=bv)return true;
    ++seen;
  }
}
bool locate(const rs_fold& carrier,uint64_t cut,const rs_fold& source,const rooted_tree& tree,uint64_t& found,meter& work) noexcept {
  found=none;const auto* anchor=carrier.node(cut);
  if(!anchor)return fail(work.err,errc::invalid_graph,cut,"RS chart selected clade is unavailable");
  for(const auto id:tree.postorder){
    if(!work.take())return false;
    if(source.node(id)->clade.count!=anchor->clade.count)continue;
    bool equal{};if(!same_clade(carrier,cut,source,id,equal,work))return false;
    if(!equal)continue;
    if(found!=none)return fail(work.err,errc::invalid_graph,id,"RS chart current clade is ambiguous");
    found=id;
  }
  return work.take(0);
}
struct source_map {
  rs_fold source;rooted_tree tree;buffer<uint64_t> ports;
  explicit source_map(memory_budget& memory) noexcept:tree{memory},ports{memory,true}{}
};
struct source_maps {
  memory_budget& memory;buffer<source_map*> entries;buffer<uint64_t> keys;
  const rs_fold* const* ordered{};const uint64_t* aliases{};size_t source_count{};
  bool owns_entries{true};
  explicit source_maps(memory_budget& owner,const rs_fold* const* roster=nullptr,const uint64_t* normalized=nullptr,size_t count=0) noexcept
    :memory{owner},entries{owner,true},keys{owner,true},ordered{roster},aliases{normalized},source_count{count}{}
  ~source_maps(){if(owns_entries)for(auto* entry:entries){entry->~source_map();memory.deallocate(entry);}}
  uint64_t key(const rs_fold& source) const noexcept {
    if(!aliases)return none;
    // Exact-shape part-family dedup keeps the first source option. A restored
    // shared backing does not coalesce its separately keyed source-map rows.
    for(size_t i=0;i<source_count;++i)if(ordered[i]->shares_backing(source))return aliases[i];
    return none;
  }
  bool matches(size_t entry,const rs_fold& source) const noexcept {
    return aliases?keys[entry]==key(source):entries[entry]->source.shares_backing(source);
  }
  bool include(const rs_fold& source,uint64_t& index,meter& work,rs_scaffold_metrics& report,uint64_t ordinal=none) noexcept {
    if(aliases&&ordinal!=none&&ordinal>=source_count)return fail(work.err,errc::invalid_graph,ordinal,"RS chart source ordinal is unavailable");
    const auto normalized=aliases?(ordinal==none?key(source):aliases[size_t(ordinal)]):none;
    if(aliases&&(normalized==none||normalized>=source_count))return fail(work.err,errc::invalid_graph,ordinal,"RS chart source key is unavailable");
    for(size_t i=0;i<entries.size();++i){
      if(!work.take())return false;
      if(aliases?keys[i]==normalized:entries[i]->source.shares_backing(source)){index=i;return true;}
    }
    // Prepay this thin owner's creation and final release before allocation.
    if(!work.take(2))return false;
    auto* allocation=memory.allocate(sizeof(source_map),work.err);if(!allocation)return false;
    auto* value=::new(allocation) source_map{memory};
    if(!entries.push(value,work.err)){value->~source_map();memory.deallocate(value);return false;}
    if(aliases&&(!keys.push(normalized,work.err)||!copied(memory,sizeof(uint64_t),report,work.err)))return false;
    if(!copied(memory,sizeof(source_map*),report,work.err)||!value->source.share_from(source,work.err)||
       !copied(memory,sizeof(rs_fold*),report,work.err)||!walk_tree(value->source,value->tree,memory,work,report))return false;
    index=entries.size()-1;return true;
  }
};
struct chart_query {
  query grammar;buffer<uint64_t> port_nodes,option_roots,option_maps;
  uint64_t root{none};
  bool fragment_mode{};uint64_t external_count{},option_base{};
  explicit chart_query(memory_budget& memory) noexcept
    :grammar{memory},port_nodes{memory,true},option_roots{memory,true},option_maps{memory,true}{}
};
bool append_node(chart_query& data,uint64_t leaf,const uint64_t* children,size_t count,uint64_t& id,
    meter& work,rs_scaffold_metrics& report) noexcept {
  if(!work.take())return false;
  auto& grammar=data.grammar;rs_envelope_detail::node node{};node.logical_leaf=leaf;
  node.partitions_begin=grammar.partitions.size();node.children_begin=grammar.children.size();node.child_count=count;
  if(leaf==none){
    if(count!=2)return fail(work.err,errc::invalid_graph,0,"RS chart context is not binary");
    const auto slots=grammar.slots.size();
    for(unsigned s=0;s<2;++s){
      if(!work.take())return false;
      if(children[s]>=grammar.nodes.size()&&!(data.fragment_mode&&(children[s]&external_port)&&
          (children[s]&~external_port)<data.external_count))
        return fail(work.err,errc::invalid_graph,s,"RS chart context dependency is unavailable");
      const auto begin=grammar.children.size();
      if(!grammar.children.push(children[s],work.err)||!grammar.slots.push({begin,1},work.err)||
         !copied(grammar.memory,sizeof(uint64_t)+sizeof(rs_envelope_detail::slot),report,work.err))return false;
    }
    if(!grammar.partitions.push({slots,2},work.err)||!copied(grammar.memory,sizeof(rs_fold_partition),report,work.err))return false;
    node.partition_count=1;
  }else if(count)return fail(work.err,errc::invalid_graph,leaf,"RS chart terminal has children");
  id=grammar.nodes.size();
  return grammar.nodes.push(node,work.err)&&grammar.order.push(id,work.err)&&
    copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report,work.err);
}
bool append_choice_node(chart_query& data,const uint64_t* children,size_t count,uint64_t& id,
    meter& work,rs_scaffold_metrics& report) noexcept {
  if(!work.take())return false;
  if(!children||!count)return fail(work.err,errc::invalid_graph,0,"RS chart zero-edge choice is empty");
  auto& grammar=data.grammar;rs_envelope_detail::node node{};
  node.pure_choice=true;node.children_begin=grammar.children.size();node.child_count=count;
  for(size_t a=0;a<count;++a){
    if(!work.take())return false;
    if(children[a]>=grammar.nodes.size())return fail(work.err,errc::invalid_graph,a,"RS chart zero-edge choice dependency is unavailable");
    if(!grammar.children.push(children[a],work.err)||!copied(grammar.memory,sizeof(uint64_t),report,work.err))return false;
  }
  id=grammar.nodes.size();grammar.has_pure_choices=true;
  return grammar.nodes.push(node,work.err)&&grammar.order.push(id,work.err)&&
    copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report,work.err);
}
bool context_tree(source_map& source,uint64_t root,uint64_t owner,const buffer<rs_chart_hierarchy_metrics>& hierarchy,
    chart_query& data,uint64_t& result,meter& work,rs_chart_metrics& report) noexcept {
  struct frame {uint64_t node{},child[2]{},ready[2]{},next{};bool initialized{};};
  buffer<frame> pending{data.grammar.memory,true};
  if(!pending.push({root},work.err)||!copied(data.grammar.memory,sizeof(frame),report.bounds,work.err))return false;
  const auto finish=[&](uint64_t id) noexcept {
    pending.pop();if(pending.empty())result=id;else pending[pending.size()-1].ready[pending[pending.size()-1].next-1]=id;
  };
  while(!pending.empty()){
    if(!work.take())return false;
    auto& current=pending[pending.size()-1];
    if(!current.initialized){
      if(current.node>=source.ports.size())return fail(work.err,errc::invalid_graph,current.node,"RS chart source context is unavailable");
      const auto port=source.ports[size_t(current.node)];
      if(port!=none){
        const auto dependency=data.fragment_mode?(external_port|port):data.port_nodes[size_t(port)];
        if(port==owner||hierarchy[size_t(port)].parent!=owner||dependency==none)
          return fail(work.err,errc::invalid_graph,port,"RS chart context child dependency is invalid");
        ++report.child_references;finish(dependency);continue;
      }
      const auto* node=source.source.node(current.node);
      if(!node)return fail(work.err,errc::invalid_graph,current.node,"RS chart context form is unavailable");
      if(node->logical_leaf!=none){
        uint64_t id{};if(!append_node(data,node->logical_leaf,nullptr,0,id,work,report.bounds))return false;
        ++report.context_nodes;finish(id);continue;
      }
      if(!children(source.source,current.node,current.child,work))return false;
      current.initialized=true;
    }
    if(current.next<2){
      const auto child=current.child[current.next++];
      if(!pending.push({child},work.err)||!copied(data.grammar.memory,sizeof(frame),report.bounds,work.err))return false;
    }else{
      uint64_t id{};if(!append_node(data,none,current.ready,2,id,work,report.bounds))return false;
      ++report.context_nodes;finish(id);
    }
  }
  return work.take(0);
}
// The one canonical context/partition compiler. Retained fragments write
// local records with explicit external-port links; the legacy adapter writes
// directly to its existing flat query without a second compiler or replay.
bool compile_port_choices(const domain& bound,chart_query& data,uint64_t p,uint64_t& out,
    meter& work,rs_chart_metrics& report) noexcept {
  auto& grammar=data.grammar;
  const auto& port=bound.ports[size_t(p)];
  rs_envelope_detail::node node{};node.partitions_begin=grammar.partitions.size();node.partition_count=port.partition_count;
  node.children_begin=grammar.children.size();
  for(uint64_t part=0;part<port.partition_count;++part){
    if(!work.take())return false;
    const auto& row=bound.partitions[size_t(port.partition_begin+part)];const auto slots=grammar.slots.size();
    for(unsigned s=0;s<2;++s){
      const auto begin=grammar.children.size();
      for(uint64_t a=0;a<row.count[s];++a){
        if(!work.take()||!grammar.children.push(data.option_roots[size_t(row.begin[s]+a-data.option_base)],work.err)||
           !copied(grammar.memory,sizeof(uint64_t),report.bounds,work.err))return false;
      }
      if(!grammar.slots.push({begin,row.count[s]},work.err)||
         !copied(grammar.memory,sizeof(rs_envelope_detail::slot),report.bounds,work.err))return false;
    }
    if(!grammar.partitions.push({slots,2},work.err)||!copied(grammar.memory,sizeof(rs_fold_partition),report.bounds,work.err))return false;
  }
  node.child_count=grammar.children.size()-node.children_begin;out=grammar.nodes.size();
  return grammar.nodes.push(node,work.err)&&grammar.order.push(out,work.err)&&
    copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report.bounds,work.err);
}
bool compile_port(const domain& bound,source_maps& maps,buffer<rs_chart_hierarchy_metrics>& hierarchy,
    chart_query& data,uint64_t p,uint64_t& out,meter& work,rs_chart_metrics& report) noexcept {
  const auto& port=bound.ports[size_t(p)];
  for(uint64_t part=0;part<port.partition_count;++part){
    const auto& row=bound.partitions[size_t(port.partition_begin+part)];
    for(unsigned s=0;s<2;++s)for(uint64_t a=0;a<row.count[s];++a){
      if(!work.take())return false;
      const auto option=row.begin[s]+a;const auto& source=bound.options[size_t(option)];
      uint64_t mapped{};
      if(data.fragment_mode){
        mapped=none;
        for(size_t i=0;i<maps.entries.size();++i){
          if(!work.take())return false;
          if(maps.matches(i,*source.source)){mapped=i;break;}
        }
        if(mapped==none)return fail(work.err,errc::invalid_graph,option,"RS chart fragment option has no source map");
      }else mapped=data.option_maps[size_t(option)];
      if(!context_tree(*maps.entries[size_t(mapped)],source.node,p,hierarchy,data,
           data.option_roots[size_t(option-data.option_base)],work,report))return false;
    }
  }
  if(!compile_port_choices(bound,data,p,out,work,report))return false;
  if(!data.fragment_mode){data.port_nodes[size_t(p)]=out;hierarchy[size_t(p)].compiled_node=out;}
  return true;
}
bool validate_chart(chart_query& data,meter& work,rs_chart_metrics& report) noexcept {
  auto& grammar=data.grammar;
  buffer<uint8_t> reached{grammar.memory,true};if(!reached.resize(grammar.nodes.size(),work.err))return false;
  reached[size_t(data.root)]=1;uint64_t roots{};
  for(size_t id=grammar.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& node=grammar.nodes[id];roots+=uint64_t(node.output_root);
    if(node.pure_choice){
      if(node.logical_leaf!=none||node.partition_count||!node.child_count||!grammar.has_pure_choices)
        return fail(work.err,errc::invalid_graph,id,"RS chart zero-edge choice is invalid");
    }else if(node.logical_leaf!=none){
      if(node.partition_count||node.child_count||node.logical_leaf>=report.bounds.logical_leaves)
        return fail(work.err,errc::invalid_graph,id,"RS chart compiled terminal is invalid");
    }else if(!node.partition_count||node.partitions_begin>grammar.partitions.size()||node.partition_count>grammar.partitions.size()-node.partitions_begin)
      return fail(work.err,errc::invalid_graph,id,"RS chart compiled partitions are invalid");
    if(node.children_begin>grammar.children.size()||node.child_count>grammar.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,id,"RS chart compiled children are invalid");
    for(uint64_t c=0;c<node.child_count;++c){
      if(!work.take())return false;
      const auto child=grammar.children[size_t(node.children_begin+c)];
      if(child>=id)return fail(work.err,errc::invalid_graph,id,"RS chart dependency order is invalid");
      if(reached[id])reached[size_t(child)]=1;
    }
    for(uint64_t p=0;p<node.partition_count;++p){
      const auto& partition=grammar.partitions[size_t(node.partitions_begin+p)];
      if(partition.slot_count!=2||partition.slots_begin>grammar.slots.size()||partition.slot_count>grammar.slots.size()-partition.slots_begin)
        return fail(work.err,errc::invalid_graph,id,"RS chart compiled slots are invalid");
      for(unsigned s=0;s<2;++s){
        if(!work.take())return false;
        const auto& slot=grammar.slots[size_t(partition.slots_begin+s)];
        if(!slot.child_count||slot.children_begin<node.children_begin||slot.children_begin>grammar.children.size()||
           slot.child_count>grammar.children.size()-slot.children_begin||slot.children_begin+slot.child_count>node.children_begin+node.child_count)
          return fail(work.err,errc::invalid_graph,id,"RS chart compiled alternatives are invalid");
      }
    }
  }
  if(roots!=1||grammar.order.size()!=grammar.nodes.size())return fail(work.err,errc::invalid_graph,0,"RS chart needs one complete output root");
  for(const auto value:reached){if(!work.take())return false;if(!value)return fail(work.err,errc::invalid_graph,0,"RS chart has an unreachable compiled form");}
  report.bounds.compiled_nodes=grammar.nodes.size();report.bounds.compiled_partitions=grammar.partitions.size();
  report.bounds.compiled_slots=grammar.slots.size();report.bounds.compiled_alternatives=grammar.children.size();
  return work.take(0);
}
bool compile_chart(const domain& bound,source_maps& maps,buffer<rs_chart_hierarchy_metrics>& hierarchy,
    chart_query& data,meter& work,rs_chart_metrics& report) noexcept {
  auto& grammar=data.grammar;
  if(!data.port_nodes.resize(bound.ports.size(),work.err)||!data.option_roots.resize(bound.options.size(),work.err)||
     !data.option_maps.resize(bound.options.size(),work.err))return false;
  for(auto& port:data.port_nodes){if(!work.take())return false;port=none;}
  for(size_t i=0;i<bound.options.size();++i){
    if(!work.take())return false;
    uint64_t index=none;
    for(size_t s=0;s<maps.entries.size();++s){
      if(!work.take())return false;
      if(maps.matches(s,*bound.options[i].source)){index=s;break;}
    }
    if(index==none)return fail(work.err,errc::invalid_graph,i,"RS chart option has an unmapped backing");
    data.option_maps[i]=index;
  }
  // Every option refers to one already checked stable backing group.
  for(const auto id:maps.entries[0]->tree.postorder){
    const auto p=maps.entries[0]->ports[size_t(id)];if(p==none)continue;
    if(!work.take())return false;
    uint64_t compiled{};if(!compile_port(bound,maps,hierarchy,data,p,compiled,work,report))return false;
  }
  if(!context_tree(*maps.entries[0],maps.entries[0]->source.root(),none,hierarchy,data,data.root,work,report))return false;
  grammar.nodes[size_t(data.root)].output_root=true;
  if(!grammar.seeds.push(data.root,work.err)||!copied(grammar.memory,sizeof(uint64_t),report.bounds,work.err))return false;
  return validate_chart(data,work,report);
}
bool map_sources(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,const domain& bound,
    source_maps& maps,meter& work,rs_chart_metrics& report) noexcept {
  uint64_t index{};if(!maps.include(carrier,index,work,report.bounds,0))return false;
  report.source_maps=maps.entries.size();report.carrier_nodes=maps.entries[0]->tree.postorder.size();
  for(size_t i=0;i<source_count;++i){
    if(!work.take()||!maps.include(*sources[i],index,work,report.bounds,i+1))return false;
    report.source_maps=maps.entries.size();
  }
  for(size_t s=0;s<maps.entries.size();++s){
    if(!work.take())return false;
    auto& source=*maps.entries[s];
    if(!add(report.source_map_nodes,source.tree.postorder.size(),work.err)||
       !source.ports.resize(size_t(source.source.node_count()),work.err))return false;
    for(auto& value:source.ports){if(!work.take())return false;value=none;}
    for(size_t p=0;p<bound.ports.size();++p){
      if(!work.take())return false;
      const auto cut=bound.ports[p].requested.cut;uint64_t found=cut;
      if(cut>=maps.entries[0]->tree.parent.size()||maps.entries[0]->tree.parent[size_t(cut)]==none)
        return fail(work.err,errc::unsupported,cut,"RS chart selected port is not current reachable");
      if(s&&!locate(carrier,cut,source.source,source.tree,found,work))return false;
      if(found==none)return fail(work.err,errc::unsupported,p,"RS chart contributor lacks a current selected clade");
      if(found>=source.ports.size()||source.ports[size_t(found)]!=none)
        return fail(work.err,errc::invalid_graph,p,"RS chart selected source clade repeats");
      source.ports[size_t(found)]=p;++report.source_map_matches;
    }
  }
  return work.take(0);
}
bool make_hierarchy(const domain& bound,source_maps& maps,buffer<rs_chart_hierarchy_metrics>& hierarchy,
    meter& work,rs_chart_metrics& report) noexcept {
  auto& carrier=*maps.entries[0];buffer<uint64_t> nearest{maps.memory,true};
  if(!nearest.resize(carrier.ports.size(),work.err)||!hierarchy.resize(bound.ports.size(),work.err))return false;
  for(auto& value:nearest){if(!work.take())return false;value=none;}
  for(const auto id:carrier.tree.preorder){
    if(!work.take())return false;
    const auto port=carrier.ports[size_t(id)];auto ancestor=nearest[size_t(id)];
    if(port!=none){
      rs_chart_hierarchy_metrics value{};value.ordinal=port;value.parent=ancestor;
      value.depth=ancestor==none?1:hierarchy[size_t(ancestor)].depth+1;
      hierarchy[size_t(port)]=value;if(!copied(maps.memory,sizeof(value),report.bounds,work.err))return false;
      if(ancestor==none){
        ++report.maximal_ports;
        if(!add(report.covered_leaves,carrier.source.node(id)->clade.count,work.err))return false;
      }else ++report.nested_ports;
      if(value.depth>report.max_depth)report.max_depth=value.depth;
      ancestor=port;
    }
    const auto* node=carrier.source.node(id);
    if(node->logical_leaf==none){
      uint64_t child[2]{};if(!children(carrier.source,id,child,work))return false;
      nearest[size_t(child[0])]=nearest[size_t(child[1])]=ancestor;
    }
  }
  if(report.covered_leaves>report.bounds.logical_leaves||report.maximal_ports+report.nested_ports!=bound.ports.size())
    return fail(work.err,errc::invalid_graph,0,"RS chart hierarchy coverage is invalid");
  report.outside_leaves=report.bounds.logical_leaves-report.covered_leaves;
  return work.take(0);
}
bool snapshot(const domain& bound,const source_maps& maps,const buffer<rs_chart_hierarchy_metrics>& hierarchy,
    const chart_query& data,bool identity,rs_materialize_detail::tree& selected,meter& work,rs_scaffold_metrics& report) noexcept {
  struct input {uint64_t source{},node{},owner{none};};
  buffer<input> pending{data.grammar.memory,true};buffer<uint64_t> expanded{data.grammar.memory,true};
  if(!expanded.resize(bound.ports.size(),work.err)||!pending.push({0,maps.entries[0]->source.root(),none},work.err)||
     !copied(data.grammar.memory,sizeof(input),report,work.err))return false;
  const auto expected=maps.entries[0]->tree.postorder.size();
  for(size_t id=0;id<pending.size();++id){
    if(!work.take())return false;
    const auto current=pending[id];
    if(current.source>=maps.entries.size())return fail(work.err,errc::invalid_graph,id,"RS chart emitted source is unavailable");
    const auto& source=*maps.entries[size_t(current.source)];
    if(current.node>=source.ports.size())return fail(work.err,errc::invalid_graph,id,"RS chart emitted form is unavailable");
    const auto port=source.ports[size_t(current.node)];const auto* node=source.source.node(current.node);
    uint64_t fixed_children[2]{},count{};
    if(port!=none){
      if(port==current.owner||hierarchy[size_t(port)].parent!=current.owner||++expanded[size_t(port)]!=1)
        return fail(work.err,errc::invalid_graph,port,"RS chart must expand each nested port exactly once");
      count=2;
    }else if(node->logical_leaf==none){if(!children(source.source,current.node,fixed_children,work))return false;count=2;}
    rs_materialize_detail::node output{};output.logical_leaf=port==none?node->logical_leaf:none;
    output.children_begin=selected.children.size();output.child_count=count;
    for(uint64_t s=0;s<count;++s){
      if(!work.take())return false;
      input child{};
      if(port!=none){
        const auto& part=bound.ports[size_t(port)];const auto p=identity?0:part.requested.partition;
        const auto choice=identity?0:(s?part.requested.right:part.requested.left);
        const auto& row=bound.partitions[size_t(part.partition_begin+p)];const auto option=row.begin[s]+choice;
        child={data.option_maps[size_t(option)],bound.options[size_t(option)].node,port};
      }else child={current.source,fixed_children[s],current.owner};
      if(pending.size()>=expected)return fail(work.err,errc::invalid_graph,id,"RS chart selected tree exceeds the current whole");
      const auto next=pending.size();
      if(!pending.push(child,work.err)||!selected.children.push(next,work.err)||
         !copied(data.grammar.memory,sizeof(input)+sizeof(uint64_t),report,work.err))return false;
    }
    if(!selected.nodes.push(output,work.err)||!copied(data.grammar.memory,sizeof(output),report,work.err))return false;
  }
  if(selected.nodes.size()!=expected)return fail(work.err,errc::invalid_graph,0,"RS chart selected tree changed whole geometry");
  for(const auto count:expanded){if(!work.take())return false;if(count!=1)return fail(work.err,errc::invalid_graph,0,"RS chart selected tuple omitted a port");}
  return work.take(0);
}
bool fix_requested(const domain& bound,chart_query& data,meter& work) noexcept {
  for(size_t p=0;p<bound.ports.size();++p){
    if(!work.take())return false;
    const auto& request=bound.ports[p].requested;auto& node=data.grammar.nodes[size_t(data.port_nodes[p])];
    node.partitions_begin+=request.partition;node.partition_count=1;
    const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
    for(unsigned s=0;s<2;++s){
      if(!work.take())return false;
      auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];slot.children_begin+=s?request.right:request.left;slot.child_count=1;
    }
  }
  return work.take(0);
}
bool collect_common(const rs_fold& carrier,const source_maps& maps,const buffer<uint64_t>& indices,size_t count,
    rs_chart_band band,buffer<uint64_t>& common,meter& work,rs_scaffold_metrics& copies,
    uint64_t& candidates,uint64_t& common_ports) noexcept {
  const auto& current=*maps.entries[size_t(indices[0])];
  for(const auto id:current.tree.preorder){
    if(!work.take())return false;
    const auto* node=carrier.node(id);
    if(id==carrier.root()||node->logical_leaf!=none||node->clade.count<band.min_leaves||node->clade.count>band.max_leaves)continue;
    ++candidates;bool shared=true;
    for(size_t i=1;i<=count;++i){
      if(!work.take())return false;
      const auto& source=*maps.entries[size_t(indices[i])];uint64_t found{};
      if(!locate(carrier,id,source.source,source.tree,found,work))return false;
      if(found==none){shared=false;break;}
    }
    if(shared){
      if(!common.push(id,work.err)||!copied(maps.memory,sizeof(id),copies,work.err))return false;
      ++common_ports;
    }
  }
  return work.take(0);
}
} // namespace

namespace rs_chart_builder_detail {
namespace {
struct source_owner {
  memory_budget& memory;uint64_t refs{1};source_map map;
  explicit source_owner(memory_budget& m) noexcept:memory{m},map{m}{}
};
struct family_owner {
  memory_budget& memory;uint64_t refs{1},revision{};domain binding;
  explicit family_owner(memory_budget& m,uint64_t r) noexcept:memory{m},revision{r},binding{m}{}
};
struct fragment_owner {
  memory_budget& memory;uint64_t refs{1},revision{};chart_query data;
  buffer<fragment_owner*> dependencies;
  explicit fragment_owner(memory_budget& m,uint64_t r) noexcept:memory{m},revision{r},data{m},dependencies{m,true}{}
};
bool validate_fragment(const fragment_owner& owner,uint64_t ports,bool outside,meter& work,
    bool whole_root_alias=false) noexcept {
  const auto& data=owner.data;const auto& grammar=data.grammar;
  if(whole_root_alias&&(data.root&external_port)){
    if(!work.take())return false;
    if(!outside||!data.fragment_mode||!ports||data.external_count!=ports||data.root!=external_port||
       !grammar.nodes.empty()||!grammar.partitions.empty()||!grammar.slots.empty()||!grammar.children.empty()||
       !grammar.order.empty()||!grammar.index.empty()||!grammar.members.empty()||!grammar.seeds.empty()||
       !data.port_nodes.empty()||!data.option_roots.empty()||!data.option_maps.empty()||
       owner.dependencies.size()!=1||!owner.dependencies[0])
      return fail(work.err,errc::invalid_graph,0,"retained whole-root outside alias is invalid");
    return true;
  }
  if(data.root>=grammar.nodes.size()||grammar.order.size()!=grammar.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"retained chart fragment root/order is invalid");
  buffer<uint8_t> reached{owner.memory,true};if(!reached.resize(grammar.nodes.size(),work.err))return false;
  reached[size_t(data.root)]=1;uint64_t roots{};
  for(size_t id=grammar.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& node=grammar.nodes[id];roots+=uint64_t(node.output_root);
    if(node.pure_choice){
      if(node.logical_leaf!=none||node.partition_count||!node.child_count||!grammar.has_pure_choices)
        return fail(work.err,errc::invalid_graph,id,"retained chart zero-edge choice is invalid");
    }else if(node.logical_leaf!=none){
      if(node.partition_count||node.child_count)return fail(work.err,errc::invalid_graph,id,"retained chart fragment leaf has children");
    }else if(!node.partition_count||node.partitions_begin>grammar.partitions.size()||
             node.partition_count>grammar.partitions.size()-node.partitions_begin)
      return fail(work.err,errc::invalid_graph,id,"retained chart fragment partitions are invalid");
    if(node.children_begin>grammar.children.size()||node.child_count>grammar.children.size()-node.children_begin)
      return fail(work.err,errc::invalid_graph,id,"retained chart fragment children are invalid");
    for(uint64_t c=0;c<node.child_count;++c){
      if(!work.take())return false;
      const auto child=grammar.children[size_t(node.children_begin+c)];
      if(child&external_port){if((child&~external_port)>=ports)return fail(work.err,errc::invalid_graph,id,"retained chart external port is invalid");}
      else{
        if(child>=id)return fail(work.err,errc::invalid_graph,id,"retained chart local dependency order is invalid");
        if(reached[id])reached[size_t(child)]=1;
      }
    }
    for(uint64_t p=0;p<node.partition_count;++p){
      if(!work.take())return false;
      const auto& partition=grammar.partitions[size_t(node.partitions_begin+p)];
      if(partition.slot_count!=2||partition.slots_begin>grammar.slots.size()||
          partition.slot_count>grammar.slots.size()-partition.slots_begin)
        return fail(work.err,errc::invalid_graph,id,"retained chart fragment slots are invalid");
      for(unsigned s=0;s<2;++s){
        if(!work.take())return false;
        const auto& slot=grammar.slots[size_t(partition.slots_begin+s)];
        if(!slot.child_count||slot.children_begin<node.children_begin||slot.children_begin>grammar.children.size()||
           slot.child_count>grammar.children.size()-slot.children_begin||
           slot.children_begin+slot.child_count>node.children_begin+node.child_count)
          return fail(work.err,errc::invalid_graph,id,"retained chart fragment alternatives are invalid");
      }
    }
  }
  if(roots!=uint64_t(outside)||grammar.nodes[size_t(data.root)].output_root!=outside)
    return fail(work.err,errc::invalid_graph,0,"retained chart fragment output root differs");
  for(const auto present:reached){if(!work.take())return false;if(!present)return fail(work.err,errc::invalid_graph,0,"retained chart fragment has unreachable records");}
  return work.take(0);
}
void drop_source(source_owner*& value) noexcept {
  if(!value)return;
  auto* old=ogi::exchange(value,nullptr);if(!ogi::confined_ref_count_ops::release_last(old->refs))return;
  auto& memory=old->memory;old->~source_owner();memory.deallocate(old);
}
void drop_family(family_owner*& value) noexcept {
  if(!value)return;
  auto* old=ogi::exchange(value,nullptr);if(!ogi::confined_ref_count_ops::release_last(old->refs))return;
  auto& memory=old->memory;old->~family_owner();memory.deallocate(old);
}
void drop_fragment(fragment_owner*& value) noexcept {
  if(!value)return;
  auto* old=ogi::exchange(value,nullptr);if(!ogi::confined_ref_count_ops::release_last(old->refs))return;
  // Version tables retain every child until its ancestors have retired.
  for(auto*& child:old->dependencies)drop_fragment(child);
  auto& memory=old->memory;old->~fragment_owner();memory.deallocate(old);
}
struct phase_scope {
  uint64_t& total;uint64_t start;uint64_t& phase;
  phase_scope(uint64_t& t,uint64_t& p) noexcept:total{t},start{t},phase{p}{}
  ~phase_scope(){phase+=total-start;}
};
struct copy_scope {
  memory_budget& domain;memory_budget& query;rs_chart_builder_update_metrics& report;
  uint64_t domain_begin,query_begin,explicit_bytes{};
  copy_scope(memory_budget& d,memory_budget& q,rs_chart_builder_update_metrics& r) noexcept
    :domain{d},query{q},report{r},domain_begin{d.tracked_copy_bytes()},query_begin{q.tracked_copy_bytes()}{}
  ~copy_scope(){
    const auto first=domain.tracked_copy_bytes()-domain_begin,second=query.tracked_copy_bytes()-query_begin;
    report.copied_bytes=second>none-first?none:first+second;
    report.growth_copied_bytes=report.copied_bytes>=explicit_bytes?report.copied_bytes-explicit_bytes:0;
  }
  bool note(memory_budget& owner,uint64_t bytes,error& err) noexcept {
    if(!add(explicit_bytes,bytes,err))return false;
    owner.note_copy(bytes);return true;
  }
  bool nested(uint64_t bytes,error& err) noexcept {return add(explicit_bytes,bytes,err);}
};
bool absorb(meter& work,uint64_t amount) noexcept {
  if(work.work>work.limits.work.max_work||amount>work.limits.work.max_work-work.work)
    return fail(work.err,errc::overflow,work.work,"retained chart nested work exceeds allowance");
  work.work+=amount;return true;
}
bool same_shape(const rs_fold& a,uint64_t ar,const rs_fold& b,uint64_t br,memory_budget& query,
    meter& work,copy_scope& copies,bool& equal) noexcept {
  struct pair {uint64_t a{},b{};};buffer<pair> pending{query,true};equal=false;
  if(!pending.push({ar,br},work.err)||!copies.note(query,sizeof(pair),work.err))return false;
  while(!pending.empty()){
    if(!work.take())return false;
    const auto current=pending[pending.size()-1];pending.pop();
    const auto* x=a.node(current.a);const auto* y=b.node(current.b);
    if(!x||!y)return fail(work.err,errc::invalid_graph,0,"retained chart shape source is unavailable");
    if(x->logical_leaf!=none||y->logical_leaf!=none){if(x->logical_leaf!=y->logical_leaf)return true;continue;}
    uint64_t ac[2]{},bc[2]{};if(!children(a,current.a,ac,work)||!children(b,current.b,bc,work))return false;
    for(unsigned s=0;s<2;++s)
      if(!pending.push({ac[s],bc[s]},work.err)||!copies.note(query,sizeof(pair),work.err))return false;
  }
  equal=true;return work.take(0);
}
}
struct version {
  memory_budget& memory;uint64_t refs{1};configuration cfg{};
  buffer<source_owner*> pins;buffer<const rs_fold*> ordered;buffer<uint64_t> aliases,cuts,postorder;
  source_maps maps;buffer<rs_chart_hierarchy_metrics> hierarchy;
  buffer<family_owner*> families;buffer<fragment_owner*> fragments;fragment_owner* outside{};
  domain binding;uint64_t shape[4]{};
  explicit version(memory_budget& m) noexcept:memory{m},pins{m,true},ordered{m,true},aliases{m,true},cuts{m,true},postorder{m,true},
    maps{m},hierarchy{m,true},families{m,true},fragments{m,true},binding{m}{maps.owns_entries=false;}
  ~version(){
    drop_fragment(outside);
    // Carrier preorder releases parents while every descendant table pin is live.
    for(auto*& fragment:fragments)drop_fragment(fragment);
    for(auto*& family:families)drop_family(family);
    for(auto*& source:pins)drop_source(source);
  }
  // Compiled access seam: conditional control uses exactly these existing
  // fixed-form admission/emission operations, without a second scorer.
  static bool fixed(const rs_fold& value) noexcept {return value.fixed_storage();}
  static bool empty(const rs_fold& value) noexcept {return !value.attempted_;}
  static bool has_backing(const rs_fold& value) noexcept {return bool(value.storage_);}
  static bool uses(const rs_fold& value,const memory_budget* owner) noexcept {
    return value.storage_&&(owner==value.storage_->memory_||owner==value.storage_->observation_owner_->memory_);
  }
  static bool emit(rs_fold& out,const rs_fold& carrier,const rs_materialize_detail::tree& tree,
      const load_options& options,memory_budget& query,meter& work,rs_joint_metrics& report,error& err) noexcept {
    return out.emit_fixed_tree(carrier,tree,options,query,work,report,rs_normalization::explicit_binary,err);
  }
  static void swap(rs_fold& a,rs_fold& b) noexcept {
    ogi::swap(a.storage_,b.storage_);ogi::swap(a.attempted_,b.attempted_);
  }
  bool arrange_maps(meter& work,copy_scope& copies) noexcept {
    maps.ordered=ordered.data();maps.aliases=aliases.data();maps.source_count=ordered.size();
    for(size_t i=0;i<pins.size();++i){
      if(!work.take())return false;
      if(aliases[i]!=i)continue;
      if(!maps.entries.push(&pins[i]->map,work.err)||!maps.keys.push(i,work.err)||
         !copies.note(memory,sizeof(source_map*)+sizeof(uint64_t),work.err))return false;
    }
    return true;
  }
  bool index_source(const rs_fold& input,source_owner*& out,meter& work,copy_scope& copies) const noexcept {
    if(!work.take(2))return false;
    auto* allocation=memory.allocate(sizeof(source_owner),work.err);if(!allocation)return false;
    out=::new(allocation) source_owner{memory};
    if(!out->map.source.share_from(input,work.err)||!copies.note(memory,sizeof(rs_fold*),work.err))return false;
    rs_scaffold_metrics metrics{};const bool walked=walk_tree(out->map.source,out->map.tree,memory,work,metrics);
    return copies.nested(metrics.source_copy_bytes,work.err)&&walked;
  }
  bool set_ports(source_owner& owner,meter& work) noexcept {
    auto& source=owner.map;
    if(!source.ports.resize(size_t(source.source.node_count()),work.err))return false;
    for(auto& value:source.ports){if(!work.take())return false;value=none;}
    for(size_t p=0;p<cuts.size();++p){
      if(!work.take())return false;
      uint64_t found{};
      if(!locate(*ordered[0],cuts[p],source.source,source.tree,found,work))return false;
      if(found==none)return fail(work.err,errc::unsupported,cuts[p],"retained chart donor removes a selected common clade");
      if(source.ports[size_t(found)]!=none)return fail(work.err,errc::invalid_graph,p,"retained chart source repeats a selected clade");
      source.ports[size_t(found)]=p;
    }
    return work.take(0);
  }
  bool build_family(size_t p,memory_budget& query,meter& work,copy_scope& copies) noexcept {
    if(!work.take(2))return false;
    auto* allocation=memory.allocate(sizeof(family_owner),work.err);if(!allocation)return false;
    auto* owner=::new(allocation) family_owner{memory,cfg.number};families[p]=owner;
    if(!copies.note(memory,sizeof(owner),work.err))return false;
    auto limits=cfg.limits;limits.kernel.work.max_work=work.limits.work.max_work-work.work;
    limits.kernel.cancellation=work.limits.cancellation;
    rs_scaffold_metrics report{};const rs_scaffold_part selected{cuts[p],0,0,0};
    const bool bound=rs_part_family::bind_closed_parts(*ordered[0],ordered.data()+1,ordered.size()-1,&selected,1,
      memory,query,limits,owner->binding,report,work.err,nullptr,false);
    work.cancelled=work.cancelled||report.cancelled;
    return copies.nested(report.source_copy_bytes,work.err)&&absorb(work,report.work)&&bound;
  }
  bool assemble(meter& work,copy_scope& copies) noexcept {
    for(size_t p=0;p<families.size();++p){
      if(!work.take())return false;
      const auto& local=families[p]->binding;
      if(local.ports.size()!=1)return fail(work.err,errc::invalid_graph,p,"retained chart family has no unique port");
      auto row=local.ports[0];row.partition_begin=binding.partitions.size();
      if(!binding.ports.push(row,work.err)||!copies.note(memory,sizeof(row),work.err))return false;
      for(const auto& original:local.partitions){
        if(!work.take())return false;
        auto partition=original;
        for(unsigned s=0;s<2;++s){
          partition.begin[s]=binding.options.size();
          for(uint64_t i=0;i<original.count[s];++i){
            if(!work.take()||!binding.options.push(local.options[size_t(original.begin[s]+i)],work.err)||
               !copies.note(memory,sizeof(rs_scaffold_detail::option),work.err))return false;
          }
        }
        if(!binding.partitions.push(partition,work.err)||!copies.note(memory,sizeof(partition),work.err))return false;
      }
    }
    return work.take(0);
  }
  bool compile_fragment(uint64_t p,meter& work,copy_scope& copies) noexcept {
    if(!work.take(2))return false;
    auto* allocation=memory.allocate(sizeof(fragment_owner),work.err);if(!allocation)return false;
    auto* owner=::new(allocation) fragment_owner{memory,cfg.number};
    if(p==none)outside=owner;else fragments[size_t(p)]=owner;
    if(!copies.note(memory,sizeof(owner),work.err))return false;
    auto& data=owner->data;data.fragment_mode=true;data.external_count=cuts.size();
    rs_chart_metrics report{};report.bounds.logical_leaves=ordered[0]->observations().leaf_count();
    bool compiled{};
    if(p==none){
      compiled=context_tree(*maps.entries[0],ordered[0]->root(),none,hierarchy,data,data.root,work,report);
      if(compiled)data.grammar.nodes[size_t(data.root)].output_root=true;
    }else{
      const auto& port=binding.ports[size_t(p)];data.option_base=binding.partitions[size_t(port.partition_begin)].begin[0];
      uint64_t count{};
      for(uint64_t i=0;i<port.partition_count;++i){const auto& part=binding.partitions[size_t(port.partition_begin+i)];
        if(!checked_add(count,part.count[0],count)||!checked_add(count,part.count[1],count))
          return fail(work.err,errc::overflow,p,"retained chart option extent overflows");}
      if(count>__SIZE_MAX__||!data.option_roots.resize(size_t(count),work.err))return false;
      compiled=compile_port(binding,maps,hierarchy,data,p,data.root,work,report);
    }
    if(!copies.nested(report.bounds.source_copy_bytes,work.err)||!compiled)return false;
    // Explicit immutable dependency links qualify tagged local references.
    for(const auto reference:data.grammar.children){
      if(!(reference&external_port))continue;
      if(!work.take())return false;
      const auto child=reference&~external_port;
      if(child>=fragments.size()||!fragments[size_t(child)])
        return fail(work.err,errc::invalid_graph,child,"retained chart child fragment is unavailable");
      auto* dependency=fragments[size_t(child)];bool seen{};
      for(auto* old:owner->dependencies){if(!work.take())return false;if(old==dependency){seen=true;break;}}
      if(!seen){
        if(!ogi::confined_ref_count_ops::try_retain(dependency->refs))
          return fail(work.err,errc::resource_limit,child,"retained chart dependency reference limit reached");
        if(!owner->dependencies.push(dependency,work.err)){drop_fragment(dependency);return false;}
        if(!copies.note(memory,sizeof(dependency),work.err))return false;
      }
    }
    if(!validate_fragment(*owner,cuts.size(),p==none,work))return false;
    data.option_roots=buffer<uint64_t>{memory,true};
    return work.take(0);
  }
  bool summarize(meter& work) noexcept {
    for(size_t i=0;i<=fragments.size();++i){
      if(!work.take())return false;
      const auto* owner=i==fragments.size()?outside:fragments[i];
      if(!owner)return fail(work.err,errc::invalid_graph,i,"retained chart fragment set is incomplete");
      const auto& data=owner->data.grammar;const uint64_t values[]{data.nodes.size(),data.partitions.size(),data.slots.size(),data.children.size()};
      for(unsigned n=0;n<4;++n)if(!checked_add(shape[n],values[n],shape[n]))
        return fail(work.err,errc::overflow,i,"retained chart compiled shape overflows");
    }
    return work.take(0);
  }
};
bool version_policy::try_retain(version* value) noexcept {
  return ogi::confined_ref_count_ops::try_retain(value->refs);
}
void version_policy::release(version* value) noexcept {
  if(!ogi::confined_ref_count_ops::release_last(value->refs))return;
  auto& memory=value->memory;value->~version();memory.deallocate(value);
}
void describe(const version& value,rs_chart_builder_metrics& report) noexcept {
  report={value.cfg.number,value.cfg.donors,value.cuts.size(),value.binding.partitions.size(),value.binding.options.size(),
    value.shape[0],value.shape[1],value.shape[2],value.shape[3],value.memory.current(),value.memory.peak(),true};
}
configuration config(const version& value) noexcept {return value.cfg;}
void roster(const version& value,const rs_fold* const*& ordered,const uint64_t*& aliases,size_t& count) noexcept {
  ordered=value.ordered.data();aliases=value.aliases.data();count=value.ordered.size();
}
bool port(const version& value,uint64_t p,rs_chart_builder_port_metrics& report,error& err) noexcept {
  if(p>=value.cuts.size())return fail(err,errc::invalid_graph,p,"retained chart port ordinal is unavailable");
  const auto& row=value.binding.ports[size_t(p)];const auto& hierarchy=value.hierarchy[size_t(p)];uint64_t options{};
  const auto& local=value.families[size_t(p)]->binding;
  for(const auto& partition:local.partitions)options+=partition.count[0]+partition.count[1];
  report={p,value.cuts[size_t(p)],hierarchy.parent,hierarchy.depth,row.leaves,row.partition_count,options,row.derivations,
    value.families[size_t(p)]->revision,value.fragments[size_t(p)]->revision};return true;
}
bool fragment(const version& value,uint64_t p,uint64_t (&out)[4],error& err) noexcept {
  if(p>value.fragments.size())return fail(err,errc::invalid_graph,p,"retained chart fragment ordinal is unavailable");
  const auto& data=(p==value.fragments.size()?value.outside:value.fragments[size_t(p)])->data.grammar;
  out[0]=data.nodes.size();out[1]=data.partitions.size();out[2]=data.slots.size();out[3]=data.children.size();return true;
}
bool lineage(version& value,uint64_t initial,uint64_t number,const rs_chart_builder_port_metrics* rows,size_t count,error& err) noexcept {
  if(!initial||initial>value.cfg.donors||number!=1+value.cfg.donors-initial||count!=value.cuts.size()||(count&&!rows))
    return fail(err,errc::malformed,0,"retained chart manifest lineage differs");
  for(size_t p=0;p<count;++p)
    if(!rows[p].family_revision||rows[p].family_revision>rows[p].compiled_revision||rows[p].compiled_revision>number)
      return fail(err,errc::malformed,p,"retained chart manifest revision is invalid");
  value.cfg.initial_donors=initial;value.cfg.number=number;
  for(size_t p=0;p<count;++p){value.families[p]->revision=rows[p].family_revision;value.fragments[p]->revision=rows[p].compiled_revision;}
  value.outside->revision=number;return true;
}
void restore_ceiling(version& value,rs_part_family_limits limits) noexcept {
  value.cfg.limits=limits;value.cfg.limits.kernel.cancellation={};
}
bool create(version_owner& out,const rs_fold& carrier,const rs_fold* const* donors,size_t count,const uint64_t* supplied_aliases,
    rs_chart_band band,memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  rs_envelope_limits allowance{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
    .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
  meter work{allowance,report.work,report.cancelled,err};copy_scope copies{memory,query,report};
  version_owner staged{};
  const bool ready=[&]() noexcept {
    {
      phase_scope phase{report.work,report.compatibility_work};
      if(!carrier.observations().class_count()||carrier.observations().class_count()>limits.kernel.max_classes)
        return fail(err,errc::resource_limit,0,"retained chart complete pattern domain exceeds its cap");
      for(size_t i=0;i<count;++i){
        if(!work.take())return false;
        rs_compat_metrics checked{};
        const bool compatible=carrier.compatible_with(*donors[i],query,{allowance.work.max_work-report.work},checked,err);
        if(!absorb(work,checked.work)||!compatible||!work.take(0))return false;
        if(!checked.compatible)return fail(err,errc::unsupported,i,"retained chart source observations or policy differ");
      }
    }
    {
      phase_scope phase{report.work,report.control_work};if(!work.take(2))return false;
      auto* allocation=memory.allocate(sizeof(version),err);if(!allocation)return false;
      staged.reset_adopt(::new(allocation) version{memory});
      staged->cfg={band,limits,count,count,1,memory.limit()};staged->cfg.limits.kernel.cancellation={};
      if(!staged->pins.reserve(count+1,err)||!staged->ordered.reserve(count+1,err)||!staged->aliases.resize(count+1,err))return false;
    }
    {
      phase_scope phase{report.work,report.index_work};
      for(size_t i=0;i<=count;++i){
        if(!work.take())return false;
        const auto& source=i?*donors[i-1]:carrier;
        uint64_t representative=i;
        if(supplied_aliases){
          representative=supplied_aliases[i];
          if(representative>i||supplied_aliases[size_t(representative)]!=representative)
            return fail(err,errc::malformed,i,"retained chart source alias is not canonical");
        }else for(size_t earlier=0;earlier<i;++earlier){
          if(!work.take())return false;
          if(staged->ordered[earlier]->shares_backing(source)){representative=staged->aliases[earlier];break;}
        }
        source_owner* owner{};
        if(representative<i){owner=staged->pins[size_t(representative)];
          if(!ogi::confined_ref_count_ops::try_retain(owner->refs))
            return fail(err,errc::resource_limit,i,"retained chart source reference limit reached");}
        else if(!staged->index_source(source,owner,work,copies)){drop_source(owner);return false;}
        if(!staged->pins.push(owner,err)){drop_source(owner);return false;}
        if(!staged->ordered.push(&owner->map.source,err))return false;
        staged->aliases[i]=representative;
        if(!copies.note(memory,sizeof(source_owner*)+sizeof(rs_fold*)+sizeof(uint64_t),err))return false;
        if(representative==i)++report.new_source_maps;
      }
      if(!staged->arrange_maps(work,copies))return false;
    }
    {
      phase_scope phase{report.work,report.selection_work};buffer<uint64_t> indices{query,true};
      for(size_t i=0;i<staged->ordered.size();++i){
        uint64_t mapped=none;
        for(size_t j=0;j<staged->maps.keys.size();++j){if(!work.take())return false;if(staged->maps.keys[j]==staged->aliases[i]){mapped=j;break;}}
        if(mapped==none||!indices.push(mapped,err)||!copies.note(query,sizeof(mapped),err))return false;
      }
      rs_scaffold_metrics selected{};uint64_t candidates{},ports{};
      const bool collected=collect_common(carrier,staged->maps,indices,count,band,staged->cuts,work,selected,candidates,ports);
      if(!copies.nested(selected.source_copy_bytes,err)||!collected)return false;
      for(size_t i=0;i<staged->pins.size();++i)if(staged->aliases[i]==i&&!staged->set_ports(*staged->pins[i],work))return false;
      if(!staged->families.resize(staged->cuts.size(),err)||!staged->fragments.resize(staged->cuts.size(),err))return false;
    }
    {
      phase_scope phase{report.work,report.family_work};
      for(size_t p=0;p<staged->cuts.size();++p){if(!staged->build_family(p,query,work,copies))return false;++report.rebuilt_families;}
      if(!staged->assemble(work,copies))return false;
    }
    {
      phase_scope phase{report.work,report.compile_work};rs_chart_metrics metrics{};
      metrics.bounds.logical_leaves=staged->ordered[0]->observations().leaf_count();
      if(!make_hierarchy(staged->binding,staged->maps,staged->hierarchy,work,metrics)||
         !copies.nested(metrics.bounds.source_copy_bytes,err))return false;
      for(const auto id:staged->maps.entries[0]->tree.postorder){
        const auto p=staged->maps.entries[0]->ports[size_t(id)];if(p==none)continue;
        if(!work.take()||!staged->postorder.push(p,err)||!copies.note(memory,sizeof(p),err)||
           !staged->compile_fragment(p,work,copies))return false;
        ++report.rebuilt_ports;
      }
      if(!staged->compile_fragment(none,work,copies)||!staged->summarize(work))return false;
      report.root_rebuilt=true;report.compiled_nodes_new=staged->shape[0];report.changed_ports=staged->cuts.size();
    }
    {phase_scope phase{report.work,report.control_work};if(!work.take())return false;}
    return true;
  }();
  if(!ready){staged.clear();return false;}
  out=ogi::move(staged);return true;
}
bool append(version_owner& out,const version& previous,const rs_fold& incoming,memory_budget& query,rs_context_limits requested,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  auto limits=requested;
  if(limits.work.max_work>previous.cfg.limits.kernel.work.max_work)limits.work=previous.cfg.limits.kernel.work;
  if(limits.max_classes>previous.cfg.limits.kernel.max_classes)limits.max_classes=previous.cfg.limits.kernel.max_classes;
  if(limits.tile_classes>previous.cfg.limits.kernel.tile_classes)limits.tile_classes=previous.cfg.limits.kernel.tile_classes;
  rs_envelope_limits allowance{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{allowance,report.work,report.cancelled,err};copy_scope copies{previous.memory,query,report};
  source_owner* added{};version_owner staged{};
  const bool ready=[&]() noexcept {
    {
      phase_scope phase{report.work,report.compatibility_work};if(!work.take())return false;
      if(previous.ordered[0]->observations().class_count()>limits.max_classes)
        return fail(err,errc::resource_limit,0,"retained chart append pattern cap reached");
      rs_compat_metrics checked{};
      const bool compatible=previous.ordered[0]->compatible_with(incoming,query,{allowance.work.max_work-report.work},checked,err);
      if(!absorb(work,checked.work)||!compatible||!work.take(0))return false;
      if(!checked.compatible)return fail(err,errc::unsupported,0,"retained chart donor observations or policy differ");
    }
    {
      phase_scope phase{report.work,report.index_work};
      // Only incoming topology is indexed. No retained source is walked again.
      if(!previous.index_source(incoming,added,work,copies))return false;
      report.new_source_maps=1;report.reused_source_maps=previous.maps.entries.size();
      if(!added->map.ports.resize(size_t(incoming.node_count()),err))return false;
      for(auto& port:added->map.ports){if(!work.take())return false;port=none;}
      for(size_t p=0;p<previous.cuts.size();++p){
        if(!work.take())return false;
        uint64_t found{};
        if(!locate(*previous.ordered[0],previous.cuts[p],incoming,added->map.tree,found,work))return false;
        if(found==none)return fail(err,errc::unsupported,previous.cuts[p],"retained chart donor removes a selected common clade");
        added->map.ports[size_t(found)]=p;
      }
    }
    buffer<uint8_t> dirty{query,true},closure{query,true};
    {
      phase_scope phase{report.work,report.delta_work};
      for(const auto* source:previous.maps.entries){
        bool equal{};
        if(!same_shape(source->source,source->source.root(),incoming,incoming.root(),query,work,copies,equal))return false;
        if(equal){
          report.whole_duplicate=true;report.reused_ports=report.reused_families=previous.cuts.size();
          report.compiled_nodes_shared=previous.shape[0];return work.take(0);
        }
      }
      if(previous.cfg.donors>=64||previous.cfg.donors>=previous.cfg.limits.max_sources)
        return fail(err,errc::resource_limit,previous.cfg.donors,"retained chart donor cap reached");
      if(!dirty.resize(previous.cuts.size(),err)||!closure.resize(previous.cuts.size(),err))return false;
      for(size_t p=0;p<previous.cuts.size();++p){
        if(!work.take())return false;
        uint64_t found{};
        if(!locate(*previous.ordered[0],previous.cuts[p],incoming,added->map.tree,found,work))return false;
        uint64_t candidate[2]{};if(found==none||!children(incoming,found,candidate,work))return false;
        const auto& family=previous.families[p]->binding;bool matched_partition{};bool changed{};
        for(const auto& partition:family.partitions){
          if(!work.take())return false;
          bool members_match=true;
          for(unsigned s=0;s<2;++s){
            const auto& first=family.options[size_t(partition.begin[s])];bool equal{};
            if(!same_clade(*first.source,first.node,incoming,candidate[s],equal,work))return false;
            members_match=members_match&&equal;
          }
          if(!members_match)continue;
          matched_partition=true;
          for(unsigned s=0;s<2;++s){
            bool found_option{};
            for(uint64_t a=0;a<partition.count[s];++a){
              const auto& option=family.options[size_t(partition.begin[s]+a)];bool equal{};
              if(!same_shape(*option.source,option.node,incoming,candidate[s],query,work,copies,equal))return false;
              if(equal){found_option=true;break;}
            }
            changed=changed||!found_option;
          }
          break;
        }
        dirty[p]=uint8_t(changed||!matched_partition);
        if(dirty[p]){
          ++report.changed_ports;auto ancestor=uint64_t(p);size_t steps{};
          while(ancestor!=none){
            if(!work.take())return false;
            if(ancestor>=closure.size()||++steps>closure.size())return fail(err,errc::invalid_graph,ancestor,"retained chart ancestor closure is invalid");
            closure[size_t(ancestor)]=1;ancestor=previous.hierarchy[size_t(ancestor)].parent;
          }
        }
      }
    }
    {
      phase_scope phase{report.work,report.control_work};if(!work.take(2))return false;
      uint64_t next{};if(!checked_add(previous.cfg.number,1,next))return fail(err,errc::overflow,0,"retained chart version overflows");
      auto* allocation=previous.memory.allocate(sizeof(version),err);if(!allocation)return false;
      staged.reset_adopt(::new(allocation) version{previous.memory});staged->cfg=previous.cfg;
      staged->cfg.number=next;++staged->cfg.donors;
      if(!staged->pins.reserve(previous.pins.size()+1,err)||!staged->ordered.reserve(previous.ordered.size()+1,err)||
         !staged->aliases.resize(previous.aliases.size()+1,err)||!staged->cuts.resize(previous.cuts.size(),err)||
         !staged->hierarchy.resize(previous.hierarchy.size(),err)||!staged->postorder.resize(previous.postorder.size(),err)||
         !staged->families.resize(previous.families.size(),err)||!staged->fragments.resize(previous.fragments.size(),err))return false;
      for(size_t i=0;i<previous.pins.size();++i){
        if(!work.take())return false;
        auto* owner=previous.pins[i];
        if(!ogi::confined_ref_count_ops::try_retain(owner->refs))
          return fail(err,errc::resource_limit,i,"retained chart source reference limit reached");
        if(!staged->pins.push(owner,err)){drop_source(owner);return false;}
        if(!staged->ordered.push(previous.ordered[i],err))return false;
        staged->aliases[i]=previous.aliases[i];
        if(!copies.note(previous.memory,sizeof(source_owner*)+sizeof(rs_fold*)+sizeof(uint64_t),err))return false;
      }
      auto* incoming_owner=added;
      if(!staged->pins.push(incoming_owner,err))return false;
      added=nullptr;
      if(!staged->ordered.push(&incoming_owner->map.source,err))return false;
      staged->aliases[staged->aliases.size()-1]=staged->aliases.size()-1;
      if(!copies.note(previous.memory,sizeof(source_owner*)+sizeof(rs_fold*)+sizeof(uint64_t),err)||!staged->arrange_maps(work,copies))return false;
      for(size_t p=0;p<previous.cuts.size();++p){
        if(!work.take())return false;
        staged->cuts[p]=previous.cuts[p];staged->hierarchy[p]=previous.hierarchy[p];
        staged->postorder[p]=previous.postorder[p];
        if(!copies.note(previous.memory,2*sizeof(uint64_t)+sizeof(rs_chart_hierarchy_metrics),err))return false;
        if(!dirty[p]){auto* family=previous.families[p];
          if(!ogi::confined_ref_count_ops::try_retain(family->refs))
            return fail(err,errc::resource_limit,p,"retained chart family reference limit reached");
          staged->families[p]=family;++report.reused_families;
          if(!copies.note(previous.memory,sizeof(family_owner*),err))return false;}
        if(!closure[p]){auto* fragment=previous.fragments[p];
          if(!ogi::confined_ref_count_ops::try_retain(fragment->refs))
            return fail(err,errc::resource_limit,p,"retained chart fragment reference limit reached");
          staged->fragments[p]=fragment;++report.reused_ports;
          if(!copies.note(previous.memory,sizeof(fragment_owner*),err))return false;}
      }
    }
    {
      phase_scope phase{report.work,report.family_work};
      for(size_t p=0;p<dirty.size();++p)if(dirty[p]){
        if(!staged->build_family(p,query,work,copies))return false;
        ++report.rebuilt_families;
      }
      if(!staged->assemble(work,copies))return false;
    }
    {
      phase_scope phase{report.work,report.compile_work};
      for(const auto p:staged->postorder)if(closure[size_t(p)]){
        if(!staged->compile_fragment(p,work,copies))return false;
        ++report.rebuilt_ports;
        report.compiled_nodes_new+=staged->fragments[size_t(p)]->data.grammar.nodes.size();
      }
      if(report.changed_ports){
        if(!staged->compile_fragment(none,work,copies))return false;
        report.root_rebuilt=true;
        report.compiled_nodes_new+=staged->outside->data.grammar.nodes.size();
      }else{auto* outside=previous.outside;
        if(!ogi::confined_ref_count_ops::try_retain(outside->refs))
          return fail(err,errc::resource_limit,0,"retained chart outside reference limit reached");
        staged->outside=outside;
        if(!copies.note(previous.memory,sizeof(fragment_owner*),err))return false;}
      if(!staged->summarize(work))return false;
      report.compiled_nodes_shared=staged->shape[0]-report.compiled_nodes_new;
    }
    {phase_scope phase{report.work,report.control_work};if(!work.take())return false;}
    report.source_added=report.changed=true;report.domain_grew=report.changed_ports!=0;return true;
  }();
  drop_source(added);
  if(!ready){staged.clear();return false;}
  out=ogi::move(staged);return true;
}
// Flatten/link already compiled immutable records into one private mutable
// conditioning query. This copies records; it never walks donor subtrees or
// invokes compile_port/context_tree/family preparation.
bool project(const version& value,domain& bound,source_maps& maps,
    buffer<rs_chart_hierarchy_metrics>& hierarchy,chart_query& data,meter& work,rs_chart_metrics& report) noexcept {
  auto& accounting=report.bounds;
  const auto copied_record=[&](memory_budget& owner,uint64_t bytes) noexcept {
    return copied(owner,bytes,accounting,work.err);
  };
  maps.owns_entries=false;
  for(size_t i=0;i<value.maps.entries.size();++i){
    if(!work.take()||!maps.entries.push(value.maps.entries[i],work.err)||!maps.keys.push(value.maps.keys[i],work.err)||
       !copied_record(maps.memory,sizeof(source_map*)+sizeof(uint64_t)))return false;
  }
  for(const auto& row:value.binding.ports)
    if(!work.take()||!bound.ports.push(row,work.err)||!copied_record(bound.memory,sizeof(row)))return false;
  for(const auto& row:value.binding.partitions)
    if(!work.take()||!bound.partitions.push(row,work.err)||!copied_record(bound.memory,sizeof(row)))return false;
  for(const auto& row:value.binding.options)
    if(!work.take()||!bound.options.push(row,work.err)||!copied_record(bound.memory,sizeof(row)))return false;
  for(const auto& row:value.hierarchy)
    if(!work.take()||!hierarchy.push(row,work.err)||!copied_record(maps.memory,sizeof(row)))return false;
  if(!data.port_nodes.resize(value.cuts.size(),work.err)||!data.option_maps.resize(bound.options.size(),work.err))return false;
  for(auto& id:data.port_nodes){if(!work.take())return false;id=none;}
  for(size_t option=0;option<bound.options.size();++option){
    bool found{};
    for(size_t i=0;i<maps.entries.size();++i){
      if(!work.take())return false;
      if(maps.matches(i,*bound.options[option].source)){data.option_maps[option]=i;found=true;break;}
    }
    if(!found)return fail(work.err,errc::invalid_graph,option,"retained chart option lost its source map");
  }
  auto& target=data.grammar;
  const auto append=[&](const fragment_owner& fragment,uint64_t port) noexcept {
    const auto& input=fragment.data.grammar;
    const uint64_t node_base=target.nodes.size(),partition_base=target.partitions.size(),
      slot_base=target.slots.size(),child_base=target.children.size();
    for(const auto& original:input.partitions){
      if(!work.take())return false;
      auto row=original;row.slots_begin+=slot_base;
      if(!target.partitions.push(row,work.err)||!copied_record(target.memory,sizeof(row)))return false;
    }
    for(const auto& original:input.slots){
      if(!work.take())return false;
      auto row=original;row.children_begin+=child_base;
      if(!target.slots.push(row,work.err)||!copied_record(target.memory,sizeof(row)))return false;
    }
    for(const auto original:input.children){
      if(!work.take())return false;
      uint64_t child{};
      if(original&external_port){
        const auto p=original&~external_port;
        if(p>=data.port_nodes.size()||data.port_nodes[size_t(p)]==none)
          return fail(work.err,errc::invalid_graph,p,"retained chart projection dependency is unavailable");
        child=data.port_nodes[size_t(p)];++report.child_references;
      }else{
        if(original>=input.nodes.size())return fail(work.err,errc::invalid_graph,original,"retained chart local dependency is invalid");
        child=node_base+original;
      }
      if(!target.children.push(child,work.err)||!copied_record(target.memory,sizeof(child)))return false;
    }
    for(size_t i=0;i<input.nodes.size();++i){
      if(!work.take())return false;
      auto row=input.nodes[i];
      row.partitions_begin+=partition_base;row.children_begin+=child_base;
      if(!target.nodes.push(row,work.err)||!target.order.push(node_base+i,work.err)||
         !copied_record(target.memory,sizeof(row)+sizeof(uint64_t)))return false;
    }
    if(fragment.data.root>=input.nodes.size())return fail(work.err,errc::invalid_graph,port,"retained chart fragment root is invalid");
    if(port==none)data.root=node_base+fragment.data.root;
    else{data.port_nodes[size_t(port)]=node_base+fragment.data.root;hierarchy[size_t(port)].compiled_node=data.port_nodes[size_t(port)];}
    return true;
  };
  for(const auto p:value.postorder)if(!append(*value.fragments[size_t(p)],p))return false;
  if(!append(*value.outside,none)||!target.seeds.push(data.root,work.err)||!copied_record(target.memory,sizeof(uint64_t)))return false;
  accounting.requested_identity=accounting.count_available=true;accounting.derivations=1;
  accounting.part_count=accounting.parts_completed=bound.ports.size();accounting.source_count=value.cfg.donors;
  accounting.partitions=bound.partitions.size();accounting.slot_options=bound.options.size();accounting.domain_complete=true;
  for(const auto& port:bound.ports)if(accounting.count_available){
    if(!work.take())return false;
    uint64_t product{};
    if(checked_mul(accounting.derivations,port.derivations,product))accounting.derivations=product;
    else{accounting.count_available=false;accounting.derivations=0;}
  }
  report.source_maps=maps.entries.size();report.carrier_nodes=value.ordered[0]->node_count();
  for(const auto* source:maps.entries)report.source_map_nodes+=source->tree.postorder.size();
  report.source_map_matches=value.cuts.size()*maps.entries.size();
  report.common_ports=report.candidates=value.cuts.size();report.selection_completed=true;
  report.context_nodes=target.nodes.size()-value.cuts.size();
  report.max_depth=report.maximal_ports=report.nested_ports=report.covered_leaves=0;
  for(size_t p=0;p<hierarchy.size();++p){
    const auto& row=hierarchy[p];if(row.depth>report.max_depth)report.max_depth=row.depth;
    if(row.parent==none){++report.maximal_ports;report.covered_leaves+=bound.ports[p].leaves;}else ++report.nested_ports;
  }
  report.outside_leaves=accounting.logical_leaves-report.covered_leaves;
  return validate_chart(data,work,report);
}
} // namespace rs_chart_builder_detail
bool rs_part_family::collect_chart_common_clades(const rs_fold& carrier,const rs_fold* const* sources,size_t count,
    rs_chart_band band,memory_budget& query_memory,rs_part_family_limits limits,buffer<uint64_t>& cuts,
    rs_chart_common_metrics& report,error& err) noexcept {
  report={};report.source_count=count;cuts.clear();
  rs_envelope_limits numerical{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
    .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};rs_scaffold_metrics copies{};
  source_maps maps{query_memory};buffer<uint64_t> indices{query_memory,true};
  const bool complete=[&]() noexcept {
    const auto begin=report.work;const bool controlled=work.take();report.control_work=report.work-begin;
    if(!controlled)return false;
    if(!band.min_leaves||band.min_leaves>band.max_leaves)
      return fail(err,errc::malformed,0,"RS common collection needs a positive inclusive band");
    const rs_part_family_limits ceiling{};
    if(count>64||count>limits.max_sources||count>ceiling.max_sources)
      return fail(err,errc::resource_limit,count,"RS common collection source limit reached");
    if(count&&!sources)return fail(err,errc::invalid_graph,0,"RS common source span is unavailable");
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS common collection needs fixed sources");
      if(&query_memory==source.storage_->memory_||&query_memory==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS common query aliases a source backing");
      return true;
    };
    if(!guard(carrier))return false;
    const auto guard_begin=report.work;
    const bool guarded=[&]() noexcept {
      for(size_t i=0;i<count;++i){
        if(!work.take())return false;
        if(!sources[i])return fail(err,errc::invalid_graph,i,"RS common source is unavailable");
        if(!guard(*sources[i]))return false;
      }
      return true;
    }();
    report.control_work+=report.work-guard_begin;if(!guarded)return false;
    report.classes=carrier.observations().class_count();report.sites=carrier.observations().site_count();
    report.logical_leaves=carrier.observations().leaf_count();
    if(!report.classes||report.classes>numerical.max_classes)
      return fail(err,errc::resource_limit,report.classes,"RS common collection class limit reached");
    // Rebind the value output to this explicit query owner; no borrowed source
    // storage or caller-selected unrelated buffer budget can become the list.
    cuts=buffer<uint64_t>{query_memory,true};
    const auto compatibility_begin=report.work;
    const bool compatible=[&]() noexcept {
      for(size_t i=0;i<count;++i){
        if(!work.take())return false;
        ++report.compatibility_checks;rs_compat_metrics comparison{};
        const bool checked=carrier.compatible_with(*sources[i],query_memory,
          {numerical.work.max_work-report.work},comparison,err);
        if(!add(report.work,comparison.work,err)||!checked||!work.take(0))return false;
        if(!comparison.compatible)return fail(err,errc::unsupported,i,"RS common source observations or policy differ");
      }
      return true;
    }();
    report.compatibility_work=report.work-compatibility_begin;if(!compatible)return false;
    report.observations_compatible=true;
    const auto map_begin=report.work;
    const bool mapped=[&]() noexcept {
      for(size_t i=0;i<=count;++i){
        if(!work.take())return false;
        const auto& source=i?*sources[i-1]:carrier;uint64_t index{};
        if(!maps.include(source,index,work,copies)||!indices.push(index,err)||!copied(query_memory,sizeof(index),copies,err))return false;
      }
      return work.take(0);
    }();
    report.map_work=report.work-map_begin;if(!mapped)return false;
    const auto selection_begin=report.work;
    const bool selected=collect_common(carrier,maps,indices,count,band,cuts,work,copies,report.candidates,report.common_ports);
    report.selection_work=report.work-selection_begin;return selected;
  }();
  report.source_maps=maps.entries.size();
  for(const auto* source:maps.entries)report.mapped_nodes+=source->tree.postorder.size();
  report.source_copy_bytes=copies.source_copy_bytes;report.completed=complete;
  if(complete)report.status=rs_status::complete;
  else{cuts.clear();report.status=err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;}
  return complete;
}

bool rs_part_family::inspect_chart_source(const rs_fold& carrier,const rs_fold* const* old_sources,size_t old_source_count,
    const rs_fold& incoming,rs_chart_band band,memory_budget& query_memory,rs_part_family_limits limits,
    rs_chart_source_metrics& report,error& err) noexcept {
  report={};report.min_leaves=band.min_leaves;report.max_leaves=band.max_leaves;report.source_count=old_source_count;
  rs_envelope_limits numerical{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
    .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};rs_scaffold_metrics copies{};
  source_maps maps{query_memory};buffer<uint64_t> indices{query_memory,true},common{query_memory,true};
  const bool inspected=[&]() noexcept {
    const auto begin=report.work;const bool controlled=work.take();report.control_work=report.work-begin;
    if(!controlled)return false;
    if(!band.min_leaves||band.min_leaves>band.max_leaves)
      return fail(err,errc::malformed,0,"RS chart source needs a positive inclusive band");
    const rs_part_family_limits ceiling{};
    if(old_source_count>64||old_source_count>limits.max_sources||old_source_count>ceiling.max_sources)
      return fail(err,errc::resource_limit,old_source_count,"RS chart source roster exceeds its limit");
    if(old_source_count&&!old_sources)return fail(err,errc::invalid_graph,0,"RS chart source roster is unavailable");
    const auto guard=[&](const rs_fold& source) noexcept {
      if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS chart admission needs ready fixed sources");
      if(&query_memory==source.storage_->memory_||&query_memory==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"RS chart admission query aliases a source backing");
      return true;
    };
    if(!guard(carrier)||!guard(incoming))return false;
    const auto guard_begin=report.work;
    const bool guarded=[&]() noexcept {
      for(size_t i=0;i<old_source_count;++i){
        if(!work.take())return false;
        if(!old_sources[i])return fail(err,errc::invalid_graph,i,"RS chart prior source is unavailable");
        if(!guard(*old_sources[i]))return false;
      }
      return true;
    }();
    report.control_work+=report.work-guard_begin;if(!guarded)return false;
    report.classes=carrier.observations().class_count();report.sites=carrier.observations().site_count();
    report.logical_leaves=carrier.observations().leaf_count();
    if(!report.classes||report.classes>numerical.max_classes)
      return fail(err,errc::resource_limit,report.classes,"RS chart admission exceeds the complete class allowance");
    const auto compatibility_begin=report.work;bool compatible=true;
    const bool compared=[&]() noexcept {
      for(size_t i=0;i<=old_source_count;++i){
        if(!work.take())return false;
        const auto& source=i<old_source_count?*old_sources[i]:incoming;
        ++report.compatibility_checks;rs_compat_metrics comparison{};
        const bool checked=carrier.compatible_with(source,query_memory,{numerical.work.max_work-report.work},comparison,err);
        if(!add(report.work,comparison.work,err)||!checked||!work.take(0))return false;
        if(!comparison.compatible){report.incompatible_source=i+1;compatible=false;return true;}
      }
      return true;
    }();
    report.compatibility_work=report.work-compatibility_begin;
    if(!compared)return false;
    if(!compatible)return work.take(0);
    report.observations_compatible=true;
    const auto map_begin=report.work;
    const bool mapped=[&]() noexcept {
      for(size_t i=0;i<old_source_count+2;++i){
        if(!work.take())return false;
        const auto& source=!i?carrier:i<=old_source_count?*old_sources[i-1]:incoming;uint64_t index{};
        if(!maps.include(source,index,work,copies)||!indices.push(index,err)||!copied(query_memory,sizeof(index),copies,err))return false;
      }
      return work.take(0);
    }();
    report.map_work=report.work-map_begin;if(!mapped)return false;
    const auto selection_begin=report.work;
    const bool selected=collect_common(carrier,maps,indices,old_source_count,band,common,work,copies,report.candidates,report.common_ports);
    report.selection_work=report.work-selection_begin;if(!selected)return false;
    report.selection_completed=true;const auto& added=*maps.entries[size_t(indices[old_source_count+1])];
    const auto preservation_begin=report.work;
    const bool preserved=[&]() noexcept {
      for(const auto cut:common){
        if(!work.take())return false;
        uint64_t found{};if(!locate(carrier,cut,added.source,added.tree,found,work))return false;
        if(found==none){report.missing_cut=cut;return true;}
        ++report.preserved_ports;
      }
      return work.take(0);
    }();
    report.preservation_work=report.work-preservation_begin;if(!preserved)return false;
    if(report.missing_cut!=none)return work.take(0);
    report.preservation_completed=true;
    const auto duplicate_begin=report.work;uint64_t duplicate=none;
    const bool compared_wholes=[&]() noexcept {
      struct pair {uint64_t left{},right{};};buffer<pair> pending{query_memory,true};
      for(size_t i=0;i<=old_source_count;++i){
        if(!work.take())return false;
        const auto& source=*maps.entries[size_t(indices[i])];
        if(source.tree.postorder.size()!=added.tree.postorder.size())continue;
        uint64_t visited{};bool equal=true;
        if(!pending.push({source.source.root(),added.source.root()},err)||!copied(query_memory,sizeof(pair),copies,err))return false;
        while(!pending.empty()){
          if(!work.take())return false;
          const auto value=pending[pending.size()-1];pending.pop();
          if(++visited>source.tree.postorder.size())return fail(err,errc::invalid_graph,visited,"RS chart whole comparison repeats forms");
          const auto* a=source.source.node(value.left);const auto* b=added.source.node(value.right);
          if(!a||!b)return fail(err,errc::invalid_graph,0,"RS chart whole comparison lost a source form");
          if(a->logical_leaf!=b->logical_leaf){equal=false;break;}
          if(a->logical_leaf!=none)continue;
          uint64_t left[2]{},right[2]{};
          if(!children(source.source,value.left,left,work)||!children(added.source,value.right,right,work))return false;
          for(unsigned s=0;s<2;++s)
            if(!pending.push({left[s],right[s]},err)||!copied(query_memory,sizeof(pair),copies,err))return false;
        }
        while(!pending.empty()){if(!work.take())return false;pending.pop();}
        if(equal){
          if(visited!=source.tree.postorder.size())return fail(err,errc::invalid_graph,visited,"RS chart whole comparison omitted forms");
          duplicate=i;break;
        }
      }
      return work.take(0);
    }();
    report.duplicate_work=report.work-duplicate_begin;if(!compared_wholes)return false;
    report.whole_duplicate=duplicate!=none;report.duplicate_source=duplicate;report.admissible=true;return true;
  }();
  report.source_maps=maps.entries.size();for(const auto* source:maps.entries)report.mapped_nodes+=source->tree.postorder.size();
  report.source_copy_bytes=copies.source_copy_bytes;report.completed=inspected;
  if(inspected)report.status=rs_status::complete;
  else{report.admissible=false;report.status=err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;}
  return inspected;
}

struct rs_part_family::chart_fanout_request {
  memory_budget& memory;rs_chart_fanout_metrics& result;rs_chart_fanout_trace* trace{};
  uint64_t max_work{},trace_baseline{};bool trace_ready{};
  chart_fanout_request(memory_budget& owner,rs_chart_fanout_metrics& report,rs_chart_fanout_trace* rows,uint64_t limit) noexcept
    :memory{owner},result{report},trace{rows},max_work{limit}{}
  bool note_copy(uint64_t bytes,error& err) noexcept {
    if(!add(result.extra_copy_bytes,bytes,err))return false;
    memory.note_copy(bytes);return true;
  }
  bool refresh(error& err) noexcept {
    uint64_t prepared{},controlled{};
    if(!checked_add(result.restore_work,result.bound_work,result.child_work)||
       !checked_add(result.parent.work,result.setup_work,prepared)||
       !checked_add(prepared,result.control_work,controlled)||!checked_add(controlled,result.child_work,result.work)||
       !checked_add(result.parent.source_copy_bytes,result.extra_copy_bytes,result.source_copy_bytes))
      return fail(err,errc::overflow,0,"RS chart fanout totals overflow");
    if(!trace_ready)return true;
    uint64_t bytes{};
    if(!checked_mul(trace->children.capacity(),sizeof(rs_chart_child_metrics),bytes)||
       !checked_add(trace->parent.capacity_bytes,bytes,trace->capacity_bytes)||
       !checked_add(trace->parent.copy_bytes,trace->child_copy_bytes,trace->copy_bytes))
      return fail(err,errc::overflow,0,"RS chart fanout trace extent overflows");
    trace->charge_bytes=trace->parent.initial.domain.memory->current()-trace_baseline;
    result.child_trace_rows=trace->children.size();result.trace_copy_bytes=trace->copy_bytes;
    result.trace_capacity_bytes=trace->capacity_bytes;result.trace_charge_bytes=trace->charge_bytes;
    return true;
  }
};

struct rs_part_family::chart_prefix_request {
  struct extent {uint64_t begin{},count{};};
  memory_budget& memory;rs_chart_prefix_metrics& result;rs_chart_prefix_trace* trace{};chart_fanout_request* fanout{};
  buffer<rs_scaffold_part> identity_parts,assigned;
  buffer<extent> ports;buffer<rs_envelope_detail::slot> slots;
  uint64_t trace_baseline{};bool trace_ready{};
  chart_prefix_request(memory_budget& owner,rs_chart_prefix_metrics& report,rs_chart_prefix_trace* rows,chart_fanout_request* siblings=nullptr) noexcept
    :memory{owner},result{report},trace{rows},fanout{siblings},identity_parts{owner,true},assigned{owner,true},ports{owner,true},slots{owner,true}{}
  bool note_copy(uint64_t bytes,error& err) noexcept {
    if(!add(result.extra_copy_bytes,bytes,err))return false;
    memory.note_copy(bytes);return true;
  }
  bool refresh(error& err) noexcept {
    uint64_t initial_setup{},controls{};
    if(!checked_add(result.initial.work,result.setup_work,initial_setup)||
       !checked_add(initial_setup,result.control_work,controls)||!checked_add(controls,result.prefix_work,result.work)||
       !checked_add(result.initial.source_copy_bytes,result.extra_copy_bytes,result.source_copy_bytes))
      return fail(err,errc::overflow,0,"RS chart prefix totals overflow");
    if(!trace_ready)return true;
    uint64_t bytes{};
    if(!checked_mul(trace->assigned.capacity(),sizeof(rs_chart_prefix_port_metrics),bytes)||
       !checked_add(trace->initial.capacity_bytes,bytes,trace->capacity_bytes)||
       !checked_add(trace->initial.copy_bytes,trace->assigned_copy_bytes,trace->copy_bytes))
      return fail(err,errc::overflow,0,"RS chart prefix trace extent overflows");
    trace->charge_bytes=trace->initial.domain.memory->current()-trace_baseline;
    result.trace_copy_bytes=trace->copy_bytes;result.trace_capacity_bytes=trace->capacity_bytes;result.trace_charge_bytes=trace->charge_bytes;
    return true;
  }
};

struct rs_part_family::chart_search_request {
  struct extent {uint64_t begin{},count{};};
  memory_budget& memory;rs_chart_optimize_metrics& result;rs_chart_optimize_trace* trace{};
  buffer<extent> ports;buffer<rs_envelope_detail::slot> slots;
  rs_scaffold_metrics accounting{};
  uint64_t max_work{},trace_baseline{},own_copy_bytes{},extra_verification{},extra_nodes{},extra_members{},extra_topology{};
  bool trace_ready{};
  rs_chart_session_detail::core* resident{};
  chart_search_request(memory_budget& owner,rs_chart_optimize_metrics& report,rs_chart_optimize_trace* rows,uint64_t limit) noexcept
    :memory{owner},result{report},trace{rows},ports{owner,true},slots{owner,true},max_work{limit}{}
  bool note_copy(uint64_t bytes,error& err) noexcept {
    if(!add(own_copy_bytes,bytes,err))return false;
    memory.note_copy(bytes);return true;
  }
  bool refresh(error& err) noexcept {
    result.work=result.initial.work;
    const uint64_t phases[]{result.setup_work,result.control_work,result.restore_work,result.bound_work,result.witness_work};
    for(const auto value:phases)
      if(!add(result.work,value,err))return false;
    if(!checked_add(own_copy_bytes,accounting.source_copy_bytes,result.extra_copy_bytes)||
       !checked_add(result.initial.source_copy_bytes,result.extra_copy_bytes,result.source_copy_bytes)||
       !checked_add(result.initial.bounds.verification_work,extra_verification,result.verification_work)||
       !checked_add(result.initial.bounds.materialized_nodes,extra_nodes,result.materialized_nodes)||
       !checked_add(result.initial.bounds.materialized_clade_members,extra_members,result.materialized_clade_members)||
       !checked_add(result.initial.bounds.topology_copy_bytes,extra_topology,result.topology_copy_bytes))
      return fail(err,errc::overflow,0,"RS chart search accounting overflows");
    if(!trace_ready)return true;
    uint64_t prefix_bytes{},selected_bytes{},copies{};
    if(!checked_mul(trace->prefixes.capacity(),sizeof(rs_chart_search_prefix_metrics),prefix_bytes)||
       !checked_mul(trace->selected.capacity(),sizeof(rs_chart_prefix_port_metrics),selected_bytes)||
       !checked_add(trace->initial.capacity_bytes,prefix_bytes,result.trace_capacity_bytes)||
       !checked_add(result.trace_capacity_bytes,selected_bytes,result.trace_capacity_bytes)||
       !checked_add(trace->initial.copy_bytes,trace->prefix_copy_bytes,copies)||
       !checked_add(copies,trace->selected_copy_bytes,result.trace_copy_bytes))
      return fail(err,errc::overflow,0,"RS chart search trace accounting overflows");
    trace->copy_bytes=result.trace_copy_bytes;trace->capacity_bytes=result.trace_capacity_bytes;
    trace->charge_bytes=trace->initial.domain.memory->current()-trace_baseline;
    result.trace_charge_bytes=trace->charge_bytes;result.prefix_trace_rows=trace->prefixes.size();return true;
  }
};

namespace rs_chart_session_detail {
struct core {
  memory_budget& domain_memory;memory_budget& query_memory;memory_budget& primary;memory_budget& alternate;
  const rs_fold* const* ordered;const uint64_t* aliases;size_t count;
  output_configuration output;rs_chart_session_limits limits;
  rs_chart_optimize_metrics& result;rs_fold& destination;uint64_t& role;
  domain bound;source_maps maps;buffer<rs_chart_hierarchy_metrics> hierarchy;chart_query data;
  buffer<rs_envelope_detail::message> plane;buffer<rs_envelope_detail::cost_row> inside;
  buffer<frame> frames;buffer<rs_scaffold_part> incumbent;size_t depth{};uint64_t width{},cells{};
  rs_part_family::chart_search_request request;
  // Set only while initialize borrows a synchronous execution context; the
  // scope below clears it before any native call can return or persist state.
  rs_chart_execution_detail::context* execution{};
  const rs_chart_builder_detail::version* prepared{};
  uint64_t projection_work{},projection_copy_bytes{};
  core(memory_budget& d,memory_budget& q,memory_budget& p,memory_budget& a,
      const rs_fold* const* roster,const uint64_t* normalized,size_t n,output_configuration o,
      rs_chart_session_limits l,rs_chart_optimize_metrics& r,rs_fold& retained,uint64_t& retained_role) noexcept
    :domain_memory{d},query_memory{q},primary{p},alternate{a},ordered{roster},aliases{normalized},count{n},
     output{o},limits{l},result{r},destination{retained},role{retained_role},bound{d},maps{q,roster,normalized,n},
     hierarchy{q,true},data{q},plane{q,true},inside{q,true},frames{q,true},incumbent{q,true},
     request{q,r,nullptr,l.family.kernel.work.max_work}{request.resident=this;}
  load_options options() const noexcept {
    load_options value{};value.memory=&primary;value.storage=output.storage;value.force_hash_collisions=output.force_hash_collisions;
    value.max_nodes=output.max_nodes;value.max_edges=output.max_edges;return value;
  }
  bool initialize(rs_chart_band,error&,ogi::stop_token) noexcept;
  bool emit(const rs_scaffold_part*,size_t,rs_fold&,const load_options&,rs_limits,uint64_t&,
      rs_score_metrics&,error&,ogi::stop_token) noexcept;
};
struct batch {
  const rs_fold& carrier;domain& bound;source_maps& maps;buffer<rs_chart_hierarchy_metrics>& hierarchy;
  chart_query& data;buffer<rs_envelope_detail::message>& plane;buffer<rs_envelope_detail::cost_row>& inside;
  buffer<frame>& frames;size_t& depth;rs_fold& destination;const load_options& output;memory_budget& query_memory;
  rs_part_family::chart_search_request* search;rs_chart_metrics& report;rs_scaffold_metrics& bounds;
  rs_envelope_limits allowance;uint64_t& extra_work;uint64_t width,cells;core* resident{};
  rs_chart_execution_detail::context* execution{};
  bool run(uint64_t quota,uint64_t& complete_prefixes,error& err) noexcept;
};
}

rs_scaffold_outcome rs_part_family::chart_selected(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* input_parts,size_t input_count,const rs_chart_band* band,rs_fold& destination,
    const load_options& output,memory_budget& memory,memory_budget& query_memory,rs_part_family_limits limits,
    rs_chart_metrics& report,error& err,rs_chart_trace* trace,chart_prefix_request* prefix,chart_search_request* search) noexcept {
  report={};auto& bounds=report.bounds;bounds.source_count=source_count;bounds.part_count=input_count;
  report.selected_by_band=band!=nullptr;
  if(band){report.min_leaves=band->min_leaves;report.max_leaves=band->max_leaves;}
  if(destination.attempted_){bounds.status=rs_status::invalid;
    fail(err,errc::invalid_graph,0,"RS chart output initialized twice");return rs_scaffold_outcome::unavailable;}
  destination.attempted_=true;
  bool trace_ready{},domain_trace_frozen{};uint64_t trace_baseline{};
  const auto refresh=[&]() noexcept {
    report.cancelled=report.cancelled||bounds.cancelled;
    if(!checked_add(report.selection_work,bounds.work,report.work)||
       !checked_add(report.selection_copy_bytes,bounds.source_copy_bytes,report.source_copy_bytes))
      return fail(err,errc::overflow,0,"RS chart phase totals overflow");
    if(!trace_ready)return true;
    auto& domain_trace=trace->domain;uint64_t part_bytes{},partition_bytes{},hierarchy_bytes{};
    if(!checked_mul(domain_trace.parts.capacity(),sizeof(rs_scaffold_part_metrics),part_bytes)||
       !checked_mul(domain_trace.partitions.capacity(),sizeof(rs_scaffold_partition_metrics),partition_bytes)||
       !checked_add(part_bytes,partition_bytes,domain_trace.capacity_bytes)||
       !checked_mul(trace->hierarchy.capacity(),sizeof(rs_chart_hierarchy_metrics),hierarchy_bytes)||
       !checked_add(domain_trace.capacity_bytes,hierarchy_bytes,trace->capacity_bytes)||
       !checked_add(domain_trace.copy_bytes,trace->hierarchy_copy_bytes,trace->copy_bytes))
      return fail(err,errc::overflow,0,"RS chart trace extent overflows");
    if(!domain_trace_frozen)domain_trace.charge_bytes=domain_trace.memory->current()-trace_baseline;
    trace->charge_bytes=domain_trace.memory->current()-trace_baseline;
    bounds.trace_copy_bytes=domain_trace.copy_bytes;bounds.trace_capacity_bytes=domain_trace.capacity_bytes;
    bounds.trace_charge_bytes=domain_trace.charge_bytes;
    report.trace_copy_bytes=trace->copy_bytes;report.trace_capacity_bytes=trace->capacity_bytes;report.trace_charge_bytes=trace->charge_bytes;
    return true;
  };
  const auto failure=[&]() noexcept {
    const bool refreshed=refresh();
    bounds.status=refreshed&&err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    bounds.completed=false;
    if(!bounds.domain_complete){bounds.count_available=false;bounds.derivations=0;}
    if(refreshed&&err.code==errc::resource_limit&&bounds.witness_verified&&destination.usable()){
      bounds.stop_error=err;err={};bounds.outcome=rs_scaffold_outcome::retained_incomplete;
      bounds.equal_bounds=bounds.lower_bound_available&&bounds.lower_bound==bounds.upper_bound;
    }else{
      destination.storage_.clear();
      bounds.outcome=rs_scaffold_outcome::unavailable;
      bounds.witness_verified=bounds.requested_complete=bounds.returned_identity=bounds.equal_bounds=false;
      bounds.upper_bound=bounds.lower_bound=bounds.fixed_total=0;bounds.lower_bound_available=bounds.fixed_complete=false;
      bounds.verification={};
    }
    return bounds.outcome;
  };
  if(!carrier.fixed_storage()){fail(err,errc::unsupported,0,"RS chart needs one ready fixed carrier");return failure();}
  bounds.classes=carrier.observations().class_count();bounds.sites=carrier.observations().site_count();
  bounds.logical_leaves=carrier.observations().leaf_count();
  if((source_count&&!sources)||(!band&&input_count&&!input_parts)){
    fail(err,errc::invalid_graph,0,"RS chart input span is unavailable");return failure();
  }
  if(source_count>64||source_count>limits.max_sources){
    fail(err,errc::resource_limit,source_count,"RS chart source limit reached");return failure();
  }
  if(!output.memory||&memory==&query_memory||output.memory==&memory||output.memory==&query_memory||
     &memory==carrier.storage_->memory_||&query_memory==carrier.storage_->memory_||
     &memory==carrier.storage_->observation_owner_->memory_||&query_memory==carrier.storage_->observation_owner_->memory_||
     output.memory==carrier.storage_->memory_||output.memory==carrier.storage_->observation_owner_->memory_||
     (trace&&(!trace->domain.memory||trace->domain.memory==&memory||trace->domain.memory==&query_memory||trace->domain.memory==output.memory))){
    fail(err,errc::invalid_graph,0,"RS chart needs distinct domain/query/output/trace budgets");return failure();
  }
  for(size_t s=0;s<source_count;++s){
    if(!sources[s]||!sources[s]->fixed_storage()){fail(err,errc::unsupported,s,"RS chart contributor must be fixed");return failure();}
    if(&memory==sources[s]->storage_->memory_||&query_memory==sources[s]->storage_->memory_||
       &memory==sources[s]->storage_->observation_owner_->memory_||&query_memory==sources[s]->storage_->observation_owner_->memory_||
       output.memory==sources[s]->storage_->memory_||output.memory==sources[s]->storage_->observation_owner_->memory_||
       (trace&&(trace->domain.memory==sources[s]->storage_->memory_||trace->domain.memory==sources[s]->storage_->observation_owner_->memory_))){
      fail(err,errc::invalid_graph,s,"RS chart output/trace aliases a contributor backing");return failure();
    }
  }
  if(trace&&(trace->domain.memory==carrier.storage_->memory_||trace->domain.memory==carrier.storage_->observation_owner_->memory_)){
    fail(err,errc::invalid_graph,0,"RS chart trace aliases the carrier backing");return failure();
  }
  if(prefix&&prefix->fanout&&prefix->fanout->trace){
    auto& fanout=*prefix->fanout;fanout.trace->reset();
    fanout.trace_baseline=fanout.trace->parent.initial.domain.memory->current();fanout.trace_ready=true;
  }
  if(prefix&&prefix->trace){prefix->trace->reset();prefix->trace_baseline=prefix->trace->initial.domain.memory->current();prefix->trace_ready=true;}
  if(search&&search->trace){search->trace->reset();search->trace_baseline=search->trace->initial.domain.memory->current();search->trace_ready=true;}
  if(trace){trace->reset();trace_baseline=trace->domain.memory->current();trace_ready=true;}
  const rs_part_family_limits ceiling{};
  if(limits.max_sources>ceiling.max_sources)limits.max_sources=ceiling.max_sources;
  if(limits.max_options>ceiling.max_options)limits.max_options=ceiling.max_options;
  if(limits.max_derivations>ceiling.max_derivations)limits.max_derivations=ceiling.max_derivations;
  rs_envelope_limits numerical{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,.tile_classes=limits.kernel.tile_classes,
    .cancellation=limits.kernel.cancellation,.retain_rows=false};
  buffer<rs_scaffold_part> selected_parts{query_memory,true};
  const rs_scaffold_part* parts=input_parts;size_t part_count=input_count;
  const auto* retained=search&&search->resident?search->resident->prepared:nullptr;
  if(retained){part_count=retained->cuts.size();bounds.part_count=part_count;}
  if(search&&!band){
    meter setup{numerical,search->result.setup_work,search->result.cancelled,err};
    for(size_t p=0;p<input_count;++p){
      if(!setup.take())return failure();
      if(input_parts[p].partition||input_parts[p].left||input_parts[p].right){
        fail(err,errc::malformed,p,"RS chart optimizer input selectors must be zero");return failure();
      }
    }
    numerical.work.max_work-=search->result.setup_work;limits.kernel.work.max_work-=search->result.setup_work;
  }
  if(prefix){
    auto& result=prefix->result;meter setup{numerical,result.setup_work,result.cancelled,err};
    const bool admitted=[&]() noexcept {
      if(!setup.take())return false;
      if(!result.prefix_count&&result.ranked&&result.prefix_ordinal)
        return fail(err,errc::malformed,result.prefix_ordinal,"RS zero prefix needs ordinal zero");
      if(!band){
        if(result.prefix_count>input_count)return fail(err,errc::malformed,result.prefix_count,"RS chart prefix exceeds the port count");
        for(size_t p=0;p<input_count;++p){
          if(!setup.take())return false;
          const auto& request=input_parts[p];
          if(p>=result.prefix_count&&(request.partition||request.left||request.right))
            return fail(err,errc::malformed,p,"RS chart prefix suffix selectors must be zero");
          if(!prefix->identity_parts.push({request.cut,0,0,0},err)||!prefix->note_copy(sizeof(rs_scaffold_part),err))return false;
        }
        parts=prefix->identity_parts.data();
      }
      return setup.take(0);
    }();
    if(!admitted)return failure();
    limits.kernel.work.max_work-=result.setup_work;numerical.work.max_work-=result.setup_work;
  }
  if(band&&!retained){
    rs_scaffold_metrics selection_copies{};meter selection{numerical,report.selection_work,report.cancelled,err};
    const bool selected=[&]() noexcept {
      if(!selection.take())return false;
      if(!band->min_leaves||band->min_leaves>band->max_leaves)
        return fail(err,errc::malformed,0,"RS chart band must be positive and ordered");
      if(source_count>limits.max_sources||source_count>64)return fail(err,errc::resource_limit,source_count,"RS chart source limit reached");
      if(!numerical.tile_classes)return fail(err,errc::invalid_graph,0,"RS chart tile width must be positive");
      if(!bounds.classes||bounds.classes>numerical.max_classes)return fail(err,errc::resource_limit,bounds.classes,"RS chart complete class domain exceeds its limit");
      for(size_t s=0;s<source_count;++s){
        if(!selection.take())return false;
        rs_compat_metrics compatibility{};
        const bool compatible=carrier.compatible_with(*sources[s],query_memory,
          {numerical.work.max_work-report.selection_work},compatibility,err);
        if(!add(report.selection_work,compatibility.work,err)||!add(report.selection_compatibility_work,compatibility.work,err)||
           !compatible||!selection.take(0))return false;
        if(!compatibility.compatible)return fail(err,errc::unsupported,s,"RS chart contributor observations differ");
      }
      source_maps views{query_memory,search&&search->resident?search->resident->ordered:nullptr,
        search&&search->resident?search->resident->aliases:nullptr,search&&search->resident?search->resident->count:0};uint64_t index{};
      if(!views.include(carrier,index,selection,selection_copies,0))return false;
      for(size_t s=0;s<source_count;++s)if(!selection.take()||!views.include(*sources[s],index,selection,selection_copies,s+1))return false;
      for(const auto id:views.entries[0]->tree.preorder){
        if(!selection.take())return false;
        const auto* node=carrier.node(id);
        if(id==carrier.root()||node->logical_leaf!=none||node->clade.count<band->min_leaves||node->clade.count>band->max_leaves)continue;
        ++report.candidates;bool common=true;
        for(size_t s=1;s<views.entries.size();++s){
          uint64_t found{};if(!locate(carrier,id,views.entries[s]->source,views.entries[s]->tree,found,selection))return false;
          if(found==none){common=false;break;}
        }
        if(!common){++report.excluded_ports;continue;}
        if(!selected_parts.push({id,0,0,0},err)||!copied(query_memory,sizeof(rs_scaffold_part),selection_copies,err))return false;
        ++report.common_ports;
      }
      return selection.take(0);
    }();
    report.selection_copy_bytes=selection_copies.source_copy_bytes;
    if(!selected)return failure();
    report.selection_completed=true;parts=selected_parts.data();part_count=selected_parts.size();bounds.part_count=part_count;
    limits.kernel.work.max_work-=report.selection_work;numerical.work.max_work-=report.selection_work;
  }
  if(prefix&&prefix->result.prefix_count>part_count){
    fail(err,errc::malformed,prefix->result.prefix_count,"RS chart prefix exceeds the port count");return failure();
  }
  meter work{numerical,bounds.work,bounds.cancelled,err};
  const bool complete=[&]() noexcept {
    if(!work.take())return false;
    bounds.control_work=1;
    if(!numerical.tile_classes)return fail(err,errc::invalid_graph,0,"RS chart tile width must be positive");
    if(!bounds.classes||bounds.classes>numerical.max_classes)return fail(err,errc::resource_limit,bounds.classes,"RS chart complete class domain exceeds its limit");
    if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
      return fail(err,errc::unsupported,0,"RS chart retains the original fixed-reference UA");
    domain local_bound{memory};auto& bound=search&&search->resident?search->resident->bound:local_bound;
    if(!retained){
      const auto bind_begin=bounds.work;
      const bool bound_ready=bind_closed_parts(carrier,sources,source_count,parts,part_count,memory,query_memory,limits,
        bound,bounds,err,trace?&trace->domain:nullptr,false);
      bounds.binding_work=bounds.work-bind_begin;
      if(!bound_ready)return false;
    }
    if(trace){trace->domain.completed=true;if(!refresh())return false;domain_trace_frozen=true;}
    source_maps local_maps{query_memory};buffer<rs_chart_hierarchy_metrics> local_hierarchy{query_memory,true};chart_query local_data{query_memory};
    auto& maps=search&&search->resident?search->resident->maps:local_maps;
    auto& hierarchy=search&&search->resident?search->resident->hierarchy:local_hierarchy;
    auto& data=search&&search->resident?search->resident->data:local_data;
    if(retained){
      auto projection_limits=numerical;projection_limits.work.max_work-=bounds.work;
      uint64_t projection{};meter projection_meter{projection_limits,projection,bounds.cancelled,err};
      const auto domain_copy=memory.tracked_copy_bytes(),query_copy=query_memory.tracked_copy_bytes();
      const bool projected=rs_chart_builder_detail::project(*retained,bound,maps,hierarchy,data,projection_meter,report);
      search->resident->projection_work=projection;
      if(!checked_add(memory.tracked_copy_bytes()-domain_copy,query_memory.tracked_copy_bytes()-query_copy,
          search->resident->projection_copy_bytes)||!add(search->result.setup_work,projection,err))return false;
      numerical.work.max_work-=projection;limits.kernel.work.max_work-=projection;
      if(!projected)return false;
    }else{
    const auto compile_begin=bounds.work;
    const bool compiled=[&]() noexcept {
      const auto map_begin=bounds.work;const bool mapped=map_sources(carrier,sources,source_count,bound,maps,work,report);
      report.source_map_work=bounds.work-map_begin;if(!mapped)return false;
      if(!band){report.candidates=report.common_ports=part_count;report.selection_completed=true;}
      const auto hierarchy_begin=bounds.work;const bool arranged=make_hierarchy(bound,maps,hierarchy,work,report);
      report.hierarchy_work=bounds.work-hierarchy_begin;
      if(!arranged||!compile_chart(bound,maps,hierarchy,data,work,report))return false;
      if(trace){
        for(const auto& row:hierarchy){
          if(!work.take()||!trace->hierarchy.push(row,err)||!add(trace->hierarchy_copy_bytes,sizeof(row),err))return false;
          trace->domain.memory->note_copy(sizeof(row));
        }
        trace->completed=true;
      }
      return work.take(0);
    }();
    bounds.compile_work=bounds.work-compile_begin;if(!compiled)return false;
    }
    uint64_t controls{},trace_return_copy{},trace_selected_copy{};
    if(!checked_add(part_count,2,controls))return fail(err,errc::overflow,0,"RS chart retirement controls overflow");
    if(trace&&(!checked_mul(trace->domain.parts.size(),3*sizeof(uint64_t),trace_return_copy)||
       !checked_add(trace->domain.copy_bytes,trace_return_copy,trace_selected_copy)))
      return fail(err,errc::overflow,0,"RS chart returned tuple copies overflow");
    const auto control_begin=bounds.work;const bool admitted=work.take(controls);
    bounds.control_work+=bounds.work-control_begin;if(!admitted)return false;
    const auto seed_begin=bounds.work;rs_joint_metrics seed_emission{};rs_fold seed{};
    const bool seeded=[&]() noexcept {
      rs_materialize_detail::tree identity{query_memory};
      if(!snapshot(bound,maps,hierarchy,data,true,identity,work,bounds))return false;
      if(search)++search->result.seed_emission_attempts;
      if(!seed.emit_fixed_tree(carrier,identity,output,query_memory,work,seed_emission,rs_normalization::explicit_binary,err))return false;
      if(search){++search->result.seed_emissions_completed;++search->result.seed_score_attempts;}
      const bool verified=seed.score({numerical.work.max_work-bounds.work},bounds.seed_verification,err,&query_memory);
      if(search&&verified)++search->result.seed_scores_completed;
      if(!add(bounds.work,bounds.seed_verification.work,err)||!add(bounds.verification_work,bounds.seed_verification.work,err))return false;
      return verified;
    }();
    bounds.seed_work=bounds.work-seed_begin;
    if(!add(bounds.materialized_nodes,seed_emission.materialized_nodes,err)||
       !add(bounds.materialized_clade_members,seed_emission.materialized_clade_members,err)||
       !add(bounds.topology_copy_bytes,seed_emission.topology_copy_bytes,err)||!seeded)return false;
    bounds.verification=bounds.seed_verification;
    if(!copied(query_memory,sizeof(rs_score_metrics),bounds,err))return false;
    destination.storage_=ogi::move(seed.storage_);
    bounds.upper_bound=bounds.verification.score;bounds.witness_verified=bounds.returned_identity=true;
    bounds.requested_complete=bounds.requested_identity;
    if(!work.take(0))return false;
    const auto width=bounds.classes<numerical.tile_classes?bounds.classes:numerical.tile_classes;uint64_t cells{};
    if(!checked_mul(data.grammar.nodes.size(),width,cells)||cells>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(err,errc::overflow,0,"RS chart class-tile extent overflows");
    buffer<rs_envelope_detail::message> local_plane{query_memory,true};buffer<rs_envelope_detail::cost_row> local_inside{query_memory,true};
    auto& plane=search&&search->resident?search->resident->plane:local_plane;
    auto& inside=search&&search->resident?search->resident->inside:local_inside;
    bounds.max_tile_classes=width;
    const auto pass=[&](bool fixed,uint64_t& total,meter& pass_work,rs_scaffold_metrics& accounting) noexcept {
      if(search&&search->resident&&search->resident->execution){
        auto& tiles=fixed?accounting.fixed_tiles:accounting.envelope_tiles;
        auto& classes=fixed?accounting.fixed_classes_completed:accounting.envelope_classes_completed;
        auto& node_cells=fixed?accounting.fixed_node_class_cells:accounting.envelope_node_class_cells;
        return rs_chart_execution_detail::pass(*search->resident->execution,carrier,carrier.observations(),data.grammar,
          data.root,bounds.classes,width,plane,inside,pass_work,total,tiles,classes,node_cells);
      }
      if(!pass_work.take()||!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      uint64_t sum{};
      for(uint64_t first=0;first<bounds.classes;){
        if(!pass_work.take())return false;
        auto& tiles=fixed?accounting.fixed_tiles:accounting.envelope_tiles;
        auto& classes=fixed?accounting.fixed_classes_completed:accounting.envelope_classes_completed;
        auto& node_cells=fixed?accounting.fixed_node_class_cells:accounting.envelope_node_class_cells;
        ++tiles;const auto count=bounds.classes-first<width?bounds.classes-first:width;
        if(!carrier.envelope_tile(carrier.observations(),data.grammar,first,count,width,plane,inside,pass_work,node_cells))return false;
        for(uint64_t c=0;c<count;++c){
          if(!pass_work.take())return false;
          const auto* cls=carrier.observations().class_info(first+c);const auto response=plane[size_t(data.root*width+c)];
          if(!cls||cls->reference>3||!cls->weight||!response.states||response.states>15||response.minimum==rs_envelope_infinity)
            return fail(err,errc::invalid_graph,first+c,"RS chart root response is invalid");
          uint64_t closed{},weighted{};
          if(!checked_add(response.minimum,uint64_t(!(response.states&(1u<<cls->reference))),closed)||
             !checked_mul(closed,cls->weight,weighted)||!checked_add(sum,weighted,sum))
            return fail(err,errc::overflow,first+c,"RS chart weighted bound overflows");
          ++classes;
        }
        first+=count;
      }
      if(!pass_work.take(0))return false;
      total=sum;return true;
    };
    const auto envelope_begin=bounds.work;uint64_t lower{};const bool relaxed=pass(false,lower,work,bounds);
    bounds.envelope_work=bounds.work-envelope_begin;if(!relaxed)return false;
    bounds.lower_bound=lower;bounds.lower_bound_available=true;
    if(lower>bounds.upper_bound)return fail(err,errc::invalid_graph,0,"RS chart relaxation exceeds its identity witness");
    if(search&&lower<bounds.upper_bound&&search->result.max_prefixes){
      auto remaining=numerical;remaining.work.max_work-=bounds.work;uint64_t setup_work{};
      meter setup{remaining,setup_work,search->result.cancelled,err};
      const bool saved=[&]() noexcept {
        for(size_t p=0;p<bound.ports.size();++p){
          if(!setup.take())return false;
          const auto& port=bound.ports[p];const auto& node=data.grammar.nodes[size_t(data.port_nodes[p])];
          if(!search->ports.push({node.partitions_begin,node.partition_count},err)||
             !search->note_copy(sizeof(chart_search_request::extent),err))return false;
          for(uint64_t q=0;q<port.partition_count;++q){
            if(!setup.take())return false;
            const auto& partition=data.grammar.partitions[size_t(node.partitions_begin+q)];
            for(unsigned s=0;s<2;++s)
              if(!setup.take()||!search->slots.push(data.grammar.slots[size_t(partition.slots_begin+s)],err)||
                 !search->note_copy(sizeof(rs_envelope_detail::slot),err))return false;
          }
        }
        return setup.take(0);
      }();
      search->result.setup_work+=setup_work;numerical.work.max_work-=setup_work;
      if(!saved)return false;
    }
    if(prefix&&(prefix->result.prefix_count||prefix->fanout)){
      // Capture every original extent BEFORE initial identity narrowing,
      // including slots in currently inactive partitions. This work belongs
      // to the new query, not to the immutable initial packet.
      auto remaining=numerical;remaining.work.max_work-=bounds.work;uint64_t setup_work{};
      meter setup{remaining,setup_work,prefix->result.cancelled,err};
      const bool saved=[&]() noexcept {
        for(size_t p=0;p<bound.ports.size();++p){
          if(!setup.take())return false;
          const auto& port=bound.ports[p];const auto& node=data.grammar.nodes[size_t(data.port_nodes[p])];
          if(!prefix->ports.push({node.partitions_begin,node.partition_count},err))return false;
          if(prefix->result.prefix_count){if(!prefix->note_copy(sizeof(chart_prefix_request::extent),err))return false;}
          else if(!prefix->fanout->note_copy(sizeof(chart_prefix_request::extent),err))return false;
          for(uint64_t q=0;q<port.partition_count;++q){
            if(!setup.take())return false;
            const auto& partition=data.grammar.partitions[size_t(node.partitions_begin+q)];
            for(unsigned s=0;s<2;++s){
              if(!setup.take()||!prefix->slots.push(data.grammar.slots[size_t(partition.slots_begin+s)],err))return false;
              if(prefix->result.prefix_count){if(!prefix->note_copy(sizeof(rs_envelope_detail::slot),err))return false;}
              else if(!prefix->fanout->note_copy(sizeof(rs_envelope_detail::slot),err))return false;
            }
          }
        }
        return setup.take(0);
      }();
      if(prefix->result.prefix_count)prefix->result.setup_work+=setup_work;
      else prefix->fanout->result.setup_work+=setup_work;
      numerical.work.max_work-=setup_work;
      if(!saved)return false;
    }
    const auto fixed_begin=bounds.work;uint64_t fixed_total{};
    const bool fixed=fix_requested(bound,data,work)&&pass(true,fixed_total,work,bounds);
    bounds.fixed_work=bounds.work-fixed_begin;if(!fixed)return false;
    bounds.fixed_total=fixed_total;bounds.fixed_complete=true;
    if(bounds.requested_identity){
      if(fixed_total!=bounds.upper_bound)return fail(err,errc::invalid_graph,0,"RS chart identity rows disagree with whole verification");
    }else{
      const auto selected_begin=bounds.work;rs_joint_metrics emission{};rs_fold selected{};
      const bool selected_ready=[&]() noexcept {
        rs_materialize_detail::tree chosen{query_memory};
        if(!snapshot(bound,maps,hierarchy,data,false,chosen,work,bounds)||
           !selected.emit_fixed_tree(carrier,chosen,output,query_memory,work,emission,rs_normalization::explicit_binary,err))return false;
        const bool verified=selected.score({numerical.work.max_work-bounds.work},bounds.selected_verification,err,&query_memory);
        if(!add(bounds.work,bounds.selected_verification.work,err)||!add(bounds.verification_work,bounds.selected_verification.work,err)||
           !verified||!work.take(0))return false;
        if(bounds.selected_verification.score!=fixed_total||lower>fixed_total)
          return fail(err,errc::invalid_graph,0,"RS chart selected rows disagree with whole verification");
        return true;
      }();
      bounds.selected_work=bounds.work-selected_begin;
      if(!add(bounds.materialized_nodes,emission.materialized_nodes,err)||
         !add(bounds.materialized_clade_members,emission.materialized_clade_members,err)||
         !add(bounds.topology_copy_bytes,emission.topology_copy_bytes,err)||!selected_ready)return false;
      uint64_t next_copy{},total_copy{},total_trace_copy{};
      if(!checked_add(bounds.source_copy_bytes,sizeof(rs_score_metrics),next_copy)||
         !checked_add(report.selection_copy_bytes,next_copy,total_copy)||
         (trace&&!checked_add(trace_selected_copy,trace->hierarchy_copy_bytes,total_trace_copy)))
        return fail(err,errc::overflow,0,"RS chart witness copies overflow");
      if(trace){
        for(auto& row:trace->domain.parts){row.returned_partition=row.requested.partition;row.returned_left=row.requested.left;row.returned_right=row.requested.right;}
        trace->domain.copy_bytes=trace_selected_copy;trace->domain.memory->note_copy(trace_return_copy);
      }
      destination.storage_=ogi::move(selected.storage_);
      bounds.verification=bounds.selected_verification;bounds.source_copy_bytes=next_copy;query_memory.note_copy(sizeof(rs_score_metrics));
      report.source_copy_bytes=total_copy;if(trace)trace->copy_bytes=total_trace_copy;
      bounds.upper_bound=bounds.verification.score;bounds.returned_identity=false;bounds.requested_complete=true;
    }
    bounds.equal_bounds=bounds.lower_bound==bounds.upper_bound;
    if(search){
      if(!refresh())return false;
      bounds.status=rs_status::complete;bounds.outcome=rs_scaffold_outcome::complete;bounds.completed=true;
      auto& result=search->result;
      result.verification=bounds.verification;
      if(!search->note_copy(sizeof(rs_score_metrics),err))return false;
      result.witness_verified=result.returned_identity=true;result.upper_bound=bounds.upper_bound;
      result.lower_bound=bounds.lower_bound;result.lower_bound_available=true;
      result.selected_derivation=0;result.selected_derivation_available=true;
      const auto failed=[&](rs_chart_optimize_stop stop) noexcept {
        result.completed=result.optimal=false;result.improved=result.improvements!=0;
        result.stop=result.cancelled?rs_chart_optimize_stop::cancelled:stop;
        const bool refreshed=search->refresh(err);
        if(refreshed&&err.code==errc::resource_limit&&result.witness_verified&&destination.usable()){
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop_error=err;err={};
        }else{
          result.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
          result.outcome=rs_scaffold_outcome::unavailable;result.stop=rs_chart_optimize_stop::invalid;result.stop_error=err;
          destination.storage_.clear();
          result.witness_verified=result.returned_identity=result.lower_bound_available=false;
          result.lower_bound=result.upper_bound=0;result.verification={};result.selected_derivation_available=false;
        }
      };
      const auto finish=[&](rs_chart_optimize_stop stop) noexcept {
        if(!search->refresh(err)){failed(rs_chart_optimize_stop::invalid);return;}
        result.stop=stop;result.status=rs_status::complete;result.outcome=rs_scaffold_outcome::complete;
        result.completed=result.optimal=result.lower_bound_available=true;result.lower_bound=result.upper_bound;
        result.improved=result.improvements!=0;if(search->trace)search->trace->completed=true;
      };
      if(bounds.lower_bound==result.upper_bound){finish(rs_chart_optimize_stop::root_bound);return true;}
      if(!result.max_prefixes){
        fail(err,errc::resource_limit,0,"RS chart prefix transaction limit reached");failed(rs_chart_optimize_stop::prefix_limit);return true;
      }
      uint64_t spent{};
      if(!checked_add(report.work,result.setup_work,spent)||spent>search->max_work){
        fail(err,errc::overflow,0,"RS chart search allowance overflows");failed(rs_chart_optimize_stop::invalid);return true;
      }
      rs_envelope_limits allowance=numerical;allowance.work.max_work=search->max_work-spent;
      uint64_t extra_work{};meter active{allowance,extra_work,result.cancelled,err};
      using frame=rs_chart_session_detail::frame;buffer<frame> local_frames{query_memory,true};
      auto& frames=search->resident?search->resident->frames:local_frames;
      const auto setup_begin=extra_work;
      const bool prepared=[&]() noexcept {
        if(!active.take()||!frames.resize(bound.ports.size(),err))return false;
        if(search->resident&&!search->resident->incumbent.resize(bound.ports.size(),err))return false;
        for(size_t p=0;p<frames.size();++p){
          if(!active.take())return false;
          frames[p]={};if(!search->note_copy(sizeof(frame),err))return false;
          if(search->resident){
            if(!active.take()||!search->note_copy(sizeof(rs_scaffold_part),err))return false;
            search->resident->incumbent[p]={bound.ports[p].requested.cut,0,0,0};
          }
          if(search->trace){
            const rs_chart_prefix_port_metrics row{p,bound.ports[p].requested.cut,0,0,0};
            if(!search->trace->selected.push(row,err)||!add(search->trace->selected_copy_bytes,sizeof(row),err))return false;
            search->trace->initial.domain.memory->note_copy(sizeof(row));
          }
        }
        return active.take(0);
      }();
      result.setup_work+=extra_work-setup_begin;
      if(!prepared){failed(rs_chart_optimize_stop::resource_limit);return true;}
      if(frames.empty()){
        fail(err,errc::invalid_graph,0,"RS chart empty domain has an open root bound");failed(rs_chart_optimize_stop::invalid);return true;
      }
      size_t local_depth{};auto& depth=search->resident?search->resident->depth:local_depth;
      if(search->resident){
        search->resident->width=width;search->resident->cells=cells;
        if(!search->refresh(err))return false;
        result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;return true;
      }
      uint64_t completed_prefixes{};
      rs_chart_session_detail::batch batch{carrier,bound,maps,hierarchy,data,plane,inside,frames,depth,
        destination,output,query_memory,search,report,bounds,allowance,extra_work,width,cells,nullptr};
      return batch.run(__UINT64_MAX__,completed_prefixes,err);
    }
    if(prefix){
      if(!refresh())return false;
      bounds.status=rs_status::complete;bounds.outcome=rs_scaffold_outcome::complete;bounds.completed=true;
      auto& result=prefix->result;result.witness_verified=bounds.witness_verified;
      result.global_upper_bound=bounds.verification.score;result.global_ua_score=bounds.verification.ua_score;
      auto remaining=numerical;remaining.work.max_work-=bounds.work;uint64_t extra_work{};
      meter query_work{remaining,extra_work,result.cancelled,err};rs_scaffold_metrics accounting{};
      const auto failed=[&]() noexcept {
        result.tiles=accounting.envelope_tiles;result.classes_completed=accounting.envelope_classes_completed;
        result.node_class_cells=accounting.envelope_node_class_cells;result.completed=false;
        const bool refreshed=prefix->refresh(err);
        if(refreshed&&err.code==errc::resource_limit&&result.witness_verified&&destination.usable()){
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop_error=err;err={};
        }else{
          result.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
          result.outcome=rs_scaffold_outcome::unavailable;result.stop_error=err;
          destination.storage_.clear();
          result.witness_verified=result.returned_prefix_witness=false;result.global_upper_bound=result.global_ua_score=0;
          result.prefix_lower_bound_available=result.prefix_refuted=false;result.prefix_lower_bound=0;
        }
      };
      const auto apply_prefix=[&](uint64_t depth,const rs_scaffold_part* child,meter& active,chart_fanout_request* siblings) noexcept {
        for(size_t p=0;p<bound.ports.size();++p){
          if(!active.take())return false;
          const auto& port=bound.ports[p];const auto origin=prefix->ports[p];
          auto& node=data.grammar.nodes[size_t(data.port_nodes[p])];
          if(p<depth){
            if(siblings&&p==result.prefix_count){
              // This port was the parent's free suffix. Restore ALL of its
              // partitions before selecting the next sibling, including
              // slots left inactive by the previous child.
              for(uint64_t q=0;q<origin.count;++q){
                if(!active.take())return false;
                const auto& partition=data.grammar.partitions[size_t(origin.begin+q)];
                for(unsigned s=0;s<2;++s){
                  if(!active.take())return false;
                  data.grammar.slots[size_t(partition.slots_begin+s)]=prefix->slots[size_t((port.partition_begin+q)*2+s)];
                  if(!siblings->note_copy(sizeof(rs_envelope_detail::slot),err))return false;
                }
              }
            }
            const auto& request=p<result.prefix_count?prefix->assigned[p]:*child;
            node.partitions_begin=origin.begin+request.partition;node.partition_count=1;
            const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
            for(unsigned s=0;s<2;++s){
              if(!active.take())return false;
              const auto original=prefix->slots[size_t((port.partition_begin+request.partition)*2+s)];
              auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];
              slot.children_begin=original.children_begin+(s?request.right:request.left);slot.child_count=1;
            }
          }else{
            node.partitions_begin=origin.begin;node.partition_count=origin.count;
            for(uint64_t q=0;q<origin.count;++q){
              if(!active.take())return false;
              const auto& partition=data.grammar.partitions[size_t(origin.begin+q)];
              for(unsigned s=0;s<2;++s){
                if(!active.take())return false;
                data.grammar.slots[size_t(partition.slots_begin+s)]=prefix->slots[size_t((port.partition_begin+q)*2+s)];
                if(siblings){if(!siblings->note_copy(sizeof(rs_envelope_detail::slot),err))return false;}
                else if(!prefix->note_copy(sizeof(rs_envelope_detail::slot),err))return false;
              }
            }
          }
        }
        return true;
      };
      if(!result.prefix_count){
        if(!query_work.take(0)){failed();return true;}
        result.prefix_validated=result.prefix_ordinal_available=result.returned_prefix_witness=true;
        result.prefix_ordinal=0;result.complete_assignment=bound.ports.empty();
        result.suffix_count_available=bounds.count_available;result.suffix_derivations=bounds.derivations;
        result.prefix_lower_bound=bounds.lower_bound;result.prefix_lower_bound_available=true;result.reused_initial_bound=true;
        result.prefix_refuted=result.prefix_lower_bound>=result.global_upper_bound;
        if(prefix->trace)prefix->trace->completed=true;
      }else{
        const auto setup_begin=extra_work;bool identity=true;
        const bool prepared=[&]() noexcept {
          const auto count=size_t(result.prefix_count);
          if(!query_work.take()||!prefix->assigned.resize(count,err))return false;
          uint64_t quotient=result.prefix_ordinal;
          if(result.ranked){
            for(size_t p=count;p-- >0;){
              if(!query_work.take())return false;
              const auto& port=bound.ports[p];const auto local=quotient%port.derivations;quotient/=port.derivations;
              bool found{};rs_scaffold_part request{};request.cut=port.requested.cut;
              for(uint64_t q=0;q<port.partition_count;++q){
                if(!query_work.take())return false;
                const auto& row=bound.partitions[size_t(port.partition_begin+q)];
                if(local<row.metrics.derivation_offset||local-row.metrics.derivation_offset>=row.metrics.derivations)continue;
                const auto choice=local-row.metrics.derivation_offset;request.partition=q;
                request.left=choice/row.count[1];request.right=choice%row.count[1];found=true;break;
              }
              if(!found)return fail(err,errc::invalid_graph,p,"RS chart prefix local rank is invalid");
              prefix->assigned[p]=request;if(!prefix->note_copy(sizeof(request),err))return false;
            }
            if(quotient)return fail(err,errc::malformed,result.prefix_ordinal,"RS chart prefix ordinal is out of range");
          }else{
            for(size_t p=0;p<count;++p){
              if(!query_work.take())return false;
              prefix->assigned[p]=input_parts[p];if(!prefix->note_copy(sizeof(rs_scaffold_part),err))return false;
            }
          }
          uint64_t ordinal{};bool ordinal_available=true;
          for(size_t p=0;p<count;++p){
            if(!query_work.take())return false;
            const auto& request=prefix->assigned[p];const auto& port=bound.ports[p];
            if(request.partition>=port.partition_count)return fail(err,errc::unsupported,p,"RS chart prefix partition is out of range");
            const auto& row=bound.partitions[size_t(port.partition_begin+request.partition)];
            if(request.left>=row.count[0]||request.right>=row.count[1])
              return fail(err,errc::unsupported,p,"RS chart prefix choice is out of range");
            identity=identity&&!request.partition&&!request.left&&!request.right;
            uint64_t local{},next{};
            if(!checked_mul(request.left,row.count[1],local)||!checked_add(local,request.right,local)||
               !checked_add(local,row.metrics.derivation_offset,local))return fail(err,errc::overflow,p,"RS chart prefix local ordinal overflows");
            if(ordinal_available){
              if(checked_mul(ordinal,port.derivations,next)&&checked_add(next,local,next))ordinal=next;
              else{ordinal_available=false;ordinal=0;}
            }
          }
          uint64_t suffix=1;bool suffix_available=true;
          for(size_t p=count;p<bound.ports.size();++p){
            if(!query_work.take())return false;
            uint64_t next{};
            if(suffix_available){
              if(checked_mul(suffix,bound.ports[p].derivations,next))suffix=next;
              else{suffix_available=false;suffix=0;}
            }
          }
          result.prefix_ordinal=ordinal;result.prefix_ordinal_available=ordinal_available;
          result.suffix_derivations=suffix;result.suffix_count_available=suffix_available;
          result.prefix_validated=true;result.complete_assignment=count==bound.ports.size();result.returned_prefix_witness=identity;
          if(prefix->trace){
            for(size_t p=0;p<count;++p){
              if(!query_work.take())return false;
              const auto& request=prefix->assigned[p];rs_chart_prefix_port_metrics row{p,request.cut,request.partition,request.left,request.right};
              if(!prefix->trace->assigned.push(row,err)||!add(prefix->trace->assigned_copy_bytes,sizeof(row),err))return false;
              prefix->trace->initial.domain.memory->note_copy(sizeof(row));
            }
            prefix->trace->completed=true;
          }
          return query_work.take(0);
        }();
        result.setup_work+=extra_work-setup_begin;
        if(!prepared){failed();return true;}
        const auto prefix_begin=extra_work;uint64_t prefix_lower{};
        const bool evaluated=apply_prefix(result.prefix_count,nullptr,query_work,nullptr)&&pass(false,prefix_lower,query_work,accounting);
        result.prefix_work=extra_work-prefix_begin;
        result.tiles=accounting.envelope_tiles;result.classes_completed=accounting.envelope_classes_completed;
        result.node_class_cells=accounting.envelope_node_class_cells;
        if(!evaluated){failed();return true;}
        result.prefix_lower_bound=prefix_lower;result.prefix_lower_bound_available=true;
        result.prefix_refuted=prefix_lower>=result.global_upper_bound;
      }
      if(!prefix->refresh(err)){failed();return true;}
      result.status=rs_status::complete;result.outcome=rs_scaffold_outcome::complete;result.completed=true;
      if(prefix->fanout){
        auto& siblings=*prefix->fanout;auto& fanout=siblings.result;
        fanout.witness_verified=result.witness_verified;
        fanout.global_upper_bound=result.global_upper_bound;fanout.global_ua_score=result.global_ua_score;
        const auto fanout_failed=[&](rs_chart_fanout_stop stop) noexcept {
          fanout.completed=false;fanout.split_lower_bound_available=fanout.split_refuted=false;fanout.split_lower_bound=0;
          const bool refreshed=siblings.refresh(err);
          if(refreshed&&err.code==errc::resource_limit&&fanout.witness_verified&&destination.usable()){
            fanout.status=rs_status::incomplete;fanout.outcome=rs_scaffold_outcome::retained_incomplete;
            fanout.stop=fanout.cancelled?rs_chart_fanout_stop::cancelled:stop;fanout.stop_error=err;err={};
          }else{
            fanout.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
            fanout.outcome=rs_scaffold_outcome::unavailable;fanout.stop_error=err;
            destination.storage_.clear();
            fanout.witness_verified=false;fanout.global_upper_bound=fanout.global_ua_score=0;
          }
        };
        // Use the original shared allowance, not numerical's already reduced
        // prefix/selection allowance: parent.work includes those phases once.
        uint64_t used{};
        if(!checked_add(result.work,fanout.setup_work,used)||used>siblings.max_work){
          fail(err,errc::overflow,0,"RS chart fanout parent allowance is invalid");
          fanout_failed(rs_chart_fanout_stop::resource_limit);return true;
        }
        auto child_limits=numerical;child_limits.work.max_work=siblings.max_work-used;
        uint64_t child_work{};meter children_work{child_limits,child_work,fanout.cancelled,err};
        if(result.prefix_count==bound.ports.size()){
          fanout.terminal=true;fanout.children_count_available=true;
          if(!children_work.take(0)||!siblings.refresh(err)){fanout_failed(rs_chart_fanout_stop::resource_limit);return true;}
          fanout.stop=rs_chart_fanout_stop::terminal_prefix;
        }else{
          fanout.next_port=result.prefix_count;const auto& next=bound.ports[size_t(fanout.next_port)];
          fanout.children=next.derivations;fanout.children_count_available=true;uint64_t minimum=none;
          for(uint64_t ordinal=0;ordinal<fanout.children;++ordinal){
            if(fanout.child_transactions==fanout.max_children){
              fail(err,errc::resource_limit,fanout.child_transactions,"RS chart child transaction limit reached");
              fanout_failed(rs_chart_fanout_stop::child_limit);return true;
            }
            ++fanout.child_transactions;rs_chart_child_metrics row{};row.ordinal=ordinal;
            row.returned_prefix_witness=result.returned_prefix_witness&&!ordinal;
            uint64_t extended{};
            row.prefix_ordinal_available=result.prefix_ordinal_available&&
              checked_mul(result.prefix_ordinal,fanout.children,extended)&&checked_add(extended,ordinal,extended);
            if(row.prefix_ordinal_available)row.prefix_ordinal=extended;
            rs_scaffold_part choice{};choice.cut=next.requested.cut;size_t trace_index{};uint64_t trace_final_copy{};bool row_ready{};
            const auto control_begin=child_work;
            const bool admitted=[&]() noexcept {
              // Includes the final row publication control, prepaid before DP.
              if(!children_work.take(2))return false;
              bool found{};
              for(uint64_t q=0;q<next.partition_count;++q){
                if(!children_work.take())return false;
                const auto& partition=bound.partitions[size_t(next.partition_begin+q)];
                if(ordinal<partition.metrics.derivation_offset||ordinal-partition.metrics.derivation_offset>=partition.metrics.derivations)continue;
                const auto local=ordinal-partition.metrics.derivation_offset;
                choice.partition=q;choice.left=local/partition.count[1];choice.right=local%partition.count[1];found=true;break;
              }
              if(!found)return fail(err,errc::invalid_graph,ordinal,"RS chart child ordinal is invalid");
              row.partition=choice.partition;row.left=choice.left;row.right=choice.right;
              if(siblings.trace){
                auto& rows=*siblings.trace;
                if(!checked_add(rows.child_copy_bytes,2*sizeof(row),trace_final_copy))
                  return fail(err,errc::overflow,ordinal,"RS chart child trace copies overflow");
                trace_index=rows.children.size();
                if(!rows.children.push(row,err))return false;
                rows.child_copy_bytes+=sizeof(row);rows.parent.initial.domain.memory->note_copy(sizeof(row));row_ready=true;
              }
              return true;
            }();
            fanout.control_work+=child_work-control_begin;
            if(!admitted){fanout_failed(rs_chart_fanout_stop::resource_limit);return true;}
            const auto copy_begin=fanout.extra_copy_bytes;const auto restore_begin=child_work;
            const bool restored=apply_prefix(result.prefix_count+1,&choice,children_work,&siblings);
            row.restore_work=child_work-restore_begin;fanout.restore_work+=row.restore_work;
            accounting.envelope_tiles=accounting.envelope_classes_completed=accounting.envelope_node_class_cells=0;
            uint64_t child_lower{};bool evaluated{};
            if(restored){
              row.dp_started=true;++fanout.dp_attempts;const auto bound_begin=child_work;
              evaluated=pass(false,child_lower,children_work,accounting);
              row.bound_work=child_work-bound_begin;fanout.bound_work+=row.bound_work;
            }
            row.work=row.restore_work+row.bound_work;row.source_copy_bytes=fanout.extra_copy_bytes-copy_begin;
            row.tiles=accounting.envelope_tiles;row.classes_completed=accounting.envelope_classes_completed;
            row.node_class_cells=accounting.envelope_node_class_cells;row.cancelled=fanout.cancelled;
            fanout.tiles+=row.tiles;fanout.classes_completed+=row.classes_completed;fanout.node_class_cells+=row.node_class_cells;
            if(evaluated){
              row.lower_bound=child_lower;row.lower_bound_available=row.completed=true;
              row.refuted=child_lower>=fanout.global_upper_bound;
              ++fanout.children_completed;if(row.refuted)++fanout.children_refuted;
              if(child_lower<minimum)minimum=child_lower;
            }
            if(row_ready){
              // Capacity/copy arithmetic and publication work were admitted
              // before the pass. Keep indices, never pointers across growth.
              auto& rows=*siblings.trace;rows.children[trace_index]=row;
              rows.child_copy_bytes=trace_final_copy;rows.parent.initial.domain.memory->note_copy(sizeof(row));
            }
            if(!evaluated){fanout_failed(rs_chart_fanout_stop::resource_limit);return true;}
          }
          if(!children_work.take(0)){fanout_failed(rs_chart_fanout_stop::resource_limit);return true;}
          if(!fanout.children||minimum<result.prefix_lower_bound){
            fail(err,errc::invalid_graph,0,"RS chart split bound contradicts its parent relaxation");
            fanout_failed(rs_chart_fanout_stop::resource_limit);return true;
          }
          fanout.split_lower_bound=minimum;fanout.split_lower_bound_available=true;
          fanout.split_refuted=minimum>=fanout.global_upper_bound;fanout.stop=rs_chart_fanout_stop::children_complete;
        }
        if(!siblings.refresh(err)){fanout_failed(rs_chart_fanout_stop::resource_limit);return true;}
        fanout.status=rs_status::complete;fanout.outcome=rs_scaffold_outcome::complete;fanout.completed=true;
        if(siblings.trace)siblings.trace->completed=true;
      }
      return true;
    }
    return true;
  }();
  if(search&&bounds.completed)return search->result.outcome;
  if(prefix&&bounds.completed)return prefix->result.outcome;
  if(!complete||!refresh())return failure();
  bounds.status=rs_status::complete;bounds.outcome=rs_scaffold_outcome::complete;bounds.completed=true;
  return bounds.outcome;
}

bool rs_chart_session_detail::batch::run(uint64_t quota,uint64_t& complete_prefixes,error& err) noexcept {
  auto& result=search->result;uint64_t completed_here{};
  meter active{allowance,extra_work,result.cancelled,err};
    const auto pass=[&](bool fixed,uint64_t& total,meter& pass_work,rs_scaffold_metrics& accounting) noexcept {
      if(execution){
        auto& tiles=fixed?accounting.fixed_tiles:accounting.envelope_tiles;
        auto& classes=fixed?accounting.fixed_classes_completed:accounting.envelope_classes_completed;
        auto& node_cells=fixed?accounting.fixed_node_class_cells:accounting.envelope_node_class_cells;
        return rs_chart_execution_detail::pass(*execution,carrier,carrier.observations(),data.grammar,data.root,
          bounds.classes,width,plane,inside,pass_work,total,tiles,classes,node_cells);
      }
      if(!pass_work.take()||!plane.resize(size_t(cells),err)||!inside.resize(size_t(width),err))return false;
      uint64_t sum{};
      for(uint64_t first=0;first<bounds.classes;){
        if(!pass_work.take())return false;
        auto& tiles=fixed?accounting.fixed_tiles:accounting.envelope_tiles;
        auto& classes=fixed?accounting.fixed_classes_completed:accounting.envelope_classes_completed;
        auto& node_cells=fixed?accounting.fixed_node_class_cells:accounting.envelope_node_class_cells;
        ++tiles;const auto count=bounds.classes-first<width?bounds.classes-first:width;
        if(!carrier.envelope_tile(carrier.observations(),data.grammar,first,count,width,plane,inside,pass_work,node_cells))return false;
        for(uint64_t c=0;c<count;++c){
          if(!pass_work.take())return false;
          const auto* cls=carrier.observations().class_info(first+c);const auto response=plane[size_t(data.root*width+c)];
          if(!cls||cls->reference>3||!cls->weight||!response.states||response.states>15||response.minimum==rs_envelope_infinity)
            return fail(err,errc::invalid_graph,first+c,"RS chart root response is invalid");
          uint64_t closed{},weighted{};
          if(!checked_add(response.minimum,uint64_t(!(response.states&(1u<<cls->reference))),closed)||
             !checked_mul(closed,cls->weight,weighted)||!checked_add(sum,weighted,sum))
            return fail(err,errc::overflow,first+c,"RS chart weighted bound overflows");
          ++classes;
        }
        first+=count;
      }
      if(!pass_work.take(0))return false;
      total=sum;return true;
    };
      const auto failed=[&](rs_chart_optimize_stop stop) noexcept {
        result.completed=result.optimal=false;result.improved=result.improvements!=0;
        result.stop=result.cancelled?rs_chart_optimize_stop::cancelled:stop;
        const bool refreshed=search->refresh(err);
        if(refreshed&&err.code==errc::resource_limit&&result.witness_verified&&destination.usable()){
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop_error=err;err={};
        }else{
          result.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
          result.outcome=rs_scaffold_outcome::unavailable;result.stop=rs_chart_optimize_stop::invalid;result.stop_error=err;
          destination.storage_.clear();
          result.witness_verified=result.returned_identity=result.lower_bound_available=false;
          result.lower_bound=result.upper_bound=0;result.verification={};result.selected_derivation_available=false;
        }
      };
      const auto finish=[&](rs_chart_optimize_stop stop) noexcept {
        if(!search->refresh(err)){failed(rs_chart_optimize_stop::invalid);return;}
        result.stop=stop;result.status=rs_status::complete;result.outcome=rs_scaffold_outcome::complete;
        result.completed=result.optimal=result.lower_bound_available=true;result.lower_bound=result.upper_bound;
        result.improved=result.improvements!=0;if(search->trace)search->trace->completed=true;
      };
      for(;;){
        auto& current=frames[depth];auto& port=bound.ports[depth];
        if(current.next==port.derivations){
          const auto begin=extra_work;const bool controlled=active.take();result.control_work+=extra_work-begin;
          if(!controlled){failed(rs_chart_optimize_stop::resource_limit);return true;}
          if(!depth){finish(rs_chart_optimize_stop::exhausted);return true;}
          --depth;continue;
        }
        const auto ordinal=current.next;
        const bool identity=current.identity&&!ordinal;
        if(depth+1==frames.size()&&identity){
          ++current.next;
          const auto begin=extra_work;const bool controlled=active.take();result.control_work+=extra_work-begin;
          if(!controlled){failed(rs_chart_optimize_stop::resource_limit);return true;}
          ++result.identity_skipped;continue;
        }
        if(completed_here==quota){
          if(result.prefix_transactions==result.max_prefixes){
            fail(err,errc::resource_limit,result.prefix_transactions,"RS chart prefix transaction limit reached");
            failed(rs_chart_optimize_stop::prefix_limit);return true;
          }
          if(!search->refresh(err)){failed(rs_chart_optimize_stop::invalid);return true;}
          result.status=rs_status::incomplete;result.outcome=rs_scaffold_outcome::retained_incomplete;
          result.stop=rs_chart_optimize_stop::none;result.completed=result.optimal=false;return true;
        }
        ++current.next;
        if(result.prefix_transactions==result.max_prefixes){
          fail(err,errc::resource_limit,result.prefix_transactions,"RS chart prefix transaction limit reached");
          failed(rs_chart_optimize_stop::prefix_limit);return true;
        }
        ++result.prefix_transactions;
        uint64_t completed_next{},here_next{};
        if(!checked_add(complete_prefixes,1,completed_next)||!checked_add(completed_here,1,here_next)){
          fail(err,errc::overflow,0,"RS chart completed-prefix count overflows");failed(rs_chart_optimize_stop::invalid);return true;
        }
        rs_chart_search_prefix_metrics row{};row.depth=depth+1;row.parent_row=current.parent_row;
        row.ordinal=ordinal;row.upper_bound=result.upper_bound;row.exact=depth+1==frames.size();
        row.prefix_ordinal_available=current.rank_available&&
          checked_mul(current.rank,port.derivations,row.prefix_ordinal)&&checked_add(row.prefix_ordinal,ordinal,row.prefix_ordinal);
        if(!row.prefix_ordinal_available)row.prefix_ordinal=0;
        if(row.depth>result.max_prefix_depth)result.max_prefix_depth=row.depth;
        size_t trace_index{};bool trace_ready{};uint64_t trace_final_copy{};
        const auto control_begin=extra_work;
        const bool admitted=[&]() noexcept {
          // The second unit prepays the final value-row publication.
          if(!active.take(2))return false;
          bool found{};
          for(uint64_t q=0;q<port.partition_count;++q){
            if(!active.take())return false;
            const auto& partition=bound.partitions[size_t(port.partition_begin+q)];
            if(ordinal<partition.metrics.derivation_offset||ordinal-partition.metrics.derivation_offset>=partition.metrics.derivations)continue;
            const auto local=ordinal-partition.metrics.derivation_offset;
            port.requested.partition=row.partition=q;port.requested.left=row.left=local/partition.count[1];
            port.requested.right=row.right=local%partition.count[1];found=true;break;
          }
          if(!found)return fail(err,errc::invalid_graph,ordinal,"RS chart DFS local ordinal is invalid");
          if(search->trace){
            auto& rows=*search->trace;
            if(!checked_add(rows.prefix_copy_bytes,2*sizeof(row),trace_final_copy))
              return fail(err,errc::overflow,0,"RS chart DFS trace copies overflow");
            trace_index=rows.prefixes.size();
            if(!rows.prefixes.push(row,err))return false;
            rows.prefix_copy_bytes+=sizeof(row);rows.initial.domain.memory->note_copy(sizeof(row));trace_ready=true;
          }
          return true;
        }();
        result.control_work+=extra_work-control_begin;
        if(!admitted){failed(rs_chart_optimize_stop::resource_limit);return true;}
        const auto copy_begin=search->own_copy_bytes;const auto restore_begin=extra_work;
        const bool restored=[&]() noexcept {
          for(size_t p=0;p<bound.ports.size();++p){
            if(!active.take())return false;
            const auto& part=bound.ports[p];const auto origin=search->ports[p];
            auto& node=data.grammar.nodes[size_t(data.port_nodes[p])];
            node.partitions_begin=origin.begin;node.partition_count=origin.count;
            if(!search->note_copy(2*sizeof(uint64_t),err))return false;
            for(uint64_t q=0;q<origin.count;++q){
              if(!active.take())return false;
              const auto& partition=data.grammar.partitions[size_t(origin.begin+q)];
              for(unsigned s=0;s<2;++s){
                if(!active.take())return false;
                data.grammar.slots[size_t(partition.slots_begin+s)]=search->slots[size_t((part.partition_begin+q)*2+s)];
                if(!search->note_copy(sizeof(rs_envelope_detail::slot),err))return false;
              }
            }
            if(p<=depth){
              node.partitions_begin=origin.begin+part.requested.partition;node.partition_count=1;
              if(!search->note_copy(2*sizeof(uint64_t),err))return false;
              const auto& partition=data.grammar.partitions[size_t(node.partitions_begin)];
              for(unsigned s=0;s<2;++s){
                if(!active.take())return false;
                auto& slot=data.grammar.slots[size_t(partition.slots_begin+s)];
                slot.children_begin+=s?part.requested.right:part.requested.left;slot.child_count=1;
                if(!search->note_copy(2*sizeof(uint64_t),err))return false;
              }
            }
          }
          return true;
        }();
        row.restore_work=extra_work-restore_begin;result.restore_work+=row.restore_work;
        auto& accounting=search->accounting;
        accounting.envelope_tiles=accounting.envelope_classes_completed=accounting.envelope_node_class_cells=0;
        uint64_t lower{};bool evaluated{};
        if(restored){
          row.dp_started=true;++result.dp_attempts;const auto begin=extra_work;
          evaluated=pass(false,lower,active,accounting);row.bound_work=extra_work-begin;result.bound_work+=row.bound_work;
        }
        row.work=row.restore_work+row.bound_work;row.source_copy_bytes=search->own_copy_bytes-copy_begin;
        row.tiles=accounting.envelope_tiles;row.classes_completed=accounting.envelope_classes_completed;
        row.node_class_cells=accounting.envelope_node_class_cells;row.cancelled=result.cancelled;
        result.bound_tiles+=row.tiles;result.bound_classes_completed+=row.classes_completed;result.bound_node_class_cells+=row.node_class_cells;
        if(evaluated){
          row.completed=row.lower_bound_available=true;row.lower_bound=lower;row.pruned=lower>=row.upper_bound;
          ++result.bounds_completed;if(row.pruned)++result.pruned_prefixes;if(row.exact)++result.exact_leaves_completed;
        }
        if(trace_ready){search->trace->prefixes[trace_index]=row;search->trace->prefix_copy_bytes=trace_final_copy;
          search->trace->initial.domain.memory->note_copy(sizeof(row));}
        if(!evaluated){failed(rs_chart_optimize_stop::resource_limit);return true;}
        if(row.pruned){complete_prefixes=completed_next;completed_here=here_next;continue;}
        if(!row.exact){
          frame next{};next.rank=row.prefix_ordinal;next.rank_available=row.prefix_ordinal_available;
          next.identity=identity;next.parent_row=trace_ready?trace_index:none;
          const auto begin=extra_work;const bool controlled=active.take()&&search->note_copy(sizeof(frame),err);
          result.control_work+=extra_work-begin;
          if(!controlled){failed(rs_chart_optimize_stop::resource_limit);return true;}
          frames[++depth]=next;complete_prefixes=completed_next;completed_here=here_next;continue;
        }
        ++result.provisional_gains;
        if(result.witness_attempts==result.max_extra_witnesses){
          fail(err,errc::resource_limit,result.witness_attempts,"RS chart extra witness limit reached");
          failed(rs_chart_optimize_stop::witness_limit);return true;
        }
        ++result.witness_attempts;const auto witness_begin=extra_work;
        auto chosen_output=output;
        if(resident&&resident->role==1)chosen_output.memory=&resident->alternate;
        rs_fold candidate{};rs_joint_metrics emission{};rs_score_metrics verification{};
        const bool verified=[&]() noexcept {
          rs_materialize_detail::tree chosen{query_memory};
          if(!snapshot(bound,maps,hierarchy,data,false,chosen,active,accounting))return false;
          ++result.emission_attempts;
          const bool emitted=candidate.emit_fixed_tree(carrier,chosen,chosen_output,query_memory,active,emission,rs_normalization::explicit_binary,err);
          if(!add(search->extra_nodes,emission.materialized_nodes,err)||!add(search->extra_members,emission.materialized_clade_members,err)||
             !add(search->extra_topology,emission.topology_copy_bytes,err)||!emitted)return false;
          ++result.emissions_completed;++result.whole_score_attempts;
          const bool scored=candidate.score({allowance.work.max_work-extra_work},verification,err,&query_memory);
          if(!add(extra_work,verification.work,err)||!add(search->extra_verification,verification.work,err))return false;
          if(scored)++result.whole_scores_completed;
          if(!scored||!active.take(0))return false;
          if(verification.score!=lower||verification.score>=result.upper_bound||verification.score<bounds.lower_bound)
            return fail(err,errc::invalid_graph,0,"RS chart DFS whole witness disagrees with its exact rows");
          uint64_t controls{},trace_copies{};
          if(!checked_add(bound.ports.size(),2,controls)||
             (search->trace&&(!checked_mul(bound.ports.size(),sizeof(rs_chart_prefix_port_metrics),trace_copies)||
               !checked_add(search->trace->selected_copy_bytes,trace_copies,trace_copies))))
            return fail(err,errc::overflow,0,"RS chart selected witness publication overflows");
          if(!active.take(controls)||!search->note_copy(sizeof(rs_score_metrics),err))return false;
          uint64_t retained_copy{};
          if(resident&&(!checked_mul(bound.ports.size(),sizeof(rs_scaffold_part),retained_copy)||
             !search->note_copy(retained_copy,err)))return false;
          // No fallible operation follows the joint witness/coordinate swap.
          if(search->trace){
            for(size_t p=0;p<bound.ports.size();++p){const auto& choice=bound.ports[p].requested;
              search->trace->selected[p]={p,choice.cut,choice.partition,choice.left,choice.right};}
            search->trace->initial.domain.memory->note_copy(trace_copies-search->trace->selected_copy_bytes);
            search->trace->selected_copy_bytes=trace_copies;
          }
          if(resident){
            for(size_t p=0;p<bound.ports.size();++p)resident->incumbent[p]=bound.ports[p].requested;
            resident->role=resident->role==1?2:1;
          }
          destination.storage_=ogi::move(candidate.storage_);
          result.verification=verification;result.upper_bound=verification.score;result.returned_identity=false;
          result.selected_derivation=row.prefix_ordinal;result.selected_derivation_available=row.prefix_ordinal_available;
          ++result.improvements;result.improved=true;return true;
        }();
        result.witness_work+=extra_work-witness_begin;
        if(!verified){failed(rs_chart_optimize_stop::resource_limit);return true;}
        complete_prefixes=completed_next;completed_here=here_next;
        if(bounds.lower_bound==result.upper_bound){finish(rs_chart_optimize_stop::root_bound);return true;}
      }
}

bool rs_chart_session_detail::core::initialize(rs_chart_band band,error& err,ogi::stop_token cancellation) noexcept {
  result={};result.max_prefixes=limits.max_prefixes;result.max_extra_witnesses=limits.max_extra_witnesses;
  auto family=limits.family;family.kernel.cancellation=cancellation;const auto output_options=options();
  const auto outcome=rs_part_family::chart_selected(*ordered[0],ordered+1,count-1,nullptr,0,&band,destination,
    output_options,domain_memory,query_memory,family,result.initial,err,nullptr,nullptr,&request);
  if(!result.initial.bounds.completed){
    const auto& initial=result.initial.bounds;result.status=initial.status;result.outcome=outcome;
    result.cancelled=result.cancelled||result.initial.cancelled;
    result.stop_error=outcome==rs_scaffold_outcome::retained_incomplete?initial.stop_error:err;
    result.stop=result.cancelled?rs_chart_optimize_stop::cancelled:
      outcome==rs_scaffold_outcome::retained_incomplete?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
    result.witness_verified=initial.witness_verified;result.returned_identity=initial.returned_identity;
    if(initial.witness_verified){
      result.verification=initial.verification;
      if(!request.note_copy(sizeof(rs_score_metrics),err))result.outcome=rs_scaffold_outcome::unavailable;
      result.upper_bound=initial.verification.score;result.selected_derivation=0;result.selected_derivation_available=true;
      result.lower_bound=initial.lower_bound;result.lower_bound_available=initial.lower_bound_available;
    }
    if(!request.refresh(err)||result.outcome==rs_scaffold_outcome::unavailable){
      if(result.witness_verified){destination.storage_.clear();}
      result.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
      result.outcome=rs_scaffold_outcome::unavailable;result.stop_error=err;result.witness_verified=result.returned_identity=false;
      result.upper_bound=result.lower_bound=0;result.lower_bound_available=result.selected_derivation_available=false;result.verification={};
    }
  }
  if(result.witness_verified&&destination.usable())role=1;
  return result.outcome!=rs_scaffold_outcome::unavailable;
}
bool rs_chart_session_detail::create(core*& out,const rs_fold* const* ordered,size_t count,const uint64_t* aliases,
    rs_chart_band band,output_configuration output,memory_budget& primary,memory_budget& alternate,
    memory_budget& domain_memory,memory_budget& query,rs_chart_session_limits limits,
    rs_chart_optimize_metrics& report,rs_fold& incumbent,uint64_t& role,error& err,
    rs_chart_execution_detail::context* execution,rs_chart_builder_detail::version* compiled,
    uint64_t* projection_work,uint64_t* projection_copy_bytes) noexcept {
  if(out||!count||!ordered||!aliases)return fail(err,errc::invalid_graph,0,"RS chart resident core has invalid snapshot");
  for(size_t i=0;i<count;++i)if(!ordered[i]||aliases[i]>i||aliases[aliases[i]]!=aliases[i])
    return fail(err,errc::invalid_graph,i,"RS chart resident alias ordinal is invalid");
  const auto cancellation=limits.family.kernel.cancellation;limits.family.kernel.cancellation={};
  auto* allocation=domain_memory.allocate(sizeof(core),err);if(!allocation)return false;
  out=::new(allocation) core{domain_memory,query,primary,alternate,ordered,aliases,count,output,limits,report,incumbent,role};
  out->prepared=compiled;
  struct execution_scope {
    core& value;
    ~execution_scope(){value.execution=nullptr;}
  } borrowed{*out};
  out->execution=execution;
  const bool initialized=out->initialize(band,err,cancellation);
  if(projection_work)*projection_work=out->projection_work;
  if(projection_copy_bytes)*projection_copy_bytes=out->projection_copy_bytes;
  return initialized;
}
void rs_chart_session_detail::destroy(core*& value) noexcept {
  if(!value)return;
  auto& memory=value->domain_memory;value->~core();memory.deallocate(value);value=nullptr;
}
bool rs_chart_session_detail::advance(core& value,uint64_t quota,uint64_t& completed,error& err,ogi::stop_token cancellation,
    rs_chart_execution_detail::context* execution) noexcept {
  if(!quota)return true;
  auto& result=value.result;
  if(!value.request.refresh(err)||result.work>value.request.max_work)
    return fail(err,errc::overflow,result.work,"RS chart resident allowance is invalid");
  rs_envelope_limits allowance{.work={value.request.max_work-result.work},.max_classes=value.limits.family.kernel.max_classes,
    .tile_classes=value.limits.family.kernel.tile_classes,.cancellation=cancellation,.retain_rows=false};
  uint64_t extra_work{};const auto output=value.options();
  batch transaction{*value.ordered[0],value.bound,value.maps,value.hierarchy,value.data,value.plane,value.inside,
    value.frames,value.depth,value.destination,output,value.query_memory,&value.request,result.initial,result.initial.bounds,
    allowance,extra_work,value.width,value.cells,&value,execution};
  if(!transaction.run(quota,completed,err))return false;
  return result.outcome!=rs_scaffold_outcome::unavailable;
}
bool rs_chart_session_detail::inspect(const core& value,core_view& out,error&) noexcept {
  out={&value.bound,&value.hierarchy,&value.frames,&value.incumbent,uint64_t(value.depth)};return true;
}
uint64_t rs_chart_session_detail::option_source_ordinal(const core& value,const rs_fold& source) noexcept {
  return value.maps.key(source);
}
bool rs_chart_session_detail::position(const core& value,uint64_t& depth,uint64_t& ordinal,error& err) noexcept {
  if(value.result.completed||value.result.stop!=rs_chart_optimize_stop::none||
     value.result.outcome==rs_scaffold_outcome::unavailable){depth=ordinal=0;return true;}
  if(value.depth>=value.frames.size()||value.depth>=value.bound.ports.size()||
     value.frames[value.depth].next>=value.bound.ports[value.depth].derivations)
    return fail(err,errc::invalid_graph,value.depth,"RS chart paused cursor is not a next transaction");
  depth=value.depth+1;ordinal=value.frames[value.depth].next;return true;
}
namespace {
bool chart_coordinate(const rs_scaffold_detail::domain& bound,size_t index,const rs_scaffold_part& choice,error& err) noexcept {
  const auto& port=bound.ports[index];
  if(choice.cut!=port.requested.cut||choice.partition>=port.partition_count)
    return fail(err,errc::invalid_graph,index,"RS chart saved partition coordinate is invalid");
  const auto& part=bound.partitions[size_t(port.partition_begin+choice.partition)];
  if(choice.left>=part.count[0]||choice.right>=part.count[1])
    return fail(err,errc::invalid_graph,index,"RS chart saved choice coordinate is invalid");
  return true;
}
}
bool rs_chart_session_detail::restore(core& value,const frame* frames,size_t count,uint64_t depth,
    const rs_scaffold_part* selection,const rs_scaffold_part* incumbent,const rs_chart_optimize_metrics& saved,
    rs_chart_session_limits frozen,error& err) noexcept {
  if(!count||count!=value.bound.ports.size()||count!=value.frames.size()||count!=value.incumbent.size()||
     depth>=count||!frames||!selection||!incumbent||saved.work>frozen.family.kernel.work.max_work||
     !saved.witness_verified||saved.completed||saved.optimal||saved.stop!=rs_chart_optimize_stop::none||
     saved.outcome!=rs_scaffold_outcome::retained_incomplete||saved.initial.bounds.part_count!=count||
     saved.max_prefixes!=frozen.max_prefixes||saved.max_extra_witnesses!=frozen.max_extra_witnesses)
    return fail(err,errc::invalid_graph,depth,"RS chart saved resident state is invalid");
  for(size_t i=0;i<count;++i){
    if(!chart_coordinate(value.bound,i,selection[i],err)||!chart_coordinate(value.bound,i,incumbent[i],err))return false;
    if(frames[i].next>value.bound.ports[i].derivations||(!frames[i].rank_available&&frames[i].rank)||
       (i==depth&&frames[i].next==value.bound.ports[i].derivations))
      return fail(err,errc::invalid_graph,i,"RS chart saved local cursor is invalid");
    if(i<=depth){
      if(!i){if(frames[i].rank||!frames[i].rank_available||!frames[i].identity)
        return fail(err,errc::invalid_graph,i,"RS chart saved root frame is invalid");}
      else {
        const auto& parent=frames[i-1];const auto& parent_port=value.bound.ports[i-1];
        if(!parent.next)return fail(err,errc::invalid_graph,i,"RS chart saved active parent has no selected ordinal");
        uint64_t expected{};const bool available=parent.rank_available&&
          checked_mul(parent.rank,parent_port.derivations,expected)&&checked_add(expected,parent.next-1,expected);
        if(available!=frames[i].rank_available||(available&&frames[i].rank!=expected)||
           frames[i].identity!=(parent.identity&&parent.next==1))
          return fail(err,errc::invalid_graph,i,"RS chart saved active rank path is invalid");
        const auto& coordinate=selection[i-1];const auto& part=value.bound.partitions[size_t(parent_port.partition_begin+coordinate.partition)];
        uint64_t local{};
        if(!checked_mul(coordinate.left,part.count[1],local)||!checked_add(local,coordinate.right,local)||
           !checked_add(local,part.metrics.derivation_offset,local)||local!=parent.next-1)
          return fail(err,errc::invalid_graph,i,"RS chart saved selected path and cursor disagree");
      }
    }
  }
  uint64_t phases=saved.initial.work;
  const uint64_t phase_values[]{saved.setup_work,saved.control_work,saved.restore_work,saved.bound_work,saved.witness_work};
  for(const auto amount:phase_values)if(!checked_add(phases,amount,phases))return fail(err,errc::overflow,0,"RS chart saved phase work overflows");
  uint64_t source_copies{},restored_copies{};
  if(!checked_add(saved.initial.source_copy_bytes,saved.extra_copy_bytes,source_copies)||
     !checked_mul(count,sizeof(frame)+2*sizeof(rs_scaffold_part),restored_copies))
    return fail(err,errc::overflow,0,"RS chart saved copy accounting overflows");
  if(phases!=saved.work||source_copies!=saved.source_copy_bytes||saved.verification_work<saved.initial.bounds.verification_work||
     saved.materialized_nodes<saved.initial.bounds.materialized_nodes||
     saved.materialized_clade_members<saved.initial.bounds.materialized_clade_members||
     saved.topology_copy_bytes<saved.initial.bounds.topology_copy_bytes)
    return fail(err,errc::invalid_graph,0,"RS chart saved accounting is inconsistent");
  value.limits=frozen;value.limits.family.kernel.cancellation={};value.request.max_work=frozen.family.kernel.work.max_work;
  value.request.own_copy_bytes=saved.extra_copy_bytes;value.request.accounting={};
  value.request.extra_verification=saved.verification_work-saved.initial.bounds.verification_work;
  value.request.extra_nodes=saved.materialized_nodes-saved.initial.bounds.materialized_nodes;
  value.request.extra_members=saved.materialized_clade_members-saved.initial.bounds.materialized_clade_members;
  value.request.extra_topology=saved.topology_copy_bytes-saved.initial.bounds.topology_copy_bytes;
  for(size_t i=0;i<count;++i){value.frames[i]=frames[i];value.frames[i].parent_row=none;
    value.bound.ports[i].requested=selection[i];value.incumbent[i]=incumbent[i];}
  value.query_memory.note_copy(restored_copies);
  value.depth=size_t(depth);value.result=saved;return true;
}
bool rs_chart_session_detail::core::emit(const rs_scaffold_part* choices,size_t count,rs_fold& destination,
    const load_options& output,rs_limits cap,uint64_t& work_count,rs_score_metrics& verification,error& err,
    ogi::stop_token cancellation) noexcept {
  if(count!=bound.ports.size()||(count&&!choices))return fail(err,errc::invalid_graph,count,"RS chart restore incumbent extent is invalid");
  for(size_t i=0;i<count;++i)if(!chart_coordinate(bound,i,choices[i],err))return false;
  for(size_t i=0;i<count;++i)bound.ports[i].requested=choices[i];
  rs_envelope_limits local{.work=cap,.max_classes=limits.family.kernel.max_classes,
    .tile_classes=limits.family.kernel.tile_classes,.cancellation=cancellation,.retain_rows=false};
  bool cancelled{};meter work{local,work_count,cancelled,err};rs_scaffold_metrics accounting{};rs_joint_metrics emission{};
  rs_materialize_detail::tree selected{query_memory};
  if(!snapshot(bound,maps,hierarchy,data,false,selected,work,accounting)||
     !destination.emit_fixed_tree(*ordered[0],selected,output,query_memory,work,emission,rs_normalization::explicit_binary,err))return false;
  const bool scored=destination.score({cap.max_work-work_count},verification,err,&query_memory);
  if(!add(work_count,verification.work,err)||!scored||!work.take(0))return false;
  return true;
}
bool rs_chart_session_detail::materialize(core& value,const rs_scaffold_part* choices,size_t count,rs_fold& destination,
    const load_options& output,rs_limits cap,uint64_t& work_count,rs_score_metrics& verification,error& err,
    ogi::stop_token cancellation) noexcept {
  return value.emit(choices,count,destination,output,cap,work_count,verification,err,cancellation);
}

rs_scaffold_outcome rs_part_family::chart_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query,rs_part_family_limits limits,rs_chart_metrics& report,error& err,rs_chart_trace* trace) noexcept {
  return chart_selected(carrier,sources,source_count,parts,part_count,nullptr,destination,output,memory,query,limits,report,err,trace,nullptr);
}
rs_scaffold_outcome rs_part_family::chart_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    rs_chart_band band,rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,
    rs_part_family_limits limits,rs_chart_metrics& report,error& err,rs_chart_trace* trace) noexcept {
  return chart_selected(carrier,sources,source_count,nullptr,0,&band,destination,output,memory,query,limits,report,err,trace,nullptr);
}

rs_scaffold_outcome rs_part_family::chart_optimize_selected(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,const rs_chart_band* band,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query,rs_part_family_limits limits,uint64_t max_prefixes,uint64_t max_extra_witnesses,
    rs_chart_optimize_metrics& report,error& err,rs_chart_optimize_trace* trace) noexcept {
  report={};report.max_prefixes=max_prefixes;report.max_extra_witnesses=max_extra_witnesses;
  chart_search_request request{query,report,trace,limits.kernel.work.max_work};
  const auto outcome=chart_selected(carrier,sources,source_count,parts,part_count,band,destination,output,memory,query,
    limits,report.initial,err,trace?&trace->initial:nullptr,nullptr,&request);
  if(!report.initial.bounds.completed){
    const auto& initial=report.initial.bounds;report.status=initial.status;report.outcome=outcome;
    report.cancelled=report.cancelled||report.initial.cancelled;
    report.stop_error=outcome==rs_scaffold_outcome::retained_incomplete?initial.stop_error:err;
    report.stop=report.cancelled?rs_chart_optimize_stop::cancelled:
      outcome==rs_scaffold_outcome::retained_incomplete?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
    report.witness_verified=initial.witness_verified;report.returned_identity=initial.returned_identity;
    if(initial.witness_verified){
      report.verification=initial.verification;
      if(!request.note_copy(sizeof(rs_score_metrics),err))report.outcome=rs_scaffold_outcome::unavailable;
      report.upper_bound=initial.verification.score;report.selected_derivation=0;report.selected_derivation_available=true;
      report.lower_bound=initial.lower_bound;report.lower_bound_available=initial.lower_bound_available;
    }
    if(!request.refresh(err)||report.outcome==rs_scaffold_outcome::unavailable){
      if(report.witness_verified){destination.storage_.clear();}
      report.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
      report.outcome=rs_scaffold_outcome::unavailable;report.stop_error=err;report.witness_verified=report.returned_identity=false;
      report.upper_bound=report.lower_bound=0;report.lower_bound_available=report.selected_derivation_available=false;report.verification={};
    }
  }
  return report.outcome;
}
rs_scaffold_outcome rs_part_family::chart_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,rs_fold& destination,const load_options& output,memory_budget& memory,
    memory_budget& query,rs_part_family_limits limits,uint64_t max_prefixes,uint64_t max_extra_witnesses,
    rs_chart_optimize_metrics& report,error& err,rs_chart_optimize_trace* trace) noexcept {
  return chart_optimize_selected(carrier,sources,source_count,parts,part_count,nullptr,destination,output,memory,query,
    limits,max_prefixes,max_extra_witnesses,report,err,trace);
}
rs_scaffold_outcome rs_part_family::chart_optimize(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    rs_chart_band band,rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,
    rs_part_family_limits limits,uint64_t max_prefixes,uint64_t max_extra_witnesses,
    rs_chart_optimize_metrics& report,error& err,rs_chart_optimize_trace* trace) noexcept {
  return chart_optimize_selected(carrier,sources,source_count,nullptr,0,&band,destination,output,memory,query,
    limits,max_prefixes,max_extra_witnesses,report,err,trace);
}

rs_scaffold_outcome rs_part_family::chart_prefix_selected(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,const rs_chart_band* band,uint64_t prefix_count,uint64_t prefix_ordinal,
    rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_chart_prefix_metrics& report,error& err,rs_chart_prefix_trace* trace,chart_fanout_request* fanout) noexcept {
  report={};report.prefix_count=prefix_count;report.prefix_ordinal=prefix_ordinal;report.ranked=band!=nullptr;
  chart_prefix_request request{query,report,trace,fanout};
  const auto outcome=chart_selected(carrier,sources,source_count,parts,part_count,band,destination,output,memory,query,
    limits,report.initial,err,trace?&trace->initial:nullptr,&request);
  if(!report.initial.bounds.completed){
    const auto& initial=report.initial.bounds;report.status=initial.status;report.outcome=outcome;
    report.cancelled=report.cancelled||report.initial.cancelled;
    report.stop_error=outcome==rs_scaffold_outcome::retained_incomplete?initial.stop_error:err;
    report.witness_verified=initial.witness_verified;
    if(initial.witness_verified){report.global_upper_bound=initial.verification.score;report.global_ua_score=initial.verification.ua_score;}
    if(!request.refresh(err)){
      if(report.witness_verified){destination.storage_.clear();}
      report.status=rs_status::invalid;report.outcome=rs_scaffold_outcome::unavailable;report.stop_error=err;
      report.witness_verified=false;report.global_upper_bound=report.global_ua_score=0;
    }
  }
  return report.outcome;
}
rs_scaffold_outcome rs_part_family::chart_prefix_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,uint64_t prefix_count,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query,rs_part_family_limits limits,rs_chart_prefix_metrics& report,error& err,
    rs_chart_prefix_trace* trace) noexcept {
  return chart_prefix_selected(carrier,sources,source_count,parts,part_count,nullptr,prefix_count,0,destination,output,
    memory,query,limits,report,err,trace);
}
rs_scaffold_outcome rs_part_family::chart_prefix_bounds(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    rs_chart_band band,uint64_t prefix_count,uint64_t prefix_ordinal,rs_fold& destination,const load_options& output,
    memory_budget& memory,memory_budget& query,rs_part_family_limits limits,rs_chart_prefix_metrics& report,error& err,
    rs_chart_prefix_trace* trace) noexcept {
  return chart_prefix_selected(carrier,sources,source_count,nullptr,0,&band,prefix_count,prefix_ordinal,destination,output,
    memory,query,limits,report,err,trace);
}
rs_scaffold_outcome rs_part_family::chart_fanout_selected(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,const rs_chart_band* band,uint64_t parent_count,uint64_t parent_ordinal,
    uint64_t max_children,rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,
    rs_part_family_limits limits,rs_chart_fanout_metrics& report,error& err,rs_chart_fanout_trace* trace) noexcept {
  report={};report.max_children=max_children;
  chart_fanout_request request{query,report,trace,limits.kernel.work.max_work};
  chart_prefix_selected(carrier,sources,source_count,parts,part_count,band,parent_count,parent_ordinal,destination,output,
    memory,query,limits,report.parent,err,trace?&trace->parent:nullptr,&request);
  if(!report.parent.completed){
    const auto& parent=report.parent;report.status=parent.status;report.outcome=parent.outcome;
    report.stop_error=parent.stop_error;report.cancelled=report.cancelled||parent.cancelled;
    report.witness_verified=parent.witness_verified;report.global_upper_bound=parent.global_upper_bound;report.global_ua_score=parent.global_ua_score;
    if(report.outcome==rs_scaffold_outcome::retained_incomplete)
      report.stop=report.cancelled?rs_chart_fanout_stop::cancelled:rs_chart_fanout_stop::resource_limit;
    if(!request.refresh(err)){
      if(report.witness_verified){destination.storage_.clear();}
      report.status=rs_status::invalid;report.outcome=rs_scaffold_outcome::unavailable;report.stop_error=err;
      report.witness_verified=false;report.global_upper_bound=report.global_ua_score=0;
    }
  }
  return report.outcome;
}
rs_scaffold_outcome rs_part_family::chart_prefix_fanout(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    const rs_scaffold_part* parts,size_t part_count,uint64_t parent_count,uint64_t max_children,
    rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_chart_fanout_metrics& report,error& err,rs_chart_fanout_trace* trace) noexcept {
  return chart_fanout_selected(carrier,sources,source_count,parts,part_count,nullptr,parent_count,0,max_children,destination,
    output,memory,query,limits,report,err,trace);
}
rs_scaffold_outcome rs_part_family::chart_prefix_fanout(const rs_fold& carrier,const rs_fold* const* sources,size_t source_count,
    rs_chart_band band,uint64_t parent_count,uint64_t parent_ordinal,uint64_t max_children,
    rs_fold& destination,const load_options& output,memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_chart_fanout_metrics& report,error& err,rs_chart_fanout_trace* trace) noexcept {
  return chart_fanout_selected(carrier,sources,source_count,nullptr,0,&band,parent_count,parent_ordinal,max_children,destination,
    output,memory,query,limits,report,err,trace);
}
namespace rs_conditional_chart_detail {
namespace {
using source_owner=rs_chart_builder_detail::source_owner;
using fragment_owner=rs_chart_builder_detail::fragment_owner;
using copy_scope=rs_chart_builder_detail::copy_scope;
using phase_scope=rs_chart_builder_detail::phase_scope;
using access=rs_chart_builder_detail::version;
struct count {uint64_t value{1};
bool available{true};
};
count product(count a,count b) noexcept {
  if((a.available&&!a.value)||(b.available&&!b.value))return {0,true};
  count out{};
  out.available=a.available&&b.available&&checked_mul(a.value,b.value,out.value);
  if(!out.available)out.value=0;
  return out;
}
count sum(count a,count b) noexcept {
  count out{};
  out.available=a.available&&b.available&&checked_add(a.value,b.value,out.value);
  if(!out.available)out.value=0;
  return out;
}
struct context_record {
  uint64_t source{},preorder{};
  buffer<rs_conditional_annotation> nodes;
  explicit context_record(memory_budget& m) noexcept:nodes{m,true}{}
};
struct partition_record {
  uint64_t source{},root[2]{},leaves[2]{};
  // Additive local mode owns exact side geometry; legacy source-backed
  // partitions leave these banks empty and retain their old lookup contract.
  buffer<uint64_t> owned_members[2];
  buffer<context_record*> sides[2];
  explicit partition_record(memory_budget& m) noexcept
    :owned_members{buffer<uint64_t>{m,true},buffer<uint64_t>{m,true}},
     sides{buffer<context_record*>{m,true},buffer<context_record*>{m,true}}{}
};
struct family_record {
  memory_budget& memory;
  uint64_t refs{1},revision{};
  buffer<partition_record*> parts;
  explicit family_record(memory_budget& m,uint64_t r) noexcept:memory{m},revision{r},parts{m,true}{}
  ~family_record(){for(auto* p:parts){for(auto& side:p->sides)for(auto* c:side){c->~context_record();
  memory.deallocate(c);
  }
    p->~partition_record();
    memory.deallocate(p);
    }}
};
struct normalization_scope {
  rs_conditional_chart_update_metrics& report;
  ~normalization_scope(){auto& r=report.update;
    // Normalization is compiled-language work even when discovered while
    // constructing a persistent family. Keep the existing phase sum exact.
    r.family_work-=report.normalization_work;
    r.compile_work+=report.normalization_work;
  }
};
void drop_family(family_record*& p) noexcept {
  if(!p)return;
  auto* old=ogi::exchange(p,nullptr);
  if(!ogi::confined_ref_count_ops::release_last(old->refs))return;
  auto& m=old->memory;
  old->~family_record();
  m.deallocate(old);
}
bool note(memory_budget& m,uint64_t bytes,meter& work,copy_scope& copies) noexcept {
  return work.take()&&copies.note(m,bytes,work.err);
}
// Only values are copied; owner pointers are acquired separately before slots.
bool copy_context(context_record& out,const context_record& in,memory_budget& m,meter& work,copy_scope& copies) noexcept {
  out.source=in.source;
  out.preorder=in.preorder;
  for(const auto& node:in.nodes)
    if(!work.take()||!out.nodes.push(node,work.err)||!copies.note(m,sizeof(node),work.err))return false;
  return true;
}
bool same_context(const context_record& a,const context_record& b,meter& work,bool& equal) noexcept {
  equal=false;
  if(!work.take())return false;
  if(a.nodes.size()!=b.nodes.size())return true;
  for(size_t i=0;i<a.nodes.size();++i){if(!work.take())return false;
    const auto& x=a.nodes[i];
    const auto& y=b.nodes[i];
    if(x.kind!=y.kind||x.value!=y.value||x.left!=y.left||x.right!=y.right)return true;
    }
  equal=true;
  return true;
}
}
struct version {
  memory_budget& memory;
  uint64_t refs{1};
  configuration cfg{};
  rs_fold local_carrier;
  uint64_t local_legacy_origins{};
  buffer<source_owner*> pins;
  buffer<const rs_fold*> ordered;
  buffer<uint64_t> aliases;
  buffer<rs_conditional_port_metrics> ports;
  bool local_mode{};
  bool hidden_choices{};
  rs_local_contributor_detail::expression_bank expressions;
  buffer<count> expression_words;
  buffer<uint64_t> local_expression_roots;
  buffer<rs_local_contributor_detail::range> local_port_members;
  buffer<uint64_t> local_plan_order;
  buffer<uint64_t> local_members;
  buffer<family_record*> families;
  buffer<fragment_owner*> fragments;
  fragment_owner* outside{};
  buffer<rs_conditional_annotation> outside_tree;
  buffer<count> words;
  count total{};
  uint64_t shape[4]{};
  explicit version(memory_budget& m) noexcept:memory{m},pins{m,true},ordered{m,true},aliases{m,true},
    ports{m,true},expressions{m},expression_words{m,true},local_expression_roots{m,true},local_port_members{m,true},local_plan_order{m,true},local_members{m,true},families{m,true},fragments{m,true},outside_tree{m,true},words{m,true}{}
  ~version(){rs_chart_builder_detail::drop_fragment(outside);
    for(auto*& f:fragments)rs_chart_builder_detail::drop_fragment(f);
    for(auto*& f:families)drop_family(f);
    for(auto*& p:pins)rs_chart_builder_detail::drop_source(p);
    }
};
bool version_policy::try_retain(version* value) noexcept {
  return ogi::confined_ref_count_ops::try_retain(value->refs);
}
void version_policy::release(version* value) noexcept {
  if(!ogi::confined_ref_count_ops::release_last(value->refs))return;
  auto& memory=value->memory;value->~version();memory.deallocate(value);
}
bool uses_budget(const version& v,const memory_budget* m) noexcept {
  if(m==&v.memory)return true;
  for(const auto* s:v.ordered)if(access::uses(*s,m))return true;
  return false;
}
uint64_t legacy_origins(const version& v) noexcept {return v.local_mode?v.local_legacy_origins:v.cfg.donors;}
bool local_model(const version& v) noexcept {return v.local_mode;}
bool port_expression_root(const version& v,uint64_t p,uint64_t& out,error& err) noexcept {
  if(p>=v.ports.size())return fail(err,errc::invalid_graph,p,"conditional expression port is unavailable");
  out=v.local_mode?v.local_expression_roots[size_t(p)]:none;return true;
}
bool io_sources(const rs_fold& carrier,const rs_fold* const* donors,size_t n,
    const memory_budget* const* roles,size_t role_count,error& err) noexcept {
  if(!access::fixed(carrier)||(n&&!donors)||(role_count&&!roles))
    return fail(err,errc::invalid_graph,0,"conditional chart needs ready fixed sources and budget roles");
  if(n>64)return fail(err,errc::resource_limit,n,"conditional chart donor count is outside its limit");
  for(size_t i=0;i<role_count;++i){
    if(!roles[i]||access::uses(carrier,roles[i]))return fail(err,errc::invalid_graph,i,"conditional chart role aliases carrier backing");
    for(size_t j=0;j<i;++j)if(roles[i]==roles[j])return fail(err,errc::invalid_graph,i,"conditional chart roles must be distinct");
  }
  for(size_t s=0;s<n;++s){if(!donors[s]||!access::fixed(*donors[s]))
      return fail(err,errc::unsupported,s,"conditional chart contributor must be fixed");
    for(size_t i=0;i<role_count;++i)if(access::uses(*donors[s],roles[i]))
      return fail(err,errc::invalid_graph,s,"conditional chart role aliases contributor backing");
      }
  return true;
}
namespace {
bool allocate_version(version_owner& out,memory_budget& m,meter& work) noexcept {
  if(!work.take(2))return false;
  void* p=m.allocate(sizeof(version),work.err);
  if(!p)return false;
  out.reset_adopt(::new(p) version{m});
  return true;
}
bool index_source(version& v,const rs_fold& input,source_owner*& out,meter& work,copy_scope& copies) noexcept {
  if(!work.take(2))return false;
  void* p=v.memory.allocate(sizeof(source_owner),work.err);
  if(!p)return false;
  out=::new(p) source_owner{v.memory};
  if(!out->map.source.share_from(input,work.err)||!copies.note(v.memory,sizeof(rs_fold*),work.err))return false;
  rs_scaffold_metrics r{};
  const bool ok=walk_tree(out->map.source,out->map.tree,v.memory,work,r);
  return copies.nested(r.source_copy_bytes,work.err)&&ok;
}
bool set_ports(const version& v,source_owner& owner,meter& work) noexcept {
  auto& map=owner.map;
  if(!map.ports.resize(size_t(map.source.node_count()),work.err))return false;
  for(auto& p:map.ports){if(!work.take())return false;
  p=none;
  }
  for(size_t p=0;p<v.ports.size();++p){uint64_t found{};
    if(!locate(*v.ordered[0],v.ports[p].carrier_cut,map.source,map.tree,found,work))return false;
    if(found==none){if(v.ports[p].role==rs_conditional_port_role::mandatory)
        return fail(work.err,errc::unsupported,p,"conditional chart contributor removes a mandatory clade");
      continue;
      }
    map.ports[size_t(found)]=p;
    }
  return work.take(0);
}
bool make_plan(version& v,const rs_conditional_port_spec* input,size_t n,meter& work,copy_scope& copies) noexcept {
  if((n&&!input)||!v.cfg.band.min_leaves||v.cfg.band.min_leaves>v.cfg.band.max_leaves)
    return fail(work.err,errc::invalid_graph,0,"conditional chart plan span or band is invalid");
  const auto& carrier=*v.ordered[0];
  const auto& tree=v.pins[0]->map.tree;
  for(size_t i=0;i<n;++i){if(!work.take())return false;
  const auto& p=input[i];
  const auto* node=carrier.node(p.carrier_cut);
    if(!node||p.carrier_cut==carrier.root()||node->logical_leaf!=none||node->clade.count<v.cfg.band.min_leaves||node->clade.count>v.cfg.band.max_leaves||
       (p.role!=rs_conditional_port_role::mandatory&&p.role!=rs_conditional_port_role::optional))
      return fail(work.err,errc::invalid_graph,i,"conditional chart plan needs proper internal clades in its band");
    for(size_t j=0;j<i;++j){if(!work.take())return false;
    if(input[j].carrier_cut==p.carrier_cut)
        return fail(work.err,errc::invalid_graph,i,"conditional chart plan repeats a clade");
        }}
  for(size_t order=0;order<tree.preorder.size();++order){if(!work.take())return false;
    const auto id=tree.preorder[order];
    for(size_t i=0;i<n;++i){if(!work.take())return false;
    if(input[i].carrier_cut!=id)continue;
      rs_conditional_port_metrics p{};
      p.ordinal=v.ports.size();
      p.carrier_preorder=order;
      p.carrier_cut=id;
      p.depth=1;
      p.leaves=carrier.node(id)->clade.count;
      p.role=input[i].role;
      auto ancestor=tree.parent[size_t(id)];
      while(ancestor!=carrier.root()){
        if(!work.take())return false;
        bool found{};
        for(size_t j=0;j<v.ports.size();++j){if(!work.take())return false;
        if(v.ports[j].carrier_cut==ancestor){p.parent=j;
        p.depth=v.ports[j].depth+1;
        found=true;
        break;
        }}
        if(found)break;
        ancestor=tree.parent[size_t(ancestor)];
        }
      if(!v.ports.push(p,work.err)||!copies.note(v.memory,sizeof(p),work.err))return false;
      if(p.role==rs_conditional_port_role::mandatory)++v.cfg.mandatory;
      else ++v.cfg.optional;
    }}
  if(v.ports.size()!=n)return fail(work.err,errc::invalid_graph,0,"conditional chart plan includes an unreachable clade");
  for(size_t p=0;p<n;++p){if(!work.take())return false;
    if(v.ports[p].role!=rs_conditional_port_role::optional)continue;
    const auto parent=v.ports[p].parent;
    if(parent==none)
      return fail(work.err,errc::invalid_graph,p,"optional chart clade needs a selected parent");
  }
  return true;
}
bool annotate(const version& v,const source_map& source,uint64_t root,uint64_t owner,
    context_record& out,memory_budget& memory,meter& work,copy_scope& copies) noexcept {
  struct frame {uint64_t node{},child[2]{},ready[2]{},next{};
  bool initialized{};
  };
  buffer<frame> pending{memory,true};
  for(size_t i=0;i<source.tree.preorder.size();++i){if(!work.take())return false;
  if(source.tree.preorder[i]==root){out.preorder=i;
  break;
  }}
  if(!pending.push({root},work.err)||!copies.note(memory,sizeof(frame),work.err))return false;
  const auto finish=[&](rs_conditional_annotation node) noexcept {
    const auto id=out.nodes.size();
    if(!out.nodes.push(node,work.err)||!copies.note(memory,sizeof(node),work.err))return false;
    pending.pop();
    if(!pending.empty())pending[pending.size()-1].ready[pending[pending.size()-1].next-1]=id;
    return true;
  };
  while(!pending.empty()){
    if(!work.take())return false;
    auto& f=pending[pending.size()-1];
    if(!f.initialized){
      if(f.node>=source.ports.size())return fail(work.err,errc::invalid_graph,f.node,"conditional context source is unavailable");
      const auto p=source.ports[size_t(f.node)];
      if(p!=none){if(p==owner||v.ports[size_t(p)].parent!=owner)
          return fail(work.err,errc::invalid_graph,p,"conditional context reference is not an immediate selected child");
        if(!finish({rs_conditional_annotation_kind::selected_reference,p,0,0}))return false;
        continue;
        }
      const auto* node=source.source.node(f.node);
      if(!node)return fail(work.err,errc::invalid_graph,f.node,"conditional context node is absent");
      if(node->logical_leaf!=none){if(!finish({rs_conditional_annotation_kind::logical_leaf,node->logical_leaf,0,0}))return false;
      continue;
      }
      if(!children(source.source,f.node,f.child,work))return false;
      f.initialized=true;
    }
    if(f.next<2){const auto child=f.child[f.next++];
    if(!pending.push({child},work.err)||!copies.note(memory,sizeof(frame),work.err))return false;
    }
    else if(!finish({rs_conditional_annotation_kind::binary,0,f.ready[0],f.ready[1]}))return false;
  }
  return work.take(0);
}
// Bind only a designated current annotation to the actual carrier. Other
// family alternatives remain free legal contexts. Follow links so equivalent
// child-before-parent numbering does not become an extra wire restriction.
bool bind_current_annotation(const version& v,const rs_fold& carrier,const buffer<uint64_t>& selected,
    uint64_t root,uint64_t owner,ogi::span<const rs_conditional_annotation> nodes,
    rs_local_expression_identity_detail::binding& rich,
    memory_budget& query,meter& work,copy_scope& copies) noexcept {
  if(nodes.empty()||!nodes.data)
    return fail(work.err,errc::invalid_graph,owner,"local current annotation is empty");
  struct pair {uint64_t form{},annotation{};};
  buffer<pair> pending{query,true};
  const auto push=[&](uint64_t form,uint64_t annotation) noexcept {
    return work.take()&&pending.push({form,annotation},work.err)&&copies.note(query,sizeof(pair),work.err);
  };
  if(!push(root,nodes.size()-1))return false;
  uint64_t visited{};
  while(!pending.empty()){
    if(!work.take())return false;
    const auto next=pending[pending.size()-1];pending.pop();
    if(next.annotation>=nodes.size()||next.form>=selected.size()||visited==nodes.size())
      return fail(work.err,errc::invalid_graph,owner,"local current annotation geometry is invalid");
    ++visited;
    const auto& node=nodes[size_t(next.annotation)];
    const auto* actual=carrier.node(next.form);
    if(!actual)return fail(work.err,errc::invalid_graph,next.form,"local current carrier form is absent");
    if(node.kind==rs_conditional_annotation_kind::rich_reference){
      const auto before=query.tracked_copy_bytes();bool matched{};
      const bool checked=rich.match(node.value,next.form,matched,work);
      if(!copies.nested(query.tracked_copy_bytes()-before,work.err)||!checked)return false;
      if(!matched)return fail(work.err,errc::invalid_graph,owner,"local current rich annotation topology differs from carrier");
      continue;
    }
    const auto port=selected[size_t(next.form)];
    if(port!=none){
      if(port>=v.ports.size()||port==owner||v.ports[size_t(port)].parent!=owner||
         node.kind!=rs_conditional_annotation_kind::selected_reference||node.value!=port)
        return fail(work.err,errc::invalid_graph,owner,"local current annotation selected geometry differs from carrier");
    }else if(actual->logical_leaf!=none){
      if(node.kind!=rs_conditional_annotation_kind::logical_leaf||node.value!=actual->logical_leaf)
        return fail(work.err,errc::invalid_graph,owner,"local current annotation leaf order differs from carrier");
    }else{
      if(node.kind!=rs_conditional_annotation_kind::binary)
        return fail(work.err,errc::invalid_graph,owner,"local current annotation binary geometry differs from carrier");
      uint64_t child[2]{};
      if(!children(carrier,next.form,child,work)||!push(child[1],node.right)||!push(child[0],node.left))return false;
    }
  }
  return visited==nodes.size()?work.take(0):
    fail(work.err,errc::invalid_graph,owner,"local current annotation has unmatched records");
}
bool new_family(family_record*& out,memory_budget& m,uint64_t revision,meter& work) noexcept {
  if(!work.take(2))return false;
  void* p=m.allocate(sizeof(family_record),work.err);
  if(!p)return false;
  out=::new(p) family_record{m,revision};
  return true;
}
bool new_partition(family_record& f,partition_record*& out,meter& work,copy_scope& copies) noexcept {
  if(!work.take(2))return false;
  void* p=f.memory.allocate(sizeof(partition_record),work.err);
  if(!p)return false;
  out=::new(p) partition_record{f.memory};
  if(!f.parts.push(out,work.err)){out->~partition_record();
  f.memory.deallocate(out);
  out=nullptr;
  return false;
  }
  return copies.note(f.memory,sizeof(out),work.err);
}
bool append_context(family_record& f,partition_record& p,unsigned side,const context_record& in,
    meter& work,copy_scope& copies,rs_conditional_chart_update_metrics& report) noexcept {
  if(!work.take(2))return false;
  void* raw=f.memory.allocate(sizeof(context_record),work.err);
  if(!raw)return false;
  auto* c=::new(raw) context_record{f.memory};
  ++report.canonical_contexts;
  if(!p.sides[side].push(c,work.err)){c->~context_record();
  f.memory.deallocate(c);
  return false;
  }
  return copies.note(f.memory,sizeof(c),work.err)&&copy_context(*c,in,f.memory,work,copies);
}
bool clone_family(family_record*& out,const family_record& old,memory_budget& m,uint64_t revision,
    meter& work,copy_scope& copies,rs_conditional_chart_update_metrics& report) noexcept {
  if(!new_family(out,m,revision,work))return false;
  for(const auto* in:old.parts){partition_record* p{};
  if(!new_partition(*out,p,work,copies))return false;
    p->source=in->source;
    for(unsigned s=0;s<2;++s){p->root[s]=in->root[s];
    p->leaves[s]=in->leaves[s];
      for(const auto member:in->owned_members[s])
        if(!work.take()||!p->owned_members[s].push(member,work.err)||!copies.note(m,sizeof(member),work.err))return false;
      for(const auto* c:in->sides[s])if(!append_context(*out,*p,s,*c,work,copies,report))return false;
      }}
  return true;
}
bool local_count(const family_record& f,uint64_t& total,meter& work,uint64_t limit) noexcept {
  total=0;
  for(const auto* p:f.parts){if(!work.take())return false;
  uint64_t words{};
    if(!checked_mul(p->sides[0].size(),p->sides[1].size(),words)||!checked_add(total,words,total))
      return fail(work.err,errc::overflow,0,"conditional local selector count overflows");
      }
  return total<=limit||fail(work.err,errc::resource_limit,total,"conditional local selector limit reached");
}
bool add_source_family(version& v,size_t port,uint64_t source_index,memory_budget& query,meter& work,
    copy_scope& copies,rs_conditional_chart_update_metrics& report,bool& changed) noexcept {
  auto& source=v.pins[size_t(source_index)]->map;
  uint64_t cut=none;
  for(size_t i=0;i<source.ports.size();++i){if(!work.take())return false;
  if(source.ports[i]==port){cut=i;
  break;
  }}
  if(cut==none){changed=false;
  return true;
  }
  uint64_t roots[2]{};
  if(!children(source.source,cut,roots,work))return false;
  context_record candidates[2]{context_record{query},context_record{query}};
  const auto normalization_begin=work.work;
  for(unsigned s=0;s<2;++s){candidates[s].source=source_index;
  ++report.candidate_contexts;
    if(!annotate(v,source,roots[s],port,candidates[s],query,work,copies)){
      report.normalization_work+=work.work-normalization_begin;
      return false;
      }}
  report.normalization_work+=work.work-normalization_begin;
  auto*& family=v.families[port];
  partition_record* part{};
  size_t ordinal{};
  for(size_t p=0;p<family->parts.size();++p){if(!work.take())return false;
  bool equal=true;
    const auto* row=family->parts[p];
    for(unsigned s=0;s<2&&equal;++s)
      if(!same_clade(*v.ordered[size_t(row->source)],row->root[s],source.source,roots[s],equal,work))return false;
    if(equal){part=family->parts[p];
    ordinal=p;
    break;
    }}
  bool fresh[2]{true,true};
  if(part)for(unsigned s=0;s<2;++s)for(const auto* c:part->sides[s]){bool equal{};
    if(!same_context(*c,candidates[s],work,equal))return false;
    if(equal){fresh[s]=false;
    break;
    }}
  changed=!part||fresh[0]||fresh[1];
  if(!changed)return true;
  if(family->refs>1){family_record* replacement{};
    if(!clone_family(replacement,*family,v.memory,v.cfg.number,work,copies,report)){drop_family(replacement);
    return false;
    }
    drop_family(family);
    family=replacement;
    part=part?family->parts[ordinal]:nullptr;
    }
  family->revision=v.cfg.number;
  if(!part){if(!new_partition(*family,part,work,copies))return false;
  part->source=source_index;
    for(unsigned s=0;s<2;++s){part->root[s]=roots[s];
    part->leaves[s]=source.source.node(roots[s])->clade.count;
    }}
  for(unsigned s=0;s<2;++s)if(fresh[s]){
    if(part->sides[s].size()>=v.cfg.limits.max_options)
      return fail(work.err,errc::resource_limit,port,"conditional slot context limit reached");
    if(!append_context(*family,*part,s,candidates[s],work,copies,report))return false;
    }
  uint64_t selectors{};
  return local_count(*family,selectors,work,v.cfg.limits.max_derivations);
}
count context_count(const version& v,const context_record& context) noexcept {
  count result{};
  for(const auto& n:context.nodes){
    if(n.kind==rs_conditional_annotation_kind::selected_reference)result=product(result,v.words[size_t(n.value)]);
    else if(n.kind==rs_conditional_annotation_kind::rich_reference)result=product(result,v.expression_words[size_t(n.value)]);
  }
  return result;
}
count side_count(const version& v,const partition_record& p,unsigned side) noexcept {
  count total{0,true};
  for(const auto* c:p.sides[side])total=sum(total,context_count(v,*c));
  return total;
}
bool summarize(version& v,meter& work) noexcept {
  if(!v.words.resize(v.ports.size(),work.err))return false;
  for(size_t p=v.ports.size();p-- >0;){if(!work.take())return false;
  count total{0,true};
  uint64_t local{};
    for(const auto* part:v.families[p]->parts){if(!work.take())return false;
      for(const auto& side:part->sides)for(const auto* c:side){if(!work.take())return false;
        for(const auto& node:c->nodes){(void)node;
        if(!work.take())return false;
        }}
      total=sum(total,product(side_count(v,*part,0),side_count(v,*part,1)));
      }
    if(v.local_mode&&v.local_expression_roots[p]!=none)
      total=sum(total,v.expression_words[size_t(v.local_expression_roots[p])]);
    if(!local_count(*v.families[p],local,work,v.cfg.limits.max_derivations))return false;
    v.words[p]=total;
    auto& row=v.ports[p];
    row.partitions=v.families[p]->parts.size();
    row.local_selectors=local;
    row.active_words=total.value;
    row.active_words_available=total.available;
    row.family_revision=v.families[p]->revision;
    row.compiled_revision=v.fragments[p]->revision;
  }
  v.total={};
  for(const auto& node:v.outside_tree){if(!work.take())return false;
    if(node.kind==rs_conditional_annotation_kind::selected_reference)v.total=product(v.total,v.words[size_t(node.value)]);
    else if(node.kind==rs_conditional_annotation_kind::rich_reference)v.total=product(v.total,v.expression_words[size_t(node.value)]);
  }
  for(unsigned i=0;i<4;++i)v.shape[i]=0;
  for(size_t p=0;p<=v.fragments.size();++p){if(!work.take())return false;
  const auto* f=p==v.fragments.size()?v.outside:v.fragments[p];
    const auto& g=f->data.grammar;
    uint64_t shape[]{g.nodes.size(),g.partitions.size(),g.slots.size(),g.children.size()};
    for(unsigned i=0;i<4;++i)if(!checked_add(v.shape[i],shape[i],v.shape[i]))return fail(work.err,errc::overflow,p,"conditional compiled extent overflows");
    }
  return true;
}
struct rich_compiler {
  const version& model;chart_query& data;meter& work;rs_chart_metrics& report;
  buffer<uint64_t> ids,children;
  struct frame {uint64_t node{},next{};};
  buffer<frame> pending;
  rich_compiler(const version& v,chart_query& q,meter& w,rs_chart_metrics& r) noexcept
    :model{v},data{q},work{w},report{r},ids{q.grammar.memory,true},children{q.grammar.memory,true},pending{q.grammar.memory,true}{}
  bool compile(uint64_t root,uint64_t& out) noexcept {
    const auto& bank=model.expressions;
    if(root>=bank.nodes.size())return fail(work.err,errc::invalid_graph,root,"conditional rich root is unavailable");
    if(ids.empty()){
      if(!ids.reserve(bank.nodes.size(),work.err)||!pending.reserve(bank.nodes.size(),work.err))return false;
      for(size_t n=0;n<bank.nodes.size();++n)
        if(!work.take()||!ids.push(none,work.err)||!copied(data.grammar.memory,sizeof(uint64_t),report.bounds,work.err))return false;
    }
    const auto push=[&](uint64_t id) noexcept {
      return work.take()&&pending.push({id,0},work.err)&&copied(data.grammar.memory,sizeof(frame),report.bounds,work.err);
    };
    if(!push(root))return false;
    while(!pending.empty()){
      if(!work.take())return false;
      auto& f=pending[pending.size()-1];
      if(f.node>=bank.nodes.size())return fail(work.err,errc::invalid_graph,f.node,"conditional rich node is unavailable");
      if(ids[size_t(f.node)]!=none){pending.pop();continue;}
      const auto& node=bank.nodes[size_t(f.node)];
      if(node.children_begin>bank.edges.size()||node.child_count>bank.edges.size()-node.children_begin)
        return fail(work.err,errc::invalid_graph,f.node,"conditional rich edge range is invalid");
      if(f.next<node.child_count){
        const auto child=bank.edges[size_t(node.children_begin+f.next++)];
        if(child>=f.node)return fail(work.err,errc::invalid_graph,f.node,"conditional rich child order differs");
        if(!push(child))return false;
        continue;
      }
      uint64_t id{};
      if(node.kind==rs_induced_node_kind::leaf){
        if(node.child_count)return fail(work.err,errc::invalid_graph,f.node,"conditional rich leaf has children");
        if(!append_node(data,node.logical_leaf,nullptr,0,id,work,report.bounds))return false;
      }else{
        children.clear();if(!children.reserve(size_t(node.child_count),work.err))return false;
        for(uint64_t a=0;a<node.child_count;++a){
          const auto child=ids[size_t(bank.edges[size_t(node.children_begin+a)])];
          if(!work.take()||!children.push(child,work.err)||!copied(data.grammar.memory,sizeof(child),report.bounds,work.err))return false;
        }
        if(node.kind==rs_induced_node_kind::product){
          if(node.child_count!=2)return fail(work.err,errc::invalid_graph,f.node,"conditional rich product is not binary");
          if(!append_node(data,none,children.data(),children.size(),id,work,report.bounds))return false;
        }else if(node.kind==rs_induced_node_kind::choice){
          if(!append_choice_node(data,children.data(),children.size(),id,work,report.bounds))return false;
        }else return fail(work.err,errc::invalid_graph,f.node,"conditional rich expression is empty");
      }
      ids[size_t(f.node)]=id;
      if(!copied(data.grammar.memory,sizeof(id),report.bounds,work.err))return false;
      pending.pop();
    }
    out=ids[size_t(root)];return true;
  }
};
bool compile_annotations(const buffer<rs_conditional_annotation>& nodes,chart_query& data,uint64_t& root,
    rich_compiler& rich,
    meter& work,rs_chart_metrics& report) noexcept {
  buffer<uint64_t> ids{data.grammar.memory,true};
  for(size_t i=0;i<nodes.size();++i){if(!work.take())return false;
  const auto& n=nodes[i];
  uint64_t id{};
    if(n.kind==rs_conditional_annotation_kind::selected_reference)id=external_port|n.value;
    else if(n.kind==rs_conditional_annotation_kind::rich_reference){if(!rich.compile(n.value,id))return false;
    }
    else if(n.kind==rs_conditional_annotation_kind::logical_leaf){if(!append_node(data,n.value,nullptr,0,id,work,report.bounds))return false;
    }
    else{if(n.kind!=rs_conditional_annotation_kind::binary||n.left>=i||n.right>=i)return fail(work.err,errc::invalid_graph,i,"conditional annotation child order differs");
      uint64_t children[]{ids[size_t(n.left)],ids[size_t(n.right)]};
      if(!append_node(data,none,children,2,id,work,report.bounds))return false;
      }
    if(!ids.push(id,work.err)||!copied(data.grammar.memory,sizeof(id),report.bounds,work.err))return false;
    root=id;
  }
  return !nodes.empty()||fail(work.err,errc::invalid_graph,0,"conditional annotation is empty");
}
bool compile_fragment(version& v,uint64_t p,meter& work,copy_scope& copies,
    bool whole_root_alias=false) noexcept {
  if(!work.take(2))return false;
  void* raw=v.memory.allocate(sizeof(fragment_owner),work.err);
  if(!raw)return false;
  auto* f=::new(raw) fragment_owner{v.memory,v.cfg.number};
  if(p==none)v.outside=f;
  else v.fragments[size_t(p)]=f;
  auto& data=f->data;
  data.fragment_mode=true;
  data.external_count=v.ports.size();
  rs_chart_metrics report{};
  rich_compiler rich{v,data,work,report};
  if(p==none){if(!compile_annotations(v.outside_tree,data,data.root,rich,work,report))return false;
    if(data.root&external_port){
      if(!whole_root_alias||!v.local_mode||data.root!=external_port||v.outside_tree.size()!=1)
        return fail(work.err,errc::invalid_graph,0,"conditional outside root is selected");
    }else data.grammar.nodes[size_t(data.root)].output_root=true;
  }else{
    domain local{v.memory};
    rs_scaffold_detail::port row{};
    row.partition_count=v.families[size_t(p)]->parts.size();
    if(!local.ports.push(row,work.err)||!copies.note(v.memory,sizeof(row),work.err))return false;
    for(const auto* part:v.families[size_t(p)]->parts){rs_scaffold_detail::partition q{};
      for(unsigned s=0;s<2;++s){q.begin[s]=data.option_roots.size();
      q.count[s]=part->sides[s].size();
        for(const auto* c:part->sides[s]){uint64_t root{};
        if(!compile_annotations(c->nodes,data,root,rich,work,report)||
             !data.option_roots.push(root,work.err)||!copies.note(v.memory,sizeof(root),work.err))return false;
             }}
      if(!local.partitions.push(q,work.err)||!copies.note(v.memory,sizeof(q),work.err))return false;
    }
    if(!compile_port_choices(local,data,0,data.root,work,report))return false;
    if(v.local_mode&&v.local_expression_roots[size_t(p)]!=none){
      uint64_t imported{};
      if(!rich.compile(v.local_expression_roots[size_t(p)],imported))return false;
      const uint64_t alternatives[]{data.root,imported};
      if(!append_choice_node(data,alternatives,2,data.root,work,report.bounds))return false;
    }
  }
  if(!copies.nested(report.bounds.source_copy_bytes,work.err))return false;
  const auto retain_dependency=[&](uint64_t child) noexcept {
    if(!work.take())return false;
    const auto ordinal=child&~external_port;
    if(ordinal>=v.fragments.size()||!v.fragments[size_t(ordinal)])
      return fail(work.err,errc::invalid_graph,ordinal,"conditional child fragment is unavailable");
    auto* dependency=v.fragments[size_t(ordinal)];
    bool seen{};
    for(auto* old:f->dependencies){if(!work.take())return false;
    if(old==dependency){seen=true;
    break;
    }}
    if(seen)return true;
    if(!ogi::confined_ref_count_ops::try_retain(dependency->refs))return fail(work.err,errc::resource_limit,ordinal,"conditional fragment reference limit reached");
    if(!f->dependencies.push(dependency,work.err)){rs_chart_builder_detail::drop_fragment(dependency);
    return false;
    }
    if(!copies.note(v.memory,sizeof(dependency),work.err))return false;
    return true;
  };
  // A zero-node outside alias owns its root fragment just as an ordinary
  // outside node owns every external child fragment. It adds no tree edge.
  if((data.root&external_port)&&!retain_dependency(data.root))return false;
  for(const auto child:data.grammar.children)if((child&external_port)&&!retain_dependency(child))return false;
  if(!rs_chart_builder_detail::validate_fragment(*f,v.ports.size(),p==none,work,whole_root_alias))return false;
  data.option_roots=buffer<uint64_t>{v.memory,true};
  return true;
}
rs_part_family_limits clamp(rs_part_family_limits l) noexcept {
  const rs_part_family_limits cap{};
  if(l.max_sources>cap.max_sources)l.max_sources=cap.max_sources;
  if(l.max_options>cap.max_options)l.max_options=cap.max_options;
  if(l.max_derivations>cap.max_derivations)l.max_derivations=cap.max_derivations;
  return l;
}
bool compatible(const rs_fold& carrier,const rs_fold& donor,memory_budget& query,meter& work) noexcept {
  if(!work.take())return false;
  rs_compat_metrics r{};
  const bool ok=carrier.compatible_with(donor,query,{work.limits.work.max_work-work.work},r,work.err);
  if(!rs_chart_builder_detail::absorb(work,r.work)||!ok||!work.take(0))return false;
  return r.compatible||fail(work.err,errc::unsupported,0,"conditional chart observations or policy differ");
}
bool create(version_owner& out,const rs_fold& carrier,const rs_fold* const* donors,size_t n,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,const uint64_t* aliases,
    memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_conditional_chart_update_metrics& report,error& err,const saved_plan* saved=nullptr) noexcept {
  limits=clamp(limits);
  rs_envelope_limits allowance{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
    .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
  auto& r=report.update;
  meter work{allowance,r.work,r.cancelled,err};
  copy_scope copies{memory,query,r};
  normalization_scope normalization{report};
  version_owner v{};
  const bool ok=[&]() noexcept {
    if(n>limits.max_sources||!limits.kernel.tile_classes||!limits.max_options||!limits.max_derivations||
       !carrier.observations().class_count()||carrier.observations().class_count()>limits.kernel.max_classes)
      return fail(err,errc::resource_limit,n,"conditional chart capacity is unavailable");
    {phase_scope phase{r.work,r.compatibility_work};
    for(size_t i=0;i<n;++i)if(!compatible(carrier,*donors[i],query,work))return false;
    }
    {phase_scope phase{r.work,r.control_work};
    if(!allocate_version(v,memory,work))return false;
      v->cfg={band,limits,1,n,n,memory.limit(),0,0};
      v->cfg.limits.kernel.cancellation={};
      }
    {phase_scope phase{r.work,r.index_work};
      for(size_t i=0;i<=n;++i){const auto& input=i?*donors[i-1]:carrier;
      uint64_t representative=i;
        if(aliases){representative=aliases[i];
        if(representative>i||aliases[size_t(representative)]!=representative)
            return fail(err,errc::invalid_graph,i,"conditional source alias is not canonical");
            }
        else for(size_t j=0;j<i;++j){if(!work.take())return false;
        if(v->ordered[j]->shares_backing(input)){representative=v->aliases[j];
        break;
        }}
        source_owner* owner{};
        if(representative<i){owner=v->pins[size_t(representative)];
        if(!ogi::confined_ref_count_ops::try_retain(owner->refs))
            return fail(err,errc::resource_limit,i,"conditional source reference limit reached");
            }
        else if(!index_source(*v,input,owner,work,copies)){rs_chart_builder_detail::drop_source(owner);
        return false;
        }
        if(!v->pins.push(owner,err)){rs_chart_builder_detail::drop_source(owner);
        return false;
        }
        if(!v->ordered.push(&owner->map.source,err)||!v->aliases.push(representative,err)||
           !note(memory,sizeof(owner)+sizeof(rs_fold*)+sizeof(uint64_t),work,copies))return false;
        if(representative==i)++r.new_source_maps;
      }}
    {phase_scope phase{r.work,r.selection_work};
    if(!make_plan(*v,plan,plan_count,work,copies))return false;
      if(saved){
        if(saved->port_count!=v->ports.size()||(saved->port_count&&(!saved->ports||!saved->member_offsets))||
           (saved->member_count&&!saved->members))return fail(err,errc::invalid_graph,0,"conditional saved plan span differs");
        uint64_t offset{};
        for(size_t p=0;p<saved->port_count;++p){if(!work.take())return false;
        const auto& a=v->ports[p];
        const auto& b=saved->ports[p];
          if(saved->member_offsets[p]!=offset||a.ordinal!=b.ordinal||a.carrier_preorder!=b.carrier_preorder||a.parent!=b.parent||
             a.depth!=b.depth||a.leaves!=b.leaves||a.role!=b.role||a.leaves>saved->member_count-offset)
            return fail(err,errc::invalid_graph,p,"conditional saved plan does not match current caller plan");
          auto cursor=carrier.begin_clade(a.carrier_cut);
          for(uint64_t i=0;i<a.leaves;++i){uint64_t member{};
            if(!work.take()||!carrier.next_clade(cursor,member))return false;
            if(saved->members[size_t(offset+i)]!=member)return fail(err,errc::invalid_graph,p,"conditional saved plan members differ");
            }
          offset+=a.leaves;
        }
        if(offset!=saved->member_count||(saved->port_count&&saved->member_offsets[saved->port_count]!=offset))
          return fail(err,errc::invalid_graph,0,"conditional saved plan member extent differs");
      }
      for(size_t i=0;i<v->pins.size();++i)if(v->aliases[i]==i&&!set_ports(*v,*v->pins[i],work))return false;
      if(!v->families.resize(plan_count,err)||!v->fragments.resize(plan_count,err))return false;
      }
    {phase_scope phase{r.work,r.family_work};
    for(size_t p=0;p<plan_count;++p){
        if(!new_family(v->families[p],memory,1,work))return false;
        for(size_t i=0;i<v->pins.size();++i){bool changed{};
        if(!add_source_family(*v,p,i,query,work,copies,report,changed))return false;
        }
        ++r.rebuilt_families;
        }}
    {phase_scope phase{r.work,r.compile_work};
    context_record outside{query};
      if(!annotate(*v,v->pins[0]->map,carrier.root(),none,outside,query,work,copies))return false;
      for(const auto& node:outside.nodes)if(!v->outside_tree.push(node,err)||!note(memory,sizeof(node),work,copies))return false;
      for(size_t p=plan_count;p-- >0;){if(!compile_fragment(*v,p,work,copies))return false;
      ++r.rebuilt_ports;
      }
      if(!compile_fragment(*v,none,work,copies)||!summarize(*v,work))return false;
      r.root_rebuilt=true;
      r.compiled_nodes_new=v->shape[0];
      r.changed_ports=plan_count;
      }
    return work.take(0);
  }();
  if(!ok){v.clear();
  return false;
  }out=ogi::move(v);
  return true;
}
bool append(version_owner& out,const version& old,const rs_fold& incoming,memory_budget& query,
    rs_context_limits requested,rs_conditional_chart_update_metrics& report,error& err,
    const rs_part_family_limits* policy=nullptr) noexcept {
  auto limits=requested;
  if(limits.work.max_work>old.cfg.limits.kernel.work.max_work)limits.work=old.cfg.limits.kernel.work;
  if(limits.max_classes>old.cfg.limits.kernel.max_classes)limits.max_classes=old.cfg.limits.kernel.max_classes;
  if(limits.tile_classes>old.cfg.limits.kernel.tile_classes)limits.tile_classes=old.cfg.limits.kernel.tile_classes;
  rs_envelope_limits allowance{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
    auto& r=report.update;
  meter work{allowance,r.work,r.cancelled,err};
  copy_scope copies{old.memory,query,r};
  normalization_scope normalization{report};
  version_owner v{};
  source_owner* incoming_owner{};
  const bool ok=[&]() noexcept {
    {phase_scope phase{r.work,r.compatibility_work};
    if(!limits.tile_classes||old.ordered[0]->observations().class_count()>limits.max_classes)
        return fail(err,errc::resource_limit,0,"conditional append pattern cap reached");
      if(!compatible(*old.ordered[0],incoming,query,work))return false;
      }
    {phase_scope phase{r.work,r.index_work};
    if(!index_source(const_cast<version&>(old),incoming,incoming_owner,work,copies)||!set_ports(old,*incoming_owner,work))return false;
      r.new_source_maps=1;
      r.reused_source_maps=old.ordered.size();
      }
    {phase_scope phase{r.work,r.delta_work};
    for(const auto* source:old.ordered){bool equal{};
        if(!rs_chart_builder_detail::same_shape(*source,source->root(),incoming,incoming.root(),query,work,copies,equal))return false;
        if(equal){r.whole_duplicate=true;
        r.reused_ports=r.reused_families=old.ports.size();
        r.compiled_nodes_shared=old.shape[0];
        return true;
        }}
      if(old.cfg.donors>=old.cfg.limits.max_sources||old.cfg.donors>=64||
         (policy&&old.cfg.donors>=policy->max_sources))
        return fail(err,errc::resource_limit,old.cfg.donors,"conditional donor limit reached");
        }
    {phase_scope phase{r.work,r.control_work};
    if(!allocate_version(v,old.memory,work))return false;
    v->cfg=old.cfg;
    if(policy){
      if(v->cfg.limits.max_options>policy->max_options)v->cfg.limits.max_options=policy->max_options;
      if(v->cfg.limits.max_derivations>policy->max_derivations)v->cfg.limits.max_derivations=policy->max_derivations;
    }
      if(!checked_add(v->cfg.number,1,v->cfg.number))return fail(err,errc::overflow,0,"conditional version overflows");
      ++v->cfg.donors;
      for(size_t i=0;i<old.pins.size();++i){auto* p=old.pins[i];
      if(!ogi::confined_ref_count_ops::try_retain(p->refs))
          return fail(err,errc::resource_limit,i,"conditional source reference limit reached");
        if(!v->pins.push(p,err)){rs_chart_builder_detail::drop_source(p);
        return false;
        }
        if(!v->ordered.push(old.ordered[i],err)||!v->aliases.push(old.aliases[i],err)||!note(v->memory,sizeof(p)+sizeof(rs_fold*)+sizeof(uint64_t),work,copies))return false;
        }
      if(!v->pins.push(incoming_owner,err))return false;
      incoming_owner=nullptr;
      if(!v->ordered.push(&v->pins[v->pins.size()-1]->map.source,err)||!v->aliases.push(v->pins.size()-1,err)||
         !note(v->memory,sizeof(source_owner*)+sizeof(rs_fold*)+sizeof(uint64_t),work,copies))return false;
      for(const auto& p:old.ports)if(!v->ports.push(p,err)||!note(v->memory,sizeof(p),work,copies))return false;
      if(!v->families.resize(old.families.size(),err)||!v->fragments.resize(old.fragments.size(),err))return false;
      for(size_t p=0;p<old.families.size();++p){auto* f=old.families[p];
        if(!ogi::confined_ref_count_ops::try_retain(f->refs))
          return fail(err,errc::resource_limit,p,"conditional family reference limit reached");
        v->families[p]=f;
      }
      for(const auto& node:old.outside_tree)if(!v->outside_tree.push(node,err)||!note(v->memory,sizeof(node),work,copies))return false;
      }
    buffer<uint8_t> closure{query,true};
    if(!closure.resize(old.ports.size(),err))return false;
    {phase_scope phase{r.work,r.family_work};
    for(size_t p=0;p<old.ports.size();++p){bool changed{};
        if(!add_source_family(*v,p,v->pins.size()-1,query,work,copies,report,changed))return false;
        if(changed){++r.changed_ports;
        ++r.rebuilt_families;
        auto a=uint64_t(p);
        while(a!=none){if(!work.take())return false;
        closure[size_t(a)]=1;
        a=v->ports[size_t(a)].parent;
        }}
        else ++r.reused_families;
        }}
    {phase_scope phase{r.work,r.compile_work};
    for(size_t p=old.ports.size();p-- >0;){
        if(closure[p]){if(!compile_fragment(*v,p,work,copies))return false;
        ++r.rebuilt_ports;
        r.compiled_nodes_new+=v->fragments[p]->data.grammar.nodes.size();
        }
        else{auto* f=old.fragments[p];
          if(!ogi::confined_ref_count_ops::try_retain(f->refs))
            return fail(err,errc::resource_limit,p,"conditional fragment reference limit reached");
          v->fragments[p]=f;
          ++r.reused_ports;
          r.compiled_nodes_shared+=f->data.grammar.nodes.size();
        }}
      if(r.changed_ports){if(!compile_fragment(*v,none,work,copies))return false;
      r.root_rebuilt=true;
      r.compiled_nodes_new+=v->outside->data.grammar.nodes.size();
      }
      else{auto* f=old.outside;
      if(!ogi::confined_ref_count_ops::try_retain(f->refs))return fail(err,errc::resource_limit,0,"conditional outside reference limit reached");
        v->outside=f;
        r.compiled_nodes_shared+=f->data.grammar.nodes.size();
        }
      if(!summarize(*v,work))return false;
      }
    r.changed=r.source_added=true;
    r.domain_grew=r.changed_ports!=0;
    return work.take(0);
  }();
  rs_chart_builder_detail::drop_source(incoming_owner);
  if(!ok){v.clear();
  return false;
  }
  if(v)v->cfg.limits=old.cfg.limits;
  out=ogi::move(v);
  return true;
}
}
bool describe(const version& v,rs_conditional_chart_metrics& out,error&) noexcept {
  uint64_t partitions{},contexts{};
  for(const auto* f:v.families)for(const auto* p:f->parts){++partitions;
  contexts+=p->sides[0].size()+p->sides[1].size();
  }
  out.owner={v.cfg.number,v.cfg.donors,v.ports.size(),partitions,contexts,v.shape[0],v.shape[1],v.shape[2],v.shape[3],v.memory.current(),v.memory.peak(),true};
  out.mandatory_ports=v.cfg.mandatory;
  out.optional_ports=v.cfg.optional;
  out.active_words=v.total.value;
  out.active_words_available=v.total.available;
  return true;
}
bool port(const version& v,uint64_t p,rs_conditional_port_metrics& out,error& err) noexcept {
  if(p>=v.ports.size())return fail(err,errc::invalid_graph,p,"conditional port ordinal is unavailable");
  out=v.ports[size_t(p)];
  return true;
}
uint64_t port_count(const version& v) noexcept {return v.ports.size();}
bool plan_order(const version& v,uint64_t p,uint64_t& out,error& err) noexcept {
  if(p>=v.ports.size()||(v.local_mode&&p>=v.local_plan_order.size()))
    return fail(err,errc::invalid_graph,p,"conditional PLAN order is unavailable");
  out=v.local_mode?v.local_plan_order[size_t(p)]:v.ports[size_t(p)].carrier_preorder;return true;
}
bool member(const version& v,uint64_t p,uint64_t ordinal,uint64_t& out,error& err) noexcept {
  if(p>=v.ports.size()||ordinal>=v.ports[size_t(p)].leaves)return fail(err,errc::invalid_graph,p,"conditional port member is unavailable");
  if(v.local_mode){
    if(p>=v.local_port_members.size())return fail(err,errc::invalid_graph,p,"local conditional member geometry is unavailable");
    const auto row=v.local_port_members[size_t(p)];
    if(row.first>v.local_members.size()||row.count>v.local_members.size()-row.first||ordinal>=row.count)
      return fail(err,errc::invalid_graph,p,"local conditional member span is invalid");
    out=v.local_members[size_t(row.first+ordinal)];return true;
  }
  auto c=v.ordered[0]->begin_clade(v.ports[size_t(p)].carrier_cut);
  uint64_t value{};
  for(uint64_t i=0;i<=ordinal;++i)if(!v.ordered[0]->next_clade(c,value))return fail(err,errc::invalid_graph,p,"conditional port clade ended early");
  out=value;
  return true;
}
bool partition(const version& v,uint64_t p,uint64_t q,rs_conditional_partition_metrics& out,error& err) noexcept {
  if(p>=v.families.size()||q>=v.families[size_t(p)]->parts.size())return fail(err,errc::invalid_graph,p,"conditional partition is unavailable");
  const auto& row=*v.families[size_t(p)]->parts[size_t(q)];
  const auto words=product(side_count(v,row,0),side_count(v,row,1));
  out={q,{row.leaves[0],row.leaves[1]},{row.sides[0].size(),row.sides[1].size()},words.value,words.available};
  return true;
}
bool partition_geometry(const version& v,uint64_t p,uint64_t q,rs_conditional_partition_metrics& out,error& err) noexcept {
  if(p>=v.families.size()||q>=v.families[size_t(p)]->parts.size())
    return fail(err,errc::invalid_graph,p,"conditional partition geometry is unavailable");
  const auto& row=*v.families[size_t(p)]->parts[size_t(q)];
  out={q,{row.leaves[0],row.leaves[1]},{row.sides[0].size(),row.sides[1].size()},0,false};return true;
}
bool partition_member(const version& v,uint64_t p,uint64_t q,uint64_t s,uint64_t ordinal,uint64_t& out,error& err) noexcept {
  rs_conditional_partition_metrics ignored{};
  if(!partition(v,p,q,ignored,err)||s>1)return s>1?fail(err,errc::invalid_graph,s,"conditional side is unavailable"):false;
  const auto& row=*v.families[size_t(p)]->parts[size_t(q)];
  if(ordinal>=row.leaves[s])return fail(err,errc::invalid_graph,ordinal,"conditional slot member is unavailable");
  if(v.local_mode){
    if(ordinal>=row.owned_members[s].size())return fail(err,errc::invalid_graph,ordinal,"local conditional side members are unavailable");
    out=row.owned_members[s][size_t(ordinal)];return true;
  }
  const auto& source=*v.ordered[size_t(row.source)];
  auto cursor=source.begin_clade(row.root[s]);
  uint64_t value{};
  for(uint64_t i=0;i<=ordinal;++i)if(!source.next_clade(cursor,value))return fail(err,errc::invalid_graph,ordinal,"conditional slot clade ended early");
  out=value;
  return true;
}
bool partition_member_geometry(const version& v,uint64_t p,uint64_t q,uint64_t s,uint64_t ordinal,uint64_t& out,error& err) noexcept {
  rs_conditional_partition_metrics ignored{};
  if(!partition_geometry(v,p,q,ignored,err)||s>1)return s>1?fail(err,errc::invalid_graph,s,"conditional side is unavailable"):false;
  const auto& row=*v.families[size_t(p)]->parts[size_t(q)];
  if(ordinal>=row.leaves[s])return fail(err,errc::invalid_graph,ordinal,"conditional slot member is unavailable");
  if(v.local_mode){if(ordinal>=row.owned_members[s].size())return fail(err,errc::invalid_graph,ordinal,"local conditional side members are unavailable");
    out=row.owned_members[s][size_t(ordinal)];return true;}
  const auto& source=*v.ordered[size_t(row.source)];auto cursor=source.begin_clade(row.root[s]);uint64_t value{};
  for(uint64_t at=0;at<=ordinal;++at)if(!source.next_clade(cursor,value))
    return fail(err,errc::invalid_graph,ordinal,"conditional slot clade ended early");
  out=value;return true;
}
namespace {
const context_record* get_context(const version& v,uint64_t p,uint64_t q,uint64_t side,uint64_t c,error& err) noexcept {
  if(p>=v.families.size()||q>=v.families[size_t(p)]->parts.size()||side>1||c>=v.families[size_t(p)]->parts[size_t(q)]->sides[side].size()){
    fail(err,errc::invalid_graph,p,"conditional context is unavailable");
    return nullptr;
    }
  return v.families[size_t(p)]->parts[size_t(q)]->sides[side][size_t(c)];
}
}
bool context(const version& v,uint64_t p,uint64_t q,uint64_t side,uint64_t c,rs_conditional_context_metrics& out,error& err) noexcept {
  const auto* row=get_context(v,p,q,side,c,err);
  if(!row)return false;
  uint64_t refs{};
  for(const auto& n:row->nodes)refs+=n.kind==rs_conditional_annotation_kind::selected_reference;
  const auto words=context_count(v,*row);
  out={c,row->source,row->preorder,row->nodes.size(),refs,words.value,words.available};
  return true;
}
bool context_geometry(const version& v,uint64_t p,uint64_t q,uint64_t side,uint64_t c,rs_conditional_context_metrics& out,error& err) noexcept {
  const auto* row=get_context(v,p,q,side,c,err);if(!row)return false;
  out={c,row->source,row->preorder,row->nodes.size(),0,0,false};return true;
}
bool context_node(const version& v,uint64_t p,uint64_t q,uint64_t side,uint64_t c,uint64_t n,rs_conditional_annotation& out,error& err) noexcept {
  const auto* row=get_context(v,p,q,side,c,err);
  if(!row)return false;
  if(n>=row->nodes.size())return fail(err,errc::invalid_graph,n,"conditional annotation is unavailable");
  out=row->nodes[size_t(n)];
  return true;
}
uint64_t outside_nodes(const version& v) noexcept {return v.outside_tree.size();
}
bool outside_node(const version& v,uint64_t n,rs_conditional_annotation& out,error& err) noexcept {
  if(n>=v.outside_tree.size())return fail(err,errc::invalid_graph,n,"conditional outside annotation is unavailable");
  out=v.outside_tree[size_t(n)];
  return true;
}
bool fragment(const version& v,uint64_t p,uint64_t (&out)[5],error& err) noexcept {
  if(p!=none&&p>=v.fragments.size())return fail(err,errc::invalid_graph,p,"conditional fragment is unavailable");
  const auto* f=p==none?v.outside:v.fragments[size_t(p)];
  const auto& g=f->data.grammar;
  out[0]=f->revision;
  out[1]=g.nodes.size();
  out[2]=g.partitions.size();
  out[3]=g.slots.size();
  out[4]=g.children.size();
  return true;
}
bool local_selector(const version& v,const rs_conditional_chart_choice& c,uint64_t& out,error& err) noexcept {
  if(v.hidden_choices)return fail(err,errc::unsupported,c.port,"conditional selector words cannot resolve rich choices");
  if(c.port>=v.families.size()||c.partition>=v.families[size_t(c.port)]->parts.size())return fail(err,errc::invalid_graph,c.port,"conditional selector partition is unavailable");
  uint64_t local{};
  const auto& family=*v.families[size_t(c.port)];
  for(size_t q=0;q<c.partition;++q)local+=family.parts[q]->sides[0].size()*family.parts[q]->sides[1].size();
  const auto& p=*family.parts[size_t(c.partition)];
  if(c.left>=p.sides[0].size()||c.right>=p.sides[1].size())
    return fail(err,errc::invalid_graph,c.port,"conditional selector context is unavailable");
  out=local+c.left*p.sides[1].size()+c.right;
  return true;
}
bool local_choice(const version& v,uint64_t p,uint64_t local,rs_conditional_chart_choice& out,error& err) noexcept {
  if(v.hidden_choices)return fail(err,errc::unsupported,p,"conditional selector words cannot resolve rich choices");
  if(p>=v.families.size())return fail(err,errc::invalid_graph,p,"conditional selector port is unavailable");
  const auto& f=*v.families[size_t(p)];
  for(size_t q=0;q<f.parts.size();++q){const auto& row=*f.parts[q];
  const auto words=row.sides[0].size()*row.sides[1].size();
    if(local<words){out={p,q,local/row.sides[1].size(),local%row.sides[1].size()};
    return true;
    }local-=words;
    }
  return fail(err,errc::invalid_graph,p,"conditional local selector is out of range");
}
namespace {
struct projection {
  chart_query data;
  buffer<rs_envelope_detail::node> original_ports;
  buffer<rs_envelope_detail::slot> original_slots;
  explicit projection(memory_budget& m) noexcept:data{m},original_ports{m,true},original_slots{m,true}{}
};
bool project(const version& v,projection& out,meter& work,uint64_t& copy_bytes) noexcept {
  auto& data=out.data;
  auto& target=data.grammar;
  auto& memory=target.memory;
  const auto record=[&](uint64_t bytes) noexcept {memory.note_copy(bytes);
  return add(copy_bytes,bytes,work.err);
  };
  if(!data.port_nodes.resize(v.ports.size(),work.err))return false;
  for(auto& p:data.port_nodes){if(!work.take())return false;
  p=none;
  }
  const auto append=[&](const fragment_owner& f,uint64_t p) noexcept {
    const auto& input=f.data.grammar;
    target.has_pure_choices=target.has_pure_choices||input.has_pure_choices;
    const auto node_base=target.nodes.size(),partition_base=target.partitions.size();
    const auto slot_base=target.slots.size(),child_base=target.children.size();
    for(const auto& original:input.partitions){if(!work.take())return false;
    auto row=original;
    row.slots_begin+=slot_base;
      if(!target.partitions.push(row,work.err)||!record(sizeof(row)))return false;
      }
    for(const auto& original:input.slots){if(!work.take())return false;
    auto row=original;
    row.children_begin+=child_base;
      if(!target.slots.push(row,work.err)||!record(sizeof(row)))return false;
      }
    for(const auto original:input.children){if(!work.take())return false;
    uint64_t child{};
      if(original&external_port){const auto index=original&~external_port;
        if(index>=data.port_nodes.size()||data.port_nodes[size_t(index)]==none)return fail(work.err,errc::invalid_graph,index,"conditional projection child is unavailable");
        child=data.port_nodes[size_t(index)];
        }else child=node_base+original;
      if(!target.children.push(child,work.err)||!record(sizeof(child)))return false;
      }
    for(size_t i=0;i<input.nodes.size();++i){if(!work.take())return false;
    auto row=input.nodes[i];
    row.partitions_begin+=partition_base;
    row.children_begin+=child_base;
      if(!target.nodes.push(row,work.err)||!target.order.push(node_base+i,work.err)||!record(sizeof(row)+sizeof(uint64_t)))return false;
      }
    if(p==none&&(f.data.root&external_port)){
      if(!work.take(2))return false;
      const auto index=f.data.root&~external_port;
      if(index>=data.port_nodes.size()||data.port_nodes[size_t(index)]==none||
         data.port_nodes[size_t(index)]>=target.nodes.size())
        return fail(work.err,errc::invalid_graph,index,"conditional outside root alias is unavailable");
      data.root=data.port_nodes[size_t(index)];
      target.nodes[size_t(data.root)].output_root=true;
      if(!record(sizeof(uint64_t)+sizeof(bool)))return false;
    }else if(p==none)data.root=node_base+f.data.root;
    else data.port_nodes[size_t(p)]=node_base+f.data.root;
    return true;
  };
  for(size_t p=v.ports.size();p-- >0;)if(!append(*v.fragments[p],p))return false;
  if(!append(*v.outside,none)||!target.seeds.push(data.root,work.err)||!record(sizeof(uint64_t)))return false;
  for(const auto id:data.port_nodes)if(!work.take()||!out.original_ports.push(target.nodes[size_t(id)],work.err)||!record(sizeof(rs_envelope_detail::node)))return false;
  for(const auto& slot:target.slots)if(!work.take()||!out.original_slots.push(slot,work.err)||!record(sizeof(slot)))return false;
  rs_chart_metrics report{};
  report.bounds.logical_leaves=v.ordered[0]->observations().leaf_count();
  return validate_chart(data,work,report);
}
struct prefix_state {
  buffer<uint8_t> state;
  uint64_t next{none};
  count first{0,true},words{};
  bool complete{};
  explicit prefix_state(memory_budget& m) noexcept:state{m,true}{}
};
count choice_words(const version& v,const rs_conditional_chart_choice& choice) noexcept {
  const auto& p=*v.families[size_t(choice.port)]->parts[size_t(choice.partition)];
  return product(context_count(v,*p.sides[0][size_t(choice.left)]),context_count(v,*p.sides[1][size_t(choice.right)]));
}
bool prefix(const version& v,const rs_conditional_chart_choice* choices,size_t n,prefix_state& out,meter& work) noexcept {
  if(v.hidden_choices)return fail(work.err,errc::unsupported,n,"conditional selector words cannot resolve rich choices");
  if((n&&!choices)||n>v.ports.size())return fail(work.err,errc::invalid_graph,n,"conditional prefix span is invalid");
  if(!out.state.resize(v.ports.size(),work.err))return false;
  for(size_t p=0;p<v.ports.size();++p){if(!work.take())return false;
  out.state[p]=v.ports[p].parent==none?2:0;
  }
  size_t used{};
  out.first={0,true};
  out.next=none;
  for(size_t p=0;p<v.ports.size();++p){if(!work.take())return false;
    if(v.ports[p].parent!=none&&out.state[size_t(v.ports[p].parent)]==1)out.state[p]=1;
    if(out.state[p]!=2)continue;
    if(used==n){if(out.next==none)out.next=p;
    continue;
    }
    if(out.next!=none||choices[used].port!=p)return fail(work.err,errc::invalid_graph,used,"conditional prefix must be the active canonical initial segment");
    uint64_t local{};
    if(!local_selector(v,choices[used],local,work.err))return false;
    count preceding{0,true};
    for(uint64_t i=0;i<local;++i){if(!work.take())return false;
    rs_conditional_chart_choice c{};
      if(!local_choice(v,p,i,c,work.err))return false;
      const auto& row=*v.families[p]->parts[size_t(c.partition)];
      const context_record* contexts[]{row.sides[0][size_t(c.left)],row.sides[1][size_t(c.right)]};
      for(const auto* context:contexts)for(const auto& node:context->nodes){(void)node;
      if(!work.take())return false;
      }
      preceding=sum(preceding,choice_words(v,c));
      }
    count rest{};
    for(size_t q=p+1;q<v.ports.size();++q){if(!work.take())return false;
    if(out.state[q]==2)rest=product(rest,v.words[q]);
    }
    out.first=sum(out.first,product(preceding,rest));
    out.state[p]=3;
    for(size_t q=p+1;q<v.ports.size();++q){if(!work.take())return false;
    if(v.ports[q].parent==p)out.state[q]=1;
    }
    const auto& row=*v.families[p]->parts[size_t(choices[used].partition)];
    const context_record* selected[]{row.sides[0][size_t(choices[used].left)],row.sides[1][size_t(choices[used].right)]};
    for(const auto* c:selected)for(const auto& node:c->nodes){if(!work.take())return false;
      if(node.kind==rs_conditional_annotation_kind::selected_reference){
        if(node.value>=v.ports.size()||v.ports[size_t(node.value)].parent!=p||out.state[size_t(node.value)]!=1)
          return fail(work.err,errc::invalid_graph,p,"conditional context repeats or misowns a selected reference");
        out.state[size_t(node.value)]=2;
        }}
    ++used;
  }
  if(used!=n)return fail(work.err,errc::invalid_graph,used,"conditional prefix has inactive or trailing choices");
  out.words={};
  for(size_t p=0;p<v.ports.size();++p){if(!work.take())return false;
  if(out.state[p]==2)out.words=product(out.words,v.words[p]);
  }
  out.complete=out.next==none;
  return true;
}
bool identity(const version& v,buffer<rs_conditional_chart_choice>& out,memory_budget& memory,meter& work) noexcept {
  prefix_state state{memory};
  // Temporary activation uses the caller's meter; the resulting vector is
  // the carrier's actual active word, rather than one digit for every port.
  for(;;){if(!prefix(v,out.data(),out.size(),state,work))return false;
  if(state.complete)return true;
    if(!out.push({state.next,0,0,0},work.err))return false;
    memory.note_copy(sizeof(rs_conditional_chart_choice));
    }
}
bool condition(const version& v,projection& out,const rs_conditional_chart_choice* choices,size_t n,meter& work) noexcept {
  auto& data=out.data;
  auto& g=data.grammar;
  for(size_t i=0;i<g.slots.size();++i){if(!work.take())return false;
  g.slots[i]=out.original_slots[i];
  g.memory.note_copy(sizeof(rs_envelope_detail::slot));
  }
  for(size_t p=0;p<v.ports.size();++p){if(!work.take())return false;
  g.nodes[size_t(data.port_nodes[p])]=out.original_ports[p];
  g.memory.note_copy(sizeof(rs_envelope_detail::node));
  }
  for(size_t i=0;i<n;++i){if(!work.take())return false;
  const auto& c=choices[i];
  uint64_t local{};
    if(!local_selector(v,c,local,work.err))return false;
    auto& node=g.nodes[size_t(data.port_nodes[size_t(c.port)])];
    node.partitions_begin+=c.partition;
    node.partition_count=1;
    const auto& part=g.partitions[size_t(node.partitions_begin)];
    for(unsigned s=0;s<2;++s){auto& slot=g.slots[size_t(part.slots_begin+s)];
    slot.children_begin+=s?c.right:c.left;
    slot.child_count=1;
    }
  }
  return work.take(0);
}
struct pass_result {uint64_t classes{};bool exact{},sufficient{};};
struct pruning_pass {pattern_baseline& baseline;rs_conditional_pruning_metrics& metrics;bool capture{};uint64_t upper{};};
bool pass(const version& v,projection& projected,buffer<rs_envelope_detail::message>& plane,
    buffer<rs_envelope_detail::cost_row>& inside,meter& work,uint64_t& total,
    uint64_t& tiles,uint64_t& classes_completed,uint64_t& cells,rs_chart_execution_detail::context* execution=nullptr,
    pruning_pass* pruning=nullptr,pass_result* result=nullptr,compact::prepared_query* prepared=nullptr) noexcept {
  if(result)*result={};
  const auto& carrier=*v.ordered[0];
  const auto classes=carrier.observations().class_count();
  const auto width=classes<work.limits.tile_classes?classes:work.limits.tile_classes;
  auto& data=projected.data;
  if(execution){
    if(prepared)return fail(work.err,errc::unsupported,0,"compact owned query has no parallel numerical state");
    const auto before=classes_completed;
    const bool ok=rs_chart_execution_detail::pass(*execution,carrier,carrier.observations(),data.grammar,
      data.root,classes,width,plane,inside,work,total,tiles,classes_completed,cells);
    if(result){result->classes=classes_completed-before;result->exact=ok;}
    return ok;
  }
  if(!width)return fail(work.err,errc::invalid_graph,0,"conditional chart class tile is empty");
  if(!prepared){
    uint64_t extent{};
    if(!checked_mul(data.grammar.nodes.size(),width,extent)||extent>__SIZE_MAX__||width>__SIZE_MAX__)
      return fail(work.err,errc::overflow,0,"conditional chart class tile extent overflows");
    if(!work.take()||!plane.resize(size_t(extent),work.err)||!inside.resize(size_t(width),work.err))return false;
  }
  if(pruning&&pruning->capture&&!pruning->baseline.prepare(&v,carrier.observations(),work,pruning->metrics,work.err))return false;
  const bool sufficient=pruning&&!pruning->capture&&pruning->baseline.active();
  uint64_t sum{},partial{};
  if(sufficient&&!pruning->baseline.initialize_prefix(&v,carrier.observations(),partial,work,pruning->metrics,work.err))return false;
  for(uint64_t first=0;first<classes;){if(!work.take())return false;
  const auto count=classes-first<width?classes-first:width;
  ++tiles;
    if(prepared){if(!prepared->evaluate_tile(&v,carrier,first,count,width,work,cells))return false;}
    else if(!rs_chart_execution_detail::lane::serial(carrier,carrier.observations(),data.grammar,first,count,width,plane,inside,work,cells))return false;
    for(uint64_t c=0;c<count;++c){if(!work.take())return false;
    const auto* cls=carrier.observations().class_info(first+c);
      const auto* selected=prepared?prepared->root_response(c):&plane[size_t(data.root*width+c)];
      if(!selected)return fail(work.err,errc::invalid_graph,first+c,"conditional compact root response is unavailable");
      const auto response=*selected;
      if(!cls||cls->reference>3||!cls->weight||!response.states||response.states>15||response.minimum==rs_envelope_infinity)
        return fail(work.err,errc::invalid_graph,first+c,"conditional root response is invalid");
      uint64_t closed{},weighted{};
      if(!checked_add(response.minimum,uint64_t(!(response.states&(1u<<cls->reference))),closed)||
         !checked_mul(closed,cls->weight,weighted)||!checked_add(sum,weighted,sum))return fail(work.err,errc::overflow,first+c,"conditional weighted bound overflows");
      ++classes_completed;
      if(result)++result->classes;
      if(pruning&&pruning->capture&&!pruning->baseline.capture(first+c,weighted,work,pruning->metrics,work.err))return false;
      if(sufficient&&!pruning->baseline.accumulate(first+c,weighted,partial,work,pruning->metrics,work.err))return false;
    }first+=count;
    // Every class in this tile has already been computed and reduced. Cutting
    // only here preserves all executed tile work and class observations.
    if(sufficient&&first<classes&&partial>=pruning->upper){
      if(!work.take(0))return false;
      total=partial;if(result)result->sufficient=true;return true;
    }
  }
  if(!work.take(0))return false;
  if(sufficient&&partial!=sum)return fail(work.err,errc::invalid_graph,0,"conditional full prefix differs from its baseline excess sum");
  if(pruning&&pruning->capture&&!pruning->baseline.publish(sum,work,pruning->metrics,work.err))return false;
  if(result)result->exact=true;
  total=sum;
  return true;
}
bool emit(const version& v,const projection& projected,rs_fold& out,const load_options& options,memory_budget& query,
    meter& work,rs_joint_metrics& emission,rs_score_metrics& verification,uint64_t* emissions_completed=nullptr,
    uint64_t* score_attempts=nullptr,uint64_t* scores_completed=nullptr) noexcept {
  const auto& data=projected.data;
  const auto& g=data.grammar;
  rs_materialize_detail::tree tree{query};
  buffer<uint64_t> pending{query,true};
  if(!pending.push(data.root,work.err))return false;
  query.note_copy(sizeof(uint64_t));
  const auto expected=v.ordered[0]->node_count();
  for(size_t i=0;i<pending.size();++i){if(!work.take())return false;
  const auto id=pending[i];
    if(id>=g.nodes.size())return fail(work.err,errc::invalid_graph,id,"conditional selected node is unavailable");
    const auto& node=g.nodes[size_t(id)];
    rs_materialize_detail::node selected{};
    selected.logical_leaf=node.logical_leaf;
    selected.children_begin=tree.children.size();
    if(node.logical_leaf==none){if(node.partition_count!=1)return fail(work.err,errc::invalid_graph,id,"conditional selected tree is unresolved");
      const auto& part=g.partitions[size_t(node.partitions_begin)];
      if(part.slot_count!=2)return fail(work.err,errc::invalid_graph,id,"conditional selected tree is not binary");
      selected.child_count=2;
      for(unsigned s=0;s<2;++s){if(!work.take())return false;
      const auto& slot=g.slots[size_t(part.slots_begin+s)];
        if(slot.child_count!=1||pending.size()>=expected)return fail(work.err,errc::invalid_graph,id,"conditional selected geometry differs");
        const auto next=pending.size();
        if(!pending.push(g.children[size_t(slot.children_begin)],work.err)||!tree.children.push(next,work.err))return false;
        query.note_copy(sizeof(uint64_t)*2);
        }}
    if(!tree.nodes.push(selected,work.err))return false;
    query.note_copy(sizeof(selected));
  }
  if(tree.nodes.size()!=expected)return fail(work.err,errc::invalid_graph,0,"conditional selected tree changed whole geometry");
  if(!access::emit(out,*v.ordered[0],tree,options,query,work,emission,work.err))return false;
  if(emissions_completed)++*emissions_completed;
  if(score_attempts)++*score_attempts;
  const bool scored=out.score({work.limits.work.max_work-work.work},verification,work.err,&query);
  if(scored&&scores_completed)++*scores_completed;
  return rs_chart_builder_detail::absorb(work,verification.work)&&scored&&work.take(0);
}
bool roles(const version& v,const memory_budget* const* values,size_t n,error& err) noexcept {
  for(size_t i=0;i<n;++i){if(!values[i]||uses_budget(v,values[i]))return fail(err,errc::invalid_graph,i,"conditional private role aliases retained domain or source");
    for(size_t j=0;j<i;++j)if(values[i]==values[j])return fail(err,errc::invalid_graph,i,"conditional private roles must be distinct");
    }
  return true;
}
}
struct coherent_query::state {
  version_owner model;
  projection projected;
  compact::prepared_query compact;
  buffer<rs_envelope_detail::message> plane;
  buffer<rs_envelope_detail::cost_row> inside;
  buffer<uint8_t> active;
  bool ready{};
  state(memory_budget& owner,memory_budget& scratch) noexcept
    :projected{scratch},compact{owner,scratch},plane{scratch,true},inside{scratch,true},active{scratch,true}{}
};
coherent_query::~coherent_query(){if(data_){data_->~state();owner_.deallocate(data_);}}
bool coherent_query::initialize(const rs_conditional_chart_builder& builder,rs_context_limits limits,
    coherent_query_metrics& report,error& err) noexcept {
  report={};
  if(data_)return fail(err,errc::invalid_graph,0,"coherent query initialized twice");
  builder_view view{};
  if(!configuration_access::view(builder,view,err))return false;
  if(view.model->hidden_choices)return fail(err,errc::unsupported,0,"coherent selector query cannot resolve rich choices");
  const memory_budget* providers[]{&owner_,&scratch_};
  if(!roles(*view.model,providers,2,err))return false;
  if(!limits.tile_classes||view.ordered[0]->observations().class_count()>limits.max_classes)
    return fail(err,errc::resource_limit,0,"coherent query class policy does not cover its grammar");
  auto* raw=owner_.allocate(sizeof(state),err);if(!raw)return false;
  data_=::new(raw) state{owner_,scratch_};
  rs_envelope_limits numerical{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};
  const bool done=[&]() noexcept {
    if(!work.take()||!version_policy::try_retain(const_cast<version*>(view.model)))
      return err.code!=errc::none?false:fail(err,errc::resource_limit,0,"coherent query version pin refused");
    data_->model.reset_adopt(const_cast<version*>(view.model));
    uint64_t copied{};const auto before=report.work;
    if(!project(*view.model,data_->projected,work,copied))return false;
    report.projection_work=report.work-before;
    const auto classes=view.ordered[0]->observations().class_count();
    const auto width=classes<limits.tile_classes?classes:limits.tile_classes;
    if(!data_->compact.compile(data_->projected.data.grammar,data_->projected.data.root,data_->projected.data.port_nodes,
        view.model,*view.ordered[0],work)||!data_->compact.prepare(width,work)||!work.take(0))return false;
    data_->ready=true;return true;
  }();
  report.compact=data_->compact.metrics();report.completed=done;return done;
}
bool coherent_query::canonical(const uint64_t* selectors,size_t count,buffer<rs_conditional_chart_choice>& word,
    rs_context_limits limits,coherent_query_metrics& report,error& err) noexcept {
  report={};word.clear();
  if(!data_||!data_->ready||!selectors||count!=data_->model->ports.size())
    return fail(err,errc::invalid_graph,count,"coherent selector vector has a different domain");
  rs_envelope_limits numerical{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};const auto& v=*data_->model;
  const bool done=[&]() noexcept {
    if(!data_->active.resize(count,err))return false;
    for(size_t p=0;p<count;++p){if(!work.take())return false;data_->active[p]=v.ports[p].parent==none?2:0;}
    for(size_t p=0;p<count;++p){
      if(!work.take())return false;
      if(v.ports[p].parent!=none&&data_->active[size_t(v.ports[p].parent)]==1)data_->active[p]=1;
      if(data_->active[p]!=2)continue;
      rs_conditional_chart_choice selected{};
      if(!local_choice(v,p,selectors[p],selected,err)||!word.push(selected,err))return false;
      scratch_.note_copy(sizeof(selected));data_->active[p]=3;
      for(size_t q=p+1;q<count;++q){if(!work.take())return false;if(v.ports[q].parent==p)data_->active[q]=1;}
      const auto& part=*v.families[p]->parts[size_t(selected.partition)];
      const context_record* contexts[]{part.sides[0][size_t(selected.left)],part.sides[1][size_t(selected.right)]};
      for(const auto* context:contexts)for(const auto& node:context->nodes){
        if(!work.take())return false;
        if(node.kind!=rs_conditional_annotation_kind::selected_reference)continue;
        if(node.value>=count||v.ports[size_t(node.value)].parent!=p||data_->active[size_t(node.value)]!=1)
          return fail(err,errc::invalid_graph,p,"coherent selected reference is repeated or foreign");
        data_->active[size_t(node.value)]=2;
      }
    }
    return work.take(0);
  }();
  report.completed=done;return done;
}
bool coherent_query::score(const rs_conditional_chart_choice* word,size_t count,rs_context_limits limits,
    coherent_query_metrics& report,error& err) noexcept {
  report={};
  if(!data_||!data_->ready)return fail(err,errc::invalid_graph,0,"coherent numerical query is unavailable");
  rs_envelope_limits numerical{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{numerical,report.work,report.cancelled,err};const auto& v=*data_->model;
  const bool done=[&]() noexcept {
    prefix_state checked{scratch_};
    if(!prefix(v,word,count,checked,work))return false;
    if(!checked.complete)return fail(err,errc::invalid_graph,count,"coherent score needs a complete reached word");
    if(!data_->compact.select_prefix(word,count,work))return false;
    return pass(v,data_->projected,data_->plane,data_->inside,work,report.total,report.tiles,report.classes_completed,
      report.node_class_cells,nullptr,nullptr,nullptr,&data_->compact);
  }();
  report.compact=data_->compact.metrics();report.completed=done;
  if(!done)report.total=0;
  return done;
}
struct search {
  memory_budget& primary;
  memory_budget& alternate;
  memory_budget& domain;
  memory_budget& query;
  version_owner model{};
  output_configuration output{};
  rs_chart_session_limits limits{};
  projection projected;
  pattern_baseline baseline;
  compact::prepared_query compact_query;
  bool owned_serial{};
  buffer<rs_envelope_detail::message> plane;
  buffer<rs_envelope_detail::cost_row> inside;
  buffer<frame> frames,committed_frames;
  buffer<rs_conditional_chart_choice> last,incumbent,choices,staged_prefix;
  rs_fold witness;
  rs_conditional_chart_session_metrics progress{};
  uint64_t projection_work{},projection_copy_bytes{},shared_domain_bytes{};
  uint64_t query_copies{},primary_copies{},alternate_copies{},domain_copies{},past_copies{};
  uint64_t initial_copies{};
  search(memory_budget& p,memory_budget& a,memory_budget& d,memory_budget& q) noexcept
    :primary{p},alternate{a},domain{d},query{q},projected{q},baseline{q},compact_query{d,q},plane{q,true},inside{q,true},frames{q,true},committed_frames{q,true},last{q,true},incumbent{q,true},choices{q,true},staged_prefix{q,true},
     query_copies{q.tracked_copy_bytes()},primary_copies{p.tracked_copy_bytes()},alternate_copies{a.tracked_copy_bytes()},domain_copies{d.tracked_copy_bytes()}{}
  ~search(){
    // Retire the version pin before projection/frame/witness members, matching
    // the original explicit destructor-body phase.
    model.clear();
  }
  load_options options(uint64_t role) noexcept {load_options o{};
  o.memory=role==1?&primary:&alternate;
  o.storage=output.storage;
    o.force_hash_collisions=output.force_hash_collisions;
    o.max_nodes=output.max_nodes;
    o.max_edges=output.max_edges;
    return o;
    }
};
void release(search*& s) noexcept {if(!s)return;
auto* old=ogi::exchange(s,nullptr);
auto& m=old->domain;
old->~search();
m.deallocate(old);
}
namespace {
rs_envelope_limits allowance(const search& s,ogi::stop_token token={}) noexcept {
  return {.work=s.limits.family.kernel.work,.max_classes=s.limits.family.kernel.max_classes,
    .tile_classes=s.limits.family.kernel.tile_classes,.cancellation=token,.retain_rows=false};
}
bool refresh(search& s,error& err) noexcept {
  auto& p=s.progress;
  auto& r=p.search;
  if(s.owned_serial)r.compact=s.compact_query.metrics();
  if(!checked_add(p.initial.work,r.setup_work,r.work)||!add(r.work,r.control_work,err)||!add(r.work,r.restore_work,err)||
     !add(r.work,r.bound_work,err)||!add(r.work,r.witness_work,err)||!checked_add(p.admission_work,r.work,p.work))return false;
  uint64_t copies=s.past_copies;
  if(!add(copies,s.query.tracked_copy_bytes()-s.query_copies,err)||!add(copies,s.primary.tracked_copy_bytes()-s.primary_copies,err)||
     !add(copies,s.alternate.tracked_copy_bytes()-s.alternate_copies,err))return false;
  if(s.owned_serial&&!add(copies,s.domain.tracked_copy_bytes()-s.domain_copies,err))return false;
  if(copies<s.initial_copies)return fail(err,errc::overflow,0,"conditional initial copy observation exceeds total copies");
  r.source_copy_bytes=copies;r.extra_copy_bytes=copies-s.initial_copies;
  p.next_port=none;
  p.next_local_selector=0;
  if((p.phase==rs_chart_session_phase::paused||p.phase==rs_chart_session_phase::stopped)&&!s.frames.empty()){const auto& f=s.frames[s.frames.size()-1];
  p.next_port=f.port;
  p.next_local_selector=f.next;
  }else{p.next_rank=0;
  p.next_rank_available=false;
  }
  return true;
}
void complete(search& s,rs_chart_optimize_stop stop) noexcept {
  auto& p=s.progress;
  auto& r=p.search;
  p.phase=rs_chart_session_phase::complete;
  r.stop=stop;
  r.status=rs_status::complete;
  r.outcome=rs_scaffold_outcome::complete;
  r.completed=r.optimal=r.lower_bound_available=true;
  r.lower_bound=r.upper_bound;
  r.improved=r.improvements!=0;
  s.frames.clear();
}
void stop(search& s,error problem) noexcept {
  auto& p=s.progress;
  auto& r=p.search;
  p.phase=rs_chart_session_phase::stopped;
  r.completed=r.optimal=false;
  r.improved=r.improvements!=0;
  r.stop_error=problem;
  r.stop=r.cancelled?rs_chart_optimize_stop::cancelled:
    problem.code==errc::resource_limit?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
  r.status=problem.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;
  r.outcome=r.witness_verified?rs_scaffold_outcome::retained_incomplete:rs_scaffold_outcome::unavailable;
}
bool compatible_search_limits(const version& v,const rs_part_family_limits& limits,error& err) noexcept {
  if(!limits.kernel.tile_classes||!limits.kernel.max_classes||!limits.max_sources||!limits.max_options||!limits.max_derivations||
     limits.max_sources>64||limits.max_options>64||limits.max_derivations>100000)
    return fail(err,errc::invalid_graph,0,"conditional search family limits are invalid");
  if(v.ordered[0]->observations().class_count()>limits.kernel.max_classes||limits.max_sources<v.cfg.donors)
    return fail(err,errc::resource_limit,0,"conditional search limits do not cover its compiled sources or classes");
  for(size_t p=0;p<v.ports.size();++p){
    if(v.ports[p].local_selectors>limits.max_derivations)
      return fail(err,errc::resource_limit,p,"conditional search local selector limit reached");
    for(const auto* part:v.families[p]->parts)for(const auto& side:part->sides)
      if(side.size()>limits.max_options)return fail(err,errc::resource_limit,p,"conditional search context limit reached");
  }
  return true;
}
bool effective_search_limits(const version& v,rs_part_family_limits& limits,error& err) noexcept {
  const auto& bound=v.cfg.limits;
  if(!limits.kernel.tile_classes||!limits.kernel.max_classes||!limits.max_sources||!limits.max_options||!limits.max_derivations||
     limits.max_sources>64||limits.max_options>64||limits.max_derivations>100000)
    return fail(err,errc::invalid_graph,0,"conditional search family limits are invalid");
  if(limits.kernel.work.max_work>bound.kernel.work.max_work)limits.kernel.work=bound.kernel.work;
  if(limits.kernel.max_classes>bound.kernel.max_classes)limits.kernel.max_classes=bound.kernel.max_classes;
  if(limits.kernel.tile_classes>bound.kernel.tile_classes)limits.kernel.tile_classes=bound.kernel.tile_classes;
  if(limits.max_sources>bound.max_sources)limits.max_sources=bound.max_sources;
  if(limits.max_options>bound.max_options)limits.max_options=bound.max_options;
  if(limits.max_derivations>bound.max_derivations)limits.max_derivations=bound.max_derivations;
  return compatible_search_limits(v,limits,err);
}
bool initial_copy_observation(search& s,error& err) noexcept {
  uint64_t copies=s.query.tracked_copy_bytes()-s.query_copies;
  if(!add(copies,s.primary.tracked_copy_bytes()-s.primary_copies,err)||
     !add(copies,s.alternate.tracked_copy_bytes()-s.alternate_copies,err))return false;
  if(s.owned_serial&&!add(copies,s.domain.tracked_copy_bytes()-s.domain_copies,err))return false;
  s.initial_copies=copies;return true;
}
bool prepare_search(search*& out,version& v,const load_options& primary,memory_budget& alternate,memory_budget& domain,
    memory_budget& query,rs_chart_session_limits limits,rs_conditional_chart_search_metrics& report,error& err,
    ogi::stop_token token={},bool owned_serial=false) noexcept {
  if(v.hidden_choices)return fail(err,errc::unsupported,0,"conditional selector search cannot resolve rich choices");
  if(!compatible_search_limits(v,limits.family,err))return false;
  if(limits.family.kernel.work.max_work<2)return fail(err,errc::resource_limit,0,"conditional search admission work limit reached");
  auto* raw=domain.allocate(sizeof(search),err);
  if(!raw)return false;
  auto* s=::new(raw) search{*primary.memory,alternate,domain,query};
  uint64_t work_count=2;
  const bool ok=[&]() noexcept {
    if(!version_policy::try_retain(&v))return fail(err,errc::resource_limit,0,"conditional version reference limit reached");
    s->model.reset_adopt(&v);
    s->owned_serial=owned_serial;
    s->limits=limits;
    s->limits.family.kernel.cancellation={};
    s->output={primary.storage,primary.force_hash_collisions,primary.max_nodes,primary.max_edges};
    auto& p=s->progress;
    auto& r=p.search;
    r.pruning.requested=owned_serial;
    p.version=v.cfg.number;
    p.active_words=v.total.value;
    p.active_words_available=v.total.available;
    p.admission_work=2;
    r.max_prefixes=limits.max_prefixes;
    r.max_extra_witnesses=limits.max_extra_witnesses;
    auto cap=allowance(*s,token);
    meter work{cap,work_count,r.cancelled,err};
    if(!s->frames.reserve(v.ports.size(),err)||!s->committed_frames.reserve(v.ports.size(),err)||!s->last.reserve(v.ports.size(),err)||!s->incumbent.reserve(v.ports.size(),err)||
       !s->choices.reserve(v.ports.size(),err)||!s->staged_prefix.reserve(v.ports.size(),err))return false;
    uint64_t copies{};
    const auto projection_begin=work_count;
    const auto projection_copies=query.tracked_copy_bytes();
    if(!project(v,s->projected,work,copies))return false;
    p.initial.projection_work=work_count-projection_begin;
    copies=query.tracked_copy_bytes()-projection_copies;
    s->projection_work=report.projection_work=p.initial.projection_work;
    s->projection_copy_bytes=report.projection_copy_bytes=copies;
    const auto seed_begin=work_count;
    if(!identity(v,s->incumbent,query,work)||!condition(v,s->projected,s->incumbent.data(),s->incumbent.size(),work))return false;
    ++r.seed_emission_attempts;
    rs_joint_metrics emitted{};
    rs_score_metrics verified{};
    if(!emit(v,s->projected,s->witness,s->options(1),query,work,emitted,verified,
        &r.seed_emissions_completed,&r.seed_score_attempts,&r.seed_scores_completed))return false;
    r.verification=verified;
    r.verification_work=verified.work;
    r.materialized_nodes=emitted.materialized_nodes;
    r.materialized_clade_members=emitted.materialized_clade_members;
    r.topology_copy_bytes=emitted.topology_copy_bytes;
    r.witness_verified=r.returned_identity=r.selected_derivation_available=true;
    r.upper_bound=verified.score;
    p.retained_budget=1;
    p.initial.seed_work=work_count-seed_begin;
    const auto bound_begin=work_count;
    if(!condition(v,s->projected,nullptr,0,work))return false;
    uint64_t lower{};
    if(owned_serial){
      const auto classes=v.ordered[0]->observations().class_count();
      const auto width=classes<work.limits.tile_classes?classes:work.limits.tile_classes;
      if(!s->compact_query.compile(s->projected.data.grammar,s->projected.data.root,s->projected.data.port_nodes,
          &v,*v.ordered[0],work)||!s->compact_query.prepare(width,work)||!s->compact_query.select_prefix(nullptr,0,work))return false;
    }
    pruning_pass capture{s->baseline,r.pruning,true,0};
    if(!pass(v,s->projected,s->plane,s->inside,work,lower,r.bound_tiles,r.bound_classes_completed,r.bound_node_class_cells,
        nullptr,owned_serial?&capture:nullptr,nullptr,owned_serial?&s->compact_query:nullptr))return false;
    p.initial.root_bound_work=work_count-bound_begin;
    if(lower>r.upper_bound)return fail(err,errc::invalid_graph,0,"conditional root relaxation exceeds its verified carrier");
    r.lower_bound=lower;
    r.lower_bound_available=true;
    r.status=rs_status::incomplete;
    r.outcome=rs_scaffold_outcome::retained_incomplete;
    p.phase=rs_chart_session_phase::paused;
    if(lower==r.upper_bound)complete(*s,rs_chart_optimize_stop::root_bound);
    else{prefix_state state{query};
      // A failed allocation/WORK gate in prefix owns its first diagnostic.
      // Only a successfully evaluated closed prefix contradicts an open LB.
      if(!prefix(v,nullptr,0,state,work))return false;
      if(state.complete)return fail(err,errc::invalid_graph,0,"conditional open root has no active port");
      if(!s->frames.push({state.next,none,0,0,true,true},err))return false;
      query.note_copy(sizeof(frame));
      p.next_rank=0;
      p.next_rank_available=true;
      if(!limits.max_prefixes){fail(err,errc::resource_limit,0,"conditional prefix transaction limit reached");
      stop(*s,err);
      s->progress.search.stop=rs_chart_optimize_stop::prefix_limit;
      err={};
      }}
    p.initial.work=work_count-p.admission_work;
    p.initial.control_work=p.initial.work-p.initial.projection_work-p.initial.seed_work-p.initial.root_bound_work;
    return initial_copy_observation(*s,err)&&refresh(*s,err);
  }();
  if(!ok){
    auto& p=s->progress;
    auto& r=p.search;
    p.admission_work=2;
    p.initial.work=work_count-2;
    const uint64_t classified=p.initial.projection_work+p.initial.seed_work+p.initial.root_bound_work;
    p.initial.control_work=p.initial.work>=classified?p.initial.work-classified:0;
    const auto problem=err;
    error accounting{};
    if(!initial_copy_observation(*s,accounting)){err=accounting;report.session=p;release(s);return false;}
    if(r.witness_verified&&problem.code==errc::resource_limit){stop(*s,problem);
      if(!refresh(*s,accounting)){err=accounting;
      report.session=p;
      release(s);
      return false;
      }
      err={};
      out=s;
      report.session=p;
      report.version=v.cfg.number;
      s->shared_domain_bytes=report.shared_domain_bytes=v.memory.current();
      return true;
      }
    (void)refresh(*s,accounting);
    report.session=p;
    release(s);
    return false;
  }
  out=s;
  report.session=s->progress;
  report.version=v.cfg.number;
  s->shared_domain_bytes=report.shared_domain_bytes=v.memory.current();
  return true;
}
bool save_choices(search& s,buffer<rs_conditional_chart_choice>& out,meter& work) noexcept {
  out.clear();
  for(const auto& f:s.frames){if(!work.take())return false;
  if(f.chosen==none)break;
  rs_conditional_chart_choice c{};
    if(!local_choice(*s.model,f.port,f.chosen,c,work.err)||!out.push(c,work.err))return false;
    s.query.note_copy(sizeof(c));
    }return true;
}
bool cursor_rank(search& s,meter& work) noexcept {
  if(s.frames.empty())return true;
  s.choices.clear();
  bool identity_prefix=true;
  for(size_t i=0;i<s.frames.size();++i){auto& f=s.frames[i];
  rs_conditional_chart_choice c{};
    prefix_state before{s.query};
    if(!prefix(*s.model,s.choices.data(),s.choices.size(),before,work))return false;
    f.rank=before.first.value;
    f.rank_available=before.first.available;
    f.identity=identity_prefix;
    const auto local=f.chosen==none?f.next:f.chosen;
    if(!work.take()||!local_choice(*s.model,f.port,local,c,work.err)||!s.choices.push(c,work.err))return false;
    s.query.note_copy(sizeof(c));
    identity_prefix=identity_prefix&&!local;
    prefix_state state{s.query};
    if(!prefix(*s.model,s.choices.data(),s.choices.size(),state,work))return false;
    if(i+1==s.frames.size()){s.progress.next_rank=state.first.value;
    s.progress.next_rank_available=state.first.available;
    }
  }
  return true;
}
bool advance(search& s,uint64_t quota,error& err,ogi::stop_token token,rs_chart_execution_detail::context* execution) noexcept {
  auto& p=s.progress;
  auto& r=p.search;
  if(!quota||p.phase==rs_chart_session_phase::complete)return true;
  if(p.phase!=rs_chart_session_phase::paused)return fail(err,errc::invalid_graph,0,"conditional search cannot advance in this phase");
  if(!checked_add(p.advances,1,p.advances))return fail(err,errc::overflow,0,"conditional advance count overflows");
  auto cap=allowance(s,token);
  uint64_t spent=p.work;
  meter work{cap,spent,r.cancelled,err};
  uint64_t completed{};
  const auto full_work_limit=cap.work.max_work;
  bool transaction_started{};
  uint64_t committed_rank{};bool committed_rank_available{};
  const auto charge_phase=[&](uint64_t start,uint64_t& phase) noexcept {return add(phase,spent-start,err);
  };
  const auto failed=[&]() noexcept {
    const auto problem=err;
    error accounting{};
    cap.work.max_work=full_work_limit;
    if(transaction_started){
      // Space was allocated at admission and WORK was reserved before this
      // transaction. Cleanup cannot be interrupted by a cancellation token.
      if(!s.frames.resize(s.committed_frames.size(),accounting)){err=accounting;return false;}
      for(size_t i=0;i<s.committed_frames.size();++i){
        if(!rs_chart_builder_detail::absorb(work,1))return false;
        s.frames[i]=s.committed_frames[i];s.query.note_copy(sizeof(frame));
      }
      p.next_rank=committed_rank;p.next_rank_available=committed_rank_available;
      transaction_started=false;
    }
    if(refresh(s,accounting)&&spent>p.work)(void)add(r.control_work,spent-p.work,accounting);
    stop(s,problem);
    if(!refresh(s,accounting)){err=accounting;
    return false;
    }
    if(problem.code==errc::resource_limit&&r.witness_verified){err={};
    return true;
    }err=problem;
    return false;
  };
  while(completed<quota&&!s.frames.empty()){
    if(r.prefix_transactions>=r.max_prefixes){fail(err,errc::resource_limit,0,"conditional prefix transaction limit reached");
    stop(s,err);
    r.stop=rs_chart_optimize_stop::prefix_limit;
    err={};
    return refresh(s,err);
    }
    const auto control_begin=spent;
    // Leave enough of the EXISTING allowance for a real rollback. Reserving
    // this headroom does not charge work that is never executed.
    const uint64_t rollback_work=s.frames.size();
    if(spent>full_work_limit||rollback_work>full_work_limit-spent){
      fail(err,errc::resource_limit,spent,"conditional cursor rollback allowance is unavailable");return failed();
    }
    cap.work.max_work=full_work_limit-rollback_work;
    s.committed_frames.clear();
    for(const auto& frame:s.frames){
      if(!work.take()||!s.committed_frames.push(frame,err))return failed();
      s.query.note_copy(sizeof(frame));
    }
    committed_rank=p.next_rank;committed_rank_available=p.next_rank_available;
    transaction_started=true;
    if(!work.take())return failed();
    auto& f=s.frames[s.frames.size()-1];
    if(f.next>=s.model->ports[size_t(f.port)].local_selectors){
      fail(err,errc::invalid_graph,f.port,"conditional cursor was not exhausted before yield");return failed();
    }
    f.chosen=f.next++;
    if(!save_choices(s,s.choices,work))return failed();
    prefix_state state{s.query};
    if(!prefix(*s.model,s.choices.data(),s.choices.size(),state,work))return failed();
    if(!charge_phase(control_begin,r.control_work))return failed();
    ++r.prefix_transactions;
    if(s.choices.size()>r.max_prefix_depth)r.max_prefix_depth=s.choices.size();
    const auto restore_begin=spent;
    const bool conditioned=s.owned_serial?s.compact_query.select_prefix(s.choices.data(),s.choices.size(),work):
      condition(*s.model,s.projected,s.choices.data(),s.choices.size(),work);
    if(!conditioned){
      (void)charge_phase(restore_begin,r.restore_work);
      return failed();
      }
    if(!charge_phase(restore_begin,r.restore_work))return failed();
    uint64_t lower{};
    ++r.dp_attempts;
    const auto bound_begin=spent;
    pass_result result{};pruning_pass pruning{s.baseline,r.pruning,false,r.upper_bound};
    const bool bounded=pass(*s.model,s.projected,s.plane,s.inside,work,lower,r.bound_tiles,r.bound_classes_completed,r.bound_node_class_cells,
      execution,s.owned_serial&&!execution?&pruning:nullptr,&result,s.owned_serial?&s.compact_query:nullptr);
    if(s.owned_serial){r.pruning.last_classes=result.classes;r.pruning.last_valid=bounded;
      r.pruning.last_exact=bounded&&result.exact;r.pruning.last_sufficient=bounded&&result.sufficient;
      r.pruning.last_lower_bound=bounded?lower:0;}
    if(!charge_phase(bound_begin,r.bound_work)||!bounded)return failed();
    if(result.exact)++r.bounds_completed;
    if(lower<r.lower_bound){fail(err,errc::invalid_graph,0,"conditional prefix relaxation is below its root");return failed();}
    if(result.sufficient&&lower<r.upper_bound){fail(err,errc::invalid_graph,0,"conditional sufficient bound does not prune");return failed();}
    if(result.sufficient){if(!add(r.pruning.sufficient_prunes,1,err))return failed();}
    bool pruned=result.sufficient||lower>=r.upper_bound;
    if(pruned)++r.pruned_prefixes;
    else if(state.complete){++r.exact_leaves_completed;
    bool identity_word=true;
      for(const auto& c:s.choices)identity_word=identity_word&&!c.partition&&!c.left&&!c.right;
      if(identity_word)++r.identity_skipped;
      else{
        if(r.witness_attempts>=r.max_extra_witnesses){fail(err,errc::resource_limit,0,"conditional witness limit reached");
        const bool retained=failed();
        r.stop=rs_chart_optimize_stop::witness_limit;
        return retained;
        }
        ++r.provisional_gains;
        ++r.witness_attempts;
        ++r.emission_attempts;
        const auto witness_begin=spent;
        rs_fold candidate;
        rs_joint_metrics emitted{};
        rs_score_metrics verified{};
        const uint64_t role=p.retained_budget==1?2:1;
        const bool emitted_ok=(!s.owned_serial||condition(*s.model,s.projected,s.choices.data(),s.choices.size(),work))&&
          emit(*s.model,s.projected,candidate,s.options(role),s.query,work,emitted,verified,
          &r.emissions_completed,&r.whole_score_attempts,&r.whole_scores_completed);
        if(!charge_phase(witness_begin,r.witness_work)||!add(r.verification_work,verified.work,err)||
           !add(r.materialized_nodes,emitted.materialized_nodes,err)||!add(r.materialized_clade_members,emitted.materialized_clade_members,err)||
           !add(r.topology_copy_bytes,emitted.topology_copy_bytes,err)||!emitted_ok)return failed();
        if(verified.score!=lower){fail(err,errc::invalid_graph,0,"conditional exact rows disagree with whole verification");return failed();}
        if(verified.score<r.upper_bound){const auto selection_begin=spent;
        s.staged_prefix.clear();
          for(const auto& c:s.choices){if(!work.take()||!s.staged_prefix.push(c,err))return failed();
          s.query.note_copy(sizeof(c));
          }
          if(!work.take(0)||!charge_phase(selection_begin,r.control_work))return failed();
          ogi::swap(s.incumbent,s.staged_prefix);
          access::swap(s.witness,candidate);
          p.retained_budget=role;
          r.verification=verified;
          r.upper_bound=verified.score;
          r.selected_derivation=state.first.value;
          r.selected_derivation_available=state.first.available;
          r.returned_identity=false;
          ++r.improvements;
          r.improved=true;
          }
      }
      pruned=true;
    }
    const auto unwind_begin=spent;
    s.staged_prefix.clear();
    for(const auto& c:s.choices){if(!work.take()||!s.staged_prefix.push(c,err))return failed();
    s.query.note_copy(sizeof(c));
    }
    const rs_conditional_prefix_interval committed{s.choices.size(),state.first.value,state.words.value,lower,true,state.first.available,state.words.available,result.exact};
    if(!pruned){if(!work.take()||!s.frames.push({state.next,none,0,state.first.value,state.first.available,false},err))return failed();
    s.query.note_copy(sizeof(frame));
    }
    else{
      s.frames[s.frames.size()-1].chosen=none;
      while(!s.frames.empty()&&s.frames[s.frames.size()-1].next>=s.model->ports[size_t(s.frames[s.frames.size()-1].port)].local_selectors){
        if(!work.take())return failed();
        s.frames.pop();
        if(!s.frames.empty())s.frames[s.frames.size()-1].chosen=none;
      }
    }
    if(!s.frames.empty()&&!cursor_rank(s,work))return failed();
    if(!work.take(0)||!charge_phase(unwind_begin,r.control_work))return failed();
    transaction_started=false;cap.work.max_work=full_work_limit;
    ogi::swap(s.last,s.staged_prefix);
    p.last_prefix=committed;
    ++completed;
    ++p.prefixes_completed;
    if(s.frames.empty())complete(s,rs_chart_optimize_stop::exhausted);
    if(!refresh(s,err))return failed();
  }
  return refresh(s,err);
}
bool query_model(const version& v,const rs_conditional_chart_choice* choices,size_t n,rs_fold* destination,
    const load_options* output,memory_budget& query,rs_context_limits limits,
    rs_conditional_chart_query_metrics& report,error& err) noexcept {
  if((n&&!choices)||!limits.tile_classes)return fail(err,errc::invalid_graph,0,"conditional query span or tile width is invalid");
  if(output&&(output->root_boundary.storage||output->root_boundary.genome.id||output->root_boundary.genome.count))
    return fail(err,errc::unsupported,0,"conditional display keeps ordinary reference UA");
  const memory_budget* budgets[]{&query,output?output->memory:nullptr};
  if(!roles(v,budgets,output?2:1,err))return false;
  if(destination&&!access::empty(*destination))return fail(err,errc::invalid_graph,0,"conditional display destination is not empty");
  report={};
  report.attempted=true;
  rs_envelope_limits cap{.work=limits.work,.max_classes=limits.max_classes,
    .tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
  meter work{cap,report.work,report.cancelled,err};
  const auto before=query.tracked_copy_bytes();
  const auto output_before=output?output->memory->tracked_copy_bytes():0;
  const bool ok=[&]() noexcept {
    if(v.ordered[0]->observations().class_count()>limits.max_classes)return fail(err,errc::resource_limit,0,"conditional query pattern cap reached");
    prefix_state state{query};
    if(!prefix(v,choices,n,state,work))return false;
    if(destination&&!state.complete)return fail(err,errc::invalid_graph,n,"conditional display requires a complete active word");
    projection projected{query};
    const auto projection_begin=report.work;
    const auto projection_copies=query.tracked_copy_bytes();
    const bool projected_ok=project(v,projected,work,report.projection_copy_bytes);
    report.projection_work=report.work-projection_begin;
    report.projection_copy_bytes=query.tracked_copy_bytes()-projection_copies;
    if(!projected_ok)return false;
    if(!condition(v,projected,choices,n,work))return false;
    buffer<rs_envelope_detail::message> plane{query,true};
    buffer<rs_envelope_detail::cost_row> inside{query,true};
    uint64_t lower{},tiles{},classes{},cells{};
    const auto bound_begin=report.work;
    const bool bounded=pass(v,projected,plane,inside,work,lower,tiles,classes,cells);
    report.bound_work=report.work-bound_begin;
    if(!bounded)return false;
    rs_fold candidate;
    rs_score_metrics verified{};
    if(destination){rs_joint_metrics emitted{};
    const auto materialize_begin=report.work;
      const bool materialized=emit(v,projected,candidate,*output,query,work,emitted,verified);
      report.verification_work=verified.work;
      const auto elapsed=report.work-materialize_begin;
      if(verified.work>elapsed)return fail(err,errc::overflow,0,"conditional verification work exceeds its materialization phase");
      report.materialization_work=elapsed-verified.work;
      if(!materialized)return false;
      if(verified.score!=lower)return fail(err,errc::invalid_graph,0,"conditional display rows disagree with whole verification");
    }else{
      const bool verified_ok=v.ordered[0]->score({cap.work.max_work-report.work},verified,err,&query);
      report.verification_work=verified.work;
      if(!rs_chart_builder_detail::absorb(work,verified.work)||!verified_ok||!work.take(0))return false;
    }
    uint64_t copies=query.tracked_copy_bytes()-before;
    if(output&&!checked_add(copies,output->memory->tracked_copy_bytes()-output_before,copies))return fail(err,errc::overflow,0,"conditional query copy count overflows");
    report.copied_bytes=copies;
    if(!work.take(0))return false;
    report.prefix={n,state.first.value,state.words.value,lower,true,state.first.available,state.words.available};
    report.rank=state.first.value;report.rank_available=state.first.available;
    report.total=verified.score;report.ua=verified.ua_score;report.verified=true;
    if(destination)access::swap(*destination,candidate);
    report.completed=true;
    return true;
  }();
  if(!ok){report.completed=false;
    const auto problem=err;uint64_t copies=query.tracked_copy_bytes()-before;
    if(output&&!checked_add(copies,output->memory->tracked_copy_bytes()-output_before,copies))
      fail(err,errc::overflow,0,"conditional failed query copy count overflows");
    else{report.copied_bytes=copies;err=problem;}
  }return ok;
}
bool restore_lineage(version& v,const saved_lineage& saved,error& err) noexcept {
  if(saved.initial_donors>v.cfg.donors||saved.number!=1+v.cfg.donors-saved.initial_donors||
     saved.port_count!=v.ports.size()||(saved.port_count&&!saved.ports)||!saved.outside_revision||saved.outside_revision>saved.number)
    return fail(err,errc::invalid_graph,0,"conditional saved lineage is invalid");
  for(size_t p=0;p<saved.port_count;++p){const auto& row=saved.ports[p];
    if(!row.family_revision||row.family_revision>row.compiled_revision||row.compiled_revision>saved.number)
      return fail(err,errc::invalid_graph,p,"conditional saved family revision is invalid");
      }
  v.cfg.initial_donors=saved.initial_donors;
  v.cfg.number=saved.number;
  v.outside->revision=saved.outside_revision;
  for(size_t p=0;p<saved.port_count;++p){v.families[p]->revision=saved.ports[p].family_revision;
  v.fragments[p]->revision=saved.ports[p].compiled_revision;
    v.ports[p].family_revision=saved.ports[p].family_revision;
    v.ports[p].compiled_revision=saved.ports[p].compiled_revision;
    }
  return true;
}
bool persistence_absorb(rs_conditional_chart_persistence_metrics& report,uint64_t amount,uint64_t& phase,
    rs_chart_persistence_limits limits,error& err) noexcept {
  if(report.work>limits.work.max_work||amount>limits.work.max_work-report.work)
    return fail(err,errc::overflow,report.work,"conditional nested persistence work exceeds its allowance");
  return add(report.work,amount,err)&&add(phase,amount,err);
}
}
} // namespace rs_conditional_chart_detail
rs_conditional_chart_builder::state::state(memory_budget& memory) noexcept:domain{memory}{}
bool rs_conditional_chart_detail::configuration_access::fork(const rs_conditional_chart_builder& from,
    rs_conditional_chart_builder& fresh,error& err) noexcept {
  if(!from.state_||fresh.state_)return fail(err,errc::invalid_graph,0,"conditional staging needs a live source and fresh candidate");
  auto& memory=from.state_->domain;
  void* raw=memory.allocate(sizeof(rs_conditional_chart_builder::state),err);if(!raw)return false;
  auto* state=::new(raw) rs_conditional_chart_builder::state{memory};
  if(!state->current.try_share_from(from.state_->current)){
    rs_conditional_chart_builder::state::discard(state);
    return fail(err,errc::resource_limit,0,"conditional staging reference limit reached");
  }
  memory.note_copy(sizeof(state->current));
  fresh.state_=state;fresh.memory_=&memory;return true;
}
void rs_conditional_chart_detail::configuration_access::exchange(rs_conditional_chart_builder& a,
    rs_conditional_chart_builder& b) noexcept {
  auto* state=a.state_;a.state_=b.state_;b.state_=state;
  auto* memory=a.memory_;a.memory_=b.memory_;b.memory_=memory;
}
bool rs_conditional_chart_detail::configuration_access::roster(const rs_conditional_chart_builder& owner,
    const rs_fold* const*& sources,const uint64_t*& aliases,size_t& count,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional roster is unavailable");
  const auto& v=*owner.state_->current;sources=v.ordered.data();aliases=v.aliases.data();count=v.ordered.size();return true;
}
bool rs_conditional_chart_detail::configuration_access::matches_roster(const rs_conditional_chart_builder& owner,
    const rs_fold* const* sources,size_t count,memory_budget& query_memory,rs_context_limits limits,
    uint64_t& spent,bool& cancelled,error& err) noexcept {
  if(!owner.state_||!sources||count!=owner.state_->current->ordered.size())
    return fail(err,errc::invalid_graph,0,"conditional sampling requires the exact current BANK roster");
  const auto& v=*owner.state_->current;
  rs_envelope_limits allowance{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{allowance,spent,cancelled,err};
  for(size_t i=0;i<count;++i){
    if(!work.take())return false;
    if(!sources[i])return fail(err,errc::invalid_graph,i,"conditional sampling source is absent");
    const auto& a=*v.ordered[i];const auto& b=*sources[i];rs_compat_metrics comparison{};
    const bool compatible=a.compatible_with(b,query_memory,{limits.work.max_work-spent},comparison,err);
    if(!add(spent,comparison.work,err)||!compatible||!work.take(0))return false;
    if(!comparison.compatible||a.node_count()!=b.node_count()||a.root()!=b.root())
      return fail(err,errc::invalid_graph,i,"conditional sampling BANK source identity differs");
    for(uint64_t id=0;id<a.node_count();++id){
      if(!work.take())return false;
      const auto* x=a.node(id);const auto* y=b.node(id);
      if(!x||!y||x->logical_leaf!=y->logical_leaf)
        return fail(err,errc::invalid_graph,i,"conditional sampling BANK form identity differs");
      if(x->logical_leaf!=none)continue;
      uint64_t ac[2]{},bc[2]{};
      if(!children(a,id,ac,work)||!children(b,id,bc,work))return false;
      if(ac[0]!=bc[0]||ac[1]!=bc[1])return fail(err,errc::invalid_graph,i,"conditional sampling BANK source coordinates differ");
    }
  }
  return work.take(0);
}
bool rs_conditional_chart_detail::configuration_access::uses_budget(const rs_conditional_chart_builder& owner,
    const memory_budget* memory) noexcept {
  return owner.state_&&rs_conditional_chart_detail::uses_budget(*owner.state_->current,memory);
}
bool rs_conditional_chart_detail::configuration_access::builder(const rs_conditional_chart_builder& owner,
    configuration& out,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional builder configuration is unavailable");
  out=owner.state_->current->cfg;
  return true;
}
bool rs_conditional_chart_detail::configuration_access::view(const rs_conditional_chart_builder& owner,
    builder_view& out,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional builder view is unavailable");
  return rs_conditional_chart_builder::state::io_view(*owner.state_,out,err);
}
bool rs_conditional_chart_detail::configuration_access::local_mode(const rs_conditional_chart_builder& owner) noexcept {
  return owner.state_&&owner.state_->current&&owner.state_->current->local_mode;
}
bool rs_conditional_chart_detail::configuration_access::initialize_local(rs_conditional_chart_builder& owner,
    const rs_fold& carrier,const rs_local_contributor_detail::values& model,memory_budget& domain_memory,
    memory_budget& query,rs_context_limits limits,rs_conditional_chart_update_metrics& report,error& err,
    const rs_conditional_chart_builder* previous) noexcept {
  using namespace rs_conditional_chart_detail;
  namespace local=rs_local_contributor_detail;
  report={};report.update.attempted=true;
  if(owner.state_)return fail(err,errc::invalid_graph,0,"local conditional destination is already initialized");
  const memory_budget* roles[]{&domain_memory,&query};
  if(!io_sources(carrier,nullptr,0,roles,2,err))return false;
  if(&model.memory==&query)return fail(err,errc::invalid_graph,0,"local conditional values alias query scratch");
  local::metrics valid{};
  const bool checked=local::validate(model,query,limits,valid,err);
  report.update.work=report.update.selection_work=valid.work;report.update.cancelled=valid.cancelled;
  if(!checked)return false;
  if(model.leaves!=carrier.observations().leaf_count()||model.sites!=carrier.observations().site_count()||
     model.classes!=carrier.observations().class_count())
    return fail(err,errc::invalid_graph,0,"local conditional carrier observation dimensions differ");
  const version* old=previous&&previous->state_?previous->state_->current.get():nullptr;
  rs_envelope_limits allowance{.work=limits.work,.max_classes=limits.max_classes,
    .tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
  meter work{allowance,report.update.work,report.update.cancelled,err};
  copy_scope copies{domain_memory,query,report.update};
  const auto describe_metered=[&](const version& value,rs_conditional_chart_metrics& out) noexcept {
    phase_scope phase{work.work,report.update.control_work};uint64_t partitions{},contexts{};
    for(const auto* family:value.families){if(!work.take())return false;
      for(const auto* part:family->parts){if(!work.take()||!add(partitions,1,err)||
          !add(contexts,part->sides[0].size(),err)||!add(contexts,part->sides[1].size(),err))return false;}}
    out.owner={value.cfg.number,value.cfg.donors,value.ports.size(),partitions,contexts,value.shape[0],value.shape[1],
      value.shape[2],value.shape[3],value.memory.current(),value.memory.peak(),true};
    out.mandatory_ports=value.cfg.mandatory;out.optional_ports=value.cfg.optional;
    out.active_words=value.total.value;out.active_words_available=value.total.available;return work.take(0);
  };
  rs_conditional_chart_builder::state* staged{};
  const bool built=[&]() noexcept {
    if(!work.take())return false;
    if(old){rs_conditional_chart_metrics before{};if(!describe_metered(*old,before))return false;
      report.update.before=before.owner;report.before_active_words=before.active_words;
      report.before_active_words_available=before.active_words_available;}
    if(old&&!carrier.shares_backing(*old->ordered[0])){
      rs_compat_metrics compared{};const auto begin=work.work;
      const bool equal=carrier.compatible_with(*old->ordered[0],query,{allowance.work.max_work-work.work},compared,err);
      if(!add(work.work,compared.work,err)||!add(report.update.compatibility_work,work.work-begin,err)||!equal||!work.take(0))return false;
      if(!compared.compatible)return fail(err,errc::unsupported,0,"local conditional carrier changes original observations");
    }
    void* raw=domain_memory.allocate(sizeof(rs_conditional_chart_builder::state),err);if(!raw)return false;
    staged=::new(raw) rs_conditional_chart_builder::state{domain_memory};
    if(!allocate_version(staged->current,domain_memory,work))return false;
    auto& v=*staged->current;v.local_mode=true;v.local_legacy_origins=model.legacy_origins;
    v.cfg={model.band,model.limits,model.revision,0,0,domain_memory.limit(),0,0};
    v.cfg.limits.kernel.cancellation={};
    // Publication owns an exact numeric snapshot. A family/fragment may be
    // shared only when its root IDs still name the identical immutable bank.
    bool expressions_same=old&&old->local_mode&&old->expressions.nodes.size()==model.expressions.nodes.size()&&
      old->expressions.edges.size()==model.expressions.edges.size();
    if(!v.expressions.nodes.reserve(model.expressions.nodes.size(),err)||
       !v.expressions.edges.reserve(model.expressions.edges.size(),err)||
       !v.expression_words.reserve(model.expressions.nodes.size(),err))return false;
    for(size_t n=0;n<model.expressions.nodes.size();++n){
      if(!work.take())return false;
      const auto& node=model.expressions.nodes[n];count words{};
      if(node.kind==rs_induced_node_kind::choice)words={0,true};
      for(uint64_t a=0;a<node.child_count;++a){
        if(!work.take())return false;
        const auto child=model.expressions.edges[size_t(node.children_begin+a)];
        if(child>=n)return fail(err,errc::invalid_graph,n,"local conditional expression child order differs");
        if(node.kind==rs_induced_node_kind::choice)words=sum(words,v.expression_words[size_t(child)]);
        else words=product(words,v.expression_words[size_t(child)]);
      }
      if(expressions_same){const auto& before=old->expressions.nodes[n];
        expressions_same=node.kind==before.kind&&node.logical_leaf==before.logical_leaf&&
          node.children_begin==before.children_begin&&node.child_count==before.child_count&&
          node.members==before.members&&node.minimum_rank==before.minimum_rank;}
      if(!v.expressions.nodes.push(node,err)||!v.expression_words.push(words,err)||
         !copies.note(domain_memory,sizeof(node)+sizeof(words),err))return false;
    }
    for(size_t e=0;e<model.expressions.edges.size();++e){
      if(!work.take())return false;
      const auto child=model.expressions.edges[e];
      if(expressions_same&&child!=old->expressions.edges[e])expressions_same=false;
      if(!v.expressions.edges.push(child,err)||!copies.note(domain_memory,sizeof(child),err))return false;
    }
    for(const auto& node:model.nodes){
      if(!work.take())return false;
      if(node.kind==rs_conditional_annotation_kind::rich_reference){
        const auto words=v.expression_words[size_t(node.value)];
        if(!words.available||words.value>1)v.hidden_choices=true;
      }
    }
    if(!work.take()||!v.local_carrier.share_from(carrier,err)||!v.ordered.push(&v.local_carrier,err)||
       !v.aliases.push(0,err)||!copies.note(domain_memory,sizeof(rs_fold*)+sizeof(uint64_t),err))return false;
    if(!v.families.resize(model.ports.size(),err)||!v.fragments.resize(model.ports.size(),err))return false;
    buffer<uint8_t> closure{query,true};if(!closure.resize(model.ports.size(),err))return false;
    rooted_tree current_tree{query};rs_scaffold_metrics tree_copies{};
    if(!walk_tree(carrier,current_tree,query,work,tree_copies)||!copies.nested(tree_copies.source_copy_bytes,err))return false;
    buffer<uint64_t> current_preorder{query,true};if(!current_preorder.resize(size_t(carrier.node_count()),err))return false;
    for(size_t i=0;i<current_tree.preorder.size();++i){if(!work.take())return false;
      current_preorder[size_t(current_tree.preorder[i])]=i;if(!copies.note(query,sizeof(uint64_t),err))return false;}
    const auto same_nodes=[&](const buffer<rs_conditional_annotation>& a,local::range b,bool& equal) noexcept {
      equal=false;if(a.size()!=b.count)return true;
      for(size_t i=0;i<a.size();++i){if(!work.take())return false;
        const auto& x=a[i];const auto& y=model.nodes[size_t(b.first+i)];
        if(x.kind!=y.kind||x.value!=y.value||x.left!=y.left||x.right!=y.right)return true;}
      equal=true;return true;
    };
    const auto same_family=[&](size_t p,bool& equal) noexcept {
      equal=false;
      if(!old||!old->local_mode||!expressions_same||old->ports.size()!=model.ports.size())return true;
      const auto& row=model.ports[p];const auto& previous_port=old->ports[p];
      if(row.expression_root!=old->local_expression_roots[p])return true;
      if(row.parent!=previous_port.parent||row.role!=previous_port.role||row.depth!=previous_port.depth||
         row.members.count!=previous_port.leaves||row.partitions.count!=old->families[p]->parts.size())return true;
      const auto old_members=old->local_port_members[p];
      if(old_members.count!=row.members.count)return true;
      for(uint64_t m=0;m<row.members.count;++m){if(!work.take())return false;
        if(old->local_members[size_t(old_members.first+m)]!=model.members[size_t(row.members.first+m)])return true;}
      for(uint64_t q=0;q<row.partitions.count;++q){
        if(!work.take())return false;
        const auto& part=model.partitions[size_t(row.partitions.first+q)];const auto& before=*old->families[p]->parts[size_t(q)];
        for(unsigned side=0;side<2;++side){
          if(before.owned_members[side].size()!=part.members[side].count||before.sides[side].size()!=part.contexts[side].count)return true;
          for(uint64_t m=0;m<part.members[side].count;++m){if(!work.take())return false;
            if(before.owned_members[side][size_t(m)]!=model.members[size_t(part.members[side].first+m)])return true;}
          for(uint64_t c=0;c<part.contexts[side].count;++c){
            if(!work.take())return false;
            const auto& now=model.contexts[size_t(part.contexts[side].first+c)];const auto& was=*before.sides[side][size_t(c)];
            if(now.first_origin!=was.source||now.origin_preorder!=was.preorder)return true;
            bool matched{};if(!same_nodes(was.nodes,now.nodes,matched))return false;if(!matched)return true;
          }
        }
      }
      equal=true;return true;
    };
    const auto locate_current=[&](local::range members,uint64_t& found) noexcept {
      found=none;
      for(uint64_t id=0;id<carrier.node_count();++id){
        if(!work.take())return false;
        const auto* node=carrier.node(id);if(!node||node->clade.count!=members.count)continue;
        auto cursor=carrier.begin_clade(id);uint64_t rank{};bool equal=true;
        for(uint64_t m=0;m<members.count;++m){if(!work.take())return false;
          if(!carrier.next_clade(cursor,rank)||rank!=model.members[size_t(members.first+m)]){equal=false;break;}}
        if(equal){if(found!=none)return fail(err,errc::invalid_graph,id,"local conditional clade has ambiguous current geometry");found=id;}
      }
      return work.take(0);
    };
    for(size_t p=0;p<model.ports.size();++p){
      const auto& row=model.ports[p];rs_conditional_port_metrics current{};
      if(!work.take()||!v.local_expression_roots.push(row.expression_root,err)||!copies.note(domain_memory,sizeof(uint64_t),err))return false;
      if(row.expression_root!=none)v.hidden_choices=true;
      current.ordinal=p;current.parent=row.parent;current.depth=row.depth;current.leaves=row.members.count;
      current.role=row.role;current.carrier_cut=none;
      // Rebind form coordinates from complete owned members. Local geometry
      // never imports an old form index as current authority.
      if(!locate_current(row.members,current.carrier_cut))return false;
      if(current.carrier_cut==none)return fail(err,errc::unsupported,p,"local conditional port is absent from current carrier");
      current.carrier_preorder=current_preorder[size_t(current.carrier_cut)];
      if(row.role==rs_conditional_port_role::mandatory)++v.cfg.mandatory;else ++v.cfg.optional;
      local::range owned{v.local_members.size(),row.members.count};
      for(uint64_t m=0;m<row.members.count;++m)
        if(!work.take()||!v.local_members.push(model.members[size_t(row.members.first+m)],err)||!copies.note(domain_memory,sizeof(uint64_t),err))return false;
      if(!v.local_port_members.push(owned,err)||!v.local_plan_order.push(row.preorder,err)||!v.ports.push(current,err)||
         !copies.note(domain_memory,sizeof(owned)+sizeof(uint64_t)+sizeof(current),err))return false;
      bool same{};if(!same_family(p,same))return false;
      if(same){
        auto* retained=old->families[p];if(!ogi::confined_ref_count_ops::try_retain(retained->refs))
          return fail(err,errc::resource_limit,p,"local conditional family reference limit reached");
        v.families[p]=retained;++report.update.reused_families;
      }else{
        if(!new_family(v.families[p],domain_memory,row.family_revision?row.family_revision:model.revision,work))return false;
        auto& family=*v.families[p];
        for(uint64_t q=0;q<row.partitions.count;++q){
          const auto& input=model.partitions[size_t(row.partitions.first+q)];partition_record* part{};
          if(!new_partition(family,part,work,copies))return false;
          for(unsigned side=0;side<2;++side){
            part->leaves[side]=input.members[side].count;
            for(uint64_t m=0;m<input.members[side].count;++m)
              if(!work.take()||!part->owned_members[side].push(model.members[size_t(input.members[side].first+m)],err)||
                 !copies.note(domain_memory,sizeof(uint64_t),err))return false;
            for(uint64_t c=0;c<input.contexts[side].count;++c){
              const auto& record=model.contexts[size_t(input.contexts[side].first+c)];context_record incoming{query};
              incoming.source=record.first_origin;incoming.preorder=record.origin_preorder;
              for(uint64_t n=0;n<record.nodes.count;++n)
                if(!work.take()||!incoming.nodes.push(model.nodes[size_t(record.nodes.first+n)],err)||
                   !copies.note(query,sizeof(rs_conditional_annotation),err))return false;
              if(!append_context(family,*part,side,incoming,work,copies,report))return false;
            }
          }
        }
        ++report.update.rebuilt_families;++report.update.changed_ports;
        auto ancestor=uint64_t(p);size_t steps{};
        while(ancestor!=none){if(!work.take()||ancestor>=closure.size()||++steps>closure.size())
            return err.code!=errc::none?false:fail(err,errc::invalid_graph,p,"local conditional ancestor closure is invalid");
          closure[size_t(ancestor)]=1;ancestor=model.ports[size_t(ancestor)].parent;}
      }
    }
    {
      phase_scope binding_phase{work.work,report.update.control_work};
      const auto require_clade=[&](local::range members) noexcept {
        uint64_t found{};
        if(!locate_current(members,found))return false;
        return found!=none||fail(err,errc::invalid_graph,0,"local primary or protected clade is absent from current carrier");
      };
      if(!require_clade(model.primary))return false;
      for(const auto members:model.protected_members)if(!require_clade(members))return false;
      buffer<uint64_t> selected{query,true};
      if(!work.take()||!selected.resize(size_t(carrier.node_count()),err))return false;
      for(auto& port:selected){
        if(!work.take())return false;
        port=none;
        if(!copies.note(query,sizeof(port),err))return false;
      }
      for(size_t p=0;p<v.ports.size();++p){
        if(!work.take())return false;
        const auto cut=v.ports[p].carrier_cut;
        if(cut>=selected.size()||selected[size_t(cut)]!=none)
          return fail(err,errc::invalid_graph,p,"local current selected clade mapping is invalid");
        selected[size_t(cut)]=p;
        if(!copies.note(query,sizeof(uint64_t),err))return false;
      }
      rs_local_expression_identity_detail::binding rich{query,v.expressions,carrier,
        current_tree.postorder.data(),current_tree.postorder.size()};
      if(!bind_current_annotation(v,carrier,selected,carrier.root(),none,
          {model.outside.data(),model.outside.size()},rich,query,work,copies))return false;
      // Partition/context0 is the designated current identity. Later choices
      // retain their represented freedom and only use the ordinary validator.
      for(size_t p=0;p<model.ports.size();++p){
        if(!work.take())return false;
        const auto& identity=model.partitions[size_t(model.ports[p].partitions.first)];
        uint64_t child[2]{};if(!children(carrier,v.ports[p].carrier_cut,child,work))return false;
        for(unsigned side=0;side<2;++side){
          if(!work.take())return false;
          const auto members=identity.members[side];const auto* actual=carrier.node(child[side]);
          if(!actual||actual->clade.count!=members.count)
            return fail(err,errc::invalid_graph,p,"local current identity child members differ from carrier");
          auto cursor=carrier.begin_clade(child[side]);uint64_t rank{};
          for(uint64_t m=0;m<members.count;++m){
            if(!work.take())return false;
            if(!carrier.next_clade(cursor,rank)||rank!=model.members[size_t(members.first+m)])
              return fail(err,errc::invalid_graph,p,"local current identity child order differs from carrier");
          }
          const auto nodes=model.contexts[size_t(identity.contexts[side].first)].nodes;
          if(!bind_current_annotation(v,carrier,selected,child[side],p,
              {model.nodes.data()+size_t(nodes.first),size_t(nodes.count)},rich,query,work,copies))return false;
        }
      }
    }
    bool outside_same=old&&old->local_mode&&expressions_same&&old->ports.size()==model.ports.size()&&old->outside_tree.size()==model.outside.size();
    for(size_t n=0;n<model.outside.size();++n){
      if(!work.take())return false;
      const auto& node=model.outside[n];
      if(node.kind==rs_conditional_annotation_kind::rich_reference){
        const auto words=v.expression_words[size_t(node.value)];
        if(!words.available||words.value>1)v.hidden_choices=true;
      }
      if(outside_same){const auto& before=old->outside_tree[n];outside_same=node.kind==before.kind&&node.value==before.value&&node.left==before.left&&node.right==before.right;}
      if(!v.outside_tree.push(node,err)||!copies.note(domain_memory,sizeof(node),err))return false;
    }
    {phase_scope compile_phase{work.work,report.update.compile_work};
    for(size_t p=model.ports.size();p-- >0;){
      if(old&&old->local_mode&&!closure[p]){
        auto* fragment=old->fragments[p];if(!ogi::confined_ref_count_ops::try_retain(fragment->refs))
          return fail(err,errc::resource_limit,p,"local conditional fragment reference limit reached");
        v.fragments[p]=fragment;++report.update.reused_ports;report.update.compiled_nodes_shared+=fragment->data.grammar.nodes.size();
      }else{
        if(!compile_fragment(v,p,work,copies))return false;
        v.fragments[p]->revision=model.ports[p].compiled_revision;
        ++report.update.rebuilt_ports;report.update.compiled_nodes_new+=v.fragments[p]->data.grammar.nodes.size();
      }
    }
    if(outside_same&&!report.update.changed_ports){
      auto* fragment=old->outside;if(!ogi::confined_ref_count_ops::try_retain(fragment->refs))
        return fail(err,errc::resource_limit,0,"local conditional outside reference limit reached");
      v.outside=fragment;report.update.compiled_nodes_shared+=fragment->data.grammar.nodes.size();
    }else{
      if(!compile_fragment(v,none,work,copies,local::has_whole_envelope(model)))return false;
      report.update.root_rebuilt=true;report.update.compiled_nodes_new+=v.outside->data.grammar.nodes.size();
    }
    return summarize(v,work)&&work.take(0);}
  }();
  {uint64_t classified{};
    if(!checked_add(report.update.selection_work,report.update.compatibility_work,classified)||
       !checked_add(classified,report.update.control_work,classified)||!checked_add(classified,report.update.compile_work,classified)||
       classified>report.update.work){rs_conditional_chart_builder::state::discard(staged);
      return fail(err,errc::overflow,0,"local conditional phase accounting differs");}
    report.update.family_work=report.update.work-classified;}
  if(!built){rs_conditional_chart_builder::state::discard(staged);return false;}
  rs_conditional_chart_metrics after{};if(!describe_metered(*staged->current,after)){rs_conditional_chart_builder::state::discard(staged);return false;}
  report.update.after=after.owner;report.mandatory_ports=after.mandatory_ports;report.optional_ports=after.optional_ports;
  report.after_active_words=after.active_words;report.after_active_words_available=after.active_words_available;
  report.update.completed=report.update.changed=true;report.update.domain_grew=report.update.changed_ports!=0;
  // No new whole source is retained by this path.
  report.update.source_added=false;owner.state_=staged;owner.memory_=&domain_memory;return true;
}
bool rs_conditional_chart_detail::configuration_access::session(const rs_conditional_chart_session& owner,
    configuration& out,rs_chart_session_limits& limits,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional session configuration is unavailable");
  out=owner.state_->current->model->cfg;
  limits=owner.state_->current->limits;
  return true;
}
bool rs_conditional_chart_detail::configuration_access::session_costs(const rs_conditional_chart_session& owner,
    uint64_t& work,uint64_t& copies,uint64_t& shared,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional session costs are unavailable");
  const auto& s=*owner.state_->current;
  work=s.projection_work;
  copies=s.projection_copy_bytes;
  shared=s.shared_domain_bytes;
  return true;
}
bool rs_conditional_chart_detail::configuration_access::restore_ceiling(rs_conditional_chart_builder& owner,
    const rs_part_family_limits& limits,error& err) noexcept {
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional builder configuration is unavailable");
  auto& current=owner.state_->current->cfg.limits;
  if(limits.kernel.work.max_work<current.kernel.work.max_work||limits.kernel.max_classes!=current.kernel.max_classes||
     limits.kernel.tile_classes!=current.kernel.tile_classes||limits.max_sources!=current.max_sources||
     limits.max_options!=current.max_options||limits.max_derivations!=current.max_derivations)
    return fail(err,errc::invalid_graph,0,"conditional prepublication ceiling changes compiled policy");
  current=limits;current.kernel.cancellation={};return true;
}
rs_conditional_chart_builder::state::~state()=default;
void rs_conditional_chart_builder::state::discard(state*& value) noexcept {
  if(!value)return;
  auto* old=ogi::exchange(value,nullptr);
  auto& memory=old->domain;
  old->~state();
  memory.deallocate(old);
}
rs_conditional_chart_session::state::state(memory_budget& p,memory_budget& a,memory_budget& d,memory_budget& q) noexcept
  :primary{p},alternate{a},domain{d},query{q}{}
rs_conditional_chart_session::state::~state(){rs_conditional_chart_detail::release(current);
}
void rs_conditional_chart_session::state::discard(state*& value) noexcept {
  if(!value)return;
  auto* old=ogi::exchange(value,nullptr);
  auto& memory=old->domain;
  old->~state();
  memory.deallocate(old);
}
bool rs_conditional_chart_builder::initialize(const rs_fold& carrier,const rs_fold* const* donors,size_t n,
    const rs_conditional_port_spec* plan,size_t plan_count,rs_chart_band band,memory_budget& domain,memory_budget& query,
    rs_part_family_limits limits,rs_conditional_chart_update_metrics& report,error& err) noexcept {
  using namespace rs_conditional_chart_detail;
  if(state_)return fail(err,errc::invalid_graph,0,"conditional builder initialized twice");
  const memory_budget* roles[]{&domain,&query};
  if(!io_sources(carrier,donors,n,roles,2,err))return false;
  if((plan_count&&!plan)||plan_count>carrier.node_count()||n>limits.max_sources||!band.min_leaves||band.min_leaves>band.max_leaves||!limits.max_sources||limits.max_sources>64||
     !limits.max_options||limits.max_options>64||!limits.max_derivations||limits.max_derivations>100000||!limits.kernel.tile_classes||!limits.kernel.max_classes)
    return fail(err,errc::invalid_graph,0,"conditional builder plan or limits are invalid");
  report={};
  report.update.attempted=true;
  if(limits.kernel.work.max_work<2)return fail(err,errc::resource_limit,0,"conditional builder admission work limit reached");
  report.update.work=report.update.control_work=2;
  void* raw=domain.allocate(sizeof(state),err);
  if(!raw)return false;
  auto* staged=::new(raw) state{domain};
  if(!create(staged->current,carrier,donors,n,plan,plan_count,band,nullptr,domain,query,limits,report,err)){state::discard(staged);
  return false;
  }
  rs_conditional_chart_metrics after{};
  if(!describe(*staged->current,after,err)){state::discard(staged);
  return false;
  }
  report.update.after=after.owner;
  report.mandatory_ports=after.mandatory_ports;
  report.optional_ports=after.optional_ports;
  report.after_active_words=after.active_words;
  report.after_active_words_available=after.active_words_available;
  report.update.completed=report.update.changed=report.update.source_added=true;
  state_=staged;
  memory_=&domain;
  return true;
}
bool rs_conditional_chart_detail::configuration_access::rebase_candidate(rs_conditional_chart_builder& owner,
    const rs_fold& carrier,const rs_fold* const* donors,size_t n,memory_budget& query,rs_context_limits limits,
    rs_conditional_chart_update_metrics& report,uint64_t& marked_ports,error& err,const rs_part_family_limits* policy,
    rebase_plan_policy plan_policy,uint64_t* retired_optional,const rebase_retirement_observer* observer) noexcept {
  using namespace rs_conditional_chart_detail;
  report={};marked_ports=0;
  if(retired_optional)*retired_optional=0;
  if(plan_policy!=rebase_plan_policy::preserve_all&&plan_policy!=rebase_plan_policy::retire_missing_optional)
    return fail(err,errc::invalid_graph,0,"conditional rebase plan policy is invalid");
  if(!owner.state_)return fail(err,errc::invalid_graph,0,"conditional rebase needs a live candidate");
  const auto& old=*owner.state_->current;rs_conditional_chart_metrics before{};
  if(old.local_mode)return fail(err,errc::unsupported,0,"local conditional language requires local-value rebase");
  if(!describe(old,before,err))return false;
  report.update.attempted=true;report.update.before=report.update.after=before.owner;
  report.before_active_words=report.after_active_words=before.active_words;
  report.before_active_words_available=report.after_active_words_available=before.active_words_available;
  report.mandatory_ports=before.mandatory_ports;report.optional_ports=before.optional_ports;
  if(limits.work.max_work>old.cfg.limits.kernel.work.max_work)limits.work=old.cfg.limits.kernel.work;
  if(limits.max_classes>old.cfg.limits.kernel.max_classes)limits.max_classes=old.cfg.limits.kernel.max_classes;
  if(limits.tile_classes>old.cfg.limits.kernel.tile_classes)limits.tile_classes=old.cfg.limits.kernel.tile_classes;
  uint64_t number{};
  if(!checked_add(old.cfg.number,1,number))return fail(err,errc::overflow,0,"conditional rebase version exhausted");
  if(n!=old.cfg.donors+1||n>old.cfg.limits.max_sources||n>64||(policy&&n>policy->max_sources))
    return fail(err,errc::resource_limit,n,"conditional rebase needs the retained roster plus old carrier");
  const memory_budget* roles[]{&old.memory,&query};
  if(!io_sources(carrier,donors,n,roles,2,err))return false;
  buffer<rs_conditional_port_spec> plan{query,true};
  uint64_t mapping{};bool cancelled{};
  const auto mapped=[&]() noexcept {
    if(!plan.reserve(old.ports.size(),err))return false;
    for(const auto& port:old.ports){
      uint64_t cut=none;
      if(!rs_context_detail::remap_clade(*old.ordered[0],port.carrier_cut,carrier,cut,limits,mapping,cancelled,err))return false;
      if(cut==none&&plan_policy==rebase_plan_policy::retire_missing_optional&&
          port.role==rs_conditional_port_role::optional){
        if(retired_optional&&!checked_add(*retired_optional,1,*retired_optional))
          return fail(err,errc::overflow,port.ordinal,"conditional retired optional count overflows");
        if(observer&&observer->retire_optional)
          observer->retire_optional(observer->context,port.ordinal,*old.ordered[0],port.carrier_cut);
        continue;
      }
      if(cut==none||cut==carrier.root())
        return fail(err,errc::unsupported,port.ordinal,"conditional rebase lost a marked plan anchor");
      if(!plan.push({cut,port.role},err))return false;
      query.note_copy(sizeof(rs_conditional_port_spec));++marked_ports;
    }
    return true;
  }();
  report.update.work=report.update.index_work=mapping;report.update.cancelled=cancelled;
  uint64_t mapping_bytes{};
  if(!checked_mul(marked_ports,sizeof(rs_conditional_port_spec),mapping_bytes))
    return fail(err,errc::overflow,0,"conditional rebase plan copy count overflows");
  report.update.copied_bytes=mapping_bytes;
  if(!mapped)return false;
  auto construction=old.cfg.limits;construction.kernel=limits;construction.kernel.work.max_work-=mapping;
  if(policy){
    if(construction.max_sources>policy->max_sources)construction.max_sources=policy->max_sources;
    if(construction.max_options>policy->max_options)construction.max_options=policy->max_options;
    if(construction.max_derivations>policy->max_derivations)construction.max_derivations=policy->max_derivations;
  }
  rs_conditional_chart_builder fresh{};rs_conditional_chart_update_metrics built{};
  const bool prepared=fresh.initialize(carrier,donors,n,plan.data(),plan.size(),old.cfg.band,
    old.memory,query,construction,built,err);
  report=built;report.update.before=before.owner;
  report.before_active_words=before.active_words;report.before_active_words_available=before.active_words_available;
  if(!add(report.update.work,mapping,err)||!add(report.update.index_work,mapping,err)||
     !add(report.update.copied_bytes,mapping_bytes,err))return false;
  if(!prepared){report.update.after=before.owner;report.after_active_words=before.active_words;
    report.after_active_words_available=before.active_words_available;return false;}
  rs_envelope_limits boundary_limits{.work=limits.work,.max_classes=limits.max_classes,
    .tile_classes=limits.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
  rs_envelope_detail::meter boundary{boundary_limits,report.update.work,report.update.cancelled,err};
  if(!boundary.take(0)){
    report.update.completed=report.update.changed=report.update.source_added=false;
    report.update.after=before.owner;report.after_active_words=before.active_words;
    report.after_active_words_available=before.active_words_available;return false;
  }
  fresh.state_->current->cfg.number=number;
  fresh.state_->current->cfg.initial_donors=old.cfg.initial_donors;
  fresh.state_->current->cfg.limits=old.cfg.limits;
  rs_conditional_chart_metrics after{};if(!fresh.inspect(after,err))return false;
  report.update.after=after.owner;report.after_active_words=after.active_words;
  report.after_active_words_available=after.active_words_available;
  exchange(owner,fresh);return true;
}

bool rs_conditional_chart_builder::add(const rs_fold& source,memory_budget& query,rs_context_limits limits,
    rs_conditional_chart_update_metrics& report,error& err) noexcept {
  return rs_conditional_chart_detail::configuration_access::append_candidate(*this,source,query,limits,report,err);
}
bool rs_conditional_chart_detail::configuration_access::append_candidate(rs_conditional_chart_builder& owner,
    const rs_fold& source,memory_budget& query,rs_context_limits limits,
    rs_conditional_chart_update_metrics& report,error& err,const rs_part_family_limits* policy) noexcept {
  auto* state_=owner.state_;
  using namespace rs_conditional_chart_detail;
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  auto& old=*state_->current;
  if(old.local_mode)return fail(err,errc::unsupported,0,"local conditional language requires local-value admission");
  if(!access::fixed(source))return fail(err,errc::unsupported,0,"conditional append needs a fixed contributor");
  if(!limits.tile_classes)return fail(err,errc::invalid_graph,0,"conditional append needs a positive tile");
  if(access::uses(source,&state_->domain)||access::uses(source,&query)||rs_conditional_chart_detail::uses_budget(old,&query))
    return fail(err,errc::invalid_graph,0,"conditional append role aliases retained or incoming source storage");
  report={};
  report.update.attempted=true;
  rs_conditional_chart_metrics before{};
  describe(old,before,err);
  report.update.before=report.update.after=before.owner;
  report.before_active_words=report.after_active_words=before.active_words;
  report.before_active_words_available=report.after_active_words_available=before.active_words_available;
  report.mandatory_ports=before.mandatory_ports;
  report.optional_ports=before.optional_ports;
  version_owner staged{};
  if(!append(staged,old,source,query,limits,report,err,policy)){staged.clear();
  describe(old,before,err);
  report.update.after=before.owner;
  return false;
  }
  if(staged)state_->current=ogi::move(staged);
  rs_conditional_chart_metrics after{};
  describe(*state_->current,after,err);
  report.update.after=after.owner;
  report.after_active_words=after.active_words;
  report.after_active_words_available=after.active_words_available;
  report.update.completed=true;
  return true;
}
bool rs_conditional_chart_builder::bound_prefix(const rs_conditional_chart_choice* choices,size_t n,memory_budget& query,
    rs_context_limits limits,rs_conditional_chart_query_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::query_model(*state_->current,choices,n,nullptr,nullptr,query,limits,report,err);
}
bool rs_conditional_chart_builder::display(const rs_conditional_chart_choice* choices,size_t n,rs_fold& out,const load_options& options,
    memory_budget& query,rs_context_limits limits,rs_conditional_chart_query_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional builder is unavailable");
  return rs_conditional_chart_detail::query_model(*state_->current,choices,n,&out,&options,query,limits,report,err);
}
bool rs_conditional_chart_builder::begin_search(rs_conditional_chart_session& fresh,const load_options& primary,
    memory_budget& alternate,memory_budget& domain,memory_budget& query,rs_chart_session_limits limits,
    rs_conditional_chart_search_metrics& report,error& err) const noexcept {
  return rs_conditional_chart_detail::configuration_access::begin_search(*this,fresh,primary,alternate,domain,query,limits,report,err,false);
}
bool rs_conditional_chart_detail::configuration_access::begin_search(const rs_conditional_chart_builder& owner,
    rs_conditional_chart_session& fresh,const load_options& primary,memory_budget& alternate,memory_budget& domain,
    memory_budget& query,rs_chart_session_limits limits,rs_conditional_chart_search_metrics& report,error& err,bool owned_serial) noexcept {
  using namespace rs_conditional_chart_detail;
  const auto* state_=owner.state_;
  if(!state_||fresh.state_)return fail(err,errc::invalid_graph,0,"conditional search needs a live builder and fresh controller");
  if(owned_serial&&!state_->current->local_mode)
    return fail(err,errc::unsupported,0,"sufficient conditional pruning requires a synchronous local query");
  const memory_budget* values[]{primary.memory,&alternate,&domain,&query};
  if(!roles(*state_->current,values,4,err))return false;
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"conditional search keeps ordinary reference UA");
  if(!effective_search_limits(*state_->current,limits.family,err))return false;
  report={};
  report.attempted=true;
  void* raw=domain.allocate(sizeof(rs_conditional_chart_session::state),err);
  if(!raw)return false;
  auto* staged=::new(raw) rs_conditional_chart_session::state{*primary.memory,alternate,domain,query};
  if(!prepare_search(staged->current,*state_->current,primary,alternate,domain,query,limits,report,err,limits.family.kernel.cancellation,owned_serial)){
    rs_conditional_chart_session::state::discard(staged);
    return false;
    }
  report.completed=true;
  fresh.state_=staged;
  fresh.memory_=&domain;
  return true;
}
bool rs_conditional_chart_session::advance(uint64_t quota,rs_conditional_chart_session_metrics& out,error& err,ogi::stop_token token) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional session is unavailable");
  const bool ok=rs_conditional_chart_detail::advance(*state_->current,quota,err,token,nullptr);
  out=state_->current->progress;
  return ok;
}
bool rs_conditional_chart_session::advance_parallel(uint64_t quota,sampling_executor& executor,rs_chart_execution_limits limits,
    rs_conditional_chart_session_metrics& out,rs_chart_execution_metrics& runtime,error& err,ogi::stop_token token) noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional session is unavailable");
  if(state_->current->owned_serial)return fail(err,errc::unsupported,0,"compact owned query cannot switch to parallel execution");
  if(!limits.max_lanes||limits.max_lanes>64||!limits.max_scratch_bytes)
    return fail(err,errc::invalid_graph,0,"conditional parallel execution limits are invalid");
  runtime={};
  runtime.attempted=true;
  runtime.workers_requested=limits.max_lanes;
  const auto start=clock_ns();
  bool ok{};
  {rs_chart_execution_detail::context execution{executor,limits,runtime,state_->query};
    ok=rs_conditional_chart_detail::advance(*state_->current,quota,err,token,&execution);
    execution.retire();
    }
  runtime.completed=ok;
  runtime.total_ns=clock_ns()-start;
  out=state_->current->progress;
  return ok;
}
bool rs_conditional_chart_session::inspect_assignment(rs_conditional_assignment_set set,uint64_t p,
    rs_conditional_chart_assignment& out,error& err) const noexcept {
  using namespace rs_conditional_chart_detail;
  if(!state_||p>=state_->current->model->ports.size())return fail(err,errc::invalid_graph,p,"conditional assignment is unavailable");
  const auto& s=*state_->current;
  if(s.progress.phase==rs_chart_session_phase::finished)
    return fail(err,errc::invalid_graph,0,"conditional finished session has no assignment view");
  const rs_conditional_chart_choice* choices{};
  size_t n{};
  if(set==rs_conditional_assignment_set::last_prefix){choices=s.last.data();
  n=s.last.size();
  }
  else if(set==rs_conditional_assignment_set::incumbent){choices=s.incumbent.data();
  n=s.incumbent.size();
  }
  else if(set!=rs_conditional_assignment_set::cursor)return fail(err,errc::invalid_graph,0,"conditional assignment set is invalid");
  rs_conditional_chart_assignment result{};
  result.choice.port=p;
  const auto selected=[&](uint64_t port,rs_conditional_chart_choice& c) noexcept {
    if(set==rs_conditional_assignment_set::cursor){if(s.progress.phase!=rs_chart_session_phase::paused&&s.progress.phase!=rs_chart_session_phase::stopped)return false;
      for(const auto& f:s.frames)if(f.port==port&&f.chosen!=none){error ignored{};
      return local_choice(*s.model,port,f.chosen,c,ignored);
      }return false;
      }
    for(size_t i=0;i<n;++i)if(choices[i].port==port){c=choices[i];
    return true;
    }return false;
  };
  rs_conditional_chart_choice current{};
  if(selected(p,current)){result.state=rs_conditional_assignment_state::fixed;
  result.choice=current;
  }
  else{
    auto parent=s.model->ports[size_t(p)].parent;
    uint64_t child=p;
    while(parent!=none){rs_conditional_chart_choice c{};
    if(!selected(parent,c))break;
      const auto& row=*s.model->families[size_t(parent)]->parts[size_t(c.partition)];
      bool referenced{};
      const context_record* contexts[]{row.sides[0][size_t(c.left)],row.sides[1][size_t(c.right)]};
      for(const auto* context:contexts)for(const auto& node:context->nodes)if(node.kind==rs_conditional_annotation_kind::selected_reference&&node.value==child)referenced=true;
      if(!referenced){result.state=rs_conditional_assignment_state::inactive;
      break;
      }child=parent;
      parent=s.model->ports[size_t(parent)].parent;
    }
  }
  out=result;
  return true;
}
bool rs_conditional_chart_session::finish(rs_fold& out,rs_conditional_chart_session_metrics& report,error& err,ogi::stop_token token) noexcept {
  using namespace rs_conditional_chart_detail;
  if(!state_||!access::empty(out))return fail(err,errc::invalid_graph,0,"conditional finish needs a live session and empty destination");
  auto& s=*state_->current;
  auto& p=s.progress;
  if(p.phase==rs_chart_session_phase::finished)return fail(err,errc::invalid_graph,0,"conditional session already finished");
  if(p.phase==rs_chart_session_phase::paused&&token.stop_requested()){p.search.cancelled=true;
  error problem{};
  fail(problem,errc::resource_limit,0,"conditional finish cancelled");
  stop(s,problem);
  }
  if(!p.search.witness_verified)return fail(err,errc::invalid_graph,0,"conditional session has no verified incumbent");
  if(!out.share_from(s.witness,err))return false;
  if(p.phase==rs_chart_session_phase::paused){p.search.status=rs_status::incomplete;
  p.search.outcome=rs_scaffold_outcome::retained_incomplete;
  p.search.completed=p.search.optimal=false;
  }
  p.phase=rs_chart_session_phase::finished;
  p.next_port=none;
  p.next_rank_available=false;
  report=p;
  return true;
}
bool rs_conditional_chart_builder::state::io_view(const state& owner,rs_conditional_chart_detail::builder_view& out,error& err) noexcept {
  if(!owner.current)return fail(err,errc::invalid_graph,0,"conditional builder view is unavailable");
  const auto& v=*owner.current;
  out={&v,v.cfg,v.ordered.data(),v.aliases.data(),v.ordered.size(),v.local_mode?&v.expressions:nullptr};
  return true;
}
bool rs_conditional_chart_session::state::io_view(const state& owner,rs_conditional_chart_detail::session_view& out,error& err) noexcept {
  if(!owner.current)return fail(err,errc::invalid_graph,0,"conditional session view is unavailable");
  const auto& s=*owner.current;
  const auto& v=*s.model;
  if(!s.witness.usable()&&rs_chart_builder_detail::version::has_backing(s.witness))
    return fail(err,errc::unsupported,0,"conditional session has an unavailable partial witness owner");
  out.builder={&v,v.cfg,v.ordered.data(),v.aliases.data(),v.ordered.size(),v.local_mode?&v.expressions:nullptr};
  out.witness=s.witness.usable()?&s.witness:nullptr;
  out.output=s.output;
  out.limits=s.limits;
  out.primary_limit=owner.primary.limit();
  out.alternate_limit=owner.alternate.limit();
  out.domain_limit=owner.domain.limit();
  out.query_limit=owner.query.limit();
  out.progress=s.progress;
  out.frames=s.frames.data();
  out.frame_count=s.frames.size();
  out.last=s.last.data();
  out.last_count=s.last.size();
  out.incumbent=s.incumbent.data();
  out.incumbent_count=s.incumbent.size();
  return true;
}
bool rs_conditional_chart_detail::configuration_access::view(const rs_conditional_chart_session& owner,
    session_view& out,error& err) noexcept {
  return owner.state_?rs_conditional_chart_session::state::io_view(*owner.state_,out,err):
    fail(err,errc::invalid_graph,0,"conditional session view is unavailable");
}
bool rs_conditional_chart_builder::state::restore_lineage(state& owner,const rs_conditional_chart_detail::saved_lineage& saved,error& err) noexcept {
  return rs_conditional_chart_detail::restore_lineage(*owner.current,saved,err);
}
bool rs_conditional_chart_session::state::restore_lineage(state& owner,const rs_conditional_chart_detail::saved_lineage& saved,error& err) noexcept {
  if(!rs_conditional_chart_detail::restore_lineage(*owner.current->model,saved,err))return false;
  owner.current->progress.version=saved.number;
  return true;
}
bool rs_conditional_chart_builder::state::prepare_restore(const rs_fold& carrier,const rs_fold* const* donors,size_t n,
    const rs_conditional_port_spec* plan,size_t count,rs_chart_band band,const uint64_t* aliases,
    const rs_conditional_chart_detail::saved_plan& saved,const rs_conditional_chart_detail::configuration& cfg,
    memory_budget& domain,memory_budget& query,rs_chart_persistence_limits limits,state*& out,
    rs_conditional_chart_persistence_metrics& report,error& err) noexcept {
  using namespace rs_conditional_chart_detail;
  if(report.work>limits.work.max_work||cfg.domain_limit!=domain.limit()||cfg.donors!=n)
    return fail(err,errc::invalid_graph,0,"conditional restored configuration does not match caller budgets or sources");
  auto build=cfg.limits;
  build.kernel.work.max_work=limits.work.max_work-report.work;
  build.kernel.cancellation=limits.cancellation;
  void* raw=domain.allocate(sizeof(state),err);
  if(!raw)return false;
  auto* staged=::new(raw) state{domain};
  rs_conditional_chart_update_metrics r{};
  const bool ok=create(staged->current,carrier,donors,n,plan,count,band,aliases,domain,query,build,r,err,&saved);
  report.cancelled=report.cancelled||r.update.cancelled;
  if(!persistence_absorb(report,r.update.work,report.rebuild_work,limits,err)||!ok){discard(staged);
  return false;
  }
  staged->current->cfg.limits=cfg.limits;
  staged->current->cfg.limits.kernel.cancellation={};
  out=staged;
  return true;
}
bool rs_conditional_chart_session::state::prepare_restore(const rs_fold& carrier,const rs_fold* const* donors,size_t n,
    const rs_conditional_port_spec* plan,size_t count,rs_chart_band band,const uint64_t* aliases,
    const rs_conditional_chart_detail::saved_plan& saved,const rs_conditional_chart_detail::configuration& cfg,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,
    rs_chart_session_limits search_limits,rs_chart_persistence_limits limits,state*& out,
    rs_conditional_chart_persistence_metrics& report,error& err) noexcept {
  using namespace rs_conditional_chart_detail;
  const auto& future=search_limits.family;
  if(future.kernel.work.max_work>cfg.limits.kernel.work.max_work||future.kernel.max_classes>cfg.limits.kernel.max_classes||
     future.kernel.tile_classes>cfg.limits.kernel.tile_classes||future.max_sources>cfg.limits.max_sources||
     future.max_options>cfg.limits.max_options||future.max_derivations>cfg.limits.max_derivations)
    return fail(err,errc::invalid_graph,0,"conditional saved search caps exceed construction ceilings");
  if(report.work>limits.work.max_work||cfg.donors!=n)return fail(err,errc::invalid_graph,0,"conditional restored source configuration differs");
  auto build=cfg.limits;
  build.kernel.work.max_work=limits.work.max_work-report.work;
  build.kernel.cancellation=limits.cancellation;
  version_owner model{};
  rs_conditional_chart_update_metrics update{};
  const bool built=create(model,carrier,donors,n,plan,count,band,aliases,domain,query,build,update,err,&saved);
  report.cancelled=report.cancelled||update.update.cancelled;
  if(!persistence_absorb(report,update.update.work,report.rebuild_work,limits,err)||!built){model.clear();
  return false;
  }
  model->cfg.limits=cfg.limits;
  model->cfg.limits.kernel.cancellation={};
  model->cfg.domain_limit=cfg.domain_limit;
  if(!compatible_search_limits(*model,search_limits.family,err)){
    if(err.code==errc::resource_limit)err.code=errc::invalid_graph;
    model.clear();return false;
  }
  void* raw=domain.allocate(sizeof(state),err);
  if(!raw){model.clear();
  return false;
  }auto* staged=::new(raw) state{*primary.memory,alternate,domain,query};
  auto preparation=search_limits;
  preparation.family.kernel.work.max_work=limits.work.max_work-report.work;
  preparation.family.kernel.cancellation=limits.cancellation;
  rs_conditional_chart_search_metrics initialized{};
  const bool ready=prepare_search(staged->current,*model,primary,alternate,domain,query,preparation,initialized,err,limits.cancellation);
  model.clear();
  report.cancelled=report.cancelled||initialized.session.search.cancelled;
  if(!persistence_absorb(report,initialized.session.work,report.rebuild_work,limits,err)||!ready){discard(staged);
  return false;
  }
  staged->current->limits=search_limits;
  staged->current->limits.family.kernel.cancellation={};
  out=staged;
  return true;
}
bool rs_conditional_chart_session::state::restore_history(state& owner,const rs_conditional_chart_detail::saved_search& saved,
    rs_chart_persistence_limits limits,rs_conditional_chart_persistence_metrics& report,error& err) noexcept {
  using namespace rs_conditional_chart_detail;
  auto& s=*owner.current;
  const auto& v=*s.model;
  const auto& p=saved.progress;
  const auto& r=p.search;
  if(report.work>limits.work.max_work||p.phase!=rs_chart_session_phase::paused||p.version!=v.cfg.number||
     p.active_words_available!=v.total.available||p.active_words!=v.total.value||!saved.frames||!saved.frame_count||saved.frame_count>v.ports.size()||
     (saved.last_count&&!saved.last)||(saved.incumbent_count&&!saved.incumbent)||saved.last_count>v.ports.size()||saved.incumbent_count>v.ports.size()||
     r.status!=rs_status::incomplete||r.outcome!=rs_scaffold_outcome::retained_incomplete||r.stop!=rs_chart_optimize_stop::none||r.stop_error.code!=errc::none||
     !r.witness_verified||r.completed||r.optimal||r.cancelled||!r.lower_bound_available||r.lower_bound>=r.upper_bound||
     r.verification.status!=rs_status::complete||!r.verification.prepared||!r.verification.completed||
     r.max_prefixes!=s.limits.max_prefixes||r.max_extra_witnesses!=s.limits.max_extra_witnesses||p.work>s.limits.family.kernel.work.max_work||
     r.prefix_transactions>=r.max_prefixes||r.prefix_transactions!=p.prefixes_completed||r.dp_attempts!=r.bounds_completed||r.bounds_completed!=p.prefixes_completed||
     r.witness_attempts>r.max_extra_witnesses||r.witness_attempts!=r.emission_attempts||r.emission_attempts!=r.emissions_completed||
     r.emissions_completed!=r.whole_score_attempts||r.whole_score_attempts!=r.whole_scores_completed||r.improvements>r.whole_scores_completed||
     r.seed_emission_attempts!=1||r.seed_emissions_completed!=1||r.seed_score_attempts!=1||r.seed_scores_completed!=1||
     r.improved!=(r.improvements!=0)||r.returned_identity!=(r.improvements==0)||p.retained_budget!=1+(r.improvements&1)||
     !s.progress.search.lower_bound_available||r.lower_bound!=s.progress.search.lower_bound||r.upper_bound>s.progress.search.upper_bound||
     r.source_copy_bytes<r.extra_copy_bytes||r.verification.score!=r.upper_bound||r.verification.ua_score>r.verification.score||p.last_prefix.present!=(p.prefixes_completed!=0)||
     p.last_prefix.depth!=saved.last_count||(!p.last_prefix.present&&saved.last_count))
    return fail(err,errc::invalid_graph,0,"conditional saved paused history is inconsistent");
  uint64_t initial{},search_work{},full{};
  const uint64_t initial_phases[]{p.initial.compatibility_work,p.initial.plan_work,p.initial.projection_work,p.initial.seed_work,p.initial.root_bound_work,p.initial.control_work};
  for(const auto x:initial_phases)if(!checked_add(initial,x,initial))return fail(err,errc::overflow,0,"conditional saved initial work overflows");
  search_work=initial;
  const uint64_t phases[]{r.setup_work,r.control_work,r.restore_work,r.bound_work,r.witness_work};
  for(const auto x:phases)if(!checked_add(search_work,x,search_work))return fail(err,errc::overflow,0,"conditional saved search work overflows");
  if(initial!=p.initial.work||search_work!=r.work||!checked_add(p.admission_work,search_work,full)||full!=p.work||
     r.pruned_prefixes>p.prefixes_completed||r.exact_leaves_completed>p.prefixes_completed-r.pruned_prefixes||r.max_prefix_depth>v.ports.size()||
     r.identity_skipped>r.exact_leaves_completed||r.improvements>r.provisional_gains||r.provisional_gains>r.exact_leaves_completed||
     r.trace_capacity_bytes||r.trace_charge_bytes||r.trace_copy_bytes||r.prefix_trace_rows)
    return fail(err,errc::invalid_graph,0,"conditional saved work or counter equations differ");
  rs_envelope_limits cap{.work={limits.work.max_work-report.work},.max_classes=s.limits.family.kernel.max_classes,
    .tile_classes=s.limits.family.kernel.tile_classes,.cancellation=limits.cancellation,.retain_rows=false};
  uint64_t work_count{};
  bool cancelled{};
  meter work{cap,work_count,cancelled,err};
  const bool ok=[&]() noexcept {
    prefix_state incumbent_state{s.query};
    if(!prefix(v,saved.incumbent,saved.incumbent_count,incumbent_state,work)||!incumbent_state.complete)
      return fail(err,errc::invalid_graph,0,"conditional saved incumbent is not a complete active word");
    bool identity_word=true;
    for(size_t i=0;i<saved.incumbent_count;++i){if(!work.take())return false;
    const auto& c=saved.incumbent[i];
    identity_word=identity_word&&!c.partition&&!c.left&&!c.right;
    }
    if(identity_word!=r.returned_identity||incumbent_state.first.available!=r.selected_derivation_available||incumbent_state.first.value!=r.selected_derivation)
      return fail(err,errc::invalid_graph,0,"conditional saved incumbent identity or rank differs");
    if(p.last_prefix.present){prefix_state last{s.query};
    if(!prefix(v,saved.last,saved.last_count,last,work))return false;
      if(last.first.available!=p.last_prefix.first_available||last.first.value!=p.last_prefix.first||last.words.available!=p.last_prefix.words_available||
         last.words.value!=p.last_prefix.words||p.last_prefix.lower_bound<r.lower_bound)
        return fail(err,errc::invalid_graph,0,"conditional saved last prefix interval differs");
        }
    s.choices.clear();
    bool identity_prefix=true;
    for(size_t i=0;i<saved.frame_count;++i){if(!work.take())return false;
    const auto& f=saved.frames[i];
    prefix_state before{s.query};
      if(!prefix(v,s.choices.data(),s.choices.size(),before,work)||before.complete||f.port!=before.next||f.port>=v.ports.size())
        return fail(err,errc::invalid_graph,i,"conditional saved cursor activation differs");
      const auto local_limit=v.ports[size_t(f.port)].local_selectors;
      const bool pending=i+1==saved.frame_count;
      if((pending&&(f.chosen!=none||f.next>=local_limit))||(!pending&&(f.chosen==none||f.chosen>=local_limit||f.next!=f.chosen+1))||(!f.rank_available&&f.rank))
        return fail(err,errc::invalid_graph,i,"conditional saved cursor local selector differs");
      if(f.rank_available!=before.first.available||f.rank!=before.first.value||f.identity!=identity_prefix)
        return fail(err,errc::invalid_graph,i,"conditional saved cursor ancestor rank differs");
      const auto local=pending?f.next:f.chosen;
      rs_conditional_chart_choice c{};
      if(!local_choice(v,f.port,local,c,err)||!s.choices.push(c,err))return false;
      s.query.note_copy(sizeof(c));
      identity_prefix=identity_prefix&&!local;
      prefix_state selected{s.query};
      if(!prefix(v,s.choices.data(),s.choices.size(),selected,work))return false;
    }
    // Source/observation pins are already retained by this private version.
    // Retire the preparation seed before using its role for the saved point.
    {rs_fold retired;
    access::swap(s.witness,retired);
    }
    if(!condition(v,s.projected,saved.incumbent,saved.incumbent_count,work))return false;
    rs_fold candidate;
    rs_joint_metrics emitted{};
    rs_score_metrics verified{};
    if(!emit(v,s.projected,candidate,s.options(p.retained_budget),s.query,work,emitted,verified))return false;
    if(verified.score!=r.upper_bound||verified.ua_score!=r.verification.ua_score)
      return fail(err,errc::invalid_graph,0,"conditional saved incumbent failed fresh whole verification");
    if(!work.take(0))return false;
    s.frames.clear();
    for(size_t i=0;i<saved.frame_count;++i){if(!work.take()||!s.frames.push(saved.frames[i],err))return false;
    s.query.note_copy(sizeof(frame));
    }
    s.last.clear();
    for(size_t i=0;i<saved.last_count;++i){if(!work.take()||!s.last.push(saved.last[i],err))return false;
    s.query.note_copy(sizeof(rs_conditional_chart_choice));
    }
    s.incumbent.clear();
    for(size_t i=0;i<saved.incumbent_count;++i){if(!work.take()||!s.incumbent.push(saved.incumbent[i],err))return false;
    s.query.note_copy(sizeof(rs_conditional_chart_choice));
    }
    access::swap(s.witness,candidate);
    s.progress=p;
    if(!cursor_rank(s,work)||!work.take(0))return false;
    s.past_copies=r.source_copy_bytes;
    s.initial_copies=r.source_copy_bytes-r.extra_copy_bytes;
    s.query_copies=s.query.tracked_copy_bytes();
    s.primary_copies=s.primary.tracked_copy_bytes();
    s.alternate_copies=s.alternate.tracked_copy_bytes();
    return refresh(s,err);
  }();
  report.cancelled=report.cancelled||cancelled;
  return persistence_absorb(report,work_count,report.verification_work,limits,err)&&ok;
}
} // namespace ogi_phylo
