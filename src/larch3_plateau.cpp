#include <larch3/larch3_plateau.hpp>

#include "larch3_plateau_internal.hpp"
#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_owner.hpp"
#include "larch3_plateau_pairs.hpp"
#include "larch3_plateau_pure.hpp"
#include "larch3_plateau_regions.hpp"
#include "larch3_plateau_spr.hpp"

#include <larch3/larch3_workspace.hpp>
#include <larch3/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/coro/deadline_stop.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_buffered_fd_sink.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/platform/affinity.hpp>
#include <ogi/sha256.hpp>
#include <unistd.h>

namespace matsen::larch3::plateau {
uint64_t worker_seed(uint64_t seed,uint64_t lane,uint64_t attempt) noexcept {
  if(!lane&&!attempt)return seed;
  char seed_digits[20],lane_digits[20],attempt_digits[20];
  const auto seed_size=ogi::try_format_decimal_u64(seed_digits,sizeof(seed_digits),seed);
  const auto lane_size=ogi::try_format_decimal_u64(lane_digits,sizeof(lane_digits),lane);
  const auto attempt_size=ogi::try_format_decimal_u64(attempt_digits,sizeof(attempt_digits),attempt);
  if(!seed_size||!lane_size||!attempt_size)ogi::trap();
  const ogi::string_view fields[]{
    {seed_digits,*seed_size},":worker:",{lane_digits,*lane_size},":",{attempt_digits,*attempt_size}
  };
  char input[70];
  const auto size=ogi::try_build_c_string(input,sizeof(input),fields,sizeof(fields)/sizeof(fields[0]));
  ogi::sha256_digest hash{};
  if(!size||!ogi::sha256({reinterpret_cast<const uint8_t*>(input),*size},hash))ogi::trap();
  uint64_t value{};
  for(size_t i=0;i<8;++i)value=(value<<8)|hash.bytes[i];
  return value;
}
} // namespace matsen::larch3::plateau

namespace matsen::larch3 {
namespace {
using namespace plateau;
using ogi::io::byte_sink;
using ogi::io::json_writer;
constexpr uint64_t mib=uint64_t{1}<<20,ns=1000000000;
constexpr uint64_t no_score=__UINT64_MAX__;
constexpr uint64_t normal_work=40000000,full_work=600000000000;
constexpr uint64_t source_nodes=120000,source_edges=240000;
constexpr size_t path_capacity=4096;
using path_buffer=char[path_capacity];

uint64_t low(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
uint64_t high(uint64_t a,uint64_t b) noexcept {return a>b?a:b;}

bool run_path(path_buffer& path,ogi::string_view dir,ogi::string_view name,error& err) noexcept {
  const ogi::string_view segments[]{dir,"/",name};
  return bool(ogi::try_build_c_string(path,sizeof(path),segments,3))||
    fail(err,errc::overflow,0,"optimization output path too long");
}

bool numbered_path(path_buffer& path,const char* dir,ogi::string_view prefix,uint64_t value,
    ogi::string_view suffix,error& err) noexcept {
  char digits[20];
  const auto size=ogi::try_format_decimal_u64_padded(digits,sizeof(digits),value,6);
  if(!size)return fail(err,errc::overflow,value,"optimization file number too long");
  const ogi::string_view segments[]{dir,"/",prefix,{digits,*size},suffix};
  return bool(ogi::try_build_c_string(path,sizeof(path),segments,5))||
    fail(err,errc::overflow,0,"optimization output path too long");
}

struct cpu_placement {
  uint32_t threads{1};
  bool pinned{};
};

bool choose_cpu_placement(const plateau_options& options,cpu_placement& placement,error& err) noexcept {
  ogi::platform::cpu_mask allowed;
  const auto status=ogi::platform::read_current_affinity(allowed);
  if(!options.explicit_cpu_list){
    uint64_t count{};
    if(!status)for(unsigned cpu=0;cpu<ogi::platform::cpu_mask::cpu_limit;++cpu)count+=allowed.contains(cpu);
    if(!count){
      const auto online=::sysconf(_SC_NPROCESSORS_ONLN);
      count=online>0?uint64_t(online):1;
    }
    if(options.threads)count=low(count,options.threads);
    placement.threads=uint32_t(low(count,ogi::platform::cpu_mask::cpu_limit));
    return true;
  }
  if(status)return fail(err,errc::io,0,"could not inspect available CPUs");
  ogi::platform::cpu_topology chosen[4]{};
  for(unsigned i=0;i<4;++i){
    const auto cpu=options.cpus[i];
    auto& id=chosen[i];
    if(!allowed.contains(cpu)||ogi::platform::read_cpu_topology(cpu,id))
      return fail(err,errc::invalid_graph,cpu,"select available CPUs on distinct physical cores");
    for(unsigned j=0;j<i;++j)
      if(id.package==chosen[j].package&&id.core==chosen[j].core)
        return fail(err,errc::invalid_graph,cpu,"select available CPUs on distinct physical cores");
  }
  placement={4,true};
  return true;
}

bool start_deadline(ogi::deadline_stop& timer,uint64_t end,error& err) noexcept {
  const auto status=timer.start({int64_t(end/ns),int32_t(end%ns)});
  return !status||fail(err,errc::resource_limit,unsigned(status),"could not start optimization deadline watcher");
}

workspace_options owner_options(uint64_t bytes,ogi::stop_token stop,bool sparse,bool adaptive) noexcept {
  workspace_options options{};
  options.aggregate_bytes=bytes;
  options.controller_bytes=low(2048*mib,bytes/5);
  options.working_bytes=low(256*mib,bytes/10);
  options.score_bytes=low(1024*mib,bytes/9);
  options.merge_bytes=low(2048*mib,bytes/5);
  options.output_bytes=low(512*mib,bytes/10);
  options.max_nodes=200000;options.max_edges=400000;
  options.max_search_nodes=200000;options.max_search_leaves=100000;
  options.max_active_sites=30000;options.max_node_site_work=full_work;
  options.genome_access=fitch_genome_access::stream_bulk;
  options.emission=fitch_emission::transition_journal;
  options.max_journal_entries=10000000;
  options.cancellation=stop;
  auto& chart=options.native_chart.limits;
  chart={.max_work=300000000000,.max_combinations=1000000,.max_states=1000000,.max_patterns=1000000,
    .max_nodes=source_nodes,.max_edges=source_edges,.cancellation=stop,.relaxation=false,
    .sparse_profiles=sparse,.adaptive_profiles=adaptive};
  return options;
}

fitch_options producer_fitch() noexcept {
  return {.tile_sites=64,.max_active_sites=30000,.max_node_site_work=full_work,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,
    .max_journal_entries=10000000};
}

enum class producer_kind {pure,regional,paid,repair,paths,exchange};
struct menu_item {producer_kind kind;int depth;bool wide{},chains{},portfolio{};uint64_t loss_rows{1};};
struct job_menu {
  // One pure and one regional pass, four paid depths, one optional
  // wide pass, at most one repair job per paid job, paths and exchange.
  menu_item items[2+2*5+2]{};
  size_t count{};
  job_menu(const plateau_options& options,bool deep) noexcept {
    // Explicit donors can pay immediately even on a short handoff.
    if(options.donor_count)items[count++]={producer_kind::exchange,0};
    items[count++]={producer_kind::pure,0};
    const int regional_before=options.paid_first?2:(deep?1:0);
    auto add_paid=[&](int depth,bool wide,bool chains){
      items[count++]={producer_kind::paid,depth,wide,chains};
      if(options.repair)items[count++]={producer_kind::repair,depth,wide,chains,options.repair_portfolio,options.repair_loss_rows};
    };
    auto add_paths=[&]{
      if(options.path_releases)
        items[count++]={producer_kind::paths,3,false,false,options.repair_portfolio,options.repair_loss_rows};
    };
    for(int depth=0;depth<4;++depth){
      if(depth==regional_before){
        // The small indexed pass can repair a fresh donor exchange. On
        // large inputs a regional pass may exhaust the remaining deadline.
        if(options.paid_first)add_paths();
        items[count++]={producer_kind::regional,0};
      }
      add_paid(depth,false,false);
    }
    if(options.wide_releases||options.chain_releases)add_paid(3,true,options.chain_releases);
    if(!options.paid_first)add_paths();
    if(options.clade_exchange&&!options.donor_count)items[count++]={producer_kind::exchange,0};
  }
};
const char* producer_name(producer_kind kind) noexcept {
  switch(kind){
    case producer_kind::pure:return "pure";
    case producer_kind::regional:return "regional";
    case producer_kind::paid:return "paid";
    case producer_kind::repair:return "repair";
    case producer_kind::paths:return "paths";
    case producer_kind::exchange:return "exchange";
  }
  return "invalid";
}

struct job_result {
  const char* stop{"unavailable"};
  uint64_t work{},publication_work{},trials{},selected{},attempted{},offers{};
  uint64_t regional_seed{},reserve_ns{},save_ns{},bytes_written{};
  plateau_detail::pair_report prices{};
  exchange_result exchanged{};
  uint64_t exchange_inputs{},exchange_duplicates{},tie_products{},remaining_products{};
  bool complete{},regional_sparse{},regional_adaptive{};
  unsigned regional_chart_stop{};
  uint64_t regional_chart_work{},guided_targets{},moved_targets{},top_priority{};
};

bool save_checkpoint(workspace& space,object_handle handle,const char* path,memory_budget& writer,
    native_save_metrics& metrics,error& err) noexcept {
  const auto* graph=space.graph_view(handle,err);
  return graph&&save_native_bounded_atomic(*graph,path,__UINT64_MAX__,writer,err,metrics);
}

// Exact file equality can remove repeated inputs. Equal scores, hashes and
// differing internal labels alone cannot justify merging two donor files.
bool duplicate_file(const char* a,const char* b,bool& same,uint64_t& compared,error& err,
                    uint64_t limit=no_score) noexcept {
  same=ogi::string_view{a}==b;
  if(same)return true;
  ogi::io::readonly_file_status left{},right{};
  if(ogi::io::inspect_path(a,left)||ogi::io::inspect_path(b,right)||
     !left.regular||!right.regular||left.negative_size||right.negative_size)
    return fail(err,errc::io,0,"cannot inspect donor files");
  if(left.bytes!=right.bytes)return true;
  if(left.bytes>512*mib||compared>limit||left.bytes>(limit-compared)/2)
    return fail(err,errc::resource_limit,left.bytes,"donor comparison exceeds byte limit");
  compared+=2*left.bytes;
  uint8_t x[8192],y[8192];
  return !ogi::io::compare_regular_files(a,b,{x,sizeof(x)},{y,sizeof(y)},left.bytes,same)||
    fail(err,errc::io,0,"cannot compare exchange donors");
}

struct output_state {
  const char* dir{};
  uint8_t ledger_bytes[16*1024]{};
  ogi::io::owned_buffered_fd_sink ledger{};
  uint64_t best_total{no_score},best_ua{};
  bool have_best{};
  path_buffer best{};
  uint64_t serial{},last_chart_ns{},neutral_retained{},last_write_ns{};
  // All of these files are already checked and owned by this invocation.
  // Paths never refer to temporary SPR slots. A score tie may carry a new
  // derivation. Equal prices therefore do not collapse into one entry.
  static constexpr size_t history_capacity=4;
  struct retained_offer {path_buffer path{};uint64_t total{},sequence{};};
  retained_offer history[history_capacity]{};
  path_buffer spr_paths[spr_donor_capacity]{};
  path_buffer explicit_paths[plateau_options::donor_capacity]{};
  size_t spr_count{};
  uint64_t history_sequence{},history_duplicates{},history_compare_bytes{},exchange_tie_at{no_score};
  bool collect_history{};

  byte_sink ledger_sink() noexcept {return ogi::io::buffered_writer_sink(ledger);}

  bool begin(error& err) noexcept {
    path_buffer name{};
    if(!run_path(name,dir,"LEDGER.jsonl",err))return false;
    return (!ledger.open_exclusive(name,0600)&&!ledger.bind_buffer({ledger_bytes,sizeof(ledger_bytes)}))||
      fail(err,errc::io,0,"could not create optimization ledger");
  }

  bool remember(const char* candidate,uint64_t total,uint64_t ua,error& err) noexcept {
    if(have_best&&total>=best_total)return true;
    const ogi::string_view path[]{candidate};
    if(ua>total||!ogi::try_build_c_string(best,sizeof(best),path,1))
      return fail(err,errc::invalid_graph,total,"invalid best checked candidate");
    best_total=total;best_ua=ua;have_best=true;
    return true;
  }

  bool retain(const char* candidate,uint64_t total,error& err) noexcept {
    if(!collect_history||(total>best_total&&total-best_total>4))return true;
    bool duplicate{};
    for(size_t i=0;i<spr_count;++i){
      if(!duplicate_file(candidate,spr_paths[i],duplicate,history_compare_bytes,err))return false;
      if(duplicate){++history_duplicates;return true;}
    }
    auto* worst=&history[0];
    for(auto& slot:history){
      if(!slot.sequence){worst=&slot;break;}
      if(slot.total==total){
        if(!duplicate_file(candidate,slot.path,duplicate,history_compare_bytes,err))return false;
        if(duplicate){++history_duplicates;return true;}
      }
      if(slot.total>worst->total||(slot.total==worst->total&&slot.sequence<worst->sequence))worst=&slot;
    }
    if(worst->sequence&&worst->total<total)return true;
    const ogi::string_view path[]{candidate};
    if(!ogi::try_build_c_string(worst->path,sizeof(worst->path),path,1))
      return fail(err,errc::overflow,0,"checked exchange donor path overflow");
    worst->total=total;worst->sequence=++history_sequence;
    return true;
  }

  bool checkpoint(plateau_owner& owner,const plateau_tree& witness,error& err) noexcept {
    if(have_best&&witness.total>=best_total)return true;
    path_buffer file{};
    if(!numbered_path(file,dir,"checkpoint-",owner.generation(),".pb",err))return false;
    memory_budget writer{4*mib};native_save_metrics metrics{};
    if(!save_checkpoint(owner.space(),witness.handle,file,writer,metrics,err))return false;
    last_write_ns=metrics.total_ns;
    return remember(file,witness.total,witness.ua,err);
  }

  bool clean_ledger(error& err) noexcept {
    return !ledger.finish()||fail(err,errc::io,0,"could not close optimization ledger");
  }
};

bool offer_file(plateau_owner& owner,output_state& output,const char* path,uint64_t total,uint64_t ua,
    uint64_t end,bool& complete,error& err,bool retain=true) noexcept {
  if(!output.remember(path,total,ua,err))return false;
  if(retain&&!output.retain(path,total,err))return false;
  const auto current=owner.exact_total();
  const auto previous=owner.generation();
  const bool neutral=total>=current;
  if(neutral&&(total-current>4||output.neutral_retained>=16)){
    json_writer record{output.ledger_sink()};
    record.object().field("event","enrichment-offer-screened").field("TOTAL",total)
      .field("reason","retention_allowance").end();
    return record.finish_line(false)||fail(err,errc::io,0,"could not write enrichment admission report");
  }
  if(clock_ns()>=end)return fail(err,errc::resource_limit,0,"enrichment admission reached its deadline");
  const auto began=clock_ns();
  plateau_admission receipt{};
  const char* files[]{path};
  const bool handled=owner.offer(files,1,receipt,err);
  if(!handled&&(!owner.healthy()||!owner.exact()||
      (err.code!=errc::resource_limit&&err.code!=errc::unsupported)))return false;
  if(!handled)complete=false;
  const auto refusal=handled?errc::none:err.code;
  err={};
  if(receipt.verified&&(receipt.best_total!=total||receipt.best_ua!=ua))
    return fail(err,errc::invalid_graph,total,"producer and admission checks disagree");
  const auto admitted_at=clock_ns();
  const bool settled=owner.settle(end,err);
  const auto ended=clock_ns();
  if(!settled)complete=false;
  if(receipt.accepted){
    output.last_chart_ns=ended-began;
    output.neutral_retained+=neutral;
  }
  json_writer record{output.ledger_sink()};
  record.object().field("event","enrichment-offer").field("TOTAL",total).field("actual_UA",ua)
    .field("admitted",receipt.accepted).field("unchanged",receipt.unchanged).field("pending",receipt.pending)
    .field("refusal",unsigned(refusal)).field("generation",owner.generation())
    .field("start_generation",previous).field("start_TOTAL",current).field("settled",settled)
    .field("membership_work",receipt.membership_work).field("extension_work",receipt.extension_work)
    .field("admission_ns",admitted_at-began).field("settlement_ns",ended-admitted_at)
    .field("added",receipt.added).field("nodes",receipt.nodes).field("edges",receipt.edges);
  const auto& chart=owner.chart().operation.chart;
  record.field("chart_stop",unsigned(chart.stop)).field("chart_work",chart.work)
    .field("chart_combinations",chart.combinations).field("chart_states",chart.states)
    .field("chart_peak_bytes",chart.owner_peak_bytes).field("chart_advances",chart.advances)
    .field("chart_terminal",chart.terminal).field("chart_repair_products",chart.extension.evaluated_products);
  if(!settled)record.field("settlement_error",unsigned(err.code)).field("settlement_offset",err.offset)
    .field("settlement_problem",err.message?err.message:"unavailable");
  if(settled&&owner.exact())
    record.field("settled_TOTAL",owner.exact_total())
      .field("recombined_strict",owner.exact_total()<low(current,total));
  record.end();
  if(!record.finish_line(false))
    return fail(err,errc::io,0,"could not write enrichment admission report");
  return settled;
}

bool stage_pairs_or_pure(plateau_owner& owner,output_state& output,const graph& basis,const menu_item& item,
    uint64_t bytes,uint64_t work,uint64_t producer_end,uint64_t search_end,const site_guidance& guide,
    job_result& job,error& err) noexcept {
  using namespace plateau_detail;
  const auto scratch_bytes=bytes/2;
  const auto staging_bytes=bytes/4;
  constexpr auto writer_bytes=4*mib;
  memory_budget scratch{scratch_bytes},staging{staging_bytes},verified_bytes{bytes-scratch_bytes-staging_bytes-writer_bytes};
  graph candidate;
  const load_options limits{.memory=&verified_bytes,.max_nodes=source_nodes,.max_edges=source_edges};
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,producer_end,err))return false;
  const auto start=clock_ns();
  if(start>=producer_end){job.stop="time_budget";return true;}
  uint64_t total{},ua{};bool verified{},success{};
  if(item.kind==producer_kind::pure){
    meter search{.limit=work,.deadline=producer_end,.started=start,.problem=err,.cancellation=cancellation.token()};
    meter publication{.limit=full_work,.deadline=producer_end,.started=start,.problem=err,.cancellation=cancellation.token()};
    pure_report report{};
    success=produce_pure(basis,scratch,staging,limits,producer_fitch(),search,publication,candidate,report);
    verified=report.status==pure_status::offer;
    total=report.candidate_total;ua=report.candidate_actual_ua;
    job.complete=report.status==pure_status::flat||verified;
    job.stop=report.stop;job.work=report.work;job.publication_work=report.verification_work;
  }else{
    auto& report=job.prices;
    const bool paths=item.kind==producer_kind::paths;
    const bool repair=item.kind==producer_kind::repair||paths;
    const pair_policy policy{.deep=item.depth>0,.rung=item.depth,.search_work=work,
      .publication_work=full_work,.deadline_ns=producer_end,.replacement=repair,
      .wide=item.wide,.chains=item.chains,.repair_only=repair,.repair_limit=paths?work-work/5:20'000'000,
      .portfolio=item.portfolio,.loss_rows=item.loss_rows,.skip_tiny=repair,.paths=paths,.guide=guide};
    success=produce_pairs(basis,candidate,limits,scratch,staging,producer_fitch(),policy,report,err,cancellation.token());
    verified=report.verified;total=report.total;ua=report.ua;
    job.complete=report.completed_menu&&!verified;
    job.stop=report.stop;job.work=report.work;job.publication_work=report.publication_work;
  }
  if(!success&&err.code!=errc::resource_limit)return false;
  err={};
  if(!verified)return true;
  ++job.offers;
  path_buffer path{};
  if(!numbered_path(path,output.dir,"enrichment-",output.serial,".pb",err))return false;
  memory_budget writer{writer_bytes};
  native_save_metrics saved{};
  if(!save_native_bounded_atomic(candidate,path,__UINT64_MAX__,writer,err,saved))return false;
  job.bytes_written=saved.bytes_written;
  job.save_ns=output.last_write_ns=saved.total_ns;
  return offer_file(owner,output,path,total,ua,search_end,job.complete,err);
}

const char* region_stop(plateau_region_status value) noexcept {
  switch(value){
    case plateau_region_status::complete:return "complete";
    case plateau_region_status::bounded_targets:return "bounded_targets";
    case plateau_region_status::time_budget:return "time_budget";
    case plateau_region_status::memory_budget:return "memory_budget";
    case plateau_region_status::basis_unverified:return "basis_unverified";
    default:return "incomplete";
  }
}

bool stage_regions(plateau_owner& owner,output_state& output,const graph& basis,const plateau_tree& current,
    uint64_t bytes,uint64_t producer_end,uint64_t search_end,uint64_t seed,bool deep,unsigned neutral,
    const plateau_options& policy,job_result& job,error& err) noexcept {
  const auto* source=owner.space().graph_view(owner.source(),err);if(!source)return false;
  path_buffer prefix{};
  if(!numbered_path(prefix,output.dir,"regional-",output.serial,{},err))return false;
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,producer_end,err))return false;
  plateau_region_result result{};
  const plateau_region_options options{.prefix=prefix,.memory_bytes=bytes,.deadline_ns=producer_end,.seed=seed,
    .neutrals=neutral,.geometry_plan=deep,.sparse_profiles=policy.sparse_chart,
    .adaptive_profiles=policy.adaptive_chart,.guide=policy.guide};
  const bool success=plateau_search_regions(*source,basis,current.total,current.ua,options,result,err,cancellation.token());
  job={.stop=region_stop(result.status),.work=result.work,.trials=result.trials,.selected=result.selected,
    .attempted=result.attempted_targets,.offers=result.offer_count,.regional_seed=seed,
    .complete=result.registered_plan_complete,.regional_sparse=result.sparse_profiles,
    .regional_adaptive=result.adaptive_profiles,.regional_chart_stop=result.chart_stop,
    .regional_chart_work=result.chart_work,.guided_targets=result.guided_targets,
    .moved_targets=result.moved_targets,.top_priority=result.top_priority};
  if(!success&&err.code!=errc::resource_limit)return false;
  err={};
  // Selection and publication finished before any Source mutation. The old
  // numerical basis can now retire as each saved TREE reaches the owner.
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(!output.remember(offer.path,offer.total,offer.actual_ua,err))return false;
  }
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(!offer_file(owner,output,offer.path,offer.total,offer.actual_ua,search_end,job.complete,err))return false;
  }
  return true;
}

// Freeze external requests once. A later owner generation must see the
// same input bytes, even if the caller changes a path during optimization.
bool snapshot_donor(const char* from,path_buffer& path,uint64_t& copied,error& err) noexcept {
  ogi::io::readonly_file_status info{};
  if(ogi::io::inspect_path(from,info)||!info.regular||info.negative_size||!info.bytes)
    return fail(err,errc::io,0,"exchange donor requires a readable nonempty regular file");
  if(info.bytes>512*mib)return fail(err,errc::resource_limit,info.bytes,"exchange donor exceeds input limit");
  const ogi::string_view parts[]{path,".XXXXXX"};
  path_buffer tmp{};uint8_t scratch[64*1024];
  ogi::io::prepared_output file{};
  if(!ogi::try_build_c_string(tmp,sizeof(tmp),parts,2)||
     file.copy_temporary_from_path(path,tmp,from,info.bytes,{scratch,sizeof(scratch)},0600)||
     file.publish_no_replace())
    return fail(err,errc::io,0,"could not preserve exchange donor");
  copied+=info.bytes;
  return true;
}

bool stage_exchange(plateau_owner& owner,output_state& output,const plateau_tree& current,
    const plateau_options& options,uint64_t bytes,uint64_t producer_end,uint64_t search_end,
    job_result& job,error& err) noexcept {
  job.stop="exchange_incomplete";
  constexpr auto capacity=2+plateau_options::donor_capacity+spr_donor_capacity+output_state::history_capacity;
  const char* inputs[capacity]{};
  size_t count=1; // Slot zero is always a fresh exact TREE of this generation.
  const auto start=clock_ns();
  for(unsigned i=0;i<options.donor_count;++i){
    auto& name=output.explicit_paths[i];
    if(!name[0]){
      if(clock_ns()>=producer_end){job.stop="time_budget";return true;}
      if(!numbered_path(name,output.dir,"donor-",i,".pb",err)||
         !snapshot_donor(options.donors[i],name,job.bytes_written,err))return false;
    }
    inputs[count++]=name;
  }
  if(count==1&&!options.exchange_source&&!output.spr_count&&!output.history_sequence){
    job.stop="no_donors";job.complete=true;return true;
  }
  path_buffer anchor{},source{},candidate{};
  const auto save=[&](path_buffer& name,object_handle handle,const char* prefix) noexcept {
    native_save_metrics metrics{};memory_budget writer{4*mib};
    if(!numbered_path(name,output.dir,prefix,output.serial,".pb",err)||
       !save_checkpoint(owner.space(),handle,name,writer,metrics,err))return false;
    job.bytes_written+=metrics.bytes_written;
    return true;
  };
  if(clock_ns()>=producer_end){job.stop="time_budget";return true;}
  if(!save(anchor,current.handle,"exchange-basis-"))return false;
  inputs[0]=anchor;
  if(options.exchange_source){
    if(clock_ns()>=producer_end){job.stop="time_budget";return true;}
    if(!save(source,owner.source(),"exchange-source-"))return false;
    inputs[count++]=source;
  }
  // The explicitly requested inputs stay in the audit. Do not spend a
  // bounded history slot twice on a reserialized copy of one of them.
  constexpr uint64_t exchange_work=60'000'000'000;
  job.work=job.bytes_written;
  const auto append=[&](const char* path) noexcept {
    for(size_t i=0;i<count;++i){
      if(clock_ns()>=producer_end||job.work>=exchange_work)
        return fail(err,errc::resource_limit,i,"exchange comparison budget exhausted");
      bool duplicate{};
      if(!duplicate_file(inputs[i],path,duplicate,job.work,err,exchange_work))return false;
      if(duplicate){++job.exchange_duplicates;return true;}
    }
    inputs[count++]=path;
    return true;
  };
  for(size_t i=0;i<output.spr_count;++i)if(!append(output.spr_paths[i]))return false;
  for(const auto& kept:output.history)if(kept.sequence&&!append(kept.path))return false;
  job.save_ns=clock_ns()-start;
  job.exchange_inputs=count;
  if(count==1){job.stop="no_distinct_donors";job.complete=true;return true;}
  if(!numbered_path(candidate,output.dir,"exchange-",output.serial,".pb",err))return false;
  json_writer record{output.ledger_sink()};
  record.object().field("event","exchange-inputs").field("generation",owner.generation())
    .field("output",candidate).key("paths").array();
  for(size_t i=0;i<count;++i)record.string(inputs[i]);
  record.end().end();
  if(!record.finish_line())return fail(err,errc::io,0,"could not record exchange inputs");
  if(clock_ns()>=producer_end){job.stop="time_budget";return true;}
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,producer_end,err))return false;
  auto& quote=job.exchanged;
  // Charge the frozen inputs to the job as well as work inside the exchange.
  if(job.work>=exchange_work){job.stop="snapshot_budget";return true;}
  const exchange_limits limits{.memory_bytes=bytes,.work_limit=exchange_work-job.work,
    .deadline_ns=producer_end,.cancellation=cancellation.token()};
  const bool solved=exchange(inputs,count,candidate,limits,quote,err);
  job.work+=quote.work;job.stop=quote.stop;
  if(!solved){
    if(err.code!=errc::resource_limit&&err.code!=errc::unsupported)return false;
    err={};return true;
  }
  if(!quote.verified||quote.total>current.total||quote.ua>quote.total)
    return fail(err,errc::invalid_graph,quote.total,"exchange did not retain the checked incumbent");
  ogi::io::readonly_file_status info{};
  if(ogi::io::inspect_path(candidate,info)||!info.regular||info.negative_size||!info.bytes)
    return fail(err,errc::io,0,"verified exchange output is missing");
  job.bytes_written+=info.bytes;
  // Only fully reassigned TREEs are offered. The exchange language itself
  // does not change the retained grammar or its certification semantics.
  job.complete=true;
  const auto generation=owner.generation();
  const bool tie=quote.total==current.total;
  if(tie){
    // Pressure estimate for admission only. Each surplus incoming edge
    // could join two frontiers of the observed exchange width. Reserve
    // three quarters of remaining owner combinations for strict work.
    const auto* graph=owner.space().graph_view(owner.source(),err);if(!graph)return false;
    const auto& op=owner.chart().operation;
    const auto limit=op.policy.limits.max_combinations;
    job.remaining_products=limit-low(limit,op.chart.combinations);
    const auto surplus=graph->edges.size()+1-low(graph->nodes.size(),graph->edges.size()+1);
    job.tie_products=surplus*quote.width*quote.width; // At most 240001 × 4096².
    bool duplicate{};
    if(!duplicate_file(anchor,candidate,duplicate,output.history_compare_bytes,err))return false;
    const char* reason=duplicate?"same_incumbent":
      output.exchange_tie_at==current.total?"exchange_tie_limit":
      job.tie_products>job.remaining_products/4?"exchange_chart_reserve":nullptr;
    if(reason){
      json_writer screened{output.ledger_sink()};
      screened.object().field("event","enrichment-offer-screened").field("TOTAL",quote.total)
        .field("reason",reason).field("path",candidate).end();
      return screened.finish_line(false)||fail(err,errc::io,0,"cannot record screened exchange tie");
    }
  }
  ++job.offers;
  const bool offered=offer_file(owner,output,candidate,quote.total,quote.ua,search_end,job.complete,err,false);
  if(tie&&owner.generation()!=generation)output.exchange_tie_at=current.total;
  return offered;
}

bool write_job(byte_sink sink,const menu_item& item,uint64_t generation,uint64_t total,
    const job_result& job,uint64_t began,const site_guidance& guide,error& err) noexcept {
  json_writer record{sink};
  record.object().field("event","enrichment-job").field("kind",producer_name(item.kind))
    .field("depth",unsigned(item.depth)).field("generation",generation).field("input_TOTAL",total)
    .field("complete",job.complete).field("stop",job.stop).field("work",job.work)
    .field("reserve_ns",job.reserve_ns).field("save_ns",job.save_ns).field("bytes_written",job.bytes_written)
    .field("publication_work",job.publication_work).field("trials",job.trials).field("selected",job.selected)
    .field("attempted_targets",job.attempted).field("offers",job.offers).field("wall_ns",clock_ns()-began);
  if(item.kind==producer_kind::regional)record.field("regional_seed",job.regional_seed)
    .field("effective_sparse_chart",job.regional_sparse).field("adaptive_chart",job.regional_adaptive)
    .field("chart_stop",job.regional_chart_stop).field("chart_work",job.regional_chart_work);
  if(item.kind==producer_kind::regional&&guide.active())
    record.field("guide_sites",guide.sites).field("guided_targets",job.guided_targets)
      .field("moved_targets",job.moved_targets).field("top_priority",job.top_priority);
  if(item.kind==producer_kind::exchange){
    const auto& q=job.exchanged;
    record.field("exchange_inputs",job.exchange_inputs).field("verified",q.verified)
      .field("exchange_duplicates",job.exchange_duplicates).field("tie_products_estimate",job.tie_products)
      .field("remaining_products",job.remaining_products)
      .field("products",q.products).field("rows",q.rows).field("width",q.width).field("peak_bytes",q.peak_bytes);
    if(q.verified)record.field("offered_TOTAL",q.total).field("offered_UA",q.ua);
  }
  if(item.kind==producer_kind::paid||item.kind==producer_kind::repair||item.kind==producer_kind::paths){
    const auto& p=job.prices;
    const auto& rung=p.depths[0];
    record.field("wide",item.wide).field("chains",item.chains).field("verified",p.verified)
      .field("inspected",rung.inspected).field("eligible",rung.eligible_scopes).field("pair_eligible",rung.eligible)
      .field("pair_quotes",rung.pair_quotes).field("candidate_quotes",rung.candidate_quotes)
      .field("tiny_solves",rung.all_original_scopes_completed)
      .field("tiny_skipped",rung.tiny_skipped).field("tiny_deferred",rung.all_original_scopes_deferred)
      .field("tiny_over_policy",rung.all_original_scopes_over_policy)
      .field("carrier",p.carrier).field("debit",p.debit).field("method",p.method?p.method:"none")
      .field("repair_scopes",p.repair_scopes).field("repair_work",p.repair_work)
      .field("repair_quotes",p.repair_quotes).field("repair_duplicates",p.repair_duplicates)
      .field("repair_seeds",p.repair_seeds).field("repair_seed_pairs",p.repair_seed_pairs)
      .field("repair_restored",p.repair_restored).field("repair_resolved",p.repair_resolved)
      .field("repair_strict",p.repair_strict).field("repair_open",p.repair_open)
      .field("repair_stop",p.repair_stop?p.repair_stop:"none")
      .field("portfolio_members",p.portfolio_members).field("portfolio_work",p.portfolio_work);
    if(guide.active())
      record.field("guide_sites",guide.sites).field("guided_paths",p.guided_paths)
        .field("guided_seeds",p.guided_seeds).field("first_path_site",p.first_path_site)
        .field("first_path_priority",guide.priority(p.first_path_site));
    if(p.verified)record.field("offered_TOTAL",p.total).field("offered_UA",p.ua);
    if(item.kind==producer_kind::paths)
      record.field("path_nominated",p.path_nominated).field("path_seed_rows",p.path_seed_rows)
        .field("path_joins",p.path_joins);
  }
  record.end();
  return record.finish_line()||fail(err,errc::io,0,"could not write optimization job receipt");
}

const char* enrich(plateau_owner& owner,output_state& output,uint64_t search_end,uint64_t bytes,const plateau_options& options,
    bool deep,uint64_t& rounds,error& err) noexcept {
  const job_menu menu{options,deep};
  uint64_t regional_attempt{};
  uint64_t neutral_at=no_score;
  while(clock_ns()<search_end){
    plateau_tree opening{};
    if(!owner.exact_tree(opening,err))return "enrichment_chart_incomplete";
    if(!output.checkpoint(owner,opening,err))return "enrichment_checkpoint_failed";
    const auto generation=owner.generation();
    const auto history=output.history_sequence;
    bool complete=true;
    for(size_t index=0;index<menu.count;++index){
      const auto item=menu.items[index];
      const auto now=clock_ns();
      auto repair_reserve=high(4*ns,output.last_chart_ns);
      // Replacement runs need a literal write as well as chart settlement.
      // Never spend the final Source publication window on another proposal.
      if((item.kind==producer_kind::repair||item.kind==producer_kind::paths||item.kind==producer_kind::exchange)&&
         !checked_add(repair_reserve,output.last_write_ns,repair_reserve))return "enrichment_time_limit";
      if(now>=search_end||search_end-now<=repair_reserve)return "enrichment_time_limit";
      plateau_tree current{};if(!owner.exact_tree(current,err))return "enrichment_chart_incomplete";
      const auto* basis=owner.space().graph_view(current.handle,err);if(!basis)return "enrichment_chart_incomplete";
      auto work=normal_work;
      uint64_t allowance=deep?110*ns:40*ns;
      if(item.kind==producer_kind::regional)allowance=(deep?320:220)*ns;
      if((deep||item.wide)&&item.depth==3){work=120000000;allowance=205*ns;}
      if(item.kind==producer_kind::paths){work=options.path_work;allowance=205*ns;}
      if(item.kind==producer_kind::exchange)allowance=205*ns;
      const auto producer_end=now+low(allowance,search_end-now-repair_reserve);
      if(producer_end<=now)return "enrichment_time_limit";
      const auto job_generation=owner.generation();
      ++output.serial;
      job_result job{};
      bool okay{};
      if(item.kind==producer_kind::exchange){
        okay=stage_exchange(owner,output,current,options,bytes,producer_end,search_end,job,err);
      }else if(item.kind==producer_kind::regional){
        const unsigned neutral=current.total==neutral_at?0:(options.clade_exchange?4:1);
        neutral_at=current.total;
        job.regional_seed=options.paired_seeds?worker_seed(options.seed,0x524547,regional_attempt++):options.seed+output.serial;
        okay=stage_regions(owner,output,*basis,current,bytes,producer_end,search_end,job.regional_seed,deep,neutral,
          options,job,err);
      }else okay=stage_pairs_or_pure(owner,output,*basis,item,bytes,work,producer_end,search_end,
        options.guide,job,err);
      job.reserve_ns=repair_reserve;
      if(!write_job(output.ledger_sink(),item,job_generation,current.total,job,now,options.guide,err))return "ledger_failed";
      if(!okay||!owner.exact())return "enrichment_repair_incomplete";
      complete=complete&&job.complete;
      if(owner.exact_total()<opening.total){complete=false;break;}
    }
    ++rounds;
    // When explicit donors ran first, a newly retained complementary tree
    // changes the exchange menu even if its owner admission was screened.
    const bool repeat_exchange=options.donor_count&&history!=output.history_sequence;
    complete=complete&&!repeat_exchange;
    json_writer record{output.ledger_sink()};
    record.object().field("event","plateau-enrichment-round").field("round",rounds)
      .field("start_generation",generation).field("end_generation",owner.generation())
      .field("start_TOTAL",opening.total).field("end_TOTAL",owner.exact_total())
      .field("menu_complete",complete).end();
    if(!record.finish_line()){
      fail(err,errc::io,0,"could not write enrichment round receipt");return "ledger_failed";
    }
    if(owner.generation()!=generation)continue;
    if(output.have_best&&output.best_total<owner.exact_total())return "enrichment_offers_pending";
    if(repeat_exchange)continue;
    return complete?"declared_enrichment_plateau":"enrichment_scope_incomplete";
  }
  return "enrichment_time_limit";
}

struct run_result {
  const char* stop{"source_unavailable"};
  plateau_spr_report spr{};
  plateau_tree terminal{};
  uint64_t handoff{no_score},generation{},rounds{},elapsed{};
  bool have_source{},exact{},qualified{},effective_sparse{};
};

void write_tree(json_writer& json,const char* path,uint64_t total,uint64_t ua) noexcept {
  json.object().key("witness").object().field("path",path).end()
    .key("score").object().field("TOTAL",total).field("actual_UA",ua).end().end();
}

bool write_result(const output_state& out,const run_result& result,const plateau_options& options,
    const cpu_placement& placement,const path_buffer& source,const path_buffer& witness,int code,error& err) noexcept {
  path_buffer name{},temporary{};
  if(!run_path(name,out.dir,"RESULT.json",err)||!run_path(temporary,out.dir,".RESULT.json.XXXXXX",err))return false;
  uint8_t bytes[16*1024];
  ogi::io::prepared_output file{};
  if(file.create_temporary(name,temporary)||file.bind_buffer({bytes,sizeof(bytes)}))
    return fail(err,errc::io,0,"could not create optimization result");
  json_writer json{ogi::io::buffered_writer_sink(file)};
  json.object().field("status",code==2?"failed":"checked").field("controller","native")
    .field("optimizer_stop",result.stop).field("wall_ns",result.elapsed).field("generation",result.generation)
    .field("history_updates",out.history_sequence).field("history_duplicates",out.history_duplicates)
    .field("history_compare_bytes",out.history_compare_bytes)
    .field("terminal_chart_exact",result.exact).key("plateau").object()
    .field("status",result.qualified?"qualified":"unresolved").field("rounds",result.rounds).end()
    .key("settings").object().field("affinity",placement.pinned?"pinned":"unpinned")
    .key("cpus").array();
  if(placement.pinned)for(auto cpu:options.cpus)json.number(cpu);
  json.end().field("threads",placement.threads).field("memory_mib",options.memory_mib).field("seed",options.seed)
    .field("spr_seconds",options.spr_seconds).field("seconds",options.seconds)
    .field("repair",options.repair).field("repair_portfolio",options.repair_portfolio)
    .field("repair_loss_rows",options.repair_loss_rows)
    .field("wide_releases",options.wide_releases)
    .field("chain_releases",options.chain_releases).field("paid_first",options.paid_first)
    .field("paired_seeds",options.paired_seeds).field("sparse_chart",options.sparse_chart)
    .field("adaptive_chart",options.adaptive_chart).field("effective_sparse_chart",result.effective_sparse)
    .field("path_releases",options.path_releases).field("path_work",options.path_work)
    .field("clade_exchange",options.clade_exchange)
    .field("exchange_source",options.exchange_source).key("donors").array();
  for(unsigned i=0;i<options.donor_count;++i)json.string(options.donors[i]);
  json.end();
  if(options.guide.active())json.field("guide_sites",options.guide.sites);
  json.end();

  json.key("handoff");
  const auto& spr=result.spr;
  if(result.handoff!=no_score){
    json.object().field("latest_exact_total",result.handoff).field("reason",spr.reason)
      .field("issued",spr.issued).field("checked",spr.checked).field("native_capped",spr.native_capped)
      .field("worker_censored",spr.worker_censored).field("worker_failed",spr.worker_failed)
      .field("completed_drift",spr.completed_drift).field("offers_admitted",spr.offers_admitted)
      .field("offers_refused",spr.offers_refused).field("offers_deferred",spr.offers_deferred)
      .field("neutral_retained",spr.neutral_retained).field("waves",spr.waves)
      .field("spr_donors",spr.donor_count).field("spr_donor_work",spr.donor_work)
      .field("spr_donor_bytes",spr.donor_bytes).field("spr_donor_open",spr.donor_open).end();
  }else json.null();

  json.key("terminal_chart");
  if(result.exact)write_tree(json,witness,result.terminal.total,result.terminal.ua);
  else json.null();
  json.key("best_checked");
  if(out.have_best)write_tree(json,out.best,out.best_total,out.best_ua);
  else json.null();
  json.key("source");
  if(result.have_source)json.object().field("path",source).end();
  else json.null();
  json.end();
  return (json.finish_line(false)&&!file.finish()&&!file.publish_no_replace())||
    fail(err,errc::io,0,"could not publish optimization result");
}

bool ordinary_founder(workspace& space,object_handle source,bool& deep,error& err) noexcept {
  const auto* graph=space.graph_view(source,err);if(!graph)return false;
  if(graph->nodes.size()<2||graph->edges.size()!=graph->nodes.size()-1||graph->root>=graph->nodes.size()||
     graph->nodes[graph->root].kind!=node_kind::ua||graph->nodes[graph->root].outgoing_count!=1||
     graph->nodes[graph->root].genome.count||graph->nodes[graph->root].genome.id)
    return fail(err,errc::invalid_graph,0,"optimization requires one ordinary reference-UA TREE");
  deep=graph->nodes.size()>12000;
  return true;
}

// A secondary budget stop must never mask invalid data or a failed write.
void retain_error(error& primary,const error& secondary) noexcept {
  if(primary.code==errc::none||
     (primary.code==errc::resource_limit&&secondary.code!=errc::none&&secondary.code!=errc::resource_limit))
    primary=secondary;
}

void run_search(workspace& space,plateau_owner& owner,output_state& output,const plateau_options& options,
    const cpu_placement& placement,uint64_t started,uint64_t search_end,uint64_t worker_bytes,ogi::stop_token cancel,
    run_result& result,error& err) noexcept {
  object_handle source{};bool deep{};
  if(!space.load("plateau_founder",options.source,source,err))return;
  if(!ordinary_founder(space,source,deep,err)){
    result.stop="plateau_requires_single_tree";return;
  }
  if(!owner.open(source,err)||!owner.settle(search_end,err)){
    // Keep a checked feasible TREE even when the opening chart is bounded.
    error fallback_error{};
    uint64_t total{},ua{};
    path_buffer fallback{};
    memory_budget writer{4*mib};
    native_save_metrics metrics{};
    const resident_fitch_request request{source,"plateau_checked_founder"};
    object_handle checked[4]{};
    resident_fitch_report receipt{};
    if(space.fitch_trees(&request,1,checked,receipt,fallback_error)&&receipt.published==1){
      const auto* graph=space.graph_view(checked[0],fallback_error);
      if(graph&&plateau_tree_score(*graph,total,ua,fallback_error)&&
         total==receipt.jobs[0].validation.score&&ua==receipt.jobs[0].validation.ua_score&&
         run_path(fallback,output.dir,"founder.pb",fallback_error)&&
         save_native_bounded_atomic(*graph,fallback,__UINT64_MAX__,writer,fallback_error,metrics))
        (void)output.remember(fallback,total,ua,fallback_error);
    }
    if(!output.have_best)retain_error(err,fallback_error);
    result.stop="opening_chart_incomplete";
    return;
  }
  plateau_tree founder{};
  if(!owner.exact_tree(founder,err)||!output.checkpoint(owner,founder,err))return;
  result.stop="plateau_spr_window_exhausted_during_startup";
  const auto spr_end=low(search_end,started+options.spr_seconds*ns);
  const auto now=clock_ns();
  const bool skip_spr=now>=spr_end||spr_end-now<=6*ns;
  if(skip_spr&&!options.clade_exchange)return;
  output.collect_history=options.clade_exchange;
  const char* donor_paths[spr_donor_capacity]{};
  if(options.clade_exchange){
    for(size_t i=0;i<spr_donor_capacity;++i){
      if(!numbered_path(output.spr_paths[i],output.dir,"spr-donor-",i,".pb",err))return;
      donor_paths[i]=output.spr_paths[i];
    }
  }
  path_buffer spr_fallback{};
  if(!run_path(spr_fallback,output.dir,"spr-unadmitted.pb",err))return;
  const auto& cpus=options.cpus;
  const plateau_spr_options spr_policy{.deadline_ns=spr_end,.handoff_deadline_ns=search_end,.worker_bytes=worker_bytes,
    .seed=options.seed,.threads=placement.threads,
    .cpus={int(cpus[0]),int(cpus[1]),int(cpus[2]),int(cpus[3])},
    .pin_threads=placement.pinned,.deep=deep,.ledger=output.ledger_sink(),
    .unadmitted_witness_path=spr_fallback,.cancellation=cancel,
    .donor_paths=options.clade_exchange?donor_paths:nullptr};
  result.stop="spr_chart_incomplete";
  if(skip_spr)result.spr.reason=options.spr_seconds?"startup_budget":"direct_handoff";
  const bool spr_okay=skip_spr||run_plateau_spr(space,owner,spr_policy,result.spr,err);
  output.spr_count=result.spr.donor_count;
  if(result.spr.unadmitted_published&&
     !output.remember(spr_fallback,result.spr.best_worker_total,result.spr.best_worker_ua,err))return;
  if(!spr_okay||!owner.settle(search_end,err))return;
  plateau_tree handoff{};
  if(!owner.exact_tree(handoff,err)||!output.checkpoint(owner,handoff,err))return;
  result.handoff=handoff.total;
  json_writer record{output.ledger_sink()};
  record.object().field("event","spr-handoff").field("latest_exact_total",handoff.total)
    .field("actual_UA",handoff.ua).field("generation",owner.generation()).field("checked",result.spr.checked).end();
  if(!record.finish_line()){
    fail(err,errc::io,0,"could not write SPR handoff receipt");result.stop="ledger_failed";return;
  }
  if(!result.spr.checked&&!options.clade_exchange){result.stop="plateau_spr_without_checked_endpoint";return;}
  output.neutral_retained=result.spr.neutral_retained;
  result.stop=enrich(owner,output,search_end,worker_bytes,options,deep,result.rounds,err);
  if(result.spr.offers_deferred&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="spr_offers_pending";
  if(result.spr.donor_open&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="spr_donor_budget";
  if(options.spr_seconds&&!result.spr.checked&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="plateau_spr_without_checked_endpoint";
}
} // namespace

const char* plateau_options_error(const plateau_options& options) noexcept {
  if(options.wide_releases&&options.chain_releases)return "select either wide or chain releases";
  if(options.adaptive_chart&&options.sparse_chart)return "select either sparse or adaptive chart profiles";
  if(options.path_releases&&!options.repair)return "path releases require repair jobs";
  if(!options.path_work||options.path_work==no_score||
     (!options.path_releases&&options.path_work!=plateau_options{}.path_work))
    return "a finite positive path budget requires path releases";
  if((options.donor_count||options.exchange_source)&&!options.clade_exchange)
    return "exchange donors require clade exchange";
  if(options.donor_count>plateau_options::donor_capacity)return "too many exchange donors";
  for(unsigned i=0;i<options.donor_count;++i){
    const auto* path=options.donors[i];
    if(!path||!*path||!ogi::io::valid_utf8_string(path))return "invalid exchange donor path";
    for(unsigned j=0;j<i;++j)if(ogi::string_view{path}==options.donors[j])return "duplicate exchange donor path";
  }
  if(options.repair_portfolio&&!options.repair)return "a repair portfolio requires repair jobs";
  if(!options.repair_loss_rows||options.repair_loss_rows>3||(!options.repair&&options.repair_loss_rows!=1))
    return "a repair job can resolve one to three losses";
  if(!options.source||!options.source[0]||!options.out||!options.out[0])return "optimization requires source and output paths";
  if(!ogi::io::valid_utf8_string(options.out))return "optimization output path must be valid UTF-8";
  if(options.memory_mib<1024||options.memory_mib>__UINT64_MAX__/mib)return "invalid optimization memory allowance";
  if((options.spr_seconds<10&&!(options.clade_exchange&&!options.spr_seconds))||
     options.seconds>__UINT64_MAX__/ns||options.seconds<=15||
     options.spr_seconds>=options.seconds-15)return "optimization needs separate SPR and enrichment windows";
  if(options.explicit_cpu_list){
    if(options.disable_affinity)return "cannot select CPUs with affinity disabled";
    if(options.threads)return "cannot combine a thread limit with an explicit CPU list";
    for(unsigned i=0;i<4;++i){
      if(options.cpus[i]>=ogi::platform::cpu_mask::cpu_limit)return "CPU identity is out of range";
      for(unsigned j=0;j<i;++j)if(options.cpus[i]==options.cpus[j])return "CPU identities must be distinct";
    }
  }
  return nullptr;
}

static int execute_plateau(const plateau_options& options,byte_sink progress,byte_sink diagnostics,
    bool& resource_stop) noexcept {
  const auto diagnostic=[&](const char* reason) noexcept {
    if(diagnostics.write("larch3 optimize: ")&&diagnostics.write(reason)&&diagnostics.write("\n"))
      (void)diagnostics.flush();
  };
  if(const auto* reason=plateau_options_error(options)){diagnostic(reason);return 2;}
  const auto started=clock_ns();
  uint64_t deadline{};
  if(!started||!checked_add(started,options.seconds*ns,deadline)){
    diagnostic("optimization deadline cannot be represented");return 2;
  }
  error err{};cpu_placement placement{};
  if(!choose_cpu_placement(options,placement,err)){diagnostic(err.message);return 2;}
  ogi::platform::current_affinity_lease affinity;
  if(placement.pinned&&affinity.acquire_cpu(options.cpus[0])){
    diagnostic("could not pin the retained optimizer to its owner CPU");return 2;
  }
  if(ogi::string_view{options.out}.size()>=path_capacity-128||ogi::io::create_directory_exclusive(options.out)){
    diagnostic("could not create a new optimization output directory");return 2;
  }
  path_buffer resolved{};
  if(ogi::io::canonical_path(options.out,{resolved,sizeof(resolved)})){
    diagnostic("could not resolve optimization output directory");return 2;
  }
  if(!ogi::io::valid_utf8_string(resolved)){
    diagnostic("resolved optimization output path must be valid UTF-8");return 2;
  }
  path_buffer source_path{},winner_path{};
  output_state out{.dir=resolved};
  if(!run_path(source_path,resolved,"source.pb",err)||!run_path(winner_path,resolved,"witness.pb",err)||!out.begin(err)){
    diagnostic(err.message);return 2;
  }
  const auto total_bytes=options.memory_mib*mib;
  const auto host_bytes=low(total_bytes/4,512*mib);
  const auto shared_bytes=(total_bytes-host_bytes)/100*55;
  const auto worker_bytes=total_bytes-host_bytes-shared_bytes;
  const auto owner_bytes=shared_bytes-64*mib;
  ogi::io::readonly_file_status info{};
  const auto large_file=ogi::io::inspect_path(options.source,info)==0&&!info.negative_size&&info.bytes>mib;
  const auto reserve=low(options.seconds/3,large_file?92:10)*ns;
  const auto search_end=deadline-reserve;
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,deadline,err)){
    resource_stop=err.code==errc::resource_limit;
    diagnostic(err.message);return 2;
  }
  auto token=cancellation.token();
  int code{};run_result result{};
  {
    memory_budget memory{low(512*mib,owner_bytes/12)};
    workspace space{memory,owner_options(owner_bytes,token,options.sparse_chart,options.adaptive_chart)};
    const plateau_owner_limits limits{.membership_owner_bytes=low(64*mib,host_bytes/4),
      .membership_query_bytes=low(128*mib,host_bytes/2),.cancellation=token};
    plateau_owner owner{space,limits};
    run_search(space,owner,out,options,placement,started,search_end,worker_bytes,token,result,err);
    const error search_error=err;
    if(owner.source().owner){
      memory_budget writer{4*mib};native_save_metrics saved{};
      error output_error{};
      if(owner.healthy()&&!owner.exact()){
        // Use the terminal reserve for pending chart work, with time left
        // to serialize the checked Source and witness.
        const auto publication_reserve=low(reserve/2,high(4*ns,out.last_chart_ns));
        error settlement_error{};
        (void)owner.settle(deadline-publication_reserve,settlement_error);
        retain_error(err,settlement_error);
      }
      result.have_source=save_checkpoint(space,owner.source(),source_path,writer,saved,output_error);
      if(!result.have_source){
        result.stop="source_publication_failed";retain_error(err,output_error);
      }
      if(result.have_source&&owner.exact()&&owner.finish(result.terminal,output_error)){
        result.exact=save_checkpoint(space,result.terminal.handle,winner_path,writer,saved,output_error);
        if(result.exact) (void)out.remember(winner_path,result.terminal.total,result.terminal.ua,output_error);
      }
      if(result.have_source&&output_error.code!=errc::none){
        result.stop="terminal_publication_incomplete";
        retain_error(err,output_error);
      }
    }
    result.generation=owner.generation();
    result.effective_sparse=owner.chart().operation.chart.sparse_profiles;
    result.qualified=result.exact&&result.have_source&&search_error.code==errc::none&&err.code==errc::none&&
      ogi::string_view{result.stop}=="declared_enrichment_plateau"&&out.best_total==result.terminal.total;
  }
  const bool failed=err.code!=errc::none&&err.code!=errc::resource_limit;
  code=failed||!out.have_best?2:result.qualified?0:3;
  result.elapsed=clock_ns()-started;
  if(!out.clean_ledger(err)||!write_result(out,result,options,placement,source_path,winner_path,code,err)){
    diagnostic(err.message);return 2;
  }
  resource_stop=code==2&&!out.have_best&&err.code==errc::resource_limit;
  if(code!=2&&options.outcome){
    auto& receipt=*options.outcome;
    receipt={.total=out.best_total,.ua=out.best_ua,.generation=result.generation,
      .checked=true,.exact=result.exact,.qualified=result.qualified,.stop=result.stop};
    const ogi::string_view path[]{out.best};
    static_assert(sizeof(receipt.witness)==sizeof(out.best));
    if(!ogi::try_build_c_string(receipt.witness,sizeof(receipt.witness),path,1)){
      diagnostic("could not return checked witness path");return 2;
    }
  }
  if(progress&&progress.write("optimize status=")&&progress.write(result.qualified?"qualified":code==3?"bounded":"failed")&&
     progress.write(" stop=")&&progress.write(result.stop)&&progress.write(out.have_best?" checked=1 total=":" checked=0 total=")&&
     ogi::io::decimal_u64(progress,out.have_best?out.best_total:0)&&progress.write(" actual_ua=")&&
     ogi::io::decimal_u64(progress,out.have_best?out.best_ua:0)&&progress.write("\n"))
    (void)progress.flush();
  if(code==2)diagnostic(err.code==errc::none?result.stop:err.message);
  return code;
}

int optimize_plateau(const plateau_options& options,byte_sink progress,byte_sink diagnostics) noexcept {
  // The caller can reuse a previous outcome's witness as the next source.
  bool resource_stop{};
  const int code=execute_plateau(options,progress,diagnostics,resource_stop);
  if(code==2&&options.outcome)*options.outcome={.resource_stop=resource_stop};
  return code;
}

int optimize_plateau(const plateau_options& options) noexcept {
  return optimize_plateau(options,ogi::io::descriptor_sink(ogi::io::standard_output),
    ogi::io::descriptor_sink(ogi::io::standard_error));
}

} // namespace matsen::larch3
