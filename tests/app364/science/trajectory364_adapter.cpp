// Independent App364 acquisition original; completed App363 restore/checkpoint glue reused.
// Author has not compiled or executed this source. Root owns the native lane.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
using U = unsigned long long;
static constexpr uint64_t absent=__UINT64_MAX__,work_cap=10000000000ULL;
struct named_port {char role{};uint64_t first{},count{};};
struct experiment {uint64_t leaves{},sites{},classes{},minimum{},maximum{},ports{},names{};named_port port[8]{};char name[64][1024]{};};
static int problem(const char* phase,const error& e) {
  fprintf(stderr,"phase=%s code=%u offset=%llu message=%s\n",phase,unsigned(e.code),U(e.offset),e.message);return 1;
}
static bool reject(error& e,const char* text) {return fail(e,errc::invalid_graph,0,text);}
static void begin(const char* phase) {printf("{\"phase\":\"%s\"",phase);}
static void number(const char* key,uint64_t n) {printf(",\"%s\":%llu",key,U(n));}
static void end() {puts("}");}
static bool filename(char* output,const char* directory,const char* name,error& e) {
  const int n=snprintf(output,4096,"%s/%s",directory,name);return (n>=0&&n<4096)||reject(e,"science output path too long");
}
static bool read_plan(const char* path,experiment& x) {
  FILE* f=fopen(path,"rb");if(!f)return false;U version{},leaves{},sites{},classes{},minimum{},maximum{},ports{};
  bool ok=fscanf(f,"APP364_PLAN %llu %llu %llu %llu %llu %llu %llu\n",&version,&leaves,&sites,&classes,&minimum,&maximum,&ports)==7;
  ok=ok&&version==1&&leaves==597&&sites==29903&&classes==1110&&minimum==8&&maximum==9&&ports>0&&ports<=8;
  x.leaves=leaves;x.sites=sites;x.classes=classes;x.minimum=minimum;x.maximum=maximum;x.ports=ports;
  for(uint64_t i=0;ok&&i<x.ports;++i) {
    char role{};U count{};ok=fscanf(f,"%c %llu\n",&role,&count)==2&&(role=='M'||role=='O')&&count>0&&count<=64-x.names;
    x.port[i]={role,x.names,count};
    for(uint64_t j=0;ok&&j<count;++j) {char* name=x.name[x.names++];ok=fgets(name,1024,f)!=nullptr;const size_t n=strlen(name);ok=ok&&n>1&&name[n-1]=='\n';if(ok)name[n-1]=0;}
  }
  ok=ok&&fgetc(f)==EOF;fclose(f);return ok;
}
static workspace_options options() {
  workspace_options o{};o.workers=1;o.storage=storage_backend::chain;o.aggregate_bytes=uint64_t{2}<<30;
  o.controller_bytes=o.seed_bytes=o.working_bytes=o.merge_bytes=o.score_bytes=o.output_bytes=uint64_t{64}<<20;
  o.max_search_nodes=4096;o.max_search_leaves=2048;o.max_active_sites=1000000;o.tile_sites=64;o.max_node_site_work=work_cap;return o;
}
static rs_local_spr_search_limits policy(uint32_t workers,bool factor) {
  rs_local_spr_search_limits p{};p.local.kernel.work={work_cap};p.local.kernel.max_classes=1000000;p.local.kernel.tile_classes=64;
  p.local.max_nodes=23;p.local.max_moves=512;p.local.max_trials=512;p.local.workers=workers;p.local.factor_invariant_patterns=factor;
  p.starts=2;p.max_sweeps=3;p.perturbations=1;p.max_keys=32;p.max_donors=2;return p;
}
static bool equal(byte_view a,const char* b) {return a.size==strlen(b)&&!memcmp(a.data,b,a.size);}
static bool resolve(const rs_fold& fold,const experiment& x,rs_conditional_port_spec (&ports)[8],error& e) {
  for(uint64_t p=0;p<x.ports;++p) {
    const auto& wanted=x.port[p];uint64_t found=absent;
    for(uint64_t id=0;id<fold.node_count();++id) {
      const auto* node=fold.node(id);if(!node||node->clade.count!=wanted.count)continue;
      auto cursor=fold.begin_clade(id);uint64_t rank{},seen{};bool matches=true;
      while(fold.next_clade(cursor,rank)) {bool member=false;for(uint64_t j=0;j<wanted.count;++j)if(equal(fold.name(rank),x.name[wanted.first+j]))member=true;matches=matches&&member;++seen;}
      if(matches&&seen==wanted.count) {if(found!=absent)return reject(e,"duplicate exact PLAN member set");found=id;}
    }
    if(found==absent)return reject(e,"exact PLAN member set absent");
    ports[p]={};ports[p].carrier_cut=found;ports[p].role=wanted.role=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;
  }
  return true;
}
static bool load_pair(workspace& w,const experiment& x,const char* bank_path,const char* builder_path,
                      rs_part_bank_handle& bank,rs_conditional_chart_builder_handle& builder,error& e) {
  rs_checkpoint_limits b{};b.work={work_cap};b.max_output_bytes=uint64_t{1}<<30;
  resident_rs_part_bank_restore_report restored{};auto started=clock_ns();
  if(!w.restore_rs_part_bank("bank",bank_path,b,bank,restored,e))return false;
  begin("bank_restore");number("work",restored.work);number("version",restored.after.version);number("donors",restored.after.donor_count);number("elapsed_ns",clock_ns()-started);end();
  rs_fold_handle alias{};resident_rs_bank_carrier_report shared{};
  if(!w.share_rs_part_bank_carrier("restored_actual_carrier",bank,alias,shared,e))return false;
  const rs_fold* f=w.rs_fold_view(alias,e);if(!f)return false;
  if(f->observations().leaf_count()!=x.leaves||f->observations().site_count()!=x.sites||f->observations().class_count()!=x.classes)return reject(e,"full-pattern input geometry differs");
  rs_conditional_port_spec ports[8]{};if(!resolve(*f,x,ports,e))return false;
  rs_chart_persistence_limits ordinary{};ordinary.work={work_cap};resident_rs_conditional_persistence_report restored_builder{};started=clock_ns();
  if(!w.restore_rs_conditional_chart_builder("builder",bank,ports,size_t(x.ports),{x.minimum,x.maximum},builder_path,ordinary,builder,restored_builder,e))return false;
  begin("builder_restore");number("work",restored_builder.persistence.work);number("integrity_checked",restored_builder.persistence.integrity_checked);
  number("snapshot_matched",restored_builder.persistence.snapshot_matched);number("restored",restored_builder.persistence.restored);number("bytes",restored_builder.persistence.bytes);
  number("io_peak_bytes",restored_builder.io.peak_bytes);number("elapsed_ns",clock_ns()-started);end();
  if(!restored_builder.persistence.integrity_checked||!restored_builder.persistence.snapshot_matched||!restored_builder.persistence.restored)return reject(e,"ordinary pair failed exact restore gates");
  return w.drop_rs_fold(alias,e);
}
static bool checkpoint(workspace& w,const experiment& x,rs_part_bank_handle bank,rs_conditional_chart_builder_handle builder,
                       rs_fold_handle result,const char* directory,error& e) {
  const rs_fold* f=w.rs_fold_view(result,e);if(!f)return false;rs_conditional_port_spec ports[8]{};if(!resolve(*f,x,ports,e))return false;
  begin("final_PLAN");number("ports",x.ports);end();
  for(uint64_t i=0;i<x.ports;++i) {
    rs_conditional_port_metrics p{};if(!w.inspect_rs_conditional_chart_builder_port(builder,i,p,e))return false;
    if(p.carrier_cut!=ports[i].carrier_cut||p.role!=ports[i].role||p.leaves!=x.port[i].count)return reject(e,"final marked PLAN differs");
    begin("final_port");number("ordinal",i);number("role",uint64_t(p.role));number("leaves",p.leaves);number("preorder",p.carrier_preorder);number("family_revision",p.family_revision);number("compiled_revision",p.compiled_revision);end();
  }
  char path[4096]{};rs_checkpoint_limits b{};b.work={work_cap};b.max_output_bytes=uint64_t{1}<<30;
  resident_rs_part_bank_checkpoint_report saved_bank{};auto started=clock_ns();
  if(!filename(path,directory,"final.bank",e)||!w.checkpoint_rs_part_bank(bank,path,b,saved_bank,e))return false;
  begin("bank_checkpoint");number("work",saved_bank.work);number("bytes",saved_bank.wire_bytes);number("elapsed_ns",clock_ns()-started);end();
  rs_chart_persistence_limits ordinary{};ordinary.work={work_cap};resident_rs_conditional_persistence_report saved_builder{};started=clock_ns();
  if(!filename(path,directory,"final.builder",e)||!w.checkpoint_rs_conditional_chart_builder(builder,path,ordinary,saved_builder,e))return false;
  begin("builder_checkpoint");number("work",saved_builder.persistence.work);number("bytes",saved_builder.persistence.bytes);number("elapsed_ns",clock_ns()-started);end();
  if(!w.drop_rs_conditional_chart_builder(builder,e)||!w.retire_rs_part_bank(bank,e))return false;
  resident_rs_checkpoint_report saved{};started=clock_ns();
  if(!filename(path,directory,"final.pb",e)||!w.rs_checkpoint(result,path,b,saved,e))return false;
  begin("owned_checkpoint_after_domain_retirement");number("work",saved.checkpoint.work);number("verified",saved.checkpoint.verified);number("total",saved.checkpoint.source_score.score);
  number("ua",saved.checkpoint.source_score.ua_score);number("reload_total",saved.checkpoint.reload_score.score);number("reload_ua",saved.checkpoint.reload_score.ua_score);number("classes",saved.checkpoint.classes);number("elapsed_ns",clock_ns()-started);end();
  if(!saved.checkpoint.verified||!w.drop_rs_fold(result,e))return false;
  begin("published_handles_retired");number("bank",1);number("builder",1);number("output",1);end();return true;
}
static void budget(const char* role,const resident_sample_budget& b) {
  begin("trajectory_budget");printf(",\"role\":\"%s\"",role);number("limit_bytes",b.limit_bytes);number("current_bytes",b.current_bytes);number("peak_bytes",b.peak_bytes);
  number("scratch_peak_bytes",b.scratch_peak_bytes);number("allocations",b.allocations);number("tracked_copy_bytes",b.tracked_copy_bytes);end();
}
static void execution(uint64_t ordinal,const rs_spr_execution_metrics& r) {
  begin("locus_execution");number("ordinal",ordinal);
#define N(x) number(#x,uint64_t(r.x))
  N(workers_requested);N(workers_used);N(lanes_peak);N(parallel_tiles);N(serial_tiles);N(serial_tail_tiles);
  N(submitted);N(succeeded);N(failed);N(peak_active_jobs);N(planning_work);N(kernel_work);N(reduction_work);
  N(scratch_peak_bytes);N(runtime_control_bytes);N(runtime_stack_bytes);N(joins);N(drains);N(total_ns);
  N(attempted);N(prepared);N(completed);N(cancelled);N(serial_fallback);N(joined);N(drained);
#undef N
  end();
}
static void patterns(uint64_t ordinal,const rs_local_spr_pattern_metrics& r) {
  begin("locus_patterns");number("ordinal",ordinal);printf(",\"snapshot_scope\":\"actual_preparation\"");
#define N(x) number(#x,uint64_t(r.x))
  N(classes);N(active_classes);N(invariant_classes);N(constant_total);
  N(classification_work);N(mask_reads);N(copy_bytes);N(capacity_bytes);N(numeric_tile_classes);
  N(enabled);N(prepared);N(reused);N(cancelled);
#undef N
  end();
}
static void trajectory_row(const resident_rs_locus_trajectory_report& r) {
  begin("trajectory");
#define N(x) number(#x,uint64_t(r.x))
  N(outcome);N(stop);N(work);N(seed_work);N(index_work);N(selector_work);N(locus_work);N(final_work);N(publication_work);N(final_reserve);
  N(loci_attempted);N(loci_committed);N(loci_completed);N(loci_published);N(moves_scored);N(donors_staged);N(donors_published);N(adoptions_staged);N(adoptions_published);
  N(seed_reuses);N(context_reuses);N(index_rebuilds);N(score);N(ua_score);N(initial_rng_state);N(attempted_rng_state);N(private_rng_state);N(next_rng_state);
  N(published);N(domains_committed);N(requested_prefix_completed);N(no_eligible);N(cancelled);N(total_ns);N(reserved_bytes);
#undef N
  number("seed_verified",r.seed_verification.completed);number("final_verified",r.final_verification.completed);number("max_work",r.limits.search.local.kernel.work.max_work);
  number("locus_limit_stop",r.stop==rs_locus_trajectory_stop::locus_limit);number("global_search_complete",0);number("report_bytes",sizeof(r));end();
  budget("index",r.index);budget("context_owner",r.context_owner);budget("local_owner",r.owner);budget("scratch",r.scratch);budget("control",r.control);
  budget("query",r.query);budget("output",r.output);budget("bank_controller",r.bank_controller);budget("domain",r.domain);
  for(uint64_t i=0;i<r.loci_attempted;++i) {
    const auto& p=r.locus[i];begin("selected_locus");number("ordinal",p.ordinal);number("canonical_ordinal",p.selection.selected_ordinal);
    number("min_leaf",p.anchor_min_leaf);number("anchor_leaves",p.selection.part_leaves);number("slot",p.slot);number("local_seed",p.selection.final_rng_state);
    number("initial_rng",p.initial_rng_state);number("attempted_rng",p.attempted_rng_state);number("next_rng",p.next_rng_state);
    number("attempted",p.attempted);number("committed",p.committed);number("completed",p.completed);number("adopted",p.adopted);number("outcome",uint64_t(p.outcome));number("local_stop",uint64_t(p.local_stop));
    number("raw_eligible_loci",p.selection.raw_eligible_loci);number("eligible_loci",p.selection.eligible_loci);number("metadata_excluded_loci",p.selection.metadata_excluded_loci);
    number("admitted_slots",p.selection.admitted_slots);number("metadata_excluded_slots",p.selection.metadata_excluded_slots);number("selection_prepared",p.selection.prepared);
    number("max_child_leaves",p.selection.max_child_leaves);number("max_child_nodes",p.selection.max_child_nodes);
    number("bank_before",p.bank_before);number("bank_after",p.bank_after);number("builder_before",p.builder_before);number("builder_after",p.builder_after);
    number("work",p.work);number("index_work",p.index_work);number("round_work",p.round_work);number("context_work",p.context_work);number("preparation_work",p.preparation_work);number("search_work",p.search_work);
    number("bank_work",p.bank_work);number("builder_work",p.builder_work);number("mapping_work",p.mapping_work);number("rebase_work",p.rebase_work);number("refresh_work",p.refresh_work);number("verification_work",p.verification_work);
    number("moves",p.moves_scored);number("starts_finished",p.starts_finished);number("donors",p.donors_staged);number("logical_sources_added",p.logical_sources_added);
    number("score",p.score);number("ua",p.ua_score);number("seed_reused",p.seed_reused);number("context_reused",p.context_reused);number("no_eligible",p.no_eligible);end();
    patterns(i,p.patterns);execution(i,p.execution);
  }
}
static int acquire(const experiment& x,const char* bank_path,const char* builder_path,const char* directory,uint32_t workers,bool factor) {
  memory_budget main{uint64_t{512}<<20};int result{};const auto end_to_end=clock_ns();
  {workspace w{main,options()};error e{};auto run=[&]()->int {
    rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};const auto preparation_start=clock_ns();
    if(!load_pair(w,x,bank_path,builder_path,bank,builder,e))return problem("restore_actual_pair",e);
    begin("pair_preparation_wall");number("elapsed_ns",clock_ns()-preparation_start);end();
    rs_locus_trajectory_limits limits{};limits.search=policy(workers,factor);limits.max_loci=2;rs_fold_handle output{};resident_rs_locus_trajectory_report r{};
    begin("policy");number("factor_invariant_patterns",factor);number("workers",workers);number("configured_tile",64);
    number("seed",19);number("starts",2);number("max_loci",2);number("max_sweeps",3);number("perturbations",1);
    number("max_nodes",23);number("max_moves",512);number("max_trials",512);number("max_keys",32);number("max_donors",2);number("max_work",work_cap);
    number("main_limit_bytes",uint64_t{512}<<20);number("aggregate_limit_bytes",uint64_t{2}<<30);
    number("role_limit_bytes",uint64_t{64}<<20);number("max_classes",1000000);
    number("pattern_report_bytes",sizeof(rs_local_spr_pattern_metrics));number("locus_report_bytes",sizeof(rs_locus_trajectory_locus_metrics));
    number("trajectory_report_bytes",sizeof(r));end();
    const rs_local_spr_outcome call_outcome=w.create_rs_locus_trajectory("trajectory",builder,19,limits,output,r,e);
    const bool call_accepted=call_outcome!=rs_local_spr_outcome::unavailable&&call_outcome==r.outcome;
    begin("trajectory_call");number("call_outcome",uint64_t(call_outcome));number("unavailable",call_outcome==rs_local_spr_outcome::unavailable);
    number("matches_report",call_outcome==r.outcome);number("error_code",uint64_t(e.code));number("error_offset",e.offset);end();
    if(!call_accepted)problem("trajectory_call_return",e); // Preserve the actual diagnostic before checkpoints can change e.
    trajectory_row(r);
    const bool complete=call_accepted&&r.published&&r.domains_committed&&r.seed_verification.completed&&r.final_verification.completed&&r.requested_prefix_completed&&
       r.loci_attempted==2&&r.loci_committed==2&&r.loci_completed==2&&r.loci_published==2&&r.stop==rs_locus_trajectory_stop::locus_limit&&!r.cancelled;
    // Published verified clipped prefixes are retained too. The host captures
    // all three arms and plans fresh gates before rejecting an incomplete run.
    if(!r.published||!r.domains_committed||!r.seed_verification.completed||!r.final_verification.completed)
      return problem("unpublished_or_unverified_trajectory",e);
    // The host performs arbitrary-precision exact phase sums and execution checks.
    if(!checkpoint(w,x,bank,builder,output,directory,e))return problem("trajectory_checkpoint",e);
    begin("published_boundary");number("next_rng",r.next_rng_state);number("loci",r.loci_published);number("total",r.score);number("ua",r.ua_score);end();
    if(!call_accepted)return 1;
    if(!complete)return problem("complete_bounded_prefix",(reject(e,"two-locus prefix incomplete; actual published prefix preserved"),e));
    return 0;
  };result=run();}
  begin("workspace_destroyed");number("main_current_bytes",main.current());number("main_peak_bytes",main.peak());number("main_copy_bytes",main.tracked_copy_bytes());number("native_end_to_end_ns",clock_ns()-end_to_end);number("result",result);end();return result||main.current()?1:0;
}
int main(int argc,char** argv) {
  setvbuf(stdout,nullptr,_IONBF,0);experiment x{};
  if(argc!=7||!read_plan(argv[3],x)){fputs("usage: trajectory364_adapter BANK CB2 PLAN OUTDIR WORKERS FACTOR_0_OR_1\n",stderr);return 2;}
  char* tail{};const auto workers=strtoull(argv[5],&tail,10);if(!tail||*tail||(workers!=1&&workers!=4))return 2;
  if(strcmp(argv[6],"0")&&strcmp(argv[6],"1"))return 2;
  const bool factor=argv[6][0]=='1';if(!factor&&workers!=1)return 2;
  return acquire(x,argv[1],argv[2],argv[4],uint32_t(workers),factor);
}
