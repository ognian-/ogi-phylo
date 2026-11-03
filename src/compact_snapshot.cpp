#include <ogi_phylo/compact_snapshot.hpp>
#include <ogi/ranges.hpp>

namespace ogi_phylo {
namespace {
struct timer {
  uint64_t& value; uint64_t start{clock_ns()};
  ~timer() { const auto n=clock_ns()-start;value=n>__UINT64_MAX__-value?__UINT64_MAX__:value+n; }
};
bool sum(uint64_t& value,uint64_t n,error& err) noexcept {
  return checked_add(value,n,value)||fail(err,errc::overflow,0,"compact snapshot plan overflow");
}
int32_t reference(const graph& g,int32_t position) noexcept {
  switch(g.strings[g.reference_sequence.offset+uint64_t(position-1)]) {
    case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return 0;
  }
}
bool plan_text(const graph& g,text_ref text,uint64_t& count,error& err) noexcept {
  if(text.offset>g.strings.size()||text.size>g.strings.size()-text.offset)
    return fail(err,errc::invalid_graph,text.offset,"compact snapshot source text is invalid");
  return sum(count,text.size,err);
}
bool copy_text(const graph& source,text_ref text,graph& output,uint64_t& at,text_ref& result,error& err) noexcept {
  if(at>output.strings.size()||text.size>output.strings.size()-at)
    return fail(err,errc::invalid_graph,at,"compact snapshot text emission differs from plan");
  result={text.size?at:0,text.size};
  if(text.size){
    const auto input=ogi::range{source.strings.iter_at(text.offset),
      source.strings.iter_at(text.offset+text.size)};
    ogi::copy(input,output.strings.iter_at(at));
    at+=text.size;
  }
  return true;
}
template<class Emit>
bool differences(const working_tree& tree,const spr_edge& link,genome_work& work,Emit emit,error& err) noexcept {
  const auto& source=*tree.source();
  if(link.parent>=tree.node_slots()||link.child>=tree.node_slots()||
     !tree.node_at(link.parent).active||!tree.node_at(link.child).active)
    return fail(err,errc::invalid_graph,link.child,"compact snapshot edge has an inactive endpoint");
  genome_difference_cursor cursor{};
  if(!source.genome_storage.begin_difference(tree.node_at(link.parent).genome,tree.node_at(link.child).genome,cursor,err))return false;
  genome_difference entry{};
  while(source.genome_storage.next_difference(cursor,entry,&work)) {
    if(entry.position<=0||uint64_t(entry.position)>source.reference_sequence.size)
      return fail(err,errc::invalid_graph,link.child,"compact snapshot genome exceeds reference");
    const auto ref=reference(source,entry.position);
    const auto parent=entry.left_present?entry.left_base:ref,child=entry.right_present?entry.right_base:ref;
    if(parent<0||parent>3||child<0||child>3)
      return fail(err,errc::invalid_graph,link.child,"compact snapshot requires concrete genomes");
    if(parent!=child&&!emit(entry.position,parent,child,ref))return false;
  }
  return true;
}
}

bool snapshot_working_tree_compact(const working_tree& tree,graph& output,const load_options& requested,
                                   compact_snapshot_metrics& metrics,error& err) noexcept {
  metrics={};timer total{metrics.total_ns};
  const auto* source=tree.source();
  if(!tree.usable()||!source||!source->finalized||!source->memory||!requested.memory||
     requested.memory==source->memory||&output==source||output.memory||output.finalized||
     output.nodes.size()||output.edges.size()||
     (requested.storage!=storage_backend::chain&&requested.storage!=storage_backend::cdra)||
     (requested.genomes!=genome_mode::copied&&requested.genomes!=genome_mode::shared)||
     !requested.workers||requested.workers>256)
    return fail(err,errc::invalid_graph,0,"compact snapshot needs a usable input and fresh independently budgeted output");
  if(tree.live_node_count()>requested.max_nodes||tree.live_edge_count()>requested.max_edges)
    return fail(err,errc::resource_limit,0,"compact snapshot exceeds explicit graph limits");
  if(tree.node_slots()>__SIZE_MAX__||tree.node_slots()>uint64_t(__INT64_MAX__)||
     tree.edge_slots()>uint64_t(__INT64_MAX__))
    return fail(err,errc::overflow,0,"compact snapshot stable ID range overflow");
  auto options=requested;options.root_boundary=tree.boundary();
  buffer<uint64_t> remap{*options.memory,true};
  graph_plan plan{.nodes=tree.live_node_count(),.edges=tree.live_edge_count()};
  {
    timer planned{metrics.plan_ns};
    const bool prepared=remap.resize(size_t(tree.node_slots()),err);
    if(!checked_mul(remap.capacity(),sizeof(uint64_t),metrics.remap_bytes))
      return fail(err,errc::overflow,0,"compact snapshot remap payload overflow");
    if(!prepared)return false;
    if(!plan_text(*source,source->reference_id,plan.strings,err)||
       !plan_text(*source,source->reference_sequence,plan.strings,err))return false;
    uint64_t nodes{};
    for(uint64_t id=0;id<tree.node_slots();++id) {
      const auto& n=tree.node_at(id);if(!n.active)continue;
      remap[size_t(id)]=nodes++;
      if(n.source_node==spr_no_id)continue;
      if(n.source_node>=source->nodes.size())return fail(err,errc::invalid_graph,id,"compact snapshot source node is invalid");
      const auto& old=source->nodes[n.source_node];
      if(old.samples_begin>source->samples.size()||old.sample_count>source->samples.size()-old.samples_begin||
         old.annotations_begin>source->annotations.size()||old.annotation_count>source->annotations.size()-old.annotations_begin)
        return fail(err,errc::invalid_graph,id,"compact snapshot source payload range is invalid");
      if(!plan_text(*source,old.label,plan.strings,err)||!plan_text(*source,old.compat_sample,plan.strings,err)||
         !sum(plan.samples,old.sample_count,err)||!sum(plan.annotations,old.annotation_count,err))return false;
      for(uint64_t k=0;k<old.sample_count;++k)
        if(!plan_text(*source,source->samples[old.samples_begin+k],plan.strings,err))return false;
      for(uint64_t k=0;k<old.annotation_count;++k)
        if(!plan_text(*source,source->annotations[old.annotations_begin+k],plan.strings,err))return false;
    }
    if(nodes!=plan.nodes)return fail(err,errc::invalid_graph,0,"compact snapshot active count changed");
  }
  {
    timer counted{metrics.count_ns};
    for(uint64_t id=0;id<tree.edge_slots();++id)if(tree.edge_at(id).active) {
      ++metrics.count_edges;
      if(!differences(tree,tree.edge_at(id),metrics.count_work,[&](int32_t,int32_t,int32_t,int32_t) noexcept {
        return sum(plan.mutations,1,err);
      },err))return false;
    }
    plan.alleles=plan.mutations;
    if(metrics.count_edges!=plan.edges)return fail(err,errc::invalid_graph,0,"compact snapshot active edge count changed");
  }
  metrics.nodes=plan.nodes;metrics.edges=plan.edges;metrics.mutations=plan.mutations;
  metrics.strings=plan.strings;metrics.samples=plan.samples;metrics.annotations=plan.annotations;
  uint64_t sample_at{},annotation_at{},text_at{};
  {
    timer emitted{metrics.emit_ns};
    if(!output.initialize(plan,options,err))return false;
    output.format=source->format;
    if(!copy_text(*source,source->reference_id,output,text_at,output.reference_id,err)||
       !copy_text(*source,source->reference_sequence,output,text_at,output.reference_sequence,err))return false;
    for(uint64_t id=0;id<tree.node_slots();++id) {
      const auto& n=tree.node_at(id);if(!n.active)continue;
      auto& target=output.nodes[remap[size_t(id)]];
      if(n.source_node!=spr_no_id) {
        const auto& old=source->nodes[n.source_node];target=old;
        if(!copy_text(*source,old.label,output,text_at,target.label,err)||
           !copy_text(*source,old.compat_sample,output,text_at,target.compat_sample,err))return false;
        target.samples_begin=sample_at;target.annotations_begin=annotation_at;
        for(uint64_t k=0;k<old.sample_count;++k)
          if(!copy_text(*source,source->samples[old.samples_begin+k],output,text_at,output.samples[sample_at++],err))return false;
        for(uint64_t k=0;k<old.annotation_count;++k)
          if(!copy_text(*source,source->annotations[old.annotations_begin+k],output,text_at,output.annotations[annotation_at++],err))return false;
      }
      target.source_id=int64_t(id);target.kind=n.kind;target.genome={};
      target.incoming_begin=target.incoming_count=target.outgoing_begin=target.outgoing_count=0;
    }
    if(text_at!=plan.strings||sample_at!=plan.samples||annotation_at!=plan.annotations)
      return fail(err,errc::invalid_graph,0,"compact snapshot text payload differs from plan");
    uint64_t references{};
    if(!checked_add(plan.samples,plan.annotations,references)||
       !checked_mul(references,sizeof(text_ref),references)||
       !checked_add(plan.strings,references,metrics.payload_copied_bytes))
      return fail(err,errc::overflow,0,"compact snapshot copy payload overflow");
    options.memory->note_copy(metrics.payload_copied_bytes);output.metrics.copied_bytes=metrics.payload_copied_bytes;
  }
  {
    timer written{metrics.write_ns};uint64_t edge_at{},mutation_at{};
    for(uint64_t id=0;id<tree.node_slots();++id)if(tree.node_at(id).active) {
      uint64_t clade{};
      for(auto edge_id=tree.node_at(id).first_child;edge_id!=spr_no_id;edge_id=tree.edge_at(edge_id).next) {
        if(edge_id>=tree.edge_slots()||edge_at>=plan.edges||!tree.edge_at(edge_id).active)
          return fail(err,errc::invalid_graph,id,"compact snapshot adjacency differs from plan");
        const auto& old=tree.edge_at(edge_id);auto& link=output.edges[edge_at++];
        link={.source_id=int64_t(edge_id),.parent=remap[size_t(old.parent)],.child=remap[size_t(old.child)],
              .clade=clade++,.mutation_begin=mutation_at,.weight=old.weight};
        ++metrics.write_edges;
        if(!differences(tree,old,metrics.write_work,[&](int32_t position,int32_t parent,int32_t child,int32_t ref) noexcept {
          if(mutation_at>=plan.mutations)return fail(err,errc::invalid_graph,edge_id,"compact snapshot mutation count changed");
          output.mutations[mutation_at]={.position=position,.parent=parent,.reference=ref,.has_reference=true,
            .alleles_begin=mutation_at,.allele_count=1};output.alleles[mutation_at++]=child;++link.mutation_count;return true;
        },err))return false;
      }
    }
    if(edge_at!=plan.edges||mutation_at!=plan.mutations)
      return fail(err,errc::invalid_graph,0,"compact snapshot edge payload differs from plan");
    remap=buffer<uint64_t>{*options.memory,true};
  }
  {timer finalized{metrics.finalize_ns};if(!finalize_graph(output,options,err))return false;}
  err={};return true;
}
}  // namespace ogi_phylo
