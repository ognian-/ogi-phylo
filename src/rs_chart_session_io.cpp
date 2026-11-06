#include "rs_chart_session_internal.hpp"
#include "rs_chart_identity_internal.hpp"
#include "rs_fold_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/binary_cursor.hpp>
#include <ogi/fnv1a.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t magic[8]{'L','3','C','H','A','R','T',0},ending[8]{'L','3','C','H','E','N','D',0};
struct persistence_meter {
  const rs_chart_persistence_limits& limits;rs_chart_persistence_metrics& report;error& err;
  bool absorb(uint64_t amount,uint64_t& phase) noexcept {
    if(report.work>limits.work.max_work||amount>limits.work.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"RS chart persistence work limit reached");
    report.work+=amount;phase+=amount;return true;
  }
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(limits.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS chart persistence cancelled");
    }
    return absorb(amount,phase);
  }
};
struct codec {
  persistence_meter& meter;bool reading{},measuring{};ogi::io::binary_cursor transport;
  static bool write(void* context,ogi::span<const ogi::uint8_t> bytes) noexcept {
    return static_cast<native_detail::writer*>(context)->raw({bytes.data,size_t(bytes.count)});
  }
  explicit codec(persistence_meter& work) noexcept
    :meter{work},measuring{true},transport{ogi::io::binary_cursor_mode::measure,work.limits.max_bytes}{}
  codec(persistence_meter& work,native_detail::writer* output) noexcept
    :meter{work},transport{ogi::io::binary_cursor_mode::write,work.limits.max_bytes,{output,write}}{}
  codec(persistence_meter& work,byte_view input) noexcept
    :meter{work},reading{true},transport{{input.data,input.size,input.offset},work.limits.max_bytes}{}
  uint64_t at() const noexcept {return transport.position();}
  uint64_t remaining() const noexcept {return transport.remaining();}
  bool checked(ogi::io::binary_cursor_error result) noexcept {
    using problem=ogi::io::binary_cursor_error;
    if(result==problem::none)return true;
    if(result==problem::sink)return false; // Preserve the existing writer's precise error.
    if(result==problem::limit)return fail(meter.err,errc::resource_limit,at(),"RS chart archive byte limit reached");
    if(result==problem::truncated)return fail(meter.err,errc::malformed,at(),"RS chart section is truncated");
    return fail(meter.err,errc::invalid_graph,at(),"RS chart archive bytes are unavailable");
  }
  bool raw(byte_view& value) noexcept {
    if(!checked(transport.preflight(value.size)))return false;
    if(!measuring&&!meter.take(value.size,meter.report.io_work))return false;
    ogi::io::binary_slice bytes{value.data,value.size,value.offset};
    if(!checked(transport.raw(bytes)))return false;
    if(reading)value={bytes.data,bytes.size,bytes.offset};
    return true;
  }
  bool number(uint64_t& value,uint64_t& phase) noexcept {
    if(!meter.take(1,phase)||!checked(transport.preflight(8)))return false;
    if(!measuring&&!meter.take(8,meter.report.io_work))return false;
    return checked(transport.fixed64(value));
  }
  bool same(uint64_t expected,uint64_t& phase) noexcept {
    uint64_t value=expected;if(!number(value,phase))return false;
    return value==expected||fail(meter.err,errc::malformed,transport.offset()-8,"RS chart archive exact field differs");
  }
  bool bytes(byte_view expected,uint64_t& phase) noexcept {
    if(!meter.take(measuring?1:expected.size,phase))return false;
    byte_view value=expected;if(!raw(value))return false;
    return !reading||!expected.size||!memcmp(value.data,expected.data,expected.size)||
      fail(meter.err,errc::malformed,transport.offset()-expected.size,"RS chart archive identity bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,at(),"RS chart archive name record limit reached");
    return same(expected.size,meter.report.identity_work)&&bytes(expected,meter.report.identity_work);
  }
  bool skip(uint64_t count,byte_view& output) noexcept {
    ogi::io::binary_slice bytes{};
    if(!checked(transport.skip(count,bytes)))return false;
    output={bytes.data,bytes.size,bytes.offset};return true;
  }
  bool complete() noexcept {
    const auto result=transport.complete();
    return result==ogi::io::binary_cursor_error::none||
      (result==ogi::io::binary_cursor_error::trailing?
        fail(meter.err,errc::malformed,transport.offset(),"RS chart section has trailing bytes"):checked(result));
  }
};
template<class E> bool enumeration(codec& wire,E& value,uint64_t maximum) noexcept {
  uint64_t numeric=uint64_t(value);if(!wire.number(numeric,wire.meter.report.structure_work))return false;
  if(numeric>maximum)return fail(wire.meter.err,errc::malformed,wire.at(),"RS chart archive enum is invalid");
  if(wire.reading)value=E(numeric);
  return true;
}
template<class T,size_t N,size_t F> bool numeric_record(codec& wire,T& value,
    uint64_t T::*const (&members)[N],bool T::*const (&flags)[F]) noexcept {
  uint64_t bits{};
  if(!wire.reading)for(size_t i=0;i<F;++i)if(value.*flags[i])bits|=uint64_t{1}<<i;
  if(!wire.number(bits,wire.meter.report.structure_work))return false;
  if(bits>=(uint64_t{1}<<F))return fail(wire.meter.err,errc::malformed,wire.at(),"RS chart archive flags are invalid");
  if(!wire.same(N,wire.meter.report.structure_work))return false;
  if(wire.reading)for(size_t i=0;i<F;++i)value.*flags[i]=bits&(uint64_t{1}<<i);
  for(auto member:members)if(!wire.number(value.*member,wire.meter.report.structure_work))return false;
  return true;
}
struct mapping_charge {
  memory_budget* memory{};uint64_t bytes{};
  ~mapping_charge(){release();}
  void release() noexcept {if(memory){memory->uncharge(bytes);memory=nullptr;bytes=0;}}
};
struct archive_input {
  mapping_charge charge;ogi::io::owned_readonly_file file;
  bool open(const char* path,memory_budget& io,persistence_meter& meter) noexcept {
    if(!meter.take(1,meter.report.structure_work))return false;
    if(file.open_readonly(path,true))return fail(meter.err,errc::io,0,"cannot open RS chart archive");
    ogi::io::readonly_file_status status{};
    if(!meter.take(1,meter.report.structure_work))return false;
    if(file.inspect(status))return fail(meter.err,errc::io,0,"cannot inspect RS chart archive");
    if(!status.regular||status.negative_size)return fail(meter.err,errc::malformed,0,"RS chart restore needs a plain regular archive");
    meter.report.bytes=status.bytes;
    if(status.bytes>meter.limits.max_bytes||status.bytes>__SIZE_MAX__)
      return fail(meter.err,errc::resource_limit,status.bytes,"RS chart archive byte limit reached");
    if(status.bytes<160)return fail(meter.err,errc::malformed,0,"RS chart archive is truncated");
    if(!io.charge(status.bytes,meter.err))return false;
    charge.memory=&io;charge.bytes=status.bytes;
    if(!meter.take(1,meter.report.structure_work))return false;
    if(file.map_readonly(size_t(status.bytes)))return fail(meter.err,errc::io,0,"cannot map RS chart archive");
    meter.report.mapped_bytes=status.bytes;return true;
  }
  bool finish(error& err) noexcept {
    if(file.finish())return fail(err,errc::io,0,file.error_operation()==ogi::io::owned_readonly_file_operation::unmap?
      "cannot unmap RS chart archive":"cannot close RS chart archive");
    charge.release();return true;
  }
};
bool valid_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::malformed,0,"RS chart persistence needs a nonempty file path");
}
constexpr uint64_t rs_chart_optimize_metrics::* search_fields[]{
  &rs_chart_optimize_metrics::max_prefixes,
  &rs_chart_optimize_metrics::max_extra_witnesses,
  &rs_chart_optimize_metrics::work,
  &rs_chart_optimize_metrics::setup_work,
  &rs_chart_optimize_metrics::control_work,
  &rs_chart_optimize_metrics::restore_work,
  &rs_chart_optimize_metrics::bound_work,
  &rs_chart_optimize_metrics::witness_work,
  &rs_chart_optimize_metrics::prefix_transactions,
  &rs_chart_optimize_metrics::dp_attempts,
  &rs_chart_optimize_metrics::bounds_completed,
  &rs_chart_optimize_metrics::pruned_prefixes,
  &rs_chart_optimize_metrics::exact_leaves_completed,
  &rs_chart_optimize_metrics::identity_skipped,
  &rs_chart_optimize_metrics::max_prefix_depth,
  &rs_chart_optimize_metrics::bound_tiles,
  &rs_chart_optimize_metrics::bound_classes_completed,
  &rs_chart_optimize_metrics::bound_node_class_cells,
  &rs_chart_optimize_metrics::provisional_gains,
  &rs_chart_optimize_metrics::witness_attempts,
  &rs_chart_optimize_metrics::emission_attempts,
  &rs_chart_optimize_metrics::emissions_completed,
  &rs_chart_optimize_metrics::whole_score_attempts,
  &rs_chart_optimize_metrics::whole_scores_completed,
  &rs_chart_optimize_metrics::improvements,
  &rs_chart_optimize_metrics::seed_emission_attempts,
  &rs_chart_optimize_metrics::seed_emissions_completed,
  &rs_chart_optimize_metrics::seed_score_attempts,
  &rs_chart_optimize_metrics::seed_scores_completed,
  &rs_chart_optimize_metrics::verification_work,
  &rs_chart_optimize_metrics::lower_bound,
  &rs_chart_optimize_metrics::upper_bound,
  &rs_chart_optimize_metrics::selected_derivation,
  &rs_chart_optimize_metrics::materialized_nodes,
  &rs_chart_optimize_metrics::materialized_clade_members,
  &rs_chart_optimize_metrics::topology_copy_bytes,
  &rs_chart_optimize_metrics::source_copy_bytes,
  &rs_chart_optimize_metrics::extra_copy_bytes,
  &rs_chart_optimize_metrics::prefix_trace_rows,
  &rs_chart_optimize_metrics::trace_copy_bytes,
  &rs_chart_optimize_metrics::trace_capacity_bytes,
  &rs_chart_optimize_metrics::trace_charge_bytes
};
constexpr bool rs_chart_optimize_metrics::* search_flags[]{&rs_chart_optimize_metrics::selected_derivation_available,&rs_chart_optimize_metrics::lower_bound_available,&rs_chart_optimize_metrics::returned_identity,&rs_chart_optimize_metrics::witness_verified,&rs_chart_optimize_metrics::completed,&rs_chart_optimize_metrics::optimal,&rs_chart_optimize_metrics::improved,&rs_chart_optimize_metrics::cancelled};
constexpr uint64_t rs_chart_metrics::* chart_fields[]{
  &rs_chart_metrics::work,
  &rs_chart_metrics::selection_work,
  &rs_chart_metrics::selection_compatibility_work,
  &rs_chart_metrics::selection_copy_bytes,
  &rs_chart_metrics::min_leaves,
  &rs_chart_metrics::max_leaves,
  &rs_chart_metrics::candidates,
  &rs_chart_metrics::common_ports,
  &rs_chart_metrics::excluded_ports,
  &rs_chart_metrics::maximal_ports,
  &rs_chart_metrics::nested_ports,
  &rs_chart_metrics::max_depth,
  &rs_chart_metrics::covered_leaves,
  &rs_chart_metrics::outside_leaves,
  &rs_chart_metrics::carrier_nodes,
  &rs_chart_metrics::source_maps,
  &rs_chart_metrics::source_map_nodes,
  &rs_chart_metrics::source_map_matches,
  &rs_chart_metrics::hierarchy_work,
  &rs_chart_metrics::source_map_work,
  &rs_chart_metrics::context_nodes,
  &rs_chart_metrics::child_references,
  &rs_chart_metrics::source_copy_bytes,
  &rs_chart_metrics::trace_copy_bytes,
  &rs_chart_metrics::trace_capacity_bytes,
  &rs_chart_metrics::trace_charge_bytes,
  &rs_chart_metrics::unique_whole_count
};
constexpr bool rs_chart_metrics::* chart_flags[]{&rs_chart_metrics::selected_by_band,&rs_chart_metrics::selection_completed,&rs_chart_metrics::unique_whole_count_available,&rs_chart_metrics::cancelled};
constexpr uint64_t rs_scaffold_metrics::* scaffold_fields[]{
  &rs_scaffold_metrics::part_count,
  &rs_scaffold_metrics::parts_completed,
  &rs_scaffold_metrics::source_count,
  &rs_scaffold_metrics::sources_checked,
  &rs_scaffold_metrics::pinned_sources,
  &rs_scaffold_metrics::classes,
  &rs_scaffold_metrics::sites,
  &rs_scaffold_metrics::logical_leaves,
  &rs_scaffold_metrics::partitions,
  &rs_scaffold_metrics::slot_options,
  &rs_scaffold_metrics::derivations,
  &rs_scaffold_metrics::compiled_nodes,
  &rs_scaffold_metrics::compiled_partitions,
  &rs_scaffold_metrics::compiled_slots,
  &rs_scaffold_metrics::compiled_alternatives,
  &rs_scaffold_metrics::work,
  &rs_scaffold_metrics::binding_work,
  &rs_scaffold_metrics::compile_work,
  &rs_scaffold_metrics::seed_work,
  &rs_scaffold_metrics::envelope_work,
  &rs_scaffold_metrics::fixed_work,
  &rs_scaffold_metrics::selected_work,
  &rs_scaffold_metrics::control_work,
  &rs_scaffold_metrics::verification_work,
  &rs_scaffold_metrics::envelope_tiles,
  &rs_scaffold_metrics::envelope_classes_completed,
  &rs_scaffold_metrics::envelope_node_class_cells,
  &rs_scaffold_metrics::fixed_tiles,
  &rs_scaffold_metrics::fixed_classes_completed,
  &rs_scaffold_metrics::fixed_node_class_cells,
  &rs_scaffold_metrics::max_tile_classes,
  &rs_scaffold_metrics::lower_bound,
  &rs_scaffold_metrics::upper_bound,
  &rs_scaffold_metrics::fixed_total,
  &rs_scaffold_metrics::materialized_nodes,
  &rs_scaffold_metrics::materialized_clade_members,
  &rs_scaffold_metrics::topology_copy_bytes,
  &rs_scaffold_metrics::source_copy_bytes,
  &rs_scaffold_metrics::trace_copy_bytes,
  &rs_scaffold_metrics::trace_capacity_bytes,
  &rs_scaffold_metrics::trace_charge_bytes
};
constexpr bool rs_scaffold_metrics::* scaffold_flags[]{&rs_scaffold_metrics::domain_complete,&rs_scaffold_metrics::count_available,&rs_scaffold_metrics::lower_bound_available,&rs_scaffold_metrics::fixed_complete,&rs_scaffold_metrics::requested_identity,&rs_scaffold_metrics::requested_complete,&rs_scaffold_metrics::returned_identity,&rs_scaffold_metrics::witness_verified,&rs_scaffold_metrics::completed,&rs_scaffold_metrics::equal_bounds,&rs_scaffold_metrics::cancelled};
constexpr uint64_t rs_score_metrics::* score_fields[]{
  &rs_score_metrics::nodes,
  &rs_score_metrics::edges,
  &rs_score_metrics::physical_leaves,
  &rs_score_metrics::logical_leaves,
  &rs_score_metrics::payloads,
  &rs_score_metrics::sites,
  &rs_score_metrics::classes,
  &rs_score_metrics::observation_entries,
  &rs_score_metrics::work,
  &rs_score_metrics::score,
  &rs_score_metrics::ua_score,
  &rs_score_metrics::row_scan_work,
  &rs_score_metrics::pattern_work,
  &rs_score_metrics::pattern_entries,
  &rs_score_metrics::pattern_probes,
  &rs_score_metrics::pattern_comparisons,
  &rs_score_metrics::pattern_scratch_bytes,
  &rs_score_metrics::row_prepare_work,
  &rs_score_metrics::row_active_entries,
  &rs_score_metrics::row_state_updates,
  &rs_score_metrics::row_sort_comparisons,
  &rs_score_metrics::row_peak_active,
  &rs_score_metrics::row_state_bytes,
  &rs_score_metrics::row_active_bytes,
  &rs_score_metrics::row_snapshot_bytes
};
constexpr bool rs_score_metrics::* score_flags[]{&rs_score_metrics::prepared,&rs_score_metrics::completed};
bool metric_records(codec& wire,rs_chart_session_metrics& progress) noexcept {
  auto& r=progress.search;auto& phase=wire.meter.report.structure_work;
  if(!wire.same(7,phase))return false;
  if(!wire.same(1,phase)||!enumeration(wire,r.status,5)||!enumeration(wire,r.outcome,2)||!enumeration(wire,r.stop,7)||
     !numeric_record(wire,r,search_fields,search_flags))return false;
  if(!wire.same(2,phase)||
     !numeric_record(wire,r.initial,chart_fields,chart_flags))return false;
  if(!wire.same(3,phase)||!enumeration(wire,r.initial.bounds.status,5)||!enumeration(wire,r.initial.bounds.outcome,2)||
     !numeric_record(wire,r.initial.bounds,scaffold_fields,scaffold_flags))return false;
  if(!wire.same(4,phase)||!enumeration(wire,r.initial.bounds.seed_verification.status,5)||!enumeration(wire,r.initial.bounds.seed_verification.resolution,2)||
     !numeric_record(wire,r.initial.bounds.seed_verification,score_fields,score_flags))return false;
  if(!wire.same(5,phase)||!enumeration(wire,r.initial.bounds.selected_verification.status,5)||!enumeration(wire,r.initial.bounds.selected_verification.resolution,2)||
     !numeric_record(wire,r.initial.bounds.selected_verification,score_fields,score_flags))return false;
  if(!wire.same(6,phase)||!enumeration(wire,r.initial.bounds.verification.status,5)||!enumeration(wire,r.initial.bounds.verification.resolution,2)||
     !numeric_record(wire,r.initial.bounds.verification,score_fields,score_flags))return false;
  if(!wire.same(7,phase)||!enumeration(wire,r.verification.status,5)||!enumeration(wire,r.verification.resolution,2)||
     !numeric_record(wire,r.verification,score_fields,score_flags))return false;
  return wire.complete();
}

struct configuration {
  rs_chart_session_limits limits{};rs_chart_band band{};
  uint64_t domain{},query{},primary{},alternate{};
  rs_chart_session_detail::output_configuration output{};
};
bool config_payload(codec& wire,configuration& config) noexcept {
  auto& phase=wire.meter.report.structure_work;auto& f=config.limits.family;
  uint64_t* numbers[]{&f.kernel.work.max_work,&f.kernel.max_classes,&f.kernel.tile_classes,&f.max_sources,&f.max_options,&f.max_derivations,
    &config.limits.max_prefixes,&config.limits.max_extra_witnesses,&config.band.min_leaves,&config.band.max_leaves,
    &config.domain,&config.query,&config.primary,&config.alternate,&config.output.max_nodes,&config.output.max_edges};
  for(auto* value:numbers)if(!wire.number(*value,phase))return false;
  uint64_t storage=uint64_t(config.output.storage),collision=config.output.force_hash_collisions;
  if(!wire.number(storage,phase)||!wire.number(collision,phase))return false;
  if(storage>uint64_t(storage_backend::cdra)||collision>1||!f.kernel.tile_classes||!config.band.min_leaves||
     config.band.min_leaves>config.band.max_leaves)
    return fail(wire.meter.err,errc::malformed,wire.at(),"RS chart saved configuration is invalid");
  if(wire.reading){config.output.storage=storage_backend(storage);config.output.force_hash_collisions=collision;}
  return wire.complete();
}
bool controller_payload(codec& wire,rs_chart_session_metrics& progress) noexcept {
  if(!enumeration(wire,progress.phase,uint64_t(rs_chart_session_phase::finished)))return false;
  uint64_t* numbers[]{&progress.work,&progress.admission_work,&progress.advances,&progress.prefixes_completed,
    &progress.next_depth,&progress.next_ordinal,&progress.retained_budget};
  for(auto* value:numbers)if(!wire.number(*value,wire.meter.report.structure_work))return false;
  return wire.complete();
}
bool fixed_children(const rs_fold& source,uint64_t id,uint64_t (&children)[2],uint64_t& count,error& err) noexcept {
  const auto* node=source.node(id);
  if(!node)return fail(err,errc::invalid_graph,id,"RS chart snapshot form is unavailable");
  if(node->logical_leaf!=none){count=0;return true;}
  if(node->partition_count!=1)return fail(err,errc::unsupported,id,"RS chart snapshot needs fixed binary forms");
  const auto* partition=source.partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)return fail(err,errc::unsupported,id,"RS chart snapshot form is not binary");
  for(unsigned s=0;s<2;++s){
    const auto* slot=source.slot(partition->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(err,errc::unsupported,id,"RS chart snapshot has form choices");
    children[s]=source.alternative(slot->alternatives_begin);
    if(children[s]>=id)return fail(err,errc::invalid_graph,id,"RS chart snapshot child order is invalid");
  }
  count=2;return true;
}
// The schema body below is compiled once for old chart and new builder
// archives. Each local binding preserves its own exact phase/I/O semantics.
struct identity_meter {
  rs_chart_identity_detail::codec& binding;error& err;
  struct {uint64_t identity_work{};} report;
  bool take(uint64_t amount,uint64_t&) noexcept {return binding.take(binding.context,amount);}
};
struct identity_stream {
  rs_chart_identity_detail::codec& binding;identity_meter meter;
  explicit identity_stream(rs_chart_identity_detail::codec& b) noexcept:binding{b},meter{b,*b.problem,{}}{}
  bool number(uint64_t& value,uint64_t&) noexcept {return binding.number(binding.context,value);}
  bool same(uint64_t value,uint64_t&) noexcept {return binding.same(binding.context,value);}
  bool bytes(byte_view value,uint64_t&) noexcept {return binding.bytes(binding.context,value);}
  bool named(byte_view value) noexcept {return binding.named(binding.context,value);}
  bool complete() noexcept {return binding.complete(binding.context);}
};
bool same_tree(const rs_fold& a,const rs_fold& b,identity_meter& meter) noexcept {
  if(a.node_count()!=b.node_count()||a.root()!=b.root())return fail(meter.err,errc::malformed,0,"RS chart alias tree dimensions differ");
  for(uint64_t id=0;id<a.node_count();++id){
    if(!meter.take(1,meter.report.identity_work))return false;
    uint64_t ac[2]{},bc[2]{},an{},bn{};
    if(!fixed_children(a,id,ac,an,meter.err)||!fixed_children(b,id,bc,bn,meter.err))return false;
    if(a.node(id)->logical_leaf!=b.node(id)->logical_leaf||an!=bn)
      return fail(meter.err,errc::malformed,id,"RS chart alias tree form differs");
    for(uint64_t c=0;c<an;++c){if(!meter.take(1,meter.report.identity_work))return false;
      if(ac[c]!=bc[c])return fail(meter.err,errc::malformed,id,"RS chart alias source coordinates differ");}
  }
  return true;
}
bool observation_identity(identity_stream& wire,const rs_fold& source) noexcept {
  auto& phase=wire.meter.report.identity_work;const auto& observations=source.observations();
  if(!wire.same(observations.leaf_count(),phase)||!wire.same(observations.site_count(),phase)||
     !wire.same(observations.class_count(),phase)||!wire.named(observations.reference_identity()))return false;
  for(uint64_t i=0;i<observations.leaf_count();++i)if(!wire.named(source.name(i)))return false;
  for(uint64_t site=1;site<=observations.site_count();++site){
    if(!wire.meter.take(1,phase))return false;
    const auto* cls=observations.class_info(observations.site_class(site));
    if(!cls||cls->reference>3)return fail(wire.meter.err,errc::invalid_graph,site,"RS chart reference site is invalid");
    const uint8_t state=cls->reference;if(!wire.bytes({&state,1},phase))return false;
  }
  for(uint64_t site=1;site<=observations.site_count();++site){
    const auto cls=observations.site_class(site);
    if(cls>=observations.class_count())return fail(wire.meter.err,errc::invalid_graph,site,"RS chart site class is invalid");
    if(!wire.same(cls,phase))return false;
  }
  uint64_t sites{};
  for(uint64_t c=0;c<observations.class_count();++c){
    const auto* cls=observations.class_info(c);
    if(!cls||!cls->weight||cls->reference>3||!cls->representative_site||cls->representative_site>observations.site_count()||
       !checked_add(sites,cls->weight,sites))return fail(wire.meter.err,errc::invalid_graph,c,"RS chart class record is invalid");
    if(!wire.same(cls->representative_site,phase)||!wire.same(cls->weight,phase)||!wire.same(cls->reference,phase))return false;
    for(uint64_t leaf=0;leaf<observations.leaf_count();++leaf){
      uint8_t mask{};
      if(!wire.meter.take(1,phase)||!source.mask(leaf,cls->representative_site,mask,wire.meter.err))return false;
      if(!mask||mask>15)return fail(wire.meter.err,errc::invalid_graph,leaf,"RS chart class mask is invalid");
      if(!wire.bytes({&mask,1},phase))return false;
    }
  }
  return sites==observations.site_count()||fail(wire.meter.err,errc::invalid_graph,sites,"RS chart pattern weights do not conserve sites");
}
bool snapshot_identity(identity_stream& wire,const rs_fold* const* sources,size_t count,uint64_t* aliases) noexcept {
  auto& phase=wire.meter.report.identity_work;
  if(!wire.same(count,phase))return false;
  for(size_t i=0;i<count;++i){
    if(!wire.number(aliases[i],phase))return false;
    if(aliases[i]>i||aliases[size_t(aliases[i])]!=aliases[i])
      return fail(wire.meter.err,errc::malformed,i,"RS chart alias representative is not canonical");
  }
  if(!observation_identity(wire,*sources[0]))return false;
  for(size_t s=0;s<count;++s){
    const auto& source=*sources[s];
    if(!wire.same(source.node_count(),phase)||!wire.same(source.root(),phase))return false;
    for(uint64_t id=0;id<source.node_count();++id){
      uint64_t child[2]{},children{};
      if(!wire.meter.take(1,phase)||!fixed_children(source,id,child,children,wire.meter.err)||
         !wire.same(source.node(id)->logical_leaf,phase)||!wire.same(children,phase))return false;
      for(uint64_t c=0;c<children;++c)if(!wire.same(child[c],phase))return false;
    }
  }
  // Alias qualification never becomes authority before every source's exact
  // saved topology and observation compatibility have been checked.
  for(size_t i=0;i<count;++i)if(aliases[i]!=i&&!same_tree(*sources[i],*sources[size_t(aliases[i])],wire.meter))return false;
  return wire.complete();
}
bool snapshot_payload(codec& wire,const rs_fold* const* sources,size_t count,uint64_t* aliases) noexcept {
  rs_chart_identity_detail::codec binding{
    &wire,&wire.meter.err,
    [](void* context,uint64_t& value) noexcept {auto& c=*static_cast<codec*>(context);return c.number(value,c.meter.report.identity_work);},
    [](void* context,uint64_t value) noexcept {auto& c=*static_cast<codec*>(context);return c.same(value,c.meter.report.identity_work);},
    [](void* context,byte_view value) noexcept {auto& c=*static_cast<codec*>(context);return c.bytes(value,c.meter.report.identity_work);},
    [](void* context,byte_view value) noexcept {return static_cast<codec*>(context)->named(value);},
    [](void* context,uint64_t count) noexcept {auto& c=*static_cast<codec*>(context);return c.meter.take(count,c.meter.report.identity_work);},
    [](void* context) noexcept {return static_cast<codec*>(context)->complete();}
  };
  return rs_chart_identity_detail::snapshot(binding,sources,count,aliases);
}
bool domain_payload(codec& wire,const rs_chart_session_detail::core& core,const rs_chart_session_detail::core_view& view) noexcept {
  auto& phase=wire.meter.report.structure_work;const auto& domain=*view.domain;
  if(!wire.same(domain.ports.size(),phase)||!wire.same(domain.partitions.size(),phase)||
     !wire.same(domain.options.size(),phase)||!wire.same(view.hierarchy->size(),phase))return false;
  for(const auto& port:domain.ports){
    const uint64_t values[]{port.requested.cut,port.leaves,port.partition_begin,port.partition_count,port.derivations};
    for(auto value:values)if(!wire.same(value,phase))return false;
  }
  for(size_t p=0;p<domain.ports.size();++p){const auto& port=domain.ports[p];
    for(uint64_t q=0;q<port.partition_count;++q){const auto& part=domain.partitions[size_t(port.partition_begin+q)];
      const uint64_t values[]{part.begin[0],part.begin[1],part.count[0],part.count[1],uint64_t(p),q,
        part.metrics.slot_leaves[0],part.metrics.slot_leaves[1],part.metrics.slot_options[0],part.metrics.slot_options[1],
        part.metrics.derivation_offset,part.metrics.derivations};
      for(auto value:values)if(!wire.same(value,phase))return false;
    }
  }
  for(const auto& option:domain.options){const auto source=rs_chart_session_detail::option_source_ordinal(core,*option.source);
    if(source==none)return fail(wire.meter.err,errc::invalid_graph,0,"RS chart option source has no logical ordinal");
    if(!wire.same(source,phase)||!wire.same(option.node,phase))return false;}
  for(const auto& row:*view.hierarchy){const uint64_t values[]{row.ordinal,row.parent,row.depth,row.compiled_node};
    for(auto value:values)if(!wire.same(value,phase))return false;}
  return wire.complete();
}
bool dfs_payload(codec& wire,const rs_chart_session_detail::core_view& view,rs_chart_session_detail::frame* decoded,
    rs_scaffold_part* choices,uint64_t& depth) noexcept {
  const auto count=view.domain->ports.size();auto& phase=wire.meter.report.structure_work;
  if(!wire.same(count,phase)||!wire.number(depth,phase)||!wire.same(count,phase))return false;
  if(depth>=count)return fail(wire.meter.err,errc::malformed,depth,"RS chart saved DFS depth is invalid");
  for(size_t i=0;i<count;++i){
    auto frame=wire.reading?rs_chart_session_detail::frame{}:(*view.frames)[i];
    uint64_t available=frame.rank_available,identity=frame.identity;
    if(!wire.number(frame.next,phase)||!wire.number(frame.rank,phase)||!wire.number(available,phase)||!wire.number(identity,phase))return false;
    if(available>1||identity>1)return fail(wire.meter.err,errc::malformed,i,"RS chart frame flags are invalid");
    if(wire.reading){frame.rank_available=available;frame.identity=identity;decoded[i]=frame;}
  }
  for(size_t i=0;i<count;++i){auto choice=wire.reading?rs_scaffold_part{}:view.domain->ports[i].requested;
    choice.cut=view.domain->ports[i].requested.cut;
    if(!wire.number(choice.partition,phase)||!wire.number(choice.left,phase)||!wire.number(choice.right,phase))return false;
    if(wire.reading)choices[i]=choice;
  }
  return wire.complete();
}
bool incumbent_payload(codec& wire,const rs_chart_session_detail::core_view& view,uint64_t& role,rs_scaffold_part* decoded,
    uint64_t& total,uint64_t& ua) noexcept {
  auto& phase=wire.meter.report.structure_work;const auto count=view.domain->ports.size();
  if(!wire.number(role,phase)||!wire.same(count,phase))return false;
  if(role!=1&&role!=2)return fail(wire.meter.err,errc::malformed,role,"RS chart output role is invalid");
  for(size_t i=0;i<count;++i){auto choice=wire.reading?rs_scaffold_part{}:(*view.incumbent)[i];
    choice.cut=view.domain->ports[i].requested.cut;
    if(!wire.number(choice.partition,phase)||!wire.number(choice.left,phase)||!wire.number(choice.right,phase))return false;
    if(wire.reading)decoded[i]=choice;
  }
  return wire.number(total,phase)&&wire.number(ua,phase)&&wire.complete();
}
bool incumbent_metadata(const rs_chart_session_detail::core_view& view,const rs_scaffold_part* choices,
    uint64_t role,const rs_chart_optimize_metrics& saved,persistence_meter& meter) noexcept {
  const auto& domain=*view.domain;uint64_t rank{};bool available=true,identity=true;
  for(size_t i=0;i<domain.ports.size();++i){
    if(!meter.take(1,meter.report.structure_work))return false;
    const auto& port=domain.ports[i];const auto& choice=choices[i];uint64_t partition{};
    if(choice.partition>=port.partition_count||!checked_add(port.partition_begin,choice.partition,partition)||
       partition>=domain.partitions.size())
      return fail(meter.err,errc::malformed,i,"RS chart incumbent partition coordinate is invalid");
    const auto& part=domain.partitions[size_t(partition)];
    if(choice.left>=part.count[0]||choice.right>=part.count[1])
      return fail(meter.err,errc::malformed,i,"RS chart incumbent option coordinate is invalid");
    uint64_t local{};
    if(!checked_mul(choice.left,part.count[1],local)||!checked_add(local,choice.right,local)||
       !checked_add(local,part.metrics.derivation_offset,local)||local>=port.derivations)
      return fail(meter.err,errc::malformed,i,"RS chart incumbent local ordinal is invalid");
    if(available&&(!checked_mul(rank,port.derivations,rank)||!checked_add(rank,local,rank))){available=false;rank=0;}
    identity=identity&&!choice.partition&&!choice.left&&!choice.right;
  }
  if(!meter.take(1,meter.report.structure_work))return false;
  if(saved.selected_derivation_available!=available||saved.selected_derivation!=rank||
     saved.returned_identity!=identity||role!=1+(saved.improvements&1))
    return fail(meter.err,errc::malformed,0,"RS chart incumbent metadata differs from its current coordinates");
  return true;
}
bool boundary(const rs_chart_session_metrics& progress,const rs_chart_session_limits& limits,error& err) noexcept {
  const auto& r=progress.search;uint64_t work=r.initial.work,total{},copies{},initial_work{},port_count{};
  const uint64_t phases[]{r.setup_work,r.control_work,r.restore_work,r.bound_work,r.witness_work};
  for(auto value:phases)if(!checked_add(work,value,work))return fail(err,errc::malformed,0,"RS chart saved phase work overflows");
  if(!checked_add(work,progress.admission_work,total)||!checked_add(r.initial.source_copy_bytes,r.extra_copy_bytes,copies)||
     !checked_add(r.initial.selection_work,r.initial.bounds.work,initial_work)||
     !checked_add(r.initial.maximal_ports,r.initial.nested_ports,port_count)||initial_work!=r.initial.work||
     port_count!=r.initial.common_ports||r.initial.common_ports!=r.initial.bounds.part_count||
     work!=r.work||total!=progress.work||total>limits.family.kernel.work.max_work||
     progress.phase!=rs_chart_session_phase::paused||(progress.retained_budget!=1&&progress.retained_budget!=2)||
     r.status!=rs_status::incomplete||r.outcome!=rs_scaffold_outcome::retained_incomplete||r.stop!=rs_chart_optimize_stop::none||
     r.stop_error.code!=errc::none||r.stop_error.offset||r.completed||r.optimal||r.cancelled||!r.witness_verified||
     !r.verification.completed||r.verification.score!=r.upper_bound||r.verification.ua_score>r.upper_bound||
     !r.lower_bound_available||r.lower_bound>=r.upper_bound||!r.initial.bounds.completed||
     r.initial.cancelled||r.initial.bounds.cancelled||!r.initial.selected_by_band||!r.initial.selection_completed||
     r.initial.bounds.status!=rs_status::complete||r.initial.bounds.outcome!=rs_scaffold_outcome::complete||
     !r.initial.bounds.requested_identity||!r.initial.bounds.requested_complete||!r.initial.bounds.returned_identity||
     !r.initial.bounds.fixed_complete||r.initial.bounds.fixed_total!=r.initial.bounds.upper_bound||
     !r.initial.bounds.seed_verification.completed||r.initial.bounds.seed_verification.score!=r.initial.bounds.upper_bound||
     r.initial.bounds.verification.score!=r.initial.bounds.upper_bound||
     !r.initial.bounds.witness_verified||!r.initial.bounds.verification.completed||!r.initial.bounds.lower_bound_available||
     r.lower_bound!=r.initial.bounds.lower_bound||r.upper_bound>r.initial.bounds.upper_bound||
     r.max_prefixes!=limits.max_prefixes||r.max_extra_witnesses!=limits.max_extra_witnesses||
     r.prefix_transactions>=r.max_prefixes||progress.prefixes_completed!=r.prefix_transactions||
     r.dp_attempts!=r.prefix_transactions||r.bounds_completed!=r.prefix_transactions||
     progress.advances>progress.prefixes_completed||r.witness_attempts>r.max_extra_witnesses||
     r.provisional_gains!=r.improvements||r.witness_attempts!=r.improvements||r.emission_attempts!=r.improvements||
     r.emissions_completed!=r.improvements||r.whole_score_attempts!=r.improvements||r.whole_scores_completed!=r.improvements||
     r.returned_identity!=(r.improvements==0)||r.improved!=(r.improvements!=0)||
     r.seed_emission_attempts!=1||r.seed_emissions_completed!=1||r.seed_score_attempts!=1||r.seed_scores_completed!=1||
     r.exact_leaves_completed>r.bounds_completed||r.improvements>r.exact_leaves_completed||r.pruned_prefixes>r.bounds_completed||
     r.max_prefix_depth>r.initial.bounds.part_count||(!r.prefix_transactions&&r.max_prefix_depth)||r.source_copy_bytes!=copies||
     r.prefix_trace_rows||r.trace_copy_bytes||r.trace_capacity_bytes||r.trace_charge_bytes||
     r.initial.trace_copy_bytes||r.initial.trace_capacity_bytes||r.initial.trace_charge_bytes||
     r.initial.bounds.trace_copy_bytes||r.initial.bounds.trace_capacity_bytes||r.initial.bounds.trace_charge_bytes||
     (!r.selected_derivation_available&&r.selected_derivation))
    return fail(err,errc::malformed,0,"RS chart archive does not describe a safe paused boundary");
  return true;
}
template<class Function> bool section(codec& output,uint64_t tag,Function payload) noexcept {
  codec measure{output.meter};
  if(!payload(measure))return false;
  if(measure.at()>output.meter.limits.max_record_bytes)
    return fail(output.meter.err,errc::resource_limit,tag,"RS chart section record limit reached");
  auto length=measure.at();
  if(!output.same(tag,output.meter.report.structure_work)||!output.number(length,output.meter.report.structure_work))return false;
  const auto begin=output.at();
  return payload(output)&&(output.at()-begin==length||fail(output.meter.err,errc::invalid_graph,tag,"RS chart encoded section extent changed"));
}
bool decode_sections(archive_input& input,byte_view (&sections)[7],persistence_meter& meter) noexcept {
  const auto mapping=input.file.view();const byte_view file{mapping.data,mapping.count};
  const auto body=file.size-24;ogi::io::binary_frame frame{};
  if(!meter.take(24,meter.report.io_work))return false;
  if(ogi::io::inspect_binary_trailer({file.data,file.size,file.offset},{ending,8},frame)!=ogi::io::binary_cursor_error::none)
    return fail(meter.err,errc::malformed,body,"RS chart archive trailer differs");
  uint64_t hash=ogi::fnv1a_init();
  for(size_t at=0;at<body;){
    const auto count=body-at<size_t(4096)?body-at:size_t(4096);
    if(!meter.take(count,meter.report.io_work))return false;
    hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(file.data+at),count);
    at+=count;
  }
  if(hash!=frame.expected_hash)return fail(meter.err,errc::malformed,body,"RS chart archive integrity check failed");
  meter.report.integrity_checked=true;
  codec wire{meter,{frame.body.data,frame.body.size,frame.body.offset}};
  if(!wire.bytes({magic,8},meter.report.structure_work)||!wire.same(1,meter.report.structure_work)||
     !wire.same(7,meter.report.structure_work))return false;
  for(uint64_t tag=1;tag<=7;++tag){uint64_t length{};
    if(!wire.same(tag,meter.report.structure_work)||!wire.number(length,meter.report.structure_work))return false;
    if(length>meter.limits.max_record_bytes)return fail(meter.err,errc::resource_limit,wire.at(),"RS chart section record limit reached");
    if(length>wire.remaining())return fail(meter.err,errc::malformed,wire.at(),"RS chart section extent is invalid");
    if(!wire.skip(length,sections[tag-1]))return false;
  }
  return wire.complete();
}
struct report_scope {
  rs_chart_persistence_metrics& report;
  memory_budget* budgets[5]{};uint64_t copies[5]{};
  report_scope(rs_chart_persistence_metrics& r,memory_budget& io,memory_budget& domain,memory_budget& query,
      memory_budget& primary,memory_budget& alternate) noexcept:report{r},budgets{&io,&domain,&query,&primary,&alternate}{
    for(unsigned i=0;i<5;++i)copies[i]=budgets[i]->tracked_copy_bytes();
  }
  ~report_scope(){
    uint64_t total{};
    for(unsigned i=0;i<5;++i){
      bool repeated=false;for(unsigned earlier=0;earlier<i;++earlier)if(budgets[earlier]==budgets[i]){repeated=true;break;}
      if(repeated)continue;
      const auto actual=budgets[i]->tracked_copy_bytes()-copies[i];
      total=actual>__UINT64_MAX__-total?__UINT64_MAX__:total+actual;}
    report.copy_bytes=total;report.io_peak_bytes=budgets[0]->peak();report.domain_peak_bytes=budgets[1]->peak();report.query_peak_bytes=budgets[2]->peak();
  }
};
}

bool rs_chart_identity_detail::snapshot(rs_chart_identity_detail::codec binding,const rs_fold* const* sources,
    size_t count,uint64_t* aliases) noexcept {
  if(!binding.problem)return false;
  if(!binding.context||!binding.number||!binding.same||!binding.bytes||!binding.named||!binding.take||!binding.complete||
      !count||!sources||!aliases)return fail(*binding.problem,errc::invalid_graph,0,"invalid RS chart identity codec binding");
  identity_stream wire{binding};return snapshot_identity(wire,sources,count,aliases);
}

bool rs_chart_session::checkpoint(const char* path,memory_budget& io,rs_chart_persistence_limits limits,
    rs_chart_persistence_metrics& report,error& err) const noexcept {
  report={};report.attempted=true;
  if(!state_)return fail(err,errc::invalid_graph,0,"RS chart checkpoint needs an initialized session");
  const auto& s=*state_;
  if(s.progress.phase!=rs_chart_session_phase::paused||!s.engine||s.sources.empty()||!s.incumbent.usable())
    return fail(err,errc::invalid_graph,0,"RS chart checkpoint needs a paused verified session");
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,report,err};report_scope observed{report,io,s.domain,s.query,s.primary,s.alternate};
  report.session=s.progress;report.search_limits=s.limits;report.search_limits.family.kernel.cancellation={};report.band=s.band;
  report.saved_domain_limit_bytes=s.domain.limit();report.saved_query_limit_bytes=s.query.limit();
  report.primary_limit_bytes=s.primary.limit();report.alternate_limit_bytes=s.alternate.limit();
  if(!meter.take(64,report.structure_work)||!boundary(s.progress,s.limits,err))return false;
  rs_chart_session_detail::core_view view{};
  if(!rs_chart_session_detail::inspect(*s.engine,view,err))return false;
  uint64_t depth{},ordinal{};
  if(!rs_chart_session_detail::position(*s.engine,depth,ordinal,err)||depth!=s.progress.next_depth||ordinal!=s.progress.next_ordinal)
    return fail(err,errc::invalid_graph,depth,"RS chart checkpoint cursor differs from active core");
  buffer<uint64_t> aliases{io,true};
  if(!aliases.resize(s.aliases.size(),err)||!meter.take(s.aliases.size(),report.structure_work))return false;
  for(size_t i=0;i<aliases.size();++i)aliases[i]=s.aliases[i];
  io.note_copy(aliases.size()*sizeof(uint64_t));
  configuration config{s.limits,s.band,s.domain.limit(),s.query.limit(),s.primary.limit(),s.alternate.limit(),s.output};
  auto progress=s.progress;uint64_t active_depth=view.depth,role=progress.retained_budget;
  uint64_t total=progress.search.verification.score,ua=progress.search.verification.ua_score;
  native_save_metrics written{};
  const bool completed=[&]() noexcept {
    native_detail::owned_native_file file{io};
    struct publisher_observation {
      native_detail::owned_native_file& file;rs_chart_persistence_metrics& report;
      ~publisher_observation(){report.temporary_created=file.temporary_created();report.temporary_cleaned=file.temporary_cleaned();}
    } publication{file,report};
    native_detail::writer output{io,err,written};
    if(!meter.take(1,report.structure_work)||!output.prepare()||!file.create(path,err)||!output.attach(file.release_descriptor()))return false;
    codec wire{meter,&output};
    if(!wire.bytes({magic,8},report.structure_work)||!wire.same(1,report.structure_work)||!wire.same(7,report.structure_work)||
       !section(wire,1,[&](codec& c){return config_payload(c,config);})||
       !section(wire,2,[&](codec& c){return controller_payload(c,progress);})||
       !section(wire,3,[&](codec& c){return metric_records(c,progress);})||
       !section(wire,4,[&](codec& c){return snapshot_payload(c,s.sources.data(),s.sources.size(),aliases.data());})||
       !section(wire,5,[&](codec& c){return domain_payload(c,*s.engine,view);})||
       !section(wire,6,[&](codec& c){return dfs_payload(c,view,nullptr,nullptr,active_depth);})||
       !section(wire,7,[&](codec& c){return incumbent_payload(c,view,role,nullptr,total,ua);}))return false;
    ogi::io::binary_trailer trailer{};
    if(!meter.take(3,report.structure_work))return false;
    if(ogi::io::make_binary_trailer(wire.at(),wire.transport.hash(),{ending,8},trailer)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::invalid_graph,wire.at(),"RS chart archive trailer could not encode");
    byte_view tail{trailer.bytes,sizeof trailer.bytes};
    if(!wire.raw(tail)||!output.finish()||!meter.take(0,report.io_work)||!file.publish_no_replace(err))return false;
    report.completed=report.published=true;return true;
  }();
  report.bytes=written.encoded_bytes;return completed;
}
bool rs_chart_session::restore(const rs_fold& carrier,const rs_fold* const* donors,size_t count,const char* path,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,memory_budget& io,
    rs_chart_persistence_limits limits,rs_chart_persistence_metrics& report,error& err) noexcept {
  report={};report.attempted=true;
  if(state_)return fail(err,errc::invalid_graph,0,"RS chart restore needs an empty session");
  if(!primary.memory||primary.memory==&alternate||primary.memory==&domain||primary.memory==&query||
     &alternate==&domain||&alternate==&query||&domain==&query)
    return fail(err,errc::invalid_graph,0,"RS chart restore needs four private persistent budgets");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS chart restore keeps ordinary reference UA");
  if(count>64||(count&&!donors))return fail(err,count&&!donors?errc::invalid_graph:errc::resource_limit,count,"RS chart restore snapshot span is invalid");
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"RS chart restore requires ready fixed sources");
    const auto* backing=source.storage_->memory_;const auto* observation=source.storage_->observation_owner_->memory_;
    if(primary.memory==backing||&alternate==backing||&domain==backing||&query==backing||
       primary.memory==observation||&alternate==observation||&domain==observation||&query==observation)
      return fail(err,errc::invalid_graph,0,"RS chart restore budget aliases a source backing");
    return true;
  };
  if(!guard(carrier))return false;
  for(size_t i=0;i<count;++i)if(!donors[i]||!guard(*donors[i])){
    if(!donors[i])fail(err,errc::invalid_graph,i,"RS chart restore donor is null");
    return false;
  }
  if(!valid_path(path,err))return false;
  persistence_meter meter{limits,report,err};report_scope observed{report,io,domain,query,*primary.memory,alternate};
  buffer<const rs_fold*> original{io,true};buffer<uint64_t> aliases{io,true};
  if(!meter.take(count+1,report.structure_work)||!original.resize(count+1,err)||!aliases.resize(count+1,err))return false;
  for(size_t i=0;i<=count;++i)original[i]=i?donors[i-1]:&carrier;
  io.note_copy((count+1)*sizeof(rs_fold*));
  archive_input input{};byte_view sections[7]{};
  if(!input.open(path,io,meter)||!decode_sections(input,sections,meter))return false;
  configuration config{};rs_chart_session_metrics saved{};
  codec config_wire{meter,sections[0]};
  if(!config_payload(config_wire,config))return false;
  report.search_limits=config.limits;report.band=config.band;
  report.saved_domain_limit_bytes=config.domain;report.saved_query_limit_bytes=config.query;
  report.primary_limit_bytes=config.primary;report.alternate_limit_bytes=config.alternate;
  if(config.domain!=domain.limit()||config.query!=query.limit()||config.primary!=primary.memory->limit()||config.alternate!=alternate.limit())
    return fail(err,errc::resource_limit,0,"RS chart restored owner limits differ from saved limits");
  if(config.output.storage!=primary.storage||config.output.force_hash_collisions!=primary.force_hash_collisions||
     config.output.max_nodes!=primary.max_nodes||config.output.max_edges!=primary.max_edges)
    return fail(err,errc::invalid_graph,0,"RS chart restored output configuration differs from saved configuration");
  if(count>config.limits.family.max_sources)return fail(err,errc::resource_limit,count,"RS chart restored source count exceeds frozen limit");
  codec controller_wire{meter,sections[1]};
  codec metrics_wire{meter,sections[2]};
  if(!controller_payload(controller_wire,saved)||!metric_records(metrics_wire,saved)||
     !meter.take(64,report.structure_work)||!boundary(saved,config.limits,err))return false;
  if(saved.search.initial.min_leaves!=config.band.min_leaves||saved.search.initial.max_leaves!=config.band.max_leaves||
     saved.search.initial.bounds.source_count!=count||saved.search.initial.bounds.classes!=carrier.observations().class_count()||
     saved.search.initial.bounds.sites!=carrier.observations().site_count()||
     saved.search.initial.bounds.logical_leaves!=carrier.observations().leaf_count()||
     saved.search.initial.bounds.classes>config.limits.family.kernel.max_classes)
    return fail(err,errc::malformed,0,"RS chart saved domain dimensions or band disagree");
  codec snapshot_wire{meter,sections[3]};
  if(!snapshot_payload(snapshot_wire,original.data(),original.size(),aliases.data()))return false;
  for(size_t i=1;i<original.size();++i){
    rs_compat_metrics compatibility{};
    const bool compatible=carrier.compatible_with(*original[i],query,{limits.work.max_work-report.work},compatibility,err);
    if(!meter.absorb(compatibility.work,report.identity_work))return false;
    if(!compatible)return false;
    if(!compatibility.completed||!compatibility.compatible)
      return fail(err,errc::malformed,i,"RS chart restored donor observations or policy differ");
    if(!meter.take(0,report.identity_work))return false;
  }
  report.snapshot_matched=true;

  rs_chart_session staged;
  if(!meter.take(1,report.rebuild_work))return false;
  auto* allocation=domain.allocate(sizeof(state),err);if(!allocation)return false;
  staged.memory_=&domain;staged.state_=::new(allocation) state{*primary.memory,alternate,domain,query};auto& s=*staged.state_;
  s.output=config.output;s.limits=config.limits;s.limits.family.kernel.cancellation={};s.band=config.band;
  if(!meter.take(original.size(),report.rebuild_work)||!s.sources.reserve(original.size(),err)||
     !s.aliases.resize(original.size(),err)||!s.qualified.resize(original.size(),err))return false;
  for(size_t i=0;i<original.size();++i){
    if(!meter.take(3,report.rebuild_work))return false;
    auto* pin_memory=domain.allocate(sizeof(rs_fold),err);if(!pin_memory)return false;
    auto* pin=::new(pin_memory) rs_fold{};
    if(!s.sources.push(pin,err)){pin->~rs_fold();domain.deallocate(pin);return false;}
    if(!pin->share_from(*original[i],err))return false;
    s.aliases[i]=aliases[i];s.qualified[i]=s.sources[size_t(aliases[i])];
    domain.note_copy(2*sizeof(rs_fold*)+sizeof(uint64_t));
  }
  auto rebuild=config.limits;rebuild.family.kernel.work.max_work=limits.work.max_work-report.work;
  rebuild.family.kernel.cancellation=limits.cancellation;
  const bool built=rs_chart_session_detail::create(s.engine,s.qualified.data(),s.qualified.size(),s.aliases.data(),s.band,s.output,
    s.primary,s.alternate,s.domain,s.query,rebuild,s.progress.search,s.incumbent,s.progress.retained_budget,err);
  if(!meter.absorb(s.progress.search.work,report.rebuild_work))return false;
  if(!built||s.progress.search.completed||s.progress.search.stop!=rs_chart_optimize_stop::none){
    if(err.code==errc::none){
      if(s.progress.search.stop_error.code!=errc::none)err=s.progress.search.stop_error;
      else fail(err,errc::malformed,0,"RS chart saved open chart does not rebuild as an open verified chart");
    }
    return false;
  }
  rs_chart_session_detail::core_view view{};
  if(!meter.take(1,report.structure_work)||!rs_chart_session_detail::inspect(*s.engine,view,err))return false;
  const auto& rebuilt=s.progress.search.initial.bounds;
  if(saved.search.initial.bounds.part_count!=view.domain->ports.size()||
     saved.search.initial.bounds.compiled_nodes!=rebuilt.compiled_nodes||
     saved.search.initial.bounds.compiled_partitions!=rebuilt.compiled_partitions||
     saved.search.initial.bounds.compiled_slots!=rebuilt.compiled_slots||
     saved.search.initial.bounds.compiled_alternatives!=rebuilt.compiled_alternatives)
    return fail(err,errc::malformed,0,"RS chart saved compiled dimensions differ from rebuilt chart");
  codec domain_wire{meter,sections[4]};
  if(!domain_payload(domain_wire,*s.engine,view))return false;
  const auto ports=view.domain->ports.size();
  if(!ports||ports>__SIZE_MAX__/sizeof(rs_chart_session_detail::frame))
    return fail(err,errc::malformed,ports,"RS chart saved paused port extent is invalid");
  buffer<rs_chart_session_detail::frame> frames{io,true};buffer<rs_scaffold_part> selection{io,true},incumbent{io,true};
  if(!meter.take(ports,report.structure_work)||!frames.resize(ports,err)||!selection.resize(ports,err)||!incumbent.resize(ports,err))return false;
  uint64_t depth{},role{},total{},ua{};
  codec dfs_wire{meter,sections[5]};
  codec incumbent_wire{meter,sections[6]};
  if(!dfs_payload(dfs_wire,view,frames.data(),selection.data(),depth)||
     !incumbent_payload(incumbent_wire,view,role,incumbent.data(),total,ua))return false;
  if(role!=saved.retained_budget||total!=saved.search.upper_bound||total!=saved.search.verification.score||
     ua!=saved.search.verification.ua_score||ua>total||saved.next_depth!=depth+1||saved.next_ordinal!=frames[size_t(depth)].next)
    return fail(err,errc::malformed,depth,"RS chart saved incumbent/cursor fields disagree");
  if(!incumbent_metadata(view,incumbent.data(),role,saved.search,meter))return false;
  uint64_t controls{};
  if(!checked_mul(ports,2,controls)||!meter.take(controls,report.structure_work))return false;
  // Discard the preparation identity before rebuilding the saved incumbent.
  // Its owned observation pin remains in the exact source snapshot.
  auto* identity=s.incumbent.storage_;s.incumbent.storage_=nullptr;rs_fold::release_backing(identity);
  load_options output{};output.memory=role==1?&s.primary:&s.alternate;output.storage=s.output.storage;
  output.force_hash_collisions=s.output.force_hash_collisions;output.max_nodes=s.output.max_nodes;output.max_edges=s.output.max_edges;
  rs_fold reconstructed{};rs_score_metrics verification{};uint64_t verification_work{};
  const bool verified=rs_chart_session_detail::materialize(*s.engine,incumbent.data(),ports,reconstructed,output,
    {limits.work.max_work-report.work},verification_work,verification,err,limits.cancellation);
  if(!meter.absorb(verification_work,report.verification_work)||!verified)return false;
  if(!verification.completed||verification.score!=total||verification.ua_score!=ua)
    return fail(err,errc::malformed,total,"RS chart reconstructed incumbent fails fresh whole TOTAL/UA verification");
  s.incumbent.storage_=reconstructed.storage_;reconstructed.storage_=nullptr;
  auto frozen=config.limits;frozen.family.kernel.work.max_work-=saved.admission_work;frozen.family.kernel.cancellation={};
  if(!checked_mul(ports,16,controls)||!checked_add(controls,1,controls)||!meter.take(controls,report.structure_work))return false;
  // materialize changes temporary requested coordinates. Restore the saved
  // CURRENT path only after fresh incumbent verification, never vice versa.
  if(!rs_chart_session_detail::restore(*s.engine,frames.data(),ports,depth,selection.data(),incumbent.data(),saved.search,frozen,err))return false;
  s.progress=saved;
  if(!s.synchronize(err)||s.progress.phase!=rs_chart_session_phase::paused||s.progress.next_depth!=saved.next_depth||
     s.progress.next_ordinal!=saved.next_ordinal)return fail(err,errc::malformed,depth,"RS chart restored cursor is not a paused transaction boundary");
  if(!meter.take(1,report.structure_work)||!input.finish(err)||!meter.take(0,report.structure_work))return false;
  report.session=s.progress;report.completed=report.restored=true;
  state_=staged.state_;memory_=staged.memory_;staged.state_=nullptr;staged.memory_=nullptr;return true;
}
}
