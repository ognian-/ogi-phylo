#include "rs_part_bank_preserving_fixture.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/rs_fold.hpp>
#include <ogi_phylo/rs_context.hpp>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace g=rs_part_bank_preserving_test;
namespace a=rs_part_bank_accumulate_test;
namespace t=rs_sampled_round_test;
namespace l=larch3;
using report=l::resident_rs_part_bank_accumulation_stream_report;
using stream=l::rs_part_bank_accumulation_stream;
uint64_t starts{},nexts{},returned{},verified{},probes{},begins{},begin_returned{},begin_verified{};
uint64_t matrices{},explicit_batches{},optimizers{},bank_saves{},point_saves{},restores{},rounds{},grammar_runs{};
const char* stage="setup";
[[noreturn]] void die(const char* x,int line) {
  fprintf(stderr,"accumulation stream:%d %s stage=%s next=%llu returned=%llu verified=%llu probes=%llu\n",
      line,x,stage,(unsigned long long)nexts,(unsigned long long)returned,
      (unsigned long long)verified,(unsigned long long)probes);abort();
}
#define CHECK(x) do {if(!(x))die(#x,__LINE__);}while(false)
bool equal(stream x,stream z) {
  return x.configured==z.configured&&x.next_rng_state==z.next_rng_state&&x.draws==z.draws&&
      x.min_leaves==z.min_leaves&&x.max_leaves==z.max_leaves&&x.basis_version==z.basis_version;
}
l::rs_part_bank_stats stats(l::workspace& w,l::rs_part_bank_handle h) {
  error e{};l::rs_part_bank_stats s{};CHECK(w.inspect_rs_part_bank(h,s,e));return s;
}
void cursor_same(const l::rs_part_bank_stats& x,const l::rs_part_bank_stats& z) {
  CHECK(x.cursor_available==z.cursor_available&&x.next_rng_state==z.next_rng_state&&x.lineage_rounds==z.lineage_rounds);
}
void stable(const l::rs_part_bank_stats& x,const l::rs_part_bank_stats& z) {
  cursor_same(x,z);CHECK(x.handle.owner==z.handle.owner&&x.handle.generation==z.handle.generation&&
      x.version==z.version&&x.donor_count==z.donor_count&&x.anchor_cut==z.anchor_cut&&x.mode==z.mode&&
      x.family.derivations==z.family.derivations&&x.family.pinned_sources==z.family.pinned_sources&&
      x.family.seed_score==z.family.seed_score&&x.family.seed_ua_score==z.family.seed_ua_score&&
      x.owned_bytes==z.owned_bytes&&x.reserved_bytes==z.reserved_bytes);
}
void inventory(const l::workspace_snapshot& x,const l::workspace_snapshot& z) {
  CHECK(x.fold_count==z.fold_count&&x.graph_count==z.graph_count&&x.has_part_bank==z.has_part_bank&&
      x.private_owned_bytes==z.private_owned_bytes&&x.private_reserved_bytes==z.private_reserved_bytes);
}
a::bank model(l::workspace& w,l::rs_fold_handle h,const t::tree& input,uint64_t anchor,bool strict,uint64_t cap=64) {
  error e{};const auto* f=w.rs_fold_view(h,e);CHECK(f);a::bank b{};b.carrier=t::read(*f);
  a::geometry(b.carrier,input);t::observations(*f,a::observations(input.leaves),input.leaves);
  b.anchor=anchor;b.strict=strict;b.cap=cap;return b;
}
l::rs_part_bank_handle bank(l::workspace& w,l::rs_fold_handle c,const a::bank& b,
    uint64_t* initial_query=nullptr,uint64_t* initial_controller=nullptr) {
  unsigned leaf{};while(!(b.anchor&(uint64_t{1}<<leaf)))++leaf;char name[48]{};t::leaf_name(leaf,name);
  rs_part_family_limits limits{};limits.max_sources=b.cap;l::rs_part_bank_handle h{};
  l::resident_rs_part_bank_report r{};error e{};
  CHECK(w.begin_rs_part_bank("bank",c,{t::text(name),a::pop(b.anchor)},limits,
      b.strict?l::rs_part_bank_mode::strict:l::rs_part_bank_mode::partitioned,h,r,e)&&r.completed&&r.published);
  if(initial_query)*initial_query=r.query.peak_bytes;if(initial_controller)*initial_controller=r.controller.peak_bytes;
  return h;
}
void state(const l::rs_part_bank_stats& s,const a::bank& b) {
  const auto f=a::primary(b);CHECK(s.version==b.count+1&&s.donor_count==b.count&&
      s.anchor_cut==t::find(b.carrier,b.anchor)&&s.family.derivations==f.derivations&&s.family.pinned_sources==f.pins);
}
bool start(l::workspace& w,l::rs_part_bank_handle h,uint64_t seed,uint64_t draws,uint64_t lo,uint64_t hi,
    rs_context_limits limits,report& r,error& e) {
  ++begins;fprintf(stderr,"stream_begin_start call=%llu\n",(unsigned long long)begins);fflush(stderr);
  const bool ok=w.begin_rs_part_bank_accumulation_stream(h,seed,draws,lo,hi,limits,r,e);++begin_returned;
  fprintf(stderr,"stream_begin_return call=%llu ok=%u configured=%u current=%u committed=%u work=%llu\n",
      (unsigned long long)begins,unsigned(ok),unsigned(r.after.configured),unsigned(r.after_current),
      unsigned(r.stream_committed),(unsigned long long)r.work);fflush(stderr);
  CHECK(r.work==r.control_work+r.accumulation.work&&!r.continued&&!r.accumulation.work);
  if(ok)CHECK(r.completed&&r.stream_committed&&r.after_current&&r.after.configured&&
      r.after.next_rng_state==seed&&r.after.draws==draws&&r.after.min_leaves==lo&&r.after.max_leaves==hi&&
      r.after.basis_version==stats(w,h).version&&r.stop==l::rs_part_bank_stream_stop::initialized);
  else CHECK(!r.completed&&!r.stream_committed&&equal(r.before,r.after));
  ++begin_verified;return ok;
}
bool invoke(l::workspace& w,l::rs_part_bank_handle h,uint64_t loci,rs_context_limits limits,
    report& r,error& e,l::rs_part_bank_preserving_trace* trace=nullptr,bool probe=false) {
  ++starts;++nexts;probes+=probe;
  fprintf(stderr,"stream_next_start call=%llu probe=%u\n",(unsigned long long)nexts,unsigned(probe));fflush(stderr);
  const bool ok=w.continue_rs_part_bank_accumulation_stream(h,loci,limits,r,e,trace);++returned;
  const auto& b=r.accumulation.accumulation;
  fprintf(stderr,"stream_next_return call=%llu ok=%u configured=%u before_current=%u after_current=%u committed=%u staged=%llu published=%llu rng=%llu work=%llu\n",
      (unsigned long long)nexts,unsigned(ok),unsigned(r.after.configured),unsigned(r.before_current),unsigned(r.after_current),
      unsigned(r.stream_committed),(unsigned long long)b.sources_staged,(unsigned long long)b.sources_published,
      (unsigned long long)b.attempted_rng_state,(unsigned long long)r.work);fflush(stderr);
  CHECK(r.continued&&r.work==r.control_work+r.accumulation.work);
  if(ok)CHECK(r.completed&&r.stream_committed&&r.before_current&&r.after_current&&b.completed&&b.next_rng_available&&
      r.after.next_rng_state==b.next_rng_state&&r.after.basis_version==stats(w,h).version&&
      r.after.draws==r.before.draws&&r.after.min_leaves==r.before.min_leaves&&r.after.max_leaves==r.before.max_leaves);
  else CHECK(!r.completed&&!r.stream_committed&&equal(r.before,r.after)&&!b.published&&!b.sources_published);
  return ok;
}
void checked() {++verified;fprintf(stderr,"stream_next_verified count=%llu\n",(unsigned long long)verified);fflush(stderr);}
void compare(const l::resident_rs_part_bank_preserving_report& r,const l::rs_part_bank_preserving_trace& tr,const g::batch& expected) {
  const auto& b=r.accumulation;const auto& m=expected.base;
  CHECK(b.completed==m.completed&&b.loci_attempted==m.locus_count&&b.loci_completed==m.loci_completed&&
      b.draws_attempted==m.proposal_count&&b.proposals_completed==m.proposals_completed&&b.materialized==m.materialized&&
      b.admissible==m.admissible&&!b.rejected&&b.duplicates==m.duplicates&&b.sources_staged==m.staged&&
      b.sources_published==(m.completed?m.staged:0)&&b.primary_changes==m.primary_changes&&
      b.initial_rng_state==m.initial&&b.attempted_rng_state==m.attempted&&b.rng_draws==m.rng&&
      b.no_eligible_loci==m.no_eligible&&r.no_preserving_proposals==expected.no_preserving&&
      tr.accumulation.loci.size()==m.locus_count&&tr.accumulation.proposals.size()==m.proposal_count&&tr.preserving.size()==m.proposal_count);
  state(b.before,m.before);state(b.after,m.after);cursor_same(b.before,b.after);
  CHECK(r.work==r.collection_work+r.protection_work+b.work&&r.collection_work==r.common.work&&
      r.protection_work==r.protection.work&&!b.query.current_bytes);
  if(expected.prepared)CHECK(r.common.completed&&r.common.common_ports==expected.common_count&&r.protection.completed);
  else CHECK(!r.collection_work&&!r.protection_work&&!r.common.completed&&!r.protection.completed);
  for(unsigned i=0;i<m.locus_count;++i) {
    const auto& x=tr.accumulation.loci[i];const auto& z=m.loci[i];
    CHECK(x.ordinal==z.ordinal&&x.cut==z.cut&&x.eligible_loci==z.eligible&&x.selected_ordinal==z.selected_ordinal&&
        x.initial_rng_state==z.initial&&x.final_rng_state==z.final&&x.rng_draws==z.rng&&x.first_proposal==z.first&&
        x.proposals_attempted==z.attempted&&x.proposals_completed==z.completed_proposals&&x.completed==z.completed&&
        x.selected==z.selected&&x.no_eligible==z.no_eligible);
  }
  for(unsigned i=0;i<m.proposal_count;++i) {
    const auto& x=tr.accumulation.proposals[i];const auto& z=m.proposals[i];
    const auto& p=tr.preserving[i];const auto& want=expected.generations[i];
    CHECK(x.locus==z.locus&&x.draw==z.draw&&x.slot==z.slot&&x.ordinal==z.ordinal&&x.cut==z.selected.cut&&x.target==z.selected.target&&
        x.initial_rng_state==z.initial&&x.final_rng_state==z.final&&x.rng_draws==z.rng&&x.materialized==want.materialized&&
        x.whole_duplicate==z.duplicate&&x.staged==z.staged&&x.primary_changed==z.primary_changed&&x.completed==z.completed&&
        x.no_eligible==want.raw_empty&&p.proposal_index==i&&p.raw_moves[0]==want.raw[0]&&p.raw_moves[1]==want.raw[1]&&
        p.preserving_moves[0]==want.compatible[0]&&p.preserving_moves[1]==want.compatible[1]&&
        p.selected_raw_ordinal==want.raw_ordinal&&p.selected_preserving_ordinal==want.compatible_ordinal&&
        p.raw_counts_completed&&p.counts_completed&&p.raw_empty==want.raw_empty&&p.no_preserving_pair==want.preserving_empty&&p.completed);
    if(want.materialized)CHECK(x.observations_compatible&&x.inspection_completed&&x.admissible&&
        x.common_ports==z.common&&x.preserved_ports==z.preserved&&x.missing_cut==g::none);
    else CHECK(!x.inspection_work&&!x.stage_work);
  }
}
report apply(l::workspace& w,l::rs_part_bank_handle h,const g::batch& truth,uint64_t loci,uint64_t trace_cap=8*g::mib) {
  const auto before=stats(w,h);const auto inv=t::snapshot(w);memory_budget tm{trace_cap};report r{};error e{};
  {l::rs_part_bank_preserving_trace tr{tm};CHECK(invoke(w,h,loci,{},r,e,&tr)==truth.base.completed);
    compare(r.accumulation,tr,truth);CHECK(tr.completed==truth.base.completed);state(stats(w,h),truth.base.after);
    if(!truth.base.completed){CHECK(e.code==truth.base.failure);stable(before,stats(w,h));inventory(inv,t::snapshot(w));}
    checked();tr.reset();CHECK(!tm.current());}
  CHECK(!tm.current());return r;
}
void same_model(const a::bank& x,const a::bank& z) {
  CHECK(x.count==z.count&&x.anchor==z.anchor&&x.strict==z.strict&&a::same(x.carrier,z.carrier));
  for(unsigned i=0;i<x.count;++i)CHECK(a::same(x.donors[i],z.donors[i]));
  const auto left=a::solve(x,a::observations(x.carrier.leaves)),right=a::solve(z,a::observations(z.carrier.leaves));
  CHECK(left.raw==right.raw&&left.lower_bound==right.lower_bound&&left.value.total==right.value.total&&left.value.ua==right.value.ua&&a::same(left.winner,right.winner));
}
uint64_t stream_two_seed(a::bank b) {b.strict=false;return a::two_seed(b);}
void files_same(const char* x,const char* z) {
  FILE* a=fopen(x,"rb");FILE* b=fopen(z,"rb");CHECK(a&&b);int c{},d{};
  do {c=fgetc(a);d=fgetc(b);CHECK(c==d);}while(c!=EOF);
  CHECK(!ferror(a)&&!ferror(b)&&!fclose(a)&&!fclose(b));
}
void save(l::workspace& w,l::rs_part_bank_handle h,const char* path,bool primary=false) {
  error e{};l::resident_rs_part_bank_checkpoint_report r{};++bank_saves;
  CHECK(w.checkpoint_rs_part_bank(h,path,primary?l::rs_part_bank_checkpoint_policy::continuation:l::rs_part_bank_checkpoint_policy::family,{},r,e)&&r.completed&&r.published);
  CHECK(r.continuation_saved==primary);
}
void verify(l::workspace& w,l::rs_fold_handle h,const t::literal& whole,const t::data& obs) {
  error e{};const auto* f=w.rs_fold_view(h,e);CHECK(f);a::verified(*f,whole,obs);
}
l::rs_fold_handle optimize(l::workspace& w,l::rs_part_bank_handle h,const a::bank& b) {
  const auto obs=a::observations(b.carrier.leaves);const auto expected=a::solve(b,obs);const auto before=stats(w,h);
  error e{};l::rs_fold_handle point{};l::resident_rs_chart_optimize_report r{};++optimizers;
  CHECK(w.create_rs_chart_optimize("point",h,6,6,100000,1000,{},point,r,e)==rs_scaffold_outcome::complete&&
      r.published&&r.retained&&r.optimization.completed&&r.optimization.optimal&&
      r.optimization.initial.bounds.derivations==expected.raw&&r.optimization.initial.bounds.lower_bound==expected.lower_bound&&
      r.optimization.upper_bound==expected.value.total);
  verify(w,point,expected.winner,obs);stable(before,stats(w,h));return point;
}
void matrix(const char* input,const char* final,const char* control,const char* owned,storage_backend backend,bool strict,bool two) {
  stage="literal completed-boundary chunking, ordered roster, full chart and owned retirement";++matrices;
  const auto shape=two?a::two_loci():a::singleton();const auto obs=a::observations(shape.leaves);
  memory_budget mem{64*g::mib};a::bank initial{},after{};a::optimum winner{};
  {l::workspace w{mem,t::options(backend)};error e{};const auto c=t::load(w,"carrier",input);
    initial=model(w,c,shape,two?7:3,strict);const auto h=bank(w,c,initial);
    if(!two){l::rs_fold_handle p{};l::resident_rs_part_bank_round_report r{};++rounds;
      CHECK(w.create_rs_part_bank_round("primary",h,1979,2,{},p,r,e)&&r.completed&&r.no_eligible);
      verify(w,p,initial.carrier,obs);CHECK(w.drop_rs_fold(p,e));}
    const auto before=stats(w,h);const auto seed=two?stream_two_seed(initial):0;const unsigned draws=two?1:2;
    const auto full=g::predict(initial,seed,2,draws,6,6),one=g::predict(initial,seed,1,draws,6,6);
    const auto second=g::predict(one.base.after,one.base.attempted,1,draws,6,6);
    CHECK(full.base.completed&&one.base.completed&&second.base.completed);same_model(full.base.after,second.base.after);
    if(!two)CHECK(one.base.staged==2&&!one.base.primary_changes&&a::primary(one.base.after).pins==1);
    report begin{};CHECK(start(w,h,seed,draws,6,6,{},begin,e));stable(before,stats(w,h));
    apply(w,h,one,1);const auto r=apply(w,h,second,1);CHECK(r.after.next_rng_state==full.base.attempted);
    cursor_same(before,stats(w,h));after=full.base.after;winner=a::solve(after,obs);save(w,h,final);
    const auto point=optimize(w,h,after);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));
    verify(w,point,winner.winner,obs);l::resident_rs_checkpoint_report cp{};++point_saves;
    CHECK(w.rs_checkpoint(point,owned,{},cp,e)&&cp.completed&&cp.checkpoint.verified&&w.drop_rs_fold(point,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options(backend)};error e{};const auto c=t::load(w,"carrier",input);const auto h=bank(w,c,initial);
    if(!two){l::rs_fold_handle p{};l::resident_rs_part_bank_round_report r{};++rounds;
      CHECK(w.create_rs_part_bank_round("primary",h,1979,2,{},p,r,e)&&r.completed&&r.no_eligible&&w.drop_rs_fold(p,e));}
    const auto seed=two?stream_two_seed(initial):0;const unsigned draws=two?1:2;const auto truth=g::predict(initial,seed,2,draws,6,6);
    memory_budget tm{8*g::mib};{l::rs_part_bank_preserving_trace tr{tm};l::resident_rs_part_bank_preserving_report r{};++explicit_batches;
      CHECK(w.accumulate_rs_part_bank_chart_preserving(h,seed,2,draws,6,6,{},r,e,&tr));compare(r,tr,truth);}
    CHECK(!tm.current());save(w,h,control);files_same(final,control);CHECK(!unlink(control));
    CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options(backend)};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report rr{};++restores;
    CHECK(w.restore_rs_part_bank("bank",final,{},h,rr,e)&&rr.completed&&rr.published&&!rr.continuation_restored);state(stats(w,h),after);
    report missing{};CHECK(!invoke(w,h,0,{},missing,e)&&missing.stop==l::rs_part_bank_stream_stop::unconfigured&&!missing.before.configured);checked();
    report reset{};CHECK(start(w,h,11,1,6,6,{},reset,e));apply(w,h,g::predict(after,11,0,1,6,6),0);
    CHECK(w.retire_rs_part_bank(h,e));const auto fresh=t::load(w,"fresh",owned);verify(w,fresh,winner.winner,obs);
    CHECK(w.drop_rs_fold(fresh,e));t::empty(w);
  }CHECK(!mem.current()&&!unlink(final)&&!unlink(owned));
}
report denied(l::workspace& w,l::rs_part_bank_handle h,const stream& saved,rs_context_limits limits,
    uint64_t cap=8*g::mib,bool probe=false) {
  const auto before=stats(w,h);const auto inv=t::snapshot(w);memory_budget tm{cap};error e{};report r{};
  {l::rs_part_bank_preserving_trace tr{tm};CHECK(!invoke(w,h,1,limits,r,e,&tr,probe));
    CHECK(equal(r.before,saved)&&equal(r.after,saved));stable(before,stats(w,h));inventory(inv,t::snapshot(w));tr.reset();}
  CHECK(!tm.current());checked();return r;
}
struct measured {uint64_t work{},trace{},query{},controller{},reserved{},initial_query{},initial_controller{};};
measured measure(const char* input) {
  stage="measure actual complete invocation for bounded censor thresholds";measured m{};memory_budget mem{64*g::mib},tm{8*g::mib};
  {l::workspace w{mem,t::options()};error e{};const auto c=t::load(w,"carrier",input);const auto b=model(w,c,a::singleton(),3,true);
    const auto h=bank(w,c,b,&m.initial_query,&m.initial_controller);
    m.reserved=t::snapshot(w).reserved_bytes;report begin{};CHECK(start(w,h,0,2,6,6,{},begin,e));report r{};
    {l::rs_part_bank_preserving_trace tr{tm};CHECK(invoke(w,h,1,{},r,e,&tr));compare(r.accumulation,tr,g::predict(b,0,1,2,6,6));checked();
      m.work=r.work;m.trace=tm.peak();m.query=r.accumulation.accumulation.query.peak_bytes;m.controller=r.accumulation.accumulation.controller.peak_bytes;}
  }CHECK(!mem.current()&&!tm.current()&&m.work&&m.trace&&m.query>m.initial_query&&m.controller>m.initial_controller);return m;
}
void failures(const char* input,const measured& full) {
  stage="atomic stream+bank rollback at real work/trace/class/cancel and holder limits";memory_budget mem{64*g::mib};
  {l::workspace w{mem,t::options()};error e{};const auto c=t::load(w,"carrier",input);const auto b=model(w,c,a::singleton(),3,true);const auto h=bank(w,c,b);
    report begin{};CHECK(start(w,h,0,2,6,6,{},begin,e));const auto saved=begin.after;rs_context_limits limits{};
    limits.work.max_work=0;denied(w,h,saved,limits);limits={};limits.max_classes=1;denied(w,h,saved,limits);
    ogi::stop_source stop{};CHECK(stop.request_stop());limits={};limits.cancellation=stop.get_token();CHECK(denied(w,h,saved,limits).cancelled);
    denied(w,h,saved,{},0);denied(w,h,saved,{},full.trace-1);
    uint64_t low{},high=full.work;unsigned n{};
    while(low+1<high){CHECK(++n<=64);limits={};limits.work.max_work=low+(high-low)/2;
      const auto r=denied(w,h,saved,limits,8*g::mib,true);if(r.accumulation.accumulation.sources_staged)high=limits.work.max_work;else low=limits.work.max_work;}
    limits={};limits.work.max_work=high;CHECK(denied(w,h,saved,limits).accumulation.accumulation.sources_staged>0);
    apply(w,h,g::predict(b,0,1,2,6,6),1);CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());
  for(unsigned which=0;which<3;++which){auto options=t::options();
    if(which==0)options.score_bytes=full.query-1;
    if(which==1)options.controller_bytes=full.controller-1;
    if(which==2)options.aggregate_bytes=full.reserved+options.score_bytes+options.output_bytes;
    {l::workspace w{mem,options};error e{};const auto c=t::load(w,"carrier",input);const auto b=model(w,c,a::singleton(),3,true);const auto h=bank(w,c,b);
      report begin{};CHECK(start(w,h,0,2,6,6,{},begin,e));const auto r=denied(w,h,begin.after,{});
      if(which==2)CHECK(r.accumulation.accumulation.sources_staged==1&&r.accumulation.accumulation.materialized==1);
      CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
    }CHECK(!mem.current());
  }
}
void guards(const char* input,const char* continuation) {
  stage="configured/current guards, explicit reset, primary cursor and external basis publication";memory_budget mem{64*g::mib};
  {l::workspace w{mem,t::options()};error e{};const auto c=t::load(w,"carrier",input);const auto b=model(w,c,a::singleton(),3,true);const auto h=bank(w,c,b);
    report r{};CHECK(!invoke(w,h,0,{},r,e)&&r.stop==l::rs_part_bank_stream_stop::unconfigured);checked();
    const auto before=stats(w,h);CHECK(start(w,h,7,2,6,6,{},r,e));const auto saved=r.after;stable(before,stats(w,h));
    constexpr uint64_t invalid[4][3]{{0,6,6},{65,6,6},{2,0,6},{2,7,6}};
    for(const auto& x:invalid){report bad{};CHECK(!start(w,h,9,x[0],x[1],x[2],{},bad,e)&&equal(bad.before,saved));stable(before,stats(w,h));}
    rs_context_limits limits{};limits.work.max_work=0;report bad{};CHECK(!start(w,h,9,2,6,6,limits,bad,e)&&equal(bad.after,saved));
    ogi::stop_source stop{};CHECK(stop.request_stop());limits={};limits.cancellation=stop.get_token();
    CHECK(!start(w,h,9,2,6,6,limits,bad,e)&&equal(bad.after,saved));
    CHECK(start(w,h,0,2,6,6,{},r,e));apply(w,h,g::predict(b,0,0,2,6,6),0);
    const auto point=optimize(w,h,b);CHECK(w.drop_rs_fold(point,e));apply(w,h,g::predict(b,0,0,2,6,6),0);
    l::resident_rs_part_bank_chart_add_report duplicate{};
    CHECK(w.add_rs_part_bank_chart(h,c,6,6,{},duplicate,e)&&duplicate.whole_duplicate&&!duplicate.published);
    apply(w,h,g::predict(b,0,0,2,6,6),0);
    l::rs_fold_handle primary{};l::resident_rs_part_bank_round_report round{};++rounds;
    CHECK(w.create_rs_part_bank_round("primary",h,1979,2,{},primary,round,e)&&round.completed&&round.no_eligible&&w.drop_rs_fold(primary,e));
    const auto scheduled=stats(w,h);CHECK(scheduled.cursor_available);apply(w,h,g::predict(b,0,0,2,6,6),0);cursor_same(scheduled,stats(w,h));
    const auto truth=g::predict(b,0,1,2,6,6);CHECK(truth.base.staged==2&&!truth.base.primary_changes);
    l::resident_rs_part_bank_preserving_report old{};++explicit_batches;
    CHECK(w.accumulate_rs_part_bank_chart_preserving(h,0,1,2,6,6,{},old,e)&&old.accumulation.sources_published==truth.base.staged);
    CHECK(!invoke(w,h,0,{},r,e)&&r.stop==l::rs_part_bank_stream_stop::stale&&r.before.configured&&!r.before_current&&!r.after_current);checked();
    CHECK(start(w,h,truth.base.attempted,2,6,6,{},r,e));apply(w,h,g::predict(truth.base.after,truth.base.attempted,0,2,6,6),0);
    save(w,h,continuation,true);CHECK(w.drop_rs_fold(c,e));apply(w,h,g::predict(truth.base.after,truth.base.attempted,0,2,6,6),0);
    CHECK(w.retire_rs_part_bank(h,e));CHECK(!invoke(w,h,0,{},r,e));checked();t::empty(w);
  }CHECK(!mem.current());
  {l::workspace w{mem,t::options()};error e{};l::rs_part_bank_handle h{};l::resident_rs_part_bank_restore_report restored{};++restores;
    CHECK(w.restore_rs_part_bank("bank",continuation,{},h,restored,e)&&restored.continuation_restored&&stats(w,h).cursor_available);
    report r{};CHECK(!invoke(w,h,0,{},r,e)&&r.stop==l::rs_part_bank_stream_stop::unconfigured);checked();
    CHECK(w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current()&&!unlink(continuation));
}
void boundaries(const char* single,const char* triplet) {
  stage="complete zero/noeligible/filtered-empty/duplicate boundaries commit without source publication";memory_budget mem{64*g::mib};
  for(unsigned which=0;which<4;++which){{l::workspace w{mem,t::options()};error e{};const bool empty=which==1;
    const auto c=t::load(w,"carrier",empty?triplet:single);const auto shape=empty?g::triplets():a::singleton();
    const auto b=model(w,c,shape,empty?7:3,true,which==2?2:which==3?1:64);const auto h=bank(w,c,b);
    const uint64_t lo=which==0?100:empty?2:6,hi=which==0?100:6;report r{};CHECK(start(w,h,0,2,lo,hi,{},r,e));
    const unsigned loci=which>=2?1:2;const auto truth=g::predict(b,0,loci,2,lo,hi);const auto first=apply(w,h,truth,loci);
    if(which==0)CHECK(first.stop==l::rs_part_bank_stream_stop::no_eligible&&!first.accumulation.common.completed);
    if(empty)CHECK(truth.no_preserving==2&&!truth.base.materialized&&!first.accumulation.accumulation.published);
    if(which==3)CHECK(!truth.base.completed&&!first.completed&&first.accumulation.accumulation.sources_staged==1&&
        equal(first.before,first.after)&&!first.accumulation.accumulation.sources_published);
    if(which==2){CHECK(start(w,h,0,2,lo,hi,{},r,e));const auto repeat=g::predict(truth.base.after,0,1,2,lo,hi);
      CHECK(repeat.base.duplicates==2&&!repeat.base.staged);const auto duplicate=apply(w,h,repeat,1);CHECK(duplicate.stream_committed&&!duplicate.accumulation.accumulation.published);}
    CHECK(w.drop_rs_fold(c,e)&&w.retire_rs_part_bank(h,e));t::empty(w);
  }CHECK(!mem.current());}
}
void grammar() {
  stage="both authored signatures and full numeric expressions workers1/4";memory_budget mem{16*g::mib};
  const char* invalid[]{"rs_part_bank_accumulation_begin(bank,1,2,6);","rs_part_bank_accumulation_begin(bank,1,2,6,6,0);",
      "rs_part_bank_accumulation_begin(1,1,2,6,6);","rs_part_bank_accumulation_begin(bank,1,2,6,1+);",
      "rs_part_bank_accumulation_next(bank);","rs_part_bank_accumulation_next(bank,1,2);","rs_part_bank_accumulation_next(bank,1+);"};
  const char* valid[]{"const s=1+2;const d=1+1;const lo=3+3;const hi=2*3;rs_part_bank_accumulation_begin(bank,s+0,d+0,lo+0,hi+0);",
      "const n=1+1;rs_part_bank_accumulation_next(bank,n-1);","rs_part_bank_accumulation_next(bank,0);",
      "rs_part_bank_accumulation_begin(bank,0,0,6,6);","rs_part_bank_accumulation_begin(bank,0,2,0,6);"};
  constexpr unsigned workers[]{1,4};for(auto count:workers){for(const auto p:invalid){l::command_frontend front{mem};error e{};++grammar_runs;
      CHECK(front.begin(t::text(p),e)&&front.refine(count,e)==l::parse_status::invalid&&e.code==errc::malformed);}
    for(const auto p:valid){l::command_frontend front{mem};error e{};++grammar_runs;CHECK(front.begin(t::text(p),e)&&front.refine(count,e)==l::parse_status::ready);}}
  CHECK(!mem.current());
}
}
int main() {
  char dir[]="/tmp/ogi-accumulation-stream-original-XXXXXX";CHECK(mkdtemp(dir));char paths[7][256]{};
  for(unsigned i=0;i<7;++i)CHECK(snprintf(paths[i],sizeof paths[i],"%s/%u.pb",dir,i)>0);
  t::write_fixture(paths[0],a::singleton(),a::observations(8));t::write_fixture(paths[1],a::two_loci(),a::observations(12));
  t::write_fixture(paths[2],g::triplets(),a::observations(8));
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  for(auto backend:backends)for(unsigned strict=0;strict<2;++strict)matrix(paths[0],paths[3],paths[4],paths[5],backend,strict,false);
  for(unsigned strict=0;strict<2;++strict)matrix(paths[1],paths[3],paths[4],paths[5],storage_backend::chain,strict,true);
  guards(paths[0],paths[6]);boundaries(paths[0],paths[2]);const auto full=measure(paths[0]);failures(paths[0],full);grammar();
  for(unsigned i=0;i<3;++i)CHECK(!unlink(paths[i]));CHECK(!rmdir(dir));
  CHECK(starts==nexts&&nexts==returned&&returned==verified&&begins==begin_returned&&begins==begin_verified&&probes<=64&&
      begins==31&&nexts==50+probes&&a::fresh_scores==23&&matrices==6&&explicit_batches==7&&optimizers==7&&
      bank_saves==13&&point_saves==6&&restores==7&&rounds==9&&grammar_runs==24);
  printf("PASS accumulation stream begin=%llu begin_returned=%llu begin_verified=%llu next=%llu returned=%llu verified=%llu probes=%llu matrices=%llu explicit=%llu optimize=%llu bank_saves=%llu point_saves=%llu restores=%llu rounds=%llu grammar=%llu external_scores=%llu\n",
      (unsigned long long)begins,(unsigned long long)begin_returned,(unsigned long long)begin_verified,(unsigned long long)nexts,
      (unsigned long long)returned,(unsigned long long)verified,(unsigned long long)probes,(unsigned long long)matrices,
      (unsigned long long)explicit_batches,(unsigned long long)optimizers,(unsigned long long)bank_saves,
      (unsigned long long)point_saves,(unsigned long long)restores,(unsigned long long)rounds,(unsigned long long)grammar_runs,
      (unsigned long long)a::fresh_scores);
}
