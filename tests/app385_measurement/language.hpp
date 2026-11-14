#pragma once
// Source-OFF Original measurement code.  This is an inspect-only local-language
// observer and independent four-state Sankoff calculation, not score authority
// for the owner and not an RS W/J debit.  No native numeric row is consulted.
#include <ogi_phylo/rs_local_contributors.hpp>
#include <stdio.h>
#include <string.h>

namespace app385_measure_language {
using namespace ogi_phylo;
inline constexpr uint64_t no_id=__UINT64_MAX__;

struct limits {
 uint64_t max_words{},max_classes{},work{},memory_bytes{};
};
struct report {
 bool complete{},incomplete{},unsupported_child_references{};
 bool row_signatures_available[2]{};
 // copy_bytes counts the observer's explicit memcpy of name/reference bytes;
 // it is not a relabeling of all stores, kernel reads, or provider payload.
 uint64_t work{},memory_bytes{},arena_capacity{},copy_bytes{};
 uint64_t leaves{},sites{},classes{};
 uint64_t plan_ordinal[2]{no_id,no_id},local_words[2]{},observed_words[2]{};
 uint64_t topologies[2]{},row_signatures[2]{};
};
struct comparison {
 uint64_t max_work{},work{};
 bool complete{},compatible{},preserved{};
 uint64_t old_topologies[2]{},matched_topologies[2]{},missing_topologies[2]{};
};
struct bytes {uint8_t* data{};uint64_t size{};};
struct deviation {uint64_t rank{},mask{};};
struct class_record {
 uint64_t representative_site{},weight{},reference{},deviation_count{};
 deviation* deviations{};
};
struct topology_record {
 uint64_t* key{};uint64_t key_words{};
 uint64_t* rows{}; // class-major raw conditional costs, A,C,G,T; no normalization
};
struct port_bank {
 uint64_t* members{};uint64_t member_count{},word_count{},count{};
 topology_record* topology{};
};
struct snapshot {
 memory_budget* provider{};
 void* allocation{};
 uint8_t* arena{};uint64_t capacity{},used{};
 limits ceiling{};report measured{};
 bytes reference_identity{};bytes* names{};
 class_record* classes{};
 port_bank ports[2]{};
 explicit snapshot(memory_budget& memory) noexcept:provider{&memory}{}
 snapshot(const snapshot&)=delete;snapshot& operator=(const snapshot&)=delete;
 ~snapshot(){reset();}
 void reset() noexcept {
  if(allocation)provider->deallocate(allocation);
  allocation=nullptr;arena=nullptr;capacity=used=0;ceiling={};measured={};
  reference_identity={};names=nullptr;classes=nullptr;ports[0]={};ports[1]={};
 }
};
// Full per-site mapping remains the transport verifier's responsibility.
// This bounded receipt pins exact named-rank class vectors, representative
// sites, weights and reference states; it does not replace that verifier.

namespace detail {
struct meter {
 uint64_t limit{};uint64_t* work{};error* problem{};
 bool tick(uint64_t amount=1) noexcept {
  if(*work>limit||amount>limit-*work)
   return fail(*problem,errc::resource_limit,*work,"explicit language observation WORK exhausted");
  *work+=amount;return true;
 }
};
struct finish {
 snapshot& value;report& output;
 ~finish(){value.measured.incomplete=!value.measured.complete;output=value.measured;}
};
inline bool reject(error& e,const char* message) noexcept {
 return fail(e,errc::unsupported,0,message);
}
inline bool malformed(error& e,const char* message) noexcept {
 return fail(e,errc::malformed,0,message);
}
template<class T> T* take(snapshot& s,uint64_t count,meter& paid) noexcept {
 uint64_t bytes_count{},aligned{};
 if(!checked_mul(count,sizeof(T),bytes_count)||bytes_count>__SIZE_MAX__||
    !checked_add(s.used,alignof(T)-1,aligned))
  return fail(*paid.problem,errc::overflow,count,"language arena extent overflow"),nullptr;
 aligned&=~uint64_t(alignof(T)-1);
 if(aligned>s.capacity||bytes_count>s.capacity-aligned)
  return fail(*paid.problem,errc::resource_limit,s.used,"explicit language observation memory exhausted"),nullptr;
 if(!paid.tick(count))return nullptr;
 T* result=reinterpret_cast<T*>(s.arena+aligned);
 if(bytes_count)::memset(result,0,size_t(bytes_count));
 s.used=aligned+bytes_count;return result;
}
inline bool begin(snapshot& s,limits cap,error& e) noexcept {
 s.reset();s.ceiling=cap;
 if(!cap.max_words||!cap.max_classes||!cap.work||cap.memory_bytes<256)
  return reject(e,"positive words/classes/WORK and memory>=256 are required");
 const uint64_t available=s.provider->limit()-s.provider->current();
 const uint64_t bound=cap.memory_bytes<available?cap.memory_bytes:available;
 // Reserve 64 bytes for the current public provider's allocation header and
 // alignment. The actual owned delta is measured and checked, not guessed.
 if(bound<=64)return fail(e,errc::resource_limit,0,"language provider has no bounded arena allowance");
 const uint64_t payload=bound-64;
 if(payload>__SIZE_MAX__)return fail(e,errc::overflow,payload,"language arena exceeds host size");
 const auto before=s.provider->current();
 s.allocation=s.provider->allocate(size_t(payload),e);
 if(!s.allocation)return false;
 const uint64_t charge=s.provider->current()-before;
 if(charge>cap.memory_bytes){s.provider->deallocate(s.allocation);s.allocation=nullptr;
  return fail(e,errc::resource_limit,charge,"language allocation header exceeds explicit memory bound");}
 s.arena=static_cast<uint8_t*>(s.allocation);s.capacity=payload;
 s.measured.memory_bytes=charge;s.measured.arena_capacity=payload;return true;
}
inline bool copy(snapshot& s,bytes& out,const uint8_t* source,uint64_t count,meter& paid) noexcept {
 if(count&&!source)return malformed(*paid.problem,"missing observation bytes");
 out.size=count;if(!count)return true;
 out.data=take<uint8_t>(s,count,paid);if(!out.data||!paid.tick(count))return false;
 ::memcpy(out.data,source,size_t(count));s.measured.copy_bytes+=count;
 s.provider->note_copy(count);return true;
}
inline bool equal_bytes(const bytes& a,const bytes& b,meter& paid,bool& equal) noexcept {
 equal=false;if(!paid.tick())return false;if(a.size!=b.size)return true;
 if(!paid.tick(a.size))return false;equal=!a.size||!::memcmp(a.data,b.data,size_t(a.size));return true;
}
inline bool compare_words(const uint64_t* a,uint64_t an,const uint64_t* b,uint64_t bn,
                          meter& paid,int& result) noexcept {
 const uint64_t n=an<bn?an:bn;
 for(uint64_t i=0;i<n;++i){if(!paid.tick())return false;if(a[i]!=b[i]){result=a[i]<b[i]?-1:1;return true;}}
 result=an<bn?-1:an>bn?1:0;return true;
}
inline bool same_classes(const class_record& a,const class_record& b,meter& paid,bool& same) noexcept {
 same=false;if(!paid.tick())return false;
 if(a.representative_site!=b.representative_site||a.weight!=b.weight||
    a.reference!=b.reference||a.deviation_count!=b.deviation_count)return true;
 for(uint64_t n=0;n<a.deviation_count;++n){if(!paid.tick())return false;
  if(a.deviations[n].rank!=b.deviations[n].rank||a.deviations[n].mask!=b.deviations[n].mask)return true;}
 same=true;return true;
}
inline bool observations(const rs_fold& carrier,snapshot& out,meter& paid) noexcept {
 const auto& source=carrier.observations();out.measured.leaves=source.leaf_count();
 out.measured.sites=source.site_count();out.measured.classes=source.class_count();
 if(!source.usable()||!out.measured.leaves||!out.measured.classes)
  return reject(*paid.problem,"nonempty global observation classes are required");
 if(out.measured.classes>out.ceiling.max_classes)
  return fail(*paid.problem,errc::resource_limit,out.measured.classes,"global classes exceed explicit max_classes");
 out.names=take<bytes>(out,out.measured.leaves,paid);
 out.classes=take<class_record>(out,out.measured.classes,paid);
 if(!out.names||!out.classes)return false;
 const auto identity=source.reference_identity();
 if(!copy(out,out.reference_identity,identity.data,identity.size,paid))return false;
 for(uint64_t rank=0;rank<out.measured.leaves;++rank){
  if(!paid.tick())return false;const auto name=source.name(rank);
  if(!name.size)return reject(*paid.problem,"empty full logical name is unsupported");
  // Preserve the public original rank-to-full-name binding verbatim.
  // Native owner/input qualification owns name uniqueness; this observer does
  // not infer ranks from name order or rename/reorder observations.
  if(!copy(out,out.names[rank],name.data,name.size,paid))return false;
 }
 uint64_t weight_sum{};
 for(uint64_t native=0;native<out.measured.classes;++native){
  if(!paid.tick())return false;const auto* info=source.class_info(native);
  if(!info||!info->weight||info->reference>=4||!info->representative_site||
     info->representative_site>out.measured.sites)
   return malformed(*paid.problem,"invalid public weighted-class binding");
  auto& row=out.classes[native];
  row.representative_site=info->representative_site;row.weight=info->weight;row.reference=info->reference;
  if(!checked_add(weight_sum,row.weight,weight_sum))
   return fail(*paid.problem,errc::overflow,native,"global class weights overflow");
  for(uint64_t rank=0;rank<out.measured.leaves;++rank){
   uint8_t mask{};if(!paid.tick()||!carrier.mask(rank,row.representative_site,mask,*paid.problem))return false;
   if(!mask||mask>15)return malformed(*paid.problem,"invalid original per-class leaf mask");
   if(mask!=uint8_t(1u<<row.reference)){
    auto* value=take<deviation>(out,1,paid);if(!value)return false;
    if(!row.deviation_count)row.deviations=value;
    value->rank=rank;value->mask=mask;++row.deviation_count;
   }
  }
 }
 if(weight_sum!=out.measured.sites)return malformed(*paid.problem,"global class weights do not cover all sites");
 // Canonical class order is original representative site, never opaque ID.
 for(uint64_t n=1;n<out.measured.classes;++n){auto held=out.classes[n];uint64_t at=n;
  while(at){if(!paid.tick())return false;if(out.classes[at-1].representative_site<held.representative_site)break;
   if(out.classes[at-1].representative_site==held.representative_site)
    return malformed(*paid.problem,"duplicate global representative site");
   out.classes[at]=out.classes[at-1];--at;}out.classes[at]=held;}
 return true;
}

struct tree_node {uint64_t kind{},rank{},left{},right{};};
struct scratch {
 uint64_t capacity{};tree_node* nodes{};uint64_t* references{};uint8_t* marks{};
 uint64_t* minima{};uint64_t* order{};uint64_t* stack{};uint8_t* leaf_seen{};
 uint64_t* costs{};
};
inline bool prepare_scratch(snapshot& s,uint64_t members,scratch& out,meter& paid) noexcept {
 uint64_t twice{},stack_count{},cost_count{};
 if(!members||!checked_mul(members,2,twice)||!checked_mul(twice-1,2,stack_count)||
    !checked_mul(twice-1,4,cost_count))
  return fail(*paid.problem,errc::overflow,members,"local topology extent overflow");
 out.capacity=twice-1;
 out.nodes=take<tree_node>(s,out.capacity,paid);out.references=take<uint64_t>(s,out.capacity,paid);
 out.marks=take<uint8_t>(s,out.capacity,paid);out.minima=take<uint64_t>(s,out.capacity,paid);
 out.order=take<uint64_t>(s,out.capacity,paid);out.stack=take<uint64_t>(s,stack_count,paid);
 out.leaf_seen=take<uint8_t>(s,members,paid);out.costs=take<uint64_t>(s,cost_count,paid);
 return out.nodes&&out.references&&out.marks&&out.minima&&out.order&&out.stack&&out.leaf_seen&&out.costs;
}
inline bool member_index(const port_bank& p,uint64_t rank,uint64_t& index,meter& paid) noexcept {
 uint64_t lo{},hi=p.member_count;
 while(lo<hi){if(!paid.tick())return false;const auto mid=lo+(hi-lo)/2;
  if(p.members[mid]<rank)lo=mid+1;else hi=mid;}
 index=lo;return true;
}
inline bool tree_order(scratch& q,uint64_t count,const port_bank& port,uint64_t leaves,
                       uint64_t& root,meter& paid) noexcept {
 if(!count||count>q.capacity)return malformed(*paid.problem,"local tree exceeds prepared geometry");
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;q.references[n]=0;q.marks[n]=0;}
 for(uint64_t n=0;n<port.member_count;++n){if(!paid.tick())return false;q.leaf_seen[n]=0;}
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;const auto& v=q.nodes[n];
  if(v.kind==0){if(v.rank>=leaves)return malformed(*paid.problem,"local leaf rank outside observations");}
  else if(v.kind==1){if(v.left>=count||v.right>=count||v.left==v.right||
       ++q.references[v.left]!=1||++q.references[v.right]!=1)
    return malformed(*paid.problem,"local annotation has invalid/shared children");}
  else return reject(*paid.problem,"unsupported local annotation kind");
 }
 uint64_t roots{};root=no_id;
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;if(!q.references[n]){root=n;++roots;}}
 if(roots!=1)return malformed(*paid.problem,"local annotation does not have one root");
 uint64_t pending{},visited{},leaf_count{};q.stack[pending++]=root*2;
 while(pending){if(!paid.tick())return false;const auto frame=q.stack[--pending],n=frame/2;const auto& v=q.nodes[n];
  if(!(frame&1)){
   if(q.marks[n])return malformed(*paid.problem,"local annotation cycle or repeated child");
   q.marks[n]=1;q.stack[pending++]=n*2+1;
   if(v.kind){if(pending+2>2*q.capacity)return malformed(*paid.problem,"local DFS exceeds geometry");
    q.stack[pending++]=v.right*2;q.stack[pending++]=v.left*2;}
  }else{
   q.marks[n]=2;q.order[visited++]=n;
   if(!v.kind){uint64_t at{};if(!member_index(port,v.rank,at,paid))return false;
    if(at==port.member_count||port.members[at]!=v.rank||q.leaf_seen[at])
     return malformed(*paid.problem,"local word is not an exact complete port clade");
    q.leaf_seen[at]=1;++leaf_count;q.minima[n]=v.rank;
   }else q.minima[n]=q.minima[v.left]<q.minima[v.right]?q.minima[v.left]:q.minima[v.right];
  }
 }
 if(visited!=count||leaf_count!=port.member_count)
  return malformed(*paid.problem,"local word has unreachable or missing members");
 return true;
}
inline bool load_context(const rs_conditional_chart_builder& chart,uint64_t port,uint64_t partition,
                          unsigned side,uint64_t context,uint64_t expected_leaves,
                          scratch& q,uint64_t base,uint64_t& count,uint64_t& root,
                          snapshot& out,meter& paid) noexcept {
 rs_conditional_context_metrics m{};if(!paid.tick()||
    !chart.inspect_context(port,partition,side,context,m,*paid.problem))return false;
 if(m.child_references){out.measured.unsupported_child_references=true;
  return reject(*paid.problem,"selected-reference child profiles are unsupported by this observer");}
 uint64_t twice{};
 if(!expected_leaves||!checked_mul(expected_leaves,2,twice)||m.nodes!=twice-1||
    !m.active_words_available||m.active_words!=1||m.nodes>q.capacity-base)
  return reject(*paid.problem,"context is not one bounded fixed binary local tree");
 count=m.nodes;
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;q.references[base+n]=0;
  rs_conditional_annotation a{};if(!chart.inspect_context_node(port,partition,side,context,n,a,*paid.problem))return false;
  auto& own=q.nodes[base+n];
  if(a.kind==rs_conditional_annotation_kind::logical_leaf)own={0,a.value,0,0};
  else if(a.kind==rs_conditional_annotation_kind::binary){
   if(a.left>=count||a.right>=count||a.left==a.right)
    return malformed(*paid.problem,"context child index outside local tree");
   own={1,0,base+a.left,base+a.right};
  }else {out.measured.unsupported_child_references=true;
   return reject(*paid.problem,"selected-reference annotations are unsupported by this observer");}
 }
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;const auto& v=q.nodes[base+n];
  if(v.kind&&(++q.references[v.left]!=1||++q.references[v.right]!=1))
   return malformed(*paid.problem,"context annotation has shared children");}
 uint64_t roots{};root=no_id;
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;if(!q.references[base+n]){root=base+n;++roots;}}
 return roots==1||malformed(*paid.problem,"context annotation has no unique root");
}
inline bool emit_key(scratch& q,uint64_t count,uint64_t root,uint64_t* words,meter& paid) noexcept {
 uint64_t pending{},at{};q.stack[pending++]=root;
 while(pending){if(!paid.tick(2))return false;const auto n=q.stack[--pending];const auto& v=q.nodes[n];
  words[at++]=v.kind;words[at++]=v.kind?0:v.rank;
  if(v.kind){const bool swap=q.minima[v.right]<q.minima[v.left];
   q.stack[pending++]=swap?v.left:v.right;q.stack[pending++]=swap?v.right:v.left;}
 }
 return at==2*count||malformed(*paid.problem,"canonical local key extent mismatch");
}
inline bool original_mask(const class_record& c,uint64_t rank,uint64_t& mask,meter& paid) noexcept {
 uint64_t lo{},hi=c.deviation_count;
 while(lo<hi){if(!paid.tick())return false;const auto mid=lo+(hi-lo)/2;
  if(c.deviations[mid].rank<rank)lo=mid+1;else hi=mid;}
 mask=lo<c.deviation_count&&c.deviations[lo].rank==rank?c.deviations[lo].mask:uint64_t{1}<<c.reference;
 return true;
}
inline uint64_t plus(uint64_t a,uint64_t b) noexcept {
 return a==no_id||b==no_id||b>no_id-a?no_id:a+b;
}
inline bool sankoff(scratch& q,uint64_t count,uint64_t root,const class_record& pattern,
                    uint64_t (&answer)[4],meter& paid) noexcept {
 for(uint64_t at=0;at<count;++at){const auto n=q.order[at];const auto& v=q.nodes[n];auto* own=q.costs+4*n;
  if(!v.kind){uint64_t mask{};if(!original_mask(pattern,v.rank,mask,paid)||!paid.tick(4))return false;
   for(unsigned state=0;state<4;++state)own[state]=(mask&(uint64_t{1}<<state))?0:no_id;
  }else for(unsigned state=0;state<4;++state){
   uint64_t a=no_id,b=no_id;
   for(unsigned child=0;child<4;++child){if(!paid.tick(2))return false;
    const auto left=plus(q.costs[4*v.left+child],state!=child);
    const auto right=plus(q.costs[4*v.right+child],state!=child);
    if(left<a)a=left;if(right<b)b=right;}
   if(!paid.tick())return false;own[state]=plus(a,b);
  }
 }
 if(!paid.tick(4))return false;for(unsigned state=0;state<4;++state)answer[state]=q.costs[4*root+state];
 return true;
}
inline bool same_rows(const uint64_t* a,const uint64_t* b,uint64_t classes,
                      meter& paid,bool& same) noexcept {
 same=true;for(uint64_t c=0;c<classes;++c)for(unsigned state=0;state<4;++state){
  if(!paid.tick())return false;if(a[4*c+state]!=b[4*c+state]){same=false;return true;}}
 return true;
}
inline bool counts_and_sort(snapshot& out,meter& paid) noexcept {
 for(unsigned bank=0;bank<2;++bank){auto& p=out.ports[bank];uint64_t signatures{};
  for(uint64_t n=0;n<p.count;++n){bool seen=false;
   for(uint64_t old=0;old<n&&!seen;++old){bool same{};if(!same_rows(p.topology[n].rows,p.topology[old].rows,out.measured.classes,paid,same))return false;seen=same;}
   if(!seen)++signatures;}
  for(uint64_t n=1;n<p.count;++n){auto held=p.topology[n];uint64_t at=n;
   while(at){int order{};if(!compare_words(p.topology[at-1].key,p.topology[at-1].key_words,held.key,held.key_words,paid,order))return false;
    if(order<0)break;if(!order)return malformed(*paid.problem,"duplicate canonical topology in stored bank");
    p.topology[at]=p.topology[at-1];--at;}p.topology[at]=held;}
  out.measured.topologies[bank]=p.count;out.measured.row_signatures[bank]=signatures;
  out.measured.row_signatures_available[bank]=true;
 }
 return true;
}
inline bool inspect_port(const rs_conditional_chart_builder& chart,uint64_t ordinal,port_bank& port,
                          snapshot& out,meter& paid) noexcept {
 rs_conditional_port_metrics m{};if(!paid.tick()||!chart.inspect_port(ordinal,m,*paid.problem))return false;
 if(m.role!=rs_conditional_port_role::mandatory||m.parent!=no_id||!m.leaves||
    m.leaves>=out.measured.leaves||!m.active_words_available||!m.active_words)
  return reject(*paid.problem,"two proper disjoint mandatory root PLAN ports are required");
 port.member_count=m.leaves;port.members=take<uint64_t>(out,m.leaves,paid);
 port.topology=take<topology_record>(out,out.ceiling.max_words,paid);
 if(!port.members||!port.topology)return false;
 for(uint64_t n=0;n<m.leaves;++n){if(!paid.tick()||!chart.inspect_member(ordinal,n,port.members[n],*paid.problem))return false;
  if(port.members[n]>=out.measured.leaves)
   return malformed(*paid.problem,"PLAN member is outside original logical ranks");}
 // Membership is a set. Canonicalize the copied inspector sequence ourselves.
 for(uint64_t n=1;n<m.leaves;++n){const auto held=port.members[n];uint64_t at=n;
  while(at){if(!paid.tick())return false;if(port.members[at-1]<held)break;
   if(port.members[at-1]==held)return malformed(*paid.problem,"PLAN member occurs more than once");
   port.members[at]=port.members[at-1];--at;}port.members[at]=held;}
 port.word_count=m.active_words;return true;
}
inline bool enumerate(const rs_conditional_chart_builder& chart,uint64_t ordinal,port_bank& port,
                       unsigned bank,scratch& q,snapshot& out,meter& paid) noexcept {
 rs_conditional_port_metrics pm{};if(!paid.tick()||!chart.inspect_port(ordinal,pm,*paid.problem))return false;
 uint64_t total{},observed{};
 for(uint64_t partition=0;partition<pm.partitions;++partition){
  rs_conditional_partition_metrics p{};if(!paid.tick()||!chart.inspect_partition(ordinal,partition,p,*paid.problem))return false;
  uint64_t product{},leaves{};
  if(!p.active_words_available||!p.slot_contexts[0]||!p.slot_contexts[1]||
     !checked_mul(p.slot_contexts[0],p.slot_contexts[1],product)||product!=p.active_words||
     !checked_add(p.slot_leaves[0],p.slot_leaves[1],leaves)||leaves!=port.member_count||
     !checked_add(total,product,total))
   return reject(*paid.problem,"local root partition has unavailable/overflowing fixed words");
  for(uint64_t left=0;left<p.slot_contexts[0];++left)for(uint64_t right=0;right<p.slot_contexts[1];++right){
   if(observed==out.ceiling.max_words)
    return fail(*paid.problem,errc::resource_limit,observed,"local word prefix reached explicit max_words");
   uint64_t a_count{},b_count{},a_root{},b_root{};
   if(!load_context(chart,ordinal,partition,0,left,p.slot_leaves[0],q,0,a_count,a_root,out,paid)||
      !load_context(chart,ordinal,partition,1,right,p.slot_leaves[1],q,a_count,b_count,b_root,out,paid))return false;
   const uint64_t count=a_count+b_count+1;
   if(count>q.capacity)return malformed(*paid.problem,"combined local word exceeds clade geometry");
   q.nodes[count-1]={1,0,a_root,b_root};uint64_t root{};
   if(!tree_order(q,count,port,out.measured.leaves,root,paid))return false;
   // Key scratch occupies the shared stack only after DFS is complete.
   // Persist candidate key, but rewind its arena extent when it is duplicate.
   const auto rewind=out.used;auto* key=take<uint64_t>(out,2*count,paid);if(!key||!emit_key(q,count,root,key,paid))return false;
   bool duplicate=false;
   for(uint64_t old=0;old<port.count&&!duplicate;++old){int order{};
    if(!compare_words(key,2*count,port.topology[old].key,port.topology[old].key_words,paid,order))return false;duplicate=!order;}
   if(duplicate)out.used=rewind;
   else {
    uint64_t row_cells{};if(!checked_mul(out.measured.classes,4,row_cells))
     return fail(*paid.problem,errc::overflow,0,"conditional response extent overflow");
    auto* rows=take<uint64_t>(out,row_cells,paid);if(!rows)return false;
    for(uint64_t c=0;c<out.measured.classes;++c){uint64_t response[4]{};
     if(!sankoff(q,count,root,out.classes[c],response,paid))return false;
     for(unsigned state=0;state<4;++state)rows[4*c+state]=response[state];}
    port.topology[port.count++]={key,2*count,rows};out.measured.topologies[bank]=port.count;
   }
   ++observed;out.measured.observed_words[bank]=observed;
  }
 }
 if(total!=port.word_count||observed!=port.word_count)
  return malformed(*paid.problem,"complete local enumeration differs from public active words");
 return true;
}
} // namespace detail

inline bool inspect(const rs_local_domain& owner,limits cap,snapshot& out,report& result,error& e) noexcept {
 result={};e={};detail::finish finished{out,result};
 if(!detail::begin(out,cap,e))return false;detail::meter paid{cap.work,&out.measured.work,&e};
 if(!paid.tick())return false;const auto* carrier=owner.carrier_view(e);if(!carrier||!carrier->usable())return false;
 const auto* chart=owner.language_view(e);if(!chart)return false;
 rs_conditional_chart_metrics m{};if(!paid.tick()||!chart->inspect(m,e))return false;
 if(!m.owner.ready||m.owner.ports!=2||m.mandatory_ports!=2||m.optional_ports)
  return detail::reject(e,"exactly two mandatory PLAN ports are required");
 if(!detail::observations(*carrier,out,paid))return false;
 uint64_t ordinal[2]{0,1};
 if(!detail::inspect_port(*chart,0,out.ports[0],out,paid)||
    !detail::inspect_port(*chart,1,out.ports[1],out,paid))return false;
 int order{};if(!detail::compare_words(out.ports[0].members,out.ports[0].member_count,
     out.ports[1].members,out.ports[1].member_count,paid,order))return false;
 if(order>0){const auto held=out.ports[0];out.ports[0]=out.ports[1];out.ports[1]=held;ordinal[0]=1;ordinal[1]=0;}
 uint64_t a{},b{};
 while(a<out.ports[0].member_count&&b<out.ports[1].member_count){
  if(!paid.tick())return false;const auto x=out.ports[0].members[a],y=out.ports[1].members[b];
  if(x==y)return detail::reject(e,"PLAN ports overlap");if(x<y)++a;else ++b;
 }
 uint64_t max_members{};
 for(unsigned p=0;p<2;++p){out.measured.plan_ordinal[p]=ordinal[p];out.measured.local_words[p]=out.ports[p].word_count;
  if(out.ports[p].member_count>max_members)max_members=out.ports[p].member_count;}
 detail::scratch q{};if(!detail::prepare_scratch(out,max_members,q,paid))return false;
 for(unsigned p=0;p<2;++p)if(!detail::enumerate(*chart,ordinal[p],out.ports[p],p,q,out,paid))return false;
 if(!detail::counts_and_sort(out,paid))return false;
 out.measured.complete=true;return true;
}

// A true return means comparison completed; check compatible AND preserved.
// Both inputs must be complete. Incomplete prefixes never prove preservation.
inline bool subset(const snapshot& before,const snapshot& after,comparison& result,error& e) noexcept {
 const uint64_t cap=result.max_work;result={};result.max_work=cap;e={};
 detail::meter paid{cap,&result.work,&e};
 if(!cap||!before.measured.complete||!after.measured.complete)
  return detail::reject(e,"subset needs positive comparison WORK and complete snapshots");
 for(unsigned p=0;p<2;++p)result.old_topologies[p]=before.ports[p].count;
 if(before.measured.leaves!=after.measured.leaves||before.measured.sites!=after.measured.sites||
    before.measured.classes!=after.measured.classes){result.complete=true;return true;}
 bool same{};if(!detail::equal_bytes(before.reference_identity,after.reference_identity,paid,same))return false;
 if(!same){result.complete=true;return true;}
 for(uint64_t n=0;n<before.measured.leaves;++n){
  if(!detail::equal_bytes(before.names[n],after.names[n],paid,same))return false;
  if(!same){result.complete=true;return true;}}
 for(uint64_t c=0;c<before.measured.classes;++c){
  if(!detail::same_classes(before.classes[c],after.classes[c],paid,same))return false;
  if(!same){result.complete=true;return true;}}
 result.compatible=true;result.preserved=true;
 for(unsigned p=0;p<2;++p){const auto& old=before.ports[p];result.old_topologies[p]=old.count;int matched_port=-1;
  for(unsigned q=0;q<2;++q){int order{};if(!detail::compare_words(old.members,old.member_count,after.ports[q].members,after.ports[q].member_count,paid,order))return false;
   if(!order)matched_port=int(q);}
  if(matched_port<0){result.compatible=false;result.preserved=false;result.missing_topologies[p]=old.count;continue;}
  const auto& fresh=after.ports[unsigned(matched_port)];
  for(uint64_t n=0;n<old.count;++n){bool found=false;
   for(uint64_t k=0;k<fresh.count&&!found;++k){int order{};
    if(!detail::compare_words(old.topology[n].key,old.topology[n].key_words,fresh.topology[k].key,fresh.topology[k].key_words,paid,order))return false;
    if(!order){if(!detail::same_rows(old.topology[n].rows,fresh.topology[k].rows,before.measured.classes,paid,same))return false;
     if(!same)return detail::malformed(e,"identical named topology has changed raw four-state responses");found=true;}}
   if(found)++result.matched_topologies[p];else {++result.missing_topologies[p];result.preserved=false;}
  }
 }
 result.complete=true;return true;
}

namespace detail {
inline bool put(FILE* f,uint64_t v,error& e) noexcept {
 uint8_t bytes[8]{};for(unsigned n=0;n<8;++n)bytes[n]=uint8_t(v>>(56-8*n));
 return ::fwrite(bytes,1,8,f)==8||fail(e,errc::io,0,"measurement receipt write failed");
}
inline bool get(FILE* f,uint64_t& v,meter& paid) noexcept {
 if(!paid.tick(8))return false;uint8_t bytes[8]{};
 if(::fread(bytes,1,8,f)!=8)return fail(*paid.problem,errc::io,0,"measurement receipt read failed");
 v=0;for(unsigned n=0;n<8;++n)v=(v<<8)|bytes[n];return true;
}
inline bool put_bytes(FILE* f,const bytes& value,error& e) noexcept {
 return put(f,value.size,e)&&(!value.size||::fwrite(value.data,1,size_t(value.size),f)==value.size||
        fail(e,errc::io,0,"measurement receipt byte write failed"));
}
inline bool get_bytes(FILE* f,snapshot& out,bytes& value,meter& paid) noexcept {
 if(!get(f,value.size,paid))return false;
 if(!value.size)return true;value.data=take<uint8_t>(out,value.size,paid);
 if(!value.data||!paid.tick(value.size))return false;
 return ::fread(value.data,1,size_t(value.size),f)==value.size||
        fail(*paid.problem,errc::io,0,"measurement receipt byte read failed");
}
inline bool decode_key(const topology_record& t,const port_bank& port,scratch& q,uint64_t leaves,
                        uint64_t& count,uint64_t& root,meter& paid) noexcept {
 uint64_t twice{};if(!checked_mul(port.member_count,2,twice))
  return fail(*paid.problem,errc::overflow,port.member_count,"receipt local topology extent overflow");
 count=twice-1;if(t.key_words!=2*count||count>q.capacity)
  return malformed(*paid.problem,"receipt key has wrong complete-clade extent");
 uint64_t pending{};
 for(uint64_t n=0;n<count;++n){if(!paid.tick())return false;const auto tag=t.key[2*n],rank=t.key[2*n+1];
  if(tag>1||(tag&&rank))return malformed(*paid.problem,"receipt topology token is invalid");
  q.nodes[n]={tag,rank,0,0};q.references[n]=0;
  if(n){if(!pending)return malformed(*paid.problem,"receipt topology has multiple roots");
   const auto parent=q.stack[pending-1];if(!q.references[parent])q.nodes[parent].left=n;else q.nodes[parent].right=n;
   if(++q.references[parent]==2)--pending;}
  if(tag)q.stack[pending++]=n;
 }
 if(pending)return malformed(*paid.problem,"receipt topology has missing children");
 if(!tree_order(q,count,port,leaves,root,paid))return false;
 // Verify canonical child order directly; no second key allocation is needed.
 uint64_t queued{},at{};q.stack[queued++]=root;
 while(queued){if(!paid.tick())return false;const auto id=q.stack[--queued];const auto& n=q.nodes[id];
  if(t.key[at++]!=n.kind||t.key[at++]!=(n.kind?0:n.rank))
   return malformed(*paid.problem,"receipt topology is not canonical");
  if(n.kind){const bool swap=q.minima[n.right]<q.minima[n.left];q.stack[queued++]=swap?n.left:n.right;q.stack[queued++]=swap?n.right:n.left;}
 }
 return true;
}
} // namespace detail

// Portable big-endian u64 framing. Starts at the current FILE position and
// consumes only this payload; the enclosing client owns outer framing/EOF.
// No pointer, native ID, hash or cached production row is serialized.
inline bool write_receipt(FILE* f,const snapshot& value,error& e) noexcept {
 e={};if(!f||!value.measured.complete)return detail::reject(e,"only a complete measurement snapshot can be written");
 if(!detail::put(f,0x413338354c414e47ULL,e)||!detail::put(f,1,e)||
    !detail::put(f,value.measured.leaves,e)||!detail::put(f,value.measured.sites,e)||
    !detail::put(f,value.measured.classes,e)||!detail::put_bytes(f,value.reference_identity,e))return false;
 for(uint64_t n=0;n<value.measured.leaves;++n)if(!detail::put_bytes(f,value.names[n],e))return false;
 for(uint64_t c=0;c<value.measured.classes;++c){const auto& row=value.classes[c];
  if(!detail::put(f,row.representative_site,e)||!detail::put(f,row.weight,e)||!detail::put(f,row.reference,e)||
     !detail::put(f,row.deviation_count,e))return false;
  for(uint64_t n=0;n<row.deviation_count;++n)
   if(!detail::put(f,row.deviations[n].rank,e)||!detail::put(f,row.deviations[n].mask,e))return false;}
 for(unsigned p=0;p<2;++p){const auto& bank=value.ports[p];
  if(!detail::put(f,bank.member_count,e)||!detail::put(f,bank.word_count,e)||!detail::put(f,bank.count,e))return false;
  for(uint64_t n=0;n<bank.member_count;++n)if(!detail::put(f,bank.members[n],e))return false;
  for(uint64_t n=0;n<bank.count;++n){const auto& word=bank.topology[n];
   if(!detail::put(f,word.key_words,e))return false;
   for(uint64_t k=0;k<word.key_words;++k)if(!detail::put(f,word.key[k],e))return false;
   for(uint64_t c=0;c<value.measured.classes;++c)for(unsigned state=0;state<4;++state)
    if(!detail::put(f,word.rows[4*c+state],e))return false;}}
 return true;
}

inline bool read_receipt(FILE* f,limits cap,snapshot& out,report& result,error& e) noexcept {
 result={};e={};detail::finish finished{out,result};
 if(!f){out.reset();return fail(e,errc::io,0,"missing measurement receipt stream");}
 if(!detail::begin(out,cap,e))return false;
 detail::meter paid{cap.work,&out.measured.work,&e};uint64_t magic{},version{};
 if(!detail::get(f,magic,paid)||!detail::get(f,version,paid))return false;
 if(magic!=0x413338354c414e47ULL||version!=1)
  return detail::malformed(e,"measurement receipt magic/version mismatch");
 if(!detail::get(f,out.measured.leaves,paid)||!detail::get(f,out.measured.sites,paid)||
    !detail::get(f,out.measured.classes,paid))return false;
 if(!out.measured.leaves||!out.measured.sites||!out.measured.classes)
  return detail::reject(e,"receipt needs nonempty observation dimensions");
 if(out.measured.classes>cap.max_classes)
  return fail(e,errc::resource_limit,out.measured.classes,"receipt classes exceed explicit max_classes");
 out.names=detail::take<bytes>(out,out.measured.leaves,paid);
 out.classes=detail::take<class_record>(out,out.measured.classes,paid);
 if(!out.names||!out.classes||!detail::get_bytes(f,out,out.reference_identity,paid))return false;
 for(uint64_t n=0;n<out.measured.leaves;++n){
  if(!detail::get_bytes(f,out,out.names[n],paid))return false;
  if(!out.names[n].size)return detail::malformed(e,"receipt has empty logical name");}
 uint64_t weights{};
 for(uint64_t c=0;c<out.measured.classes;++c){auto& row=out.classes[c];
  if(!detail::get(f,row.representative_site,paid)||!detail::get(f,row.weight,paid)||
     !detail::get(f,row.reference,paid)||!detail::get(f,row.deviation_count,paid))return false;
  if(!row.representative_site||row.representative_site>out.measured.sites||!row.weight||row.reference>=4||
     row.deviation_count>out.measured.leaves||(c&&row.representative_site<=out.classes[c-1].representative_site)||
     !checked_add(weights,row.weight,weights))return detail::malformed(e,"receipt class metadata is invalid");
  row.deviations=detail::take<deviation>(out,row.deviation_count,paid);
  if(row.deviation_count&&!row.deviations)return false;
  for(uint64_t n=0;n<row.deviation_count;++n){auto& d=row.deviations[n];
   if(!detail::get(f,d.rank,paid)||!detail::get(f,d.mask,paid))return false;
   if(d.rank>=out.measured.leaves||!d.mask||d.mask>15||d.mask==(uint64_t{1}<<row.reference)||
      (n&&d.rank<=row.deviations[n-1].rank))return detail::malformed(e,"receipt sparse mask vector is invalid");}}
 if(weights!=out.measured.sites)return detail::malformed(e,"receipt class weights do not cover sites");
 uint64_t max_members{};
 for(unsigned p=0;p<2;++p){auto& bank=out.ports[p];
  if(!detail::get(f,bank.member_count,paid)||!detail::get(f,bank.word_count,paid)||!detail::get(f,bank.count,paid))return false;
  if(!bank.member_count||bank.member_count>=out.measured.leaves||!bank.word_count||
     bank.word_count>cap.max_words||!bank.count||bank.count>bank.word_count)
   return detail::reject(e,"receipt local words exceed finite complete bounds");
  bank.members=detail::take<uint64_t>(out,bank.member_count,paid);
  bank.topology=detail::take<topology_record>(out,bank.count,paid);
  if(!bank.members||!bank.topology)return false;
  for(uint64_t n=0;n<bank.member_count;++n){if(!detail::get(f,bank.members[n],paid))return false;
   if(bank.members[n]>=out.measured.leaves||(n&&bank.members[n]<=bank.members[n-1]))
    return detail::malformed(e,"receipt port members are invalid");}
  if(bank.member_count>max_members)max_members=bank.member_count;
  out.measured.local_words[p]=out.measured.observed_words[p]=bank.word_count;
  // Read key/row extents now; independently recompute after shared scratch is ready.
  uint64_t nodes{},key_words{},row_cells{};
  if(!checked_mul(bank.member_count,2,nodes)||!checked_mul(nodes-1,2,key_words)||
     !checked_mul(out.measured.classes,4,row_cells))return detail::malformed(e,"receipt local extents overflow");
  for(uint64_t n=0;n<bank.count;++n){auto& word=bank.topology[n];
   if(!detail::get(f,word.key_words,paid))return false;
   if(word.key_words!=key_words)return detail::malformed(e,"receipt canonical key has wrong extent");
   word.key=detail::take<uint64_t>(out,key_words,paid);word.rows=detail::take<uint64_t>(out,row_cells,paid);
   if(!word.key||!word.rows)return false;
   for(uint64_t k=0;k<key_words;++k)if(!detail::get(f,word.key[k],paid))return false;
   for(uint64_t k=0;k<row_cells;++k)if(!detail::get(f,word.rows[k],paid))return false;
  }
 }
 int order{};if(!detail::compare_words(out.ports[0].members,out.ports[0].member_count,
       out.ports[1].members,out.ports[1].member_count,paid,order))return false;
 if(order>=0)return detail::malformed(e,"receipt port-bank order is not canonical");
 uint64_t a{},b{};while(a<out.ports[0].member_count&&b<out.ports[1].member_count){
  if(!paid.tick())return false;const auto x=out.ports[0].members[a],y=out.ports[1].members[b];
  if(x==y)return detail::malformed(e,"receipt PLAN ports overlap");if(x<y)++a;else ++b;}
 detail::scratch q{};if(!detail::prepare_scratch(out,max_members,q,paid))return false;
 for(unsigned p=0;p<2;++p){auto& bank=out.ports[p];
  for(uint64_t n=0;n<bank.count;++n){auto& word=bank.topology[n];uint64_t count{},root{};
   if(!detail::decode_key(word,bank,q,out.measured.leaves,count,root,paid))return false;
   for(uint64_t c=0;c<out.measured.classes;++c){uint64_t response[4]{};
    if(!detail::sankoff(q,count,root,out.classes[c],response,paid))return false;
    for(unsigned state=0;state<4;++state){if(!paid.tick())return false;
     if(response[state]!=word.rows[4*c+state])return detail::malformed(e,"receipt raw four-state row failed independent recomputation");}}
   if(n){int comparison{};if(!detail::compare_words(bank.topology[n-1].key,bank.topology[n-1].key_words,word.key,word.key_words,paid,comparison))return false;
    if(comparison>=0)return detail::malformed(e,"receipt topology bank is not strictly canonical");}
  }
 }
 if(!detail::counts_and_sort(out,paid))return false;out.measured.complete=true;return true;
}
} // namespace app385_measure_language
