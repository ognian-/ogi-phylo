// Independent C333/App365 real-science acquisition source. Root alone runs it.
// Public App365 card + CLOSED App364 public/test data; no current producer read.
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_local_spr_session.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
using U=unsigned long long;
static constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20,cap=10000000000ULL;
struct port {char role{};uint64_t first{},count{};};
struct experiment {uint64_t ports{},names{};port p[8]{};char name[64][1024]{};};
static bool bad(error& e,const char* message) {return fail(e,errc::invalid_graph,0,message);}
static int problem(const char* phase,const error& e) {fprintf(stderr,"phase=%s code=%u offset=%llu message=%s\n",phase,unsigned(e.code),U(e.offset),e.message);return 1;}
static void row(const char* phase,const char* event="") {printf("{\"phase\":\"%s\",\"event\":\"%s\"",phase,event);}
static void n(const char* key,uint64_t value) {printf(",\"%s\":%llu",key,U(value));}
static void end() {puts("}");}
static bool path(char (&out)[4096],const char* directory,const char* name,error& e) {const int v=snprintf(out,sizeof out,"%s/%s",directory,name);return (v>=0&&size_t(v)<sizeof out)||bad(e,"output path too long");}
static bool read_plan(const char* name,experiment& x) {
 FILE* f=fopen(name,"rb");if(!f)return false;U v{},leaves{},sites{},classes{},lo{},hi{},count{};
 bool ok=fscanf(f,"APP365_PLAN %llu %llu %llu %llu %llu %llu %llu\n",&v,&leaves,&sites,&classes,&lo,&hi,&count)==7;
 ok=ok&&v==1&&leaves==597&&sites==29903&&classes==1110&&lo==8&&hi==9&&count&&count<=8;x.ports=count;
 for(uint64_t i=0;ok&&i<count;++i){char role{};U size{};ok=fscanf(f,"%c %llu\n",&role,&size)==2&&(role=='M'||role=='O')&&size&&size<=64-x.names;x.p[i]={role,x.names,size};
  for(uint64_t j=0;ok&&j<size;++j){char* text=x.name[x.names++];ok=fgets(text,1024,f)!=nullptr;const auto bytes=strlen(text);ok=ok&&bytes>1&&text[bytes-1]=='\n';if(ok)text[bytes-1]=0;}}
 ok=ok&&fgetc(f)==EOF;fclose(f);return ok;
}
static workspace_options options() {workspace_options o{};o.workers=1;o.storage=storage_backend::chain;o.aggregate_bytes=uint64_t{2}<<30;
 o.controller_bytes=o.seed_bytes=o.working_bytes=o.merge_bytes=o.score_bytes=o.output_bytes=64*mib;
 o.max_search_nodes=4096;o.max_search_leaves=2048;o.max_active_sites=1000000;o.tile_sites=64;o.max_node_site_work=cap;return o;}
static rs_local_spr_search_limits policy(uint32_t workers,bool factor) {rs_local_spr_search_limits p{};p.local.kernel.work={cap};p.local.kernel.max_classes=1000000;p.local.kernel.tile_classes=64;
 p.local.max_nodes=23;p.local.max_moves=512;p.local.max_trials=512;p.local.workers=workers;p.local.factor_invariant_patterns=factor;p.starts=2;p.max_sweeps=3;p.perturbations=1;p.max_keys=32;p.max_donors=2;return p;}
static rs_spr_persistence_limits persistence() {rs_spr_persistence_limits p{};p.work={cap};p.max_bytes=uint64_t{1}<<30;return p;}
static bool name_is(byte_view actual,const char* expected) {return actual.size==strlen(expected)&&!memcmp(actual.data,expected,actual.size);}
static bool resolve(const rs_fold& f,const experiment& x,rs_conditional_port_spec (&out)[8],error& e) {
 for(uint64_t p=0;p<x.ports;++p){uint64_t found=none;const auto& wanted=x.p[p];
  for(uint64_t id=0;id<f.node_count();++id){const auto* node=f.node(id);if(!node||node->clade.count!=wanted.count)continue;auto cursor=f.begin_clade(id);uint64_t rank{},seen{};bool matches=true;
   while(f.next_clade(cursor,rank)){bool member=false;for(uint64_t j=0;j<wanted.count;++j)if(name_is(f.name(rank),x.name[wanted.first+j]))member=true;matches=matches&&member;++seen;}
   if(matches&&seen==wanted.count){if(found!=none)return bad(e,"duplicate exact PLAN clade");found=id;}}
  if(found==none)return bad(e,"exact PLAN clade absent");out[p]={};out[p].carrier_cut=found;out[p].role=wanted.role=='M'?rs_conditional_port_role::mandatory:rs_conditional_port_role::optional;}
 return true;
}
static bool load_pair(workspace& w,const experiment& x,const char* bank_path,const char* builder_path,rs_fold_handle& source,uint64_t (&cuts)[8],error& e) {
 rs_part_bank_handle bank{};rs_checkpoint_limits b{};b.work={cap};b.max_output_bytes=uint64_t{1}<<30;resident_rs_part_bank_restore_report br{};
 const auto started=clock_ns();if(!w.restore_rs_part_bank("bank",bank_path,b,bank,br,e))return false;
 resident_rs_bank_carrier_report shared{};if(!w.share_rs_part_bank_carrier("source",bank,source,shared,e))return false;
 const auto* f=w.rs_fold_view(source,e);if(!f)return false;
 if(f->observations().leaf_count()!=597||f->observations().site_count()!=29903||f->observations().class_count()!=1110)return bad(e,"full original geometry differs");
 rs_conditional_port_spec ports[8]{};if(!resolve(*f,x,ports,e))return false;
 rs_conditional_chart_builder_handle builder{};rs_chart_persistence_limits c{};c.work={cap};resident_rs_conditional_persistence_report cr{};
 if(!w.restore_rs_conditional_chart_builder("builder",bank,ports,size_t(x.ports),{8,9},builder_path,c,builder,cr,e))return false;
 if(!cr.persistence.integrity_checked||!cr.persistence.snapshot_matched||!cr.persistence.restored)return bad(e,"ordinary builder exact restore gate failed");
 row("provenance");n("bank_work",br.work);n("bank_version",br.after.version);n("bank_donors",br.after.donor_count);n("builder_work",cr.persistence.work);n("integrity_checked",cr.persistence.integrity_checked);n("snapshot_matched",cr.persistence.snapshot_matched);n("restored",cr.persistence.restored);n("elapsed_ns",clock_ns()-started);end();
 for(uint64_t p=0;p<x.ports;++p){rs_conditional_port_metrics actual{};if(!w.inspect_rs_conditional_chart_builder_port(builder,p,actual,e))return false;
  if(actual.carrier_cut!=ports[p].carrier_cut||actual.leaves!=x.p[p].count||actual.role!=ports[p].role)return bad(e,"restored builder PLAN differs");cuts[p]=actual.carrier_cut;
  row("protected_port");n("ordinal",p);n("cut",cuts[p]);n("role",uint64_t(actual.role));n("leaves",actual.leaves);n("preorder",actual.carrier_preorder);n("family_revision",actual.family_revision);n("compiled_revision",actual.compiled_revision);end();}
 return true;
}
static uint64_t minimum(const rs_fold& f,uint64_t id) {auto cursor=f.begin_clade(id);uint64_t rank{},value=none;while(f.next_clade(cursor,rank))if(rank<value)value=rank;return value;}
static bool children(const rs_fold& f,uint64_t id,uint64_t (&out)[2],error& e) {const auto* node=f.node(id);if(!node||node->logical_leaf!=none||node->partition_count!=1)return bad(e,"nonordinary internal node");
 const auto* part=f.partition(node->partitions_begin);if(!part||part->slot_count!=2)return bad(e,"nonbinary partition");for(unsigned i=0;i<2;++i){const auto* slot=f.slot(part->slots_begin+i);if(!slot||slot->alternative_count!=1)return bad(e,"nonfixed slot");out[i]=f.alternative(slot->alternatives_begin);if(out[i]>=f.node_count())return bad(e,"bad fixed child");}return true;}
static bool locus(const rs_fold& f,unsigned ordinal,uint64_t& cut,error& e) {const uint64_t wanted=ordinal?0:114;uint64_t anchor=none;
 for(uint64_t id=0;id<f.node_count();++id){const auto* node=f.node(id);if(node&&node->clade.count==9&&minimum(f,id)==wanted){if(anchor!=none)return bad(e,"ambiguous closed selected anchor");anchor=id;}}
 uint64_t c[2]{};if(anchor==none||!children(f,anchor,c,e))return bad(e,"closed selected anchor absent");cut=c[0];
 row("selected_locus");n("ordinal",ordinal);n("anchor",anchor);n("anchor_min_leaf",wanted);n("anchor_leaves",9);n("slot",0);n("cut",cut);n("part_leaves",f.node(cut)->clade.count);end();return true;
}
// Exact identity bytes are topology independent. IDs/representatives/site map,
// full reference identity, canonical names and EVERY original leaf/site mask.
struct identity_io {FILE* file{};bool writing{},ok{true};uint64_t bytes{};
 void raw(const void* data,size_t size){const auto* p=static_cast<const unsigned char*>(data);for(size_t i=0;ok&&i<size;++i){if(writing)ok=fputc(p[i],file)!=EOF;else ok=fgetc(file)==p[i];++bytes;}}
 void word(uint64_t value){unsigned char b[8]{};for(unsigned i=0;i<8;++i)b[i]=static_cast<unsigned char>((value>>(8*i))&255);raw(b,8);}
 void text(byte_view value){word(value.size);raw(value.data,value.size);}
};
static bool identity(const rs_fold& f,const char* name,bool writing,const char* event,error& e) {
 FILE* file=fopen(name,writing?"wbx":"rb");if(!file)return bad(e,"cannot open exact identity file");identity_io io{file,writing};const auto& obs=f.observations();
 io.word(obs.leaf_count());io.word(obs.site_count());io.word(obs.class_count());io.text(obs.reference_identity());
 for(uint64_t c=0;c<obs.class_count();++c){const auto* p=obs.class_info(c);if(!p){io.ok=false;break;}io.word(c);io.word(p->representative_site);io.word(p->weight);io.word(p->reference);}
 for(uint64_t s=1;s<=obs.site_count();++s)io.word(obs.site_class(s));
 uint64_t masks{};for(uint64_t l=0;l<obs.leaf_count()&&io.ok;++l){io.text(obs.name(l));io.text(f.name(l));for(uint64_t s=1;s<=obs.site_count()&&io.ok;++s){uint8_t mask{};if(!f.mask(l,s,mask,e)){io.ok=false;break;}io.raw(&mask,1);++masks;}}
 if(!writing&&fgetc(file)!=EOF)io.ok=false;const bool closed=fclose(file)==0;row("identity",event);n("exact",io.ok&&closed);n("bytes",io.bytes);n("leaves",obs.leaf_count());n("sites",obs.site_count());n("classes",obs.class_count());n("masks",masks);end();return (io.ok&&closed)||bad(e,"full observation identity mismatch");
}
static bool topology(FILE* file,const rs_fold& f,uint64_t id,error& e) {const auto* node=f.node(id);if(!node)return bad(e,"missing topology node");if(node->logical_leaf!=none)return fprintf(file,"L%llu;",U(node->logical_leaf))>0;
 uint64_t c[2]{};if(!children(f,id,c,e))return false;if(minimum(f,c[1])<minimum(f,c[0])){const auto t=c[0];c[0]=c[1];c[1]=t;}
 return fputc('(',file)!=EOF&&topology(file,f,c[0],e)&&topology(file,f,c[1],e)&&fputc(')',file)!=EOF;}
static bool publish(const rs_fold& f,const char* directory,const char* label,const char* identity_path,error& e) {char name[128]{},target[4096]{};if(!identity(f,identity_path,false,label,e))return false;
 snprintf(name,sizeof name,"%s.topology",label);if(!path(target,directory,name,e))return false;FILE* t=fopen(target,"wbx");if(!t)return bad(e,"topology exclusive open failed");const bool wrote=topology(t,f,f.root(),e);const bool closed=fclose(t)==0;if(!wrote||!closed)return false;
 memory_budget writer{64*mib},raw{128*mib},fold{128*mib},query{64*mib};rs_checkpoint_limits limits{};limits.work={cap};limits.max_output_bytes=uint64_t{1}<<30;rs_checkpoint_metrics r{};
 snprintf(name,sizeof name,"%s.pb",label);if(!path(target,directory,name,e))return false;const auto started=clock_ns();if(!f.checkpoint_native(target,{&writer,&raw,&fold,&query},limits,r,e))return false;
 row("published_pb",label);n("verified",r.verified);n("published",r.published);n("work",r.work);n("total",r.source_score.score);n("ua",r.source_score.ua_score);n("reload_total",r.reload_score.score);n("reload_ua",r.reload_score.ua_score);n("classes",r.classes);n("elapsed_ns",clock_ns()-started);end();return r.verified&&r.published;
}
static void patterns(const char* event,const rs_local_spr_pattern_metrics& r){row("patterns",event);
#define N(x) n(#x,uint64_t(r.x))
 N(classes);N(active_classes);N(invariant_classes);N(constant_total);N(classification_work);N(mask_reads);N(copy_bytes);N(capacity_bytes);N(numeric_tile_classes);N(enabled);N(prepared);N(reused);N(cancelled);
#undef N
 end();}
static void execution(const char* event,const rs_spr_execution_metrics& r){row("execution",event);
#define N(x) n(#x,uint64_t(r.x))
 N(workers_requested);N(workers_used);N(lanes_peak);N(parallel_tiles);N(serial_tiles);N(serial_tail_tiles);N(submitted);N(succeeded);N(failed);N(peak_active_jobs);N(planning_work);N(kernel_work);N(reduction_work);N(scratch_peak_bytes);N(runtime_control_bytes);N(runtime_stack_bytes);N(joins);N(drains);N(total_ns);N(attempted);N(prepared);N(completed);N(cancelled);N(serial_fallback);N(joined);N(drained);
#undef N
 end();}
static void search(const char* event,const rs_local_spr_search_metrics& r){row("search",event);
#define N(x) n(#x,uint64_t(r.x))
 N(outcome);N(stop);N(initial_rng_state);N(attempted_rng_state);N(next_rng_state);N(rng_draws);N(starts_attempted);N(starts_finished);N(start_duplicates);N(endpoint_duplicates);N(sweeps_attempted);N(sweeps_completed);N(strict_steps);N(plateaus);N(moves_scored);N(keys);N(key_bytes);N(key_peak_bytes);N(visited_duplicates);N(donors);N(best_donor);N(work);N(seed_work);N(start_work);N(sweep_work);N(key_work);N(publication_work);N(topology_rebuilds);N(topology_work);N(copy_bytes);N(tiles);N(frozen_cells);N(patched_cells);N(reused_rows);N(endpoint_materializations);N(endpoint_verifications);N(score);N(ua_score);N(prepared);N(retained);N(retained_is_seed);N(completed);N(improved);N(no_eligible);N(cancelled);
#undef N
 n("stop_error_code",uint64_t(r.stop_error.code));n("seed_verified",r.seed_verification.completed);n("seed_total",r.seed_verification.score);n("seed_ua",r.seed_verification.ua_score);end();patterns(event,r.patterns);execution(event,r.execution);
 for(unsigned i=0;i<2;++i){const auto& s=r.start[i];row("start",event);
#define N(x) n(#x,uint64_t(s.x))
 N(ordinal);N(duplicate_of);N(initial_rng_state);N(attempted_rng_state);N(next_rng_state);N(rng_draws);N(perturbations);N(sweeps);N(moves_scored);N(strict_steps);N(contextual_total);N(score);N(ua_score);N(donor);N(stop);N(attempted);N(start_duplicate);N(endpoint_duplicate);N(verified);N(completed);N(plateau);N(no_eligible);
#undef N
 n("index",i);end();}
 const auto& p=r.protection;row("protection",event);
#define N(x) n(#x,uint64_t(p.x))
 N(requested);N(unique);N(relevant);N(trivial);N(initial_raw_moves);N(initial_eligible_moves);N(current_raw_moves);N(current_eligible_moves);N(rebuilds);N(pair_tests);N(excluded_pairs);N(work);N(binding_work);N(index_work);N(count_work);N(copy_bytes);N(capacity_bytes);N(enabled);N(bound);N(counts_complete);N(raw_empty);N(no_eligible);N(cancelled);
#undef N
 end();}
static void progress(const char* event,const rs_local_spr_session_metrics& r){row("session",event);n("phase_value",uint64_t(r.phase));n("paused",r.phase==rs_local_spr_session_phase::paused);n("complete",r.phase==rs_local_spr_session_phase::complete);n("finished",r.phase==rs_local_spr_session_phase::finished);n("setup_work",r.setup_work);n("clone_work",r.clone_work);n("copy_bytes",r.copy_bytes);n("advances",r.advances);n("max_work",r.limits.local.kernel.work.max_work);n("starts",r.limits.starts);n("workers",r.limits.local.workers);n("tile",r.limits.local.kernel.tile_classes);n("max_classes",r.limits.local.kernel.max_classes);n("max_sweeps",r.limits.max_sweeps);n("perturbations",r.limits.perturbations);n("max_keys",r.limits.max_keys);n("max_donors",r.limits.max_donors);n("max_nodes",r.limits.local.max_nodes);n("max_moves",r.limits.local.max_moves);n("max_trials",r.limits.local.max_trials);n("factor",r.limits.local.factor_invariant_patterns);n("context_work",r.context.work);n("preparation_work",r.preparation.work);end();
 const auto& c=r.context;row("owned_context",event);
#define N(x) n(#x,uint64_t(c.x))
 N(status);N(cut);N(parent);N(part_leaves);N(carrier_forms);N(classes);N(classes_completed);N(sites);N(logical_leaves);N(work);N(tiles);N(max_tile_classes);N(node_class_cells);N(outside_steps);N(baseline_total);N(baseline_ua);N(identity_total);N(prepared);N(cancelled);N(root_cut);
#undef N
 end();const auto& p=r.preparation;row("owned_preparation",event);
#define N(x) n(#x,uint64_t(p.x))
 N(status);N(anchor_cut);N(nodes);N(leaves);N(classes);N(sites);N(cuts);N(moves);N(work);N(copy_bytes);N(tile_classes);N(scratch_bytes);N(prepared);N(cancelled);
#undef N
 n("profile_classes",p.patterns.classes);n("active_classes",p.patterns.active_classes);n("invariant_classes",p.patterns.invariant_classes);n("classification_work",p.patterns.classification_work);n("mask_reads",p.patterns.mask_reads);n("profile_copy_bytes",p.patterns.copy_bytes);n("profile_capacity_bytes",p.patterns.capacity_bytes);n("numeric_tile_classes",p.patterns.numeric_tile_classes);n("profile_reused",p.patterns.reused);end();search(event,r.search);}
static void persisted(const char* event,const rs_local_spr_persistence_metrics& r,uint64_t elapsed){row("persistence",event);
#define N(x) n(#x,uint64_t(r.storage.x))
 N(work);N(identity_work);N(structure_work);N(cache_work);N(io_work);N(rebuild_work);N(bytes);N(mapped_bytes);N(copy_bytes);N(io_peak_bytes);N(query_peak_bytes);N(attempted);N(completed);N(published);N(restored);N(cancelled);N(integrity_checked);N(carrier_matched);
#undef N
 n("context_work",r.context_work);n("preparation_work",r.preparation_work);n("witness_work",r.witness_work);n("elapsed_ns",elapsed);for(unsigned i=0;i<6;++i){char name[32]{};snprintf(name,sizeof name,"provider_limit_%u",i);n(name,r.provider_limits[i]);}end();progress(event,r.session);}
struct domains {memory_budget observations{64*mib},context{64*mib},owner{64*mib},scratch{64*mib},control{64*mib},output{64*mib},io{uint64_t{1}<<30};
 rs_local_spr_session_budgets budgets(){return {&observations,&context,&owner,&scratch,&control};}
 void report(const char* event){memory_budget* all[]{&observations,&context,&owner,&scratch,&control,&output,&io};const char* names[]{"observations","context","owner","scratch","control","output","io"};for(unsigned i=0;i<7;++i){row("budget",event);printf(",\"role\":\"%s\"",names[i]);n("current",all[i]->current());n("peak",all[i]->peak());n("copy_bytes",all[i]->tracked_copy_bytes());end();}}
};
static bool collection(rs_local_spr_collection& points,const rs_local_spr_search_metrics& metrics,const char* directory,const char* identity_path,rs_fold (&aliases)[3],uint64_t& count,error& e){if(!points.usable()||points.donor_count()!=metrics.donors||metrics.donors>2)return bad(e,"collection donor count differs");
 const auto* best=points.best_view(e);if(!best||!aliases[count++].share_from(*best,e))return false;
 for(uint64_t i=0;i<points.donor_count();++i){const auto* donor=points.donor_at(i,e);if(!donor||!aliases[count++].share_from(*donor,e))return false;}
 row("collection");n("donors",points.donor_count());n("aliases",count);end();(void)directory;(void)identity_path;return true;}
static int acquire(const experiment& x,const char* mode,const char* bank_path,const char* builder_path,const char* directory,uint32_t workers,bool factor,unsigned selected,const char* prefix,const char* basis_path) {
 error e{};domains d{};const auto limits=policy(workers,factor);const uint64_t seed=selected?1663341875487337596ULL:4354685564936845373ULL;const bool legacy=!strcmp(mode,"legacy"),resume=!strcmp(mode,"resume"),save_only=!strcmp(mode,"prefix");
 char identity_path[4096]{},checkpoint_path[4096]{},target[4096]{};if(!path(identity_path,resume?prefix:directory,"source.identity",e)||!path(checkpoint_path,resume?prefix:directory,"paused.session",e))return problem("paths",e);
 row("policy");n("pid",uint64_t(getpid()));n("workers",workers);n("factor",factor);n("locus",selected);n("seed",seed);n("starts",2);n("max_sweeps",3);n("perturbations",1);n("max_nodes",23);n("max_moves",512);n("max_trials",512);n("max_keys",32);n("max_donors",2);n("configured_tile",64);n("context_tile",16);n("max_work",cap);n("role_limit",64*mib);n("io_limit",uint64_t{1}<<30);n("outer_transaction_continuation",0);end();
 int result{};const auto started=clock_ns();{
 rs_fold aliases[3]{};uint64_t alias_count{};rs_local_spr_session_metrics metric{};rs_local_spr_session session{};
 auto run=[&]()->int {
  if(resume){
   {memory_budget input{512*mib};workspace w{input,options()};rs_fold_handle source{};uint64_t cuts[8]{};if(!load_pair(w,x,bank_path,builder_path,source,cuts,e))return problem("basis_pair",e);
    object_handle raw{};rs_fold_handle independent{};resident_rs_fold_report loaded{};
    if(!w.load("independent_basis_raw",basis_path,raw,e)||!w.create_rs_fold("independent_basis",raw,rs_normalization::input_order_left_comb,{cap},independent,loaded,e)||!w.drop_graph(raw,e))return problem("independent_basis_load",e);
    const auto* basis=w.rs_fold_view(independent,e);if(!basis||!identity(*basis,identity_path,false,"basis",e)||!publish(*basis,directory,"basis",identity_path,e))return problem("basis_identity",e);
    rs_local_spr_persistence_metrics restored{};const auto t=clock_ns();const bool accepted=session.restore(*basis,checkpoint_path,d.budgets(),{.memory=&d.output},d.io,persistence(),restored,e);persisted("restored",restored,clock_ns()-t);metric=restored.session;if(!accepted)return problem("restore",e);
   }
   row("input_domains_retired","restored");n("wrappers_and_providers",1);end();
   if(!path(target,directory,"unchanged.session",e))return problem("resave_path",e);rs_local_spr_persistence_metrics saved{};const auto t=clock_ns();const bool accepted=session.checkpoint(target,d.io,persistence(),saved,e);persisted("unchanged_resave",saved,clock_ns()-t);if(!accepted)return problem("unchanged_resave",e);
  }else{
   {memory_budget input{512*mib},co{64*mib},query{64*mib},owner{64*mib},scratch{64*mib};workspace w{input,options()};rs_fold_handle source{};uint64_t cuts[8]{};
    if(!load_pair(w,x,bank_path,builder_path,source,cuts,e))return problem("actual_pair",e);const auto* f=w.rs_fold_view(source,e);if(!f||!identity(*f,identity_path,true,"source",e))return problem("source_identity",e);
    if(!publish(*f,directory,"seed",identity_path,e))return problem("seed_publish",e);uint64_t cut{};if(!locus(*f,selected,cut,e))return problem("select_locus",e);
    rs_context context{};rs_context_metrics cr{};rs_context_limits c{};c.work={cap};c.tile_classes=16;rs_local_spr prepared{};rs_local_spr_preparation_metrics pr{};
    auto captured=limits.local;captured.kernel.tile_classes=16; // Frozen ordinary BANK/builder numerical ceiling, requested search ceiling remains64.
    const auto t=clock_ns();if(!context.initialize(*f,cut,co,query,c,cr,e)||!prepared.initialize_protected(context,cuts,size_t(x.ports),owner,scratch,captured,pr,e))return problem("prepare",e);
    row("input_preparation");n("context_work",cr.work);n("local_work",pr.work);n("captured_tile",pr.tile_classes);n("elapsed_ns",clock_ns()-t);end();patterns("input_preparation",pr.patterns);
    if(legacy){rs_fold borrowed[3]{};uint64_t borrowed_count{};rs_local_spr_collection points{};rs_local_spr_search_metrics r{};const auto t2=clock_ns();const auto outcome=rs_local_spr_multistart(prepared,seed,d.control,{.memory=&d.output},limits,points,r,e);row("legacy_call");n("outcome",uint64_t(outcome));n("matches_report",outcome==r.outcome);n("elapsed_ns",clock_ns()-t2);end();search("final",r);if(outcome==rs_local_spr_outcome::unavailable||outcome!=r.outcome||!collection(points,r,directory,identity_path,borrowed,borrowed_count,e))return problem("legacy",e);
     // Legacy aliases still borrow original observation providers. Publish while
     // those providers live; their lifetime contract is deliberately unchanged.
     for(uint64_t i=0;i<borrowed_count;++i){char label[32]{};if(i)snprintf(label,sizeof label,"donor-%llu",U(i-1));else strcpy(label,"best");if(!publish(borrowed[i],directory,label,identity_path,e))return problem("legacy_publish",e);}
    }else{const auto t2=clock_ns();const bool accepted=session.begin(prepared,seed,d.budgets(),{.memory=&d.output},limits,metric,e);row("owned_begin_wall");n("accepted",accepted);n("elapsed_ns",clock_ns()-t2);end();progress("begun",metric);if(!accepted)return problem("owned_begin",e);}
   }
   row("input_domains_retired",legacy?"legacy_after_publication":"owned");n("wrappers_and_providers",1);end();if(legacy)return 0;
   const bool zero=session.advance(0,metric,e);progress("zero",metric);if(!zero)return problem("zero_observation",e);
   const bool first=session.advance(1,metric,e);progress("paused",metric);if(!first)return problem("first_start",e);
   if(metric.phase!=rs_local_spr_session_phase::paused||metric.search.starts_finished!=1||metric.search.starts_attempted!=1)return problem("useful_complete_start_pause",(bad(e,"missing useful one-start pause"),e));
   rs_local_spr_persistence_metrics saved{};const auto t=clock_ns();const bool accepted=session.checkpoint(checkpoint_path,d.io,persistence(),saved,e);persisted("saved",saved,clock_ns()-t);if(!accepted)return problem("checkpoint",e);
   rs_local_spr_session_metrics after{};if(!session.inspect(after,e))return problem("post_save_inspect",e);progress("after_save",after);metric=after;if(save_only)return 0;
  }
  // Exactly the remaining allowance: restore is continuation, never replay.
  const bool second=session.advance(1,metric,e);progress("advanced_final",metric);if(!second)return problem("second_start",e);
  {rs_local_spr_collection points{};const auto t=clock_ns();const bool accepted=session.finish(points,metric,e);row("finish_wall");n("accepted",accepted);n("elapsed_ns",clock_ns()-t);end();progress("final",metric);if(!accepted)return problem("finish",e);if(!collection(points,metric.search,directory,identity_path,aliases,alias_count,e))return problem("collection",e);}
  session.reset();row("owned_wrappers_retired");n("session_and_collection",1);end();d.report("aliases_live");
  for(uint64_t i=0;i<alias_count;++i){char label[32]{};if(i)snprintf(label,sizeof label,"donor-%llu",U(i-1));else strcpy(label,"best");if(!publish(aliases[i],directory,label,identity_path,e))return problem("alias_publish",e);}
  return 0;
 };result=run();session.reset();}
 d.report("all_wrappers_retired");row("native_end");n("result",result);n("elapsed_ns",clock_ns()-started);end();return result;
}
int main(int argc,char** argv){setvbuf(stdout,nullptr,_IONBF,0);experiment x{};
 if(argc!=11||!read_plan(argv[4],x)){fputs("usage: session365_adapter MODE BANK CB2 PLAN OUTDIR WORKERS FACTOR LOCUS PREFIX_OR_DASH BASIS_PB_OR_DASH\n",stderr);return 2;}
 if(strcmp(argv[1],"legacy")&&strcmp(argv[1],"stepped")&&strcmp(argv[1],"prefix")&&strcmp(argv[1],"resume"))return 2;
 char* tail{};const auto workers=strtoull(argv[6],&tail,10);if(!tail||*tail||(workers!=1&&workers!=4))return 2;if(strcmp(argv[7],"0")&&strcmp(argv[7],"1"))return 2;
 const auto selected=strtoull(argv[8],&tail,10);if(!tail||*tail||selected>1)return 2;const bool factor=argv[7][0]=='1';if(!factor&&workers!=1)return 2;
 return acquire(x,argv[1],argv[2],argv[3],argv[5],uint32_t(workers),factor,unsigned(selected),argv[9],argv[10]);}
