#include <ogi_phylo/native_chart_part.hpp>
#include "native_chart_part_internal.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
bool finite(uint64_t n) noexcept {return n&&n!=none;}
struct meter {
 uint64_t& work;uint64_t limit;native_chart_part_stop& cause;bool& cancelled;error& problem;ogi::stop_token stop;uint64_t* default_phase{};
 bool take(uint64_t n=1,uint64_t* phase=nullptr) noexcept {
  if(stop.stop_requested()){cancelled=true;cause=native_chart_part_stop::cancelled;return fail(problem,errc::unsupported,work,"native chart part cancelled");}
  if(n>limit-work){cause=native_chart_part_stop::work_limit;return fail(problem,errc::resource_limit,work,"native chart part WORK exhausted");}
  work+=n;if(phase)*phase+=n;else if(default_phase)*default_phase+=n;return true;
 }
 bool invalid(uint64_t at,const char* why) noexcept {cause=native_chart_part_stop::invalid;return fail(problem,errc::invalid_graph,at,why);}
 bool add(uint64_t& value,uint64_t other,uint64_t* phase=nullptr) noexcept {
  if(!take(1,phase))return false;
  if(!checked_add(value,other,value)){cause=native_chart_part_stop::invalid;return fail(problem,errc::overflow,work,"native chart part count overflow");}return true;
 }
};
void diagnose(native_chart_part_stop& cause,const error& problem) noexcept {
 if(cause!=native_chart_part_stop::none)return;
 cause=problem.code==errc::resource_limit?native_chart_part_stop::memory_limit:problem.code==errc::unsupported?native_chart_part_stop::unsupported:native_chart_part_stop::invalid;
}
native_grammar_price_count bounded(uint64_t n,uint64_t cap) noexcept {return {n>cap?cap:n,n>cap};}
bool count_add(native_grammar_price_count& a,native_grammar_price_count b,uint64_t cap,meter& m) noexcept {
 if(!m.take())return false;
 if(a.capped||b.capped||b.value>cap-a.value)a={cap,true};else a.value+=b.value;return true;
}
bool count_mul(native_grammar_price_count& a,native_grammar_price_count b,uint64_t cap,meter& m) noexcept {
 if(!m.take())return false;
 if(!a.value||!b.value)a={};else if(a.capped||b.capped||b.value>cap/a.value)a={cap,true};else a.value*=b.value;return true;
}
bool pressure_before(const native_chart_part_choice& a,const native_chart_part_choice& b) noexcept {
 if(a.derivations.capped!=b.derivations.capped)return a.derivations.capped;
 if(a.derivations.value!=b.derivations.value)return a.derivations.value>b.derivations.value;
 if(a.alternative_edges!=b.alternative_edges)return a.alternative_edges>b.alternative_edges;
 if(a.direct_combinations.capped!=b.direct_combinations.capped)return a.direct_combinations.capped;
 if(a.direct_combinations.value!=b.direct_combinations.value)return a.direct_combinations.value>b.direct_combinations.value;
 if(a.leaves!=b.leaves)return a.leaves>b.leaves;return a.source_root<b.source_root;
}
struct part_row {uint64_t leaves{},groups{},alternatives{};native_grammar_price_count direct{},derivations{};};
bool source_caps(const graph& source,uint64_t max_nodes,uint64_t max_edges,meter& m) noexcept {
 if(source.nodes.size()>max_nodes||source.edges.size()>max_edges){m.cause=native_chart_part_stop::source_limit;return fail(m.problem,errc::resource_limit,source.nodes.size(),"chart-part source exceeds captured caps");}
 return (source.finalized&&source.memory&&source.root<source.nodes.size())||m.invalid(0,"chart-part source is not finalized");
}
}
namespace {
bool ranking_admission(const graph& source,memory_budget& query,native_chart_part_selection_limits limits,uint64_t capacity) noexcept {
 return finite(limits.min_leaves)&&finite(limits.max_leaves)&&limits.min_leaves<=limits.max_leaves&&limits.max_parts&&limits.max_parts<=capacity&&
    finite(limits.max_source_nodes)&&finite(limits.max_source_edges)&&finite(limits.max_work)&&finite(limits.multiplicity_cap)&&finite(query.limit())&&&query!=source.memory;
}
bool rank_parts_impl(const graph& source,memory_budget& query,native_chart_part_selection_limits limits,
 native_chart_part_choice* selected,uint64_t capacity,native_chart_part_selection_report& report,error& problem,ogi::stop_token stop,
 const native_chart_part_parent_requests* parents=nullptr,native_chart_part_ranked_prefix_report* augmented=nullptr) noexcept {
 if(!ranking_admission(source,query,limits,capacity))
  return fail(problem,errc::invalid_graph,0,"chart-part planner needs finite caps and distinct query");
 report={};problem={};report.attempted=true;report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.query_entry_bytes=query.current();
 const auto began=clock_ns();meter m{report.work,limits.max_work,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(!m.take(0)||!source_caps(source,limits.max_source_nodes,limits.max_source_edges,m))return false;
  const load_options validation{.memory=&query,.max_nodes=limits.max_source_nodes,.max_edges=limits.max_source_edges};
  auto phase=clock_ns();report.source_validated=validate_semantics(source,validation,problem,&report.source_validation);report.source_validation_ns=clock_ns()-phase;
  if(!report.source_validated||!m.take(0))return false;
  phase=clock_ns();struct timer {uint64_t& out;uint64_t start;~timer(){out=clock_ns()-start;}} elapsed{report.selection_ns,phase};
  buffer<part_row> rows{query,true};struct observer {native_chart_part_selection_report& r;const buffer<part_row>& rows;~observer(){r.scratch_payload_bytes=rows.capacity()*sizeof(part_row);}} observed{report,rows};
  const auto n=source.nodes.size();if(n>__SIZE_MAX__||!m.take(n)||!rows.resize(size_t(n),problem))return false;
  for(uint64_t at=n;at;--at){
   if(!m.take())return false;const auto id=source.topological[at-1];const auto& node=source.nodes[id];auto& row=rows[size_t(id)];row.direct=row.derivations={1,false};
   if(node.kind==node_kind::leaf){row.leaves=1;++report.source_leaves;continue;}
   for(uint64_t j=0;j<node.outgoing_count;){
    const auto group=source.edges[source.outgoing[node.outgoing_begin+j]].clade;uint64_t width{},leaves{};native_grammar_price_count choices{};
    do {
     if(!m.take())return false;const auto child=source.edges[source.outgoing[node.outgoing_begin+j]].child;const auto& c=rows[size_t(child)];
     if(!width)leaves=c.leaves;else if(c.leaves!=leaves)return m.invalid(id,"chart-part alternative cardinalities differ");
     if(!count_add(choices,c.derivations,limits.multiplicity_cap,m))return false;++width;++j;
    }while(j<node.outgoing_count&&source.edges[source.outgoing[node.outgoing_begin+j]].clade==group);
    if(!m.add(row.leaves,leaves)||!m.add(row.alternatives,width-1)||!m.add(row.groups,1)||
       !count_mul(row.direct,bounded(width,limits.multiplicity_cap),limits.multiplicity_cap,m)||!count_mul(row.derivations,choices,limits.multiplicity_cap,m))return false;
   }
  }
  if(rows[size_t(source.root)].leaves!=report.source_leaves)return m.invalid(source.root,"chart-part root cardinality differs from physical leaves");
  native_chart_part_choice requested[native_chart_part_parent_capacity]{};uint64_t request_index[native_chart_part_parent_capacity]{},request_count{};
  if(parents&&parents->count){
   augmented->parent_requested=parents->count;augmented->parent_source_bound=true;
   augmented->parent_focus_active=limits.max_parts>1;augmented->parent_focus_inactive=limits.max_parts==1;
   for(uint64_t i=0;i<parents->count;++i){if(!m.take())return false;const auto& input=parents->requests[i];auto& result=augmented->parent[i];result.request=input;
    using reason=native_chart_part_parent_eligibility;
    if(input.child>=n||input.parent>=n){result.eligibility=reason::invalid_coordinate;continue;}
    const auto& parent=source.nodes[input.parent];bool edge{};
    for(uint64_t j=0;j<parent.outgoing_count;++j){if(!m.take())return false;const auto& production=source.edges[source.outgoing[parent.outgoing_begin+j]];
     if(production.child==input.child&&production.clade==input.clade)edge=true;}
    if(!edge){result.eligibility=reason::not_edge;continue;}
    const auto& value=rows[size_t(input.parent)];result.leaves=value.leaves;
    if(parent.kind!=node_kind::inner||input.parent==source.root){result.eligibility=reason::parent_kind;continue;}
    if(value.groups<2){result.eligibility=reason::sibling_groups;continue;}
    if(!rows[size_t(input.child)].leaves||rows[size_t(input.child)].leaves>=value.leaves||value.leaves>=report.source_leaves){result.eligibility=reason::not_nested;continue;}
    if(value.leaves>parents->max_leaves){result.eligibility=reason::leaf_cap;++augmented->parent_leaf_caps;continue;}
    result.eligible=true;++augmented->parent_eligible;result.child_band_bypassed=value.leaves<limits.min_leaves||value.leaves>limits.max_leaves;
    bool duplicate{};for(uint64_t j=0;j<request_count;++j){if(!m.take())return false;if(requested[j].source_root==input.parent){duplicate=true;break;}}
    if(duplicate){result.eligibility=reason::duplicate_parent;continue;}
    requested[request_count]={input.parent,value.leaves,value.groups,value.alternatives,value.direct,value.derivations,
     native_chart_part_kind::parent_context,input.child,input.clade,input.trigger_slot};request_index[request_count++]=i;
    if(augmented->parent_focus_active&&result.child_band_bypassed)++report.eligible;
   }
  }
  for(uint64_t id=0;id<n;++id){
   if(!m.take())return false;const auto& row=rows[size_t(id)];
   if(id==source.root||source.nodes[id].kind!=node_kind::inner||row.leaves==report.source_leaves||row.leaves<limits.min_leaves||row.leaves>limits.max_leaves)continue;
   ++report.eligible;native_chart_part_choice choice{id,row.leaves,row.groups,row.alternatives,row.direct,row.derivations};uint64_t slot{};
   while(slot<report.count){if(!m.take())return false;if(pressure_before(choice,selected[slot]))break;++slot;}
   if(slot==limits.max_parts)continue;const auto last=report.count<limits.max_parts?report.count:limits.max_parts-1;
   for(uint64_t k=last;k>slot;--k){if(!m.take())return false;selected[k]=selected[k-1];}
   if(!m.take())return false;selected[slot]=choice;if(report.count<limits.max_parts)++report.count;
  }
  if(augmented)augmented->ordinary_count=report.count;
  if(parents&&parents->count&&augmented->parent_focus_active){
   for(uint64_t i=0;i<request_count;++i){if(!m.take())return false;auto& result=augmented->parent[request_index[i]];
    if(!augmented->ordinary_count){result.eligibility=native_chart_part_parent_eligibility::no_ordinary_prefix;++augmented->parent_prefix_caps;continue;}
    uint64_t slot=none;
    for(uint64_t j=0;j<report.count;++j){if(!m.take())return false;if(selected[j].source_root==requested[i].source_root){slot=j;break;}}
    if(slot==none&&report.count<limits.max_parts){slot=report.count++;}
    else if(slot==none&&augmented->ordinary_count>1){
     for(uint64_t j=report.count;j;--j){if(!m.take())return false;const auto at=j-1;if(selected[at].kind!=native_chart_part_kind::ordinary)continue;bool protected_child{};
      for(uint64_t k=0;k<parents->count;++k){if(!m.take())return false;
       if(augmented->parent[k].eligible&&parents->requests[k].child==selected[at].source_root){protected_child=true;break;}}
      for(uint64_t k=0;!protected_child&&k<parents->protected_count;++k){if(!m.take())return false;
       if(parents->protected_roots[k]==selected[at].source_root)protected_child=true;}
      if(!protected_child){slot=at;--augmented->ordinary_count;++augmented->parent_prefix_evictions;break;}}
    }else if(slot!=none){if(augmented->ordinary_count>1)--augmented->ordinary_count;else slot=none;}
    if(slot==none){result.eligibility=native_chart_part_parent_eligibility::prefix_cap;++augmented->parent_prefix_caps;continue;}
    if(!m.take())return false;selected[slot]=requested[i];result.in_prefix=true;++augmented->parent_in_prefix;
   }
   for(uint64_t i=0;i<parents->count;++i)if(augmented->parent[i].eligible){
    for(uint64_t j=0;j<report.count;++j){if(!m.take())return false;
     if(selected[j].kind==native_chart_part_kind::parent_context&&selected[j].source_root==parents->requests[i].parent)augmented->parent[i].in_prefix=true;}}
  }
  report.omitted=report.eligible-report.count;report.truncated=report.omitted!=0;report.completed=true;return true;
 }();
 if(!okay){diagnose(report.stop,problem);report.count=0;}
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();report.total_ns=clock_ns()-began;return okay;
}
}
bool plan_native_chart_parts(const graph& source,memory_budget& query,native_chart_part_selection_limits limits,
 native_chart_part_selection_report& report,error& problem,ogi::stop_token stop) noexcept {
 return rank_parts_impl(source,query,limits,report.selected,native_chart_part_capacity,report,problem,stop);
}
bool rank_native_chart_part_candidates(const graph& source,memory_budget& query,native_chart_part_selection_limits limits,
 native_chart_part_ranked_prefix_report& report,error& problem,ogi::stop_token stop,const native_chart_part_parent_requests* parents) noexcept {
 if(!ranking_admission(source,query,limits,native_chart_part_ranked_capacity))
  return fail(problem,errc::invalid_graph,0,"chart-part prefix needs finite caps and distinct query");
 if(parents&&parents->count&&(parents->source!=&source||parents->count>native_chart_part_parent_capacity||!finite(parents->max_leaves)||
    parents->protected_count>native_chart_part_capacity||(parents->protected_count&&!parents->protected_roots)))
  return fail(problem,errc::invalid_graph,0,"chart-part parent requests need this exact Source and finite bounds");
 report=native_chart_part_ranked_prefix_report{};native_chart_part_selection_report scan{};
 const bool okay=rank_parts_impl(source,query,limits,report.selected,native_chart_part_ranked_capacity,scan,problem,stop,parents,&report);
 report.stop=scan.stop;report.source_validation=scan.source_validation;
 report.source_nodes=scan.source_nodes;report.source_edges=scan.source_edges;report.source_leaves=scan.source_leaves;
 report.eligible=scan.eligible;report.count=scan.count;report.omitted=scan.omitted;report.work=scan.work;report.scratch_payload_bytes=scan.scratch_payload_bytes;
 report.query_entry_bytes=scan.query_entry_bytes;report.query_exit_bytes=scan.query_exit_bytes;report.query_peak_bytes=scan.query_peak_bytes;
 report.source_validation_ns=scan.source_validation_ns;report.selection_ns=scan.selection_ns;report.total_ns=scan.total_ns;
 report.attempted=scan.attempted;report.source_validated=scan.source_validated;report.completed=scan.completed;report.truncated=scan.truncated;report.cancelled=scan.cancelled;
 return okay;
}
namespace {
bool shape_text(const graph& s,text_ref t,graph_plan& p,meter& m) noexcept {
 if(t.offset>s.strings.size()||t.size>s.strings.size()-t.offset)return m.invalid(t.offset,"part text range invalid");
 return m.add(p.strings,t.size);
}
struct part_emitter {
 const graph& source;graph& out;meter& work;uint64_t& phase;uint64_t& copies;
 uint64_t text_at{},sample_at{},annotation_at{},mutation_at{},allele_at{};
 bool text(text_ref from,text_ref& to) noexcept {
  if(from.offset>source.strings.size()||from.size>source.strings.size()-from.offset||text_at>out.strings.size()||from.size>out.strings.size()-text_at)
   return work.invalid(text_at,"part text copy range invalid");
  to={text_at,from.size};
  for(uint64_t j=0;j<from.size;++j){if(!work.take(1,&phase))return false;out.strings[text_at++]=source.strings[from.offset+j];++copies;}
  return true;
 }
 bool node(uint64_t original,uint64_t destination) noexcept {
  if(!work.take(1,&phase))return false;const auto& n=source.nodes[original];auto& d=out.nodes[destination];
  d.source_id=n.source_id;d.kind=n.kind;d.compat_sample_present=n.compat_sample_present;
  if(!text(n.label,d.label)||!text(n.compat_sample,d.compat_sample))return false;
  d.samples_begin=sample_at;d.sample_count=n.sample_count;
  for(uint64_t j=0;j<n.sample_count;++j){if(!work.take(1,&phase)||!text(source.samples[n.samples_begin+j],out.samples[sample_at++]))return false;}
  d.annotations_begin=annotation_at;d.annotation_count=n.annotation_count;
  for(uint64_t j=0;j<n.annotation_count;++j){if(!work.take(1,&phase)||!text(source.annotations[n.annotations_begin+j],out.annotations[annotation_at++]))return false;}
  return work.add(copies,sizeof(ogi_phylo::node));
 }
 bool edge(uint64_t original,uint64_t destination,const buffer<uint64_t>& map) noexcept {
  if(!work.take(1,&phase))return false;const auto& e=source.edges[original];auto& d=out.edges[destination];
  d.source_id=e.source_id;d.parent=map[size_t(e.parent)];d.child=map[size_t(e.child)];d.clade=e.clade;d.weight=e.weight;
  d.mutation_begin=mutation_at;d.mutation_count=e.mutation_count;
  for(uint64_t j=0;j<e.mutation_count;++j){
   if(!work.take(1,&phase))return false;const auto& from=source.mutations[e.mutation_begin+j];auto& to=out.mutations[mutation_at++];
   to.position=from.position;to.parent=from.parent;to.reference=from.reference;to.has_reference=from.has_reference;to.alleles_begin=allele_at;to.allele_count=from.allele_count;
   if(!text(from.chromosome,to.chromosome))return false;
   for(uint64_t k=0;k<from.allele_count;++k){if(!work.take(1,&phase))return false;out.alleles[allele_at++]=source.alleles[from.alleles_begin+k];if(!work.add(copies,sizeof(int32_t)))return false;}
   if(!work.add(copies,sizeof(mutation)))return false;
  }
  return work.add(copies,sizeof(ogi_phylo::edge));
 }
};
int concrete_base(uint8_t c) noexcept {switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}}
}
namespace {
bool extract_part_impl(const graph& source,uint64_t root,graph& output,const load_options& options,
 memory_budget& query,native_chart_part_extraction_limits limits,native_chart_part_extraction_report& report,
 error& problem,buffer<uint64_t>* node_map,buffer<uint64_t>* edge_map,ogi::stop_token stop,const validation_metrics* validated) noexcept {
 if(!finite(limits.max_source_nodes)||!finite(limits.max_source_edges)||!finite(limits.max_part_nodes)||!finite(limits.max_part_edges)||!finite(limits.max_part_leaves)||!finite(limits.max_work)||
    !finite(query.limit())||!options.memory||!finite(options.memory->limit())||!finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256||options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
    &query==source.memory||&query==options.memory||options.memory==source.memory||&source==&output||(node_map&&node_map==edge_map)||output.memory||output.finalized||output.nodes.size()||output.edges.size()||output.strings.size()||output.mutations.size()||output.alleles.size()||output.samples.size()||output.annotations.size()||output.outgoing.size()||output.incoming.size()||output.topological.size())
  return fail(problem,errc::invalid_graph,0,"chart-part extraction needs finite caps, fresh output and distinct providers/maps");
 report={};problem={};report.attempted=true;report.source_root=root;report.source_nodes=source.nodes.size();report.source_edges=source.edges.size();report.query_entry_bytes=query.current();
 if(node_map)node_map->clear();if(edge_map)edge_map->clear();const auto began=clock_ns();meter m{report.work,limits.max_work,report.stop,report.cancelled,problem,stop};m.default_phase=&report.emission_work;
 const bool okay=[&]() noexcept {
  if(!m.take(0)||!source_caps(source,limits.max_source_nodes,limits.max_source_edges,m))return false;
  if(root>=source.nodes.size()||root==source.root||source.nodes[root].kind!=node_kind::inner)return m.invalid(root,"chart-part root must be a proper inner Source node");
  const load_options validation{.memory=&query,.max_nodes=limits.max_source_nodes,.max_edges=limits.max_source_edges};
  auto phase=clock_ns();
  if(validated){report.source_validation=*validated;report.source_validated=true;}
  else{report.source_validated=validate_semantics(source,validation,problem,&report.source_validation);report.source_validation_ns=clock_ns()-phase;}
  if(!report.source_validated||!m.take(0))return false;
  if(source.nodes[source.root].genome.id||source.nodes[source.root].genome.count){report.stop=native_chart_part_stop::unsupported;return fail(problem,errc::unsupported,source.root,"chart-part Source requires ordinary reference UA");}
  for(uint64_t i=0;i<source.mutations.size();++i){if(!m.take(1,&report.closure_work))return false;if(source.mutations[i].allele_count!=1){report.stop=native_chart_part_stop::unsupported;return fail(problem,errc::unsupported,i,"chart-part extraction requires concrete singleton records");}}
  const auto n=source.nodes.size();if(n>__SIZE_MAX__)return m.invalid(n,"chart-part Source extent overflows");
  buffer<uint8_t> marked{query,true};buffer<uint64_t> map{query,true},order{query,true};buffer<genome_entry> genome{query,true};
  struct observer {native_chart_part_extraction_report& r;const buffer<uint8_t>& marked;const buffer<uint64_t>& map;const buffer<uint64_t>& order;const buffer<genome_entry>& genome;
   ~observer(){r.scratch_payload_bytes=marked.capacity()+map.capacity()*sizeof(uint64_t)+order.capacity()*sizeof(uint64_t)+genome.capacity()*sizeof(genome_entry);}
  } observed{report,marked,map,order,genome};
  if(!m.take(n,&report.closure_work)||!marked.resize(size_t(n),problem)||!m.take(n,&report.closure_work)||!map.resize(size_t(n),problem))return false;
  for(uint64_t id=0;id<n;++id){if(!m.take(1,&report.closure_work))return false;map[size_t(id)]=none;}
  if(limits.max_part_nodes<2){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,root,"chart-part synthetic UA exceeds local node cap");}
  const auto capacity=n<limits.max_part_nodes-1?n:limits.max_part_nodes-1;
  if(capacity>__SIZE_MAX__||!order.reserve(size_t(capacity),problem)||!order.push(root,problem))return false;marked[size_t(root)]=1;
  for(size_t head=0;head<order.size();++head){
   if(!m.take(1,&report.closure_work))return false;const auto id=order[head];const auto& node=source.nodes[id];++report.selected_nodes;if(node.kind==node_kind::leaf)++report.selected_leaves;
   if(node.outgoing_count>limits.max_part_edges-1-report.selected_edges){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,id,"chart-part edge cap exhausted");}
   report.selected_edges+=node.outgoing_count;
   for(uint64_t j=0;j<node.outgoing_count;++j){
    if(!m.take(1,&report.closure_work))return false;const auto child=source.edges[source.outgoing[node.outgoing_begin+j]].child;
    if(!marked[size_t(child)]){if(order.size()>=capacity){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,child,"chart-part node cap exhausted");}marked[size_t(child)]=1;if(!order.push(child,problem))return false;}
   }
  }
  uint64_t source_leaves{};order.clear();
  for(uint64_t at=0;at<n;++at){
   if(!m.take(1,&report.closure_work))return false;const auto id=source.topological[at];if(source.nodes[id].kind==node_kind::leaf)++source_leaves;
   if(marked[size_t(id)]){map[size_t(id)]=order.size()+1;if(!order.push(id,problem))return false;}
  }
  if(!report.selected_leaves||report.selected_leaves>=source_leaves)return m.invalid(root,"chart-part root must exclude some Source taxa");
  if(report.selected_leaves>limits.max_part_leaves){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,report.selected_leaves,"chart-part leaf cap exhausted");}
  report.closure_complete=true;
  if(!m.take(source.nodes[root].genome.count,&report.emission_work)||!materialize_genome(source,root,genome,problem))return false;
  report.root_genome_entries=genome.size();graph_plan plan{};plan.nodes=report.selected_nodes+1;plan.edges=report.selected_edges+1;plan.mutations=plan.alleles=genome.size();
  if(plan.nodes>options.max_nodes||plan.edges>options.max_edges){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,plan.nodes,"chart-part output options cap exhausted");}
  if(!shape_text(source,source.reference_id,plan,m)||!shape_text(source,source.reference_sequence,plan,m))return false;
  for(const auto id:order){
   if(!m.take(1,&report.emission_work))return false;const auto& node=source.nodes[id];
   if(!shape_text(source,node.label,plan,m)||!shape_text(source,node.compat_sample,plan,m)||!m.add(plan.samples,node.sample_count)||!m.add(plan.annotations,node.annotation_count))return false;
   for(uint64_t j=0;j<node.sample_count;++j)if(!m.take(1,&report.emission_work)||!shape_text(source,source.samples[node.samples_begin+j],plan,m))return false;
   for(uint64_t j=0;j<node.annotation_count;++j)if(!m.take(1,&report.emission_work)||!shape_text(source,source.annotations[node.annotations_begin+j],plan,m))return false;
  }
  for(uint64_t id=0;id<source.edges.size();++id){
   if(!m.take(1,&report.emission_work))return false;const auto& edge=source.edges[id];if(!marked[size_t(edge.parent)])continue;
   if(!m.add(plan.mutations,edge.mutation_count))return false;
   for(uint64_t j=0;j<edge.mutation_count;++j){
    if(!m.take(1,&report.emission_work))return false;const auto& v=source.mutations[edge.mutation_begin+j];
    if(!m.add(plan.alleles,v.allele_count)||!shape_text(source,v.chromosome,plan,m))return false;
   }
  }
  if(!m.take(0)||!output.initialize(plan,options,problem))return false;
  output.root=0;output.format=source_format::native;output.nodes[0].kind=node_kind::ua;output.nodes[0].source_id=-1;
  part_emitter emit{source,output,m,report.emission_work,report.copy_bytes};
  if(!emit.text(source.reference_id,output.reference_id)||!emit.text(source.reference_sequence,output.reference_sequence))return false;
  auto& attachment=output.edges[0];attachment.source_id=-1;attachment.parent=0;attachment.child=map[size_t(root)];attachment.clade=0;attachment.mutation_count=genome.size();
  for(const auto& value:genome){
   if(!m.take(1,&report.emission_work))return false;
   if(value.position<=0||uint64_t(value.position)>source.reference_sequence.size||value.base<0||value.base>3)return m.invalid(root,"chart-part root genome entry invalid");
   const auto reference=concrete_base(source.strings[source.reference_sequence.offset+uint64_t(value.position-1)]);
   if(reference<0){report.stop=native_chart_part_stop::unsupported;return fail(problem,errc::unsupported,value.position,"chart-part root needs concrete reference");}
   auto& v=output.mutations[emit.mutation_at++];v.position=value.position;v.parent=v.reference=reference;v.has_reference=true;v.chromosome=output.reference_id;v.alleles_begin=emit.allele_at;v.allele_count=1;output.alleles[emit.allele_at++]=value.base;
  }
  for(const auto id:order)if(!emit.node(id,map[size_t(id)]))return false;
  uint64_t destination=1;
  for(uint64_t id=0;id<source.edges.size();++id){if(!m.take(1,&report.emission_work))return false;if(marked[size_t(source.edges[id].parent)]){if(!emit.edge(id,destination++,map))return false;}}
  if(emit.text_at!=plan.strings||emit.sample_at!=plan.samples||emit.annotation_at!=plan.annotations||emit.mutation_at!=plan.mutations||emit.allele_at!=plan.alleles||destination!=plan.edges)
   return m.invalid(root,"chart-part emitted shape differs from admitted plan");
  report.emitted=true;report.output_nodes=output.nodes.size();report.output_edges=output.edges.size();
  phase=clock_ns();const bool finalized=finalize_graph(output,options,problem);report.finalization_ns=clock_ns()-phase;if(!finalized||!m.take(0))return false;
  phase=clock_ns();const load_options local_validation{.memory=&query,.max_nodes=limits.max_part_nodes,.max_edges=limits.max_part_edges};
  report.validated=validate_semantics(output,local_validation,problem,&report.part_validation);report.part_validation_ns=clock_ns()-phase;
  if(!report.validated||!m.take(0))return false;
  for(const auto id:order){
   if(source.nodes[id].kind!=node_kind::leaf)continue;auto a=source.genome_storage.begin(source.nodes[id].genome);auto b=output.genome_storage.begin(output.nodes[map[size_t(id)]].genome);
   for(;;){if(!m.take(2,&report.emission_work))return false;genome_entry x{},y{};const bool ax=source.genome_storage.next(a,x),by=output.genome_storage.next(b,y);
    if(ax!=by||(ax&&(x.position!=y.position||x.base!=y.base)))return m.invalid(id,"chart-part leaf observation changed");if(!ax)break;}
  }
  buffer<uint64_t> fresh_nodes{*options.memory},fresh_edges{*options.memory};
  if(node_map){
   if(!m.take(output.nodes.size(),&report.map_work)||!fresh_nodes.resize(size_t(output.nodes.size()),problem))return false;fresh_nodes[0]=none;
   for(size_t k=0;k<order.size();++k){if(!m.take(1,&report.map_work))return false;fresh_nodes[k+1]=order[k];}
  }
  if(edge_map){
   if(!m.take(output.edges.size(),&report.map_work)||!fresh_edges.resize(size_t(output.edges.size()),problem))return false;fresh_edges[0]=none;uint64_t at=1;
   for(uint64_t id=0;id<source.edges.size();++id){if(!m.take(1,&report.map_work))return false;if(marked[size_t(source.edges[id].parent)])fresh_edges[size_t(at++)]=id;}
   if(at!=output.edges.size())return m.invalid(root,"chart-part edge-map shape differs");
  }
  uint64_t map_bytes{};
  if(!checked_add(fresh_nodes.size(),fresh_edges.size(),map_bytes)||!checked_mul(map_bytes,sizeof(uint64_t),map_bytes))return m.invalid(root,"chart-part map copy extent overflows");
  if(!m.add(report.copy_bytes,map_bytes,&report.map_work)||!m.take(0))return false;
  if(node_map){report.node_map_entries=fresh_nodes.size();*node_map=static_cast<buffer<uint64_t>&&>(fresh_nodes);}
  if(edge_map){report.edge_map_entries=fresh_edges.size();*edge_map=static_cast<buffer<uint64_t>&&>(fresh_edges);}
  report.maps_ready=true;report.completed=true;return true;
 }();
 if(!okay)diagnose(report.stop,problem);
 options.memory->note_copy(report.copy_bytes);report.output_current_bytes=options.memory->current();report.output_peak_bytes=options.memory->peak();
 report.query_exit_bytes=query.current();report.query_peak_bytes=query.peak();report.total_ns=clock_ns()-began;return okay;
}
}
bool extract_native_chart_part(const graph& source,uint64_t root,graph& output,const load_options& options,
 memory_budget& query,native_chart_part_extraction_limits limits,native_chart_part_extraction_report& report,
 error& problem,buffer<uint64_t>* node_map,buffer<uint64_t>* edge_map,ogi::stop_token stop) noexcept {
 return extract_part_impl(source,root,output,options,query,limits,report,problem,node_map,edge_map,stop,nullptr);
}
namespace native_context_detail {
bool extract_validated_chart_part(const graph& source,uint64_t root,graph& output,const load_options& options,
 memory_budget& query,native_chart_part_extraction_limits limits,const validation_metrics& validated,
 native_chart_part_extraction_report& report,error& problem,ogi::stop_token stop) noexcept {
 return extract_part_impl(source,root,output,options,query,limits,report,problem,nullptr,nullptr,stop,&validated);
}
}
bool summarize_native_chart_frontiers(const graph& local,const dag_fitch_chart& chart,native_chart_frontier_summary_limits limits,
 native_chart_frontier_summary& report,error& problem,ogi::stop_token stop) noexcept {
 if(!finite(limits.max_nodes)||!finite(limits.max_work))return fail(problem,errc::invalid_graph,0,"part summary needs finite caps");
 report={};problem={};report.attempted=true;report.nodes=local.nodes.size();const auto began=clock_ns();meter m{report.work,limits.max_work,report.stop,report.cancelled,problem,stop};
 const bool okay=[&]() noexcept {
  if(!m.take(0)||!chart.inspect(report.chart,problem))return false;
  if(local.nodes.size()>limits.max_nodes){report.stop=native_chart_part_stop::part_limit;return fail(problem,errc::resource_limit,local.nodes.size(),"part summary graph cap exhausted");}
  if(!report.chart.initialized||!chart.is_pattern_basis_for(local,local)){report.stop=native_chart_part_stop::unsupported;return fail(problem,errc::unsupported,0,"part summary has no initialized matching chart basis");}
  for(uint64_t id=0;id<local.nodes.size();++id){
   if(!m.take())return false;dag_fitch_chart_node_metrics row{};if(!chart.inspect_node(id,row,problem))return false;
   if(row.source_node!=id||row.is_ua!=(id==local.root))return m.invalid(id,"part summary chart coordinates disagree");
   if(row.is_ua)continue;++report.nonua_nodes;
   if(!row.frontier_started){++report.unstarted_nodes;continue;}
   ++report.started_nodes;if(row.frontier_complete)++report.complete_nodes;
   if(!m.add(report.frontier_rows,row.frontier_rows))return false;
   if(row.frontier_rows>report.max_frontier_rows)report.max_frontier_rows=row.frontier_rows;
   if(!row.frontier_rows){++report.started_zero_width_nodes;continue;}
   uint64_t width=row.frontier_rows,bin{};while(width>1){if(!m.take())return false;width>>=1;++bin;}++report.frontier_histogram[bin];
   native_chart_frontier_heavy value{id,row.frontier_rows,row.frontier_complete};uint64_t slot{};
   while(slot<report.heavy_count){if(!m.take())return false;const auto& old=report.heavy[slot];if(value.rows>old.rows||(value.rows==old.rows&&value.local_node<old.local_node))break;++slot;}
   if(slot==native_chart_part_capacity)continue;const auto last=report.heavy_count<native_chart_part_capacity?report.heavy_count:native_chart_part_capacity-1;
   for(uint64_t k=last;k>slot;--k){if(!m.take())return false;report.heavy[k]=report.heavy[k-1];}
   if(!m.take())return false;report.heavy[slot]=value;if(report.heavy_count<native_chart_part_capacity)++report.heavy_count;
  }
  report.all_nonua_frontiers_complete=report.complete_nodes==report.nonua_nodes;report.completed=true;return true;
 }();
 if(!okay)diagnose(report.stop,problem);report.total_ns=clock_ns()-began;return okay;
}
} // namespace ogi_phylo
