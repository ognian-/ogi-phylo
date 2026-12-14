// Generic caller-path chart repair probe; not an independent score oracle.
#include <larch3/dag_fitch_chart_extension.hpp>
#include <larch3/dag_fitch_chart.hpp>
#include <larch3/save_native.hpp>
#include <larch3/fitch.hpp>
#include <ogi/new.hpp>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
using namespace matsen;
constexpr size_t update_capacity=16;
unsigned long long u(uint64_t v){return static_cast<unsigned long long>(v);}
void value(const char* key,uint64_t v){printf(" %s=%llu",key,u(v));}
void optional(const char* key,bool ready,uint64_t v){printf(" %s=",key);if(ready)printf("%llu",u(v));else printf("unavailable");}
struct options {
 const char* source{};const char* output{};const char* updates[update_capacity]{};size_t update_count{};
 bool cold_comparison{true},cold_updates{},frontier_comparison{};const char* action{"solve"};
 uint64_t event_quota{1},advance_calls{1},call_work{__UINT64_MAX__};
 uint64_t source_bytes{uint64_t{4}<<30},chart_bytes{uint64_t{2}<<30},role_bytes{uint64_t{128}<<20};
 uint64_t raw_bytes{uint64_t{128}<<20},output_bytes{uint64_t{512}<<20},aggregate_bytes{uint64_t{32}<<30};
 uint64_t publication_work{600000000000ULL},comparison_work{100000000};
 dag_fitch_chart_limits chart{};dag_fitch_chart_extension_limits extension{};
 options(){chart.max_work=2000000000ULL;}
};
void usage(){puts("usage: incremental_chart_repair_probe_original --source FILE [--update FILE ...] [--output FILE]\n"
 " [--update-mode repair|cold] [--cold-comparison on|off] [--frontier-comparison on|off] [--comparison-work N] [--action solve|advance]\n"
 " [--event-quota N] [--advance-calls N] [--call-work N] [--chart-work N] [--map-work N]\n"
 " [--chart-bytes N] [--role-bytes N] [--source-bytes N] [--raw-bytes N] [--output-bytes N] [--aggregate-bytes N]\n"
 " [--chart-states N] [--chart-combinations N] [--chart-patterns N] [--max-nodes N] [--max-edges N] [--publication-work N]\n"
 " [--chart-seed-mode first-parse|all-nodes] [--chart-singleton-reuse on|off] [--chart-reductions unit|general] [--chart-relaxation on|off]\n"
 " [--chart-sparse-profiles on|off|auto] (cold comparison always uses dense profiles)\n"
 "All limits are positive finite; event quota may be zero. At most 16 additive Source snapshots. Plain protobuf; output exclusive.");}
bool number(const char* text,uint64_t& out){if(!text||!*text)return false;for(auto p=text;*p;++p)if(*p<'0'||*p>'9')return false;errno=0;char* end{};auto n=strtoull(text,&end,10);if(errno||!end||*end||!n||n>=__UINT64_MAX__)return false;out=uint64_t(n);return true;}
bool parse(int argc,char** argv,options& o){
 struct flag{const char* key;uint64_t* destination;} flags[]{
  {"--comparison-work",&o.comparison_work},{"--call-work",&o.call_work},{"--chart-work",&o.chart.max_work},{"--map-work",&o.extension.max_work},{"--chart-bytes",&o.chart_bytes},{"--role-bytes",&o.role_bytes},
  {"--source-bytes",&o.source_bytes},{"--raw-bytes",&o.raw_bytes},{"--output-bytes",&o.output_bytes},{"--aggregate-bytes",&o.aggregate_bytes},
  {"--chart-states",&o.chart.max_states},{"--chart-combinations",&o.chart.max_combinations},{"--chart-patterns",&o.chart.max_patterns},
  {"--max-nodes",&o.chart.max_nodes},{"--max-edges",&o.chart.max_edges},{"--publication-work",&o.publication_work},{"--advance-calls",&o.advance_calls}};
 for(int i=1;i<argc;++i){if(i+1==argc)return false;const auto key=argv[i];const auto v=argv[++i];
  if(!strcmp(key,"--source")||!strcmp(key,"--output")){auto& slot=!strcmp(key,"--source")?o.source:o.output;if(slot||!*v)return false;slot=v;continue;}
  if(!strcmp(key,"--update")){if(!*v||o.update_count==update_capacity)return false;o.updates[o.update_count++]=v;continue;}
  if(!strcmp(key,"--update-mode")){if(strcmp(v,"repair")&&strcmp(v,"cold"))return false;o.cold_updates=!strcmp(v,"cold");continue;}
  if(!strcmp(key,"--frontier-comparison")){if(strcmp(v,"on")&&strcmp(v,"off"))return false;o.frontier_comparison=!strcmp(v,"on");continue;}
  if(!strcmp(key,"--cold-comparison")){if(strcmp(v,"on")&&strcmp(v,"off"))return false;o.cold_comparison=!strcmp(v,"on");continue;}
  if(!strcmp(key,"--action")){if(strcmp(v,"solve")&&strcmp(v,"advance"))return false;o.action=v;continue;}
  if(!strcmp(key,"--event-quota")){if(!strcmp(v,"0"))o.event_quota=0;else if(!number(v,o.event_quota))return false;continue;}
  if(!strcmp(key,"--chart-seed-mode")){if(strcmp(v,"first-parse")&&strcmp(v,"all-nodes"))return false;o.chart.first_parse_seed=!strcmp(v,"first-parse");continue;}
  if(!strcmp(key,"--chart-singleton-reuse")){if(strcmp(v,"on")&&strcmp(v,"off"))return false;o.chart.singleton_reuse=!strcmp(v,"on");continue;}
  if(!strcmp(key,"--chart-relaxation")){if(strcmp(v,"on")&&strcmp(v,"off"))return false;o.chart.relaxation=!strcmp(v,"on");continue;}
  if(!strcmp(key,"--chart-sparse-profiles")){
   if(strcmp(v,"on")&&strcmp(v,"off")&&strcmp(v,"auto"))return false;
   o.chart.sparse_profiles=!strcmp(v,"on");o.chart.adaptive_profiles=!strcmp(v,"auto");continue;
  }
  if(!strcmp(key,"--chart-reductions")){if(strcmp(v,"unit")&&strcmp(v,"general"))return false;o.chart.unit_reductions=!strcmp(v,"unit");continue;}
  bool found{};for(auto& f:flags)if(!strcmp(key,f.key)){found=true;if(!number(v,*f.destination))return false;break;}if(!found)return false;
 }
 o.extension.max_nodes=o.chart.max_nodes;o.extension.max_edges=o.chart.max_edges;
 return o.source&&o.advance_calls<=1000000&&(!o.frontier_comparison||o.cold_comparison);
}
bool load(const char* path,const options& o,memory_budget& memory,graph& out,error& err){
 FILE* file=fopen(path,"rb");if(!file)return fail(err,errc::io,0,"source open failed");
 if(fseeko(file,0,SEEK_END)){fclose(file);return fail(err,errc::io,0,"source seek failed");}const auto size=ftello(file);
 if(size<=0||uint64_t(size)>__SIZE_MAX__||uint64_t(size)>o.source_bytes){fclose(file);return fail(err,errc::resource_limit,0,"source exceeds input allowance");}
 if(fseeko(file,0,SEEK_SET)){fclose(file);return fail(err,errc::io,0,"source rewind failed");}
 buffer<uint8_t> bytes{memory,true};if(!bytes.resize(size_t(size),err)){fclose(file);return false;}
 const auto got=fread(bytes.data(),1,bytes.size(),file);bool read=got==bytes.size()&&!ferror(file),closed=fclose(file)==0;
 if(!read||!closed)return fail(err,errc::io,got,"source read failed");
 load_options p{.memory=&memory};p.max_nodes=o.chart.max_nodes;p.max_edges=o.chart.max_edges;p.max_native_clade_work=o.extension.max_work;
 const bool ok=load_native({bytes.data(),bytes.size()},p,out,err)&&finalize_graph(out,p,err);
 printf("repair_probe_load");value("bytes",bytes.size());value("accepted",ok);value("nodes",out.nodes.size());value("edges",out.edges.size());value("columns",out.reference_sequence.size);value("problem",unsigned(err.code));puts("");return ok;
}
void budget(const char* role,const memory_budget& memory){printf("repair_probe_budget role=%s",role);value("limit",memory.limit());value("current",memory.current());value("historical_peak",memory.peak());value("copies",memory.tracked_copy_bytes());puts("");}
void chart_row(uint64_t generation,const char* mode,const char* phase,const dag_fitch_chart_metrics& m,const dag_fitch_chart_metrics* previous=nullptr){
 printf("repair_probe_chart mode=%s label=%s",mode,phase);value("input_ordinal",generation);
#define FIELD(n) value(#n,m.n)
 FIELD(initialized);FIELD(completed);FIELD(optimal);FIELD(terminal);value("phase",unsigned(m.phase));value("stop",unsigned(m.stop));
 FIELD(nodes);FIELD(edges);FIELD(patterns);FIELD(sites);FIELD(work);FIELD(preparation_work);FIELD(seed_work);FIELD(bound_work);FIELD(frontier_work);FIELD(materialization_work);FIELD(states);FIELD(combinations);FIELD(events);FIELD(advances);FIELD(completed_nodes);FIELD(bound_patterns_completed);FIELD(profile_bytes);FIELD(backpointer_bytes);
 FIELD(relaxation);FIELD(first_parse_seed);FIELD(singleton_reuse);FIELD(unit_reductions);FIELD(seed_plan_ready);FIELD(seed_planned_nodes);FIELD(seeded_nodes);FIELD(seed_skipped_nodes);FIELD(singleton_frontiers);
 FIELD(sparse_profiles);FIELD(sparse_join_products);FIELD(sparse_join_patterns);FIELD(sparse_profile_bytes);FIELD(sparse_to_dense);FIELD(dense_to_sparse);FIELD(dense_join_products);FIELD(owner_peak_bytes);
 FIELD(adaptive_profiles);FIELD(leaves);FIELD(sparse_pattern_payload_bytes);
#undef FIELD
 value("upper_available",m.witness_available);optional("upper",m.witness_available,m.best_score);value("lower_available",m.lower_bound_available);optional("lower",m.lower_bound_available,m.lower_bound);value("relaxation_complete",m.relaxation_complete);optional("relaxed_lower",m.relaxation_complete,m.relaxed_lower_bound);
 optional("current_node",m.current_node!=__UINT64_MAX__,m.current_node);optional("current_pattern",m.current_pattern!=__UINT64_MAX__,m.current_pattern);
 value("kernel_generation",m.extension.generation);value("extension_pending",m.extension.pending);value("extension_applied",m.extension.applied);value("first_parse_value_available",m.first_parse_value_available);optional("historical_first_parse_value",m.first_parse_value_available,m.first_parse_value);
 value("delta_available",previous&&m.work>=previous->work);optional("delta_work",previous&&m.work>=previous->work,previous&&m.work>=previous->work?m.work-previous->work:0);puts("");
}
bool operate(dag_fitch_chart& chart,memory_budget& scratch,const options& o,uint64_t generation,const char* mode,dag_fitch_chart_metrics& m,error& err){
 if(!m.initialized||m.terminal||m.completed)return true;
 if(!strcmp(o.action,"solve")){const auto before=m;const bool ok=chart.solve(scratch,m,err,{},o.call_work);chart_row(generation,mode,"solve",m,&before);return ok;}
 for(uint64_t call=0;call<o.advance_calls&&!m.completed&&!m.terminal;++call){const auto before=m;const bool ok=chart.advance(o.event_quota,scratch,m,err,{},o.call_work);chart_row(generation,mode,"advance",m,&before);if(!ok)return false;if(!o.event_quota)break;}return true;
}
struct frontier_comparison {
 uint64_t limit{},work{},nodes{},keys{},row_pairs{},cells{};bool capped{},mismatch{},identity{true};error problem{};
 buffer<dag_fitch_chart_pattern_descriptor> cold_by_site;buffer<uint64_t> map;buffer<uint8_t> used;
 frontier_comparison(memory_budget& memory,uint64_t cap):limit(cap),cold_by_site(memory,true),map(memory,true),used(memory,true){}
 bool charge(uint64_t n){if(n>limit-work){capped=true;return false;}work+=n;return true;}
 bool basis(dag_fitch_chart& warm,dag_fitch_chart& cold,const dag_fitch_chart_metrics& w,const dag_fitch_chart_metrics& c){
  if(w.patterns!=c.patterns||w.sites!=c.sites||w.nodes!=c.nodes){mismatch=true;return false;}
  if(w.sites>=__SIZE_MAX__||w.patterns>__SIZE_MAX__){fail(problem,errc::overflow,0,"frontier descriptor dimensions overflow");return false;}
  if(!charge(w.sites+1)||!charge(w.patterns))return false;
  if(!cold_by_site.resize(size_t(w.sites+1),problem)||!map.resize(size_t(w.patterns),problem)||!used.resize(size_t(w.patterns),problem))return false;
  for(size_t i=0;i<cold_by_site.size();++i)cold_by_site[i].pattern=__UINT64_MAX__;
  for(size_t i=0;i<used.size();++i)used[i]=0;
  dag_fitch_chart_pattern_descriptor descriptors[32];
  for(unsigned side=0;side<2;++side)for(uint64_t first=0;first<w.patterns;){
   const size_t count=size_t(w.patterns-first<32?w.patterns-first:32);if(!charge(count))return false;size_t copied{};
   if(!(side?warm:cold).copy_patterns(first,descriptors,count,copied,problem)||copied!=count)return false;
   for(size_t i=0;i<count;++i){const auto& d=descriptors[i];if(d.pattern!=first+i||!d.representative_site||d.representative_site>w.sites){mismatch=true;return false;}auto& existing=cold_by_site[size_t(d.representative_site)];
    if(!side){if(existing.pattern!=__UINT64_MAX__){mismatch=true;return false;}existing=d;}
    else{if(existing.pattern==__UINT64_MAX__||existing.weight!=d.weight||existing.reference!=d.reference||used[size_t(existing.pattern)]){mismatch=true;return false;}map[size_t(first+i)]=existing.pattern;used[size_t(existing.pattern)]=1;if(existing.pattern!=first+i)identity=false;}
   }first+=count;
  }return true;
 }
 bool profile(dag_fitch_chart& chart,bool cold,uint64_t node,uint64_t row,uint64_t first,size_t count,dag_fitch_chart_profile_cell* out){
  if(!cold||identity){size_t copied{};return chart.copy_profile(node,row,first,out,count,copied,problem)&&copied==count;}
  for(size_t i=0;i<count;++i){size_t copied{};if(!chart.copy_profile(node,row,map[size_t(first+i)],out+i,1,copied,problem)||copied!=1)return false;}return true;
 }
 bool same(dag_fitch_chart& key,bool key_cold,uint64_t key_row,dag_fitch_chart& other,bool other_cold,uint64_t other_row,uint64_t node,uint64_t patterns,bool& equal){
  equal=false;if(!charge(1))return false;++row_pairs;dag_fitch_chart_profile_cell left[32],right[32];
  for(uint64_t first=0;first<patterns;){const size_t count=size_t(patterns-first<32?patterns-first:32);if(!charge(2*count))return false;cells+=2*count;
   if(!profile(key,key_cold,node,key_row,first,count,left)||!profile(other,other_cold,node,other_row,first,count,right))return false;
   for(size_t i=0;i<count;++i)if(left[i].mask!=right[i].mask)return true;first+=count;
  }equal=true;return true;
 }
 bool minimum(dag_fitch_chart& key,bool key_cold,uint64_t key_row,dag_fitch_chart& bank,bool bank_cold,uint64_t rows,uint64_t node,uint64_t patterns,bool& found,uint64_t& best){
  found=false;for(uint64_t r=0;r<rows;++r){if(!charge(1))return false;dag_fitch_chart_frontier_row row{};if(!bank.inspect_frontier(node,r,row,problem))return false;bool equal{};if(!same(key,key_cold,key_row,bank,bank_cold,r,node,patterns,equal))return false;if(equal&&(!found||row.baseline<best)){found=true;best=row.baseline;}}return true;
 }
 bool compare(dag_fitch_chart& warm,dag_fitch_chart& cold,const graph& source,const dag_fitch_chart_metrics& w,const dag_fitch_chart_metrics& c){
  if(!basis(warm,cold,w,c))return false;
  for(uint64_t n=0;n<source.nodes.size();++n){if(source.nodes[n].kind==node_kind::ua)continue;if(!charge(2))return false;dag_fitch_chart_node_metrics wn{},cn{};if(!warm.inspect_node(n,wn,problem)||!cold.inspect_node(n,cn,problem))return false;
   if(!wn.frontier_complete||!cn.frontier_complete){fail(problem,errc::invalid_graph,n,"completed chart has incomplete proper frontier");return false;}
   if(wn.frontier_rows==1&&cn.frontier_rows==1){if(!charge(2))return false;dag_fitch_chart_frontier_row wr{},cr{};bool equal{};if(!warm.inspect_frontier(n,0,wr,problem)||!cold.inspect_frontier(n,0,cr,problem)||!same(warm,false,0,cold,true,0,n,w.patterns,equal))return false;++keys;if(!equal||wr.baseline!=cr.baseline){mismatch=true;return false;}++nodes;continue;}
   if(bool(wn.frontier_rows)!=bool(cn.frontier_rows)){mismatch=true;return false;}
   for(unsigned side=0;side<2;++side){auto& key=side?cold:warm;const uint64_t rows=side?cn.frontier_rows:wn.frontier_rows;for(uint64_t r=0;r<rows;++r){bool wf{},cf{};uint64_t wb{},cb{};
     if(!minimum(key,side,r,warm,false,wn.frontier_rows,n,w.patterns,wf,wb)||!minimum(key,side,r,cold,true,cn.frontier_rows,n,w.patterns,cf,cb))return false;++keys;if(!wf||!cf||wb!=cb){mismatch=true;return false;}
   }}++nodes;
  }return true;
 }
};
bool compare_frontiers(dag_fitch_chart& warm,dag_fitch_chart& cold,const graph& source,const options& o,uint64_t ordinal,const dag_fitch_chart_metrics& w,const dag_fitch_chart_metrics& c,memory_budget& scratch){
 if(!o.frontier_comparison)return true;
 const bool ready=w.completed&&w.optimal&&c.completed&&c.optimal;frontier_comparison comparison{scratch,o.comparison_work};const bool complete=ready&&comparison.compare(warm,cold,source,w,c);
 printf("repair_probe_frontier_compare scope=mask_vector_to_minimum_aggregate_baseline ids_and_ties_ignored=1 work_is_helper_inspection=1");value("input_ordinal",ordinal);value("attempted",ready);value("completed",complete);value("equivalent_available",complete);value("equivalent",complete);value("mismatch_found",comparison.mismatch);value("work_limit",o.comparison_work);value("work",comparison.work);value("work_capped",comparison.capped);value("nodes",comparison.nodes);value("keys_inspected",comparison.keys);value("row_pairs",comparison.row_pairs);value("profile_cells",comparison.cells);value("pattern_order_identity",comparison.identity);value("problem",unsigned(comparison.problem.code));puts("");
 budget("frontier_comparison_scratch",scratch);return !comparison.mismatch&&(complete||!ready||comparison.capped||comparison.problem.code==errc::resource_limit);
}
bool cold_compare(const graph& source,const options& o,uint64_t generation,dag_fitch_chart& retained,const dag_fitch_chart_metrics& warm){
 memory_budget owner{o.chart_bytes},scratch{o.role_bytes};dag_fitch_chart chart;dag_fitch_chart_metrics m{};error err{};
 auto limits=o.chart;limits.sparse_profiles=limits.adaptive_profiles=false;
 const auto start=clock_ns();bool ok=chart.initialize(source,source,owner,scratch,limits,m,err,o.call_work);chart_row(generation,"cold_comparison","initialize",m);
 if(ok&&m.initialized&&!m.terminal)ok=chart.solve(scratch,m,err,{},o.call_work);chart_row(generation,"cold_comparison","solve",m);
 const bool cold_exact=ok&&m.completed&&m.optimal;const bool warm_exact=warm.completed&&warm.optimal;
 const bool checked=cold_exact||warm_exact;
 bool valid=true;
 if(cold_exact){if(warm.witness_available&&warm.best_score<m.best_score)valid=false;if(warm.lower_bound_available&&warm.lower_bound>m.best_score)valid=false;if(warm_exact&&warm.best_score!=m.best_score)valid=false;}
 if(warm_exact){if(m.witness_available&&m.best_score<warm.best_score)valid=false;if(m.lower_bound_available&&m.lower_bound>warm.best_score)valid=false;}
 printf("repair_probe_compare scope=same_current_Source no_tied_byte_claim=1");value("input_ordinal",generation);value("accepted",ok);value("cold_exact",cold_exact);value("warm_exact",warm_exact);value("checked",checked);value("value_bounds_consistent",valid);value("elapsed_ns",clock_ns()-start);value("problem",unsigned(err.code));puts("");budget("cold_owner",owner);budget("cold_scratch",scratch);const bool frontiers=ok&&compare_frontiers(retained,chart,source,o,generation,warm,m,scratch);return ok&&valid&&frontiers;
}
bool output(dag_fitch_chart& chart,dag_fitch_chart_metrics& m,memory_budget& scratch,const options& o,uint64_t generation){
 if(!o.output)return true;
 if(!m.witness_available||m.extension.pending){printf("repair_probe_output input_ordinal=%llu requested=1 saved=0 reason=%s\n",u(generation),m.extension.pending?"pending_repair":"no_current_upper");return true;}
 memory_budget raw_memory{o.raw_bytes},working{o.role_bytes},out_memory{o.output_bytes},writer{o.role_bytes};graph raw,whole;error err{};
 load_options raw_options{.memory=&raw_memory},work_options{.memory=&working},out_options{.memory=&out_memory};raw_options.max_nodes=work_options.max_nodes=out_options.max_nodes=o.chart.max_nodes;raw_options.max_edges=work_options.max_edges=out_options.max_edges=o.chart.max_edges;raw_options.max_native_clade_work=work_options.max_native_clade_work=out_options.max_native_clade_work=o.extension.max_work;
 dag_fitch_chart_witness_metrics emission{};const bool emitted=chart.materialize_source_witness(raw,raw_options,scratch,emission,err,nullptr,nullptr,{},o.publication_work);
 printf("repair_probe_emission");value("input_ordinal",generation);value("accepted",emitted);value("completed",emission.completed);value("work",emission.work);value("problem",unsigned(err.code));puts("");error inspected{};if(!chart.inspect(m,inspected))return false;chart_row(generation,"retained","after_emission",m);
 if(!emitted){printf("repair_probe_output input_ordinal=%llu requested=1 saved=0 reason=emission_refused\n",u(generation));return err.code==errc::resource_limit;}
 tree_fitch fitch;fitch_metrics assigned{};fitch_validation_metrics verified{};fitch_options p{};p.max_node_site_work=o.publication_work;
 const bool complete=fitch.initialize(raw,work_options,err)&&fitch.reassign(whole,out_options,p,assigned,err)&&fitch.verify(whole,work_options,p,err,&verified);
 printf("repair_probe_whole total_includes_ua=1 closure_gap_is_actual_ua=0 freshly_assigned=1");value("input_ordinal",generation);value("verified",complete);optional("total",complete,verified.score);optional("actual_ua",complete,verified.ua_score);value("problem",unsigned(err.code));puts("");
 if(!complete){printf("repair_probe_output input_ordinal=%llu requested=1 saved=0 reason=fresh_verification_refused\n",u(generation));return err.code==errc::resource_limit;}
 if(verified.score!=m.best_score||assigned.score!=m.best_score||assigned.ua_score!=verified.ua_score){fprintf(stderr,"fresh whole output does not attain current Source upper value\n");return false;}
 native_save_metrics saved{};if(!save_native(whole,o.output,writer,err,saved)){fprintf(stderr,"save refused code=%u message=%s\n",unsigned(err.code),err.message);return false;}
 printf("repair_probe_output");value("input_ordinal",generation);value("requested",1);value("saved",1);value("bytes",saved.bytes_written);value("total",verified.score);value("actual_ua",verified.ua_score);puts("");return true;
}
void extension_row(uint64_t ordinal,uint64_t bound,bool accepted,const dag_fitch_chart_metrics& m,const error& err,const char* label){
 const auto& x=m.extension;printf("repair_probe_extension scope=current_kernel_binding no_cold_fallback=1 label=%s",label);value("requested_input_ordinal",ordinal);value("bound_input_ordinal",bound);value("accepted",accepted);
#define EXT(n) value(#n,x.n)
 EXT(attempts);EXT(applied);EXT(generation);EXT(mapping_work);EXT(metadata_work);EXT(remap_work);EXT(repair_work);EXT(previous_nodes);EXT(previous_edges);EXT(affected_nodes);EXT(reused_nodes);EXT(folded_nodes);EXT(repaired_nodes);EXT(unchanged_nodes);EXT(new_rows);EXT(cheaper_rows);EXT(evaluated_products);EXT(skipped_products);EXT(adopted);EXT(pending);EXT(observations_rebound);EXT(relaxed_invalidated);EXT(previous_value_available);
#undef EXT
 optional("historical_previous_value",x.previous_value_available,x.previous_value);value("problem",unsigned(err.code));puts("");
}
void retire(graph& source){source.~graph();::new(static_cast<void*>(&source)) graph{};}
bool reservation(const options& o,uint64_t& total){
 total=0;const uint64_t always[]{o.source_bytes,o.chart_bytes,o.role_bytes};for(auto n:always)if(!checked_add(total,n,total))return false;
 if(o.update_count&&!checked_add(total,o.source_bytes,total))return false;
 if(o.cold_comparison&&(!checked_add(total,o.chart_bytes,total)||!checked_add(total,o.role_bytes,total)))return false;
 if(o.output){const uint64_t publication[]{o.raw_bytes,o.role_bytes,o.output_bytes,o.role_bytes};for(auto n:publication)if(!checked_add(total,n,total))return false;}return total<=o.aggregate_bytes;
}
int run(const options& o){
 uint64_t reserved{};if(!reservation(o,reserved)){fprintf(stderr,"finite coexistence reservation refused\n");return 1;}
 printf("repair_probe_config unit_edges=1 original_weights=1 total_includes_ua=1 closure_gap_is_actual_ua=0");value("updates",o.update_count);value("source_bytes_each",o.source_bytes);value("chart_bytes_each",o.chart_bytes);value("role_bytes_each",o.role_bytes);value("raw_bytes",o.raw_bytes);value("output_bytes",o.output_bytes);value("aggregate_bytes",o.aggregate_bytes);value("reserved_bytes",reserved);value("chart_lifetime_work",o.chart.max_work);value("call_work_is_remaining",o.call_work==__UINT64_MAX__);optional("call_work",o.call_work!=__UINT64_MAX__,o.call_work);value("map_work_each",o.extension.max_work);value("chart_states",o.chart.max_states);value("chart_combinations",o.chart.max_combinations);value("chart_patterns",o.chart.max_patterns);value("max_nodes",o.chart.max_nodes);value("max_edges",o.chart.max_edges);value("publication_work",o.publication_work);value("cold_comparison",o.cold_comparison);value("frontier_comparison",o.frontier_comparison);value("comparison_work",o.comparison_work);value("cold_updates",o.cold_updates);value("relaxation",o.chart.relaxation);value("first_parse_seed",o.chart.first_parse_seed);value("singleton_reuse",o.chart.singleton_reuse);value("unit_reductions",o.chart.unit_reductions);value("event_quota",o.event_quota);value("advance_calls",o.advance_calls);puts("");
 memory_budget source_memory[]{memory_budget{o.source_bytes},memory_budget{o.source_bytes}};graph sources[2];memory_budget owner{o.chart_bytes},scratch{o.role_bytes};dag_fitch_chart chart;dag_fitch_chart_metrics m{};error err{};size_t current{};uint64_t ordinal{},retired_work{},driver_work{};const auto start=clock_ns();
 bool ok=load(o.source,o,source_memory[0],sources[0],err);
 const auto chart_start=clock_ns();
 if(ok){ok=chart.initialize(sources[0],sources[0],owner,scratch,o.chart,m,err,o.call_work);chart_row(0,"retained","initialize",m);}
 if(ok)ok=operate(chart,scratch,o,0,"retained",m,err);
 if(ok){printf("repair_probe_timing mode=retained input_ordinal=0");value("elapsed_ns",clock_ns()-chart_start);puts("");}
 if(ok&&o.cold_comparison)ok=cold_compare(sources[0],o,0,chart,m);
 for(size_t step=0;ok&&step<o.update_count;++step){
  const size_t next=1-current;const uint64_t requested=step+1;
  if(!load(o.updates[step],o,source_memory[next],sources[next],err)){ok=false;break;}
  if(o.cold_updates){
   if(!checked_add(retired_work,m.work,retired_work)){ok=false;fail(err,errc::overflow,step,"cold driver cumulative work overflow");break;}
   chart.reset();retire(sources[current]);current=next;ordinal=requested;m={};
   printf("repair_probe_rebuild explicit_cold=1 no_incremental_reuse=1");value("input_ordinal",ordinal);value("retired_source_current",source_memory[1-current].current());value("owner_current_after_reset",owner.current());puts("");
   ok=chart.initialize(sources[current],sources[current],owner,scratch,o.chart,m,err,o.call_work);chart_row(ordinal,"explicit_cold","initialize",m);
  }else{
   if(!m.completed||!m.optimal||m.extension.pending){printf("repair_probe_extension input_ordinal=%llu accepted=0 adopted=0 reason=old_chart_not_complete no_cold_fallback=1\n",u(requested));ok=false;fail(err,errc::unsupported,step,"old chart is not complete for additive repair");break;}
   const auto before=m;ok=chart.extend_source(sources[next],scratch,o.extension,m,err,{},o.call_work);extension_row(requested,m.extension.adopted?requested:ordinal,ok,m,err,"adoption");chart_row(m.extension.adopted?requested:ordinal,"retained","extend",m,&before);
   if(m.extension.adopted){const auto old=current;current=next;ordinal=requested;retire(sources[old]);printf("repair_probe_retire");value("input_ordinal",ordinal);value("old_source_current",source_memory[old].current());value("current_basis",chart.is_graph_basis_for(sources[current],sources[current]));puts("");if(!chart.is_graph_basis_for(sources[current],sources[current])){ok=false;fail(err,errc::invalid_graph,step,"adopted Source graph identity mismatch");}}
   if(ok&&!m.extension.adopted){ok=false;fail(err,errc::unsupported,step,"Source extension did not adopt requested snapshot");}
  }
  if(ok)ok=operate(chart,scratch,o,ordinal,o.cold_updates?"explicit_cold":"retained",m,err);
  if(!o.cold_updates)extension_row(ordinal,ordinal,ok,m,err,"after_repair");
  if(ok&&o.cold_comparison)ok=cold_compare(sources[current],o,ordinal,chart,m);
 }
 if(ok)ok=output(chart,m,scratch,o,ordinal);
 const bool summed=checked_add(retired_work,m.work,driver_work);
 printf("repair_probe_result scope=current_committed_Source_family unrestricted_optimum_claim=0");value("accepted",ok);value("input_ordinal",ordinal);value("requested_updates",o.update_count);value("kernel_generation",m.extension.generation);value("pending",m.extension.pending);value("family_value_available",m.witness_available);value("family_optimum_available",m.completed&&m.optimal);value("driver_work_available",summed);optional("driver_chart_work",summed,driver_work);value("elapsed_ns",clock_ns()-start);value("problem",unsigned(err.code));puts("");budget("source0",source_memory[0]);budget("source1",source_memory[1]);budget("owner",owner);budget("scratch",scratch);
 if(!ok)fprintf(stderr,"repair probe refused code=%u offset=%llu message=%s\n",unsigned(err.code),u(err.offset),err.message);return ok?0:1;
}
} // namespace
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IOLBF,0);if(argc==2&&!strcmp(argv[1],"--help")){usage();return 0;}options o;if(!parse(argc,argv,o)){usage();return 2;}return run(o);}
