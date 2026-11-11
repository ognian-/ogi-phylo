#include "attempt_fixture.hpp"
namespace a=attempt372;using namespace ogi_phylo;
namespace {
uint64_t refusals{},partial_searches{},outer_failures{},partial_profiles{},work_cuts{};
void unchanged(a::fixture& f,const rs_local_domain_metrics& before,const rs_local_domain_metrics& after){
 a::canonical(before,after,false);error e{};rs_local_locus_metrics missing{};A372(!f.owner.inspect_locus(before.loci,missing,e));
 const auto* carrier=f.owner.carrier_view(e);A372(carrier);a::observations(*carrier,f.input);
 const auto check=[&](auto&& self,uint64_t id,int original)->void{const auto* n=carrier->node(id);A372(n);const auto& want=f.literal.nodes[size_t(original)];
  if(want.leaf>=0){A372(n->logical_leaf==uint64_t(want.leaf));return;}A372(n->logical_leaf==__UINT64_MAX__);const auto children=a::old::children(*carrier,id);self(self,children[0],want.left);self(self,children[1],want.right);};
 check(check,carrier->root(),f.literal.root);
}
void rejected(a::fixture& f,const rs_local_domain_metrics& saved){
 const uint64_t invalid[]{0,17,__UINT64_MAX__};for(uint64_t n:invalid){rs_local_domain_metrics out{};error e{};A372(f.owner.advance(n,out,e)!=rs_local_spr_outcome::complete);const auto after=a::inspect(f.owner);a::canonical(saved,after);a::same_attempt(saved.attempt,after.attempt);}
}
struct full_result {rs_local_domain_metrics initial{},report{};uint64_t scores{};};
full_result complete(bool mixed){
 a::fixture f{mixed};a::empty(f.initial.attempt);const auto before=a::inspect(f.owner);a::empty(before.attempt);A372(before.allowances.work_spent>113&&before.allowances.persistence_spent>=227);
 a::canonical(before,a::inspect(f.owner));rejected(f,before);error e{};rs_local_domain_metrics out{};
 attempt372_fault::arm();const auto status=f.owner.advance(1,out,e);const auto observed=attempt372_fault::disarm();const auto after=a::inspect(f.owner);
 A372(status!=rs_local_spr_outcome::unavailable&&out.published&&after.loci==1);a::closed(before,out,after);rs_local_locus_metrics row{};A372(f.owner.inspect_locus(0,row,e));a::committed(before,out,row,f.input);
 A372(out.attempt.member_count==16&&out.attempt.local_nodes==31&&out.attempt.source_work&&out.attempt.starts_attempted);if(mixed)A372(out.attempt.moves_scored&&out.attempt.search_outcome==rs_local_spr_outcome::complete&&out.attempt.search_error==errc::none);
 for(uint64_t i=0;i<16;++i){uint64_t leaf=__UINT64_MAX__;A372(f.owner.inspect_locus_member(0,i,leaf,e)&&leaf==i);}
 A372(after.moves-before.moves==row.moves&&after.starts-before.starts==row.starts&&row.moves==out.attempt.moves_scored&&row.starts==out.attempt.starts_attempted);
 if(!mixed)A372(after.score==3&&after.ua==3&&!row.adopted&&!row.search.improved);
 a::same_attempt(out.attempt,a::inspect(f.owner).attempt);rejected(f,after);A372(observed.scores&&observed.scores<=32);
 return {before,out,observed.scores};
}
void cancelled(){
 a::fixture f{true};const auto before=a::inspect(f.owner);ogi::stop_source stop{};A372(stop.request_stop());error e{};rs_local_domain_metrics out{};
 f.owner.advance(1,out,e,stop.get_token());const auto after=a::inspect(f.owner);a::closed(before,out,after);unchanged(f,before,after);
 A372(out.cancelled&&out.attempt.cancelled&&!out.attempt.committed&&!out.attempt.preparation_entered&&!out.attempt.profile_complete&&!out.attempt.search_entered);
 a::same_attempt(out.attempt,a::inspect(f.owner).attempt);rejected(f,after);f.owner.reset();rs_local_domain_metrics absent{};A372(!f.owner.inspect(absent,e));
 // Reinitialize the same C++ owner after reset using still-live public inputs.
 const auto cut=a::old::cut(f.carrier,a::old::members(f.literal,f.literal.primary));rs_local_domain_metrics fresh{};
 A372(f.owner.initialize(f.builder,f.carrier,cut,nullptr,0,23,a::legacy_policy(),{a::work,113,a::work,227},f.roles.budgets(),f.roles.output(),fresh,e));a::empty(fresh.attempt);a::empty(a::inspect(f.owner).attempt);
}
rs_local_domain_metrics cut(uint64_t cap){
 a::fixture f{true,16,cap};const auto before=a::inspect(f.owner);error e{};rs_local_domain_metrics out{};f.owner.advance(1,out,e);const auto after=a::inspect(f.owner);a::closed(before,out,after);
 if(!out.attempt.committed)unchanged(f,before,after);
 else{rs_local_locus_metrics row{};A372(f.owner.inspect_locus(0,row,e));a::committed(before,out,row,f.input);A372(after.loci==1&&after.moves-before.moves==row.moves&&after.starts-before.starts==row.starts);}
 ++work_cuts;return out;
}
uint64_t partial_profile(const full_result& full){
 // Locate one public WORK boundary where the profile changes from incomplete
 // to complete. Only a binary search over fresh public calls is used, <=32 cuts.
 uint64_t low=full.initial.allowances.work_spent+1,high=full.report.allowances.work_spent;A372(low<high);
 auto lower=cut(low);A372(!lower.attempt.profile_complete);unsigned cuts{};
 while(high-low>1){A372(++cuts<=32);const auto middle=low+(high-low)/2;const auto got=cut(middle);
  if(got.attempt.profile_complete)high=middle;else{low=middle;lower=got;}}
 A372(lower.attempt.present&&lower.attempt.preparation_entered&&!lower.attempt.profile_complete&&!lower.attempt.committed&&!lower.attempt.search_entered);++partial_profiles;
 const auto upper=cut(high);A372(upper.attempt.profile_complete&&upper.attempt.classes==4&&upper.attempt.active_classes==1&&upper.attempt.invariant_classes==3);
 return high;
}
bool partial_search_at(uint64_t cap){
 const auto got=cut(cap);const auto& t=got.attempt;
 if(t.search_returned&&t.search_retained&&t.search_outcome==rs_local_spr_outcome::retained_incomplete&&t.moves_scored&&t.starts_attempted){
  A372(t.context_complete&&t.preparation_complete&&t.profile_complete&&t.classes==4&&t.active_classes==1&&t.invariant_classes==3&&t.search_stop!=rs_local_spr_search_stop::none);++partial_searches;return true;
 }
 return false;
}
void partial_search(const full_result& full,uint64_t profile_cap){
 // Search only actual public caps after the observed complete-profile boundary.
 // The complete baseline supplies the upper endpoint. No public whole-score
 // ordinal is assumed to enter or interrupt inner search.
 uint64_t low=profile_cap,high=full.report.allowances.work_spent;A372(low<high);bool found{};unsigned cuts{};
 while(high-low>1&&!found){A372(++cuts<=32);const auto middle=low+(high-low)/2;const auto got=cut(middle);const auto& t=got.attempt;
  if(t.search_returned&&t.search_retained&&t.search_outcome==rs_local_spr_outcome::retained_incomplete&&t.moves_scored&&t.starts_attempted){
   A372(t.context_complete&&t.preparation_complete&&t.profile_complete&&t.classes==4&&t.active_classes==1&&t.invariant_classes==3&&t.search_stop!=rs_local_spr_search_stop::none);++partial_searches;found=true;
  }
  if(t.search_returned&&t.search_outcome==rs_local_spr_outcome::complete)high=middle;else low=middle;
 }
 // A bounded coarse fallback observes 16 interior caps without assuming that
 // every incomplete-return predicate is monotone as the allowance changes.
 if(!found){const auto span=full.report.allowances.work_spent-profile_cap;for(uint64_t n=1;n<=16&&!found;++n){const auto cap=profile_cap+(span*n)/17;if(cap>profile_cap&&cap<full.report.allowances.work_spent)found=partial_search_at(cap);}}
 A372(found&&partial_searches);
}
void verifier_refusals(const full_result& full){
 // Enumerate only the <=32 whole-score calls observed in this test's bounded
 // public baseline. Ordinals are not assigned producer-phase meanings.
 for(uint64_t n=1;n<=full.scores;++n){a::fixture f{true};const auto before=a::inspect(f.owner);error e{};rs_local_domain_metrics out{};
  attempt372_fault::arm(n);f.owner.advance(1,out,e);const auto observed=attempt372_fault::disarm();A372(observed.hit);const auto after=a::inspect(f.owner);a::closed(before,out,after);++refusals;
  const auto& t=out.attempt;
  if(t.committed){rs_local_locus_metrics row{};A372(f.owner.inspect_locus(0,row,e));a::committed(before,out,row,f.input);A372(after.loci==1);}
  else{unchanged(f,before,after);A372(!out.published&&t.failure_code!=errc::none);
   if(t.search_returned&&t.search_retained&&t.search_outcome==rs_local_spr_outcome::complete&&t.search_error==errc::none){
    A372(t.failure_code==errc::resource_limit&&t.search_stop==full.report.attempt.search_stop&&t.moves_scored==full.report.attempt.moves_scored&&t.starts_attempted==full.report.attempt.starts_attempted);++outer_failures;
   }
  }
  a::same_attempt(t,a::inspect(f.owner).attempt);rejected(f,after);
 }
 A372(partial_searches&&outer_failures);
}
void two_windows(){
 // Three eligible clades (32,16,16), no changing topology/objective. Their
 // completed profile is active0. Window identities use this call's actual
 // before/after ledgers; request-size-independent planning cost is not assumed.
 a::fixture batch{false,32};const auto batch_before=a::inspect(batch.owner);error e{};rs_local_domain_metrics both{};
 batch.owner.advance(2,both,e);const auto after=a::inspect(batch.owner);a::closed(batch_before,both,after,false);A372(both.loci==2&&both.attempt.committed&&both.attempt.locus_ordinal==1);
 A372(both.attempt.source_work==0&&both.attempt.work_before_spent>batch_before.allowances.work_spent&&both.attempt.work_after_spent>both.attempt.work_before_spent);
 A372(both.work>both.attempt.work_after_spent-both.attempt.work_before_spent&&both.attempt.input_revision>=batch_before.revision);
 rs_local_locus_metrics first{},second{};A372(batch.owner.inspect_locus(0,first,e)&&first.committed&&batch.owner.inspect_locus(1,second,e)&&second.committed);const auto& t=both.attempt;A372(t.phase==rs_local_attempt_phase::committed&&t.phase_completed&&t.failure_code==errc::none&&t.member_count==second.member_count&&t.member_count==second.selection.part_leaves&&t.local_nodes==2*second.member_count-1&&t.classes==3&&!t.active_classes&&t.invariant_classes==3&&t.profile_complete);
 A372(after.moves-batch_before.moves==first.moves+second.moves&&after.starts-batch_before.starts==first.starts+second.starts&&t.moves_scored==second.search.moves_scored&&t.starts_attempted==second.search.starts_attempted);
 A372(after.score==3&&after.ua==3);rejected(batch,after);
}
void persistence(const char* directory){
 a::fixture f{true};ogi::stop_source stop{};A372(stop.request_stop());error e{};rs_local_domain_metrics stopped{};f.owner.advance(1,stopped,e,stop.get_token());A372(stopped.attempt.present);
 char file[1024]{};a::path(file,directory,"original-attempt.native.archive");a::io_roles io{};rs_local_domain_persistence_metrics saved{};
 A372(f.owner.checkpoint(file,io.budgets(f.roles.scratch),io.io,a::persistence(),saved,e)&&saved.completed&&saved.published&&io.empty());a::same_attempt(stopped.attempt,saved.domain.attempt);
 archive372::bytes bytes;bytes.read(file);const auto layout=archive372::outer(bytes);
 // Zero acquired rows do not remove initialization's canonical epoch banks.
 // The independent framer already checks exact full bank extents and checksum.
 A372(layout.version==2&&layout.epoch_words==35&&layout.epoch[30]==0);
 const auto before=a::inspect(f.owner);a::same_attempt(stopped.attempt,before.attempt);rejected(f,before);
 a::old::roles fresh_roles{};rs_local_domain restored{};a::io_roles reload{};uint64_t extra{};rs_local_domain_persistence_metrics loaded{};
 A372(restored.restore(file,fresh_roles.budgets(),fresh_roles.output(),reload.budgets(fresh_roles.scratch),reload.io,a::persistence(),extra,loaded,e)&&loaded.restored&&loaded.completed&&reload.empty());
 const auto got=a::inspect(restored);a::empty(got.attempt);a::empty(loaded.domain.attempt);A372(got.revision==saved.domain.revision&&got.loci==saved.domain.loci&&got.moves==saved.domain.moves&&got.starts==saved.domain.starts&&got.next_rng==saved.domain.next_rng&&got.score==saved.domain.score&&got.ua==saved.domain.ua&&got.allowances.work_spent==saved.domain.allowances.work_spent&&got.allowances.work_limit==saved.domain.allowances.work_limit&&got.allowances.persistence_limit==saved.domain.allowances.persistence_limit&&got.allowances.persistence_spent>=saved.domain.allowances.persistence_spent);
 const auto* carrier=restored.carrier_view(e);A372(carrier);a::observations(*carrier,f.input);restored.reset();A372(fresh_roles.empty());
 archive372::bytes held;held.read(file);A372(held.size==bytes.size&&!memcmp(held.data,bytes.data,size_t(bytes.size)));A372(unlink(file)==0);
}
}
int main(int argc,char** argv){A372(argc==2);a::phase="complete active0 and mixed literal profiles";complete(false);const auto full=complete(true);a::phase="preparation cancellation and invalid preservation";cancelled();a::phase="bounded WORK profile boundary";const auto profile_cap=partial_profile(full);a::phase="bounded WORK retained partial search";partial_search(full,profile_cap);a::phase="public verifier refusals preserve search diagnostics";verifier_refusals(full);a::phase="two-locus latest window versus whole-call WORK";two_windows();a::phase="process-local persistence exclusion";persistence(argv[1]);
 printf("App372 ORIGINAL attempt/native PASS verifier_refusals=%llu partial_search=%llu outer_failure=%llu partial_profile=%llu WORK_cuts=%llu\n",(unsigned long long)refusals,(unsigned long long)partial_searches,(unsigned long long)outer_failures,(unsigned long long)partial_profiles,(unsigned long long)work_cuts);
}
