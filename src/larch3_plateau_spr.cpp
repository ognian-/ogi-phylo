#include "larch3_plateau_spr.hpp"
#include "larch3_plateau_internal.hpp"
#include "larch3_plateau_owner.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/hash.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/pthread/thread.hpp>
#include <fcntl.h>
#include <unistd.h>

namespace ogi_phylo::larch3::plateau {
namespace {
constexpr uint64_t second=1000000000, mib=uint64_t{1}<<20, gib=uint64_t{1}<<30;
constexpr uint64_t first_radius=2, max_radius=128, lead_seed=2718;
constexpr uint64_t pair_limit=1000000000000, commit_limit=100000;
constexpr size_t no_slot=__SIZE_MAX__, artifact_count=136;

uint64_t smaller(uint64_t a,uint64_t b) noexcept {return a<b?a:b;}
uint64_t larger(uint64_t a,uint64_t b) noexcept {return a>b?a:b;}
uint64_t remaining(uint64_t deadline) noexcept {
  const auto now=clock_ns();return deadline>now?deadline-now:0;
}
uint64_t mix(uint64_t value) noexcept {return ogi::hash<uint64_t>{}(value);}

struct topology_profile {
  buffer<uint64_t> partitions{};
  uint64_t identity{};
};

// Contract zero-change inner edges for lane steering. The sorted partition
// keys are a scheduling fingerprint; whole-tree verification and merge check
// actual named observations and never use these keys as evidence.
bool topology(const graph& tree,uint64_t total,uint64_t ua,memory_budget& memory,
              topology_profile& out,error& err) noexcept {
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
  return true;
}

uint64_t distance(const topology_profile& a,const topology_profile& b) noexcept {
  size_t i{},j{},shared{};
  while(i<a.partitions.size()&&j<b.partitions.size()){
    const auto x=a.partitions[i],y=b.partitions[j];
    if(x==y){++i;++j;++shared;}
    else if(x<y)++i;
    else ++j;
  }
  return a.partitions.size()+b.partitions.size()-2*shared;
}

struct artifact {
  char path[96]{};
  topology_profile profile{};
  uint64_t total{},ua{},uses{},ordinal{},bytes{};
  bool ready{},retained{},queued{};
  void clear() noexcept {
    if(*path)(void)unlink(path);
    *this=artifact{};
  }
};
struct artifact_bank {
  char directory[64]{"/tmp/larch3-plateau-spr-XXXXXX"};
  bool opened{};
  artifact entries[artifact_count]{};
  explicit artifact_bank() noexcept :opened{mkdtemp(directory)!=nullptr} {}
  ~artifact_bank(){
    if(!opened)return;
    for(auto& tree:entries)tree.clear();
    (void)rmdir(directory);
  }
  bool initialize(size_t slot) noexcept {
    auto& tree=entries[slot];tree.clear();
    char path[sizeof(tree.path)];
    const auto size=snprintf(path,sizeof(path),"%s/%zu.pb",directory,slot);
    if(size<=0||size>=int(sizeof(path)))return false;
    memcpy(tree.path,path,size_t(size)+1);
    return true;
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
  uint32_t width{1};
#if OGI_HAVE_CPU_SET && OGI_HAVE_PTHREAD_SETAFFINITY_NP
  cpu_set_t cpu_mask{};
#endif
  ogi::stop_source stop{};
  ogi::thread thread{};
  bool done{},checked{},invalid_receipt{};
  error problem{};
  radius_spr_optimizer_report report{};
  memory_budget profile_memory{16*mib};
  topology_profile profile{};

  void search() noexcept {
    const auto available=memory-64*mib;
    memory_budget main{smaller(2*gib,available/12)};
    workspace_options options{};
    options.workers=width;options.aggregate_bytes=available;
    options.controller_bytes=smaller(256*mib,available/10);
    options.working_bytes=smaller(256*mib,available/(4*(width+1)));
    options.score_bytes=smaller(4*gib,available/(3*width));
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
      .max_completed_packets=1,.max_scan_ns=scan_ns,.max_commits=commit_limit,
      .numeric_source_removal=true,.numeric_source_work=pair_limit,.productive=true,
      .optimizer={.radius=radius,.max_passes=1000,.max_commits=commit_limit,.source_batch=32768,
        .max_source_visits=10000000,.max_pairs=pair_limit,.max_publication_work=pair_limit,
        .max_scan_ns=scan_ns,.changed_neighborhood=true,.event_baseline=true,
        .new_graft_tail=true,.include_ancestors=true,.normalize_zero_edges=true,
        .neutral_pulses=1000,.neutral_steps=2000,.neutral_pairs=10000000000,.neutral_seed=seed,
        .max_radius=max_radius,.wide_regions=true,.neutral_cohort_reuse=true,
        .edit_mode=radius_spr_edit_mode::grammar}};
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
    if(!value||!topology(*value,receipt.score,receipt.ua_score,profile_memory,profile,problem)){
      invalid_receipt=problem.code==errc::invalid_graph;
      return;
    }
    memory_budget writer{mib};native_save_metrics saved{};
    checked=save_native_bounded(*value,output->path,options.output_bytes,writer,problem,saved);
    bytes=saved.bytes_written;
  }
};

class owner_affinity {
#if OGI_HAVE_CPU_SET
  ogi::cpu_set previous_{};bool restore_{};
#endif
 public:
  bool pin(int cpu,error& err) noexcept {
#if OGI_HAVE_CPU_SET && OGI_HAVE_PTHREAD_SETAFFINITY_NP && OGI_HAVE_PTHREAD_GETAFFINITY_NP
    if(pthread_getaffinity_np(pthread_self(),sizeof(previous_.raw),&previous_.raw))
      return fail(err,errc::unsupported,0,"plateau SPR cannot read owner CPU affinity");
    const auto chosen=ogi::cpu_set::empty().set(cpu);
    if(pthread_setaffinity_np(pthread_self(),sizeof(chosen.raw),&chosen.raw))
      return fail(err,errc::unsupported,uint64_t(cpu),"plateau SPR cannot pin owner CPU");
    restore_=true;return true;
#else
    (void)cpu;
    return fail(err,errc::unsupported,0,"plateau SPR native CPU affinity is unavailable");
#endif
  }
  ~owner_affinity(){
#if OGI_HAVE_CPU_SET && OGI_HAVE_PTHREAD_SETAFFINITY_NP && OGI_HAVE_PTHREAD_GETAFFINITY_NP
    if(restore_)(void)pthread_setaffinity_np(pthread_self(),sizeof(previous_.raw),&previous_.raw);
#endif
  }
};

class spr_controller {
  workspace& workspace_;
  plateau_owner& owner_;
  const plateau_spr_options& options_;
  plateau_spr_report& report_;
  memory_budget cache_;
  artifact_bank artifacts_{};
  lane_state lanes_[3]{};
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
      if(!candidate.retained)return i;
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
    while(!topology(*graph,tree.total,tree.ua,cache_,tree.profile,err)){
      if(!release_profile(err)){tree.clear();return false;}
    }
    native_save_metrics saved{};
    if(!save_native_bounded(*graph,tree.path,smaller(2*gib,options_.worker_bytes/7),cache_,err,saved)){
      tree.clear();return false;
    }
    tree.ready=true;tree.retained=anchor_==no_slot;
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
    if(options_.ledger)fprintf(options_.ledger,
      "{\"event\":\"spr-offer\",\"generation\":%llu,\"TOTAL\":%llu,\"actual_UA\":%llu,\"accepted\":%u,\"unchanged\":%u,\"pending\":%u}\n",
      static_cast<unsigned long long>(owner_.generation()),static_cast<unsigned long long>(candidate.total),
      static_cast<unsigned long long>(candidate.ua),unsigned(result.accepted),unsigned(result.unchanged),unsigned(result.pending));
    return !options_.ledger||!ferror(options_.ledger)||fail(err,errc::io,0,"write plateau SPR offer ledger failed");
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
             uint32_t width,error& err) noexcept {
    const auto tail=smaller(8*second,larger(2*second,lease/4));
    if(lease<4*second||lease-tail<second)return true;
    if(!configure_slot(job.slot,err))return false;
    job.input=&artifacts_.entries[lanes_[lane].current];job.output=&artifacts_.entries[job.slot];
    job.memory=memory;job.seed=seed;job.radius=radius;job.scan_ns=lease-tail;
    job.started_ns=clock_ns();job.deadline_ns=job.started_ns+lease;
    job.width=width;job.input_generation=owner_.generation();
#if OGI_HAVE_CPU_SET && OGI_HAVE_PTHREAD_SETAFFINITY_NP
    ogi::thread_attr attr{};
    if(!attr.set_stack_size<ogi::capi::expected_policy>(4*mib))
      return fail(err,errc::resource_limit,lane,"plateau SPR cannot reserve the worker stack");
    auto cpus=ogi::cpu_set::empty();
    if(width==4)for(int cpu:options_.cpus)cpus.set(cpu);
    else cpus.set(options_.cpus[lane+1]);
    job.cpu_mask=cpus.raw;
    // Musl supports pinning the running thread via pthread_setaffinity_np.
    // Set the lease before native kernels spawn their private source workers.
    const auto worker=[task=&job]() noexcept {
      if(pthread_setaffinity_np(pthread_self(),sizeof(task->cpu_mask),&task->cpu_mask))
        fail(task->problem,errc::unsupported,task->slot,"plateau SPR cannot assign the worker CPU lease");
      else task->search();
      task->done_ns=clock_ns();ogi::atomic_store(&task->done,true,ogi::memory_order::release);
    };
    auto started=ogi::thread::create<ogi::capi::expected_policy>(attr,worker);
    if(!started)return fail(err,errc::resource_limit,lane,"plateau SPR cannot start a bounded worker");
    job.thread=ogi::move(*started);
    ++report_.issued;++lanes_[lane].attempts;
    return true;
#else
    return fail(err,errc::unsupported,lane,"plateau SPR worker CPU affinity is unavailable");
#endif
  }
  void choose_lanes(uint64_t shared_radius) noexcept {
    const auto& anchor=artifacts_.entries[anchor_];
    uint64_t used[3]{};
    for(size_t i=0;i<options_.lane_count;++i){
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
    for(size_t j=0;j<options_.lane_count;++j){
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
  bool collect(worker_job (&jobs)[3],uint64_t anchor_total,bool& flat,bool& drift,error& err) noexcept {
    size_t live{};for(const auto& job:jobs)live+=job.thread.joinable();
    flat=live==options_.lane_count;drift=false;
    bool result=true;
    while(live){
      bool joined=false;
      for(size_t i=0;i<options_.lane_count;++i){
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
        if(options_.ledger)fprintf(options_.ledger,
          "{\"event\":\"spr-worker\",\"lane\":%llu,\"slot\":%zu,\"input_generation\":%llu,\"seed\":%llu,\"width\":%u,\"radius\":%llu,\"effective_radius\":%llu,\"input_total\":%llu,\"TOTAL\":%llu,\"actual_UA\":%llu,\"checked\":%u,\"capped\":%u,\"censored\":%u,\"native_stop\":%u,\"full_passes\":%llu,\"drift_started\":%llu,\"drift_completed\":%llu,\"problem\":%u,\"wall_ns\":%llu}\n",
          static_cast<unsigned long long>(lanes_[i].logical_id),i,
          static_cast<unsigned long long>(job.input_generation),static_cast<unsigned long long>(job.seed),
          unsigned(job.width),static_cast<unsigned long long>(job.radius),static_cast<unsigned long long>(native.effective_radius),
          static_cast<unsigned long long>(job.input->total),static_cast<unsigned long long>(native.score),
          static_cast<unsigned long long>(native.ua_score),unsigned(checked),unsigned(capped),unsigned(censored),unsigned(native.stop),
          static_cast<unsigned long long>(native.full_passes),static_cast<unsigned long long>(native.neutral_pulses_started),
          static_cast<unsigned long long>(native.neutral_pulses_completed),unsigned(job.problem.code),
          static_cast<unsigned long long>(job.done_ns-job.started_ns));
        if(result&&options_.ledger&&ferror(options_.ledger))
          result=fail(err,errc::io,i,"write plateau SPR worker ledger failed");
        if(result&&job.invalid_receipt){err=job.problem;result=false;}
        if(!checked||!result){job.output->clear();lanes_[i].overlap=0;continue;}
        auto& output=*job.output;
        output.total=native.score;output.ua=native.ua_score;output.bytes=job.bytes;
        output.profile.identity=job.profile.identity;
        output.profile.partitions=buffer<uint64_t>{cache_};
        // The representative cache may retire a passive seed when active
        // lanes or the latest exact witness need the space.
        while(!output.profile.partitions.resize(job.profile.partitions.size(),err)){
          if(!release_profile(err)){output.clear();result=false;break;}
        }
        if(!result)continue;
        if(job.profile.partitions.size())memcpy(output.profile.partitions.data(),job.profile.partitions.data(),
          job.profile.partitions.size()*sizeof(uint64_t));
        const bool improved=native.score<job.input->total;
        output.ready=true;
        lanes_[i].current=job.slot;lanes_[i].radius=smaller(max_radius,larger(lanes_[i].radius,native.effective_radius));
        if(best_worker_==no_slot||output.total<artifacts_.entries[best_worker_].total)best_worker_=job.slot;
        if(!offer(job.slot,options_.deadline_ns,err))result=false;
        retire_if_redundant(i,improved);
      }
      if(live&&result&&!owner_.exact()&&!owner_capped_){
        if(!settle(options_.deadline_ns,err)&&err.code!=errc::none)result=false;
      }
      if(live&&!joined){const timespec pause{0,20000000};(void)nanosleep(&pause,nullptr);}
    }
    return result;
  }
 public:
  spr_controller(workspace& ws,plateau_owner& owner,const plateau_spr_options& options,plateau_spr_report& report) noexcept
    :workspace_{ws},owner_{owner},options_{options},report_{report},cache_{smaller(96*mib,options.worker_bytes/16)}{}

  bool run(error& err) noexcept {
    if(!artifacts_.opened)return fail(err,errc::io,0,"create private plateau SPR artifact directory failed");
    owner_affinity affinity{};
    if(!affinity.pin(options_.cpus[0],err))return false;
    if(!owner_.exact()||!save_anchor(err)){
      report_.reason="spr_exact_founder_unavailable";return err.code==errc::none;
    }
    const auto worker_memory=options_.worker_bytes-cache_.limit();
    lanes_[0].current=anchor_;
    const auto available=lease_available(margin(1));
    const auto fraction=options_.deep?84u:60u;
    const auto lead=smaller((options_.deep?728u:428u)*second,available/100*fraction);
    if(lead>=4*second){
      worker_job jobs[3];
      if(!issue(jobs[0],0,first_radius,lead_seed,lead,worker_memory,4,err))return false;
      bool flat{},drift{};
      if(!collect(jobs,artifacts_.entries[anchor_].total,flat,drift,err))return false;
    }
    const auto shared_radius=options_.deep?lanes_[0].radius:first_radius;
    uint64_t confirmed_generation=__UINT64_MAX__;
    while(!options_.cancellation.stop_requested()&&advance(options_.deadline_ns,err)){
      const auto reserve=margin(options_.lane_count);
      const auto lease=smaller((options_.deep?150u:60u)*second,lease_available(reserve));
      if(lease<4*second)break;
      if(!save_anchor(err)){report_.reason="spr_exact_witness_unavailable";return false;}
      const auto generation=owner_.generation();const auto anchor_total=artifacts_.entries[anchor_].total;
      choose_lanes(shared_radius);
      ++report_.waves;
      worker_job jobs[3];bool scheduled=true;
      for(size_t i=0;i<options_.lane_count;++i){
        const auto window=smaller(lease,lease_available(reserve));
        const auto seed=worker_seed(options_.seed,lanes_[i].logical_id,lanes_[i].attempts);
        if(!issue(jobs[i],i,lanes_[i].radius,seed,window,worker_memory/options_.lane_count,1,err)){
          scheduled=false;break;
        }
      }
      const auto issue_error=err;
      bool flat{},drift{};
      if(!collect(jobs,anchor_total,flat,drift,err))return false;
      if(!scheduled){err=issue_error;return false;}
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
    if(!report_.checked&&strcmp(report_.reason,"spr_phase_budget")==0)report_.reason="spr_without_checked_endpoint";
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

  bool preserve_best(error& err) noexcept {
    if(best_worker_==no_slot)return true;
    const auto& best=artifacts_.entries[best_worker_];
    report_.best_worker_total=best.total;report_.best_worker_ua=best.ua;
    report_.unadmitted_witness=!owner_.exact()||best.total<owner_.exact_total();
    const auto* path=options_.unadmitted_witness_path;
    if(!report_.unadmitted_witness||!path)return true;
    char temporary[4096];
    const auto size=snprintf(temporary,sizeof(temporary),"%s.XXXXXX",path);
    if(size<0||size_t(size)>=sizeof(temporary))
      return fail(err,errc::overflow,0,"plateau SPR fallback output path overflow");
    const auto fd=open(best.path,O_RDONLY|O_CLOEXEC);
    if(fd<0)return fail(err,errc::io,0,"could not open checked unadmitted SPR endpoint");
    uint8_t scratch[64*1024];
    ogi::io::prepared_output output{};
    if(output.copy_temporary(path,temporary,fd,best.bytes,{scratch,sizeof(scratch)},0600)||
       output.publish_no_replace())
      return fail(err,errc::io,0,"could not publish checked unadmitted SPR endpoint");
    report_.unadmitted_published=true;
    return true;
  }
};
} // namespace

bool run_plateau_spr(workspace& workspace,plateau_owner& owner,const plateau_spr_options& options,
                     plateau_spr_report& report,error& err) noexcept {
  report=plateau_spr_report{};err={};
  if(!options.deadline_ns||options.worker_bytes<256*mib||!options.lane_count||options.lane_count>3)
    return fail(err,errc::resource_limit,0,"invalid plateau SPR duration, memory or lane count");
#if OGI_HAVE_CPU_SET
  for(size_t i=0;i<4;++i){
    if(options.cpus[i]<0||options.cpus[i]>=CPU_SETSIZE)
      return fail(err,errc::invalid_graph,i,"plateau SPR CPU index is outside the affinity mask");
    for(size_t j=0;j<i;++j)if(options.cpus[i]==options.cpus[j])
      return fail(err,errc::invalid_graph,i,"plateau SPR requires distinct owner and worker CPUs");
  }
#endif
  spr_controller controller{workspace,owner,options,report};
  const bool ran=controller.run(err);
  error publication{};
  const bool saved=controller.preserve_best(publication);
  if(!saved&&ran)err=publication;
  return ran&&saved;
}
} // namespace ogi_phylo::larch3::plateau
