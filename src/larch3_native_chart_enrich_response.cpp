#include "larch3_native_chart_enrich_response.hpp"
#include <ogi_phylo/larch3_native_chart_enrich.hpp>
#include <ogi/io/stdio_row.hpp>
#include <stdarg.h>
#include <string.h>

namespace ogi_phylo::larch3 {
namespace {constexpr uint64_t response_footer_reserve=4096;}
bool native_chart_response_file::reject(errc code,uint64_t at,const char* message) noexcept {
  report_.refused=true;if(report_.problem.code==errc::none)fail(report_.problem,code,at,message);return false;
}
bool native_chart_response_file::line(bool final,const char* format,...) noexcept {
  if(io_failed_||(!final&&report_.refused))return false;
  char text[1024]{};va_list args;va_start(args,format);const int length=vsnprintf(text,sizeof text,format,args);va_end(args);
  if(length<0||size_t(length)>=sizeof text)return reject(errc::overflow,0,"response file record extent invalid");
  if(!checked_add(report_.format_work,1,report_.format_work))return reject(errc::overflow,0,"response formatting work overflow");
  const uint64_t ceiling=final?report_.limit_bytes:report_.limit_bytes-response_footer_reserve;
  const auto prior=output_.metrics().accepted_bytes;
  if(prior>ceiling||uint64_t(length)>ceiling-prior)return reject(errc::resource_limit,prior,"response file byte limit exhausted");
  const auto code=output_.raw({reinterpret_cast<const uint8_t*>(text),size_t(length)});
  const auto now=output_.metrics().accepted_bytes;if(now>=prior)memory_.note_copy(now-prior);report_.accepted_bytes=now;
  if(code){io_failed_=true;return reject(errc::io,uint64_t(code),"response file write failed");}return true;
}
bool native_chart_response_file::open(const char* path,uint64_t limit,const resident_native_chart_enrich_report& r,const graph& witness,error& err) noexcept {
  report_.requested=path!=nullptr;report_.limit_bytes=limit;if(!path)return true;
  if(!limit||limit==__UINT64_MAX__||limit<8192){reject(errc::resource_limit,limit,"response file needs at least8192 finite bytes");err=report_.problem;return false;}
  size_t length{};while(length<sizeof path_&&path[length])++length;
  if(!length||length==sizeof path_){reject(errc::resource_limit,length,"response file path is empty/too long");err=report_.problem;return false;}
  memcpy(path_,path,length+1);const int n=snprintf(temporary_,sizeof temporary_,"%s.tmp.XXXXXX",path_);
  if(n<=0||size_t(n)>=sizeof temporary_){reject(errc::overflow,length,"response temporary path too long");err=report_.problem;return false;}
  report_.reserved_bytes=memory_.limit();const auto opened=output_.create_temporary(path_,temporary_);
  if(opened){io_failed_=true;reject(errc::io,uint64_t(opened),"response temporary creation failed");err=report_.problem;return false;}report_.opened=true;
  if(!scratch_.resize(8192,err)){reject(err.code,err.offset,err.message);return false;}
  const auto bound=output_.bind_buffer({scratch_.data(),scratch_.size()});
  if(bound){io_failed_=true;reject(errc::io,uint64_t(bound),"response buffer binding failed");err=report_.problem;return false;}
  ready_=true;witness_=&witness;
  if(!line(false,"native_context_response_file version=1 source_slot=%u source_generation=%llu witness_slot=%u witness_generation=%llu mode=%llu roots=%llu inside_scope=aggregate_local_minimum whole_receipt=0\n",r.source_slot,(unsigned long long)r.source_generation,r.witness_slot,(unsigned long long)r.witness_generation,(unsigned long long)r.mode,(unsigned long long)r.root_count)){err=report_.problem;return false;}
  for(size_t i=0;i<r.root_count;++i)if(!line(false,"source_root ordinal=%llu runtime_id=%llu\n",(unsigned long long)i,(unsigned long long)r.roots[i])){err=report_.problem;return false;}return true;
}
native_context_response_capture native_chart_response_file::capture() noexcept {
  native_context_response_capture out{};if(report_.requested&&!report_.refused&&!io_failed_){out.sink=receive;out.context=this;}return out;
}
bool native_chart_response_file::receive(void* opaque,const native_context_response_view& v,error& err) noexcept {
  auto& self=*static_cast<native_chart_response_file*>(opaque);auto& r=self.report_;
  if(!self.ready_||r.refused||self.io_failed_){err=r.problem;return false;}const auto* t=v.endpoint;
  if(!v.scope||v.original_witness!=self.witness_||!t||t->scope!=v.scope||!t->nodes||!t->node_count||t->root>=t->node_count||(v.class_count&&!v.cells)||(v.site_count&&!v.site_classes)||v.site_count!=v.original_columns){self.reject(errc::invalid_graph,0,"response file frame does not match bound witness/topology");err=r.problem;return false;}
  const auto id=r.endpoints;
  const auto count=[&](uint64_t& n) noexcept {return checked_add(n,1,n)||self.reject(errc::overflow,n,"response file count overflow");};
  if(!self.line(false,"endpoint id=%llu native_index=%llu carrier=%llu root=%llu nodes=%llu classes=%llu columns=%llu inside_B=%llu contextual_Q=%llu start=%llu step=%llu seed=%llu origin=%u stop=%u completed=%u complete_neighborhood=%u sampled_no_gain=%u separation=%llu\n",(unsigned long long)id,(unsigned long long)v.endpoint_index,(unsigned long long)v.carrier,(unsigned long long)t->root,(unsigned long long)t->node_count,(unsigned long long)v.class_count,(unsigned long long)v.original_columns,(unsigned long long)v.weighted_inside,(unsigned long long)t->contextual_total,(unsigned long long)t->start,(unsigned long long)t->step,(unsigned long long)t->generator_seed,unsigned(t->origin),unsigned(t->stop),unsigned(t->completed),unsigned(t->complete_neighborhood),unsigned(t->sampled_no_gain),(unsigned long long)t->separation)){err=r.problem;return false;}
  for(size_t i=0;i<t->node_count;++i){const auto& n=t->nodes[i];
    if(!self.line(false,"node endpoint=%llu id=%llu parent=%llu first=%llu last=%llu previous=%llu next=%llu children=%llu witness_leaf=%llu active=%u\n",(unsigned long long)id,(unsigned long long)i,(unsigned long long)n.parent,(unsigned long long)n.first,(unsigned long long)n.last,(unsigned long long)n.previous,(unsigned long long)n.next,(unsigned long long)n.children,(unsigned long long)n.witness_leaf,unsigned(n.active))||!count(r.nodes)){err=r.problem;return false;}}
  uint64_t columns{};
  for(size_t i=0;i<v.class_count;++i){const auto& c=v.cells[i];
    if(c.original_class!=i||!c.weight||c.reference>3||!c.mask||c.mask>15||!c.representative_site||c.representative_site>v.original_columns||!checked_add(columns,c.weight,columns)){self.reject(errc::invalid_graph,i,"response file class descriptor invalid");err=r.problem;return false;}
    if(!self.line(false,"class endpoint=%llu original_class=%llu representative_site=%llu weight=%llu reference=%u mask=%u\n",(unsigned long long)id,(unsigned long long)c.original_class,(unsigned long long)c.representative_site,(unsigned long long)c.weight,unsigned(c.reference),unsigned(c.mask))||!count(r.classes)){err=r.problem;return false;}}
  if(columns!=v.original_columns){self.reject(errc::invalid_graph,columns,"response class weights do not cover original columns");err=r.problem;return false;}
  for(size_t i=0;i<v.site_count;++i){if(v.site_classes[i]>=v.class_count){self.reject(errc::invalid_graph,i,"response site class invalid");err=r.problem;return false;}
    if(!self.line(false,"site endpoint=%llu original_site=%llu original_class=%llu\n",(unsigned long long)id,(unsigned long long)(i+1),(unsigned long long)v.site_classes[i])||!count(r.sites)){err=r.problem;return false;}}
  if(!self.line(false,"endpoint_end id=%llu complete=1\n",(unsigned long long)id)||!count(r.endpoints)){err=r.problem;return false;}return true;
}
void native_chart_response_file::finish(bool primary,const resident_native_chart_enrich_report& r) noexcept {
  bool complete=primary&&r.enrichment.family_published&&!report_.refused&&!io_failed_;
  if(r.policy.portfolio.region.enrich){complete=complete&&r.enrichment.response_capture_admitted;for(size_t i=0;i<r.root_count;++i){const auto& c=r.enrichment.local[i].response_capture;complete=complete&&c.enabled&&c.completed&&!c.refused&&!c.invalid&&!c.cancelled&&c.captured==c.requested&&c.sink_calls==c.captured;}}
  if(ready_&&!io_failed_){
    for(size_t i=0;i<r.root_count;++i){const auto& c=r.enrichment.local[i].response_capture;
      if(!line(true,"region ordinal=%llu source_root=%llu carrier=%llu requested=%llu captured=%llu work=%llu copies=%llu completed=%u refused=%u\n",(unsigned long long)i,(unsigned long long)r.roots[i],(unsigned long long)r.enrichment.preparation.regions[i].witness_carrier,(unsigned long long)c.requested,(unsigned long long)c.captured,(unsigned long long)c.work,(unsigned long long)c.copy_bytes,unsigned(c.completed),unsigned(c.refused)))complete=false;}
    if(line(true,"response_end scope=delivery_only complete=%u primary_family_published=%u primary_completed=%u endpoints=%llu classes=%llu sites=%llu\n",unsigned(complete),unsigned(r.enrichment.family_published),unsigned(r.enrichment.completed),(unsigned long long)report_.endpoints,(unsigned long long)report_.classes,(unsigned long long)report_.sites)){
      const auto sealed=output_.finish();if(!sealed){report_.sealed=true;const auto published=output_.publish_no_replace();report_.published=output_.published();if(published)reject(errc::io,uint64_t(published),"response file no-replace publication/cleanup failed");}
      else {io_failed_=true;reject(errc::io,uint64_t(sealed),"response file flush/close failed");}}}
  if(!report_.published){const auto cancelled=output_.cancel();if(cancelled&&report_.problem.code==errc::none)reject(errc::io,uint64_t(cancelled),"response temporary cleanup failed");}
  report_.completed=complete&&report_.published&&report_.sealed;report_.temporary_cleaned=output_.temporary_cleaned();const auto& m=output_.metrics();report_.accepted_bytes=m.accepted_bytes;report_.written_bytes=m.bytes_written;report_.write_calls=m.write_calls;
  scratch_=buffer<uint8_t>{memory_,true};report_.copy_bytes=memory_.tracked_copy_bytes();report_.owner_peak_bytes=memory_.peak();report_.owner_current_bytes=memory_.current();report_.owners_retired=memory_.current()==0;ready_=false;
}
native_chart_response_file::~native_chart_response_file(){if(ready_)(void)output_.cancel();}
namespace {
struct field {const char* name;uint64_t value;};
bool fields(ogi::io::stdio_row& row,const field* values,size_t count) noexcept {
  for(size_t i=0;i<count;++i)if(!row.u64(values[i].name,values[i].value))return false;return row.finish();
}
bool semantic_error(errc code) noexcept {return code==errc::invalid_graph||code==errc::malformed;}
const char* compose_stop(native_context_compose_stop stop) noexcept {
  switch(stop){case native_context_compose_stop::none:return "none";case native_context_compose_stop::work_limit:return "work_limit";
    case native_context_compose_stop::memory_limit:return "memory_limit";case native_context_compose_stop::cancelled:return "cancelled";
    case native_context_compose_stop::invalid:return "invalid";case native_context_compose_stop::unsupported:return "unsupported";}
  return "invalid";
}
const char* start_name(native_context_start_kind kind) noexcept {
  switch(kind){case native_context_start_kind::identity:return "identity";case native_context_start_kind::warm:return "warm";
    case native_context_start_kind::random:return "random";}
  return "invalid";
}
const char* preparation_name(native_context_preparation_mode mode) noexcept {
  switch(mode){case native_context_preparation_mode::active:return "active";
    case native_context_preparation_mode::full_reference:return "full";}
  return "invalid";
}
}
bool write_native_chart_enrich_response(FILE* output,const char* name,const resident_native_chart_enrich_report& r,
    bool accepted,const error& problem) noexcept {
  const auto& h=r.enrichment;const auto& p=h.preparation;const auto& c=h.composition;
  const auto& policy=r.policy;const auto& batch=policy.portfolio;const auto& limits=batch.region;
  const bool consistent=accepted||!semantic_error(problem.code);
  const bool family_available=consistent&&r.published&&h.family_published&&c.completed&&c.validated;
  uint64_t whole_publications{};
  for(size_t i=0;i<r.root_count&&i<native_context_portfolio_capacity;++i){const auto& s=h.local[i].search;
    uint64_t next{};
    if(!checked_add(whole_publications,uint64_t(s.published),next)||!checked_add(next,s.outcomes.published,whole_publications)){
      whole_publications=__UINT64_MAX__;break;}
  }
  ogi::io::stdio_row row{output};
  if(!row.begin("chart_enrich",name)||fprintf(output,
      " output_kind=ordinary_fixed_scaffold_family scope=fixed_witness_scaffold_grammar internal_labels=reference composition_stop=%s outside_preparation=%s",
      compose_stop(c.stop),preparation_name(policy.preparation_mode))<0)return false;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},{"request_attempted",r.attempted},
    {"attempted",h.attempted},{"published",r.published},{"family_published",h.family_published},{"family_available",family_available},
    {"family_validated",c.validated},{"completed",h.completed},{"cancelled",r.cancelled||h.cancelled},
    {"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
    {"output_slot",r.output_slot},{"output_generation",r.output_generation},{"mode",r.mode},{"seed",limits.enrichment.seed},
    {"starts",limits.enrichment.starts},{"max_source_variants",limits.max_source_variants},{"warm_sample_limit",limits.warm_sample_limit},
    {"search_enabled",limits.enrich},{"warm_enabled",limits.enrich&&limits.warm_starts},{"requested_roots",r.requested_root_count},
    {"outside_preparation_mode",uint64_t(policy.preparation_mode)},
    {"regions_requested",p.requested},{"regions_attempted",p.attempted},{"regions_completed",p.completed_regions},{"regions_capped",p.capped_regions},
    {"witness_verified",p.witness_verified},{"observations_verified",p.observations_verified},
    {"baseline_total_available",consistent&&p.witness_verified&&p.observations_verified},{"baseline_total",p.baseline_total},{"baseline_actual_ua",p.baseline_ua},
    {"baseline_assignment_total",p.witness_assignment.score},{"baseline_assignment_actual_ua",p.witness_assignment.ua_score},
    {"baseline_verification_total",p.witness_verification.score},{"baseline_verification_actual_ua",p.witness_verification.ua_score},
    {"baseline_assignment_ns",p.witness_assignment.total_ns},{"baseline_verification_ns",p.witness_verification.total_ns},
    {"contains_checked_witness",family_available&&h.contains_checked_witness},{"local_families",h.local_families},
    {"local_outcomes",h.local_outcomes},{"neutral_outcomes",h.neutral_outcomes},
    {"output_nodes",r.output_nodes},{"output_edges",r.output_edges},{"family_mutation_records",c.output_mutations},{"family_allele_records",c.output_alleles},
    {"shared_work",p.shared_work},{"shared_work_limit",batch.shared_work_limit},{"shared_prepare_ns",p.shared_prepare_ns},
    {"shared_peak_bytes",p.shared_peak_bytes},{"shared_copy_bytes",p.shared_copy_bytes},{"shared_witness_prepared",p.shared_witness.prepared},
    {"shared_observation_work",p.shared_witness.observation_work},{"shared_join_work",p.shared_witness.join_work},{"shared_index_work",p.shared_witness.index_work},
    {"boundary_batch_requested",p.boundary_batch.requested},{"boundary_batch_prepared",p.boundary_batch.prepared},
    {"boundary_batch_work",p.boundary_batch.work},{"boundary_shared_dp_work",p.boundary_batch.shared_dp_work},{"boundary_batch_prepare_ns",p.boundary_batch.prepare_ns},
    {"boundary_projected",p.boundary_batch.projected},{"boundary_active_statistics_available",p.boundary_batch.active_statistics_available},
    {"boundary_original_classes",p.boundary_batch.original_classes},{"boundary_original_sites",p.boundary_batch.original_sites},
    {"boundary_active_classes",p.boundary_batch.active_classes},{"boundary_active_sites",p.boundary_batch.active_sites},
    {"boundary_inactive_classes",p.boundary_batch.inactive_classes},{"boundary_inactive_sites",p.boundary_batch.inactive_sites},
    {"boundary_inactive_total",p.boundary_batch.inactive_total},{"boundary_active_identity_total",p.boundary_batch.active_identity_total},
    {"boundary_admission_work",p.boundary_batch.admission_work},{"boundary_classification_work",p.boundary_batch.classification_work},
    {"boundary_profile_work",p.boundary_batch.profile_work},{"boundary_processed_classes",p.boundary_batch.processed_classes},
    {"boundary_full_fallback",p.boundary_batch.full_fallback},{"boundary_profile_ready",p.boundary_batch.profile_ready},
    {"boundary_profile_code",uint64_t(p.boundary_batch.profile_error.code)},
    {"planning_work",p.planning_work},{"planning_extraction_work",p.planning_extraction_work},{"planning_validation_ns",p.planning_validation_ns},{"planning_ns",p.planning_ns},
    {"local_emission_work",h.local_emission_work},{"local_emission_ns",h.local_emission_ns},{"local_emission_copy_bytes",h.local_emission_copy_bytes},
    {"local_family_peak_bytes",h.local_family_peak_bytes},{"local_family_copy_bytes",h.local_family_copy_bytes},
    {"composition_requested",c.requested},{"composition_matched",c.matched},{"composition_preflight_complete",c.preflight_complete},
    {"composition_completed",c.completed},{"composition_work",c.work},{"composition_preflight_work",c.preflight_work},{"composition_emission_work",c.emission_work},
    {"composition_copy_bytes",c.copy_bytes},{"composition_validation_ns",c.validation_ns},{"composition_finalization_ns",c.finalization_ns},{"composition_ns",c.total_ns},
    {"scaffold_nodes",c.scaffold_nodes},{"scaffold_edges",c.scaffold_edges},{"local_nodes",c.local_nodes},{"local_edges",c.local_edges},
    {"max_local_emission_work",policy.local_emission_work},{"max_composition_work",policy.composition.max_work},
    {"max_output_nodes",policy.composition.max_nodes},{"max_output_edges",policy.composition.max_edges},
    {"max_search_work",limits.enrichment.max_work},{"max_extraction_work",limits.extraction.max_work},{"max_matching_work",limits.matching_work},
    {"capture_max_candidates",policy.capture.max_candidates},{"capture_max_work",policy.capture.max_work},{"capture_max_regret",policy.capture.max_regret},
    {"response_requested",h.response_capture_requested},{"response_admitted",h.response_capture_admitted},{"response_refused",h.response_capture_refused},
    {"response_reserved_bytes",h.response_capture_reserved_bytes},{"response_code",uint64_t(h.response_capture_error.code)},
    {"response_offset",h.response_capture_error.offset},
    {"response_owner_limit",policy.response_capture.limits.owner_bytes},{"response_scratch_limit",policy.response_capture.limits.scratch_bytes},
    {"response_work_limit",policy.response_capture.limits.max_work},{"response_mask_limit",policy.response_capture.limits.max_masks},
    {"response_class_limit",policy.response_capture.limits.max_classes},
    {"response_file_requested",r.response_file.requested},{"response_file_opened",r.response_file.opened},
    {"response_file_sealed",r.response_file.sealed},{"response_file_published",r.response_file.published},
    {"response_file_complete",r.response_file.completed},{"response_file_refused",r.response_file.refused},
    {"response_file_code",uint64_t(r.response_file.problem.code)},{"response_file_offset",r.response_file.problem.offset},
    {"response_file_limit_bytes",r.response_file.limit_bytes},{"response_file_accepted_bytes",r.response_file.accepted_bytes},
    {"response_file_written_bytes",r.response_file.written_bytes},{"response_file_write_calls",r.response_file.write_calls},
    {"response_file_endpoints",r.response_file.endpoints},{"response_file_classes",r.response_file.classes},
    {"response_file_sites",r.response_file.sites},{"response_file_nodes",r.response_file.nodes},
    {"response_file_format_work",r.response_file.format_work},{"response_file_copy_bytes",r.response_file.copy_bytes},
    {"response_file_reserved_bytes",r.response_file.reserved_bytes},{"response_file_owner_peak_bytes",r.response_file.owner_peak_bytes},
    {"response_file_owner_current_bytes",r.response_file.owner_current_bytes},{"response_file_owners_retired",r.response_file.owners_retired},
    {"response_file_temporary_cleaned",r.response_file.temporary_cleaned},
    {"local_family_limit_bytes",policy.local_family_bytes},{"role_limit_bytes",limits.role_bytes},{"merge_limit_bytes",limits.merge_bytes},
    {"shared_limit_bytes",batch.shared_bytes},{"boundary_limit_bytes",batch.boundary_bytes},{"aggregate_limit_bytes",batch.aggregate_bytes},
    {"output_allowance",r.output_allowance},{"output_limit_bytes",r.output.limit_bytes},{"output_current_bytes",r.output.current_bytes},{"output_peak_bytes",r.output.peak_bytes},
    {"private_reserved_bytes",r.private_reserved_bytes},{"reserved_bytes",r.reserved_bytes},{"private_peak_bytes_upper",h.private_peak_bytes},
    {"private_copy_bytes",h.private_copy_bytes},{"copy_counter_saturated",h.copy_counter_saturated},
    {"deferred_code",uint64_t(p.deferred_error.code)},{"deferred_offset",p.deferred_error.offset},
    {"whole_score_available",0},{"whole_total_available",0},{"whole_verified",0},{"whole_publications",whole_publications},
    {"family_optimum_available",0},{"source_bound_available",0},{"original_source_membership_available",0},{"unrestricted_optimum_claim",0},
    {"native_ns",h.total_ns},{"operation_ns",r.total_ns}
  };
  if(!fields(row,values,sizeof(values)/sizeof(*values)))return false;
  if(r.root_count>native_context_portfolio_capacity)return false;
  for(size_t i=0;i<r.root_count;++i){const auto& g=p.regions[i];const auto& l=h.local[i];const auto& e=l.search;
    const auto& capture=l.capture;const auto& response=l.response_capture;const auto& part=c.parts[i];const auto& cause=p.region_errors[i];
    const bool valid=consistent&&!semantic_error(cause.code)&&!semantic_error(l.sink_error.code);
    ogi::io::stdio_row region{output};
    const char* outside_scope=!g.boundary.prepared?"unavailable":g.boundary.projected?"projected_fixed_total":"full_reference_outside_minimum";
    if(!region.begin("chart_enrich_region",name)||fprintf(output,
        " q_scope=historical_single_carrier_endpoint outside_constant_scope=%s",outside_scope)<0)return false;
    const field cells[]{
      {"ordinal",i},{"source_slot",r.source_slot},{"source_generation",r.source_generation},{"witness_slot",r.witness_slot},{"witness_generation",r.witness_generation},
      {"response_enabled",response.enabled},{"response_completed",response.completed},{"response_refused",response.refused},
      {"response_invalid",response.invalid},{"response_cancelled",response.cancelled},{"response_requested",response.requested},
      {"response_attempted",response.attempted},{"response_captured",response.captured},{"response_sink_calls",response.sink_calls},
      {"response_classes",response.classes},{"response_original_columns",response.original_columns},{"response_masks",response.masks},
      {"response_work",response.work},{"response_copy_bytes",response.copy_bytes},{"response_reserved_bytes",response.reserved_bytes},
      {"response_owner_peak_bytes",response.owner_peak_bytes},{"response_scratch_peak_bytes",response.scratch_peak_bytes},
      {"response_owner_current_bytes",response.owner_current_bytes},{"response_scratch_current_bytes",response.scratch_current_bytes},
      {"response_owners_retired",response.owners_retired},{"response_code",uint64_t(response.problem.code)},
      {"response_sink_code",uint64_t(response.sink_error.code)},
      {"source_root",r.roots[i]},{"witness_root",g.witness_carrier},{"part_leaves",g.part_leaves},
      {"attempted",g.attempted},{"completed",g.completed},{"cancelled",g.cancelled||l.cancelled},{"code",uint64_t(cause.code)},{"offset",cause.offset},
      {"deferred_code",uint64_t(g.deferred_error.code)},{"sink_code",uint64_t(l.sink_error.code)},
      {"clade_matched",g.clade_matched},{"witness_check_reused",g.witness_check_reused},{"boundary_preparation_reused",g.boundary_preparation_reused},
      {"local_union_complete",g.local_union_complete},{"local_family_contains_witness",g.local_family_contains_witness},
      {"family_observations_matched",part.matched},{"family_nodes",part.local_nodes},{"family_edges",part.local_edges},
      {"family_roots",part.local_roots},{"family_leaves",part.local_leaves},{"removed_nodes",part.removed_nodes},
      {"source_variants_available",g.source_variants_available},{"source_variants_retained",g.source_variants_retained},{"variants_truncated",g.variants_truncated},
      {"local_inputs",g.local_inputs},{"context_inputs",g.context_inputs},{"local_q_available",valid&&h.local_q_available[i]},{"local_q",h.local_q[i]},
      {"local_ready",l.local_ready},{"local_offered",l.offered},{"local_delivered",l.delivered},{"local_sink_called",l.sink_called},{"local_sink_succeeded",l.sink_succeeded},
      {"local_delivery_ns",l.delivery_ns},{"matching_work",g.matching_work},{"extraction_work",g.extraction_work},{"extraction_validation_ns",g.extraction_validation_ns},
      {"boundary_work",g.boundary.work},{"boundary_new_work",g.boundary_preparation_reused?0:g.boundary.work},{"outside_constant",g.boundary.outside_constant},
      {"boundary_projected",g.boundary.projected},{"boundary_response_available",g.boundary.prepared&&!g.boundary.projected},
      {"boundary_active_statistics_available",g.boundary.active_statistics_available},
      {"boundary_active_classes",g.boundary.active_classes},{"boundary_active_sites",g.boundary.active_sites},
      {"boundary_inactive_classes",g.boundary.inactive_classes},{"boundary_inactive_sites",g.boundary.inactive_sites},{"boundary_inactive_total",g.boundary.inactive_total},
      {"search_engine",uint64_t(e.engine)},{"search_stop",uint64_t(e.stop)},{"search_completed",e.completed},
      {"requested_starts",e.requested_starts},{"started",e.started},{"completed_starts",e.completed_starts},{"trials",e.trials},{"accepted_moves",e.accepted},
      {"search_work",e.work},{"search_prepare_ns",e.prepare_ns},{"search_ns",e.search_ns},
      {"retention_work",e.outcomes.work},{"retention_ns",e.outcomes.retention_ns},
      {"reused_whole_observations",e.reused_whole_observations},{"reused_outside",e.reused_outside},
      {"warm_candidates",g.warm_candidates},{"warm_scored",e.warm_scored},{"warm_duplicates",e.warm_duplicates},
      {"warm_regret_rejected",e.warm_regret_rejected},{"warm_admitted",e.warm_admitted},{"random_starts",e.random_starts},
      {"warm_sampling_failures",g.warm_sampling_failures},{"warm_sampling_code",uint64_t(g.warm_sampling_error.code)},
      {"warm_sampling_ns",g.warm_sampling_ns},{"warm_sampling_copy_bytes",g.warm_sampling_copy_bytes},
      {"capture_enabled",capture.enabled},{"capture_examined",capture.examined},{"capture_neutral",capture.neutral},
      {"capture_regret_rejected",capture.regret_rejected},{"capture_attempted",capture.attempted},{"capture_admitted",capture.admitted},
      {"capture_work",capture.work},{"capture_count_limited",capture.count_limited},{"capture_work_limited",capture.work_limited},
      {"capture_refused",capture.refused},{"capture_code",uint64_t(capture.problem.code)},
      {"whole_publications",uint64_t(e.published)+e.outcomes.published},{"whole_total_available",0},{"whole_verified",0},
      {"family_optimum_available",0},{"source_bound_available",0},{"native_ns",g.total_ns}
    };
    if(!fields(region,cells,sizeof(cells)/sizeof(*cells)))return false;
    if(e.warm_candidates>native_context_max_warm_candidates||g.source_variants_retained>native_context_chart_variant_capacity)return false;
    for(size_t j=0;j<e.warm_candidates;++j){const auto& w=e.warm[j];ogi::io::stdio_row warm{output};
      if(!warm.begin("chart_enrich_warm",name))return false;
      const field details[]{{"region",i},{"candidate",j},{"mapped",w.mapped},{"scored",w.scored},{"duplicate",w.duplicate},
        {"regret_rejected",w.regret_rejected},{"admitted",w.admitted},{"scoped_q",w.score},{"start",w.start}};
      if(!fields(warm,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<native_context_max_starts;++j){const auto& s=e.starts[j];if(!s.started&&!s.duplicate)continue;
      ogi::io::stdio_row start{output};if(!start.begin("chart_enrich_start",name)||fprintf(output," kind=%s",start_name(s.kind))<0)return false;
      const field details[]{{"region",i},{"ordinal",j},{"input",s.input},{"seed",s.seed},{"started",s.started},{"duplicate",s.duplicate},
        {"initial_q",s.initial_score},{"final_q",s.final_score},{"stop",uint64_t(s.stop)},{"completed",s.completed},
        {"complete_neighborhood",s.complete_neighborhood},{"sampled_no_gain",s.sampled_no_gain},{"trials",s.trials},{"accepted_moves",s.accepted}};
      if(!fields(start,details,sizeof(details)/sizeof(*details)))return false;
    }
    for(size_t j=0;j<g.source_variants_retained;++j){ogi::io::stdio_row variant{output};if(!variant.begin("chart_enrich_variant",name))return false;
      const field details[]{{"region",i},{"ordinal",j},{"source_root",g.source_variant_roots[j]}};
      if(!fields(variant,details,sizeof(details)/sizeof(*details)))return false;
    }
  }
  return accepted||fflush(output)==0;
}
} // namespace ogi_phylo::larch3
