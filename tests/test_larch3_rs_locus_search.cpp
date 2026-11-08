#include "rs_local_descent_original_model.hpp"
#include "rs_preparation_reuse_fixture.hpp"
#include <ogi_phylo/rs_local_spr_search.hpp>
#include <ogi_phylo/larch3.hpp>
#include <unistd.h>
using namespace ogi_phylo;namespace f=descent358;namespace p=preparation356;namespace l=ogi_phylo::larch3;
namespace {
bool armed{},hit{};uint64_t allocation{},target{};
uint64_t calls{},successes{},rollback{},partial{},late{},owned{},old_histories{},paused_histories{};
struct files {char input[2][768]{},donor[2][768]{},history[4][768]{},owned[768]{},coordinates[768]{};
 explicit files(const char* dir){for(unsigned i=0;i<2;++i){CHECK358(snprintf(input[i],sizeof input[i],"%s/%s.pb",dir,i?"flat":"strict")>0);
   CHECK358(snprintf(donor[i],sizeof donor[i],"%s/%s-donor.pb",dir,i?"flat":"strict")>0);}
  for(unsigned i=0;i<4;++i)CHECK358(snprintf(history[i],sizeof history[i],"%s/history-%u.pb",dir,i)>0);
  CHECK358(snprintf(owned,sizeof owned,"%s/owned.pb",dir)>0&&snprintf(coordinates,sizeof coordinates,"%s/coordinates.tsv",dir)>0);}};
void emit(const files& q){for(unsigned i=0;i<2;++i){f::data d{};d.flat=i;f::write(q.input[i],f::literal(),d);f::write(q.donor[i],f::outside_donor(),d);}
 for(unsigned i=0;i<4;++i)p::write(q.history[i],rs_part_family_test::display(i==1?1:i==3?2:0,i==2?1:0),rs_part_family_test::observations());
 memory_budget memory{128*f::mib};{rs_fold fold{};f::initialize(fold,memory,f::literal(),{});uint64_t ids[f::old::max_nodes]{};
  f::old::coordinates(fold,fold.root(),f::literal(),f::literal().root,ids);FILE* file=fopen(q.coordinates,"wx");CHECK358(file);
  for(unsigned i=0;i<63;++i)CHECK358(fprintf(file,"%u %llu\n",i,(unsigned long long)ids[i])>0);CHECK358(!fclose(file));}CHECK358(!memory.current());}
rs_local_spr_search_limits limits(unsigned starts=4,unsigned sweeps=3,unsigned perturb=1){rs_local_spr_search_limits out{};out.starts=starts;out.max_sweeps=sweeps;out.perturbations=perturb;out.max_donors=8;out.max_keys=128;out.local.kernel.work.max_work=1000000000;return out;}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle h){l::rs_part_bank_stats r{};error e{};CHECK358(w.inspect_rs_part_bank(h,r,e));return r;}
void same(const l::rs_part_bank_stats& a,const l::rs_part_bank_stats& b){CHECK358(a.version==b.version&&a.donor_count==b.donor_count&&a.anchor_cut==b.anchor_cut&&a.cursor_available==b.cursor_available&&a.next_rng_state==b.next_rng_state&&a.lineage_rounds==b.lineage_rounds);
 CHECK358(a.family.derivations==b.family.derivations&&a.family.seed_score==b.family.seed_score&&a.family.seed_ua_score==b.family.seed_ua_score);}
void stream_same(const l::rs_conditional_accumulation_info& a,const l::rs_conditional_accumulation_info& b){CHECK358(a.stream.configured&&b.stream.configured&&a.stream.next_rng_state==b.stream.next_rng_state&&a.stream.work==b.stream.work&&a.stream.batches_committed==b.stream.batches_committed&&a.stream.sources_committed==b.stream.sources_committed);}
struct setup {l::rs_fold_handle source{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};l::rs_conditional_chart_session_handle old{};
 l::resident_rs_conditional_session_report history{};l::rs_conditional_accumulation_info stream{};l::rs_part_bank_stats before{};rs_conditional_chart_metrics owner{};};
setup begin(l::workspace& w,const files& q,bool flat,bool protected_inner=false){setup out{};error e{};out.source=p::load(w,"carrier",q.input[flat]);const auto donor=p::load(w,"outside",q.donor[flat]);
 const auto* source=w.rs_fold_view(out.source,e);CHECK358(source);uint64_t ids[f::old::max_nodes]{};const auto t=f::literal();f::old::coordinates(*source,source->root(),t,t.root,ids);
 l::resident_rs_part_bank_report bank{};CHECK358(w.begin_rs_part_bank("bank",out.source,{p::text("descent358-leaf-008"),2},{},l::rs_part_bank_mode::partitioned,out.bank,bank,e));
 l::resident_rs_part_bank_chart_add_report added{};CHECK358(w.add_rs_part_bank_chart(out.bank,donor,32,32,{},added,e)&&added.source_added&&added.published&&!added.primary_changed&&w.drop_rs_fold(donor,e));
 const rs_conditional_port_spec plan[]{{ids[unsigned(t.anchor)],rs_conditional_port_role::mandatory},{ids[unsigned(t.part)],rs_conditional_port_role::mandatory},{ids[32],rs_conditional_port_role::mandatory}};
 l::resident_rs_conditional_builder_report built{};const bool ok=w.begin_rs_conditional_chart_builder("builder",out.bank,plan,protected_inner?3:2,{protected_inner?2u:6u,7},{},out.builder,built,e);
 if(!ok)fprintf(stderr,"descent358 builder code=%u offset=%llu %s\n",unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");CHECK358(ok);
 CHECK358(w.inspect_rs_conditional_chart_builder(out.builder,out.owner,e)&&out.owner.active_words_available&&out.owner.active_words==1);
 CHECK358(w.begin_rs_conditional_chart_search("old",out.builder,{},out.old,out.history,e));
 l::resident_rs_conditional_accumulation_report configured{};CHECK358(w.begin_rs_conditional_chart_accumulation(out.builder,123,1,{6,6},{},configured,e));
 CHECK358(w.inspect_rs_conditional_chart_accumulation(out.builder,out.stream,e));out.before=stats(w,out.bank);return out;}
void history(l::workspace& w,const setup& s){l::resident_rs_conditional_session_report now{};error e{};CHECK358(w.inspect_rs_conditional_chart_session(s.old,now,e));
 CHECK358(now.progress.version==s.history.progress.version&&now.progress.work==s.history.progress.work&&now.progress.prefixes_completed==s.history.progress.prefixes_completed&&now.progress.search.upper_bound==s.history.progress.search.upper_bound);++old_histories;}
void empty(l::workspace& w){l::workspace_snapshot r{};error e{};CHECK358(w.list_objects(r,e)&&!w.object_count()&&!r.graph_count&&!r.fold_count&&!r.has_part_bank&&!r.private_owned_bytes&&!r.private_reserved_bytes);}
struct observed {uint64_t allocations{},work{},bank_work{},builder_work{};bool committed{},published{};};
observed one(const files& q,bool flat,storage_backend backend,uint64_t failure=0,uint64_t allowance=1000000000,bool capped=false,bool protected_inner=false){
 f::phase="transactional verified multistart donors, old histories and sampled RNG";memory_budget memory{128*f::mib};observed result{};const auto seed=uint64_t{19};auto policy=limits(4,capped?1:3,1);policy.local.kernel.work.max_work=allowance;
 f::data data{};data.flat=flat;const auto truth=f::predict(f::literal(),data,seed,{4,unsigned(policy.max_sweeps),1});
 {l::workspace w{memory,p::options(backend)};error e{};const auto s=begin(w,q,flat,protected_inner);l::rs_fold_handle point{};l::resident_rs_locus_search_report r{};
  target=failure;allocation=0;hit=false;CHECK358(!armed);armed=true;
  const auto outcome=w.create_rs_locus_search("best",s.source,s.builder,{p::text("descent358-leaf-000"),7},0,seed,policy,point,r,e);
  armed=false;result={allocation,r.work,r.bank_work,r.builder_work,r.domains_committed,r.published};++calls;
  CHECK358(r.work<=allowance&&r.initial_rng_state==seed);history(w,s);l::rs_conditional_accumulation_info current{};CHECK358(w.inspect_rs_conditional_chart_accumulation(s.builder,current,e));stream_same(s.stream,current);
  if(outcome==rs_local_spr_outcome::unavailable){if(failure)CHECK358(hit);CHECK358(!r.published&&!r.domains_committed&&!point.generation&&r.next_rng_state==seed);same(s.before,stats(w,s.bank));
    rs_conditional_chart_metrics owner{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,owner,e)&&owner.owner.version==s.owner.owner.version&&owner.owner.donors==s.owner.owner.donors);CHECK358(current.current==s.stream.current);++rollback;late+=r.bank_work||r.builder_work;}
  else{CHECK358(r.published&&r.domains_committed&&point.generation&&r.optimization.retained);const auto* actual=w.rs_fold_view(point,e);CHECK358(actual);f::observations(*actual,f::literal(),data);
    if(outcome==rs_local_spr_outcome::complete){CHECK358(truth.complete&&r.optimization.completed&&r.optimization.score==truth.optimum.total&&r.optimization.ua_score==truth.optimum.ua);
      f::verify(*actual,truth.best,data);CHECK358(r.optimization.next_rng_state==truth.rng&&r.next_rng_state==truth.rng);++successes;}
    else{CHECK358(!r.optimization.completed);const auto observed=f::read(*actual);bool verified=f::same_ordered(observed,observed.root,f::literal(),f::literal().root);
      for(unsigned i=0;i<4;++i)if(r.optimization.start[i].verified)verified=verified||f::same_ordered(observed,observed.root,truth.starts[i].endpoint,truth.starts[i].endpoint.root);
      CHECK358(verified);const auto score=f::score(observed,data);CHECK358(score.total==r.optimization.score&&score.ua==r.optimization.ua_score);++partial;}
    const auto after=stats(w,s.bank);CHECK358(after.donor_count==s.before.donor_count+r.donors_published&&r.donors_published<=r.optimization.donors);
    rs_conditional_chart_metrics builder_after{};CHECK358(w.inspect_rs_conditional_chart_builder(s.builder,builder_after,e)&&builder_after.owner.donors==after.donor_count);
    if(r.donors_published)CHECK358(builder_after.owner.version==r.update.update.after.version&&builder_after.owner.donors==r.update.update.after.donors);
    else CHECK358(builder_after.owner.version==s.owner.owner.version);
    if(!failure&&allowance==1000000000){CHECK358(r.donors_published==truth.donor_count&&r.optimization.strict_steps==truth.steps);}
    CHECK358(w.drop_rs_fold(s.source,e)&&w.drop_rs_conditional_chart_builder(s.builder,e)&&w.retire_rs_part_bank(s.bank,e));
    const auto* owned_point=w.rs_fold_view(point,e);CHECK358(owned_point);f::observations(*owned_point,f::literal(),data);
    l::resident_rs_checkpoint_report checkpoint{};CHECK358(w.rs_checkpoint(point,q.owned,{},checkpoint,e)&&checkpoint.checkpoint.verified&&checkpoint.checkpoint.published);
    CHECK358(w.drop_rs_fold(point,e));const auto reload=p::load(w,"reload",q.owned);const auto* fresh=w.rs_fold_view(reload,e);CHECK358(fresh);f::observations(*fresh,f::literal(),data);
    l::resident_rs_score_report scored{};CHECK358(w.rs_score(reload,{},scored,e)&&scored.scoring.score==r.optimization.score&&scored.scoring.ua_score==r.optimization.ua_score);
    CHECK358(w.drop_rs_fold(reload,e)&&!unlink(q.owned));++owned;
  }
  if(outcome==rs_local_spr_outcome::unavailable)CHECK358(w.drop_rs_fold(s.source,e)&&w.drop_rs_conditional_chart_builder(s.builder,e)&&w.retire_rs_part_bank(s.bank,e));
  l::rs_fold_handle previous{};l::resident_rs_conditional_session_report old{};CHECK358(w.finish_rs_conditional_chart_session("previous",s.old,previous,old,e));const auto* before=w.rs_fold_view(previous,e);CHECK358(before);f::verify(*before,f::literal(),data);
  CHECK358(w.drop_rs_conditional_chart_session(s.old,e)&&w.drop_rs_fold(previous,e));empty(w);
 }
 CHECK358(!memory.current()&&!armed);return result;
}
uint64_t history_cut(const rs_fold& fold,uint64_t bits){uint64_t result=p::none;
 for(uint64_t id=0;id<fold.node_count();++id){auto cursor=fold.begin_clade(id);uint64_t leaf{},members{};
  while(fold.next_clade(cursor,leaf)){CHECK358(leaf<8);members|=uint64_t{1}<<leaf;}
  if(members==bits){CHECK358(result==p::none);result=id;}}
 CHECK358(result!=p::none);return result;}
void paused_history(const files& q){f::phase="genuine held LB18<UB20 paused query survives new-operation denials";memory_budget memory{128*f::mib};
 {l::workspace w{memory,p::options()};error e{};const auto source=p::load(w,"carrier",q.history[0]);l::rs_part_bank_handle bank{};l::resident_rs_part_bank_report begun{};
  CHECK358(w.begin_rs_part_bank("bank",source,{p::text("family-complete-original-leaf-a"),6},{},l::rs_part_bank_mode::partitioned,bank,begun,e));
  for(unsigned i=1;i<4;++i){const auto donor=p::load(w,"donor",q.history[i]);l::resident_rs_part_bank_chart_add_report r{};CHECK358(w.add_rs_part_bank_chart(bank,donor,6,6,{},r,e)&&r.source_added&&w.drop_rs_fold(donor,e));}
  const auto* view=w.rs_fold_view(source,e);CHECK358(view);const rs_conditional_port_spec plan[]{{history_cut(*view,63),rs_conditional_port_role::mandatory},{history_cut(*view,3),rs_conditional_port_role::optional},{history_cut(*view,24),rs_conditional_port_role::optional}};
  l::rs_conditional_chart_builder_handle builder{};l::resident_rs_conditional_builder_report built{};CHECK358(w.begin_rs_conditional_chart_builder("builder",bank,plan,3,{2,6},{},builder,built,e));
  l::rs_conditional_chart_session_handle old{};l::resident_rs_conditional_session_report before{};CHECK358(w.begin_rs_conditional_chart_search("old",builder,{},old,before,e));
  CHECK358(before.progress.phase==rs_chart_session_phase::paused&&before.progress.search.lower_bound==18&&before.progress.search.upper_bound==20);
  const auto bank_before=stats(w,bank);const auto mirror=p::load(w,"mirror",q.history[0]);
  for(unsigned mode=0;mode<2;++mode){auto policy=limits();if(!mode)policy.local.kernel.work.max_work=0;l::rs_fold_handle denied{};l::resident_rs_locus_search_report r{};
   CHECK358(w.create_rs_locus_search("denied",mode?mirror:source,builder,{p::text("family-complete-original-leaf-a"),6},0,19,policy,denied,r,e)==rs_local_spr_outcome::unavailable);
   CHECK358(!r.published&&!denied.generation&&r.next_rng_state==19);same(bank_before,stats(w,bank));l::resident_rs_conditional_session_report after{};CHECK358(w.inspect_rs_conditional_chart_session(old,after,e));
   CHECK358(after.progress.phase==before.progress.phase&&after.progress.work==before.progress.work&&after.progress.version==before.progress.version&&after.progress.prefixes_completed==before.progress.prefixes_completed);++paused_histories;}
  CHECK358(w.drop_rs_fold(mirror,e)&&w.drop_rs_fold(source,e)&&w.drop_rs_conditional_chart_builder(builder,e)&&w.retire_rs_part_bank(bank,e));
  l::resident_rs_conditional_session_report progress{};CHECK358(w.advance_rs_conditional_chart_session(old,1,progress,e));l::rs_fold_handle point{};CHECK358(w.finish_rs_conditional_chart_session("previous",old,point,progress,e));
  const auto* actual=w.rs_fold_view(point,e);CHECK358(actual);p::observations(*actual,rs_part_family_test::observations());l::resident_rs_score_report scored{};CHECK358(w.rs_score(point,{},scored,e)&&scored.scoring.score==20&&scored.scoring.ua_score==2);
  CHECK358(w.drop_rs_conditional_chart_session(old,e)&&w.drop_rs_fold(point,e));empty(w);}
 CHECK358(!memory.current());}
void grammar(){const char* good[]{"rs_locus_search(dst,src,builder,clade(\"descent358-leaf-000\",7),0,19,4);","const n=2+5;const s=2*2;rs_locus_search(dst,src,builder,clade(\"descent358-leaf-000\",n),0,19,s);"};
 const char* bad[]{"rs_locus_search(dst,src,builder,clade(\"x\",7),0,19);","rs_locus_search(dst,src,builder,clade(\"x\",7),0,19,4,9,8);","rs_locus_search(dst,src,7,clade(\"x\",7),0,19,4);"};
 const unsigned workers[]{1,4};for(auto n:workers){memory_budget memory{16*f::mib};{for(auto text:good){l::command_frontend front{memory};error e{};CHECK358(front.begin(p::text(text),e)&&front.refine(n,e)==l::parse_status::ready);}
   for(auto text:bad){l::command_frontend front{memory};error e{};CHECK358(front.begin(p::text(text),e)&&front.refine(n,e)==l::parse_status::invalid);}}CHECK358(!memory.current());}}
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){if(armed){++allocation;if(target&&allocation==target){hit=true;return nullptr;}}return __real_malloc(bytes);}
int main(int argc,char** argv){if(argc==3&&!strcmp(argv[1],"--emit")){files q{argv[2]};emit(q);return 0;}CHECK358(argc==1);
 char dir[]="/tmp/ogi-descent358-resident-XXXXXX";CHECK358(mkdtemp(dir));files q{dir};emit(q);
 const auto full=one(q,false,storage_backend::chain);CHECK358(full.work>1&&full.allocations&&full.bank_work&&full.builder_work);
 one(q,false,storage_backend::cdra);one(q,true,storage_backend::chain);one(q,false,storage_backend::chain,0,1000000000,true);
 const auto short_work=one(q,false,storage_backend::chain,0,full.work-1);CHECK358(!short_work.published&&!short_work.committed&&(short_work.bank_work||short_work.builder_work));
 const auto protected_failure=one(q,false,storage_backend::chain,0,1000000000,false,true);CHECK358(!protected_failure.published&&!protected_failure.committed);
 const auto prefix=full.allocations<32?full.allocations:32;for(uint64_t i=1;i<=prefix;++i)one(q,false,storage_backend::chain,i);
 const auto first=full.allocations>32?full.allocations-31:prefix+1;
 for(uint64_t i=first;i<=full.allocations;++i)if(i>prefix)one(q,false,storage_backend::chain,i);
 one(q,false,storage_backend::chain,full.allocations+1);paused_history(q);grammar();
 CHECK358(successes>=3&&rollback&&late&&owned&&old_histories==calls&&paused_histories==2);printf("descent358 resident PASS calls=%llu complete=%llu rollback=%llu late=%llu incomplete=%llu owned=%llu paused=%llu artifacts=%s\n",(unsigned long long)calls,(unsigned long long)successes,(unsigned long long)rollback,(unsigned long long)late,(unsigned long long)partial,(unsigned long long)owned,(unsigned long long)paused_histories,dir);}
