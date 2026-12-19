#include <larch3/larch3_plateau.hpp>

#include "larch3_plateau_internal.hpp"
#include "larch3_plateau_session.hpp"
#include "larch3_joint_trace.hpp"
#include "larch3_joint_tbr.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_plateau_exchange.hpp"
#include "larch3_plateau_owner.hpp"
#include "larch3_plateau_pairs.hpp"
#include "larch3_plateau_pure.hpp"
#include "larch3_plateau_regions.hpp"
#include "larch3_plateau_spr.hpp"

#include <larch3/larch3_workspace.hpp>
#include <larch3/native_grammar_literal.hpp>
#include <larch3/native_witness.hpp>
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

workspace_options owner_options(uint64_t bytes,ogi::stop_token stop,bool sparse,bool adaptive,
    plateau_session_limits limits={}) noexcept {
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
  chart={.max_work=limits.chart_work,.max_combinations=limits.combinations,.max_states=limits.states,.max_patterns=1000000,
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
  uint64_t path_position{no_score},path_ceiling{},previous_path_gain{};
  uint64_t allowance{},regional_seed{},reserve_ns{},save_ns{},bytes_written{};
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

struct offer_history {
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
  size_t spr_count{};
  uint64_t history_sequence{},history_duplicates{},history_compare_bytes{},exchange_tie_at{no_score};
  uint64_t producer_work{},publication_work{},membership_work{};
  bool collect_history{};
};

// A cursor owns its TREE in the session workspace. Admissions can replace
// the chart's borrowed minimum without invalidating either producer.
struct producer_position {
  plateau_tree tree{};
  plateau_probe probe{};
  path_buffer path{};
  uint64_t index{},revision{};
  const char* name(bool next=false) const noexcept {
    const bool odd=(revision+next)%2;
    return index ? (odd?"lane1b":"lane1a") : (odd?"lane0b":"lane0a");
  }
  bool set(const char* file,plateau_tree value,error& err) noexcept {
    const ogi::string_view parts[]{file};
    if(!ogi::try_build_c_string(path,sizeof(path),parts,1))
      return fail(err,errc::overflow,index,"cursor input path too long");
    tree=value;
    return true;
  }
};

struct output_state : offer_history {
  producer_position* position{};
  const char* dir{};
  uint8_t ledger_bytes[16*1024]{};
  ogi::io::owned_buffered_fd_sink ledger{};
  path_buffer explicit_paths[plateau_options::donor_capacity]{};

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
  auto* lane=output.position;
  const bool advance=lane&&total<lane->tree.total;
  if(neutral&&!advance&&(total-current>4||output.neutral_retained>=16)){
    json_writer record{output.ledger_sink()};
    record.object().field("event","enrichment-offer-screened").field("TOTAL",total)
      .field("reason","retention_allowance").end();
    return record.finish_line(false)||fail(err,errc::io,0,"could not write enrichment admission report");
  }
  if(clock_ns()>=end)return fail(err,errc::resource_limit,0,"enrichment admission reached its deadline");
  const auto began=clock_ns();
  plateau_admission receipt{};
  const char* files[]{path};
  object_handle next{};
  if(advance&&!owner.space().load(lane->name(true),path,next,err))return false;
  const bool handled=advance?owner.offer(&next,1,receipt,err):owner.offer(files,1,receipt,err);
  if(advance&&(!handled||!receipt.verified||(!receipt.accepted&&!receipt.unchanged))){
    error cleanup{};
    if(!owner.space().drop_graph(next,cleanup)){err=cleanup;return false;}
    next={};
  }
  if(!checked_add(output.membership_work,receipt.membership_work,output.membership_work))
    return fail(err,errc::overflow,0,"cumulative proposal membership work overflow");
  if(!handled&&(!owner.healthy()||!owner.exact()||
      (err.code!=errc::resource_limit&&err.code!=errc::unsupported)))return false;
  if(!handled)complete=false;
  const auto refusal=handled?errc::none:err.code;
  err={};
  if(receipt.verified&&(receipt.best_total!=total||receipt.best_ua!=ua))
    return fail(err,errc::invalid_graph,total,"producer and admission checks disagree");
  const auto admitted_at=clock_ns();
  const bool settled=owner.settle(end,err);
  if(next.owner){
    if(settled){
      if(!owner.space().drop_graph(lane->tree.handle,err)||
         !lane->set(path,{next,total,ua},err))return false;
      ++lane->revision;
    }else{
      error cleanup{};
      if(!owner.space().drop_graph(next,cleanup)){err=cleanup;return false;}
    }
  }
  const auto ended=clock_ns();
  if(!settled)complete=false;
  if(receipt.accepted){
    output.last_chart_ns=ended-began;
    output.neutral_retained+=neutral&&!advance;
  }
  json_writer record{output.ledger_sink()};
  record.object().field("event","enrichment-offer").field("path",path).field("TOTAL",total).field("actual_UA",ua)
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
    job_result& job,error& err,bool detached=false,uint64_t publication_limit=full_work,
    uint64_t path_step=0) noexcept {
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
    meter publication{.limit=publication_limit,.deadline=producer_end,.started=start,.problem=err,.cancellation=cancellation.token()};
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
    const auto save_step=[](void* context,const graph& tree,uint64_t score,uint64_t actual,error& problem) noexcept {
      auto& out=*static_cast<output_state*>(context);
      path_buffer path{};
      memory_budget writer{4*mib};
      native_save_metrics saved{};
      return numbered_path(path,out.dir,"prefix-",out.serial,".pb",problem)&&
             save_native_bounded_atomic(tree,path,__UINT64_MAX__,writer,problem,saved)&&
             out.remember(path,score,actual,problem);
    };
    const pair_policy policy{.deep=item.depth>0,.rung=item.depth,.search_work=work,
      .publication_work=publication_limit,.deadline_ns=producer_end,.replacement=repair,
      .wide=item.wide,.chains=item.chains,.repair_only=repair,.repair_limit=paths?work-work/5:20'000'000,
      .portfolio=item.portfolio,.loss_rows=item.loss_rows,.skip_tiny=repair,
      .path_step=paths?path_step:0,.sink=&output,.save_step=save_step,.paths=paths,.guide=guide};
    success=produce_pairs(basis,candidate,limits,scratch,staging,producer_fitch(),policy,report,err,cancellation.token());
    verified=report.verified;total=report.total;ua=report.ua;
    // The full continuation can run out of publication work after a valid
    // checkpoint. The independently checked prefix remains admissible.
    if(!success&&err.code==errc::resource_limit&&report.step_saved){
      verified=report.verified=report.step_reused=true;
      total=report.total=report.step_total;
      ua=report.ua=report.step_ua;
    }
    job.complete=report.completed_menu&&!verified;
    job.stop=report.stop;job.work=report.work;job.publication_work=report.publication_work;
  }
  if(!success&&err.code!=errc::resource_limit)return false;
  err={};
  if(!verified)return true;
  if(!detached)++job.offers;
  path_buffer path{};
  if(job.prices.step_reused){
    if(!numbered_path(path,output.dir,"prefix-",output.serial,".pb",err))return false;
    return offer_file(owner,output,path,total,ua,search_end,job.complete,err);
  }
  if(!numbered_path(path,output.dir,"enrichment-",output.serial,".pb",err))return false;
  memory_budget writer{writer_bytes};
  native_save_metrics saved{};
  if(!save_native_bounded_atomic(candidate,path,__UINT64_MAX__,writer,err,saved))return false;
  job.bytes_written=saved.bytes_written;
  job.save_ns=output.last_write_ns=saved.total_ns;
  if(detached)return output.remember(path,total,ua,err);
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
    const plateau_options& policy,job_result& job,error& err,uint64_t allowance,
    uint64_t membership_limit) noexcept {
  const auto* source=owner.space().graph_view(owner.source(),err);if(!source)return false;
  path_buffer prefix{};
  if(!numbered_path(prefix,output.dir,"regional-",output.serial,{},err))return false;
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,producer_end,err))return false;
  plateau_region_result result{};
  // A local producer can be displaced by the other cursor or by chart
  // recombination. Its regional input must still be that producer's TREE.
  // Solving the shared Source here substitutes a different witness and
  // makes the regional TOTAL check fail as soon as the prices diverge.
  const bool local_geometry = deep || output.position != nullptr;
  const plateau_region_options options{.prefix=prefix,.memory_bytes=bytes,.deadline_ns=producer_end,.seed=seed,
    .neutrals=neutral,.geometry_plan=local_geometry,.sparse_profiles=policy.sparse_chart,
    .adaptive_profiles=policy.adaptive_chart,.guide=policy.guide,.aggregate_work=allowance};
  const bool success=plateau_search_regions(*source,basis,current.total,current.ua,options,result,err,cancellation.token());
  job={.stop=region_stop(result.status),.work=result.work,.trials=result.trials,.selected=result.selected,
    .attempted=result.attempted_targets,.offers=result.offer_count,.regional_seed=seed,
    .complete=result.registered_plan_complete&&(!allowance||result.completed_targets==result.attempted_targets),
    .regional_sparse=result.sparse_profiles,
    .regional_adaptive=result.adaptive_profiles,.regional_chart_stop=result.chart_stop,
    .regional_chart_work=result.chart_work,.guided_targets=result.guided_targets,
    .moved_targets=result.moved_targets,.top_priority=result.top_priority};
  if(!success&&err.code!=errc::resource_limit)return false;
  if(allowance&&!success&&result.status!=plateau_region_status::time_budget&&
     result.status!=plateau_region_status::memory_budget)job.stop="regional_resource_limit";
  err={};
  // Selection and publication finished before any Source mutation. The old
  // numerical basis can now retire as each saved TREE reaches the owner.
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(!output.remember(offer.path,offer.total,offer.actual_ua,err))return false;
  }
  for(size_t i=0;i<result.offer_count;++i){
    const auto& offer=result.offers[i];
    if(membership_limit){
      if(output.membership_work>=membership_limit){job.complete=false;job.stop="membership_limit";break;}
      owner.restrict_membership(membership_limit-output.membership_work);
    }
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
    job_result& job,error& err,uint64_t allowance) noexcept {
  job.stop="exchange_incomplete";
  const auto exchange_work=low(allowance?allowance:no_score,60'000'000'000ULL);
  if(allowance&&options.donor_count)
    return fail(err,errc::invalid_graph,0,"online exchange requires owned inputs");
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
    const auto* graph=owner.space().graph_view(handle,err);
    if(!graph||!numbered_path(name,output.dir,prefix,output.serial,".pb",err))return false;
    const auto cap=allowance?exchange_work-job.work:no_score;
    if(!cap)return fail(err,errc::resource_limit,0,"exchange snapshot allowance exhausted");
    const bool saved=save_native_bounded_atomic(*graph,name,cap,writer,err,metrics);
    job.bytes_written+=metrics.bytes_written;
    if(allowance)job.work+=metrics.bytes_written;
    return saved;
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
    if(allowance){
      // A screened tie still pays for comparing the two files.
      if(!duplicate_file(anchor,candidate,duplicate,job.work,err,exchange_work))return false;
    }else if(!duplicate_file(anchor,candidate,duplicate,output.history_compare_bytes,err))return false;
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
  if(job.path_position!=no_score)
    record.field("path_position",job.path_position).field("path_ceiling",job.path_ceiling)
      .field("previous_path_gain",job.previous_path_gain);
  if(job.allowance)record.field("allowance",job.allowance);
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
    if(item.kind==producer_kind::paths)
      record.field("step_work",p.step_work).field("step_gain",p.step_gain)
        .field("step_publication",p.step_publication).field("step_resumed",p.step_resumed)
        .field("step_saved",p.step_saved).field("step_reused",p.step_reused);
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

struct enrichment_cursor {
  uint64_t regional_attempt{},neutral_at{no_score},generation{},history{},opening{};
  uint64_t jobs_per_slice{no_score},paths_after{no_score};
  bool omit_paths{},online_regions{},adaptive_paths{};
  // Only update the schedule on a fresh menu. Decisions survive slice boundaries.
  uint64_t path_gain{},path_streak{},menu_gain{},path_ceiling{};
  uint64_t path_step{}, producer_limit{}, publication_limit{}, membership_limit{};
  size_t next{};
  bool active{},complete{};
};

const char* enrich(plateau_owner& owner,output_state& output,uint64_t search_end,uint64_t bytes,const plateau_options& options,
    bool deep,uint64_t& rounds,error& err,enrichment_cursor* retained=nullptr) noexcept {
  enrichment_cursor local{};
  auto& cursor=retained?*retained:local;
  const auto guided_generation=owner.generation();
  const auto initial_jobs=output.serial;
  auto* lane=output.position;
  while(clock_ns()<search_end){
    plateau_tree opening{};
    if(!owner.exact_tree(opening,err))return "enrichment_chart_incomplete";
    if(!output.checkpoint(owner,opening,err))return "enrichment_checkpoint_failed";
    // Other positions can change the grammar without changing this basis.
    const auto revision=lane?lane->revision:owner.generation();
    if(!cursor.active||cursor.generation!=revision){
      cursor.generation=revision;
      cursor.opening=lane?lane->tree.total:opening.total;
      cursor.history=output.history_sequence;
      cursor.next=0;
      cursor.active=cursor.complete=true;
      if(cursor.adaptive_paths){
        // Exploit a multi-point repair once, with a shorter follow-up.
        // Otherwise alternate first access with the ordinary head producer.
        cursor.menu_gain=cursor.path_gain;
        cursor.paths_after=cursor.path_streak==0||
          (cursor.path_streak==1&&cursor.menu_gain>=2)?0:1;
        cursor.path_ceiling=cursor.menu_gain<2?options.path_work:
          high(options.path_work/5,cursor.path_step+1);
      }
    }
    job_menu menu{options,deep};
    // Keep the remaining order and the menu cursor stable across slices.
    // A changed generation restarts the entire reordered menu.
    if(options.path_releases&&(cursor.omit_paths||cursor.paths_after!=no_score)){
      size_t i{};
      while(i<menu.count&&menu.items[i].kind!=producer_kind::paths)++i;
      if(i<menu.count){
        const auto item=menu.items[i];
        for(;i+1<menu.count;++i)menu.items[i]=menu.items[i+1];
        --menu.count;
        if(!cursor.omit_paths){
          const auto pos=low(cursor.paths_after,menu.count);
          for(i=menu.count;i>pos;--i)menu.items[i]=menu.items[i-1];
          menu.items[pos]=item;
          ++menu.count;
        }
      }
    }
    const auto generation=owner.generation();
    bool& complete=cursor.complete;
    for(size_t index=cursor.next;index<menu.count;++index){
      if(output.serial-initial_jobs>=cursor.jobs_per_slice)return "enrichment_slice_limit";
      const auto item=menu.items[index];
      const auto now=clock_ns();
      auto repair_reserve=high(4*ns,output.last_chart_ns);
      // Replacement runs need a literal write as well as chart settlement.
      // Never spend the final Source publication window on another proposal.
      if((item.kind==producer_kind::repair||item.kind==producer_kind::paths||item.kind==producer_kind::exchange)&&
         !checked_add(repair_reserve,output.last_write_ns,repair_reserve))return "enrichment_time_limit";
      if(now>=search_end||search_end-now<=repair_reserve)return "enrichment_time_limit";
      plateau_tree current{};
      if(lane)current=lane->tree;
      else if(!owner.exact_tree(current,err))return "enrichment_chart_incomplete";
      const auto* basis=owner.space().graph_view(current.handle,err);if(!basis)return "enrichment_chart_incomplete";
      auto work=normal_work;
      uint64_t allowance=deep?110*ns:40*ns;
      if(item.kind==producer_kind::regional)allowance=(deep?320:220)*ns;
      if((deep||item.wide)&&item.depth==3){work=120000000;allowance=205*ns;}
      if(item.kind==producer_kind::paths){
        work=cursor.adaptive_paths?cursor.path_ceiling:options.path_work;
        allowance=205*ns;
      }
      if(item.kind==producer_kind::exchange)allowance=205*ns;
      auto publication=full_work;
      if(cursor.producer_limit){
        if(output.producer_work>=cursor.producer_limit||
           output.publication_work>=cursor.publication_limit||
           output.membership_work>=cursor.membership_limit)return "online_reserve";
        const auto balance=cursor.producer_limit-output.producer_work;
        if(item.kind==producer_kind::regional){
          if(!cursor.online_regions)return "online_regional_reserve";
          if(balance<2)return "online_reserve";
          work=balance/2;
        }else if(item.kind==producer_kind::exchange){
          if(!cursor.online_regions)return "online_exchange_reserve";
          work=low(60'000'000'000ULL,balance);
        }else work=low(work,balance);
        publication=low(publication,cursor.publication_limit-output.publication_work);
        owner.restrict_membership(cursor.membership_limit-output.membership_work);
      }
      const auto producer_end=now+low(allowance,search_end-now-repair_reserve);
      if(producer_end<=now)return "enrichment_time_limit";
      const auto job_generation=owner.generation();
      // A retained owner can change its attaining literal mid-slice. Never
      // apply an old proof's ordering after that adoption.
      auto policy=options;
      if(retained&&job_generation!=guided_generation)policy.guide={};
      ++output.serial;
      job_result job{};
      bool okay{};
      if(item.kind==producer_kind::exchange){
        okay=stage_exchange(owner,output,current,options,bytes,producer_end,search_end,job,err,
                            cursor.producer_limit?work:0);
        if(!okay&&cursor.producer_limit&&err.code==errc::resource_limit&&owner.exact()){
          err={};job.stop="exchange_resource_limit";job.complete=false;okay=true;
        }
      }else if(item.kind==producer_kind::regional){
        const unsigned neutral=current.total==cursor.neutral_at?0:(options.clade_exchange?4:1);
        cursor.neutral_at=current.total;
        job.regional_seed=options.paired_seeds?worker_seed(options.seed,0x524547,cursor.regional_attempt++):options.seed+output.serial;
        okay=stage_regions(owner,output,*basis,current,bytes,producer_end,search_end,job.regional_seed,deep,neutral,
          policy,job,err,cursor.producer_limit?work:0,cursor.membership_limit);
      }else okay=stage_pairs_or_pure(owner,output,*basis,item,bytes,work,producer_end,search_end,
        policy.guide,job,err,false,publication,cursor.path_step);
      if(cursor.producer_limit){
        job.allowance=work;
        if(job.work>work||job.publication_work>publication){
          fail(err,errc::overflow,output.serial,"online job exceeded its grant");return "ledger_failed";
        }
      }
      if(cursor.adaptive_paths){
        job.path_position=cursor.paths_after;
        job.path_ceiling=cursor.path_ceiling;
        job.previous_path_gain=cursor.menu_gain;
        if(item.kind==producer_kind::paths){
          job.allowance=work;
          if(job.work>work){
            fail(err,errc::overflow,output.serial,"path job exceeded its grant");return "ledger_failed";
          }
          ++cursor.path_streak;
          const auto after=lane?lane->tree.total:owner.exact()?owner.exact_total():current.total;
          cursor.path_gain=okay&&owner.exact()&&after<current.total?current.total-after:0;
        }else cursor.path_streak=0;
      }
      job.reserve_ns=repair_reserve;
      if(!write_job(output.ledger_sink(),item,job_generation,current.total,job,now,policy.guide,err))return "ledger_failed";
      if(lane){
        if(lane->probe.count<2){
          const auto j=lane->probe.count++;
          auto& v=lane->probe.values;
          v[0][j]=current.total-lane->tree.total;
          v[1][j]=job.prices.repair_strict;
          v[2][j]=job.prices.repair_open;
          v[3][j]=job.prices.repair_quotes;
          v[4][j]=job.prices.debit;
        }
        json_writer step{output.ledger_sink()};
        step.object().field("event","cursor").field("index",lane->index).field("job",output.serial)
          .field("before",current.total).field("after",lane->tree.total).field("path",lane->path)
          .field("advanced",current.total>lane->tree.total).field("revision",lane->revision)
          .field("generation",owner.generation()).end();
        if(!step.finish_line()){
          fail(err,errc::io,0,"could not record cursor advance");return "ledger_failed";
        }
      }
      if(!checked_add(output.producer_work,job.work,output.producer_work)||
         !checked_add(output.publication_work,job.publication_work,output.publication_work)){
        fail(err,errc::overflow,0,"cumulative producer work overflow");return "ledger_failed";
      }
      cursor.next=index+1;
      complete=complete&&job.complete;
      if(!okay||!owner.exact())return "enrichment_repair_incomplete";
      if((lane?lane->tree.total:owner.exact_total())<cursor.opening){complete=false;break;}
    }
    ++rounds;
    // When explicit donors ran first, a newly retained complementary tree
    // changes the exchange menu even if its owner admission was screened.
    const bool repeat_exchange=options.donor_count&&cursor.history!=output.history_sequence;
    complete=complete&&!repeat_exchange&&!(cursor.omit_paths&&options.path_releases);
    cursor.active=false;
    json_writer record{output.ledger_sink()};
    record.object().field("event","plateau-enrichment-round").field("round",rounds)
      .field("start_generation",generation).field("end_generation",owner.generation())
      .field("start_TOTAL",cursor.opening).field("end_TOTAL",lane?lane->tree.total:owner.exact_total())
      .field("menu_complete",complete).end();
    if(!record.finish_line()){
      fail(err,errc::io,0,"could not write enrichment round receipt");return "ledger_failed";
    }
    if(lane){
      if(lane->revision!=revision)continue;
      return "cursor_menu_exhausted";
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

// A single early reconnection spends the outer optimizer's call and work
// allowances. A strict offer can change all subsequent enrichment prices.
bool interleave(plateau_owner& owner,output_state& output,plateau_handoff& h,
    uint64_t end,uint64_t bytes,error& err) noexcept {
  const auto now=clock_ns();
  if(!h.allowance||!output.have_best||output.best_total!=owner.exact_total()||
     !now||end<=now||end-now<=ns)return true;
  path_buffer path{};
  if(!run_path(path,output.dir,"handoff-tbr.pb",err))return false;
  topology_bound_meter meter{h.allowance};
  meter.deadline_ns=now+(end-now)/3;
  tbr::report r{};
  h.attempted=true;
  h.opening=output.best_total;
  uint64_t ua{};
  {
    memory_budget memory{bytes};
    bool ok=tbr::propose(output.best,path,32,true,r,memory,meter,err);
    if(ok&&r.literal!=h.opening)
      return fail(err,errc::invalid_graph,0,"SPR handoff lost the current price");
    h.proposed=r.best;h.evaluated=r.evaluated;
    if(ok&&r.available&&r.best<r.literal){
      joint_profile read{memory};
      ok=profile_joint_input(path,output.best,false,memory,meter,read,err);
      if(ok&&read.total!=r.best)
        return fail(err,errc::invalid_graph,0,"reconnection price changed on readback");
      ua=read.ua;h.strict=ok;
    }
    h.work=meter.used;
    if(!ok){
      if(err.code!=errc::resource_limit&&meter.stop==topology_bound_stop::none)return false;
      h.capped=true;err={};
    }
  }
  bool complete=true;
  if(h.strict&&!offer_file(owner,output,path,h.proposed,ua,end,complete,err))return false;
  h.checked=output.best_total;
  json_writer j{output.ledger_sink()};
  j.object().field("event","handoff-tbr").field("opening",h.opening)
    .field("strict",h.strict).field("capped",h.capped).field("checked",h.checked)
    .field("work",h.work).end();
  return j.finish_line(false)||fail(err,errc::io,0,"could not log SPR reconnection");
}

void search_open_owner(workspace& space,plateau_owner& owner,output_state& output,const plateau_options& options,
    const cpu_placement& placement,uint64_t started,uint64_t search_end,uint64_t worker_bytes,ogi::stop_token cancel,
    bool deep,run_result& result,error& err,enrichment_cursor* retained=nullptr) noexcept {
  const auto initial=owner.generation();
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
  path_buffer leader{};
  if(options.handoff&&!run_path(leader,output.dir,"spr-leader.pb",err))return;
  if(!run_path(spr_fallback,output.dir,"spr-unadmitted.pb",err))return;
  const auto& cpus=options.cpus;
  const plateau_spr_options spr_policy{.deadline_ns=spr_end,.handoff_deadline_ns=search_end,.worker_bytes=worker_bytes,
    .seed=options.seed,.threads=placement.threads,
    .cpus={int(cpus[0]),int(cpus[1]),int(cpus[2]),int(cpus[3])},
    .pin_threads=placement.pinned,.deep=deep,.ledger=output.ledger_sink(),
    .unadmitted_witness_path=spr_fallback,.cancellation=cancel,
    .donor_paths=options.clade_exchange?donor_paths:nullptr,
    .leader_path=options.handoff?leader:nullptr,
#ifdef LARCH3_RESEARCH_CONTROLS
    .founders=options.handoff&&options.handoff->founders,
#endif
    .leader_pulses=options.handoff?options.handoff->leader_pulses:0,
    .scout_waves=options.handoff?options.handoff->scout_waves:0,
    .leader_seconds=options.handoff?options.handoff->leader_seconds:0};
  result.stop="spr_chart_incomplete";
  if(skip_spr)result.spr.reason=options.spr_seconds?"startup_budget":"direct_handoff";
  const bool spr_okay=skip_spr||run_plateau_spr(space,owner,spr_policy,result.spr,err);
  output.spr_count=result.spr.donor_count;
  if(auto* h=options.handoff){
    h->donors=output.spr_count;
    h->leader_saved=result.spr.leader_saved;
    h->leader_total=result.spr.leader_total;
    h->leader_ua=result.spr.leader_ua;
    h->leader_passes=result.spr.leader_passes;
    h->leader_drift=result.spr.leader_drift;
    h->leader_escapes=result.spr.leader_escapes;
    h->leader_stalls=result.spr.leader_stalls;
    h->scout_stalls=result.spr.scout_stalls;
    h->flat_waves=result.spr.flat_waves;
#ifdef LARCH3_RESEARCH_CONTROLS
    h->scout_donors=result.spr.scout_donors;
    h->tied_donors=result.spr.tied_donors;
    h->stalled_donors=result.spr.stalled_donors;
#endif
  }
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
  if(options.handoff&&!deep&&!interleave(owner,output,*options.handoff,search_end,worker_bytes,err)){
    result.stop="handoff_repair_incomplete";return;
  }
  auto menu=options;
  if(retained&&initial!=owner.generation())menu.guide={};
  result.stop=enrich(owner,output,search_end,worker_bytes,menu,deep,result.rounds,err,retained);
  if(result.spr.offers_deferred&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="spr_offers_pending";
  if(result.spr.donor_open&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="spr_donor_budget";
  if(options.spr_seconds&&!result.spr.checked&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="plateau_spr_without_checked_endpoint";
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
  search_open_owner(space,owner,output,options,placement,started,search_end,worker_bytes,cancel,deep,result,err);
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
  output_state out{};
  out.dir=resolved;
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


// All graph handles, the workspace, its stop source and the observer live in
// one non-moving allocation. Destruction order releases the borrows first.
struct plateau_session::state {
  static constexpr uint64_t observer_bytes=64*mib;
  const plateau_session_limits limits;
  const uint64_t deadline,memory_mib,total,host,shared,owner_bytes,worker_bytes;
  const bool sparse,adaptive;
  ogi::deadline_stop timer{};
  memory_budget observer{observer_bytes};
  joint_trace trace{observer,limits.trace_work?limits.trace_work:2'000'000'000};
  memory_budget memory;
  workspace space;
  plateau_owner owner;
  offer_history history{};
  enrichment_cursor cursor{};
  producer_position positions[2]{};
  enrichment_cursor menus[2]{};
  size_t position_count{};
  uint64_t rounds{},slices{};
  bool deep{},spr_open{},blocked{},literal_used{};

  state(const plateau_options& config,uint64_t end,plateau_session_limits reduced) noexcept
    :limits{reduced},deadline{end},memory_mib{config.memory_mib},total{memory_mib*mib},host{low(total/4,512*mib)},
     shared{(total-host)/100*55},owner_bytes{shared-observer_bytes-8*mib},worker_bytes{total-host-shared},
     sparse{config.sparse_chart},adaptive{config.adaptive_chart},
     memory{low(512*mib,owner_bytes/12)},space{memory,owner_options(owner_bytes,timer.token(),sparse,adaptive,reduced)},
     owner{space,{.max_repair_slices=reduced.repair_slices,
                  .membership_owner_bytes=low(64*mib,host/4),.membership_query_bytes=low(128*mib,host/2),
                  .cancellation=timer.token(),.trace=&trace}} {
    cursor.jobs_per_slice=limits.jobs_per_slice;
    cursor.paths_after=limits.paths_after;
    cursor.adaptive_paths=limits.adaptive_paths;
    cursor.omit_paths=limits.omit_paths;
    cursor.path_step=limits.path_step;
    cursor.online_regions=limits.online_regions;
    cursor.producer_limit=limits.producer_work;
    cursor.publication_limit=limits.publication_work;
    cursor.membership_limit=limits.membership_work;
  }

  uint64_t reservation() const noexcept {
    workspace_snapshot held{};
    error ignored{};
    // Include the bounded state, trace owner and watchdog. All producer,
    // merger and membership temporaries have retired at this barrier.
    return space.list_objects(held,ignored)&&held.reserved_bytes<=owner_bytes?
      held.reserved_bytes+observer_bytes+5*mib:shared;
  }

  bool available(error& err) const noexcept {
    if(!owner.healthy())return fail(err,errc::invalid_graph,0,"persistent chart owner unavailable");
    return (!blocked&&clock_ns()<deadline)||
      fail(err,errc::resource_limit,owner.generation(),"persistent chart lifetime exhausted");
  }

  // This is a union of physical productions. Feed the original donor handle
  // into adopt so every input production is checked against the prospective
  // graph before any old Source handle can be retired.
  bool merge_dag(object_handle donor,plateau_admission& admission,error& err) noexcept {
    resident_merger_begin_report begun{};
    merger_handle merger{};
    if(!space.begin_merger("session_merge",owner.source(),merger,begun,err))return false;
    object_handle prospective{};
    const auto staged=[&]() noexcept {
      resident_merger_add_report added{};
      if(!space.add_merger(merger,donor,added,err))return false;
      if(!added.input.added)return fail(err,errc::invalid_graph,0,"session merger refused donor");
      if(added.status.nodes>source_nodes||added.status.edges>source_edges)
        return fail(err,errc::resource_limit,added.status.nodes,"session union exceeds Source limits");
      const auto* name=owner.generation()%2?"session_union0":"session_union1";
      resident_merger_publish_report published{};
      return space.publish_merger_preserving_reference(name,merger,prospective,published,err)&&
        ((published.published&&published.validated)||fail(err,errc::invalid_graph,0,"unvalidated session union"));
    }();
    resident_merger_retire_report retired{};
    error cleanup{};
    const bool released=space.retire_merger(merger,retired,cleanup);
    if(!released)retain_error(err,cleanup);
    bool okay=staged&&released&&owner.adopt(prospective,admission,err,donor);
    if(prospective.owner&&!admission.accepted&&!space.drop_graph(prospective,cleanup)){
      retain_error(err,cleanup);okay=false;
    }
    return okay;
  }

  bool seed(const char* path,output_state* output,plateau_admission& admission,error& err) noexcept {
    auto& work=output?output->membership_work:history.membership_work;
    if(limits.membership_work){
      if(work>=limits.membership_work)
        return fail(err,errc::resource_limit,work,"session donor membership budget exhausted");
      owner.restrict_membership(limits.membership_work-work);
    }
    ogi::io::readonly_file_status info{};
    if(!path||!*path||ogi::io::inspect_path(path,info)||!info.regular||info.negative_size||!info.bytes)
      return fail(err,errc::io,0,"session donor needs a readable regular file");
    if(info.bytes>plateau_owner_limits{}.max_snapshot_bytes)
      return fail(err,errc::resource_limit,info.bytes,"session donor exceeds snapshot allowance");
    object_handle donor{};
    if(!space.load("session_input",path,donor,err))return false;
    const auto* graph=space.graph_view(donor,err);
    const bool tree=graph&&graph->nodes.size()==graph->edges.size()+1;
    auto okay=graph&&(tree?owner.offer(&donor,1,admission,err):merge_dag(donor,admission,err));
    if(!checked_add(work,admission.membership_work,work))
      okay=fail(err,errc::overflow,0,"session membership work overflow");
    if(tree&&output&&admission.verified&&(okay||err.code==errc::resource_limit)){
      // Preserve the actual admitted literal even if subsequent repair caps.
      path_buffer copy{};
      native_save_metrics metrics{};
      memory_budget writer{4*mib};
      error saved{};
      if(!run_path(copy,output->dir,"donor.pb",saved)||
         !save_checkpoint(space,donor,copy,writer,metrics,saved)||
         !output->remember(copy,admission.best_total,admission.best_ua,saved)){
        retain_error(err,saved);okay=false;
      }
    }
    error cleanup{};
    if(!space.drop_graph(donor,cleanup)){retain_error(err,cleanup);return false;}
    return okay;
  }

  bool bootstrap(const plateau_options& config,error& err) noexcept {
    if(!start_deadline(timer,deadline,err))return false;
    object_handle first{};
    if(!space.load("session_founder",config.source,first,err)||!owner.open(first,err)||
       !owner.settle(deadline,err))return false;
    for(unsigned i=0;i<config.donor_count;++i){
      plateau_admission admission{};
      if(!seed(config.donors[i],nullptr,admission,err)||!owner.settle(deadline,err))return false;
    }
    plateau_tree current{};
    if(!owner.exact_tree(current,err))return false;
    const auto* tree=space.graph_view(current.handle,err);
    if(!tree)return false;
    deep=tree->nodes.size()>12000;
    return true;
  }

  bool member(const char* path,error& err,producer_position* pin=nullptr,
              uint64_t total_score=0,uint64_t actual=0) noexcept {
    if(!available(err))return false;
    if(!owner.exact())return fail(err,errc::resource_limit,0,"cannot check a pending grammar generation");
    ogi::io::readonly_file_status info{};
    if(!path||!*path||ogi::io::inspect_path(path,info)||!info.regular||info.negative_size||!info.bytes)
      return fail(err,errc::io,0,"restored witness needs a readable regular file");
    if(info.bytes>plateau_owner_limits{}.max_snapshot_bytes)
      return fail(err,errc::resource_limit,info.bytes,"restored witness exceeds snapshot allowance");
    object_handle input{};
    if(limits.membership_work&&history.membership_work>=limits.membership_work)
      return fail(err,errc::resource_limit,history.membership_work,"no membership budget left");
    if(!space.load(pin?pin->name():"session_member",path,input,err))return false;
    const auto checked=[&]() noexcept {
      const auto* source=space.graph_view(owner.source(),err);
      if(!source)return false;
      const auto* witness=space.graph_view(input,err);
      if(!witness)return false;
      if(pin){
        uint64_t score{},ua{};
        if(!plateau_tree_score(*witness,score,ua,err))return false;
        if(score!=total_score||ua!=actual||score<owner.exact_total())
          return fail(err,errc::invalid_graph,score,"cursor literal price mismatch");
      }
      // Check one coherent derivation including the physical UA root.
      // Reassigned internal labels need not occur in the stored grammar.
      const auto map_bytes=low(32*mib,worker_bytes/8);
      const auto scratch=(worker_bytes-map_bytes)/2;
      memory_budget facts{scratch},query{scratch},maps{map_bytes};
      native_grammar_literal_preparation prepared;
      native_grammar_literal_witness_map selected{maps};
      native_grammar_literal_preparation_report setup{};
      native_grammar_literal_witness_report match{};
      const native_grammar_literal_limits bounds{.max_source_nodes=source_nodes,.max_source_edges=source_edges,
        .max_literal_nodes=source_nodes,.max_literal_edges=source_edges,
        .max_work=limits.membership_work?low(limits.membership_work-history.membership_work,3'200'000'000):3'200'000'000};
      const bool okay=prepared.initialize(*source,facts,query,bounds,setup,err,timer.token())&&
        prepared.capture_witness(*source,*witness,selected,query,match,err,timer.token());
      auto& work=history.membership_work;
      if(!checked_add(work,setup.work,work)||!checked_add(work,match.work,work))
        return fail(err,errc::overflow,0,"restored witness membership work overflow");
      return okay&&((match.completed&&match.member&&match.maps_ready&&match.observations_verified&&
        selected.usable()&&selected.edge_count()==witness->edges.size())||
        fail(err,errc::invalid_graph,0,"restored witness has no complete derivation in the committed grammar"));
    }();
    if(checked&&pin)return pin->set(path,{input,total_score,actual},err);
    error cleanup{};
    if(!space.drop_graph(input,cleanup)){retain_error(err,cleanup);return false;}
    return checked;
  }

  bool snapshot(output_state& out,run_result& result,const plateau_options& options,
                uint64_t started,uint64_t previous,plateau_snapshot& snap,error& err) noexcept {
    auto& chart=owner.chart().operation.chart;
    result.generation=owner.generation();
    result.effective_sparse=chart.sparse_profiles;
    path_buffer source{},witness{},trace_file{};
    if(!run_path(source,out.dir,"source.pb",err)||!run_path(witness,out.dir,"witness.pb",err)||
       !run_path(trace_file,out.dir,"trace.jsonl",err))return false;
    const auto* graph=space.graph_view(owner.source(),err);
    if(!graph)return false;
    memory_budget writer{4*mib};
    native_save_metrics saved{};
    if(!save_checkpoint(space,owner.source(),source,writer,saved,err))return false;
    result.have_source=true;
    if(owner.exact()){
      if(!owner.exact_tree(result.terminal,err)||
         !save_checkpoint(space,result.terminal.handle,witness,writer,saved,err))return false;
      result.exact=true;
      if(!out.remember(witness,result.terminal.total,result.terminal.ua,err))return false;
    }
    if(!out.have_best)return fail(err,errc::resource_limit,0,"session has no checked witness");
    if(!trace.save(trace_file,err,source))return false;
    result.qualified=result.exact&&!spr_open&&result.terminal.total==out.best_total&&
      ogi::string_view{result.stop}=="declared_enrichment_plateau";
    if(!checked_add(rounds,result.rounds,rounds))return fail(err,errc::overflow,0,"session round counter overflow");
    const auto stats=trace.report();
    snap={.generation=result.generation,.total=result.terminal.total,.ua=result.terminal.ua,
      .nodes=graph->nodes.size(),.edges=graph->edges.size(),.chart_work=chart.work,
      .combinations=chart.combinations,.states=chart.states,.jobs=out.serial,.rounds=rounds,
      .producer_work=out.producer_work,.publication_work=out.publication_work,.membership_work=out.membership_work,
      .trace_work=stats.work,.trace_retained=stats.retained,.reserved_bytes=reservation(),
      .exact=result.exact,.pending=!result.exact,.accepted=result.generation!=previous,
      .exhausted=!result.exact&&(chart.terminal||chart.advances>=limits.repair_slices||clock_ns()>=deadline)};
    json_writer record{out.ledger_sink()};
    record.object().field("event","plateau-snapshot").field("generation",snap.generation)
      .field("previous_generation",previous).field("exact",snap.exact).field("pending",snap.pending)
      .field("accepted",snap.accepted).field("exhausted",snap.exhausted)
      .field("nodes",snap.nodes).field("edges",snap.edges).field("chart_work",snap.chart_work)
      .field("combinations",snap.combinations).field("states",snap.states).field("jobs",snap.jobs)
      .field("rounds",snap.rounds).field("producer_work",snap.producer_work)
      .field("publication_work",snap.publication_work).field("membership_work",snap.membership_work)
      .field("trace_work",snap.trace_work).field("trace_retained",snap.trace_retained)
      .field("reserved_bytes",snap.reserved_bytes).field("menu_cursor",cursor.active?cursor.next:0)
      .field("regional_attempt",cursor.regional_attempt).end();
    if(!record.finish_line())return fail(err,errc::io,0,"cannot write persistent snapshot receipt");
    if(!out.clean_ledger(err))return false;
    result.elapsed=clock_ns()-started;
    if(!write_result(out,result,options,{1,false},source,witness,result.qualified?0:3,err))return false;
    snap.best={.total=out.best_total,.ua=out.best_ua,.generation=snap.generation,.checked=true,
               .exact=snap.exact,.qualified=result.qualified,.stop=result.stop};
    const ogi::string_view parts[]{out.best};
    if(!ogi::try_build_c_string(snap.best.witness,sizeof(snap.best.witness),parts,1))
      return fail(err,errc::overflow,0,"session witness path overflow");
    history=out;
    blocked=snap.exhausted;
    return true;
  }

  // Keep the search policy fixed across a partially executed menu. A change
  // to the menu or to its explicit donor list starts a new round. Attempts,
  // chart quotas, neutral allowances and paid work are never reset here.
  plateau_options last{};
  path_buffer previous_donors[plateau_options::donor_capacity]{};
  bool menu(const plateau_options& p,error& err) noexcept {
    bool changed=last.repair!=p.repair||last.wide_releases!=p.wide_releases||
      last.chain_releases!=p.chain_releases||last.paid_first!=p.paid_first||
      last.repair_portfolio!=p.repair_portfolio||last.repair_loss_rows!=p.repair_loss_rows||
      last.path_releases!=p.path_releases||last.path_work!=p.path_work||
      last.clade_exchange!=p.clade_exchange||last.exchange_source!=p.exchange_source||
      last.donor_count!=p.donor_count;
    for(unsigned i=0;i<p.donor_count;++i){
      const ogi::string_view path[]{p.donors[i]};
      changed=changed||path[0]!=previous_donors[i];
      if(!ogi::try_build_c_string(previous_donors[i],sizeof(previous_donors[i]),path,1))
        return fail(err,errc::overflow,i,"persistent exchange donor path overflow");
    }
    if(changed){
      cursor.active=false;
      for(auto& m:menus)m.active=false;
    }
    last=p;
    last.source=last.out=nullptr;
    last.guide={};last.outcome=nullptr;
    for(auto& path:last.donors)path=nullptr;
    return true;
  }

  bool literal_pass(output_state& out,const plateau_options& p,uint64_t end,run_result& result,error& err) noexcept {
    // This pass has no chart authority. Keep all pending handles and their
    // counters intact while repricing the independently verified literal.
    literal_used=true;
    ++slices;
    const uint64_t began=clock_ns(),previous=out.best_total;
    object_handle input{};
    if(!space.load("literal_input",out.best,input,err))return false;
    const auto checked=[&]() noexcept {
      const auto* basis=space.graph_view(input,err);
      if(!basis)return false;
      const auto* source=space.graph_view(owner.source(),err);
      if(!source)return false;
      uint64_t total{},ua{};
      {
        memory_budget query{worker_bytes};
        if(!plateau_tree_score(*basis,total,ua,err)||!check_native_observations(*source,*basis,query,err))return false;
      }
      if(total!=previous||ua!=out.best_ua)
        return fail(err,errc::invalid_graph,0,"checked literal changed before indexed repair");
      const menu_item item{producer_kind::paths,3,false,false,p.repair_portfolio,p.repair_loss_rows};
      job_result job{};
      ++out.serial;
      const auto limit=began+low(205*ns,end>began?end-began:0);
      if(clock_ns()>=limit)job.stop="time_budget";
      else if(!stage_pairs_or_pure(owner,out,*basis,item,worker_bytes,p.path_work,limit,end,p.guide,job,err,true))
        return false;
      if(!write_job(out.ledger_sink(),item,owner.generation(),total,job,began,p.guide,err))return false;
      if(!checked_add(out.producer_work,job.work,out.producer_work)||
         !checked_add(out.publication_work,job.publication_work,out.publication_work))
        return fail(err,errc::overflow,0,"cumulative literal work overflow");
      result.stop=out.best_total<previous?"literal_repair_improved":
        job.complete?"literal_repair_flat":"literal_repair_incomplete";
      json_writer row{out.ledger_sink()};
      row.object().field("event","literal-repair").field("generation",owner.generation())
        .field("input_TOTAL",total).field("checked_TOTAL",out.best_total).field("admitted",false)
        .field("work_limit",p.path_work).field("stop",result.stop).end();
      return row.finish_line()||fail(err,errc::io,0,"literal repair ledger failed");
    }();
    error cleanup{};
    if(!space.drop_graph(input,cleanup)){retain_error(err,cleanup);return false;}
    return checked;
  }

  bool barrier(const char* directory,const plateau_options* search,const char* external,
               plateau_snapshot& receipt,error& err,uint64_t repair_end=0,bool detached=false,
               size_t position=SIZE_MAX) noexcept {
    receipt={};err={};
    if(position!=SIZE_MAX&&(!search||detached||position>=position_count))
      return fail(err,errc::invalid_graph,position,"unknown search cursor");
    if(detached){
      if(!search||!search->path_releases||!history.have_best||!blocked||!owner.healthy()||owner.exact())
        return fail(err,errc::invalid_graph,0,"indexed literal repair needs a checked pending chart at its lifetime cap");
      if(literal_used)return fail(err,errc::resource_limit,0,"literal repair allowance exhausted");
    }else if(!available(err))return false;
    const auto started=clock_ns();
    if(started>=deadline)return fail(err,errc::resource_limit,0,"persistent search deadline expired");
    plateau_options options{.memory_mib=memory_mib,.spr_seconds=0,.seconds=0,.threads=1,
      .sparse_chart=sparse,.adaptive_chart=adaptive};
    uint64_t end=deadline;
    if(search){
      options=*search;
      if(!options.source)options.source="retained";
      if(const auto* reason=plateau_options_error(options))return fail(err,errc::invalid_graph,0,reason);
      if(options.memory_mib!=memory_mib||options.sparse_chart!=sparse||options.adaptive_chart!=adaptive||
         options.explicit_cpu_list||options.threads>1)
        return fail(err,errc::invalid_graph,0,"persistent search requires one worker and the opening memory and chart policy");
      const auto window=low(deadline-started,options.seconds*ns);
      end=started+window-low(window/3,high(2*ns,history.last_write_ns));
      if(!detached&&!menu(options,err))return false;
    }
    path_buffer resolved{};
    if(!directory||!*directory||!ogi::io::valid_utf8_string(directory)||
       ogi::string_view{directory}.size()>=path_capacity-128||ogi::io::create_directory_exclusive(directory)||
       ogi::io::canonical_path(directory,{resolved,sizeof(resolved)})||!ogi::io::valid_utf8_string(resolved))
      return fail(err,errc::io,0,"session snapshot requires a new output directory");
    output_state out{};
    static_cast<offer_history&>(out)=history;
    out.dir=resolved;
    if(!out.begin(err))return false;
    run_result result{.stop="session_checkpoint"};
    // The controller records one turn per search slice, including a slice
    // spent entirely on a pending chart. Donor and checkpoint calls don't turn.
    const bool turn=position_count&&search&&!detached;
    const auto selected=!turn?0:position==SIZE_MAX?slices%position_count:position;
    if(turn){
      ++slices;
      positions[selected].probe={};
    }
    const auto before=owner.generation();
    if(detached){
      if(!literal_pass(out,options,end,result,err))return false;
    }else if(search||external){
      if(!owner.exact())options.guide={};
      if(!owner.exact()&&!owner.settle(end,err)){
        if(err.code!=errc::resource_limit)return false;
        result.stop="session_repair_pending";
      }else if(external){
        plateau_tree current{};
        if(!owner.exact_tree(current,err)||!out.checkpoint(owner,current,err))return false;
        plateau_admission entry{};
        const bool admitted=seed(external,&out,entry,err);
        if(!admitted&&err.code!=errc::resource_limit)return false;
        result.stop=!admitted?"session_admission_capped":entry.accepted?"session_admitted":"session_unchanged";
        const auto limit=repair_end?low(end,repair_end):end;
        if(admitted&&!owner.settle(limit,err))result.stop="session_repair_pending";
        json_writer offer{out.ledger_sink()};
        offer.object().field("event","session-admission").field("accepted",entry.accepted)
          .field("unchanged",entry.unchanged).field("verified",entry.verified)
          .field("membership_work",entry.membership_work).field("extension_work",entry.extension_work)
          .field("generation",entry.generation).field("settled",owner.exact()).end();
        if(!offer.finish_line())return fail(err,errc::io,0,"session admission ledger failed");
      }else if(position_count){
        const auto i=selected;
        out.position=&positions[i];
        out.collect_history=options.clade_exchange;
        options.guide={};
        result.handoff=owner.exact_total();
        result.spr.reason="cursor";
        menus[i].producer_limit=cursor.producer_limit;
        result.stop=enrich(owner,out,end,worker_bytes,options,deep,result.rounds,err,&menus[i]);
        cursor=menus[i];
      }else if(!slices++){
        search_open_owner(space,owner,out,options,{1,false},started,end,worker_bytes,timer.token(),
                          deep,result,err,&cursor);
        spr_open=result.spr.donor_open||result.spr.offers_deferred||(options.spr_seconds&&!result.spr.checked);
      }else{
        options.spr_seconds=0;
        result.spr.reason="retained_owner";
        result.handoff=owner.exact_total();
        result.stop=enrich(owner,out,end,worker_bytes,options,deep,result.rounds,err,&cursor);
        if(spr_open&&ogi::string_view{result.stop}=="declared_enrichment_plateau")result.stop="spr_offers_pending";
      }
    }
    if(!owner.healthy()||(err.code!=errc::none&&err.code!=errc::resource_limit))return false;
    err={};
    plateau_snapshot published{};
    if(!snapshot(out,result,options,started,before,published,err)){
      blocked=true;
      return false;
    }
    receipt=published;
    if(turn){
      receipt.cursor_total=positions[selected].tree.total;
      receipt.probe=positions[selected].probe;
    }
    return true;
  }
};

plateau_session::~plateau_session(){close();}

void plateau_session::close() noexcept {
  if(!state_)return;
  state_->~state();
  control_.deallocate(state_);
  state_=nullptr;
}

uint64_t plateau_session::reserved_bytes() const noexcept {
  return state_?state_->reservation():0;
}

bool plateau_session::open(const plateau_options& config,uint64_t end,error& err,plateau_session_limits limits) noexcept {
  err={};
  if(state_||!config.source||!*config.source||!end||end==no_score||
     config.memory_mib<1024||config.memory_mib>no_score/mib||config.donor_count>plateau_options::donor_capacity||
     (config.sparse_chart&&config.adaptive_chart)||!limits.jobs_per_slice||
     !limits.chart_work||limits.chart_work>plateau_session_limits{}.chart_work||
     !limits.combinations||limits.combinations>plateau_session_limits{}.combinations||
     !limits.states||limits.states>plateau_session_limits{}.states||
     !limits.repair_slices||limits.repair_slices>plateau_session_limits{}.repair_slices)
    return fail(err,errc::invalid_graph,0,"invalid persistent grammar configuration");
  if(clock_ns()>=end)return fail(err,errc::resource_limit,0,"persistent grammar deadline expired");
  void* data=control_.allocate(sizeof(state),err);
  if(!data)return false;
  state_=::new(data) state{config,end,limits};
  if(state_->bootstrap(config,err))return true;
  close();
  return false;
}

bool plateau_session::checkpoint(const char* dir,plateau_snapshot& snap,error& err) noexcept {
  snap={};
  if(!state_)return fail(err,errc::invalid_graph,0,"persistent grammar is closed");
  return state_->barrier(dir,nullptr,nullptr,snap,err);
}

bool plateau_session::verify_member(const char* witness,error& err) noexcept {
  err={};
  if(!state_)return fail(err,errc::invalid_graph,0,"persistent grammar is closed");
  return state_->member(witness,err);
}

bool plateau_session::pin_cursor(const char* path,uint64_t total,uint64_t ua,
                                 uint64_t& work,error& err) noexcept {
  work=0;
  if(!state_||state_->slices||state_->position_count>=2)
    return fail(err,errc::invalid_graph,0,"cursors must precede search and number at most two");
  auto& s=*state_;
  auto& lane=s.positions[s.position_count];
  lane.index=s.position_count;
  const auto before=s.history.membership_work;
  if(!s.member(path,err,&lane,total,ua))return false;
  work=s.history.membership_work-before;
  s.menus[s.position_count++]=s.cursor;
  return true;
}

bool plateau_session::producer_limit(uint64_t amount,error& err) noexcept {
  if(!state_||!state_->limits.producer_work||!amount||amount<state_->history.producer_work)
    return fail(err,errc::invalid_graph,amount,"invalid transfer of producer work");
  state_->cursor.producer_limit=amount;
  return true;
}

bool plateau_session::advance_slice(const plateau_options& p,plateau_snapshot& snap,error& err,
                                    size_t position) noexcept {
  snap={};
  if(!state_)return fail(err,errc::invalid_graph,0,"persistent grammar is closed");
  return state_->barrier(p.out,&p,nullptr,snap,err,0,false,position);
}

bool plateau_session::repair_literal(const plateau_options& p,plateau_snapshot& snap,error& err) noexcept {
  snap={};
  if(!state_)return fail(err,errc::invalid_graph,0,"persistent grammar is closed");
  return state_->barrier(p.out,&p,nullptr,snap,err,0,true);
}

bool plateau_session::admit(const char* input,const char* dir,plateau_snapshot& snap,error& err) noexcept {
  return admit(input,dir,snap,err,0);
}

bool plateau_session::admit(const char* input,const char* dir,plateau_snapshot& snap,error& err,
                            uint64_t repair_end) noexcept {
  snap={};
  if(!state_||!input||!*input)return fail(err,errc::invalid_graph,0,"persistent grammar needs an open session and donor");
  return state_->barrier(dir,nullptr,input,snap,err,repair_end);
}

} // namespace matsen::larch3
