#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include "sampling_plan.hpp"
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct chart_meter {
 dag_fitch_chart_metrics& m;const dag_fitch_chart_limits& limits;error& err;ogi::stop_token stop;
 bool take(uint64_t n=1) noexcept {
  if(stop.stop_requested()){m.cancelled=true;m.stop=dag_fitch_chart_stop::cancelled;m.status=dag_fitch_chart_status::incomplete;
   return fail(err,errc::unsupported,m.work,"native DAG chart cancelled");}
  if(n>limits.max_work-m.work){m.stop=dag_fitch_chart_stop::work_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
  m.work+=n;return true;
 }
};
bool sum(uint64_t& out,uint64_t n,error& err) noexcept {
 return checked_add(out,n,out)||fail(err,errc::overflow,0,"native DAG chart count overflow");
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
struct chart_candidate {uint64_t source{},baseline{},profile_begin{none},profile_leaf{none},choices_begin{},choice_count{},hash{};};
struct chart_frontier {uint64_t begin{},count{};};
struct chart_node_progress {
 uint64_t groups{},combinations{},deduplicated{},relaxed_inside{},coherent_inside{};
 bool started{},complete{},coherent_available{};
};
}
struct dag_fitch_chart::state {
 const graph* source;const graph* observations;memory_budget* owner;dag_fitch_chart_limits limits;
 dag_fitch_chart_metrics m{};error last_error{};
 buffer<uint64_t> source_leaves,observation_leaves,leaf_rank,seed;
 buffer<chart_pattern> patterns;buffer<sparse_state> sparse;buffer<boundary_counts> outside_counts;
 buffer<chart_candidate> candidates;buffer<chart_choice> choices;buffer<uint8_t> masks;buffer<chart_frontier> frontiers;
 buffer<chart_node_progress> node_progress;buffer<chart_choice> active_options,active_picked;buffer<uint8_t> active_profile;
 buffer<uint64_t> active_offsets,active_digits,active_index;
 uint64_t seed_at{},full_at{},root_edge_at{},root_candidate_at{},relaxed_total{};bool active_ready{};
 dag_fitch_chart_phase event_phase{dag_fitch_chart_phase::unavailable};
 uint64_t best_edge{none},best_state{none};
 state(const graph& s,const graph& o,memory_budget& memory,dag_fitch_chart_limits l,const dag_fitch_chart_boundary* boundary) noexcept:
  source{&s},observations{&o},owner{&memory},limits{l},source_leaves{memory},observation_leaves{memory},
  leaf_rank{memory},seed{memory},patterns{memory},sparse{memory},outside_counts{memory},candidates{memory},choices{memory},masks{memory},frontiers{memory},
  node_progress{memory},active_options{memory},active_picked{memory},active_profile{memory},active_offsets{memory},active_digits{memory},active_index{memory}{
  limits.cancellation={};m.attempted=true;m.nodes=s.nodes.size();m.edges=s.edges.size();m.sites=o.reference_sequence.size;
  if(boundary){m.objective=dag_fitch_chart_objective::fixed_exterior_graft;m.outside_constant=boundary->outside_constant;
   m.boundary_columns=boundary->columns;relaxed_total=boundary->outside_constant;}
 }
 void report() noexcept {
  m.patterns=patterns.size();m.states=candidates.size();m.profile_bytes=masks.size();
  m.pattern_payload_bytes=patterns.size()*sizeof(chart_pattern);m.sparse_pattern_payload_bytes=sparse.size()*sizeof(sparse_state);
  m.boundary_payload_bytes=outside_counts.size()*sizeof(boundary_counts);
  m.backpointer_bytes=choices.size()*sizeof(chart_choice);m.owner_current_bytes=owner->current();m.owner_peak_bytes=owner->peak();
  m.current_node=none;m.current_pattern=none;
  if(m.phase==dag_fitch_chart_phase::seed&&seed_at)m.current_node=source->topological[seed_at-1];
  if(m.phase==dag_fitch_chart_phase::frontier&&full_at)m.current_node=source->topological[full_at-1];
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
 bool profile(const graph&,buffer<uint64_t>&,chart_meter&) noexcept;
 bool prepare(memory_budget&,chart_meter&,const dag_fitch_chart_boundary*) noexcept;
 bool append_pattern(const sparse_state*,uint64_t,uint8_t,uint64_t,uint64_t,buffer<uint64_t>&,uint64_t&,chart_meter&) noexcept;
 bool leaf_mask(uint64_t rank,uint64_t pattern,uint8_t& mask,chart_meter& w) const noexcept {
  const auto& p=patterns[pattern];uint64_t lo{},hi=p.count;
  while(lo<hi){if(!w.take())return false;
  const auto mid=lo+(hi-lo)/2;
   if(sparse[p.begin+mid].leaf<rank)lo=mid+1;else hi=mid;}
  if(!w.take())return false;
  mask=uint8_t(1u<<((lo<p.count&&sparse[p.begin+lo].leaf==rank)?sparse[p.begin+lo].state:p.reference));return true;
 }
 bool read_mask(uint64_t id,uint64_t pattern,uint8_t& mask,chart_meter& w) const noexcept {
  if(!w.take())return false;
  const auto& c=candidates[id];
  if(c.profile_leaf!=none)return leaf_mask(c.profile_leaf,pattern,mask,w);
  mask=masks[c.profile_begin+pattern];return true;
 }
 bool combination(chart_meter& w) noexcept {
  if(!w.take())return false;
  if(m.combinations==limits.max_combinations){m.stop=dag_fitch_chart_stop::combination_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
  ++m.combinations;return true;
 }
 bool retain(uint64_t,const chart_choice*,size_t,const buffer<uint8_t>&,uint64_t,uint64_t,bool,uint64_t&,chart_meter&) noexcept;
 bool combine(const chart_choice*,size_t,buffer<uint8_t>&,uint64_t&,uint64_t&,bool&,chart_meter&) noexcept;
 bool consider_root(uint64_t,uint64_t,chart_meter&) noexcept;
 bool seed_event(memory_budget&,chart_meter&) noexcept;
 bool relaxed_event(memory_budget&,chart_meter&) noexcept;
 bool setup_node(uint64_t,chart_meter&) noexcept;
 bool frontier_event(uint64_t,memory_budget&,chart_meter&) noexcept;
 bool next_frontier_node(chart_meter&) noexcept;
 bool step_event(memory_budget&,chart_meter&) noexcept;
 uint8_t mask_unmetered(uint64_t,uint64_t) const noexcept;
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
bool dag_fitch_chart::state::prepare(memory_budget& scratch_memory,chart_meter& w,const dag_fitch_chart_boundary* boundary) noexcept {
 if(!profile(*source,source_leaves,w)||!profile(*observations,observation_leaves,w))return false;
 int cmp{};
 if(!compare_text(*source,source->reference_id,*observations,observations->reference_id,cmp,w))return false;
 if(cmp)return fail(w.err,errc::unsupported,0,"native DAG chart reference identities differ");
 if(!compare_text(*source,source->reference_sequence,*observations,observations->reference_sequence,cmp,w))return false;
 if(cmp||source_leaves.size()!=observation_leaves.size())return fail(w.err,errc::unsupported,0,"native DAG chart observation universes differ");
 if(!leaf_rank.resize(source->nodes.size(),w.err)||!seed.resize(source->nodes.size(),w.err)||!frontiers.resize(source->nodes.size(),w.err)||!node_progress.resize(source->nodes.size(),w.err))return false;
 if(boundary)node_progress[source->root].relaxed_inside=m.outside_constant;
 for(size_t i=0;i<leaf_rank.size();++i){leaf_rank[i]=none;seed[i]=none;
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
  if(groups>m.max_node_child_groups)m.max_node_child_groups=groups;
  if(!sum(m.source_child_groups,groups,w.err))return false;
 }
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
  }
 }
 seed_at=full_at=source->topological.size();
 m.seed_mask_payload_upper_available=checked_mul(source->nodes.size()-m.leaves-1,patterns.size(),m.seed_mask_payload_upper);
 m.pattern_descriptors_ready=true;m.boundary_ready=boundary!=nullptr;
 m.initialized=true;m.status=dag_fitch_chart_status::ready;m.phase=dag_fitch_chart_phase::seed;return true;
}
bool dag_fitch_chart::state::combine(const chart_choice* picked,size_t count,buffer<uint8_t>& profile,
 uint64_t& baseline,uint64_t& hash,bool& share,chart_meter& w) noexcept {
 baseline=0;hash=1469598103934665603ULL;share=count!=0;
 if(!combination(w)||!profile.resize(patterns.size(),w.err))return false;
 for(size_t j=0;j<count;++j)if(!w.take()||!sum(baseline,candidates[picked[j].state].baseline,w.err))return false;
 for(uint64_t p=0;p<patterns.size();++p){uint64_t frequency[4]{};uint8_t first{};
  for(size_t j=0;j<count;++j){uint8_t mask{};if(!read_mask(picked[j].state,p,mask,w)||!w.take(4))return false;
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
 }
 return true;
}
bool dag_fitch_chart::state::retain(uint64_t node_id,const chart_choice* picked,size_t count,const buffer<uint8_t>& profile,
 uint64_t baseline,uint64_t hash,bool share,uint64_t& id,chart_meter& w) noexcept {
 const bool fresh=id==none;
 if(fresh&&candidates.size()==limits.max_states){m.stop=dag_fitch_chart_stop::state_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
 chart_candidate c{};c.source=node_id;c.baseline=baseline;c.hash=hash;c.choices_begin=choices.size();c.choice_count=count;
 if(!fresh){c.profile_begin=candidates[id].profile_begin;c.profile_leaf=candidates[id].profile_leaf;}
 else if(source->nodes[node_id].kind==node_kind::leaf)c.profile_leaf=leaf_rank[node_id];
 else if(share){const auto& child=candidates[picked[0].state];c.profile_begin=child.profile_begin;c.profile_leaf=child.profile_leaf;}
 else {c.profile_begin=masks.size();
  for(size_t p=0;p<profile.size();++p){if(!w.take()||!masks.push(profile[p],w.err))return false;
  owner->note_copy(sizeof(uint8_t));}}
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
 uint64_t gap{};
 for(uint64_t p=0;p<patterns.size();++p){uint8_t mask{};if(!read_mask(candidate,p,mask,w))return false;
  if(m.objective==dag_fitch_chart_objective::reference_ua){
   if(!(mask&(1u<<patterns[p].reference))&&!sum(gap,patterns[p].weight,w.err))return false;
  }else{
   if(!w.take(15))return false;
   for(unsigned outside=1;outside<16;++outside)if(!(mask&outside)&&!sum(gap,outside_counts[p].masks[outside],w.err))return false;
  }
 }
 uint64_t total=candidates[candidate].baseline;if(!sum(total,gap,w.err)||!sum(total,m.outside_constant,w.err))return false;
 if(best_state==none||total<m.best_score){best_edge=edge_id;best_state=candidate;m.best_score=total;m.closure_gap=gap;m.witness_available=true;}
 return true;
}
dag_fitch_chart::~dag_fitch_chart(){reset();}
void dag_fitch_chart::reset() noexcept {
 if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
}
bool dag_fitch_chart::initialize(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,dag_fitch_chart_metrics& out,error& err) noexcept {
 return initialize_impl(source,observations,owner,scratch_memory,limits,nullptr,out,err);
}
bool dag_fitch_chart::initialize(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,dag_fitch_chart_boundary boundary,
 dag_fitch_chart_metrics& out,error& err) noexcept {
 return initialize_impl(source,observations,owner,scratch_memory,limits,&boundary,out,err);
}
bool dag_fitch_chart::initialize_impl(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,const dag_fitch_chart_boundary* boundary,
 dag_fitch_chart_metrics& out,error& err) noexcept {
 out={};err={};out.attempted=true;
 if(boundary){out.objective=dag_fitch_chart_objective::fixed_exterior_graft;out.outside_constant=boundary->outside_constant;out.boundary_columns=boundary->columns;
  if(boundary->outside_constant==none||boundary->columns!=observations.reference_sequence.size||
     (boundary->columns&&!boundary->outside_masks)){
   out.status=dag_fitch_chart_status::invalid;out.stop=dag_fitch_chart_stop::invalid;
   return fail(err,errc::invalid_graph,0,"native DAG chart boundary extent/constant is invalid");
  }
 }
 const auto finite=[](uint64_t n) noexcept {return n&&n!=none;};
 if(state_||&owner==&scratch_memory||&owner==source.memory||&owner==observations.memory||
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
 if(valid){chart_meter w{s.m,s.limits,err,limits.cancellation};valid=s.prepare(scratch_memory,w,boundary);}
 s.m.preparation_work=s.m.work-work_before;s.diagnose(err);
 if(!s.m.initialized){s.m.phase=dag_fitch_chart_phase::stopped;s.last_error=err;}
 s.m.copy_bytes=owner.tracked_copy_bytes()-owner_copies+scratch_memory.tracked_copy_bytes()-scratch_copies;
 s.report();out=s.m;
 return valid||(err.code==errc::none&&s.m.status==dag_fitch_chart_status::incomplete);
}
bool dag_fitch_chart::inspect(dag_fitch_chart_metrics& out,error& err) const noexcept {
 if(!state_)return fail(err,errc::invalid_graph,0,"native DAG chart is unavailable");
 out=state_->m;err={};return true;
}
bool dag_fitch_chart::is_pattern_basis_for(const graph& source,const graph& observations) const noexcept {
 return is_graph_basis_for(source,observations)&&state_->m.objective==dag_fitch_chart_objective::reference_ua&&state_->m.pattern_descriptors_ready;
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
 auto& s=*state_;
 if(s.m.witness_available){out=s.m;err={};return true;}
 if(s.m.seeded_nodes>=s.source->nodes.size())return fail(err,errc::invalid_graph,0,"native DAG chart seed cursor is invalid");
 // Exactly one event for every unseeded non-UA node plus UA closure. advance
 // may stop earlier at a captured cap; never spend a relaxation/frontier event.
 return advance(s.source->nodes.size()-s.m.seeded_nodes,scratch_memory,out,err,stop);
}
bool dag_fitch_chart::solve(memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop) noexcept {
 if(!state_||!state_->m.initialized)return fail(err,errc::invalid_graph,0,"native DAG chart is not initialized");
 do {if(!advance(state_->limits.max_combinations,scratch_memory,out,err,stop))return false;}while(!state_->m.terminal);
 return true;
}
bool dag_fitch_chart::advance(uint64_t quota,memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop) noexcept {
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
 chart_meter w{s.m,s.limits,err,stop};uint64_t closed{};
 while(closed<quota&&s.m.phase!=dag_fitch_chart_phase::complete&&s.m.phase!=dag_fitch_chart_phase::stopped){
  const auto phase_before=s.m.work;const bool okay=s.step_event(scratch_memory,w);const auto paid=s.m.work-phase_before;
  if(s.event_phase==dag_fitch_chart_phase::seed||s.event_phase==dag_fitch_chart_phase::seed_root)s.m.seed_work+=paid;
  else if(s.event_phase==dag_fitch_chart_phase::relaxation)s.m.bound_work+=paid;else s.m.frontier_work+=paid;
  if(!okay){s.diagnose(err);s.last_error=err;s.m.phase=dag_fitch_chart_phase::stopped;break;}
  if(!sum(s.m.events,1,err)){s.diagnose(err);s.last_error=err;s.m.phase=dag_fitch_chart_phase::stopped;break;}
  ++closed;
 }
 s.m.search_work+=s.m.work-before;
 s.m.copy_bytes+=memory_->tracked_copy_bytes()-oc+scratch_memory.tracked_copy_bytes()-qc;
 s.m.quota_reached=closed==quota&&s.m.phase!=dag_fitch_chart_phase::complete&&s.m.phase!=dag_fitch_chart_phase::stopped;
 s.report();out=s.m;
 return err.code==errc::none;
}
bool dag_fitch_chart::materialize_source_witness(graph& result,const load_options& options,memory_budget& scratch_memory,
 dag_fitch_chart_witness_metrics& out,error& err,buffer<uint64_t>* source_nodes,buffer<uint64_t>* source_edges,ogi::stop_token stop) noexcept {
 out={};out.attempted=true;err={};
 if(source_nodes)source_nodes->clear();
 if(source_edges)source_edges->clear();
 if(!state_||!state_->m.witness_available){out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart has no complete coherent witness");}
 auto& s=*state_;
 if(!options.memory||options.memory==memory_||options.memory==&scratch_memory||options.memory==s.source->memory||
    options.memory==s.observations->memory||&scratch_memory==memory_||&scratch_memory==s.source->memory||
    &scratch_memory==s.observations->memory||&result==s.source||&result==s.observations||
    result.memory||result.finalized||result.nodes.size()||options.root_boundary.storage||
    (source_nodes&&source_nodes==source_edges)){
  out.stop=dag_fitch_chart_stop::invalid;
  return fail(err,errc::invalid_graph,0,"native DAG chart emission needs fresh output and distinct providers/maps");}
 const auto status=s.m.status;const auto cause=s.m.stop;const auto cancelled=s.m.cancelled;
 s.m.status=dag_fitch_chart_status::ready;s.m.stop=dag_fitch_chart_stop::none;s.m.cancelled=false;
 const auto before=s.m.work,oc=memory_->tracked_copy_bytes(),qc=scratch_memory.tracked_copy_bytes(),dc=options.memory->tracked_copy_bytes();
 chart_meter w{s.m,s.limits,err,stop};
 const bool okay=[&]() noexcept {
  buffer<uint64_t> nodes{scratch_memory,true},edges{scratch_memory,true},remap{scratch_memory,true},selected_states{scratch_memory,true};
  if(!remap.resize(s.source->nodes.size(),err))return false;
  for(size_t i=0;i<remap.size();++i){if(!w.take())return false;
  remap[i]=none;}
  if(!nodes.push(s.source->root,err))return false;
  scratch_memory.note_copy(sizeof(uint64_t));
  if(!selected_states.push(none,err))return false;
  scratch_memory.note_copy(sizeof(uint64_t));
  remap[s.source->root]=0;sampling_metrics emitted{};
  for(size_t head=0;head<nodes.size();++head){if(!w.take())return false;
  const auto parent=nodes[head];
   const auto append=[&](chart_choice pick) noexcept {
    if(!w.take())return false;
    if(pick.edge>=s.source->edges.size()||pick.state>=s.candidates.size())return fail(err,errc::invalid_graph,parent,"chart witness backpointer is invalid");
    const auto& e=s.source->edges[pick.edge];
    if(e.parent!=parent||s.candidates[pick.state].source!=e.child||remap[e.child]!=none)
     return fail(err,errc::invalid_graph,parent,"chart witness is not a source TREE parse");
    const auto next=nodes.size();
    if(!nodes.push(e.child,err))return false;
    scratch_memory.note_copy(sizeof(uint64_t));
    if(!selected_states.push(pick.state,err))return false;
    scratch_memory.note_copy(sizeof(uint64_t));
    if(!edges.push(pick.edge,err))return false;
    scratch_memory.note_copy(sizeof(uint64_t));remap[e.child]=next;
    if(!sum(emitted.selected_mutations,e.mutation_count,err))return false;
    for(uint64_t j=0;j<e.mutation_count;++j){if(!w.take()||!sum(emitted.selected_alleles,s.source->mutations[e.mutation_begin+j].allele_count,err))return false;}
    return true;
   };
   if(parent==s.source->root){if(!append({s.best_edge,s.best_state}))return false;}
   else {const auto c=s.candidates[selected_states[head]];
    for(uint64_t j=0;j<c.choice_count;++j)if(!append(s.choices[c.choices_begin+j]))return false;}
  }
  emitted.selected_nodes=nodes.size();emitted.selected_edges=edges.size();
  out.nodes=nodes.size();out.edges=edges.size();out.mutations=emitted.selected_mutations;out.alleles=emitted.selected_alleles;
  if(nodes.size()>options.max_nodes||edges.size()>options.max_edges||nodes.size()>s.limits.max_nodes||edges.size()>s.limits.max_edges)
   return fail(err,errc::resource_limit,0,"native DAG chart witness exceeds output caps");
  const auto shape=sampling_detail::graph_shape(*s.source,emitted);uint64_t bytes{};
  if(!sampling_detail::payload_size(shape,bytes,err)||!w.take(0))return false;
  if(bytes>s.limits.max_work-s.m.work){s.m.stop=dag_fitch_chart_stop::work_limit;return false;}
  if(!sampling_detail::emit(*s.source,nodes,edges,remap,shape,result,options,emitted,err))return false;
  s.m.work+=bytes; // Exact complete copy, admitted before its noninterruptible emission.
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
 out.work=s.m.work-before;out.copy_bytes=memory_->tracked_copy_bytes()-oc+scratch_memory.tracked_copy_bytes()-qc+options.memory->tracked_copy_bytes()-dc;
 out.stop=s.m.stop;
 if(!okay&&out.stop==dag_fitch_chart_stop::none)out.stop=err.code==errc::resource_limit?dag_fitch_chart_stop::memory_limit:dag_fitch_chart_stop::invalid;
 if(!okay&&err.code==errc::none)fail(err,errc::resource_limit,s.m.work,"native DAG chart materialization reached captured WORK limit");
 s.m.materialization_work+=out.work;s.m.copy_bytes+=out.copy_bytes;s.m.status=status;s.m.stop=cause;s.m.cancelled=cancelled;s.report();
 return okay;
}
bool dag_fitch_chart::state::seed_event(memory_budget&,chart_meter& w) noexcept {
 if(m.phase==dag_fitch_chart_phase::seed_root){
  const auto edge_id=source->outgoing[source->nodes[source->root].outgoing_begin];
  const auto before=m.combinations;const bool okay=consider_root(edge_id,seed[source->edges[edge_id].child],w);
  node_progress[source->root].combinations+=m.combinations-before;
  if(okay)m.phase=dag_fitch_chart_phase::relaxation;
  return okay;
 }
 const auto node_id=source->topological[seed_at-1];const auto& n=source->nodes[node_id];
 auto& picked=active_picked;auto& profile=active_profile;picked.clear();
 uint64_t id=none,baseline{},hash{};bool share{};const auto before=m.combinations;
 bool okay{};
 if(n.kind==node_kind::leaf)okay=combination(w)&&retain(node_id,nullptr,0,profile,0,0,false,id,w);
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
 if(!checked_mul(source->nodes.size(),4,cells)||cells>__SIZE_MAX__)return fail(w.err,errc::overflow,0,"chart relaxed plane extent overflows");
 buffer<uint64_t> plane{scratch_memory,true};if(!plane.resize(size_t(cells),w.err))return false;
 for(size_t ti=source->topological.size();ti;--ti){const auto node_id=source->topological[ti-1];const auto& n=source->nodes[node_id];
  if(n.kind==node_kind::leaf){uint8_t mask{};if(!leaf_mask(leaf_rank[node_id],pattern,mask,w))return false;
   for(unsigned state=0;state<4;++state){if(!w.take())return false;
   plane[node_id*4+state]=(mask&(1u<<state))?0:none;}
  }else {
   for(unsigned parent=0;parent<4;++parent){uint64_t total{};
    for(uint64_t at=0;at<n.outgoing_count;){const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;uint64_t best=none;
     do {const auto child=source->edges[source->outgoing[n.outgoing_begin+at]].child;
      for(unsigned state=0;state<4;++state){if(!w.take())return false;
      const auto inside=plane[child*4+state];
       if(inside!=none){uint64_t cost=inside;if(!sum(cost,state!=parent,w.err))return false;
       if(cost<best)best=cost;}}
      ++at;
     }while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==group);
     if(best==none)return fail(w.err,errc::invalid_graph,node_id,"chart relaxed child group has no finite realization");
     if(!sum(total,best,w.err))return false;
    }
    plane[node_id*4+parent]=total;
   }
  }
 }
 uint64_t weighted{};
 if(m.objective==dag_fitch_chart_objective::reference_ua){
  const auto root=plane[source->root*4+patterns[pattern].reference];
  if(!checked_mul(root,patterns[pattern].weight,weighted))return fail(w.err,errc::overflow,pattern,"chart relaxed root sum overflows");
 }else{
  // Inside-equivalent columns may have distinct outside masks. Minimize each
  // subpopulation independently: a relaxation over original-column parses,
  // not one representative or averaged response for the whole inside class.
  for(unsigned outside=1;outside<16;++outside){
   if(!w.take())return false;const auto count=outside_counts[pattern].masks[outside];if(!count)continue;
   uint64_t root=none;for(unsigned state=0;state<4;++state){if(!w.take())return false;
    if((outside&(1u<<state))&&plane[source->root*4+state]<root)root=plane[source->root*4+state];}
   uint64_t contribution{};
   if(root==none)return fail(w.err,errc::invalid_graph,pattern,"chart outside closure has no finite realization");
   if(!checked_mul(root,count,contribution))return fail(w.err,errc::overflow,pattern,"chart weighted outside closure overflows");
   if(!sum(weighted,contribution,w.err))return false;
  }
 }
 // A hard stop can leave private accumulators partial, but never marks this
 // pattern completed or publishes a lower bound from that partial coverage.
 for(uint64_t node=0;node<source->nodes.size();++node){if(!w.take())return false;
  uint64_t contribution=weighted;
  if(node!=source->root){uint64_t inside=none;
   for(unsigned state=0;state<4;++state)if(plane[node*4+state]<inside)inside=plane[node*4+state];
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
 const auto& n=source->nodes[node_id];frontiers[node_id]={candidates.size(),0};node_progress[node_id].started=true;
 active_options.clear();active_offsets.clear();active_digits.clear();active_index.clear();
 if(!active_offsets.push(0,w.err))return false;
 for(uint64_t at=0;at<n.outgoing_count;){const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;
  do {if(!w.take())return false;
  const auto edge_id=source->outgoing[n.outgoing_begin+at];const auto child=source->edges[edge_id].child;
   const auto f=frontiers[child];if(!node_progress[child].complete||!f.count)return fail(w.err,errc::invalid_graph,child,"chart child frontier is not closed");
   for(uint64_t j=0;j<f.count;++j){if(!w.take()||!active_options.push({edge_id,f.begin+j},w.err))return false;
   owner->note_copy(sizeof(chart_choice));}
   ++at;
  }while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==group);
  if(!active_offsets.push(active_options.size(),w.err))return false;
 }
 if(active_offsets.size()<2)return fail(w.err,errc::invalid_graph,node_id,"chart inner node has no child groups");
 if(!active_digits.resize(active_offsets.size()-1,w.err))return false;
 active_ready=true;return true;
}
bool dag_fitch_chart::state::frontier_event(uint64_t node_id,memory_budget&,chart_meter& w) noexcept {
 auto& frontier=frontiers[node_id];auto& progress=node_progress[node_id];
 if(!active_ready&&!setup_node(node_id,w))return false;
 const auto groups=active_digits.size();active_picked.clear();
 for(size_t j=0;j<groups;++j){if(!w.take()||!active_picked.push(active_options[active_offsets[j]+active_digits[j]],w.err))return false;
  owner->note_copy(sizeof(chart_choice));}
 uint64_t baseline{},hash{};bool share{};const auto before=m.combinations;
 const bool combined=combine(active_picked.data(),groups,active_profile,baseline,hash,share,w);
 progress.combinations+=m.combinations-before;if(!combined)return false;
 if(active_index.empty()||frontier.count+1>active_index.size()/2){const auto old=active_index.size();
  if(old>__SIZE_MAX__/2)return fail(w.err,errc::overflow,node_id,"chart profile index overflows");
  buffer<uint64_t> grown{*owner};if(!grown.resize(old?old*2:16,w.err))return false;
  for(uint64_t j=0;j<frontier.count;++j){if(!w.take())return false;const auto id=frontier.begin+j;auto slot=candidates[id].hash&(grown.size()-1);
   while(grown[slot]){if(!w.take())return false;
   slot=(slot+1)&(grown.size()-1);}grown[slot]=id+1;}
  active_index=static_cast<buffer<uint64_t>&&>(grown);
 }
 uint64_t slot=hash&(active_index.size()-1),existing=none;
 while(active_index[slot]){if(!w.take())return false;
 const auto id=active_index[slot]-1;bool equal=candidates[id].hash==hash;
  for(uint64_t p=0;equal&&p<patterns.size();++p){uint8_t mask{};if(!read_mask(id,p,mask,w))return false;
  equal=mask==active_profile[p];}
  if(equal){existing=id;break;}slot=(slot+1)&(active_index.size()-1);
 }
 if(existing!=none){if(!sum(m.deduplicated,1,w.err)||!sum(progress.deduplicated,1,w.err))return false;
  if(baseline<candidates[existing].baseline&&!retain(node_id,active_picked.data(),groups,active_profile,baseline,hash,share,existing,w))return false;
 }else {uint64_t id=none;if(!retain(node_id,active_picked.data(),groups,active_profile,baseline,hash,share,id,w))return false;
  active_index[slot]=id+1;++frontier.count;}
 if(!progress.coherent_available||baseline<progress.coherent_inside){progress.coherent_inside=baseline;progress.coherent_available=true;}
 bool next{};
 for(size_t j=groups;j;--j){if(!w.take())return false;
 const auto k=j-1;
  if(++active_digits[k]<active_offsets[k+1]-active_offsets[k]){next=true;break;}active_digits[k]=0;}
 if(!next){progress.complete=true;++m.completed_nodes;--full_at;active_ready=false;
  active_options.clear();active_offsets.clear();active_digits.clear();active_index.clear();}
 return true;
}
bool dag_fitch_chart::state::next_frontier_node(chart_meter& w) noexcept {
 while(full_at){const auto node_id=source->topological[full_at-1];
  if(node_id==source->root){--full_at;continue;}
  if(source->nodes[node_id].kind!=node_kind::leaf)return true;
  if(!w.take())return false;
  frontiers[node_id]={seed[node_id],1};
  node_progress[node_id].started=node_progress[node_id].complete=true;++m.completed_nodes;--full_at;
 }
 m.phase=dag_fitch_chart_phase::root;node_progress[source->root].started=true;return true;
}
bool dag_fitch_chart::state::step_event(memory_budget& scratch_memory,chart_meter& w) noexcept {
 for(;;){event_phase=m.phase;
  if(m.phase==dag_fitch_chart_phase::seed){
   while(seed_at&&source->topological[seed_at-1]==source->root)--seed_at;
   if(!seed_at){m.phase=dag_fitch_chart_phase::seed_root;continue;}
   return seed_event(scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::seed_root)return seed_event(scratch_memory,w);
  if(m.phase==dag_fitch_chart_phase::relaxation){
   if(patterns.empty()){m.relaxation_complete=m.lower_bound_available=true;m.lower_bound=m.relaxed_lower_bound=m.outside_constant;
    m.phase=dag_fitch_chart_phase::frontier;continue;}
   return relaxed_event(scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::frontier){
   if(!next_frontier_node(w))return false;
   if(m.phase==dag_fitch_chart_phase::root)continue;
   return frontier_event(source->topological[full_at-1],scratch_memory,w);
  }
  if(m.phase==dag_fitch_chart_phase::root){const auto& ua=source->nodes[source->root];
   const auto edge_id=source->outgoing[ua.outgoing_begin+root_edge_at];const auto f=frontiers[source->edges[edge_id].child];
   if(!f.count||!node_progress[source->edges[edge_id].child].complete)return fail(w.err,errc::invalid_graph,edge_id,"chart root child is not closed");
   const auto before=m.combinations;const bool okay=consider_root(edge_id,f.begin+root_candidate_at,w);
   node_progress[source->root].combinations+=m.combinations-before;if(!okay)return false;
   if(++root_candidate_at==f.count){root_candidate_at=0;++root_edge_at;}
   if(root_edge_at==ua.outgoing_count){m.completed=m.optimal=m.lower_bound_available=true;m.lower_bound=m.best_score;
    m.status=dag_fitch_chart_status::optimal;m.phase=dag_fitch_chart_phase::complete;
    node_progress[source->root].complete=true;++m.completed_nodes;}
   return true;
  }
  return fail(w.err,errc::invalid_graph,0,"native chart has no active event phase");
 }
}
uint8_t dag_fitch_chart::state::mask_unmetered(uint64_t id,uint64_t pattern) const noexcept {
 const auto& c=candidates[id];if(c.profile_leaf==none)return masks[c.profile_begin+pattern];
 const auto& p=patterns[pattern];uint64_t lo{},hi=p.count;
 while(lo<hi){const auto mid=lo+(hi-lo)/2;if(sparse[p.begin+mid].leaf<c.profile_leaf)lo=mid+1;else hi=mid;}
 return uint8_t(1u<<((lo<p.count&&sparse[p.begin+lo].leaf==c.profile_leaf)?sparse[p.begin+lo].state:p.reference));
}
bool dag_fitch_chart::inspect_node(uint64_t node,dag_fitch_chart_node_metrics& out,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->node_progress.size())return fail(err,errc::invalid_graph,node,"chart node inspection coordinate is unavailable");
 const auto& s=*state_;const auto& p=s.node_progress[node];dag_fitch_chart_node_metrics row{};
 row.source_node=node;row.child_groups=p.groups;row.frontier_rows=s.frontiers[node].count;row.seed_state=s.seed[node];
 row.combinations=p.combinations;row.deduplicated=p.deduplicated;row.is_ua=node==s.source->root;
 row.seed_available=row.seed_state!=none;row.frontier_started=p.started;row.frontier_complete=p.complete;
 row.coherent_inside_available=row.is_ua?s.m.witness_available:p.coherent_available;
 if(row.coherent_inside_available)row.coherent_inside=row.is_ua?s.m.best_score:p.coherent_inside;
 row.relaxed_inside_available=s.m.relaxation_complete;
 if(row.relaxed_inside_available)row.relaxed_inside=p.relaxed_inside;
 out=row;err={};return true;
}
bool dag_fitch_chart::inspect_frontier(uint64_t node,uint64_t row,dag_fitch_chart_frontier_row& out,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count)
  return fail(err,errc::invalid_graph,node,"chart frontier row is unavailable");
 const auto id=state_->frontiers[node].begin+row;const auto& c=state_->candidates[id];
 out={node,row,id,c.baseline,c.choice_count};err={};return true;
}
bool dag_fitch_chart::copy_frontier(uint64_t node,uint64_t first,dag_fitch_chart_frontier_row* rows,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||first>state_->frontiers[node].count||(!rows&&capacity))
  return fail(err,errc::invalid_graph,node,"chart frontier page is unavailable");
 const auto f=state_->frontiers[node];const auto remaining=f.count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto id=f.begin+first+i;const auto& c=state_->candidates[id];rows[i]={node,first+i,id,c.baseline,c.choice_count};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::copy_profile(uint64_t node,uint64_t row,uint64_t first,dag_fitch_chart_profile_cell* cells,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count||first>state_->patterns.size()||(!cells&&capacity))
  return fail(err,errc::invalid_graph,node,"chart profile page is unavailable");
 const auto& s=*state_;const auto id=s.frontiers[node].begin+row;const auto remaining=s.patterns.size()-first;
 const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto pattern=first+i;const auto& p=s.patterns[pattern];
  cells[i]={pattern,p.representative_site,p.weight,p.reference,s.mask_unmetered(id,pattern)};}
 copied=count;err={};return true;
}
bool dag_fitch_chart::copy_choices(uint64_t node,uint64_t row,uint64_t first,dag_fitch_chart_choice_row* rows,size_t capacity,size_t& copied,error& err) const noexcept {
 if(!state_||!state_->m.initialized||node>=state_->frontiers.size()||row>=state_->frontiers[node].count||(!rows&&capacity))
  return fail(err,errc::invalid_graph,node,"chart choice page is unavailable");
 const auto& s=*state_;const auto& c=s.candidates[s.frontiers[node].begin+row];
 if(first>c.choice_count)return fail(err,errc::invalid_graph,first,"chart choice ordinal is unavailable");
 const auto remaining=c.choice_count-first;const auto count=remaining<capacity?size_t(remaining):capacity;
 for(size_t i=0;i<count;++i){const auto& choice=s.choices[c.choices_begin+first+i];
  rows[i]={first+i,choice.edge,s.candidates[choice.state].source,choice.state};}
 copied=count;err={};return true;
}
} // namespace ogi_phylo
