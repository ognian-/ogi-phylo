#include "native_grammar_literal_internal.hpp"

namespace ogi_phylo::native_literal_detail {
namespace {
bool empty_graph(const graph& g) noexcept {
  return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&
    !g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&!g.outgoing.size()&&!g.incoming.size()&&!g.topological.size();
}
bool valid_ref(native_grammar_literal_ref ref,uint64_t rows,const graph& g,work& w) noexcept {
  if((ref.current==none)==(ref.row==none))return w.invalid(0,"literal reference must have exactly one coordinate");
  if(ref.current!=none&&ref.current>=g.nodes.size())return w.invalid(ref.current,"literal Current reference absent");
  if(ref.row!=none&&ref.row>=rows)return w.invalid(ref.row,"literal row reference is not child-before-parent");return true;
}
struct child_order {const buffer<leaf_set_handle>& leaves;work& w;};
bool by_leaf(void* raw,uint64_t a,uint64_t b,int& order) noexcept {
  auto& c=*static_cast<child_order*>(raw);if(!c.w.take())return false;const auto x=c.leaves[a].id,y=c.leaves[b].id;
  order=x<y?-1:x>y?1:0;return true;
}
bool unite(leaf_set_handle a,leaf_set_handle b,leaf_set_handle& into,bool& overlap,work& w) noexcept {
  if(!w.take(2))return false;const auto before=w.f.sets.metrics().union_node_visits,began=clock_ns();
  const bool result=w.f.sets.unite(a,b,into,overlap,w.problem);
  const auto after=w.f.sets.metrics().union_node_visits;
  accumulate(w.f.metrics.set_node_visits,after==none||before==none||after<before?none:after-before);accumulate(w.f.metrics.set_ns,clock_ns()-began);return result;
}
bool row_partition(const shape& actual,uint64_t node,const native_grammar_literal_row& row,leaf_set_handle covered,
    const buffer<leaf_set_handle>& children,const buffer<uint64_t>& order,work& w) noexcept {
  if(!w.take())return false;if(actual.source->nodes[node].kind!=node_kind::inner||actual.leaves[node].id!=covered.id||actual.offsets[node+1]-actual.offsets[node]!=row.count)return false;
  for(uint64_t k=0;k<row.count;++k){if(!w.take())return false;if(actual.groups[actual.sorted[actual.offsets[node]+k]].leaves.id!=children[order[row.first+k]].id)return false;}return true;
}
struct added_edge {uint64_t parent{},child{},clade{},parent_state{},child_state{},mutation_begin{},mutation_count{};};
struct transition {int32_t position{},parent{},reference{},child{};};
template<class T> bool prefix(const table<T>& from,table<T>& into,memory_budget& memory,work& w) noexcept {
  if(from.size()>into.size())return w.invalid(0,"literal output prefix extent");
  for(uint64_t i=0;i<from.size();++i){if(!w.take())return false;into[i]=from[i];memory.note_copy(sizeof(T));}return true;
}
template<class T> bool fresh_ids(const table<T>& input,uint64_t count,int64_t& first,work& w) noexcept {
  int64_t maximum=-1;for(uint64_t i=0;i<input.size();++i){if(!w.take())return false;if(input[i].source_id>maximum)maximum=input[i].source_id;}
  const auto available=maximum<0?(uint64_t{1}<<63):uint64_t(INT64_MAX-maximum);
  if(count>available)return w.unsupported(count,"literal physical source IDs exhausted",native_grammar_literal_refusal::capacity);
  first=count?maximum+1:0;return true;
}
}
} // namespace ogi_phylo::native_literal_detail

namespace ogi_phylo {
using namespace native_literal_detail;
bool native_grammar_literal_preparation::build(const graph& current,const native_grammar_literal_view& view,
    graph& output,const load_options& options,memory_budget& query,native_grammar_literal_build_report& report,
    error& e,ogi::stop_token stop,uint64_t call) noexcept {
  report={};e={};if(!state_)return fail(e,errc::invalid_graph,0,"literal build needs prepared Current");auto& f=state_->value;
  // Raw descriptor storage-provider separation is a caller precondition: a
  // pointer/count borrow carries no provider identity. All known providers check.
  if(view.current!=&current||!call||!finite(query.limit())||!options.memory||!finite(options.memory->limit())||
    !finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256||
    options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
    &query==&f.owner||&query==current.memory||options.memory==&f.owner||options.memory==&query||options.memory==current.memory||
    &output==&current||!empty_graph(output)||(view.row_count&&!view.rows)||(view.child_count&&!view.children)||(view.witness_count&&!view.witnesses))
    return fail(e,errc::invalid_graph,0,"literal build needs a bounded resolved view and fresh distinct output");
  report.attempted=true;report.old_nodes=current.nodes.size();report.old_edges=current.edges.size();report.query_entry_bytes=query.current();
  const auto began=clock_ns(),before=f.metrics.work,oc=f.owner.tracked_copy_bytes(),qc=query.tracked_copy_bytes(),outc=options.memory->tracked_copy_bytes();
  const auto prior_sets=f.metrics.set_node_visits,prior_set_ns=f.metrics.set_ns;work w{f,e,stop,call,&report.refusal};
  struct footer {
    facts& f;work& w;native_grammar_literal_build_report& r;memory_budget& q;memory_budget& out;
    uint64_t began,before,oc,qc,outc,sets,set_ns;
    ~footer(){r.work=f.metrics.work-before;r.total_ns=clock_ns()-began;r.cancelled=w.cancelled;r.copy_bytes=copy_delta(f.owner,oc,q,qc);
      const auto now=out.tracked_copy_bytes();accumulate(r.copy_bytes,now==none||now<outc?none:now-outc);
      r.query_exit_bytes=q.current();r.query_peak_bytes=q.peak();r.output_current_bytes=out.current();r.output_peak_bytes=out.peak();
      r.set_node_visits=f.metrics.set_node_visits==none||sets==none||f.metrics.set_node_visits<sets?none:f.metrics.set_node_visits-sets;
      r.set_ns=f.metrics.set_ns==none||set_ns==none||f.metrics.set_ns<set_ns?none:f.metrics.set_ns-set_ns;
      if(w.problem.code==errc::resource_limit&&!w.cancelled)r.refusal=native_grammar_literal_refusal::capacity;
      if(!r.completed)r.stop=w.reason!=native_grammar_patch_stop::none?w.reason:w.problem.code==errc::unsupported?native_grammar_patch_stop::unsupported:
        w.problem.code==errc::resource_limit?native_grammar_patch_stop::memory_limit:native_grammar_patch_stop::invalid;
      accumulate(f.metrics.build_calls,1);accumulate(f.metrics.build_work,r.work);accumulate(f.metrics.copy_bytes,r.copy_bytes);accumulate(f.metrics.total_ns,r.total_ns);}
  } observed{f,w,report,query,*options.memory,began,before,oc,qc,outc,prior_sets,prior_set_ns};
  if(!frame(current,f,w))return false;
  if(view.row_count>native_grammar_literal_max_rows||view.row_count>f.limits.max_plan_nodes||view.child_count>=f.limits.max_plan_edges)
    return w.capacity(view.row_count,"literal resolved inventory exceeds declared cap");
  uint64_t anchor_edge{};if(!checked_port(current,f,view.port,anchor_edge,w))return false;
  const auto parent=view.port.parent,anchor=view.port.anchor;report.parent=parent;report.clade=view.port.clade;report.old_root=anchor;
  buffer<uint8_t> forbidden{query};if(!ancestors(current,parent,forbidden,query,w))return false;
  for(uint64_t i=0;i<view.witness_count;++i){if(!w.take())return false;const auto& witness=view.witnesses[i];bool present{};
    if(!edge_present(current,witness.parent,witness.child,witness.clade,present,w))return false;
    if(!present)return w.unsupported(i,"literal required witness tuple absent",native_grammar_literal_refusal::incompatible_region);}
  if(!valid_ref(view.root,view.row_count,current,w))return false;
  buffer<leaf_set_handle> row_leaves{query},child_leaves{query};buffer<uint64_t> order{query};buffer<uint8_t> reached{query};
  if(!w.take(view.row_count+view.child_count)||!row_leaves.resize(view.row_count,e)||!child_leaves.resize(view.child_count,e)||
    !order.resize(view.child_count,e)||!reached.resize(view.row_count,e))return false;
  uint64_t cursor{};
  for(uint64_t i=0;i<view.row_count;++i){if(!w.take())return false;const auto& row=view.rows[i];
    if(row.first!=cursor||!row.count||row.count>view.child_count-cursor)return w.invalid(i,"literal row child extent has gap/overlap");
    for(uint64_t k=0;k<row.count;++k){if(!w.take())return false;const auto at=cursor+k;const auto ref=view.children[at];
      if(!valid_ref(ref,i,current,w))return false;leaf_set_handle leaves{};
      if(ref.current!=none){if(forbidden[ref.current])return w.unsupported(ref.current,"literal child is a forbidden ancestor",native_grammar_literal_refusal::forbidden_ancestor);leaves=f.actual.leaves[ref.current];}
      else leaves=row_leaves[ref.row];if(!leaves.count)return w.invalid(i,"literal child coverage is empty");
      child_leaves[at]=leaves;order[at]=at;leaf_set_handle combined{};bool overlap{};
      if(!unite(row_leaves[i],leaves,combined,overlap,w))return false;if(overlap)return w.invalid(i,"literal child groups overlap");row_leaves[i]=combined;
    }
    child_order sorted{child_leaves,w};if(!ogi::fallible_sort_u64(order.data()+cursor,size_t(row.count),by_leaf,&sorted))return false;
    cursor+=row.count;
  }
  if(cursor!=view.child_count)return w.invalid(cursor,"literal descriptor has unused child references");
  const auto root_leaves=view.root.current!=none?f.actual.leaves[view.root.current]:row_leaves[view.root.row];
  if(root_leaves.id!=f.actual.leaves[anchor].id)return w.invalid(0,"literal descriptor root changes port coverage");
  if(view.root.current!=none&&forbidden[view.root.current])return w.unsupported(view.root.current,"literal root is a forbidden ancestor",native_grammar_literal_refusal::forbidden_ancestor);
  buffer<uint64_t> stack{query};if(view.root.row!=none&&!stack.push(view.root.row,e))return false;
  while(!stack.empty()){const auto row=stack[stack.size()-1];stack.pop();if(reached[row])continue;if(!w.take())return false;reached[row]=1;
    const auto& r=view.rows[row];for(uint64_t k=0;k<r.count;++k){if(!w.take())return false;const auto ref=view.children[r.first+k];if(ref.row!=none&&!stack.push(ref.row,e))return false;}}
  for(uint64_t i=0;i<view.row_count;++i){if(!w.take())return false;if(!reached[i])return w.invalid(i,"literal descriptor has unused rows");
    for(uint64_t j=0;j<i;++j){if(!w.take())return false;if(row_leaves[i].id!=row_leaves[j].id||view.rows[i].count!=view.rows[j].count)continue;bool same=true;
      for(uint64_t k=0;k<view.rows[i].count;++k){if(!w.take())return false;same&=child_leaves[order[view.rows[i].first+k]].id==child_leaves[order[view.rows[j].first+k]].id;}
      if(same)return w.unsupported(i,"literal resolved rows repeat a canonical identity",native_grammar_literal_refusal::repeated_literal_identity);}
  }
  buffer<added_edge> added{query};buffer<transition> transitions{query};uint64_t created{};
  for(uint64_t i=0;i<view.row_count;++i){const auto& row=view.rows[i];buffer<uint64_t> children{query},states{query};
    for(uint64_t k=0;k<row.count;++k){if(!w.take())return false;const auto ref=view.children[row.first+k];
      const auto id=ref.current!=none?ref.current:report.production_nodes[ref.row],state=id<current.nodes.size()?id:anchor;
      if(!children.push(id,e)||!states.push(state,e))return false;}
    uint64_t reuse=none;
    for(uint64_t id=0;id<current.nodes.size();++id){if(!w.take())return false;
      if(!row_partition(f.actual,id,row,row_leaves[i],child_leaves,order,w)){if(e.code!=errc::none)return false;continue;}bool same{};
      if(!same_genome(current,id,current,anchor,same,w))return false;if(!same)continue;
      if(reuse!=none)return w.unsupported(id,"literal ambiguous canonical collision",native_grammar_literal_refusal::source_canonical_duplicate);
      if(forbidden[id])return w.unsupported(id,"literal canonical reuse is a forbidden ancestor",native_grammar_literal_refusal::forbidden_ancestor);
      for(uint64_t k=0;k<row.count;++k){bool present=false;
        for(uint64_t g=f.actual.offsets[id];g<f.actual.offsets[id+1];++g){const auto& family=f.actual.groups[g];if(family.leaves.id!=child_leaves[row.first+k].id)continue;
          for(uint64_t j=0;j<family.count;++j){if(!w.take())return false;if(current.edges[current.outgoing[family.begin+j]].child==children[k])present=true;}}
        if(!present)return w.unsupported(id,"literal replay insufficient canonical collision",native_grammar_literal_refusal::insufficient_current_family);}
      reuse=id;
    }
    if(reuse!=none){report.production_nodes[i]=reuse;continue;}
    const auto node=current.nodes.size()+created++;report.production_nodes[i]=node;
    for(uint64_t k=0;k<row.count;++k)if(!w.take()||!added.push({node,children[k],k,anchor,states[k],0,0},e))return false;
  }
  report.production_count=view.row_count;
  const auto root=view.root.current!=none?view.root.current:report.production_nodes[view.root.row];bool attached{};
  if(root<current.nodes.size()&&!edge_present(current,parent,root,view.port.clade,attached,w))return false;
  auto completed=[&]() noexcept {report.root=root;report.completed=true;report.prefix_preserved=report.observations_preserved=report.single_port=report.canonical_keys_unique=true;
    report.old_parses_preserved=report.old_payload_preserved=report.acyclic=true;};
  if(attached){completed();return true;}
  report.attachment_edge=current.edges.size()+added.size();if(!w.take()||!added.push({parent,root,view.port.clade,parent,root<current.nodes.size()?root:anchor,0,0},e))return false;
  for(auto& edge:added){edge.mutation_begin=transitions.size();genome_difference_cursor it{};if(!w.take()||!current.genome_storage.begin_difference(current.nodes[edge.parent_state].genome,current.nodes[edge.child_state].genome,it,e))return false;
    for(;;){if(!w.take())return false;genome_difference d{};if(!current.genome_storage.next_difference(it,d))break;
      if(d.position<=0||uint64_t(d.position)>current.reference_sequence.size)return w.invalid(0,"literal transition coordinate invalid");
      const auto ref=base(current.strings[current.reference_sequence.offset+uint64_t(d.position-1)]),left=d.left_present?d.left_base:ref,right=d.right_present?d.right_base:ref;
      if(ref<0||left<0||left>3||right<0||right>3)return w.unsupported(0,"literal transition is not concrete",native_grammar_literal_refusal::unsupported_observation);
      if(left!=right&&!transitions.push({d.position,left,ref,right},e))return false;
    }edge.mutation_count=transitions.size()-edge.mutation_begin;
  }
  graph_plan allocation=current.plan;allocation.nodes=current.nodes.size();allocation.edges=current.edges.size();allocation.mutations=current.mutations.size();allocation.alleles=current.alleles.size();
  allocation.strings=current.strings.size();allocation.samples=current.samples.size();allocation.annotations=current.annotations.size();
  if(!checked_add(allocation.nodes,created,allocation.nodes)||!checked_add(allocation.edges,added.size(),allocation.edges)||
    !checked_add(allocation.mutations,transitions.size(),allocation.mutations)||!checked_add(allocation.alleles,transitions.size(),allocation.alleles))
    return fail(e,errc::overflow,0,"literal output extents overflow");
  if(allocation.nodes>smaller(options.max_nodes,f.limits.max_output_nodes)||allocation.edges>smaller(options.max_edges,f.limits.max_output_edges))
    return w.capacity(allocation.nodes,"literal output graph cap");
  int64_t node_id{},edge_id{};if(!fresh_ids(current.nodes,created,node_id,w)||!fresh_ids(current.edges,added.size(),edge_id,w)||!w.take(0)||!output.initialize(allocation,options,e))return false;
  auto& memory=*options.memory;
  if(!prefix(current.nodes,output.nodes,memory,w)||!prefix(current.edges,output.edges,memory,w)||!prefix(current.mutations,output.mutations,memory,w)||
    !prefix(current.alleles,output.alleles,memory,w)||!prefix(current.strings,output.strings,memory,w)||!prefix(current.samples,output.samples,memory,w)||!prefix(current.annotations,output.annotations,memory,w))return false;
  output.reference_id=current.reference_id;output.reference_sequence=current.reference_sequence;output.newick=current.newick;output.format=current.format;
  for(uint64_t n=0;n<current.nodes.size();++n){if(!w.take())return false;output.nodes[n].genome={};}
  for(uint64_t i=0;i<created;++i){if(!w.take())return false;auto n=current.nodes[anchor];n.source_id=node_id+int64_t(i);n.genome={};output.nodes[current.nodes.size()+i]=n;memory.note_copy(sizeof(node));}
  for(size_t i=0;i<transitions.size();++i){if(!w.take())return false;const auto& t=transitions[i];const auto at=current.mutations.size()+i,allele=current.alleles.size()+i;
    output.mutations[at]={.position=t.position,.parent=t.parent,.reference=t.reference,.has_reference=true,.alleles_begin=allele,.allele_count=1,.chromosome=current.reference_id};output.alleles[allele]=t.child;memory.note_copy(sizeof(mutation)+sizeof(int32_t));}
  for(size_t i=0;i<added.size();++i){if(!w.take())return false;const auto& a=added[i];
    output.edges[current.edges.size()+i]={.source_id=edge_id+int64_t(i),.parent=a.parent,.child=a.child,.clade=a.clade,.mutation_begin=current.mutations.size()+a.mutation_begin,.mutation_count=a.mutation_count,.weight=0};memory.note_copy(sizeof(edge));}
  auto phase=clock_ns();const bool finalized=finalize_graph(output,options,e);report.finalization_ns=clock_ns()-phase;if(!finalized||!w.take(0))return false;
  phase=clock_ns();const load_options checking{.memory=&query,.max_nodes=allocation.nodes,.max_edges=allocation.edges};
  const bool valid=validate_semantics(output,checking,e)&&validate_genome_consistency(output,checking,e);report.output_validation_ns=clock_ns()-phase;
  if(!valid||!w.take(0))return false;if(output.root!=current.root)return w.invalid(output.root,"literal changed ordinary UA root");
  for(uint64_t id=0;id<output.nodes.size();++id){bool same{};if(!same_genome(current,id<current.nodes.size()?id:anchor,output,id,same,w))return false;if(!same)return w.invalid(id,"literal changed anchored absolute genome");}
  report.output_nodes=allocation.nodes;report.output_edges=allocation.edges;report.added_nodes=created;report.added_edges=added.size();report.added_mutations=transitions.size();report.changed=true;completed();return true;
}
} // namespace ogi_phylo
