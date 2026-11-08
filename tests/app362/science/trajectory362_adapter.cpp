// Independently authored from the curated C330 public packet and completed
// 04a4047/C327-C329 interfaces. Root alone compiles and executes this adapter.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
using U = unsigned long long;
static constexpr uint64_t absent = __UINT64_MAX__;
struct named_port { char role{}; uint64_t first{}, count{}; };
struct experiment {
  uint64_t leaves{}, sites{}, classes{}, minimum{}, maximum{}, ports{}, names{};
  named_port port[8]{};
  char name[64][1024]{};
};
struct expected_locus {
  uint64_t ordinal{}, canonical{}, min_leaf{}, anchor_leaves{}, slot{}, seed{}, next{}, attempted{};
  uint64_t outcome{}, stop{}, completed{}, adopted{}, moves{}, donors{}, score{}, ua{};
  uint64_t max_child_leaves{}, max_child_nodes{}, round_work{}, context_work{}, preparation_work{}, search_work{};
  uint64_t bank_work{}, builder_work{}, mapping_work{}, rebase_work{}, refresh_work{}, verification_work{};
  uint64_t seed_reused{}, context_reused{};
};
static int problem(const char* phase, const error& e) {
  fprintf(stderr,"phase=%s code=%u offset=%llu message=%s\n",phase,unsigned(e.code),U(e.offset),e.message);
  return 1;
}
static bool reject(error& e,const char* text) { return fail(e,errc::invalid_graph,0,text); }
static void begin(const char* phase) { printf("{\"phase\":\"%s\"",phase); }
static void number(const char* name,uint64_t n) { printf(",\"%s\":%llu",name,U(n)); }
static void difference(const char* name,uint64_t explicit_work,uint64_t trajectory_work) {
  printf(",\"%s\":%s%llu",name,explicit_work<trajectory_work?"-":"",
      U(explicit_work<trajectory_work?trajectory_work-explicit_work:explicit_work-trajectory_work));
}
static bool checked_residual(uint64_t total,const uint64_t* phases,size_t count,uint64_t& residual) {
  residual=total;
  for(size_t i=0;i<count;++i) {if(phases[i]>residual){residual=0;return false;}residual-=phases[i];}
  return true;
}
static void end() { puts("}"); }
static void budget(const char* role,const resident_sample_budget& b) {
  begin("trajectory_budget");printf(",\"role\":\"%s\"",role);number("limit_bytes",b.limit_bytes);
  number("current_bytes",b.current_bytes);number("peak_bytes",b.peak_bytes);number("scratch_peak_bytes",b.scratch_peak_bytes);
  number("allocations",b.allocations);number("tracked_copy_bytes",b.tracked_copy_bytes);end();
}
static bool filename(char* output,const char* directory,const char* name,error& e) {
  const int n=snprintf(output,4096,"%s/%s",directory,name);
  return (n>=0&&n<4096)||reject(e,"science output path too long");
}
static bool read_plan(const char* path,experiment& x) {
  FILE* f=fopen(path,"rb"); if(!f)return false;
  U version{},leaves{},sites{},classes{},minimum{},maximum{},ports{};
  bool ok=fscanf(f,"APP362_PLAN %llu %llu %llu %llu %llu %llu %llu\n",&version,&leaves,&sites,&classes,&minimum,&maximum,&ports)==7;
  ok=ok&&version==1&&ports>0&&ports<=8&&minimum<=maximum;
  x.leaves=leaves;x.sites=sites;x.classes=classes;x.minimum=minimum;x.maximum=maximum;x.ports=ports;
  for(uint64_t i=0;ok&&i<x.ports;++i) {
    char role{};U count{};ok=fscanf(f,"%c %llu\n",&role,&count)==2&&(role=='M'||role=='O')&&count>0&&count<=64-x.names;
    x.port[i]={role,x.names,count};
    for(uint64_t j=0;ok&&j<count;++j) {
      char* name=x.name[x.names++];ok=fgets(name,1024,f)!=nullptr;
      const size_t n=strlen(name);ok=ok&&n>1&&name[n-1]=='\n';if(ok)name[n-1]=0;
    }
  }
  ok=ok&&fgetc(f)==EOF;fclose(f);return ok;
}
static uint64_t cap(const experiment& x) { return x.classes==1110?10000000000ULL:300000000000ULL; }
static workspace_options options(const experiment& x) {
  workspace_options o{};o.workers=1;o.storage=storage_backend::chain;
  const bool small=x.classes==1110; const uint64_t role=small?(uint64_t{64}<<20):(uint64_t{512}<<20);
  o.aggregate_bytes=small?(uint64_t{2}<<30):(uint64_t{16}<<30);
  o.controller_bytes=o.seed_bytes=o.working_bytes=o.merge_bytes=role;
  o.score_bytes=o.output_bytes=small?role:(uint64_t{1}<<30);
  o.max_search_nodes=small?4096:100000;o.max_search_leaves=small?2048:40000;
  o.max_active_sites=1000000;o.tile_sites=64;o.max_node_site_work=cap(x);return o;
}
static rs_local_spr_search_limits policy(const experiment& x,uint64_t starts) {
  rs_local_spr_search_limits p{};p.local.kernel.work={cap(x)};p.local.kernel.max_classes=1000000;p.local.kernel.tile_classes=64;
  p.local.max_nodes=23;p.local.max_moves=512;p.local.max_trials=512;
  p.starts=starts;p.max_sweeps=3;p.perturbations=1;p.max_keys=32;p.max_donors=2;return p;
}
static bool equal(byte_view a,const char* b) { return a.size==strlen(b)&&!memcmp(a.data,b,a.size); }
static bool resolve(const rs_fold& fold,const experiment& x,rs_conditional_port_spec (&ports)[8],error& e) {
  for(uint64_t p=0;p<x.ports;++p) {
    const auto& wanted=x.port[p];uint64_t found=absent;
    for(uint64_t id=0;id<fold.node_count();++id) {
      const auto* node=fold.node(id);if(!node||node->clade.count!=wanted.count)continue;
      auto cursor=fold.begin_clade(id);uint64_t rank{},seen{};bool matches=true;
      while(fold.next_clade(cursor,rank)) {
        bool member=false;for(uint64_t j=0;j<wanted.count;++j)if(equal(fold.name(rank),x.name[wanted.first+j]))member=true;
        matches=matches&&member;++seen;
      }
      if(matches&&seen==wanted.count) { if(found!=absent)return reject(e,"duplicate exact PLAN member set");found=id; }
    }
    if(found==absent)return reject(e,"exact PLAN member set absent");
    ports[p]={};ports[p].carrier_cut=found;ports[p].role=wanted.role=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;
  }
  return true;
}
static bool load_pair(workspace& w,const experiment& x,const char* bank_path,const char* builder_path,
                      rs_part_bank_handle& bank,rs_conditional_chart_builder_handle& builder,error& e) {
  rs_checkpoint_limits b{};b.work={cap(x)};b.max_output_bytes=uint64_t{1}<<30;
  resident_rs_part_bank_restore_report restored{};auto started=clock_ns();
  if(!w.restore_rs_part_bank("bank",bank_path,b,bank,restored,e))return false;
  begin("bank_restore");number("work",restored.work);number("version",restored.after.version);number("donors",restored.after.donor_count);number("elapsed_ns",clock_ns()-started);end();
  rs_fold_handle alias{};resident_rs_bank_carrier_report shared{};
  if(!w.share_rs_part_bank_carrier("restored_actual_carrier",bank,alias,shared,e))return false;
  const rs_fold* f=w.rs_fold_view(alias,e);if(!f)return false;
  if(f->observations().leaf_count()!=x.leaves||f->observations().site_count()!=x.sites||f->observations().class_count()!=x.classes)
    return reject(e,"all-pattern input geometry differs");
  rs_conditional_port_spec ports[8]{};if(!resolve(*f,x,ports,e))return false;
  rs_chart_persistence_limits ordinary{};ordinary.work={cap(x)};
  resident_rs_conditional_persistence_report restored_builder{};started=clock_ns();
  if(!w.restore_rs_conditional_chart_builder("builder",bank,ports,size_t(x.ports),{x.minimum,x.maximum},builder_path,ordinary,builder,restored_builder,e))return false;
  begin("builder_restore");number("work",restored_builder.persistence.work);number("integrity_checked",restored_builder.persistence.integrity_checked);
  number("snapshot_matched",restored_builder.persistence.snapshot_matched);number("restored",restored_builder.persistence.restored);
  number("bytes",restored_builder.persistence.bytes);number("io_peak_bytes",restored_builder.io.peak_bytes);number("elapsed_ns",clock_ns()-started);end();
  if(!restored_builder.persistence.integrity_checked||!restored_builder.persistence.snapshot_matched||!restored_builder.persistence.restored)
    return reject(e,"ordinary restored pair did not match exact snapshot");
  return w.drop_rs_fold(alias,e);
}
static bool checkpoint(workspace& w,const experiment& x,rs_part_bank_handle bank,
                       rs_conditional_chart_builder_handle builder,rs_fold_handle result,const char* directory,error& e) {
  const rs_fold* f=w.rs_fold_view(result,e);if(!f)return false;
  rs_conditional_port_spec ports[8]{};if(!resolve(*f,x,ports,e))return false;
  begin("final_PLAN");number("ports",x.ports);end();
  for(uint64_t i=0;i<x.ports;++i) {
    rs_conditional_port_metrics p{};if(!w.inspect_rs_conditional_chart_builder_port(builder,i,p,e))return false;
    if(p.carrier_cut!=ports[i].carrier_cut||p.role!=ports[i].role||p.leaves!=x.port[i].count)return reject(e,"final marked PLAN differs");
    begin("final_port");number("ordinal",i);number("role",uint64_t(p.role));number("leaves",p.leaves);number("preorder",p.carrier_preorder);
    number("family_revision",p.family_revision);number("compiled_revision",p.compiled_revision);end();
  }
  char path[4096]{};rs_checkpoint_limits b{};b.work={cap(x)};b.max_output_bytes=uint64_t{1}<<30;
  resident_rs_part_bank_checkpoint_report saved_bank{};auto started=clock_ns();
  if(!filename(path,directory,"final.bank",e)||!w.checkpoint_rs_part_bank(bank,path,b,saved_bank,e))return false;
  begin("bank_checkpoint");number("work",saved_bank.work);number("bytes",saved_bank.wire_bytes);number("elapsed_ns",clock_ns()-started);end();
  rs_chart_persistence_limits ordinary{};ordinary.work={cap(x)};resident_rs_conditional_persistence_report saved_builder{};started=clock_ns();
  if(!filename(path,directory,"final.builder",e)||!w.checkpoint_rs_conditional_chart_builder(builder,path,ordinary,saved_builder,e))return false;
  begin("builder_checkpoint");number("work",saved_builder.persistence.work);number("bytes",saved_builder.persistence.bytes);number("elapsed_ns",clock_ns()-started);end();
  if(!w.drop_rs_conditional_chart_builder(builder,e)||!w.retire_rs_part_bank(bank,e))return false;
  resident_rs_checkpoint_report saved{};started=clock_ns();
  if(!filename(path,directory,"final.pb",e)||!w.rs_checkpoint(result,path,b,saved,e))return false;
  begin("owned_checkpoint_after_domain_retirement");number("work",saved.checkpoint.work);number("verified",saved.checkpoint.verified);
  number("total",saved.checkpoint.source_score.score);number("ua",saved.checkpoint.source_score.ua_score);number("reload_total",saved.checkpoint.reload_score.score);
  number("reload_ua",saved.checkpoint.reload_score.ua_score);number("classes",saved.checkpoint.classes);number("elapsed_ns",clock_ns()-started);end();
  return saved.checkpoint.verified&&w.drop_rs_fold(result,e);
}
static expected_locus expected(const rs_locus_trajectory_locus_metrics& r) {
  return {r.ordinal,r.selection.selected_ordinal,r.anchor_min_leaf,r.selection.part_leaves,r.slot,r.selection.final_rng_state,r.next_rng_state,r.attempted_rng_state,
    uint64_t(r.outcome),uint64_t(r.local_stop),uint64_t(r.completed),uint64_t(r.adopted),r.moves_scored,r.donors_staged,r.score,r.ua_score,
    r.selection.max_child_leaves,r.selection.max_child_nodes,r.round_work,r.context_work,r.preparation_work,r.search_work,r.bank_work,r.builder_work,r.mapping_work,
    r.rebase_work,r.refresh_work,r.verification_work,uint64_t(r.seed_reused),uint64_t(r.context_reused)};
}
static bool write_trace(const char* directory,const resident_rs_locus_trajectory_report& report,error& e) {
  char path[4096]{};if(!filename(path,directory,"replay.txt",e))return false;FILE* f=fopen(path,"wx");if(!f)return reject(e,"replay file creation failed");
  fprintf(f,"APP362_REPLAY 1 %llu %llu %llu\n",U(report.limits.search.starts),U(report.initial_rng_state),U(report.loci_committed));
  for(uint64_t i=0;i<report.loci_attempted;++i) {
    const auto& r=report.locus[i];if(!r.committed)continue;const auto row=expected(r);
    const uint64_t values[]{row.ordinal,row.canonical,row.min_leaf,row.anchor_leaves,row.slot,row.seed,row.next,row.attempted,
      row.outcome,row.stop,row.completed,row.adopted,row.moves,row.donors,row.score,row.ua,row.max_child_leaves,row.max_child_nodes,
      row.round_work,row.context_work,row.preparation_work,row.search_work,row.bank_work,row.builder_work,row.mapping_work,
      row.rebase_work,row.refresh_work,row.verification_work,row.seed_reused,row.context_reused};
    for(unsigned j=0;j<30;++j)fprintf(f,"%s%llu",j?" ":"",U(values[j]));fputc('\n',f);
  }
  bool ok=!ferror(f);if(fclose(f)!=0)ok=false;return ok||reject(e,"replay file write failed");
}
static void trajectory_row(const resident_rs_locus_trajectory_report& r) {
  begin("trajectory");
#define N(x) number(#x,uint64_t(r.x))
  N(outcome);N(stop);N(work);N(seed_work);N(index_work);N(selector_work);N(locus_work);N(final_work);N(publication_work);N(final_reserve);
  N(loci_attempted);N(loci_committed);N(loci_completed);N(loci_published);N(moves_scored);N(donors_staged);N(donors_published);N(adoptions_published);
  N(seed_reuses);N(context_reuses);N(index_rebuilds);N(score);N(ua_score);N(initial_rng_state);N(attempted_rng_state);N(private_rng_state);N(next_rng_state);
  N(published);N(domains_committed);N(requested_prefix_completed);N(no_eligible);N(cancelled);N(total_ns);
#undef N
  number("seed_verified",r.seed_verification.completed);number("final_verified",r.final_verification.completed);end();
  budget("index",r.index);budget("context_owner",r.context_owner);budget("local_owner",r.owner);budget("scratch",r.scratch);
  budget("control",r.control);budget("query",r.query);budget("output",r.output);budget("bank_controller",r.bank_controller);budget("domain",r.domain);
  for(uint64_t i=0;i<r.loci_attempted;++i) {
    const auto& p=r.locus[i];begin("selected_locus");number("ordinal",i);number("canonical_ordinal",p.selection.selected_ordinal);
    number("min_leaf",p.anchor_min_leaf);number("anchor_leaves",p.selection.part_leaves);number("slot",p.slot);number("local_seed",p.selection.final_rng_state);
    number("initial_rng",p.initial_rng_state);number("attempted_rng",p.attempted_rng_state);number("next_rng",p.next_rng_state);
    number("committed",p.committed);number("completed",p.completed);number("adopted",p.adopted);number("outcome",uint64_t(p.outcome));number("local_stop",uint64_t(p.local_stop));
    number("raw_eligible_loci",p.selection.raw_eligible_loci);number("eligible_loci",p.selection.eligible_loci);number("metadata_excluded_loci",p.selection.metadata_excluded_loci);
    number("admitted_slots",p.selection.admitted_slots);number("metadata_excluded_slots",p.selection.metadata_excluded_slots);number("selection_prepared",p.selection.prepared);
    number("max_child_leaves",p.selection.max_child_leaves);number("max_child_nodes",p.selection.max_child_nodes);
    number("round_work",p.round_work);number("context_work",p.context_work);number("preparation_work",p.preparation_work);number("search_work",p.search_work);number("verification_work",p.verification_work);
    number("moves",p.moves_scored);number("donors",p.donors_staged);number("score",p.score);number("ua",p.ua_score);number("seed_reused",p.seed_reused);number("context_reused",p.context_reused);end();
  }
}
static int acquire(const experiment& x,const char* bank_path,const char* builder_path,const char* directory,uint64_t starts,uint64_t seed) {
  memory_budget main{x.classes==1110?(uint64_t{512}<<20):(uint64_t{2}<<30)};int result{};
  {workspace w{main,options(x)};error e{};auto run=[&]()->int {
    rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};
    if(!load_pair(w,x,bank_path,builder_path,bank,builder,e))return problem("restore_actual_pair",e);
    rs_locus_trajectory_limits limits{};limits.search=policy(x,starts);limits.max_loci=2;
    rs_fold_handle output{};resident_rs_locus_trajectory_report r{};
    w.create_rs_locus_trajectory("trajectory",builder,seed,limits,output,r,e);trajectory_row(r);
    if(!r.published||!r.domains_committed||!r.final_verification.completed)return problem("trajectory_publication",e);
    if(r.work!=r.seed_work+r.index_work+r.selector_work+r.locus_work+r.final_work+r.publication_work||r.work>r.limits.search.local.kernel.work.max_work)
      return problem("unrefueled_work",(reject(e,"trajectory WORK phase sum/cap differs"),e));
    if(!write_trace(directory,r,e)||!checkpoint(w,x,bank,builder,output,directory,e))return problem("trajectory_checkpoint",e);
    begin("published_boundary");number("next_rng",r.next_rng_state);number("loci",r.loci_published);number("total",r.score);number("ua",r.ua_score);end();return 0;
  };result=run();}
  begin("workspace_destroyed");number("main_current_bytes",main.current());number("main_peak_bytes",main.peak());number("main_copy_bytes",main.tracked_copy_bytes());number("result",result);end();return result||main.current()?1:0;
}
static int replay(const experiment& x,const char* bank_path,const char* builder_path,const char* directory,const char* trace_path) {
  FILE* f=fopen(trace_path,"rb");if(!f)return 2;U version{},starts{},seed{},count{};
  bool valid=fscanf(f,"APP362_REPLAY %llu %llu %llu %llu\n",&version,&starts,&seed,&count)==4&&version==1&&starts>=1&&starts<=2&&count<=2;
  expected_locus rows[2]{};
  for(uint64_t i=0;valid&&i<count;++i) {
    uint64_t values[30]{};for(unsigned j=0;j<30;++j){U value{};if(fscanf(f,"%llu",&value)!=1){valid=false;break;}values[j]=value;}
    rows[i]={values[0],values[1],values[2],values[3],values[4],values[5],values[6],values[7],values[8],values[9],values[10],values[11],values[12],values[13],values[14],
      values[15],values[16],values[17],values[18],values[19],values[20],values[21],values[22],values[23],values[24],values[25],values[26],values[27],values[28],values[29]};
  }
  if(valid) {int c{};do{c=fgetc(f);}while(c==' '||c=='\n'||c=='\r'||c=='\t');valid=c==EOF;}fclose(f);if(!valid)return 2;
  memory_budget main{x.classes==1110?(uint64_t{512}<<20):(uint64_t{2}<<30)};int result{};
  {workspace w{main,options(x)};error e{};auto run=[&]()->int {
    rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};
    if(!load_pair(w,x,bank_path,builder_path,bank,builder,e))return problem("replay_restore_actual_pair",e);
    uint64_t used_trials{},used_donors{},next=seed;rs_fold_handle output{};
    for(uint64_t i=0;i<count;++i) {
      const auto& expected=rows[i];char name[64]{};snprintf(name,sizeof(name),"actual_carrier_%llu",U(i));
      rs_fold_handle source{};resident_rs_bank_carrier_report shared{};
      if(!w.share_rs_part_bank_carrier(name,bank,source,shared,e))return problem("replay_actual_carrier",e);
      const rs_fold* carrier=w.rs_fold_view(source,e);if(!carrier)return problem("replay_view",e);
      memory_budget metadata{uint64_t{64}<<20};rs_locus_selection_index index{metadata};rs_locus_selection_index_metrics prepared{};
      auto local=policy(x,starts);rs_locus_selection_metrics selection{};uint64_t slot{},selected_seed=next;
      if(!index.initialize_canonical(*carrier,x.minimum,x.maximum,expected.max_child_leaves,expected.max_child_nodes,local.local.kernel,prepared,e)||
         !index.select_pair(selected_seed,slot,local.local.kernel,selection,e))return problem("replay_exact_selection",e);
      if(slot!=expected.slot||selection.selected_ordinal!=expected.canonical||selected_seed!=expected.seed||selection.part_leaves!=expected.anchor_leaves)
        return problem("replay_descriptor_seed",(reject(e,"canonical descriptor/seed differs"),e));
      if(expected.min_leaf>=carrier->observations().leaf_count())return problem("replay_rank",(reject(e,"anchor canonical name rank outside domain"),e));
      const auto selector_name=carrier->name(expected.min_leaf);rs_part_anchor_selector selector{selector_name,expected.anchor_leaves};
      begin("expanded_exact_descriptor");number("ordinal",i);number("external_index_work",prepared.work);number("external_selection_work",selection.work);printf(",\"members_hex\":[");
      auto cursor=carrier->begin_clade(selection.selected_cut);uint64_t rank{},members{},minimum=absent;
      while(carrier->next_clade(cursor,rank)) {minimum=rank<minimum?rank:minimum;auto value=carrier->name(rank);printf("%s\"",members?",":"");for(size_t j=0;j<value.size;++j)printf("%02x",unsigned(value.data[j]));printf("\"");++members;}
      printf("]");number("slot",slot);number("local_seed",selected_seed);end();
      if(minimum!=expected.min_leaf||members!=expected.anchor_leaves)return problem("replay_complete_members",(reject(e,"selected exact members differ"),e));
      if(used_trials>=local.local.max_trials||used_donors>=local.max_donors)return problem("replay_remainder",(reject(e,"trace exceeds trajectory allowance"),e));
      local.local.max_trials-=used_trials;local.max_donors-=used_donors;
      snprintf(name,sizeof(name),"explicit_round_%llu",U(i));resident_rs_locus_round_report r{};rs_fold_handle current{};
      const auto outcome=w.create_rs_locus_round_protected(name,source,builder,selector,slot,selected_seed,local,current,r,e);
      const auto& s=r.search;const auto& opt=s.optimization;
      const uint64_t reused_numeric_seed_work=expected.seed_reused?opt.seed_verification.work:0;
      const uint64_t explicit_phases[]{s.context_work,s.preparation_work,s.search_work,s.bank_work,s.builder_work,
        r.mapping_work,r.rebase_work,r.builder_refresh_work,r.final_work};
      const uint64_t trajectory_phases[]{expected.context_work,expected.preparation_work,expected.search_work,expected.bank_work,expected.builder_work,
        expected.mapping_work,expected.rebase_work,expected.refresh_work,expected.verification_work};
      uint64_t explicit_selector_residual{},trajectory_selector_control_residual{};
      const bool explicit_decomposition_valid=checked_residual(r.work,explicit_phases,9,explicit_selector_residual)&&explicit_selector_residual==s.selector_work;
      const bool trajectory_residual_valid=checked_residual(expected.round_work,trajectory_phases,9,trajectory_selector_control_residual);
      begin("explicit_protected_round");number("ordinal",i);number("outcome",uint64_t(outcome));number("stop",uint64_t(opt.stop));number("work",r.work);
      number("seed_work",opt.seed_work);number("context_work",s.context_work);number("preparation_work",s.preparation_work);number("search_work",s.search_work);
      number("numeric_seed_work",opt.seed_verification.work);number("reused_numeric_seed_work",reused_numeric_seed_work);
      number("trajectory_round_work",expected.round_work);number("trajectory_context_work",expected.context_work);number("trajectory_preparation_work",expected.preparation_work);
      difference("round_work_delta",r.work,expected.round_work);difference("context_work_delta",s.context_work,expected.context_work);difference("preparation_work_delta",s.preparation_work,expected.preparation_work);
      number("selector_work",s.selector_work);number("explicit_phase_decomposition_valid",explicit_decomposition_valid);number("trajectory_residual_valid",trajectory_residual_valid);
      number("trajectory_inferred_selector_control_residual",trajectory_selector_control_residual);difference("selector_minus_inferred_control_delta",s.selector_work,trajectory_selector_control_residual);
      number("bank_work",s.bank_work);number("builder_work",s.builder_work);number("mapping_work",r.mapping_work);number("rebase_work",r.rebase_work);
      number("refresh_work",r.builder_refresh_work);number("verification_work",r.final_work);number("moves",opt.moves_scored);number("donors",s.donors_staged);
      number("adopted",r.adopted);number("score",opt.score);number("ua",opt.ua_score);number("next_rng",s.next_rng_state);number("attempted_rng",s.attempted_rng_state);end();
      if(!s.published||!s.domains_committed||uint64_t(outcome)!=expected.outcome||uint64_t(opt.stop)!=expected.stop||uint64_t(opt.completed)!=expected.completed||
         uint64_t(r.adopted)!=expected.adopted||opt.moves_scored!=expected.moves||s.donors_staged!=expected.donors||opt.score!=expected.score||opt.ua_score!=expected.ua||
         s.next_rng_state!=expected.next||s.attempted_rng_state!=expected.attempted)
        return problem("replay_exact_outcome",(reject(e,"explicit round differs from selected committed locus"),e));
      // Seed bookkeeping remains common. Only the actual numerical whole
      // score is absent when the trajectory reuses its exact-fold receipt.
      // Named-selector lookup and trajectory direct-cut control have different
      // scopes. Require the explicit selector's exact full-phase decomposition;
      // the trajectory has no inner selector counter, so its checked remainder
      // is explicitly inferred. Neither selector nor preparation is forced
      // equal. Warm context has no numeric work; cold context stays identical.
      if(!explicit_decomposition_valid||!trajectory_residual_valid||
         s.search_work<reused_numeric_seed_work||s.search_work-reused_numeric_seed_work!=expected.search_work||
         (!expected.context_reused&&s.context_work!=expected.context_work)||(expected.context_reused&&expected.context_work)||
         s.bank_work!=expected.bank_work||s.builder_work!=expected.builder_work||r.mapping_work!=expected.mapping_work||r.rebase_work!=expected.rebase_work||
         r.builder_refresh_work!=expected.refresh_work||r.final_work!=expected.verification_work)
        return problem("replay_common_work",(reject(e,"common work phases differ; preserve both actual traces"),e));
      used_trials+=opt.moves_scored;used_donors+=s.donors_staged;next=s.next_rng_state;
      if(output.owner&&!w.drop_rs_fold(output,e))return problem("replay_previous_output_retire",e);output=current;
      if(!w.drop_rs_fold(source,e))return problem("replay_source_retire",e);
    }
    if(!count) {resident_rs_bank_carrier_report shared{};if(!w.share_rs_part_bank_carrier("empty_verified_prefix",bank,output,shared,e))return problem("empty_alias",e);}
    if(!checkpoint(w,x,bank,builder,output,directory,e))return problem("replay_checkpoint",e);
    begin("published_boundary");number("next_rng",next);number("loci",count);end();return 0;
  };result=run();}
  begin("workspace_destroyed");number("main_current_bytes",main.current());number("main_peak_bytes",main.peak());number("main_copy_bytes",main.tracked_copy_bytes());number("result",result);end();return result||main.current()?1:0;
}
int main(int argc,char** argv) {
  setvbuf(stdout,nullptr,_IONBF,0);experiment x{};
  if(argc<7||!read_plan(argv[4],x)){fputs("usage: adapter trajectory BANK CB2 PLAN OUTDIR STARTS SEED | adapter replay BANK CB2 PLAN OUTDIR TRACE\n",stderr);return 2;}
  if(!strcmp(argv[1],"trajectory")&&argc==8) {
    char* tail{};const auto starts=strtoull(argv[6],&tail,10);if(!tail||*tail||starts<1||starts>2)return 2;
    const auto seed=strtoull(argv[7],&tail,10);if(!tail||*tail)return 2;return acquire(x,argv[2],argv[3],argv[5],starts,seed);
  }
  if(!strcmp(argv[1],"replay")&&argc==7)return replay(x,argv[2],argv[3],argv[5],argv[6]);return 2;
}
