#include "larch3_grammar_regional.hpp"

namespace grammar_regional {
namespace {
bool add(uint64_t& value,uint64_t n,error& e) noexcept {
 return checked_add(value,n,value)||fail(e,errc::overflow,value,"regional search counter overflow");
}
bool same_node(const native_context_node& a,const native_context_node& b) noexcept {
 return a.parent==b.parent&&a.first==b.first&&a.last==b.last&&a.previous==b.previous&&a.next==b.next&&a.children==b.children&&a.witness_leaf==b.witness_leaf&&a.active==b.active;
}
bool same_header(const native_context_local_topology& a,const native_context_local_topology& b) noexcept {
 return a.scope==b.scope&&a.node_count==b.node_count&&a.root==b.root&&a.contextual_total==b.contextual_total&&a.start==b.start&&a.step==b.step&&a.generator_seed==b.generator_seed&&a.separation==b.separation&&a.origin==b.origin&&a.stop==b.stop&&a.completed==b.completed&&a.complete_neighborhood==b.complete_neighborhood&&a.sampled_no_gain==b.sampled_no_gain;
}
struct joined_capture {
 const graph& working;const region& selected;const native_context_boundary& boundary;memory& mem;meter& cost;captures& owned;
 uint64_t limit{},spent{},mandatory{};bool copy_capped{};
 bool take(uint64_t n,error& e) noexcept {
  if(n>limit-spent)return fail(e,errc::resource_limit,spent,"regional callback copy allowance exhausted");
  if(!cost.live(e)||!cost.debit(n,e))return false;spent+=n;return true;
 }
 bool charge(captured& row,uint64_t n,error& e) noexcept {return take(n,e)&&add(row.copy_work,n,e);}
 bool topo_charge(captured& row,uint64_t n,error& e) noexcept {
  if(n>mandatory)return fail(e,errc::invalid_graph,n,"regional mandatory topology accounting underflow");
  if(!charge(row,n,e))return false;mandatory-=n;return true;
 }
 bool copied_bytes(captured& row,memory_budget& role,uint64_t n,error& e) noexcept {
  if(!add(row.copy_bytes,n,e))return false;role.note_copy(n);return true;
 }
 struct callback_phase {
  joined_capture& c;captured& row;const char* name;uint64_t index,began,before,bytes;bool complete{};
  ~callback_phase(){phase(c.cost,name,"search",c.selected.ordinal,index,clock_ns()-began,c.spent-before,row.copy_bytes-bytes,false,complete);}
 };
 bool copy_topology(uint64_t index,const native_context_local_topology& input,error& e) noexcept {
  if(index>=cost.p.outcomes||index>=16||input.scope!=&boundary||!input.nodes||!input.node_count||input.root>=input.node_count||input.contextual_total==none)
   return fail(e,errc::invalid_graph,index,"regional topology has a different or incomplete boundary frame");
  auto& row=owned.rows[index];callback_phase observed{*this,row,"capture_topology",index,clock_ns(),spent,row.copy_bytes};
  if(!topo_charge(row,1,e))return false;
  if(row.copied){
   if(!same_header(row.topology,input)||row.witness!=&working||row.index!=index||row.nodes.size()!=input.node_count)
    return fail(e,errc::invalid_graph,index,"regional response and outcome provenance differ");
   for(size_t i=0;i<input.node_count;++i){if(!topo_charge(row,1,e))return false;if(!same_node(row.nodes[i],input.nodes[i]))return fail(e,errc::invalid_graph,i,"regional response and outcome topologies differ");}
  }else{
   if(!row.nodes.resize(input.node_count,e))return false;
   for(size_t i=0;i<input.node_count;++i){if(!topo_charge(row,1,e))return false;row.nodes[i]=input.nodes[i];if(!copied_bytes(row,mem.topology_capture,sizeof(native_context_node),e))return false;}
   row.topology=input;row.topology.nodes=nullptr;row.witness=&working;row.index=index;row.copied=true;
  }
  observed.complete=true;return true;
 }
 static bool response(void* raw,const native_context_response_view& view,error& e) noexcept {
  auto& c=*static_cast<joined_capture*>(raw);
  if(view.scope!=&c.boundary||view.original_witness!=&c.working||!view.endpoint||view.endpoint_index>=c.cost.p.outcomes||view.endpoint_index>=16||view.carrier!=c.selected.carrier||view.site_count!=view.original_columns||view.original_columns!=c.working.reference_sequence.size||
     (view.class_count&&!view.cells)||(view.site_count&&!view.site_classes))
   return fail(e,errc::invalid_graph,view.endpoint_index,"regional response belongs to a different endpoint basis");
  if(!c.copy_topology(view.endpoint_index,*view.endpoint,e))return false;
  auto& row=c.owned.rows[view.endpoint_index];callback_phase observed{c,row,"capture_response",view.endpoint_index,clock_ns(),c.spent,row.copy_bytes};if(row.response_ready)return fail(e,errc::invalid_graph,view.endpoint_index,"regional response endpoint repeated");
  uint64_t needed{};if(!checked_mul(view.class_count,2,needed)||!checked_add(needed,view.site_count,needed))return fail(e,errc::overflow,view.class_count,"regional response copy WORK overflows");
  if(c.mandatory>c.limit-c.spent||needed>c.limit-c.spent-c.mandatory){c.copy_capped=true;return fail(e,errc::resource_limit,c.spent,"regional optional response copy preserves mandatory topology allowance");}
  buffer<native_context_response_cell> cells{c.mem.response_copy};buffer<uint64_t> sites{c.mem.response_copy},counts{c.mem.response_copy};
  if(!cells.resize(view.class_count,e)||!sites.resize(view.site_count,e)||!counts.resize(view.class_count,e)){c.copy_capped=true;return false;}
  uint64_t weight{};
  for(size_t i=0;i<view.class_count;++i){if(!c.charge(row,1,e))return false;const auto item=view.cells[i];
   if(item.original_class!=i||!item.weight||!item.representative_site||item.representative_site>view.original_columns||item.reference>3||!item.mask||item.mask>15||!checked_add(weight,item.weight,weight))return fail(e,errc::invalid_graph,i,"regional response has an invalid original-class cell");
   cells[i]=item;counts[i]=0;if(!c.copied_bytes(row,c.mem.response_copy,sizeof(native_context_response_cell),e))return false;
  }
  if(weight!=view.original_columns)return fail(e,errc::invalid_graph,weight,"regional response weights do not cover original columns");
  for(size_t i=0;i<view.site_count;++i){if(!c.charge(row,1,e))return false;const auto cl=view.site_classes[i];
   if(cl>=view.class_count||(!counts[size_t(cl)]&&cells[size_t(cl)].representative_site!=i+1)||!checked_add(counts[size_t(cl)],1,counts[size_t(cl)]))return fail(e,errc::invalid_graph,i,"regional response column/class mapping differs");sites[i]=cl;if(!c.copied_bytes(row,c.mem.response_copy,sizeof(uint64_t),e))return false;
  }
  for(size_t i=0;i<view.class_count;++i){if(!c.charge(row,1,e))return false;if(counts[i]!=cells[i].weight||sites[size_t(cells[i].representative_site-1)]!=i)return fail(e,errc::invalid_graph,i,"regional copied response has inconsistent class membership");}
  row.cells=static_cast<buffer<native_context_response_cell>&&>(cells);row.sites=static_cast<buffer<uint64_t>&&>(sites);row.inside=view.weighted_inside;row.response_ready=true;
  observed.complete=true;return true;
 }
 static bool topology(void* raw,const native_context_local_batch& batch,error& e) noexcept {
  auto& c=*static_cast<joined_capture*>(raw);
  if(!batch.rows||!batch.count||batch.count>c.cost.p.outcomes||batch.count>16)return fail(e,errc::invalid_graph,batch.count,"regional local batch exceeds selected outcome inventory");
  for(size_t i=0;i<batch.count;++i)if(!c.copy_topology(i,batch.rows[i],e))return false;
  c.owned.count=batch.count;return true;
 }
};
void observe(native_usage& usage,uint64_t peak,uint64_t current,uint64_t copies,bool drained) noexcept {
 if(peak>usage.peak)usage.peak=peak;usage.current=current;usage.drained=usage.drained&&drained&&!current;
 if(usage.saturated||copies==none||!checked_add(usage.copies,copies,usage.copies)){usage.copies=none;usage.saturated=true;}
}
bool capped_stop(native_context_stop s) noexcept {
 return s==native_context_stop::round_limit||s==native_context_stop::work_limit||s==native_context_stop::trial_limit||s==native_context_stop::accept_limit||s==native_context_stop::time_limit||s==native_context_stop::memory_limit;
}
bool capped_report(const native_context_local_report& local) noexcept {
 const auto& r=local.search;bool result=capped_stop(r.stop)||local.capture.refused||r.outcomes.refused||r.outcomes.response_refused||local.response_capture.refused;
 for(uint64_t i=0;i<smaller(r.requested_starts,native_context_max_starts);++i)result=result||capped_stop(r.starts[i].stop);
 return result;
}
void report_search(const region& selected,uint64_t seed,const native_context_local_report& local,const captures& rows,meter& cost) noexcept {
 const auto& r=local.search;uint64_t duplicates{},unstarted{},nonduplicate{};bool full=true,sampled=true;
 const auto count=smaller(r.requested_starts,native_context_max_starts);
 for(uint64_t i=0;i<count;++i){const auto& s=r.starts[i];duplicates+=s.duplicate;unstarted+=!s.started;
  if(!s.duplicate){++nonduplicate;full=full&&s.started&&s.completed&&s.complete_neighborhood;sampled=sampled&&s.started&&s.completed&&s.sampled_no_gain;}
  json_row row{cost.out.stream,cost.out.okay,"regional_search_start"};row.u("region",selected.ordinal);row.u("start",i);row.u("start_kind",uint64_t(s.kind));row.u("initial_q",s.started?s.initial_score:none);row.u("final_q",s.started?s.final_score:none);row.u("rounds",s.rounds);row.u("trials",s.trials);row.u("accepted",s.accepted);row.u("nni_accepted",s.nni_accepted);row.u("spr_accepted",s.spr_accepted);row.u("stop",uint64_t(s.stop));row.b("started",s.started);row.b("duplicate",s.duplicate);row.b("completed",s.completed);row.b("complete_neighborhood",s.complete_neighborhood);row.b("sampled_no_gain",s.sampled_no_gain);
  if(r.multifurcation_exchange)row.u("exchange_accepted",s.exchange_accepted);
 }
 json_row row{cost.out.stream,cost.out.okay,"regional_search"};row.u("region",selected.ordinal);row.u("seed",seed);row.u("starts",r.requested_starts);row.u("requested_starts",r.requested_starts);row.u("started_starts",r.started);row.u("distinct_starts",r.distinct_starts);row.u("duplicate_starts",duplicates);row.u("unstarted_starts",unstarted);row.u("completed_starts",r.completed_starts);row.u("trials",r.trials);row.u("accepted",r.accepted);row.u("nni_accepted",r.nni_accepted);row.u("spr_accepted",r.spr_accepted);row.u("work",r.work);row.u("primary_q",local.local_ready?local.primary_q:none);row.u("offered",local.offered);row.u("copied",rows.count);row.u("stop",uint64_t(r.stop));row.b("attempted",local.attempted);row.b("local_ready",local.local_ready);row.b("search_complete",r.completed);row.b("complete_neighborhood",nonduplicate&&full);row.b("sampled_no_gain",nonduplicate&&sampled);row.b("capped",capped_report(local));row.b("sink_succeeded",local.sink_succeeded);
 if(r.multifurcation_exchange)row.u("exchange_accepted",r.exchange_accepted);
}
}

bool perform_search(const graph& working,const region& selected,const native_context_boundary& boundary,
 memory& mem,meter& cost,captures& owned,native_context_local_report& local,statistics& stats,error& e) noexcept {
 owned.reset(mem);local={};const auto began=clock_ns(),before=cost.work.spent;const auto envelope=smaller(cost.p.search_work,cost.remaining());
 const uint64_t retention=smaller(10000000,envelope/16),response=smaller(100000000,envelope/8),copy=smaller(100000000,envelope/8),search=envelope-retention-response-copy;
 uint64_t slots{},reserve{};bool admitted=retention&&response&&copy&&search&&cost.trials<cost.p.trials&&cost.accepted<cost.p.accepts;
 if(!checked_mul(selected.leaves,2,slots)||!checked_add(slots,selected.nodes,slots)||!checked_add(slots,1,reserve)||!checked_mul(reserve,cost.p.outcomes,reserve)||!checked_mul(reserve,2,reserve))return fail(e,errc::overflow,selected.ordinal,"regional mandatory topology copy reserve overflows");
 admitted=admitted&&copy>=reserve;
 const auto quota=[&](uint64_t s,uint64_t t,uint64_t u,uint64_t c,bool complete) noexcept {json_row row{cost.out.stream,cost.out.okay,"regional_quota"};row.u("region",selected.ordinal);row.u("envelope",envelope);row.u("search_limit",search);row.u("retention_limit",retention);row.u("response_limit",response);row.u("copy_limit",copy);row.u("topology_copy_reserve",reserve);row.u("search_actual",s);row.u("retention_actual",t);row.u("response_actual",u);row.u("copy_actual",c);row.b("admitted",admitted);row.b("complete",complete);};
 if(!cost.live(e))admitted=false;
 if(!admitted){quota(0,0,0,0,false);stats.capped=true;stats.complete=false;stats.stop="budget_cap";return fail(e,errc::resource_limit,cost.work.spent,"regional joined search envelope unavailable");}
 // Addition modulo2^64 is the declared deterministic per-region seed schedule.
 const auto seed=cost.p.seed+selected.ordinal;
 joined_capture capture{working,selected,boundary,mem,cost,owned,copy,0,reserve};
 native_context_limits limits{};limits.engine=cost.p.engine;limits.starts=cost.p.starts;limits.rounds=cost.p.rounds;limits.seed=seed;limits.sampled_targets=cost.p.sampled;limits.max_target_leaves=cost.p.maximum;limits.max_nodes=source_nodes;limits.max_classes=1000000;limits.max_work=search;limits.max_trials=cost.p.trials-cost.trials;limits.max_accepts=cost.p.accepts-cost.accepted;limits.max_nni_steps=limits.max_accepts;limits.outcomes.max_count=cost.p.outcomes;limits.outcomes.max_regret=8;limits.outcomes.max_bytes=32*mib;limits.outcomes.max_work=retention;limits.outcomes.response_diversity=true;
 limits.multifurcation_exchange=cost.p.multifurcation_exchange;
 if(limits.multifurcation_exchange)limits.starts=1;
 native_context_local_policy policy{};policy.sink=joined_capture::topology;policy.context=&capture;policy.capture.max_candidates=32;policy.capture.max_work=smaller(1000000,retention);policy.capture.max_regret=8;policy.response_capture.sink=joined_capture::response;policy.response_capture.context=&capture;policy.response_capture.limits.owner_bytes=32*mib;policy.response_capture.limits.scratch_bytes=16*mib;policy.response_capture.limits.max_work=response;policy.response_capture.limits.max_masks=16000000;policy.response_capture.limits.max_classes=1000000;
 const auto native_ns=cost.ns_remaining();
 if(!native_ns){admitted=false;quota(0,0,0,0,false);stats.capped=true;stats.complete=false;stats.stop="budget_cap";return fail(e,errc::resource_limit,cost.work.spent,"regional joined search deadline exhausted");}
 limits.max_scan_ns=native_ns;
 const auto trial_limit=limits.max_trials,accept_limit=limits.max_accepts;
 const bool okay=boundary.search_local(mem.search,mem.search_scratch,limits,{},policy,local,e);const auto cause=e;
 if(local.attempted){++stats.attempted;if(local.search.completed)++stats.completed;else ++stats.censored;}
 observe(mem.retention,local.search.outcomes.peak_bytes,local.search.outcomes.current_bytes,local.search.outcomes.copy_bytes,!local.search.outcomes.current_bytes);
 if(local.response_capture.enabled){observe(mem.response,local.response_capture.owner_peak_bytes,local.response_capture.owner_current_bytes,local.response_capture.copy_bytes,local.response_capture.owners_retired);observe(mem.response_scratch,local.response_capture.scratch_peak_bytes,local.response_capture.scratch_current_bytes,0,local.response_capture.owners_retired);}
 bool counted=true;
 if(local.search.work>search||local.search.outcomes.work>retention||local.response_capture.work>response||capture.spent>copy||local.search.trials>trial_limit||local.search.accepted>accept_limit||local.search.requested_starts>native_context_max_starts)
  counted=fail(e,errc::invalid_graph,selected.ordinal,"regional native counters exceed captured joined allowances");
 uint64_t native_paid{};
 if(counted&&(!checked_add(local.search.work,local.search.outcomes.work,native_paid)||!checked_add(native_paid,local.response_capture.work,native_paid)))counted=fail(e,errc::overflow,selected.ordinal,"regional joined Native WORK sum overflows");
 if(counted)counted=cost.debit(native_paid,e)&&add(cost.trials,local.search.trials,e)&&add(cost.accepted,local.search.accepted,e);
 quota(local.search.work,local.search.outcomes.work,local.response_capture.work,capture.spent,okay&&counted);report_search(selected,seed,local,owned,cost);
 phase(cost,"search","",selected.ordinal,none,clock_ns()-began,cost.work.spent-before,0,true,okay&&counted);
 if(!mem.retention.drained||!mem.response.drained||!mem.response_scratch.drained)return fail(e,errc::invalid_graph,selected.ordinal,"regional native private owners did not retire");
 if(!counted)return false;
 if(!okay){e=cause;return false;}
 if(!local.local_ready||!local.sink_succeeded||!owned.count)return fail(e,errc::invalid_graph,selected.ordinal,"regional local delivery did not retain a complete primary");
 for(uint64_t i=0;i<owned.count;++i){const auto& row=owned.rows[i];if(!row.copied)return fail(e,errc::invalid_graph,i,"regional delivered endpoint lacks an owned topology");
  if(row.response_ready)for(size_t cl=0;cl<smaller(row.cells.size(),64);++cl){const auto& c=row.cells[cl];json_row out{cost.out.stream,cost.out.okay,"regional_response"};out.u("region",selected.ordinal);out.u("outcome",i);out.u("original_class",c.original_class);out.u("representative_site",c.representative_site);out.u("weight",c.weight);out.u("reference",c.reference);out.u("mask",c.mask);}
 }
 if(capped_report(local)||capture.copy_capped)stats.capped=true;
 e={};return true;
}
}
