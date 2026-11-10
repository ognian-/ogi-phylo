#include "larch3_rs_conditional_internal.hpp"
#include "rs_chart_identity_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/binary_cursor.hpp>
#include <ogi/io/bounded_readonly_mapping.hpp>
#include <ogi/fnv1a.hpp>
#include <string.h>

namespace ogi_phylo {
namespace {
namespace conditional=rs_conditional_chart_detail;
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t builder_magic[8]{'L','3','C','C','B','L','1',0};
constexpr uint8_t builder_ending[8]{'L','3','C','C','B','E','1',0};
constexpr uint8_t compact_builder_magic[8]{'L','3','C','C','B','L','2',0};
constexpr uint8_t compact_builder_ending[8]{'L','3','C','C','B','E','2',0};
constexpr uint8_t session_magic[8]{'L','3','C','C','S','T','1',0};
constexpr uint8_t session_ending[8]{'L','3','C','C','S','E','1',0};
constexpr uint8_t accumulation_magic[8]{'L','3','C','C','A','C','1',0};
constexpr uint8_t accumulation_ending[8]{'L','3','C','C','A','E','1',0};

struct persistence_meter {
  const rs_chart_persistence_limits& limits;
  rs_conditional_chart_persistence_metrics& report;
  error& err;
  bool take(uint64_t amount,uint64_t& phase) noexcept {
    if(limits.cancellation.stop_requested()) {
      report.cancelled=true;
      return fail(err,errc::resource_limit,report.work,"conditional chart persistence cancelled");
    }
    if(report.work>limits.work.max_work||amount>limits.work.max_work-report.work||amount>none-phase)
      return fail(err,errc::resource_limit,report.work,"conditional chart persistence work cap reached");
    report.work+=amount;phase+=amount;return true;
  }
};
struct wire {
  persistence_meter& meter;
  bool reading{},measuring{};
  ogi::io::binary_cursor transport;
  static bool sink(void* context,ogi::span<const ogi::uint8_t> bytes) noexcept {
    return static_cast<native_detail::writer*>(context)->raw({bytes.data,size_t(bytes.count)});
  }
  explicit wire(persistence_meter& m) noexcept
    :meter{m},measuring{true},transport{ogi::io::binary_cursor_mode::measure,m.limits.max_bytes}{}
  wire(persistence_meter& m,native_detail::writer& output) noexcept
    :meter{m},transport{ogi::io::binary_cursor_mode::write,m.limits.max_bytes,{&output,sink}}{}
  wire(persistence_meter& m,byte_view input) noexcept
    :meter{m},reading{true},transport{{input.data,input.size,input.offset},m.limits.max_bytes}{}
  uint64_t at() const noexcept {return transport.position();}
  uint64_t remaining() const noexcept {return transport.remaining();}
  bool invalid(const char* text) noexcept {return fail(meter.err,errc::invalid_graph,transport.offset(),text);}
  bool checked(ogi::io::binary_cursor_error result) noexcept {
    using problem=ogi::io::binary_cursor_error;
    if(result==problem::none)return true;
    if(result==problem::sink)return false;
    if(result==problem::limit)
      return fail(meter.err,errc::resource_limit,transport.offset(),"conditional chart archive byte cap reached");
    return invalid("conditional chart archive extent is invalid");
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
  bool number(uint64_t& value) noexcept {return number(value,meter.report.structure_work);}
  bool same(uint64_t expected,uint64_t& phase) noexcept {
    auto value=expected;
    return number(value,phase)&&(value==expected||invalid("conditional chart archive exact field differs"));
  }
  bool same(uint64_t expected) noexcept {return same(expected,meter.report.structure_work);}
  bool flag(bool& value) noexcept {
    uint64_t encoded=value;
    if(!number(encoded))return false;
    if(encoded>1)return invalid("conditional chart archive flag is invalid");
    if(reading)value=encoded!=0;
    return true;
  }
  bool same_flag(bool value) noexcept {return same(uint64_t(value));}
  bool bytes(byte_view expected,uint64_t& phase) noexcept {
    if(!meter.take(measuring?1:expected.size,phase))return false;
    auto value=expected;
    if(!raw(value))return false;
    return !reading||!expected.size||!memcmp(value.data,expected.data,expected.size)||
      invalid("conditional chart archive identity bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,at(),"conditional chart archive name cap reached");
    return same(expected.size,meter.report.identity_work)&&bytes(expected,meter.report.identity_work);
  }
  bool complete() noexcept {return checked(transport.complete());}
  bool skip(uint64_t count,byte_view& output) noexcept {
    ogi::io::binary_slice bytes{};
    if(!checked(transport.skip(count,bytes)))return false;
    output={bytes.data,bytes.size,bytes.offset};return true;
  }
};
rs_chart_identity_detail::codec identity_binding(wire& value) noexcept {
  return {&value,&value.meter.err,
    [](void* p,uint64_t& n) noexcept {auto& c=*static_cast<wire*>(p);return c.number(n,c.meter.report.identity_work);},
    [](void* p,uint64_t n) noexcept {auto& c=*static_cast<wire*>(p);return c.same(n,c.meter.report.identity_work);},
    [](void* p,byte_view n) noexcept {auto& c=*static_cast<wire*>(p);return c.bytes(n,c.meter.report.identity_work);},
    [](void* p,byte_view n) noexcept {return static_cast<wire*>(p)->named(n);},
    [](void* p,uint64_t n) noexcept {auto& c=*static_cast<wire*>(p);return c.meter.take(n,c.meter.report.identity_work);},
    [](void* p) noexcept {return static_cast<wire*>(p)->complete();}};
}
bool identity_payload(wire& value,const rs_fold* const* ordered,size_t count,uint64_t* aliases,bool compact=false) noexcept {
  const bool matched=compact?rs_chart_identity_detail::snapshot_compact(identity_binding(value),ordered,count,aliases):
    rs_chart_identity_detail::snapshot(identity_binding(value),ordered,count,aliases);
  // The shared strict codec keeps its legacy diagnostics. Only this new
  // envelope maps its malformed logical records to the conditional category.
  if(!matched&&value.meter.err.code==errc::malformed)value.meter.err.code=errc::invalid_graph;
  return matched;
}
bool valid_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||
    fail(err,errc::invalid_graph,0,"conditional chart persistence needs a plain file path");
}
template<class E,size_t N> bool named_enumeration(wire& value,E& field,const E (&codes)[N]) noexcept {
  uint64_t encoded=N;
  if(!value.reading) {
    for(size_t i=0;i<N;++i)if(field==codes[i]){encoded=i;break;}
    if(encoded==N)return value.invalid("conditional chart archive enum is invalid");
  }
  if(!value.number(encoded))return false;
  if(encoded>=N)return value.invalid("conditional chart archive enum is invalid");
  if(value.reading)field=codes[size_t(encoded)];
  return true;
}
bool enumeration(wire& value,rs_chart_session_phase& field) noexcept {
  constexpr rs_chart_session_phase codes[]{rs_chart_session_phase::unavailable,rs_chart_session_phase::paused,
    rs_chart_session_phase::complete,rs_chart_session_phase::stopped,rs_chart_session_phase::finished};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_status& field) noexcept {
  constexpr rs_status codes[]{rs_status::unavailable,rs_status::ready,rs_status::complete,rs_status::incomplete,
    rs_status::invalid,rs_status::unsupported};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_scaffold_outcome& field) noexcept {
  constexpr rs_scaffold_outcome codes[]{rs_scaffold_outcome::unavailable,rs_scaffold_outcome::retained_incomplete,rs_scaffold_outcome::complete};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_chart_optimize_stop& field) noexcept {
  constexpr rs_chart_optimize_stop codes[]{rs_chart_optimize_stop::none,rs_chart_optimize_stop::root_bound,
    rs_chart_optimize_stop::exhausted,rs_chart_optimize_stop::prefix_limit,rs_chart_optimize_stop::witness_limit,
    rs_chart_optimize_stop::resource_limit,rs_chart_optimize_stop::cancelled,rs_chart_optimize_stop::invalid};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_resolution& field) noexcept {
  constexpr rs_resolution codes[]{rs_resolution::native_multiway,rs_resolution::canonical_left_comb,rs_resolution::fixed_binary};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,storage_backend& field) noexcept {
  constexpr storage_backend codes[]{storage_backend::chain,storage_backend::cdra};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_conditional_port_role& field) noexcept {
  constexpr rs_conditional_port_role codes[]{rs_conditional_port_role::mandatory,rs_conditional_port_role::optional};
  return named_enumeration(value,field,codes);
}
bool enumeration(wire& value,rs_conditional_annotation_kind& field) noexcept {
  constexpr rs_conditional_annotation_kind codes[]{rs_conditional_annotation_kind::logical_leaf,
    rs_conditional_annotation_kind::binary,rs_conditional_annotation_kind::selected_reference};
  return named_enumeration(value,field,codes);
}
template<class E> bool exact_enumeration(wire& value,E expected) noexcept {
  auto actual=expected;
  return enumeration(value,actual)&&(actual==expected||value.invalid("conditional chart archive exact enum differs"));
}
template<class T> bool fit_count(uint64_t count,error& err) noexcept {
  return count<=__SIZE_MAX__/sizeof(T)||
    fail(err,errc::resource_limit,count,"conditional chart archive record storage exceeds address space");
}
struct copy_observer {
  rs_conditional_chart_persistence_metrics& report;
  memory_budget* owners[5]{};uint64_t before[5]{};
  copy_observer(rs_conditional_chart_persistence_metrics& r,memory_budget& io,memory_budget* domain=nullptr,
      memory_budget* query=nullptr,memory_budget* primary=nullptr,memory_budget* alternate=nullptr) noexcept
    :report{r},owners{&io,domain,query,primary,alternate} {
    for(unsigned i=0;i<5;++i)if(owners[i])before[i]=owners[i]->tracked_copy_bytes();
  }
  ~copy_observer() {
    uint64_t copies{};
    for(unsigned i=0;i<5;++i)if(owners[i]) {
      const auto actual=owners[i]->tracked_copy_bytes()-before[i];
      copies=actual>none-copies?none:copies+actual;
    }
    report.copy_bytes=copies;report.io_peak_bytes=owners[0]->peak();
    if(owners[1])report.domain_peak_bytes=owners[1]->peak();
    if(owners[2])report.query_peak_bytes=owners[2]->peak();
  }
};
struct archive_input {
  ogi::io::bounded_readonly_mapping file;
  bool failure(error& err) const noexcept {
    using problem=ogi::io::readonly_mapping_error;
    const auto result=file.failure();
    switch(result.code) {
      case problem::progress:case problem::charge:return false;
      case problem::invalid_file:return fail(err,errc::invalid_graph,0,"conditional chart restore needs a plain regular file");
      case problem::byte_limit:case problem::address_space:
        return fail(err,errc::resource_limit,file.status().bytes,"conditional chart archive byte cap reached");
      case problem::truncated:return fail(err,errc::invalid_graph,0,"conditional chart archive is truncated");
      case problem::file:
        switch(result.operation) {
          case ogi::io::owned_readonly_file_operation::inspect:
            return fail(err,errc::io,0,"cannot inspect conditional chart archive");
          case ogi::io::owned_readonly_file_operation::map:
            return fail(err,errc::io,0,"cannot map conditional chart archive");
          default:break;
        }
        break;
      default:break;
    }
    return fail(err,errc::io,0,"cannot open conditional chart archive");
  }
  bool open(const char* path,memory_budget& io,persistence_meter& meter,uint64_t minimum) noexcept {
    struct request {memory_budget& io;persistence_meter& meter;} context{io,meter};
    const auto result=file.open(path,{minimum,meter.limits.max_bytes},{&context,
      [](void* p,ogi::io::readonly_mapping_step) noexcept {
        auto& value=*static_cast<request*>(p);
        return value.meter.take(1,value.meter.report.structure_work);
      },
      [](void* p,size_t bytes) noexcept {
        auto& value=*static_cast<request*>(p);return value.io.charge(bytes,value.meter.err);
      },
      [](void* p,ogi::io::readonly_file_status status) noexcept {
        static_cast<request*>(p)->meter.report.bytes=status.bytes;
      },ogi::io::readonly_mapping_observation::inspected},
      {&io,[](void* p,size_t bytes) noexcept {static_cast<memory_budget*>(p)->uncharge(bytes);}});
    if(result!=ogi::io::readonly_mapping_error::none)return failure(meter.err);
    meter.report.mapped_bytes=file.status().bytes;return true;
  }
  bool finish(error& err) noexcept {
    if(file.finish()!=ogi::io::readonly_mapping_error::none)return fail(err,errc::io,0,"cannot retire conditional chart archive mapping or descriptor");
    return true;
  }
};
template<size_t N> bool decode_sections(archive_input& input,byte_view (&sections)[N],
    const uint8_t (&magic)[8],const uint8_t (&ending)[8],persistence_meter& meter,uint64_t version=1) noexcept {
  const auto mapped=input.file.view();ogi::io::binary_frame frame{};
  if(!meter.take(24,meter.report.io_work))return false;
  if(ogi::io::inspect_binary_trailer({mapped.data,mapped.count,0},{ending,8},frame)!=ogi::io::binary_cursor_error::none)
    return fail(meter.err,errc::invalid_graph,mapped.count-24,"conditional chart archive trailer differs");
  auto hash=ogi::fnv1a_init();
  for(size_t at=0;at<frame.body.size;) {
    const auto count=frame.body.size-at<size_t(4096)?frame.body.size-at:size_t(4096);
    if(!meter.take(count,meter.report.io_work))return false;
    hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(frame.body.data+at),count);at+=count;
  }
  if(hash!=frame.expected_hash)
    return fail(meter.err,errc::invalid_graph,frame.body.size,"conditional chart archive integrity differs");
  meter.report.integrity_checked=true;wire value{meter,{frame.body.data,frame.body.size,frame.body.offset}};
  if(!value.bytes({magic,8},meter.report.structure_work)||!value.same(version)||!value.same(1)||!value.same(N))return false;
  for(size_t i=0;i<N;++i) {
    uint64_t length{};
    if(!value.same(i+1)||!value.number(length))return false;
    if(length>meter.limits.max_record_bytes)
      return fail(meter.err,errc::resource_limit,length,"conditional chart archive section cap reached");
    if(length>value.remaining())return value.invalid("conditional chart archive section extent is invalid");
    if(!value.skip(length,sections[i]))return false;
  }
  return value.complete();
}
template<class Payload> bool section(wire& output,uint64_t tag,Payload payload) noexcept {
  wire measured{output.meter};
  if(!payload(measured))return false;
  auto bytes=measured.at();
  if(bytes>output.meter.limits.max_record_bytes)
    return fail(output.meter.err,errc::resource_limit,tag,"conditional chart archive section cap reached");
  if(!output.same(tag)||!output.number(bytes))return false;
  const auto begin=output.at();
  return payload(output)&&(output.at()-begin==bytes||output.invalid("conditional chart measured section extent changed"));
}
bool configuration_payload(wire& value,conditional::configuration& config,uint64_t& ports,bool session) noexcept {
  uint64_t* fields[]{&config.number,&config.initial_donors,&config.donors,&config.band.min_leaves,&config.band.max_leaves,
    &config.limits.kernel.work.max_work,&config.limits.kernel.max_classes,&config.limits.kernel.tile_classes,
    &config.limits.max_sources,&config.limits.max_options,&config.limits.max_derivations};
  for(auto* field:fields)if(!value.number(*field))return false;
  if((!session&&!value.number(config.domain_limit))||!value.number(ports)||
     !value.number(config.mandatory)||!value.number(config.optional))return false;
  uint64_t total{};
  if(!checked_add(config.mandatory,config.optional,total)||total!=ports||
     config.initial_donors>config.donors||config.donors>64||config.donors>config.limits.max_sources||
     config.number!=1+config.donors-config.initial_donors||!config.band.min_leaves||config.band.min_leaves>config.band.max_leaves||
     config.limits.kernel.work.max_work<2||!config.limits.kernel.max_classes||!config.limits.kernel.tile_classes||
     !config.limits.max_sources||config.limits.max_sources>64||!config.limits.max_options||config.limits.max_options>64||
     !config.limits.max_derivations||config.limits.max_derivations>100000||(!session&&!config.domain_limit))
    return value.invalid("conditional chart saved construction configuration is invalid");
  return true;
}
struct session_configuration {
  conditional::configuration builder{};
  conditional::output_configuration output{};
  rs_chart_session_limits limits{};
  uint64_t ports{},primary{},alternate{},domain{},query{};
};
bool session_configuration_payload(wire& value,session_configuration& config) noexcept {
  if(!configuration_payload(value,config.builder,config.ports,true))return false;
  uint64_t* fields[]{&config.limits.family.kernel.work.max_work,&config.limits.family.kernel.max_classes,
    &config.limits.family.kernel.tile_classes,&config.limits.family.max_sources,&config.limits.family.max_options,
    &config.limits.family.max_derivations,&config.limits.max_prefixes,&config.limits.max_extra_witnesses,
    &config.primary,&config.alternate,&config.domain,&config.query};
  for(auto* field:fields)if(!value.number(*field))return false;
  if(!enumeration(value,config.output.storage)||!value.flag(config.output.force_hash_collisions)||
     !value.number(config.output.max_nodes)||!value.number(config.output.max_edges))return false;
  if(!config.primary||!config.alternate||!config.domain||!config.query||
     config.limits.family.kernel.work.max_work>config.builder.limits.kernel.work.max_work||
     !config.limits.family.kernel.max_classes||config.limits.family.kernel.max_classes>config.builder.limits.kernel.max_classes||
     !config.limits.family.kernel.tile_classes||config.limits.family.kernel.tile_classes>config.builder.limits.kernel.tile_classes||
     !config.limits.family.max_sources||config.limits.family.max_sources>config.builder.limits.max_sources||
     !config.limits.family.max_options||config.limits.family.max_options>config.builder.limits.max_options||
     !config.limits.family.max_derivations||config.limits.family.max_derivations>config.builder.limits.max_derivations)
    return value.invalid("conditional chart saved search configuration is invalid");
  return value.complete();
}
using accumulation_state=larch3::rs_conditional_accumulation_state;
using bank_binding=larch3::detail::conditional_bank_binding;
constexpr uint64_t accumulation_state::* accumulation_fields[]{
  &accumulation_state::initial_rng_state,&accumulation_state::next_rng_state,&accumulation_state::draws_per_locus,
  &accumulation_state::min_leaves,&accumulation_state::max_leaves,
  &accumulation_state::initial_bank_version,&accumulation_state::initial_builder_version,
  &accumulation_state::basis_bank_version,&accumulation_state::basis_builder_version,
  &accumulation_state::max_work,&accumulation_state::work,&accumulation_state::max_classes,&accumulation_state::tile_classes,
  &accumulation_state::max_sources,&accumulation_state::max_options,&accumulation_state::max_derivations,
  &accumulation_state::bank_controller_limit_bytes,&accumulation_state::domain_limit_bytes,
  &accumulation_state::query_limit_bytes,&accumulation_state::proposal_output_limit_bytes,
  &accumulation_state::batches_committed,&accumulation_state::loci_committed,&accumulation_state::proposals_committed,
  &accumulation_state::sources_committed,&accumulation_state::control_work,&accumulation_state::plan_work,
  &accumulation_state::selection_work,&accumulation_state::protection_work,&accumulation_state::proposal_work,
  &accumulation_state::bank_work,&accumulation_state::builder_work,&accumulation_state::trace_work};
bool accumulation_valid(const conditional::builder_view& view,const bank_binding& bank,
    const accumulation_state& stream,persistence_meter& meter) noexcept {
  const auto invalid=[&](const char* text) noexcept {return fail(meter.err,errc::invalid_graph,0,text);};
  uint64_t bank_version{},builder_version{},sum{};
  const uint64_t phases[]{stream.control_work,stream.plan_work,stream.selection_work,stream.protection_work,
    stream.proposal_work,stream.bank_work,stream.builder_work,stream.trace_work};
  for(const auto phase:phases)if(!checked_add(sum,phase,sum))return invalid("conditional stream phase sum overflows");
  if(!stream.configured||!stream.draws_per_locus||stream.draws_per_locus>64||!stream.min_leaves||stream.min_leaves>stream.max_leaves||
     !stream.initial_bank_version||!stream.initial_builder_version||!stream.max_work||stream.work>stream.max_work||sum!=stream.work||
     !checked_add(stream.initial_bank_version,stream.sources_committed,bank_version)||bank_version!=stream.basis_bank_version||
     !checked_add(stream.initial_builder_version,stream.sources_committed,builder_version)||builder_version!=stream.basis_builder_version||
     stream.basis_bank_version!=bank.version||stream.basis_builder_version!=view.config.number||bank.donors!=view.config.donors||
     stream.sources_committed>stream.proposals_committed||stream.batches_committed>stream.loci_committed||
     !stream.max_classes||!stream.tile_classes||!stream.max_sources||stream.max_sources>64||view.config.donors>stream.max_sources||
     view.ordered[0]->observations().class_count()>stream.max_classes||
     !stream.max_options||stream.max_options>64||!stream.max_derivations||stream.max_derivations>100000||
     !stream.bank_controller_limit_bytes||stream.bank_controller_limit_bytes!=bank.controller_limit||
     !stream.domain_limit_bytes||stream.domain_limit_bytes!=view.config.domain_limit||
     !stream.query_limit_bytes||!stream.proposal_output_limit_bytes)
    return invalid("conditional saved stream boundary is inconsistent");
  const auto fits=[&](const rs_part_family_limits& limits) noexcept {
    return stream.max_work<=limits.kernel.work.max_work&&stream.max_classes<=limits.kernel.max_classes&&
      stream.tile_classes<=limits.kernel.tile_classes&&stream.max_sources<=limits.max_sources&&
      stream.max_options<=limits.max_options&&stream.max_derivations<=limits.max_derivations;
  };
  if(!fits(bank.limits)||!fits(view.config.limits)||bank.primary_options[0]>stream.max_options||
     bank.primary_options[1]>stream.max_options||bank.primary_derivations>stream.max_derivations)
    return invalid("conditional saved stream caps differ from its current pair");
  if(view.model){
    rs_conditional_chart_metrics metrics{};if(!conditional::describe(*view.model,metrics,meter.err))return false;
    for(uint64_t p=0;p<metrics.owner.ports;++p){
      if(!meter.take(1,meter.report.structure_work))return false;
      rs_conditional_port_metrics row{};if(!conditional::port(*view.model,p,row,meter.err))return false;
      if(row.local_selectors>stream.max_derivations)return invalid("conditional stream selector cap undercuts its grammar");
      if(row.role==rs_conditional_port_role::optional&&(row.carrier_cut==bank.anchor||
         (bank.mode==larch3::rs_part_bank_mode::strict&&(row.carrier_cut==bank.children[0]||row.carrier_cut==bank.children[1]))))
        return invalid("conditional optional clade conflicts with saved BANK policy");
      for(uint64_t q=0;q<row.partitions;++q){
        if(!meter.take(1,meter.report.structure_work))return false;
        rs_conditional_partition_metrics part{};if(!conditional::partition(*view.model,p,q,part,meter.err))return false;
        if(part.slot_contexts[0]>stream.max_options||part.slot_contexts[1]>stream.max_options)
          return invalid("conditional stream option cap undercuts its grammar");
      }
    }
  }
  return true;
}
bool accumulation_payload(wire& value,const conditional::builder_view& view,const bank_binding& bank,
    accumulation_state& stream) noexcept {
  const auto mode=bank.mode==larch3::rs_part_bank_mode::strict?0u:1u;
  if(!value.same(1)||!value.same(1)||!value.same(1)||!value.same(mode))return false;
  const uint64_t caps[]{bank.limits.kernel.work.max_work,bank.limits.kernel.max_classes,bank.limits.kernel.tile_classes,
    bank.limits.max_sources,bank.limits.max_options,bank.limits.max_derivations};
  for(auto cap:caps)if(!value.same(cap))return false;
  const auto members=[&](uint64_t cut) noexcept {
    const auto& carrier=*view.ordered[0];const auto* node=carrier.node(cut);
    if(!node)return value.invalid("conditional saved BANK clade is absent");
    if(!value.same(node->clade.count))return false;
    auto cursor=carrier.begin_clade(cut);uint64_t seen{},rank{};
    while(carrier.next_clade(cursor,rank)){
      if(!value.meter.take(1,value.meter.report.structure_work)||!value.same(rank))return false;
      ++seen;
    }
    return seen==node->clade.count||value.invalid("conditional saved BANK member count differs");
  };
  if(!members(bank.anchor)||!members(bank.children[0])||!members(bank.children[1]))return false;
  for(auto field:accumulation_fields)if(!value.number(stream.*field))return false;
  stream.configured=true;
  return accumulation_valid(view,bank,stream,value.meter)&&value.complete();
}
bool annotation_payload(wire& value,const rs_conditional_annotation& node) noexcept {
  if(!exact_enumeration(value,node.kind))return false;
  if(node.kind==rs_conditional_annotation_kind::binary)return value.same(node.left)&&value.same(node.right);
  return value.same(node.value);
}
bool plan_payload(wire& value,const conditional::builder_view& view,rs_conditional_port_metrics* decoded) noexcept {
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*view.model,owner,value.meter.err)||!value.same(owner.owner.ports))return false;
  for(uint64_t p=0;p<owner.owner.ports;++p) {
    rs_conditional_port_metrics row{};
    if(!conditional::port(*view.model,p,row,value.meter.err)||!value.same(row.ordinal)||!value.same(row.carrier_preorder)||
       !exact_enumeration(value,row.role)||!value.same(row.parent)||!value.same(row.depth)||!value.same(row.leaves)||
       !value.number(row.family_revision)||!value.number(row.compiled_revision)||!value.same(row.leaves))return false;
    if(!row.family_revision||row.family_revision>view.config.number||!row.compiled_revision||row.compiled_revision>view.config.number)
      return value.invalid("conditional chart saved port revision is invalid");
    for(uint64_t m=0;m<row.leaves;++m) {
      uint64_t logical{};
      if(!conditional::member(*view.model,p,m,logical,value.meter.err)||!value.same(logical))return false;
    }
    if(decoded)decoded[size_t(p)]=row;
  }
  return value.complete();
}
bool grammar_payload(wire& value,const conditional::builder_view& view,conditional::saved_lineage* lineage,
    uint64_t revision_limit=0) noexcept {
  if(!revision_limit)revision_limit=view.config.number;
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*view.model,owner,value.meter.err)||!value.same(owner.owner.ports)||
     !value.same_flag(owner.active_words_available)||!value.same(owner.active_words)||
     !value.same(owner.owner.compiled_nodes)||!value.same(owner.owner.compiled_partitions)||
     !value.same(owner.owner.compiled_slots)||!value.same(owner.owner.compiled_alternatives))return false;
  if(!owner.active_words_available&&owner.active_words)return value.invalid("conditional chart unavailable word count is nonzero");
  for(uint64_t p=0;p<owner.owner.ports;++p) {
    rs_conditional_port_metrics port{};
    if(!conditional::port(*view.model,p,port,value.meter.err)||!value.same(p)||!value.same(port.local_selectors)||
       !value.same_flag(port.active_words_available)||!value.same(port.active_words)||!value.same(port.partitions))return false;
    if(!port.active_words_available&&port.active_words)return value.invalid("conditional chart unavailable port count is nonzero");
    for(uint64_t part=0;part<port.partitions;++part) {
      rs_conditional_partition_metrics partition{};
      if(!conditional::partition(*view.model,p,part,partition,value.meter.err)||!value.same(part))return false;
      for(uint64_t side=0;side<2;++side) {
        if(!value.same(partition.slot_leaves[side]))return false;
        for(uint64_t m=0;m<partition.slot_leaves[side];++m) {
          uint64_t logical{};
          if(!conditional::partition_member(*view.model,p,part,side,m,logical,value.meter.err)||!value.same(logical))return false;
        }
      }
      for(uint64_t side=0;side<2;++side) {
        if(!value.same(partition.slot_contexts[side]))return false;
        for(uint64_t c=0;c<partition.slot_contexts[side];++c) {
          rs_conditional_context_metrics context{};
          if(!conditional::context(*view.model,p,part,side,c,context,value.meter.err)||!value.same(c)||
             !value.same(context.first_source)||!value.same(context.source_preorder)||!value.same(context.nodes))return false;
          for(uint64_t n=0;n<context.nodes;++n) {
            rs_conditional_annotation node{};
            if(!conditional::context_node(*view.model,p,part,side,c,n,node,value.meter.err)||!annotation_payload(value,node))return false;
          }
        }
      }
    }
  }
  const auto outside=conditional::outside_nodes(*view.model);
  if(!value.same(outside))return false;
  for(uint64_t n=0;n<outside;++n) {
    rs_conditional_annotation node{};
    if(!conditional::outside_node(*view.model,n,node,value.meter.err)||!annotation_payload(value,node))return false;
  }
  uint64_t fragment_count{};
  if(!checked_add(owner.owner.ports,1,fragment_count))return value.invalid("conditional chart fragment count overflows");
  if(!value.same(fragment_count))return false;
  for(uint64_t p=0;p<fragment_count;++p) {
    const auto ordinal=p==owner.owner.ports?none:p;uint64_t fields[5]{};
    if(!conditional::fragment(*view.model,ordinal,fields,value.meter.err)||!value.same(ordinal)||!value.number(fields[0]))return false;
    if(!fields[0]||fields[0]>revision_limit)return value.invalid("conditional chart saved fragment revision is invalid");
    if(lineage) {
      if(ordinal==none)lineage->outside_revision=fields[0];
      else if(ordinal>=lineage->port_count||fields[0]!=lineage->ports[size_t(ordinal)].compiled_revision)
        return value.invalid("conditional chart fragment and plan revisions differ");
    }
    for(unsigned i=1;i<5;++i)if(!value.same(fields[i]))return false;
  }
  return value.complete();
}

constexpr uint64_t rs_conditional_chart_search_progress::* search_fields[]{
  &rs_conditional_chart_search_progress::max_prefixes,&rs_conditional_chart_search_progress::max_extra_witnesses,
  &rs_conditional_chart_search_progress::work,&rs_conditional_chart_search_progress::setup_work,
  &rs_conditional_chart_search_progress::control_work,&rs_conditional_chart_search_progress::restore_work,
  &rs_conditional_chart_search_progress::bound_work,&rs_conditional_chart_search_progress::witness_work,
  &rs_conditional_chart_search_progress::prefix_transactions,&rs_conditional_chart_search_progress::dp_attempts,
  &rs_conditional_chart_search_progress::bounds_completed,&rs_conditional_chart_search_progress::pruned_prefixes,
  &rs_conditional_chart_search_progress::exact_leaves_completed,&rs_conditional_chart_search_progress::identity_skipped,
  &rs_conditional_chart_search_progress::max_prefix_depth,&rs_conditional_chart_search_progress::bound_tiles,
  &rs_conditional_chart_search_progress::bound_classes_completed,&rs_conditional_chart_search_progress::bound_node_class_cells,
  &rs_conditional_chart_search_progress::provisional_gains,&rs_conditional_chart_search_progress::witness_attempts,
  &rs_conditional_chart_search_progress::emission_attempts,&rs_conditional_chart_search_progress::emissions_completed,
  &rs_conditional_chart_search_progress::whole_score_attempts,&rs_conditional_chart_search_progress::whole_scores_completed,
  &rs_conditional_chart_search_progress::improvements,&rs_conditional_chart_search_progress::seed_emission_attempts,
  &rs_conditional_chart_search_progress::seed_emissions_completed,&rs_conditional_chart_search_progress::seed_score_attempts,
  &rs_conditional_chart_search_progress::seed_scores_completed,&rs_conditional_chart_search_progress::verification_work,
  &rs_conditional_chart_search_progress::lower_bound,&rs_conditional_chart_search_progress::upper_bound,
  &rs_conditional_chart_search_progress::selected_derivation,&rs_conditional_chart_search_progress::materialized_nodes,
  &rs_conditional_chart_search_progress::materialized_clade_members,&rs_conditional_chart_search_progress::topology_copy_bytes,
  &rs_conditional_chart_search_progress::source_copy_bytes,&rs_conditional_chart_search_progress::extra_copy_bytes,
  &rs_conditional_chart_search_progress::prefix_trace_rows,&rs_conditional_chart_search_progress::trace_copy_bytes,
  &rs_conditional_chart_search_progress::trace_capacity_bytes,&rs_conditional_chart_search_progress::trace_charge_bytes
};
constexpr bool rs_conditional_chart_search_progress::* search_flags[]{
  &rs_conditional_chart_search_progress::selected_derivation_available,&rs_conditional_chart_search_progress::lower_bound_available,
  &rs_conditional_chart_search_progress::returned_identity,&rs_conditional_chart_search_progress::witness_verified,
  &rs_conditional_chart_search_progress::completed,&rs_conditional_chart_search_progress::optimal,
  &rs_conditional_chart_search_progress::improved,&rs_conditional_chart_search_progress::cancelled
};
constexpr uint64_t rs_score_metrics::* score_fields[]{
  &rs_score_metrics::nodes,&rs_score_metrics::edges,&rs_score_metrics::physical_leaves,&rs_score_metrics::logical_leaves,
  &rs_score_metrics::payloads,&rs_score_metrics::sites,&rs_score_metrics::classes,&rs_score_metrics::observation_entries,
  &rs_score_metrics::work,&rs_score_metrics::score,&rs_score_metrics::ua_score,&rs_score_metrics::row_scan_work,
  &rs_score_metrics::pattern_work,&rs_score_metrics::pattern_entries,&rs_score_metrics::pattern_probes,
  &rs_score_metrics::pattern_comparisons,&rs_score_metrics::pattern_scratch_bytes,&rs_score_metrics::row_prepare_work,
  &rs_score_metrics::row_active_entries,&rs_score_metrics::row_state_updates,&rs_score_metrics::row_sort_comparisons,
  &rs_score_metrics::row_peak_active,&rs_score_metrics::row_state_bytes,&rs_score_metrics::row_active_bytes,&rs_score_metrics::row_snapshot_bytes
};
constexpr bool rs_score_metrics::* score_flags[]{&rs_score_metrics::prepared,&rs_score_metrics::completed};
template<class T,size_t N,size_t F> bool metric_fields(wire& value,T& record,
    uint64_t T::*const (&fields)[N],bool T::*const (&flags)[F]) noexcept {
  for(auto field:fields)if(!value.number(record.*field))return false;
  for(auto flag:flags)if(!value.flag(record.*flag))return false;
  return true;
}
bool progress_payload(wire& value,rs_conditional_chart_session_metrics& progress) noexcept {
  if(!enumeration(value,progress.phase))return false;
  uint64_t* fields[]{&progress.work,&progress.admission_work,&progress.advances,&progress.prefixes_completed,&progress.retained_budget,
    &progress.initial.work,&progress.initial.compatibility_work,&progress.initial.plan_work,&progress.initial.projection_work,
    &progress.initial.seed_work,&progress.initial.root_bound_work,&progress.initial.control_work};
  for(auto* field:fields)if(!value.number(*field))return false;
  auto& search=progress.search;
  return enumeration(value,search.status)&&enumeration(value,search.outcome)&&enumeration(value,search.stop)&&
    metric_fields(value,search,search_fields,search_flags)&&enumeration(value,search.verification.status)&&
    enumeration(value,search.verification.resolution)&&metric_fields(value,search.verification,score_fields,score_flags)&&value.complete();
}
bool progress_boundary(const rs_conditional_chart_session_metrics& progress,
    const rs_chart_session_limits& limits,uint64_t ports,error& err) noexcept {
  const auto& s=progress.search;const auto& initial=progress.initial;
  uint64_t initial_work{},work=initial.work,total{};
  const uint64_t initial_phases[]{initial.compatibility_work,initial.plan_work,initial.projection_work,
    initial.seed_work,initial.root_bound_work,initial.control_work};
  for(auto n:initial_phases)
    if(!checked_add(initial_work,n,initial_work))return fail(err,errc::invalid_graph,0,"conditional chart initial work overflows");
  const uint64_t search_phases[]{s.setup_work,s.control_work,s.restore_work,s.bound_work,s.witness_work};
  for(auto n:search_phases)
    if(!checked_add(work,n,work))return fail(err,errc::invalid_graph,0,"conditional chart phase work overflows");
  if(!checked_add(work,progress.admission_work,total)||initial_work!=initial.work||work!=s.work||total!=progress.work||
     total>limits.family.kernel.work.max_work||progress.phase!=rs_chart_session_phase::paused||
     s.status!=rs_status::incomplete||s.outcome!=rs_scaffold_outcome::retained_incomplete||s.stop!=rs_chart_optimize_stop::none||
     s.stop_error.code!=errc::none||s.stop_error.offset||s.completed||s.optimal||s.cancelled||!s.witness_verified||
      s.verification.status!=rs_status::complete||!s.verification.prepared||!s.verification.completed||
      s.verification.score!=s.upper_bound||s.verification.ua_score>s.upper_bound||
      !s.lower_bound_available||s.lower_bound>=s.upper_bound||progress.retained_budget!=(s.improvements%2?2:1)||
     s.max_prefixes!=limits.max_prefixes||s.max_extra_witnesses!=limits.max_extra_witnesses||
     s.prefix_transactions>=s.max_prefixes||progress.prefixes_completed!=s.prefix_transactions||
     s.dp_attempts!=s.prefix_transactions||s.bounds_completed!=s.prefix_transactions||progress.advances>progress.prefixes_completed||
     s.witness_attempts>s.max_extra_witnesses||s.provisional_gains!=s.improvements||s.witness_attempts!=s.improvements||
     s.emission_attempts!=s.improvements||s.emissions_completed!=s.improvements||s.whole_score_attempts!=s.improvements||
     s.whole_scores_completed!=s.improvements||s.returned_identity!=(s.improvements==0)||s.improved!=(s.improvements!=0)||
     s.seed_emission_attempts!=1||s.seed_emissions_completed!=1||s.seed_score_attempts!=1||s.seed_scores_completed!=1||
     s.exact_leaves_completed>s.bounds_completed||s.improvements>s.exact_leaves_completed||s.pruned_prefixes>s.bounds_completed||
     s.max_prefix_depth>ports||(!s.prefix_transactions&&s.max_prefix_depth)||
     (!s.selected_derivation_available&&s.selected_derivation)||s.prefix_trace_rows||s.trace_copy_bytes||s.trace_capacity_bytes||s.trace_charge_bytes)
    return fail(err,errc::invalid_graph,0,"conditional chart archive is not a verified paused boundary");
  return true;
}
struct decoded_plan {
  buffer<rs_conditional_port_metrics> ports;
  buffer<uint64_t> offsets,members;
  explicit decoded_plan(memory_budget& query) noexcept:ports{query,true},offsets{query,true},members{query,true}{}
  conditional::saved_plan view() const noexcept {
    return {ports.data(),ports.size(),offsets.data(),members.data(),members.size()};
  }
};
bool match_expected_plan(const rs_fold& carrier,const rs_conditional_port_spec* expected,size_t count,
    const decoded_plan& decoded,const bank_binding& bank,memory_budget& query,persistence_meter& meter) noexcept {
  const auto invalid=[&](const char* text) noexcept {return fail(meter.err,errc::invalid_graph,0,text);};
  const auto take=[&]() noexcept {return meter.take(1,meter.report.structure_work);};
  if(count!=decoded.ports.size()||(count&&!expected))return invalid("conditional stream caller PLAN extent differs");
  for(size_t i=0;i<count;++i){
    if(!take())return false;
    const auto& spec=expected[i];const auto* node=carrier.node(spec.carrier_cut);
    if(!node||spec.carrier_cut==carrier.root()||node->logical_leaf!=none||
       (spec.role!=rs_conditional_port_role::mandatory&&spec.role!=rs_conditional_port_role::optional))
      return invalid("conditional stream caller PLAN clade or role is invalid");
    if(spec.role==rs_conditional_port_role::optional&&(spec.carrier_cut==bank.anchor||
       (bank.mode==larch3::rs_part_bank_mode::strict&&(spec.carrier_cut==bank.children[0]||spec.carrier_cut==bank.children[1]))))
      return invalid("conditional stream optional clade conflicts with BANK primary policy");
    for(size_t j=0;j<i;++j){if(!take())return false;
      if(expected[j].carrier_cut==spec.carrier_cut)return invalid("conditional stream caller PLAN repeats a clade");}
  }
  struct frame {uint64_t id{},parent{none};};
  buffer<frame> pending{query,true};
  const auto push=[&](frame value) noexcept {
    if(!take()||!pending.push(value,meter.err))return false;
    query.note_copy(sizeof(value));return true;
  };
  if(!push({carrier.root(),none}))return false;
  uint64_t preorder{},selected{};
  while(!pending.empty()){
    if(!take())return false;
    auto current=pending[pending.size()-1];pending.pop();
    const auto* node=carrier.node(current.id);if(!node)return invalid("conditional stream current carrier form is absent");
    for(size_t i=0;i<count;++i){
      if(!take())return false;
      if(expected[i].carrier_cut!=current.id)continue;
      if(selected>=decoded.ports.size())return invalid("conditional stream caller PLAN has extra clades");
      const auto& saved=decoded.ports[size_t(selected)];
      const auto depth=current.parent==none?uint64_t{1}:decoded.ports[size_t(current.parent)].depth+1;
      if(saved.ordinal!=selected||saved.carrier_preorder!=preorder||saved.role!=expected[i].role||
         saved.parent!=current.parent||saved.depth!=depth||saved.leaves!=node->clade.count||
         (current.parent!=none&&decoded.ports[size_t(current.parent)].role==rs_conditional_port_role::optional)||
         (saved.role==rs_conditional_port_role::optional&&current.parent==none))
        return invalid("conditional stream caller PLAN geometry differs");
      auto members=carrier.begin_clade(current.id);uint64_t logical{},seen{};
      while(carrier.next_clade(members,logical)){
        if(!take())return false;
        if(seen>=saved.leaves||decoded.members[size_t(decoded.offsets[size_t(selected)]+seen)]!=logical)
          return invalid("conditional stream caller PLAN members differ");
        ++seen;
      }
      if(seen!=saved.leaves)return invalid("conditional stream caller PLAN member count differs");
      current.parent=selected++;break;
    }
    ++preorder;
    if(node->logical_leaf!=none)continue;
    if(!take())return false;
    if(node->partition_count!=1)return invalid("conditional stream current carrier is not fixed binary");
    const auto* partition=carrier.partition(node->partitions_begin);
    if(!partition||partition->slot_count!=2)return invalid("conditional stream current carrier has no binary partition");
    uint64_t children[2]{};
    for(unsigned side=0;side<2;++side){
      if(!take())return false;
      const auto* slot=carrier.slot(partition->slots_begin+side);
      if(!slot||slot->alternative_count!=1)return invalid("conditional stream current carrier child is not fixed");
      children[side]=carrier.alternative(slot->alternatives_begin);
    }
    if(!push({children[1],current.parent})||!push({children[0],current.parent}))return false;
  }
  return selected==count||invalid("conditional stream caller PLAN contains unreachable clades");
}
bool decode_plan(wire& value,const conditional::configuration& config,uint64_t expected,
    uint64_t carrier_nodes,uint64_t logical_leaves,decoded_plan& decoded) noexcept {
  uint64_t count{},offset_count{};
  if(!value.number(count))return false;
  if(count!=expected||count>carrier_nodes||!checked_add(count,1,offset_count))
    return value.invalid("conditional chart saved plan extent differs");
  if(!fit_count<rs_conditional_port_metrics>(count,value.meter.err)||!fit_count<uint64_t>(offset_count,value.meter.err))return false;
  if(!decoded.ports.resize(size_t(count),value.meter.err)||!decoded.offsets.resize(size_t(offset_count),value.meter.err))return false;
  decoded.offsets[0]=0;
  for(uint64_t p=0;p<count;++p) {
    auto& row=decoded.ports[size_t(p)];uint64_t member_count{};
    if(!value.number(row.ordinal)||!value.number(row.carrier_preorder)||!enumeration(value,row.role)||!value.number(row.parent)||
       !value.number(row.depth)||!value.number(row.leaves)||!value.number(row.family_revision)||
       !value.number(row.compiled_revision)||!value.number(member_count))return false;
    if(row.ordinal!=p||row.carrier_preorder>=carrier_nodes||!row.depth||row.depth>count||
       row.leaves<=1||row.leaves>logical_leaves||row.leaves<config.band.min_leaves||row.leaves>config.band.max_leaves||
       member_count!=row.leaves||(row.parent!=none&&row.parent>=p)||
       (row.parent==none?row.depth!=1:row.depth!=decoded.ports[size_t(row.parent)].depth+1)||
       (row.role==rs_conditional_port_role::optional&&row.parent==none)||!row.family_revision||row.family_revision>config.number||
       !row.compiled_revision||row.compiled_revision>config.number||member_count>value.remaining()/8)
      return value.invalid("conditional chart saved plan row is invalid");
    uint64_t total{};
    if(!checked_add(decoded.members.size(),member_count,total))return value.invalid("conditional chart saved member extent overflows");
    if(!fit_count<uint64_t>(total,value.meter.err))return false;
    for(uint64_t m=0;m<member_count;++m) {
      uint64_t logical{};
      if(!value.number(logical))return false;
      if(logical>=logical_leaves||(m&&logical<=decoded.members[decoded.members.size()-1]))
        return value.invalid("conditional chart saved plan members are invalid");
      if(!decoded.members.push(logical,value.meter.err))return false;
    }
    decoded.offsets[size_t(p)+1]=decoded.members.size();
  }
  return value.complete();
}
bool match_plan(const conditional::builder_view& view,decoded_plan& decoded,persistence_meter& meter) noexcept {
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*view.model,owner,meter.err))return false;
  if(owner.owner.ports!=decoded.ports.size())
    return fail(meter.err,errc::invalid_graph,0,"conditional chart rebuilt plan extent differs");
  for(size_t p=0;p<decoded.ports.size();++p) {
    rs_conditional_port_metrics actual{};auto& saved=decoded.ports[p];
    if(!conditional::port(*view.model,p,actual,meter.err)||!meter.take(7,meter.report.structure_work))return false;
    if(actual.ordinal!=saved.ordinal||actual.carrier_preorder!=saved.carrier_preorder||actual.role!=saved.role||
       actual.parent!=saved.parent||actual.depth!=saved.depth||actual.leaves!=saved.leaves)
      return fail(meter.err,errc::invalid_graph,p,"conditional chart rebuilt marked plan differs");
    for(uint64_t m=0;m<saved.leaves;++m) {
      uint64_t logical{};
      if(!conditional::member(*view.model,p,m,logical,meter.err)||!meter.take(1,meter.report.structure_work))return false;
      if(logical!=decoded.members[size_t(decoded.offsets[p]+m)])
        return fail(meter.err,errc::invalid_graph,p,"conditional chart rebuilt plan members differ");
    }
    const auto family=saved.family_revision,compiled=saved.compiled_revision;
    saved=actual;saved.family_revision=family;saved.compiled_revision=compiled;
  }
  return true;
}
struct decoded_search {
  rs_conditional_chart_session_metrics progress{};
  buffer<conditional::frame> frames;
  buffer<rs_conditional_chart_choice> last,incumbent;
  explicit decoded_search(memory_budget& query) noexcept:frames{query,true},last{query,true},incumbent{query,true}{}
  conditional::saved_search view() const noexcept {
    return {progress,frames.data(),frames.size(),last.data(),last.size(),incumbent.data(),incumbent.size()};
  }
};
bool cursor_payload(wire& value,const conditional::builder_view& view,const conditional::frame* source,
    size_t source_count,buffer<conditional::frame>* decoded) noexcept {
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*view.model,owner,value.meter.err))return false;
  uint64_t count=source_count;
  if(!value.number(count))return false;
  if(!count||count>owner.owner.ports)
    return value.invalid("conditional chart saved active frame extent is invalid");
  if(!fit_count<conditional::frame>(count,value.meter.err))return false;
  if(value.reading&&(!decoded||!decoded->resize(size_t(count),value.meter.err)))return false;
  if(!value.reading&&!source)return value.invalid("conditional chart active frame storage is unavailable");
  uint64_t previous=none;
  for(uint64_t i=0;i<count;++i) {
    auto frame=value.reading?conditional::frame{}:source[size_t(i)];
    if(!value.number(frame.port)||!value.number(frame.chosen)||!value.number(frame.next)||
       !value.flag(frame.rank_available)||!value.number(frame.rank)||!value.flag(frame.identity))return false;
    rs_conditional_port_metrics port{};
    if(frame.port>=owner.owner.ports||(i&&frame.port<=previous)||(!frame.rank_available&&frame.rank))
      return value.invalid("conditional chart active frame identity is invalid");
    if(!conditional::port(*view.model,frame.port,port,value.meter.err))return false;
    if(i+1==count) {
      if(frame.chosen!=none||frame.next>=port.local_selectors)
        return value.invalid("conditional chart pending local cursor is invalid");
    } else if(frame.chosen>=port.local_selectors||frame.chosen==none||frame.next!=frame.chosen+1) {
      return value.invalid("conditional chart selected ancestor cursor is invalid");
    }
    if(value.reading)(*decoded)[size_t(i)]=frame;
    previous=frame.port;
  }
  return value.complete();
}
bool assignments_payload(wire& value,const conditional::builder_view& view,
    const rs_conditional_chart_choice* source,size_t source_count,buffer<rs_conditional_chart_choice>* decoded) noexcept {
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*view.model,owner,value.meter.err))return false;
  uint64_t count=source_count;
  if(!value.number(count))return false;
  if(count>owner.owner.ports)
    return value.invalid("conditional chart saved assignment extent is invalid");
  if(!fit_count<rs_conditional_chart_choice>(count,value.meter.err))return false;
  if(value.reading&&(!decoded||!decoded->resize(size_t(count),value.meter.err)))return false;
  if(!value.reading&&count&&!source)return value.invalid("conditional chart assignment storage is unavailable");
  uint64_t previous=none;
  for(uint64_t i=0;i<count;++i) {
    auto choice=value.reading?rs_conditional_chart_choice{}:source[size_t(i)];
    uint64_t local{};
    if(!value.reading&&!conditional::local_selector(*view.model,choice,local,value.meter.err))return false;
    if(!value.number(choice.port)||!value.number(local))return false;
    if(choice.port>=owner.owner.ports||(i&&choice.port<=previous))
      return value.invalid("conditional chart saved assignment order is invalid");
    if(value.reading) {
      if(!conditional::local_choice(*view.model,choice.port,local,choice,value.meter.err))return false;
      (*decoded)[size_t(i)]=choice;
    }
    previous=choice.port;
  }
  return true;
}
bool last_prefix_payload(wire& value,const conditional::builder_view& view,
    rs_conditional_chart_session_metrics& progress,const rs_conditional_chart_choice* source,size_t source_count,
    buffer<rs_conditional_chart_choice>* decoded) noexcept {
  auto& prefix=progress.last_prefix;
  if(!value.flag(prefix.present))return false;
  if(!prefix.present) {
    if(progress.prefixes_completed||prefix.depth||prefix.first||prefix.words||prefix.lower_bound||
       prefix.first_available||prefix.words_available||source_count)
      return value.invalid("conditional chart absent last-prefix fields are nonzero");
    return value.complete();
  }
  if(!progress.prefixes_completed)return value.invalid("conditional chart last prefix has no committed transaction");
  if(!assignments_payload(value,view,source,source_count,decoded)||
     !value.number(prefix.depth)||!value.flag(prefix.first_available)||!value.number(prefix.first)||
     !value.flag(prefix.words_available)||!value.number(prefix.words)||!value.number(prefix.lower_bound))return false;
  const auto count=value.reading?decoded->size():source_count;
  if(prefix.depth!=count||!count||(!prefix.first_available&&prefix.first)||
     (!prefix.words_available&&prefix.words)||(prefix.words_available&&!prefix.words))
    return value.invalid("conditional chart last-prefix interval is invalid");
  return value.complete();
}
bool incumbent_payload(wire& value,const conditional::builder_view& view,
    rs_conditional_chart_session_metrics& progress,const rs_conditional_chart_choice* source,size_t source_count,
    buffer<rs_conditional_chart_choice>* decoded) noexcept {
  auto role=progress.retained_budget;auto& search=progress.search;
  if(!value.number(role))return false;
  if(role!=progress.retained_budget)return value.invalid("conditional chart saved incumbent output role differs");
  if(!assignments_payload(value,view,source,source_count,decoded))return false;
  auto available=search.selected_derivation_available,identity=search.returned_identity;
  auto rank=search.selected_derivation,total=search.upper_bound,ua=search.verification.ua_score;
  if(!value.flag(available)||!value.number(rank)||!value.flag(identity)||!value.number(total)||!value.number(ua))return false;
  if(available!=search.selected_derivation_available||rank!=search.selected_derivation||identity!=search.returned_identity||
     total!=search.upper_bound||total!=search.verification.score||ua!=search.verification.ua_score||ua>total||(!available&&rank))
    return value.invalid("conditional chart saved incumbent metadata differs");
  return value.complete();
}
template<class State> struct staged_owner {
  State* value{};
  ~staged_owner(){State::discard(value);}
};
template<class Payload> bool save_archive(const char* path,memory_budget& io,persistence_meter& meter,
    const uint8_t (&magic)[8],const uint8_t (&ending)[8],uint64_t sections,Payload payload,uint64_t version=1) noexcept {
  native_save_metrics written{};native_detail::owned_native_file file{io};
  const bool completed=[&]() noexcept {
    native_detail::writer output{io,meter.err,written,file.output()};
    if(!meter.take(1,meter.report.structure_work)||!output.prepare()||!file.create(path,meter.err)||
       !output.attach())return false;
    wire value{meter,output};
    if(!value.bytes({magic,8},meter.report.structure_work)||!value.same(version)||!value.same(1)||!value.same(sections)||!payload(value))return false;
    ogi::io::binary_trailer trailer{};
    if(!meter.take(3,meter.report.structure_work))return false;
    if(ogi::io::make_binary_trailer(value.at(),value.transport.hash(),{ending,8},trailer)!=ogi::io::binary_cursor_error::none)
      return value.invalid("conditional chart archive trailer could not encode");
    byte_view tail{trailer.bytes,sizeof trailer.bytes};
    if(!value.raw(tail)||!output.finish()||!meter.take(0,meter.report.io_work)||!file.publish_no_replace(meter.err))return false;
    meter.report.completed=meter.report.published=true;return true;
  }();
  // The writer has retired its descriptor before existing path cleanup runs.
  // Read cleanup observations from the still-live owner, including failures.
  file.cancel();
  meter.report.temporary_created=file.temporary_created();meter.report.temporary_cleaned=file.temporary_cleaned();
  meter.report.bytes=written.encoded_bytes;return completed;
}
} // namespace

bool rs_conditional_chart_builder::checkpoint(const char* path,memory_budget& io,rs_chart_persistence_limits limits,
    rs_conditional_chart_persistence_metrics& report,error& err) const noexcept {
  return conditional::configuration_access::checkpoint_archive(*this,path,io,limits,report,err);
}
bool conditional::configuration_access::checkpoint_archive(const rs_conditional_chart_builder& owner,
    const char* path,memory_budget& io,rs_chart_persistence_limits limits,
    rs_conditional_chart_persistence_metrics& report,error& err,const bank_binding* bank,const accumulation_state* stream) noexcept {
  using state=rs_conditional_chart_builder::state;const auto* state_=owner.state_;
  if(bool(bank)!=bool(stream))return fail(err,errc::invalid_graph,0,"conditional accumulation codec binding is incomplete");
  if(stream&&!stream->configured)return fail(err,errc::unsupported,0,"conditional accumulation stream is not configured");
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional chart builder is unavailable");
  if(!valid_path(path,err))return false;
  conditional::builder_view view{};
  if(!state::io_view(*state_,view,err))return false;
  if(view.model&&conditional::local_model(*view.model))
    return fail(err,errc::unsupported,0,"local conditional language requires its additive local-domain archive");
  if(!view.model||!view.source_count||view.source_count>65||!view.ordered||!view.aliases)
    return fail(err,errc::invalid_graph,0,"conditional chart builder snapshot is unavailable");
  const memory_budget* roles[]{&state_->domain,&io};
  if(!conditional::io_sources(*view.ordered[0],view.ordered+1,view.source_count-1,roles,2,err)||
     conditional::uses_budget(*view.model,&io))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"conditional chart checkpoint IO aliases owned backing");
  report={};report.attempted=true;copy_observer copies{report,io,&state_->domain};persistence_meter meter{limits,report,err};
  if(!conditional::describe(*view.model,report.builder,err))return false;
  auto config=view.config;auto ports=report.builder.owner.ports;uint64_t aliases[65]{};
  for(size_t i=0;i<view.source_count;++i)aliases[i]=view.aliases[i];
  io.note_copy(view.source_count*sizeof(uint64_t));
  auto sampled=stream?*stream:accumulation_state{};
  const auto payload=[&](wire& value) noexcept {
    return section(value,1,[&](wire& c) noexcept {return configuration_payload(c,config,ports,false)&&c.complete();})&&
      section(value,2,[&](wire& c) noexcept {return identity_payload(c,view.ordered,view.source_count,aliases,!stream);})&&
      section(value,3,[&](wire& c) noexcept {return plan_payload(c,view,nullptr);})&&
      section(value,4,[&](wire& c) noexcept {return grammar_payload(c,view,nullptr);})&&
      (!stream||section(value,5,[&](wire& c) noexcept {return accumulation_payload(c,view,*bank,sampled);}));
  };
  if(stream)return save_archive(path,io,meter,accumulation_magic,accumulation_ending,5,payload);
  return save_archive(path,io,meter,compact_builder_magic,compact_builder_ending,4,payload,2);
}

bool rs_conditional_chart_builder::restore(const rs_fold& carrier,const rs_fold* const* donors,size_t count,
    const rs_conditional_port_spec* expected,size_t expected_count,rs_chart_band band,const char* path,
    memory_budget& domain,memory_budget& query,memory_budget& io,rs_chart_persistence_limits limits,
    rs_conditional_chart_persistence_metrics& report,error& err) noexcept {
  return conditional::configuration_access::restore_archive(*this,carrier,donors,count,expected,expected_count,band,path,
    domain,query,io,limits,report,err);
}
bool conditional::configuration_access::restore_archive(rs_conditional_chart_builder& owner,const rs_fold& carrier,
    const rs_fold* const* donors,size_t count,const rs_conditional_port_spec* expected,size_t expected_count,
    rs_chart_band band,const char* path,memory_budget& domain,memory_budget& query,memory_budget& io,
    rs_chart_persistence_limits limits,rs_conditional_chart_persistence_metrics& report,error& err,
    const bank_binding* bank,accumulation_state* stream,const rs_part_family_limits* current_ceiling,
    uint64_t proposal_output_limit) noexcept {
  using state=rs_conditional_chart_builder::state;
  if(bool(bank)!=bool(stream)||bool(stream)!=bool(current_ceiling))
    return fail(err,errc::invalid_graph,0,"conditional accumulation codec binding is incomplete");
  const auto* state_=owner.state_;
  if(state_)return fail(err,errc::invalid_graph,0,"conditional chart restore needs an empty builder");
  if(!valid_path(path,err))return false;
  if(count>64||(count&&!donors)||(expected_count&&!expected)||!band.min_leaves||band.min_leaves>band.max_leaves||
     expected_count>carrier.node_count())return fail(err,errc::invalid_graph,0,"conditional chart restore source or plan span is invalid");
  const memory_budget* roles[]{&domain,&query,&io};
  if(!conditional::io_sources(carrier,donors,count,roles,3,err))return false;
  report={};report.attempted=true;copy_observer copies{report,io,&domain,&query};persistence_meter meter{limits,report,err};
  staged_owner<state> staged;rs_conditional_chart_metrics completed{};accumulation_state sampled{};
  const bool prepared=[&]() noexcept {
    archive_input input;byte_view sections[5]{};
    if(!input.open(path,io,meter,stream?136:120))return false;
    bool compact{};
    if(stream){if(!decode_sections(input,sections,accumulation_magic,accumulation_ending,meter))return false;}
    else{
      const auto mapped=input.file.view();
      compact=mapped.count>=sizeof(compact_builder_magic)&&!memcmp(mapped.data,compact_builder_magic,sizeof(compact_builder_magic));
      byte_view old[4]{};
      if(compact){if(!decode_sections(input,old,compact_builder_magic,compact_builder_ending,meter,2))return false;}
      else if(!decode_sections(input,old,builder_magic,builder_ending,meter))return false;
      for(size_t i=0;i<4;++i)sections[i]=old[i];
    }
    conditional::configuration config{};uint64_t ports{};wire configuration{meter,sections[0]};
    if(!configuration_payload(configuration,config,ports,false)||!configuration.complete())return false;
    if(config.donors!=count||ports!=expected_count||config.band.min_leaves!=band.min_leaves||config.band.max_leaves!=band.max_leaves||
       config.domain_limit!=domain.limit())return fail(err,errc::invalid_graph,0,"conditional chart saved roster, plan, band or domain limit differs");
    const rs_fold* ordered[65]{};ordered[0]=&carrier;for(size_t i=0;i<count;++i)ordered[i+1]=donors[i];
    uint64_t aliases[65]{};wire identity{meter,sections[1]};
    if(!identity_payload(identity,ordered,count+1,aliases,compact))return false;
    report.snapshot_matched=true;
    decoded_plan plan{query};wire marked{meter,sections[2]};
    if(!decode_plan(marked,config,ports,carrier.node_count(),carrier.observations().leaf_count(),plan))return false;
    if(stream){conditional::builder_view matched{nullptr,config,ordered,aliases,count+1};wire continuation{meter,sections[4]};
      if(!accumulation_payload(continuation,matched,*bank,sampled))return false;
      const auto fits=[&](const rs_part_family_limits& policy) noexcept {
        return policy.kernel.work.max_work<=current_ceiling->kernel.work.max_work&&
          policy.kernel.max_classes<=current_ceiling->kernel.max_classes&&policy.kernel.tile_classes<=current_ceiling->kernel.tile_classes&&
          policy.max_sources<=current_ceiling->max_sources&&policy.max_options<=current_ceiling->max_options&&
          policy.max_derivations<=current_ceiling->max_derivations;
      };
      const rs_part_family_limits frozen{{.work={sampled.max_work},.max_classes=sampled.max_classes,.tile_classes=sampled.tile_classes},
        sampled.max_sources,sampled.max_options,sampled.max_derivations};
      if(!fits(config.limits)||!fits(frozen)||sampled.query_limit_bytes!=query.limit()||
         sampled.proposal_output_limit_bytes!=proposal_output_limit)
        return fail(err,errc::resource_limit,0,"conditional accumulation saved caps or byte roles differ from this workspace");
      if(!match_expected_plan(carrier,expected,expected_count,plan,*bank,query,meter))return false;
    }
    const auto saved_plan=plan.view();
    if(!state::prepare_restore(carrier,donors,count,expected,expected_count,band,aliases,saved_plan,config,
         domain,query,limits,staged.value,report,err))return false;
    conditional::builder_view rebuilt{};
    if(!staged.value||!state::io_view(*staged.value,rebuilt,err)||!match_plan(rebuilt,plan,meter))return false;
    conditional::saved_lineage lineage{config.initial_donors,config.number,0,plan.ports.data(),plan.ports.size()};
    wire grammar{meter,sections[3]};
    if(!grammar_payload(grammar,rebuilt,&lineage,config.number)||!state::restore_lineage(*staged.value,lineage,err)||
       !state::io_view(*staged.value,rebuilt,err)||!conditional::describe(*rebuilt.model,completed,err))return false;
    if(stream&&!accumulation_valid(rebuilt,*bank,sampled,meter))return false;
    if(!meter.take(0,report.structure_work)||!input.finish(err))return false;
    for(auto& span:sections)span={};
    return true;
  }();
  // Decoded/query/mapping borrows are gone before this final publication.
  if(!prepared||!meter.take(0,report.structure_work))return false;
  owner.state_=staged.value;owner.memory_=&domain;staged.value=nullptr;if(stream)*stream=sampled;
  report.builder=completed;report.completed=report.restored=report.published=true;return true;
}

bool rs_conditional_chart_session::checkpoint(const char* path,memory_budget& io,rs_chart_persistence_limits limits,
    rs_conditional_chart_persistence_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"conditional chart session is unavailable");
  if(!valid_path(path,err))return false;
  conditional::session_view view{};
  if(!state::io_view(*state_,view,err))return false;
  const auto& builder=view.builder;
  if(builder.model&&conditional::local_model(*builder.model))
    return fail(err,errc::unsupported,0,"local conditional search has no legacy source-roster archive");
  if(!builder.model||!builder.source_count||builder.source_count>65||!builder.ordered||!builder.aliases)
    return fail(err,errc::invalid_graph,0,"conditional chart session source snapshot is unavailable");
  const memory_budget* roles[]{&state_->primary,&state_->alternate,&state_->domain,&state_->query,&io};
  if(!conditional::io_sources(*builder.ordered[0],builder.ordered+1,builder.source_count-1,roles,5,err)||
     conditional::uses_budget(*builder.model,&io))
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"conditional chart checkpoint IO aliases owned backing");
  rs_conditional_chart_metrics owner{};
  if(!conditional::describe(*builder.model,owner,err)||!progress_boundary(view.progress,view.limits,owner.owner.ports,err))return false;
  report={};report.attempted=true;report.session=view.progress;
  copy_observer copies{report,io,&state_->domain,&state_->query,&state_->primary,&state_->alternate};persistence_meter meter{limits,report,err};
  session_configuration config{builder.config,view.output,view.limits,owner.owner.ports,
    view.primary_limit,view.alternate_limit,view.domain_limit,view.query_limit};
  uint64_t aliases[65]{};for(size_t i=0;i<builder.source_count;++i)aliases[i]=builder.aliases[i];
  auto progress=view.progress;io.note_copy(builder.source_count*sizeof(uint64_t)+sizeof(progress));
  return save_archive(path,io,meter,session_magic,session_ending,8,[&](wire& value) noexcept {
    return section(value,1,[&](wire& c) noexcept {return session_configuration_payload(c,config);})&&
      section(value,2,[&](wire& c) noexcept {return identity_payload(c,builder.ordered,builder.source_count,aliases);})&&
      section(value,3,[&](wire& c) noexcept {return plan_payload(c,builder,nullptr);})&&
      section(value,4,[&](wire& c) noexcept {return grammar_payload(c,builder,nullptr);})&&
      section(value,5,[&](wire& c) noexcept {return progress_payload(c,progress);})&&
      section(value,6,[&](wire& c) noexcept {return cursor_payload(c,builder,view.frames,view.frame_count,nullptr);})&&
      section(value,7,[&](wire& c) noexcept {return last_prefix_payload(c,builder,progress,view.last,view.last_count,nullptr);})&&
      section(value,8,[&](wire& c) noexcept {return incumbent_payload(c,builder,progress,view.incumbent,view.incumbent_count,nullptr);});
  });
}

bool rs_conditional_chart_session::restore(const rs_fold& carrier,const rs_fold* const* donors,size_t count,
    const rs_conditional_port_spec* expected,size_t expected_count,rs_chart_band band,const char* path,
    const load_options& primary,memory_budget& alternate,memory_budget& domain,memory_budget& query,memory_budget& io,
    rs_chart_persistence_limits limits,rs_conditional_chart_persistence_metrics& report,error& err) noexcept {
  if(state_)return fail(err,errc::invalid_graph,0,"conditional chart restore needs an empty session");
  if(!valid_path(path,err))return false;
  if(!primary.memory||count>64||(count&&!donors)||(expected_count&&!expected)||expected_count>carrier.node_count()||
     !band.min_leaves||band.min_leaves>band.max_leaves)
    return fail(err,errc::invalid_graph,0,"conditional chart session restore source, plan or budget is invalid");
  if(primary.root_boundary.storage||primary.root_boundary.genome.id||primary.root_boundary.genome.count)
    return fail(err,errc::unsupported,0,"conditional chart restore keeps ordinary reference UA");
  const memory_budget* roles[]{primary.memory,&alternate,&domain,&query,&io};
  if(!conditional::io_sources(carrier,donors,count,roles,5,err))return false;
  report={};report.attempted=true;copy_observer copies{report,io,&domain,&query,primary.memory,&alternate};persistence_meter meter{limits,report,err};
  staged_owner<state> staged;rs_conditional_chart_session_metrics completed{};
  const bool prepared=[&]() noexcept {
    archive_input input;byte_view sections[8]{};
    if(!input.open(path,io,meter,184)||!decode_sections(input,sections,session_magic,session_ending,meter))return false;
    session_configuration config{};wire configuration{meter,sections[0]};
    if(!session_configuration_payload(configuration,config))return false;
    if(config.builder.donors!=count||config.ports!=expected_count||config.builder.band.min_leaves!=band.min_leaves||
       config.builder.band.max_leaves!=band.max_leaves||config.primary!=primary.memory->limit()||config.alternate!=alternate.limit()||
       config.domain!=domain.limit()||config.query!=query.limit()||config.output.storage!=primary.storage||
       config.output.force_hash_collisions!=primary.force_hash_collisions||config.output.max_nodes!=primary.max_nodes||config.output.max_edges!=primary.max_edges)
      return fail(err,errc::invalid_graph,0,"conditional chart saved source, plan or output limits differ");
    config.builder.domain_limit=domain.limit();
    decoded_search saved{query};wire progress{meter,sections[4]};
    if(!progress_payload(progress,saved.progress)||!progress_boundary(saved.progress,config.limits,config.ports,err))return false;
    saved.progress.version=config.builder.number;
    const rs_fold* ordered[65]{};ordered[0]=&carrier;for(size_t i=0;i<count;++i)ordered[i+1]=donors[i];
    uint64_t aliases[65]{};wire identity{meter,sections[1]};
    if(!identity_payload(identity,ordered,count+1,aliases))return false;
    report.snapshot_matched=true;
    decoded_plan plan{query};wire marked{meter,sections[2]};
    if(!decode_plan(marked,config.builder,config.ports,carrier.node_count(),carrier.observations().leaf_count(),plan))return false;
    const auto saved_plan=plan.view();
    if(!state::prepare_restore(carrier,donors,count,expected,expected_count,band,aliases,saved_plan,config.builder,primary,
         alternate,domain,query,config.limits,limits,staged.value,report,err))return false;
    conditional::session_view rebuilt{};
    if(!staged.value||!state::io_view(*staged.value,rebuilt,err)||!match_plan(rebuilt.builder,plan,meter))return false;
    conditional::saved_lineage lineage{config.builder.initial_donors,config.builder.number,0,plan.ports.data(),plan.ports.size()};
    wire grammar{meter,sections[3]};
    if(!grammar_payload(grammar,rebuilt.builder,&lineage,config.builder.number)||!state::restore_lineage(*staged.value,lineage,err)||
       !state::io_view(*staged.value,rebuilt,err))return false;
    rs_conditional_chart_metrics owner{};
    if(!conditional::describe(*rebuilt.builder.model,owner,err))return false;
    saved.progress.active_words=owner.active_words;saved.progress.active_words_available=owner.active_words_available;
    wire cursor{meter,sections[5]},last{meter,sections[6]},incumbent{meter,sections[7]};
    if(!cursor_payload(cursor,rebuilt.builder,nullptr,0,&saved.frames)||
       !last_prefix_payload(last,rebuilt.builder,saved.progress,nullptr,0,&saved.last)||
       !incumbent_payload(incumbent,rebuilt.builder,saved.progress,nullptr,0,&saved.incumbent))return false;
    saved.progress.next_port=saved.frames[saved.frames.size()-1].port;
    saved.progress.next_local_selector=saved.frames[saved.frames.size()-1].next;
    const auto history=saved.view();
    if(!state::restore_history(*staged.value,history,limits,report,err)||!state::io_view(*staged.value,rebuilt,err)||
       !meter.take(0,report.structure_work)||!input.finish(err))return false;
    completed=rebuilt.progress;
    for(auto& span:sections)span={};
    return true;
  }();
  // The helper copies retained state; all decoded QUERY and file borrows have
  // retired before this nonfallible commit into the fresh receiver.
  if(!prepared||!meter.take(0,report.structure_work))return false;
  state_=staged.value;memory_=&domain;staged.value=nullptr;
  report.session=completed;report.completed=report.restored=report.published=true;return true;
}
} // namespace ogi_phylo
