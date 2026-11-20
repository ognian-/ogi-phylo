#include <ogi_phylo/native_context_compose.hpp>
#include "native_context_witness_internal.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
bool empty(const graph& g) noexcept {
 return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&
  !g.mutations.size()&&!g.alleles.size()&&!g.incoming.size()&&!g.outgoing.size()&&!g.topological.size();
}
bool plus(uint64_t& n,uint64_t more,error& err) noexcept {
 return checked_add(n,more,n)||fail(err,errc::overflow,n,"context family composition count overflows");
}
bool disjoint(const native_context_detail::witness_data& shared,const uint64_t* ids,size_t count,
    native_context_detail::context_work& work) noexcept {
 const auto& whole=shared.whole;
 for(size_t i=0;i<count;++i){
  if(!work.take())return false;const auto id=ids[i];
  if(id>=whole.nodes.size()||id==whole.root||whole.nodes[id].kind!=node_kind::inner||
     shared.counts[size_t(id)]<2||shared.counts[size_t(id)]>=shared.sorted.size())
   return fail(work.problem,errc::unsupported,id,"context family carrier must be a proper inner clade");
  for(size_t j=0;j<i;++j){
   if(!work.take())return false;auto a=id,b=ids[j];
   while(shared.depth[size_t(a)]>shared.depth[size_t(b)]){if(!work.take())return false;a=shared.parent[size_t(a)];}
   while(shared.depth[size_t(b)]>shared.depth[size_t(a)]){if(!work.take())return false;b=shared.parent[size_t(b)];}
   if(a==b)return fail(work.problem,errc::unsupported,id,"context family carriers duplicate or overlap by ancestry");
  }
 }
 return true;
}
struct mapped_node {uint64_t output{none},leaf{none};};
int reference_base(const graph& g,int32_t p) noexcept {
 if(p<=0||uint64_t(p)>g.reference_sequence.size)return -1;
 switch(g.strings[g.reference_sequence.offset+uint64_t(p-1)]){
  case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;
 }
}
}
bool native_context_witness::disjoint_carriers(const uint64_t* ids,size_t count,uint64_t max_work,
    uint64_t& spent,error& err,ogi::stop_token stop) const noexcept {
 uint64_t captured[native_context_family_capacity]{};
 if(ids&&count<=native_context_family_capacity)for(size_t i=0;i<count;++i)captured[i]=ids[i];
 spent=0;err={};
 if(!usable()||!ids||!count||count>native_context_family_capacity||!finite(max_work))
  return fail(err,errc::invalid_graph,0,"disjoint context carriers require prepared whole and finite1..8 request");
 native_context_detail::context_work work{max_work,spent,err,stop};return disjoint(*data_,captured,count,work);
}
bool compose_native_context_families(const native_context_witness& shared,const native_context_family_part* parts,
    size_t count,graph& output,const load_options& options,memory_budget& query,native_context_compose_limits limits,
    native_context_compose_report& report,error& err,ogi::stop_token stop) noexcept {
 if(!shared.usable()||!parts||!count||count>native_context_family_capacity||!finite(limits.max_nodes)||!finite(limits.max_edges)||
    !finite(limits.max_work)||!finite(query.limit())||!options.memory||!finite(options.memory->limit())||
    !finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256||
    options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||!empty(output))
  return fail(err,errc::invalid_graph,0,"context family composition needs finite caps and fresh output");
 const auto& prepared=*shared.data_;const auto& whole=prepared.whole;
 if(&query==shared.memory_||&query==whole.memory||&query==options.memory||options.memory==shared.memory_||
    options.memory==whole.memory||&output==&whole)
  return fail(err,errc::invalid_graph,0,"context family composition providers alias");
 for(size_t i=0;i<count;++i){const auto* g=parts[i].local_family;
  if(!g||!g->finalized||!g->memory||g->memory==&query||g->memory==options.memory||g==&output)
   return fail(err,errc::invalid_graph,i,"context local family ownership is invalid or aliased");
 }
 report=native_context_compose_report{};err={};report.attempted=true;report.requested=count;
 report.source_nodes=whole.nodes.size();report.source_edges=whole.edges.size();report.query_entry_bytes=query.current();
 const auto began=clock_ns(),query_copies=query.tracked_copy_bytes(),output_copies=options.memory->tracked_copy_bytes();
 native_context_detail::context_work work{limits.max_work,report.work,err,stop};
 const bool okay=[&]() noexcept {
  if(!work.take(0))return false;
  if(whole.nodes.size()>limits.max_nodes||whole.edges.size()>limits.max_edges){report.stop=native_context_compose_stop::unsupported;
   return fail(err,errc::resource_limit,whole.nodes.size(),"composition whole input exceeds graph caps");}
  uint64_t carriers[native_context_family_capacity]{};
  for(size_t i=0;i<count;++i){carriers[i]=parts[i].carrier;report.parts[i].carrier=parts[i].carrier;}
  if(!disjoint(prepared,carriers,count,work))return false;
  buffer<uint8_t> region{query,true};buffer<uint64_t> whole_map{query,true};
  buffer<mapped_node> local_maps[native_context_family_capacity]{};
  if(!work.take(whole.nodes.size())||!region.resize(whole.nodes.size(),err)||
     !work.take(whole.nodes.size())||!whole_map.resize(whole.nodes.size(),err))return false;
  for(size_t i=0;i<count;++i)region[size_t(carriers[i])]=uint8_t(i+1);
  uint64_t nodes{},edges{},mutations{},local_inners{};int64_t maximum_source_id{-1};
  for(const auto id:whole.topological){
   if(!work.take())return false;
   if(whole.nodes[id].source_id>maximum_source_id)maximum_source_id=whole.nodes[id].source_id;
   if(!region[size_t(id)]&&id!=whole.root)region[size_t(id)]=region[size_t(prepared.parent[size_t(id)])];
   whole_map[size_t(id)]=none;
   if(region[size_t(id)])++report.parts[size_t(region[size_t(id)]-1)].removed_nodes;
   else whole_map[size_t(id)]=nodes++;
  }
  report.scaffold_nodes=nodes;
  for(const auto& edge:whole.edges){if(!work.take())return false;
   if(region[size_t(edge.child)])continue;
   if(region[size_t(edge.parent)])return fail(err,errc::invalid_graph,edge.child,"composition removed clade escaped scaffold");
   if(!plus(edges,1,err))return false;
   if(whole.nodes[edge.child].kind==node_kind::leaf&&!plus(mutations,whole.nodes[edge.child].genome.count,err))return false;
  }
  report.scaffold_edges=edges;
  for(size_t i=0;i<count;++i){
   auto& part_report=report.parts[i];const auto part_work=report.work;const auto& local=*parts[i].local_family;
   struct part_footer {native_context_family_part_report& part;const uint64_t& work;uint64_t began;~part_footer(){part.work=work-began;}} part_observed{part_report,report.work,part_work};
   if(local.nodes.size()>limits.max_nodes||local.edges.size()>limits.max_edges){report.stop=native_context_compose_stop::unsupported;
    return fail(err,errc::resource_limit,i,"composition local input exceeds graph caps");}
   if(!work.take(0))return false;
   const load_options intake{.memory=&query,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
   const auto started=clock_ns();const bool valid=validate_semantics(local,intake,err);
   if(!plus(report.validation_ns,clock_ns()-started,err)||!valid||!work.take(0))return false;
   if(local.root>=local.nodes.size()||local.nodes[local.root].kind!=node_kind::ua||
      local.nodes[local.root].genome.id||local.nodes[local.root].genome.count||!local.nodes[local.root].outgoing_count)
    return fail(err,errc::invalid_graph,i,"composition local family requires ordinary reference UA");
   const auto& ua=local.nodes[local.root];part_report.local_roots=ua.outgoing_count;
   for(uint64_t j=0;j<ua.outgoing_count;++j){if(!work.take())return false;
    if(local.edges[local.outgoing[ua.outgoing_begin+j]].clade)
     return fail(err,errc::invalid_graph,i,"composition local UA must have one nonempty child group");
   }
   int relation{};
   if(!native_context_detail::compare_context_text(whole,whole.reference_id,local,local.reference_id,relation,work)||relation)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"composition local reference identity differs");
   if(!native_context_detail::compare_context_text(whole,whole.reference_sequence,local,local.reference_sequence,relation,work)||relation)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,i,"composition local reference sequence differs");
   auto& map=local_maps[i];map=buffer<mapped_node>{query,true};buffer<uint8_t> leaf_seen{query,true};
   if(!work.take(local.nodes.size())||!map.resize(local.nodes.size(),err)||
      !work.take(whole.nodes.size())||!leaf_seen.resize(whole.nodes.size(),err))return false;
   for(uint64_t id=0;id<local.nodes.size();++id){
    if(!work.take())return false;if(id==local.root)continue;const auto& n=local.nodes[id];
    if(n.kind==node_kind::leaf){
     if(n.compat_sample_present){
      if(!n.compat_sample.size)return fail(err,errc::invalid_graph,id,"composition local compatibility name is empty");
      if(n.sample_count&&(!native_context_detail::compare_context_text(local,n.compat_sample,local,local.samples[n.samples_begin],relation,work)||relation))
       return err.code!=errc::none?false:fail(err,errc::invalid_graph,id,"composition local leaf aliases differ");
     }
     uint64_t original{};if(!prepared.find_leaf(local,id,original,work))return false;
     if(leaf_seen[size_t(original)])return fail(err,errc::invalid_graph,id,"composition local family repeats a leaf");
     auto ancestor=original;
     while(prepared.depth[size_t(ancestor)]>prepared.depth[size_t(carriers[i])]){
      if(!work.take())return false;ancestor=prepared.parent[size_t(ancestor)];
     }
     if(ancestor!=carriers[i])return fail(err,errc::invalid_graph,id,"composition local taxon lies outside given carrier");
     leaf_seen[size_t(original)]=1;map[size_t(id)].leaf=original;++part_report.local_leaves;
    }else if(n.kind==node_kind::inner){if(!plus(local_inners,1,err))return false;}
    else return fail(err,errc::invalid_graph,id,"composition local family contains another UA");
    map[size_t(id)].output=nodes;if(!plus(nodes,1,err))return false;
   }
   if(part_report.local_leaves!=prepared.counts[size_t(carriers[i])])
    return fail(err,errc::invalid_graph,i,"composition local leaves do not cover given carrier");
   part_report.local_nodes=local.nodes.size()-1;part_report.local_edges=local.edges.size();
   if(!plus(report.local_nodes,part_report.local_nodes,err)||!plus(report.local_edges,local.edges.size(),err)||!plus(edges,local.edges.size(),err))return false;
   for(const auto& edge:local.edges){
    if(!work.take())return false;
    if(local.nodes[edge.child].kind==node_kind::leaf&&!plus(mutations,whole.nodes[map[size_t(edge.child)].leaf].genome.count,err))return false;
   }
   part_report.work=report.work-part_work;part_report.matched=true;++report.matched;
  }
  if(nodes>limits.max_nodes||nodes>options.max_nodes||edges>limits.max_edges||edges>options.max_edges||
     nodes>uint64_t(__INT64_MAX__)||edges>uint64_t(__INT64_MAX__)){report.stop=native_context_compose_stop::unsupported;
   return fail(err,errc::resource_limit,nodes,"composed family exceeds aggregate output graph caps");}
  uint64_t first_fresh{};
  if(local_inners){
   if(maximum_source_id==__INT64_MAX__)return fail(err,errc::overflow,0,"composition fresh source IDs are exhausted");
   first_fresh=uint64_t(maximum_source_id+1);
   if(local_inners-1>uint64_t(__INT64_MAX__)-first_fresh)return fail(err,errc::overflow,0,"composition fresh source IDs overflow");
  }
  const graph_plan plan{nodes,edges,mutations,mutations,whole.strings.size(),whole.samples.size(),whole.annotations.size()};
  report.output_nodes=nodes;report.output_edges=edges;report.output_mutations=report.output_alleles=mutations;
  report.preflight_complete=true;report.preflight_work=report.work;
  if(!work.take(0)||!output.initialize(plan,options,err))return false;
  output.format=whole.format;output.reference_id=whole.reference_id;output.reference_sequence=whole.reference_sequence;
  output.root=whole_map[size_t(whole.root)];output.newick={};
  uint64_t copied{},fresh=first_fresh,edge_at{},mutation_at{};
  const auto copy_table=[&](const auto& input,auto& destination) noexcept {
   for(size_t i=0;i<input.size();++i){if(!work.take())return false;destination[i]=input[i];options.memory->note_copy(sizeof(input[0]));}
   uint64_t bytes{};if(!checked_mul(input.size(),sizeof(input[0]),bytes))return fail(err,errc::overflow,0,"composition copy bytes overflow");
   return plus(copied,bytes,err);
  };
  if(!copy_table(whole.strings,output.strings)||!copy_table(whole.samples,output.samples)||!copy_table(whole.annotations,output.annotations))return false;
  const auto emit_node=[&](uint64_t destination,uint64_t original) noexcept {
   if(!work.take())return false;auto& n=output.nodes[destination];
   if(original==none){n={};n.kind=node_kind::inner;n.source_id=int64_t(fresh++);}
   else {n=whole.nodes[original];options.memory->note_copy(sizeof(node));if(!plus(copied,sizeof(node),err))return false;}
   n.genome={};n.incoming_begin=n.incoming_count=n.outgoing_begin=n.outgoing_count=0;return true;
  };
  for(uint64_t id=0;id<whole.nodes.size();++id){if(!work.take())return false;
   if(whole_map[size_t(id)]!=none&&!emit_node(whole_map[size_t(id)],id))return false;
  }
  for(size_t i=0;i<count;++i){const auto& local=*parts[i].local_family;const auto& map=local_maps[i];
   for(uint64_t id=0;id<local.nodes.size();++id){if(!work.take())return false;
    if(id!=local.root&&!emit_node(map[size_t(id)].output,map[size_t(id)].leaf))return false;
   }
  }
  const auto emit_edge=[&](uint64_t parent,uint64_t child,uint64_t clade,float weight,uint64_t leaf) noexcept {
   if(!work.take())return false;
   if(edge_at>=plan.edges||parent>=plan.nodes||child>=plan.nodes)return fail(err,errc::invalid_graph,edge_at,"composition edge plan differs");
   auto& e=output.edges[edge_at];e={.source_id=int64_t(edge_at),.parent=parent,.child=child,.clade=clade,
     .mutation_begin=mutation_at,.weight=weight};++edge_at;
   if(leaf==none)return true;
   auto cursor=whole.genome_storage.begin(whole.nodes[leaf].genome);genome_entry value{};uint64_t seen{};int32_t previous{};
   for(;;){if(!work.take())return false;if(!whole.genome_storage.next(cursor,value))break;
    const auto ref=reference_base(whole,value.position);
    if(ref<0||value.base<0||value.base>3||value.base==ref||value.position<=previous||mutation_at>=plan.mutations)
     return fail(err,errc::invalid_graph,leaf,"composition original absolute leaf genome is invalid");
    output.mutations[mutation_at]={.position=value.position,.parent=ref,.reference=ref,.has_reference=true,
      .alleles_begin=mutation_at,.allele_count=1,.chromosome={}};
    output.alleles[mutation_at]=value.base;++mutation_at;++e.mutation_count;++seen;previous=value.position;
   }
   return seen==whole.nodes[leaf].genome.count||fail(err,errc::invalid_graph,leaf,"composition original leaf genome count differs");
  };
  for(const auto& e:whole.edges){if(!work.take())return false;if(region[size_t(e.child)])continue;
   const auto leaf=whole.nodes[e.child].kind==node_kind::leaf?e.child:none;
   if(!emit_edge(whole_map[size_t(e.parent)],whole_map[size_t(e.child)],e.clade,e.weight,leaf))return false;
  }
  for(size_t i=0;i<count;++i){const auto& local=*parts[i].local_family;const auto& map=local_maps[i];
   const auto& attachment=whole.edges[whole.incoming[whole.nodes[carriers[i]].incoming_begin]];
   for(const auto& e:local.edges){
    const bool root=e.parent==local.root;const auto parent=root?whole_map[size_t(attachment.parent)]:map[size_t(e.parent)].output;
    if(!emit_edge(parent,map[size_t(e.child)].output,root?attachment.clade:e.clade,e.weight,map[size_t(e.child)].leaf))return false;
   }
  }
  if(edge_at!=plan.edges||mutation_at!=plan.mutations||fresh-first_fresh!=local_inners)
   return fail(err,errc::invalid_graph,edge_at,"composition emitted shape differs from preflight");
  report.emitted=true;
  if(!work.take(0))return false;
  const auto finalization=clock_ns();const bool finalized=finalize_graph(output,options,err);
  report.finalization_ns=clock_ns()-finalization;if(!finalized||!work.take(0))return false;
  const load_options validation{.memory=&query,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
  const auto validation_began=clock_ns();const bool valid=validate_semantics(output,validation,err);
  if(!plus(report.validation_ns,clock_ns()-validation_began,err)||!valid||!work.take(0))return false;
  uint64_t leaves{};
  for(uint64_t id=0;id<output.nodes.size();++id){if(!work.take())return false;if(output.nodes[id].kind!=node_kind::leaf)continue;
   uint64_t original{};if(!prepared.find_leaf(output,id,original,work))return false;++leaves;
  }
  if(leaves!=prepared.sorted.size())return fail(err,errc::invalid_graph,leaves,"composition whole observation universe differs");
  report.validated=report.completed=true;return true;
 }();
 if(!report.preflight_complete)report.preflight_work=report.work;
 else report.emission_work=report.work-report.preflight_work;
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();
 report.output_current_bytes=options.memory->current();report.output_peak_bytes=options.memory->peak();
 const auto final_query_copies=query.tracked_copy_bytes(),final_output_copies=options.memory->tracked_copy_bytes();
 if(query_copies==none||output_copies==none||final_query_copies==none||final_output_copies==none||
    !checked_add(final_query_copies-query_copies,final_output_copies-output_copies,report.copy_bytes))report.copy_bytes=none;
 report.total_ns=clock_ns()-began;report.cancelled=stop.stop_requested();
 if(!okay){
  if(report.cancelled)report.stop=native_context_compose_stop::cancelled;
  else if(work.limited)report.stop=native_context_compose_stop::work_limit;
  else if(report.stop==native_context_compose_stop::none)report.stop=err.code==errc::resource_limit?native_context_compose_stop::memory_limit:
    err.code==errc::unsupported?native_context_compose_stop::unsupported:native_context_compose_stop::invalid;
  return false;
 }
 err={};return true;
}
} // namespace ogi_phylo
