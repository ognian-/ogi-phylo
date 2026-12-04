#include <larch3/larch3_plateau.hpp>

#include "larch3_plateau_internal.hpp"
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

workspace_options owner_options(uint64_t bytes,ogi::stop_token stop) noexcept {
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
    .max_nodes=source_nodes,.max_edges=source_edges,.cancellation=stop,.relaxation=false};
  return options;
}

fitch_options producer_fitch() noexcept {
  return {.tile_sites=64,.max_active_sites=30000,.max_node_site_work=full_work,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,
    .max_journal_entries=10000000};
}

enum class producer_kind {pure,regional,paid};
struct menu_item {producer_kind kind;int depth;};
constexpr menu_item short_menu[]{{producer_kind::pure,0},{producer_kind::regional,0},
  {producer_kind::paid,0},{producer_kind::paid,1},{producer_kind::paid,2},{producer_kind::paid,3}};
constexpr menu_item long_menu[]{{producer_kind::pure,0},{producer_kind::paid,0},{producer_kind::regional,0},
  {producer_kind::paid,1},{producer_kind::paid,2},{producer_kind::paid,3}};
const char* producer_name(producer_kind kind) noexcept {
  switch(kind){
    case producer_kind::pure:return "pure";
    case producer_kind::regional:return "regional";
    case producer_kind::paid:return "paid";
  }
  return "invalid";
}

struct job_result {
  const char* stop{"unavailable"};
  uint64_t work{},publication_work{},trials{},selected{},attempted{},offers{};
  bool complete{};
};

bool save_checkpoint(workspace& space,object_handle handle,const char* path,memory_budget& writer,
    native_save_metrics& metrics,error& err) noexcept {
  const auto* graph=space.graph_view(handle,err);
  return graph&&save_native_bounded_atomic(*graph,path,__UINT64_MAX__,writer,err,metrics);
}

struct output_state {
  const char* dir{};
  uint8_t ledger_bytes[16*1024]{};
  ogi::io::owned_buffered_fd_sink ledger{};
  uint64_t best_total{no_score},best_ua{};
  bool have_best{};
  path_buffer best{};
  uint64_t serial{},last_chart_ns{},neutral_retained{};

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

  bool checkpoint(plateau_owner& owner,const plateau_tree& witness,error& err) noexcept {
    if(have_best&&witness.total>=best_total)return true;
    path_buffer file{};
    if(!numbered_path(file,dir,"checkpoint-",owner.generation(),".pb",err))return false;
    memory_budget writer{4*mib};native_save_metrics metrics{};
    if(!save_checkpoint(owner.space(),witness.handle,file,writer,metrics,err))return false;
    return remember(file,witness.total,witness.ua,err);
  }

  bool clean_ledger(error& err) noexcept {
    return !ledger.finish()||fail(err,errc::io,0,"could not close optimization ledger");
  }
};

bool offer_file(plateau_owner& owner,output_state& output,const char* path,uint64_t total,uint64_t ua,
    uint64_t end,bool& complete,error& err) noexcept {
  if(!output.remember(path,total,ua,err))return false;
  const auto current=owner.exact_total();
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
  json_writer record{output.ledger_sink()};
  record.object().field("event","enrichment-offer").field("TOTAL",total).field("actual_UA",ua)
    .field("admitted",receipt.accepted).field("unchanged",receipt.unchanged).field("pending",receipt.pending)
    .field("refusal",unsigned(refusal)).field("generation",owner.generation()).end();
  if(!record.finish_line(false))
    return fail(err,errc::io,0,"could not write enrichment admission report");
  const bool settled=owner.settle(end,err);
  if(receipt.accepted){
    output.last_chart_ns=clock_ns()-began;
    output.neutral_retained+=neutral;
  }
  return settled;
}

bool stage_pairs_or_pure(plateau_owner& owner,output_state& output,const graph& basis,const menu_item& item,
    uint64_t bytes,uint64_t work,uint64_t producer_end,uint64_t search_end,job_result& job,error& err) noexcept {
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
    pair_report report{};
    const pair_policy policy{.deep=item.depth>0,.rung=item.depth,.search_work=work,
      .publication_work=full_work,.deadline_ns=producer_end};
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
    job_result& job,error& err) noexcept {
  const auto* source=owner.space().graph_view(owner.source(),err);if(!source)return false;
  path_buffer prefix{};
  if(!numbered_path(prefix,output.dir,"regional-",output.serial,{},err))return false;
  ogi::deadline_stop cancellation;
  if(!start_deadline(cancellation,producer_end,err))return false;
  plateau_region_result result{};
  const plateau_region_options options{.prefix=prefix,.memory_bytes=bytes,.deadline_ns=producer_end,.seed=seed,
    .neutrals=neutral,.geometry_plan=deep};
  const bool success=plateau_search_regions(*source,basis,current.total,current.ua,options,result,err,cancellation.token());
  job={.stop=region_stop(result.status),.work=result.work,.trials=result.trials,.selected=result.selected,
    .attempted=result.attempted_targets,.offers=result.offer_count,.complete=result.registered_plan_complete};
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

bool write_job(byte_sink sink,const menu_item& item,uint64_t generation,uint64_t total,
    const job_result& job,uint64_t began,error& err) noexcept {
  json_writer record{sink};
  record.object().field("event","enrichment-job").field("kind",producer_name(item.kind))
    .field("depth",unsigned(item.depth)).field("generation",generation).field("input_TOTAL",total)
    .field("complete",job.complete).field("stop",job.stop).field("work",job.work)
    .field("publication_work",job.publication_work).field("trials",job.trials).field("selected",job.selected)
    .field("attempted_targets",job.attempted).field("offers",job.offers).field("wall_ns",clock_ns()-began).end();
  return record.finish_line()||fail(err,errc::io,0,"could not write optimization job receipt");
}

const char* enrich(plateau_owner& owner,output_state& output,uint64_t search_end,uint64_t bytes,uint64_t seed,
    bool deep,uint64_t& rounds,error& err) noexcept {
  const auto& menu=deep?long_menu:short_menu;
  uint64_t neutral_at=no_score;
  while(clock_ns()<search_end){
    plateau_tree opening{};
    if(!owner.exact_tree(opening,err))return "enrichment_chart_incomplete";
    if(!output.checkpoint(owner,opening,err))return "enrichment_checkpoint_failed";
    const auto generation=owner.generation();
    bool complete=true;
    for(const auto item:menu){
      const auto now=clock_ns();
      const auto repair_reserve=high(4*ns,output.last_chart_ns);
      if(now>=search_end||search_end-now<=repair_reserve)return "enrichment_time_limit";
      plateau_tree current{};if(!owner.exact_tree(current,err))return "enrichment_chart_incomplete";
      const auto* basis=owner.space().graph_view(current.handle,err);if(!basis)return "enrichment_chart_incomplete";
      auto work=normal_work;
      uint64_t allowance=deep?110*ns:40*ns;
      if(item.kind==producer_kind::regional)allowance=(deep?320:220)*ns;
      if(deep&&item.kind==producer_kind::paid&&item.depth==3){work=120000000;allowance=205*ns;}
      const auto producer_end=now+low(allowance,search_end-now-repair_reserve);
      if(producer_end<=now)return "enrichment_time_limit";
      const auto job_generation=owner.generation();
      ++output.serial;
      job_result job{};
      bool okay{};
      if(item.kind==producer_kind::regional){
        const unsigned neutral=current.total!=neutral_at;neutral_at=current.total;
        okay=stage_regions(owner,output,*basis,current,bytes,producer_end,search_end,seed+output.serial,deep,neutral,job,err);
      }else okay=stage_pairs_or_pure(owner,output,*basis,item,bytes,work,producer_end,search_end,job,err);
      if(!write_job(output.ledger_sink(),item,job_generation,current.total,job,now,err))return "ledger_failed";
      if(!okay||!owner.exact())return "enrichment_repair_incomplete";
      complete=complete&&job.complete;
      if(owner.exact_total()<opening.total){complete=false;break;}
    }
    ++rounds;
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
    return complete?"declared_enrichment_plateau":"enrichment_scope_incomplete";
  }
  return "enrichment_time_limit";
}

struct run_result {
  const char* stop{"source_unavailable"};
  plateau_spr_report spr{};
  plateau_tree terminal{};
  uint64_t handoff{no_score},generation{},rounds{},elapsed{};
  bool have_source{},exact{},qualified{};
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
    .field("terminal_chart_exact",result.exact).key("plateau").object()
    .field("status",result.qualified?"qualified":"unresolved").field("rounds",result.rounds).end()
    .key("settings").object().field("affinity",placement.pinned?"pinned":"unpinned")
    .key("cpus").array();
  if(placement.pinned)for(auto cpu:options.cpus)json.number(cpu);
  json.end().field("threads",placement.threads).field("memory_mib",options.memory_mib).field("seed",options.seed)
    .field("spr_seconds",options.spr_seconds).field("seconds",options.seconds).end();

  json.key("handoff");
  const auto& spr=result.spr;
  if(result.handoff!=no_score){
    json.object().field("latest_exact_total",result.handoff).field("reason",spr.reason)
      .field("issued",spr.issued).field("checked",spr.checked).field("native_capped",spr.native_capped)
      .field("worker_censored",spr.worker_censored).field("worker_failed",spr.worker_failed)
      .field("completed_drift",spr.completed_drift).field("offers_admitted",spr.offers_admitted)
      .field("offers_refused",spr.offers_refused).field("offers_deferred",spr.offers_deferred)
      .field("neutral_retained",spr.neutral_retained).field("waves",spr.waves).end();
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
    result.stop="opening_chart_incomplete";
    return;
  }
  plateau_tree founder{};
  if(!owner.exact_tree(founder,err)||!output.checkpoint(owner,founder,err))return;
  result.stop="plateau_spr_window_exhausted_during_startup";
  const auto spr_end=low(search_end,started+options.spr_seconds*ns);
  const auto now=clock_ns();
  if(now>=spr_end||spr_end-now<=6*ns)return;
  path_buffer spr_fallback{};
  if(!run_path(spr_fallback,output.dir,"spr-unadmitted.pb",err))return;
  const auto& cpus=options.cpus;
  const plateau_spr_options spr_policy{.deadline_ns=spr_end,.handoff_deadline_ns=search_end,.worker_bytes=worker_bytes,
    .seed=options.seed,.threads=placement.threads,
    .cpus={int(cpus[0]),int(cpus[1]),int(cpus[2]),int(cpus[3])},
    .pin_threads=placement.pinned,.deep=deep,.ledger=output.ledger_sink(),
    .unadmitted_witness_path=spr_fallback,.cancellation=cancel};
  result.stop="spr_chart_incomplete";
  const bool spr_okay=run_plateau_spr(space,owner,spr_policy,result.spr,err);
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
  if(!result.spr.checked){result.stop="plateau_spr_without_checked_endpoint";return;}
  output.neutral_retained=result.spr.neutral_retained;
  result.stop=enrich(owner,output,search_end,worker_bytes,options.seed,deep,result.rounds,err);
  if(result.spr.offers_deferred&&ogi::string_view{result.stop}=="declared_enrichment_plateau")
    result.stop="spr_offers_pending";
}
} // namespace

const char* plateau_options_error(const plateau_options& options) noexcept {
  if(!options.source||!options.source[0]||!options.out||!options.out[0])return "optimization requires source and output paths";
  if(!ogi::io::valid_utf8_string(options.out))return "optimization output path must be valid UTF-8";
  if(options.memory_mib<1024||options.memory_mib>__UINT64_MAX__/mib)return "invalid optimization memory allowance";
  if(options.spr_seconds<10||options.seconds>__UINT64_MAX__/ns||options.seconds<=15||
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
int optimize_plateau(const plateau_options& options,byte_sink progress,byte_sink diagnostics) noexcept {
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
  if(!start_deadline(cancellation,deadline,err)){diagnostic(err.message);return 2;}
  auto token=cancellation.token();
  int code{};run_result result{};
  {
    memory_budget memory{low(512*mib,owner_bytes/12)};
    workspace space{memory,owner_options(owner_bytes,token)};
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
        if(err.code==errc::none)err=settlement_error;
      }
      result.have_source=save_checkpoint(space,owner.source(),source_path,writer,saved,output_error);
      if(!result.have_source){
        result.stop="source_publication_failed";err=output_error;
      }
      if(result.have_source&&owner.exact()&&owner.finish(result.terminal,output_error)){
        result.exact=save_checkpoint(space,result.terminal.handle,winner_path,writer,saved,output_error);
        if(result.exact) (void)out.remember(winner_path,result.terminal.total,result.terminal.ua,output_error);
      }
      if(result.have_source&&output_error.code!=errc::none){
        result.stop="terminal_publication_incomplete";
        if(err.code==errc::none)err=output_error;
      }
    }
    result.generation=owner.generation();
    result.qualified=result.exact&&result.have_source&&search_error.code==errc::none&&err.code==errc::none&&
      ogi::string_view{result.stop}=="declared_enrichment_plateau"&&out.best_total==result.terminal.total;
  }
  const bool failed=err.code!=errc::none&&err.code!=errc::resource_limit;
  code=failed||!out.have_best?2:result.qualified?0:3;
  result.elapsed=clock_ns()-started;
  if(!out.clean_ledger(err)||!write_result(out,result,options,placement,source_path,winner_path,code,err)){
    diagnostic(err.message);return 2;
  }
  if(progress&&progress.write("optimize status=")&&progress.write(result.qualified?"qualified":code==3?"bounded":"failed")&&
     progress.write(" stop=")&&progress.write(result.stop)&&progress.write(out.have_best?" checked=1 total=":" checked=0 total=")&&
     ogi::io::decimal_u64(progress,out.have_best?out.best_total:0)&&progress.write(" actual_ua=")&&
     ogi::io::decimal_u64(progress,out.have_best?out.best_ua:0)&&progress.write("\n"))
    (void)progress.flush();
  if(code==2)diagnostic(err.code==errc::none?result.stop:err.message);
  return code;
}

int optimize_plateau(const plateau_options& options) noexcept {
  return optimize_plateau(options,ogi::io::descriptor_sink(ogi::io::standard_output),
    ogi::io::descriptor_sink(ogi::io::standard_error));
}

} // namespace matsen::larch3
