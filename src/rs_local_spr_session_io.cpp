#include "rs_local_spr_search_internal.hpp"
#include "rs_chart_identity_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/bounded_readonly_mapping.hpp>
#include <ogi/io/binary_cursor.hpp>
#include <ogi/fnv1a.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t signature[8]{'L','3','L','S','P','R','C',0};
constexpr uint8_t ending[8]{'L','3','L','S','P','E','N',0};
using session_access=rs_local_spr_session_detail::access;
using key_record=rs_local_spr_session_detail::key_record;
bool same_profile(const rs_local_spr_pattern_metrics&,const rs_local_spr_pattern_metrics&) noexcept;
struct persistence_meter {
  const rs_spr_persistence_limits& limits;rs_local_spr_persistence_metrics& out;error& err;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    auto& report=out.storage;
    if(limits.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS local persistence cancelled");
    }
    if(report.work>limits.work.max_work||amount>limits.work.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"RS local persistence work limit reached");
    report.work+=amount;phase+=amount;return true;
  }
  rs_context_limits kernel() const noexcept {
    return {.work=limits.work,.max_classes=none,.tile_classes=64,.cancellation=limits.cancellation};
  }
};
struct wire {
  persistence_meter& meter;bool reading{};memory_budget* decoded{};ogi::io::binary_cursor cursor;
  static bool write(void* context,ogi::span<const ogi::uint8_t> bytes) noexcept {
    return static_cast<native_detail::writer*>(context)->raw({bytes.data,size_t(bytes.count)});
  }
  wire(persistence_meter& m,native_detail::writer& writer) noexcept
    :meter{m},cursor{ogi::io::binary_cursor_mode::write,m.limits.max_bytes,{&writer,write}}{}
  wire(persistence_meter& m,byte_view input,memory_budget& provider) noexcept
    :meter{m},reading{true},decoded{&provider},cursor{{input.data,input.size,input.offset},m.limits.max_bytes}{}
  uint64_t at() const noexcept {return cursor.position();}
  uint64_t remaining() const noexcept {return cursor.remaining();}
  bool checked(ogi::io::binary_cursor_error result) noexcept {
    using e=ogi::io::binary_cursor_error;
    if(result==e::none)return true;
    if(result==e::sink)return false;
    return fail(meter.err,result==e::limit?errc::resource_limit:errc::malformed,at(),
      result==e::truncated?"RS local archive is truncated":"RS local archive extent is invalid");
  }
  bool raw(byte_view& bytes) noexcept {
    if(!checked(cursor.preflight(bytes.size))||!meter.take(bytes.size,meter.out.storage.io_work))return false;
    ogi::io::binary_slice value{bytes.data,bytes.size,bytes.offset};
    if(!checked(cursor.raw(value)))return false;
    if(reading)bytes={value.data,value.size,value.offset};
    return true;
  }
  bool integer(uint64_t& value) noexcept {
    return meter.take(1,meter.out.storage.structure_work)&&checked(cursor.preflight(8))&&
      meter.take(8,meter.out.storage.io_work)&&checked(cursor.fixed64(value));
  }
  bool same(uint64_t expected) noexcept {
    auto value=expected;if(!integer(value))return false;
    return value==expected||fail(meter.err,errc::malformed,at()-8,"RS local archive exact field differs");
  }
  bool bytes(byte_view expected) noexcept {
    if(!meter.take(expected.size,meter.out.storage.identity_work))return false;
    auto value=expected;if(!raw(value))return false;
    return !reading||!expected.size||!memcmp(value.data,expected.data,expected.size)||
      fail(meter.err,errc::malformed,at()-expected.size,"RS local archive observation bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,at(),"RS local archive identity record limit reached");
    return same(expected.size)&&bytes(expected);
  }
  bool complete() noexcept {return checked(cursor.complete());}
};
template<class T,size_t N,size_t F> bool record(wire& w,T& value,
    uint64_t T::*const (&numbers)[N],bool T::*const (&flags)[F]) noexcept {
  static_assert(F<64);uint64_t bits{};
  if(!w.reading)for(size_t i=0;i<F;++i)if(value.*flags[i])bits|=uint64_t{1}<<i;
  if(!w.same(N)||!w.integer(bits))return false;
  if(bits>=(uint64_t{1}<<F))return fail(w.meter.err,errc::malformed,w.at(),"RS local archive flags are invalid");
  if(w.reading)for(size_t i=0;i<F;++i)value.*flags[i]=bits&(uint64_t{1}<<i);
  for(auto field:numbers)if(!w.integer(value.*field))return false;
  return true;
}
struct archive_input {
  persistence_meter& meter;ogi::io::bounded_readonly_mapping mapping{};
  explicit archive_input(persistence_meter& m) noexcept:meter{m}{}
  bool open(const char* path) noexcept {
    using namespace ogi::io;
    const readonly_mapping_request request{&meter,
      [](void* p,readonly_mapping_step) noexcept {auto& m=*static_cast<persistence_meter*>(p);return m.take(1,m.out.storage.io_work);},
      [](void*,size_t) noexcept {return true;},
      [](void* p,readonly_file_status value) noexcept {static_cast<persistence_meter*>(p)->out.storage.bytes=value.bytes;},
      readonly_mapping_observation::regular};
    // OS mappings have their separate max_bytes cap and reported extent.
    const auto result=mapping.open(path,{64,meter.limits.max_bytes},request,{nullptr,[](void*,size_t) noexcept {}});
    if(result==readonly_mapping_error::none){meter.out.storage.mapped_bytes=mapping.view().count;return true;}
    if(meter.err.code!=errc::none)return false;
    const auto code=result==readonly_mapping_error::byte_limit||result==readonly_mapping_error::address_space?errc::resource_limit:
      result==readonly_mapping_error::file?errc::io:errc::malformed;
    return fail(meter.err,code,0,"cannot admit RS local archive input");
  }
  bool finish() noexcept {
    if(mapping.finish()==ogi::io::readonly_mapping_error::none)return true;
    if(meter.err.code!=errc::none)return false;
    return fail(meter.err,errc::io,0,"cannot retire RS local archive input");
  }
};
bool valid_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::malformed,0,"RS local persistence needs a regular file path");
}
bool absorb_work(persistence_meter& m,uint64_t amount,uint64_t& phase) noexcept {
  auto& total=m.out.storage.work;
  if(total>m.limits.work.max_work||amount>m.limits.work.max_work-total)
    return fail(m.err,errc::overflow,total,"RS local archive reconstruction exceeded WORK");
  total+=amount;phase+=amount;return true;
}
template<class T> bool enumeration(wire& w,T& value,uint64_t maximum) noexcept {
  uint64_t raw=uint64_t(value);if(!w.integer(raw))return false;
  if(raw>maximum)return fail(w.meter.err,errc::malformed,w.at(),"RS local archive enum is invalid");
  if(w.reading)value=T(raw);
  return true;
}
bool score_record(wire& w,rs_score_metrics& value) noexcept {
  constexpr uint64_t rs_score_metrics::* numbers[]{
    &rs_score_metrics::nodes,&rs_score_metrics::edges,&rs_score_metrics::physical_leaves,&rs_score_metrics::logical_leaves,
    &rs_score_metrics::payloads,&rs_score_metrics::sites,&rs_score_metrics::classes,&rs_score_metrics::observation_entries,
    &rs_score_metrics::work,&rs_score_metrics::score,&rs_score_metrics::ua_score,&rs_score_metrics::row_scan_work,
    &rs_score_metrics::pattern_work,&rs_score_metrics::pattern_entries,&rs_score_metrics::pattern_probes,
    &rs_score_metrics::pattern_comparisons,&rs_score_metrics::pattern_scratch_bytes,&rs_score_metrics::row_prepare_work,
    &rs_score_metrics::row_active_entries,&rs_score_metrics::row_state_updates,&rs_score_metrics::row_sort_comparisons,
    &rs_score_metrics::row_peak_active,&rs_score_metrics::row_state_bytes,&rs_score_metrics::row_active_bytes,&rs_score_metrics::row_snapshot_bytes};
  constexpr bool rs_score_metrics::* flags[]{&rs_score_metrics::prepared,&rs_score_metrics::completed};
  return enumeration(w,value.status,uint64_t(rs_status::unsupported))&&
    enumeration(w,value.resolution,uint64_t(rs_resolution::fixed_binary))&&record(w,value,numbers,flags);
}
bool pattern_record(wire& w,rs_local_spr_pattern_metrics& value) noexcept {
  constexpr uint64_t rs_local_spr_pattern_metrics::* numbers[]{
    &rs_local_spr_pattern_metrics::classes,&rs_local_spr_pattern_metrics::active_classes,&rs_local_spr_pattern_metrics::invariant_classes,
    &rs_local_spr_pattern_metrics::constant_total,&rs_local_spr_pattern_metrics::classification_work,&rs_local_spr_pattern_metrics::mask_reads,
    &rs_local_spr_pattern_metrics::copy_bytes,&rs_local_spr_pattern_metrics::capacity_bytes,&rs_local_spr_pattern_metrics::numeric_tile_classes};
  constexpr bool rs_local_spr_pattern_metrics::* flags[]{&rs_local_spr_pattern_metrics::enabled,&rs_local_spr_pattern_metrics::prepared,
    &rs_local_spr_pattern_metrics::reused,&rs_local_spr_pattern_metrics::cancelled};
  return record(w,value,numbers,flags);
}
bool protection_record(wire& w,rs_local_spr_protection_metrics& value) noexcept {
  constexpr uint64_t rs_local_spr_protection_metrics::* numbers[]{
    &rs_local_spr_protection_metrics::requested,&rs_local_spr_protection_metrics::unique,&rs_local_spr_protection_metrics::relevant,
    &rs_local_spr_protection_metrics::trivial,&rs_local_spr_protection_metrics::initial_raw_moves,&rs_local_spr_protection_metrics::initial_eligible_moves,
    &rs_local_spr_protection_metrics::current_raw_moves,&rs_local_spr_protection_metrics::current_eligible_moves,&rs_local_spr_protection_metrics::rebuilds,
    &rs_local_spr_protection_metrics::pair_tests,&rs_local_spr_protection_metrics::excluded_pairs,&rs_local_spr_protection_metrics::work,
    &rs_local_spr_protection_metrics::binding_work,&rs_local_spr_protection_metrics::index_work,&rs_local_spr_protection_metrics::count_work,
    &rs_local_spr_protection_metrics::copy_bytes,&rs_local_spr_protection_metrics::capacity_bytes};
  constexpr bool rs_local_spr_protection_metrics::* flags[]{&rs_local_spr_protection_metrics::enabled,&rs_local_spr_protection_metrics::bound,
    &rs_local_spr_protection_metrics::counts_complete,&rs_local_spr_protection_metrics::raw_empty,&rs_local_spr_protection_metrics::no_eligible,
    &rs_local_spr_protection_metrics::cancelled};
  return record(w,value,numbers,flags);
}
bool execution_record(wire& w,rs_spr_execution_metrics& value) noexcept {
  constexpr uint64_t rs_spr_execution_metrics::* numbers[]{
    &rs_spr_execution_metrics::workers_requested,&rs_spr_execution_metrics::workers_used,&rs_spr_execution_metrics::lanes_peak,
    &rs_spr_execution_metrics::parallel_tiles,&rs_spr_execution_metrics::serial_tiles,&rs_spr_execution_metrics::serial_tail_tiles,
    &rs_spr_execution_metrics::submitted,&rs_spr_execution_metrics::succeeded,&rs_spr_execution_metrics::failed,&rs_spr_execution_metrics::peak_active_jobs,
    &rs_spr_execution_metrics::planning_work,&rs_spr_execution_metrics::kernel_work,&rs_spr_execution_metrics::reduction_work,
    &rs_spr_execution_metrics::scratch_peak_bytes,&rs_spr_execution_metrics::runtime_control_bytes,&rs_spr_execution_metrics::runtime_stack_bytes,
    &rs_spr_execution_metrics::joins,&rs_spr_execution_metrics::drains,&rs_spr_execution_metrics::total_ns};
  constexpr bool rs_spr_execution_metrics::* flags[]{&rs_spr_execution_metrics::attempted,&rs_spr_execution_metrics::prepared,
    &rs_spr_execution_metrics::completed,&rs_spr_execution_metrics::cancelled,&rs_spr_execution_metrics::serial_fallback,
    &rs_spr_execution_metrics::joined,&rs_spr_execution_metrics::drained};
  return record(w,value,numbers,flags);
}
bool start_record(wire& w,rs_local_spr_start_metrics& value) noexcept {
  constexpr uint64_t rs_local_spr_start_metrics::* numbers[]{
    &rs_local_spr_start_metrics::ordinal,&rs_local_spr_start_metrics::duplicate_of,&rs_local_spr_start_metrics::initial_rng_state,
    &rs_local_spr_start_metrics::attempted_rng_state,&rs_local_spr_start_metrics::next_rng_state,&rs_local_spr_start_metrics::rng_draws,
    &rs_local_spr_start_metrics::perturbations,&rs_local_spr_start_metrics::sweeps,&rs_local_spr_start_metrics::moves_scored,
    &rs_local_spr_start_metrics::strict_steps,&rs_local_spr_start_metrics::contextual_total,&rs_local_spr_start_metrics::score,
    &rs_local_spr_start_metrics::ua_score,&rs_local_spr_start_metrics::donor};
  constexpr bool rs_local_spr_start_metrics::* flags[]{&rs_local_spr_start_metrics::attempted,&rs_local_spr_start_metrics::start_duplicate,
    &rs_local_spr_start_metrics::endpoint_duplicate,&rs_local_spr_start_metrics::verified,&rs_local_spr_start_metrics::completed,
    &rs_local_spr_start_metrics::plateau,&rs_local_spr_start_metrics::no_eligible};
  return enumeration(w,value.stop,uint64_t(rs_local_spr_search_stop::invalid))&&record(w,value,numbers,flags);
}
constexpr uint64_t rs_local_spr_batch_metrics::* batch_fields[]{
  &rs_local_spr_batch_metrics::requested,&rs_local_spr_batch_metrics::max_cuts_used,
  &rs_local_spr_batch_metrics::batches_started,&rs_local_spr_batch_metrics::batches_completed,
  &rs_local_spr_batch_metrics::freezes,&rs_local_spr_batch_metrics::cut_replays,
  &rs_local_spr_batch_metrics::target_rows,&rs_local_spr_batch_metrics::copy_bytes,
  &rs_local_spr_batch_metrics::metadata_capacity_bytes,&rs_local_spr_batch_metrics::subtotal_capacity_bytes};
bool valid_batch_progress(uint32_t cut_batch,const rs_local_spr_batch_metrics& value,error& err,uint64_t at) noexcept {
  if(cut_batch==1) {
    for(auto field:batch_fields)if(value.*field)
      return fail(err,errc::malformed,at,"RS local legacy archive has batch diagnostics");
    return true;
  }
  return (cut_batch>=2&&cut_batch<=8&&(!value.requested||value.requested==cut_batch)&&
      value.max_cuts_used<=cut_batch&&value.batches_completed<=value.batches_started)||
    fail(err,errc::malformed,at,"RS local archive batch progress is invalid");
}
bool batch_record(wire& w,rs_local_spr_batch_metrics& value,uint64_t version) noexcept {
  // Legacy bytes carry no batch extension or reconstructible batch counters.
  if(version==1){if(w.reading)value={};return true;}
  if(!w.same(10))return false;
  for(auto field:batch_fields)if(!w.integer(value.*field))return false;
  return true;
}
bool search_record(wire& w,rs_local_spr_search_metrics& value,uint64_t version) noexcept {
  constexpr uint64_t rs_local_spr_search_metrics::* numbers[]{
    &rs_local_spr_search_metrics::initial_rng_state,&rs_local_spr_search_metrics::attempted_rng_state,&rs_local_spr_search_metrics::next_rng_state,
    &rs_local_spr_search_metrics::rng_draws,&rs_local_spr_search_metrics::starts_attempted,&rs_local_spr_search_metrics::starts_finished,
    &rs_local_spr_search_metrics::start_duplicates,&rs_local_spr_search_metrics::endpoint_duplicates,&rs_local_spr_search_metrics::sweeps_attempted,
    &rs_local_spr_search_metrics::sweeps_completed,&rs_local_spr_search_metrics::strict_steps,&rs_local_spr_search_metrics::plateaus,
    &rs_local_spr_search_metrics::moves_scored,&rs_local_spr_search_metrics::keys,&rs_local_spr_search_metrics::key_bytes,
    &rs_local_spr_search_metrics::key_peak_bytes,&rs_local_spr_search_metrics::visited_duplicates,&rs_local_spr_search_metrics::donors,
    &rs_local_spr_search_metrics::best_donor,&rs_local_spr_search_metrics::work,&rs_local_spr_search_metrics::seed_work,
    &rs_local_spr_search_metrics::start_work,&rs_local_spr_search_metrics::sweep_work,&rs_local_spr_search_metrics::key_work,
    &rs_local_spr_search_metrics::publication_work,&rs_local_spr_search_metrics::topology_rebuilds,&rs_local_spr_search_metrics::topology_work,
    &rs_local_spr_search_metrics::copy_bytes,&rs_local_spr_search_metrics::tiles,&rs_local_spr_search_metrics::frozen_cells,
    &rs_local_spr_search_metrics::patched_cells,&rs_local_spr_search_metrics::reused_rows,&rs_local_spr_search_metrics::endpoint_materializations,
    &rs_local_spr_search_metrics::endpoint_verifications,&rs_local_spr_search_metrics::score,&rs_local_spr_search_metrics::ua_score};
  constexpr bool rs_local_spr_search_metrics::* flags[]{&rs_local_spr_search_metrics::prepared,&rs_local_spr_search_metrics::retained,
    &rs_local_spr_search_metrics::retained_is_seed,&rs_local_spr_search_metrics::completed,&rs_local_spr_search_metrics::improved,
    &rs_local_spr_search_metrics::no_eligible,&rs_local_spr_search_metrics::cancelled};
  if(!enumeration(w,value.outcome,uint64_t(rs_local_spr_outcome::complete))||
     !enumeration(w,value.stop,uint64_t(rs_local_spr_search_stop::invalid))||!record(w,value,numbers,flags)||
     !pattern_record(w,value.patterns)||!score_record(w,value.seed_verification)||
     !protection_record(w,value.protection)||!execution_record(w,value.execution))return false;
  for(auto& row:value.start)if(!start_record(w,row))return false;
  return batch_record(w,value.batch,version);
}
bool context_record(wire& w,rs_context_metrics& value) noexcept {
  constexpr uint64_t rs_context_metrics::* numbers[]{&rs_context_metrics::cut,&rs_context_metrics::parent,&rs_context_metrics::part_leaves,
    &rs_context_metrics::carrier_forms,&rs_context_metrics::classes,&rs_context_metrics::classes_completed,&rs_context_metrics::sites,
    &rs_context_metrics::logical_leaves,&rs_context_metrics::work,&rs_context_metrics::tiles,&rs_context_metrics::max_tile_classes,
    &rs_context_metrics::node_class_cells,&rs_context_metrics::outside_steps,&rs_context_metrics::baseline_total,&rs_context_metrics::baseline_ua,
    &rs_context_metrics::identity_total};
  constexpr bool rs_context_metrics::* flags[]{&rs_context_metrics::prepared,&rs_context_metrics::cancelled,&rs_context_metrics::root_cut};
  return enumeration(w,value.status,uint64_t(rs_status::unsupported))&&record(w,value,numbers,flags);
}
bool preparation_record(wire& w,rs_local_spr_preparation_metrics& value) noexcept {
  constexpr uint64_t rs_local_spr_preparation_metrics::* numbers[]{&rs_local_spr_preparation_metrics::anchor_cut,&rs_local_spr_preparation_metrics::nodes,
    &rs_local_spr_preparation_metrics::leaves,&rs_local_spr_preparation_metrics::classes,&rs_local_spr_preparation_metrics::sites,
    &rs_local_spr_preparation_metrics::cuts,&rs_local_spr_preparation_metrics::moves,&rs_local_spr_preparation_metrics::work,
    &rs_local_spr_preparation_metrics::copy_bytes,&rs_local_spr_preparation_metrics::tile_classes,&rs_local_spr_preparation_metrics::scratch_bytes};
  constexpr bool rs_local_spr_preparation_metrics::* flags[]{&rs_local_spr_preparation_metrics::prepared,&rs_local_spr_preparation_metrics::cancelled};
  return enumeration(w,value.status,uint64_t(rs_status::unsupported))&&record(w,value,numbers,flags)&&
    pattern_record(w,value.patterns)&&protection_record(w,value.protection);
}
bool limits_record(wire& w,rs_local_spr_search_limits& value,uint64_t version) noexcept {
  auto& local=value.local;uint64_t workers=local.workers,factor=local.factor_invariant_patterns,
    batch=(w.reading&&version==1)?1:local.cut_batch;
  uint64_t* values[]{&local.kernel.work.max_work,&local.kernel.max_classes,&local.kernel.tile_classes,&local.max_nodes,&local.max_moves,
    &local.max_trials,&workers,&factor,&value.starts,&value.max_sweeps,&value.perturbations,&value.max_keys,&value.max_donors};
  if(!w.same(version==1?13:14))return false;
  for(auto* field:values)if(!w.integer(*field))return false;
  if(version==2&&!w.integer(batch))return false;
  if(!workers||workers>64||factor>1||!local.kernel.tile_classes||local.kernel.tile_classes>64||
     !local.kernel.max_classes||!value.starts||value.starts>16||!value.max_sweeps||value.max_sweeps>64||
     value.perturbations>64||value.max_donors>16||(version==1?batch!=1:batch<2||batch>8))
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive search limits are invalid");
  if(w.reading){local.workers=uint32_t(workers);local.factor_invariant_patterns=factor;
    local.cut_batch=uint32_t(batch);local.kernel.cancellation={};}
  return true;
}
bool session_record(wire& w,rs_local_spr_session_metrics& value,uint64_t version) noexcept {
  if(!enumeration(w,value.phase,uint64_t(rs_local_spr_session_phase::invalid))||
     !w.integer(value.setup_work)||!w.integer(value.clone_work)||!w.integer(value.copy_bytes)||!w.integer(value.advances)||
     !limits_record(w,value.limits,version)||!context_record(w,value.context)||!preparation_record(w,value.preparation)||
     !search_record(w,value.search,version))return false;
  return valid_batch_progress(value.limits.local.cut_batch,value.search.batch,w.meter.err,w.at());
}
struct archive_state {
  rs_local_spr_session_metrics progress{};
  rs_resolution policy{};rs_normalization normalization{};
  uint64_t providers[6]{},storage{},force_collisions{},max_nodes{},max_edges{};
  uint64_t cut{},next_start{},rng{},draws{},key_words{},engine_work_limit{},working_total{},working_ua{};
  bool capped{};
  rs_materialize_detail::tree whole,working;
  buffer<uint64_t> ids,cuts,members,active,words;
  buffer<rs_local_spr_invariant_pattern> invariants;
  buffer<key_record> records;
  explicit archive_state(memory_budget& io) noexcept:whole{io},working{io},ids{io,true},cuts{io,true},members{io,true},
    active{io,true},words{io,true},invariants{io,true},records{io,true}{}
};
bool numbers(wire& w,buffer<uint64_t>& values,uint64_t maximum) noexcept {
  uint64_t count=values.size(),bytes{};if(!w.integer(count))return false;
  if(count>maximum||count>__SIZE_MAX__||!checked_mul(count,8,bytes)||(w.reading&&bytes>w.remaining()))
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive integer span is invalid");
  if(w.reading&&!values.resize(size_t(count),w.meter.err))return false;
  for(auto& value:values){if(!w.integer(value))return false;if(w.reading)w.decoded->note_copy(sizeof(uint64_t));}
  return true;
}
bool tree_record(wire& w,rs_materialize_detail::tree& tree,uint64_t maximum) noexcept {
  uint64_t count=tree.nodes.size(),bytes{};if(!w.integer(count))return false;
  if(!count||count>maximum||count>__SIZE_MAX__||!checked_mul(count,24,bytes)||(w.reading&&bytes>w.remaining()))
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive topology span is invalid");
  if(w.reading&&!tree.nodes.resize(size_t(count),w.meter.err))return false;
  for(auto& node:tree.nodes){if(!w.integer(node.logical_leaf)||!w.integer(node.children_begin)||!w.integer(node.child_count))return false;
    if(w.reading)w.decoded->note_copy(3*sizeof(uint64_t));}
  if(!numbers(w,tree.children,count-1))return false;
  return tree.children.size()+1==count||fail(w.meter.err,errc::malformed,w.at(),"RS local archive topology edge count differs");
}
bool key_records(wire& w,buffer<key_record>& values,uint64_t maximum) noexcept {
  uint64_t count=values.size(),bytes{};if(!w.integer(count))return false;
  if(!count||count>maximum||count>__SIZE_MAX__||!checked_mul(count,48,bytes)||(w.reading&&bytes>w.remaining()))
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive key-record span is invalid");
  if(w.reading&&!values.resize(size_t(count),w.meter.err))return false;
  for(auto& value:values){uint64_t endpoint=value.endpoint;
    if(!w.integer(value.first)||!w.integer(value.first_start)||!w.integer(value.donor)||!w.integer(value.total)||
       !w.integer(value.ua)||!w.integer(endpoint))return false;
    if(endpoint>1)return fail(w.meter.err,errc::malformed,w.at(),"RS local archive endpoint flag is invalid");
    if(w.reading){value.endpoint=endpoint;w.decoded->note_copy(5*sizeof(uint64_t)+sizeof(bool));}
  }
  return true;
}
bool invariant_records(wire& w,buffer<rs_local_spr_invariant_pattern>& values,uint64_t maximum) noexcept {
  uint64_t count=values.size(),bytes{};if(!w.integer(count))return false;
  if(count>maximum||count>__SIZE_MAX__||!checked_mul(count,48,bytes)||(w.reading&&bytes>w.remaining()))
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive invariant span is invalid");
  if(w.reading&&!values.resize(size_t(count),w.meter.err))return false;
  for(auto& value:values){if(!w.integer(value.class_id))return false;
    for(auto& cost:value.attached)if(!w.integer(cost))return false;
    if(!w.integer(value.weighted_contribution))return false;
    if(w.reading)w.decoded->note_copy(6*sizeof(uint64_t));
  }
  return true;
}
bool observation_record(wire& w,const rs_fold& source) noexcept {
  rs_chart_identity_detail::codec binding{&w,&w.meter.err,
    [](void* p,uint64_t& value) noexcept {return static_cast<wire*>(p)->integer(value);},
    [](void* p,uint64_t value) noexcept {return static_cast<wire*>(p)->same(value);},
    [](void* p,byte_view value) noexcept {return static_cast<wire*>(p)->bytes(value);},
    [](void* p,byte_view value) noexcept {return static_cast<wire*>(p)->named(value);},
    [](void* p,uint64_t amount) noexcept {auto& value=*static_cast<wire*>(p);
      return value.meter.take(amount,value.meter.out.storage.identity_work);},
    [](void*) noexcept {return true;}};
  return rs_chart_identity_detail::observation_snapshot(binding,source,true);
}
bool archive_record(wire& w,archive_state& s,const rs_fold& basis) noexcept {
  uint64_t version=w.reading?0:(s.progress.limits.local.cut_batch==1?1:2);
  auto bytes=byte_view{signature,sizeof signature};if(!w.bytes(bytes)||!w.integer(version))return false;
  if(version!=1&&version!=2)
    return fail(w.meter.err,errc::malformed,w.at()-8,"RS local archive version is unsupported");
  if(!w.same(1))return false;
  // Restore is admitted against the caller's exact persistent provider and
  // output limits before archive-derived array counts can allocate storage.
  for(auto limit:s.providers)if(!w.same(limit))return false;
  if(!w.same(s.storage)||!w.same(s.force_collisions)||!w.same(s.max_nodes)||!w.same(s.max_edges)||
     !enumeration(w,s.policy,uint64_t(rs_resolution::fixed_binary))||
     !enumeration(w,s.normalization,uint64_t(rs_normalization::explicit_binary))||!session_record(w,s.progress,version)||
     !w.integer(s.cut)||!w.integer(s.next_start)||!w.integer(s.rng)||!w.integer(s.draws)||!w.integer(s.key_words)||
     !w.integer(s.engine_work_limit)||!w.integer(s.working_total)||!w.integer(s.working_ua))return false;
  uint64_t capped=s.capped;if(!w.integer(capped))return false;
  if(capped>1)return fail(w.meter.err,errc::malformed,w.at(),"RS local archive capped flag is invalid");
  if(w.reading)s.capped=capped;
  if(!w.same(2)||!observation_record(w,basis)||!w.same(3)||!tree_record(w,s.whole,s.max_nodes)||
     !numbers(w,s.ids,s.whole.nodes.size())||!numbers(w,s.cuts,s.whole.nodes.size()))return false;
  uint64_t member_limit{};
  if(!checked_add(basis.observations().leaf_count(),1,member_limit)||
     !checked_mul(member_limit,s.cuts.size(),member_limit))
    return fail(w.meter.err,errc::overflow,w.at(),"RS local archive protected member span overflows");
  const auto& profile=s.progress.preparation.patterns;
  uint64_t words{};if(!checked_mul(s.progress.limits.max_keys,s.key_words,words))
    return fail(w.meter.err,errc::overflow,w.at(),"RS local archive key span overflows");
  if(!numbers(w,s.members,member_limit)||!w.same(4)||!tree_record(w,s.working,s.progress.limits.local.max_nodes)||
     !w.same(5)||!numbers(w,s.active,basis.observations().class_count())||
     !invariant_records(w,s.invariants,basis.observations().class_count()))return false;
  if(s.active.size()!=profile.active_classes||s.invariants.size()!=profile.invariant_classes)
    return fail(w.meter.err,errc::malformed,w.at(),"RS local archive profile row counts differ");
  return w.same(6)&&key_records(w,s.records,s.progress.limits.max_keys)&&numbers(w,s.words,words);
}
template<class T> bool copy_buffer(buffer<T>& out,const buffer<T>& input,memory_budget& provider,persistence_meter& m) noexcept {
  if(!out.resize(input.size(),m.err))return false;
  for(size_t i=0;i<input.size();++i){if(!m.take(1,m.out.storage.structure_work))return false;
    out[i]=input[i];provider.note_copy(sizeof(T));}
  return true;
}
bool equal_numbers(const buffer<uint64_t>& a,const buffer<uint64_t>& b,persistence_meter& m) noexcept {
  if(a.size()!=b.size())return fail(m.err,errc::malformed,0,"RS local archive identity span differs");
  for(size_t i=0;i<a.size();++i){
    if(!m.take(1,m.out.storage.structure_work))return false;
    if(a[i]!=b[i])return fail(m.err,errc::malformed,i,"RS local archive exact identity differs");
  }
  return true;
}
bool validate_tree(const rs_materialize_detail::tree& tree,uint64_t leaves,const buffer<uint64_t>* ids,
    bool local,memory_budget& io,persistence_meter& m) noexcept {
  const auto n=tree.nodes.size();buffer<uint8_t> parents{io,true},seen{io,true},sources{io,true};
  if(!n||!leaves||leaves>__SIZE_MAX__||(ids&&ids->size()!=n))
    return fail(m.err,errc::malformed,0,"RS local archive topology dimensions differ");
  if(!parents.resize(n,m.err)||!seen.resize(size_t(leaves),m.err)||(ids&&!sources.resize(n,m.err)))return false;
  uint64_t terminals{};
  for(size_t i=0;i<n;++i){
    if(!m.take(1,m.out.storage.structure_work))return false;
    const auto& node=tree.nodes[i];
    if(node.children_begin>tree.children.size()||node.child_count>tree.children.size()-node.children_begin||
       (node.logical_leaf==none?node.child_count!=2:node.child_count!=0))
      return fail(m.err,errc::malformed,i,"RS local archive topology node is invalid");
    if(ids){const auto source=(*ids)[i];
      if(source>=n||sources[size_t(source)])return fail(m.err,errc::malformed,i,"RS local archive source IDs are not a permutation");
      sources[size_t(source)]=1;
    }
    if(node.logical_leaf!=none){
      if(node.logical_leaf>=leaves||seen[size_t(node.logical_leaf)]||(ids&&(*ids)[i]!=node.logical_leaf))
        return fail(m.err,errc::malformed,i,"RS local archive logical terminal is invalid");
      seen[size_t(node.logical_leaf)]=1;++terminals;
    }
    for(uint64_t c=0;c<node.child_count;++c){
      if(!m.take(1,m.out.storage.structure_work))return false;
      const auto child=tree.children[size_t(node.children_begin+c)];
      if(child<=i||child>=n||parents[size_t(child)]||(ids&&(*ids)[size_t(child)]>=(*ids)[i]))
        return fail(m.err,errc::malformed,i,"RS local archive topology edge is invalid");
      parents[size_t(child)]=1;
    }
  }
  if((!local&&terminals!=leaves)||tree.children.size()+1!=n)
    return fail(m.err,errc::malformed,0,"RS local archive topology coverage differs");
  for(size_t i=1;i<n;++i){if(!m.take(1,m.out.storage.structure_work))return false;
    if(!parents[i])return fail(m.err,errc::malformed,i,"RS local archive topology has an orphan");}
  return true;
}
bool key_from_tree(const rs_materialize_detail::tree& tree,buffer<uint64_t>& key,memory_budget& io,persistence_meter& m) noexcept {
  buffer<uint64_t> stack{io,true};key.clear();if(!stack.push(0,m.err))return false;
  uint64_t seen{};
  while(!stack.empty()){
    if(!m.take(1,m.out.storage.structure_work))return false;
    const auto id=stack[stack.size()-1];stack.pop();
    if(id>=tree.nodes.size()||seen++>=tree.nodes.size())return fail(m.err,errc::malformed,id,"RS local archive key traversal is invalid");
    const auto& node=tree.nodes[size_t(id)];
    if(!key.push(uint64_t(node.logical_leaf==none),m.err)||!key.push(node.logical_leaf==none?0:node.logical_leaf,m.err))return false;
    for(uint64_t child=node.child_count;child-- >0;)if(!stack.push(tree.children[size_t(node.children_begin+child)],m.err))return false;
  }
  return seen==tree.nodes.size()||fail(m.err,errc::malformed,seen,"RS local archive key omits topology nodes");
}
bool tree_from_key(ogi::span<const uint64_t> key,rs_materialize_detail::tree& tree,
    memory_budget& io,persistence_meter& m) noexcept {
  if(!key.count||(key.count&1))return fail(m.err,errc::malformed,0,"RS local archive key width is invalid");
  struct pending {uint64_t node{},next{};};buffer<pending> stack{io,true};
  const auto n=size_t(key.count/2);tree.nodes.clear();tree.children.clear();
  if(!tree.nodes.resize(n,m.err)||!tree.children.reserve(n-1,m.err))return false;
  for(size_t i=0;i<n;++i){
    if(!m.take(1,m.out.storage.structure_work))return false;
    while(!stack.empty()&&stack[stack.size()-1].next==2)stack.pop();
    if(i){if(stack.empty())return fail(m.err,errc::malformed,i,"RS local archive key closes before its end");
      auto& parent=stack[stack.size()-1];tree.children[size_t(tree.nodes[size_t(parent.node)].children_begin+parent.next++)]=i;}
    const auto flag=key[2*i],leaf=key[2*i+1];auto& node=tree.nodes[i];node={};
    if(flag>1||(flag&&leaf))return fail(m.err,errc::malformed,i,"RS local archive key token is invalid");
    node.logical_leaf=flag?none:leaf;node.children_begin=tree.children.size();node.child_count=flag?2:0;
    if(flag&&(!tree.children.push(0,m.err)||!tree.children.push(0,m.err)||!stack.push({i,0},m.err)))return false;
  }
  while(!stack.empty()&&stack[stack.size()-1].next==2)stack.pop();
  return (stack.empty()&&tree.children.size()+1==n)||fail(m.err,errc::malformed,n,"RS local archive key is incomplete");
}
bool private_providers(rs_local_spr_session_budgets b,const load_options& output,memory_budget& io,error& err) noexcept {
  memory_budget* roles[]{b.observations,b.context,b.owner,b.scratch,b.control,output.memory};
  for(size_t i=0;i<6;++i){
    if(!roles[i]||roles[i]==&io)return fail(err,errc::invalid_graph,i,"RS local archive needs private persistent and IO providers");
    for(size_t j=0;j<i;++j)if(roles[i]==roles[j])return fail(err,errc::invalid_graph,i,"RS local archive persistent providers must be distinct");
  }
  if(output.root_boundary.storage||output.root_boundary.genome.id||output.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"RS local archive retains the original reference UA");
  return true;
}
void configuration(archive_state& saved,rs_local_spr_session_budgets b,const load_options& output,const rs_fold& source) noexcept {
  memory_budget* roles[]{b.observations,b.context,b.owner,b.scratch,b.control,output.memory};
  for(size_t i=0;i<6;++i)saved.providers[i]=roles[i]->limit();
  saved.storage=uint64_t(output.storage);saved.force_collisions=output.force_hash_collisions;
  saved.max_nodes=output.max_nodes;saved.max_edges=output.max_edges;saved.policy=session_access::source_policy(source);
}
bool same_profile(const rs_local_spr_pattern_metrics& a,const rs_local_spr_pattern_metrics& b) noexcept {
  return a.classes==b.classes&&a.active_classes==b.active_classes&&a.invariant_classes==b.invariant_classes&&
    a.constant_total==b.constant_total&&a.numeric_tile_classes==b.numeric_tile_classes&&a.enabled==b.enabled&&a.prepared==b.prepared;
}
bool profile_rows(const rs_local_spr& prepared,archive_state& saved,memory_budget& io,persistence_meter& m,bool capture) noexcept {
  rs_local_spr_preparation_metrics actual{};
  if(!prepared.inspect(actual,m.err))return false;
  const auto& metrics=actual.patterns;
  if(capture){
    if(metrics.active_classes>__SIZE_MAX__||metrics.invariant_classes>__SIZE_MAX__||
       !saved.active.resize(size_t(metrics.active_classes),m.err)||!saved.invariants.resize(size_t(metrics.invariant_classes),m.err))return false;
  }else if(!same_profile(metrics,saved.progress.preparation.patterns)||metrics.active_classes!=saved.active.size()||
      metrics.invariant_classes!=saved.invariants.size())return fail(m.err,errc::malformed,0,"RS local archive rebuilt profile differs");
  for(size_t i=0;i<saved.active.size();++i){uint64_t actual_id{};
    if(!m.take(1,m.out.storage.structure_work)||!prepared.active_class_at(i,actual_id,m.err))return false;
    if(capture){saved.active[i]=actual_id;io.note_copy(sizeof(uint64_t));}
    else if(saved.active[i]!=actual_id)return fail(m.err,errc::malformed,i,"RS local archive active class ID differs");
  }
  for(size_t i=0;i<saved.invariants.size();++i){rs_local_spr_invariant_pattern actual_row{};
    if(!m.take(6,m.out.storage.structure_work)||!prepared.invariant_pattern_at(i,actual_row,m.err))return false;
    if(capture){saved.invariants[i]=actual_row;io.note_copy(sizeof(actual_row));continue;}
    const auto& row=saved.invariants[i];
    if(row.class_id!=actual_row.class_id||row.weighted_contribution!=actual_row.weighted_contribution)
      return fail(m.err,errc::malformed,i,"RS local archive invariant identity differs");
    for(unsigned a=0;a<4;++a)if(row.attached[a]!=actual_row.attached[a])
      return fail(m.err,errc::malformed,i,"RS local archive invariant state response differs");
  }
  return true;
}
bool local_members(const archive_state& saved,buffer<uint8_t>& members,memory_budget& io,persistence_meter& m) noexcept {
  const auto leaves=saved.progress.context.logical_leaves;
  if(leaves>__SIZE_MAX__||!members.resize(size_t(leaves),m.err))return false;
  uint64_t root=none;for(size_t i=0;i<saved.ids.size();++i){if(!m.take(1,m.out.storage.structure_work))return false;
    if(saved.ids[i]==saved.cut)root=i;}
  if(root==none)return fail(m.err,errc::malformed,saved.cut,"RS local archive cut is outside its whole tree");
  buffer<uint64_t> stack{io,true};if(!stack.push(root,m.err))return false;uint64_t count{};
  while(!stack.empty()){
    if(!m.take(1,m.out.storage.structure_work))return false;
    const auto id=stack[stack.size()-1];stack.pop();const auto& node=saved.whole.nodes[size_t(id)];
    if(node.logical_leaf!=none){members[size_t(node.logical_leaf)]=1;++count;}
    else for(uint64_t i=0;i<node.child_count;++i)if(!stack.push(saved.whole.children[size_t(node.children_begin+i)],m.err))return false;
  }
  return count==saved.progress.preparation.leaves||fail(m.err,errc::malformed,count,"RS local archive cut members differ");
}
bool check_local_tree(const rs_materialize_detail::tree& tree,const archive_state& saved,
    const buffer<uint8_t>& members,memory_budget& io,persistence_meter& m) noexcept {
  if(tree.nodes.size()!=saved.progress.preparation.nodes)
    return fail(m.err,errc::malformed,0,"RS local archive local topology dimensions differ");
  if(!validate_tree(tree,members.size(),nullptr,true,io,m))return false;
  uint64_t count{};
  for(const auto& node:tree.nodes){if(!m.take(1,m.out.storage.structure_work))return false;
    if(node.logical_leaf!=none){if(!members[size_t(node.logical_leaf)])
        return fail(m.err,errc::malformed,node.logical_leaf,"RS local archive key changes the local member set");
      ++count;}}
  return count==saved.progress.preparation.leaves||fail(m.err,errc::malformed,count,"RS local archive key omits local members");
}
bool empty_start(const rs_local_spr_start_metrics& row) noexcept {
  return !row.ordinal&&row.duplicate_of==none&&!row.initial_rng_state&&!row.attempted_rng_state&&!row.next_rng_state&&!row.rng_draws&&
    !row.perturbations&&!row.sweeps&&!row.moves_scored&&!row.strict_steps&&!row.contextual_total&&!row.score&&!row.ua_score&&
    row.donor==none&&row.stop==rs_local_spr_search_stop::none&&!row.attempted&&!row.start_duplicate&&!row.endpoint_duplicate&&
    !row.verified&&!row.completed&&!row.plateau&&!row.no_eligible;
}
bool add_sum(uint64_t& value,uint64_t amount,persistence_meter& m) noexcept {
  uint64_t next{};if(!checked_add(value,amount,next))return fail(m.err,errc::malformed,0,"RS local archive progress sum overflows");
  value=next;return true;
}
bool validate_boundary(const archive_state& saved,const rs_fold& basis,memory_budget& io,persistence_meter& m) noexcept {
  const auto& p=saved.progress;const auto& r=p.search;const auto& l=p.limits;const auto& preparation=p.preparation;
  const auto& pattern=preparation.patterns;uint64_t classes{},words{},phases{},total{};
  if(!valid_batch_progress(l.local.cut_batch,r.batch,m.err,0))return false;
  if((p.phase!=rs_local_spr_session_phase::paused&&p.phase!=rs_local_spr_session_phase::complete)||!saved.next_start||
     !p.advances||saved.next_start>l.starts||r.starts_attempted!=saved.next_start||r.starts_finished!=saved.next_start||
     r.cancelled||!r.prepared||!r.retained||r.stop_error.code!=errc::none||!r.seed_verification.completed||
     !r.seed_verification.prepared||r.seed_verification.status!=rs_status::complete||
     p.setup_work>l.local.kernel.work.max_work||saved.engine_work_limit!=l.local.kernel.work.max_work-p.setup_work||
     r.work>saved.engine_work_limit||!checked_add(p.setup_work,r.work,total)||total>l.local.kernel.work.max_work||
     saved.rng!=r.next_rng_state||saved.rng!=r.attempted_rng_state||saved.draws!=r.rng_draws||
     r.rng_draws*uint64_t{0x9e3779b97f4a7c15ULL}+r.initial_rng_state!=r.next_rng_state||
     !checked_mul(preparation.nodes,2,words)||words!=saved.key_words||!saved.key_words||
     r.keys!=saved.records.size()||!r.keys||r.keys>l.max_keys||!checked_mul(r.keys,saved.key_words,words)||words!=saved.words.size()||
     r.donors>l.max_donors||r.donors>16||r.endpoint_materializations!=r.donors||r.endpoint_verifications!=r.donors||
     (r.best_donor!=none&&r.best_donor>=r.donors)||r.moves_scored>l.local.max_trials||r.sweeps_attempted!=r.sweeps_completed||
     r.key_bytes>r.key_peak_bytes||r.topology_work>r.start_work||!r.seed_verification.classes||
     r.seed_verification.classes!=basis.observations().class_count()||r.seed_verification.sites!=basis.observations().site_count()||
     r.seed_verification.logical_leaves!=basis.observations().leaf_count()||
     !preparation.prepared||preparation.cancelled||preparation.status!=rs_status::ready||
     !p.context.prepared||p.context.cancelled||p.context.status!=rs_status::ready||p.context.cut!=saved.cut||preparation.anchor_cut!=saved.cut||
     p.context.classes!=basis.observations().class_count()||p.context.classes_completed!=p.context.classes||
     p.context.sites!=basis.observations().site_count()||p.context.logical_leaves!=basis.observations().leaf_count()||
     p.context.identity_total!=r.seed_verification.score||p.context.baseline_ua!=r.seed_verification.ua_score||
     preparation.classes!=p.context.classes||preparation.sites!=p.context.sites||preparation.leaves!=p.context.part_leaves||
     preparation.nodes>l.local.max_nodes||preparation.moves>l.local.max_moves||
     preparation.tile_classes!=(preparation.classes<l.local.kernel.tile_classes?preparation.classes:l.local.kernel.tile_classes)||
     !pattern.prepared||pattern.cancelled||pattern.classes!=p.context.classes||
     !checked_add(pattern.active_classes,pattern.invariant_classes,classes)||classes!=pattern.classes||
     pattern.numeric_tile_classes!=(pattern.active_classes<preparation.tile_classes?pattern.active_classes:preparation.tile_classes)||
     (!pattern.enabled&&(pattern.invariant_classes||pattern.constant_total||pattern.active_classes!=pattern.classes))||
     (pattern.enabled&&!l.local.factor_invariant_patterns)||!same_profile(pattern,r.patterns)||
     r.patterns.classification_work||r.patterns.mask_reads||r.patterns.copy_bytes||!r.patterns.reused||
     saved.whole.nodes.size()>saved.max_nodes||saved.whole.children.size()>saved.max_edges||saved.cut>=saved.whole.nodes.size()||
     saved.ids.size()!=saved.whole.nodes.size()||saved.cuts.size()>saved.whole.nodes.size())
    return fail(m.err,errc::malformed,0,"RS local archive complete-start boundary is inconsistent");
  uint64_t finish_reserve{},endpoint_count{};
  if(!checked_mul(r.donors+1,r.seed_verification.work,finish_reserve)||
     finish_reserve>saved.engine_work_limit||r.work>saved.engine_work_limit-finish_reserve||
     !checked_add(r.donors,r.endpoint_duplicates,endpoint_count)||endpoint_count!=r.starts_finished||
     r.start_duplicates>r.endpoint_duplicates||r.execution.failed||r.execution.succeeded!=r.execution.submitted||
     r.execution.joins!=r.execution.drains||r.execution.workers_requested>64||
     r.execution.workers_used>r.execution.workers_requested||r.execution.lanes_peak>r.execution.workers_requested||
     r.execution.peak_active_jobs>r.execution.workers_requested||
     (r.execution.submitted&&(!r.execution.joined||!r.execution.drained)))
    return fail(m.err,errc::malformed,0,"RS local archive publication reserve or joined execution differs");
  const bool all=saved.next_start==l.starts;
  if((p.phase==rs_local_spr_session_phase::complete)!=all||r.completed!=(all&&!saved.capped)||
     r.outcome!=(all&&!saved.capped?rs_local_spr_outcome::complete:rs_local_spr_outcome::retained_incomplete)||
     r.stop!=(all&&saved.capped?rs_local_spr_search_stop::sweep_limit:rs_local_spr_search_stop::none))
    return fail(m.err,errc::malformed,0,"RS local archive terminal prefix differs");
  const uint64_t phase_work[]{r.seed_work,r.start_work,r.sweep_work,r.key_work,r.publication_work};
  for(auto amount:phase_work)if(!add_sum(phases,amount,m))return false;
  if(phases!=r.work)return fail(m.err,errc::malformed,0,"RS local archive phase work differs");
  uint64_t draws{},moves{},sweeps{},steps{},perturbations{},starts_duplicate{},endpoints_duplicate{},plateaus{},rng=r.initial_rng_state;bool capped{};
  for(size_t i=0;i<16;++i){
    if(!m.take(1,m.out.storage.structure_work))return false;
    const auto& row=r.start[i];
    if(i>=saved.next_start){if(!empty_start(row))return fail(m.err,errc::malformed,i,"RS local archive has a future start record");continue;}
    if(!row.attempted||!row.verified||row.ordinal!=i||row.initial_rng_state!=rng||row.attempted_rng_state!=row.next_rng_state||
       row.next_rng_state!=row.initial_rng_state+row.rng_draws*uint64_t{0x9e3779b97f4a7c15ULL}||row.ua_score>row.score||
       row.contextual_total!=row.score||row.perturbations>l.perturbations||(!i&&row.perturbations)||
       row.sweeps>l.max_sweeps||row.strict_steps>row.sweeps||
       row.stop!=(row.completed?rs_local_spr_search_stop::none:rs_local_spr_search_stop::sweep_limit)||
       (row.donor!=none&&row.donor>=r.donors)||(row.no_eligible&&!row.completed))
      return fail(m.err,errc::malformed,i,"RS local archive start record is inconsistent");
    if(row.start_duplicate){
      if(row.duplicate_of>=i||!row.endpoint_duplicate||row.sweeps||row.moves_scored||row.strict_steps)
        return fail(m.err,errc::malformed,i,"RS local archive duplicate-start relation is invalid");
      const auto& earlier=r.start[size_t(row.duplicate_of)];
      if(row.score!=earlier.score||row.ua_score!=earlier.ua_score||row.donor!=earlier.donor||
         row.completed!=earlier.completed||row.plateau!=earlier.plateau||row.no_eligible!=earlier.no_eligible)
        return fail(m.err,errc::malformed,i,"RS local archive duplicate-start receipt differs");
    }else if(row.duplicate_of!=none)return fail(m.err,errc::malformed,i,"RS local archive direct start has a duplicate source");
    if(!add_sum(draws,row.rng_draws,m)||!add_sum(moves,row.moves_scored,m)||!add_sum(sweeps,row.sweeps,m)||
       !add_sum(steps,row.strict_steps,m)||!add_sum(perturbations,row.perturbations,m))return false;
    starts_duplicate+=row.start_duplicate;endpoints_duplicate+=row.endpoint_duplicate;plateaus+=row.plateau&&!row.start_duplicate;
    capped|=!row.completed;rng=row.next_rng_state;
  }
  if(draws!=r.rng_draws||moves!=r.moves_scored||sweeps!=r.sweeps_completed||steps!=r.strict_steps||
     starts_duplicate!=r.start_duplicates||endpoints_duplicate!=r.endpoint_duplicates||plateaus!=r.plateaus||
     capped!=saved.capped||rng!=saved.rng)
    return fail(m.err,errc::malformed,0,"RS local archive aggregate start history differs");
  uint64_t rebuilds=saved.next_start;
  if(!add_sum(rebuilds,perturbations,m)||!add_sum(rebuilds,steps,m)||rebuilds!=r.topology_rebuilds)
    return m.err.code!=errc::none?false:fail(m.err,errc::malformed,0,"RS local archive topology rebuild history differs");
  if(!validate_tree(saved.whole,basis.observations().leaf_count(),&saved.ids,false,io,m))return false;
  buffer<uint8_t> members{io,true};if(!local_members(saved,members,io,m)||!check_local_tree(saved.working,saved,members,io,m))return false;
  rs_materialize_detail::tree candidate{io};
  for(size_t i=0;i<saved.records.size();++i){
    const auto& rec=saved.records[i];
    if(rec.first!=uint64_t(i)*saved.key_words||rec.ua>rec.total||
       (rec.first_start!=none&&(rec.first_start>=saved.next_start||r.start[size_t(rec.first_start)].start_duplicate))||
       (rec.donor!=none&&(!rec.endpoint||rec.donor>=r.donors))||(i&&rec.endpoint&&rec.donor==none)||
       (!rec.endpoint&&(rec.total||rec.ua||rec.donor!=none)))
      return fail(m.err,errc::malformed,i,"RS local archive key relation is invalid");
    if(!tree_from_key({saved.words.data()+size_t(rec.first),size_t(saved.key_words)},candidate,io,m)||
       !check_local_tree(candidate,saved,members,io,m))return false;
    for(size_t earlier=0;earlier<i;++earlier){bool equal=true;
      for(uint64_t word=0;word<saved.key_words;++word){if(!m.take(1,m.out.storage.structure_work))return false;
        if(saved.words[size_t(rec.first+word)]!=saved.words[size_t(saved.records[earlier].first+word)]){equal=false;break;}}
      if(equal)return fail(m.err,errc::malformed,i,"RS local archive key bank contains duplicate payloads");
    }
  }
  const auto& seed=saved.records[0];
  if(!seed.endpoint||seed.donor!=none||seed.first_start!=0||seed.total!=r.seed_verification.score||seed.ua!=r.seed_verification.ua_score)
    return fail(m.err,errc::malformed,0,"RS local archive seed key receipt differs");
  bool donors_seen[16]{};uint64_t next_donor{};
  for(uint64_t start=0;start<saved.next_start;++start){const auto& row=r.start[size_t(start)];uint64_t initial_keys{};
    for(const auto& rec:saved.records){if(!m.take(1,m.out.storage.structure_work))return false;initial_keys+=rec.first_start==start;}
    if(initial_keys!=(row.start_duplicate?0u:1u))
      return fail(m.err,errc::malformed,start,"RS local archive initial-key authority differs");
    const key_record* endpoint=&seed;
    if(row.donor!=none){endpoint=nullptr;for(const auto& rec:saved.records)if(rec.donor==row.donor){endpoint=&rec;break;}}
    if(!endpoint||row.score!=endpoint->total||row.ua_score!=endpoint->ua)
      return fail(m.err,errc::malformed,start,"RS local archive start endpoint receipt differs");
    if(row.endpoint_duplicate){if(row.donor!=none&&!donors_seen[size_t(row.donor)])
        return fail(m.err,errc::malformed,start,"RS local archive duplicate donor precedes its authority");}
    else{
      if(row.donor==none||row.donor!=next_donor||donors_seen[size_t(row.donor)])
        return fail(m.err,errc::malformed,start,"RS local archive donor discovery order differs");
      donors_seen[size_t(row.donor)]=true;++next_donor;
    }
  }
  if(next_donor!=r.donors)return fail(m.err,errc::malformed,0,"RS local archive donor history is incomplete");
  uint64_t best=none,best_total=seed.total,best_ua=seed.ua;
  for(uint64_t donor=0;donor<r.donors;++donor){uint64_t found=none;
    for(size_t key=0;key<saved.records.size();++key){if(!m.take(1,m.out.storage.structure_work))return false;
      if(saved.records[key].donor==donor){if(found!=none)return fail(m.err,errc::malformed,donor,"RS local archive donor has multiple keys");found=key;}}
    if(found==none)return fail(m.err,errc::malformed,donor,"RS local archive donor key is absent");
    if(saved.records[size_t(found)].total<best_total){best_total=saved.records[size_t(found)].total;best_ua=saved.records[size_t(found)].ua;best=donor;}
  }
  if(best!=r.best_donor||best_total!=r.score||best_ua!=r.ua_score||r.retained_is_seed!=(best==none)||r.improved!=(r.score<seed.total))
    return fail(m.err,errc::malformed,0,"RS local archive best-donor authority differs");
  buffer<uint64_t> working_key{io,true};if(!key_from_tree(saved.working,working_key,io,m))return false;
  uint64_t working_record=none;
  for(size_t i=0;i<saved.records.size();++i){bool equal=true;
    for(size_t k=0;k<working_key.size();++k){if(!m.take(1,m.out.storage.structure_work))return false;
      if(working_key[k]!=saved.words[size_t(saved.records[i].first)+k]){equal=false;break;}}
    if(equal){working_record=i;break;}
  }
  if(working_record==none)return fail(m.err,errc::malformed,0,"RS local archive working key is absent");
  const auto& last=r.start[size_t(saved.next_start-1)];const auto& current=saved.records[size_t(working_record)];
  if(last.start_duplicate){if(current.first_start!=last.duplicate_of)
      return fail(m.err,errc::malformed,0,"RS local archive duplicate working key differs");}
  else if(!current.endpoint||current.donor!=last.donor||current.total!=last.score||current.ua!=last.ua_score||
      saved.working_total!=last.score||saved.working_ua!=last.ua_score)
    return fail(m.err,errc::malformed,0,"RS local archive completed working endpoint differs");
  return true;
}
bool snapshot(archive_state& saved,const rs_local_spr_session_metrics& progress,
    const rs_fold& source,const rs_local_spr& prepared,rs_local_spr_session_detail::engine& engine,
    memory_budget& io,persistence_meter& m) noexcept {
  saved.progress=progress;saved.progress.search=engine.report;saved.normalization=source.metrics().normalization;
  saved.next_start=engine.next_start;saved.rng=engine.rng;saved.draws=engine.draws;saved.key_words=engine.key_words;
  saved.engine_work_limit=engine.limits.local.kernel.work.max_work;saved.capped=engine.capped;
  auto before=m.out.storage.work;
  const bool whole=session_access::topology(prepared,saved.whole,saved.cut,saved.ids,saved.cuts,saved.members,
    io,m.kernel(),m.out.storage.work,m.out.storage.cancelled,m.err);
  m.out.storage.structure_work+=m.out.storage.work-before;if(!whole)return false;
  before=m.out.storage.work;
  const bool working=session_access::working_topology(engine,saved.working,m.kernel(),m.out.storage.work,m.out.storage.cancelled,m.err,io);
  m.out.storage.structure_work+=m.out.storage.work-before;if(!working)return false;
  if(!copy_buffer(saved.records,engine.records,io,m)||!copy_buffer(saved.words,engine.words,io,m)||
     !profile_rows(prepared,saved,io,m,true))return false;
  if(!engine.collection||engine.collection->donor_count()!=saved.progress.search.donors)
    return fail(m.err,errc::invalid_graph,0,"RS local checkpoint donor collection differs");
  for(uint64_t i=0;i<saved.progress.search.donors;++i){uint64_t total{},ua{};const key_record* key{};
    if(!m.take(1,m.out.storage.structure_work)||!session_access::donor_totals(engine,i,total,ua,m.err))return false;
    for(const auto& rec:saved.records)if(rec.donor==i){key=&rec;break;}
    if(!key||key->total!=total||key->ua!=ua)
      return fail(m.err,errc::invalid_graph,i,"RS local checkpoint donor receipt differs");
  }
  rs_score_metrics verified{};before=m.out.storage.work;
  const bool scored=session_access::verify_working(engine,m.kernel(),m.out.storage.work,m.out.storage.cancelled,verified,m.err);
  const auto witness=m.out.storage.work-before;m.out.storage.rebuild_work+=witness;m.out.witness_work+=witness;
  if(!scored)return false;
  saved.working_total=verified.score;saved.working_ua=verified.ua_score;
  return validate_boundary(saved,source,io,m);
}
bool rebuilt_identity(const rs_local_spr& prepared,const archive_state& saved,memory_budget& io,persistence_meter& m) noexcept {
  rs_materialize_detail::tree whole{io};buffer<uint64_t> ids{io,true},cuts{io,true},members{io,true};uint64_t cut{};
  const auto before=m.out.storage.work;
  const bool captured=session_access::topology(prepared,whole,cut,ids,cuts,members,io,m.kernel(),m.out.storage.work,
    m.out.storage.cancelled,m.err);
  m.out.storage.structure_work+=m.out.storage.work-before;if(!captured)return false;
  if(cut!=saved.cut||whole.nodes.size()!=saved.whole.nodes.size()||whole.children.size()!=saved.whole.children.size())
    return fail(m.err,errc::malformed,cut,"RS local archive rebuilt source dimensions differ");
  for(size_t i=0;i<whole.nodes.size();++i){if(!m.take(1,m.out.storage.structure_work))return false;
    const auto& actual=whole.nodes[i];const auto& expected=saved.whole.nodes[i];
    if(actual.logical_leaf!=expected.logical_leaf||actual.children_begin!=expected.children_begin||actual.child_count!=expected.child_count)
      return fail(m.err,errc::malformed,i,"RS local archive rebuilt source topology differs");
  }
  return equal_numbers(whole.children,saved.whole.children,m)&&equal_numbers(ids,saved.ids,m)&&
    equal_numbers(cuts,saved.cuts,m)&&equal_numbers(members,saved.members,m);
}
} // namespace

bool rs_local_spr_session::checkpoint(const char* path,memory_budget& io,rs_spr_persistence_limits limits,
    rs_local_spr_persistence_metrics& out,error& err) const noexcept {
  err={};
  if(!data_)return fail(err,errc::invalid_graph,0,"RS local checkpoint needs an owned session");
  auto& s=*data_;
  if((s.progress.phase!=rs_local_spr_session_phase::paused&&s.progress.phase!=rs_local_spr_session_phase::complete)||
     s.finish_attempted||!s.search.ready||s.search.terminal||!s.search.next_start||!s.source.usable())
    return fail(err,errc::invalid_graph,0,"RS local checkpoint needs a joined complete-start boundary");
  if(!private_providers(s.budgets,s.output,io,err)||!valid_path(path,err))return false;
  out={};out.storage.attempted=true;persistence_meter meter{limits,out,err};
  memory_budget* roles[]{s.budgets.observations,s.budgets.context,s.budgets.owner,s.budgets.scratch,s.budgets.control,s.output.memory};
  uint64_t copies[6]{};for(size_t i=0;i<6;++i){copies[i]=roles[i]->tracked_copy_bytes();out.provider_limits[i]=roles[i]->limit();}
  const auto io_copies=io.tracked_copy_bytes();
  // Derived scratch can change while logical search counters remain observed.
  // Attribute those actual copies to persistence rather than a later advance.
  struct preserve_search_copies {
    rs_local_spr_session_detail::engine& engine;memory_budget& scratch;
    uint64_t control_before,scratch_before;
    ~preserve_search_copies(){engine.control_copies+=engine.control.tracked_copy_bytes()-control_before;
      engine.scratch_copies+=scratch.tracked_copy_bytes()-scratch_before;}
  } preserve{s.search,*s.budgets.scratch,s.budgets.control->tracked_copy_bytes(),s.budgets.scratch->tracked_copy_bytes()};
  native_detail::owned_native_file file{io};native_save_metrics written{};archive_state saved{io};
  configuration(saved,s.budgets,s.output,s.source);
  const auto account_copies=[&]() noexcept {
    uint64_t total=io.tracked_copy_bytes()-io_copies;
    for(size_t i=0;i<6;++i){const auto delta=roles[i]->tracked_copy_bytes()-copies[i];uint64_t next{};
      if(!checked_add(total,delta,next)){
        out.storage.copy_bytes=none;
        if(err.code==errc::none)fail(err,errc::overflow,0,"RS local persistence copies overflow");
        return false;
      }
      total=next;
    }
    out.storage.copy_bytes=total;return true;
  };
  const bool completed=[&]() noexcept {
    if(!snapshot(saved,s.progress,s.source,s.prepared,s.search,io,meter))return false;
    out.session=saved.progress;
    native_detail::writer output{io,err,written,file.output()};
    if(!meter.take(0,out.storage.io_work)||!output.prepare()||!file.create(path,err)||!output.attach())return false;
    wire codec{meter,output};if(!archive_record(codec,saved,s.source))return false;
    ogi::io::binary_trailer trailer{};
    if(ogi::io::make_binary_trailer(codec.at(),codec.cursor.hash(),{ending,sizeof ending},trailer)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::invalid_graph,codec.at(),"RS local archive trailer could not encode");
    byte_view tail{trailer.bytes,sizeof trailer.bytes};
    if(!codec.raw(tail)||!output.finish()||!meter.take(0,out.storage.io_work)||!account_copies()||!file.publish_no_replace(err))return false;
    out.storage.completed=out.storage.published=true;return true;
  }();
  file.cancel();out.storage.temporary_created=file.temporary_created();out.storage.temporary_cleaned=file.temporary_cleaned();
  out.storage.bytes=written.encoded_bytes;
  if(!completed)(void)account_copies();
  out.storage.io_peak_bytes=io.peak();out.storage.query_peak_bytes=s.budgets.scratch->peak();
  out.storage.cancelled=out.storage.cancelled||limits.cancellation.stop_requested();return completed;
}

bool rs_local_spr_session::restore(const rs_fold& basis,const char* path,rs_local_spr_session_budgets budgets,
    const load_options& output,memory_budget& io,rs_spr_persistence_limits limits,
    rs_local_spr_persistence_metrics& out,error& err) noexcept {
  err={};
  if(data_)return fail(err,errc::invalid_graph,0,"RS local restore needs an empty session");
  if(!basis.usable()||basis.metrics().root_union)return fail(err,errc::unsupported,0,"RS local restore needs an ordinary observation BASIS");
  if(!private_providers(budgets,output,io,err)||!valid_path(path,err))return false;
  memory_budget* roles[]{budgets.observations,budgets.context,budgets.owner,budgets.scratch,budgets.control,output.memory};
  if(session_access::uses_provider(basis,&io))return fail(err,errc::invalid_graph,0,"RS local restore IO must be private from BASIS");
  for(auto* role:roles)if(session_access::uses_provider(basis,role))
    return fail(err,errc::invalid_graph,0,"RS local restore must detach every original BASIS provider");
  out={};out.storage.attempted=true;persistence_meter meter{limits,out,err};
  uint64_t copies[6]{};for(size_t i=0;i<6;++i){copies[i]=roles[i]->tracked_copy_bytes();out.provider_limits[i]=roles[i]->limit();}
  const auto io_copies=io.tracked_copy_bytes();out.storage.saved_query_limit_bytes=budgets.scratch->limit();
  state* staged{};archive_state saved{io};configuration(saved,budgets,output,basis);
  const bool restored=[&]() noexcept {
    archive_input input{meter};if(!input.open(path))return false;
    const auto mapped=input.mapping.view();const byte_view bytes{mapped.data,size_t(mapped.count)};
    ogi::io::binary_frame frame{};
    if(!meter.take(ogi::io::binary_trailer_size,out.storage.io_work))return false;
    if(ogi::io::inspect_binary_trailer({bytes.data,bytes.size,bytes.offset},{ending,sizeof ending},frame)!=ogi::io::binary_cursor_error::none)
      return fail(err,errc::malformed,bytes.size,"RS local archive trailer differs");
    uint64_t hash=ogi::fnv1a_init();
    for(size_t first=0;first<frame.body.size;){
      const auto amount=frame.body.size-first<4096?frame.body.size-first:size_t{4096};
      if(!meter.take(amount,out.storage.io_work))return false;
      hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(frame.body.data+first),amount);first+=amount;
    }
    if(hash!=frame.expected_hash)return fail(err,errc::malformed,frame.body.size,"RS local archive integrity check failed");
    out.storage.integrity_checked=true;
    wire codec{meter,{frame.body.data,frame.body.size,frame.body.offset},io};
    if(!archive_record(codec,saved,basis)||!codec.complete()||!validate_boundary(saved,basis,io,meter))return false;
    out.storage.carrier_matched=true;
    auto* allocation=budgets.control->allocate(sizeof(state),err);if(!allocation)return false;
    staged=::new(allocation) state{budgets,output};auto& s=*staged;
    auto reconstruction=saved.progress.limits;reconstruction.local.kernel.work=limits.work;
    reconstruction.local.kernel.cancellation=limits.cancellation;
    uint64_t cloned{};rs_context_metrics contextual{};rs_local_spr_preparation_metrics preparation{};
    auto before=out.storage.work;
    const bool built=session_access::rebuild_owned(basis,saved.whole,{saved.ids.data(),saved.ids.size()},saved.cut,
      {saved.cuts.data(),saved.cuts.size()},saved.progress.preparation.protection.enabled,
      saved.progress.preparation.protection.requested,s.source,s.context,s.prepared,budgets,output,reconstruction,
      out.storage.work,cloned,err,&contextual,&preparation);
    out.storage.rebuild_work+=out.storage.work-before;out.context_work=contextual.work;out.preparation_work=preparation.work;
    if(!built)return false;
    session_access::set_source_metadata(s.source,saved.policy,saved.normalization);
    if(!rebuilt_identity(s.prepared,saved,io,meter)||!profile_rows(s.prepared,saved,io,meter,false))return false;
    auto begin_limits=saved.progress.limits;begin_limits.local.kernel.work.max_work=limits.work.max_work-out.storage.work;
    begin_limits.local.kernel.cancellation=limits.cancellation;
    (void)s.search.begin(s.prepared,saved.progress.search.initial_rng_state,output,begin_limits,s.collection,err);
    if(!absorb_work(meter,s.search.report.work,out.storage.rebuild_work))return false;
    out.witness_work+=s.search.report.seed_work;
    if(!s.search.ready){
      if(err.code==errc::none){err=s.search.report.stop_error;
        if(err.code==errc::none)fail(err,errc::invalid_graph,0,"RS local reconstructed controller is unavailable");}
      return false;
    }
    const auto& fresh_seed=s.search.report.seed_verification;const auto& old_seed=saved.progress.search.seed_verification;
    if(!fresh_seed.completed||fresh_seed.score!=old_seed.score||fresh_seed.ua_score!=old_seed.ua_score||
       fresh_seed.classes!=old_seed.classes||fresh_seed.sites!=old_seed.sites||fresh_seed.logical_leaves!=old_seed.logical_leaves||
       fresh_seed.work!=old_seed.work||fresh_seed.resolution!=old_seed.resolution||
       s.search.key_words!=saved.key_words||s.search.words.size()!=saved.key_words)
      return fail(err,errc::malformed,0,"RS local archive freshly verified seed differs");
    for(size_t word=0;word<s.search.words.size();++word){if(!meter.take(1,out.storage.structure_work))return false;
      if(s.search.words[word]!=saved.words[word])return fail(err,errc::malformed,word,"RS local archive original seed key differs");}
    rs_materialize_detail::tree donor{io};
    for(uint64_t ordinal=0;ordinal<saved.progress.search.donors;++ordinal){
      const key_record* key{};
      for(const auto& record:saved.records)if(record.donor==ordinal){key=&record;break;}
      if(!key||!tree_from_key({saved.words.data()+size_t(key->first),size_t(saved.key_words)},donor,io,meter))return false;
      before=out.storage.work;
      const bool rebuilt=session_access::restore_donor(s.search,ordinal,donor,key->total,key->ua,meter.kernel(),
        out.storage.work,out.storage.cancelled,err);
      const auto witness=out.storage.work-before;out.storage.rebuild_work+=witness;out.witness_work+=witness;
      if(!rebuilt)return false;
    }
    before=out.storage.work;
    const bool working=session_access::restore_working(s.search,saved.working,meter.kernel(),out.storage.work,out.storage.cancelled,err);
    out.storage.rebuild_work+=out.storage.work-before;if(!working)return false;
    rs_score_metrics verified{};before=out.storage.work;
    const bool scored=session_access::verify_working(s.search,meter.kernel(),out.storage.work,out.storage.cancelled,verified,err);
    const auto witness=out.storage.work-before;out.storage.rebuild_work+=witness;out.witness_work+=witness;
    if(!scored)return false;
    if(verified.score!=saved.working_total||verified.ua_score!=saved.working_ua)
      return fail(err,errc::malformed,0,"RS local archive restored working whole score differs");
    if(!copy_buffer(s.search.records,saved.records,*budgets.control,meter)||
       !copy_buffer(s.search.words,saved.words,*budgets.control,meter))return false;
    s.progress=saved.progress;s.search.report=saved.progress.search;s.search.limits=saved.progress.limits;
    s.search.limits.local.kernel.work.max_work=saved.engine_work_limit;s.search.limits.local.kernel.cancellation={};
    s.search.output.native_clade_cancellation={};
    s.search.next_start=saved.next_start;s.search.rng=saved.rng;s.search.draws=saved.draws;s.search.key_words=saved.key_words;
    s.search.ready=true;s.search.terminal=false;s.search.capped=saved.capped;s.search.seed_reused=false;
    s.search.reserve_publication=true;
    if(!checked_mul(saved.progress.search.donors+1,saved.progress.search.seed_verification.work,s.search.finish_reserve_work))
      return fail(err,errc::malformed,0,"RS local archive final witness reserve overflows");
    session_access::seal_restored(s.search);
    if(!meter.take(0,out.storage.structure_work)||!input.finish()||!meter.take(0,out.storage.structure_work))return false;
    return true;
  }();
  out.storage.copy_bytes=io.tracked_copy_bytes()-io_copies;
  for(size_t i=0;i<6;++i){const auto delta=roles[i]->tracked_copy_bytes()-copies[i];uint64_t total{};
    if(!checked_add(out.storage.copy_bytes,delta,total)){if(staged){staged->~state();budgets.control->deallocate(staged);}
      return fail(err,errc::overflow,0,"RS local restore copy bytes overflow");}
    out.storage.copy_bytes=total;}
  out.storage.io_peak_bytes=io.peak();out.storage.query_peak_bytes=budgets.scratch->peak();
  out.storage.cancelled=out.storage.cancelled||limits.cancellation.stop_requested();
  if(!restored){if(staged){staged->~state();budgets.control->deallocate(staged);}return false;}
  data_=staged;memory_=budgets.control;out.session=staged->progress;
  out.storage.completed=out.storage.restored=true;return true;
}
} // namespace ogi_phylo
