#include "larch3_plateau_spr.hpp"
#include "larch3_plateau_internal.hpp"
#include "larch3_plateau_owner.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/coro/deadline_stop.hpp>
#include <ogi/fallible_sort_u64.hpp>
#include <ogi/format.hpp>
#include <ogi/hash.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/platform/affinity.hpp>
#include <ogi/pthread/thread.hpp>

namespace matsen::larch3::plateau {
namespace {
constexpr uint64_t second=1000000000, mib=uint64_t{1}<<20, gib=uint64_t{1}<<30;
constexpr uint64_t first_radius=2, max_radius=128, lead_seed=2718;
constexpr uint64_t pair_limit=1000000000000, commit_limit=100000;
constexpr size_t no_slot=__SIZE_MAX__, artifact_count=136;
constexpr size_t max_lanes=3;

uint64_t smaller(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
uint64_t larger(uint64_t a,uint64_t b) noexcept {return a>b?a:b;}
uint64_t remaining(uint64_t deadline) noexcept {
  const auto now=clock_ns();return deadline>now?deadline-now:0;
}
uint64_t mix(uint64_t value) noexcept {return ogi::hash<uint64_t>{}(value);}

uint32_t worker_width(uint32_t requested,uint64_t memory) noexcept {
  // Preserve the width-four scoring allowance for the shared index. Admit
  // extra scorers only with room for their private scratch.
  const auto score=(memory-64*mib)/3;
  const auto slots=larger(4,1+(score-score/4)/(64*mib));
  return uint32_t(smaller(requested,smaller(spr_checkpoint_max_workers,slots)));
}

struct topology_profile {
  buffer<uint64_t> partitions{},clades{};
  uint64_t identity{},full_identity{},raw_work{};
};

// Contract zero-change inner edges for lane steering. The sorted partition
// keys are a scheduling fingerprint; whole-tree verification and merge check
// actual named observations and never use these keys as evidence.
bool topology(const graph& tree,uint64_t total,uint64_t ua,memory_budget& memory,
              topology_profile& out,error& err,bool donor=false,bool founders=false) noexcept {
  struct row {uint64_t parent{},into{},cover{},partition{},identity{},children{};};
  buffer<row> nodes{memory,true};buffer<uint64_t> partitions{memory};
  if(!tree.finalized||!tree.nodes.size()||tree.edges.size()!=tree.nodes.size()-1||
     tree.root>=tree.nodes.size()||tree.nodes[tree.root].outgoing_count!=1||tree.topological.size()!=tree.nodes.size())
    return fail(err,errc::invalid_graph,0,"plateau SPR steering needs a verified single TREE");
  if(!nodes.resize(size_t(tree.nodes.size()),err)||!partitions.reserve(size_t(tree.nodes.size()),err))return false;
  uint64_t literal{},literal_ua{};
  if(!plateau_tree_score(tree,literal,literal_ua,err))return false;
  if(literal!=total||literal_ua!=ua||ua>total)
    return fail(err,errc::invalid_graph,0,"plateau SPR literal TREE TOTAL/UA differs from its checked receipt");
  for(uint64_t index=0;index<tree.topological.size();++index){
    const auto id=tree.topological[index];auto& row=nodes[size_t(id)];
    const auto& node=tree.nodes[id];row.into=id;
    if(id==tree.root)continue;
    if(node.incoming_count!=1)return fail(err,errc::invalid_graph,id,"plateau SPR tree has an ambiguous parent");
    const auto& edge=tree.edges[tree.incoming[node.incoming_begin]];
    row.parent=nodes[size_t(edge.parent)].into;
    if(row.parent!=tree.root&&node.kind==node_kind::inner){
      int order{};
      if(!tree.genome_storage.compare(node.genome,tree.nodes[edge.parent].genome,order,err))return false;
      if(!order)row.into=row.parent;
    }
  }
  for(uint64_t index=tree.topological.size();index;--index){
    const auto id=tree.topological[index-1];auto& row=nodes[size_t(id)];
    if(id!=row.into)continue;
    const auto& node=tree.nodes[id];
    if(node.kind==node_kind::leaf){
      const auto name_key=[&](text_ref name) noexcept {
        uint64_t h=ogi::fnv1a_init();
        for(uint64_t i=0;i<name.size;++i)h=ogi::fnv1a_fold(h,tree.strings[name.offset+i]);
        return mix(h);
      };
      uint64_t key=0,count=node.sample_count;
      for(uint64_t i=0;i<count;++i)key+=name_key(tree.samples[node.samples_begin+i]);
      if(!count&&node.compat_sample_present){key=name_key(node.compat_sample);count=1;}
      if(!count)return fail(err,errc::invalid_graph,id,"plateau SPR steering requires named leaves");
      row.identity=row.cover=mix(key^mix(count));
    }else if(row.children>1){
      if(!partitions.push(mix(row.partition^mix(row.children)),err))return false;
      row.identity=mix(row.identity^mix(row.children));
    }
    // A unary carrier passes its child's shape key through unchanged.
    if(id!=tree.root){
      auto& parent=nodes[size_t(row.parent)];++parent.children;
      parent.cover^=row.cover;parent.partition+=mix(row.cover);parent.identity+=row.identity;
    }
  }
  (void)ogi::fallible_sort_u64(partitions.data(),partitions.size(),
    [](void*,uint64_t a,uint64_t b,int& order) noexcept {order=a<b?-1:a>b?1:0;return true;},nullptr);
  out.partitions=ogi::move(partitions);out.identity=nodes[size_t(tree.root)].identity;
  if(donor){
    // Keep neutral resolutions distinct for clade exchange. The contracted
    // partition distance still controls steering. Neither key proves equality.
    if(founders){
      out.clades=buffer<uint64_t>{memory};
      if(!out.clades.reserve(size_t(tree.nodes.size()),err))return false;
    }
    for(size_t i=0;i<nodes.size();++i){
      nodes[i].children=nodes[i].partition=0;
      if(tree.nodes[i].kind!=node_kind::leaf)nodes[i].cover=0;
    }
    for(uint64_t index=tree.topological.size();index;--index){
      const auto id=tree.topological[index-1];auto& row=nodes[size_t(id)];
      const auto& node=tree.nodes[id];
      row.identity=node.kind==node_kind::leaf?row.cover:mix(row.partition^mix(row.children));
      // Raw named clades include neutral resolutions hidden by the
      // contracted steering profile. Use these only for donor selection.
      if(founders&&row.children>1&&!out.clades.push(row.cover,err))return false;
      if(id!=tree.root){
        const auto parent=tree.edges[tree.incoming[node.incoming_begin]].parent;
        auto& next=nodes[size_t(parent)];++next.children;next.partition+=row.identity;
        if(founders)next.cover^=row.cover;
      }
    }
    out.full_identity=nodes[size_t(tree.root)].identity;
    out.raw_work=2*nodes.size();
    if(founders){
      (void)ogi::fallible_sort_u64(out.clades.data(),out.clades.size(),
        [](void*,uint64_t a,uint64_t b,int& order) noexcept {order=a<b?-1:a>b?1:0;return true;},nullptr);
      out.raw_work+=out.clades.size();
    }
  }
  return true;
}

uint64_t difference(const buffer<uint64_t>& a,const buffer<uint64_t>& b) noexcept {
  size_t i{},j{},shared{};
  while(i<a.size()&&j<b.size()){
    const auto x=a[i],y=b[j];
    if(x==y){++i;++j;++shared;}
    else if(x<y)++i;
    else ++j;
  }
  return a.size()+b.size()-2*shared;
}
uint64_t distance(const topology_profile& a,const topology_profile& b) noexcept {
  return difference(a.partitions,b.partitions);
}

struct artifact {
  char path[96]{};
  char filename[24]{};
  int directory{-1};
  topology_profile profile{};
  uint64_t total{},ua{},uses{},ordinal{},bytes{};
  bool published{},ready{},retained{},queued{};
  bool scout{},tied{},stalled{};
  void clear() noexcept {
    if(published)(void)ogi::io::remove_child(directory,filename);
    *this=artifact{};
  }
};
struct artifact_bank {
  char path[64]{"/tmp/larch3-plateau-spr-XXXXXX"};
  ogi::io::owned_temporary_directory directory;
  bool opened{};
  artifact entries[artifact_count]{};
  explicit artifact_bank() noexcept :opened{directory.create(path)==0} {}
  ~artifact_bank(){
    for(auto& tree:entries)tree.clear();
  }
  bool initialize(size_t slot) noexcept {
    auto& tree=entries[slot];tree.clear();
    char ordinal[20]{};
    const auto digits=ogi::try_format_decimal_u64(ordinal,sizeof(ordinal),slot);
    if(!digits)return false;
    const ogi::string_view filename_parts[]{{ordinal,*digits},".pb"};
    const auto filename=ogi::try_build_c_string(tree.filename,sizeof(tree.filename),filename_parts,2);
    if(!filename)return false;
    const ogi::string_view path_parts[]{path,"/",{tree.filename,*filename}};
    if(!ogi::try_build_c_string(tree.path,sizeof(tree.path),path_parts,3))return false;
    tree.directory=directory.descriptor();
    return tree.directory>=0;
  }
};

struct lane_state {
  size_t current{no_slot};
  uint64_t logical_id{},attempts{},radius{first_radius},overlap_identity{};
  size_t overlap_peer{no_slot},overlap{};
};

struct worker_job {
  const artifact* input{};
  artifact* output{};
  size_t slot{no_slot};
  uint64_t memory{},seed{},radius{},scan_ns{},started_ns{},deadline_ns{},input_generation{},done_ns{},bytes{};
  uint32_t width{1},requested_width{1};
  ogi::platform::cpu_mask cpu_mask{};
  ogi::stop_source stop{};
  ogi::thread thread{};
  bool done{},checked{},invalid_receipt{},donor{};
  bool lead{},founders{};
  uint64_t patience{},pulse_limit{1000};
  // Width halves on resource failure, at most 64 -> 32 -> 16 -> 8 -> 4.
  // Keep failed work separate from the trajectory actually published.
  static_assert(spr_checkpoint_max_workers<=64);
  struct retry {
    uint64_t width, wall, pairs, moves, passes, pulses;
  } retries[4]{};
  unsigned retry_count{};
  error problem{};
  radius_spr_optimizer_report report{};
  memory_budget profile_memory{16*mib};
  topology_profile profile{};

  void search_attempt(uint64_t scan_budget) noexcept {
    const auto available=memory-64*mib;
    memory_budget main{smaller(2*gib,available/12)};
    workspace_options options{};
    options.workers=width;options.aggregate_bytes=available;
    options.controller_bytes=smaller(256*mib,available/10);
    options.working_bytes=smaller(256*mib,available/(4*(smaller(width,4)+1)));
    if(width>4){
      options.spr_optimizer_first_score_bytes=smaller(4*gib,available/12);
      options.score_bytes=smaller(4*gib,(available/3-options.spr_optimizer_first_score_bytes)/(width-1));
    }else{
      options.score_bytes=smaller(4*gib,available/(3*width));
    }
    options.output_bytes=smaller(2*gib,available/7);
    options.max_search_nodes=200000;options.max_search_leaves=100000;
    options.max_active_sites=30000;options.max_node_site_work=20000000000;
    options.genome_access=fitch_genome_access::stream_events;
    options.emission=fitch_emission::transition_journal;
    options.max_journal_entries=10000000;
    options.radius_scoring=working_fitch_scoring::affected_ancestors;
    options.spr_numeric_source_work=pair_limit;
    options.cancellation=stop.get_token();
    workspace private_workspace{main,options};
    object_handle input_handle{},output_handle{};
    if(!private_workspace.load("input",input->path,input_handle,problem))return;
    spr_checkpoint_options plan{.radius=radius,.pair_cap=pair_limit,.packet_pairs=256,
      .max_completed_packets=1,.max_scan_ns=scan_budget,.max_commits=commit_limit,
      .numeric_source_removal=true,.numeric_source_work=pair_limit,.productive=true,
      .optimizer={.radius=radius,.max_passes=1000,.max_commits=commit_limit,.source_batch=32768,
        .max_source_visits=10000000,.max_pairs=pair_limit,.max_publication_work=pair_limit,
        .max_scan_ns=scan_budget,.changed_neighborhood=true,.event_baseline=true,
        .new_graft_tail=true,.include_ancestors=true,.normalize_zero_edges=true,
        .neutral_pulses=pulse_limit,.neutral_steps=2000,.neutral_pairs=10000000000,.neutral_seed=seed,
        .max_radius=max_radius,.wide_regions=true,.neutral_cohort_reuse=true,
        .edit_mode=radius_spr_edit_mode::grammar,.neutral_stagnation=patience}};
    resident_spr_checkpoint_report receipt{};
    const bool success=private_workspace.spr_checkpoint("optimized",input_handle,plan,output_handle,receipt,problem);
    report=receipt.optimizer;
    if(!success)return;
    if(!receipt.published||!receipt.verified||!report.score_known||receipt.score>input->total||
       report.initial_score!=input->total||report.initial_ua_score!=input->ua||
       receipt.score!=report.score||receipt.ua_score!=report.ua_score||
       receipt.verification.score!=receipt.score||receipt.verification.ua_score!=receipt.ua_score){
      invalid_receipt=true;
      fail(problem,errc::invalid_graph,0,"plateau SPR lost its assigned and verified whole-tree receipt");
      return;
    }
    const auto* value=private_workspace.graph_view(output_handle,problem);
    if(!value||!topology(*value,receipt.score,receipt.ua_score,profile_memory,profile,problem,donor,founders)){
      invalid_receipt=problem.code==errc::invalid_graph;
      return;
    }
    memory_budget writer{mib};native_save_metrics saved{};
    checked=save_native_bounded_atomic(*value,output->path,options.output_bytes,writer,problem,saved);
    output->published=checked;
    bytes=saved.bytes_written;
  }

  void search() noexcept {
    auto scan_budget=scan_ns;
    auto start=started_ns;
    for(;;){
      search_attempt(scan_budget);
      if(width<=4||checked||invalid_receipt||problem.code!=errc::resource_limit||
         stop.get_token().stop_requested())return;
      scan_budget=remaining(started_ns+scan_ns);
      if(scan_budget<second)return;
      // The founder and seed stay fixed. Retry a resource-limited worker
      // with fewer scorers inside the original scan window.
      const auto now=clock_ns();
      retries[retry_count++]={width,now-start,report.pairs_considered,
          report.strict_improvements,report.full_passes,report.neutral_pulses_completed};
      start=now;
      width=uint32_t(larger(4,width/2));
      problem={};report={};
    }
  }
};

class spr_controller {
  workspace& workspace_;
  plateau_owner& owner_;
  const plateau_spr_options& options_;
  plateau_spr_report& report_;
  memory_budget cache_;
  artifact_bank artifacts_{};
  lane_state lanes_[max_lanes]{};
  uint32_t shared_threads_{};
  size_t lane_count_{};
  size_t anchor_{no_slot},best_worker_{no_slot};
  uint64_t anchor_generation_{__UINT64_MAX__},last_chart_ns_{},max_admission_ns_{};
  uint64_t literal_upper_{__UINT64_MAX__},offers_staged_{},next_ordinal_{},next_lane_{1};
  bool owner_capped_{};

  bool active(size_t slot) const noexcept {
    if(slot==anchor_||slot==best_worker_||artifacts_.entries[slot].queued)return true;
    for(const auto& lane:lanes_)if(lane.current==slot)return true;
    return false;
  }
  size_t eviction_slot() const noexcept {
    size_t worst=no_slot;
    for(size_t i=0;i<artifact_count;++i){
      const auto& candidate=artifacts_.entries[i];
      if(active(i)||!candidate.ready)continue;
      if(!candidate.retained&&!candidate.scout)return i;
      if(worst==no_slot||candidate.total>artifacts_.entries[worst].total||
         (candidate.total==artifacts_.entries[worst].total&&candidate.ordinal<artifacts_.entries[worst].ordinal))worst=i;
    }
    return worst;
  }
  bool configure_slot(size_t& slot,error& err) noexcept {
    slot=no_slot;
    for(size_t i=0;i<artifact_count;++i)if(!*artifacts_.entries[i].path){slot=i;break;}
    if(slot==no_slot)slot=eviction_slot();
    if(slot==no_slot)return fail(err,errc::resource_limit,0,"plateau SPR tree artifact allowance exhausted");
    if(!artifacts_.initialize(slot))return fail(err,errc::overflow,slot,"plateau SPR artifact path overflow");
    artifacts_.entries[slot].ordinal=next_ordinal_++;
    return true;
  }
  bool release_profile(error& err) noexcept {
    if(err.code!=errc::resource_limit)return false;
    const auto slot=eviction_slot();
    if(slot==no_slot)return false;
    artifacts_.entries[slot].clear();err={};return true;
  }
  bool save_anchor(error& err) noexcept {
    if(anchor_!=no_slot&&anchor_generation_==owner_.generation())return true;
    plateau_tree anchor{};
    if(!owner_.exact_tree(anchor,err))return false;
    const auto* graph=workspace_.graph_view(anchor.handle,err);
    if(!graph)return false;
    size_t slot{};
    if(!configure_slot(slot,err))return false;
    auto& tree=artifacts_.entries[slot];tree.total=anchor.total;tree.ua=anchor.ua;
    while(!topology(*graph,tree.total,tree.ua,cache_,tree.profile,err,options_.donor_paths!=nullptr,
                    options_.founders)){
      if(!release_profile(err)){tree.clear();return false;}
    }
    report_.donor_work+=tree.profile.raw_work;
    native_save_metrics saved{};
    if(!save_native_bounded_atomic(*graph,tree.path,smaller(2*gib,options_.worker_bytes/7),cache_,err,saved)){
      tree.clear();return false;
    }
    tree.bytes=saved.bytes_written;
    tree.published=tree.ready=true;tree.retained=anchor_==no_slot;
    if(tree.retained)literal_upper_=tree.total;
    anchor_=slot;anchor_generation_=owner_.generation();
    return true;
  }
  bool settle(uint64_t deadline,error& err) noexcept {
    if(owner_.exact())return true;
    const auto began=clock_ns();
    if(!remaining(deadline)||options_.cancellation.stop_requested())return false;
    if(owner_.settle(deadline,err)){last_chart_ns_=clock_ns()-began;return true;}
    if(err.code==errc::resource_limit||err.code==errc::none){err={};owner_capped_=true;}
    return false;
  }
  bool offer(size_t slot,uint64_t deadline,error& err) noexcept {
    auto& candidate=artifacts_.entries[slot];
    candidate.queued=false;
    if(candidate.retained)return true;
    const bool neutral=candidate.total>=literal_upper_;
    if(neutral){
      const uint64_t exact=owner_.exact()?owner_.exact_total():literal_upper_;
      const bool alias=candidate.total>=exact&&[&]() noexcept {
        for(const auto& tree:artifacts_.entries)
          if(tree.retained&&tree.profile.identity==candidate.profile.identity&&tree.total<=candidate.total)return true;
        return false;
      }();
      if(alias||offers_staged_>=128||candidate.total-literal_upper_>4||report_.neutral_retained>=16){
        ++report_.offers_refused;return true;
      }
    }
    if(!owner_.exact()||options_.cancellation.stop_requested()||
       remaining(deadline)<larger(options_.deep?5*second:second,max_admission_ns_+max_admission_ns_/2)){
      candidate.queued=true;return true;
    }
    plateau_admission result{};const char* path=candidate.path;
    const auto began=clock_ns();
    const bool okay=owner_.offer(&path,1,result,err);
    max_admission_ns_=larger(max_admission_ns_,clock_ns()-began);
    if(result.pending&&!result.accepted){candidate.queued=true;err={};return true;}
    ++offers_staged_;
    if(!okay){
      if(!owner_.healthy()||(err.code!=errc::resource_limit&&err.code!=errc::unsupported))return false;
      if(options_.cancellation.stop_requested()){candidate.queued=true;err={};return true;}
      err={};++report_.offers_refused;
    }else if(result.accepted){
      if(!result.verified||result.best_total!=candidate.total||result.best_ua!=candidate.ua)
        return fail(err,errc::invalid_graph,slot,"plateau SPR verified offer changed its checked score");
      ++report_.offers_admitted;report_.neutral_retained+=neutral;
      candidate.retained=true;literal_upper_=smaller(literal_upper_,candidate.total);
    }
    if(options_.ledger){
      ogi::io::json_writer json{options_.ledger};
      json.object().field("event","spr-offer").field("generation",owner_.generation())
        .field("TOTAL",candidate.total).field("actual_UA",candidate.ua)
        .field("accepted",unsigned(result.accepted)).field("unchanged",unsigned(result.unchanged))
        .field("pending",unsigned(result.pending)).end();
      if(!json.finish_line(false))return fail(err,errc::io,0,"write plateau SPR offer ledger failed");
    }
    return true;
  }
  bool advance(uint64_t deadline,error& err) noexcept {
    if(!settle(deadline,err))return false;
    for(;;){
      size_t next=no_slot;
      for(size_t i=0;i<artifact_count;++i){
        const auto& candidate=artifacts_.entries[i];
        if(!candidate.queued)continue;
        if(next==no_slot||candidate.total<artifacts_.entries[next].total||
           (candidate.total==artifacts_.entries[next].total&&candidate.ordinal<artifacts_.entries[next].ordinal))next=i;
      }
      if(next==no_slot)return true;
      if(!offer(next,deadline,err))return false;
      if(artifacts_.entries[next].queued)return true;
      if(!settle(deadline,err))return false;
    }
  }
  uint64_t margin(size_t lanes) const noexcept {
    return larger(6*second,3*lanes*second+last_chart_ns_+last_chart_ns_/2);
  }
  uint64_t lease_available(uint64_t reserve) const noexcept {
    const auto time=remaining(options_.deadline_ns);return time>reserve?time-reserve:0;
  }
  bool issue(worker_job& job,size_t lane,uint64_t radius,uint64_t seed,uint64_t lease,uint64_t memory,
             uint32_t width,bool lead,error& err) noexcept {
    const auto tail=smaller(8*second,larger(2*second,lease/4));
    if(lease<4*second||lease-tail<second)return true;
    if(!configure_slot(job.slot,err))return false;
    job.input=&artifacts_.entries[lanes_[lane].current];job.output=&artifacts_.entries[job.slot];
    job.donor=options_.donor_paths!=nullptr;
    job.founders=options_.founders;
    job.lead=lead;
    // Let a successful chain of neutral escapes continue, but return the
    // remaining lease to the owner after a run of unproductive descents.
    if(options_.leader_path)job.patience=lead?(options_.founders?24:12):3;
    if(options_.leader_pulses)job.pulse_limit=lead?options_.leader_pulses:1;
    job.memory=memory;job.seed=seed;job.radius=radius;job.scan_ns=lease-tail;
    job.started_ns=clock_ns();job.deadline_ns=job.started_ns+lease;
    job.width=job.requested_width=width;job.input_generation=owner_.generation();
    ogi::thread_attr attr{};
    if(!attr.set_stack_size<ogi::capi::expected_policy>(4*mib))
      return fail(err,errc::resource_limit,lane,"plateau SPR cannot reserve the worker stack");
    if(options_.pin_threads){
      if(lead){
        for(int cpu:options_.cpus)
          if(!job.cpu_mask.set(unsigned(cpu)))
            return fail(err,errc::unsupported,lane,"plateau SPR cannot construct the worker CPU lease");
      }else if(!job.cpu_mask.set(unsigned(options_.cpus[lane+1])))
        return fail(err,errc::unsupported,lane,"plateau SPR cannot construct the worker CPU lease");
    }
    // Pin the running worker before it starts its private source workers.
    const auto worker=[task=&job,pin_threads=options_.pin_threads]() noexcept {
      if(pin_threads&&ogi::platform::set_current_affinity(task->cpu_mask))
        fail(task->problem,errc::unsupported,task->slot,"plateau SPR cannot assign the worker CPU lease");
      else task->search();
      task->done_ns=clock_ns();ogi::atomic_store(&task->done,true,ogi::memory_order::release);
    };
    auto started=ogi::thread::create<ogi::capi::expected_policy>(attr,worker);
    if(!started)return fail(err,errc::resource_limit,lane,"plateau SPR cannot start a bounded worker");
    job.thread=ogi::move(*started);
    ++report_.issued;++lanes_[lane].attempts;
    return true;
  }
  void choose_lanes(uint64_t shared_radius) noexcept {
    const auto& anchor=artifacts_.entries[anchor_];
    uint64_t used[max_lanes]{};
    for(size_t i=0;i<lane_count_;++i){
      auto& lane=lanes_[i];
      if(lane.current!=no_slot){
        const auto value=artifacts_.entries[lane.current].total;
        if(value>anchor.total&&(i==0||value-anchor.total>6))lane.current=anchor_;
      }else{
        lane=lane_state{.current=anchor_,.logical_id=next_lane_++,.radius=shared_radius};
        size_t best=no_slot;uint64_t best_distance{};
        if(i)for(size_t slot=0;slot<artifact_count;++slot){
          const auto& candidate=artifacts_.entries[slot];
          if(!candidate.retained||(candidate.total>anchor.total&&candidate.total-anchor.total>6))continue;
          bool duplicate=false;
          for(size_t j=0;j<i;++j)duplicate|=used[j]==candidate.profile.identity;
          if(duplicate)continue;
          const auto gap=distance(candidate.profile,anchor.profile);
          if(gap<2)continue;
          const auto& old=artifacts_.entries[best==no_slot?slot:best];
          if(best==no_slot||candidate.uses<old.uses||(candidate.uses==old.uses&&
             (candidate.total<old.total||(candidate.total==old.total&&
              (gap>best_distance||(gap==best_distance&&candidate.profile.identity<old.profile.identity)))))){
            best=slot;best_distance=gap;
          }
        }
        if(best!=no_slot){lane.current=best;++artifacts_.entries[best].uses;}
      }
      used[i]=artifacts_.entries[lane.current].profile.identity;
    }
  }
  void retire_if_redundant(size_t i,bool improved) noexcept {
    auto& lane=lanes_[i];
    if(!i||improved){lane.overlap=0;return;}
    const auto& own=artifacts_.entries[lane.current];
    for(size_t j=0;j<lane_count_;++j){
      const auto peer=lanes_[j].current;
      if(i==j||peer==no_slot)continue;
      const auto& other=artifacts_.entries[peer];
      if(other.total<=own.total&&other.profile.identity==own.profile.identity){
        if(lane.overlap_peer!=j||lane.overlap_identity!=own.profile.identity)lane.overlap=0;
        lane.overlap_peer=j;lane.overlap_identity=own.profile.identity;
        if(++lane.overlap>=2){lane.current=no_slot;lane.overlap=0;}
        return;
      }
    }
    lane.overlap=0;
  }
  bool collect(worker_job (&jobs)[max_lanes],uint64_t anchor_total,bool& flat,bool& drift,error& err) noexcept {
    size_t live{};for(const auto& job:jobs)live+=job.thread.joinable();
    flat=live==lane_count_;drift=false;
    bool result=true;
    while(live){
      // The order of checked offers changes the next grammar. For
      // bounded waves, poll every lease and then admit in lane order.
      if(options_.scout_waves && live>1){
        bool ready=true;
        for(auto& job:jobs)if(job.thread.joinable()&&!ogi::atomic_load(&job.done,ogi::memory_order::acquire)){
          if(!remaining(job.deadline_ns)||options_.cancellation.stop_requested())job.stop.request_stop();
          ready=false;
        }
        if(!ready){(void)ogi::sleep_for({0,20000000});continue;}
      }
      bool joined=false;
      for(size_t i=0;i<lane_count_;++i){
        auto& job=jobs[i];if(!job.thread.joinable())continue;
        if(!ogi::atomic_load(&job.done,ogi::memory_order::acquire)){
          if(!result||!remaining(job.deadline_ns)||options_.cancellation.stop_requested())job.stop.request_stop();
          continue;
        }
        (void)job.thread.join();--live;joined=true;
        const auto& native=job.report;
        const bool censored=job.done_ns>job.deadline_ns||job.stop.get_token().stop_requested()||native.cancelled;
        const bool checked=job.checked&&!censored;
        const bool converged=native.completed&&native.converged&&native.full_passes;
        const bool flat_pass=converged&&native.score==job.input->total;
        const bool capped=native.stop==radius_spr_optimizer_stop::time_limit||
          native.stop==radius_spr_optimizer_stop::resource_limit||native.stop==radius_spr_optimizer_stop::pass_limit||
          native.stop==radius_spr_optimizer_stop::commit_limit||native.stop==radius_spr_optimizer_stop::source_limit||
          native.stop==radius_spr_optimizer_stop::pair_limit||native.stop==radius_spr_optimizer_stop::neutral_pair_limit||
          native.stop==radius_spr_optimizer_stop::neutral_pulse_limit;
        report_.native_capped+=capped;report_.worker_censored+=censored;
        report_.worker_failed+=!checked&&!censored;report_.checked+=checked;
        report_.completed_flat_passes+=checked&&flat_pass;
        report_.completed_drift+=checked&&native.neutral_pulses_completed;
        flat&=checked&&flat_pass&&native.score==anchor_total&&native.effective_radius>=max_radius;
        drift|=checked&&native.neutral_pulses_completed;
        const bool stalled=job.patience&&native.stop==radius_spr_optimizer_stop::neutral_pulse_limit&&
                           native.neutral_pulses_completed<job.pulse_limit;
        if(checked&&stalled)++(job.lead?report_.leader_stalls:report_.scout_stalls);
        if(options_.ledger){
          ogi::io::json_writer json{options_.ledger};
          json.object().field("event","spr-worker").field("lane",lanes_[i].logical_id)
            .field("slot",i).field("input_generation",job.input_generation)
            .field("seed",job.seed).field("width",job.width).field("requested_width",job.requested_width)
            .field("radius",job.radius)
            .field("effective_radius",native.effective_radius).field("input_total",job.input->total)
            .field("TOTAL",native.score).field("actual_UA",native.ua_score)
            .field("checked",unsigned(checked)).field("capped",unsigned(capped))
            .field("censored",unsigned(censored)).field("native_stop",unsigned(native.stop))
            .field("full_passes",native.full_passes).field("drift_started",native.neutral_pulses_started)
            .field("drift_completed",native.neutral_pulses_completed);
          if(options_.leader_path)json.field("leader",job.lead).field("scan_ns",job.scan_ns)
            .field("pulse_limit",job.pulse_limit)
            .field("neutral_stagnation",job.patience).field("stalled",stalled)
            .field("neutral_escapes",native.neutral_escapes).field("neutral_commits",native.neutral_commits)
            .field("pairs_considered",native.pairs_considered).field("strict_gains",native.strict_improvements);
          auto last=job.done_ns-job.started_ns;
          json.field("lease_ns",job.deadline_ns-job.started_ns).field("width_retries",job.retry_count);
          if(job.retry_count){
            json.key("retry_attempts").array();
            for(unsigned k=0;k<job.retry_count;++k){
              const auto& r=job.retries[k];
              last-=r.wall;
              json.object().field("width",r.width).field("wall_ns",r.wall)
                  .field("pairs_considered",r.pairs).field("strict_gains",r.moves)
                  .field("full_passes",r.passes).field("drift_completed",r.pulses).end();
            }
            json.end();
          }
          json.field("final_attempt_ns",last).field("problem",unsigned(job.problem.code))
              .field("wall_ns",job.done_ns-job.started_ns).end();
          if(!json.finish_line(false)&&result)
            result=fail(err,errc::io,i,"write plateau SPR worker ledger failed");
        }
        if(result&&job.invalid_receipt){err=job.problem;result=false;}
        if(!checked||!result){job.output->clear();lanes_[i].overlap=0;continue;}
        auto& output=*job.output;
        output.total=native.score;output.ua=native.ua_score;output.bytes=job.bytes;
        output.profile.identity=job.profile.identity;
        output.profile.full_identity=job.profile.full_identity;
        report_.donor_work+=job.profile.raw_work;
        output.profile.partitions=buffer<uint64_t>{cache_};
        output.profile.clades=buffer<uint64_t>{cache_};
        // The representative cache may retire a passive seed when active
        // lanes or the latest exact witness need the space.
        while(!output.profile.partitions.resize(job.profile.partitions.size(),err)||
              !output.profile.clades.resize(job.profile.clades.size(),err)){
          if(!release_profile(err)){output.clear();result=false;break;}
        }
        if(!result)continue;
        if(job.profile.partitions.size())
          ogi::span<uint64_t>{output.profile.partitions.data(),output.profile.partitions.size()}.copy_from(
            ogi::span<const uint64_t>{job.profile.partitions.data(),job.profile.partitions.size()});
        if(job.profile.clades.size())
          ogi::span<uint64_t>{output.profile.clades.data(),output.profile.clades.size()}.copy_from(
            ogi::span<const uint64_t>{job.profile.clades.data(),job.profile.clades.size()});
        const bool improved=native.score<job.input->total;
        output.scout=options_.founders&&!job.lead;
        output.tied=output.scout&&!improved;
        output.stalled=output.scout&&stalled;
        output.ready=true;
        lanes_[i].current=job.slot;lanes_[i].radius=smaller(max_radius,larger(lanes_[i].radius,native.effective_radius));
        if(best_worker_==no_slot||output.total<artifacts_.entries[best_worker_].total)best_worker_=job.slot;
        if(!offer(job.slot,options_.deadline_ns,err))result=false;
        retire_if_redundant(i,improved);
      }
      if(live&&result&&!owner_.exact()&&!owner_capped_){
        if(!settle(options_.deadline_ns,err)&&err.code!=errc::none)result=false;
      }
      if(live&&!joined)(void)ogi::sleep_for({0,20000000});
    }
    return result;
  }
 public:
  spr_controller(workspace& ws,plateau_owner& owner,const plateau_spr_options& options,plateau_spr_report& report) noexcept
    :workspace_{ws},owner_{owner},options_{options},report_{report},cache_{smaller(96*mib,options.worker_bytes/16)},
     shared_threads_{options.threads>1?options.threads-1:1},
     lane_count_{size_t(smaller(max_lanes,smaller(shared_threads_,larger(1,options.worker_bytes/(768*mib)))))}{}

  bool run(error& err) noexcept {
    if(!artifacts_.opened)return fail(err,errc::io,0,"create private plateau SPR artifact directory failed");
    ogi::platform::current_affinity_lease affinity{};
    if(options_.pin_threads&&affinity.acquire_cpu(unsigned(options_.cpus[0])))
      return fail(err,errc::unsupported,uint64_t(options_.cpus[0]),"plateau SPR cannot pin owner CPU");
    if(!owner_.exact()||!save_anchor(err)){
      report_.reason="spr_exact_founder_unavailable";return err.code==errc::none;
    }
    const auto worker_memory=options_.worker_bytes-cache_.limit();
    lanes_[0].current=anchor_;
    const auto available=lease_available(margin(1));
    const auto fraction=options_.deep||(options_.leader_path&&available>=90*second)?84u:60u;
    // With a bounded drift schedule, return unused time to the owner as
    // soon as the last follow-up descent is checked, even on a fast host.
    const auto lead=options_.leader_seconds ? smaller(available,options_.leader_seconds*second) :
        (options_.leader_pulses||(options_.founders&&options_.deep))?available/100*fraction:
        smaller((options_.deep?728u:428u)*second,available/100*fraction);
    if(lead>=4*second){
      worker_job jobs[max_lanes];
      if(!issue(jobs[0],0,first_radius,lead_seed,lead,worker_memory,
          worker_width(options_.threads,worker_memory),true,err))return false;
      bool flat{},drift{};
      if(!collect(jobs,artifacts_.entries[anchor_].total,flat,drift,err))return false;
      const auto& job=jobs[0];
      if(options_.leader_path&&job.output&&job.output->ready){
        // The worker slot is evictable once another wave wins. Preserve
        // this checked literal even if subsequent grammar admissions tie.
        if(!save_endpoint(*job.output,options_.leader_path,err))return false;
        report_.leader_saved=true;
        report_.leader_total=job.output->total;
        report_.leader_ua=job.output->ua;
        report_.leader_passes=job.report.full_passes;
        report_.leader_drift=job.report.neutral_pulses_completed;
        report_.leader_escapes=job.report.neutral_escapes;
      }
    }
    const auto shared_radius=options_.deep?lanes_[0].radius:first_radius;
    uint64_t confirmed_generation=__UINT64_MAX__;
    while(!options_.cancellation.stop_requested()&&advance(options_.deadline_ns,err)){
      if((options_.leader_pulses||options_.scout_waves)&&report_.waves>=options_.scout_waves){
        report_.reason="spr_wave_limit";break;
      }
      const auto reserve=margin(lane_count_);
      const auto lease=options_.scout_waves ? lease_available(reserve)/(options_.scout_waves-report_.waves) :
          smaller((options_.deep?150u:60u)*second,lease_available(reserve));
      if(lease<4*second)break;
      if(!save_anchor(err)){report_.reason="spr_exact_witness_unavailable";return false;}
      const auto generation=owner_.generation();const auto anchor_total=artifacts_.entries[anchor_].total;
      choose_lanes(shared_radius);
      ++report_.waves;
      worker_job jobs[max_lanes];bool scheduled=true;
      const auto lane_memory=worker_memory/lane_count_;
      for(size_t i=0;i<lane_count_;++i){
        const auto window=smaller(lease,lease_available(reserve));
        const auto seed=worker_seed(options_.seed,lanes_[i].logical_id,lanes_[i].attempts);
        const auto slots=uint32_t(shared_threads_/lane_count_+(i<shared_threads_%lane_count_));
        if(!issue(jobs[i],i,lanes_[i].radius,seed,window,lane_memory,worker_width(slots,lane_memory),false,err)){
          scheduled=false;break;
        }
      }
      const auto issue_error=err;
      const auto previous_stalls=report_.scout_stalls;
      bool flat{},drift{};
      if(!collect(jobs,anchor_total,flat,drift,err))return false;
      if(!scheduled){err=issue_error;return false;}
      if(options_.leader_path&&report_.scout_stalls-previous_stalls==lane_count_){
        if(!advance(options_.deadline_ns,err))break;
        if(owner_.exact_total()<anchor_total)report_.flat_waves=0;
        else if(++report_.flat_waves>=2){report_.reason="spr_stagnation";break;}
      }else report_.flat_waves=0;
      if(flat&&drift&&advance(options_.deadline_ns,err)&&owner_.generation()==generation){
        confirmed_generation=generation;break;
      }
    }
    if(err.code!=errc::none)return false;
    const auto fence=larger(options_.deadline_ns,options_.handoff_deadline_ns);
    if(!advance(fence,err)){
      if(err.code!=errc::none)return false;
      report_.reason="spr_chart_incomplete";
    }
    for(const auto& tree:artifacts_.entries)report_.offers_deferred+=tree.queued;
    if(confirmed_generation==owner_.generation()&&owner_.exact()&&!report_.offers_deferred)
      report_.reason="confirmed_spr_plateau";
    if(!report_.checked&&ogi::string_view{report_.reason}=="spr_phase_budget")report_.reason="spr_without_checked_endpoint";
    if(options_.cancellation.stop_requested())report_.reason="spr_cancelled";
    report_.generations=owner_.generation();report_.exact=owner_.exact();
    if(report_.exact){
      report_.latest_exact_total=owner_.exact_total();
      plateau_tree exact{};
      if(remaining(fence)&&!options_.cancellation.stop_requested()&&owner_.exact_tree(exact,err))report_.latest_exact_ua=exact.ua;
      else if(err.code!=errc::none)return false;
    }
    return true;
  }

  static bool save_endpoint(const artifact& best,const char* path,error& err) noexcept {
    char temporary[4096];
    const ogi::string_view path_parts[]{path,".XXXXXX"};
    if(!ogi::try_build_c_string(temporary,sizeof(temporary),path_parts,2))
      return fail(err,errc::overflow,0,"plateau SPR fallback output path overflow");
    uint8_t scratch[64*1024];
    ogi::io::prepared_output output{};
    if(output.copy_temporary_from_path(path,temporary,best.path,best.bytes,{scratch,sizeof(scratch)},0600)||
       output.publish_no_replace())
      return fail(err,errc::io,0,"could not publish checked SPR endpoint");
    return true;
  }
  bool preserve_best(error& err) noexcept {
    if(best_worker_==no_slot)return true;
    const auto& best=artifacts_.entries[best_worker_];
    report_.best_worker_total=best.total;report_.best_worker_ua=best.ua;
    report_.unadmitted_witness=!owner_.exact()||best.total<owner_.exact_total();
    const auto* path=options_.unadmitted_witness_path;
    if(!report_.unadmitted_witness||!path)return true;
    if(!save_endpoint(best,path,err))return false;
    report_.unadmitted_published=true;
    return true;
  }

  bool preserve_donors(error& err) noexcept {
    if(!options_.donor_paths||anchor_==no_slot)return true;
    // A large exchange can exhaust the owner's chart. Distances can
    // still be measured against the independently checked best worker.
    const bool fallback=!owner_.exact();
    if(fallback&&(!options_.leader_path||best_worker_==no_slot))return true;
    // Export only checked endpoints. Distances are measured to the closest
    // representative already selected, starting with the last exact anchor.
    constexpr uint64_t max_distance_work=40'000'000,max_bytes=128*mib;
    uint64_t work{},nearest[artifact_count]{};
    bool skip[artifact_count]{};
    const auto exact=fallback?artifacts_.entries[best_worker_].total:owner_.exact_total();
    const topology_profile* reference=&artifacts_.entries[fallback?best_worker_:anchor_].profile;
    // The final settlement may have advanced the owner after the last
    // worker wave. Avoid spending a slot on the new incumbent itself.
    memory_budget memory{32*mib};
    topology_profile handoff{};
    if(!fallback&&owner_.generation()!=anchor_generation_){
      plateau_tree current{};
      if(!remaining(options_.handoff_deadline_ns)||options_.cancellation.stop_requested()||
         !owner_.checked_tree(current)||current.total!=exact){
        report_.donor_open=true;return true;
      }
      const auto* graph=workspace_.graph_view(current.handle,err);
      if(!graph||!topology(*graph,current.total,current.ua,memory,handoff,err,true,options_.founders))return false;
      report_.donor_work+=handoff.raw_work;
      reference=&handoff;
    }
    for(size_t n=0;n<spr_donor_capacity;++n){
      size_t pick=no_slot;
      for(size_t i=0;i<artifact_count;++i){
        const auto& candidate=artifacts_.entries[i];
        if(skip[i]||!candidate.ready||!candidate.published||
           (candidate.total>exact&&candidate.total-exact>(candidate.scout?16u:4u)))continue;
        if(candidate.profile.full_identity==reference->full_identity){skip[i]=true;continue;}
        const auto charge=1+reference->partitions.size()+candidate.profile.partitions.size()+
            reference->clades.size()+candidate.profile.clades.size();
        if(charge>max_distance_work-work||options_.cancellation.stop_requested()||
           !remaining(options_.handoff_deadline_ns)){
          report_.donor_open=true;return true;
        }
        work+=charge;report_.donor_work+=charge;
        const auto d=distance(*reference,candidate.profile)+difference(reference->clades,candidate.profile.clades);
        nearest[i]=n?smaller(nearest[i],d):d;
        // Keep one close parent, then prioritize complementary coverage
        // among the checked scouts, including tied or stalled workers.
        if(options_.founders&&pick!=no_slot){
          const auto& old=artifacts_.entries[pick];
          if(candidate.scout!=old.scout){
            if(candidate.scout)pick=i;
            continue;
          }
          if(n&&nearest[i]!=nearest[pick]){
            if(nearest[i]>nearest[pick])pick=i;
            continue;
          }
        }
        if(pick==no_slot||candidate.total<artifacts_.entries[pick].total||
           (candidate.total==artifacts_.entries[pick].total&&nearest[i]>nearest[pick]))pick=i;
      }
      if(pick==no_slot)break;
      const auto& candidate=artifacts_.entries[pick];
      if(candidate.bytes>max_bytes-report_.donor_bytes||!remaining(options_.handoff_deadline_ns)){
        report_.donor_open=true;return true;
      }
      const auto* path=options_.donor_paths[n];
      const ogi::string_view parts[]{path,".XXXXXX"};
      char temp[4096];uint8_t scratch[64*1024];
      ogi::io::prepared_output file{};
      if(!ogi::try_build_c_string(temp,sizeof(temp),parts,2)||
         file.copy_temporary_from_path(path,temp,candidate.path,candidate.bytes,{scratch,sizeof(scratch)},0600)||
         file.publish_no_replace())
        return fail(err,errc::io,n,"could not preserve SPR exchange donor");
      ++report_.donor_count;report_.donor_bytes+=candidate.bytes;
      report_.scout_donors+=candidate.scout;
      report_.tied_donors+=candidate.tied;
      report_.stalled_donors+=candidate.stalled;
      if(options_.ledger){
        ogi::io::json_writer record{options_.ledger};
        record.object().field("event","spr-donor").field("path",path)
          .field("TOTAL",candidate.total).field("actual_UA",candidate.ua)
          .field("nearest_partitions",nearest[pick]).field("bytes",candidate.bytes);
        if(options_.founders)record.field("scout",candidate.scout).field("tied",candidate.tied)
          .field("stalled",candidate.stalled).field("raw_clades",candidate.profile.clades.size());
        record.end();
        if(!record.finish_line(false))return fail(err,errc::io,n,"could not write SPR donor ledger");
      }
      reference=&candidate.profile;
    }
    return true;
  }
};
} // namespace

bool run_plateau_spr(workspace& workspace,plateau_owner& owner,const plateau_spr_options& options,
                     plateau_spr_report& report,error& err) noexcept {
  report=plateau_spr_report{};err={};
  if(!options.deadline_ns||options.worker_bytes<256*mib||!options.threads)
    return fail(err,errc::resource_limit,0,"invalid plateau SPR duration, memory or CPU count");
  if(options.pin_threads){
    if(options.threads!=4)return fail(err,errc::invalid_graph,0,"pinned plateau SPR requires four CPUs");
    for(size_t i=0;i<4;++i){
      if(options.cpus[i]<0||unsigned(options.cpus[i])>=ogi::platform::cpu_mask::cpu_limit)
        return fail(err,errc::invalid_graph,i,"plateau SPR CPU index is outside the affinity mask");
      for(size_t j=0;j<i;++j)if(options.cpus[i]==options.cpus[j])
        return fail(err,errc::invalid_graph,i,"plateau SPR requires distinct owner and worker CPUs");
    }
  }
  spr_controller controller{workspace,owner,options,report};
  const bool ran=controller.run(err);
  error publication{};
  const bool saved=controller.preserve_best(publication);
  if(!saved&&ran)err=publication;
  return ran&&saved&&controller.preserve_donors(err);
}
} // namespace matsen::larch3::plateau
