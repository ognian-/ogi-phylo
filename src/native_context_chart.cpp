#include <ogi_phylo/native_context_chart.hpp>
#include <ogi_phylo/native_witness.hpp>
#include <ogi_phylo/merge.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <ogi_phylo/sampling.hpp>
namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
struct verified_witness {fitch_metrics assignment{};fitch_validation_metrics verification{};};
bool finite(uint64_t n) noexcept{return n&&n!=none;}
bool chart_limits_valid(const dag_fitch_chart_limits& l) noexcept{return finite(l.max_work)&&finite(l.max_combinations)&&finite(l.max_states)&&finite(l.max_patterns)&&finite(l.max_nodes)&&finite(l.max_edges);}
bool assignment_valid(const fitch_options& p) noexcept {
 return p.tile_sites&&(p.genome_access==fitch_genome_access::point||p.genome_access==fitch_genome_access::stream||p.genome_access==fitch_genome_access::stream_events||p.genome_access==fitch_genome_access::stream_bulk)&&
  (p.emission==fitch_emission::two_pass||p.emission==fitch_emission::transition_journal);
}
bool extraction_valid(const native_chart_part_extraction_limits& l) noexcept{return finite(l.max_source_nodes)&&finite(l.max_source_edges)&&finite(l.max_part_nodes)&&finite(l.max_part_edges)&&finite(l.max_part_leaves)&&finite(l.max_work);}
bool enrichment_valid(const native_context_limits& l) noexcept {
 if(l.engine!=native_context_engine::automatic&&l.engine!=native_context_engine::full&&l.engine!=native_context_engine::incremental)return false;
 if(l.outcome_sink||!finite(l.max_target_leaves)||!finite(l.max_nodes)||!finite(l.max_classes)||!finite(l.max_work)||!finite(l.max_trials)||!finite(l.max_accepts)||!finite(l.max_nni_steps)||!finite(l.max_publication_work)||l.starts>native_context_max_starts||l.rounds==none||!finite(l.sampled_targets)||l.max_scan_ns==none)return false;
 if(l.outcomes.max_count>1)return l.outcomes.max_count<=native_context_max_outcomes&&l.outcomes.max_regret!=none&&finite(l.outcomes.max_bytes)&&finite(l.outcomes.max_work)&&finite(l.outcomes.max_publication_work);
 return true;
}
struct match_meter {
 native_context_chart_report& report;const native_context_chart_policy& policy;error& problem;ogi::stop_token stop;
 bool take(uint64_t n=1) noexcept {
  if(stop.stop_requested()){report.cancelled=true;return fail(problem,errc::unsupported,report.matching_work,"coupled context chart cancelled");}
  if(n>policy.matching_work-report.matching_work)return fail(problem,errc::resource_limit,report.matching_work,"coupled context matching WORK exhausted");report.matching_work+=n;return true;
 }
 bool add(uint64_t& a,uint64_t b) noexcept {return checked_add(a,b,a)||fail(problem,errc::overflow,0,"coupled context count overflow");}
};
text_ref leaf_name(const graph& g,uint64_t id) noexcept {const auto& n=g.nodes[id];return n.sample_count?g.samples[n.samples_begin]:n.compat_sample;}
bool compare_text(const graph& a,text_ref x,const graph& b,text_ref y,int& out,match_meter& m) noexcept {
 if(x.offset>a.strings.size()||x.size>a.strings.size()-x.offset||y.offset>b.strings.size()||y.size>b.strings.size()-y.offset)return fail(m.problem,errc::invalid_graph,0,"coupled context name range invalid");
 const auto size=x.size<y.size?x.size:y.size;for(uint64_t j=0;j<size;++j){if(!m.take())return false;const auto p=a.strings[x.offset+j],q=b.strings[y.offset+j];if(p!=q){out=p<q?-1:1;return true;}}
 out=x.size<y.size?-1:x.size>y.size?1:0;return true;
}
struct name_sort {const graph& source;match_meter& work;};
bool name_compare(void* opaque,uint64_t a,uint64_t b,int& out) noexcept {auto& s=*static_cast<name_sort*>(opaque);return compare_text(s.source,leaf_name(s.source,a),s.source,leaf_name(s.source,b),out,s.work);}
bool match_carrier(const graph& part,const graph& whole,memory_budget& query,match_meter& m,uint64_t& target) noexcept {
 const auto n=whole.nodes.size();if(!n||n>m.policy.boundary.max_nodes||n>__SIZE_MAX__||whole.root>=n)return fail(m.problem,errc::resource_limit,n,"coupled witness graph cap");
 buffer<uint64_t> leaves{query,true},parent{query,true},depth{query,true},counts{query,true};buffer<uint8_t> seen{query,true};
 if(!m.take(n)||!parent.resize(size_t(n),m.problem)||!m.take(n)||!depth.resize(size_t(n),m.problem)||!m.take(n)||!counts.resize(size_t(n),m.problem)||!m.take(n)||!seen.resize(size_t(n),m.problem))return false;
 for(uint64_t at=0;at<n;++at){
  if(!m.take())return false;const auto id=whole.topological[at];const auto& node=whole.nodes[id];
  if(id==whole.root){parent[size_t(id)]=none;continue;}
  if(node.incoming_count!=1)return fail(m.problem,errc::invalid_graph,id,"coupled witness must be a TREE");
  const auto p=whole.edges[whole.incoming[node.incoming_begin]].parent;parent[size_t(id)]=p;depth[size_t(id)]=depth[size_t(p)]+1;
  if(node.kind==node_kind::leaf){if(node.sample_count>1||!leaf_name(whole,id).size)return fail(m.problem,errc::unsupported,id,"coupled witness needs singly named leaves");if(!leaves.push(id,m.problem))return false;}
 }
 name_sort order{whole,m};if(!ogi::fallible_sort_u64(leaves.data(),leaves.size(),name_compare,&order))return false;
 for(size_t j=1;j<leaves.size();++j){int c{};if(!compare_text(whole,leaf_name(whole,leaves[j-1]),whole,leaf_name(whole,leaves[j]),c,m))return false;if(!c)return fail(m.problem,errc::unsupported,j,"coupled witness repeats a leaf name");}
 for(uint64_t at=n;at;--at){
  if(!m.take())return false;const auto id=whole.topological[at-1];const auto& node=whole.nodes[id];
  if(node.kind==node_kind::leaf)counts[size_t(id)]=1;
  else for(uint64_t j=0;j<node.outgoing_count;++j){if(!m.take())return false;const auto child=whole.edges[whole.outgoing[node.outgoing_begin+j]].child;if(!m.add(counts[size_t(id)],counts[size_t(child)]))return false;}
 }
 uint64_t lca=none,part_leaves{};
 for(uint64_t id=0;id<part.nodes.size();++id){
  if(!m.take())return false;if(part.nodes[id].kind!=node_kind::leaf)continue;++part_leaves;const auto wanted=leaf_name(part,id);uint64_t low{},high=leaves.size();
  while(low<high){const auto mid=low+(high-low)/2;int c{};if(!compare_text(whole,leaf_name(whole,leaves[size_t(mid)]),part,wanted,c,m))return false;if(c<0)low=mid+1;else high=mid;}
  if(low==leaves.size())return fail(m.problem,errc::unsupported,id,"coupled local taxon absent from witness");int c{};
  if(!compare_text(whole,leaf_name(whole,leaves[size_t(low)]),part,wanted,c,m))return false;
  if(c)return fail(m.problem,errc::unsupported,id,"coupled local taxon absent from witness");
  auto node=leaves[size_t(low)];if(seen[size_t(node)])return fail(m.problem,errc::unsupported,node,"coupled local grammar repeats a taxon");seen[size_t(node)]=1;if(lca==none){lca=node;continue;}
  while(depth[size_t(node)]>depth[size_t(lca)]){if(!m.take())return false;node=parent[size_t(node)];}
  while(depth[size_t(lca)]>depth[size_t(node)]){if(!m.take())return false;lca=parent[size_t(lca)];}
  while(node!=lca){if(!m.take())return false;node=parent[size_t(node)];lca=parent[size_t(lca)];}
 }
 if(part_leaves<2||lca==none||lca==whole.root||whole.nodes[lca].kind!=node_kind::inner||counts[size_t(lca)]!=part_leaves||part_leaves==leaves.size())
  return fail(m.problem,errc::unsupported,lca,"selected Source clade has no exact proper witness carrier");
 target=lca;return true;
}
struct cardinality {uint64_t total{},wanted{};};
bool collect_variants(const graph& source,const graph& base,const buffer<uint64_t>& base_map,memory_budget& query,match_meter& m) noexcept {
 const auto n=source.nodes.size();buffer<uint8_t> marked{query,true};buffer<cardinality> rows{query,true};
 if(!m.take(n)||!marked.resize(size_t(n),m.problem)||!m.take(n)||!rows.resize(size_t(n),m.problem))return false;
 for(uint64_t id=0;id<base.nodes.size();++id){if(!m.take())return false;if(base.nodes[id].kind==node_kind::leaf){if(id>=base_map.size()||base_map[size_t(id)]>=n)return fail(m.problem,errc::invalid_graph,id,"coupled Source leaf map invalid");marked[size_t(base_map[size_t(id)])]=1;}}
 for(uint64_t at=n;at;--at){
  if(!m.take())return false;const auto id=source.topological[at-1];const auto& node=source.nodes[id];auto& row=rows[size_t(id)];
  if(node.kind==node_kind::leaf){row.total=1;row.wanted=marked[size_t(id)];continue;}
  for(uint64_t j=0;j<node.outgoing_count;){
   const auto group=source.edges[source.outgoing[node.outgoing_begin+j]].clade;const auto child=source.edges[source.outgoing[node.outgoing_begin+j]].child;const auto value=rows[size_t(child)];
   if(!m.add(row.total,value.total)||!m.add(row.wanted,value.wanted))return false;
   do{if(!m.take())return false;const auto other=source.edges[source.outgoing[node.outgoing_begin+j]].child;const auto& check=rows[size_t(other)];if(check.total!=value.total||check.wanted!=value.wanted)return fail(m.problem,errc::invalid_graph,id,"coupled Source alternative clades differ");++j;}while(j<node.outgoing_count&&source.edges[source.outgoing[node.outgoing_begin+j]].clade==group);
  }
 }
 auto& r=m.report;r.source_variant_roots[0]=r.source_root;r.source_variants_retained=1;
 for(uint64_t id=0;id<n;++id){
  if(!m.take())return false;const auto& row=rows[size_t(id)];if(source.nodes[id].kind!=node_kind::inner||row.total!=r.part_leaves||row.wanted!=r.part_leaves)continue;
  ++r.source_variants_available;if(id!=r.source_root&&r.source_variants_retained<m.policy.max_source_variants)r.source_variant_roots[r.source_variants_retained++]=id;
 }
 r.variants_truncated=r.source_variants_available>r.source_variants_retained;return r.source_variants_available||fail(m.problem,errc::invalid_graph,r.source_root,"coupled Source root not found in its clade");
}
struct warm_samples {
 graph trees[native_context_chart_variant_capacity]{};
 const graph* views[native_context_chart_variant_capacity]{};
 uint64_t count{},variant{};memory_budget& memory;memory_budget& query;
 const load_options& output;match_meter& meter;
 void reset() noexcept {for(auto& tree:trees){tree.~graph();::new(static_cast<void*>(&tree))graph{};}count=0;}
 bool add(const graph& source) noexcept {
  if(!meter.policy.enrich||!meter.policy.warm_starts)return true;
  const auto variants=meter.report.source_variants_retained,limit=meter.policy.warm_sample_limit,index=variant++;
  const auto draws=limit/variants+(index<limit%variants);if(!draws)return true;
  const auto began=clock_ns();error cause{};
  const auto reject=[&](uint64_t n) noexcept {meter.report.warm_sampling_failures+=n;if(meter.report.warm_sampling_error.code==errc::none)meter.report.warm_sampling_error=cause;return cause.code!=errc::invalid_graph&&cause.code!=errc::malformed;};
  const bool okay=[&]() noexcept {
   minimum_mutation_plan plan;minimum_mutation_report prepared{};tree_sampler sampler;
   const load_options prep{.memory=&query,.storage=output.storage,.max_nodes=meter.policy.extraction.max_part_nodes,.max_edges=meter.policy.extraction.max_part_edges};
   const load_options emitted{.memory=&memory,.storage=output.storage,.max_nodes=meter.policy.extraction.max_part_nodes,.max_edges=meter.policy.extraction.max_part_edges};
   if(!plan.initialize(source,prep,prepared,cause,meter.stop)||!sampler.initialize(plan,cause))return reject(draws);
   for(uint64_t draw=0;draw<draws;++draw){
    if(count>=native_context_chart_variant_capacity)return fail(cause,errc::invalid_graph,count,"warm Source sample capacity exceeded");
    sampling_metrics sampled{};sampling_validation_metrics verified{};cause={};
    if(!meter.stop.stop_requested()&&sampler.sample(meter.policy.enrichment.seed,index+draw*variants,trees[count],emitted,sampled,cause)&&sampler.verify(trees[count],prep,cause,&verified)){
     views[count]=&trees[count];++count;++meter.report.warm_candidates;continue;
    }
    if(cause.code==errc::none)fail(cause,errc::unsupported,0,"warm Source sampling cancelled");
    trees[count].~graph();::new(static_cast<void*>(&trees[count]))graph{};
    if(!reject(1))return false;
   }
   return true;
  }();
  if(!meter.add(meter.report.warm_sampling_ns,clock_ns()-began))return false;
  if(!okay)meter.problem=cause;return okay;
 }
};
struct local_collector {
 const graph& base;merge_dag& merger;memory_budget& temporary;memory_budget& query;match_meter& meter;const load_options& global_output;warm_samples* warm{};error failure{};
 bool add_part(const graph& source,uint64_t root,bool context_input) noexcept {
  graph part;native_chart_part_extraction_report receipt{};const load_options options{.memory=&temporary,.storage=global_output.storage,.max_nodes=meter.policy.extraction.max_part_nodes,.max_edges=meter.policy.extraction.max_part_edges};
  const bool extracted=extract_native_chart_part(source,root,part,options,query,meter.policy.extraction,receipt,meter.problem,nullptr,nullptr,meter.stop);
  if(!meter.add(meter.report.extraction_work,receipt.work)||!meter.add(meter.report.extraction_validation_ns,receipt.source_validation_ns)||!meter.add(meter.report.extraction_validation_ns,receipt.part_validation_ns))return false;
  if(!extracted||!merger.add(part,meter.problem))return false;
  if(!context_input&&warm&&!warm->add(part)){meter.problem=warm->meter.problem;return false;}++meter.report.local_inputs;if(context_input)++meter.report.context_inputs;return true;
 }
 bool add_whole(const graph& whole) noexcept {uint64_t target{};return match_carrier(base,whole,query,meter,target)&&add_part(whole,target,true);}
 static bool receive(void* raw,const graph& whole,const native_context_outcome&,error& err) noexcept {
  auto& self=*static_cast<local_collector*>(raw);if(self.add_whole(whole))return true;self.failure=self.meter.problem;err=self.failure;return false;
 }
};
}
bool native_context_chart_reservation(const native_context_chart_policy& p,uint64_t output_limit,uint64_t& out,error& err) noexcept {
 if(!extraction_valid(p.extraction)||!chart_limits_valid(p.chart)||!assignment_valid(p.assignment)||!finite(p.boundary.max_nodes)||!finite(p.boundary.max_target_leaves)||!finite(p.boundary.max_classes)||!finite(p.boundary.max_work)||
    (p.enrich&&p.warm_starts&&(!p.warm_sample_limit||p.warm_sample_limit>native_context_chart_variant_capacity))||!p.max_source_variants||p.max_source_variants>native_context_chart_variant_capacity||!finite(p.matching_work)||!finite(p.graft_work)||!finite(p.role_bytes)||!finite(p.merge_bytes)||!finite(p.aggregate_bytes)||!finite(output_limit)||(p.enrich&&!enrichment_valid(p.enrichment)))
  return fail(err,errc::invalid_graph,0,"coupled context chart needs finite policy/byte bounds");
 uint64_t bytes{};if(!checked_mul(p.role_bytes,13,bytes)||!checked_add(bytes,p.merge_bytes,bytes)||!checked_add(bytes,output_limit,bytes)||
    (p.enrich&&p.enrichment.outcomes.max_count>1&&!checked_add(bytes,p.enrichment.outcomes.max_bytes,bytes)))return fail(err,errc::overflow,0,"coupled context reservation overflow");
 if(bytes>p.aggregate_bytes)return fail(err,errc::resource_limit,bytes,"coupled context reservation exceeds aggregate limit");out=bytes;err={};return true;
}
static bool run_context_chart_impl(const graph& source,const graph& witness,uint64_t root,graph& output,
 const load_options& options,native_context_chart_policy policy,native_context_chart_report& report,error& problem,ogi::stop_token stop,const verified_witness* verified=nullptr,native_context_witness* shared=nullptr,native_context_boundary* prepared_boundary=nullptr,const native_context_boundary_report* prepared_report=nullptr) noexcept {
 uint64_t reservation{};
 const auto chart_stop=policy.chart.cancellation;
 if(stop.stop_possible()&&chart_stop.stop_possible()&&stop!=chart_stop)return fail(problem,errc::invalid_graph,0,"coupled context cancellation tokens differ");
 if(!stop.stop_possible())stop=chart_stop;
 policy.chart.cancellation=stop;
 if(!options.memory||options.memory==source.memory||options.memory==witness.memory||&output==&source||&output==&witness||options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
    output.memory||output.finalized||output.nodes.size()||output.edges.size()||output.strings.size()||output.samples.size()||output.annotations.size()||output.mutations.size()||output.alleles.size()||output.incoming.size()||output.outgoing.size()||output.topological.size()||
    !finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256)
  return fail(problem,errc::invalid_graph,0,"coupled chart needs fresh output and distinct ordinary providers");
 if(shared&&!shared->is_for(witness))return fail(problem,errc::invalid_graph,0,"shared context witness identity changed");
 if(!native_context_chart_reservation(policy,options.memory->limit(),reservation,problem))return false;
 report={};problem={};report.attempted=true;report.witness_check_reused=verified!=nullptr;report.boundary_preparation_reused=prepared_boundary!=nullptr;report.source_root=root;report.reserved_bytes=reservation;const auto began=clock_ns();match_meter meter{report,policy,problem,stop};
 memory_budget query{policy.role_bytes},base_memory{policy.role_bytes},temporary{policy.role_bytes},local_memory{policy.role_bytes},chart_memory{policy.role_bytes},chart_scratch{policy.role_bytes};
 memory_budget warm_memory{policy.role_bytes};
 memory_budget context_memory{policy.role_bytes},context_scratch{policy.role_bytes},raw_memory{policy.role_bytes},search_memory{policy.role_bytes},search_scratch{policy.role_bytes},search_output{policy.role_bytes},merge_memory{policy.merge_bytes};
 const load_options base_options{.memory=&base_memory,.storage=options.storage,.max_nodes=policy.extraction.max_part_nodes,.max_edges=policy.extraction.max_part_edges};
 const bool okay=[&]() noexcept {
  if(!meter.take(0))return false;report.stage=native_context_chart_stage::witness;
  if(!witness.finalized||!witness.memory||witness.nodes.size()>policy.boundary.max_nodes)return fail(problem,errc::invalid_graph,0,"coupled chart witness unavailable/oversized");
  const load_options verification{.memory=&query,.max_nodes=policy.boundary.max_nodes,.max_edges=options.max_edges};
  if(verified){report.witness_assignment=verified->assignment;report.witness_verification=verified->verification;}
  else { graph canonical;tree_fitch checked;const load_options canonical_options{.memory=&raw_memory,.storage=options.storage,.max_nodes=policy.boundary.max_nodes,.max_edges=options.max_edges};
    if(!checked.initialize(witness,verification,problem)||!checked.reassign(canonical,canonical_options,policy.assignment,report.witness_assignment,problem)||!checked.verify(canonical,verification,policy.assignment,problem,&report.witness_verification)||!check_native_observations(witness,canonical,query,problem))return false;
    uint64_t literal{},ua{};if(!native_tree_records(canonical,literal,ua,problem))return false;
    if(report.witness_assignment.score!=report.witness_verification.score||report.witness_assignment.ua_score!=report.witness_verification.ua_score||literal!=report.witness_assignment.score||ua!=report.witness_assignment.ua_score)
     return fail(problem,errc::invalid_graph,literal,"fresh coupled witness assignment/verification/literal totals differ");
  }
  report.baseline_total=report.witness_assignment.score;report.baseline_ua=report.witness_assignment.ua_score;report.witness_verified=true;
  report.stage=native_context_chart_stage::extract;graph base;buffer<uint64_t> base_map{base_memory};
  if(!extract_native_chart_part(source,root,base,base_options,query,policy.extraction,report.initial_extraction,problem,&base_map,nullptr,stop))return false;
  report.extraction_work=report.initial_extraction.work;report.extraction_validation_ns=report.initial_extraction.source_validation_ns+report.initial_extraction.part_validation_ns;report.part_leaves=report.initial_extraction.selected_leaves;
  if(!verified&&!check_native_observations(source,witness,query,problem))return false;report.observations_verified=true;
  report.stage=native_context_chart_stage::match;
  if(shared){if(!shared->match_clade(base,query,policy.matching_work,report.matching_work,report.witness_carrier,problem,stop))return false;}
  else if(!match_carrier(base,witness,query,meter,report.witness_carrier))return false;report.clade_matched=true;
  report.stage=native_context_chart_stage::variants;if(!collect_variants(source,base,base_map,query,meter))return false;
  report.stage=native_context_chart_stage::boundary;native_context_boundary owned_boundary;
  auto& boundary=prepared_boundary?*prepared_boundary:owned_boundary;
  if(prepared_boundary){report.boundary=*prepared_report;if(report.boundary.target!=report.witness_carrier||!boundary.usable())return fail(problem,errc::invalid_graph,root,"shared boundary carrier mismatch");}
  else if(shared){if(!boundary.initialize(*shared,report.witness_carrier,context_memory,context_scratch,policy.boundary,report.boundary,problem,stop))return false;}
  else if(!boundary.initialize(witness,report.witness_carrier,context_memory,context_scratch,policy.boundary,report.boundary,problem,stop))return false;report.boundary_ready=true;
  if(report.boundary.identity_total!=report.baseline_total)return fail(problem,errc::invalid_graph,report.boundary.identity_total,"coupled context baseline disagrees with whole verification");
  merge_dag merger;const load_options merge_options{.memory=&merge_memory,.storage=options.storage,.max_nodes=policy.chart.max_nodes,.max_edges=policy.chart.max_edges};
  if(!merger.initialize(merge_options,problem)||!merger.add(base,problem))return false;++report.local_inputs;
  error collector_problem{};match_meter collector_meter{report,policy,collector_problem,stop};
  warm_samples warm{{},{},0,0,warm_memory,query,options,meter};if(!warm.add(base))return false;
  local_collector collector{base,merger,temporary,query,collector_meter,options,&warm};
  for(uint64_t j=1;j<report.source_variants_retained;++j)if(!collector.add_part(source,report.source_variant_roots[j],false)){problem=collector_problem;return false;}
  graph witness_part,search_part;native_chart_part_extraction_report witness_part_receipt{};
  const load_options raw_options{.memory=&raw_memory,.storage=options.storage,.max_nodes=policy.extraction.max_part_nodes,.max_edges=policy.extraction.max_part_edges};
  if(!extract_native_chart_part(witness,report.witness_carrier,witness_part,raw_options,query,policy.extraction,witness_part_receipt,problem,nullptr,nullptr,stop))return false;
  if(!meter.add(report.extraction_work,witness_part_receipt.work)||!meter.add(report.extraction_validation_ns,witness_part_receipt.source_validation_ns)||!meter.add(report.extraction_validation_ns,witness_part_receipt.part_validation_ns)||!merger.add(witness_part,problem))return false;
  ++report.local_inputs;report.local_family_contains_witness=true;
  graph search_whole;bool search_ready{};
  const graph* checkpoint=&witness_part;uint64_t checkpoint_total=report.baseline_total;auto checkpoint_producer=native_context_chart_producer::witness_checkpoint;
  const auto remember=[&](error cause) noexcept {if(report.deferred_error.code==errc::none)report.deferred_error=cause;};
  const auto publish=[&](const graph& local,uint64_t expected,native_context_chart_producer producer) noexcept {
   problem={};report.stage=native_context_chart_stage::graft;
   if(!boundary.publish_local_tree(local,expected,output,options,policy.graft_work,report.graft,problem,stop)){
    if(problem.code==errc::invalid_graph||problem.code==errc::malformed)report.graft_family_optimum_available=false;return false;
   }
   report.producer=producer;report.whole_total=report.graft.total;report.whole_ua=report.graft.ua;report.whole_verified=report.graft.whole_verified;report.published=report.graft.published;
   report.improved=report.whole_total<report.baseline_total;
   report.completed=producer==native_context_chart_producer::charted_graft&&report.chart.completed&&report.chart.optimal&&report.local_union_complete&&(!policy.enrich||report.enrichment.completed)&&report.deferred_error.code==errc::none&&report.warm_sampling_failures==0;
   return report.whole_verified&&report.published;
  };
  if(policy.enrich){
   report.stage=native_context_chart_stage::enrichment;auto limits=policy.enrichment;limits.outcome_sink=&local_collector::receive;limits.outcome_context=&collector;
   const load_options search_options{.memory=&search_output,.storage=options.storage,.max_nodes=options.max_nodes,.max_edges=options.max_edges};
   const native_context_warm_starts warm_plan{.candidates=warm.views,.count=warm.count,.max_admitted=3,.max_regret=8};
   const bool searched=boundary.search(search_memory,search_scratch,search_whole,search_options,limits,warm_plan,report.enrichment,problem,stop);
   search_ready=searched&&report.enrichment.published&&report.enrichment.whole_verified;
   if(!searched){if(problem.code==errc::invalid_graph||problem.code==errc::malformed)return false;remember(problem);problem={};}
   if(search_ready){
    uint64_t target{};native_chart_part_extraction_report receipt{};problem={};
    const bool extracted=match_carrier(base,search_whole,query,meter,target)&&extract_native_chart_part(search_whole,target,search_part,raw_options,query,policy.extraction,receipt,problem,nullptr,nullptr,stop);
    if(!meter.add(report.extraction_work,receipt.work)||!meter.add(report.extraction_validation_ns,receipt.source_validation_ns)||!meter.add(report.extraction_validation_ns,receipt.part_validation_ns))return false;
    if(!extracted){remember(problem);return publish(*checkpoint,checkpoint_total,checkpoint_producer);}
    checkpoint=&search_part;checkpoint_total=report.enrichment.score;checkpoint_producer=native_context_chart_producer::context_checkpoint;
    if(collector.failure.code==errc::none){if(!merger.add(search_part,problem)){collector.failure=problem;}else{++report.local_inputs;++report.context_inputs;}}
   }
   if(collector.failure.code!=errc::none){remember(collector.failure);report.local_family_contains_witness=false;return publish(*checkpoint,checkpoint_total,checkpoint_producer);}
  }
  warm.reset();
  report.stage=native_context_chart_stage::local_union;graph local_family;
  const load_options local_options{.memory=&local_memory,.storage=options.storage,.max_nodes=policy.chart.max_nodes,.max_edges=policy.chart.max_edges};
  if(!merger.snapshot(local_family,local_options,problem)||!restore_native_reference_id(local_family,witness,query,problem)){
   remember(problem);report.local_family_contains_witness=false;return publish(*checkpoint,checkpoint_total,checkpoint_producer);
  }
  report.local_union_complete=true;report.stage=native_context_chart_stage::chart;dag_fitch_chart chart;
  auto chart_limits=policy.chart;chart_limits.cancellation=stop;
  bool chart_ok=chart.initialize(local_family,local_family,chart_memory,chart_scratch,chart_limits,boundary.response(),report.chart,problem);
  if(chart_ok&&report.chart.initialized)chart_ok=chart.solve(chart_scratch,report.chart,problem,stop);
  if(!chart_ok){remember(problem);return publish(*checkpoint,checkpoint_total,checkpoint_producer);}
  if(!report.chart.completed){
   error capped{};
   switch(report.chart.stop){
    case dag_fitch_chart_stop::work_limit:fail(capped,errc::resource_limit,report.chart.work,"coupled chart WORK cap reached");break;
    case dag_fitch_chart_stop::combination_limit:fail(capped,errc::resource_limit,report.chart.combinations,"coupled chart combination cap reached");break;
    case dag_fitch_chart_stop::state_limit:fail(capped,errc::resource_limit,report.chart.states,"coupled chart state cap reached");break;
    case dag_fitch_chart_stop::pattern_limit:fail(capped,errc::resource_limit,report.chart.patterns,"coupled chart pattern cap reached");break;
    case dag_fitch_chart_stop::memory_limit:fail(capped,errc::resource_limit,report.chart.owner_peak_bytes,"coupled chart owned-memory cap reached");break;
    default:break;
   }
   if(capped.code!=errc::none)remember(capped);
  }
  report.graft_family_optimum_available=report.chart.completed&&report.chart.optimal;
  if(!report.chart.witness_available||report.chart.best_score>checkpoint_total)return publish(*checkpoint,checkpoint_total,checkpoint_producer);
  report.stage=native_context_chart_stage::materialization;graph local_tree;
  const bool emitted=chart.materialize_source_witness(local_tree,raw_options,chart_scratch,report.materialization,problem,nullptr,nullptr,stop);
  {error observed{};if(!chart.inspect(report.chart,observed)){problem=observed;return false;}}
  if(!emitted||!restore_native_reference_id(local_tree,witness,query,problem)){
   remember(problem);if(problem.code==errc::invalid_graph||problem.code==errc::malformed)report.graft_family_optimum_available=false;
   return publish(*checkpoint,checkpoint_total,checkpoint_producer);
  }
  report.materialized=true;return publish(local_tree,report.chart.best_score,native_context_chart_producer::charted_graft);
 }();
 const memory_budget* roles[]{&query,&base_memory,&temporary,&local_memory,&chart_memory,&chart_scratch,&context_memory,&context_scratch,&raw_memory,&search_memory,&search_scratch,&search_output,&warm_memory,&merge_memory};
 bool retired=true;
 for(const auto* role:roles){
  if(role->current())retired=false;
  if(!checked_add(report.private_peak_bytes,role->peak(),report.private_peak_bytes))report.private_peak_bytes=none;
  if(role->tracked_copy_bytes()==none)report.copy_counter_saturated=true;
  if(!checked_add(report.private_copy_bytes,role->tracked_copy_bytes(),report.private_copy_bytes)){report.private_copy_bytes=none;report.copy_counter_saturated=true;}
 }
 report.warm_sampling_copy_bytes=warm_memory.tracked_copy_bytes();
 if(!checked_add(report.private_peak_bytes,report.enrichment.outcomes.peak_bytes,report.private_peak_bytes))report.private_peak_bytes=none;
 report.cancelled=report.cancelled||stop.stop_requested()||report.boundary.cancelled||report.enrichment.cancelled||report.chart.cancelled||report.graft.cancelled;
 report.total_ns=clock_ns()-began;
 if(!okay)return false;
 if(!retired){report.published=false;report.whole_verified=false;report.completed=false;return fail(problem,errc::invalid_graph,0,"coupled chart private roles did not retire");}
 if(policy.checkpoint_sink){
  report.stage=native_context_chart_stage::checkpoint_sink;report.checkpoint_sink_called=true;error sink_error{};
  const native_context_chart_checkpoint checkpoint{root,report.witness_carrier,report.whole_total,report.whole_ua,report.producer==native_context_chart_producer::charted_graft&&report.graft_family_optimum_available&&report.local_union_complete&&report.whole_total==report.chart.best_score,report.improved};
  report.checkpoint_sink_succeeded=policy.checkpoint_sink(policy.checkpoint_context,output,checkpoint,sink_error);
  if(!report.checkpoint_sink_succeeded){if(sink_error.code==errc::none)fail(sink_error,errc::unsupported,0,"coupled checkpoint sink refused");report.sink_error=sink_error;report.completed=false;}
 }
 report.stage=native_context_chart_stage::complete;report.total_ns=clock_ns()-began;problem={};return true;
}
bool run_native_context_chart(const graph& source,const graph& witness,uint64_t root,graph& output,
 const load_options& options,native_context_chart_policy policy,native_context_chart_report& report,error& problem,ogi::stop_token stop) noexcept {
 return run_context_chart_impl(source,witness,root,output,options,policy,report,problem,stop);
}
bool native_context_portfolio_reservation(const native_context_portfolio_policy& p,uint64_t output_limit,uint64_t& out,error& err) noexcept {
 if(!finite(p.shared_work_limit)||!finite(p.shared_bytes)||!finite(p.boundary_bytes)||!finite(p.retained_bytes)||!finite(p.aggregate_bytes)||
    !finite(p.witness.max_nodes)||!finite(p.witness.max_classes)||!finite(p.witness.max_work))
  return fail(err,errc::invalid_graph,0,"context portfolio needs finite shared limits");
 uint64_t bytes{};if(!native_context_chart_reservation(p.region,p.retained_bytes,bytes,err))return false;
 // Region reservation includes its candidate; add the simultaneously retained
 // checked best, shared witness, batched boundaries, joined planning scratch,
 // serial extraction output, and eventual caller output.
 if(!checked_add(bytes,p.retained_bytes,bytes)||!checked_add(bytes,p.shared_bytes,bytes)||!checked_add(bytes,p.boundary_bytes,bytes)||
    !checked_add(bytes,p.region.role_bytes,bytes)||!checked_add(bytes,p.region.role_bytes,bytes)||!checked_add(bytes,output_limit,bytes))
  return fail(err,errc::overflow,0,"context portfolio reservation overflows");
 if(!finite(output_limit)||bytes>p.aggregate_bytes)return fail(err,errc::resource_limit,bytes,"context portfolio exceeds aggregate reservation");
 out=bytes;err={};return true;
}
namespace {
void retire_graph(graph& value) noexcept {value.~graph();::new(static_cast<void*>(&value))graph{};}
void sum_counter(uint64_t& out,uint64_t value,bool& saturated) noexcept {if(!checked_add(out,value,out)){out=none;saturated=true;}}
void sum_region_work(native_context_portfolio_report& r,const native_context_chart_report& p) noexcept {
 const uint64_t counters[]{p.matching_work,p.extraction_work,p.chart.work,p.enrichment.work,p.enrichment.publication_work,
  p.enrichment.outcomes.work,p.enrichment.outcomes.publication_work,p.graft.mapping_work,p.graft.publication_work};
 for(auto n:counters)sum_counter(r.metered_work,n,r.work_counter_saturated);
 // Batched outside work is shared and counted exactly once outside this sum.
}
bool chart_capped(const native_context_chart_report& r) noexcept {
 return r.deferred_error.code==errc::resource_limit||r.warm_sampling_error.code==errc::resource_limit||r.enrichment.stop==native_context_stop::time_limit||
  r.enrichment.stop==native_context_stop::work_limit||r.enrichment.stop==native_context_stop::trial_limit||
  r.enrichment.stop==native_context_stop::accept_limit||r.enrichment.stop==native_context_stop::round_limit||r.enrichment.stop==native_context_stop::memory_limit;
}
}
bool run_native_context_chart_portfolio(const graph& source,const graph& witness,const uint64_t* roots,size_t count,
 graph& output,const load_options& options,native_context_portfolio_policy policy,native_context_portfolio_report& report,error& problem,ogi::stop_token stop) noexcept {
 uint64_t reservation{};const auto chart_stop=policy.region.chart.cancellation;
 if(stop.stop_possible()&&chart_stop.stop_possible()&&stop!=chart_stop)return fail(problem,errc::invalid_graph,0,"portfolio cancellation tokens differ");
 if(!stop.stop_possible())stop=chart_stop;policy.region.chart.cancellation=stop;
 if(!roots||!count||count>native_context_portfolio_capacity||!options.memory||options.memory==source.memory||options.memory==witness.memory||
    &output==&source||&output==&witness||options.root_boundary.storage||options.root_boundary.genome.id||options.root_boundary.genome.count||
    output.memory||output.finalized||output.nodes.size()||output.edges.size()||output.strings.size()||output.samples.size()||output.annotations.size()||
    output.mutations.size()||output.alleles.size()||output.incoming.size()||output.outgoing.size()||output.topological.size()||
    !finite(options.max_nodes)||!finite(options.max_edges)||!options.workers||options.workers>256)
  return fail(problem,errc::invalid_graph,0,"portfolio needs1..8 roots and fresh distinct ordinary output");
 uint64_t requested_roots[native_context_portfolio_capacity]{};for(size_t j=0;j<count;++j)requested_roots[j]=roots[j];
 if(!native_context_portfolio_reservation(policy,options.memory->limit(),reservation,problem))return false;
 report=native_context_portfolio_report{};problem={};report.attempted_call=true;report.requested=count;report.reserved_bytes=reservation;report.shared_work_limit=policy.shared_work_limit;for(size_t j=0;j<count;++j)report.regions[j].source_root=requested_roots[j];const auto began=clock_ns();
 memory_budget shared_memory{policy.shared_bytes},outside_memory{policy.boundary_bytes},query{policy.region.role_bytes},part_memory{policy.region.role_bytes};
 memory_budget first_memory{policy.retained_bytes},second_memory{policy.retained_bytes};graph first,second;graph* best=&first;graph* candidate=&second;
 verified_witness verified{};
 const auto remember=[&](error cause) noexcept {if(report.deferred_error.code==errc::none&&cause.code!=errc::none)report.deferred_error=cause;};
 const bool okay=[&]() noexcept {
  if(stop.stop_requested()){report.cancelled=true;return fail(problem,errc::unsupported,0,"portfolio cancelled before witness verification");}
  if(!witness.finalized||!witness.memory||witness.nodes.size()>policy.witness.max_nodes)return fail(problem,errc::invalid_graph,0,"portfolio witness unavailable/oversized");
  const load_options checking{.memory=&query,.storage=options.storage,.max_nodes=policy.witness.max_nodes,.max_edges=options.max_edges};
  {tree_fitch fitch;const load_options kept{.memory=&first_memory,.storage=options.storage,.max_nodes=options.max_nodes,.max_edges=options.max_edges};
   if(!fitch.initialize(witness,checking,problem)||!fitch.reassign(first,kept,policy.region.assignment,verified.assignment,problem)||
      !fitch.verify(first,checking,policy.region.assignment,problem,&verified.verification)||!check_native_observations(witness,first,query,problem))return false;
   uint64_t literal{},ua{};if(!native_tree_records(first,literal,ua,problem))return false;
   if(verified.assignment.score!=verified.verification.score||verified.assignment.ua_score!=verified.verification.ua_score||literal!=verified.assignment.score||ua!=verified.assignment.ua_score)
    return fail(problem,errc::invalid_graph,literal,"portfolio checked witness TOTAL/UA disagree");
  }
  report.witness_assignment=verified.assignment;report.witness_verification=verified.verification;report.witness_verified=true;
  report.baseline_total=report.best_total=verified.assignment.score;report.baseline_ua=report.best_ua=verified.assignment.ua_score;
  if(!source.finalized||!source.memory||source.nodes.size()>policy.region.extraction.max_source_nodes||source.edges.size()>policy.region.extraction.max_source_edges)
   return fail(problem,errc::resource_limit,source.nodes.size(),"portfolio Source graph cap exceeded");
  if(!check_native_observations(source,witness,query,problem))return false;report.observations_verified=true;
  native_context_witness shared;
  auto shared_limits=policy.witness;if(shared_limits.max_work>policy.shared_work_limit)shared_limits.max_work=policy.shared_work_limit;
  if(!shared.initialize(witness,shared_memory,query,shared_limits,report.shared_witness,problem,stop)){remember(problem);problem={};}
  else {
   uint64_t carriers[native_context_portfolio_capacity]{},slots[native_context_portfolio_capacity]{},unique{};
   bool ready[native_context_portfolio_capacity]{};native_context_boundary boundaries[native_context_portfolio_capacity]{};
   native_context_boundary* pointers[native_context_portfolio_capacity]{};native_context_boundary_report boundary_reports[native_context_portfolio_capacity]{};
   const auto planning_began=clock_ns();
   // Match all requested natural clades before a single outside-DP batch.
   // Planning extraction is serial and independently reported; it deliberately
   // does not retain eight local graphs/frontiers or full Source patterns.
   for(size_t j=0;j<count;++j){
    if(stop.stop_requested()){report.cancelled=true;break;}
    report.regions[j].source_root=requested_roots[j];
    graph part;native_chart_part_extraction_report extracted{};error cause{};
    const load_options local{.memory=&part_memory,.storage=options.storage,.max_nodes=policy.region.extraction.max_part_nodes,.max_edges=policy.region.extraction.max_part_edges};
    uint64_t matching{},carrier{};
    const bool matched=extract_native_chart_part(source,requested_roots[j],part,local,query,policy.region.extraction,extracted,cause,nullptr,nullptr,stop)&&
      shared.match_clade(part,query,policy.region.matching_work,matching,carrier,cause,stop);
    sum_counter(report.planning_extraction_work,extracted.work,report.work_counter_saturated);
    sum_counter(report.planning_validation_ns,extracted.source_validation_ns,report.work_counter_saturated);
    sum_counter(report.planning_validation_ns,extracted.part_validation_ns,report.work_counter_saturated);
    sum_counter(report.planning_work,matching,report.work_counter_saturated);
    if(!matched){report.region_errors[j]=cause;remember(cause);if(cause.code==errc::resource_limit)++report.capped_regions;continue;}
    uint64_t slot{};while(slot<unique&&carriers[slot]!=carrier)++slot;
    if(slot==unique){carriers[unique]=carrier;pointers[unique]=&boundaries[unique];++unique;}
    slots[j]=slot;ready[j]=true;
   }
   report.planning_ns=clock_ns()-planning_began;
   bool batch_ready{};
   if(unique&&!stop.stop_requested()){
    auto batch_limits=policy.region.boundary;batch_limits.max_work=policy.shared_work_limit;
    batch_ready=native_context_boundary::initialize_batch(shared,carriers,pointers,size_t(unique),outside_memory,query,batch_limits,boundary_reports,report.boundary_batch,problem,stop);
    if(!batch_ready){remember(problem);for(size_t j=0;j<count;++j)if(ready[j]){report.region_errors[j]=problem;if(problem.code==errc::resource_limit)++report.capped_regions;}problem={};}
   }
   if(batch_ready){
    for(size_t j=0;j<count;++j){
     if(!ready[j])continue;if(stop.stop_requested()){report.cancelled=true;break;}
     ++report.attempted;error cause{};auto region=policy.region;
     // Each root receives a reproducible independent seed while every outside
     // and all steering observations still belong to ORIGINAL frozen W.
     region.enrichment.seed=policy.region.enrichment.seed+uint64_t(j);if(!region.enrichment.starts)region.enrichment.starts=native_context_max_starts;
     const load_options candidate_options{.memory=candidate==&first?&first_memory:&second_memory,.storage=options.storage,.workers=options.workers,.max_nodes=options.max_nodes,.max_edges=options.max_edges};
     const bool succeeded=run_context_chart_impl(source,witness,requested_roots[j],*candidate,candidate_options,region,report.regions[j],cause,stop,&verified,&shared,&boundaries[slots[j]],&boundary_reports[slots[j]]);
     auto& row=report.regions[j];sum_region_work(report,row);
     sum_counter(report.private_copy_bytes,row.private_copy_bytes,report.copy_counter_saturated);
     if(row.copy_counter_saturated)report.copy_counter_saturated=true;
     if(row.private_peak_bytes>report.private_peak_bytes)report.private_peak_bytes=row.private_peak_bytes;
     if(row.completed)++report.completed_regions;if(chart_capped(row)||cause.code==errc::resource_limit)++report.capped_regions;
     if(!succeeded||!row.published||!row.whole_verified){
      if(cause.code==errc::none)fail(cause,errc::invalid_graph,j,"regional result lacks owned whole authority");
      report.region_errors[j]=cause;remember(cause);
     }else{
      ++report.published_regions;report.region_errors[j]=row.deferred_error.code!=errc::none?row.deferred_error:row.warm_sampling_error;remember(row.deferred_error);remember(row.warm_sampling_error);remember(row.sink_error);
      if(row.whole_total<report.best_total){
       auto* old=best;best=candidate;candidate=old;report.best_total=row.whole_total;report.best_ua=row.whole_ua;report.best_region=j;
      }
     }
     retire_graph(*candidate);
     if(stop.stop_requested()){report.cancelled=true;break;}
    }
   }
  }
  report.shared_work=report.shared_witness.work;
  sum_counter(report.shared_work,report.boundary_batch.work,report.work_counter_saturated);
  report.shared_prepare_ns=report.shared_witness.prepare_ns;
  sum_counter(report.shared_prepare_ns,report.boundary_batch.prepare_ns,report.work_counter_saturated);
  sum_counter(report.metered_work,report.shared_work,report.work_counter_saturated);
  sum_counter(report.metered_work,report.planning_work,report.work_counter_saturated);
  sum_counter(report.metered_work,report.planning_extraction_work,report.work_counter_saturated);
  report.skipped=count-report.attempted;
  // An exact owned clone of a previously fresh-assigned/independently verified
  // whole checkpoint preserves its receipt; close literal TOTAL/UA and original
  // observations again before granting final publication authority.
  if(!clone_native_graph(*best,output,options,problem)||!check_native_observations(witness,output,query,problem))return false;
  uint64_t literal{},ua{};if(!native_tree_records(output,literal,ua,problem))return false;
  if(literal!=report.best_total||ua!=report.best_ua)return fail(problem,errc::invalid_graph,literal,"portfolio owned clone TOTAL/UA disagree");
  report.published=true;report.whole_verified=true;report.improved=report.best_total<report.baseline_total;
  report.completed=report.completed_regions==count&&report.attempted==count&&report.deferred_error.code==errc::none&&!report.cancelled;
  return true;
 }();
 // Retire checked holders and shared preparation before observing providers.
 retire_graph(first);retire_graph(second);
 const memory_budget* owners[]{&shared_memory,&outside_memory,&query,&part_memory,&first_memory,&second_memory};
 bool retired=true;
 for(const auto* owner:owners){
  if(owner->current())retired=false;sum_counter(report.private_peak_bytes,owner->peak(),report.copy_counter_saturated);
  sum_counter(report.private_copy_bytes,owner->tracked_copy_bytes(),report.copy_counter_saturated);
  if(owner->tracked_copy_bytes()==none)report.copy_counter_saturated=true;
 }
 report.shared_peak_bytes=shared_memory.peak();sum_counter(report.shared_peak_bytes,outside_memory.peak(),report.copy_counter_saturated);
 report.shared_copy_bytes=shared_memory.tracked_copy_bytes();sum_counter(report.shared_copy_bytes,outside_memory.tracked_copy_bytes(),report.copy_counter_saturated);
 report.cancelled=report.cancelled||stop.stop_requested();report.total_ns=clock_ns()-began;
 if(!okay)return false;
 if(!retired){report.published=false;report.whole_verified=false;report.completed=false;return fail(problem,errc::invalid_graph,0,"portfolio private owners did not retire");}
 problem={};return true;
}
} // namespace ogi_phylo
