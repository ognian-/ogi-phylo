#include "rs_local_contributor_query_internal.hpp"
#include "rs_local_experiment_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
constexpr uint64_t query_version=1,policy_cells=8,payload_cells=1+1+policy_cells+query_summary_cells;
constexpr uint64_t maximum_work=600000000000ULL;
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
bool empty_summary(const rs_local_query_summary& s) noexcept {
  const auto& r=s.last;
  return !s.attempts&&!s.finished&&!s.failures&&!s.adoptions&&!s.work&&
    !r.ordinal&&!r.input_revision&&!r.result_revision&&!r.loci&&!r.before_work&&!r.after_work&&!r.work&&
    !r.before_total&&!r.before_ua&&!r.after_total&&!r.after_ua&&!r.candidate_total&&!r.candidate_ua&&!r.rank&&
    r.outcome==rs_scaffold_outcome::unavailable&&r.stop==rs_chart_optimize_stop::none&&
    !r.verified&&!r.rank_available&&!r.search_completed&&!r.optimal&&!r.adopted&&!r.cancelled;
}
bool policy_valid(const rs_chart_session_limits& p,const values& model,const epoch& cursor) noexcept {
  const auto& a=p.family;const auto& k=a.kernel;const auto& held=model.limits;
  const auto& acquisition=cursor.policy.search.local.kernel;
  return k.work.max_work&&k.work.max_work<=minimum(minimum(maximum_work,cursor.acquisition.limit),minimum(held.kernel.work.max_work,acquisition.work.max_work))&&
    k.max_classes&&k.max_classes<=minimum(held.kernel.max_classes,acquisition.max_classes)&&
    k.tile_classes&&k.tile_classes<=minimum(64,minimum(held.kernel.tile_classes,acquisition.tile_classes))&&
    a.max_sources&&a.max_sources<=minimum(64,held.max_sources)&&
    a.max_options&&a.max_options<=minimum(64,held.max_options)&&
    a.max_derivations&&a.max_derivations<=minimum(100000,held.max_derivations);
}
template<class T> bool inspect_cell(const T& source,T& destination,meter& work) noexcept {
  if(!work.take())return false;
  destination=source;return true;
}
bool inspect_query(const query_state& source,query_state& destination,meter& work) noexcept {
  if(!inspect_cell(source.bound,destination.bound,work))return false;
  const auto& p=source.policy;const auto& f=p.family;const auto& k=f.kernel;
  auto& out=destination.policy;auto& family=out.family;auto& kernel=family.kernel;
  const auto& s=source.summary;const auto& r=s.last;auto& summary=destination.summary;auto& record=summary.last;
  struct scalar {const uint64_t* source;uint64_t* destination;};
  const scalar fields[]{
    {&k.work.max_work,&kernel.work.max_work},{&k.max_classes,&kernel.max_classes},{&k.tile_classes,&kernel.tile_classes},
    {&f.max_sources,&family.max_sources},{&f.max_options,&family.max_options},{&f.max_derivations,&family.max_derivations},
    {&p.max_prefixes,&out.max_prefixes},{&p.max_extra_witnesses,&out.max_extra_witnesses},
    {&s.attempts,&summary.attempts},{&s.finished,&summary.finished},{&s.failures,&summary.failures},
    {&s.adoptions,&summary.adoptions},{&s.work,&summary.work},
    {&r.ordinal,&record.ordinal},{&r.input_revision,&record.input_revision},{&r.result_revision,&record.result_revision},
    {&r.loci,&record.loci},{&r.before_work,&record.before_work},{&r.after_work,&record.after_work},{&r.work,&record.work},
    {&r.before_total,&record.before_total},{&r.before_ua,&record.before_ua},{&r.after_total,&record.after_total},
    {&r.after_ua,&record.after_ua},{&r.candidate_total,&record.candidate_total},{&r.candidate_ua,&record.candidate_ua},{&r.rank,&record.rank}
  };
  for(const auto& field:fields)if(!inspect_cell(*field.source,*field.destination,work))return false;
  if(!inspect_cell(r.outcome,record.outcome,work)||!inspect_cell(r.stop,record.stop,work))return false;
  struct flag {const bool* source;bool* destination;};
  const flag flags[]{
    {&r.verified,&record.verified},{&r.rank_available,&record.rank_available},{&r.search_completed,&record.search_completed},
    {&r.optimal,&record.optimal},{&r.adopted,&record.adopted},{&r.cancelled,&record.cancelled}
  };
  for(const auto& field:flags)if(!inspect_cell(*field.source,*field.destination,work))return false;
  return true;
}
struct stream {
  codec io;meter& work;error& err;
  bool number(uint64_t& value) noexcept {
    if(!work.take())return false;
    if(io.number(io.context,value))return true;
    return err.code!=errc::none?false:fail(err,io.reading?errc::malformed:errc::io,work.work,"local query payload transport failed");
  }
  bool flag(bool& value) noexcept {
    auto bit=uint64_t(value);if(!number(bit))return false;
    if(bit>1)return fail(err,errc::malformed,work.work,"local query payload flag is invalid");
    value=bit!=0;return true;
  }
  bool finish() noexcept {
    if(!work.take(0))return false;
    return io.complete(io.context)||
      (err.code!=errc::none?false:fail(err,io.reading?errc::malformed:errc::io,work.work,"local query payload did not end exactly"));
  }
};
bool configuration(stream& io,query_state& value) noexcept {
  uint64_t version=query_version;if(!io.number(version)||version!=query_version)
    return io.err.code!=errc::none?false:fail(io.err,errc::malformed,0,"local query payload version is unsupported");
  if(!io.flag(value.bound))return false;
  const auto& p=value.policy;const auto& f=p.family;const auto& k=f.kernel;
  uint64_t fields[policy_cells]{};
  if(value.bound&&!io.io.reading){
    fields[0]=k.work.max_work;fields[1]=k.max_classes;fields[2]=k.tile_classes;
    fields[3]=f.max_sources;fields[4]=f.max_options;fields[5]=f.max_derivations;
    fields[6]=p.max_prefixes;fields[7]=p.max_extra_witnesses;
  }
  for(auto& field:fields)if(!io.number(field))return false;
  if(!value.bound)for(const auto field:fields)if(field)
    return fail(io.err,errc::malformed,0,"unbound local query payload has a hidden policy");
  if(io.io.reading){
    auto& out=value.policy;auto& family=out.family;auto& kernel=family.kernel;
    kernel.work.max_work=fields[0];kernel.max_classes=fields[1];kernel.tile_classes=fields[2];kernel.cancellation={};
    family.max_sources=fields[3];family.max_options=fields[4];family.max_derivations=fields[5];
    out.max_prefixes=fields[6];out.max_extra_witnesses=fields[7];
  }
  return true;
}
bool summary(stream& io,rs_local_query_summary& value) noexcept {
  uint64_t* aggregate[]{&value.attempts,&value.finished,&value.failures,&value.adoptions,&value.work};
  for(auto* field:aggregate)if(!io.number(*field))return false;
  auto& r=value.last;
  uint64_t* fields[]{&r.ordinal,&r.input_revision,&r.result_revision,&r.loci,&r.before_work,&r.after_work,&r.work,
    &r.before_total,&r.before_ua,&r.after_total,&r.after_ua,&r.candidate_total,&r.candidate_ua,&r.rank};
  for(auto* field:fields)if(!io.number(*field))return false;
  auto outcome=uint64_t(r.outcome),stop=uint64_t(r.stop);
  if(!io.number(outcome)||!io.number(stop))return false;
  if(outcome>uint64_t(rs_scaffold_outcome::complete)||stop>uint64_t(rs_chart_optimize_stop::invalid))
    return fail(io.err,errc::malformed,r.ordinal,"local query payload outcome or stop is invalid");
  r.outcome=rs_scaffold_outcome(outcome);r.stop=rs_chart_optimize_stop(stop);
  return io.flag(r.verified)&&io.flag(r.rank_available)&&io.flag(r.search_completed)&&io.flag(r.optimal)&&
    io.flag(r.adopted)&&io.flag(r.cancelled);
}
bool validate_remaining(const query_state& value,const values& model,const epoch& cursor,uint64_t total,uint64_t ua,
    const rs_context_limits& limits,metrics& report,error& err) noexcept {
  if(report.work>limits.work.max_work)return fail(err,errc::overflow,report.work,"local query payload WORK is inconsistent");
  auto remaining=limits;remaining.work.max_work-=report.work;metrics checked{};
  const bool valid=validate_query(value,model,cursor,total,ua,remaining,checked,err);
  report.cancelled|=checked.cancelled;
  if(checked.work>limits.work.max_work-report.work)
    return fail(err,errc::overflow,report.work,"local query validation exceeded remaining WORK");
  report.work+=checked.work;return valid;
}
} // namespace

bool validate_query(const query_state& source,const values& model,const epoch& cursor,uint64_t total,uint64_t ua,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};meter work{limits,report.work,report.cancelled,err};
  // Read and copy every logical field only after its own gate. Predicates use
  // this complete local record, so a failed bounded copy reports its actual
  // prefix and a malformed record still received a real full inspection.
  query_state inspected{};if(!inspect_query(source,inspected,work))return false;
  const auto& value=inspected;
  if(!model.revision||!model.leaves||model.leaves!=cursor.original_leaves||ua>total||
     !cursor.acquisition.limit||cursor.acquisition.limit>experiment_cumulative_ceiling(cursor.policy.experiment)||cursor.acquisition.spent>cursor.acquisition.limit)
    return fail(err,errc::invalid_graph,0,"local query payload lacks a valid current boundary");
  const auto& s=value.summary;const auto& r=s.last;
  if(!value.bound){
    if(!empty_summary(s))return fail(err,errc::invalid_graph,0,"unbound local query summary is not empty");
    report.completed=true;return true;
  }
  uint64_t terminal{},after{};
  if(!policy_valid(value.policy,model,cursor)||!s.attempts||!checked_add(s.finished,s.failures,terminal)||terminal!=s.attempts||
     s.adoptions>s.finished||s.work>cursor.acquisition.spent||r.ordinal!=s.attempts||r.loci>cursor.rows.size()||
     !r.input_revision||r.input_revision>r.result_revision||r.result_revision>model.revision||
     !r.work||!checked_add(r.before_work,r.work,after)||after!=r.after_work||r.after_work>cursor.acquisition.spent||r.work>s.work||
     r.before_ua>r.before_total||r.after_ua>r.after_total||r.candidate_ua>r.candidate_total||
     uint64_t(r.outcome)>uint64_t(rs_scaffold_outcome::complete)||uint64_t(r.stop)>uint64_t(rs_chart_optimize_stop::invalid)||
     (r.optimal&&!r.search_completed)||(r.rank_available&&!r.verified))
    return fail(err,errc::invalid_graph,r.ordinal,"local query policy or terminal lineage is inconsistent");
  // The preceding r.work<=s.work guard makes this subtraction exact. Every
  // previous query debit must already belong to the last attempt's BEFORE W.
  const auto previous_work=s.work-r.work;
  if(s.work>r.after_work||previous_work>r.before_work)
    return fail(err,errc::invalid_graph,r.ordinal,"local query aggregate WORK exceeds its terminal lineage");
  if(r.result_revision==model.revision&&(r.after_total!=total||r.after_ua!=ua))
    return fail(err,errc::invalid_graph,r.ordinal,"local query terminal objective differs from current carrier");
  if(r.outcome==rs_scaffold_outcome::unavailable){
    const bool failure_stop=r.stop==rs_chart_optimize_stop::resource_limit||r.stop==rs_chart_optimize_stop::cancelled||
      r.stop==rs_chart_optimize_stop::invalid;
    if(!s.failures||!failure_stop||r.cancelled!=(r.stop==rs_chart_optimize_stop::cancelled)||
       r.verified||r.rank_available||r.search_completed||r.optimal||r.adopted||r.candidate_total||r.candidate_ua||r.rank)
      return fail(err,errc::invalid_graph,r.ordinal,"failed local query has an authoritative terminal result");
  }else if(!s.finished||!r.verified||r.cancelled||r.search_completed!=r.optimal||
      (r.outcome==rs_scaffold_outcome::complete)!=r.search_completed||
      (r.search_completed&&r.stop!=rs_chart_optimize_stop::root_bound&&r.stop!=rs_chart_optimize_stop::exhausted))
    return fail(err,errc::invalid_graph,r.ordinal,"finished local query lacks a verified terminal result");
  if(r.adopted){
    if(!s.adoptions||!r.verified||r.cancelled||r.result_revision<=r.input_revision||r.candidate_total>=r.before_total||
       r.after_total!=r.candidate_total||r.after_ua!=r.candidate_ua)
      return fail(err,errc::invalid_graph,r.ordinal,"local query adoption is not a strict verified transition");
  }else if(r.result_revision!=r.input_revision||r.after_total!=r.before_total||r.after_ua!=r.before_ua||
      (r.verified&&(r.candidate_total!=r.before_total||r.candidate_ua!=r.before_ua)))
    return fail(err,errc::invalid_graph,r.ordinal,"nonadopted local query changed the current frontier");
  report.completed=true;return true;
}

bool query_payload(codec io,query_state& value,const values& model,const epoch& cursor,uint64_t total,uint64_t ua,
    rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(!io.number||!io.complete||(io.reading&&!io.remaining))
    return fail(err,errc::invalid_graph,0,"local query payload codec is incomplete");
  if(io.reading&&(value.bound||!empty_summary(value.summary)))
    return fail(err,errc::invalid_graph,0,"local query payload needs an empty private destination");
  if(io.reading&&io.remaining(io.context)!=payload_cells*sizeof(uint64_t))
    return fail(err,errc::malformed,0,"local query payload extent is not exact");
  meter work{limits,report.work,report.cancelled,err};stream transport{io,work,err};
  query_state staged=io.reading?query_state{}:value;staged.policy.family.kernel.cancellation={};
  if(!work.take(0)||(!io.reading&&!validate_remaining(staged,model,cursor,total,ua,limits,report,err))||
     !configuration(transport,staged)||!summary(transport,staged.summary)||!transport.finish())return false;
  if(io.reading){
    if(!validate_remaining(staged,model,cursor,total,ua,limits,report,err)||!work.take(0))return false;
    value=staged;cursor.memory.note_copy(sizeof(value));report.copy_bytes=sizeof(value);
  }
  report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
