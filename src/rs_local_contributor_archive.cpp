#include "rs_local_contributor_domain_internal.hpp"
#include "rs_local_experiment_internal.hpp"
#include "rs_chart_identity_internal.hpp"
#include "rs_local_contributor_ownership.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi/io/binary_cursor.hpp>
#include <ogi/io/bounded_readonly_mapping.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/fnv1a.hpp>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

namespace ogi_phylo {
namespace {
namespace local=rs_local_contributor_detail;
namespace conditional=rs_conditional_chart_detail;
constexpr uint64_t maximum_work=600000000000ULL;
constexpr uint8_t legacy_magic[8]{'L','3','L','O','C','A','1',0};
constexpr uint8_t legacy_ending[8]{'L','3','L','O','C','E','1',0};
constexpr uint8_t archive_magic[8]{'L','3','L','O','C','A','2',0};
constexpr uint8_t archive_ending[8]{'L','3','L','O','C','E','2',0};
constexpr uint8_t refinement_magic[8]{'L','3','L','O','C','A','3',0};
constexpr uint8_t refinement_ending[8]{'L','3','L','O','C','E','3',0};
constexpr uint8_t session_magic[8]{'L','3','L','O','C','A','4',0};
constexpr uint8_t session_ending[8]{'L','3','L','O','C','E','4',0};
constexpr uint64_t session_version=4,refinement_version=3,archive_version=2,legacy_version=1,section_count=6,archive_sections=5,legacy_sections=4,header_words=47,legacy_header_words=46;
constexpr uint64_t header_bytes=sizeof archive_magic+header_words*sizeof(uint64_t);
constexpr uint64_t legacy_header_bytes=sizeof legacy_magic+legacy_header_words*sizeof(uint64_t);
constexpr uint64_t minimum_bytes=legacy_header_bytes+ogi::io::binary_trailer_size;
enum class phase { general,identity,value,epoch,rebuild };
enum class transfer_mode { measure,write,compare,read };
enum section_index : unsigned {native_section,identity_section,value_section,epoch_section,query_section,refinement_section};

bool add(uint64_t& destination,uint64_t amount,error& err) noexcept {
  return checked_add(destination,amount,destination)||fail(err,errc::overflow,0,"local archive accounting overflows");
}
uint64_t minimum(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
bool supported_version(uint64_t version) noexcept {return version==legacy_version||version==archive_version||version==refinement_version||version==session_version;}
uint64_t sections_for(uint64_t version) noexcept {return version==legacy_version?legacy_sections:version==archive_version?archive_sections:section_count;}
uint64_t header_size(uint64_t version) noexcept {return version==legacy_version?legacy_header_bytes:header_bytes+(version>=refinement_version?8:0);}
bool valid_path(const char* path,error& err) noexcept {
  return (path&&*path&&strcmp(path,"-"))||fail(err,errc::malformed,0,"local archive needs a nonempty file path");
}
struct journal {
  const rs_chart_persistence_limits& limits;
  rs_local_domain_persistence_metrics& report;error& err;
  uint64_t operation_limit{};
  local::work_allowance* live{};
  uint64_t* extra{};uint64_t extra_limit{maximum_work};
  journal(const rs_chart_persistence_limits& l,rs_local_domain_persistence_metrics& r,error& e) noexcept
    :limits{l},report{r},err{e},operation_limit{l.work.max_work}{}
  uint64_t& counter(phase value) noexcept {
    if(value==phase::identity)return report.identity_work;
    if(value==phase::value)return report.value_work;
    if(value==phase::epoch)return report.epoch_work;
    if(value==phase::rebuild)return report.rebuild_work;
    return report.value_work;
  }
  uint64_t remaining() const noexcept {
    if(report.work>operation_limit)return 0;
    auto result=operation_limit-report.work;
    if(live){if(live->spent>live->limit)return 0;result=minimum(result,live->limit-live->spent);}
    if(extra){if(*extra>extra_limit)return 0;result=minimum(result,extra_limit-*extra);}
    return result;
  }
  // Accepted inner work is already real, even when cancellation arrived while
  // a synchronous whole DP was running. Do not discard its failed prefix.
  bool absorb(uint64_t amount,phase value) noexcept {
    if(amount>remaining())return fail(err,errc::resource_limit,report.work,"local archive cumulative persistence WORK is exhausted");
    auto& bucket=counter(value);uint64_t work{},next{};
    if(!checked_add(report.work,amount,work)||!checked_add(bucket,amount,next))
      return fail(err,errc::overflow,report.work,"local archive WORK counter overflows");
    if(live)live->spent+=amount;
    if(extra)*extra+=amount;
    report.work=work;bucket=next;return true;
  }
  bool take(uint64_t amount,phase value) noexcept {
    if(limits.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"local archive cancelled");
    }
    return absorb(amount,value);
  }
  rs_context_limits kernel(const rs_context_limits& saved,uint64_t overhead=0) const noexcept {
    auto out=saved;
    // Pure persistence validation belongs to P, not an old acquisition
    // construction allowance. Explicit rebuild sub-operation minima are
    // applied by that caller below; class/tile policy remains saved.
    out.work.max_work=remaining();
    out.work.max_work=overhead<=out.work.max_work?out.work.max_work-overhead:0;
    out.cancellation=limits.cancellation;return out;
  }
};

memory_budget* role(rs_local_domain_budgets b,unsigned n) noexcept {
  memory_budget* roles[]{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate};
  return n<8?roles[n]:nullptr;
}
bool private_roles(rs_local_domain_budgets owned,rs_checkpoint_budgets native,memory_budget& io,error& err) noexcept {
  memory_budget* transient[]{native.writer,native.reload_graph,native.reload_fold,native.query,&io};
  for(unsigned i=0;i<5;++i){
    if(!transient[i])return fail(err,errc::invalid_graph,i,"local archive has an absent private persistence role");
    for(unsigned j=0;j<i;++j)if(transient[j]==transient[i])
      return fail(err,errc::invalid_graph,i,"local archive persistence roles must be distinct");
    for(unsigned j=0;j<8;++j)if(transient[i]==role(owned,j)&&!(i==3&&j==5))
      return fail(err,errc::invalid_graph,i,"local archive persistence role aliases a retained provider");
  }
  return true;
}

struct scratch_native {
  memory_budget& memory;buffer<char> directory,path;
  ogi::io::owned_temporary_directory owner;
  uint64_t device{},inode{};bool file_owned{};
  explicit scratch_native(memory_budget& m) noexcept:memory{m},directory{m,true},path{m,true}{}
  ~scratch_native(){error ignored{};(void)finish(ignored);}
  bool create(const char* destination,error& err) noexcept {
    size_t n{};while(n<4096&&destination[n])++n;
    constexpr char suffix[]=".local.XXXXXX",child[]="/carrier.pb";
    if(n==4096||n+sizeof suffix-1+sizeof child-1>4095)
      return fail(err,errc::resource_limit,n,"local archive native scratch path exceeds4095 bytes");
    if(!directory.resize(n+sizeof suffix,err)||!path.resize(n+sizeof suffix+sizeof child,err))return false;
    memcpy(directory.data(),destination,n);memcpy(directory.data()+n,suffix,sizeof suffix);
    memory.note_copy(n+sizeof suffix);
    if(owner.create(directory.data()))return fail(err,errc::io,0,"cannot create owned local archive scratch directory");
    const auto length=strlen(directory.data());memcpy(path.data(),directory.data(),length);
    memcpy(path.data()+length,child,sizeof child);memory.note_copy(length+sizeof child);return true;
  }
  bool remember(error& err) noexcept {
    struct stat status{};
    if(fstatat(owner.descriptor(),"carrier.pb",&status,AT_SYMLINK_NOFOLLOW)<0||!S_ISREG(status.st_mode))
      return fail(err,errc::io,0,"cannot inspect owned local archive native frame");
    device=uint64_t(status.st_dev);inode=uint64_t(status.st_ino);file_owned=true;return true;
  }
  bool finish(error& err) noexcept {
    if(file_owned){struct stat status{};
      if(fstatat(owner.descriptor(),"carrier.pb",&status,AT_SYMLINK_NOFOLLOW)<0||
         uint64_t(status.st_dev)!=device||uint64_t(status.st_ino)!=inode)
        return fail(err,errc::io,0,"local archive native scratch identity changed");
      if(unlinkat(owner.descriptor(),"carrier.pb",0)<0)return fail(err,errc::io,0,"cannot remove owned local archive native frame");
      file_owned=false;
    }
    return !owner.finish()||fail(err,errc::io,0,"cannot retire owned local archive scratch directory");
  }
};

struct mapping {
  ogi::io::bounded_readonly_mapping file;
  bool open(const char* path,memory_budget& io,journal& work,uint64_t minimum_size=minimum_bytes) noexcept {
    struct request {memory_budget& memory;journal& work;} current{io,work};
    const auto problem=file.open(path,{minimum_size,work.limits.max_bytes},{&current,
      [](void* p,ogi::io::readonly_mapping_step) noexcept {
        return static_cast<request*>(p)->work.take(1,phase::general);
      },[](void* p,size_t bytes) noexcept {
        auto& value=*static_cast<request*>(p);return value.memory.charge(bytes,value.work.err);
      },nullptr,ogi::io::readonly_mapping_observation::inspected},
      {&io,[](void* p,size_t bytes) noexcept {static_cast<memory_budget*>(p)->uncharge(bytes);}});
    using issue=ogi::io::readonly_mapping_error;
    if(problem==issue::none)return true;
    if(problem==issue::progress||problem==issue::charge)return false;
    if(problem==issue::byte_limit||problem==issue::address_space)
      return fail(work.err,errc::resource_limit,0,"local archive mapping exceeds its byte role");
    if(problem==issue::invalid_file||problem==issue::truncated)
      return fail(work.err,errc::malformed,0,"local archive needs a complete regular file");
    return fail(work.err,errc::io,0,"cannot open local archive mapping");
  }
  byte_view view() const noexcept {const auto bytes=file.view();return {bytes.data,bytes.count,0};}
  bool finish(error& err) noexcept {
    return file.finish()==ogi::io::readonly_mapping_error::none||
      fail(err,errc::io,0,"cannot retire local archive mapping or descriptor");
  }
};

struct output_sink {
  journal& work;native_detail::writer* writer{};byte_view expected{};
  uint64_t bytes{},hash{ogi::fnv1a_init()};bool comparing{};
  static bool write(void* opaque,ogi::span<const uint8_t> incoming) noexcept {
    auto& out=*static_cast<output_sink*>(opaque);
    uint64_t next{};
    if(!checked_add(out.bytes,incoming.count,next))
      return fail(out.work.err,errc::overflow,out.bytes,"local archive output extent overflows");
    if(out.comparing&&(out.bytes>out.expected.size||incoming.count>out.expected.size-out.bytes))
      return fail(out.work.err,errc::malformed,out.bytes,"local archive readback extent differs");
    if(!out.comparing&&!out.writer)return fail(out.work.err,errc::invalid_graph,out.bytes,"local archive writer is absent");
    if(!out.work.take(incoming.count,phase::general))return false;
    // Like binary_cursor's local hash, the outer hash consumes this attempted
    // full chunk before a terminal sink failure; no failed chunk is replayed.
    out.hash=ogi::fnv1a_fold(out.hash,reinterpret_cast<const char*>(incoming.data),incoming.count);
    if(out.comparing){
      if(incoming.count&&memcmp(out.expected.data+size_t(out.bytes),incoming.data,incoming.count))
        return fail(out.work.err,errc::malformed,out.bytes,"local archive readback bytes differ");
    }else if(!out.writer->raw({incoming.data,incoming.count,0}))return false;
    out.bytes=next;return true;
  }
};

struct wire {
  journal& work;phase bucket;transfer_mode mode;
  ogi::io::binary_cursor cursor;uint64_t expected_bytes{};
  wire(journal& w,phase p) noexcept
    :work{w},bucket{p},mode{transfer_mode::measure},cursor{ogi::io::binary_cursor_mode::measure,w.limits.max_bytes}{}
  wire(journal& w,phase p,output_sink& output,uint64_t size) noexcept
    :work{w},bucket{p},mode{output.comparing?transfer_mode::compare:transfer_mode::write},
     cursor{ogi::io::binary_cursor_mode::write,size,{&output,output_sink::write}},expected_bytes{size}{}
  wire(journal& w,phase p,byte_view input) noexcept
    :work{w},bucket{p},mode{transfer_mode::read},cursor{{input.data,input.size,input.offset},input.size},expected_bytes{input.size}{}
  bool checked(ogi::io::binary_cursor_error issue) noexcept {
    using code=ogi::io::binary_cursor_error;
    if(issue==code::none)return true;
    if(issue==code::sink)return false;
    return fail(work.err,issue==code::limit?errc::resource_limit:errc::malformed,cursor.offset(),"local archive byte extent is invalid");
  }
  bool transfer(uint64_t bytes) noexcept {
    if(!checked(cursor.preflight(bytes)))return false;
    if(mode==transfer_mode::measure)return true;
    uint64_t cost=bytes;
    if(mode==transfer_mode::compare&&!checked_mul(bytes,2,cost))
      return fail(work.err,errc::overflow,bytes,"local archive comparison WORK overflows");
    return work.take(cost,bucket);
  }
  bool number(uint64_t& value,bool structural=true) noexcept {
    return (!structural||work.take(1,bucket))&&transfer(8)&&checked(cursor.fixed64(value));
  }
  bool same(uint64_t expected) noexcept {
    auto actual=expected;return number(actual)&&(actual==expected||
      fail(work.err,errc::malformed,cursor.offset(),"local archive exact scalar differs"));
  }
  bool raw(byte_view expected,bool structural=true) noexcept {
    if((structural&&!work.take(1,bucket))||!transfer(expected.size))return false;
    ogi::io::binary_slice bytes{expected.data,expected.size,expected.offset};
    if(!checked(cursor.raw(bytes)))return false;
    if(mode==transfer_mode::read&&expected.size){
      if(!work.take(expected.size,bucket))return false;
      if(memcmp(bytes.data,expected.data,expected.size))
        return fail(work.err,errc::malformed,bytes.offset,"local archive exact bytes differ");
    }
    return true;
  }
  bool named(byte_view expected) noexcept {
    if(expected.size>work.limits.max_record_bytes)
      return fail(work.err,errc::resource_limit,expected.size,"local archive name exceeds its held record cap");
    return same(expected.size)&&raw(expected);
  }
  bool complete() noexcept {
    if(!checked(cursor.complete()))return false;
    return mode==transfer_mode::measure||cursor.position()==expected_bytes||
      fail(work.err,errc::malformed,cursor.offset(),"local archive section extent changed");
  }
};

local::codec value_binding(wire& value) noexcept {
  return {&value,value.mode==transfer_mode::read,
    [](void* p,uint64_t& n) noexcept {return static_cast<wire*>(p)->number(n,false);},
    [](void* p) noexcept {return static_cast<wire*>(p)->cursor.remaining();},
    [](void* p) noexcept {return static_cast<wire*>(p)->complete();}};
}
rs_chart_identity_detail::codec identity_binding(wire& value) noexcept {
  return {&value,&value.work.err,
    [](void* p,uint64_t& n) noexcept {return static_cast<wire*>(p)->number(n);},
    [](void* p,uint64_t n) noexcept {return static_cast<wire*>(p)->same(n);},
    [](void* p,byte_view bytes) noexcept {return static_cast<wire*>(p)->raw(bytes);},
    [](void* p,byte_view bytes) noexcept {return static_cast<wire*>(p)->named(bytes);},
    [](void* p,uint64_t count) noexcept {auto& w=*static_cast<wire*>(p);return w.work.take(count,w.bucket);},
    [](void* p) noexcept {return static_cast<wire*>(p)->complete();}};
}

struct header {
  uint64_t version{archive_version},policy{1},sections{archive_sections},normalization{};
  uint64_t leaves{},sites{},classes{},score{},ua{},Wlimit{},Wspent{},Plimit{},Pspent{},persistence_work_limit{};
  uint64_t budgets[13]{},storage{},max_nodes{},max_edges{},output_record_limit{},lengths[section_count]{};
  uint64_t entries{},changed_parts{},new_contexts{},no_change{},outside{},retired_ports{},retired_contexts{};
  uint64_t outcome{},stop{},archive_limit{},record_limit{};
};
bool header_payload(wire& value,header& h) noexcept {
  const auto format=h.version;
  if(!supported_version(format))return fail(value.work.err,errc::malformed,0,"local archive version is unsupported");
  const auto* magic=format==legacy_version?legacy_magic:format==archive_version?archive_magic:format==refinement_version?refinement_magic:session_magic;
  if(!value.raw({magic,sizeof archive_magic,0}))return false;
  uint64_t* prefix[]{&h.version,&h.policy,&h.sections,&h.normalization,&h.leaves,&h.sites,&h.classes,
    &h.score,&h.ua,&h.Wlimit,&h.Wspent,&h.Plimit,&h.Pspent,&h.persistence_work_limit};
  for(auto* field:prefix)if(!value.number(*field))return false;
  if(h.version!=format||h.sections!=sections_for(format))
    return fail(value.work.err,errc::malformed,0,"local archive version and section framing differ");
  for(auto& budget:h.budgets)if(!value.number(budget))return false;
  if(!value.number(h.storage)||!value.number(h.max_nodes)||!value.number(h.max_edges)||!value.number(h.output_record_limit))return false;
  for(unsigned i=0;i<h.sections;++i)if(!value.number(h.lengths[i]))return false;
  uint64_t* counts[]{&h.entries,&h.changed_parts,&h.new_contexts,&h.no_change,&h.outside,&h.retired_ports,&h.retired_contexts};
  for(auto* count:counts)if(!value.number(*count))return false;
  if(!value.number(h.outcome)||!value.number(h.stop)||!value.number(h.archive_limit)||!value.number(h.record_limit))return false;
  return value.complete();
}
bool read_header(mapping& input,journal& work,header& h) noexcept {
  const auto bytes=input.view();
  if(bytes.size<sizeof archive_magic+sizeof(uint64_t))return fail(work.err,errc::malformed,0,"local archive version prefix is truncated");
  // Restore-only bounded format discovery. Save readback already holds its
  // admitted immutable header and does not pay or repeat this peek.
  uint64_t version{};wire peek{work,phase::general,{bytes.data+sizeof archive_magic,sizeof(uint64_t),sizeof archive_magic}};
  if(!peek.number(version)||!peek.complete())return false;
  if(!supported_version(version))return fail(work.err,errc::malformed,0,"local archive version is unsupported");
  const auto size=header_size(version);
  if(bytes.size<size||ogi::io::binary_trailer_size>bytes.size-size)
    return fail(work.err,errc::malformed,size,"local archive matched header or trailer is truncated");
  h={};h.version=version;h.sections=sections_for(version);
  wire fixed{work,phase::general,{bytes.data,size_t(size),0}};
  return header_payload(fixed,h);
}

template<class State> header describe(const State& value,const rs_checkpoint_metrics& native,
    rs_checkpoint_budgets transient,memory_budget& io,const rs_chart_persistence_limits& limits) noexcept {
  header h{};h.normalization=uint64_t(value.carrier().metrics().normalization);
  h.policy=local::experiment_profile(value.cursor.policy.experiment).archive_tag;
  const auto& r=value.refinement;
  // The new profile always carries explicit trial knowledge, including an
  // empty cold journal; old outer v1/v2 migration intentionally lacks it.
  if(h.policy>=2||r.fork_present||r.bound||r.summary.attempts||r.prepared.attempts||r.enrichment.bound||r.trials_known){
    h.version=refinement_version;h.sections=section_count;}
  if(value.cursor.session.initialized){h.version=session_version;h.sections=section_count;}
  const auto& observed=value.carrier().observations();h.leaves=observed.leaf_count();h.sites=observed.site_count();h.classes=observed.class_count();
  h.score=native.source_score.score;h.ua=native.source_score.ua_score;
  h.Wlimit=value.cursor.acquisition.limit;h.Wspent=value.cursor.acquisition.spent;
  h.Plimit=value.cursor.persistence.limit;h.Pspent=value.cursor.persistence.spent;
  h.persistence_work_limit=value.persistence_work_limit;
  for(unsigned i=0;i<8;++i)h.budgets[i]=role(value.budgets,i)->limit();
  h.budgets[8]=transient.writer->limit();h.budgets[9]=transient.reload_graph->limit();
  h.budgets[10]=transient.reload_fold->limit();h.budgets[11]=transient.query->limit();h.budgets[12]=io.limit();
  h.storage=uint64_t(value.output.storage);h.max_nodes=value.output.max_nodes;h.max_edges=value.output.max_edges;
  h.output_record_limit=value.output.max_record_bytes;
  h.entries=value.progress.logical_local_entries;h.changed_parts=value.progress.changed_parts;h.new_contexts=value.progress.new_contexts;
  h.no_change=value.progress.no_change;h.outside=value.progress.outside_projections;
  h.retired_ports=value.progress.retired_ports;h.retired_contexts=value.progress.retired_contexts;
  h.outcome=uint64_t(value.progress.outcome);h.stop=uint64_t(value.progress.stop);
  h.archive_limit=limits.max_bytes;h.record_limit=limits.max_record_bytes;return h;
}
bool header_valid(const header& h,journal& work) noexcept {
  const auto profile=local::experiment_profile(h.policy==1?rs_locus_experiment_kind::legacy:
    h.policy==2?rs_locus_experiment_kind::large:h.policy==3?rs_locus_experiment_kind::continued_large:
    h.policy==4?rs_locus_experiment_kind::scaffold:rs_locus_experiment_kind(255));
  const auto cumulative_ceiling=profile.cumulative_work;
  if(!supported_version(h.version)||!cumulative_ceiling||(profile.large&&h.version<refinement_version)||
     h.sections!=sections_for(h.version)||h.normalization>uint64_t(rs_normalization::explicit_binary)||
     !h.leaves||!h.sites||!h.classes||h.classes>h.sites||h.ua>h.score||!h.Wlimit||h.Wlimit>cumulative_ceiling||h.Wspent>h.Wlimit||
     !h.Plimit||h.Plimit>cumulative_ceiling||h.Pspent>h.Plimit||!h.persistence_work_limit||h.persistence_work_limit>maximum_work||
     h.storage>uint64_t(storage_backend::cdra)||!h.max_nodes||!h.max_edges||!h.output_record_limit||
     h.outcome>uint64_t(rs_local_spr_outcome::complete)||h.stop>uint64_t(rs_locus_trajectory_stop::final_verification)||
     !h.archive_limit||!h.record_limit)
    return fail(work.err,errc::malformed,0,"local archive fixed header is invalid");
  for(const auto limit:h.budgets)if(!limit)return fail(work.err,errc::malformed,0,"local archive saved memory role is empty");
  for(unsigned i=0;i<h.sections;++i)if(!h.lengths[i]||h.lengths[i]>minimum(work.limits.max_record_bytes,h.record_limit))
    return fail(work.err,errc::resource_limit,h.lengths[i],"local archive section exceeds its held record cap");
  if(h.version==legacy_version&&h.lengths[query_section])
    return fail(work.err,errc::malformed,0,"legacy local archive has an extra query section");
  if(h.version<refinement_version&&h.lengths[refinement_section])
    return fail(work.err,errc::malformed,0,"old local archive has an extra refinement section");
  return true;
}
bool body_size(const header& h,uint64_t& size,error& err) noexcept {
  if(!supported_version(h.version)||h.sections!=sections_for(h.version))
    return fail(err,errc::malformed,0,"local archive body framing is unsupported");
  size=header_size(h.version);for(unsigned i=0;i<h.sections;++i)if(!add(size,h.lengths[i],err))return false;return true;
}
bool frame(mapping& input,const header& h,journal& work,byte_view& body,uint64_t* checksum=nullptr) noexcept {
  const auto bytes=input.view();ogi::io::binary_frame decoded{};
  if(!work.take(ogi::io::binary_trailer_size,phase::general))return false;
  const auto* ending=h.version==legacy_version?legacy_ending:h.version==archive_version?archive_ending:h.version==refinement_version?refinement_ending:session_ending;
  if(ogi::io::inspect_binary_trailer({bytes.data,bytes.size,0},{ending,sizeof archive_ending},decoded)!=ogi::io::binary_cursor_error::none)
    return fail(work.err,errc::malformed,bytes.size,"local archive trailer differs");
  uint64_t expected{};if(!body_size(h,expected,work.err))return false;
  const auto cap=minimum(work.limits.max_bytes,h.archive_limit);
  if(expected>cap||ogi::io::binary_trailer_size>cap-expected)
    return fail(work.err,errc::resource_limit,expected,"local archive exceeds its saved/current byte guard");
  if(decoded.body.size!=expected)return fail(work.err,errc::malformed,expected,"local archive section sum differs from body");
  auto hash=ogi::fnv1a_init();
  for(size_t at=0;at<decoded.body.size;){
    const auto count=decoded.body.size-at<size_t(4096)?decoded.body.size-at:size_t(4096);
    if(!work.take(count,phase::general))return false;
    hash=ogi::fnv1a_fold(hash,reinterpret_cast<const char*>(decoded.body.data+at),count);at+=count;
  }
  if(hash!=decoded.expected_hash)return fail(work.err,errc::malformed,decoded.body.size,"local archive integrity differs");
  if(checksum)*checksum=hash;
  body={decoded.body.data,decoded.body.size,decoded.body.offset};return true;
}
bool split(byte_view body,const header& h,byte_view (&sections)[section_count],error& err) noexcept {
  if(!supported_version(h.version)||h.sections!=sections_for(h.version))
    return fail(err,errc::malformed,0,"local archive section framing is unsupported");
  for(auto& section:sections)section={};
  uint64_t at=header_size(h.version);
  for(unsigned i=0;i<h.sections;++i){
    if(at>body.size||h.lengths[i]>body.size-at)return fail(err,errc::malformed,at,"local archive section is truncated");
    sections[i]={body.data+size_t(at),size_t(h.lengths[i]),at};at+=h.lengths[i];
  }
  return at==body.size||fail(err,errc::malformed,at,"local archive body has trailing bytes");
}

bool overhead(transfer_mode mode,uint64_t bytes,uint64_t& amount,error& err) noexcept {
  const auto factor=mode==transfer_mode::write?2:mode==transfer_mode::compare?3:mode==transfer_mode::read?1:0;
  return checked_mul(bytes,factor,amount)||fail(err,errc::overflow,bytes,"local archive codec reservation overflows");
}
bool value_payload(wire& stream,local::values& model,memory_budget& query,const rs_context_limits& saved) noexcept {
  uint64_t reserved{};if(!overhead(stream.mode,stream.expected_bytes,reserved,stream.work.err))return false;
  if(reserved>stream.work.remaining())return fail(stream.work.err,errc::resource_limit,reserved,"local archive cannot reserve value IO WORK");
  local::metrics report{};const bool done=local::payload(value_binding(stream),model,query,stream.work.kernel(saved,reserved),report,stream.work.err);
  stream.work.report.cancelled|=report.cancelled;
  return stream.work.absorb(report.work,phase::value)&&done;
}
bool epoch_payload(wire& stream,local::epoch& cursor,uint64_t leaves,const rs_context_limits& saved,bool with_session=false) noexcept {
  uint64_t reserved{};if(!overhead(stream.mode,stream.expected_bytes,reserved,stream.work.err))return false;
  if(reserved>stream.work.remaining())return fail(stream.work.err,errc::resource_limit,reserved,"local archive cannot reserve epoch IO WORK");
  local::metrics report{};const bool done=local::epoch_payload(value_binding(stream),cursor,leaves,stream.work.kernel(saved,reserved),report,stream.work.err,with_session);
  stream.work.report.cancelled|=report.cancelled;
  return stream.work.absorb(report.work,phase::epoch)&&done;
}
bool query_payload(wire& stream,local::query_state& state,const local::values& model,const local::epoch& cursor,
    uint64_t total,uint64_t ua,const rs_context_limits& saved) noexcept {
  uint64_t reserved{};if(!overhead(stream.mode,stream.expected_bytes,reserved,stream.work.err))return false;
  if(reserved>stream.work.remaining())return fail(stream.work.err,errc::resource_limit,reserved,"local archive cannot reserve query metadata IO WORK");
  local::metrics report{};
  const bool done=local::query_payload(value_binding(stream),state,model,cursor,total,ua,
    stream.work.kernel(saved,reserved),report,stream.work.err);
  stream.work.report.cancelled|=report.cancelled;
  return stream.work.absorb(report.work,phase::epoch)&&done;
}
bool refinement_payload(wire& stream,local::refinement_state& state,const local::values& model,const local::epoch& cursor,
    const local::query_state& queries,uint64_t total,uint64_t ua,memory_budget& query,const rs_context_limits& saved) noexcept {
  uint64_t reserved{};if(!overhead(stream.mode,stream.expected_bytes,reserved,stream.work.err))return false;
  if(reserved>stream.work.remaining())return fail(stream.work.err,errc::resource_limit,reserved,"local archive cannot reserve refinement IO WORK");
  local::metrics report{};const bool done=local::refinement_payload(value_binding(stream),state,model,cursor,queries,total,ua,
    query,stream.work.kernel(saved,reserved),report,stream.work.err);
  stream.work.report.cancelled|=report.cancelled;return stream.work.absorb(report.work,phase::epoch)&&done;
}
bool session_trial_binding(const local::epoch& epoch,const local::refinement_state& history,journal& work) noexcept {
  const auto& s=epoch.session;if(!s.initialized)return true;
  if(!work.take(5,phase::epoch))return false;
  uint64_t actual{};
  if(!history.trials_known||!checked_add(history.acquisition_trials,history.summary.candidates_scored,actual)||
     !checked_add(actual,history.summary.seed_evaluations,actual)||s.trial_entry>actual||
     s.progress.trials>actual-s.trial_entry||s.task_trial_entry>actual)
    return fail(work.err,errc::malformed,0,"local session paid trial binding differs from actual history");
  return true;
}

struct copy_observer {
  rs_local_domain_persistence_metrics& report;memory_budget* owners[13]{};uint64_t before[13]{};
  copy_observer(rs_local_domain_persistence_metrics& r,rs_local_domain_budgets b,rs_checkpoint_budgets native,
      memory_budget& io) noexcept:report{r}{
    for(unsigned i=0;i<8;++i)owners[i]=role(b,i);
    owners[8]=native.writer;owners[9]=native.reload_graph;owners[10]=native.reload_fold;owners[11]=native.query;owners[12]=&io;
    for(unsigned i=0;i<13;++i){
      for(unsigned j=0;j<i;++j)if(owners[j]==owners[i]){owners[i]=nullptr;break;}
      if(owners[i])before[i]=owners[i]->tracked_copy_bytes();
    }
  }
  ~copy_observer(){
    uint64_t copies{};
    for(unsigned i=0;i<13;++i)if(owners[i]){const auto n=owners[i]->tracked_copy_bytes()-before[i];
      copies=n>__UINT64_MAX__-copies?__UINT64_MAX__:copies+n;}
    report.copy_bytes=copies;
  }
};

template<class State>
bool body(output_sink& sink,header& h,byte_view native,State& owner,local::epoch& saved,local::query_state& queries,
    memory_budget& query,journal& work) noexcept {
  if(!session_trial_binding(saved,owner.refinement,work))return false;
  wire metadata{work,phase::general,sink,header_size(h.version)};if(!header_payload(metadata,h))return false;
  wire carrier{work,phase::general,sink,h.lengths[native_section]};
  if(!carrier.raw(native)||!carrier.complete())return false;
  wire identity{work,phase::identity,sink,h.lengths[identity_section]};
  if(!rs_chart_identity_detail::observation_snapshot(identity_binding(identity),owner.carrier(),true))return false;
  wire values{work,phase::value,sink,h.lengths[value_section]};
  if(!value_payload(values,owner.model,query,owner.model.limits.kernel))return false;
  wire cursor{work,phase::epoch,sink,h.lengths[epoch_section]};
  if(!epoch_payload(cursor,saved,h.leaves,owner.model.limits.kernel,h.version>=session_version))return false;
  wire summary{work,phase::epoch,sink,h.lengths[query_section]};
  if(!query_payload(summary,queries,owner.model,saved,h.score,h.ua,owner.model.limits.kernel))return false;
  if(h.version>=refinement_version){wire refinement{work,phase::epoch,sink,h.lengths[refinement_section]};
    if(!refinement_payload(refinement,owner.refinement,owner.model,saved,queries,h.score,h.ua,query,owner.model.limits.kernel))return false;}
  return true;
}

template<class State>
bool plan(header& h,byte_view native,State& owner,local::epoch& saved,local::query_state& queries,memory_budget& query,
    journal& work,uint64_t& structure,uint64_t& bytes) noexcept {
  const auto before=work.report.work;
  if(!session_trial_binding(saved,owner.refinement,work))return false;
  h.lengths[native_section]=native.size;
  wire carrier{work,phase::general};if(!carrier.raw(native)||!carrier.complete())return false;
  wire identity{work,phase::identity};
  if(!rs_chart_identity_detail::observation_snapshot(identity_binding(identity),owner.carrier(),true))return false;
  h.lengths[identity_section]=identity.cursor.position();
  wire values{work,phase::value};
  if(!value_payload(values,owner.model,query,owner.model.limits.kernel))return false;
  h.lengths[value_section]=values.cursor.position();
  wire cursor{work,phase::epoch};
  if(!epoch_payload(cursor,saved,h.leaves,owner.model.limits.kernel,h.version>=session_version))return false;
  h.lengths[epoch_section]=cursor.cursor.position();
  wire summary{work,phase::epoch};
  if(!query_payload(summary,queries,owner.model,saved,h.score,h.ua,owner.model.limits.kernel))return false;
  h.lengths[query_section]=summary.cursor.position();
  if(h.version>=refinement_version){wire refinement{work,phase::epoch};
    if(!refinement_payload(refinement,owner.refinement,owner.model,saved,queries,h.score,h.ua,query,owner.model.limits.kernel))return false;
    h.lengths[refinement_section]=refinement.cursor.position();}
  wire metadata{work,phase::general};if(!header_payload(metadata,h)||metadata.cursor.position()!=header_size(h.version))
    return work.err.code!=errc::none?false:fail(work.err,errc::invalid_graph,0,"local archive fixed header geometry differs");
  if(!header_valid(h,work)||!body_size(h,bytes,work.err)||bytes>work.limits.max_bytes||
     ogi::io::binary_trailer_size>work.limits.max_bytes-bytes)
    return work.err.code!=errc::none?false:fail(work.err,errc::resource_limit,bytes,"local archive exceeds its held byte cap");
  structure=work.report.work-before;return true;
}

bool exact_allowances(const header& h,const local::epoch& cursor,error& err) noexcept {
  return (h.Wlimit==cursor.acquisition.limit&&h.Wspent==cursor.acquisition.spent&&
    h.Plimit==cursor.persistence.limit&&h.Pspent==cursor.persistence.spent)||
    fail(err,errc::malformed,0,"local archive fixed and epoch allowance fields differ");
}
bool checked_summaries(const header& h,const local::epoch& cursor,journal& work) noexcept {
  uint64_t contexts{},outside{},unchanged{};
  for(const auto& row:cursor.rows){
    if(!work.take(1,phase::epoch)||!checked_add(contexts,row.new_contexts,contexts)||
       !checked_add(outside,uint64_t(row.outside_changed),outside)||
       !checked_add(unchanged,uint64_t(!row.new_contexts&&!row.adopted),unchanged))
      return work.err.code!=errc::none?false:fail(work.err,errc::malformed,0,"local archive durable summary overflows");
  }
  return (contexts==h.new_contexts&&outside==h.outside&&unchanged==h.no_change&&cursor.changed_parts.size()==h.changed_parts)||
    fail(work.err,errc::malformed,0,"local archive epoch summary differs");
}
template<class State> bool observe_current(State& value,memory_budget& query,journal& work) noexcept {
  const rs_fold* roots[]{&value.carrier()};buffer<local::backing_record> owners{query,true};
  uint64_t actual{};bool cancelled{};
  const bool observed=rs_locus_trajectory_detail::access::observe_backings(roots,1,query,owners,
    work.kernel(value.model.limits.kernel),actual,cancelled,work.err);
  work.report.cancelled|=cancelled;
  if(!work.absorb(actual,phase::rebuild)||!observed)return false;
  uint64_t count{};
  for(const auto& owner:owners){if(!work.take(1,phase::rebuild))return false;count+=uint64_t(owner.topology_bearing);}
  value.progress.whole_backings=count;return true;
}
template<class State> bool exact_summary(const header& h,const State& state,error& err) noexcept {
  const auto& observed=state.carrier().observations();const auto& p=state.progress;
  return (state.model.leaves==h.leaves&&state.model.sites==h.sites&&state.model.classes==h.classes&&
    observed.leaf_count()==h.leaves&&observed.site_count()==h.sites&&observed.class_count()==h.classes&&
    p.logical_local_entries==h.entries&&p.changed_parts==h.changed_parts&&p.new_contexts==h.new_contexts&&
    p.no_change==h.no_change&&p.outside_projections==h.outside)||
    fail(err,errc::malformed,0,"local archive durable summary differs from owned values/history");
}
template<class State> void restore_summary(const header& h,State& owner) noexcept {
  owner.progress.outcome=rs_local_spr_outcome(h.outcome);owner.progress.stop=rs_locus_trajectory_stop(h.stop);
  owner.progress.retired_ports=h.retired_ports;owner.progress.retired_contexts=h.retired_contexts;
  for(size_t i=0;i<owner.cursor.rows.size();++i){const auto& row=owner.cursor.rows[i];auto& detail=owner.details[i];
    detail.initial_rng=row.initial_rng;detail.next_rng=row.next_rng;detail.moves=row.moves;detail.starts=row.starts;
    detail.new_contexts=row.new_contexts;detail.changed_parts=row.changed_parts.count;detail.committed=true;
    detail.adopted=row.adopted;detail.outside_changed=row.outside_changed;detail.no_change=!row.new_contexts&&!row.adopted;
    detail.detail_available=false;
  }
}
bool current_roles(const header& h,rs_local_domain_budgets budgets,const load_options& output,
    rs_checkpoint_budgets native,memory_budget& io,error& err) noexcept {
  for(unsigned i=0;i<8;++i)if(role(budgets,i)->limit()>h.budgets[i])
    return fail(err,errc::resource_limit,i,"local archive current memory role exceeds saved ceiling");
  const memory_budget* transient[]{native.writer,native.reload_graph,native.reload_fold,native.query,&io};
  for(unsigned i=0;i<5;++i)if(transient[i]->limit()>h.budgets[8+i])
    return fail(err,errc::resource_limit,8+i,"local archive current persistence role exceeds saved ceiling");
  return uint64_t(output.storage)==h.storage||fail(err,errc::unsupported,0,"local archive storage policy differs");
}
template<class State> bool bind_save_ceilings(State& value,rs_checkpoint_budgets native,memory_budget& io,
    rs_chart_persistence_limits& limits,error& err) noexcept {
  const uint64_t current[]{native.writer->limit(),native.reload_graph->limit(),native.reload_fold->limit(),native.query->limit(),io.limit()};
  if(value.persistence_bound){
    for(unsigned i=0;i<5;++i)if(current[i]>value.persistence_ceilings[i])
      return fail(err,errc::resource_limit,i,"local archive persistence role exceeds its retained ceiling");
    // Wire guards are requests that can be narrowed for this call. Unlike
    // allocator role limits, a larger default need not reject continuation.
    limits.max_bytes=minimum(limits.max_bytes,value.persistence_max_bytes);
    limits.max_record_bytes=minimum(limits.max_record_bytes,value.persistence_max_record_bytes);
  }
  // An admitted first attempt binds real zeros too. Later failed attempts
  // cannot discard smaller explicit limits and retry with a larger default.
  // This is a per-operation policy, not cumulative P remaining or a reserved
  // spend. A larger later request clamps to the retained bound.
  value.persistence_work_limit=minimum(limits.work.max_work,
    value.persistence_bound?value.persistence_work_limit:maximum_work);
  for(unsigned i=0;i<5;++i)value.persistence_ceilings[i]=current[i];
  value.persistence_max_bytes=limits.max_bytes;value.persistence_max_record_bytes=limits.max_record_bytes;
  value.persistence_bound=true;return true;
}
template<class State> void bind_restore_ceilings(State& value,const header& h,rs_checkpoint_budgets native,
    memory_budget& io,const rs_chart_persistence_limits& limits) noexcept {
  const uint64_t current[]{native.writer->limit(),native.reload_graph->limit(),native.reload_fold->limit(),native.query->limit(),io.limit()};
  for(unsigned i=0;i<5;++i)value.persistence_ceilings[i]=minimum(current[i],h.budgets[8+i]);
  value.persistence_max_bytes=minimum(limits.max_bytes,h.archive_limit);
  value.persistence_max_record_bytes=minimum(limits.max_record_bytes,h.record_limit);
  value.persistence_work_limit=minimum(limits.work.max_work,h.persistence_work_limit);value.persistence_bound=true;
}
bool readback_admission(const char* path,uint64_t archive_bytes,memory_budget& io,error& err) noexcept {
  size_t length{};while(length<4096&&path[length])++length;
  if(length==4096)return fail(err,errc::resource_limit,length,"local archive path exceeds4095 bytes");
  constexpr char suffix[]=".tmp.XXXXXX";
  uint64_t paths{},needed{};
  // owned_native_file retains both exact path banks, each with its existing
  // memory_budget header. The complete outer mapping coexists with those,
  // the already charged inner native mapping and the staged epoch banks.
  return (checked_mul(length,2,paths)&&checked_add(paths,1+sizeof suffix+4*sizeof(uint64_t),paths)&&
    checked_add(paths,archive_bytes,needed)&&io.current()<=io.limit()&&needed<=io.limit()-io.current())||
    fail(err,errc::resource_limit,archive_bytes,"local archive cannot admit exact readback overlap in its IO role");
}
bool bind_restore(journal& work,const header& h,uint64_t entry_extra) noexcept {
  const auto available=h.Plimit-h.Pspent;
  if(entry_extra>available||!work.extra||*work.extra>available)
    return fail(work.err,errc::resource_limit,work.report.work,"local archive saved persistence allowance is exhausted");
  work.extra_limit=available;
  work.operation_limit=minimum(minimum(work.operation_limit,h.persistence_work_limit),available-entry_extra);
  return work.report.work<=work.operation_limit||
    fail(work.err,errc::resource_limit,work.report.work,"local archive header exhausted persistence allowance");
}
} // namespace

bool rs_local_domain::checkpoint(const char* path,rs_checkpoint_budgets native,memory_budget& io,
    rs_chart_persistence_limits limits,rs_local_domain_persistence_metrics& report,error& err) noexcept {
  report={};
  if(!data_||!data_->carrier().usable()||!data_->verification.completed)
    return fail(err,errc::invalid_graph,0,"local archive needs a ready verified local owner");
  if(data_->prepared||data_->ordinary)return fail(err,errc::invalid_graph,0,"local archive requires publishing or discarding the open prepared session");
  if(!valid_path(path,err)||!rs_local_domain_access::valid_budgets(data_->budgets,data_->output,err)||
     !private_roles(data_->budgets,native,io,err))return false;
  report.attempted=true;
  if(!bind_save_ceilings(*data_,native,io,limits,err)||!limits.max_bytes||!limits.max_record_bytes)
    return err.code!=errc::none?false:fail(err,errc::resource_limit,0,"local archive persistence bounds are empty");
  copy_observer copies{report,data_->budgets,native,io};
  journal work{limits,report,err};work.live=&data_->cursor.persistence;
  work.operation_limit=minimum(work.operation_limit,data_->persistence_work_limit);
  rs_local_domain_access::refresh(*data_);
  scratch_native scratch{io};native_detail::owned_native_file file{io};
  bool done=[&]() noexcept {
    if(!work.take(0,phase::general)||!scratch.create(path,err))return false;
    rs_checkpoint_limits checkpoint{};checkpoint.work.max_work=work.remaining();
    checkpoint.max_output_bytes=minimum(limits.max_bytes,limits.max_record_bytes);
    checkpoint.max_record_bytes=minimum(limits.max_record_bytes,data_->output.max_record_bytes);
    checkpoint.max_nodes=data_->output.max_nodes;checkpoint.max_edges=data_->output.max_edges;
    checkpoint.storage=data_->output.storage;checkpoint.cancellation=limits.cancellation;
    const bool saved=data_->carrier().checkpoint_native(scratch.path.data(),native,checkpoint,report.carrier,err);
    report.cancelled|=report.carrier.cancelled;
    if(!work.absorb(report.carrier.work,phase::rebuild)||!saved||!scratch.remember(err)||!work.take(0,phase::general))return false;
    if(report.carrier.source_score_reused||!report.carrier.source_score.completed||!report.carrier.reload_score.completed||
       report.carrier.source_score.score!=data_->verification.score||report.carrier.source_score.ua_score!=data_->verification.ua_score)
      return fail(err,errc::invalid_graph,0,"local archive fresh whole source/reload authority differs");
    {
      mapping inner;
      if(!inner.open(scratch.path.data(),io,work,1))return false;
      const auto native_bytes=inner.view();
      if(native_bytes.size!=report.carrier.wire.encoded_bytes)
        return fail(err,errc::invalid_graph,0,"local archive native frame size differs after verification");
      local::epoch saved_epoch{io};local::metrics snapshot{};
      const bool copied=local::copy_epoch(saved_epoch,data_->cursor,work.kernel(data_->model.limits.kernel),snapshot,err);
      report.cancelled|=snapshot.cancelled;
      if(!work.absorb(snapshot.work,phase::epoch)||!copied)return false;
      saved_epoch.persistence=data_->cursor.persistence;
      if(!work.take(1+8+local::query_summary_cells,phase::epoch))return false;
      auto saved_queries=data_->queries;saved_queries.policy.family.kernel.cancellation={};
      io.note_copy(sizeof(saved_queries));
      auto h=describe(*data_,report.carrier,native,io,limits);uint64_t structure{},body_bytes{};
      if(!plan(h,native_bytes,*data_,saved_epoch,saved_queries,*native.query,work,structure,body_bytes))return false;
      uint64_t tail{},six_bytes{},two_structure{},target{};
      // Two measured structural passes: actual write and exact regeneration.
      // Body byte gates are cursor delivery/hash1 + outer hash1 on write,
      // readback outer hash1 and cursor delivery/hash1 + comparison1 + outer
      // hash1 on compare; trailers24+24 and three mapping progress gates.
      if(!checked_mul(structure,2,two_structure)||!checked_mul(body_bytes,6,six_bytes)||
         !checked_add(two_structure,six_bytes,tail)||!checked_add(tail,51,tail)||
         tail>work.remaining()||!checked_add(data_->cursor.persistence.spent,tail,target))
        return fail(err,errc::resource_limit,work.report.work,"local archive cannot reserve its complete self-accounted save tail");
      h.Pspent=target;saved_epoch.persistence=data_->cursor.persistence;saved_epoch.persistence.spent=target;
      if(!exact_allowances(h,saved_epoch,err)||!readback_admission(path,body_bytes+ogi::io::binary_trailer_size,io,err)||
         !file.create(path,err))return false;
      native_save_metrics written{};
      {
        native_detail::writer writer{*native.writer,err,written,file.output()};
        if(!writer.prepare()||!writer.attach())return false;
        output_sink output{work,&writer};
        if(!body(output,h,native_bytes,*data_,saved_epoch,saved_queries,*native.query,work)||output.bytes!=body_bytes)
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local archive planned body extent differs");
        ogi::io::binary_trailer trailer{};
        const auto* ending=h.version==session_version?session_ending:h.version==refinement_version?refinement_ending:archive_ending;
        if(ogi::io::make_binary_trailer(output.bytes,output.hash,{ending,sizeof archive_ending},trailer)!=ogi::io::binary_cursor_error::none)
          return fail(err,errc::overflow,output.bytes,"local archive trailer cannot be encoded");
        if(!work.take(sizeof trailer.bytes,phase::general)||!writer.raw({trailer.bytes,sizeof trailer.bytes,0})||!writer.finish())return false;
      }
      report.bytes=body_bytes+ogi::io::binary_trailer_size;
      if(written.bytes_written!=report.bytes||written.encoded_bytes!=report.bytes)
        return fail(err,errc::invalid_graph,report.bytes,"local archive writer byte count differs");
      {
        mapping reopened;byte_view readback{};
        if(!reopened.open(file.path(),io,work)||!frame(reopened,h,work,readback))return false;
        output_sink check{work,nullptr,readback,0,ogi::fnv1a_init(),true};
        if(!body(check,h,native_bytes,*data_,saved_epoch,saved_queries,*native.query,work)||check.bytes!=readback.size||!reopened.finish(err))
          return err.code!=errc::none?false:fail(err,errc::invalid_graph,check.bytes,"local archive exact readback did not complete");
      }
      if(data_->cursor.persistence.spent!=target)
        return fail(err,errc::invalid_graph,work.report.work,"local archive planned and actual persistence WORK differ");
      if(!inner.finish(err))return false;
    }
    if(!scratch.finish(err)||!work.take(0,phase::general)||!file.publish_no_replace(err))return false;
    return true;
  }();
  file.cancel();error cleanup{};const bool cleaned=scratch.finish(cleanup);
  report.temporary_created=file.temporary_created()||scratch.owner.directory_created();
  report.temporary_cleaned=file.temporary_cleaned()&&cleaned&&scratch.owner.directory_cleaned();
  if(!done&&err.code==errc::none&&cleanup.code!=errc::none)err=cleanup;
  rs_local_domain_access::refresh(*data_);report.domain=data_->progress;
  report.completed=report.published=done;return done;
}

bool rs_local_domain::restore(const char* path,rs_local_domain_budgets budgets,const load_options& output,
    rs_checkpoint_budgets native,memory_budget& io,rs_chart_persistence_limits limits,
    uint64_t& extra_persistence_work,rs_local_domain_persistence_metrics& report,error& err) noexcept {
  return restore_selected(path,budgets,output,native,io,limits,extra_persistence_work,report,err,0);
}
bool rs_local_domain::restore_selected(const char* path,rs_local_domain_budgets budgets,const load_options& output,
    rs_checkpoint_budgets native,memory_budget& io,rs_chart_persistence_limits limits,
    uint64_t& extra_persistence_work,rs_local_domain_persistence_metrics& report,error& err,uint64_t reserve) noexcept {
  report={};
  if(data_)return fail(err,errc::invalid_graph,0,"local archive restore needs an empty local owner");
  if(!rs_local_domain_access::generation_available(*this,err))return false;
  if(!valid_path(path,err)||!rs_local_domain_access::valid_budgets(budgets,output,err)||
     !private_roles(budgets,native,io,err)||!limits.max_bytes||!limits.max_record_bytes||extra_persistence_work>maximum_work)
    return err.code!=errc::none?false:fail(err,errc::invalid_graph,0,"local archive restore bounds are invalid");
  report.attempted=true;copy_observer copies{report,budgets,native,io};journal work{limits,report,err};
  const auto entry_extra=extra_persistence_work;work.extra=&extra_persistence_work;
  work.operation_limit=minimum(work.operation_limit,maximum_work-entry_extra);
  state* staged{};
  const bool done=[&]() noexcept {
    mapping input;if(!input.open(path,io,work))return false;report.bytes=input.view().size;
    header h{};
    if(!read_header(input,work,h)||!header_valid(h,work))return false;
    if(reserve&&h.policy>=2)
      return fail(err,errc::unsupported,0,"large local archive fork is unsupported");
    if(!bind_restore(work,h,entry_extra)||!current_roles(h,budgets,output,native,io,err))return false;
    if(reserve>work.operation_limit||work.report.work>work.operation_limit-reserve)
      return fail(err,errc::resource_limit,work.report.work,"local fork cannot hold its import terminal cells");
    work.operation_limit-=reserve;
    byte_view archive{},sections[section_count]{};uint64_t checksum{};
    if(!frame(input,h,work,archive,&checksum)||!split(archive,h,sections,err)||!work.take(0,phase::general))return false;
    auto* allocation=budgets.controller->allocate(sizeof(state),err);if(!allocation)return false;
    auto bounded_output=output;
    bounded_output.max_nodes=minimum(output.max_nodes,h.max_nodes);
    bounded_output.max_edges=minimum(output.max_edges,h.max_edges);
    // Native records and complete outer sections have independent policies.
    // Header/frame validation above already enforces the outer wire minima.
    bounded_output.max_record_bytes=minimum(output.max_record_bytes,h.output_record_limit);
    staged=::new(allocation) state{budgets,bounded_output};
    staged->imported_archive_bytes=report.bytes;staged->imported_archive_checksum=checksum;
    bind_restore_ceilings(*staged,h,native,io,limits);
    {
      graph loaded{};auto graph_options=bounded_output;graph_options.memory=native.reload_graph;graph_options.workers=1;
      if(!work.take(1,phase::rebuild)||!load_native(sections[native_section],graph_options,loaded,err)||!work.take(0,phase::rebuild)||
         !finalize_graph(loaded,graph_options,err)||!work.take(0,phase::rebuild))return false;
      report.carrier.reload_nodes=loaded.nodes.size();report.carrier.reload_edges=loaded.edges.size();
      auto owned=graph_options;owned.memory=budgets.observations;
      rs_fold_metrics preparation{};
      const bool prepared=staged->carrier().initialize_checkpoint(loaded,owned,rs_normalization(h.normalization),
        {work.remaining()},preparation,err);
      report.carrier.work=preparation.work;report.carrier.reload_work=preparation.work;
      if(!work.absorb(preparation.work,phase::rebuild)||!prepared||!work.take(0,phase::rebuild))return false;
    }
    const auto& observed=staged->carrier().observations();
    if(observed.leaf_count()!=h.leaves||observed.site_count()!=h.sites||observed.class_count()!=h.classes)
      return fail(err,errc::malformed,0,"local archive native observation dimensions differ");
    const bool scored=staged->carrier().score({work.remaining()},staged->verification,err,native.query);
    report.carrier.reload_score=staged->verification;
    if(!add(report.carrier.work,staged->verification.work,err)||!add(report.carrier.verification_work,staged->verification.work,err)||
       !work.absorb(staged->verification.work,phase::rebuild)||!scored||!work.take(0,phase::rebuild))return false;
    if(staged->verification.score!=h.score||staged->verification.ua_score!=h.ua)
      return fail(err,errc::malformed,0,"local archive freshly reloaded whole TOTAL/UA differ");
    wire identity{work,phase::identity,sections[identity_section]};
    if(!rs_chart_identity_detail::observation_snapshot(identity_binding(identity),staged->carrier(),true))return false;
    rs_context_limits kernel{.work={work.remaining()},.max_classes=h.classes,.tile_classes=64,.cancellation=limits.cancellation};
    wire values{work,phase::value,sections[value_section]};
    if(!value_payload(values,staged->model,*native.query,kernel))return false;
    wire cursor{work,phase::epoch,sections[epoch_section]};
    if(!epoch_payload(cursor,staged->cursor,h.leaves,kernel,h.version>=session_version)||!exact_allowances(h,staged->cursor,err)||
       !checked_summaries(h,staged->cursor,work))return false;
    const auto profile=local::experiment_profile(staged->cursor.policy.experiment);
    if(h.policy!=profile.archive_tag)
      return fail(err,errc::malformed,0,"local archive policy tag and epoch profile differ");
    if(profile.large&&(staged->carrier().node_count()>staged->cursor.policy.search.local.max_nodes||
       h.classes>staged->cursor.policy.search.local.kernel.max_classes))
      return fail(err,errc::malformed,0,"large local archive carrier exceeds its saved source-node or class policy");
    if(h.version==legacy_version&&staged->cursor.policy.experiment!=rs_locus_experiment_kind::legacy)
      return fail(err,errc::malformed,0,"legacy local archive cannot contain a fresh experiment epoch");
    if(!work.take(1,phase::epoch))return false;
    if(staged->model.leaves!=h.leaves||staged->model.sites!=h.sites||staged->model.classes!=h.classes)
      return fail(err,errc::malformed,0,"local archive model dimensions differ from its freshly verified carrier");
    local::metrics bound{};
    const bool cross_bound=local::validate_epoch_model(staged->model,staged->cursor,
      work.kernel(staged->model.limits.kernel),bound,err);
    report.cancelled|=bound.cancelled;
    if(!work.absorb(bound.work,phase::epoch)||!cross_bound)return false;
    if(h.version>=archive_version){
      wire summary{work,phase::epoch,sections[query_section]};
      if(!query_payload(summary,staged->queries,staged->model,staged->cursor,h.score,h.ua,staged->model.limits.kernel))return false;
    }else{
      // Explicit staged v1 import: defaults carry no bound query policy,
      // counters, authority or reset of the literal acquisition epoch.
      staged->queries={};local::metrics imported{};
      const bool valid=local::validate_query(staged->queries,staged->model,staged->cursor,h.score,h.ua,
        work.kernel(staged->model.limits.kernel),imported,err);
      report.cancelled|=imported.cancelled;
      if(!work.absorb(imported.work,phase::epoch)||!valid)return false;
    }
    if(h.version>=refinement_version){wire refinement{work,phase::epoch,sections[refinement_section]};
      if(!refinement_payload(refinement,staged->refinement,staged->model,staged->cursor,staged->queries,h.score,h.ua,
          *native.query,staged->model.limits.kernel))return false;
    }else{
      // v1/v2 contain committed rows, not a complete failed-prefix trial
      // journal. A later explicit fork supplies the honest inherited total.
      staged->refinement.trials_known=false;staged->refinement.acquisition_trials=0;
    }
    if(!session_trial_binding(staged->cursor,staged->refinement,work))return false;
    // A smaller current byte role is valid; no restored record grants the
    // caller a larger owner or a new W/P default. Rebuild uses saved policy.
    auto rebuild=work.kernel(staged->model.limits.kernel);
    rebuild.work.max_work=minimum(rebuild.work.max_work,staged->model.limits.kernel.work.max_work);
    rebuild.work.max_work=minimum(rebuild.work.max_work,staged->cursor.policy.search.local.kernel.work.max_work);
    rebuild.max_classes=minimum(rebuild.max_classes,staged->cursor.policy.search.local.kernel.max_classes);
    rebuild.tile_classes=minimum(rebuild.tile_classes,staged->cursor.policy.search.local.kernel.tile_classes);
    rs_conditional_chart_update_metrics compiled{};
    const bool ready=conditional::configuration_access::initialize_local(staged->language,staged->carrier(),staged->model,
      *budgets.domain,*native.query,rebuild,compiled,err);
    report.cancelled|=compiled.update.cancelled;
    if(!work.absorb(compiled.update.work,phase::rebuild)||!ready||!work.take(0,phase::rebuild))return false;
    restore_summary(h,*staged);
    if(!observe_current(*staged,*native.query,work))return false;
    rs_local_domain_access::refresh(*staged);
    if(!exact_summary(h,*staged,err))return false;
    uint64_t restored_spent{};
    if(!checked_add(h.Pspent,extra_persistence_work,restored_spent)||restored_spent>h.Plimit)
      return fail(err,errc::resource_limit,extra_persistence_work,"local archive restore exhausted cumulative persistence WORK");
    staged->cursor.persistence.spent=restored_spent;
    for(auto& section:sections)section={};
    archive={};
    if(!input.finish(err)||!work.take(0,phase::general))return false;
    rs_local_domain_access::refresh(*staged);return true;
  }();
  if(!done){rs_local_domain_access::destroy(staged,*budgets.controller);return false;}
  rs_local_domain_access::installed(*this);
  data_=staged;memory_=budgets.controller;report.domain=data_->progress;
  report.carrier.normalization=report.carrier.reload_normalization=data_->carrier().metrics().normalization;
  report.carrier.logical_leaves=data_->carrier().observations().leaf_count();report.carrier.sites=data_->carrier().observations().site_count();
  report.carrier.classes=data_->carrier().observations().class_count();report.carrier.status=rs_status::complete;
  report.carrier.completed=report.carrier.verified=true;
  report.completed=report.published=report.restored=true;return true;
}
} // namespace ogi_phylo
