#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
namespace {
constexpr uint64_t payload_version=2;
constexpr uint64_t fixed_header_words=23;
// memory_budget currently owns the alignas(16) two-u64 allocation header.
constexpr uint64_t allocation_header_bytes=2*sizeof(uint64_t);

enum count_index : unsigned {protections,ports,partitions,contexts,nodes,outside,members,count_size};
struct header {
  uint64_t version{payload_version},revision{},leaves{},sites{},classes{},legacy_origins{};
  rs_chart_band band{};rs_part_family_limits limits{};
  range primary{};uint64_t count[count_size]{};
};

bool add(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||
    fail(err,errc::overflow,0,"local contributor payload accounting overflows");
}
bool malformed(error& err,const char* text) noexcept {return fail(err,errc::malformed,0,text);}
bool empty(const values& value) noexcept {
  return value.protected_members.empty()&&value.ports.empty()&&value.partitions.empty()&&
    value.contexts.empty()&&value.nodes.empty()&&value.outside.empty()&&value.members.empty()&&
    value.expressions.nodes.empty()&&value.expressions.edges.empty();
}
header describe(const values& value) noexcept {
  header h{};h.revision=value.revision;h.leaves=value.leaves;h.sites=value.sites;
  h.classes=value.classes;h.legacy_origins=value.legacy_origins;h.band=value.band;
  h.limits=value.limits;h.primary=value.primary;
  h.count[protections]=value.protected_members.size();h.count[ports]=value.ports.size();
  h.count[partitions]=value.partitions.size();h.count[contexts]=value.contexts.size();
  h.count[nodes]=value.nodes.size();h.count[outside]=value.outside.size();
  h.count[members]=value.members.size();return h;
}

struct stream {
  codec io;meter& work;error& err;uint64_t version{payload_version};
  bool number(uint64_t& value) noexcept {
    if(!work.take())return false;
    if(io.number(io.context,value))return true;
    return err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,work.work,"local contributor payload transport failed");
  }
  bool extent(uint64_t words) noexcept {
    uint64_t bytes{};
    if(!checked_mul(words,sizeof(uint64_t),bytes))
      return fail(err,errc::overflow,words,"local contributor payload extent overflows");
    return !io.reading||bytes<=io.remaining(io.context)||
      malformed(err,"local contributor payload is truncated before its declared records");
  }
  bool pair(range& value) noexcept {return number(value.first)&&number(value.count);}
  bool finish() noexcept {
    if(!work.take(0))return false;
    if(io.complete(io.context))return true;
    return err.code!=errc::none?false:
      fail(err,io.reading?errc::malformed:errc::io,work.work,"local contributor payload did not end exactly");
  }
};

bool configuration(stream& io,header& h) noexcept {
  uint64_t* fields[]{&h.version,&h.revision,&h.leaves,&h.sites,&h.classes,&h.legacy_origins,
    &h.band.min_leaves,&h.band.max_leaves,&h.limits.kernel.work.max_work,
    &h.limits.kernel.max_classes,&h.limits.kernel.tile_classes,&h.limits.max_sources,
    &h.limits.max_options,&h.limits.max_derivations,&h.primary.first,&h.primary.count};
  for(auto* field:fields)if(!io.number(*field))return false;
  for(auto& count:h.count)if(!io.number(count))return false;
  return true;
}

bool scalar_extent(const header& h,uint64_t& words,error& err) noexcept {
  // The fixed header is already consumed. All remaining records are fixed
  // u64 fields, including enums; no source/native IDs or raw pointers occur.
  const uint64_t widths[count_size]{2,h.version>=2?11u:10u,8,4,4,4,1};
  words=0;
  for(unsigned i=0;i<count_size;++i){uint64_t part{};
    if(!checked_mul(h.count[i],widths[i],part)||!checked_add(words,part,words))
      return fail(err,errc::overflow,i,"local contributor payload record extent overflows");
  }
  return h.version<2||add(words,3,err); // nested expression payload header
}

template<class T>
bool charge(uint64_t count,uint64_t& total,error& err) noexcept {
  if(!count)return true;
  uint64_t bytes{};
  if(count>__SIZE_MAX__/sizeof(T)||!checked_mul(count,sizeof(T),bytes)||
     !checked_add(bytes,allocation_header_bytes,bytes)||!checked_add(total,bytes,total))
    return fail(err,errc::overflow,count,"local contributor decoded allocation extent overflows");
  return true;
}
bool admission(const header& h,const values& destination,const rs_context_limits& limits,
    bool reading,error& err) noexcept {
  if(h.version!=1&&h.version!=payload_version)return malformed(err,"local contributor payload version is unsupported");
  if(!h.revision||!h.leaves||!h.sites||!h.classes||h.classes>h.sites||h.classes>limits.max_classes||
     !h.band.min_leaves||h.band.min_leaves>h.band.max_leaves||!h.limits.kernel.work.max_work||
     !h.limits.kernel.max_classes||h.classes>h.limits.kernel.max_classes||
     !h.limits.kernel.tile_classes||h.limits.kernel.tile_classes>64||
     !h.limits.max_sources||h.limits.max_sources>64||!h.limits.max_options||h.limits.max_options>64||
     !h.limits.max_derivations||h.limits.max_derivations>100000||h.legacy_origins>64)
    return malformed(err,"local contributor payload configuration is invalid");
  uint64_t total{};
  if(!charge<range>(h.count[protections],total,err)||!charge<port>(h.count[ports],total,err)||
     !charge<partition>(h.count[partitions],total,err)||!charge<context>(h.count[contexts],total,err)||
     !charge<rs_conditional_annotation>(h.count[nodes],total,err)||
     !charge<rs_conditional_annotation>(h.count[outside],total,err)||
     !charge<uint64_t>(h.count[members],total,err))return false;
  // A private decoded bank coexists with every currently live destination and
  // source allocation. Do not credit future frees or borrow QUERY's allowance.
  if(reading&&(destination.memory.current()>destination.memory.limit()||
     total>destination.memory.limit()-destination.memory.current()))
    return fail(err,errc::resource_limit,total,"local contributor decoded banks exceed their memory role");

  uint64_t coverage{},binary{},part_limit{},min_contexts{},context_limit{},node_limit{},member_groups{},member_limit{};
  if(!checked_add(h.count[members],h.count[outside],coverage)||h.leaves>coverage||
     !checked_mul(h.leaves,2,binary)||!binary)
    return malformed(err,"local contributor payload leaf geometry is invalid");
  --binary;
  // One additional grammar-only root can be admitted by the explicit full
  // header shape. validate() still proves its mandatory root0/full-members /
  // sole outside-ref structure after decoding; old proper headers keep L-2.
  const bool whole_header=h.band.max_leaves==h.leaves&&h.count[outside]==1;
  const auto port_limit=h.leaves>=2?h.leaves-(whole_header?1:2):0;
  if(!checked_mul(h.count[partitions],2,min_contexts))
    return fail(err,errc::overflow,h.count[partitions],"local contributor partition-side extent overflows");
  if(h.count[ports]>port_limit||h.count[protections]>binary||!h.count[outside]||h.count[outside]>binary||
     h.count[partitions]<h.count[ports]||h.count[contexts]<min_contexts||h.count[nodes]<h.count[contexts])
    return malformed(err,"local contributor payload record geometry is invalid");
  if(!checked_mul(h.count[ports],h.limits.max_derivations,part_limit)||
     !checked_mul(part_limit,2,context_limit)||!checked_mul(h.count[contexts],binary,node_limit)||
     !checked_mul(h.count[partitions],2,member_groups)||
     !checked_add(member_groups,h.count[ports],member_groups)||
     !checked_add(member_groups,h.count[protections],member_groups)||
     !checked_add(member_groups,1,member_groups)||!checked_mul(member_groups,h.leaves,member_limit))
    return fail(err,errc::overflow,0,"local contributor payload geometry bound overflows");
  if(h.count[partitions]>part_limit||h.count[contexts]>context_limit||h.count[nodes]>node_limit||
     h.count[members]>member_limit||!valid_range(h.primary,h.count[members]))
    return malformed(err,"local contributor payload exceeds its finite geometry");
  // Aggregate record bounds only admit storage. validate() checks EACH PORT's
  // sum(left contexts * right contexts), every side's option cap and exact
  // hierarchy/membership. There is deliberately no global derivation cap.
  return true;
}

bool allocate(values& out,const header& h,error& err) noexcept {
  return out.protected_members.resize(size_t(h.count[protections]),err)&&
    out.ports.resize(size_t(h.count[ports]),err)&&out.partitions.resize(size_t(h.count[partitions]),err)&&
    out.contexts.resize(size_t(h.count[contexts]),err)&&out.nodes.resize(size_t(h.count[nodes]),err)&&
    out.outside.resize(size_t(h.count[outside]),err)&&out.members.resize(size_t(h.count[members]),err);
}
void install_header(values& out,const header& h) noexcept {
  out.band=h.band;out.limits=h.limits;out.limits.kernel.cancellation={};out.revision=h.revision;
  out.leaves=h.leaves;out.sites=h.sites;out.classes=h.classes;out.legacy_origins=h.legacy_origins;
  out.primary=h.primary;
}
void publish(values& out,values& staged) noexcept {
  const auto h=describe(staged);install_header(out,h);
  out.protected_members=static_cast<buffer<range>&&>(staged.protected_members);
  out.ports=static_cast<buffer<port>&&>(staged.ports);
  out.partitions=static_cast<buffer<partition>&&>(staged.partitions);
  out.contexts=static_cast<buffer<context>&&>(staged.contexts);
  out.nodes=static_cast<buffer<rs_conditional_annotation>&&>(staged.nodes);
  out.outside=static_cast<buffer<rs_conditional_annotation>&&>(staged.outside);
  out.members=static_cast<buffer<uint64_t>&&>(staged.members);
  out.expressions.nodes=static_cast<buffer<rs_induced_node>&&>(staged.expressions.nodes);
  out.expressions.edges=static_cast<buffer<uint64_t>&&>(staged.expressions.edges);
}

bool port_record(stream& io,port& value) noexcept {
  auto role=uint64_t(value.role);
  if(!io.pair(value.members)||!io.pair(value.partitions)||!io.number(value.parent)||!io.number(value.depth)||
     !io.number(value.preorder)||!io.number(value.family_revision)||!io.number(value.compiled_revision)||!io.number(role))return false;
  if(io.version>=2){if(!io.number(value.expression_root))return false;}
  else if(io.io.reading)value.expression_root=none;
  if(role>uint64_t(rs_conditional_port_role::optional))
    return malformed(io.err,"local contributor payload port role is invalid");
  value.role=rs_conditional_port_role(role);return true;
}
bool partition_record(stream& io,partition& value) noexcept {
  return io.pair(value.members[0])&&io.pair(value.members[1])&&
    io.pair(value.contexts[0])&&io.pair(value.contexts[1]);
}
bool context_record(stream& io,context& value) noexcept {
  return io.pair(value.nodes)&&io.number(value.first_origin)&&io.number(value.origin_preorder);
}
bool annotation_record(stream& io,rs_conditional_annotation& value) noexcept {
  auto kind=uint64_t(value.kind);
  if(!io.number(kind)||!io.number(value.value)||!io.number(value.left)||!io.number(value.right))return false;
  const auto maximum=io.version>=2?rs_conditional_annotation_kind::rich_reference:
    rs_conditional_annotation_kind::selected_reference;
  if(kind>uint64_t(maximum))
    return malformed(io.err,"local contributor payload annotation kind is invalid");
  value.kind=rs_conditional_annotation_kind(kind);return true;
}
bool range_record(stream& io,range& value) noexcept {return io.pair(value);}
bool member_record(stream& io,uint64_t& value) noexcept {return io.number(value);}

template<class T,class Function>
bool records(stream& io,buffer<T>& bank,Function transfer,metrics& report) noexcept {
  for(size_t i=0;i<bank.size();++i){
    // Write from a local copy too: even an invalid callback cannot mutate the
    // source model through a scalar reference supplied by this codec.
    T record=bank[i];if(!transfer(io,record))return false;
    if(io.io.reading){bank[i]=record;
      // The complete typed record is stored once; zero-fill belongs to the
      // existing allocation policy, not an invented codec copy event.
      const uint64_t bytes=sizeof(T);
      if(!add(report.copy_bytes,bytes,io.err))return false;
    }
  }
  return true;
}
bool body(stream& io,values& value,metrics& report) noexcept {
  const auto before=report.copy_bytes;
  const bool complete=records(io,value.protected_members,range_record,report)&&
    records(io,value.ports,port_record,report)&&records(io,value.partitions,partition_record,report)&&
    records(io,value.contexts,context_record,report)&&records(io,value.nodes,annotation_record,report)&&
    records(io,value.outside,annotation_record,report)&&records(io,value.members,member_record,report);
  if(io.io.reading)value.memory.note_copy(report.copy_bytes-before);
  return complete;
}
bool absorb(metrics& out,const metrics& input,const rs_context_limits& limits,error& err) noexcept {
  if(out.work>limits.work.max_work||input.work>limits.work.max_work-out.work)
    return fail(err,errc::overflow,out.work,"local contributor payload validation exceeded remaining WORK");
  out.work+=input.work;out.cancelled|=input.cancelled;
  return add(out.member_work,input.member_work,err)&&add(out.annotation_work,input.annotation_work,err)&&
    add(out.comparison_work,input.comparison_work,err)&&add(out.copy_bytes,input.copy_bytes,err)&&
    add(out.references,input.references,err);
}
bool expression_body(stream& io,values& value,memory_budget& query,
    const rs_context_limits& limits,metrics& report) noexcept {
  if(io.version<2)return true;
  rs_induced_limits bound{};bound.kernel=limits;
  if(report.work>bound.kernel.work.max_work)
    return fail(io.err,errc::overflow,report.work,"local expression payload has no remaining WORK");
  bound.kernel.work.max_work-=report.work;
  // Outer framing bounds REMAINING. The nested decoder admits exact scalar
  // extent, checked allocation headers and coexisting banks before resize.
  const auto bytes=io.io.reading?io.io.remaining(io.io.context):0;
  bound.max_nodes=io.io.reading?bytes/(6*sizeof(uint64_t)):value.expressions.nodes.size();
  bound.max_edges=io.io.reading?bytes/sizeof(uint64_t):value.expressions.edges.size();
  if(!bound.max_nodes)bound.max_nodes=1;
  if(!bound.max_edges)bound.max_edges=1;
  expression_metrics measured{};
  const bool done=expression_payload(io.io,value.expressions,value.leaves,query,bound,measured,io.err);
  report.cancelled|=measured.cancelled;
  return add(report.work,measured.work,io.err)&&add(report.annotation_work,measured.work,io.err)&&
    add(report.copy_bytes,measured.copy_bytes,io.err)&&done;
}
bool validate_remaining(const values& value,memory_budget& query,const rs_context_limits& limits,
    metrics& report,error& err) noexcept {
  auto remaining=limits;
  if(report.work>remaining.work.max_work)
    return fail(err,errc::overflow,report.work,"local contributor payload has no remaining WORK");
  remaining.work.max_work-=report.work;metrics checked{};
  const bool valid=validate(value,query,remaining,checked,err);
  return absorb(report,checked,limits,err)&&valid;
}
} // namespace

bool payload(codec io,values& value,memory_budget& query,rs_context_limits limits,metrics& report,error& err) noexcept {
  report={};
  if(!io.number||!io.complete||(io.reading&&!io.remaining)||&query==&value.memory||
     !limits.max_classes||!limits.tile_classes||limits.tile_classes>64)
    return fail(err,errc::invalid_graph,0,"local contributor payload codec or private query role is invalid");
  if(io.reading&&!empty(value))
    return fail(err,errc::invalid_graph,0,"local contributor payload requires an empty private destination");
  meter work{limits,report.work,report.cancelled,err};stream transport{io,work,err};
  if(!work.take(0))return false;
  if(!io.reading&&!validate_remaining(value,query,limits,report,err))return false;
  header h=io.reading?header{}:describe(value);
  if(!transport.extent(fixed_header_words)||!configuration(transport,h))return false;
  transport.version=h.version;
  uint64_t words{},total_nodes{};
  if(!scalar_extent(h,words,err)||!transport.extent(words)||!admission(h,value,limits,io.reading,err))return false;
  if(!checked_add(h.count[nodes],h.count[outside],total_nodes))
    return fail(err,errc::overflow,0,"local contributor payload node observation overflows");
  if(io.reading){
    values staged{value.memory};install_header(staged,h);
    if(!work.take(0)||!allocate(staged,h,err)||!body(transport,staged,report)||
       !expression_body(transport,staged,query,limits,report)||!transport.finish()||
       !validate_remaining(staged,query,limits,report,err)||!work.take(0))return false;
    publish(value,staged);
  }else if(!body(transport,value,report)||!expression_body(transport,value,query,limits,report)||
      !transport.finish()||!work.take(0))return false;
  report.ports=h.count[ports];report.partitions=h.count[partitions];report.contexts=h.count[contexts];
  report.nodes=total_nodes;report.members=h.count[members];
  report.completed=true;return true;
}
} // namespace ogi_phylo::rs_local_contributor_detail
