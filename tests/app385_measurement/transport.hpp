#pragma once
// App385 measurement transport, authored from public SDK contracts only.
// The caller explicitly invokes export_ordinary; enrichment never invokes it.
// No dataset, checkpoint, native executable or current implementation was read.
// Closed Original science381..384 transports and their science376/science375
// includes supplied role-holder/IO patterns; this header has no fixture dependency.
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include <limits.h>

namespace app385_measurement {
using namespace ogi_phylo;
constexpr uint64_t none=__UINT64_MAX__;

struct funding_limits {
 uint64_t roles[8]{};
 uint64_t ordinary{},input{},carrier{},export_scratch{},checkpoint_writer{},reload_graph{},reload_fold{},io{};
};
// All providers are distinct objects, including when requested limits agree.
// Keep this holder alive until every graph/fold/domain using it has retired.
struct funding {
 memory_budget controller,domain,observations,context,local,scratch,primary,alternate;
 memory_budget ordinary,input,carrier,export_scratch,checkpoint_writer,reload_graph,reload_fold,io;
 explicit funding(const funding_limits& c):controller{c.roles[0]},domain{c.roles[1]},observations{c.roles[2]},context{c.roles[3]},local{c.roles[4]},scratch{c.roles[5]},primary{c.roles[6]},alternate{c.roles[7]},ordinary{c.ordinary},input{c.input},carrier{c.carrier},export_scratch{c.export_scratch},checkpoint_writer{c.checkpoint_writer},reload_graph{c.reload_graph},reload_fold{c.reload_fold},io{c.io}{}
 static constexpr unsigned provider_count=16;
 static const char* provider_name(unsigned n) noexcept {
  static const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate","ordinary","input","carrier","export_scratch","checkpoint_writer","reload_graph","reload_fold","io"};
  return n<provider_count?names[n]:"invalid";
 }
 memory_budget* provider(unsigned n) noexcept {
  memory_budget* values[]{&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate,&ordinary,&input,&carrier,&export_scratch,&checkpoint_writer,&reload_graph,&reload_fold,&io};
  return n<provider_count?values[n]:nullptr;
 }
 const memory_budget* provider(unsigned n) const noexcept {
  const memory_budget* values[]{&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate,&ordinary,&input,&carrier,&export_scratch,&checkpoint_writer,&reload_graph,&reload_fold,&io};
  return n<provider_count?values[n]:nullptr;
 }
 rs_local_domain_budgets budgets() noexcept {return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
 load_options output(uint64_t max_nodes,uint64_t max_edges,uint64_t max_record_bytes) noexcept {
  load_options out{};out.memory=&primary;out.max_nodes=max_nodes;out.max_edges=max_edges;out.max_record_bytes=max_record_bytes;return out;
 }
 rs_checkpoint_budgets checkpoint_budgets() noexcept {return {&checkpoint_writer,&reload_graph,&reload_fold,&scratch};}
 bool domain_empty() const noexcept {for(unsigned n=0;n<8;++n)if(provider(n)->current())return false;return true;}
 bool empty() const noexcept {for(unsigned n=0;n<provider_count;++n)if(provider(n)->current())return false;return true;}
};
inline void retire(graph& value) noexcept {value.~graph();::new(static_cast<void*>(&value))graph{};}
inline void retire(rs_fold& value) noexcept {value.~rs_fold();::new(static_cast<void*>(&value))rs_fold{};}
inline bool empty_graph(const graph& value) noexcept {return !value.memory&&!value.nodes.size()&&!value.edges.size()&&!value.finalized;}

namespace detail {
inline bool text_valid(const graph& g,text_ref value) noexcept {return value.offset<=g.strings.size()&&value.size<=g.strings.size()-value.offset;}
inline bool text_equal(const graph& g,text_ref a,text_ref b) noexcept {
 if(a.size!=b.size||!text_valid(g,a)||!text_valid(g,b))return false;
 for(uint64_t n=0;n<a.size;++n)if(g.strings[a.offset+n]!=g.strings[b.offset+n])return false;return true;
}
} // namespace detail

// Shape admission is explicit: no DAG, condensed terminal, polytomy or combing.
// Exact name/mask/topology matching to an owner remains the enrichment API's
// independently checked input contract, not an authority granted by loading.
inline bool ordinary_shape(const graph& g,error& e) noexcept {
 if(!g.finalized||!g.nodes.size()||g.root>=g.nodes.size()||g.edges.size()!=g.nodes.size()-1)return fail(e,errc::invalid_graph,0,"ordinary graph must be a finalized fixed tree");
 for(uint64_t n=0;n<g.nodes.size();++n){const auto& v=g.nodes[n];
  if(n==g.root){if(v.kind!=node_kind::ua||v.incoming_count||v.outgoing_count!=1)return fail(e,errc::unsupported,n,"ordinary root must be the single reference UA");continue;}
  if(v.kind==node_kind::ua||v.incoming_count!=1)return fail(e,errc::unsupported,n,"ordinary graph is not one rooted tree");
  if(v.kind==node_kind::inner){if(v.outgoing_count!=2||v.sample_count)return fail(e,errc::unsupported,n,"ordinary internal nodes must be binary without terminal samples");continue;}
  if(v.kind!=node_kind::leaf||v.outgoing_count||v.sample_count>1)return fail(e,errc::unsupported,n,"ordinary terminals must be noncondensed leaves");
  text_ref name{};
  if(v.sample_count==1){if(v.samples_begin>=g.samples.size())return fail(e,errc::invalid_graph,n,"ordinary terminal sample span is invalid");name=g.samples[v.samples_begin];if(v.compat_sample_present&&!detail::text_equal(g,name,v.compat_sample))return fail(e,errc::unsupported,n,"ordinary terminal sample and compatibility names differ");}
  else if(v.compat_sample_present)name=v.compat_sample;
  else return fail(e,errc::unsupported,n,"ordinary terminal has no complete name");
  if(!name.size||!detail::text_valid(g,name))return fail(e,errc::unsupported,n,"ordinary terminal full name is empty or invalid");
 }
 return true;
}

// input_source is retired before this function returns. load_native owns its
// graph tables, and finalization owns all derived genome/index storage.
// The destination must be freshly constructed. Failure retires only that new
// partial destination; provider paid allocation/copy peaks remain observable.
inline bool load_ordinary(const char* path,const input_limits& input_bounds,const load_options& requested,
 memory_budget& input_memory,memory_budget& ordinary_memory,graph& destination,input_metrics& metrics,error& e,
 validation_metrics* validation=nullptr) {
 metrics={};if(!empty_graph(destination))return fail(e,errc::invalid_graph,0,"ordinary load destination must be empty");
 if(&input_memory==&ordinary_memory||requested.root_boundary.storage)return fail(e,errc::unsupported,0,"ordinary loading needs distinct input/graph providers and reference UA");
 load_options options=requested;options.memory=&ordinary_memory;bool ok{};
 {input_source source{};ok=source.open(path,input_bounds,input_memory,e);if(ok)ok=load_native(source.view(),options,destination,e)&&finalize_graph(destination,options,e)&&ordinary_shape(destination,e)&&validate_semantics(destination,options,e,validation);metrics=source.metrics();}
 if(!ok)retire(destination);return ok;
}

inline bool initialize_carrier(const graph& ordinary,memory_budget& carrier_memory,rs_normalization normalization,
 rs_limits work,uint64_t max_nodes,uint64_t max_edges,rs_fold& destination,rs_fold_metrics& metrics,error& e) noexcept {
 metrics={};if(destination.usable())return fail(e,errc::invalid_graph,0,"carrier destination must be fresh");
 if(ordinary.memory==&carrier_memory||!ordinary_shape(ordinary,e))return ordinary.memory==&carrier_memory?fail(e,errc::unsupported,0,"ordinary and carrier providers must differ"):false;
 load_options options{};options.memory=&carrier_memory;options.max_nodes=max_nodes;options.max_edges=max_edges;
 const bool ok=destination.initialize(ordinary,options,normalization,work,metrics,e)&&metrics.prepared;
 if(!ok)retire(destination);return ok;
}

struct export_limits {uint64_t max_work{},max_bytes{},max_nodes{},max_edges{};};
struct export_metrics {
 uint64_t work{},topology_visits{},mask_lookups{},reference_sites{},name_bytes{},reference_id_bytes{};
 uint64_t nodes{},edges{},leaves{},sites{},nonreference_mutations{},plan_payload_bytes{},metadata_payload_bytes{};
 uint64_t output_entry_bytes{},output_return_bytes{},output_peak_bytes{},output_allocations{},output_copy_bytes{};
 uint64_t scratch_entry_bytes{},scratch_return_bytes{},scratch_peak_bytes{},scratch_allocations{},scratch_copy_bytes{};
 graph_metrics finalizer{};validation_metrics validation{};
 bool attempted{},completed{},published{},cancelled{},finalized{};
};

namespace detail {
struct export_node {uint64_t parent{},logical_leaf{none},side{};};
struct export_frame {uint64_t form{},parent{},side{};};
struct export_meter {
 export_limits limits;export_metrics& metrics;error& problem;ogi::stop_token cancellation;
 bool spend(uint64_t amount=1) noexcept {
  if(cancellation.stop_requested()){metrics.cancelled=true;return fail(problem,errc::resource_limit,metrics.work,"explicit ordinary export cancelled");}
  if(amount>limits.max_work-metrics.work)return fail(problem,errc::resource_limit,metrics.work,"explicit ordinary export work exhausted");
  metrics.work+=amount;return true;
 }
 bool add(uint64_t& out,uint64_t value) noexcept {uint64_t next{};if(!checked_add(out,value,next))return fail(problem,errc::overflow,metrics.work,"explicit ordinary export counter overflow");out=next;return true;}
 bool bytes(uint64_t& out,uint64_t count,uint64_t width) noexcept {uint64_t amount{};return checked_mul(count,width,amount)?add(out,amount):fail(problem,errc::overflow,metrics.work,"explicit ordinary export byte extent overflow");}
 bool extent(uint64_t graph_bytes,uint64_t metadata) noexcept {uint64_t total{};return (checked_add(graph_bytes,metadata,total)&&total<=limits.max_bytes)||fail(problem,errc::resource_limit,metrics.work,"explicit ordinary export planned payload exceeds byte cap");}
};
inline bool singleton(uint8_t mask,uint8_t& state) noexcept {
 if(!mask||mask>8||(mask&(mask-1)))return false;state=0;while((uint8_t{1}<<state)!=mask)++state;return true;
}

inline bool export_impl(const rs_fold& source,memory_budget& graph_memory,memory_budget& scratch,const load_options& requested,
 export_limits limits,graph& destination,export_metrics& metrics,error& e,ogi::stop_token cancellation) noexcept {
 export_meter meter{limits,metrics,e,cancellation};
 const auto& observations=source.observations();const auto leaves=observations.leaf_count(),sites=observations.site_count(),forms=source.node_count();
 uint64_t twice{},expected{},graph_nodes{},minimum_masks{};
 if(!source.usable()||!leaves||!checked_mul(leaves,2,twice)||!twice||((expected=twice-1)!=forms)||source.root()>=forms)return fail(e,errc::unsupported,0,"explicit ordinary export needs a fixed complete binary fold");
 if(!checked_add(forms,1,graph_nodes)||graph_nodes>limits.max_nodes||forms>limits.max_edges||graph_nodes>requested.max_nodes||forms>requested.max_edges||forms>uint64_t(INT64_MAX)||sites>uint64_t(INT32_MAX)||forms>__SIZE_MAX__||leaves>__SIZE_MAX__||sites>__SIZE_MAX__)return fail(e,errc::resource_limit,0,"explicit ordinary export dimensions exceed held format or graph limits");
 if(!checked_mul(leaves,sites,minimum_masks)||!checked_mul(minimum_masks,2,minimum_masks)||minimum_masks>limits.max_work)return fail(e,errc::resource_limit,0,"explicit ordinary export two-pass leaf/site work cannot fit");
 metrics.leaves=leaves;metrics.sites=sites;metrics.nodes=graph_nodes;metrics.edges=forms;
 uint64_t metadata{};
 if(!meter.bytes(metadata,forms,sizeof(export_node))||!meter.bytes(metadata,forms,sizeof(export_frame))||!meter.bytes(metadata,forms,sizeof(uint8_t))||!meter.bytes(metadata,leaves,sizeof(uint8_t))||!meter.bytes(metadata,leaves,sizeof(uint64_t))||!meter.bytes(metadata,leaves,sizeof(uint64_t))||!meter.bytes(metadata,sites,sizeof(uint8_t))||!meter.extent(0,metadata))return false;
 metrics.metadata_payload_bytes=metadata;
 buffer<export_node> nodes{scratch};buffer<export_frame> stack{scratch};buffer<uint8_t> seen_forms{scratch},seen_leaves{scratch},reference{scratch};buffer<uint64_t> leaf_node{scratch},deviations{scratch};
 if(!nodes.reserve(size_t(forms),e)||!stack.reserve(size_t(forms),e)||!seen_forms.resize(size_t(forms),e)||!seen_leaves.resize(size_t(leaves),e)||!leaf_node.resize(size_t(leaves),e)||!deviations.resize(size_t(leaves),e)||!reference.resize(size_t(sites),e))return false;
 if(!stack.push({source.root(),0,0},e))return false;uint64_t logical_count{};
 while(!stack.empty()){
  if(!meter.spend())return false;const auto frame=stack[stack.size()-1];stack.pop();
  if(frame.form>=forms||seen_forms[frame.form])return fail(e,errc::unsupported,metrics.work,"explicit ordinary export encountered a repeated or invalid form");
  seen_forms[frame.form]=1;++metrics.topology_visits;const auto* node=source.node(frame.form);if(!node)return fail(e,errc::invalid_graph,frame.form,"public fixed form unavailable");
  const auto native=uint64_t(nodes.size())+1;
  if(!nodes.push({frame.parent,node->logical_leaf,frame.side},e))return false;
  if(node->logical_leaf!=none){const auto rank=node->logical_leaf;if(rank>=leaves||seen_leaves[rank]||node->partition_count)return fail(e,errc::unsupported,frame.form,"explicit ordinary export leaf binding is not one-to-one");seen_leaves[rank]=1;leaf_node[rank]=native;++logical_count;continue;}
  if(node->partition_count!=1)return fail(e,errc::unsupported,frame.form,"explicit ordinary export does not choose grammar partitions");
  const auto* partition=source.partition(node->partitions_begin);if(!partition||partition->slot_count!=2)return fail(e,errc::unsupported,frame.form,"explicit ordinary export internal form is not binary");uint64_t child[2]{};
  for(unsigned side=0;side<2;++side){const auto* slot=source.slot(partition->slots_begin+side);if(!slot||slot->alternative_count!=1)return fail(e,errc::unsupported,frame.form,"explicit ordinary export does not choose grammar alternatives");child[side]=source.alternative(slot->alternatives_begin);}
  if(child[0]==child[1])return fail(e,errc::unsupported,frame.form,"explicit ordinary export repeated child");
  if(forms<2||stack.size()>forms-2)return fail(e,errc::unsupported,frame.form,"explicit ordinary export traversal exceeded its fixed-node bound");
  if(!stack.push({child[1],native,1},e)||!stack.push({child[0],native,0},e))return false;
 }
 if(nodes.size()!=forms||logical_count!=leaves)return fail(e,errc::unsupported,metrics.work,"explicit ordinary export did not reach every fixed form and logical leaf");
 for(uint64_t site=0;site<sites;++site){if(!meter.spend())return false;const auto id=observations.site_class(site+1);const auto* info=observations.class_info(id);if(!info||info->reference>3)return fail(e,errc::invalid_graph,site+1,"public original reference state unavailable");reference[site]=info->reference;++metrics.reference_sites;}
 const auto identity=observations.reference_identity();metrics.reference_id_bytes=identity.size;
 uint64_t strings=sites;if(!meter.add(strings,identity.size)||!meter.spend(identity.size))return false;
 for(uint64_t rank=0;rank<leaves;++rank){const auto name=source.name(rank);if(!name.size||!name.data)return fail(e,errc::unsupported,rank,"explicit ordinary export requires the original nonempty full name");if(!meter.add(strings,name.size)||!meter.add(metrics.name_bytes,name.size)||!meter.spend(name.size))return false;
  for(uint64_t site=0;site<sites;++site){if(!meter.spend())return false;uint8_t mask{},state{};++metrics.mask_lookups;if(!source.mask(rank,site+1,mask,e))return false;if(!singleton(mask,state))return fail(e,errc::unsupported,site+1,"explicit ordinary export refuses ambiguous original leaf observations");if(state!=reference[site]){if(!meter.add(deviations[rank],1)||!meter.add(metrics.nonreference_mutations,1))return false;}}
 }
 graph_plan plan{.nodes=graph_nodes,.edges=forms,.mutations=metrics.nonreference_mutations,.alleles=metrics.nonreference_mutations,.strings=strings,.samples=leaves};
 uint64_t payload{};if(!meter.bytes(payload,plan.nodes,sizeof(node))||!meter.bytes(payload,plan.edges,sizeof(edge))||!meter.bytes(payload,plan.mutations,sizeof(mutation))||!meter.bytes(payload,plan.alleles,sizeof(int32_t))||!meter.bytes(payload,plan.strings,sizeof(uint8_t))||!meter.bytes(payload,plan.samples,sizeof(text_ref))||!meter.extent(payload,metadata))return false;metrics.plan_payload_bytes=payload;
 load_options options=requested;options.memory=&graph_memory;if(options.max_native_clade_work>limits.max_work)options.max_native_clade_work=limits.max_work;options.native_clade_cancellation=cancellation;
 if(!meter.spend()||!destination.initialize(plan,options,e))return false;destination.root=0;destination.nodes[0].kind=node_kind::ua;destination.nodes[0].source_id=0;
 for(uint64_t site=0;site<sites;++site){if(!meter.spend())return false;destination.strings[site]=uint8_t("ACGT"[reference[site]]);}destination.reference_sequence={0,sites};uint64_t text_at=sites;destination.reference_id={text_at,identity.size};
 for(size_t n=0;n<identity.size;++n){if(!meter.spend())return false;destination.strings[text_at++]=identity.data[n];}
 for(uint64_t rank=0;rank<leaves;++rank){const auto name=source.name(rank);const text_ref copied{text_at,name.size};destination.samples[rank]=copied;auto& leaf=destination.nodes[leaf_node[rank]];leaf.kind=node_kind::leaf;leaf.samples_begin=rank;leaf.sample_count=1;leaf.compat_sample_present=true;leaf.compat_sample=copied;for(size_t n=0;n<name.size;++n){if(!meter.spend())return false;destination.strings[text_at++]=name.data[n];}}
 uint64_t mutation_at{},allele_at{};
 for(uint64_t n=0;n<forms;++n){if(!meter.spend())return false;const auto& original=nodes[n];const auto native=n+1;destination.nodes[native].source_id=int64_t(native);destination.nodes[native].kind=original.logical_leaf==none?node_kind::inner:node_kind::leaf;auto& link=destination.edges[n];link={.source_id=int64_t(n),.parent=original.parent,.child=native,.clade=original.side,.mutation_begin=mutation_at};
  if(original.logical_leaf==none)continue;
  const auto rank=original.logical_leaf;const auto begin=mutation_at;
  for(uint64_t site=0;site<sites;++site){if(!meter.spend())return false;uint8_t mask{},state{};++metrics.mask_lookups;if(!source.mask(rank,site+1,mask,e))return false;if(!singleton(mask,state))return fail(e,errc::unsupported,site+1,"original leaf observations changed during explicit export");if(state==reference[site])continue;
   if(mutation_at>=plan.mutations||allele_at>=plan.alleles||!meter.spend(2))return mutation_at>=plan.mutations||allele_at>=plan.alleles?fail(e,errc::invalid_graph,site+1,"explicit export deviation counts changed"):false;
   destination.mutations[mutation_at++]={.position=int32_t(site+1),.parent=int32_t(reference[site]),.reference=int32_t(reference[site]),.has_reference=true,.alleles_begin=allele_at,.allele_count=1};destination.alleles[allele_at++]=int32_t(state);++link.mutation_count;
  }
  if(mutation_at-begin!=deviations[rank])return fail(e,errc::invalid_graph,rank,"explicit export leaf deviation count changed");
 }
 if(text_at!=strings||mutation_at!=plan.mutations||allele_at!=plan.alleles)return fail(e,errc::invalid_graph,metrics.work,"explicit ordinary export emitted an unexpected payload extent");
 // Allocation/zeroing, native finalization/genome construction and semantic
 // validation are separately bounded by graph limits/providers and observed
 // below; max_work meters this helper's traversal, bytes and mask calls.
 if(!meter.spend())return false;
 const bool finalized=finalize_graph(destination,options,e);metrics.finalizer=destination.metrics;metrics.finalized=finalized;if(!finalized)return false;
 if(!meter.spend()||!ordinary_shape(destination,e)||!validate_semantics(destination,options,e,&metrics.validation)||!meter.spend())return false;
 metrics.completed=metrics.published=true;return true;
}
} // namespace detail

// Explicit, nonconcretizing export of ONE public fixed fold. New graph IDs are
// deterministic preorder IDs; original RS logical ranks are never reused as
// native IDs. All terminals retain their full original names and singleton
// masks. The reference ID is byte-exact; reference STATES use canonical ACGT
// spelling because original ASCII case is not exposed by the observation API.
// Internal ordinary states start at reference; this is not a Fitch-label witness.
// Sparse mutations contain only terminal deviations from the reference.
//
// Two O(leaves*sites) mask passes are intentionally charged and reported.
// max_bytes bounds graph-plan payload + planned helper arrays, not allocator
// headers or finalizer/genome indexes; explicit provider limits bound those,
// and actual provider entry/return/peak counters remain separately visible.
// Source and providers stay immutable/alive for this synchronous call. No
// ordinary borrow escapes: only the independently owned destination remains.
inline bool export_ordinary(const rs_fold& source,memory_budget& graph_memory,memory_budget& scratch,
 const load_options& requested,export_limits limits,graph& destination,export_metrics& metrics,error& e,
 ogi::stop_token cancellation={}) noexcept {
 metrics={};if(!empty_graph(destination))return fail(e,errc::invalid_graph,0,"explicit export destination must be empty");
 if(&graph_memory==&scratch||scratch.current()||requested.root_boundary.storage)return fail(e,errc::unsupported,0,"explicit export requires exclusive scratch, distinct output and reference UA");
 if(!limits.max_work||limits.max_work==none||!limits.max_bytes||limits.max_bytes==none||!limits.max_nodes||!limits.max_edges)return fail(e,errc::resource_limit,0,"explicit export requires finite positive work/byte/graph limits");
 metrics.attempted=true;metrics.output_entry_bytes=graph_memory.current();metrics.scratch_entry_bytes=scratch.current();const auto output_allocations=graph_memory.allocation_count(),output_copies=graph_memory.tracked_copy_bytes(),scratch_allocations=scratch.allocation_count(),scratch_copies=scratch.tracked_copy_bytes();
 const bool ok=detail::export_impl(source,graph_memory,scratch,requested,limits,destination,metrics,e,cancellation);if(!ok){retire(destination);metrics.completed=metrics.published=false;}
 metrics.output_return_bytes=graph_memory.current();metrics.output_peak_bytes=graph_memory.peak();metrics.output_allocations=graph_memory.allocation_count()-output_allocations;metrics.output_copy_bytes=graph_memory.tracked_copy_bytes()-output_copies;metrics.scratch_return_bytes=scratch.current();metrics.scratch_peak_bytes=scratch.peak();metrics.scratch_allocations=scratch.allocation_count()-scratch_allocations;metrics.scratch_copy_bytes=scratch.tracked_copy_bytes()-scratch_copies;return ok;
}

struct observation_verification_metrics {rs_fold_metrics reload{};rs_compat_metrics compatibility{};uint64_t work{};bool completed{};};
// Optional fresh public observation receipt. This checks names, reference ID,
// reference states and every original leaf mask; compatible_with is NOT a
// topology comparison. It never changes the source or creates an owner budget.
inline bool verify_matching_observations(const rs_fold& source,const graph& ordinary,memory_budget& reload_memory,
 memory_budget& scratch,uint64_t max_nodes,uint64_t max_edges,rs_limits limits,
 observation_verification_metrics& metrics,error& e) noexcept {
 metrics={};if(&reload_memory==&scratch||ordinary.memory==&reload_memory||ordinary.memory==&scratch||reload_memory.current()||scratch.current())return fail(e,errc::unsupported,0,"observation verification requires distinct exclusive private providers");
 bool ok{};{rs_fold reloaded{};ok=initialize_carrier(ordinary,reload_memory,rs_normalization::input_order_left_comb,limits,max_nodes,max_edges,reloaded,metrics.reload,e);metrics.work=metrics.reload.work;if(ok){if(metrics.work>limits.max_work)ok=fail(e,errc::resource_limit,metrics.work,"observation reload exceeded verification work");else {rs_limits remaining{limits.max_work-metrics.work};ok=source.compatible_with(reloaded,scratch,remaining,metrics.compatibility,e)&&metrics.compatibility.completed&&metrics.compatibility.compatible;uint64_t total{};if(!checked_add(metrics.work,metrics.compatibility.work,total))ok=fail(e,errc::overflow,metrics.work,"observation verification work overflow");else metrics.work=total;}}}
 metrics.completed=ok;return ok;
}
} // namespace app385_measurement
