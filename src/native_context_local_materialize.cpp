#include "native_context_search_internal.hpp"
namespace ogi_phylo::native_context_detail {
namespace {
bool finite(uint64_t value) noexcept {return value&&value!=none;}
struct item {uint64_t node{},parent{none},clade{};};
int reference_base(const graph& g,int32_t position) noexcept {
  if(position<=0||uint64_t(position)>g.reference_sequence.size)return -1;
  switch(g.strings[g.reference_sequence.offset+uint64_t(position-1)]){
    case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;
  }
}
}
bool materialize_context_local(const state& context,const native_context_local_topology& local,graph& output,
    const load_options& options,memory_budget& query,uint64_t max_work,native_context_local_materialization_report& report,
    error& err,ogi::stop_token stop) noexcept {
  report=native_context_local_materialization_report{};err={};const auto& w=context.witness;const auto* shared=context.basis().shared_witness;
  if(!context.report.prepared||!local.nodes||!local.node_count||local.root>=local.node_count||
     !finite(max_work)||!finite(query.limit())||!options.memory||!finite(options.memory->limit())||
     !finite(options.max_nodes)||!finite(options.max_edges)||&query==options.memory||&query==w.memory||&query==&context.owner||
     options.memory==w.memory||options.memory==&context.owner||(shared&&(&query==&shared->owner||options.memory==&shared->owner))||
     &output==&w||output.memory||output.finalized||output.nodes.size()||output.edges.size()||
     options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count)
    return fail(err,errc::invalid_graph,0,"local topology materialization needs a valid lease and fresh distinct providers");
  report.attempted=true;const auto began=clock_ns();
  struct footer {native_context_local_materialization_report& r;memory_budget& output;ogi::stop_token stop;uint64_t began;~footer(){r.total_ns=clock_ns()-began;r.cancelled=stop.stop_requested();if(r.copy_bytes)output.note_copy(r.copy_bytes);}} elapsed{report,*options.memory,stop,began};
  context_work work{max_work,report.work,err,stop};if(!work.take(0))return false;
  if(local.node_count>max_work)return fail(err,errc::resource_limit,0,"local topology validation exceeds WORK allowance");
  buffer<uint8_t> seen{query,true},leaf_seen{query,true};buffer<item> order{query,true};
  if(!seen.resize(local.node_count,err)||!leaf_seen.resize(w.nodes.size(),err)||!order.push({local.root,none,0},err))return false;
  if(!local.nodes[size_t(local.root)].active||local.nodes[size_t(local.root)].parent!=none)
    return fail(err,errc::invalid_graph,local.root,"local topology root is inactive or attached");
  uint64_t leaves{},mutations{},strings{};
  if(!checked_add(w.reference_id.size,w.reference_sequence.size,strings))return fail(err,errc::overflow,0,"local reference text size overflows");
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;const auto id=order[at].node;
    if(id>=local.node_count||seen[size_t(id)]||!local.nodes[size_t(id)].active)return fail(err,errc::invalid_graph,id,"local topology repeats an inactive node");
    seen[size_t(id)]=1;const auto& node=local.nodes[size_t(id)];
    if(node.witness_leaf!=none){
      const auto leaf=node.witness_leaf;
      if(leaf>=w.nodes.size()||!context.members()[size_t(leaf)]||w.nodes[leaf].kind!=node_kind::leaf||leaf_seen[size_t(leaf)]||node.children||node.first!=none||node.last!=none)
        return fail(err,errc::invalid_graph,id,"local topology terminal differs from original carrier");
      leaf_seen[size_t(leaf)]=1;++leaves;const auto name=context_name(w,leaf);
      if(!name.size||name.offset>w.strings.size()||name.size>w.strings.size()-name.offset)return fail(err,errc::invalid_graph,leaf,"local original terminal name is invalid");
      if(!checked_add(strings,name.size,strings)||!checked_add(mutations,w.nodes[leaf].genome.count,mutations))return fail(err,errc::overflow,leaf,"local observation plan overflows");
    }else{
      if(!node.children||node.first==none||node.last==none)return fail(err,errc::invalid_graph,id,"local inner topology has no children");
      uint64_t previous=none,count{};
      for(auto child=node.first;child!=none;child=local.nodes[size_t(child)].next){
        if(!work.take())return false;
        if(child>=local.node_count||++count>node.children||!local.nodes[size_t(child)].active||local.nodes[size_t(child)].parent!=id||local.nodes[size_t(child)].previous!=previous)
          return fail(err,errc::invalid_graph,id,"local topology child chain is invalid");
        if(order.size()>=local.node_count)return fail(err,errc::invalid_graph,id,"local topology walk repeats a node");
        if(order.size()>=options.max_nodes-1)return fail(err,errc::resource_limit,order.size(),"local topology exceeds output node cap");
        if(!order.push({child,at,count-1},err))return false;previous=child;
      }
      if(count!=node.children||previous!=node.last)return fail(err,errc::invalid_graph,id,"local topology child count differs");
    }
  }
  for(size_t id=0;id<local.node_count;++id){if(!work.take())return false;if(local.nodes[id].active&&!seen[id])return fail(err,errc::invalid_graph,id,"local topology has an unreachable active node");}
  if(leaves!=context.leaves().size())return fail(err,errc::invalid_graph,leaves,"local topology original leaf set differs");
  uint64_t nodes{};
  if(!checked_add(order.size(),1,nodes)||nodes>__SIZE_MAX__||nodes>uint64_t(__INT64_MAX__))return fail(err,errc::overflow,order.size(),"local topology output extent overflows");
  if(nodes>options.max_nodes||order.size()>options.max_edges)return fail(err,errc::resource_limit,nodes,"local topology exceeds output bounds");
  const graph_plan plan{.nodes=nodes,.edges=order.size(),.mutations=mutations,.alleles=mutations,.strings=strings,.samples=leaves};
  report.nodes=nodes;report.edges=order.size();report.leaves=leaves;
  if(!work.take(0)||!output.initialize(plan,options,err))return false;
  output.format=w.format;output.root=0;output.nodes[0]={.source_id=0,.kind=node_kind::ua};
  uint64_t text_at{},sample_at{},mutation_at{};
  const auto copy_text=[&](text_ref original,text_ref& fresh) noexcept {
    if(original.offset>w.strings.size()||original.size>w.strings.size()-original.offset||original.size>strings-text_at)
      return fail(err,errc::invalid_graph,text_at,"local source text extent changed");
    fresh={text_at,original.size};
    for(uint64_t i=0;i<original.size;++i){if(!work.take())return false;output.strings[text_at++]=w.strings[original.offset+i];++report.copy_bytes;}
    return true;
  };
  if(!copy_text(w.reference_id,output.reference_id)||!copy_text(w.reference_sequence,output.reference_sequence))return false;
  for(size_t at=0;at<order.size();++at){
    if(!work.take())return false;const auto& item=order[at];const auto& local_node=local.nodes[size_t(item.node)];const auto raw=at+1;
    auto& node=output.nodes[raw];node={.source_id=int64_t(raw),.kind=local_node.witness_leaf==none?node_kind::inner:node_kind::leaf};
    auto& edge=output.edges[at];edge={.source_id=int64_t(at),.parent=item.parent==none?0:item.parent+1,.child=raw,.clade=item.clade,.mutation_begin=mutation_at,.weight=1};
    if(local_node.witness_leaf==none)continue;
    const auto leaf=local_node.witness_leaf;text_ref name{};if(!copy_text(context_name(w,leaf),name))return false;
    node.compat_sample=name;node.compat_sample_present=true;node.samples_begin=sample_at;node.sample_count=1;output.samples[sample_at++]=name;
    auto cursor=w.genome_storage.begin(w.nodes[leaf].genome);genome_entry entry{};int32_t previous{};uint64_t count{};
    while(w.genome_storage.next(cursor,entry)){
      if(!work.take())return false;const auto reference=reference_base(w,entry.position);
      if(reference<0||entry.base<0||entry.base>3||entry.base==reference||entry.position<=previous||mutation_at>=mutations)
        return fail(err,errc::invalid_graph,leaf,"local original sparse observation is invalid");
      previous=entry.position;output.mutations[mutation_at]={.position=entry.position,.parent=reference,.reference=reference,.has_reference=true,.alleles_begin=mutation_at,.allele_count=1};
      output.alleles[mutation_at++]=entry.base;++edge.mutation_count;++count;
    }
    if(count!=w.nodes[leaf].genome.count)return fail(err,errc::invalid_graph,leaf,"local original sparse observation count changed");
  }
  if(text_at!=strings||sample_at!=leaves||mutation_at!=mutations)return fail(err,errc::invalid_graph,mutation_at,"local materialization plan changed");
  if(!work.take(0)||!finalize_graph(output,options,err))return false;
  auto validation=options;validation.memory=&query;validation_metrics valid{};
  if(!validate_semantics(output,validation,err,&valid)||!valid.tree_fast_path||output.root!=0||output.nodes.size()!=nodes||output.edges.size()!=order.size())
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local materialization geometry changed");
  int text_order{};
  if(!compare_context_text(w,w.reference_id,output,output.reference_id,text_order,work)||text_order)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local materialization reference identity changed");
  if(!compare_context_text(w,w.reference_sequence,output,output.reference_sequence,text_order,work)||text_order)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local materialization reference sequence changed");
  for(size_t at=0;at<order.size();++at){
    const auto original=local.nodes[size_t(order[at].node)].witness_leaf;if(original==none)continue;
    if(!compare_context_text(w,context_name(w,original),output,context_name(output,at+1),text_order,work)||text_order)
      return err.code!=errc::none?false:fail(err,errc::invalid_graph,original,"local materialization original terminal name changed");
    uint64_t cells{};if(!checked_add(w.nodes[original].genome.count,output.nodes[at+1].genome.count,cells)||!checked_add(cells,1,cells))return fail(err,errc::overflow,original,"local observation verification extent overflows");
    int compared{};if(!work.take(cells)||!output.genome_storage.compare(output.nodes[at+1].genome,w.genome_storage,w.nodes[original].genome,compared,err))return false;
    if(compared)return fail(err,errc::invalid_graph,original,"local materialization changed an original terminal");
  }
  output.metrics.copied_bytes=report.copy_bytes;report.observations_verified=report.materialized=true;err={};return true;
}
} // namespace ogi_phylo::native_context_detail
