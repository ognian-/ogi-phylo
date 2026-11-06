#include "rs_scaffold_internal.hpp"
#include "rs_fold_internal.hpp"
#include "rs_envelope_internal.hpp"
#include "rs_materialize_internal.hpp"
#include "rs_chart_session_internal.hpp"
#include "rs_chart_execution_internal.hpp"
#include "rs_chart_compile_internal.hpp"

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
bool compile_port(const domain& bound,source_maps& maps,buffer<rs_chart_hierarchy_metrics>& hierarchy,
    chart_query& data,uint64_t p,uint64_t& out,meter& work,rs_chart_metrics& report) noexcept {
  auto& grammar=data.grammar;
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
  if(!grammar.nodes.push(node,work.err)||!grammar.order.push(out,work.err)||
     !copied(grammar.memory,sizeof(node)+sizeof(uint64_t),report.bounds,work.err))return false;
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
    if(node.logical_leaf!=none){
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
bool validate_fragment(const fragment_owner& owner,uint64_t ports,bool outside,meter& work) noexcept {
  const auto& data=owner.data;const auto& grammar=data.grammar;
  if(data.root>=grammar.nodes.size()||grammar.order.size()!=grammar.nodes.size())
    return fail(work.err,errc::invalid_graph,0,"retained chart fragment root/order is invalid");
  buffer<uint8_t> reached{owner.memory,true};if(!reached.resize(grammar.nodes.size(),work.err))return false;
  reached[size_t(data.root)]=1;uint64_t roots{};
  for(size_t id=grammar.nodes.size();id-- >0;){
    if(!work.take())return false;
    const auto& node=grammar.nodes[id];roots+=uint64_t(node.output_root);
    if(node.logical_leaf!=none){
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
  auto* old=value;value=nullptr;if(--old->refs)return;
  auto& memory=old->memory;old->~source_owner();memory.deallocate(old);
}
void drop_family(family_owner*& value) noexcept {
  if(!value)return;
  auto* old=value;value=nullptr;if(--old->refs)return;
  auto& memory=old->memory;old->~family_owner();memory.deallocate(old);
}
void drop_fragment(fragment_owner*& value) noexcept {
  if(!value)return;
  auto* old=value;value=nullptr;if(--old->refs)return;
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
        if(!owner->dependencies.push(dependency,work.err))return false;
        ++dependency->refs;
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
void retain(version* value) noexcept {if(value)++value->refs;}
void release(version*& value) noexcept {
  if(!value)return;
  auto* old=value;value=nullptr;if(--old->refs)return;
  auto& memory=old->memory;old->~version();memory.deallocate(old);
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
bool create(version*& out,const rs_fold& carrier,const rs_fold* const* donors,size_t count,const uint64_t* supplied_aliases,
    rs_chart_band band,memory_budget& memory,memory_budget& query,rs_part_family_limits limits,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  rs_envelope_limits allowance{.work=limits.kernel.work,.max_classes=limits.kernel.max_classes,
    .tile_classes=limits.kernel.tile_classes,.cancellation=limits.kernel.cancellation,.retain_rows=false};
  meter work{allowance,report.work,report.cancelled,err};copy_scope copies{memory,query,report};
  version* staged{};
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
      staged=::new(allocation) version{memory};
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
        if(representative<i){owner=staged->pins[size_t(representative)];++owner->refs;}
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
  if(!ready){release(staged);return false;}
  out=staged;return true;
}
bool append(version*& out,const version& previous,const rs_fold& incoming,memory_budget& query,rs_context_limits requested,
    rs_chart_builder_update_metrics& report,error& err) noexcept {
  auto limits=requested;
  if(limits.work.max_work>previous.cfg.limits.kernel.work.max_work)limits.work=previous.cfg.limits.kernel.work;
  if(limits.max_classes>previous.cfg.limits.kernel.max_classes)limits.max_classes=previous.cfg.limits.kernel.max_classes;
  if(limits.tile_classes>previous.cfg.limits.kernel.tile_classes)limits.tile_classes=previous.cfg.limits.kernel.tile_classes;
  rs_envelope_limits allowance{.work=limits.work,.max_classes=limits.max_classes,.tile_classes=limits.tile_classes,
    .cancellation=limits.cancellation,.retain_rows=false};
  meter work{allowance,report.work,report.cancelled,err};copy_scope copies{previous.memory,query,report};
  source_owner* added{};version* staged{};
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
      staged=::new(allocation) version{previous.memory};staged->cfg=previous.cfg;
      staged->cfg.number=next;++staged->cfg.donors;
      if(!staged->pins.reserve(previous.pins.size()+1,err)||!staged->ordered.reserve(previous.ordered.size()+1,err)||
         !staged->aliases.resize(previous.aliases.size()+1,err)||!staged->cuts.resize(previous.cuts.size(),err)||
         !staged->hierarchy.resize(previous.hierarchy.size(),err)||!staged->postorder.resize(previous.postorder.size(),err)||
         !staged->families.resize(previous.families.size(),err)||!staged->fragments.resize(previous.fragments.size(),err))return false;
      for(size_t i=0;i<previous.pins.size();++i){
        if(!work.take())return false;
        auto* owner=previous.pins[i];
        if(!staged->pins.push(owner,err))return false;
        ++owner->refs;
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
        if(!dirty[p]){staged->families[p]=previous.families[p];++staged->families[p]->refs;++report.reused_families;
          if(!copies.note(previous.memory,sizeof(family_owner*),err))return false;}
        if(!closure[p]){staged->fragments[p]=previous.fragments[p];++staged->fragments[p]->refs;++report.reused_ports;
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
      }else{staged->outside=previous.outside;++staged->outside->refs;
        if(!copies.note(previous.memory,sizeof(fragment_owner*),err))return false;}
      if(!staged->summarize(work))return false;
      report.compiled_nodes_shared=staged->shape[0]-report.compiled_nodes_new;
    }
    {phase_scope phase{report.work,report.control_work};if(!work.take())return false;}
    report.source_added=report.changed=true;report.domain_grew=report.changed_ports!=0;return true;
  }();
  drop_source(added);
  if(!ready){release(staged);return false;}
  out=staged;return true;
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
      rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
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
    destination.storage_=seed.storage_;seed.storage_=nullptr;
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
      auto* retired=destination.storage_;destination.storage_=selected.storage_;selected.storage_=nullptr;rs_fold::release_backing(retired);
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
          rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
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
          rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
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
            rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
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
          rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;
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
          auto* retired=destination.storage_;destination.storage_=candidate.storage_;candidate.storage_=nullptr;rs_fold::release_backing(retired);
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
      if(result.witness_verified){rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;}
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
      if(report.witness_verified){rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;}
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
      if(report.witness_verified){rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;}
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
      if(report.witness_verified){rs_fold::release_backing(destination.storage_);destination.storage_=nullptr;}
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
} // namespace ogi_phylo
