#include "native_context_search_internal.hpp"

namespace ogi_phylo::native_context_detail {
namespace {
struct retention_clock {
  native_context_outcome_report& report;memory_budget& memory;uint64_t began{clock_ns()};
  ~retention_clock(){report.retention_ns+=clock_ns()-began;report.current_bytes=memory.current();}
};
bool preferred(const native_context_outcome& a,const native_context_outcome& b) noexcept {
  if(a.score!=b.score)return a.score<b.score;
  if(a.completed!=b.completed)return a.completed;
  return a.origin==native_context_event_kind::finished&&b.origin!=native_context_event_kind::finished;
}
}
outcome_retirement_sample::~outcome_retirement_sample() noexcept {if(report)report->current_bytes=memory.current();}
outcome_store::outcome_store(native_context_outcome_limits l) noexcept:
  memory{l.max_bytes},retirement{memory},topologies{memory,true},keys{memory,true},clades{memory,true},
  order{memory,true},minimum{memory,true},stack{memory,true},children{memory,true},key{memory,true},
  bits{memory,true},clade_ids{memory,true},signature{memory,true},
  responses{memory,true},response{memory,true},primary_response{memory,true}{}

void outcome_store::release(state& s) noexcept {
  auto& r=s.report.outcomes;
  if(memory.peak()>r.peak_bytes)r.peak_bytes=memory.peak();
  r.retired_bytes+=memory.current();r.retired+=count;count=0;
  for(auto& row:records)row.active=false;
  topologies=buffer<local_node>{memory,true};keys=buffer<uint64_t>{memory,true};clades=buffer<uint64_t>{memory,true};
  order=buffer<uint64_t>{memory,true};minimum=buffer<uint64_t>{memory,true};stack=buffer<uint64_t>{memory,true};
  children=buffer<uint64_t>{memory,true};key=buffer<uint64_t>{memory,true};bits=buffer<uint64_t>{memory,true};
  clade_ids=buffer<uint64_t>{memory,true};signature=buffer<uint64_t>{memory,true};
  responses=buffer<uint64_t>{memory,true};response=buffer<uint64_t>{memory,true};primary_response=buffer<uint64_t>{memory,true};
  active=response_active=primary_response_ready=false;
  r.current_bytes=memory.current();
}
void outcome_store::refuse(state& s,error problem) noexcept {
  auto& r=s.report.outcomes;r.refused=true;
  if(r.retention_error.code==errc::none)r.retention_error=problem;
  if(r.response_enabled){r.response_refused=true;if(r.response_error.code==errc::none)r.response_error=problem;}
  selected_count=0;r.response_selected_distinct=0;release(s);
}
bool outcome_store::take(state& s,uint64_t amount) noexcept {
  if(!active)return false;
  auto& r=s.report.outcomes;
  if(capturing){
    auto& capture=s.local_report->capture;
    if(capture_closed)return false;
    if(amount>s.local_policy.capture.max_work-capture.work){
      capture.work_limited=capture.refused=capture_closed=true;
      capture.problem={errc::resource_limit,capture.work,"native context neutral capture WORK exhausted"};return false;
    }
  }
  if(s.cancellation.stop_requested()){refuse(s,{errc::unsupported,r.work,"native context outcome retention cancelled"});return false;}
  if(amount>s.limits.outcomes.max_work-r.work){
    if(capturing){
      auto& capture=s.local_report->capture;capture.work_limited=capture.refused=capture_closed=true;
      capture.problem={errc::resource_limit,r.work,"native context retention WORK unavailable for neutral capture"};return false;
    }
    refuse(s,{errc::resource_limit,r.work,"native context outcome work exhausted"});return false;
  }
  r.work+=amount;if(capturing)s.local_report->capture.work+=amount;return true;
}
void outcome_store::initialize(state& s) noexcept {
  auto& r=s.report.outcomes;retirement.report=&r;r.current_bytes=memory.current();
  const auto& l=s.limits.outcomes;
  if((!s.limits.outcome_sink&&!s.local_report)||l.max_count<=1)return;
  r.enabled=true;retention_clock elapsed{r,memory};active=true;
  if(l.max_count>native_context_max_outcomes||!l.max_bytes||l.max_bytes==none||!l.max_work||l.max_work==none||
     l.max_regret==none||(!s.local_report&&(!l.max_publication_work||l.max_publication_work==none))){
    refuse(s,{errc::resource_limit,0,"native context outcome limits are not finite/admissible"});return;
  }
  slots=s.slots;leaf_words=(s.leaves().size()+63)/64;
  uint64_t topology_cells{},key_cells{},clade_cells{},temporary_cells{},initialization{};
  if(!checked_mul(slots,2,key_stride)||!checked_mul(slots,leaf_words,clade_stride)||
     !checked_mul(slots,l.max_count,topology_cells)||!checked_mul(key_stride,l.max_count,key_cells)||
     !checked_mul(clade_stride,l.max_count,clade_cells)||!checked_mul(slots,5,temporary_cells)||
     !checked_add(topology_cells,key_cells,initialization)||!checked_add(initialization,clade_cells,initialization)||
     !checked_add(initialization,temporary_cells,initialization)||!checked_add(initialization,key_stride,initialization)||
     !checked_add(initialization,clade_stride,initialization)||!checked_add(initialization,clade_stride,initialization)||
     topology_cells>__SIZE_MAX__||key_cells>__SIZE_MAX__||clade_cells>__SIZE_MAX__||
     key_stride>__SIZE_MAX__||clade_stride>__SIZE_MAX__){
    refuse(s,{errc::overflow,slots,"native context outcome storage extent overflows"});return;
  }
  if(!take(s,initialization))return;error problem{};
  if(!topologies.resize(size_t(topology_cells),problem)||!keys.resize(size_t(key_cells),problem)||
     !clades.resize(size_t(clade_cells),problem)||!order.reserve(size_t(slots),problem)||
     !minimum.resize(size_t(slots),problem)||!stack.reserve(size_t(slots),problem)||
     !children.reserve(size_t(slots),problem)||!key.reserve(size_t(key_stride),problem)||
     !bits.resize(size_t(clade_stride),problem)||!clade_ids.reserve(size_t(slots),problem)||
     !signature.resize(size_t(clade_stride),problem)){refuse(s,problem);return;}
  r.peak_bytes=memory.peak();
  if(!l.response_diversity)return;
  r.response_enabled=response_active=true;uint64_t saved{},temporary{},extent{};
  if(!checked_mul(s.word_count,4,response_stride)){
    disable_response(s,{errc::overflow,s.word_count,"native context response storage overflows"});return;
  }
  // Keep zero-pattern response addresses real without inventing a pattern.
  if(!response_stride)response_stride=1;
  if(!checked_mul(response_stride,l.max_count,saved)||
     !checked_mul(response_stride,2,temporary)||!checked_add(saved,temporary,extent)||
     saved>__SIZE_MAX__||response_stride>__SIZE_MAX__){
    disable_response(s,{errc::overflow,s.word_count,"native context response storage overflows"});return;
  }
  if(!take_response(s,extent))return;
  if(!responses.resize(size_t(saved),problem)||!response.resize(size_t(response_stride),problem)||
     !primary_response.resize(size_t(response_stride),problem)){disable_response(s,problem);return;}
  if(memory.peak()>r.peak_bytes)r.peak_bytes=memory.peak();
}
void outcome_store::disable_response(state& s,error problem) noexcept {
  auto& r=s.report.outcomes;r.response_refused=true;
  if(r.response_error.code==errc::none)r.response_error=problem;
  if(memory.peak()>r.peak_bytes)r.peak_bytes=memory.peak();const auto before=memory.current();
  responses=buffer<uint64_t>{memory,true};response=buffer<uint64_t>{memory,true};primary_response=buffer<uint64_t>{memory,true};
  r.retired_bytes+=before-memory.current();response_active=primary_response_ready=false;r.response_selected_distinct=0;
  r.current_bytes=memory.current();
}
bool outcome_store::take_response(state& s,uint64_t amount) noexcept {
  if(!response_active)return false;auto& r=s.report.outcomes;
  if(s.cancellation.stop_requested()){
    disable_response(s,{errc::unsupported,r.work,"native context response retention cancelled"});return false;
  }
  if(capturing&&(capture_closed||amount>s.local_policy.capture.max_work-s.local_report->capture.work)){
    auto& capture=s.local_report->capture;capture.work_limited=capture.refused=capture_closed=true;
    capture.problem={errc::resource_limit,capture.work,"native context response capture WORK exhausted"};
    disable_response(s,capture.problem);return false;
  }
  if(amount>s.limits.outcomes.max_work-r.work){
    disable_response(s,{errc::resource_limit,r.work,"native context response retention WORK exhausted"});return false;
  }
  r.work+=amount;r.response_work+=amount;if(capturing)s.local_report->capture.work+=amount;return true;
}
bool outcome_store::make_response(state& s,uint64_t root,uint64_t score,bool trial) noexcept {
  if(!response_active)return false;
  if(root>=s.slots){refuse(s,{errc::invalid_graph,root,"native context response root is invalid"});return false;}
  if(!s.word_count)response[0]=0;
  uint64_t exterior=s.report.baseline_constant;
  for(uint64_t w=0;w<s.word_count;++w){
    if(!take_response(s,4))return false;uint64_t common{},domain{};
    for(uint64_t state=0;state<4;++state){const auto mask=s.mask_at(root,state,w,trial)&s.words[size_t(w)].valid;
      response[size_t(state*s.word_count+w)]=mask;domain|=mask;common|=mask&s.outside_planes[size_t(state*s.word_count+w)];}
    if(domain!=s.words[size_t(w)].valid){refuse(s,{errc::invalid_graph,root,"native context response mask domain is incomplete"});return false;}
    const auto penalty=s.words[size_t(w)].valid&~common;
    if(!take_response(s,s.words[size_t(w)].uniform?1:uint64_t(__builtin_popcountll(penalty))))return false;
    if(!checked_add(exterior,s.weighted(penalty,w),exterior)){
      refuse(s,{errc::overflow,root,"native context response exterior cost overflows"});return false;}
  }
  if(!take_response(s))return false;
  if(score<exterior){refuse(s,{errc::invalid_graph,root,"native context response inside cost is inconsistent"});return false;}
  response_inside=score-exterior;return true;
}
bool outcome_store::copy_response(state& s,uint64_t* output,const uint64_t* input) noexcept {
  if(!take_response(s,response_stride))return false;auto& r=s.report.outcomes;uint64_t bytes{},total{},response_total{};
  if(!checked_mul(response_stride,sizeof(uint64_t),bytes)||!checked_add(r.copy_bytes,bytes,total)||
     !checked_add(r.response_copy_bytes,bytes,response_total)){
    disable_response(s,{errc::overflow,r.copy_bytes,"native context response copy counter overflows"});return false;}
  for(uint64_t i=0;i<response_stride;++i)output[size_t(i)]=input[size_t(i)];
  memory.note_copy(bytes);r.copy_bytes=total;r.response_copy_bytes=response_total;return true;
}
bool outcome_store::equal_response(state& s,const uint64_t* a,uint64_t ai,const uint64_t* b,uint64_t bi,bool& equal) noexcept {
  equal=false;if(!take_response(s))return false;if(ai!=bi)return true;
  for(uint64_t i=0;i<response_stride;++i){if(!take_response(s))return false;if(a[size_t(i)]!=b[size_t(i)])return true;}
  equal=true;return true;
}
bool outcome_store::novel_response(state& s,const uint64_t* candidate,uint64_t inside,uint64_t skip,bool& novel) noexcept {
  novel=false;bool same{};
  if(!equal_response(s,candidate,inside,primary_response.data(),primary_inside,same))return false;if(same)return true;
  for(uint64_t i=0;i<s.limits.outcomes.max_count;++i)if(i!=skip&&records[i].active){
    if(!equal_response(s,candidate,inside,responses.data()+i*response_stride,records[i].response_inside,same))return false;
    if(same)return true;
  }
  novel=true;return true;
}
void outcome_store::remember_primary(state& s,uint64_t score,bool trial) noexcept {
  if(!active||!response_active)return;
  if(!make_response(s,s.root,score,trial)||!copy_response(s,primary_response.data(),response.data()))return;
  primary_inside=response_inside;primary_response_ready=true;
}
bool outcome_store::compare_rows(state& s,const uint64_t* a,const uint64_t* b,int& compared) noexcept {
  compared=0;for(uint64_t w=0;w<leaf_words;++w){if(!take(s))return false;
    if(a[w]!=b[w]){compared=a[w]<b[w]?-1:1;break;}}
  return true;
}
bool outcome_store::describe(state& s,const local_node* nodes,uint64_t root) noexcept {
  if(!take(s,slots+clade_stride))return false;
  for(auto& n:minimum)n=none;for(auto& value:bits)value=0;
  order.clear();stack.clear();key.clear();clade_ids.clear();error problem{};
  const auto invalid=[&](uint64_t at) noexcept {refuse(s,{errc::invalid_graph,at,"native context outcome topology is invalid"});return false;};
  if(root>=slots||!nodes[size_t(root)].active||nodes[size_t(root)].parent!=none)return invalid(root);
  minimum[size_t(root)]=0;if(!order.push(root,problem)){refuse(s,problem);return false;}
  for(size_t at=0;at<order.size();++at){
    if(!take(s))return false;const auto id=order[at];const auto& node=nodes[size_t(id)];uint64_t count{};
    for(auto child=node.first;child!=none;child=nodes[size_t(child)].next){
      if(!take(s))return false;
      if(child>=slots||++count>node.children||!nodes[size_t(child)].active||nodes[size_t(child)].parent!=id||minimum[size_t(child)]!=none)return invalid(child);
      minimum[size_t(child)]=0;if(!order.push(child,problem)){refuse(s,problem);return false;}
    }
    if(count!=node.children)return invalid(id);
  }
  for(size_t at=order.size();at-- >0;){
    if(!take(s))return false;const auto id=order[at];const auto& node=nodes[size_t(id)];auto* row=bits.data()+id*leaf_words;
    if(!node.children){
      if(node.witness_leaf>=s.ordinals().size()||s.ordinals()[size_t(node.witness_leaf)]==none)return invalid(id);
      const auto ordinal=s.ordinals()[size_t(node.witness_leaf)];minimum[size_t(id)]=node.witness_leaf;row[ordinal/64]|=uint64_t{1}<<(ordinal%64);
    }else{
      minimum[size_t(id)]=none;
      for(auto child=node.first;child!=none;child=nodes[size_t(child)].next){
        if(minimum[size_t(child)]<minimum[size_t(id)])minimum[size_t(id)]=minimum[size_t(child)];
        if(!take(s,leaf_words))return false;for(uint64_t w=0;w<leaf_words;++w)row[w]|=bits[size_t(child*leaf_words+w)];
      }
      if(id!=root&&!clade_ids.push(id,problem)){refuse(s,problem);return false;}
    }
  }
  // Disjoint child leaf sets have distinct minima. Their sorted preorder is
  // an exact unordered rooted key, independent of internal slot reuse.
  if(!stack.push(root,problem)){refuse(s,problem);return false;}
  while(!stack.empty()){
    if(!take(s))return false;const auto id=stack[stack.size()-1];stack.pop();const auto& node=nodes[size_t(id)];
    if(!key.push(node.children?0:1,problem)||!key.push(node.children?node.children:node.witness_leaf,problem)){refuse(s,problem);return false;}
    children.clear();for(auto child=node.first;child!=none;child=nodes[size_t(child)].next){
      if(!take(s))return false;
      if(!children.push(child,problem)){if(active)refuse(s,problem);return false;}
    }
    for(size_t i=1;i<children.size();++i){auto j=i;while(j){if(!take(s))return false;if(minimum[size_t(children[j-1])]<minimum[size_t(children[j])])break;
      const auto saved=children[j];children[j]=children[j-1];children[j-1]=saved;--j;}}
    for(size_t j=children.size();j-- >0;)if(!stack.push(children[j],problem)){refuse(s,problem);return false;}
  }
  // Sorted descendant-leaf bitsets form a rooted-clade MULTISET: unary copies
  // stay visible. This ranks diversity, while the exact key decides identity.
  for(size_t i=1;i<clade_ids.size();++i){auto j=i;while(j){int compared{};
    if(!compare_rows(s,bits.data()+clade_ids[j-1]*leaf_words,bits.data()+clade_ids[j]*leaf_words,compared))return false;
    if(compared<=0)break;const auto saved=clade_ids[j];clade_ids[j]=clade_ids[j-1];clade_ids[j-1]=saved;--j;}}
  if(!take(s,clade_ids.size()*leaf_words))return false;
  for(size_t i=0;i<clade_ids.size();++i)for(uint64_t w=0;w<leaf_words;++w)signature[size_t(i*leaf_words+w)]=bits[size_t(clade_ids[i]*leaf_words+w)];
  key_count=key.size();clade_count=clade_ids.size();return true;
}
bool outcome_store::equal_key(state& s,uint64_t index,bool& equal) noexcept {
  equal=false;if(records[index].key_count!=key_count)return true;
  const auto* saved=keys.data()+index*key_stride;
  for(uint64_t i=0;i<key_count;++i){if(!take(s))return false;if(saved[i]!=key[size_t(i)])return true;}
  equal=true;return true;
}
bool outcome_store::distance(state& s,const uint64_t* a,uint64_t ac,const uint64_t* b,uint64_t bc,uint64_t& result) noexcept {
  result=0;uint64_t i{},j{};
  while(i<ac&&j<bc){int compared{};if(!compare_rows(s,a+i*leaf_words,b+j*leaf_words,compared))return false;
    if(!compared){++i;++j;}else{++result;if(compared<0)++i;else ++j;}}
  if(!take(s,ac-i+bc-j))return false;result+=ac-i+bc-j;return true;
}
void outcome_store::observe(state& s,native_context_event_kind origin,uint64_t start,uint64_t step) noexcept {
  if(!active||origin==native_context_event_kind::start)return;
  const auto& run=s.report.starts[start];
  native_context_outcome candidate{.start=start,.step=step,.generator_seed=run.seed,.score=s.current_score,
    .origin=origin,.stop=run.stop,.completed=run.completed,.complete_neighborhood=run.complete_neighborhood,.sampled_no_gain=run.sampled_no_gain};
  consider(s,s.nodes.data(),s.root,candidate,origin==native_context_event_kind::finished?native_context_local_origin::finished:native_context_local_origin::accepted);
}
void outcome_store::capture(state& s,uint64_t score) noexcept {
  auto& capture=s.local_report->capture;if(!capture.enabled)return;++capture.examined;
  if(score!=s.current_score)return;++capture.neutral;
  if(score>s.best_score&&score-s.best_score>s.local_policy.capture.max_regret){++capture.regret_rejected;return;}
  if(capture_closed)return;
  if(!active){capture.refused=capture_closed=true;capture.problem=s.report.outcomes.retention_error;return;}
  if(capture.attempted>=s.local_policy.capture.max_candidates){
    capture.count_limited=capture.refused=capture_closed=true;
    capture.problem={errc::resource_limit,capture.attempted,"native context neutral capture count exhausted"};return;
  }
  ++capture.attempted;const auto before=s.report.outcomes.admitted;capturing=true;
  const auto& run=s.report.starts[s.active_start];
  // Proposal provenance uses local_origin; no eager acceptance event is claimed.
  native_context_outcome candidate{.start=s.active_start,.step=s.active_step,.generator_seed=run.seed,.score=score};
  consider(s,s.nodes.data(),s.root,candidate,native_context_local_origin::neutral_proposal,true);
  capturing=false;capture.admitted+=s.report.outcomes.admitted-before;
  if(!active){capture.refused=capture_closed=true;capture.problem=s.report.outcomes.retention_error;}
}
void outcome_store::consider(state& s,const local_node* nodes,uint64_t root,native_context_outcome candidate,native_context_local_origin local_origin,bool trial) noexcept {
  if(!active)return;auto& r=s.report.outcomes;retention_clock elapsed{r,memory};++r.candidates;
  if(candidate.score>s.best_score&&candidate.score-s.best_score>s.limits.outcomes.max_regret){++r.regret_rejected;return;}
  if(!describe(s,nodes,root))return;
  uint64_t destination=none;
  for(uint64_t i=0;i<s.limits.outcomes.max_count;++i){
    if(!records[i].active){if(destination==none)destination=i;continue;}bool equal{};if(!equal_key(s,i,equal))return;
    if(equal){
      if(records[i].provenance.score!=candidate.score){refuse(s,{errc::invalid_graph,candidate.start,"native context identical retained topology changed score"});return;}
      ++r.duplicates;if(local_origin==native_context_local_origin::finished){records[i].provenance=candidate;records[i].local_origin=local_origin;}return;
    }
  }
  const bool use_response=response_active&&primary_response_ready;bool response_new{};
  if(use_response){
    if(!make_response(s,root,candidate.score,trial))return;++r.response_candidates;
    if(!novel_response(s,response.data(),response_inside,none,response_new))return;
    if(response_new)++r.response_distinct;else ++r.response_redundant;
  }
  if(destination==none){
    uint64_t candidate_nearest=none,victim=none,victim_nearest=none;int victim_gain=-2;
    for(uint64_t i=0;i<s.limits.outcomes.max_count;++i){uint64_t apart{};
      if(!distance(s,signature.data(),clade_count,clades.data()+i*clade_stride,records[i].clade_count,apart))return;
      if(apart<candidate_nearest)candidate_nearest=apart;uint64_t nearest=none;
      for(uint64_t j=0;j<s.limits.outcomes.max_count;++j)if(i!=j){
        if(!distance(s,clades.data()+i*clade_stride,records[i].clade_count,clades.data()+j*clade_stride,records[j].clade_count,apart))return;
        if(apart<nearest)nearest=apart;
      }
      int gain{};
      if(use_response){bool unique{},same{};
        if(!novel_response(s,responses.data()+i*response_stride,records[i].response_inside,i,unique)||
           !equal_response(s,response.data(),response_inside,responses.data()+i*response_stride,records[i].response_inside,same))return;
        gain=int(response_new)-int(unique&&!same);
      }
      if(victim==none||gain>victim_gain||(gain==victim_gain&&(nearest<victim_nearest||
         (nearest==victim_nearest&&preferred(records[victim].provenance,records[i].provenance))))){victim=i;victim_nearest=nearest;victim_gain=gain;}
    }
    if(victim_gain<0||(victim_gain==0&&(candidate_nearest<victim_nearest||
       (candidate_nearest==victim_nearest&&!preferred(candidate,records[victim].provenance))))){++r.capacity_rejected;return;}
    destination=victim;
  }
  const auto copied=slots*sizeof(local_node)+(key_count+clade_count*leaf_words)*sizeof(uint64_t);
  if(!take(s,slots+key_count+clade_count*leaf_words))return;
  uint64_t copied_total{};
  uint64_t response_bytes{};
  if(!checked_add(r.copy_bytes,copied,copied_total)||
     (use_response&&(!checked_mul(response_stride,sizeof(uint64_t),response_bytes)||!checked_add(copied_total,response_bytes,copied_total)))){
    refuse(s,{errc::overflow,r.copy_bytes,"native context outcome copy counter overflows"});return;}
  if(use_response&&!copy_response(s,responses.data()+destination*response_stride,response.data()))return;
  for(uint64_t i=0;i<slots;++i)topologies[size_t(destination*slots+i)]=nodes[size_t(i)];
  for(uint64_t i=0;i<key_count;++i)keys[size_t(destination*key_stride+i)]=key[size_t(i)];
  for(uint64_t i=0;i<clade_count*leaf_words;++i)clades[size_t(destination*clade_stride+i)]=signature[size_t(i)];
  memory.note_copy(copied);r.copy_bytes=copied_total;
  if(records[destination].active)++r.retired;else ++count;
  records[destination]={candidate,root,key_count,clade_count,true,local_origin,use_response?response_inside:0};++r.admitted;
}
void outcome_store::finish(state& s) noexcept {
  auto& r=s.report.outcomes;r.retained=1;
  if(!active)return;retention_clock elapsed{r,memory};
  if(!describe(s,s.best_nodes.data(),s.best_root))return;
  uint64_t nearest[native_context_max_outcomes]{};bool chosen[native_context_max_outcomes]{};
  for(uint64_t i=0;i<s.limits.outcomes.max_count;++i)if(records[i].active){
    auto& row=records[i];bool same{};if(!equal_key(s,i,same))return;
    if(same&&row.provenance.score!=s.best_score){refuse(s,{errc::invalid_graph,i,"native context primary retained topology changed score"});return;}
    const bool capture_regret=s.local_report&&row.local_origin==native_context_local_origin::neutral_proposal&&
      row.provenance.score>s.best_score&&row.provenance.score-s.best_score>s.local_policy.capture.max_regret;
    const bool regret=capture_regret||(row.provenance.score>s.best_score&&row.provenance.score-s.best_score>s.limits.outcomes.max_regret);
    if(capture_regret)++s.local_report->capture.regret_rejected;
    if(same||regret){if(same)++r.duplicates;else ++r.regret_rejected;row.active=false;--count;++r.retired;continue;}
    if(!distance(s,signature.data(),clade_count,clades.data()+i*clade_stride,row.clade_count,nearest[i]))return;
  }
  while(selected_count+1<s.limits.outcomes.max_count){
    uint64_t next=none;bool next_response_new{},retry{};
    do {
    next=none;next_response_new=false;retry=false;
    for(uint64_t i=0;i<s.limits.outcomes.max_count;++i)if(records[i].active&&!chosen[i]){
      bool response_new{};
      if(response_active&&primary_response_ready){bool same{};
        if(!equal_response(s,responses.data()+i*response_stride,records[i].response_inside,primary_response.data(),primary_inside,same)){retry=true;break;}
        response_new=!same;
        for(uint64_t j=0;response_new&&j<s.limits.outcomes.max_count;++j)if(chosen[j]){
          if(!equal_response(s,responses.data()+i*response_stride,records[i].response_inside,responses.data()+j*response_stride,records[j].response_inside,same)){retry=true;break;}
          if(same)response_new=false;
        }
        if(retry)break;
      }
      if(next==none||response_new>next_response_new||(response_new==next_response_new&&
         (nearest[i]>nearest[next]||(nearest[i]==nearest[next]&&preferred(records[i].provenance,records[next].provenance))))){next=i;next_response_new=response_new;}
    }
    } while(retry);
    if(next==none)break;chosen[next]=true;records[next].provenance.separation=nearest[next];selected[selected_count++]=next;
    if(next_response_new)++r.response_selected_distinct;
    for(uint64_t i=0;i<s.limits.outcomes.max_count;++i)if(records[i].active&&!chosen[i]){uint64_t apart{};
      if(!distance(s,clades.data()+i*clade_stride,records[i].clade_count,clades.data()+next*clade_stride,records[next].clade_count,apart))return;
      if(apart<nearest[i])nearest[i]=apart;
    }
  }
  r.retained=1+selected_count;
}
void outcome_store::publish(state& s,const load_options& options) noexcept {
  auto& r=s.report.outcomes;
  if(!r.enabled)return;
  for(uint64_t j=0;j<selected_count;++j){
    const auto index=selected[j];auto provenance=records[index].provenance;publication_result publication{};error problem{};
    graph output;
    const auto remaining=s.limits.outcomes.max_publication_work-r.publication_work;
    if(!remaining){r.publication_error={errc::resource_limit,r.publication_work,"native context extra publication work exhausted"};break;}
    const bool published=s.publish_local(topologies.data()+index*slots,size_t(slots),records[index].root,provenance.score,
      output,options,remaining,publication,problem);
    r.publication_work+=publication.work;r.publication_ns+=publication.ns;
    if(!published){r.publication_error=problem;break;}
    ++r.published;
    if(!checked_add(r.copy_bytes,publication.copy_bytes,r.copy_bytes)){
      r.publication_error={errc::overflow,r.copy_bytes,"native context extra publication copy counter overflows"};break;
    }
    provenance.index=j+1;provenance.ua_score=publication.ua_score;provenance.publication_work=publication.work;
    provenance.publication_ns=publication.ns;provenance.copy_bytes=publication.copy_bytes;
    provenance.assignment=publication.assignment;provenance.verification=publication.verification;
    ++r.sink_calls;
    const auto before=clock_ns();const bool received=s.limits.outcome_sink(s.limits.outcome_context,output,provenance,problem);r.sink_ns+=clock_ns()-before;
    if(!received){
      r.sink_error=problem.code==errc::none?error{errc::io,provenance.index,"native context outcome sink refused"}:problem;break;
    }
  }
  retention_clock elapsed{r,memory};release(s);
}
}
