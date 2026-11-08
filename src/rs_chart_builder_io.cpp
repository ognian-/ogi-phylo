#include "rs_chart_builder_internal.hpp"
#include "rs_chart_identity_internal.hpp"
#include "rs_fold_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/binary_cursor.hpp>
#include <ogi/io/bounded_readonly_mapping.hpp>
#include <ogi/fnv1a.hpp>

namespace ogi_phylo {
namespace {
constexpr uint64_t none=__UINT64_MAX__;
constexpr uint8_t magic[8]{'L','3','C','B','L','D','1',0},ending[8]{'L','3','C','B','E','N','D',0};
struct io_meter {
  const rs_chart_persistence_limits& limits;rs_chart_builder_persistence_metrics& report;error& err;
  bool absorb(uint64_t count,uint64_t& phase) noexcept {
    if(report.work>limits.work.max_work||count>limits.work.max_work-report.work)
      return fail(err,errc::resource_limit,report.work,"retained chart persistence work cap reached");
    report.work+=count;phase+=count;return true;
  }
  bool take(uint64_t count,uint64_t& phase) noexcept {
    if(limits.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"retained chart persistence cancelled");
    }
    return absorb(count,phase);
  }
};
struct io_wire {
  io_meter& meter;bool reading{},measuring{};ogi::io::binary_cursor transport;
  static bool sink(void* context,ogi::span<const ogi::uint8_t> bytes) noexcept {
    return static_cast<native_detail::writer*>(context)->raw({bytes.data,size_t(bytes.count)});
  }
  explicit io_wire(io_meter& m) noexcept:meter{m},measuring{true},transport{ogi::io::binary_cursor_mode::measure,m.limits.max_bytes}{}
  io_wire(io_meter& m,native_detail::writer& output) noexcept
    :meter{m},transport{ogi::io::binary_cursor_mode::write,m.limits.max_bytes,{&output,sink}}{}
  io_wire(io_meter& m,byte_view input) noexcept
    :meter{m},reading{true},transport{{input.data,input.size,input.offset},m.limits.max_bytes}{}
  uint64_t at() const noexcept {return transport.position();}
  bool checked(ogi::io::binary_cursor_error result) noexcept {
    using problem=ogi::io::binary_cursor_error;
    if(result==problem::none)return true;
    if(result==problem::sink)return false;
    if(result==problem::limit)return fail(meter.err,errc::resource_limit,transport.offset(),"retained chart manifest byte cap reached");
    return fail(meter.err,errc::malformed,transport.offset(),"retained chart manifest extent is invalid");
  }
  bool raw(byte_view& value) noexcept {
    if(!checked(transport.preflight(value.size)))return false;
    if(!measuring&&!meter.take(value.size,meter.report.io_work))return false;
    ogi::io::binary_slice bytes{value.data,value.size,value.offset};if(!checked(transport.raw(bytes)))return false;
    if(reading)value={bytes.data,bytes.size,bytes.offset};
    else if(!measuring)meter.report.bytes=at();
    return true;
  }
  bool number(uint64_t& value,uint64_t& phase) noexcept {
    if(!meter.take(1,phase)||!checked(transport.preflight(8)))return false;
    if(!measuring&&!meter.take(8,meter.report.io_work))return false;
    if(!checked(transport.fixed64(value)))return false;
    if(!reading&&!measuring)meter.report.bytes=at();
    return true;
  }
  bool same(uint64_t expected,uint64_t& phase) noexcept {
    auto value=expected;if(!number(value,phase))return false;
    return value==expected||fail(meter.err,errc::malformed,transport.offset()-8,"retained chart manifest exact field differs");
  }
  bool bytes(byte_view expected,uint64_t& phase) noexcept {
    if(!meter.take(measuring?1:expected.size,phase))return false;
    auto value=expected;if(!raw(value))return false;
    return !reading||!expected.size||!memcmp(value.data,expected.data,expected.size)||
      fail(meter.err,errc::malformed,transport.offset()-expected.size,"retained chart manifest identity bytes differ");
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>meter.limits.max_record_bytes)return fail(meter.err,errc::resource_limit,at(),"retained chart name cap reached");
    return same(expected.size,meter.report.identity_work)&&bytes(expected,meter.report.identity_work);
  }
  bool complete() noexcept {return checked(transport.complete());}
  bool skip(uint64_t count,byte_view& output) noexcept {
    ogi::io::binary_slice bytes{};if(!checked(transport.skip(count,bytes)))return false;
    output={bytes.data,bytes.size,bytes.offset};return true;
  }
};
rs_chart_identity_detail::codec identity_binding(io_wire& wire) noexcept {
  return {&wire,&wire.meter.err,
    [](void* p,uint64_t& value) noexcept {auto& c=*static_cast<io_wire*>(p);return c.number(value,c.meter.report.identity_work);},
    [](void* p,uint64_t value) noexcept {auto& c=*static_cast<io_wire*>(p);return c.same(value,c.meter.report.identity_work);},
    [](void* p,byte_view value) noexcept {auto& c=*static_cast<io_wire*>(p);return c.bytes(value,c.meter.report.identity_work);},
    [](void* p,byte_view value) noexcept {return static_cast<io_wire*>(p)->named(value);},
    [](void* p,uint64_t count) noexcept {auto& c=*static_cast<io_wire*>(p);return c.meter.take(count,c.meter.report.identity_work);},
    [](void* p) noexcept {return static_cast<io_wire*>(p)->complete();}};
}
struct copy_observer {
  rs_chart_builder_persistence_metrics& report;memory_budget* owners[3]{};uint64_t before[3]{};
  copy_observer(rs_chart_builder_persistence_metrics& r,memory_budget& a,memory_budget* b=nullptr,memory_budget* c=nullptr) noexcept
    :report{r},owners{&a,b,c}{for(unsigned i=0;i<3;++i)if(owners[i])before[i]=owners[i]->tracked_copy_bytes();}
  ~copy_observer(){
    uint64_t copies{};for(unsigned i=0;i<3;++i)if(owners[i]){
      const auto actual=owners[i]->tracked_copy_bytes()-before[i];copies=actual>none-copies?none:copies+actual;}
    report.copy_bytes=copies;report.io_peak_bytes=owners[0]->peak();
  }
};
bool path_valid(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::malformed,0,"retained chart manifest needs a plain file path");
}
template<class Payload> bool section(io_wire& output,uint64_t tag,Payload payload) noexcept {
  io_wire measure{output.meter};if(!payload(measure))return false;
  auto length=measure.at();if(length>output.meter.limits.max_record_bytes)
    return fail(output.meter.err,errc::resource_limit,tag,"retained chart manifest section cap reached");
  if(!output.same(tag,output.meter.report.structure_work)||!output.number(length,output.meter.report.structure_work))return false;
  const auto start=output.at();return payload(output)&&(output.at()-start==length||
    fail(output.meter.err,errc::invalid_graph,tag,"retained chart manifest measured extent changed"));
}
bool config_payload(io_wire& wire,rs_chart_builder_detail::configuration& cfg,uint64_t& ports) noexcept {
  uint64_t values[]{cfg.number,cfg.initial_donors,cfg.donors,cfg.band.min_leaves,cfg.band.max_leaves,
    cfg.limits.kernel.work.max_work,cfg.limits.kernel.max_classes,cfg.limits.kernel.tile_classes,
    cfg.limits.max_sources,cfg.limits.max_options,cfg.limits.max_derivations,ports,cfg.domain_limit};
  for(auto& value:values)if(!wire.number(value,wire.meter.report.structure_work))return false;
  if(wire.reading){
    cfg.number=values[0];cfg.initial_donors=values[1];cfg.donors=values[2];cfg.band={values[3],values[4]};
    cfg.limits.kernel.work.max_work=values[5];cfg.limits.kernel.max_classes=values[6];cfg.limits.kernel.tile_classes=values[7];
    cfg.limits.max_sources=values[8];cfg.limits.max_options=values[9];cfg.limits.max_derivations=values[10];ports=values[11];cfg.domain_limit=values[12];
  }
  if(!cfg.initial_donors||cfg.initial_donors>cfg.donors||cfg.donors>64||cfg.donors>cfg.limits.max_sources||
     cfg.number!=1+cfg.donors-cfg.initial_donors||!cfg.band.min_leaves||cfg.band.min_leaves>cfg.band.max_leaves||
     cfg.limits.kernel.work.max_work<2||!cfg.limits.kernel.max_classes||!cfg.domain_limit||
     !cfg.limits.kernel.tile_classes||!cfg.limits.max_sources||cfg.limits.max_sources>64||
     !cfg.limits.max_options||cfg.limits.max_options>64||!cfg.limits.max_derivations||cfg.limits.max_derivations>100000)
    return fail(wire.meter.err,errc::malformed,wire.at(),"retained chart manifest configuration is invalid");
  return wire.complete();
}
bool ports_payload(io_wire& wire,const rs_chart_builder_detail::version& version,rs_chart_builder_port_metrics* decoded) noexcept {
  rs_chart_builder_metrics metrics{};rs_chart_builder_detail::describe(version,metrics);
  if(!wire.same(metrics.ports,wire.meter.report.structure_work))return false;
  const rs_fold* const* sources{};const uint64_t* aliases{};size_t count{};
  rs_chart_builder_detail::roster(version,sources,aliases,count);(void)aliases;(void)count;
  for(uint64_t p=0;p<metrics.ports;++p){
    rs_chart_builder_port_metrics row{};if(!rs_chart_builder_detail::port(version,p,row,wire.meter.err))return false;
    const uint64_t values[]{row.ordinal,row.carrier_cut,row.parent,row.depth,row.leaves,row.partitions,row.options,row.derivations};
    for(auto value:values)if(!wire.same(value,wire.meter.report.structure_work))return false;
    if(!wire.number(row.family_revision,wire.meter.report.structure_work)||!wire.number(row.compiled_revision,wire.meter.report.structure_work))return false;
    if(decoded)decoded[size_t(p)]=row;
    const auto* node=sources[0]->node(row.carrier_cut);if(!node)return fail(wire.meter.err,errc::invalid_graph,p,"retained chart manifest lost a port");
    if(!wire.same(node->clade.count,wire.meter.report.structure_work))return false;
    auto members=sources[0]->begin_clade(row.carrier_cut);uint64_t rank{},seen{};
    while(sources[0]->next_clade(members,rank)){
      if(!wire.meter.take(1,wire.meter.report.structure_work)||!wire.same(rank,wire.meter.report.structure_work))return false;
      ++seen;
    }
    if(seen!=node->clade.count)return fail(wire.meter.err,errc::invalid_graph,p,"retained chart manifest members differ");
  }
  return wire.complete();
}
bool shapes_payload(io_wire& wire,const rs_chart_builder_detail::version& version) noexcept {
  rs_chart_builder_metrics metrics{};rs_chart_builder_detail::describe(version,metrics);
  const uint64_t shape[]{metrics.compiled_nodes,metrics.compiled_partitions,metrics.compiled_slots,metrics.compiled_alternatives};
  for(auto count:shape)if(!wire.same(count,wire.meter.report.structure_work))return false;
  if(!wire.same(metrics.ports+1,wire.meter.report.structure_work))return false;
  for(uint64_t p=0;p<=metrics.ports;++p){
    uint64_t local[4]{};if(!rs_chart_builder_detail::fragment(version,p,local,wire.meter.err))return false;
    for(auto count:local)if(!wire.same(count,wire.meter.report.structure_work))return false;
  }
  return wire.complete();
}
struct archive_input {
  ogi::io::bounded_readonly_mapping file;
  memory_budget& io;
  explicit archive_input(memory_budget& memory) noexcept:io{memory}{}
  bool failure(error& err) const noexcept {
    using problem=ogi::io::readonly_mapping_error;
    const auto result=file.failure();
    switch(result.code) {
      case problem::progress:case problem::charge:return false;
      case problem::invalid_file:return fail(err,errc::malformed,0,"retained chart restore needs a plain regular file");
      case problem::byte_limit:case problem::address_space:
        return fail(err,errc::resource_limit,file.status().bytes,"retained chart manifest byte cap reached");
      case problem::truncated:return fail(err,errc::malformed,0,"retained chart manifest is truncated");
      case problem::file:
        switch(result.operation) {
          case ogi::io::owned_readonly_file_operation::inspect:
            return fail(err,errc::io,0,"cannot inspect retained chart manifest");
          case ogi::io::owned_readonly_file_operation::map:
            return fail(err,errc::io,0,"cannot map retained chart manifest");
          default:break;
        }
        break;
      default:break;
    }
    return fail(err,errc::io,0,"cannot open retained chart manifest");
  }
  bool open(const char* path,io_meter& meter) noexcept {
    struct request {memory_budget& io;io_meter& meter;} context{io,meter};
    const auto result=file.open(path,{120,meter.limits.max_bytes},{&context,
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
    if(file.finish()!=ogi::io::readonly_mapping_error::none)return fail(err,errc::io,0,"cannot retire retained chart manifest mapping or descriptor");
    return true;
  }
};
bool decode_sections(archive_input& input,byte_view (&sections)[4],io_meter& meter) noexcept {
  const auto mapped=input.file.view();ogi::io::binary_frame frame{};
  if(!meter.take(24,meter.report.io_work))return false;
  if(ogi::io::inspect_binary_trailer({mapped.data,mapped.count,0},{ending,8},frame)!=ogi::io::binary_cursor_error::none)
    return fail(meter.err,errc::malformed,mapped.count-24,"retained chart manifest trailer differs");
  uint64_t hash=ogi::fnv1a_init();
  for(size_t at=0;at<frame.body.size;){
    const auto count=frame.body.size-at<size_t(4096)?frame.body.size-at:size_t(4096);
    if(!meter.take(count,meter.report.io_work))return false;
    hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(frame.body.data+at),count);at+=count;
  }
  if(hash!=frame.expected_hash)return fail(meter.err,errc::malformed,frame.body.size,"retained chart manifest integrity differs");
  meter.report.integrity_checked=true;io_wire wire{meter,{frame.body.data,frame.body.size,frame.body.offset}};
  if(!wire.bytes({magic,8},meter.report.structure_work)||!wire.same(1,meter.report.structure_work)||
     !wire.same(1,meter.report.structure_work)||!wire.same(4,meter.report.structure_work))return false;
  for(uint64_t tag=1;tag<=4;++tag){uint64_t length{};
    if(!wire.same(tag,meter.report.structure_work)||!wire.number(length,meter.report.structure_work))return false;
    if(length>meter.limits.max_record_bytes)return fail(meter.err,errc::resource_limit,tag,"retained chart manifest record cap reached");
    if(!wire.skip(length,sections[tag-1]))return false;
  }
  return wire.complete();
}
}

bool rs_chart_builder::checkpoint(const char* path,memory_budget& io,rs_chart_persistence_limits limits,
    rs_chart_builder_persistence_metrics& report,error& err) const noexcept {
  if(!state_)return fail(err,errc::invalid_graph,0,"retained chart builder is unavailable");
  if(!path_valid(path,err))return false;
  if(&io==&state_->domain)return fail(err,errc::invalid_graph,0,"retained chart persistence needs private IO storage");
  const rs_fold* const* sources{};const uint64_t* aliases{};size_t count{};
  rs_chart_builder_detail::roster(*state_->current,sources,aliases,count);
  for(size_t i=0;i<count;++i)
    if(&io==sources[i]->storage_->memory_||&io==sources[i]->storage_->observation_owner_->memory_)
      return fail(err,errc::invalid_graph,0,"retained chart persistence IO aliases a source backing");
  report={};report.attempted=true;rs_chart_builder_detail::describe(*state_->current,report.builder);
  copy_observer copies{report,io};io_meter meter{limits,report,err};
  auto cfg=rs_chart_builder_detail::config(*state_->current);auto ports=report.builder.ports;
  uint64_t saved_aliases[65]{};
  for(size_t i=0;i<count;++i)saved_aliases[i]=aliases[i];
  io.note_copy(count*sizeof(uint64_t));
  if(!meter.take(0,report.structure_work))return false;
  native_detail::owned_native_file file{io};native_save_metrics metrics{};native_detail::writer output{io,err,metrics,file.output()};
  if(!output.prepare()||!file.create(path,err)||!output.attach())return false;
  io_wire wire{meter,output};
  if(!wire.bytes({magic,8},report.structure_work)||!wire.same(1,report.structure_work)||!wire.same(1,report.structure_work)||
     !wire.same(4,report.structure_work)||
     !section(wire,1,[&](io_wire& c){return config_payload(c,cfg,ports);})||
     !section(wire,2,[&](io_wire& c){return rs_chart_identity_detail::snapshot(identity_binding(c),sources,count,saved_aliases);})||
     !section(wire,3,[&](io_wire& c){return ports_payload(c,*state_->current,nullptr);})||
     !section(wire,4,[&](io_wire& c){return shapes_payload(c,*state_->current);}))return false;
  ogi::io::binary_trailer tail{};
  if(!meter.take(3,report.structure_work))return false;
  if(ogi::io::make_binary_trailer(wire.at(),wire.transport.hash(),{ending,8},tail)!=ogi::io::binary_cursor_error::none)
    return fail(err,errc::invalid_graph,wire.at(),"retained chart manifest trailer could not encode");
  byte_view bytes{tail.bytes,sizeof tail.bytes};
  if(!wire.raw(bytes)||!output.finish()||!meter.take(0,report.io_work)||!file.publish_no_replace(err))return false;
  report.bytes=wire.at();report.completed=report.published=true;return true;
}
bool rs_chart_builder::restore(const rs_fold& carrier,const rs_fold* const* donors,size_t count,const char* path,
    memory_budget& domain,memory_budget& query,memory_budget& io,rs_chart_persistence_limits limits,
    rs_chart_builder_persistence_metrics& report,error& err) noexcept {
  if(state_)return fail(err,errc::invalid_graph,0,"retained chart builder initialized twice");
  if(!path_valid(path,err))return false;
  if(!count||count>64||!donors||&domain==&query||&domain==&io||&query==&io)
    return fail(err,errc::invalid_graph,0,"retained chart restore needs ordered donors and private budgets");
  const auto guard=[&](const rs_fold& source) noexcept {
    if(!source.fixed_storage())return fail(err,errc::unsupported,0,"retained chart manifest source must be fixed");
    memory_budget* budgets[]{&domain,&query,&io};
    for(auto* budget:budgets)
      if(budget==source.storage_->memory_||budget==source.storage_->observation_owner_->memory_)
        return fail(err,errc::invalid_graph,0,"retained chart restore budget aliases a source owner");
    return true;
  };
  if(!guard(carrier))return false;
  for(size_t i=0;i<count;++i)if(!donors[i]||!guard(*donors[i])){
    if(!donors[i])fail(err,errc::invalid_graph,i,"retained chart restore source is null");
    return false;
  }
  report={};report.attempted=true;copy_observer copies{report,io,&domain,&query};io_meter meter{limits,report,err};
  archive_input input{io};byte_view sections[4]{};
  if(!input.open(path,meter)||!decode_sections(input,sections,meter))return false;
  rs_chart_builder_detail::configuration cfg{};uint64_t ports{};io_wire configuration{meter,sections[0]};
  if(!config_payload(configuration,cfg,ports))return false;
  if(cfg.donors!=count||cfg.domain_limit!=domain.limit()||ports>carrier.node_count())
    return fail(err,errc::invalid_graph,0,"retained chart manifest source count or domain limit differs");
  const rs_fold* ordered[65]{};ordered[0]=&carrier;for(size_t i=0;i<count;++i)ordered[i+1]=donors[i];
  buffer<uint64_t> aliases{query,true};if(!aliases.resize(count+1,err))return false;
  for(size_t i=0;i<count;++i){
    if(!meter.take(1,report.identity_work))return false;
    rs_compat_metrics compatibility{};
    const bool compatible=carrier.compatible_with(*donors[i],query,{limits.work.max_work-report.work},compatibility,err);
    if(!meter.absorb(compatibility.work,report.identity_work)||!compatible||!meter.take(0,report.identity_work))return false;
    if(!compatibility.compatible)return fail(err,errc::unsupported,i,"retained chart manifest donor observations differ");
  }
  io_wire identity{meter,sections[1]};
  if(!rs_chart_identity_detail::snapshot(identity_binding(identity),ordered,count+1,aliases.data()))return false;
  report.snapshot_matched=true;
  rs_chart_builder staged;rs_chart_builder_update_metrics rebuilt{};
  auto construction=cfg.limits;construction.kernel.work.max_work=limits.work.max_work-report.work;
  construction.kernel.cancellation=limits.cancellation;
  const bool constructed=staged.initialize_impl(carrier,donors,count,aliases.data(),cfg.band,domain,query,construction,rebuilt,err);
  report.cancelled=report.cancelled||rebuilt.cancelled;
  if(!meter.absorb(rebuilt.work,report.rebuild_work)||!constructed||!meter.take(0,report.rebuild_work))return false;
  // Persistence WORK bounds reconstruction only. Restore the saved future
  // per-operation construction ceiling; it never becomes a search allowance.
  buffer<rs_chart_builder_port_metrics> rows{query,true};if(!rows.resize(size_t(ports),err))return false;
  rs_chart_builder_metrics actual{};if(!staged.inspect(actual,err))return false;
  if(actual.ports!=ports)return fail(err,errc::malformed,0,"retained chart manifest selected port count differs");
  io_wire selected{meter,sections[2]},shapes{meter,sections[3]};
  if(!ports_payload(selected,*staged.state_->current,rows.data())||!shapes_payload(shapes,*staged.state_->current)||
     !rs_chart_builder_detail::lineage(*staged.state_->current,cfg.initial_donors,cfg.number,rows.data(),rows.size(),err))return false;
  rs_chart_builder_detail::restore_ceiling(*staged.state_->current,cfg.limits);
  if(!meter.take(0,report.structure_work)||!input.finish(err))return false;
  for(auto& section:sections)section={};
  state_=staged.state_;memory_=staged.memory_;staged.state_=nullptr;staged.memory_=nullptr;
  rs_chart_builder_detail::describe(*state_->current,report.builder);report.completed=report.restored=report.published=true;return true;
}
}
