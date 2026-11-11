#include "batch_math.hpp"
#include "batch_fault.hpp"
using namespace ogi_phylo;
namespace q=batch372;
namespace {
uint64_t preparations{},literal_candidates{},pair_checks{},sweep_checks{},mask_cases{},incomplete_checks{},fault_checks{},retirement_checks{},strict_ties{},joined_checks{};
struct fixture {
 q::tree literal{};q::data input{};q::protection marks{};
 memory_budget observations{256*q::mib},context_owner{64*q::mib},query{64*q::mib},owner{64*q::mib},scratch{32*q::mib};
 rs_fold source{};rs_context context{};rs_local_spr local{};rs_local_spr_preparation_metrics preparation{};
 uint64_t ids[q::old::max_nodes]{};q::oracle oracle{};
 fixture(const q::tree& t,const q::data& d,q::protection protection={},bool factor=true,uint32_t batch=8,uint64_t tile=3,uint32_t workers=1):literal{t},input{d},marks{protection}{
  q::initialize(source,observations,t,d);q::old::coordinates(source,source.root(),t,t.root,ids);oracle=q::predict(t,d,ids,marks);literal_candidates+=oracle.raw.count;
  rs_context_metrics cm{};error e{};rs_context_limits context_limits{};context_limits.work.max_work=1000000000;context_limits.tile_classes=tile;
  CHECK372(context.initialize(source,ids[unsigned(t.part)],context_owner,query,context_limits,cm,e));
  rs_local_spr_limits limits{};limits.kernel=context_limits;limits.factor_invariant_patterns=factor;limits.cut_batch=batch;limits.workers=workers;
  uint64_t cuts[16]{};
  for(unsigned m=0;m<marks.count;++m){bool found{};for(unsigned n=0;n<t.count;++n)if(q::old::members(t,int(n))==marks.members[m]){cuts[m]=ids[n];found=true;break;}CHECK372(found);}
  const bool ok=marks.count?local.initialize_protected(context,cuts,marks.count,owner,scratch,limits,preparation,e):local.initialize(context,owner,scratch,limits,preparation,e);
  CHECK372(ok&&local.usable()&&preparation.prepared);++preparations;
  for(auto& cut:cuts)cut=q::none;
  CHECK372(preparation.classes==source.observations().class_count()&&preparation.sites==d.sites());
  CHECK372(preparation.moves==oracle.raw.count);
  if(marks.count)CHECK372(preparation.protection.current_eligible_moves==oracle.eligible&&preparation.protection.counts_complete);
 }
};
rs_local_spr_limits limits(uint32_t batch,bool factor=true,uint64_t tile=3,uint32_t workers=1){rs_local_spr_limits l{};l.cut_batch=batch;l.factor_invariant_patterns=factor;l.kernel.tile_classes=tile;l.kernel.work.max_work=1000000000;l.workers=workers;return l;}
void zero_batch(const rs_local_spr_batch_metrics& b){CHECK372(!b.requested&&!b.max_cuts_used&&!b.batches_started&&!b.batches_completed&&!b.freezes&&!b.cut_replays&&!b.target_rows&&!b.copy_bytes&&!b.metadata_capacity_bytes&&!b.subtotal_capacity_bytes);}
void profile(fixture& f,bool enabled){
 error e{};const auto& p=f.preparation.patterns;const auto classes=f.preparation.classes;CHECK372(p.enabled==enabled&&p.active_classes+p.invariant_classes==classes);if(enabled)CHECK372(p.prepared);
 bool seen[64]{};CHECK372(classes<=64);uint64_t contributions{};
 for(uint64_t i=0;i<p.active_classes;++i){uint64_t id=q::none;CHECK372(f.local.active_class_at(i,id,e)&&id<classes&&!seen[id]);seen[id]=true;}
 for(uint64_t i=0;i<p.invariant_classes;++i){rs_local_spr_invariant_pattern row{};CHECK372(f.local.invariant_pattern_at(i,row,e)&&row.class_id<classes&&!seen[row.class_id]);seen[row.class_id]=true;
  const auto* info=f.source.observations().class_info(row.class_id);CHECK372(info);const auto pattern=f.input.pattern(info->representative_site-1);
  const auto expected=q::multiply(f.oracle.seed.class_cost[pattern],info->weight);CHECK372(row.weighted_contribution==expected);contributions=q::add(contributions,row.weighted_contribution);
  // Every complete raw topology is re-scored by endpoint enumeration. This
  // proves the omitted weighted contribution is actually invariant here.
  for(unsigned k=0;k<f.oracle.raw.count;++k){const auto tree=q::apply(f.literal,f.oracle.raw.rows[k]);CHECK372(q::score(tree,f.input).class_cost[pattern]==f.oracle.seed.class_cost[pattern]);}
 }
 for(uint64_t c=0;c<classes;++c)CHECK372(seen[c]);CHECK372(contributions==p.constant_total);
 uint64_t unchanged=0xdeadbeef;CHECK372(!f.local.active_class_at(p.active_classes,unchanged,e)&&unchanged==0xdeadbeef);
 rs_local_spr_invariant_pattern sentinel{};sentinel.class_id=0xc0ffee;CHECK372(!f.local.invariant_pattern_at(p.invariant_classes,sentinel,e)&&sentinel.class_id==0xc0ffee);
 if(!enabled)CHECK372(p.active_classes==classes&&!p.invariant_classes&&!p.constant_total);
}
void all_pairs(fixture& f,uint64_t tile){error e{};unsigned ordinal{};const auto owner=f.owner.current(),scratch=f.scratch.current();
 for(unsigned n=0;n<f.oracle.raw.count;++n){const auto pair=f.oracle.raw.rows[f.oracle.order[n]];const auto candidate=q::apply(f.literal,pair);const bool eligible=q::preserves(candidate,f.marks);
  rs_context_limits l{};l.tile_classes=tile;l.work.max_work=1000000000;rs_local_spr_score_metrics scored{};
  const bool ok=f.local.score_pair({f.ids[pair.cut],f.ids[pair.target]},l,scored,e);CHECK372(ok==eligible);
  if(!eligible){CHECK372(!scored.completed&&!scored.contextual_total);continue;}
  const auto truth=q::score(candidate,f.input);CHECK372(scored.completed&&scored.contextual_total==truth.total&&scored.classes_completed==f.preparation.classes&&scored.active_classes_completed==f.preparation.patterns.active_classes);++pair_checks;
  rs_local_spr_pair actual{};CHECK372(f.local.pair_at(ordinal++,actual,e)&&actual.cut==f.ids[pair.cut]&&actual.target==f.ids[pair.target]);
 }
 CHECK372(ordinal==f.oracle.eligible&&f.owner.current()==owner&&f.scratch.current()==scratch);rs_local_spr_pair absent{};CHECK372(!f.local.pair_at(ordinal,absent,e));
}
void completion_diagnostic(const fixture& f,const rs_local_spr_limits& l,rs_local_spr_outcome outcome,const rs_local_spr_metrics& m,const error& e){
 const auto& b=m.batch;
 fprintf(stderr,"App372 sweep mismatch phase=%s outcome=%u expected=%u error=%u:%s stop_error=%u:%s batch=%u tile=%llu workers=%u factor=%u WORK=%llu used=%llu completed=%u prepared=%u retained=%u improved=%u cancelled=%u moves=%llu max_trials=%llu cuts=%llu tiles=%llu classes=%llu active=%llu invariant=%llu prepared_tile=%llu\n",
  q::phase,unsigned(outcome),unsigned(rs_local_spr_outcome::complete),unsigned(e.code),e.message?e.message:"",unsigned(m.stop_error.code),m.stop_error.message?m.stop_error.message:"",l.cut_batch,(unsigned long long)l.kernel.tile_classes,l.workers,unsigned(l.factor_invariant_patterns),(unsigned long long)l.kernel.work.max_work,(unsigned long long)m.work,unsigned(m.completed),unsigned(m.prepared),unsigned(m.retained),unsigned(m.improved),unsigned(m.cancelled),(unsigned long long)m.moves_scored,(unsigned long long)l.max_trials,(unsigned long long)m.cuts_completed,(unsigned long long)m.tiles,(unsigned long long)f.preparation.classes,(unsigned long long)f.preparation.patterns.active_classes,(unsigned long long)f.preparation.patterns.invariant_classes,(unsigned long long)f.preparation.tile_classes);
 fprintf(stderr,"App372 batch requested=%llu max_cuts=%llu started=%llu completed=%llu freezes=%llu replays=%llu target_rows=%llu copies=%llu metadata_capacity=%llu subtotal_capacity=%llu\n",
  (unsigned long long)b.requested,(unsigned long long)b.max_cuts_used,(unsigned long long)b.batches_started,(unsigned long long)b.batches_completed,(unsigned long long)b.freezes,(unsigned long long)b.cut_replays,(unsigned long long)b.target_rows,(unsigned long long)b.copy_bytes,(unsigned long long)b.metadata_capacity_bytes,(unsigned long long)b.subtotal_capacity_bytes);
 fprintf(stderr,"App372 execution requested=%llu used=%llu submitted=%llu succeeded=%llu failed=%llu joined=%u drained=%u cancelled=%u\n",(unsigned long long)m.execution.workers_requested,(unsigned long long)m.execution.workers_used,(unsigned long long)m.execution.submitted,(unsigned long long)m.execution.succeeded,(unsigned long long)m.execution.failed,unsigned(m.execution.joined),unsigned(m.execution.drained),unsigned(m.execution.cancelled));
 fprintf(stderr,"App372 literal leaves=%u nodes=%u root=%d part=%d expected_seed=%llu/%llu expected_best=%llu/%llu expected_pair=%llu/%llu protected=%u\n",f.literal.leaves,f.literal.count,f.literal.root,f.literal.part,(unsigned long long)f.oracle.seed.total,(unsigned long long)f.oracle.seed.ua,(unsigned long long)f.oracle.value.total,(unsigned long long)f.oracle.value.ua,(unsigned long long)f.oracle.cut,(unsigned long long)f.oracle.target,f.marks.count);
 for(unsigned p=0;p<8;++p){fprintf(stderr,"App372 literal pattern=%u reference=%u weight=%llu masks=",p,unsigned(f.input.reference[p]),(unsigned long long)f.input.weight[p]);for(unsigned leaf=0;leaf<f.literal.leaves;++leaf)fprintf(stderr,"%s%u",leaf?",":"",unsigned(f.input.masks[leaf][p]));fprintf(stderr,"\n");}
 for(unsigned n=0;n<f.literal.count;++n){const auto& node=f.literal.nodes[n];fprintf(stderr,"App372 literal node=%u parent=%d left=%d right=%d leaf=%d live=%u\n",n,node.parent,node.left,node.right,node.leaf,unsigned(node.live));}
 for(unsigned n=0;n<f.marks.count;++n)fprintf(stderr,"App372 literal protected[%u]=%llu\n",n,(unsigned long long)f.marks.members[n]);
}
rs_local_spr_metrics complete(fixture& f,rs_local_spr_limits l){memory_budget output{64*q::mib};rs_local_spr_metrics m{};error e{};
 {rs_fold witness{};const auto outcome=f.local.sweep(witness,{.memory=&output},l,m,e);if(outcome!=rs_local_spr_outcome::complete)completion_diagnostic(f,l,outcome,m,e);CHECK372(outcome==rs_local_spr_outcome::complete);
  CHECK372(m.completed&&m.prepared&&m.retained&&m.seed_verification.completed&&!m.cancelled&&m.score==f.oracle.value.total&&m.ua_score==f.oracle.value.ua);
  CHECK372(m.work<=l.kernel.work.max_work&&m.moves_scored==f.oracle.eligible&&m.selected.cut==f.oracle.cut&&m.selected.target==f.oracle.target);
  CHECK372(m.improved==(f.oracle.value.total<f.oracle.seed.total)&&m.retained_is_seed==!m.improved);q::verify(witness,f.oracle.best,f.input);CHECK372(q::preserves(q::old::read_tree(witness),f.marks));
  if(l.cut_batch==1)zero_batch(m.batch);
  else {CHECK372((!m.batch.requested||m.batch.requested==l.cut_batch)&&m.batch.max_cuts_used<=l.cut_batch&&m.batch.batches_completed<=m.batch.batches_started);
   if(f.oracle.eligible&&f.preparation.patterns.active_classes){CHECK372(m.batch.requested==l.cut_batch&&m.batch.max_cuts_used&&m.batch.batches_started&&m.batch.batches_completed&&m.batch.freezes&&m.batch.cut_replays&&m.batch.target_rows);
    CHECK372(m.batch.cut_replays>=m.batch.freezes&&m.batch.metadata_capacity_bytes&&m.batch.subtotal_capacity_bytes);}}
  if(l.workers>1&&m.execution.workers_used>1){CHECK372(m.execution.joined&&m.execution.drained&&m.execution.submitted==m.execution.succeeded+m.execution.failed);++joined_checks;}
  ++sweep_checks;}
 CHECK372(!output.current()&&!output.scratch_current());return m;
}
void core_matrix(){q::phase="full-state enumeration, every legal pair and batch1..8";
 for(bool balanced:{false,true}){const auto t=q::old::make_tree(balanced,1);q::data d{t.leaves};
  for(bool factor:{false,true}){uint64_t previous_freezes=q::none;
   for(uint32_t b=1;b<=8;++b){fixture f{t,d,{},factor,b};profile(f,factor);if(b==1||b==8)all_pairs(f,3);const auto m=complete(f,limits(b,factor));
    if(b>=2&&m.batch.freezes){CHECK372(m.batch.freezes<=previous_freezes);previous_freezes=m.batch.freezes;}}
  }
 }
 // A single-column improvement has multiple tied moves. Strict original
 // source-cut/target order must choose its first, across every batch width.
 auto t=q::old::make_tree(false,1);q::data d{t.leaves};for(unsigned p=1;p<8;++p)d.weight[p]=0;d.weight[0]=1;d.reference[0]=0;
 constexpr uint8_t mask[]{1,2,1,2,1,1};for(unsigned l=0;l<t.leaves;++l)d.masks[l][0]=mask[l];
 for(uint32_t b=1;b<=8;++b){fixture f{t,d,{},true,b,1};unsigned count{};for(unsigned n=0;n<f.oracle.raw.count;++n)count+=q::score(q::apply(t,f.oracle.raw.rows[n]),d).total==f.oracle.value.total;
  CHECK372(f.oracle.value.total<f.oracle.seed.total&&count>1);strict_ties+=count;complete(f,limits(b,true,1));}
}
void states_masks_and_tiles(){q::phase="all nonempty ambiguity masks and four references, exact weighted classes";const auto t=q::old::make_tree(false,1);
 for(unsigned reference=0;reference<4;++reference)for(unsigned mask=1;mask<=15;++mask){q::data d{t.leaves};d.masks[0][2]=uint8_t(mask);d.reference[2]=uint8_t(reference);fixture f{t,d};
  complete(f,limits(8));++mask_cases;}
 for(unsigned rotation=0;rotation<4;++rotation){q::data d{t.leaves,rotation};fixture f{t,d};profile(f,true);all_pairs(f,3);complete(f,limits(8));}
 for(uint64_t tile:{1u,3u,8u})for(uint32_t workers:{1u,2u})for(bool factor:{false,true})for(uint32_t batch:{2u,8u}){q::data d{t.leaves};fixture f{t,d,{},factor,batch,tile,workers};complete(f,limits(batch,factor,tile,workers));}
 q::data large{t.leaves};large.weight[0]=65537;fixture weighted{t,large};complete(weighted,limits(8));
}
void invariant_zero_and_protection(){q::phase="active-zero, invariant constant once, protection and exact identity ties";
 const auto t=q::old::make_tree(false,1);
 for(unsigned mode:{1u,2u})for(bool factor:{false,true})for(uint32_t b:{1u,2u,8u}){q::data d{t.leaves,0,mode};fixture f{t,d,{},factor,b};profile(f,factor);
  if(factor)CHECK372(!f.preparation.patterns.active_classes&&f.preparation.patterns.invariant_classes==f.preparation.classes);
  const auto m=complete(f,limits(b,factor));CHECK372(!m.improved&&m.retained_is_seed&&m.selected.cut==q::none&&m.selected.target==q::none);}
 q::data d{t.leaves};q::protection marks{};marks.members[marks.count++]=3;marks.members[marks.count++]=15;marks.members[marks.count++]=3;
 for(uint32_t b:{1u,2u,8u}){fixture f{t,d,marks,true,b};profile(f,true);all_pairs(f,3);complete(f,limits(b));CHECK372(f.oracle.eligible<f.oracle.raw.count);}
 q::protection all{};for(unsigned n=0;n<t.count;++n){const auto set=q::old::members(t,int(n));if((set&15)==set)all.members[all.count++]=set;}
 fixture blocked{t,d,all};CHECK372(!blocked.oracle.eligible);const auto m=complete(blocked,limits(8));CHECK372(m.no_eligible&&!m.improved);
}
void censored_seed(fixture& f,rs_local_spr_limits l){memory_budget output{64*q::mib};rs_local_spr_metrics m{};error e{};
 {rs_fold result{};const auto status=f.local.sweep(result,{.memory=&output},l,m,e);CHECK372(status!=rs_local_spr_outcome::complete&&!m.completed&&!m.improved&&m.work<=l.kernel.work.max_work);
  CHECK372(m.moves_scored<=l.max_trials&&m.batch.batches_completed<=m.batch.batches_started);
  if(l.workers>1&&m.execution.submitted)CHECK372(m.execution.joined&&m.execution.drained&&m.execution.submitted==m.execution.succeeded+m.execution.failed);
  if(m.retained){CHECK372(status==rs_local_spr_outcome::retained_incomplete&&m.retained_is_seed&&m.score==f.oracle.seed.total&&m.ua_score==f.oracle.seed.ua);q::verify(result,f.literal,f.input);}
  else CHECK372(status==rs_local_spr_outcome::unavailable&&!result.usable()&&!m.score&&!m.ua_score);++incomplete_checks;}
 CHECK372(!output.current()&&!output.scratch_current());
}
void failures(){q::phase="incomplete batches never adopt, final cancellation, failed allocation and output drain";
 const auto t=q::old::make_tree(false,1);const q::data d{t.leaves};fixture f{t,d};const auto full=complete(f,limits(8));CHECK372(full.improved&&full.work>1);
 for(uint64_t trials:{0u,1u,2u,3u,7u}){auto l=limits(8);l.max_trials=trials;censored_seed(f,l);}
 {auto l=limits(8);l.kernel.work.max_work=full.work-1;censored_seed(f,l);}
 {auto l=limits(8);l.kernel.work.max_work=0;censored_seed(f,l);}
 for(unsigned timing:{0u,1u,2u}){ogi::stop_source stop{};auto l=limits(8);l.kernel.cancellation=stop.get_token();
  if(!timing)CHECK372(stop.request_stop());
  batch372_fault::arm({.cancel_after=timing,.stop=&stop});
  // Cancellation after seed or after final whole verification is synchronous,
  // outside numerical worker timing, and must precede any new publication.
  memory_budget output{64*q::mib};rs_local_spr_metrics m{};error e{};
  {rs_fold result{};const auto status=f.local.sweep(result,{.memory=&output},l,m,e);const auto observed=batch372_fault::disarm();
   CHECK372(status!=rs_local_spr_outcome::complete&&!m.completed&&!m.improved&&m.cancelled);
   if(timing)CHECK372(observed.completed>=timing&&stop.stop_requested());
   if(m.retained){CHECK372(m.retained_is_seed&&m.score==f.oracle.seed.total&&m.ua_score==f.oracle.seed.ua);q::verify(result,f.literal,f.input);}else CHECK372(!result.usable());}
  CHECK372(!output.current());++fault_checks;
 }
 // Discover only the observed allocation count of this public call while
 // executing the test. This is not an author-side producer probe; each nth
 // failure repeats a fresh call and is checked against the literal seed.
 uint64_t allocations{};
 {fixture fresh{t,d};memory_budget output{64*q::mib};{rs_fold result{};rs_local_spr_metrics m{};error e{};batch372_fault::arm({.track_allocations=true});const auto status=fresh.local.sweep(result,{.memory=&output},limits(8),m,e);const auto observed=batch372_fault::disarm();CHECK372(status==rs_local_spr_outcome::complete);allocations=observed.allocations;}CHECK372(!output.current());}
 CHECK372(allocations&&allocations<=batch372_fault::event_limit);
 for(uint64_t n=1;n<=allocations;++n){fixture fresh{t,d};memory_budget output{64*q::mib};{rs_fold result{};rs_local_spr_metrics m{};error e{};batch372_fault::arm({.fail_allocation=n});
   const auto status=fresh.local.sweep(result,{.memory=&output},limits(8),m,e);const auto observed=batch372_fault::disarm();CHECK372(observed.allocation_hit);
   if(status==rs_local_spr_outcome::complete){CHECK372(m.completed&&m.retained&&m.moves_scored==fresh.oracle.eligible&&m.score==fresh.oracle.value.total&&m.ua_score==fresh.oracle.value.ua&&m.selected.cut==fresh.oracle.cut&&m.selected.target==fresh.oracle.target);q::verify(result,fresh.oracle.best,fresh.input);}
   else {CHECK372(!m.completed&&!m.improved);if(m.retained){CHECK372(m.retained_is_seed&&m.score==fresh.oracle.seed.total&&m.ua_score==fresh.oracle.seed.ua);q::verify(result,fresh.literal,fresh.input);}else CHECK372(!result.usable());}++fault_checks;}
  CHECK372(!output.current()&&!output.scratch_current());complete(fresh,limits(8));}
 // Reuse after every failure must produce the full independent optimum.
 complete(f,limits(8));
 for(uint32_t invalid:{0u,9u,UINT32_MAX}){memory_budget owner{64*q::mib},scratch{32*q::mib};{rs_local_spr bad{};rs_local_spr_preparation_metrics p{};error e{};auto l=limits(invalid);CHECK372(!bad.initialize(f.context,owner,scratch,l,p,e)&&!bad.usable()&&!p.prepared);}CHECK372(!owner.current()&&!scratch.current());++fault_checks;}
 for(unsigned role:{0u,1u}){memory_budget owner{role==0?0u:64*q::mib},scratch{role==1?0u:32*q::mib};{rs_local_spr bad{};rs_local_spr_preparation_metrics p{};error e{};CHECK372(!bad.initialize(f.context,owner,scratch,limits(8),p,e)&&!bad.usable()&&!p.prepared);}CHECK372(!owner.current()&&!scratch.current());++fault_checks;}
}
void retirement(){q::phase="source/context/prepared wrappers retire; owned winner remains exact";const auto t=q::old::make_tree(false,1);const q::data d{t.leaves};
 memory_budget observations{256*q::mib},contexts{64*q::mib},query{64*q::mib},owner{64*q::mib},scratch{32*q::mib},output{64*q::mib};q::oracle oracle{};
 {rs_fold witness{};{rs_local_spr local{};{rs_fold source{};q::initialize(source,observations,t,d);uint64_t ids[q::old::max_nodes]{};q::old::coordinates(source,source.root(),t,t.root,ids);oracle=q::predict(t,d,ids,{});
    rs_context context{};rs_context_metrics c{};error e{};CHECK372(context.initialize(source,ids[unsigned(t.part)],contexts,query,{},c,e));rs_local_spr_preparation_metrics p{};CHECK372(local.initialize(context,owner,scratch,limits(8),p,e));}
   rs_local_spr_metrics m{};error e{};CHECK372(local.sweep(witness,{.memory=&output},limits(8),m,e)==rs_local_spr_outcome::complete&&m.score==oracle.value.total&&m.ua_score==oracle.value.ua);}
  CHECK372(!owner.current()&&!scratch.current()&&!query.current());q::verify(witness,oracle.best,d);++retirement_checks;}
 CHECK372(!observations.current()&&!contexts.current()&&!query.current()&&!owner.current()&&!scratch.current()&&!output.current());
}
void parallel(){q::phase="focused joined batch metadata/lane lifetime";const auto t=q::old::make_tree(false,1);const q::data d{t.leaves};
 for(uint32_t batch:{2u,8u})for(uint64_t tile:{1u,3u}){fixture f{t,d,{},true,batch,tile,2};complete(f,limits(batch,true,tile,2));
  for(uint64_t trials:{1u,7u}){auto l=limits(batch,true,tile,2);l.max_trials=trials;censored_seed(f,l);}}
 for(uint32_t batch:{2u,8u})for(unsigned mode:{0u,1u}){fixture f{t,d,{},true,batch,3,2};auto l=limits(batch,true,3,2);ogi::stop_source stop{};l.kernel.cancellation=stop.get_token();
  // No allocation tracing is enabled while numerical workers exist. The
  // public whole-score hook runs on the calling thread before/after joined
  // numerical work; a failed post-work verifier must still drain every lane.
  batch372_fault::control injection{};injection.stop=&stop;if(mode==0)injection.cancel_after=2;else injection.refuse_score=2;batch372_fault::arm(injection);
  memory_budget output{64*q::mib};rs_local_spr_metrics m{};error e{};
  {rs_fold result{};const auto status=f.local.sweep(result,{.memory=&output},l,m,e);const auto observed=batch372_fault::disarm();
   CHECK372(observed.scores>=2&&status!=rs_local_spr_outcome::complete&&!m.completed&&!m.improved);
   CHECK372(m.execution.submitted&&m.execution.joined&&m.execution.drained&&m.execution.submitted==m.execution.succeeded+m.execution.failed);
   if(mode==0)CHECK372(m.cancelled&&stop.stop_requested());
   if(m.retained){CHECK372(m.retained_is_seed&&m.score==f.oracle.seed.total&&m.ua_score==f.oracle.seed.ua);q::verify(result,f.literal,f.input);}else CHECK372(!result.usable());++fault_checks;}
  CHECK372(!output.current()&&!output.scratch_current());complete(f,limits(batch,true,3,2));
 }
 CHECK372(joined_checks&&incomplete_checks&&fault_checks);
}
}
int main(int argc,char** argv){if(argc==2&&!strcmp(argv[1],"--parallel")){parallel();printf("App372 independent joined batches PASS joined=%llu incomplete=%llu faults=%llu\n",(unsigned long long)joined_checks,(unsigned long long)incomplete_checks,(unsigned long long)fault_checks);return 0;}
 if(argc==2&&!strcmp(argv[1],"--failures")){failures();CHECK372(incomplete_checks&&fault_checks);printf("App372 independent batch failures PASS incomplete=%llu faults=%llu\n",(unsigned long long)incomplete_checks,(unsigned long long)fault_checks);return 0;}
 CHECK372(argc==1);core_matrix();states_masks_and_tiles();invariant_zero_and_protection();retirement();
 CHECK372(preparations&&literal_candidates&&pair_checks&&sweep_checks&&mask_cases==60&&strict_ties&&retirement_checks==1&&joined_checks);
 printf("App372 independent full-state batches PASS preparations=%llu literal_candidates=%llu pairs=%llu sweeps=%llu masks=%llu strict_ties=%llu retirement=%llu joined=%llu\n",(unsigned long long)preparations,(unsigned long long)literal_candidates,(unsigned long long)pair_checks,(unsigned long long)sweep_checks,(unsigned long long)mask_cases,(unsigned long long)strict_ties,(unsigned long long)retirement_checks,(unsigned long long)joined_checks);}
