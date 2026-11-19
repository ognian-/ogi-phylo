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
struct chart_pattern {uint64_t begin{},count{},weight{},hash{};uint8_t reference{};};
struct chart_choice {uint64_t edge{},state{};};
struct chart_candidate {uint64_t source{},baseline{},profile_begin{none},profile_leaf{none},choices_begin{},choice_count{},hash{};};
struct chart_frontier {uint64_t begin{},count{};};
}
struct dag_fitch_chart::state {
 const graph* source;const graph* observations;memory_budget* owner;dag_fitch_chart_limits limits;
 dag_fitch_chart_metrics m{};bool solved{};error last_error{};
 buffer<uint64_t> source_leaves,observation_leaves,leaf_rank,seed;
 buffer<chart_pattern> patterns;buffer<sparse_state> sparse;
 buffer<chart_candidate> candidates;buffer<chart_choice> choices;buffer<uint8_t> masks;buffer<chart_frontier> frontiers;
 uint64_t best_edge{none},best_state{none};
 state(const graph& s,const graph& o,memory_budget& memory,dag_fitch_chart_limits l) noexcept:
  source{&s},observations{&o},owner{&memory},limits{l},source_leaves{memory},observation_leaves{memory},
  leaf_rank{memory},seed{memory},patterns{memory},sparse{memory},candidates{memory},choices{memory},masks{memory},frontiers{memory}{
  limits.cancellation={};m.attempted=true;m.nodes=s.nodes.size();m.edges=s.edges.size();m.sites=o.reference_sequence.size;
 }
 void report() noexcept {
  m.patterns=patterns.size();m.states=candidates.size();m.profile_bytes=masks.size();
  m.backpointer_bytes=choices.size()*sizeof(chart_choice);m.owner_current_bytes=owner->current();m.owner_peak_bytes=owner->peak();
 }
 void diagnose(error& err) noexcept {
  if(m.stop!=dag_fitch_chart_stop::none)return;
  if(err.code==errc::resource_limit){m.stop=dag_fitch_chart_stop::memory_limit;m.status=dag_fitch_chart_status::incomplete;}
  else if(err.code==errc::unsupported){m.stop=dag_fitch_chart_stop::unsupported;m.status=dag_fitch_chart_status::unsupported;}
  else if(err.code!=errc::none){m.stop=dag_fitch_chart_stop::invalid;m.status=dag_fitch_chart_status::invalid;}
 }
 bool profile(const graph&,buffer<uint64_t>&,chart_meter&) noexcept;
 bool prepare(memory_budget&,chart_meter&) noexcept;
 bool append_pattern(const sparse_state*,uint64_t,uint8_t,uint64_t,buffer<uint64_t>&,chart_meter&) noexcept;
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
 bool seed_all(memory_budget&,chart_meter&) noexcept;
 bool search_all(memory_budget&,chart_meter&) noexcept;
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
 uint64_t hash,buffer<uint64_t>& index,chart_meter& w) noexcept {
 if(index.empty()||patterns.size()+1>index.size()/2){
  const auto old=index.size();if(old>__SIZE_MAX__/2)return fail(w.err,errc::overflow,0,"chart pattern index overflow");
  buffer<uint64_t> grown{*owner};if(!grown.resize(old?old*2:16,w.err))return false;
  for(size_t i=0;i<patterns.size();++i){uint64_t at=patterns[i].hash&(grown.size()-1);
   while(grown[at]){if(!w.take())return false;
   at=(at+1)&(grown.size()-1);}grown[at]=i+1;}
  index=static_cast<buffer<uint64_t>&&>(grown);
 }
 uint64_t at=hash&(index.size()-1);
 while(index[at]){if(!w.take())return false;
 auto& p=patterns[index[at]-1];bool equal=p.reference==reference&&p.count==count;
  for(uint64_t j=0;equal&&j<count;++j){if(!w.take())return false;
  const auto& a=sparse[p.begin+j];equal=a.leaf==row[j].leaf&&a.state==row[j].state;}
  if(equal)return sum(p.weight,1,w.err);
  at=(at+1)&(index.size()-1);
 }
 if(patterns.size()==limits.max_patterns){m.stop=dag_fitch_chart_stop::pattern_limit;m.status=dag_fitch_chart_status::incomplete;return false;}
 chart_pattern p{sparse.size(),count,1,hash,reference};
 for(uint64_t j=0;j<count;++j){if(!w.take()||!sparse.push(row[j],w.err))return false;
 owner->note_copy(sizeof(sparse_state));}
 if(!patterns.push(p,w.err))return false;
 owner->note_copy(sizeof(p));index[at]=patterns.size();return true;
}
bool dag_fitch_chart::state::prepare(memory_budget& scratch_memory,chart_meter& w) noexcept {
 if(!profile(*source,source_leaves,w)||!profile(*observations,observation_leaves,w))return false;
 int cmp{};
 if(!compare_text(*source,source->reference_id,*observations,observations->reference_id,cmp,w))return false;
 if(cmp)return fail(w.err,errc::unsupported,0,"native DAG chart reference identities differ");
 if(!compare_text(*source,source->reference_sequence,*observations,observations->reference_sequence,cmp,w))return false;
 if(cmp||source_leaves.size()!=observation_leaves.size())return fail(w.err,errc::unsupported,0,"native DAG chart observation universes differ");
 if(!leaf_rank.resize(source->nodes.size(),w.err)||!seed.resize(source->nodes.size(),w.err)||!frontiers.resize(source->nodes.size(),w.err))return false;
 for(size_t i=0;i<leaf_rank.size();++i){leaf_rank[i]=none;seed[i]=none;}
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
  if(!append_pattern(count?rows.data()+begin:nullptr,count,ref,hash,index,w))return false;
 }
 m.initialized=true;m.status=dag_fitch_chart_status::ready;return true;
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
  if(!(mask&(1u<<patterns[p].reference))&&!sum(gap,patterns[p].weight,w.err))return false;}
 uint64_t total=candidates[candidate].baseline;if(!sum(total,gap,w.err))return false;
 if(best_state==none||total<m.best_score){best_edge=edge_id;best_state=candidate;m.best_score=total;m.closure_gap=gap;m.witness_available=true;}
 return true;
}
bool dag_fitch_chart::state::seed_all(memory_budget& scratch_memory,chart_meter& w) noexcept {
 buffer<chart_choice> picked{scratch_memory,true};buffer<uint8_t> profile{scratch_memory,true};
 for(size_t ti=source->topological.size();ti;--ti){const auto node_id=source->topological[ti-1];if(node_id==source->root)continue;
  const auto& n=source->nodes[node_id];picked.clear();uint64_t id=none,baseline{},hash{};bool share{};
  if(n.kind==node_kind::leaf){if(!combination(w)||!retain(node_id,nullptr,0,profile,0,0,false,id,w))return false;}
  else {for(uint64_t at=0;at<n.outgoing_count;){if(!w.take())return false;
  const auto edge_id=source->outgoing[n.outgoing_begin+at];
    const auto& e=source->edges[edge_id];if(seed[e.child]==none)return fail(w.err,errc::invalid_graph,node_id,"chart seed child is unavailable");
    if(!picked.push({edge_id,seed[e.child]},w.err))return false;
    scratch_memory.note_copy(sizeof(chart_choice));
    ++at;while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==e.clade){if(!w.take())return false;
    ++at;}}
   if(!combine(picked.data(),picked.size(),profile,baseline,hash,share,w)||!retain(node_id,picked.data(),picked.size(),profile,baseline,hash,share,id,w))return false;
  }
  seed[node_id]=id;
 }
 const auto edge_id=source->outgoing[source->nodes[source->root].outgoing_begin];
 return consider_root(edge_id,seed[source->edges[edge_id].child],w);
}
bool dag_fitch_chart::state::search_all(memory_budget& scratch_memory,chart_meter& w) noexcept {
 buffer<chart_choice> options{scratch_memory,true},picked{scratch_memory,true};
 buffer<uint64_t> offsets{scratch_memory,true},digits{scratch_memory,true},index{scratch_memory,true};
 buffer<uint8_t> profile{scratch_memory,true};
 for(size_t ti=source->topological.size();ti;--ti){const auto node_id=source->topological[ti-1];if(node_id==source->root)continue;
  const auto& n=source->nodes[node_id];auto& frontier=frontiers[node_id];
  if(n.kind==node_kind::leaf){frontier={seed[node_id],1};continue;}
  options.clear();offsets.clear();digits.clear();picked.clear();index.clear();frontier={candidates.size(),0};
  if(!offsets.push(0,w.err))return false;
  for(uint64_t at=0;at<n.outgoing_count;){const auto group=source->edges[source->outgoing[n.outgoing_begin+at]].clade;
   do {if(!w.take())return false;
   const auto edge_id=source->outgoing[n.outgoing_begin+at];const auto child=source->edges[edge_id].child;
    const auto f=frontiers[child];if(!f.count)return fail(w.err,errc::invalid_graph,child,"chart full child frontier is empty");
    for(uint64_t j=0;j<f.count;++j){if(!w.take()||!options.push({edge_id,f.begin+j},w.err))return false;
    scratch_memory.note_copy(sizeof(chart_choice));}
    ++at;
   }while(at<n.outgoing_count&&source->edges[source->outgoing[n.outgoing_begin+at]].clade==group);
   if(!offsets.push(options.size(),w.err))return false;
  }
  const auto groups=offsets.size()-1;
  if(!groups||!digits.resize(groups,w.err)||!picked.resize(groups,w.err))return groups?false:fail(w.err,errc::invalid_graph,node_id,"chart inner node has no groups");
  for(;;){for(size_t j=0;j<groups;++j){if(!w.take())return false;
  picked[j]=options[offsets[j]+digits[j]];}
   uint64_t baseline{},hash{};bool share{};
   if(!combine(picked.data(),groups,profile,baseline,hash,share,w))return false;
   if(index.empty()||frontier.count+1>index.size()/2){const auto old=index.size();
    if(old>__SIZE_MAX__/2)return fail(w.err,errc::overflow,node_id,"chart profile index overflow");
    buffer<uint64_t> grown{scratch_memory,true};if(!grown.resize(old?old*2:16,w.err))return false;
    for(uint64_t j=0;j<frontier.count;++j){const auto id=frontier.begin+j;auto slot=candidates[id].hash&(grown.size()-1);
     while(grown[slot]){if(!w.take())return false;
     slot=(slot+1)&(grown.size()-1);}grown[slot]=id+1;}
    index=static_cast<buffer<uint64_t>&&>(grown);
   }
   uint64_t slot=hash&(index.size()-1),existing=none;
   while(index[slot]){if(!w.take())return false;
   const auto id=index[slot]-1;bool equal=candidates[id].hash==hash;
    for(uint64_t p=0;equal&&p<patterns.size();++p){uint8_t mask{};if(!read_mask(id,p,mask,w))return false;
    equal=mask==profile[p];}
    if(equal){existing=id;break;}slot=(slot+1)&(index.size()-1);
   }
   if(existing!=none){if(!sum(m.deduplicated,1,w.err))return false;
    if(baseline<candidates[existing].baseline&& !retain(node_id,picked.data(),groups,profile,baseline,hash,share,existing,w))return false;
   }else {uint64_t id=none;if(!retain(node_id,picked.data(),groups,profile,baseline,hash,share,id,w))return false;
    index[slot]=id+1;++frontier.count;}
   bool next{};
   for(size_t j=groups;j;--j){if(!w.take())return false;
   const auto k=j-1;
    if(++digits[k]<offsets[k+1]-offsets[k]){next=true;break;}digits[k]=0;}
   if(!next)break;
  }
 }
 const auto& ua=source->nodes[source->root];
 for(uint64_t j=0;j<ua.outgoing_count;++j){const auto edge_id=source->outgoing[ua.outgoing_begin+j];const auto f=frontiers[source->edges[edge_id].child];
  for(uint64_t i=0;i<f.count;++i)if(!consider_root(edge_id,f.begin+i,w))return false;}
 m.completed=m.optimal=true;m.status=dag_fitch_chart_status::optimal;return true;
}
dag_fitch_chart::~dag_fitch_chart(){reset();}
void dag_fitch_chart::reset() noexcept {
 if(state_){state_->~state();memory_->deallocate(state_);}state_=nullptr;memory_=nullptr;
}
bool dag_fitch_chart::initialize(const graph& source,const graph& observations,memory_budget& owner,
 memory_budget& scratch_memory,dag_fitch_chart_limits limits,dag_fitch_chart_metrics& out,error& err) noexcept {
 out={};err={};out.attempted=true;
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
 memory_=&owner;state_=::new(allocation) state{source,observations,owner,limits};auto& s=*state_;
 const auto owner_copies=owner.tracked_copy_bytes(),scratch_copies=scratch_memory.tracked_copy_bytes();
 const auto work_before=s.m.work;bool valid{};
 {
  const auto began=clock_ns();load_options options{.memory=&scratch_memory,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
  valid=validate_semantics(source,options,err)&&(&source==&observations||validate_semantics(observations,options,err));
  s.m.validation_ns=clock_ns()-began;
 }
 if(valid){chart_meter w{s.m,s.limits,err,limits.cancellation};valid=s.prepare(scratch_memory,w);}
 s.m.preparation_work=s.m.work-work_before;s.diagnose(err);
 s.m.copy_bytes=owner.tracked_copy_bytes()-owner_copies+scratch_memory.tracked_copy_bytes()-scratch_copies;
 s.report();out=s.m;
 return valid||(err.code==errc::none&&s.m.status==dag_fitch_chart_status::incomplete);
}
bool dag_fitch_chart::inspect(dag_fitch_chart_metrics& out,error& err) const noexcept {
 if(!state_)return fail(err,errc::invalid_graph,0,"native DAG chart is unavailable");
 out=state_->m;err={};return true;
}
bool dag_fitch_chart::solve(memory_budget& scratch_memory,dag_fitch_chart_metrics& out,error& err,ogi::stop_token stop) noexcept {
 if(!state_||!state_->m.initialized)return fail(err,errc::invalid_graph,0,"native DAG chart is not initialized");
 auto& s=*state_;out=s.m;err={};
 if(&scratch_memory==memory_||&scratch_memory==s.source->memory||&scratch_memory==s.observations->memory)
  return fail(err,errc::invalid_graph,0,"native DAG chart solve needs distinct scratch provider");
 if(s.solved){err=s.last_error;return err.code==errc::none;}
 s.solved=true;const auto before=s.m.work;const auto oc=memory_->tracked_copy_bytes(),qc=scratch_memory.tracked_copy_bytes();
 chart_meter w{s.m,s.limits,err,stop};const bool okay=s.seed_all(scratch_memory,w)&&s.search_all(scratch_memory,w);
 s.m.search_work+=s.m.work-before;s.diagnose(err);s.last_error=err;
 s.m.copy_bytes+=memory_->tracked_copy_bytes()-oc+scratch_memory.tracked_copy_bytes()-qc;
 s.report();out=s.m;
 return okay||(err.code==errc::none&&s.m.status==dag_fitch_chart_status::incomplete);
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
} // namespace ogi_phylo
