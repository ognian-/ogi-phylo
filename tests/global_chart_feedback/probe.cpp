// Generic caller-path host probe, not an independent score oracle.
// No dataset-specific policy, path or score input.
#include <ogi_phylo/native_enrichment_feedback.hpp>
#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
namespace {
using namespace ogi_phylo;
unsigned long long u(uint64_t n){return static_cast<unsigned long long>(n);}
struct probe_options {
 const char* source{};const char* output{};
 native_enrichment_checkpoint_policy policy{};
 uint64_t source_bytes{uint64_t{4}<<30},output_bytes{uint64_t{512}<<20};
 uint64_t selected{8},outcomes{4};
 uint64_t nodes{1000000},edges{4000000},soft_work{100000000000ULL},soft_peak{uint64_t{2}<<30};
 probe_options(){policy.chart.max_work=2000000000ULL;policy.chart_bytes=uint64_t{2}<<30;policy.role_bytes=uint64_t{128}<<20;policy.retained_bytes=uint64_t{128}<<20;}
};
void usage(){puts("usage: global_chart_feedback_probe_original --source FILE [--output FILE]\n"
 "  [--chart-work N] [--chart-bytes N] [--role-bytes N] [--retained-bytes N] [--source-bytes N] [--output-bytes N]\n"
 "  [--checkpoint-work N] [--aggregate-bytes N] [--max-nodes N] [--max-edges N]\n"
 "  [--chart-states N] [--chart-combinations N] [--chart-patterns N] [--soft-work N] [--soft-peak N]\n"
 "  [--selected N] [--outcomes N]\n"
 "All numeric limits are positive finite. Protobuf is plain; output creation is exclusive.");}
bool number(const char* text,uint64_t& out){
 if(!text||!*text)return false;for(const char* p=text;*p;++p)if(*p<'0'||*p>'9')return false;
 errno=0;char* end{};const auto n=strtoull(text,&end,10);if(errno||!end||*end||!n||n>=__UINT64_MAX__)return false;out=uint64_t(n);return true;
}
bool parse_probe(int argc,char** argv,probe_options& o){
 struct flag{const char* name;uint64_t* value;} flags[]{
  {"--chart-work",&o.policy.chart.max_work},{"--chart-bytes",&o.policy.chart_bytes},
  {"--role-bytes",&o.policy.role_bytes},{"--retained-bytes",&o.policy.retained_bytes},{"--source-bytes",&o.source_bytes},{"--output-bytes",&o.output_bytes},
  {"--checkpoint-work",&o.policy.max_work},{"--aggregate-bytes",&o.policy.aggregate_bytes},
  {"--max-nodes",&o.nodes},{"--max-edges",&o.edges},{"--chart-states",&o.policy.chart.max_states},
  {"--chart-combinations",&o.policy.chart.max_combinations},{"--chart-patterns",&o.policy.chart.max_patterns},
  {"--soft-work",&o.soft_work},{"--soft-peak",&o.soft_peak},{"--selected",&o.selected},{"--outcomes",&o.outcomes}};
 for(int i=1;i<argc;++i){
  if(i+1==argc)return false;
  if(!strcmp(argv[i],"--source")||!strcmp(argv[i],"--output")){
   auto& slot=!strcmp(argv[i],"--source")?o.source:o.output;if(slot||!argv[i+1][0])return false;slot=argv[++i];continue;
  }
  bool found{};for(auto& f:flags)if(!strcmp(argv[i],f.name)){found=true;if(!number(argv[++i],*f.value))return false;break;}
  if(!found)return false;
 }
 return o.source!=nullptr&&o.selected<=native_chart_part_capacity&&o.outcomes<=native_context_max_outcomes;
}
bool load_source(const probe_options& o,memory_budget& memory,graph& source,uint64_t& bytes,error& err){
 FILE* f=fopen(o.source,"rb");if(!f)return fail(err,errc::io,0,"open source failed");
 if(fseeko(f,0,SEEK_END)){fclose(f);return fail(err,errc::io,0,"seek source failed");}
 const auto n=ftello(f);if(n<=0||uint64_t(n)>__SIZE_MAX__||uint64_t(n)>o.source_bytes){fclose(f);return fail(err,errc::resource_limit,0,"source file exceeds finite input allowance");}
 if(fseeko(f,0,SEEK_SET)){fclose(f);return fail(err,errc::io,0,"rewind source failed");}
 // Reader storage and loading coexist under the SAME finite Source provider;
 // the reader retires before the checkpoint, which borrows only the graph.
 buffer<uint8_t> input{memory,true};if(!input.resize(size_t(n),err)){fclose(f);return false;}
 const auto got=fread(input.data(),1,input.size(),f);const bool read_ok=got==input.size()&&!ferror(f),closed=fclose(f)==0;
 if(!read_ok||!closed)return fail(err,errc::io,got,"read source failed");
 bytes=input.size();load_options limits{.memory=&memory};limits.max_nodes=o.nodes;limits.max_edges=o.edges;limits.max_native_clade_work=o.policy.max_work;
 return load_native({input.data(),input.size()},limits,source,err)&&finalize_graph(source,limits,err);
}
void metric(const char* name,uint64_t value){printf(" %s=%llu",name,u(value));}
void optional(const char* name,bool available,uint64_t value){printf(" %s=",name);if(available)printf("%llu",u(value));else printf("unavailable");}
void budget(const char* name,const native_enrichment_feedback_budget& b){
 printf("probe_budget role=%s",name);metric("limit",b.limit_bytes);metric("current",b.current_bytes);metric("peak",b.peak_bytes);metric("scratch_peak",b.scratch_peak_bytes);metric("copies",b.copy_bytes);metric("allocations",b.allocations);puts("");
}
void checkpoint_report(bool ok,const native_enrichment_checkpoint_report& r){
 printf("probe_checkpoint");metric("accepted",ok);metric("generation",r.generation);metric("status",unsigned(r.status));metric("stage",unsigned(r.stage));metric("attempted",r.attempted);metric("cost_complete",r.cost_complete);metric("censored",r.censored);metric("cancelled",r.cancelled);metric("price_complete",r.price_complete);metric("frontiers_complete",r.frontiers_complete);metric("chart_initialized",r.chart.initialized);metric("chart_completed",r.chart.completed);metric("chart_optimal",r.chart.optimal);metric("problem",unsigned(r.problem.code));metric("publication_problem",unsigned(r.publication_error.code));puts("");
 printf("probe_value scope=actual_whole_Source_generation");metric("source_nodes",r.source_nodes);metric("source_edges",r.source_edges);metric("source_columns",r.source_columns);metric("family_value_available",r.family_value_available);metric("family_value_exact",r.family_value_exact);metric("lower_bound_available",r.family_lower_bound_available);metric("published",r.published);metric("whole_verified",r.whole_verified);metric("family_member_verified",r.family_member_verified);optional("family_value",r.family_value_available,r.chart.best_score);optional("lower_bound",r.family_lower_bound_available,r.chart.lower_bound);optional("whole_total",r.published&&r.whole_verified,r.whole_total);optional("actual_ua",r.published&&r.whole_verified,r.actual_ua);puts("");
 printf("probe_cost");metric("metered_work",r.metered_work);metric("price_work",r.price.work);metric("chart_work",r.chart.work);metric("frontier_work",r.frontiers.work);metric("map_work",r.map_work);metric("publication_work",r.publication_work);metric("assignment_node_cells",r.assignment.node_site_cells);metric("assignment_edge_cells",r.assignment.edge_site_cells);metric("verification_node_cells",r.verification.node_site_cells);metric("verification_edge_cells",r.verification.edge_site_cells);metric("reserved_bytes",r.reserved_bytes);metric("private_peak_bytes",r.private_peak_bytes);metric("private_copy_bytes",r.private_copy_bytes);metric("copy_saturated",r.copy_counter_saturated);metric("total_ns",r.total_ns);metric("preparation_ns",r.preparation_ns);metric("solve_ns",r.solve_ns);metric("emission_ns",r.emission_ns);metric("embedding_ns",r.embedding_ns);metric("publication_ns",r.publication_ns);metric("map_ns",r.map_ns);puts("");
 printf("probe_chart");metric("combinations",r.chart.combinations);metric("states",r.chart.states);metric("patterns",r.chart.patterns);metric("completed_nodes",r.chart.completed_nodes);metric("bound_patterns",r.chart.bound_patterns_completed);metric("relaxed_complete",r.chart.relaxation_complete);metric("raw_closure_gap_diagnostic",r.chart.closure_gap);metric("observed_frontier_rows",r.frontiers.frontier_rows);metric("observed_max_frontier",r.frontiers.max_frontier_rows);metric("raw_root_derivations",r.price.root_derivations.value);metric("root_derivations_capped",r.price.root_derivations.capped);puts(" derivations_are_topology_count=0");
 budget("owner",r.owner);budget("scratch",r.scratch);budget("working",r.working);budget("raw",r.raw);budget("output",r.output);
 printf("probe_coexistence is_rss=0");metric("source_current",r.source_provider_current_bytes);metric("source_historical_peak",r.source_provider_peak_bytes);metric("caller_known",r.caller_held_bytes_known);metric("caller_held",r.caller_held_bytes);metric("observed_provider_peak",r.coexistence_observed_peak_bytes);puts("");
}
bool show_decision(const char* mode,native_enrichment_feedback_mode selected,const probe_options& o,const graph& source,const native_enrichment_checkpoint_report& report){
 native_enrichment_feedback_policy policy{};policy.mode=selected;policy.checkpoint=o.policy;policy.max_checkpoints=1;policy.max_total_work=o.policy.max_work;policy.work_soft_limit=o.soft_work;policy.peak_soft_limit=o.soft_peak;
 native_enrichment_feedback_input input{};input.candidate_generation=1;input.source_nodes=input.candidate_nodes=source.nodes.size();input.source_edges=input.candidate_edges=source.edges.size();input.next_seed=1;
 // Equality0==0 models only a neutral heuristic. It is NOT a supplied score,
 // baseline or scientific/ownership receipt. No producer/search is invoked.
 input.before_best=input.candidate_best=0;
 native_enrichment_round_policy next{};next.targets.max_targets=next.selection.max_selected=o.selected;next.context.outcomes.max_count=o.outcomes;next.retained_enrichment.portfolio.region.enrichment.outcomes.max_count=o.outcomes;
 native_enrichment_feedback_decision d{};error err{};const bool ok=decide_native_enrichment_feedback(policy,report,input,next,d,err);
 printf("probe_decision mode=%s input_model=same_Source neutral_equality_heuristic=1 baseline_scalar_trusted=0",mode);metric("captured_selected",o.selected);metric("captured_outcomes",o.outcomes);metric("accepted",ok);metric("reason",unsigned(d.reason));metric("current",d.current);metric("cost_available",d.cost_available);metric("estimate_available",d.estimate_available);metric("estimate_uncertain",d.estimate_uncertain);metric("pressure",d.pressure);metric("steered",d.steered);metric("defer_neutral",d.defer_neutral);metric("spend_neutral",d.spend_neutral_exploration);metric("next_selected",d.next_selected);metric("next_outcomes",d.next_outcomes);metric("next_seed",d.next_seed);optional("estimated_work",d.estimate_available,d.estimated_work);optional("estimated_peak",d.estimate_available,d.estimated_peak_bytes);metric("problem",unsigned(err.code));puts("");return ok;
}
} // namespace
int main(int argc,char** argv){
 using namespace ogi_phylo;
 setvbuf(stdout,nullptr,_IOLBF,0);
 if(argc==2&&!strcmp(argv[1],"--help")){usage();return 0;}
 probe_options o;if(!parse_probe(argc,argv,o)){usage();return 2;}
 o.policy.price.max_nodes=o.policy.chart.max_nodes=o.nodes;o.policy.price.max_edges=o.policy.chart.max_edges=o.edges;o.policy.frontiers.max_nodes=o.nodes;
 // No other caller-owned providers hold allocations during this standalone
 // checkpoint. This formal provider observation is not a process-RSS claim.
 o.policy.caller_held_bytes_known=true;o.policy.caller_held_bytes=0;
 printf("probe_config generation=1");metric("whole_output_requested",o.output!=nullptr);metric("chart_work",o.policy.chart.max_work);metric("chart_bytes",o.policy.chart_bytes);metric("role_bytes",o.policy.role_bytes);metric("source_bytes",o.source_bytes);metric("output_bytes",o.output_bytes);metric("checkpoint_work",o.policy.max_work);metric("aggregate_bytes",o.policy.aggregate_bytes);metric("retained_bytes",o.policy.retained_bytes);metric("max_nodes",o.nodes);metric("max_edges",o.edges);metric("chart_states",o.policy.chart.max_states);metric("chart_combinations",o.policy.chart.max_combinations);metric("chart_patterns",o.policy.chart.max_patterns);metric("soft_work",o.soft_work);metric("soft_peak",o.soft_peak);metric("selected",o.selected);metric("outcomes",o.outcomes);puts("");
 memory_budget source_memory{o.source_bytes},output_memory{o.output_bytes};graph source,whole;error err{};uint64_t input_bytes{};const auto began=clock_ns();
 if(!load_source(o,source_memory,source,input_bytes,err)){fprintf(stderr,"probe_load failed code=%u offset=%llu message=%s\n",unsigned(err.code),u(err.offset),err.message);return 1;}
 printf("probe_load");metric("bytes",input_bytes);metric("nodes",source.nodes.size());metric("edges",source.edges.size());metric("columns",source.reference_sequence.size);metric("provider_current",source_memory.current());metric("provider_historical_peak",source_memory.peak());metric("total_ns",clock_ns()-began);puts("");
 load_options output_limits{.memory=&output_memory};output_limits.max_nodes=o.nodes;output_limits.max_edges=o.edges;
 native_enrichment_checkpoint_report report{};const bool ok=checkpoint_native_enrichment_source(source,1,o.output?&whole:nullptr,o.output?&output_limits:nullptr,o.policy,report,err);checkpoint_report(ok,report);
 const bool observed=show_decision("observe",native_enrichment_feedback_mode::observe,o,source,report),steered=show_decision("steer",native_enrichment_feedback_mode::steer,o,source,report);
 bool saved{};
 if(o.output&&ok&&report.published&&report.whole_verified&&report.family_member_verified){
  memory_budget writer{o.policy.role_bytes};native_save_metrics m{};
  if(!save_native(whole,o.output,writer,err,m)){fprintf(stderr,"probe_save failed code=%u message=%s\n",unsigned(err.code),err.message);return 1;}
  saved=true;printf("probe_save");metric("bytes",m.bytes_written);metric("calls",m.write_calls);metric("writer_peak",writer.peak());metric("total_ns",m.total_ns);puts("");
 }
 printf("probe_output");metric("requested",o.output!=nullptr);metric("saved",saved);puts("");
 if(!ok)fprintf(stderr,"probe_checkpoint failed code=%u offset=%llu message=%s\n",unsigned(err.code),u(err.offset),err.message);
 return ok&&observed&&steered?0:1;
}
