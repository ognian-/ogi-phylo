#include <larch3/dag_fitch_chart.hpp>
#include <larch3/dag_fitch_chart_extension.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include "sampling_plan.hpp"
#include "dag_fitch_chart_unit.hpp"
namespace matsen {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct chart_meter {
 dag_fitch_chart_metrics& m;const dag_fitch_chart_limits& limits;error& err;ogi::stop_token stop;
 bool take(uint64_t n=1) noexcept {
  if(stop.stop_requested()||(limits.interrupted&&limits.interrupted(limits.interruption_context))){m.cancelled=true;m.stop=dag_fitch_chart_stop::cancelled;m.status=dag_fitch_chart_status::incomplete;
   return fail(err,errc::unsupported,m.work,"native DAG chart cancelled");}
  if(n>limits.max_work-m.work){m.stop=dag_fitch_chart_stop::work_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
  m.work+=n;return true;
 }
};
bool sum(uint64_t& out,uint64_t n,error& err) noexcept {
 return checked_add(out,n,out)||fail(err,errc::overflow,0,"native DAG chart count overflow");
}
void record_copies(dag_fitch_chart_metrics& m,uint64_t ob,uint64_t oa,uint64_t sb,uint64_t sa) noexcept {
 uint64_t a{},delta{};
 if(ob==none||oa==none||sb==none||sa==none||oa<ob||sa<sb||
    !checked_add(oa-ob,sa-sb,delta)||!checked_add(m.copy_bytes,delta,a))m.copy_bytes=none;
 else m.copy_bytes=a;
}
uint64_t hash_step(uint64_t hash,uint64_t x) noexcept {
 for(unsigned i=0;i<8;++i){hash=(hash^(x&255))*1099511628211ULL;x>>=8;}return hash;
}
int base(uint8_t c) noexcept {
 switch(c){case 'A':case 'a':return 0;case 'C':case 'c':return 1;case 'G':case 'g':return 2;case 'T':case 't':return 3;default:return -1;}
}
bool valid_text(const graph& g,text_ref t) noexcept {return t.offset<=g.strings.size()&&t.size<=g.strings.size()-t.offset;}
text_ref name_of(const graph& g,const node& n) noexcept {return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;}
bool compare_text(const graph& a,text_ref x,const graph& b,text_ref y,int& out,chart_meter& w) noexcept {
 if(!valid_text(a,x)||!valid_text(b,y))return fail(w.err,errc::invalid_graph,0,"native DAG chart text range is invalid");
 const auto n=x.size<y.size?x.size:y.size;
 for(uint64_t i=0;i<n;++i){if(!w.take())return false;
 const auto p=a.strings[x.offset+i],q=b.strings[y.offset+i];
  if(p!=q){out=p<q?-1:1;return true;}}
 out=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct leaf_order {const graph& g;chart_meter& work;};
bool compare_leaf(void* raw,uint64_t a,uint64_t b,int& out) noexcept {
 auto& s=*static_cast<leaf_order*>(raw);return compare_text(s.g,name_of(s.g,s.g.nodes[a]),s.g,name_of(s.g,s.g.nodes[b]),out,s.work);
}
struct sparse_state {uint64_t leaf{};uint8_t state{};};
struct chart_pattern {uint64_t begin{},count{},weight{},hash{};uint8_t reference{};uint64_t representative_site{};};
struct chart_choice {uint64_t edge{},state{};};
struct boundary_counts {uint64_t masks[16]{};};
// A leaf refers to its original rank. An owned row is either a whole mask
// vector or a sorted slice of (pattern << 4 | mask) exceptions. Slices stay
// immutable through replacement and extension, including the empty slice.
struct chart_response {
 uint64_t begin{none},extent{none};
 bool leaf() const noexcept {return begin==none;}
 bool packed() const noexcept {return !leaf()&&extent!=none;}
};
struct chart_candidate {uint64_t source{},baseline{};chart_response response{};uint64_t choices_begin{},choice_count{},hash{},created{1};};
struct chart_votes {uint64_t frequency[4]{};uint8_t first{};};
// A 32-column block with a representative at offset b maps that site to
// FIRST + popcount(bits below b). Nonrepresentatives need no reverse map.
struct chart_rep_block {uint32_t first{},bits{};};
struct chart_frontier {uint64_t begin{},count{};};
struct chart_node_progress {
 uint64_t groups{},combinations{},deduplicated{},relaxed_inside{},coherent_inside{};
 bool started{},complete{},coherent_available{},active{},deterministic{},pending{},dirty{},force{},changed{};
};
}
struct dag_fitch_chart::state {
 const graph* source;const graph* observations;memory_budget* owner;dag_fitch_chart_limits limits;
 dag_fitch_chart_metrics m{};error last_error{};
 buffer<uint64_t> source_leaves,observation_leaves,leaf_rank,seed,active_nodes,active_rank,seed_nodes;
 buffer<uint8_t> terminal_masks;
 buffer<chart_pattern> patterns;buffer<sparse_state> sparse;buffer<boundary_counts> outside_counts;
 buffer<chart_candidate> candidates;buffer<chart_choice> choices;buffer<uint8_t> masks;buffer<chart_frontier> frontiers;
 buffer<chart_rep_block> representative;buffer<uint32_t> exceptions,active_exceptions;
 buffer<uint64_t> touched,child_cursors;buffer<chart_votes> votes;
 uint64_t default_gap{};bool active_packed{},needs_votes{};
 buffer<chart_node_progress> node_progress;buffer<chart_choice> active_options,active_picked;buffer<uint8_t> active_profile;
 buffer<uint64_t> active_offsets,active_digits,active_index;
 buffer<uint64_t> frontier_rows,active_old,active_low,active_high;buffer<uint8_t> new_edges;
 uint64_t seed_at{},full_at{},root_edge_at{},root_candidate_at{},relaxed_total{};bool active_ready{};
 dag_fitch_chart_phase event_phase{dag_fitch_chart_phase::unavailable};
 uint64_t best_edge{none},best_state{none},active_pivot{};bool repair_mode{},delta_cursor{},active_product{};
 state(const graph& s,const graph& o,memory_budget& memory,dag_fitch_chart_limits l,const dag_fitch_chart_boundary* boundary) noexcept:
  source{&s},observations{&o},owner{&memory},limits{l},source_leaves{memory},observation_leaves{memory},
  leaf_rank{memory},seed{memory},active_nodes{memory},active_rank{memory},seed_nodes{memory},terminal_masks{memory},patterns{memory},sparse{memory},outside_counts{memory},candidates{memory},choices{memory},masks{memory},frontiers{memory},
  representative{memory},exceptions{memory},active_exceptions{memory},touched{memory},child_cursors{memory},votes{memory},
  node_progress{memory},active_options{memory},active_picked{memory},active_profile{memory},active_offsets{memory},active_digits{memory},active_index{memory},frontier_rows{memory},active_old{memory},active_low{memory},active_high{memory},new_edges{memory}{
  limits.cancellation={};m.attempted=true;m.nodes=s.nodes.size();m.edges=s.edges.size();m.sites=o.reference_sequence.size;
  if(boundary){m.objective=dag_fitch_chart_objective::fixed_exterior_graft;m.outside_constant=boundary->outside_constant;
   m.boundary_columns=boundary->columns;relaxed_total=boundary->outside_constant;}
  m.first_parse_seed=!boundary&&l.first_parse_seed;m.singleton_reuse=!boundary&&l.singleton_reuse;m.unit_reductions=l.unit_reductions;
  m.relaxation=l.relaxation;
 }
 void report() noexcept {
  m.patterns=patterns.size();m.states=candidates.size();m.sparse_profile_bytes=exceptions.size()*sizeof(uint32_t);
  m.profile_bytes=masks.size()+m.sparse_profile_bytes;
  m.pattern_payload_bytes=patterns.size()*sizeof(chart_pattern);m.sparse_pattern_payload_bytes=sparse.size()*sizeof(sparse_state);
  m.boundary_payload_bytes=outside_counts.size()*sizeof(boundary_counts);
  m.terminal_mask_payload_bytes=terminal_masks.size();
  m.backpointer_bytes=choices.size()*sizeof(chart_choice);m.owner_current_bytes=owner->current();m.owner_peak_bytes=owner->peak();
  m.current_node=none;m.current_pattern=none;
  if(m.phase==dag_fitch_chart_phase::seed&&seed_at)m.current_node=seed_node(seed_at-1);
  if(m.phase==dag_fitch_chart_phase::frontier&&full_at)m.current_node=walk_node(full_at-1);
  if(m.phase==dag_fitch_chart_phase::root||m.phase==dag_fitch_chart_phase::seed_root)m.current_node=source->root;
  if(m.phase==dag_fitch_chart_phase::relaxation)m.current_pattern=m.bound_patterns_completed;
  m.terminal=m.phase==dag_fitch_chart_phase::complete||m.phase==dag_fitch_chart_phase::stopped;
  m.paused=m.initialized&&!m.terminal;
 }
 void diagnose(error& err) noexcept {
  if(m.stop!=dag_fitch_chart_stop::none)return;
  if(err.code==errc::resource_limit){m.stop=dag_fitch_chart_stop::memory_limit;m.status=dag_fitch_chart_status::incomplete;}
  else if(err.code==errc::unsupported){m.stop=dag_fitch_chart_stop::unsupported;m.status=dag_fitch_chart_status::unsupported;}
  else if(err.code!=errc::none){m.stop=dag_fitch_chart_stop::invalid;m.status=dag_fitch_chart_status::invalid;}
 }
 uint64_t walk_size() const noexcept {return m.profile_basis?active_nodes.size():source->topological.size();}
 uint64_t walk_node(uint64_t i) const noexcept {return m.profile_basis?active_nodes[size_t(i)]:source->topological[size_t(i)];}
 uint64_t seed_size() const noexcept {return m.first_parse_seed?seed_nodes.size():walk_size();}
 uint64_t seed_node(uint64_t i) const noexcept {return m.first_parse_seed?seed_nodes[size_t(i)]:walk_node(i);}
 bool terminal(uint64_t id) const noexcept {return leaf_rank[size_t(id)]!=none;}
 uint64_t plane_row(uint64_t id) const noexcept {return m.profile_basis?active_rank[size_t(id)]:id;}
 uint64_t frontier_state(chart_frontier f,uint64_t i) const noexcept {return frontier_rows[size_t(f.begin+i)];}
 bool structure(chart_meter&) noexcept;
 bool select_profiles(uint64_t,uint64_t,chart_meter&) noexcept;
 bool prepare_profiles(memory_budget&,chart_meter&,dag_fitch_chart_profile_basis) noexcept;
 bool profile(const graph&,buffer<uint64_t>&,chart_meter&) noexcept;
 bool prepare(memory_budget&,chart_meter&,const dag_fitch_chart_boundary*) noexcept;
 bool plan_seeds(memory_budget&,chart_meter&) noexcept;
 bool append_pattern(const sparse_state*,uint64_t,uint8_t,uint64_t,uint64_t,buffer<uint64_t>&,uint64_t&,chart_meter&) noexcept;
 bool leaf_mask(uint64_t rank,uint64_t pattern,uint8_t& mask,chart_meter& w) const noexcept {
  if(m.profile_basis){if(!w.take())return false;mask=terminal_masks[size_t(pattern*m.profile_terminals+rank)];return true;}
  const auto& p=patterns[pattern];uint64_t lo{},hi=p.count;
  while(lo<hi){if(!w.take())return false;
  const auto mid=lo+(hi-lo)/2;
   if(sparse[p.begin+mid].leaf<rank)lo=mid+1;else hi=mid;}
  if(!w.take())return false;
  mask=uint8_t(1u<<((lo<p.count&&sparse[p.begin+lo].leaf==rank)?sparse[p.begin+lo].state:p.reference));return true;
 }
 uint8_t reference_mask(uint64_t p) const noexcept {return uint8_t(1u<<patterns[p].reference);}
 // The dense fallback streams packed siblings in ascending pattern order.
 bool read_mask(uint64_t id,uint64_t pattern,uint8_t& mask,chart_meter& w,uint64_t& cursor) const noexcept {
  if(!w.take())return false;
  const auto row=candidates[id].response;
  if(row.leaf())return leaf_mask(row.extent,pattern,mask,w);
  if(!row.packed()){mask=masks[row.begin+pattern];return true;}
  mask=reference_mask(pattern);
  if(cursor<row.extent){
   if(!w.take())return false;
   const auto e=exceptions[row.begin+cursor];
   if((e>>4)==pattern){mask=uint8_t(e&15);++cursor;}
  }
  return true;
 }
 bool combination(chart_meter& w) noexcept {
  if(!w.take())return false;
  if(m.combinations==limits.max_combinations){m.stop=dag_fitch_chart_stop::combination_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
  ++m.combinations;return true;
 }
 bool retain(uint64_t,const chart_choice*,size_t,const buffer<uint8_t>&,uint64_t,uint64_t,bool,uint64_t&,chart_meter&,uint64_t alias=none) noexcept;
 bool combine(const chart_choice*,size_t,buffer<uint8_t>&,uint64_t&,uint64_t&,bool&,chart_meter&) noexcept;
 bool pack_terminal(uint64_t,chart_meter&) noexcept;
 bool append_exception(uint64_t,uint8_t,chart_meter&) noexcept;
 bool sparse_join(const chart_choice*,size_t,uint64_t&,bool&,chart_meter&) noexcept;
 bool finish_join(bool,uint64_t&,chart_meter&) noexcept;
 bool equal_response(uint64_t,bool&,chart_meter&) const noexcept;
 bool consider_root(uint64_t,uint64_t,chart_meter&) noexcept;
 bool seed_event(memory_budget&,chart_meter&) noexcept;
 bool relaxed_event(memory_budget&,chart_meter&) noexcept;
 bool setup_node(uint64_t,chart_meter&) noexcept;
 bool choose_delta_pivot(uint64_t,chart_meter&,bool&) noexcept;
 bool frontier_event(uint64_t,memory_budget&,chart_meter&) noexcept;
 bool next_frontier_node(chart_meter&) noexcept;
 bool step_event(memory_budget&,chart_meter&) noexcept;
 bool select_witness(memory_budget&,buffer<uint64_t>&,buffer<uint64_t>&,buffer<uint64_t>&,
     sampling_metrics*,chart_meter&) const noexcept;
 uint8_t mask_unmetered(chart_response,uint64_t,uint64_t&) const noexcept;
};
bool dag_fitch_chart::state::profile(const graph& g,buffer<uint64_t>& leaves,chart_meter& w) noexcept {
 if(!g.finalized||!g.memory||g.root>=g.nodes.size())return fail(w.err,errc::invalid_graph,0,"native DAG chart needs finalized graphs");
 const auto& ua=g.nodes[g.root];
 if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)
  return fail(w.err,errc::unsupported,0,"native DAG chart requires ordinary reference UA");
 for(uint64_t j=0;j<ua.outgoing_count;++j){if(!w.take())return false;
  if(g.edges[g.outgoing[ua.outgoing_begin+j]].clade)return fail(w.err,errc::unsupported,g.root,"native DAG chart UA needs one child group");}
 for(uint64_t i=0;i<g.reference_sequence.size;++i){if(!w.take())return false;
  if(base(g.strings[g.reference_sequence.offset+i])<0)return fail(w.err,errc::unsupported,i,"native DAG chart requires concrete ACGT reference");}
 for(uint64_t i=0;i<g.mutations.size();++i){if(!w.take())return false;
 const auto& v=g.mutations[i];
  if(v.allele_count!=1||v.alleles_begin>=g.alleles.size()||g.alleles[v.alleles_begin]<0||g.alleles[v.alleles_begin]>3)
   return fail(w.err,errc::unsupported,i,"native DAG chart requires singleton concrete records");}
 for(uint64_t i=0;i<g.nodes.size();++i){if(!w.take())return false;
 const auto& n=g.nodes[i];if(n.kind!=node_kind::leaf)continue;
  if(n.sample_count>1)return fail(w.err,errc::unsupported,i,"native DAG chart refuses condensed or multiple-name leaves");
  if(n.sample_count&&(n.samples_begin>=g.samples.size()||!g.samples[n.samples_begin].size||!valid_text(g,g.samples[n.samples_begin])))
   return fail(w.err,errc::unsupported,i,"native DAG chart leaf sample name is invalid");
  if(n.compat_sample_present&&(!n.compat_sample.size||!valid_text(g,n.compat_sample)))
   return fail(w.err,errc::unsupported,i,"native DAG chart leaf compatibility name is invalid");
  if(!n.sample_count&&!n.compat_sample_present)return fail(w.err,errc::unsupported,i,"native DAG chart leaf has no name");
  int cmp{};if(n.sample_count&&n.compat_sample_present){
   if(!compare_text(g,n.compat_sample,g,g.samples[n.samples_begin],cmp,w))return false;
   if(cmp)return fail(w.err,errc::unsupported,i,"native DAG chart leaf aliases conflict");}
  if(!leaves.push(i,w.err))return false;
  owner->note_copy(sizeof(uint64_t));
 }
 leaf_order order{g,w};if(!ogi::fallible_sort_u64(leaves.data(),leaves.size(),compare_leaf,&order))return false;
 for(size_t i=1;i<leaves.size();++i){int cmp{};
  if(!compare_text(g,name_of(g,g.nodes[leaves[i-1]]),g,name_of(g,g.nodes[leaves[i]]),cmp,w))return false;
  if(!cmp)return fail(w.err,errc::unsupported,i,"native DAG chart needs unique physical leaf names");}
 return !leaves.empty()||fail(w.err,errc::unsupported,0,"native DAG chart needs named leaves");
}
bool dag_fitch_chart::state::append_pattern(const sparse_state* row,uint64_t count,uint8_t reference,
 uint64_t hash,uint64_t representative_site,buffer<uint64_t>& index,uint64_t& retained,chart_meter& w) noexcept {
 if(index.empty()||patterns.size()+1>index.size()/2){
  const auto old=index.size();if(old>__SIZE_MAX__/2)return fail(w.err,errc::overflow,0,"chart pattern index overflow");
  buffer<uint64_t> grown{*owner};if(!grown.resize(old?old*2:16,w.err))return false;
  for(size_t i=0;i<patterns.size();++i){if(!w.take())return false;uint64_t at=patterns[i].hash&(grown.size()-1);
   while(grown[at]){if(!w.take())return false;
   at=(at+1)&(grown.size()-1);}grown[at]=i+1;}
  index=static_cast<buffer<uint64_t>&&>(grown);
 }
 uint64_t at=hash&(index.size()-1);
 while(index[at]){if(!w.take())return false;
 auto& p=patterns[index[at]-1];bool equal=p.reference==reference&&p.count==count;
  for(uint64_t j=0;equal&&j<count;++j){if(!w.take())return false;
  const auto& a=sparse[p.begin+j];equal=a.leaf==row[j].leaf&&a.state==row[j].state;}
  if(equal){if(!sum(p.weight,1,w.err))return false;retained=index[at]-1;return true;}
  at=(at+1)&(index.size()-1);
 }
 if(patterns.size()==limits.max_patterns){m.stop=dag_fitch_chart_stop::pattern_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
 chart_pattern p{sparse.size(),count,1,hash,reference,representative_site};
 for(uint64_t j=0;j<count;++j){if(!w.take()||!sparse.push(row[j],w.err))return false;
 owner->note_copy(sizeof(sparse_state));}
 if(!patterns.push(p,w.err))return false;
 owner->note_copy(sizeof(p));index[at]=patterns.size();retained=patterns.size()-1;return true;
}
bool dag_fitch_chart::state::structure(chart_meter& w) noexcept {
 if(!leaf_rank.resize(source->nodes.size(),w.err)||!seed.resize(source->nodes.size(),w.err)||!frontiers.resize(source->nodes.size(),w.err)||!node_progress.resize(source->nodes.size(),w.err))return false;
 node_progress[source->root].relaxed_inside=m.outside_constant;
 if(!sum(node_progress[source->root].relaxed_inside,m.profile_offset,w.err))return false;
 for(size_t i=0;i<leaf_rank.size();++i){leaf_rank[i]=none;seed[i]=none;node_progress[i].active=!m.profile_basis;
  const auto& n=source->nodes[i];uint64_t previous=none,alternatives{};
  const auto finish_group=[&]() noexcept {
   if(alternatives>m.max_group_alternatives)m.max_group_alternatives=alternatives;
   return alternatives<=1||sum(m.source_alternative_groups,1,w.err);
  };
  for(uint64_t j=0;j<n.outgoing_count;++j){if(!w.take())return false;
  const auto group=source->edges[source->outgoing[n.outgoing_begin+j]].clade;
   if(group!=previous){if(alternatives&&!finish_group())return false;
    ++node_progress[i].groups;previous=group;alternatives=0;}
   ++alternatives;}
  if(alternatives&&!finish_group())return false;
  const auto groups=node_progress[i].groups;
  if(i!=source->root&&groups&&groups!=2)needs_votes=true;
  if(groups>m.max_node_child_groups)m.max_node_child_groups=groups;
  if(!sum(m.source_child_groups,groups,w.err))return false;
 }
 return true;
}
bool dag_fitch_chart::state::select_profiles(uint64_t terminals,uint64_t entries,chart_meter& w) noexcept {
 const uint64_t classes=patterns.size();
 const bool packable=classes<=(uint64_t{1}<<28);
 m.sparse_profiles=limits.sparse_profiles&&packable;
 if(limits.sparse_profiles||!limits.adaptive_profiles)return true;
 if(!w.take())return false;
 m.adaptive_profiles=true;
 if(!packable||classes<sizeof(uint32_t)||!terminals||walk_size()<=terminals)return true;

 // At most half the packed break-even occupancy. Count one entry per
 // terminal and retained class, irrespective of its original multiplicity.
 uint64_t cells{};
 if(!checked_mul(terminals,classes,cells)||entries>cells/(2*sizeof(uint32_t)))return true;

 // Estimate one response per proper node, using mean terminal support for
 // internal rows. Dense terminals borrow their observations. Charge packed
 // rows for their extra terminal copies, directory and possible vote plane.
 // This comparison decides a representation, never memory admission. If a
 // forecast cannot be represented, leave the existing dense policy in place.
 const auto internal=walk_size()-terminals-1;
 uint64_t dense{},tips{},body{};
 if(!checked_mul(internal,classes,dense)||!checked_mul(entries,sizeof(uint32_t),tips))return true;
 const auto mean=tips/terminals+uint64_t(tips%terminals!=0);
 if(!checked_mul(internal,mean,body)||tips>=dense||body>=dense-tips)return true;
 const auto directory=m.profile_basis?0:((m.sites+31)/32)*sizeof(chart_rep_block);
 const auto workspace=(needs_votes||!m.unit_reductions)
   ?classes*sizeof(chart_votes)+((classes+63)/64)*sizeof(uint64_t):0;
 m.sparse_profiles=directory+workspace<dense-tips-body;
 return true;
}
bool dag_fitch_chart::state::plan_seeds(memory_budget& scratch,chart_meter& w) noexcept {
 if(m.first_parse_seed){
  const auto before=m.work;
  struct observe {uint64_t& result;const uint64_t& work;uint64_t before;~observe(){result=work-before;}} observed{m.seed_selection_work,m.work,before};
  buffer<uint8_t> selected{scratch,true};buffer<uint64_t> pending{scratch,true};
  if(!selected.resize(source->nodes.size(),w.err)||!w.take()||!pending.push(source->root,w.err))return false;
  scratch.note_copy(sizeof(uint64_t));
  uint64_t selected_count{};
  while(!pending.empty()){
   if(!w.take())return false;const auto id=pending[pending.size()-1];pending.pop();
   if(id>=source->nodes.size()||selected[size_t(id)])return fail(w.err,errc::invalid_graph,id,"chart first production is not a Source TREE");
   selected[size_t(id)]=1;++selected_count;if(terminal(id))continue;
   const auto& node=source->nodes[id];
   for(uint64_t at=0;at<node.outgoing_count;){
    if(!w.take())return false;const auto edge_id=source->outgoing[node.outgoing_begin+at];const auto& edge=source->edges[edge_id];
    if(!pending.push(edge.child,w.err))return false;
    scratch.note_copy(sizeof(uint64_t));
    ++at;while(at<node.outgoing_count&&source->edges[source->outgoing[node.outgoing_begin+at]].clade==edge.clade){if(!w.take())return false;++at;}
   }
  }
  for(const auto id:source_leaves){if(!w.take())return false;if(!selected[size_t(id)])return fail(w.err,errc::invalid_graph,id,"chart first Source TREE misses an original named leaf");}
  for(const auto id:source->topological){
   if(!w.take())return false;if(!selected[size_t(id)])continue;
   if(!seed_nodes.push(id,w.err))return false;owner->note_copy(sizeof(id));
  }
  if(seed_nodes.size()!=selected_count||seed_nodes.empty()||seed_nodes[0]!=source->root)
   return fail(w.err,errc::invalid_graph,0,"chart first Source TREE order is incomplete");
 }
 if(m.singleton_reuse){
  const auto before=m.work;
  struct observe {uint64_t& result;const uint64_t& work;uint64_t before;~observe(){result=work-before;}} observed{m.deterministic_work,m.work,before};
  for(size_t at=walk_size();at;--at){
   if(!w.take())return false;const auto id=walk_node(at-1);if(id==source->root)continue;
   const auto& node=source->nodes[id];auto& progress=node_progress[id];bool deterministic=terminal(id);
   if(!deterministic&&node.outgoing_count==progress.groups){
    deterministic=true;
    for(uint64_t j=0;j<node.outgoing_count;++j){if(!w.take())return false;
     const auto child=source->edges[source->outgoing[node.outgoing_begin+j]].child;
     if(!node_progress[child].deterministic)deterministic=false;
    }
   }
   progress.deterministic=deterministic;if(deterministic)++m.deterministic_nodes;
  }
 }
 if(!seed_size()||seed_size()>walk_size())return fail(w.err,errc::invalid_graph,0,"chart seed plan has an invalid extent");
 m.seed_planned_nodes=seed_size()-1;m.seed_skipped_nodes=walk_size()-seed_size();m.seed_plan_ready=true;
 seed_at=seed_size();full_at=walk_size();return true;
}
bool dag_fitch_chart::state::prepare(memory_budget& scratch_memory,chart_meter& w,const dag_fitch_chart_boundary* boundary) noexcept {
 if(!profile(*source,source_leaves,w)||!profile(*observations,observation_leaves,w))return false;
 int cmp{};
 if(!compare_text(*source,source->reference_id,*observations,observations->reference_id,cmp,w))return false;
 if(cmp)return fail(w.err,errc::unsupported,0,"native DAG chart reference identities differ");
 if(!compare_text(*source,source->reference_sequence,*observations,observations->reference_sequence,cmp,w))return false;
 if(cmp||source_leaves.size()!=observation_leaves.size())return fail(w.err,errc::unsupported,0,"native DAG chart observation universes differ");
 if(!structure(w))return false;
 for(size_t i=0;i<source_leaves.size();++i){const auto& a=source->nodes[source_leaves[i]];const auto& b=observations->nodes[observation_leaves[i]];
  if(!compare_text(*source,name_of(*source,a),*observations,name_of(*observations,b),cmp,w))return false;
  if(cmp)return fail(w.err,errc::unsupported,i,"native DAG chart named taxa differ");
  auto x=source->genome_storage.begin(a.genome),y=observations->genome_storage.begin(b.genome);
  for(;;){genome_entry p{},q{};if(!w.take(2))return false;
   const bool pa=source->genome_storage.next(x,p),qa=observations->genome_storage.next(y,q);
   if(pa!=qa||(pa&&(p.position!=q.position||p.base!=q.base)))return fail(w.err,errc::unsupported,i,"native DAG chart original leaf observations differ");
   if(!pa)break;
  }
  leaf_rank[source_leaves[i]]=i;
 }
 m.leaves=source_leaves.size();
 m.structural_metadata_ready=true;
 uint64_t relaxed_cells{};
 m.relaxed_plane_payload_available=checked_mul(source->nodes.size(),4,relaxed_cells)&&
  checked_mul(relaxed_cells,sizeof(uint64_t),m.relaxed_plane_payload_bytes);
 if(m.sites>uint64_t(__INT32_MAX__)||m.sites>=__SIZE_MAX__)return fail(w.err,errc::unsupported,m.sites,"native DAG chart reference coordinate extent unsupported");
 buffer<uint64_t> offsets{scratch_memory,true},cursor{scratch_memory,true};buffer<sparse_state> rows{scratch_memory,true};
 if(!offsets.resize(size_t(m.sites+1),w.err))return false;
 for(uint64_t leaf=0;leaf<m.leaves;++leaf){auto c=observations->genome_storage.begin(observations->nodes[observation_leaves[leaf]].genome);
  for(;;){if(!w.take())return false;
  genome_entry e{};if(!observations->genome_storage.next(c,e))break;
   if(e.position<=0||uint64_t(e.position)>m.sites||e.base<0||e.base>3)return fail(w.err,errc::invalid_graph,leaf,"native DAG chart leaf sparse state invalid");
   if(!sum(offsets[size_t(e.position)],1,w.err)||!sum(m.observation_entries,1,w.err))return false;
  }
 }
 for(uint64_t i=1;i<=m.sites;++i)if(!w.take()||!sum(offsets[i],offsets[i-1],w.err))return false;
 if(offsets[m.sites]>__SIZE_MAX__)return fail(w.err,errc::overflow,0,"chart sparse column extent overflows");
 if(!rows.resize(size_t(offsets[m.sites]),w.err)||!cursor.resize(size_t(m.sites),w.err))return false;
 for(uint64_t i=0;i<m.sites;++i)cursor[i]=offsets[i];
 for(uint64_t leaf=0;leaf<m.leaves;++leaf){auto c=observations->genome_storage.begin(observations->nodes[observation_leaves[leaf]].genome);
  for(;;){if(!w.take())return false;
  genome_entry e{};if(!observations->genome_storage.next(c,e))break;
   const auto at=cursor[size_t(e.position-1)]++;rows[size_t(at)]={leaf,uint8_t(e.base)};scratch_memory.note_copy(sizeof(sparse_state));
  }
 }
 buffer<uint64_t> index{*owner,true};
 for(uint64_t site=0;site<m.sites;++site){if(!w.take())return false;
  const auto ref=uint8_t(base(observations->strings[observations->reference_sequence.offset+site]));
  const auto begin=offsets[site],count=offsets[site+1]-begin;uint64_t hash=hash_step(1469598103934665603ULL,ref);
  for(uint64_t j=0;j<count;++j){if(!w.take())return false;
  hash=hash_step(hash,rows[begin+j].leaf);hash=hash_step(hash,rows[begin+j].state);}
  uint64_t retained{};
  if(!append_pattern(count?rows.data()+begin:nullptr,count,ref,hash,site+1,index,retained,w))return false;
  if(boundary){
   if(!w.take())return false;const auto outside=boundary->outside_masks[site];
   if(!outside||outside>15)return fail(w.err,errc::invalid_graph,site,"chart outside mask must be in1..15");
   if(outside_counts.size()<patterns.size()&&!outside_counts.push(boundary_counts{},w.err))return false;
   if(!sum(outside_counts[retained].masks[outside],1,w.err))return false;
   if(!(outside&(1u<<ref)))++default_gap;
  }
 }
 // Only representative coordinates become exceptions. All duplicates are
 // already accounted for by the class weight and exterior histogram.
 if(!select_profiles(m.leaves,sparse.size(),w))return false;
 if(m.sparse_profiles){
  if(!representative.resize(size_t((m.sites+31)/32),w.err))return false;
  for(size_t p=0;p<patterns.size();++p){
   if(!w.take())return false;
   const auto site=patterns[p].representative_site-1;
   auto& block=representative[site/32];
   if(!block.bits)block.first=uint32_t(p);
   block.bits|=uint32_t{1}<<(site%32);
  }
 }
 // Compressed terminals can own a row too, at most one byte per class.
 const auto seed_rows=source->nodes.size()-1-(m.sparse_profiles?0:m.leaves);
 m.seed_mask_payload_upper_available=checked_mul(seed_rows,patterns.size(),m.seed_mask_payload_upper);
 m.pattern_descriptors_ready=true;m.boundary_ready=boundary!=nullptr;
 if(!plan_seeds(scratch_memory,w))return false;
 m.initialized=true;m.status=dag_fitch_chart_status::ready;m.phase=dag_fitch_chart_phase::seed;return true;
}
bool dag_fitch_chart::state::prepare_profiles(memory_budget& scratch_memory,chart_meter& w,dag_fitch_chart_profile_basis input) noexcept {
 m.first_parse_seed=false;m.singleton_reuse=false;
 if(!source->finalized||!source->memory||source->root>=source->nodes.size())return fail(w.err,errc::invalid_graph,0,"chart profile Source is unavailable");
 const auto& ua=source->nodes[source->root];
 if(ua.kind!=node_kind::ua||ua.genome.id||ua.genome.count||!ua.outgoing_count)return fail(w.err,errc::unsupported,source->root,"chart profiles require ordinary reference UA");
 for(uint64_t j=0;j<ua.outgoing_count;++j){if(!w.take())return false;if(source->edges[source->outgoing[ua.outgoing_begin+j]].clade)return fail(w.err,errc::unsupported,source->root,"chart profile UA needs one child group");}
 if(!structure(w))return false;
 const auto n=source->nodes.size();for(const auto& node:source->nodes){if(!w.take())return false;if(node.kind==node_kind::leaf&&!sum(m.leaves,1,w.err))return false;}
 if(m.sites>uint64_t(__INT32_MAX__)||m.sites>=__SIZE_MAX__)return fail(w.err,errc::unsupported,m.sites,"chart profile reference extent unsupported");
 buffer<uint8_t> selected{scratch_memory,true},reached{scratch_memory,true},frozen{scratch_memory,true};
 buffer<uint64_t> pending{scratch_memory,true};
 if(!selected.resize(n,w.err)||!reached.resize(n,w.err)||!frozen.resize(n,w.err)||!active_rank.resize(n,w.err))return false;
 for(size_t i=0;i<input.active_count;++i){
  if(!w.take())return false;const auto id=input.active_nodes[i];
  if(id>=n||selected[size_t(id)])return fail(w.err,errc::invalid_graph,i,"chart active Source IDs are invalid/duplicate");
  selected[size_t(id)]=1;
 }
 if(input.active_nodes[0]!=source->root)return fail(w.err,errc::invalid_graph,0,"chart active order must begin at Source UA");
 size_t next{};
 for(auto id:source->topological){if(!w.take())return false;if(selected[size_t(id)]){
  if(next>=input.active_count||input.active_nodes[next]!=id)return fail(w.err,errc::invalid_graph,next,"chart active order must be Source topological subsequence");++next;
 }}
 if(next!=input.active_count)return fail(w.err,errc::invalid_graph,next,"chart active order is incomplete");
 for(size_t i=0;i<input.terminal_count;++i){
  if(!w.take())return false;const auto id=input.terminal_nodes[i];
  if(id>=n||id==source->root||!selected[size_t(id)]||leaf_rank[size_t(id)]!=none)return fail(w.err,errc::invalid_graph,i,"chart terminals must be distinct active non-UA nodes");
  leaf_rank[size_t(id)]=i;
 }
 reached[size_t(source->root)]=1;
 for(size_t i=0;i<input.active_count;++i){
  if(!w.take())return false;const auto id=input.active_nodes[i];const auto& node=source->nodes[id];
  if(!reached[size_t(id)])return fail(w.err,errc::invalid_graph,id,"chart active node lies below cut or is disconnected");
  active_rank[size_t(id)]=active_nodes.size();
  if(!active_nodes.push(id,w.err))return false;owner->note_copy(sizeof(id));node_progress[size_t(id)].active=true;
  if(terminal(id))continue;
  if(node.kind==node_kind::leaf)return fail(w.err,errc::invalid_graph,id,"chart active leaf lacks terminal profile");
  for(uint64_t j=0;j<node.outgoing_count;++j){if(!w.take())return false;const auto child=source->edges[source->outgoing[node.outgoing_begin+j]].child;
   if(!selected[size_t(child)])return fail(w.err,errc::invalid_graph,child,"chart active child is omitted");reached[size_t(child)]=1;if(!sum(m.active_source_edges,1,w.err))return false;
  }
 }
 for(size_t t=0;t<input.terminal_count;++t){
  const auto root=input.terminal_nodes[t];if(!pending.push(root,w.err))return false;
  while(!pending.empty()){
   if(!w.take())return false;const auto id=pending[pending.size()-1];pending.pop();
   if(frozen[size_t(id)]||(id!=root&&selected[size_t(id)]))return fail(w.err,errc::invalid_graph,id,"chart fixed capsule overlaps another region");
   frozen[size_t(id)]=1;const auto& node=source->nodes[id];uint64_t previous=none;
   for(uint64_t j=0;j<node.outgoing_count;++j){
    if(!w.take())return false;const auto& edge=source->edges[source->outgoing[node.outgoing_begin+j]];
    if(edge.clade==previous)return fail(w.err,errc::unsupported,id,"chart fixed capsule contains Source alternatives");
    previous=edge.clade;if(!pending.push(edge.child,w.err))return false;
   }
  }
 }
 for(uint64_t id=0;id<n;++id){if(!w.take())return false;if(!selected[size_t(id)]&&!frozen[size_t(id)])return fail(w.err,errc::invalid_graph,id,"chart active cut leaves uncovered Source nodes");}
 m.active_source_nodes=active_nodes.size();m.profile_terminals=input.terminal_count;m.structural_metadata_ready=true;
 uint64_t cells{};m.relaxed_plane_payload_available=checked_mul(walk_size(),4,cells)&&checked_mul(cells,sizeof(uint64_t),m.relaxed_plane_payload_bytes);
 for(size_t p=0;p<input.pattern_count;++p){
  if(!w.take())return false;const auto& row=input.patterns[p];
  if(p==limits.max_patterns){m.stop=dag_fitch_chart_stop::pattern_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
  if(row.pattern!=p||!row.weight||row.weight==none||!row.representative_site||row.representative_site>m.sites||row.reference>3||
     row.reference!=uint8_t(base(source->strings[source->reference_sequence.offset+row.representative_site-1])))
   return fail(w.err,errc::invalid_graph,p,"chart profile pattern descriptor is invalid");
  if(!sum(m.profile_columns,row.weight,w.err))return false;
  if(m.profile_columns>m.sites)return fail(w.err,errc::invalid_graph,p,"chart profile weights exceed original columns");
  const chart_pattern pattern{0,0,row.weight,0,row.reference,row.representative_site};
  if(!patterns.push(pattern,w.err))return false;owner->note_copy(sizeof(pattern));
 }
 uint64_t entries{};
 for(uint64_t cell=0;cell<input.mask_count;++cell){if(!w.take())return false;const auto mask=input.masks[cell];
  if(!mask||mask>15)return fail(w.err,errc::invalid_graph,cell,"chart terminal mask must be1..15");
  if(limits.adaptive_profiles&&!limits.sparse_profiles){
   if(!w.take())return false;
   entries+=mask!=reference_mask(cell/input.terminal_count);
  }
  if(!terminal_masks.push(mask,w.err))return false;owner->note_copy(sizeof(mask));
 }
 if(!select_profiles(input.terminal_count,entries,w))return false;
 const auto seed_rows=walk_size()-1-(m.sparse_profiles?0:input.terminal_count);
 m.seed_mask_payload_upper_available=checked_mul(seed_rows,patterns.size(),m.seed_mask_payload_upper);
 m.pattern_descriptors_ready=m.profile_basis_ready=true;
 if(!plan_seeds(scratch_memory,w))return false;
 m.initialized=true;m.status=dag_fitch_chart_status::ready;m.phase=dag_fitch_chart_phase::seed;
 return true;
}
bool dag_fitch_chart::state::append_exception(uint64_t p,uint8_t mask,chart_meter& w) noexcept {
 if(mask==reference_mask(p))return true;
 if(!w.take()||!active_exceptions.push((uint32_t(p)<<4)|mask,w.err))return false;
 owner->note_copy(sizeof(uint32_t));return true;
}
bool dag_fitch_chart::state::pack_terminal(uint64_t rank,chart_meter& w) noexcept {
 active_exceptions.clear();
 const auto limit=patterns.size()/sizeof(uint32_t);
 if(m.profile_basis){
  for(uint64_t p=0;p<patterns.size()&&active_exceptions.size()<=limit;++p){
   uint8_t mask{};
   if(!leaf_mask(rank,p,mask,w)||!append_exception(p,mask,w))return false;
  }
 }else{
  const auto& leaf=observations->nodes[observation_leaves[rank]];
  auto cursor=observations->genome_storage.begin(leaf.genome);
  // Genome cursors visit increasing coordinates, the same order used to
  // assign pattern IDs on the first occurrence of an observation column.
  while(active_exceptions.size()<=limit){
   genome_entry e{};if(!w.take())return false;
   if(!observations->genome_storage.next(cursor,e))break;
   if(!w.take())return false;
   const auto site=size_t(e.position-1);
   const auto& block=representative[site/32];
   const auto bit=uint32_t{1}<<(site%32);
   if(block.bits&bit){
    const auto p=block.first+uint32_t(__builtin_popcount(block.bits&(bit-1)));
    if(!append_exception(p,uint8_t(1u<<e.base),w))return false;
   }
  }
 }
 active_packed=active_exceptions.size()<=limit;
 return true;
}
bool dag_fitch_chart::state::sparse_join(const chart_choice* picked,size_t count,
 uint64_t& baseline,bool& share,chart_meter& w) noexcept {
 const auto first=candidates[picked[0].state].response;
 if(m.unit_reductions&&count==2){
  const auto second=candidates[picked[1].state].response;
  uint64_t i{},j{};
  while(i<first.extent||j<second.extent){
   if(!w.take(6))return false;
   const auto left=i<first.extent?uint64_t(exceptions[first.begin+i]):none;
   const auto right=j<second.extent?uint64_t(exceptions[second.begin+j]):none;
   const auto p=(left<right?left:right)>>4;
   auto a=reference_mask(p),b=a;
   if((left>>4)==p){a=uint8_t(left&15);++i;}
   if((right>>4)==p){b=uint8_t(right&15);++j;}
   uint8_t mask{};uint64_t delta{};
   if(!dag_fitch_chart_unit::binary_masks(a,b,mask,delta,w.err))return false;
   if(delta&&!sum(baseline,patterns[p].weight,w.err))return false;
   if(!append_exception(p,mask,w))return false;
   share=share&&mask==a;
   ++m.binary_join_patterns;++m.sparse_join_patterns;
  }
 }else{
  // Start every touched pattern with one reference vote per child. A
  // nondefault reply replaces that vote by one vote for each allowed base.
  // Never resolve an n-ary production by a sequence of binary joins.
  if(!votes.resize(patterns.size(),w.err)||!touched.resize((patterns.size()+63)/64,w.err))return false;
  for(size_t j=0;j<count;++j){
   const auto child=candidates[picked[j].state].response;
   if(!w.take())return false;
   for(uint64_t i=0;i<child.extent;++i){
    if(!w.take(6))return false;
    const auto entry=exceptions[child.begin+i],p=entry>>4;
    const auto mask=uint8_t(entry&15),ref=patterns[p].reference;
    auto& v=votes[p];auto& word=touched[p/64];const auto bit=uint64_t{1}<<(p%64);
    if(!(word&bit)){word|=bit;v={};v.frequency[ref]=count;v.first=reference_mask(p);}
    if(!j)v.first=mask;
    --v.frequency[ref];
    for(unsigned k=0;k<4;++k)v.frequency[k]+=bool(mask&(1u<<k));
   }
  }
  for(size_t i=0;i<touched.size();++i){
   if(!w.take())return false;
   auto& word=touched[i];
   while(word){
    if(!w.take(9))return false;
    const auto p=i*64+size_t(__builtin_ctzll(word));word&=word-1;
    const auto& v=votes[p];
    uint64_t maximum{};uint8_t mask{};
    for(unsigned k=0;k<4;++k)if(v.frequency[k]>maximum)maximum=v.frequency[k];
    for(unsigned k=0;k<4;++k)if(v.frequency[k]==maximum)mask=uint8_t(mask|(1u<<k));
    uint64_t weighted{};
    if(!checked_mul(uint64_t(count)-maximum,patterns[p].weight,weighted))
     return fail(w.err,errc::overflow,p,"native DAG chart weighted score overflows");
    if(!sum(baseline,weighted,w.err)||!append_exception(p,mask,w))return false;
    share=share&&mask==v.first;++m.sparse_join_patterns;
   }
  }
 }
 ++m.sparse_join_products;return true;
}
bool dag_fitch_chart::state::finish_join(bool sparse_input,uint64_t& hash,chart_meter& w) noexcept {
 // Decide storage by the resulting support alone. This makes the index key
 // canonical even when a mixed/dense join and a sparse join produce a tie.
 active_packed=active_exceptions.size()<=patterns.size()/sizeof(uint32_t);
 if(active_packed){
  if(!sparse_input)++m.dense_to_sparse;
  hash=1469598103934665603ULL;
  for(const auto e:active_exceptions){if(!w.take())return false;hash=hash_step(hash,e);}
 }else if(sparse_input){
  if(!active_profile.resize(patterns.size(),w.err))return false;
  size_t cursor{};
  for(size_t p=0;p<patterns.size();++p){
   if(!w.take(2))return false;
   auto mask=reference_mask(p);
   if(cursor<active_exceptions.size()&&(active_exceptions[cursor]>>4)==p)
    mask=uint8_t(active_exceptions[cursor++]&15);
   active_profile[p]=mask;hash=hash_step(hash,mask);
  }
  ++m.sparse_to_dense;
 }
 return true;
}
bool dag_fitch_chart::state::equal_response(uint64_t id,bool& equal,chart_meter& w) const noexcept {
 const auto row=candidates[id].response;
 if(active_packed){
  equal=row.packed()&&row.extent==active_exceptions.size();
  for(uint64_t i=0;equal&&i<row.extent;++i){
   if(!w.take())return false;
   equal=exceptions[row.begin+i]==active_exceptions[i];
  }
 }else{
  uint64_t cursor{};
  for(uint64_t p=0;equal&&p<patterns.size();++p){uint8_t mask{};
   if(!read_mask(id,p,mask,w,cursor))return false;
   equal=mask==active_profile[p];
  }
 }
 return true;
}
bool dag_fitch_chart::state::combine(const chart_choice* picked,size_t count,buffer<uint8_t>& profile,
 uint64_t& baseline,uint64_t& hash,bool& share,chart_meter& w) noexcept {
 baseline=0;hash=1469598103934665603ULL;share=count!=0;
 if(!combination(w))return false;
 active_packed=false;active_exceptions.clear();
 bool packed=m.sparse_profiles&&count!=0;
 for(size_t j=0;j<count;++j){
  if(!w.take())return false;
  const auto& child=candidates[picked[j].state];
  if(!sum(baseline,child.baseline,w.err))return false;
  packed=packed&&child.response.packed();
 }
 if(packed)return sparse_join(picked,count,baseline,share,w)&&finish_join(true,hash,w);
 if(!profile.resize(patterns.size(),w.err))return false;
 ++m.dense_join_products;
 const auto limit=patterns.size()/sizeof(uint32_t);
 if(m.unit_reductions&&count==2){
  uint64_t i{},j{};
  for(uint64_t p=0;p<patterns.size();++p){
   uint8_t a{},b{},mask{};uint64_t delta{};
   if(!read_mask(picked[0].state,p,a,w,i)||!read_mask(picked[1].state,p,b,w,j)||!w.take(3)||
      !dag_fitch_chart_unit::binary_masks(a,b,mask,delta,w.err))return false;
   if(delta&&!sum(baseline,patterns[p].weight,w.err))return false;
   profile[p]=mask;share=share&&mask==a;hash=hash_step(hash,mask);
   if(m.sparse_profiles&&active_exceptions.size()<=limit&&!append_exception(p,mask,w))return false;
   if(!sum(m.binary_join_patterns,1,w.err))return false;
  }
  return !m.sparse_profiles||finish_join(false,hash,w);
 }
 uint64_t unused{};
 if(m.sparse_profiles){child_cursors.clear();if(!child_cursors.resize(count,w.err))return false;}
 for(uint64_t p=0;p<patterns.size();++p){uint64_t frequency[4]{};uint8_t first{};
  for(size_t j=0;j<count;++j){uint8_t mask{};
   if(!read_mask(picked[j].state,p,mask,w,m.sparse_profiles?child_cursors[j]:unused)||!w.take(4))return false;
   if(!j)first=mask;
   for(unsigned k=0;k<4;++k)frequency[k]+=bool(mask&(1u<<k));}
  uint64_t maximum{};for(unsigned k=0;k<4;++k)if(frequency[k]>maximum)maximum=frequency[k];
  uint8_t mask{};for(unsigned k=0;k<4;++k)if(frequency[k]==maximum)mask=uint8_t(mask|(1u<<k));
  if(!w.take(4))return false;
  uint64_t weighted{};
  if(!checked_mul(uint64_t(count)-maximum,patterns[p].weight,weighted))
   return fail(w.err,errc::overflow,p,"native DAG chart weighted score overflows");
  if(!sum(baseline,weighted,w.err))return false;
  profile[p]=mask;share=share&&mask==first;hash=hash_step(hash,mask);
  if(m.sparse_profiles&&active_exceptions.size()<=limit&&!append_exception(p,mask,w))return false;
 }
 return !m.sparse_profiles||finish_join(false,hash,w);
}
bool dag_fitch_chart::state::retain(uint64_t node_id,const chart_choice* picked,size_t count,const buffer<uint8_t>& profile,
 uint64_t baseline,uint64_t hash,bool share,uint64_t& id,chart_meter& w,uint64_t alias) noexcept {
 const bool fresh=id==none;
 if(fresh&&candidates.size()==limits.max_states){m.stop=dag_fitch_chart_stop::state_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
 chart_candidate c{};c.source=node_id;c.baseline=baseline;c.hash=hash;c.choices_begin=choices.size();c.choice_count=count;c.created=m.extension.generation;
 if(!fresh)c.response=candidates[id].response;
 else if(alias!=none)c.response=candidates[alias].response;
 else if(share)c.response=candidates[picked[0].state].response;
 else {
  if(terminal(node_id)&&m.sparse_profiles&&!pack_terminal(leaf_rank[node_id],w))return false;
  if(active_packed){
   c.response={exceptions.size(),active_exceptions.size()};
   for(const auto e:active_exceptions){
    if(!w.take()||!exceptions.push(e,w.err))return false;
    owner->note_copy(sizeof(e));
   }
  }else if(terminal(node_id))c.response={none,leaf_rank[node_id]};
  else {
   c.response={masks.size(),none};
   for(size_t p=0;p<profile.size();++p){
    if(!w.take()||!masks.push(profile[p],w.err))return false;
    owner->note_copy(sizeof(uint8_t));
   }
  }
 }
 for(size_t j=0;j<count;++j){if(!w.take()||!choices.push(picked[j],w.err))return false;
 owner->note_copy(sizeof(chart_choice));}
 if(!w.take())return false;
 if(fresh){const auto at=candidates.size();if(!candidates.push(c,w.err))return false;
 id=at;}
 else candidates[id]=c;
 owner->note_copy(sizeof(c));return true;
}
bool dag_fitch_chart::state::consider_root(uint64_t edge_id,uint64_t candidate,chart_meter& w) noexcept {
 if(!combination(w))return false;
 const auto row=candidates[candidate].response;
 uint64_t gap=row.packed()?default_gap:0,cursor{};
 const auto count=row.packed()?row.extent:patterns.size();
 for(uint64_t i=0;i<count;++i){
  uint64_t p=i;uint8_t mask{};
  if(row.packed()){
   if(!w.take())return false;
   const auto e=exceptions[row.begin+i];p=e>>4;mask=uint8_t(e&15);
  }else if(!read_mask(candidate,p,mask,w,cursor))return false;
  if(m.objective==dag_fitch_chart_objective::reference_ua){
   if(!(mask&(1u<<patterns[p].reference))&&!sum(gap,patterns[p].weight,w.err))return false;
  }else{
   if(!w.take(row.packed()?30:15))return false;
   for(unsigned outside=1;outside<16;++outside){
    const auto weight=outside_counts[p].masks[outside];
    if(row.packed()&&!(reference_mask(p)&outside))gap-=weight;
    if(!(mask&outside)&&!sum(gap,weight,w.err))return false;
   }
  }
 }
 uint64_t total=candidates[candidate].baseline;if(!sum(total,gap,w.err)||!sum(total,m.outside_constant,w.err)||!sum(total,m.profile_offset,w.err))return false;
 if(best_state==none||total<m.best_score){best_edge=edge_id;best_state=candidate;m.best_score=total;m.closure_gap=gap;m.witness_available=!m.extension.pending;}
 return true;
}
dag_fitch_chart::~dag_fitch_chart(){reset();}
void dag_fitch_chart::reset() noexcept {
 if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
 if(incarnation_)incarnation_=incarnation_==none?0:incarnation_+1;
}
bool dag_fitch_chart::initialize(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,dag_fitch_chart_metrics& out,error& err,uint64_t max_call_work) noexcept {
 return initialize_impl(source,observations,owner,scratch_memory,limits,nullptr,out,err,max_call_work);
}
bool dag_fitch_chart::initialize(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,dag_fitch_chart_boundary boundary,
 dag_fitch_chart_metrics& out,error& err) noexcept {
 return initialize_impl(source,observations,owner,scratch_memory,limits,&boundary,out,err);
}
bool dag_fitch_chart::initialize_profiles(const graph& source,memory_budget& owner,memory_budget& scratch,
 dag_fitch_chart_limits limits,dag_fitch_chart_profile_basis input,dag_fitch_chart_metrics& out,error& err) noexcept {
 out=dag_fitch_chart_metrics{};err={};out.attempted=true;out.profile_basis=true;out.profile_offset=input.fixed_offset;
 const auto finite=[](uint64_t n) noexcept {return n&&n!=none;};uint64_t cells{};
 if(!incarnation_||state_||&owner==&scratch||&owner==source.memory||&scratch==source.memory||
    !finite(limits.max_work)||!finite(limits.max_combinations)||!finite(limits.max_states)||!finite(limits.max_patterns)||!finite(limits.max_nodes)||!finite(limits.max_edges)||
    !input.active_nodes||!input.active_count||input.active_count>source.nodes.size()||!input.terminal_nodes||!input.terminal_count||input.terminal_count>=input.active_count||
    (input.pattern_count&&!input.patterns)||input.fixed_offset==none||!checked_mul(input.pattern_count,input.terminal_count,cells)||cells!=input.mask_count||cells>__SIZE_MAX__||(cells&&!input.masks)){
  out.status=dag_fitch_chart_status::invalid;out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"chart profiles need finite caps, fresh distinct providers and bounded input arrays");
 }
 if(source.nodes.size()>limits.max_nodes||source.edges.size()>limits.max_edges){out.status=dag_fitch_chart_status::unsupported;out.stop=dag_fitch_chart_stop::unsupported;
  return fail(err,errc::resource_limit,0,"chart profile Source exceeds graph caps");}
 void* allocation=owner.allocate(sizeof(state),err);
 if(!allocation){out.status=dag_fitch_chart_status::incomplete;out.stop=dag_fitch_chart_stop::memory_limit;return false;}
 memory_=&owner;state_=::new(allocation) state{source,source,owner,limits,nullptr};auto& s=*state_;
 s.m.profile_basis=true;s.m.profile_offset=input.fixed_offset;s.relaxed_total=input.fixed_offset;
 s.m.first_parse_seed=false;s.m.singleton_reuse=false;
 const auto oc=owner.tracked_copy_bytes(),qc=scratch.tracked_copy_bytes(),before=s.m.work;bool valid{};
 {const auto began=clock_ns();const load_options options{.memory=&scratch,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
  valid=validate_semantics(source,options,err);s.m.validation_ns=clock_ns()-began;
 }
 if(valid){chart_meter w{s.m,s.limits,err,limits.cancellation};valid=s.prepare_profiles(scratch,w,input);}
 s.m.preparation_work=s.m.work-before;s.diagnose(err);
 if(!s.m.initialized){s.m.phase=dag_fitch_chart_phase::stopped;s.last_error=err;}
 record_copies(s.m,oc,owner.tracked_copy_bytes(),qc,scratch.tracked_copy_bytes());
 s.report();out=s.m;
 return valid||(err.code==errc::none&&s.m.status==dag_fitch_chart_status::incomplete);
}
bool dag_fitch_chart::initialize_impl(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,const dag_fitch_chart_boundary* boundary,
 dag_fitch_chart_metrics& out,error& err,uint64_t max_call_work) noexcept {
 out={};err={};out.attempted=true;
 if(boundary){out.objective=dag_fitch_chart_objective::fixed_exterior_graft;out.outside_constant=boundary->outside_constant;out.boundary_columns=boundary->columns;
  if(boundary->outside_constant==none||boundary->columns!=observations.reference_sequence.size||
     (boundary->columns&&!boundary->outside_masks)){
   out.status=dag_fitch_chart_status::invalid;out.stop=dag_fitch_chart_stop::invalid;
   return fail(err,errc::invalid_graph,0,"native DAG chart boundary extent/constant is invalid");
  }
 }
 const auto finite=[](uint64_t n) noexcept {return n&&n!=none;};
 if(!incarnation_||state_||&owner==&scratch_memory||&owner==source.memory||&owner==observations.memory||
    &scratch_memory==source.memory||&scratch_memory==observations.memory){
  out.status=dag_fitch_chart_status::invalid;out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart needs a fresh owner and distinct providers");}
 if(!finite(limits.max_work)||!finite(limits.max_combinations)||!finite(limits.max_states)||!finite(limits.max_patterns)||
    !finite(limits.max_nodes)||!finite(limits.max_edges)){
  out.status=dag_fitch_chart_status::invalid;out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart needs positive finite limits");}
 if(source.nodes.size()>limits.max_nodes||observations.nodes.size()>limits.max_nodes||
    source.edges.size()>limits.max_edges||observations.edges.size()>limits.max_edges){
  out.status=dag_fitch_chart_status::unsupported;out.stop=dag_fitch_chart_stop::unsupported;
  return fail(err,errc::resource_limit,0,"native DAG chart input exceeds captured graph caps");}
 void* allocation=owner.allocate(sizeof(state),err);
 if(!allocation){out.status=dag_fitch_chart_status::incomplete;out.stop=dag_fitch_chart_stop::memory_limit;return false;}
 memory_=&owner;state_=::new(allocation) state{source,observations,owner,limits,boundary};auto& s=*state_;
 const auto owner_copies=owner.tracked_copy_bytes(),scratch_copies=scratch_memory.tracked_copy_bytes();
 const auto work_before=s.m.work;bool valid{};
 {
  const auto began=clock_ns();load_options options{.memory=&scratch_memory,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
  valid=validate_semantics(source,options,err)&&(&source==&observations||validate_semantics(observations,options,err));
  s.m.validation_ns=clock_ns()-began;
 }
 if(valid){auto call_limits=s.limits;if(max_call_work!=none&&max_call_work<call_limits.max_work)call_limits.max_work=max_call_work;
  chart_meter w{s.m,call_limits,err,limits.cancellation};valid=s.prepare(scratch_memory,w,boundary);}
 s.m.preparation_work=s.m.work-work_before;s.diagnose(err);
 if(!s.m.initialized){s.m.phase=dag_fitch_chart_phase::stopped;s.last_error=err;}
 record_copies(s.m,owner_copies,owner.tracked_copy_bytes(),scratch_copies,scratch_memory.tracked_copy_bytes());
 s.report();out=s.m;
 return valid||(err.code==errc::none&&s.m.status==dag_fitch_chart_status::incomplete);
}
bool dag_fitch_chart::extend_source(const graph& enlarged,memory_budget& scratch,
 dag_fitch_chart_extension_limits mapping_limits,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop,uint64_t max_call_work,
 dag_fitch_chart_extension_observer observer) noexcept {
 if(!state_){out=dag_fitch_chart_metrics{};return fail(err,errc::invalid_graph,0,"chart extension needs a completed owner");}
 auto& s=*state_;s.m.extension.adopted=false;out=s.m;err={};
 const auto finite=[](uint64_t n) noexcept{return n&&n!=none;};
 if(!s.m.completed||!s.m.optimal||s.m.extension.pending||s.m.profile_basis||s.m.objective!=dag_fitch_chart_objective::reference_ua)
  return fail(err,errc::unsupported,0,"chart extension needs a completed ordinary reference-UA frontier");
 if(!enlarged.finalized||!enlarged.memory||&scratch==memory_||&scratch==s.source->memory||&scratch==s.observations->memory||
    &scratch==enlarged.memory||memory_==enlarged.memory||!finite(mapping_limits.max_nodes)||!finite(mapping_limits.max_edges)||!finite(mapping_limits.max_work))
  return fail(err,errc::invalid_graph,0,"chart extension needs finite caps and distinct Source/mapping ownership");
 if(enlarged.nodes.size()>s.limits.max_nodes||enlarged.edges.size()>s.limits.max_edges)
  return fail(err,errc::resource_limit,0,"chart extension exceeds captured graph caps");
 auto operation=s.m;if(!sum(operation.extension.attempts,1,err))return false;
 const auto oc=memory_->tracked_copy_bytes(),qc=scratch.tracked_copy_bytes();
 struct footer {
  state& s;dag_fitch_chart_metrics& operation;dag_fitch_chart_metrics& out;error& problem;memory_budget& owner;memory_budget& scratch;
  uint64_t oc,qc;bool adopted{};
  ~footer(){
   if(!adopted){
    if(operation.stop==dag_fitch_chart_stop::work_limit&&problem.code==errc::none)
     fail(problem,errc::resource_limit,operation.work,"chart extension staging exhausted captured WORK");
    s.m.work=operation.work;s.m.validation_ns=operation.validation_ns;s.m.extension=operation.extension;s.m.extension.adopted=false;}
   record_copies(s.m,oc,owner.tracked_copy_bytes(),qc,scratch.tracked_copy_bytes());s.report();out=s.m;
  }
 } observed{s,operation,out,err,*memory_,scratch,oc,qc};
 auto call_limits=s.limits;
 if(max_call_work!=none&&max_call_work<call_limits.max_work-operation.work)call_limits.max_work=operation.work+max_call_work;
 chart_meter work{operation,call_limits,err,stop};
 if(operation.work==call_limits.max_work)return fail(err,errc::resource_limit,operation.work,"chart extension has no remaining call WORK");
 if(mapping_limits.max_nodes>s.limits.max_nodes)mapping_limits.max_nodes=s.limits.max_nodes;
 if(mapping_limits.max_edges>s.limits.max_edges)mapping_limits.max_edges=s.limits.max_edges;
 if(mapping_limits.max_work>call_limits.max_work-operation.work)mapping_limits.max_work=call_limits.max_work-operation.work;
 dag_fitch_chart_extension mapping;dag_fitch_chart_extension_report mapped{};
 const bool checked=mapping.initialize(*s.source,enlarged,*memory_,scratch,mapping_limits,mapped,err,stop);
 if(mapped.work>call_limits.max_work-operation.work)return fail(err,errc::invalid_graph,0,"chart mapper exceeded its captured allowance");
 operation.work+=mapped.work;if(!sum(operation.extension.mapping_work,mapped.work,err))return false;
 if(!checked_add(operation.validation_ns,mapped.validation_ns,operation.validation_ns))operation.validation_ns=none;
 if(!checked)return false;const auto map=mapping.view();
 if(!mapping.is_for(*s.source,enlarged)||map.old_nodes!=s.source->nodes.size()||map.old_edges!=s.source->edges.size())
  return fail(err,errc::invalid_graph,0,"chart extension mapping has another Source generation");
 // Staging below performs no mutation of retained rows or Source binding.
 buffer<chart_frontier> next_frontiers{*memory_};buffer<chart_node_progress> next_progress{*memory_};
 buffer<uint64_t> next_leaf_rank{*memory_},next_seed{*memory_},next_rows{*memory_},inverse{scratch,true};
 buffer<uint8_t> next_edges{*memory_,true};
 const auto metadata_before=operation.work;
 struct phase_footer {uint64_t& result;uint64_t& current;uint64_t before;bool active{true};
  void close() noexcept {if(active){if(!checked_add(result,current-before,result))result=none;active=false;}}~phase_footer(){close();}
 } metadata{operation.extension.metadata_work,operation.work,metadata_before};
 if(!next_frontiers.resize(size_t(map.new_nodes),err)||!next_progress.resize(size_t(map.new_nodes),err)||
    !next_leaf_rank.resize(size_t(map.new_nodes),err)||!next_seed.resize(size_t(map.new_nodes),err)||
    !inverse.resize(size_t(map.new_nodes),err)||!next_edges.resize(size_t(map.new_edges),err))return false;
 uint64_t next_generation{};
 if(!checked_add(operation.extension.generation,1,next_generation)||next_generation==none)
  return fail(err,errc::overflow,0,"chart extension generation overflows");
 for(uint64_t id=0;id<map.new_nodes;++id){
  if(!work.take())return false;inverse[size_t(id)]=none;next_leaf_rank[size_t(id)]=next_seed[size_t(id)]=none;
  auto& p=next_progress[size_t(id)];p.active=true;p.groups=map.new_group_offsets[id+1]-map.new_group_offsets[id];
  p.force=map.new_node_preimages[id]!=1;p.dirty=map.new_node_changed[id]||p.force;p.pending=p.dirty;
 }
 for(uint64_t id=0;id<map.old_nodes;++id){if(!work.take())return false;
  const auto destination=map.nodes[id];if(destination>=map.new_nodes)return fail(err,errc::invalid_graph,id,"chart extension node map exceeds its Source");
  if(map.new_node_preimages[destination]==1){inverse[size_t(destination)]=id;scratch.note_copy(sizeof(id));}
 }
 for(uint64_t edge=0;edge<map.new_edges;++edge){if(!work.take())return false;next_edges[size_t(edge)]=1;}
 for(uint64_t edge=0;edge<map.old_edges;++edge){if(!work.take())return false;
  if(map.edges[edge]>=map.new_edges)return fail(err,errc::invalid_graph,edge,"chart extension edge map exceeds its Source");
  next_edges[size_t(map.edges[edge])]=0;
 }
 uint64_t source_groups{},alternative_groups{},max_width{},max_groups{};
 for(uint64_t id=0;id<map.new_nodes;++id){
  if(!work.take())return false;auto& p=next_progress[size_t(id)];auto& f=next_frontiers[size_t(id)];f.begin=next_rows.size();
  if(!sum(source_groups,p.groups,err))return false;if(p.groups>max_groups)max_groups=p.groups;
  const auto old=inverse[size_t(id)];
  if(old!=none){
   const auto previous=s.frontiers[size_t(old)];const auto& prior=s.node_progress[size_t(old)];
   if(old!=s.source->root&&(!prior.complete||!previous.count))return fail(err,errc::invalid_graph,old,"completed chart has an open retained frontier");
   p.coherent_inside=prior.coherent_inside;p.coherent_available=prior.coherent_available;p.started=prior.started;
   memory_->note_copy(sizeof(prior.coherent_inside)+sizeof(prior.coherent_available)+sizeof(prior.started));
   for(uint64_t j=0;j<previous.count;++j){if(!work.take())return false;const auto row=s.frontier_state(previous,j);
    if(!next_rows.push(row,err))return false;memory_->note_copy(sizeof(row));++f.count;
   }
  }
  const auto& node=enlarged.nodes[id];
  for(uint64_t at=0;at<node.outgoing_count;){const auto group=enlarged.edges[enlarged.outgoing[node.outgoing_begin+at]].clade;uint64_t width{};
   do {if(!work.take())return false;const auto edge=enlarged.outgoing[node.outgoing_begin+at];
    if(next_edges[size_t(edge)])p.dirty=p.pending=true;++width;++at;
   }while(at<node.outgoing_count&&enlarged.edges[enlarged.outgoing[node.outgoing_begin+at]].clade==group);
   if(width>max_width)max_width=width;if(width>1&&!sum(alternative_groups,1,err))return false;
  }
 }
 for(uint64_t rank=0;rank<s.source_leaves.size();++rank){
  if(!work.take())return false;const auto id=map.nodes[s.source_leaves[size_t(rank)]];
  if(enlarged.nodes[id].kind!=node_kind::leaf||next_leaf_rank[size_t(id)]!=none)
   return fail(err,errc::invalid_graph,id,"chart extension changed original named-leaf ranks");
  next_leaf_rank[size_t(id)]=rank;
 }
 for(uint64_t id=0;id<map.new_nodes;++id){if(!work.take())return false;
  if(enlarged.nodes[id].kind==node_kind::leaf&&(next_leaf_rank[size_t(id)]==none||!next_frontiers[size_t(id)].count))
   return fail(err,errc::invalid_graph,id,"chart extension introduced another original terminal");
 }
 // Invalidate the full possible ancestor closure before any row can improve.
 next_progress[size_t(enlarged.root)].pending=true;
 for(size_t at=enlarged.topological.size();at;--at){if(!work.take())return false;
  const auto id=enlarged.topological[at-1];if(!next_progress[size_t(id)].pending)continue;
  const auto& node=enlarged.nodes[id];for(uint64_t j=0;j<node.incoming_count;++j){if(!work.take())return false;
   const auto parent=enlarged.edges[enlarged.incoming[node.incoming_begin+j]].parent;next_progress[size_t(parent)].pending=true;
  }
 }
 for(const auto& row:s.candidates){if(!work.take())return false;if(row.source>=map.old_nodes)
  return fail(err,errc::invalid_graph,row.source,"retained chart row has another Source");}
 for(const auto& choice:s.choices){if(!work.take())return false;if(choice.edge>=map.old_edges||choice.state>=s.candidates.size())
  return fail(err,errc::invalid_graph,choice.edge,"retained chart choice has another Source");}
 uint64_t affected{},reused{},folded{};
 for(uint64_t id=0;id<map.new_nodes;++id){if(!work.take())return false;auto& p=next_progress[size_t(id)];
  p.complete=!p.pending;if(p.pending)++affected;else ++reused;if(map.new_node_preimages[id]>1)++folded;
 }
 uint64_t remap_cells{},remap_bytes{},next_applied{};const bool rebind=s.observations==s.source;
 if(!checked_add(s.candidates.size(),s.choices.size(),remap_cells)||!checked_add(remap_cells,s.source_leaves.size(),remap_cells)||
    (rebind&&!checked_add(remap_cells,s.observation_leaves.size(),remap_cells))||!checked_mul(remap_cells,sizeof(uint64_t),remap_bytes)||
    !checked_add(operation.extension.applied,1,next_applied))return fail(err,errc::overflow,0,"chart extension remap accounting overflows");
 metadata.close();if(!work.take(remap_cells)||!sum(operation.extension.remap_work,remap_cells,err))return false;
 // Complete WORK/checking/allocation admission precedes this atomic handoff.
 for(auto& row:s.candidates)row.source=map.nodes[row.source];
 for(auto& choice:s.choices)choice.edge=map.edges[choice.edge];
 for(auto& id:s.source_leaves)id=map.nodes[id];
 if(rebind)for(auto& id:s.observation_leaves)id=map.nodes[id];
 memory_->note_copy(remap_bytes);
 operation.extension.previous_nodes=s.m.nodes;operation.extension.previous_edges=s.m.edges;
 operation.extension.previous_value=s.m.best_score;operation.extension.previous_value_available=s.m.witness_available;
 operation.extension.adopted=operation.extension.pending=true;operation.extension.applied=next_applied;
 operation.extension.generation=next_generation;operation.extension.affected_nodes=affected;operation.extension.reused_nodes=reused;operation.extension.folded_nodes=folded;
 operation.extension.repaired_nodes=operation.extension.unchanged_nodes=operation.extension.new_rows=operation.extension.cheaper_rows=0;
 operation.extension.evaluated_products=operation.extension.skipped_products=0;
 operation.extension.observations_rebound=rebind;operation.extension.relaxed_invalidated=true;
 operation.nodes=map.new_nodes;operation.edges=map.new_edges;operation.completed_nodes=reused;operation.bound_patterns_completed=0;
 operation.completed=operation.optimal=operation.witness_available=operation.lower_bound_available=operation.relaxation_complete=false;
 operation.best_score=operation.lower_bound=operation.relaxed_lower_bound=operation.closure_gap=0;
 operation.first_parse_value_available=operation.seed_plan_ready=false;operation.seed_planned_nodes=operation.seed_skipped_nodes=0;
 operation.status=dag_fitch_chart_status::ready;operation.stop=dag_fitch_chart_stop::none;operation.cancelled=false;
 operation.phase=operation.relaxation?dag_fitch_chart_phase::relaxation:dag_fitch_chart_phase::frontier;
 operation.source_child_groups=source_groups;operation.source_alternative_groups=alternative_groups;
 operation.max_group_alternatives=max_width;operation.max_node_child_groups=max_groups;
 const auto seed_rows=map.new_nodes-1-(operation.sparse_profiles?0:operation.leaves);
 operation.seed_mask_payload_upper_available=checked_mul(seed_rows,s.patterns.size(),operation.seed_mask_payload_upper);
 uint64_t cells{};operation.relaxed_plane_payload_available=checked_mul(map.new_nodes,4,cells)&&checked_mul(cells,sizeof(uint64_t),operation.relaxed_plane_payload_bytes);
 s.frontiers=static_cast<buffer<chart_frontier>&&>(next_frontiers);s.node_progress=static_cast<buffer<chart_node_progress>&&>(next_progress);
 s.leaf_rank=static_cast<buffer<uint64_t>&&>(next_leaf_rank);s.seed=static_cast<buffer<uint64_t>&&>(next_seed);
 s.frontier_rows=static_cast<buffer<uint64_t>&&>(next_rows);s.new_edges=static_cast<buffer<uint8_t>&&>(next_edges);
 s.seed_nodes.clear();s.active_options.clear();s.active_picked.clear();s.active_profile.clear();s.active_offsets.clear();s.active_digits.clear();s.active_index.clear();s.active_old.clear();s.active_low.clear();s.active_high.clear();
 s.source=&enlarged;if(rebind)s.observations=&enlarged;s.m=operation;s.last_error={};s.repair_mode=true;
 s.seed_at=0;s.full_at=map.new_nodes;s.root_edge_at=s.root_candidate_at=s.relaxed_total=0;s.best_edge=s.best_state=none;s.active_ready=s.active_product=s.delta_cursor=false;
 observed.adopted=true;
 if(observer.adopted)observer.adopted(observer.context,enlarged,map);
 err={};return true;
}
bool dag_fitch_chart::inspect(dag_fitch_chart_metrics& out,error& err) const noexcept {
 if(!state_)return fail(err,errc::invalid_graph,0,"native DAG chart is unavailable");
 out=state_->m;err={};return true;
}
bool dag_fitch_chart::is_pattern_basis_for(const graph& source,const graph& observations) const noexcept {
 return is_graph_basis_for(source,observations)&&state_->m.objective==dag_fitch_chart_objective::reference_ua&&!state_->m.profile_basis&&state_->m.pattern_descriptors_ready;
}
bool dag_fitch_chart::is_graph_basis_for(const graph& source,const graph& observations) const noexcept {
 return state_&&state_->source==&source&&state_->observations==&observations;
}
bool dag_fitch_chart::copy_patterns(uint64_t first,dag_fitch_chart_pattern_descriptor* cells,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.pattern_descriptors_ready||first>state_->patterns.size()||(!cells&&capacity))
  return fail(err,errc::invalid_graph,first,"chart original pattern page is unavailable");
 const auto& s=*state_;const auto remaining=s.patterns.size()-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto pattern=first+i;const auto& p=s.patterns[pattern];
  cells[i]={pattern,p.representative_site,p.weight,p.reference};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::seed_witness(memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop) noexcept {
 if(!state_||!state_->m.initialized)return fail(err,errc::invalid_graph,0,"native DAG chart is not initialized");
 auto& s=*state_;out=s.m;err={};
 if(s.m.extension.pending)return fail(err,errc::resource_limit,s.m.work,"chart repair has no new seed witness");
 if(s.m.witness_available){out=s.m;err={};return true;}
 if(s.m.seeded_nodes>=s.seed_size())return fail(err,errc::invalid_graph,0,"native DAG chart seed cursor is invalid");
 // Exactly one event for every unseeded non-UA node plus UA closure. advance
 // may stop earlier at a captured cap; never spend a relaxation/frontier event.
 return advance(s.seed_size()-s.m.seeded_nodes,scratch_memory,out,err,stop);
}
bool dag_fitch_chart::solve(memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 if(!state_||!state_->m.initialized)return fail(err,errc::invalid_graph,0,"native DAG chart is not initialized");
 const auto before=state_->m.work;
 do {const auto paid=state_->m.work-before;const auto remaining=max_call_work==none?none:paid<max_call_work?max_call_work-paid:0;
  if(!advance(state_->limits.max_combinations,scratch_memory,out,err,stop,remaining))return false;
 }while(!state_->m.terminal);
 return true;
}
bool dag_fitch_chart::advance(uint64_t quota,memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop,uint64_t max_call_work) noexcept {
 if(!state_)return fail(err,errc::invalid_graph,0,"native DAG chart is unavailable");
 auto& s=*state_;out=s.m;err={};
 if(!quota)return true;
 if(quota==none||&scratch_memory==memory_||&scratch_memory==s.source->memory||&scratch_memory==s.observations->memory)
  return fail(err,errc::invalid_graph,0,"native DAG chart advance needs finite quota and distinct scratch");
 if(s.m.terminal){err=s.last_error;return err.code==errc::none;}
 if(!s.m.initialized)return fail(err,errc::invalid_graph,0,"native DAG chart is not initialized");
 if(!sum(s.m.advances,1,err))return false;
 s.m.quota_reached=false;
 const auto before=s.m.work,oc=memory_->tracked_copy_bytes(),qc=scratch_memory.tracked_copy_bytes();
 auto call_limits=s.limits;
 if(max_call_work!=none&&max_call_work<call_limits.max_work-s.m.work)call_limits.max_work=s.m.work+max_call_work;
 const bool repairing=s.m.extension.pending;chart_meter w{s.m,call_limits,err,stop};uint64_t closed{};
 while(closed<quota&&s.m.phase!=dag_fitch_chart_phase::complete&&s.m.phase!=dag_fitch_chart_phase::stopped){
  const auto phase_before=s.m.work;const bool okay=s.step_event(scratch_memory,w);const auto paid=s.m.work-phase_before;
  if(s.event_phase==dag_fitch_chart_phase::seed||s.event_phase==dag_fitch_chart_phase::seed_root)s.m.seed_work+=paid;
  else if(s.event_phase==dag_fitch_chart_phase::relaxation)s.m.bound_work+=paid;else s.m.frontier_work+=paid;
  if(!okay){s.diagnose(err);s.last_error=err;s.m.phase=dag_fitch_chart_phase::stopped;break;}
  if(!sum(s.m.events,1,err)){s.diagnose(err);s.last_error=err;s.m.phase=dag_fitch_chart_phase::stopped;break;}
  ++closed;
 }
 s.m.search_work+=s.m.work-before;
 if(repairing&&!checked_add(s.m.extension.repair_work,s.m.work-before,s.m.extension.repair_work))s.m.extension.repair_work=none;
 record_copies(s.m,oc,memory_->tracked_copy_bytes(),qc,scratch_memory.tracked_copy_bytes());
 s.m.quota_reached=closed==quota&&s.m.phase!=dag_fitch_chart_phase::complete&&s.m.phase!=dag_fitch_chart_phase::stopped;
 s.report();out=s.m;
 return err.code==errc::none;
}
bool dag_fitch_chart::state::select_witness(memory_budget& scratch,buffer<uint64_t>& nodes,
    buffer<uint64_t>& edges,buffer<uint64_t>& remap,sampling_metrics* emitted,chart_meter& w) const noexcept {
 auto& err=w.err;
 buffer<uint64_t> selected_states{scratch,true};
 if(!remap.resize(source->nodes.size(),err))return false;
 for(auto& position:remap){if(!w.take())return false;position=none;}
 if(!nodes.push(source->root,err)||!selected_states.push(none,err))return false;
 scratch.note_copy(2*sizeof(uint64_t));
 remap[source->root]=0;
 for(size_t head=0;head<nodes.size();++head){
  if(!w.take())return false;
  const auto parent=nodes[head];
  const auto append=[&](chart_choice pick,bool fixed=false) noexcept {
   if(!w.take())return false;
   if(pick.edge>=source->edges.size()||(!fixed&&pick.state>=candidates.size()))
    return fail(err,errc::invalid_graph,parent,"chart witness backpointer is invalid");
   const auto& e=source->edges[pick.edge];
   if(e.child>=remap.size()||e.parent!=parent||(!fixed&&candidates[pick.state].source!=e.child)||remap[e.child]!=none)
    return fail(err,errc::invalid_graph,parent,"chart witness is not a source TREE parse");
   const auto next=nodes.size();
   if(!nodes.push(e.child,err)||!selected_states.push(fixed?none:pick.state,err)||!edges.push(pick.edge,err))return false;
   scratch.note_copy(3*sizeof(uint64_t));
   remap[e.child]=next;
   if(emitted){
    if(!sum(emitted->selected_mutations,e.mutation_count,err))return false;
    for(uint64_t j=0;j<e.mutation_count;++j)
     if(!w.take()||!sum(emitted->selected_alleles,source->mutations[e.mutation_begin+j].allele_count,err))return false;
   }
   return true;
  };
  if(parent==source->root){if(!append({best_edge,best_state}))return false;}
  else if(m.profile_basis&&(selected_states[head]==none||terminal(parent))){
   const auto& n=source->nodes[parent];uint64_t previous=none;
   for(uint64_t j=0;j<n.outgoing_count;++j){
    if(!w.take())return false;
    const auto id=source->outgoing[n.outgoing_begin+j];const auto group=source->edges[id].clade;
    if(group==previous)return fail(err,errc::invalid_graph,parent,"chart fixed capsule gained alternatives");
    previous=group;
    if(!append({id,none},true))return false;
   }
  }else{
   const auto& candidate=candidates[selected_states[head]];
   for(uint64_t j=0;j<candidate.choice_count;++j)if(!append(choices[candidate.choices_begin+j]))return false;
  }
 }
 if(emitted){emitted->selected_nodes=nodes.size();emitted->selected_edges=edges.size();}
 return true;
}

bool dag_fitch_chart::select_source_witness(const graph& source,memory_budget& scratch,
    uint64_t cap,buffer<uint64_t>& out,uint64_t& work,error& err,ogi::stop_token stop) const noexcept {
 work=0;err={};
 if(!state_||state_->source!=&source||state_->observations!=&source||
    state_->m.objective!=dag_fitch_chart_objective::reference_ua||state_->m.profile_basis||
    !state_->m.witness_available||state_->m.extension.pending||
    &scratch==source.memory||&scratch==memory_||!cap||cap==none)
  return fail(err,errc::invalid_graph,0,"native chart has no selectable ordinary Source witness");
 dag_fitch_chart_metrics operation{};
 auto limits=state_->limits;limits.max_work=cap;
 chart_meter meter{operation,limits,err,stop};
 buffer<uint64_t> nodes{scratch,true},edges{scratch,true},remap{scratch,true};
 const bool okay=state_->select_witness(scratch,nodes,edges,remap,nullptr,meter);
 work=operation.work;
 if(!okay){
  if(err.code==errc::none)fail(err,errc::resource_limit,work,"Source witness selection reached WORK cap");
  return false;
 }
 out=static_cast<buffer<uint64_t>&&>(edges);
 return true;
}

bool dag_fitch_chart::materialize_source_witness(graph& result,const load_options& options,memory_budget& scratch,
 dag_fitch_chart_witness_metrics& out,error& err,buffer<uint64_t>* nodes,buffer<uint64_t>* edges,ogi::stop_token stop,uint64_t max_work) noexcept {
 return materialize_impl(result,options,scratch,out,err,nodes,edges,stop,max_work,false);
}
bool dag_fitch_chart::materialize_profile_witness(graph& result,const load_options& options,memory_budget& scratch,uint64_t max_work,
 dag_fitch_chart_witness_metrics& out,error& err,buffer<uint64_t>* nodes,buffer<uint64_t>* edges,ogi::stop_token stop) noexcept {
 return materialize_impl(result,options,scratch,out,err,nodes,edges,stop,max_work,true);
}
bool dag_fitch_chart::materialize_impl(graph& result,const load_options& options,memory_budget& scratch_memory,
 dag_fitch_chart_witness_metrics& out,error& err,buffer<uint64_t>* source_nodes,buffer<uint64_t>* source_edges,ogi::stop_token stop,uint64_t max_work,bool independent) noexcept {
 out={};out.attempted=true;err={};
 if(source_nodes)source_nodes->clear();
 if(source_edges)source_edges->clear();
 if(!state_||!state_->m.witness_available||state_->m.extension.pending||(independent&&(!state_->m.profile_basis||!max_work||max_work==none))){out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart has no complete coherent witness");}
 auto& s=*state_;
 if(!options.memory||options.memory==memory_||options.memory==&scratch_memory||options.memory==s.source->memory||
    options.memory==s.observations->memory||&scratch_memory==memory_||&scratch_memory==s.source->memory||
    &scratch_memory==s.observations->memory||&result==s.source||&result==s.observations||
    result.memory||result.finalized||result.nodes.size()||options.root_boundary.storage||
    (source_nodes&&source_nodes==source_edges)){
  out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart emission needs fresh output and distinct providers/maps");}
 dag_fitch_chart_metrics local_meter{};auto& operation=independent?local_meter:s.m;
 const auto status=operation.status;const auto cause=operation.stop;const auto cancelled=operation.cancelled;
 operation.status=dag_fitch_chart_status::ready;operation.stop=dag_fitch_chart_stop::none;operation.cancelled=false;
 const auto before=operation.work,oc=memory_->tracked_copy_bytes(),qc=scratch_memory.tracked_copy_bytes(),dc=options.memory->tracked_copy_bytes();
 auto emission_limits=s.limits;
 if(independent)emission_limits.max_work=max_work;
 else if(max_work!=none&&max_work<emission_limits.max_work-before)emission_limits.max_work=before+max_work;
 chart_meter w{operation,emission_limits,err,stop};
 const bool okay=[&]() noexcept {
  buffer<uint64_t> nodes{scratch_memory,true},edges{scratch_memory,true},remap{scratch_memory,true};
  sampling_metrics emitted{};
  if(!s.select_witness(scratch_memory,nodes,edges,remap,&emitted,w))return false;
  out.nodes=nodes.size();out.edges=edges.size();out.mutations=emitted.selected_mutations;out.alleles=emitted.selected_alleles;
  if(nodes.size()>options.max_nodes||edges.size()>options.max_edges||nodes.size()>s.limits.max_nodes||edges.size()>s.limits.max_edges)
   return fail(err,errc::resource_limit,0,"native DAG chart witness exceeds output caps");
  const auto shape=sampling_detail::graph_shape(*s.source,emitted);uint64_t bytes{};
  if(!sampling_detail::payload_size(shape,bytes,err)||!w.take(0))return false;
  if(bytes>w.limits.max_work-operation.work){operation.stop=dag_fitch_chart_stop::work_limit;return false;}
  if(!sampling_detail::emit(*s.source,nodes,edges,remap,shape,result,options,emitted,err))return false;
  operation.work+=bytes; // Exact complete copy, admitted before its noninterruptible emission.
  if(!w.take(0))return false;
  {const auto began=clock_ns();const bool finalized=sampling_detail::finalize(*s.source,result,options,emitted,err);
   out.finalization_ns=clock_ns()-began;if(!finalized)return false;}
  if(!w.take(0))return false;
  {const auto began=clock_ns();const load_options verify{.memory=&scratch_memory,.max_nodes=options.max_nodes,.max_edges=options.max_edges};
   const bool valid=validate_semantics(result,verify,err);out.validation_ns=clock_ns()-began;if(!valid)return false;}
  buffer<uint64_t> node_map{*options.memory},edge_map{*options.memory};
  if(source_nodes)for(const auto id:nodes){if(!w.take()||!node_map.push(id,err))return false;
  options.memory->note_copy(sizeof(id));}
  if(source_edges)for(const auto id:edges){if(!w.take()||!edge_map.push(id,err))return false;
  options.memory->note_copy(sizeof(id));}
  if(source_nodes)*source_nodes=static_cast<buffer<uint64_t>&&>(node_map);
  if(source_edges)*source_edges=static_cast<buffer<uint64_t>&&>(edge_map);
  out.completed=true;return true;
 }();
 out.work=operation.work-before;
 const auto oa=memory_->tracked_copy_bytes(),qa=scratch_memory.tracked_copy_bytes(),da=options.memory->tracked_copy_bytes();uint64_t partial_copies{};
 if(oc==none||qc==none||dc==none||oa==none||qa==none||da==none||oa<oc||qa<qc||da<dc||
    !checked_add(oa-oc,qa-qc,partial_copies)||!checked_add(partial_copies,da-dc,out.copy_bytes))out.copy_bytes=none;
 out.stop=operation.stop;
 if(!okay&&out.stop==dag_fitch_chart_stop::none)out.stop=err.code==errc::resource_limit?dag_fitch_chart_stop::memory_limit:dag_fitch_chart_stop::invalid;
 if(!okay&&err.code==errc::none)fail(err,errc::resource_limit,operation.work,"native DAG chart materialization reached captured WORK limit");
 if(independent){if(!checked_add(s.m.independent_materialization_work,out.work,s.m.independent_materialization_work))s.m.independent_materialization_work=none;}
 else s.m.materialization_work+=out.work;
 if(!checked_add(s.m.copy_bytes,out.copy_bytes,s.m.copy_bytes))s.m.copy_bytes=none;
 operation.status=status;operation.stop=cause;operation.cancelled=cancelled;s.report();
 return okay;
}
bool dag_fitch_chart::state::seed_event(memory_budget&,chart_meter& w) noexcept {
 if(m.phase==dag_fitch_chart_phase::seed_root){
  const auto edge_id=source->outgoing[source->nodes[source->root].outgoing_begin];
  const auto before=m.combinations;const bool okay=consider_root(edge_id,seed[source->edges[edge_id].child],w);
  node_progress[source->root].combinations+=m.combinations-before;
  if(okay&&m.first_parse_seed){m.first_parse_value=m.best_score;m.first_parse_value_available=true;}
  if(okay)m.phase=dag_fitch_chart_phase::relaxation;
  return okay;
 }
 const auto node_id=seed_node(seed_at-1);const auto& n=source->nodes[node_id];
 auto& picked=active_picked;auto& profile=active_profile;picked.clear();
 uint64_t id=none,baseline{},hash{};bool share{};const auto before=m.combinations;
 bool okay{};
 if(terminal(node_id))okay=combination(w)&&retain(node_id,nullptr,0,profile,0,0,false,id,w);
 else {
  for(uint64_t at=0;at<n.outgoing_count;){if(!w.take())return false;
  const auto edge_id=source->outgoing[n.outgoing_begin+at];
   const auto& e=source->edges[edge_id];if(seed[e.child]==none)return fail(w.err,errc::invalid_graph,node_id,"chart seed child is unavailable");
   if(!picked.push({edge_id,seed[e.child]},w.err))return false;
   owner->note_copy(sizeof(chart_choice));
   ++at;while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==e.clade){if(!w.take())return false;
   ++at;}
  }
  okay=combine(picked.data(),picked.size(),profile,baseline,hash,share,w)&&retain(node_id,picked.data(),picked.size(),profile,baseline,hash,share,id,w);
 }
 node_progress[node_id].combinations+=m.combinations-before;
 if(okay){seed[node_id]=id;auto& p=node_progress[node_id];p.coherent_inside=candidates[id].baseline;p.coherent_available=true;
  --seed_at;++m.seeded_nodes;}
 return okay;
}
bool dag_fitch_chart::state::relaxed_event(memory_budget& scratch_memory,chart_meter& w) noexcept {
 const auto pattern=m.bound_patterns_completed;uint64_t cells{};
 if(!checked_mul(m.profile_basis?walk_size():source->nodes.size(),4,cells)||cells>__SIZE_MAX__)return fail(w.err,errc::overflow,0,"chart relaxed plane extent overflows");
 buffer<uint64_t> plane{scratch_memory,true};if(!plane.resize(size_t(cells),w.err))return false;
 for(uint64_t ti=walk_size();ti;--ti){const auto node_id=walk_node(ti-1);const auto& n=source->nodes[node_id];
  if(terminal(node_id)){uint8_t mask{};if(!leaf_mask(leaf_rank[node_id],pattern,mask,w))return false;
   for(unsigned state=0;state<4;++state){if(!w.take())return false;
   plane[plane_row(node_id)*4+state]=(mask&(1u<<state))?0:none;}
  }else if(m.unit_reductions){
   uint64_t totals[4]{};
   for(uint64_t at=0;at<n.outgoing_count;){
    const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;
    uint64_t best[4]{none,none,none,none};
    do {
     // Four child minima, four unit closures and four group-minimum cells.
     if(!w.take(12))return false;
     const auto child=source->edges[source->outgoing[n.outgoing_begin+at]].child;
     const auto offset=plane_row(child)*4;
     const uint64_t inside[4]{plane[offset],plane[offset+1],plane[offset+2],plane[offset+3]};uint64_t closed[4]{};
     if(!dag_fitch_chart_unit::close_unit_edge(inside,closed,w.err))return false;
     if(!sum(m.unit_edge_reductions,1,w.err))return false;
     for(unsigned parent=0;parent<4;++parent)if(closed[parent]<best[parent])best[parent]=closed[parent];
     ++at;
    }while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==group);
    for(unsigned parent=0;parent<4;++parent){
     if(best[parent]==none)return fail(w.err,errc::invalid_graph,node_id,"chart relaxed child group has no finite realization");
     if(!sum(totals[parent],best[parent],w.err))return false;
    }
   }
   const auto offset=plane_row(node_id)*4;
   for(unsigned parent=0;parent<4;++parent)plane[offset+parent]=totals[parent];
  }else {
   for(unsigned parent=0;parent<4;++parent){uint64_t total{};
    for(uint64_t at=0;at<n.outgoing_count;){const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;uint64_t best=none;
     do {const auto child=source->edges[source->outgoing[n.outgoing_begin+at]].child;
      for(unsigned state=0;state<4;++state){if(!w.take())return false;
      const auto inside=plane[plane_row(child)*4+state];
       if(inside!=none){uint64_t cost=inside;if(!sum(cost,state!=parent,w.err))return false;
       if(cost<best)best=cost;}}
      ++at;
     }while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==group);
     if(best==none)return fail(w.err,errc::invalid_graph,node_id,"chart relaxed child group has no finite realization");
     if(!sum(total,best,w.err))return false;
    }
    plane[plane_row(node_id)*4+parent]=total;
   }
  }
 }
 uint64_t weighted{};
 if(m.objective==dag_fitch_chart_objective::reference_ua){
  const auto root=plane[plane_row(source->root)*4+patterns[pattern].reference];
  if(!checked_mul(root,patterns[pattern].weight,weighted))return fail(w.err,errc::overflow,pattern,"chart relaxed root sum overflows");
 }else{
  // Inside-equivalent columns may have distinct outside masks. Minimize each
  // subpopulation independently: a relaxation over original-column parses,
  // not one representative or averaged response for the whole inside class.
  for(unsigned outside=1;outside<16;++outside){
   if(!w.take())return false;const auto count=outside_counts[pattern].masks[outside];if(!count)continue;
   uint64_t root=none;for(unsigned state=0;state<4;++state){if(!w.take())return false;
    if((outside&(1u<<state))&&plane[plane_row(source->root)*4+state]<root)root=plane[plane_row(source->root)*4+state];}
   uint64_t contribution{};
   if(root==none)return fail(w.err,errc::invalid_graph,pattern,"chart outside closure has no finite realization");
   if(!checked_mul(root,count,contribution))return fail(w.err,errc::overflow,pattern,"chart weighted outside closure overflows");
   if(!sum(weighted,contribution,w.err))return false;
  }
 }
 // A hard stop can leave private accumulators partial, but never marks this
 // pattern completed or publishes a lower bound from that partial coverage.
 for(uint64_t at=0;at<walk_size();++at){if(!w.take())return false;const auto node=walk_node(at);
  uint64_t contribution=weighted;
  if(node!=source->root){uint64_t inside=none;
   for(unsigned state=0;state<4;++state)if(plane[plane_row(node)*4+state]<inside)inside=plane[plane_row(node)*4+state];
   if(!checked_mul(inside,patterns[pattern].weight,contribution))return fail(w.err,errc::overflow,node,"chart relaxed inside sum overflows");
  }
  if(!sum(node_progress[node].relaxed_inside,contribution,w.err))return false;
 }
 if(!sum(relaxed_total,weighted,w.err))return false;
 ++m.bound_patterns_completed;
 if(m.bound_patterns_completed==patterns.size()){m.relaxation_complete=m.lower_bound_available=true;m.relaxed_lower_bound=relaxed_total;m.lower_bound=relaxed_total;
  m.phase=dag_fitch_chart_phase::frontier;}
 return true;
}
bool dag_fitch_chart::state::setup_node(uint64_t node_id,chart_meter& w) noexcept {
 const auto& n=source->nodes[node_id];const auto previous=frontiers[node_id];
 const auto begin=frontier_rows.size();
 if(repair_mode&&previous.count){
  uint64_t end{},bytes{};
  if(!checked_add(begin,previous.count,end)||end>__SIZE_MAX__||!checked_mul(previous.count,sizeof(uint64_t),bytes))
   return fail(w.err,errc::overflow,node_id,"chart frontier relocation overflows");
  if(!w.take(previous.count)||!frontier_rows.resize(size_t(end),w.err))return false;
  for(uint64_t j=0;j<previous.count;++j)frontier_rows[size_t(begin+j)]=frontier_state(previous,j);
  owner->note_copy(bytes);
 }
 frontiers[node_id]={begin,repair_mode?previous.count:0};node_progress[node_id].started=true;
 active_options.clear();active_offsets.clear();active_digits.clear();active_index.clear();
 active_old.clear();active_low.clear();active_high.clear();delta_cursor=repair_mode&&!node_progress[node_id].force;
 if(!active_offsets.push(0,w.err))return false;
 for(uint64_t at=0;at<n.outgoing_count;){const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;
  auto end=at;do {if(!w.take())return false;++end;}while(end<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+end]].clade==group);
  const auto first=active_options.size();uint64_t old_count{};
  for(unsigned pass=0;pass<(delta_cursor?2u:1u);++pass){
   for(uint64_t position=at;position<end;++position){if(!w.take())return false;
    const auto edge_id=source->outgoing[n.outgoing_begin+position];const auto child=source->edges[edge_id].child;
    const auto f=frontiers[child];if(!node_progress[child].complete||!f.count)return fail(w.err,errc::invalid_graph,child,"chart child frontier is not closed");
    for(uint64_t j=0;j<f.count;++j){if(!w.take())return false;const auto id=frontier_state(f,j);
     const bool delta=repair_mode&&(new_edges[size_t(edge_id)]||candidates[id].created==m.extension.generation);
     if(delta_cursor&&delta!=(pass!=0))continue;
     if(!active_options.push({edge_id,id},w.err))return false;owner->note_copy(sizeof(chart_choice));
    }
   }
   if(!pass)old_count=active_options.size()-first;
   }
  if(!active_old.push(old_count,w.err))return false;owner->note_copy(sizeof(old_count));at=end;
  if(!active_offsets.push(active_options.size(),w.err))return false;
 }
 if(active_offsets.size()<2)return fail(w.err,errc::invalid_graph,node_id,"chart inner node has no child groups");
 const auto groups=active_offsets.size()-1;
 if(!active_digits.resize(groups,w.err)||!active_low.resize(groups,w.err)||!active_high.resize(groups,w.err))return false;
 active_product=true;
 if(delta_cursor){
  uint64_t omitted=1;bool zero{};for(uint64_t j=0;j<groups;++j){if(!w.take())return false;
   const auto count=active_old[size_t(j)];if(!count)zero=true;
   if(omitted==none||!checked_mul(omitted,count,omitted))omitted=none;}
  if(zero)omitted=0;
  if(omitted==none||!checked_add(m.extension.skipped_products,omitted,m.extension.skipped_products))m.extension.skipped_products=none;
  if(!choose_delta_pivot(0,w,active_product))return false;
 }else for(uint64_t j=0;j<groups;++j){if(!w.take())return false;
  active_low[size_t(j)]=active_digits[size_t(j)]=0;active_high[size_t(j)]=active_offsets[j+1]-active_offsets[j];}
 active_ready=true;return true;
}
bool dag_fitch_chart::state::choose_delta_pivot(uint64_t first,chart_meter& w,bool& found) noexcept {
 found=false;const auto groups=active_digits.size();
 for(uint64_t pivot=first;pivot<groups;++pivot){
  if(!w.take())return false;
  // FIRST is zero or follows a valid pivot, so its earlier U prefix was
  // nonempty. An empty newly preceding U domain rules out all later pivots.
  if(pivot&&!active_old[size_t(pivot-1)])return true;
  if(active_old[size_t(pivot)]==active_offsets[pivot+1]-active_offsets[pivot])continue;
  bool valid=true;
  for(uint64_t j=0;j<groups;++j){
   if(!w.take())return false;const auto width=active_offsets[j+1]-active_offsets[j];
   const auto low=j==pivot?active_old[size_t(j)]:0;
   const auto high=j<pivot?active_old[size_t(j)]:width;
   active_low[size_t(j)]=active_digits[size_t(j)]=low;active_high[size_t(j)]=high;
   if(low==high)valid=false;
  }
  if(valid){active_pivot=pivot;found=true;return true;}
 }
 return true;
}
bool dag_fitch_chart::state::frontier_event(uint64_t node_id,memory_budget&,chart_meter& w) noexcept {
 auto& frontier=frontiers[node_id];auto& progress=node_progress[node_id];
 if(!active_ready&&!setup_node(node_id,w))return false;
 const auto groups=active_digits.size();active_picked.clear();
 if(active_product){
 for(size_t j=0;j<groups;++j){const auto option=active_offsets[j]+active_digits[j];
  if(!w.take()||!active_picked.push(active_options[option],w.err))return false;
  owner->note_copy(sizeof(chart_choice));}
 uint64_t baseline{},hash{};bool share{};const auto before=m.combinations;
 const bool combined=combine(active_picked.data(),groups,active_profile,baseline,hash,share,w);
 progress.combinations+=m.combinations-before;if(!combined)return false;
 if(repair_mode&&!sum(m.extension.evaluated_products,1,w.err))return false;
 if(active_index.empty()||frontier.count+1>active_index.size()/2){const auto old=active_index.size();
  if(old>__SIZE_MAX__/2)return fail(w.err,errc::overflow,node_id,"chart profile index overflows");
  auto capacity=old?old*2:size_t{16};
  while(frontier.count+1>capacity/2){if(!w.take())return false;
   if(capacity>__SIZE_MAX__/2)return fail(w.err,errc::overflow,node_id,"chart retained profile index overflows");capacity*=2;}
  buffer<uint64_t> grown{*owner};if(!grown.resize(capacity,w.err))return false;
  for(uint64_t j=0;j<frontier.count;++j){if(!w.take())return false;const auto id=frontier_state(frontier,j);auto slot=candidates[id].hash&(grown.size()-1);
   while(grown[slot]){if(!w.take())return false;
   slot=(slot+1)&(grown.size()-1);}grown[slot]=id+1;}
  active_index=static_cast<buffer<uint64_t>&&>(grown);
 }
 uint64_t slot=hash&(active_index.size()-1),existing=none;
 while(active_index[slot]){if(!w.take())return false;
 const auto id=active_index[slot]-1;bool equal=candidates[id].hash==hash;
  if(equal&&!equal_response(id,equal,w))return false;
  if(equal){existing=id;break;}slot=(slot+1)&(active_index.size()-1);
 }
 if(existing!=none){if(!sum(m.deduplicated,1,w.err)||!sum(progress.deduplicated,1,w.err))return false;
  if(baseline<candidates[existing].baseline){
   if(repair_mode){
    uint64_t replacement=none;if(!retain(node_id,active_picked.data(),groups,active_profile,baseline,hash,share,replacement,w,existing))return false;
    bool replaced{};for(uint64_t j=0;j<frontier.count;++j){if(!w.take())return false;
     if(frontier_state(frontier,j)==existing){frontier_rows[size_t(frontier.begin+j)]=replacement;owner->note_copy(sizeof(replacement));replaced=true;break;}}
    if(!replaced)return fail(w.err,errc::invalid_graph,node_id,"chart repaired row is outside its frontier");
    active_index[slot]=replacement+1;progress.changed=true;if(!sum(m.extension.cheaper_rows,1,w.err))return false;
   }else if(!retain(node_id,active_picked.data(),groups,active_profile,baseline,hash,share,existing,w))return false;
  }
 }else {uint64_t id=none;if(!retain(node_id,active_picked.data(),groups,active_profile,baseline,hash,share,id,w))return false;
  if(!w.take()||!frontier_rows.push(id,w.err))return false;owner->note_copy(sizeof(id));
  active_index[slot]=id+1;++frontier.count;
  if(repair_mode){progress.changed=true;if(!sum(m.extension.new_rows,1,w.err))return false;}}
 if(!progress.coherent_available||baseline<progress.coherent_inside){progress.coherent_inside=baseline;progress.coherent_available=true;}
 }
 bool next{};
 if(active_product)for(size_t j=groups;j;--j){if(!w.take())return false;
 const auto k=j-1;
  if(++active_digits[k]<active_high[k]){next=true;break;}active_digits[k]=active_low[k];}
 if(!next&&active_product&&delta_cursor&&!choose_delta_pivot(active_pivot+1,w,next))return false;
 if(!next){progress.complete=true;++m.completed_nodes;--full_at;active_ready=false;
  if(repair_mode){
   progress.pending=false;if(!sum(m.extension.repaired_nodes,1,w.err))return false;
   if(progress.changed||progress.force){
    const auto& node=source->nodes[node_id];for(uint64_t j=0;j<node.incoming_count;++j){if(!w.take())return false;
     const auto parent=source->edges[source->incoming[node.incoming_begin+j]].parent;node_progress[parent].dirty=true;}
   }else if(!sum(m.extension.unchanged_nodes,1,w.err))return false;
  }
  active_options.clear();active_offsets.clear();active_digits.clear();active_index.clear();}
 return true;
}
bool dag_fitch_chart::state::next_frontier_node(chart_meter& w) noexcept {
 while(full_at){const auto node_id=walk_node(full_at-1);
  if(node_id==source->root){--full_at;continue;}
  if(repair_mode){
   auto& progress=node_progress[node_id];
   if(progress.pending&&progress.dirty)return true;
   if(!w.take())return false;
   if(progress.pending){progress.pending=false;progress.complete=true;++m.completed_nodes;
    if(!sum(m.extension.unchanged_nodes,1,w.err))return false;}
   --full_at;continue;
  }
  const bool reuse=!terminal(node_id)&&m.singleton_reuse&&node_progress[node_id].deterministic&&seed[node_id]!=none;
  if(!terminal(node_id)&&!reuse)return true;
  if(!w.take())return false;
  const auto begin=frontier_rows.size();if(!frontier_rows.push(seed[node_id],w.err))return false;
  frontiers[node_id]={begin,1};owner->note_copy(sizeof(uint64_t));
  node_progress[node_id].started=node_progress[node_id].complete=true;++m.completed_nodes;--full_at;
  if(reuse)++m.singleton_frontiers;
 }
 m.phase=dag_fitch_chart_phase::root;node_progress[source->root].started=true;return true;
}
bool dag_fitch_chart::state::step_event(memory_budget& scratch_memory,chart_meter& w) noexcept {
 for(;;){event_phase=m.phase;
  if(m.phase==dag_fitch_chart_phase::seed){
   while(seed_at&&seed_node(seed_at-1)==source->root)--seed_at;
   if(!seed_at){representative=buffer<chart_rep_block>{*owner};m.phase=dag_fitch_chart_phase::seed_root;continue;}
   return seed_event(scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::seed_root)return seed_event(scratch_memory,w);
  if(m.phase==dag_fitch_chart_phase::relaxation){
   if(!m.relaxation){m.phase=dag_fitch_chart_phase::frontier;continue;}
   if(patterns.empty()){m.relaxation_complete=m.lower_bound_available=true;m.lower_bound=m.relaxed_lower_bound=relaxed_total;
    m.phase=dag_fitch_chart_phase::frontier;continue;}
   return relaxed_event(scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::frontier){
   if(!next_frontier_node(w))return false;
   if(m.phase==dag_fitch_chart_phase::root)continue;
   return frontier_event(walk_node(full_at-1),scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::root){const auto& ua=source->nodes[source->root];
   const auto edge_id=source->outgoing[ua.outgoing_begin+root_edge_at];const auto f=frontiers[source->edges[edge_id].child];
   if(!f.count||!node_progress[source->edges[edge_id].child].complete)return fail(w.err,errc::invalid_graph,edge_id,"chart root child is not closed");
   const auto before=m.combinations;const bool okay=consider_root(edge_id,frontier_state(f,root_candidate_at),w);
   node_progress[source->root].combinations+=m.combinations-before;if(!okay)return false;
   if(++root_candidate_at==f.count){root_candidate_at=0;++root_edge_at;}
   if(root_edge_at==ua.outgoing_count){m.completed=m.optimal=m.lower_bound_available=true;m.lower_bound=m.best_score;
    m.extension.pending=false;m.witness_available=best_state!=none;
    m.status=dag_fitch_chart_status::optimal;m.phase=dag_fitch_chart_phase::complete;
    node_progress[source->root].pending=false;node_progress[source->root].complete=true;++m.completed_nodes;}
   return true;
  }
  return fail(w.err,errc::invalid_graph,0,"native chart has no active event phase");
 }
}
uint8_t dag_fitch_chart::state::mask_unmetered(chart_response row,uint64_t pattern,uint64_t& cursor) const noexcept {
 if(row.packed()){
  if(cursor<row.extent&&(exceptions[row.begin+cursor]>>4)==pattern)
   return uint8_t(exceptions[row.begin+cursor++]&15);
  return reference_mask(pattern);
 }
 if(!row.leaf())return masks[row.begin+pattern];
 if(m.profile_basis)return terminal_masks[size_t(pattern*m.profile_terminals+row.extent)];
 const auto& p=patterns[pattern];uint64_t lo{},hi=p.count;
 while(lo<hi){const auto mid=lo+(hi-lo)/2;if(sparse[p.begin+mid].leaf<row.extent)lo=mid+1;else hi=mid;}
 return uint8_t(1u<<((lo<p.count&&sparse[p.begin+lo].leaf==row.extent)?sparse[p.begin+lo].state:p.reference));
}
bool dag_fitch_chart::inspect_node(uint64_t node,dag_fitch_chart_node_metrics& out,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->node_progress.size())return fail(err,errc::invalid_graph,node,"chart node inspection coordinate is unavailable");
 const auto& s=*state_;const auto& p=s.node_progress[node];dag_fitch_chart_node_metrics row{};
 row.source_node=node;row.child_groups=p.groups;row.frontier_rows=s.frontiers[node].count;row.seed_state=s.seed[node];
 row.combinations=p.combinations;row.deduplicated=p.deduplicated;row.is_ua=node==s.source->root;
 row.seed_available=row.seed_state!=none;row.frontier_started=p.started;row.frontier_complete=p.complete;
 row.coherent_inside_available=row.is_ua?s.m.witness_available:p.coherent_available;
 if(row.coherent_inside_available)row.coherent_inside=row.is_ua?s.m.best_score:p.coherent_inside;
 row.source_active=p.active;row.profile_terminal=s.m.profile_basis&&s.terminal(node);
 row.relaxed_inside_available=s.m.relaxation_complete&&p.active;
 if(row.relaxed_inside_available)row.relaxed_inside=p.relaxed_inside;
 out=row;err={};return true;
}
bool dag_fitch_chart::inspect_frontier(uint64_t node,uint64_t row,dag_fitch_chart_frontier_row& out,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count)
  return fail(err,errc::invalid_graph,node,"chart frontier row is unavailable");
 const auto id=state_->frontier_state(state_->frontiers[node],row);const auto& c=state_->candidates[id];
 out={node,row,id,c.baseline,c.choice_count};err={};return true;
}
bool dag_fitch_chart::copy_frontier(uint64_t node,uint64_t first,dag_fitch_chart_frontier_row* rows,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||first>state_->frontiers[node].count||(!rows&&capacity))
  return fail(err,errc::invalid_graph,node,"chart frontier page is unavailable");
 const auto f=state_->frontiers[node];const auto remaining=f.count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto id=state_->frontier_state(f,first+i);const auto& c=state_->candidates[id];rows[i]={node,first+i,id,c.baseline,c.choice_count};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::copy_profile(uint64_t node,uint64_t row,uint64_t first,dag_fitch_chart_profile_cell* cells,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count||first>state_->patterns.size()||(!cells&&capacity))
  return fail(err,errc::invalid_graph,node,"chart profile page is unavailable");
 const auto& s=*state_;const auto id=s.frontier_state(s.frontiers[node],row);const auto remaining=s.patterns.size()-first;
 const auto count=remaining<capacity?size_t(remaining):capacity;
 // Locate the first entry once, then stream a contiguous page.
 const auto response=s.candidates[id].response;uint64_t cursor{};
 if(response.packed()&&first&&count){
  uint64_t hi=response.extent;
  while(cursor<hi){const auto mid=cursor+(hi-cursor)/2;
   if((s.exceptions[response.begin+mid]>>4)<first)cursor=mid+1;else hi=mid;}
 }
 for(size_t i=0;i<count;++i){const auto pattern=first+i;const auto& p=s.patterns[pattern];
  cells[i]={pattern,p.representative_site,p.weight,p.reference,s.mask_unmetered(response,pattern,cursor)};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::copy_choices(uint64_t node,uint64_t row,uint64_t first,dag_fitch_chart_choice_row* rows,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count||(!rows&&capacity))
  return fail(err,errc::invalid_graph,node,"chart choice page is unavailable");
 const auto& s=*state_;const auto& c=s.candidates[s.frontier_state(s.frontiers[node],row)];
 if(first>c.choice_count)return fail(err,errc::invalid_graph,first,"chart choice ordinal is unavailable");
 const auto remaining=c.choice_count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto& choice=s.choices[c.choices_begin+first+i];
  rows[i]={first+i,choice.edge,s.candidates[choice.state].source,choice.state};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::copy_state_choices(uint64_t state,uint64_t first,dag_fitch_chart_choice_row* rows,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||state>=state_->candidates.size()||(!rows&&capacity))
  return fail(err,errc::invalid_graph,state,"chart derivation choice page is unavailable");
 const auto& s=*state_;const auto& c=s.candidates[state];
 if(first>c.choice_count)return fail(err,errc::invalid_graph,first,"chart derivation choice ordinal is unavailable");
 const auto remaining=c.choice_count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto& choice=s.choices[c.choices_begin+first+i];
  rows[i]={first+i,choice.edge,s.candidates[choice.state].source,choice.state};}
 copied=count;err={};return true;
}
} // namespace matsen
