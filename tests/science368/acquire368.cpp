// Independent App368 science adapter; Root alone compiles/executes.
// Only baseline public interfaces, old independent originals and Root-curated
// declarations/schema were read. Selected current headers are included unread.
#define main closed_science367_main
#include "../science367/acquire367.cpp"
#undef main
#include <ogi_phylo/rs_local_contributors.hpp>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

namespace science368 {
constexpr uint64_t cap=600000000000ULL,initial_rng=7566792160712757649ULL;
static rs_locus_trajectory_limits policy(){
  rs_locus_trajectory_limits p{};p.domain=rs_locus_search_domain::whole_locus;
  p.endpoint_storage=rs_locus_endpoint_storage::owned_local;
  p.max_loci=16;p.whole={13,100,2};p.search.starts=10;
  p.search.max_sweeps=3;p.search.perturbations=1;p.search.max_keys=128;p.search.max_donors=16;
  p.search.local.max_nodes=199;p.search.local.max_moves=39601;p.search.local.max_trials=12672320;
  p.search.local.workers=4;p.search.local.factor_invariant_patterns=true;
  p.search.local.kernel=kernel(cap);return p;
}
static void ledger(const rs_local_domain_metrics& r,const char* operation="inspect"){
  begin("ledger");printf(",\"operation\":\"%s\"",operation);n("reported_work",r.work);
  n("W_limit",r.allowances.work_limit);n("W_spent",r.allowances.work_spent);
  n("P_limit",r.allowances.persistence_limit);n("P_spent",r.allowances.persistence_spent);
  n("committed_loci",r.loci);n("next_rng",r.next_rng);n("TOTAL",r.score);n("UA",r.ua);
  n("legacy_donors",r.legacy_donors);n("carrier_handles",r.carrier_handles);n("whole_backings",r.whole_backings);
  n("local_entries",r.logical_local_entries);n("new_contexts",r.new_contexts);n("changed_parts",r.changed_parts);
  n("outside_projections",r.outside_projections);n("retired_ports",r.retired_ports);n("retired_contexts",r.retired_contexts);
  n("ready",r.ready);n("completed",r.completed);n("retained",r.retained);n("published",r.published);n("cancelled",r.cancelled);end();
}
static void roles(const resident_rs_local_domain_report& r){
  static const char* names[]{"controller","domain","observations","context","local_owner","scratch","primary","alternate"};
  for(unsigned i=0;i<8;++i)budget(names[i],r.budgets[i]);
  begin("local_reservation");n("reserved_bytes",r.reserved_bytes);n("aggregate_limit",48*GiB);end();
}
static void persistent(const char* phase,const resident_rs_local_persistence_report& r,uint64_t extra){
  const auto& p=r.persistence;begin(phase);n("attempted",p.attempted);n("completed",p.completed);
  n("published",p.published);n("restored",p.restored);n("cancelled",p.cancelled);n("work",p.work);
  n("bytes",p.bytes);n("identity_work",p.identity_work);n("value_work",p.value_work);
  n("epoch_work",p.epoch_work);n("rebuild_work",p.rebuild_work);n("copy_bytes",p.copy_bytes);
  n("extra_P",extra);n("temporary_created",p.temporary_created);n("temporary_cleaned",p.temporary_cleaned);
  n("source_fresh",p.carrier.source_score.completed);n("source_TOTAL",p.carrier.source_score.score);
  n("source_UA",p.carrier.source_score.ua_score);n("source_work",p.carrier.source_score.work);
  n("reload_fresh",p.carrier.reload_score.completed);n("reload_work",p.carrier.reload_score.work);
  n("reload_TOTAL",p.carrier.reload_score.score);n("reload_UA",p.carrier.reload_score.ua_score);
  n("leaves",p.carrier.logical_leaves);n("sites",p.carrier.sites);n("classes",p.carrier.classes);
  n("W_spent",p.domain.allowances.work_spent);n("P_spent",p.domain.allowances.persistence_spent);end();
  static const char* names[]{"writer","reload_graph","reload_fold","query_aliases_scratch","io"};
  for(unsigned i=0;i<5;++i)budget(names[i],r.temporary[i]);roles(r.common);ledger(p.domain,"persistence");
}
static bool inspect(workspace& w,rs_local_domain_handle h,error& e){
  resident_rs_local_domain_report r{};if(!w.inspect_rs_local_domain(h,r,e))return false;
  ledger(r.domain);roles(r);return true;
}
static bool geometry(workspace& w,rs_local_domain_handle h,const char* label,bool emit_domain,error& e){
  rs_fold_handle alias{};resident_rs_local_domain_report held{};
  if(!w.finish_rs_local_domain("science_current",h,alias,held,e))return false;
  const auto* f=w.rs_fold_view(alias,e);if(!f)return false;
  begin("carrier");printf(",\"label\":\"%s\"",label);n("root",f->root());n("nodes",f->node_count());end();
  for(uint64_t id=0;id<f->node_count();++id){const auto* q=f->node(id);
    begin("carrier_node");printf(",\"label\":\"%s\"",label);n("id",id);n("leaf",q->logical_leaf);
    if(q->logical_leaf==none){if(q->partition_count!=1)return reject(e,"current carrier is not fixed");
      const auto* p=f->partition(q->partitions_begin);if(p->slot_count!=2)return reject(e,"current carrier is not binary");
      for(uint64_t side=0;side<2;++side){const auto* s=f->slot(p->slots_begin+side);
        if(s->alternative_count!=1)return reject(e,"current carrier has alternative choices");
        n(side?"right":"left",f->alternative(s->alternatives_begin));}}
    end();}
  if(emit_domain)domain(*f);return w.drop_rs_fold(alias,e);
}
static bool inventory(workspace& w,rs_local_domain_handle h,const char* phase,bool dropped,error& e,
    uint64_t ordinal,uint64_t expected_current,bool require_no_extra){
  resident_rs_local_retirement_report r{};const bool ok=w.inspect_rs_local_domain_retirement(h,kernel(cap),r,e);
  begin(phase);n("complete_scope",r.completed);n("cancelled",r.cancelled);
  n("committed_loci",ordinal);
  n("current_root_topologies",r.current_root_topologies);n("all_root_topologies",r.all_root_topologies);
  n("extra_topologies",r.extra_topologies);n("root_handles",r.root_handles);n("backing_records",r.backing_records);
  n("topology_record_capacity_bytes",r.topology_record_capacity_bytes);n("provider_current_bytes",r.provider_current_bytes);
  n("work",r.work);n("reserved_bytes",r.reserved_bytes);n("copy_bytes",r.copy_bytes);
  n("caller_legacy_dropped",dropped);n("external_legacy_roots",dropped?0:1);n("legacy_handles",dropped?0:3);
  n("logical_local_entries_are_whole_sources",0);end();
  const error inventory_error=e;error observation_error{};
  const bool observed=inspect(w,h,observation_error); // actual charged P, including failed prefixes
  if(!ok){e=inventory_error;return false;}
  if(!observed){e=observation_error;return false;}
  if(!r.completed||r.cancelled||r.current_root_topologies!=expected_current||
      r.all_root_topologies!=r.current_root_topologies+r.extra_topologies||
      (require_no_extra?(r.extra_topologies!=0):(r.extra_topologies==0)))
    return reject(e,"physical topology bound or caller donor drain mismatch");
  return true;
}
static bool save(workspace& w,rs_local_domain_handle h,const char* directory,const char* file,
    uint64_t ordinal,const char* label,error& e){
  char output[4096]{};if(!path(output,directory,file,e))return false;
  resident_rs_local_persistence_report r{};const bool ok=w.checkpoint_rs_local_domain(h,output,chart_archive_limits(),r,e);
  persistent("local_checkpoint",r,0);
  if(!ok||!r.persistence.completed||!r.persistence.published)return false;
  if(!r.persistence.carrier.source_score.completed||!r.persistence.carrier.reload_score.completed||
      r.persistence.carrier.source_score.score!=r.persistence.domain.score||
      r.persistence.carrier.source_score.ua_score!=r.persistence.domain.ua||
      r.persistence.carrier.reload_score.score!=r.persistence.domain.score||
      r.persistence.carrier.reload_score.ua_score!=r.persistence.domain.ua)
    return reject(e,"local checkpoint lacks distinct fresh whole source/reload gates");
  begin("archive_snapshot");printf(",\"label\":\"%s\",\"file\":\"%s\"",label,file);
  n("committed_loci",ordinal);n("TOTAL",r.persistence.domain.score);n("UA",r.persistence.domain.ua);end();return true;
}
static bool await_host_restore_check(const char* directory,error& e){
  char ready[4096]{},allow[4096]{},refuse[4096]{};
  if(!path(ready,directory,"restored.ready",e)||!path(allow,directory,"allow-rng",e)||!path(refuse,directory,"refuse-rng",e))return false;
  const int fd=open(ready,O_WRONLY|O_CREAT|O_EXCL,0600);if(fd<0)return reject(e,"exclusive restore readiness failed");
  if(close(fd))return reject(e,"restore readiness close failed");
  // The host independently decodes SAME-checkpoint complete values/outside and
  // actual current geometry before opening the one RNG admission marker.
  for(;;){if(access(refuse,F_OK)==0)return reject(e,"host refused restored boundary");
    if(access(allow,F_OK)==0)return true;timespec tick{0,100000000};nanosleep(&tick,nullptr);}
}
// Keep native BANK observation sharing. Import metrics, including failed
// prefixes, debit the SAME initial P; no independent source reimport occurs.
static bool import(workspace& w,const char* bank_file,const char* builder_file,const char* plan_file,
    rs_part_bank_handle& bank,rs_conditional_chart_builder_handle& builder,rs_fold_handle& alias,
    memory_budget& metadata,uint64_t& spent,error& e){
  if(spent>=cap)return reject(e,"no cumulative P remains for legacy import");
  rs_checkpoint_limits cp{};cp.work={cap-spent};cp.max_output_bytes=8*GiB;
  resident_rs_part_bank_restore_report br{};const bool bok=w.restore_rs_part_bank("bank",bank_file,cp,bank,br,e);
  if(br.work>cap-spent)return reject(e,"BANK import exceeded cumulative P");spent+=br.work;
  begin("legacy_BANK_import");n("attempted",br.attempted);n("completed",br.completed);n("published",br.published);
  n("work",br.work);n("P_spent",spent);n("wire_bytes",br.wire_bytes);n("mapped_bytes",br.mapped_bytes);
  n("reserved_bytes",br.reserved_bytes);n("donors",br.after.donor_count);end();
  budget("old_controller",br.controller);budget("old_backing",br.backing);
  budget("old_reload_graph",br.reload_graph);budget("old_query",br.query);
  if(!bok||!br.completed||!br.published||br.after.donor_count!=62)return false;
  resident_rs_bank_carrier_report shared{};if(!w.share_rs_part_bank_carrier("legacy_carrier",bank,alias,shared,e))return false;
  const auto* f=w.rs_fold_view(alias,e);plan declared{metadata};buffer<rs_conditional_port_spec> ports{metadata};
  if(!f||!read_plan(plan_file,declared,e)||!resolve(*f,declared,ports,e))return false;
  if(spent>=cap)return reject(e,"no cumulative P remains for builder import");
  auto limits=chart_archive_limits();limits.work={cap-spent};resident_rs_conditional_persistence_report b{};
  const bool cok=w.restore_rs_conditional_chart_builder("builder",bank,ports.data(),ports.size(),{13,1300},builder_file,limits,builder,b,e);
  if(b.persistence.work>cap-spent)return reject(e,"builder import exceeded cumulative P");spent+=b.persistence.work;
  begin("legacy_builder_import");n("work",b.persistence.work);n("P_spent",spent);
  n("integrity_checked",b.persistence.integrity_checked);n("snapshot_matched",b.persistence.snapshot_matched);n("restored",b.persistence.restored);end();
  return cok&&b.persistence.integrity_checked&&b.persistence.snapshot_matched&&b.persistence.restored;
}
static void import_failure(uint64_t w,uint64_t p){begin("import_failure_debit");n("W_spent",w);n("P_spent",p);n("next_rng",initial_rng);end();}
static int convert(const char* bank_file,const char* builder_file,const char* plan_file,
    const char* directory,uint64_t seed,uint64_t prior_w,uint64_t prior_p){
  memory_budget main{2*GiB},metadata{256*MiB};int result{};
  {workspace w{main,options(cap,true)};error e{};uint64_t p=prior_p;auto run=[&]()->int{
    rs_part_bank_handle bank{};rs_conditional_chart_builder_handle builder{};rs_fold_handle alias{};
    if(!import(w,bank_file,builder_file,plan_file,bank,builder,alias,metadata,p,e)){import_failure(prior_w,p);return bad("legacy_import",e);}
    rs_local_domain_handle local{};resident_rs_local_domain_report r{};
    if(!w.begin_rs_local_domain("local",builder,alias,seed,policy(),{cap,prior_w,cap,p},local,r,e)){
      ledger(r.domain,"begin_failed");import_failure(r.domain.allowances.work_spent,r.domain.allowances.persistence_spent);return bad("conversion",e);}
    ledger(r.domain,"begin");roles(r);
    if(!r.domain.ready||r.domain.loci||r.domain.next_rng!=seed||r.domain.score!=59885||r.domain.ua!=2)
      return bad("initial_qualified_boundary",(reject(e,"initial score/RNG/epoch mismatch"),e));
    if(!inventory(w,local,"inventory_before_legacy_drop",false,e,0,1,false))return bad("inventory_before_drop",e);
    if(!w.drop_rs_conditional_chart_builder(builder,e)||!w.retire_rs_part_bank(bank,e)||!w.drop_rs_fold(alias,e))return bad("drop_all_legacy",e);
    begin("legacy_retirement");n("builder_dropped",1);n("BANK_retired",1);n("carrier_alias_dropped",1);n("paused_conditional_roots",0);end();
    if(!inventory(w,local,"inventory_after_legacy_drop",true,e,0,1,true)||!geometry(w,local,"initial",true,e)||
        !save(w,local,directory,"final.local",0,"initial",e))return bad("donor_free_checkpoint",e);
    begin("conversion");n("rng_draws",0);n("search_executed",0);n("initial_TOTAL",59885);n("initial_UA",2);
    n("language_equality_authority",0);end(); // host compares complete archive values
    if(!inspect(w,local,e)||!w.drop_rs_local_domain(local,e))return bad("drop_converted_owner",e);return 0;
  };result=run();}
  owned_budget("main",main);owned_budget("host_metadata",metadata);
  begin("destroyed");n("result",result);n("current_bytes",main.current()+metadata.current());end();return result||main.current()||metadata.current()?1:0;
}
static void start_rows(const rs_local_locus_metrics& r,uint64_t ordinal){
  for(uint64_t i=0;i<r.search.starts_attempted&&i<16;++i){const auto& s=r.search.start[i];
    begin("start");n("locus",ordinal);n("ordinal",s.ordinal);n("duplicate_of",s.duplicate_of);
    n("initial_rng",s.initial_rng_state);n("attempted_rng",s.attempted_rng_state);n("next_rng",s.next_rng_state);
    n("rng_draws",s.rng_draws);n("perturbations",s.perturbations);n("sweeps",s.sweeps);n("moves",s.moves_scored);
    n("strict_steps",s.strict_steps);n("start_duplicate",s.start_duplicate);n("endpoint_duplicate",s.endpoint_duplicate);
    n("attempted",s.attempted);n("completed",s.completed);n("verified",s.verified);n("stop",uint64_t(s.stop));
    printf(",\"objective_status\":\"%s\"",objective_name(s.objective_status));end();}
}
static bool locus(workspace& w,rs_local_domain_handle h,uint64_t index,error& e){
  rs_local_locus_metrics r{};if(!w.inspect_rs_local_domain_locus(h,index,r,e))return false;
  uint64_t genuine{};if(r.detail_available)for(uint64_t i=0;i<r.search.starts_attempted&&i<16;++i)genuine+=r.search.start[i].attempted&&!r.search.start[i].start_duplicate;
  begin("locus");n("ordinal",index+1);n("initial_rng",r.initial_rng);n("next_rng",r.next_rng);
  n("member_count",r.member_count);n("selected_count",r.selection.part_leaves);n("moves",r.moves);n("starts",r.starts);
  n("genuine_starts",genuine);n("starts_attempted",r.search.starts_attempted);n("starts_finished",r.search.starts_finished);
  n("start_duplicates",r.search.start_duplicates);n("endpoint_duplicates",r.search.endpoint_duplicates);
  n("new_contexts",r.new_contexts);n("changed_parts",r.changed_parts);n("adopted",r.adopted);
  n("outside_changed",r.outside_changed);n("no_change",r.no_change);n("committed",r.committed);
  n("detail_available",r.detail_available);n("TOTAL",r.score);n("UA",r.ua);n("cut",r.selection.selected_cut);
  n("eligible",r.selection.eligible_loci);n("selected_ordinal",r.selection.selected_ordinal);
  n("whole_locus",r.selection.whole_locus);n("local_stop",uint64_t(r.search.stop));
  n("raw_moves",r.search.protection.initial_raw_moves);n("eligible_moves",r.search.protection.initial_eligible_moves);
  n("excluded_pairs",r.search.protection.excluded_pairs);n("active_classes",r.search.patterns.active_classes);
  n("invariant_classes",r.search.patterns.invariant_classes);n("constant_total",r.search.patterns.constant_total);
  n("workers_requested",r.search.execution.workers_requested);n("workers_used",r.search.execution.workers_used);
  n("parallel_tiles",r.search.execution.parallel_tiles);n("submitted",r.search.execution.submitted);
  n("peak_active_jobs",r.search.execution.peak_active_jobs);n("joined",r.search.execution.joined);n("drained",r.search.execution.drained);
  printf(",\"members\":[");for(uint64_t m=0;m<r.member_count;++m){uint64_t rank{};
    if(!w.inspect_rs_local_domain_locus_member(h,index,m,rank,e))return false;if(m)putchar(',');printf("%llu",U(rank));}printf("]");end();
  if(r.detail_available)start_rows(r,index+1);
  for(uint64_t part=0;part<r.changed_parts;++part){uint64_t count{};
    if(!w.rs_local_domain_changed_member_count(h,index,part,count,e))return false;
    begin("changed_part");n("locus",index+1);n("part",part);printf(",\"members\":[");
    for(uint64_t m=0;m<count;++m){uint64_t rank{};if(!w.inspect_rs_local_domain_changed_member(h,index,part,m,rank,e))return false;
      if(m)putchar(',');printf("%llu",U(rank));}printf("]");end();}return r.committed&&r.detail_available;
}
static int advance(const char* checkpoint,const char* directory,uint64_t before,uint64_t after,uint64_t extra){
  memory_budget main{2*GiB};int result{};
  {workspace w{main,options(cap,true)};error e{};auto run=[&]()->int{
    rs_local_domain_handle local{};resident_rs_local_persistence_report restored{};
    const bool ok=w.restore_rs_local_domain("local",checkpoint,chart_archive_limits(),extra,local,restored,e);
    persistent("restore_attempt",restored,extra); // emit updated debit even on false return
    if(!ok||!restored.persistence.restored||restored.persistence.domain.loci!=before)return bad("fresh_process_restore",e);
    if(!geometry(w,local,"restored",false,e)||!inventory(w,local,"inventory_restored",true,e,before,1,true)||
        !save(w,local,directory,"restored.local",before,"restored",e))return bad("restored_diagnostics",e);
    begin("restored_before_rng");n("fresh_process",1);n("donor_free",1);n("committed_loci",before);n("extra_P",extra);end();
    if(!await_host_restore_check(directory,e))return bad("host_restore_admission",e);
    uint64_t prior_adoptions=restored.persistence.domain.adoptions;
    for(uint64_t ordinal=before+1;ordinal<=after;++ordinal){resident_rs_local_domain_report r{};
      const auto outcome=w.advance_rs_local_domain(local,1,r,e);ledger(r.domain,"advance");roles(r);
      if(outcome==rs_local_spr_outcome::unavailable||r.domain.loci!=ordinal||!r.domain.retained||r.domain.cancelled)return bad("incomplete_locus",e);
      if(!locus(w,local,ordinal-1,e))return bad("locus_detail",e);
      if(r.domain.adoptions<prior_adoptions||r.domain.adoptions-prior_adoptions>1)
        return bad("adoption_counter",(reject(e,"one-locus adoption count mismatch"),e));
      if(r.domain.adoptions>prior_adoptions&&!inventory(w,local,"inventory_adoption",true,e,ordinal,2,true))
        return bad("adoption_physical_inventory",e);
      prior_adoptions=r.domain.adoptions;
      char label[64]{},file[64]{};snprintf(label,sizeof label,"locus-%llu",U(ordinal));
      if(ordinal==after)snprintf(file,sizeof file,"final.local");else snprintf(file,sizeof file,"locus-%03llu.local",U(ordinal));
      if(!geometry(w,local,label,false,e)||!save(w,local,directory,file,ordinal,label,e))return bad("boundary_checkpoint",e);
    }
    if(!inspect(w,local,e)||!w.drop_rs_local_domain(local,e))return bad("drop_advanced_owner",e);return 0;
  };result=run();}
  owned_budget("main",main);begin("destroyed");n("result",result);n("current_bytes",main.current());end();return result||main.current()?1:0;
}
}
int main(int argc,char** argv){
  setvbuf(stdout,nullptr,_IONBF,0);
  if(argc==3&&!strcmp(argv[1],"reload"))return reload(argv[2]);
  if(argc==9&&!strcmp(argv[1],"convert")){uint64_t seed{},prior_w{},prior_p{};
    if(!number(argv[6],seed)||seed!=science368::initial_rng||!number(argv[7],prior_w)||!number(argv[8],prior_p)||prior_w>science368::cap||prior_p>science368::cap)return 2;
    return science368::convert(argv[2],argv[3],argv[4],argv[5],seed,prior_w,prior_p);}
  if(argc==7&&!strcmp(argv[1],"advance")){uint64_t before{},after{},extra{};
    if(!number(argv[4],before)||!number(argv[5],after)||!number(argv[6],extra)||extra>science368::cap||!((before==0&&after==4)||(before==4&&after==8)||(before==8&&after==16)))return 2;
    return science368::advance(argv[2],argv[3],before,after,extra);}
  fputs("usage: science368_adapter convert BANK BUILDER PLAN OUTDIR SEED PRIOR_W PRIOR_P; advance SAME_CP OUTDIR BEFORE AFTER EXTRA_P; reload PB\n",stderr);return 2;
}
