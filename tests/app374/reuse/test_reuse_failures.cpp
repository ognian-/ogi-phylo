#include "reuse_fixture.hpp"
namespace t=original374;using namespace ogi_phylo;
namespace {
bool resource(const t::result& r){return r.problem.code==errc::resource_limit||r.m.search.search.stop_error.code==errc::resource_limit;}
void no_winner(){t::fixture f{};f.setup();const t::oracle exact{f};f.retire_inputs();const auto old=t::capture(f);const auto r=t::query(f,t::limits(1,0,t::work,0));A374(r.m.finished&&!r.m.adopted&&!r.m.summary.last.search_completed&&!r.m.summary.last.optimal&&r.outcome==rs_scaffold_outcome::retained_incomplete&&r.m.search.search.upper_bound==exact.seed&&exact.best<exact.seed);t::unchanged(f,old);f.drain();}
t::result baseline(){t::fixture f{};f.setup();f.retire_inputs();const auto r=t::query(f);A374(r.m.finished&&r.m.adopted&&r.m.search.search.compact.reuse_ready&&r.m.search.search.compact.reuse_reads&&r.observed.allocations&&r.observed.scores);f.drain();return r;}
void cancellation_and_whole_gates(const t::result& normal){for(unsigned kind=0;kind<4;++kind){t::fixture f{};f.setup();f.retire_inputs();t::fault::control injection{};ogi::stop_source cancel{};if(kind==0)A374(cancel.request_stop());if(kind==1)injection.refuse_score=normal.observed.scores;if(kind==2)injection.change_ua_score=normal.observed.scores;if(kind==3){injection.cancel_score=normal.observed.scores;injection.cancellation=&cancel;}const auto r=t::query(f,t::limits(),injection,cancel.get_token());A374(!r.m.finished&&!r.m.adopted&&!r.m.published&&!r.m.search.search.compact.reuse_fallback&&!r.m.search.search.pruning.fallback);if(kind==0||kind==3)A374(cancel.stop_requested()&&r.m.cancelled);f.drain();}}
void partial_and_work(const t::result& normal){uint64_t lo=1,hi=normal.m.work,attempts{},withdrawn{},partial{};
 // Locate the first observed compact numerical work using fresh owners and
 // public work counters. This is a deterministic WORK boundary, not a timer
 // or a private allocation-site guess. No allowance is refilled.
 for(unsigned n=0;n<32&&lo<hi;++n){const auto cap=lo+(hi-lo)/2;t::fixture f{};f.setup();f.retire_inputs();const auto r=t::query(f,t::limits(1,100000,cap));++attempts;A374(!r.m.search.search.compact.reuse_fallback);if(r.m.search.search.compact.evaluation_work)hi=cap;else lo=cap+1;withdrawn+=r.m.search.search.compact.reuse_withdrawn;partial+=r.m.search.search.compact.reuse_withdrawn&&r.m.search.search.compact.reuse_writes;if(!r.m.finished)A374(resource(r));f.drain();}
 const auto span=normal.m.search.search.compact.evaluation_work+normal.m.search.search.compact.application_work+64;
 // Withdrawal stops numerical coverage; an earlier fully verified strict
 // incumbent may still finish/adopt under the public incomplete-query rule.
 for(unsigned n=0;n<16;++n){const auto cap=t::add(lo,t::mul(span,n)/16);if(cap>=normal.m.work)continue;t::fixture f{};f.setup();f.retire_inputs();const auto r=t::query(f,t::limits(4,100000,cap));++attempts;A374(!r.m.search.search.compact.reuse_fallback);const auto& c=r.m.search.search.compact;withdrawn+=c.reuse_withdrawn;partial+=c.reuse_withdrawn&&c.reuse_writes;if(c.reuse_withdrawn)A374(!r.m.summary.last.search_completed&&!r.m.summary.last.optimal&&resource(r));f.drain();}
 A374(withdrawn&&partial);::printf("App374 WORK-boundary actual_queries=%llu withdrawn=%llu staged_then_withdrawn=%llu\n",(unsigned long long)attempts,(unsigned long long)withdrawn,(unsigned long long)partial);}
void cache_refusal(const t::result& normal){
 const auto n=normal.observed.allocations;const auto& cached=normal.m.search.search.compact;
 A374(n&&cached.reuse_ready&&cached.reuse_capacity_bytes&&cached.reuse_charge_bytes);
 struct observation {uint64_t ordinal{};bool requested{};};
 observation seen[64]{};uint64_t used{},fallbacks{},mandatory{};
 auto attempt=[&](uint64_t ordinal)->bool {
   A374(ordinal&&ordinal<=n);
   for(uint64_t i=0;i<used;++i)if(seen[i].ordinal==ordinal)return seen[i].requested;
   A374(used<64&&!fallbacks);
   const auto index=used++;seen[index].ordinal=ordinal;
   t::fixture f{};f.setup();f.retire_inputs();
   t::fault::control injection{};injection.fail_allocation=ordinal;
   const auto r=t::query(f,t::limits(),injection);
   A374(r.observed.allocation_hit&&r.observed.allocations>=ordinal);
   const auto& x=r.m.search.search.compact;seen[index].requested=x.reuse_requested;
   if(x.reuse_fallback){
     ++fallbacks;
     A374(r.m.finished&&r.m.summary.last.search_completed&&r.m.summary.last.optimal&&r.m.adopted&&r.m.domain.score==normal.m.domain.score&&r.m.domain.ua==normal.m.domain.ua&&r.m.summary.last.rank_available&&normal.m.summary.last.rank_available&&r.m.summary.last.rank==normal.m.summary.last.rank&&x.requested&&x.reuse_requested&&x.responses_ready&&!x.reuse_ready&&!x.reuse_withdrawn);
   }else if(!r.m.finished){::fprintf(stderr,"App374 allocation refusal ordinal=%llu error=%u message=%s stop_error=%u stop_message=%s\n",(unsigned long long)ordinal,unsigned(r.problem.code),r.problem.message?r.problem.message:"",unsigned(r.m.search.search.stop_error.code),r.m.search.search.stop_error.message?r.m.search.search.stop_error.message:"");A374(resource(r));++mandatory;}
   ::printf("App374 allocator refusal=%llu ordinal=%llu baseline_allocations=%llu reuse_requested=%u fallback=%u\n",(unsigned long long)used,(unsigned long long)ordinal,(unsigned long long)n,unsigned(x.reuse_requested),unsigned(x.reuse_fallback));
   f.drain();return seen[index].requested;
 };
 // Bound the ordinal range by the actual baseline allocation count, never the
 // wrapper's byte-record capacity. Every phase observation below comes from
 // a fresh, armed, confirmed allocator refusal; none is an unexecuted probe.
 uint64_t low=1,high=n;
 const bool first_requested=attempt(low);
 if(!fallbacks){
   A374(!first_requested&&n>1);
   const bool last_requested=attempt(high);
   if(!fallbacks){
     A374(last_requested);
     // Maintain an observed false/true bracket. No global monotonicity claim
     // is needed: bisection finds some adjacent observed admission transition.
     // Reserve sixteen of the same sixty-four actual refusals for its window.
     while(high-low>1&&used<48&&!fallbacks){
       const auto middle=low+(high-low)/2;
       if(attempt(middle))high=middle;else low=middle;
     }
     if(!fallbacks){
       A374(high-low==1);
       for(uint64_t distance=0;distance<=8&&!fallbacks&&used<64;++distance){
         if(distance<=n-high)attempt(high+distance);
         if(!fallbacks&&low&&distance<low&&used<64)attempt(low-distance);
       }
     }
   }
 }
 // Exhaustion is a real failed control, never fallback credit. Only the
 // actual verified uncached coherent candidate above satisfies this test.
 A374(fallbacks&&used<=64);
 ::printf("App374 allocator actual_refusals=%llu optional_reuse_fallback=%llu mandatory_resource=%llu bracket_low=%llu bracket_high=%llu finite_uncached_TOTAL=%llu\n",(unsigned long long)used,(unsigned long long)fallbacks,(unsigned long long)mandatory,(unsigned long long)low,(unsigned long long)high,(unsigned long long)normal.m.domain.score);
}
void clamped_runtime(){const uint64_t caps[]{64*t::mib,64*t::mib,64*t::mib,1*t::mib,64*t::mib,64*t::mib,2*t::mib,3*t::mib};t::fixture f{caps};f.setup();f.retire_inputs();const auto r=t::query(f,t::limits(17));A374(r.m.finished&&r.m.summary.last.search_completed&&r.m.secondary.limit<=t::mib&&r.m.search.search.compact.reuse_capacity_bytes<=r.m.secondary.limit);f.drain();}
}
int main(){t::phase="independent-normal-public-observations";const auto normal=baseline();t::phase="honest-no-winner-open-finite-family";no_winner();t::phase="whole-verification-cancellation-and-rollback";cancellation_and_whole_gates(normal);t::phase="numerical-partial-tile-WORK-withdrawal";partial_and_work(normal);t::phase="optional-cache-allocator-refusal-uncached-equivalence";cache_refusal(normal);t::phase="existing-owner-runtime-clamp";clamped_runtime();::printf("App374 ORIGINAL failures PASS optional_allocator_fallback WORK_cancel_not_fallback partial_withdrawal no_winner rollback\n");}
