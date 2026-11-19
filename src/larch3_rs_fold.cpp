#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/rs_part_family.hpp>
#include <ogi_phylo/rs_chart_builder.hpp>
#include "larch3_workspace_detail.hpp"
#include "larch3_rs_conditional_internal.hpp"
#include "larch3_rs_anchor_internal.hpp"
#include "rs_clade_remap_internal.hpp"
#include "rs_locus_trajectory_internal.hpp"
#include "rs_fold_checkpoint_internal.hpp"
#include "rs_local_spr_execution_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include "rs_context_internal.hpp"
#include "native_writer_internal.hpp"
#include "owned_native_file_internal.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi/load_le_u64.hpp>
#include <ogi/owned_object_array.hpp>
#include <ogi/io/owned_temporary_directory.hpp>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace ogi_phylo::larch3 {
namespace {
bool valid_fold_name(const char* name) noexcept {
  if(!name||!*name)return false;
  const auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';};
  if(!letter(static_cast<unsigned char>(*name)))return false;
  for(size_t i=0;name[i];++i)if(i>=63||(!letter(static_cast<unsigned char>(name[i]))&&!(name[i]>='0'&&name[i]<='9')))return false;
  return true;
}
resident_sample_budget budget_metrics(const memory_budget& budget) noexcept {
  return {budget.limit(),budget.current(),budget.peak(),budget.scratch_peak(),budget.allocation_count(),budget.tracked_copy_bytes()};
}
struct timer {uint64_t& out;uint64_t start{clock_ns()};~timer(){out=clock_ns()-start;}};
bool select_part_anchor(const rs_fold& carrier,uint64_t leaves,const byte_view* descendant,
    const rs_context_limits& limits,uint64_t& cut,uint64_t& work,uint64_t& selector_work,
    bool& cancelled,bool joint,error& err) noexcept {
  const auto take=[&]() noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,joint?"RS part joint selector cancelled":"RS part selector cancelled");
    }
    if(work==limits.work.max_work)return fail(err,errc::resource_limit,work,
      joint?"RS part joint selector work limit reached":"RS part selector work limit reached");
    ++work;++selector_work;return true;
  };
  uint64_t named=__UINT64_MAX__;
  if(descendant){
    if(!descendant->size||!descendant->data)
      return fail(err,errc::malformed,0,"RS part descendant name must be nonempty");
    for(uint64_t rank=0;rank<carrier.observations().leaf_count();++rank){
      if(!take())return false;
      const auto name=carrier.name(rank);if(name.size!=descendant->size)continue;
      bool equal=true;
      for(size_t i=0;i<name.size;++i){if(!take())return false;if(name.data[i]!=descendant->data[i]){equal=false;break;}}
      if(equal){named=rank;break;}
    }
    if(named==__UINT64_MAX__)return fail(err,errc::unsupported,0,"RS part descendant name is absent from the carrier");
  }
  for(uint64_t id=0;id<carrier.node_count();++id){
    if(!take())return false;
    const auto* node=carrier.node(id);
    if(id==carrier.root()||node->logical_leaf!=__UINT64_MAX__||node->clade.count!=leaves)continue;
    if(descendant){
      bool contains{};auto members=carrier.begin_clade(id);uint64_t rank{};
      while(carrier.next_clade(members,rank)){
        if(!take())return false;
        if(rank==named){contains=true;break;}
        if(rank>named)break;
      }
      if(!contains)continue;
    }
    if(cut!=__UINT64_MAX__)return fail(err,errc::unsupported,leaves,
      descendant?"RS part named selector is ambiguous":"RS part cardinality selector is ambiguous");
    cut=id;
  }
  if(cut==__UINT64_MAX__)return fail(err,errc::unsupported,leaves,
    descendant?"RS part named selector has no proper internal clade":"RS part cardinality selector has no proper internal clade");
  return true;
}
void clamp_bank_kernel(rs_context_limits& limits,const workspace_options& options) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_classes>options.max_active_sites)limits.max_classes=options.max_active_sites;
  if(limits.tile_classes>options.tile_sites)limits.tile_classes=options.tile_sites;
}
bool valid_search_cursor(const rs_sampled_search_cursor& cursor,error& err) noexcept {
  if(!cursor.available)return fail(err,errc::unsupported,0,"RS fold has no sampled-search continuation cursor");
  if(!cursor.lineage_calls||!cursor.draws||cursor.draws>64||!cursor.min_leaves||cursor.min_leaves>cursor.max_leaves||
      !cursor.max_work||!cursor.max_classes||!cursor.tile_classes||
      (cursor.cache_right&&!cursor.bnb)||(cursor.bound_early_cut&&(!cursor.bnb||!cursor.cache_right)))
    return fail(err,errc::malformed,0,"RS sampled-search cursor policy is invalid");
  const bool empty=cursor.last_outcome==rs_sampled_search_outcome::no_eligible&&cursor.last_stop==rs_sampled_search_stop::no_eligible;
  const bool retained=cursor.last_outcome==rs_sampled_search_outcome::retained_incomplete&&
    (cursor.last_stop==rs_sampled_search_stop::round_limit||cursor.last_stop==rs_sampled_search_stop::resource_limit||
     cursor.last_stop==rs_sampled_search_stop::cancelled);
  return empty||retained||fail(err,errc::malformed,0,"RS sampled-search cursor outcome is invalid");
}
bool bank_work(const rs_context_limits& limits,uint64_t& work,bool& cancelled,error& err) noexcept {
  if(limits.cancellation.stop_requested()){
    cancelled=true;return fail(err,errc::resource_limit,work,"RS part bank cancelled");
  }
  if(work==limits.work.max_work)return fail(err,errc::resource_limit,work,"RS part bank work limit reached");
  ++work;return true;
}
bool fixed_children(const rs_fold&,uint64_t,uint64_t (&)[2],error&) noexcept;
bool conditional_sum(uint64_t& value,uint64_t amount,error& err) noexcept {
  return checked_add(value,amount,value)||fail(err,errc::overflow,0,"conditional accumulation counter overflows");
}
bool conditional_update(rs_conditional_chart_update_metrics& total,const rs_conditional_chart_update_metrics& next,error& err) noexcept {
  auto& a=total.update;const auto& b=next.update;
  if(!a.attempted&&!a.before.ready){a.before=b.before;total.before_active_words=next.before_active_words;
    total.before_active_words_available=next.before_active_words_available;}
  a.after=b.after;
  constexpr uint64_t rs_chart_builder_update_metrics::* fields[]{
    &rs_chart_builder_update_metrics::work,&rs_chart_builder_update_metrics::compatibility_work,
    &rs_chart_builder_update_metrics::index_work,&rs_chart_builder_update_metrics::selection_work,
    &rs_chart_builder_update_metrics::delta_work,&rs_chart_builder_update_metrics::family_work,
    &rs_chart_builder_update_metrics::compile_work,&rs_chart_builder_update_metrics::control_work,
    &rs_chart_builder_update_metrics::copied_bytes,&rs_chart_builder_update_metrics::growth_copied_bytes,
    &rs_chart_builder_update_metrics::changed_ports,&rs_chart_builder_update_metrics::rebuilt_ports,
    &rs_chart_builder_update_metrics::reused_ports,&rs_chart_builder_update_metrics::rebuilt_families,
    &rs_chart_builder_update_metrics::reused_families,&rs_chart_builder_update_metrics::new_source_maps,
    &rs_chart_builder_update_metrics::reused_source_maps,&rs_chart_builder_update_metrics::compiled_nodes_new,
    &rs_chart_builder_update_metrics::compiled_nodes_shared};
  for(auto field:fields)if(!conditional_sum(a.*field,b.*field,err))return false;
  a.attempted|=b.attempted;a.completed=b.completed;a.changed|=b.changed;a.source_added|=b.source_added;
  a.whole_duplicate|=b.whole_duplicate;a.domain_grew|=b.domain_grew;a.root_rebuilt|=b.root_rebuilt;a.cancelled|=b.cancelled;
  total.mandatory_ports=next.mandatory_ports;total.optional_ports=next.optional_ports;
  if(!conditional_sum(total.normalization_work,next.normalization_work,err)||
     !conditional_sum(total.candidate_contexts,next.candidate_contexts,err)||
     !conditional_sum(total.canonical_contexts,next.canonical_contexts,err))return false;
  total.after_active_words=next.after_active_words;total.after_active_words_available=next.after_active_words_available;
  return true;
}
enum class conditional_protection_policy : uint8_t {mandatory_compatible,all_marked,required_intersection};
bool conditional_protected_cuts(const rs_conditional_chart_builder& builder,const rs_fold& carrier,
    const detail::conditional_bank_binding& bank,memory_budget& query,rs_context_limits limits,
    uint64_t& work,bool& cancelled,buffer<uint64_t>& cuts,error& err,
    conditional_protection_policy policy=conditional_protection_policy::mandatory_compatible) noexcept {
  const bool all_marked=policy==conditional_protection_policy::all_marked;
  const auto take=[&]() noexcept {return bank_work(limits,work,cancelled,err);};
  const auto push=[&](buffer<uint64_t>& values,uint64_t id) noexcept {
    if(!take()||!values.push(id,err))return false;
    query.note_copy(sizeof(id));return true;
  };
  if(carrier.node_count()>__SIZE_MAX__)return fail(err,errc::overflow,0,"conditional protection extent overflows");
  buffer<uint8_t> marked{query,true};buffer<uint64_t> pending{query,true};
  if(!marked.resize(size_t(carrier.node_count()),err))return false;
  for(auto& m:marked){if(!take())return false;m=0;}
  rs_conditional_chart_metrics metrics{};if(!builder.inspect(metrics,err))return false;
  for(uint64_t p=0;p<metrics.owner.ports;++p){
    if(!take())return false;
    rs_conditional_port_metrics row{};if(!builder.inspect_port(p,row,err))return false;
    if(row.carrier_cut>=marked.size())return fail(err,errc::invalid_graph,p,"conditional mandatory clade is not current");
    if(all_marked||row.role==rs_conditional_port_role::mandatory)marked[size_t(row.carrier_cut)]=1;
  }
  if(bank.anchor>=marked.size())return fail(err,errc::invalid_graph,bank.anchor,"conditional BANK anchor is unavailable");
  marked[size_t(bank.anchor)]=1;
  if(bank.mode==rs_part_bank_mode::strict)for(const auto id:bank.children){
    if(!take())return false;
    if(id>=marked.size())return fail(err,errc::invalid_graph,id,"conditional BANK child is unavailable");
    marked[size_t(id)]=1;
  }
  if(policy==conditional_protection_policy::mandatory_compatible)for(uint64_t p=0;p<metrics.owner.ports;++p){
    if(!take())return false;
    rs_conditional_port_metrics row{};if(!builder.inspect_port(p,row,err))return false;
    if(row.role==rs_conditional_port_role::optional&&marked[size_t(row.carrier_cut)])
      return fail(err,errc::invalid_graph,p,"conditional optional clade is required by the BANK primary policy");
  }
  if(!push(pending,carrier.root()))return false;
  while(!pending.empty()){
    if(!take())return false;
    const auto id=pending[pending.size()-1];pending.pop();
    if(id>=marked.size())return fail(err,errc::invalid_graph,id,"conditional protected traversal is unavailable");
    if(marked[size_t(id)]&&!push(cuts,id))return false;
    const auto* node=carrier.node(id);if(!node)return fail(err,errc::invalid_graph,id,"conditional protected form is absent");
    if(node->logical_leaf==__UINT64_MAX__){uint64_t child[2]{};if(!fixed_children(carrier,id,child,err))return false;
      if(!push(pending,child[1])||!push(pending,child[0]))return false;}
  }
  return !limits.cancellation.stop_requested()||
    (cancelled=true,fail(err,errc::resource_limit,work,"conditional protection cancelled"));
}
void clamp_stream_kernel(rs_context_limits& kernel,const workspace_options& options,
    const rs_part_family_limits& limits) noexcept {
  clamp_bank_kernel(kernel,options);
  if(kernel.work.max_work>limits.kernel.work.max_work)kernel.work=limits.kernel.work;
  if(kernel.max_classes>limits.kernel.max_classes)kernel.max_classes=limits.kernel.max_classes;
  if(kernel.tile_classes>limits.kernel.tile_classes)kernel.tile_classes=limits.kernel.tile_classes;
}
bool stream_control(const rs_context_limits& kernel,const workspace_options& options,
    resident_rs_part_bank_accumulation_stream_report& report,error& err) noexcept {
  if(options.cancellation.stop_requested()){
    report.cancelled=true;return fail(err,errc::resource_limit,report.control_work,"RS accumulation stream cancelled");
  }
  const bool taken=bank_work(kernel,report.control_work,report.cancelled,err);
  report.work=report.control_work;return taken;
}
bool stream_failure(resident_rs_part_bank_accumulation_stream_report& report,const error& err) noexcept {
  report.stop_error=err;
  report.status=err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  if(report.stop==rs_part_bank_stream_stop::none)
    report.stop=report.cancelled?rs_part_bank_stream_stop::cancelled:
      err.code==errc::resource_limit?rs_part_bank_stream_stop::resource_limit:rs_part_bank_stream_stop::invalid;
  return false;
}
// Same observation object binds ALL original masks/reference/weights. Inspect
// the entire ordered topology as well; equality of just the bank part would
// miss an opposite-child/outside change after adoption. IDs need not agree.
bool same_whole_objective_tree(const rs_fold& a,const rs_fold& b,memory_budget& query,
    rs_context_limits limits,uint64_t& work,bool& cancelled,bool& equal,error& err) noexcept {
  equal=false;
  const auto take=[&]() noexcept {return bank_work(limits,work,cancelled,err);};
  if(!take())return false;
  if(&a.observations()!=&b.observations())return true;
  if(!take())return false;
  if(!a.usable()||!b.usable()||a.root()==__UINT64_MAX__||b.root()==__UINT64_MAX__)
    return fail(err,errc::invalid_graph,0,"RS whole-objective match needs fixed live sources");
  if(a.node_count()!=b.node_count())return true;
  struct pair {uint64_t a{},b{};};buffer<pair> pending{query,true};
  if(!pending.push({a.root(),b.root()},err))return false;
  query.note_copy(sizeof(pair));
  uint64_t visited{};
  while(!pending.empty()){
    if(!take())return false;
    const auto current=pending[pending.size()-1];pending.pop();
    if(++visited>a.node_count())return fail(err,errc::invalid_graph,visited,"RS whole-objective match repeats forms");
    const auto* x=a.node(current.a);const auto* y=b.node(current.b);
    if(!x||!y)return fail(err,errc::invalid_graph,visited,"RS whole-objective match has an unavailable form");
    if(x->logical_leaf!=y->logical_leaf)return true;
    if(x->logical_leaf!=__UINT64_MAX__){
      if(!take())return false;
      if(x->logical_leaf>=a.observations().leaf_count())
        return fail(err,errc::invalid_graph,x->logical_leaf,"RS whole-objective match has an invalid terminal");
      const auto an=a.name(x->logical_leaf),bn=b.name(y->logical_leaf);
      if(an.size!=bn.size)return true;
      for(size_t i=0;i<an.size;++i){if(!take())return false;if(an.data[i]!=bn.data[i])return true;}
      continue;
    }
    if(!take())return false;
    if(x->partition_count!=1||y->partition_count!=1)
      return fail(err,errc::invalid_graph,visited,"RS whole-objective match has an unresolved form");
    const auto* xp=a.partition(x->partitions_begin);const auto* yp=b.partition(y->partitions_begin);
    if(!xp||!yp||xp->slot_count!=2||yp->slot_count!=2)
      return fail(err,errc::invalid_graph,visited,"RS whole-objective match needs ordered binary children");
    for(unsigned side=0;side<2;++side){
      if(!take())return false;
      const auto* xs=a.slot(xp->slots_begin+side);const auto* ys=b.slot(yp->slots_begin+side);
      if(!xs||!ys||xs->alternative_count!=1||ys->alternative_count!=1)
        return fail(err,errc::invalid_graph,side,"RS whole-objective match has an unresolved child");
      if(!pending.push({a.alternative(xs->alternatives_begin),b.alternative(ys->alternatives_begin)},err))return false;
      query.note_copy(sizeof(pair));
    }
  }
  if(visited!=a.node_count())return fail(err,errc::invalid_graph,visited,"RS whole-objective match omitted forms");
  equal=true;return true;
}
void withdraw_bank_preparation(rs_part_family_metrics& preparation,const error& err,bool cancelled) noexcept {
  preparation.prepared=preparation.seed_verified=false;
  preparation.seed_score=preparation.seed_ua_score=0;
  preparation.seed_verification.completed=false;
  preparation.seed_verification.score=preparation.seed_verification.ua_score=0;
  preparation.context.prepared=false;
  preparation.context.baseline_total=preparation.context.baseline_ua=preparation.context.identity_total=0;
  preparation.status=err.code==errc::resource_limit?rs_status::incomplete:
    err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  preparation.cancelled=preparation.cancelled||cancelled;
  preparation.context.status=preparation.status;
  preparation.context.cancelled=preparation.context.cancelled||cancelled;
  if(preparation.seed_verification.prepared)preparation.seed_verification.status=preparation.status;
}
}

bool detail::select_part_anchor(const rs_fold& carrier,uint64_t leaves,const byte_view* descendant,
    const rs_context_limits& limits,uint64_t& cut,uint64_t& work,uint64_t& selector_work,
    bool& cancelled,bool joint,error& err) noexcept {
  return ::ogi_phylo::larch3::select_part_anchor(carrier,leaves,descendant,limits,
    cut,work,selector_work,cancelled,joint,err);
}

// The version owns stable wrappers, never workspace source handles. All old
// and staged version allocations share this one controller limit. The roster
// is version-owned; immutable prepared domains/contexts can span versions.
struct workspace::rs_part_bank_owner {
  struct verified_whole {
    uint64_t total{},ua{};
    bool valid{};
  };
  struct version {
    memory_budget* memory{};
    // The callback context is this immovable version, not a caller's error or
    // report. These fields remain live until both backing owners have retired.
    error donor_allocation_problem{};
    rs_fold carrier{};
    ogi::owned_object_array<rs_fold> donor_roots;
    // Borrowed addresses into donor_roots; only initialized pins enter this
    // contiguous table. Existing chart/session APIs consume this exact view.
    buffer<rs_fold*> donors;
    // Co-owned with these exact immutable pins. No record is serialized or
    // inferred from part/context metrics. Restored/manual donors start invalid.
    verified_whole donor_objectives[64]{};
    rs_part_family family{};
    rs_part_family_metrics metrics{};
    uint64_t number{},cut{};
    explicit version(memory_budget& budget) noexcept:memory{&budget},donors{budget}{}
    version(const version&)=delete;
    version& operator=(const version&)=delete;
    version(version&&)=delete;
    version& operator=(version&&)=delete;
    bool prepare_donors(size_t count,error& err) noexcept {
      if(count>64)return fail(err,errc::resource_limit,count,"RS bank verified donor source ceiling reached");
      donor_allocation_problem={};
      const ogi::byte_callback_allocator provider{this,
        [](void* context,size_t bytes) noexcept -> void* {
          auto& value=*static_cast<version*>(context);
          return value.memory->allocate(bytes,value.donor_allocation_problem);
        },[](void* context,void* allocation) noexcept {
          static_cast<version*>(context)->memory->deallocate(allocation);
        }};
      const auto allocated=donor_roots.try_allocate(count,provider);
      if(!allocated){
        if(donor_allocation_problem.code!=errc::none){err=donor_allocation_problem;return false;}
        return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
          count,"RS bank donor storage cannot be prepared");
      }
      // Exact capacity is known for both staged append/rebase and restoration.
      // The budget charges this table and padded roots together, including all
      // overlap with still-live predecessor versions.
      return donors.reserve(count,err);
    }
  };
  char name[64]{};
  memory_budget controller;
  rs_part_family_limits limits{};
  const rs_part_bank_mode mode;
  version* active{};
  uint64_t next_rng_state{},lineage_rounds{};
  bool cursor_available{};
  rs_part_bank_accumulation_stream accumulation_stream{};
  explicit rs_part_bank_owner(uint64_t bytes,rs_part_bank_mode selected=rs_part_bank_mode::strict) noexcept
    :controller{bytes},mode{selected}{}
  ~rs_part_bank_owner(){destroy(active);}
  bool accumulation_current() const noexcept {
    return accumulation_stream.configured&&active&&accumulation_stream.basis_version==active->number;
  }
  void destroy(version* value) noexcept {
    if(value){value->~version();controller.deallocate(value);}
  }
  bool prepare(version& staged,const version* previous,const rs_fold* incoming,rs_context_limits kernel,memory_budget& query,
      resident_rs_part_bank_report& report,error& err,const rs_part_family_limits* policy=nullptr) noexcept {
    auto construction=limits;construction.kernel=kernel;
    if(policy){
      if(construction.max_sources>policy->max_sources)construction.max_sources=policy->max_sources;
      if(construction.max_options>policy->max_options)construction.max_options=policy->max_options;
      if(construction.max_derivations>policy->max_derivations)construction.max_derivations=policy->max_derivations;
    }
    report.append={};
    const bool incremental=previous&&incoming&&previous->family.usable()&&
      previous->cut==staged.cut&&previous->carrier.shares_backing(staged.carrier);
    const bool built=[&]() noexcept {
      if(incremental){
        construction.kernel.work.max_work=kernel.work.max_work-report.work;
        return staged.family.append_from(previous->family,*incoming,controller,query,construction,
          report.preparation,report.append,err);
      }
      buffer<const rs_fold*> sources{query,true};
      for(const auto* donor:staged.donors){
        if(!bank_work(kernel,report.work,report.cancelled,err)||!sources.push(donor,err))return false;
        query.note_copy(sizeof(rs_fold*));
      }
      construction.kernel.work.max_work=kernel.work.max_work-report.work;
      return mode==rs_part_bank_mode::partitioned?
        staged.family.initialize_partitioned(staged.carrier,staged.cut,sources.data(),sources.size(),controller,query,
          construction,report.preparation,err):
        staged.family.initialize(staged.carrier,staged.cut,sources.data(),sources.size(),controller,query,
          construction,report.preparation,err);
    }();
    const auto preparation_work=report.append.attempted?report.append.work:report.preparation.work;
    if(!checked_add(report.work,preparation_work,report.work))
      return fail(err,errc::overflow,0,"RS part bank construction work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part bank exceeded work cap");
    if(!built)return false;
    staged.metrics=report.preparation;
    if(kernel.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
    }
    return true;
  }
  bool stage(const rs_fold& carrier,const version* previous,const rs_fold* incoming,uint64_t cut,
      rs_context_limits kernel,memory_budget& query,version*& staged,resident_rs_part_bank_report& report,error& err,
      const verified_whole* incoming_objective=nullptr,const rs_part_family_limits* policy=nullptr) noexcept {
    if(previous&&previous->donors.size()>64)
      return fail(err,errc::invalid_graph,previous->donors.size(),"RS bank donor source ceiling is inconsistent");
    auto* allocation=controller.allocate(sizeof(version),err);if(!allocation)return false;
    staged=::new(allocation) version{controller};staged->cut=cut;
    if(!bank_work(kernel,report.work,report.cancelled,err)||!staged->carrier.share_from(carrier,err))return false;
    controller.note_copy(sizeof(rs_fold*));
    const auto donor_count=(previous?previous->donors.size():size_t{0})+size_t(incoming!=nullptr);
    const auto pin=[&](const rs_fold& source,verified_whole objective) noexcept {
      if(!bank_work(kernel,report.work,report.cancelled,err))return false;
      const auto index=staged->donors.size();
      if(index>=64)return fail(err,errc::resource_limit,index,"RS bank verified donor source ceiling reached");
      if(!index&&!staged->prepare_donors(donor_count,err))return false;
      const auto root=staged->donor_roots.try_emplace_back();
      if(!root)return fail(err,errc::invalid_graph,index,"RS bank donor prefix exceeds its prepared storage");
      auto* shared=*root;
      if(!shared->share_from(source,err)||!staged->donors.push(shared,err))return false;
      staged->donor_objectives[index]=objective;
      controller.note_copy(sizeof(rs_fold*)+sizeof(verified_whole));return true;
    };
    if(previous)for(size_t i=0;i<previous->donors.size();++i)
      if(!pin(*previous->donors[i],previous->donor_objectives[i]))return false;
    if(incoming&&!pin(*incoming,incoming_objective?*incoming_objective:verified_whole{}))return false;
    return prepare(*staged,previous,incoming,kernel,query,report,err,policy);
  }
  void observe(const version& active,rs_part_bank_handle handle,rs_part_bank_stats& stats) const noexcept {
    stats={};stats.handle=handle;stats.mode=mode;stats.version=active.number;stats.anchor_cut=active.cut;
    stats.donor_count=active.donors.size();stats.family=active.metrics;stats.controller=budget_metrics(controller);
    stats.owned_bytes=controller.current();stats.reserved_bytes=controller.limit();
    stats.cursor_available=cursor_available;stats.next_rng_state=next_rng_state;stats.lineage_rounds=lineage_rounds;
  }
  bool describe(const version& current,detail::conditional_bank_binding& value,error& err) const noexcept {
    if(mode!=rs_part_bank_mode::strict&&mode!=rs_part_bank_mode::partitioned)
      return fail(err,errc::unsupported,0,"conditional accumulation BANK mode is unsupported");
    uint64_t child[2]{};if(!fixed_children(current.carrier,current.cut,child,err))return false;
    value={limits,mode,current.number,uint64_t(current.donors.size()),controller.limit(),current.cut,{child[0],child[1]}};
    value.primary_options[0]=current.metrics.slot_options[0];value.primary_options[1]=current.metrics.slot_options[1];
    value.primary_derivations=current.metrics.derivations;return true;
  }
};

bool workspace::prepare_rs_local_domain_source(rs_conditional_chart_builder_handle builder_handle,
    rs_fold_handle source_handle,const rs_conditional_chart_builder*& language,const rs_fold*& source,
    uint64_t& primary_cut,buffer<uint64_t>& protection,memory_budget& query,rs_context_limits& limits,
    uint64_t max_operation_work,uint64_t& work,bool& cancelled,error& err) const noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  language=nullptr;source=nullptr;primary_cut=__UINT64_MAX__;
  if(!valid_rs_conditional_chart_builder(builder_handle,err))return false;
  const auto& builder=*conditional_chart_builder_;
  detail::conditional_bank_binding binding{};
  if(!describe_conditional_accumulation_bank(builder.bank,binding,err))return false;
  if(!part_bank_||!part_bank_->active||binding.mode!=rs_part_bank_mode::partitioned)
    return fail(err,errc::unsupported,0,"local contributor conversion needs a current partitioned BANK");
  const auto& bank=*part_bank_->active;
  const auto* carrier=source_handle.owner?rs_fold_view(source_handle,err):&bank.carrier;
  if(!carrier)return false;
  rs_conditional_chart_detail::builder_view view{};
  if(!access::view(builder.value,view,err)||access::local_mode(builder.value))
    return err.code!=errc::none?false:fail(err,errc::unsupported,0,"local conversion requires the legacy conditional language");
  if(!carrier->shares_backing(bank.carrier)||carrier->metrics().root_union||
     view.config.donors!=binding.donors||view.source_count!=bank.donors.size()+1)
    return fail(err,errc::invalid_graph,0,"local conversion needs the exact current BANK and conditional pair");
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>binding.limits.kernel.work.max_work)limits.work.max_work=binding.limits.kernel.work.max_work;
  if(limits.work.max_work>view.config.limits.kernel.work.max_work)limits.work.max_work=view.config.limits.kernel.work.max_work;
  if(limits.max_classes>binding.limits.kernel.max_classes)limits.max_classes=binding.limits.kernel.max_classes;
  if(limits.max_classes>view.config.limits.kernel.max_classes)limits.max_classes=view.config.limits.kernel.max_classes;
  if(limits.tile_classes>binding.limits.kernel.tile_classes)limits.tile_classes=binding.limits.kernel.tile_classes;
  if(limits.tile_classes>view.config.limits.kernel.tile_classes)limits.tile_classes=view.config.limits.kernel.tile_classes;
  auto operation=limits;
  if(operation.work.max_work>max_operation_work)operation.work.max_work=max_operation_work;
  rs_context_detail::meter meter{operation,work,cancelled,err};
  const rs_fold* roster[65]{};
  for(size_t i=0;i<=bank.donors.size();++i){
    if(!meter.take())return false;
    roster[i]=i?bank.donors[i-1]:&bank.carrier;query.note_copy(sizeof(rs_fold*));
  }
  if(!access::matches_roster(builder.value,roster,bank.donors.size()+1,query,operation,work,cancelled,err))return false;
  // Coordinate-only access avoids the legacy diagnostic reductions. Required
  // intersection is complete mandatory PLAN plus the BANK primary clade.
  if(carrier->node_count()>__SIZE_MAX__)return fail(err,errc::overflow,0,"local protection geometry overflows");
  buffer<uint8_t> marked{query,true};buffer<uint64_t> pending{query,true};
  if(!meter.take(0)||!marked.resize(size_t(carrier->node_count()),err))return false;
  for(auto& mark:marked){if(!meter.take())return false;mark=0;}
  for(uint64_t p=0;p<rs_conditional_chart_detail::port_count(*view.model);++p){
    rs_conditional_port_metrics row{};
    if(!meter.take()||!rs_conditional_chart_detail::port(*view.model,p,row,err))return false;
    if(row.carrier_cut>=marked.size())return fail(err,errc::invalid_graph,p,"local mandatory PLAN binding is stale");
    if(row.role==rs_conditional_port_role::mandatory)marked[size_t(row.carrier_cut)]=1;
  }
  if(binding.anchor>=marked.size())return fail(err,errc::invalid_graph,binding.anchor,"local primary clade is absent");
  marked[size_t(binding.anchor)]=1;
  const auto push=[&](buffer<uint64_t>& buffer,uint64_t value) noexcept {
    if(!meter.take()||!buffer.push(value,err))return false;
    query.note_copy(sizeof(value));return true;
  };
  if(!push(pending,carrier->root()))return false;
  while(!pending.empty()){
    if(!meter.take())return false;
    const auto id=pending[pending.size()-1];pending.pop();const auto* node=carrier->node(id);
    if(!node||id>=marked.size())return fail(err,errc::invalid_graph,id,"local protection traversal is invalid");
    if(marked[size_t(id)]&&!push(protection,id))return false;
    if(node->logical_leaf==__UINT64_MAX__){uint64_t children[2]{};
      if(!meter.take()||!fixed_children(*carrier,id,children,err)||!push(pending,children[1])||!push(pending,children[0]))return false;}
  }
  if(!meter.take(0))return false;
  language=&builder.value;source=carrier;primary_cut=binding.anchor;return true;
}
bool workspace::collect_rs_local_retirement_roots(buffer<const rs_fold*>& roots,memory_budget& query,
    rs_context_limits limits,uint64_t& work,bool& cancelled,error& err) const noexcept {
  // These unrelated detached sessions have independent private observations.
  // Refuse a complete-inventory claim until their ordinary owners are retired.
  if(spr_session_||local_spr_session_||descent_session_||chart_session_||chart_builder_)
    return fail(err,errc::unsupported,0,"retirement inventory requires unrelated detached RS sessions to be retired");
  rs_context_detail::meter meter{limits,work,cancelled,err};
  const auto push=[&](const rs_fold* source) noexcept {
    if(!meter.take()||!source||!roots.push(source,err))return err.code!=errc::none?false:
      fail(err,errc::invalid_graph,0,"retirement root is absent");
    query.note_copy(sizeof(rs_fold*));return true;
  };
  for(const auto& object:objects_){if(!meter.take())return false;if(object.fold&&!push(object.fold))return false;}
  if(part_bank_&&part_bank_->active){const auto& bank=*part_bank_->active;
    if(!push(&bank.carrier))return false;
    for(const auto* donor:bank.donors)if(!push(donor))return false;}
  return collect_rs_local_conditional_roots(roots,query,limits,work,cancelled,err)&&meter.take(0);
}

// One active numerical problem and its stable provider domains. Changing the
// immutable carrier/cut/policy/constraint descriptor retires it before rebuild.
struct workspace::rs_locus_round_cache {
  using context_type=::ogi_phylo::rs_context;
  memory_budget context_memory,owner_memory,scratch,control,query;
  rs_fold source;context_type context;rs_local_endpoint_detail::context_profile profile;
  rs_local_spr problem;buffer<uint64_t> protected_cuts;
  rs_local_spr_execution_detail::pool execution;
  rs_context_metrics context_metrics{};rs_local_spr_preparation_metrics preparation_metrics{};
  uint64_t cut{__UINT64_MAX__},max_nodes{},max_moves{},max_classes{},tile{};
  bool prepared{},protected_mode{},factor_policy{},local_profile{};
  explicit rs_locus_round_cache(const workspace_options& options) noexcept
    :context_memory{options.working_bytes},owner_memory{options.controller_bytes},scratch{options.score_bytes},
     control{options.controller_bytes},query{options.score_bytes},profile{context_memory},protected_cuts{query,true},execution{control}{}
  void clear() noexcept {
    problem.~rs_local_spr();::new(static_cast<void*>(&problem)) rs_local_spr{};
    profile.clear();local_profile=false;
    context.~context_type();::new(static_cast<void*>(&context)) context_type{};
    source.~rs_fold();::new(static_cast<void*>(&source)) rs_fold{};
    protected_cuts=buffer<uint64_t>{query,true};prepared=false;cut=__UINT64_MAX__;
  }
  bool matches(const rs_fold& value,uint64_t part,const buffer<uint64_t>& cuts,
      rs_local_spr_limits limits,bool protection,bool compact=false) const noexcept {
    if(!prepared||!source.shares_backing(value)||cut!=part||protected_mode!=protection||
        local_profile!=compact||(compact&&!profile.matches(context))||
        max_nodes!=limits.max_nodes||max_moves!=limits.max_moves||max_classes!=limits.kernel.max_classes||
        tile!=limits.kernel.tile_classes||factor_policy!=limits.factor_invariant_patterns||
        protected_cuts.size()!=cuts.size())return false;
    for(size_t i=0;i<cuts.size();++i)if(protected_cuts[i]!=cuts[i])return false;
    return true;
  }
};
struct workspace::rs_locus_round_state {
  rs_part_bank_owner& bank;rs_part_bank_owner::version*& active;bool& owns_active;
  rs_conditional_chart_builder& builder;rs_part_bank_handle bank_handle{};
  rs_conditional_chart_builder_handle builder_handle{};rs_fold_handle source_handle{};
  rs_part_anchor_selector selector{};
  const rs_fold* source{};memory_budget* source_budget{};rs_locus_round_cache& cache;
  const rs_locus_trajectory_detail::seed_witness* seed_witness{};
  const char* destination{};uint32_t output_slot{};rs_fold_handle* public_result{};
  rs_fold* result_value{};memory_budget* result_budget{};
  uint64_t available_work{};
  rs_locus_search_domain domain{rs_locus_search_domain::child_slot};
  rs_locus_endpoint_storage endpoint_storage{rs_locus_endpoint_storage::eager_whole};
  uint64_t retain_per_locus{16},local_endpoints{},retained_endpoints{},discarded_endpoints{};
  const rs_locus_trajectory_observer* observer{};uint64_t locus_ordinal{};
  bool trajectory{},seed_reused{},context_reused{},verification_failed{},reserve_denied{};
  rs_locus_round_state(rs_part_bank_owner& b,rs_part_bank_owner::version*& v,bool& own,
      rs_conditional_chart_builder& c,rs_locus_round_cache& q) noexcept
    :bank{b},active{v},owns_active{own},builder{c},cache{q}{}
};

struct workspace::conditional_accumulation_batch {
  rs_part_bank_owner& bank;
  rs_conditional_chart_builder_owner& builder;
  rs_conditional_chart_builder candidate;
  rs_part_bank_owner::version* bank_candidate{};
  resident_rs_conditional_accumulation_report& report;
  rs_conditional_accumulation_trace* trace{};
  detail::conditional_bank_binding binding{};
  rs_part_family_limits limits{};
  rs_conditional_chart_update_metrics proposal_update{};
  uint64_t builder_work{},plan_work{},trace_work{},proposal_baseline_current{};
  explicit conditional_accumulation_batch(rs_part_bank_owner& b,rs_conditional_chart_builder_owner& c,
      resident_rs_conditional_accumulation_report& r,rs_conditional_accumulation_trace* t) noexcept
    :bank{b},builder{c},report{r},trace{t}{}
  ~conditional_accumulation_batch(){bank.destroy(bank_candidate);}
};
rs_conditional_accumulation_trace::rs_conditional_accumulation_trace(memory_budget& budget) noexcept
  :memory{&budget},loci{budget,true},proposals{budget,true}{}
void rs_conditional_accumulation_trace::reset() noexcept {
  loci.clear();proposals.clear();copy_bytes=capacity_bytes=charge_bytes=0;completed=false;
}
rs_local_spr_outcome workspace::create_rs_locus_search(const char* destination,rs_fold_handle source_handle,
    rs_conditional_chart_builder_handle builder_handle,rs_part_anchor_selector selector,uint64_t selected_slot,
    uint64_t seed,rs_local_spr_search_limits limits,rs_fold_handle& result,
    resident_rs_locus_search_report& report,error& err) noexcept {
  return create_rs_locus_search_selected(destination,source_handle,builder_handle,selector,selected_slot,seed,
    limits,result,report,nullptr,err);
}
rs_local_spr_outcome workspace::create_rs_locus_round(const char* destination,rs_fold_handle source_handle,
    rs_conditional_chart_builder_handle builder_handle,rs_part_anchor_selector selector,uint64_t selected_slot,
    uint64_t seed,rs_local_spr_search_limits limits,rs_fold_handle& result,
    resident_rs_locus_round_report& report,error& err) noexcept {
  report={};
  return create_rs_locus_search_selected(destination,source_handle,builder_handle,selector,selected_slot,seed,
    limits,result,report.search,&report,err);
}
rs_local_spr_outcome workspace::create_rs_locus_round_protected(const char* destination,rs_fold_handle source_handle,
    rs_conditional_chart_builder_handle builder_handle,rs_part_anchor_selector selector,uint64_t selected_slot,
    uint64_t seed,rs_local_spr_search_limits limits,rs_fold_handle& result,
    resident_rs_locus_round_report& report,error& err) noexcept {
  report={};
  return create_rs_locus_search_selected(destination,source_handle,builder_handle,selector,selected_slot,seed,
    limits,result,report.search,&report,err,true);
}
rs_local_spr_outcome workspace::create_rs_locus_search_selected(const char* destination,rs_fold_handle source_handle,
    rs_conditional_chart_builder_handle builder_handle,rs_part_anchor_selector selector,uint64_t selected_slot,uint64_t seed,
    rs_local_spr_search_limits limits,rs_fold_handle& result,resident_rs_locus_search_report& report,
    resident_rs_locus_round_report* round,error& err,bool protected_mode) noexcept {
  report={};report.source=source_handle;report.builder=builder_handle;report.slot=selected_slot;
  report.anchor_cut=report.part_cut=__UINT64_MAX__;report.anchor_leaves=selector.leaves;
  report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  timer elapsed{report.total_ns};reclaim_rs_budgets();uint32_t slot{};
  if(!graph_slot(destination,slot,err)||!valid_rs_conditional_chart_builder(builder_handle,err))
    return rs_local_spr_outcome::unavailable;
  rs_part_bank_stats checked{};auto& owner=*conditional_chart_builder_;
  if(!inspect_rs_part_bank(owner.bank,checked,err))return rs_local_spr_outcome::unavailable;
  rs_locus_round_cache cache{options_};bool owns=true;
  rs_locus_round_state state{*part_bank_,part_bank_->active,owns,owner.value,cache};
  state.bank_handle=owner.bank;state.builder_handle=builder_handle;state.source_handle=source_handle;
  state.selector=selector;state.destination=destination;state.output_slot=slot;state.public_result=&result;
  return execute_rs_locus_round(state,__UINT64_MAX__,selected_slot,seed,limits,report,round,err,protected_mode);
}

bool workspace::begin_rs_local_spr_session(const char* name,rs_fold_handle source_handle,
    rs_conditional_chart_builder_handle builder_handle,rs_part_anchor_selector selector,uint64_t slot,uint64_t seed,
    rs_local_spr_search_limits limits,rs_local_spr_session_handle& result,
    resident_rs_local_spr_session_report& report,error& err) noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  report={};report.source=source_handle;report.builder=builder_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(local_spr_session_)return fail(err,errc::invalid_graph,0,"local SPR session already exists; drop it before begin");
  uint32_t unused{};if(!graph_slot(name,unused,err,false)||!valid_rs_conditional_chart_builder(builder_handle,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto& builder=*conditional_chart_builder_;detail::conditional_bank_binding binding{};
  if(!describe_conditional_accumulation_bank(builder.bank,binding,err))return false;
  auto* previous=part_bank_->active;
  rs_conditional_chart_detail::configuration config{};
  if(!previous||!source->shares_backing(previous->carrier)||!access::builder(builder.value,config,err))
    return fail(err,errc::invalid_graph,0,"local SPR session needs the current paired BANK carrier");
  if(config.donors!=binding.donors||!selector.leaves||slot>1||source->metrics().root_union||
     !limits.starts||limits.starts>16||!limits.max_sweeps||limits.max_sweeps>64||limits.perturbations>64||
     limits.max_donors>16||!limits.local.workers||limits.local.workers>64)
    return fail(err,errc::invalid_graph,0,"local SPR session builder or selected child is invalid");
  auto& kernel=limits.local.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>binding.limits.kernel.work.max_work)kernel.work.max_work=binding.limits.kernel.work.max_work;
  if(kernel.work.max_work>config.limits.kernel.work.max_work)kernel.work.max_work=config.limits.kernel.work.max_work;
  if(kernel.max_classes>binding.limits.kernel.max_classes)kernel.max_classes=binding.limits.kernel.max_classes;
  if(kernel.max_classes>config.limits.kernel.max_classes)kernel.max_classes=config.limits.kernel.max_classes;
  if(kernel.tile_classes>binding.limits.kernel.tile_classes)kernel.tile_classes=binding.limits.kernel.tile_classes;
  if(kernel.tile_classes>config.limits.kernel.tile_classes)kernel.tile_classes=config.limits.kernel.tile_classes;
  if(limits.local.max_nodes>options_.max_search_nodes)limits.local.max_nodes=options_.max_search_nodes;
  if(!kernel.max_classes||!kernel.tile_classes||kernel.tile_classes>64||!options_.working_bytes||
     !options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"local SPR session needs positive bounded provider roles");
  // Temporary source preparation and the detached persistent roles coexist.
  uint64_t extra{},outputs{},controllers{},working{},scores{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_mul(options_.controller_bytes,3,controllers)||
     !checked_mul(options_.working_bytes,2,working)||!checked_mul(options_.score_bytes,2,scores)||
     !checked_add(outputs,controllers,extra)||!checked_add(extra,working,extra)||!checked_add(extra,scores,extra))
    return fail(err,errc::overflow,0,"local SPR source/preparation overlap reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget context_memory{options_.working_bytes},owner_memory{options_.controller_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  bool cancelled{};uint64_t work{},selector_work{},anchor{__UINT64_MAX__},part{};
  struct work_observation {uint64_t& output;const uint64_t& value;~work_observation(){output=value;}} observed_work{report.initialization_work,work};
  const auto remaining=[&]() noexcept {auto next=kernel;next.work.max_work-=work;return next;};
  const auto consume=[&](uint64_t amount) noexcept {
    return (checked_add(work,amount,work)&&work<=kernel.work.max_work)||
      fail(err,errc::overflow,0,"local SPR session preparation exceeded command WORK");
  };
  const rs_fold* roster[65]{};
  for(size_t i=0;i<=previous->donors.size();++i){
    if(!bank_work(kernel,work,cancelled,err))return false;
    roster[i]=i?previous->donors[i-1]:&previous->carrier;
    query.note_copy(sizeof(rs_fold*));
  }
  if(!access::matches_roster(builder.value,roster,previous->donors.size()+1,query,kernel,work,cancelled,err)||
     !select_part_anchor(*source,selector.leaves,&selector.descendant,kernel,anchor,work,selector_work,cancelled,false,err))return false;
  const auto* node=source->node(anchor);if(!node||node->partition_count!=1)
    return fail(err,errc::unsupported,anchor,"local SPR session anchor must be fixed binary");
  const auto* partition=source->partition(node->partitions_begin);
  if(!partition||partition->slot_count!=2)return fail(err,errc::unsupported,anchor,"local SPR session anchor needs two children");
  for(uint64_t side=0;side<2;++side){
    if(!bank_work(kernel,work,cancelled,err))return false;
    const auto* child=source->slot(partition->slots_begin+side);
    if(!child||child->alternative_count!=1)return fail(err,errc::unsupported,side,"local SPR session child must be fixed");
    if(side==slot)part=source->alternative(child->alternatives_begin);
  }
  const auto* selected=source->node(part);
  if(!selected||selected->clade.count>options_.max_search_leaves)
    return fail(err,errc::resource_limit,part,"local SPR session part exceeds the leaf limit");
  buffer<uint64_t> protected_cuts{query,true};
  if(!conditional_protected_cuts(builder.value,*source,binding,query,kernel,work,cancelled,protected_cuts,err,
      conditional_protection_policy::all_marked))return false;
  ::ogi_phylo::rs_context context{};const bool contextual=context.initialize(*source,part,context_memory,query,remaining(),report.initial_context,err);
  if(!consume(report.initial_context.work)||!contextual)return false;
  rs_local_spr prepared{};auto preparation=limits.local;preparation.kernel=remaining();
  const bool ready=prepared.initialize_protected(context,protected_cuts.data(),protected_cuts.size(),owner_memory,query,
    preparation,report.initial_preparation,err);
  if(!consume(report.initial_preparation.work)||!ready)return false;
  report.initialization_work=work;limits.local.kernel=remaining();
  return initialize_rs_local_spr_session(name,prepared,seed,limits,result,report,err);
}

rs_local_spr_outcome workspace::execute_rs_locus_round(rs_locus_round_state& state,uint64_t selected_anchor,
    uint64_t selected_slot,uint64_t seed,rs_local_spr_search_limits limits,resident_rs_locus_search_report& report,
    resident_rs_locus_round_report* round,error& err,bool protected_mode) noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  report={};report.source=state.source_handle;report.builder=state.builder_handle;report.slot=selected_slot;
  report.anchor_cut=report.part_cut=__UINT64_MAX__;report.anchor_leaves=state.selector.leaves;
  report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& bank=state.bank;auto& builder=state.builder;auto* previous=state.active;
  const bool whole=state.domain==rs_locus_search_domain::whole_locus;
  const bool compact=whole&&state.endpoint_storage==rs_locus_endpoint_storage::owned_local;
  detail::conditional_bank_binding binding{};
  if(!previous||!bank.describe(*previous,binding,err))return rs_local_spr_outcome::unavailable;
  report.bank=state.bank_handle;
  const auto* source=state.source?state.source:rs_fold_view(state.source_handle,err);
  if(!source)return rs_local_spr_outcome::unavailable;
  if(!source->shares_backing(previous->carrier)){
    fail(err,errc::invalid_graph,0,"RS local search SOURCE must be the current BANK carrier");return rs_local_spr_outcome::unavailable;}
  auto* source_budget=state.source?state.source_budget:objects_[state.source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS local source backing budget is unavailable"),rs_local_spr_outcome::unavailable;
  rs_conditional_chart_detail::configuration config{};rs_conditional_chart_metrics original{};
  if(!access::builder(builder,config,err)||!builder.inspect(original,err))return rs_local_spr_outcome::unavailable;
  bank.observe(*previous,state.bank_handle,report.before);
  report.after=report.before;report.update.update.before=report.update.update.after=original.owner;
  report.update.before_active_words=report.update.after_active_words=original.active_words;
  report.update.before_active_words_available=report.update.after_active_words_available=original.active_words_available;
  report.update.mandatory_ports=original.mandatory_ports;report.update.optional_ports=original.optional_ports;
  if(config.donors!=binding.donors||(selected_anchor==__UINT64_MAX__&&!state.selector.leaves)||(!whole&&selected_slot>1)||source->metrics().root_union||
     !limits.starts||limits.starts>16||!limits.max_sweeps||limits.max_sweeps>64||limits.perturbations>64||limits.max_donors>16||
     !limits.local.workers||limits.local.workers>64){
    fail(err,errc::invalid_graph,0,"RS local search builder, anchor or bounded start policy is invalid");return rs_local_spr_outcome::unavailable;}
  if(whole&&(binding.mode!=rs_part_bank_mode::partitioned||!state.retain_per_locus||state.retain_per_locus>16)){
    fail(err,errc::invalid_graph,0,"RS whole-locus search needs a partitioned BANK and bounded endpoint retention");
    return rs_local_spr_outcome::unavailable;
  }
  const auto source_ceiling=binding.limits.max_sources<config.limits.max_sources?
    binding.limits.max_sources:config.limits.max_sources;
  if(round&&(previous->donors.size()>=source_ceiling||previous->donors.size()>=64)){
    fail(err,errc::resource_limit,previous->donors.size(),"RS local round cannot reserve the old-carrier source slot");
    return rs_local_spr_outcome::unavailable;}
  auto& kernel=limits.local.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>binding.limits.kernel.work.max_work)kernel.work.max_work=binding.limits.kernel.work.max_work;
  if(kernel.work.max_work>config.limits.kernel.work.max_work)kernel.work.max_work=config.limits.kernel.work.max_work;
  if(kernel.max_classes>binding.limits.kernel.max_classes)kernel.max_classes=binding.limits.kernel.max_classes;
  if(kernel.max_classes>config.limits.kernel.max_classes)kernel.max_classes=config.limits.kernel.max_classes;
  if(kernel.tile_classes>binding.limits.kernel.tile_classes)kernel.tile_classes=binding.limits.kernel.tile_classes;
  if(kernel.tile_classes>config.limits.kernel.tile_classes)kernel.tile_classes=config.limits.kernel.tile_classes;
  if(limits.local.max_nodes>options_.max_search_nodes)limits.local.max_nodes=options_.max_search_nodes;
  if(!kernel.max_classes||!kernel.tile_classes||kernel.tile_classes>64||!options_.working_bytes||
     !options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS local search needs positive bounded context/owner/control/query/output roles");return rs_local_spr_outcome::unavailable;}
  uint64_t extra{},owners{},queries{};
  if(!checked_mul(options_.controller_bytes,2,owners)||!checked_mul(options_.score_bytes,2,queries)||
     !checked_add(options_.working_bytes,owners,extra)||!checked_add(extra,queries,extra)||
      !checked_add(extra,options_.output_bytes,extra)||
      (state.trajectory&&!checked_add(extra,options_.score_bytes,extra))||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS local search reservations overflow");return rs_local_spr_outcome::unavailable;}
  if(!admission(extra,false,err))return rs_local_spr_outcome::unavailable;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  report.limits=limits;report.limits.local.kernel.cancellation={};report.attempted=true;
  auto& cache=state.cache;auto& context_memory=cache.context_memory;auto& owner_memory=cache.owner_memory;
  auto& scratch=cache.scratch;auto& control=cache.control;auto& query=cache.query;
  state.seed_reused=state.context_reused=state.verification_failed=state.reserve_denied=false;
  state.local_endpoints=state.retained_endpoints=state.discarded_endpoints=0;
  state.result_value=nullptr;state.result_budget=nullptr;
  memory_budget* output{};rs_fold* value{};rs_part_bank_owner::version* staged{};
  uint64_t round_reserve{};
  const auto remaining=[&]() noexcept {
    auto next=kernel;const auto available=kernel.work.max_work-report.work;
    next.work.max_work=round_reserve<=available?available-round_reserve:0;return next;};
  const auto take=[&](uint64_t& phase) noexcept {
    auto admitted=kernel;admitted.work.max_work-=round_reserve;
    const auto before=report.work;const bool taken=bank_work(admitted,report.work,report.cancelled,err);phase+=report.work-before;return taken;};
  const auto consume=[&](uint64_t amount,uint64_t& phase) noexcept {
    return conditional_sum(phase,amount,err)&&conditional_sum(report.work,amount,err)&&
      (report.work<=kernel.work.max_work-round_reserve||fail(err,errc::overflow,0,"RS local search phase exceeded command WORK"));};
  auto outcome=rs_local_spr_outcome::unavailable;bool adopted{};uint64_t round_extra_work{};
  const auto account_round=[&]() noexcept {
    if(!round)return true;
    return (checked_add(round->mapping_work,round->rebase_work,round_extra_work)&&
      checked_add(round_extra_work,round->builder_refresh_work,round_extra_work)&&
      checked_add(round_extra_work,round->final_work,round_extra_work)&&round_extra_work<=report.work)||
      fail(err,errc::overflow,0,"RS local round phase accounting differs");
  };
  const bool committed=[&]() noexcept {
    const rs_fold* sources[65]{};
    for(size_t i=0;i<=previous->donors.size();++i){
      if(!take(report.selector_work))return false;
      sources[i]=i?previous->donors[i-1]:&previous->carrier;query.note_copy(sizeof(rs_fold*));}
    const auto match_begin=report.work;
    const bool matched=access::matches_roster(builder,sources,previous->donors.size()+1,query,kernel,report.work,report.cancelled,err);
    report.selector_work+=report.work-match_begin;if(!matched)return false;
    if(selected_anchor==__UINT64_MAX__){
      if(!select_part_anchor(*source,state.selector.leaves,&state.selector.descendant,kernel,report.anchor_cut,
           report.work,report.selector_work,report.cancelled,false,err))return false;
    }else{
      report.anchor_cut=selected_anchor;const auto* node=source->node(selected_anchor);
      if(!node||selected_anchor==source->root())return fail(err,errc::invalid_graph,selected_anchor,"RS selected trajectory anchor is unavailable");
      report.anchor_leaves=node->clade.count;
    }
    if(!take(report.selector_work))return false;
    const auto* anchor=source->node(report.anchor_cut);
    if(!anchor||anchor->partition_count!=1)return fail(err,errc::unsupported,report.anchor_cut,"RS local search anchor must be fixed binary");
    const auto* partition=source->partition(anchor->partitions_begin);
    if(!partition||partition->slot_count!=2)return fail(err,errc::unsupported,report.anchor_cut,"RS local search anchor needs two ordered children");
    for(uint64_t side=0;side<2;++side){
      if(!take(report.selector_work))return false;
      const auto* child=source->slot(partition->slots_begin+side);
      if(!child||child->alternative_count!=1)return fail(err,errc::unsupported,side,"RS local search anchor child must be fixed");
      if(!whole&&side==selected_slot)report.part_cut=source->alternative(child->alternatives_begin);}
    if(whole)report.part_cut=report.anchor_cut;
    const auto* part=source->node(report.part_cut);
    if(!part||part->clade.count>options_.max_search_leaves)return fail(err,errc::resource_limit,report.part_cut,"RS local search selected child exceeds the leaf limit");
    report.part_leaves=part->clade.count;
    auto& context=cache.context;auto& problem=cache.problem;
    buffer<uint64_t> protected_cuts{query,true};
    if(protected_mode){
      const auto before=report.work;
      const bool collected=conditional_protected_cuts(builder,*source,binding,query,kernel,
        report.work,report.cancelled,protected_cuts,err,whole?conditional_protection_policy::required_intersection:
          conditional_protection_policy::all_marked);
      report.selector_work+=report.work-before;if(!collected)return false;
    }
    auto preparation=limits.local;preparation.kernel=remaining();
    if(state.trajectory)for(size_t i=0;i<protected_cuts.size();++i)if(!take(report.preparation_work))return false;
    if(state.trajectory&&cache.matches(*source,report.part_cut,protected_cuts,preparation,protected_mode,compact)){
      report.context=cache.context_metrics;report.context.work=0;
      report.preparation=cache.preparation_metrics;report.preparation.work=0;state.context_reused=true;
      report.preparation.patterns.classification_work=report.preparation.patterns.mask_reads=report.preparation.patterns.copy_bytes=0;
      report.preparation.patterns.reused=report.preparation.patterns.prepared;
    }else{
      cache.clear();
      const bool contextual=compact?
        cache.profile.initialize(context,*source,report.part_cut,context_memory,scratch,remaining(),report.context,err):
        context.initialize(*source,report.part_cut,context_memory,scratch,remaining(),report.context,err);
      if(!consume(report.context.work,report.context_work)||!contextual)return false;
      preparation.kernel=remaining();
      const bool prepared=protected_mode?
        problem.initialize_protected(context,protected_cuts.data(),protected_cuts.size(),owner_memory,scratch,preparation,report.preparation,err):
        problem.initialize(context,owner_memory,scratch,preparation,report.preparation,err);
      if(!consume(report.preparation.work,report.preparation_work)||!prepared)return false;
      if(state.trajectory){
        if(!take(report.preparation_work)||!cache.source.share_from(*source,err))return false;
        owner_memory.note_copy(sizeof(rs_fold*));cache.cut=report.part_cut;cache.protected_mode=protected_mode;
        cache.max_nodes=preparation.max_nodes;cache.max_moves=preparation.max_moves;
        cache.max_classes=preparation.kernel.max_classes;cache.tile=preparation.kernel.tile_classes;
        cache.factor_policy=preparation.factor_invariant_patterns;
        cache.local_profile=compact;
        cache.context_metrics=report.context;cache.preparation_metrics=report.preparation;
        cache.protected_cuts=static_cast<buffer<uint64_t>&&>(protected_cuts);cache.prepared=true;
      }
    }
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    const load_options owned{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    rs_local_spr_collection endpoints{};auto search=limits;search.local.kernel=remaining();
    if(search.local.kernel.tile_classes>report.preparation.tile_classes)search.local.kernel.tile_classes=report.preparation.tile_classes;
    rs_locus_trajectory_detail::local_endpoint_selection selected_local{};
    outcome=compact?rs_locus_trajectory_detail::access::multistart_local(problem,seed,control,owned,search,endpoints,
      report.optimization,err,state.seed_witness,state.seed_reused,cache.profile,state.retain_per_locus,selected_local,&cache.execution):
      rs_locus_trajectory_detail::access::multistart(problem,seed,control,owned,search,endpoints,report.optimization,
        err,state.seed_witness,state.seed_reused,&cache.execution);
    report.attempted_rng_state=report.optimization.attempted_rng_state;
    if(!consume(report.optimization.work,report.search_work)||outcome==rs_local_spr_outcome::unavailable)return false;
    if(compact){
      round_reserve=report.optimization.round_verification_reserve;
      if(round_reserve>kernel.work.max_work-report.work)
        return fail(err,errc::resource_limit,report.work,"RS selected endpoints lost the round whole-score reserve");
    }
    // Prepare best output before staging either published domain.
    const auto* best=endpoints.best_view(err);if(!best)return false;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};if(!value->share_from(*best,err))return false;
    rs_conditional_chart_builder candidate{};
    if(!take(report.bank_work)||!access::fork(builder,candidate,err))return false;
    auto policy=binding.limits;policy.kernel=kernel;
    if(policy.max_sources>config.limits.max_sources)policy.max_sources=config.limits.max_sources;
    if(policy.max_options>config.limits.max_options)policy.max_options=config.limits.max_options;
    if(policy.max_derivations>config.limits.max_derivations)policy.max_derivations=config.limits.max_derivations;
    auto endpoint_policy=policy;if(round)--endpoint_policy.max_sources;
    // Both retained endpoints and a strict best pass this actual current
    // PLAN/BAND admission; native numerical authority never substitutes for it.
    const auto stage_endpoint=[&](const rs_fold& endpoint,rs_part_bank_owner::verified_whole objective,
        bool endpoint_row) noexcept {
      if(!take(report.bank_work))return false;
      rs_conditional_chart_update_metrics update{};
      const bool appended=access::append_candidate(candidate,endpoint,query,remaining(),update,err,&endpoint_policy);
      report.cancelled=report.cancelled||update.update.cancelled;
      if(!consume(update.update.work,report.builder_work)||!conditional_update(report.update,update,err)||!appended)return false;
      if(update.update.whole_duplicate){if(endpoint_row)++report.whole_duplicates;return true;}
      auto* base=staged?staged:previous;
      if(base->donors.size()>=64||base->donors.size()>=endpoint_policy.max_sources)return fail(err,errc::resource_limit,base->donors.size(),"RS local search BANK source ceiling reached");
      uint64_t number{};if(!checked_add(base->number,1,number))return fail(err,errc::overflow,0,"RS local search BANK version exhausted");
      if(!objective.valid)return fail(err,errc::invalid_graph,0,"RS local search endpoint has no verified objective");
      rs_part_bank_owner::version* next{};resident_rs_part_bank_report addition{};
      const bool added=bank.stage(previous->carrier,base,&endpoint,previous->cut,remaining(),query,next,addition,err,&objective,&endpoint_policy);
      report.cancelled=report.cancelled||addition.cancelled||addition.preparation.cancelled;
      if(!consume(addition.work,report.bank_work)||!added){bank.destroy(next);return false;}
      if(next->donors.size()!=base->donors.size()+1||number!=next->donors.size()+1||next->metrics.derivations<base->metrics.derivations){
        bank.destroy(next);return fail(err,errc::invalid_graph,0,"RS local search staged BANK family is inconsistent");}
      next->number=number;bank.destroy(staged);staged=next;++report.donors_staged;return true;
    };
    uint64_t ordered[16]{};rs_part_bank_owner::verified_whole objectives[16]{};
    const auto endpoint_count=endpoints.donor_count();
    if(whole){
      if(endpoint_count>16)return fail(err,errc::invalid_graph,endpoint_count,"RS whole-locus endpoint count exceeds its typed bound");
      state.local_endpoints=compact?selected_local.temporary_count:endpoint_count;
      if(compact&&selected_local.count!=endpoint_count)
        return fail(err,errc::invalid_graph,endpoint_count,"RS compact endpoint selection extent differs");
      // The temporary multistart language is complete before outer retention.
      // Order verified endpoints by whole TOTAL, then their original ordinal.
      // This never reduces the local start/endpoint allowance to an outer quota.
      for(uint64_t donor=0;donor<endpoint_count;++donor){
        if(!take(report.bank_work))return false;
        ordered[donor]=donor;
        for(uint64_t start=0;start<report.optimization.starts_finished;++start){
          if(!take(report.bank_work))return false;
          const auto& row=report.optimization.start[size_t(start)];
          const auto temporary=compact?selected_local.temporary_ordinal[donor]:donor;
          if(row.verified&&row.donor==temporary){objectives[donor]={row.score,row.ua_score,true};break;}
        }
        if(!objectives[donor].valid)return fail(err,errc::invalid_graph,donor,"RS whole-locus endpoint lacks a verified whole objective");
        for(uint64_t at=compact?0:donor;at;--at){
          if(!take(report.bank_work))return false;
          if(objectives[ordered[at-1]].total<=objectives[ordered[at]].total)break;
          const auto saved=ordered[at-1];ordered[at-1]=ordered[at];ordered[at]=saved;
        }
      }
      query.note_copy(endpoint_count*(sizeof(uint64_t)+sizeof(rs_part_bank_owner::verified_whole)));
      state.retained_endpoints=endpoint_count<state.retain_per_locus?endpoint_count:state.retain_per_locus;
      state.discarded_endpoints=state.local_endpoints-state.retained_endpoints;
    }
    const auto retained=whole?state.retained_endpoints:endpoint_count;
    for(uint64_t ordinal=0;ordinal<retained;++ordinal){
      const auto donor=whole?ordered[ordinal]:ordinal;
      const auto* endpoint=endpoints.donor_at(donor,err);if(!endpoint)return false;
      rs_part_bank_owner::verified_whole objective=whole?objectives[donor]:rs_part_bank_owner::verified_whole{};
      if(!whole)for(uint64_t start=0;start<report.optimization.starts_finished;++start){
        const auto& row=report.optimization.start[size_t(start)];
        if(row.verified&&row.donor==donor){objective={row.score,row.ua_score,true};break;}}
      if(!stage_endpoint(*endpoint,objective,true))return false;
    }
    adopted=round&&report.optimization.score<report.optimization.seed_verification.score;
    if(adopted&&!stage_endpoint(*best,{report.optimization.score,report.optimization.ua_score,true},false))return false;
    if(adopted){
      const auto mapping_begin=report.work;uint64_t new_cut=__UINT64_MAX__;
      // remap_clade meters cumulative report.work, so subtract only the held
      // round quota from its cumulative ceiling, not the already spent work.
      auto mapping_limits=kernel;mapping_limits.work.max_work-=round_reserve;
      const bool mapped=rs_context_detail::remap_clade(previous->carrier,previous->cut,*value,new_cut,
        mapping_limits,report.work,report.cancelled,err);
      round->mapping_work+=report.work-mapping_begin;
      if(!mapped)return false;
      if(new_cut==__UINT64_MAX__||new_cut==value->root())
        return fail(err,errc::unsupported,previous->cut,"RS local round adopted carrier lost the primary anchor");
      auto* base=staged?staged:previous;const rs_fold* donors[64]{};
      for(size_t i=0;i<base->donors.size();++i){
        if(!take(round->builder_refresh_work))return false;
        donors[i]=base->donors[i];query.note_copy(sizeof(rs_fold*));
      }
      if(!take(round->builder_refresh_work))return false;
      donors[base->donors.size()]=&previous->carrier;query.note_copy(sizeof(rs_fold*));
      // Remap every marked anchor before cold carrier-dependent preparation.
      rs_conditional_chart_metrics old_plan{};
      if(whole&&!candidate.inspect(old_plan,err))return false;
      if(whole)round->marked_ports_before=old_plan.owner.ports;
      const rs_conditional_chart_detail::rebase_retirement_observer retirement{
        &state,[](void* context,uint64_t port,const rs_fold& old,uint64_t cut) noexcept {
          const auto& value=*static_cast<rs_locus_round_state*>(context);
          if(value.observer&&value.observer->retire_optional)
            value.observer->retire_optional(value.observer->context,value.locus_ordinal,port,old,cut);
        }};
      const bool compiled=access::rebase_candidate(candidate,*value,donors,base->donors.size()+1,query,
        remaining(),round->builder_refresh,round->marked_ports,err,&policy,
        whole?rs_conditional_chart_detail::rebase_plan_policy::retire_missing_optional:
          rs_conditional_chart_detail::rebase_plan_policy::preserve_all,
        whole?&round->optional_ports_retired:nullptr,whole?&retirement:nullptr);
      if(whole&&compiled)round->marked_ports_after=round->marked_ports;
      report.cancelled=report.cancelled||round->builder_refresh.update.cancelled;
      if(!consume(round->builder_refresh.update.work,round->builder_refresh_work)||!compiled)return false;
      rs_part_bank_owner::version* rebased{};resident_rs_part_bank_report refreshed{};
      const rs_part_bank_owner::verified_whole old_objective{
        report.optimization.seed_verification.score,report.optimization.seed_verification.ua_score,true};
      const bool prepared=bank.stage(*value,base,&previous->carrier,new_cut,remaining(),query,rebased,refreshed,err,&old_objective,&policy);
      round->rebase_preparation=refreshed.preparation;
      report.cancelled=report.cancelled||refreshed.cancelled||refreshed.preparation.cancelled;
      if(!consume(refreshed.work,round->rebase_work)||!prepared){bank.destroy(rebased);return false;}
      if(rebased->metrics.derivations!=base->metrics.derivations||
         rebased->metrics.context.identity_total!=report.optimization.score||
         rebased->metrics.context.baseline_ua!=report.optimization.ua_score||
         !checked_add(rebased->donors.size(),1,rebased->number)){
        bank.destroy(rebased);return fail(err,errc::invalid_graph,0,"RS local round cold preparation changed domain or whole authority");}
      bank.destroy(staged);staged=rebased;round->rebased_cut=new_cut;
    }
    if(round){
      round_reserve=0;
      const bool verified=value->score({kernel.work.max_work-report.work},round->final_verification,err,&query);
      if(!consume(round->final_verification.work,round->final_work)||!verified){state.verification_failed=true;return false;}
      if(round->final_verification.score!=report.optimization.score||round->final_verification.ua_score!=report.optimization.ua_score)
        return fail(err,errc::invalid_graph,0,"RS local round final whole TOTAL/UA differs");
    }
    if(!take(report.bank_work))return false;
    rs_conditional_chart_metrics candidate_metrics{};if(!candidate.inspect(candidate_metrics,err))return false;
    auto* selected=staged?staged:previous;
    const auto additions=report.donors_staged+uint64_t(adopted);
    if(selected->number!=binding.version+additions||candidate_metrics.owner.version!=config.number+additions||
       selected->donors.size()!=binding.donors+additions||candidate_metrics.owner.donors!=selected->donors.size())
      return fail(err,errc::invalid_graph,0,"RS local search staged BANK/builder rosters diverge");
    if(adopted){
      report.update.update.after=candidate_metrics.owner;report.update.after_active_words=candidate_metrics.active_words;
      report.update.after_active_words_available=candidate_metrics.active_words_available;
    }
    if(!take(report.bank_work)||!account_round())return false;
    if(state.trajectory&&(!round||report.work>state.available_work||
        round->final_verification.work>state.available_work-report.work)){
      state.reserve_denied=true;
      return fail(err,errc::resource_limit,report.work,"RS trajectory cannot reserve fresh final verification");
    }
    // One nonfallible boundary. Trajectories exchange only their private pair.
    if(staged){state.active=staged;staged=state.owns_active?previous:nullptr;state.owns_active=true;}
    access::exchange(builder,candidate);
    auto* selected_budget=value->shares_backing(*source)?source_budget:output;
    if(state.destination){
      auto& object=objects_[state.output_slot];memcpy(object.name,state.destination,strlen(state.destination)+1);
      object.fold=value;object.private_budget=selected_budget;object.kind=object_kind::rs_fold;object.load_number=0;
      *state.public_result={state.output_slot,object.generation,this};report.result=*state.public_result;
    }else{state.result_value=value;state.result_budget=selected_budget;}
    value=nullptr;
    report.published=report.domains_committed=true;report.donors_published=report.donors_staged;
    if(round){round->adopted=round->context_rebuilt=round->plan_remapped=round->old_carrier_retained=adopted;
      round->logical_sources_added=additions;}
    report.next_rng_state=report.optimization.next_rng_state;err={};return true;
  }();
  bank.destroy(staged);if(value){value->~rs_fold();memory_->deallocate(value);}
  if(!state.trajectory)cache.clear();
  report.context_owner=budget_metrics(context_memory);report.owner=budget_metrics(owner_memory);report.scratch=budget_metrics(scratch);
  report.control=budget_metrics(control);report.query=budget_metrics(query);report.bank_controller=budget_metrics(bank.controller);
  report.domain=budget_metrics(conditional_chart_builder_->domain->budget);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||report.context.cancelled||report.preparation.cancelled||report.optimization.cancelled;
  if(!committed){
    report.update.update.after=report.update.update.before;report.update.after_active_words=report.update.before_active_words;
    report.update.after_active_words_available=report.update.before_active_words_available;
    report.update.update.completed=false;
    report.update.update.changed=report.update.update.source_added=report.update.update.domain_grew=false;
    report.next_rng_state=seed;report.donors_published=0;}
  if(round){
    if(!committed)(void)account_round();
    round->work=report.work;
    if(round_extra_work<=report.work)report.work-=round_extra_work;
    if(!committed){
      round->rebased_cut=__UINT64_MAX__;round->marked_ports=0;
      if(round->rebase_preparation.prepared)withdraw_bank_preparation(round->rebase_preparation,err,report.cancelled);
      auto& refresh=round->builder_refresh;
      refresh.update.after=refresh.update.before;refresh.after_active_words=refresh.before_active_words;
      refresh.after_active_words_available=refresh.before_active_words_available;
      refresh.update.completed=refresh.update.changed=refresh.update.source_added=refresh.update.domain_grew=false;
      round->final_verification.completed=false;
    }
  }
  bank.observe(*state.active,state.bank_handle,report.after);reclaim_rs_budgets();
  return committed?outcome:rs_local_spr_outcome::unavailable;
}

rs_local_spr_outcome workspace::create_rs_locus_trajectory(const char* destination,
    rs_conditional_chart_builder_handle builder_handle,uint64_t seed,rs_locus_trajectory_limits limits,
    rs_fold_handle& result,resident_rs_locus_trajectory_report& report,error& err) noexcept {
  return create_rs_locus_trajectory_observed(destination,builder_handle,seed,limits,result,report,err,nullptr);
}
rs_local_spr_outcome workspace::create_rs_locus_trajectory_observed(const char* destination,
    rs_conditional_chart_builder_handle builder_handle,uint64_t seed,rs_locus_trajectory_limits limits,
    rs_fold_handle& result,resident_rs_locus_trajectory_report& report,error& err,
    const rs_locus_trajectory_observer* observer) noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  using stop=rs_locus_trajectory_stop;
  report={};err={};report.builder=builder_handle;report.limits=limits;
  const bool whole=limits.domain==rs_locus_search_domain::whole_locus;
  report.initial_rng_state=report.attempted_rng_state=report.private_rng_state=report.next_rng_state=seed;
  timer elapsed{report.total_ns};reclaim_rs_budgets();uint32_t output_slot{};
  const auto unavailable=[&](stop reason) noexcept {
    report.outcome=rs_local_spr_outcome::unavailable;report.stop=reason;report.stop_error=err;
    report.next_rng_state=seed;return report.outcome;
  };
  if(!graph_slot(destination,output_slot,err)||!valid_rs_conditional_chart_builder(builder_handle,err))
    return unavailable(stop::invalid);
  char name[64]{};memcpy(name,destination,strlen(destination)+1);
  auto& builder=*conditional_chart_builder_;report.bank=builder.bank;
  detail::conditional_bank_binding binding{};
  if(!describe_conditional_accumulation_bank(builder.bank,binding,err))return unavailable(stop::invalid);
  auto& bank=*part_bank_;auto* const original=bank.active;
  if(!rs_fold_backing_budget(original->carrier,err))return unavailable(stop::invalid);
  bank.observe(*original,builder.bank,report.before);report.after=report.before;
  rs_conditional_chart_detail::configuration config{};
  if(!access::builder(builder.value,config,err))return unavailable(stop::invalid);
  if(!limits.max_loci||limits.max_loci>16||!limits.search.starts||limits.search.starts>16||
      !limits.search.max_sweeps||limits.search.max_sweeps>64||limits.search.perturbations>64||
      limits.search.max_donors>16||!limits.search.local.workers||limits.search.local.workers>64||
      config.donors!=binding.donors||original->carrier.metrics().root_union){
    fail(err,errc::invalid_graph,0,"RS locus trajectory needs a current fixed pair and bounded locus/start policy");
    return unavailable(stop::invalid);
  }
  if(limits.domain!=rs_locus_search_domain::child_slot&&!whole){
    fail(err,errc::invalid_graph,0,"RS locus trajectory domain is invalid");return unavailable(stop::invalid);
  }
  if(limits.experiment!=rs_locus_experiment_kind::legacy||
     (limits.endpoint_storage!=rs_locus_endpoint_storage::eager_whole&&
      limits.endpoint_storage!=rs_locus_endpoint_storage::owned_local)||
     (!whole&&limits.endpoint_storage!=rs_locus_endpoint_storage::eager_whole)){
    fail(err,errc::invalid_graph,0,"RS trajectory endpoint storage policy is invalid for this domain");
    return unavailable(stop::invalid);
  }
  if(whole&&(binding.mode!=rs_part_bank_mode::partitioned||limits.whole.min_leaves<3||
      limits.whole.min_leaves>limits.whole.max_leaves||!limits.whole.retain_per_locus||
      limits.whole.retain_per_locus>16)){
    fail(err,errc::invalid_graph,0,"RS whole trajectory needs a partitioned BANK, ordered whole-clade band and bounded retention");
    return unavailable(stop::invalid);
  }
  auto& kernel=limits.search.local.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>binding.limits.kernel.work.max_work)kernel.work.max_work=binding.limits.kernel.work.max_work;
  if(kernel.work.max_work>config.limits.kernel.work.max_work)kernel.work.max_work=config.limits.kernel.work.max_work;
  if(kernel.max_classes>binding.limits.kernel.max_classes)kernel.max_classes=binding.limits.kernel.max_classes;
  if(kernel.max_classes>config.limits.kernel.max_classes)kernel.max_classes=config.limits.kernel.max_classes;
  if(kernel.tile_classes>binding.limits.kernel.tile_classes)kernel.tile_classes=binding.limits.kernel.tile_classes;
  if(kernel.tile_classes>config.limits.kernel.tile_classes)kernel.tile_classes=config.limits.kernel.tile_classes;
  if(limits.search.local.max_nodes>options_.max_search_nodes)limits.search.local.max_nodes=options_.max_search_nodes;
  report.limits=limits;report.limits.search.local.kernel.cancellation={};
  if(!kernel.max_classes||!kernel.tile_classes||kernel.tile_classes>64||!options_.max_search_leaves||
      !options_.working_bytes||!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes||
      original->carrier.observations().class_count()>kernel.max_classes){
    fail(err,errc::resource_limit,0,"RS locus trajectory complete class domain or private roles exceed the policy");
    return unavailable(stop::local_limit);
  }
  uint64_t owners{},queries{},extra{};
  if(!checked_mul(options_.controller_bytes,2,owners)||!checked_mul(options_.score_bytes,3,queries)||
      !checked_add(options_.working_bytes,owners,extra)||!checked_add(extra,queries,extra)||
      !checked_add(extra,options_.output_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS locus trajectory role reservations overflow");return unavailable(stop::invalid);
  }
  if(!admission(extra,false,err))return unavailable(stop::local_limit);
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget index_memory{options_.score_bytes};rs_locus_round_cache cache{options_};
  rs_locus_selection_index index{index_memory};rs_fold index_basis;
  buffer<uint64_t> history_members{index_memory,true};
  struct member_range {size_t begin{},count{};};member_range history[16]{};
  size_t history_count{};
  rs_locus_trajectory_detail::seed_witness witness{};rs_conditional_chart_builder candidate{};
  auto* active=original;bool owns_active{},index_ready{};rs_fold* publication{};memory_budget* output_budget{};
  uint64_t private_donors{};
  rs_locus_round_state state{bank,active,owns_active,candidate,cache};
  state.bank_handle=builder.bank;state.builder_handle=builder_handle;state.trajectory=true;
  state.domain=limits.domain;state.retain_per_locus=limits.whole.retain_per_locus;
  state.endpoint_storage=limits.endpoint_storage;
  state.observer=observer;
  const auto reset_fold=[](rs_fold& value) noexcept {value.~rs_fold();::new(static_cast<void*>(&value)) rs_fold{};};
  const auto reset_index=[&]() noexcept {
    index.~rs_locus_selection_index();::new(static_cast<void*>(&index)) rs_locus_selection_index{index_memory};
    reset_fold(index_basis);index_ready=false;
  };
  const auto remaining=[&](bool reserve) noexcept {
    auto next=kernel;next.work.max_work=kernel.work.max_work-report.work;
    if(reserve)next.work.max_work=next.work.max_work>=report.final_reserve?
      next.work.max_work-report.final_reserve:0;
    return next;
  };
  const auto consume=[&](uint64_t amount,uint64_t& phase) noexcept {
    if(amount>kernel.work.max_work-report.work)
      return fail(err,errc::overflow,report.work,"RS locus trajectory delegate exceeded remaining WORK");
    return conditional_sum(phase,amount,err)&&conditional_sum(report.work,amount,err);
  };
  const auto take=[&](uint64_t& phase) noexcept {
    auto admitted=kernel;admitted.work.max_work-=report.final_reserve;
    const auto before=report.work;const bool taken=bank_work(admitted,report.work,report.cancelled,err);
    phase+=report.work-before;return taken;
  };
  const auto cancelled=[&]() noexcept {
    if(!cancellation.stop_requested())return false;
    report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS locus trajectory cancelled before publication");return true;
  };
  const auto resource_stop=[&]() noexcept {
    return report.work<=kernel.work.max_work&&report.final_reserve>=kernel.work.max_work-report.work?
      stop::work_limit:stop::local_limit;
  };
  bool published{};
  const bool completed=[&]() noexcept {
    if(cancelled())return false;
    if(whole){
      // Prepare the complete bounded per-request history before drawing.
      // Canonical logical ranks keep their exact full-name meaning across
      // compatible emitted carriers; revisions change form IDs, not ranks.
      auto max_members=limits.whole.max_leaves;
      if(max_members>options_.max_search_leaves)max_members=options_.max_search_leaves;
      const auto node_members=limits.search.local.max_nodes/2+limits.search.local.max_nodes%2;
      if(max_members>node_members)max_members=node_members;
      uint64_t count{};
      if(!checked_mul(max_members,limits.max_loci,count)||count>__SIZE_MAX__/sizeof(uint64_t))
        return fail(err,errc::overflow,0,"RS whole trajectory member history extent overflows");
      if(!take(report.index_work)||!history_members.reserve(size_t(count),err))return false;
    }
    // Admit the final wrapper and the two fixed publication charges before any
    // draw. No destination slot or public pair is changed by this preparation.
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    publication=::new(allocation) rs_fold{};
    if(!take(report.publication_work)||!take(report.publication_work)||!access::fork(builder.value,candidate,err))return false;
    const rs_fold* roster[65]{};
    for(size_t i=0;i<=original->donors.size();++i){
      if(!take(report.index_work))return false;
      roster[i]=i?original->donors[i-1]:&original->carrier;cache.query.note_copy(sizeof(rs_fold*));
    }
    {const auto before=report.work;
      const bool matched=access::matches_roster(candidate,roster,original->donors.size()+1,cache.query,kernel,
        report.work,report.cancelled,err);
      report.index_work+=report.work-before;if(!matched)return false;
    }
    const bool verified=original->carrier.score({kernel.work.max_work-report.work},report.seed_verification,err,&cache.scratch);
    if(!consume(report.seed_verification.work,report.seed_work)||!verified||cancelled())return false;
    if(!take(report.index_work)||!witness.source.share_from(original->carrier,err))return false;
    index_memory.note_copy(sizeof(rs_fold*)+sizeof(rs_score_metrics));
    witness.verification=report.seed_verification;report.final_reserve=report.seed_verification.work;
    report.score=report.seed_verification.score;report.ua_score=report.seed_verification.ua_score;
    if(report.final_reserve>kernel.work.max_work-report.work){
      fail(err,errc::resource_limit,report.work,"RS locus trajectory cannot reserve its final whole verification");
      report.stop=stop::final_verification;return false;
    }
    report.outcome=rs_local_spr_outcome::retained_incomplete;report.stop=stop::locus_limit;
    const auto source_ceiling=binding.limits.max_sources<config.limits.max_sources?
      binding.limits.max_sources:config.limits.max_sources;
    for(uint64_t ordinal=0;ordinal<limits.max_loci;++ordinal){
      if(cancelled())return false;
      if(report.moves_scored>=limits.search.local.max_trials){report.stop=stop::trial_limit;break;}
      // Zero is the held native seed-only endpoint policy, not an early stop.
      if(!whole&&limits.search.max_donors&&report.donors_staged>=limits.search.max_donors){report.stop=stop::donor_limit;break;}
      if(active->donors.size()>=source_ceiling||active->donors.size()>=64){report.stop=stop::source_limit;break;}
      if(whole){
        const auto selected=limits.whole.retain_per_locus<limits.search.max_donors?
          limits.whole.retain_per_locus:limits.search.max_donors;
        const auto ceiling=source_ceiling<64?source_ceiling:64;
        // Admit retained endpoints plus the possible old carrier, never the
        // entire temporary ten-start endpoint language, before doing search.
        if(selected+1>ceiling-active->donors.size()){report.stop=stop::source_limit;break;}
      }
      if(!remaining(true).work.max_work){report.stop=stop::work_limit;break;}
      auto& row=report.locus[size_t(report.loci_attempted++)];const auto step_begin=report.work;
      const auto index_begin=report.index_work;
      struct row_account {
        rs_locus_trajectory_locus_metrics& value;const resident_rs_locus_trajectory_report& aggregate;
        uint64_t work_begin,index_begin;
        ~row_account(){value.work=aggregate.work-work_begin;value.index_work=aggregate.index_work-index_begin;}
      } row_cost{row,report,step_begin,index_begin};
      row.ordinal=ordinal;row.attempted=true;row.initial_rng_state=row.attempted_rng_state=row.next_rng_state=report.private_rng_state;
      row.bank_before=row.bank_after=active->number;
      rs_conditional_chart_detail::configuration current{};
      if(!take(report.index_work)){
        if(cancelled())return false;
        report.stop=stop::work_limit;report.stop_error=err;break;
      }
      if(!access::builder(candidate,current,err))return false;
      row.builder_before=row.builder_after=current.number;
      if(!index_ready){
        ++report.index_rebuilds;rs_locus_selection_index_metrics preparation{};
        const bool prepared=whole?
          index.initialize_whole(active->carrier,limits.whole.min_leaves,limits.whole.max_leaves,
            options_.max_search_leaves,limits.search.local.max_nodes,remaining(true),preparation,err):
          index.initialize_canonical(active->carrier,current.band.min_leaves,current.band.max_leaves,
            options_.max_search_leaves,limits.search.local.max_nodes,remaining(true),preparation,err);
        if(!consume(preparation.work,report.index_work))return false;
        if(!prepared){
          if(cancelled()||err.code!=errc::resource_limit)return false;
          report.stop=resource_stop();report.stop_error=err;break;
        }
        if(!take(report.index_work)||!index_basis.share_from(active->carrier,err))return false;
        index_memory.note_copy(sizeof(rs_fold*));
        index_ready=true;
      }
      uint64_t rng=report.private_rng_state;
      rs_locus_member_view used[16]{};
      if(whole)for(size_t i=0;i<history_count;++i)
        used[i]={history_members.data()+history[i].begin,history[i].count};
      const bool selected=whole?index.select_unseen(rng,used,history_count,remaining(true),row.selection,err):
        index.select_pair(rng,row.slot,remaining(true),row.selection,err);
      report.attempted_rng_state=row.attempted_rng_state=rng;
      if(!consume(row.selection.work,report.selector_work))return false;
      if(!selected){
        if(cancelled()||err.code!=errc::resource_limit)return false;
        report.stop=resource_stop();report.stop_error=err;break;
      }
      if(row.selection.no_eligible){
        row.no_eligible=true;row.outcome=rs_local_spr_outcome::complete;
        report.no_eligible=true;report.stop=stop::no_eligible;report.outcome=rs_local_spr_outcome::complete;break;
      }
      if(!take(report.index_work)){
        if(cancelled())return false;
        report.stop=resource_stop();report.stop_error=err;break;
      }
      auto members=active->carrier.begin_clade(row.selection.selected_cut);
      if(!active->carrier.next_clade(members,row.anchor_min_leaf))
        return fail(err,errc::invalid_graph,row.selection.selected_cut,"RS trajectory selected anchor has no canonical member");
      member_range pending_members{};
      if(whole){
        if(row.selection.part_leaves>__SIZE_MAX__-history_members.size())
          return fail(err,errc::overflow,0,"RS whole trajectory member history size overflows");
        pending_members={history_members.size(),size_t(row.selection.part_leaves)};
        const auto before=index_memory.tracked_copy_bytes();
        if(!history_members.resize(pending_members.begin+pending_members.count,err)){
          if(cancelled()||err.code!=errc::resource_limit)return false;
          report.stop=resource_stop();report.stop_error=err;break;
        }
        if(index_memory.tracked_copy_bytes()!=before)
          return fail(err,errc::invalid_graph,0,"RS whole trajectory grew beneath its reserved member history");
        auto cursor=active->carrier.begin_clade(row.selection.selected_cut);
        for(size_t i=0;i<pending_members.count;++i){
          if(!take(report.index_work))return false;
          if(!active->carrier.next_clade(cursor,history_members[pending_members.begin+i]))
            return fail(err,errc::invalid_graph,row.selection.selected_cut,"RS whole trajectory selected member count differs");
        }
        if(!take(report.index_work))return false;
        uint64_t extra_member{};
        if(active->carrier.next_clade(cursor,extra_member))
          return fail(err,errc::invalid_graph,row.selection.selected_cut,"RS whole trajectory selected member extent differs");
        index_memory.note_copy(pending_members.count*sizeof(uint64_t));
      }
      state.source=&active->carrier;state.source_budget=rs_fold_backing_budget(*state.source,err);
      if(!state.source_budget)return fail(err,errc::invalid_graph,0,"RS trajectory carrier backing provider is unavailable");
      state.seed_witness=&witness;state.available_work=kernel.work.max_work-report.work;
      state.locus_ordinal=ordinal;
      state.seed_reused=state.context_reused=state.verification_failed=state.reserve_denied=false;
      state.result_value=nullptr;state.result_budget=nullptr;
      auto child=limits.search;child.local.kernel=remaining(true);
      child.local.max_trials-=report.moves_scored;
      if(!whole)child.max_donors-=report.donors_staged;
      resident_rs_locus_round_report local{};
      const auto outcome=execute_rs_locus_round(state,row.selection.selected_cut,row.slot,rng,child,local.search,&local,err,true);
      row.outcome=outcome;row.local_stop=local.search.optimization.stop;
      row.execution=local.search.optimization.execution;
      row.patterns=local.search.preparation.patterns;
      row.round_work=local.work;row.context_work=local.search.context_work;row.preparation_work=local.search.preparation_work;
      row.search_work=local.search.search_work;row.bank_work=local.search.bank_work;row.builder_work=local.search.builder_work;
      row.mapping_work=local.mapping_work;row.rebase_work=local.rebase_work;row.refresh_work=local.builder_refresh_work;
      row.verification_work=local.final_work;row.moves_scored=local.search.optimization.moves_scored;
      row.starts_finished=local.search.optimization.starts_finished;row.donors_staged=local.search.donors_staged;
      if(whole){
        const auto& search=local.search.optimization;
        row.starts_attempted=search.starts_attempted;row.start_duplicates=search.start_duplicates;
        row.endpoint_duplicates=search.endpoint_duplicates;row.strict_steps=search.strict_steps;
        row.local_endpoints=state.local_endpoints;row.retained_endpoints=state.retained_endpoints;
        row.discarded_endpoints=state.discarded_endpoints;
        row.marked_ports_before=local.marked_ports_before;row.marked_ports_after=local.marked_ports_after;
        row.optional_ports_retired=local.optional_ports_retired;
      }
      row.logical_sources_added=local.logical_sources_added;row.score=local.search.optimization.score;row.ua_score=local.search.optimization.ua_score;
      row.seed_reused=state.seed_reused;row.context_reused=state.context_reused;
      row.no_eligible=local.search.optimization.no_eligible;
      row.attempted_rng_state=local.search.attempted_rng_state;report.attempted_rng_state=row.attempted_rng_state;
      report.cancelled=report.cancelled||local.search.cancelled;
      if(local.search.reserved_bytes>report.reserved_bytes)report.reserved_bytes=local.search.reserved_bytes;
      if(!consume(local.work,report.locus_work)||!conditional_sum(report.moves_scored,row.moves_scored,err)||
          !conditional_sum(report.donors_staged,row.donors_staged,err))return false;
      if(outcome==rs_local_spr_outcome::unavailable){
        if(state.verification_failed){report.stop=stop::final_verification;return false;}
        if(cancelled()||err.code!=errc::resource_limit)return false;
        report.stop=state.reserve_denied?stop::work_limit:resource_stop();report.stop_error=err;break;
      }
      if(!state.result_value||!local.final_verification.completed||!state.result_value->shares_backing(active->carrier))
        return fail(err,errc::invalid_graph,ordinal,"RS trajectory completed locus does not pin its actual verified carrier");
      reset_fold(witness.source);
      if(!witness.source.share_from(active->carrier,err))return false;
      cache.control.note_copy(sizeof(rs_fold*)+sizeof(rs_score_metrics));
      witness.verification=local.final_verification;report.final_reserve=local.final_verification.work;
      output_budget=state.result_budget;
      state.result_value->~rs_fold();memory_->deallocate(state.result_value);state.result_value=nullptr;
      row.committed=true;row.completed=outcome==rs_local_spr_outcome::complete;row.adopted=local.adopted;
      row.bank_after=active->number;
      if(!access::builder(candidate,current,err))return false;
      row.builder_after=current.number;row.next_rng_state=local.search.next_rng_state;
      if(whole)history[history_count++]=pending_members;
      report.private_rng_state=row.next_rng_state;report.score=local.final_verification.score;report.ua_score=local.final_verification.ua_score;
      if(!conditional_sum(private_donors,row.donors_staged,err))return false;
      ++report.loci_committed;if(row.completed)++report.loci_completed;
      if(row.adopted)++report.adoptions_staged;
      if(row.seed_reused)++report.seed_reuses;
      if(row.context_reused)++report.context_reuses;
      // index_basis still pins exactly the carrier whose IDs selected this
      // locus. Adoption changed active only; the old immutable index/basis is
      // retired below, after the synchronous observer has returned.
      if(observer&&observer->observe)observer->observe(observer->context,ordinal,index_basis,local);
      if(!index_basis.shares_backing(active->carrier)){reset_index();cache.clear();}
      if(outcome==rs_local_spr_outcome::retained_incomplete){
        report.stop_error=local.search.optimization.stop_error;
        switch(local.search.optimization.stop){
          case rs_local_spr_search_stop::trial_limit:report.stop=stop::trial_limit;break;
          case rs_local_spr_search_stop::donor_limit:report.stop=stop::donor_limit;break;
          case rs_local_spr_search_stop::cancelled:
            report.cancelled=true;err=local.search.optimization.stop_error;
            if(err.code==errc::none)fail(err,errc::resource_limit,report.work,"RS trajectory local search cancelled");
            return false;
          case rs_local_spr_search_stop::invalid:return fail(err,errc::invalid_graph,ordinal,"RS trajectory local result is invalid");
          case rs_local_spr_search_stop::resource_limit:report.stop=resource_stop();break;
          default:report.stop=stop::local_limit;break;
        }
        break;
      }
    }
    report.requested_prefix_completed=report.loci_completed==limits.max_loci;
    if(cancelled())return false;
    // Retire local numerical/index pins before the one required final fresh
    // whole verification. No cancellation/error path can bypass this gate.
    reset_index();cache.clear();err={};
    output_budget=rs_fold_backing_budget(active->carrier,err);
    if(!output_budget||!publication->share_from(active->carrier,err))return false;
    const bool final=publication->score({kernel.work.max_work-report.work},report.final_verification,err,&cache.scratch);
    if(!consume(report.final_verification.work,report.final_work)||!final){report.stop=stop::final_verification;return false;}
    if(report.final_verification.work!=report.final_reserve||report.final_verification.score!=witness.verification.score||
        report.final_verification.ua_score!=witness.verification.ua_score){
      report.stop=stop::final_verification;
      return fail(err,errc::invalid_graph,0,"RS trajectory fresh final whole score or exact reserve differs");
    }
    if(cancelled())return false;
    uint64_t phase_sum{};
    const uint64_t phases[]{report.seed_work,report.index_work,report.selector_work,report.locus_work,
      report.final_work,report.publication_work};
    for(const auto phase:phases)if(!checked_add(phase_sum,phase,phase_sum))
      return fail(err,errc::overflow,0,"RS trajectory phase sum overflows");
    if(phase_sum!=report.work)return fail(err,errc::invalid_graph,0,"RS trajectory phase sum differs from actual WORK");
    // Every fallible allocation, numerical check and charge has completed.
    // Existing accumulation metadata is untouched; changed versions naturally
    // stale its old basis. Paused owners keep their immutable old-domain pins.
    if(owns_active){auto* retired=bank.active;bank.active=active;active=retired;}
    else active=nullptr;
    owns_active=active!=nullptr;access::exchange(builder.value,candidate);
    auto& object=objects_[output_slot];memcpy(object.name,name,strlen(name)+1);
    object.fold=publication;object.private_budget=output_budget;object.kind=object_kind::rs_fold;object.load_number=0;
    result={output_slot,object.generation,this};report.result=result;publication=nullptr;
    report.published=report.domains_committed=published=true;report.loci_published=report.loci_committed;
    report.donors_published=private_donors;report.adoptions_published=report.adoptions_staged;
    report.next_rng_state=report.private_rng_state;err={};return true;
  }();
  if(state.result_value){state.result_value->~rs_fold();memory_->deallocate(state.result_value);state.result_value=nullptr;}
  if(publication){publication->~rs_fold();memory_->deallocate(publication);}
  reset_index();cache.clear();reset_fold(witness.source);
  history_members=buffer<uint64_t>{index_memory,true};
  candidate.~rs_conditional_chart_builder();::new(static_cast<void*>(&candidate)) rs_conditional_chart_builder{};
  if(owns_active)bank.destroy(active);
  report.index=budget_metrics(index_memory);report.context_owner=budget_metrics(cache.context_memory);
  report.owner=budget_metrics(cache.owner_memory);report.scratch=budget_metrics(cache.scratch);report.control=budget_metrics(cache.control);
  report.query=budget_metrics(cache.query);report.bank_controller=budget_metrics(bank.controller);report.domain=budget_metrics(builder.domain->budget);
  // Providers are main or linked holders. Cleanup releases allocations, not
  // holders; reclaim below follows this post-retirement budget observation.
  if(output_budget)report.output=budget_metrics(*output_budget);
  bank.observe(*bank.active,builder.bank,report.after);reclaim_rs_budgets();
  if(!completed||!published){
    report.cancelled=report.cancelled||cancellation.stop_requested();
    if(report.cancelled)report.stop=stop::cancelled;
    else if(report.stop!=stop::final_verification)report.stop=err.code==errc::resource_limit?resource_stop():stop::invalid;
    return unavailable(report.stop);
  }
  return report.outcome;
}


bool workspace::describe_conditional_accumulation_bank(rs_part_bank_handle handle,
    detail::conditional_bank_binding& value,error& err) const noexcept {
  rs_part_bank_stats checked{};if(!inspect_rs_part_bank(handle,checked,err))return false;
  return part_bank_->describe(*part_bank_->active,value,err);
}
bool workspace::inspect_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle handle,
    rs_conditional_accumulation_info& output,error& err) const noexcept {
  if(!valid_rs_conditional_chart_builder(handle,err))return false;
  const auto& owner=*conditional_chart_builder_;rs_conditional_chart_metrics metrics{};
  if(!owner.value.inspect(metrics,err))return false;
  rs_conditional_accumulation_info value{};value.builder=handle;value.bank=owner.bank;value.stream=owner.accumulation;
  value.current_builder_version=metrics.owner.version;
  if(part_bank_&&owner.bank.owner==this&&owner.bank.generation==part_bank_generation_&&part_bank_->active)
    value.current_bank_version=part_bank_->active->number;
  value.current=value.stream.configured&&value.current_bank_version==value.stream.basis_bank_version&&
    value.current_builder_version==value.stream.basis_builder_version;
  output=value;return true;
}
bool workspace::begin_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle handle,
    uint64_t seed,uint64_t draws,rs_chart_band band,rs_context_limits request,
    resident_rs_conditional_accumulation_report& report,error& err) noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  if(!valid_rs_conditional_chart_builder(handle,err))return false;
  auto& owner=*conditional_chart_builder_;
  if(owner.accumulation.configured)return fail(err,errc::invalid_graph,0,"conditional accumulation is already configured");
  if(!draws||draws>64||!band.min_leaves||band.min_leaves>band.max_leaves||!request.max_classes||!request.tile_classes)
    return fail(err,errc::invalid_graph,0,"conditional accumulation needs positive band/classes/tile and draws1..64");
  detail::conditional_bank_binding binding{};if(!describe_conditional_accumulation_bank(owner.bank,binding,err))return false;
  rs_conditional_chart_detail::configuration config{};if(!access::builder(owner.value,config,err))return false;
  if(config.donors!=binding.donors)return fail(err,errc::invalid_graph,0,"conditional accumulation BANK roster count differs");
  if(!options_.score_bytes||!options_.output_bytes)return fail(err,errc::resource_limit,0,"conditional accumulation needs query and proposal budgets");
  uint64_t reservation{};
  if(!checked_add(reserved_bytes(),options_.score_bytes,reservation))
    return fail(err,errc::overflow,0,"conditional accumulation QUERY reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  auto effective=request;clamp_stream_kernel(effective,options_,binding.limits);
  if(effective.work.max_work>config.limits.kernel.work.max_work)effective.work=config.limits.kernel.work;
  if(effective.max_classes>config.limits.kernel.max_classes)effective.max_classes=config.limits.kernel.max_classes;
  if(effective.tile_classes>config.limits.kernel.tile_classes)effective.tile_classes=config.limits.kernel.tile_classes;
  if(!effective.max_classes||!effective.tile_classes)
    return fail(err,errc::invalid_graph,0,"conditional accumulation effective classes and tile must be positive");
  report={};report.builder=handle;report.bank=owner.bank;report.requested_work=request.work.max_work;
  report.reserved_bytes=reservation;
  report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  report.effective_work=effective.work.max_work;report.attempted=true;timer elapsed{report.total_ns};
  (void)inspect_rs_conditional_chart_accumulation(handle,report.before,err);report.after=report.before;
  memory_budget query{options_.score_bytes};ogi::stop_source cancellation{};
  const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{request.cancellation,stop},workspace_stop{options_.cancellation,stop};effective.cancellation=cancellation.get_token();
  const auto failed=[&]() noexcept {
    report.stop_error=err;report.status=err.code==errc::resource_limit?rs_status::incomplete:rs_status::invalid;
    report.stop=report.cancelled?rs_conditional_accumulation_stop::cancelled:
      err.code==errc::resource_limit?rs_conditional_accumulation_stop::resource_limit:rs_conditional_accumulation_stop::invalid;
    return false;
  };
  const bool completed=[&]() noexcept {
  if(!bank_work(effective,report.work,report.cancelled,err))return failed();
  report.control_work=report.work;
  if(part_bank_->active->carrier.observations().class_count()>effective.max_classes){
    fail(err,errc::resource_limit,report.work,"conditional accumulation complete class domain exceeds its cap");return failed();}
  const rs_fold* sources[65]{};const auto roster_start=report.work;
  for(size_t i=0;i<=part_bank_->active->donors.size();++i){
    if(!bank_work(effective,report.work,report.cancelled,err)){report.plan_work+=report.work-roster_start;return failed();}
    sources[i]=i?part_bank_->active->donors[i-1]:&part_bank_->active->carrier;query.note_copy(sizeof(rs_fold*));
  }
  report.plan_work+=report.work-roster_start;
  const auto before=report.work;
  const bool matched=access::matches_roster(owner.value,sources,size_t(binding.donors+1),query,effective,report.work,report.cancelled,err);
  report.plan_work+=report.work-before;if(!matched)return failed();
  const auto source_cap=binding.limits.max_sources<config.limits.max_sources?binding.limits.max_sources:config.limits.max_sources;
  const auto option_cap=binding.limits.max_options<config.limits.max_options?binding.limits.max_options:config.limits.max_options;
  const auto derivation_cap=binding.limits.max_derivations<config.limits.max_derivations?binding.limits.max_derivations:config.limits.max_derivations;
  if(binding.donors>source_cap||part_bank_->active->metrics.derivations>derivation_cap||
     part_bank_->active->metrics.slot_options[0]>option_cap||part_bank_->active->metrics.slot_options[1]>option_cap){
    fail(err,errc::resource_limit,report.work,"conditional accumulation caps undercut the current primary family");return failed();}
  {const auto start=report.work;rs_conditional_chart_metrics metrics{};
    if(!owner.value.inspect(metrics,err))return failed();
    for(uint64_t p=0;p<metrics.owner.ports;++p){
      if(!bank_work(effective,report.work,report.cancelled,err)){report.plan_work+=report.work-start;return failed();}
      rs_conditional_port_metrics row{};if(!owner.value.inspect_port(p,row,err))return failed();
      if(row.local_selectors>derivation_cap){fail(err,errc::resource_limit,p,"conditional accumulation selector cap undercuts its builder");report.plan_work+=report.work-start;return failed();}
      for(uint64_t q=0;q<row.partitions;++q){
        if(!bank_work(effective,report.work,report.cancelled,err)){report.plan_work+=report.work-start;return failed();}
        rs_conditional_partition_metrics part{};if(!owner.value.inspect_partition(p,q,part,err))return failed();
        if(part.slot_contexts[0]>option_cap||part.slot_contexts[1]>option_cap){
          fail(err,errc::resource_limit,p,"conditional accumulation option cap undercuts its builder");report.plan_work+=report.work-start;return failed();}
      }
    }
    report.plan_work+=report.work-start;}
  {buffer<uint64_t> cuts{query,true};const auto start=report.work;
    const bool protected_ok=conditional_protected_cuts(owner.value,*sources[0],binding,query,effective,report.work,report.cancelled,cuts,err);
    report.plan_work+=report.work-start;if(!protected_ok)return failed();}
  const auto finish=report.work;
  if(!bank_work(effective,report.work,report.cancelled,err))return failed();
  report.control_work+=report.work-finish;
  rs_conditional_accumulation_state next{};next.initial_rng_state=next.next_rng_state=seed;next.draws_per_locus=draws;
  next.min_leaves=band.min_leaves;next.max_leaves=band.max_leaves;
  next.initial_bank_version=next.basis_bank_version=binding.version;
  next.initial_builder_version=next.basis_builder_version=config.number;
  next.max_work=effective.work.max_work;next.work=report.work;next.max_classes=effective.max_classes;next.tile_classes=effective.tile_classes;
  next.max_sources=source_cap;next.max_options=option_cap;next.max_derivations=derivation_cap;
  next.bank_controller_limit_bytes=binding.controller_limit;next.domain_limit_bytes=owner.domain->budget.limit();
  next.query_limit_bytes=options_.score_bytes;next.proposal_output_limit_bytes=options_.output_bytes;
  next.control_work=report.control_work;next.plan_work=report.plan_work;next.configured=true;
  report.after=report.before;report.after.stream=next;report.after.current=true;
  report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=seed;
  report.status=rs_status::complete;report.stop=rs_conditional_accumulation_stop::initialized;
  report.completed=report.stream_committed=true;owner.accumulation=next;err={};return true;
  }();
  // Observe both outcomes after all operation-owned QUERY temporaries retire.
  report.query=budget_metrics(query);report.domain=budget_metrics(owner.domain->budget);report.controller=budget_metrics(part_bank_->controller);
  report.copied_bytes=query.tracked_copy_bytes();
  return completed;
}

struct workspace::rs_spr_session_owner {
  char name[64]{};
  rs_fold_handle source{};
  memory_budget* source_budget{};
  memory_budget query;
  rs_spr_session value;
  explicit rs_spr_session_owner(uint64_t bytes) noexcept:query{bytes}{}
};
const char* workspace::rs_spr_session_name() const noexcept {return spr_session_?spr_session_->name:nullptr;}
uint64_t workspace::rs_spr_session_reserved_bytes() const noexcept {return spr_session_?spr_session_->query.limit():0;}
uint64_t workspace::rs_spr_session_owned_bytes() const noexcept {return spr_session_?spr_session_->query.current():0;}
uint64_t workspace::rs_spr_session_peak_bytes() const noexcept {return spr_session_?spr_session_->query.peak():0;}
void workspace::clear_rs_spr_session() noexcept {
  if(spr_session_){spr_session_->~rs_spr_session_owner();memory_->deallocate(spr_session_);spr_session_=nullptr;}
  if(spr_session_generation_!=__UINT64_MAX__)++spr_session_generation_;
  reclaim_rs_budgets();
}
bool workspace::valid_rs_spr_session(rs_spr_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&spr_session_&&handle.generation==spr_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS SPR session handle");
}
bool workspace::lookup_rs_spr_session(const char* name,rs_spr_session_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS SPR session name");
  if(!spr_session_||strcmp(spr_session_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS SPR session");
  result={spr_session_generation_,this};return true;
}
bool workspace::describe_rs_spr_session(resident_rs_spr_session_report& result,error& err) const noexcept {
  resident_rs_spr_session_report observed{};
  if(!spr_session_->value.inspect(observed.progress,err))return false;
  observed.session={spr_session_generation_,this};observed.source=spr_session_->source;
  const auto source=observed.source;
  observed.source_current=source.owner==this&&source.slot<16&&objects_[source.slot].fold&&
    objects_[source.slot].generation==source.generation;
  observed.query=budget_metrics(spr_session_->query);observed.reserved_bytes=reserved_bytes();
  result=observed;return true;
}
bool workspace::inspect_rs_spr_session(rs_spr_session_handle handle,resident_rs_spr_session_report& report,error& err) const noexcept {
  return valid_rs_spr_session(handle,err)&&describe_rs_spr_session(report,err);
}
bool workspace::begin_rs_spr_session(const char* name,rs_fold_handle source_handle,rs_spr_limits limits,
    rs_spr_session_handle& result,resident_rs_spr_session_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"RS SPR session already exists; drop it before begin");
  if(spr_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS SPR session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS SPR source has no backing budget holder");
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS SPR session needs a positive query limit");
  if(!admission(options_.score_bytes,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop};ogi::stop_callback workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();
  auto* allocation=memory_->allocate(sizeof(rs_spr_session_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_spr_session_owner{options_.score_bytes};
  owner->source=source_handle;owner->source_budget=source_budget;memcpy(owner->name,name,strlen(name)+1);
  report.attempted=true;
  if(!owner->value.begin(*source,owner->query,limits,report.progress,err)){
    report.query=budget_metrics(owner->query);owner->~rs_spr_session_owner();memory_->deallocate(owner);
    report.query.current_bytes=0;reclaim_rs_budgets();return false;
  }
  spr_session_=owner;const auto progress=report.progress;
  if(!describe_rs_spr_session(report,err))return false;
  report.progress=progress;report.attempted=true;result={spr_session_generation_,this};return true;
}
bool workspace::advance_rs_spr_session(rs_spr_session_handle handle,uint64_t batches,
    resident_rs_spr_session_report& report,error& err) noexcept {
  if(!valid_rs_spr_session(handle,err))return false;
  resident_rs_spr_session_report observed{};const auto start=clock_ns();
  if(!spr_session_->value.inspect(observed.progress,err))return false;
  if(batches&&observed.progress.phase!=rs_spr_session_phase::paused&&observed.progress.phase!=rs_spr_session_phase::scanned)
    return fail(err,errc::invalid_graph,0,"RS SPR session is terminal, not resumable");
  const bool advanced=spr_session_->value.advance(batches,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;
  error ignored{};if(describe_rs_spr_session(observed,ignored)){observed.progress=progress;observed.attempted=batches!=0;}
  observed.total_ns=clock_ns()-start;report=observed;err=cause;return advanced;
}
bool workspace::advance_rs_spr_session_parallel(rs_spr_session_handle handle,uint64_t quota,uint32_t workers,
    resident_rs_spr_parallel_report& report,error& err) noexcept {
  if(!valid_rs_spr_session(handle,err))return false;
  if(!workers||workers>64)return fail(err,errc::malformed,0,"RS SPR workers must be in 1..64");
  rs_spr_session_metrics before{};if(!spr_session_->value.inspect(before,err))return false;
  if(quota&&before.phase!=rs_spr_session_phase::paused&&before.phase!=rs_spr_session_phase::scanned)
    return fail(err,errc::invalid_graph,0,"RS SPR session is terminal, not resumable");
  report={};timer elapsed{report.execution.total_ns};report.execution.attempted=true;
  report.execution.workers_requested=workers;
  const auto serial=[&](bool fallback) noexcept {
    sampling_executor unused;const auto started=clock_ns();
    const bool advanced=spr_session_->value.advance_parallel(quota,unused,{1,options_.score_bytes},
      report.session.progress,report.execution,err,options_.cancellation);
    const auto cause=err;const auto progress=report.session.progress;error ignored{};
    if(describe_rs_spr_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=quota!=0;}
    report.session.total_ns=clock_ns()-started;report.execution.workers_requested=workers;
    report.execution.serial_fallback=fallback;err=cause;return advanced;
  };
  if(workers==1||!quota||before.phase==rs_spr_session_phase::scanned)return serial(false);
  memory_budget controller{options_.controller_bytes};sampling_batch_options options{};
  options.memory=&controller;options.workers=workers;options.aggregate_owned_bytes=options_.aggregate_bytes;
  options.cancellation=options_.cancellation;
  sampling_executor_plan plan{};if(!sampling_executor::requirements(workers,options,plan,err))return false;
  error nofit{};
  if(plan.owned_bytes>controller.limit()||!admission(controller.limit(),false,nofit))return serial(true);
  sampling_executor executor;if(!executor.initialize(workers,options,err))return false;
  const auto started=clock_ns();
  const bool advanced=spr_session_->value.advance_parallel(quota,executor,{workers,options_.score_bytes},
    report.session.progress,report.execution,err,options_.cancellation);
  const auto cause=err;const auto progress=report.session.progress;error ignored{};
  if(describe_rs_spr_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=true;}
  report.session.total_ns=clock_ns()-started;report.execution.runtime_control_bytes=plan.owned_bytes;
  report.execution.runtime_stack_bytes=plan.runtime.stack_bytes;err=cause;return advanced;
}
bool workspace::finish_rs_spr_session(const char* destination,rs_spr_session_handle handle,rs_fold_handle& result,
    resident_rs_spr_session_report& report,error& err) noexcept {
  if(!valid_rs_spr_session(handle,err))return false;
  rs_spr_session_metrics current{};if(!spr_session_->value.inspect(current,err))return false;
  if(current.phase==rs_spr_session_phase::finished||current.stop==rs_spr_session_stop::invalid)
    return fail(err,errc::invalid_graph,0,"RS SPR session cannot be finished");
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS SPR finish needs a positive output limit");
  if(!admission(options_.output_bytes,false,err))return false;
  resident_rs_spr_session_report observed{};const auto start=clock_ns();
  auto* allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!allocation)return false;
  auto* holder=::new(allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;
  auto* value_allocation=memory_->allocate(sizeof(rs_fold),err);
  if(!value_allocation){reclaim_rs_budgets();return false;}
  auto* value=::new(value_allocation) rs_fold{};
  const load_options output{.memory=&holder->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  const bool published=spr_session_->value.finish(*value,output,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;
  error ignored{};(void)describe_rs_spr_session(observed,ignored);observed.progress=progress;observed.attempted=true;
  observed.output=budget_metrics(holder->budget);
  if(!published){value->~rs_fold();memory_->deallocate(value);reclaim_rs_budgets();observed.output.current_bytes=0;
    observed.total_ns=clock_ns()-start;report=observed;err=cause;return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;
  // A complete identity result is newly materialized too. Only the incomplete
  // shared seed leaves the fresh output budget empty.
  object.private_budget=holder->budget.current()?&holder->budget:spr_session_->source_budget;
  object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};observed.result=result;observed.published=true;
  observed.total_ns=clock_ns()-start;report=observed;
  reclaim_rs_budgets();return true;
}
bool workspace::drop_rs_spr_session(rs_spr_session_handle handle,error& err) noexcept {
  if(!valid_rs_spr_session(handle,err))return false;
  clear_rs_spr_session();return true;
}
bool workspace::checkpoint_rs_spr_session(rs_spr_session_handle handle,const char* path,rs_spr_persistence_limits limits,
    resident_rs_spr_persistence_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};
  if(!valid_rs_spr_session(handle,err))return false;
  report.session=handle;report.source=spr_session_->source;
  resident_rs_spr_session_report current{};if(!describe_rs_spr_session(current,err))return false;
  report.source_current=current.source_current;report.query=current.query;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS SPR persistence needs a positive IO budget");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS SPR checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const bool saved=spr_session_->value.checkpoint(path,io,limits,report.persistence,err);
  report.io=budget_metrics(io);report.query=budget_metrics(spr_session_->query);report.published=saved;return saved;
}
bool workspace::restore_rs_spr_session(const char* name,rs_fold_handle source_handle,const char* path,
    rs_spr_persistence_limits limits,rs_spr_session_handle& result,resident_rs_spr_persistence_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"RS SPR session already exists; drop it before restore");
  if(spr_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS SPR session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS SPR restore source has no backing budget holder");
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS SPR restore needs positive query and IO budgets");
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS SPR restore needs a nonempty file path");
  struct stat archive{};
  if(::stat(path,&archive))return fail(err,errc::io,0,"cannot inspect RS SPR restore archive");
  if(!S_ISREG(archive.st_mode)||archive.st_size<0)
    return fail(err,errc::malformed,0,"RS SPR restore needs a regular plain archive");
  const auto input_bytes=uint64_t(archive.st_size);
  if(input_bytes>limits.max_bytes)return fail(err,errc::resource_limit,input_bytes,"RS SPR archive byte limit reached");
  // Reserve actual file pages, not the input cap. The native descriptor's
  // fstat must fit this tightened bound before mmap, so growth after stat
  // cannot exceed the reservation. The file remains unchanged during restore.
  limits.max_bytes=input_bytes;
  uint64_t extra{};
  if(!checked_mul(options_.score_bytes,2,extra)||!checked_add(extra,input_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS SPR restore input/query/IO reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget io{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();
  auto* allocation=memory_->allocate(sizeof(rs_spr_session_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_spr_session_owner{options_.score_bytes};
  owner->source=source_handle;owner->source_budget=source_budget;memcpy(owner->name,name,strlen(name)+1);
  report.attempted=true;
  bool restored=owner->value.restore(*source,path,owner->query,io,limits,report.persistence,err);
  if(restored){
    const auto& frozen=report.persistence.search_limits;
    if(frozen.work.max_work>options_.max_node_site_work||frozen.max_classes>options_.max_active_sites||frozen.tile_classes>options_.tile_sites){
      restored=false;report.persistence.completed=report.persistence.restored=false;
      report.persistence.session={};
      fail(err,errc::resource_limit,0,"RS SPR restored search exceeds current workspace limits");
    }
  }
  report.io=budget_metrics(io);report.query=budget_metrics(owner->query);
  if(!restored){owner->~rs_spr_session_owner();memory_->deallocate(owner);report.query.current_bytes=0;reclaim_rs_budgets();return false;}
  spr_session_=owner;result={spr_session_generation_,this};report.session=result;
  report.source_current=true;report.published=true;return true;
}

struct workspace::rs_descent_session_owner {
  char name[64]{};
  rs_fold_handle source{};
  memory_budget* source_budget{};
  rs_budget_holder* primary{};
  rs_budget_holder* alternate{};
  memory_budget query;
  rs_spr_descent_session value;
  explicit rs_descent_session_owner(uint64_t bytes) noexcept:query{bytes}{}
};
const char* workspace::rs_descent_session_name() const noexcept {return descent_session_?descent_session_->name:nullptr;}
uint64_t workspace::rs_descent_session_reserved_bytes() const noexcept {return descent_session_?descent_session_->query.limit():0;}
uint64_t workspace::rs_descent_session_owned_bytes() const noexcept {return descent_session_?descent_session_->query.current():0;}
uint64_t workspace::rs_descent_session_peak_bytes() const noexcept {return descent_session_?descent_session_->query.peak():0;}
void workspace::clear_rs_descent_session() noexcept {
  if(descent_session_){
    auto* owner=descent_session_;descent_session_=nullptr;
    owner->~rs_descent_session_owner();memory_->deallocate(owner);
  }
  if(descent_session_generation_!=__UINT64_MAX__)++descent_session_generation_;
  reclaim_rs_budgets();
}
bool workspace::valid_rs_descent_session(rs_descent_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&descent_session_&&handle.generation==descent_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS descent session handle");
}
bool workspace::lookup_rs_descent_session(const char* name,rs_descent_session_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS descent session name");
  if(!descent_session_||strcmp(descent_session_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS descent session");
  result={descent_session_generation_,this};return true;
}
bool workspace::describe_rs_descent_session(resident_rs_descent_session_report& result,error& err) const noexcept {
  if(!descent_session_)return fail(err,errc::invalid_graph,0,"RS descent session is unavailable");
  resident_rs_descent_session_report observed{};const auto& owner=*descent_session_;
  if(!owner.value.inspect(observed.progress,err))return false;
  observed.session={descent_session_generation_,this};observed.source=owner.source;
  const auto source=observed.source;
  observed.source_current=source.owner==this&&source.slot<16&&objects_[source.slot].fold&&
    objects_[source.slot].generation==source.generation;
  observed.query=budget_metrics(owner.query);observed.output=budget_metrics(owner.primary->budget);
  observed.alternate=budget_metrics(owner.alternate->budget);observed.reserved_bytes=reserved_bytes();
  result=observed;return true;
}
bool workspace::inspect_rs_descent_session(rs_descent_session_handle handle,
    resident_rs_descent_session_report& report,error& err) const noexcept {
  return valid_rs_descent_session(handle,err)&&describe_rs_descent_session(report,err);
}
bool workspace::begin_rs_descent_session(const char* name,rs_fold_handle source_handle,rs_spr_descent_limits limits,
    rs_descent_session_handle& result,resident_rs_descent_session_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"an RS SPR controller already exists; drop it before begin");
  if(descent_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS descent session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS descent source has no backing budget holder");
  if(!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS descent needs positive query and two output limits");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.score_bytes,extra))
    return fail(err,errc::overflow,0,"RS descent reservation overflows");
  if(!admission(extra,false,err))return false;
  if(limits.sweep.work.max_work>options_.max_node_site_work)limits.sweep.work.max_work=options_.max_node_site_work;
  if(limits.sweep.max_classes>options_.max_active_sites)limits.sweep.max_classes=options_.max_active_sites;
  if(limits.sweep.tile_classes>options_.tile_sites)limits.sweep.tile_classes=options_.tile_sites;
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);
  if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_descent_session_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_descent_session_owner{options_.score_bytes};
  owner->source=source_handle;owner->source_budget=source_budget;owner->primary=primary;owner->alternate=alternate;
  memcpy(owner->name,name,strlen(name)+1);
  const load_options output{.memory=&primary->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.sweep.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.sweep.cancellation=cancellation.get_token();report.attempted=true;
  if(!owner->value.begin(*source,output,alternate->budget,owner->query,limits,report.progress,err)){
    report.query=budget_metrics(owner->query);report.output=budget_metrics(primary->budget);
    report.alternate=budget_metrics(alternate->budget);
    owner->~rs_descent_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.query.current_bytes=report.output.current_bytes=report.alternate.current_bytes=0;return false;
  }
  descent_session_=owner;const auto progress=report.progress;
  if(!describe_rs_descent_session(report,err))return false;
  report.progress=progress;report.attempted=true;result={descent_session_generation_,this};return true;
}
bool workspace::advance_rs_descent_session(rs_descent_session_handle handle,uint64_t batches,
    resident_rs_descent_session_report& report,error& err) noexcept {
  if(!valid_rs_descent_session(handle,err))return false;
  rs_spr_descent_session_metrics current{};if(!descent_session_->value.inspect(current,err))return false;
  if(batches&&current.phase!=rs_spr_descent_session_phase::paused&&current.phase!=rs_spr_descent_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"RS descent session is terminal, not resumable");
  resident_rs_descent_session_report observed{};const auto start=clock_ns();
  const bool advanced=descent_session_->value.advance(batches,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  if(describe_rs_descent_session(observed,ignored)){observed.progress=progress;observed.attempted=batches!=0;}
  observed.total_ns=clock_ns()-start;report=observed;err=cause;return advanced;
}
bool workspace::advance_rs_descent_session_parallel(rs_descent_session_handle handle,uint64_t quota,uint32_t workers,
    resident_rs_descent_parallel_report& report,error& err) noexcept {
  if(!valid_rs_descent_session(handle,err))return false;
  if(!workers||workers>64)return fail(err,errc::malformed,0,"RS SPR workers must be in 1..64");
  rs_spr_descent_session_metrics before{};if(!descent_session_->value.inspect(before,err))return false;
  if(quota&&before.phase!=rs_spr_descent_session_phase::paused&&before.phase!=rs_spr_descent_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"RS descent session is terminal, not resumable");
  report={};timer elapsed{report.execution.total_ns};report.execution.attempted=true;
  report.execution.workers_requested=workers;
  const auto serial=[&](bool fallback) noexcept {
    sampling_executor unused;const auto started=clock_ns();
    const bool advanced=descent_session_->value.advance_parallel(quota,unused,{1,options_.score_bytes},
      report.session.progress,report.execution,err,options_.cancellation);
    const auto cause=err;const auto progress=report.session.progress;error ignored{};
    if(describe_rs_descent_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=quota!=0;}
    report.session.total_ns=clock_ns()-started;report.execution.workers_requested=workers;
    report.execution.serial_fallback=fallback;err=cause;return advanced;
  };
  if(workers==1||!quota||before.phase==rs_spr_descent_session_phase::complete)return serial(false);
  memory_budget controller{options_.controller_bytes};sampling_batch_options options{};
  options.memory=&controller;options.workers=workers;options.aggregate_owned_bytes=options_.aggregate_bytes;
  options.cancellation=options_.cancellation;
  sampling_executor_plan plan{};if(!sampling_executor::requirements(workers,options,plan,err))return false;
  error nofit{};
  if(plan.owned_bytes>controller.limit()||!admission(controller.limit(),false,nofit))return serial(true);
  sampling_executor executor;if(!executor.initialize(workers,options,err))return false;
  const auto started=clock_ns();
  const bool advanced=descent_session_->value.advance_parallel(quota,executor,{workers,options_.score_bytes},
    report.session.progress,report.execution,err,options_.cancellation);
  const auto cause=err;const auto progress=report.session.progress;error ignored{};
  if(describe_rs_descent_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=true;}
  report.session.total_ns=clock_ns()-started;report.execution.runtime_control_bytes=plan.owned_bytes;
  report.execution.runtime_stack_bytes=plan.runtime.stack_bytes;err=cause;return advanced;
}
bool workspace::finish_rs_descent_session(const char* destination,rs_descent_session_handle handle,
    rs_fold_handle& result,resident_rs_descent_session_report& report,error& err) noexcept {
  if(!valid_rs_descent_session(handle,err))return false;
  rs_spr_descent_session_metrics current{};if(!descent_session_->value.inspect(current,err))return false;
  if(current.phase==rs_spr_descent_session_phase::finished||current.descent.stop==rs_spr_descent_stop::invalid)
    return fail(err,errc::invalid_graph,0,"RS descent session cannot be finished");
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
  auto* value=::new(allocation) rs_fold{};resident_rs_descent_session_report observed{};const auto start=clock_ns();
  const bool published=descent_session_->value.finish(*value,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  (void)describe_rs_descent_session(observed,ignored);observed.progress=progress;observed.attempted=true;
  if(!published){value->~rs_fold();memory_->deallocate(value);observed.total_ns=clock_ns()-start;
    report=observed;err=cause;return false;}
  const auto role=progress.descent.retained_budget;
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;
  object.private_budget=role==1?&descent_session_->primary->budget:
    role==2?&descent_session_->alternate->budget:descent_session_->source_budget;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};
  observed.result=result;observed.published=true;observed.total_ns=clock_ns()-start;report=observed;
  reclaim_rs_budgets();return true;
}
bool workspace::drop_rs_descent_session(rs_descent_session_handle handle,error& err) noexcept {
  if(!valid_rs_descent_session(handle,err))return false;
  clear_rs_descent_session();return true;
}
bool workspace::checkpoint_rs_descent_session(rs_descent_session_handle handle,const char* path,
    rs_spr_persistence_limits limits,resident_rs_descent_persistence_report& report,error& err) const noexcept {
  report={};timer elapsed{report.total_ns};if(!valid_rs_descent_session(handle,err))return false;
  resident_rs_descent_session_report current{};if(!describe_rs_descent_session(current,err))return false;
  report.session=handle;report.source=current.source;report.source_current=current.source_current;
  report.query=current.query;report.output=current.output;report.alternate=current.alternate;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS descent checkpoint needs positive IO limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS descent checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  memory_budget io{options_.score_bytes};ogi::stop_source cancellation{};
  const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const bool saved=descent_session_->value.checkpoint(path,io,limits,report.persistence,err);
  report.io=budget_metrics(io);report.query=budget_metrics(descent_session_->query);report.published=saved;return saved;
}
bool workspace::restore_rs_descent_session(const char* name,rs_fold_handle source_handle,const char* path,
    rs_spr_persistence_limits limits,rs_descent_session_handle& result,
    resident_rs_descent_persistence_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"an RS SPR controller already exists; drop it before restore");
  if(descent_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS descent session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS descent restore basis has no backing budget holder");
  if(!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS descent restore needs positive query, IO and output limits");
  uint64_t outputs{},queries{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_mul(options_.score_bytes,2,queries)||
     !checked_add(outputs,queries,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS descent restore reservation overflows");
  if(!admission(extra,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);
  if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_descent_session_owner),err);
  if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_descent_session_owner{options_.score_bytes};
  owner->source=source_handle;owner->source_budget=source_budget;owner->primary=primary;owner->alternate=alternate;
  memcpy(owner->name,name,strlen(name)+1);memory_budget io{options_.score_bytes};
  const load_options output{.memory=&primary->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  bool restored=owner->value.restore(*source,path,output,alternate->budget,owner->query,io,limits,report.persistence,err);
  if(restored){
    const auto& frozen=report.persistence.search_limits.sweep;
    if(frozen.work.max_work>options_.max_node_site_work||frozen.max_classes>options_.max_active_sites||
       frozen.tile_classes>options_.tile_sites){
      restored=false;report.persistence.storage.completed=report.persistence.storage.restored=false;
      report.persistence.session={};fail(err,errc::resource_limit,0,"RS descent restored search exceeds current workspace limits");
    }
  }
  report.io=budget_metrics(io);report.query=budget_metrics(owner->query);
  report.output=budget_metrics(primary->budget);report.alternate=budget_metrics(alternate->budget);
  if(!restored){owner->~rs_descent_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.query.current_bytes=report.output.current_bytes=report.alternate.current_bytes=0;return false;}
  descent_session_=owner;result={descent_session_generation_,this};report.session=result;
  report.source_current=true;report.published=true;return true;
}

struct workspace::rs_chart_session_owner {
  char name[64]{};
  rs_part_bank_handle bank{};
  rs_budget_holder* primary{};
  rs_budget_holder* alternate{};
  rs_chart_session_limits limits{};
  rs_chart_band band{};
  memory_budget domain,query;
  rs_chart_session value;
  rs_chart_session_owner(uint64_t domain_bytes,uint64_t query_bytes) noexcept:domain{domain_bytes},query{query_bytes}{}
};
bool workspace::copy_rs_chart_builder_sources(rs_part_bank_handle bank,const rs_fold** out,size_t capacity,
    size_t& count,error& err) const noexcept {
  rs_part_bank_stats checked{};if(!inspect_rs_part_bank(bank,checked,err))return false;
  const auto& active=*part_bank_->active;const auto needed=active.donors.size()+1;
  if(!out||needed>capacity)return fail(err,errc::resource_limit,needed,"retained chart source roster does not fit");
  out[0]=&active.carrier;for(size_t i=0;i<active.donors.size();++i)out[i+1]=active.donors[i];
  count=needed;return true;
}
bool workspace::clamp_rs_chart_builder_source_limits(rs_part_bank_handle bank,rs_part_family_limits& limits,error& err) const noexcept {
  rs_part_bank_stats checked{};if(!inspect_rs_part_bank(bank,checked,err))return false;
  const auto& ceiling=part_bank_->limits;clamp_bank_kernel(limits.kernel,options_);
  if(limits.kernel.work.max_work>ceiling.kernel.work.max_work)limits.kernel.work=ceiling.kernel.work;
  if(limits.kernel.max_classes>ceiling.kernel.max_classes)limits.kernel.max_classes=ceiling.kernel.max_classes;
  if(limits.kernel.tile_classes>ceiling.kernel.tile_classes)limits.kernel.tile_classes=ceiling.kernel.tile_classes;
  if(limits.max_sources>ceiling.max_sources)limits.max_sources=ceiling.max_sources;
  if(limits.max_options>ceiling.max_options)limits.max_options=ceiling.max_options;
  if(limits.max_derivations>ceiling.max_derivations)limits.max_derivations=ceiling.max_derivations;
  return true;
}
bool workspace::begin_rs_chart_builder_search_impl(const char* name,const rs_chart_builder& builder,rs_part_bank_handle bank,
    rs_chart_band band,rs_chart_session_limits limits,rs_chart_session_handle& result,
    resident_rs_chart_session_report& report,rs_chart_builder_search_metrics& binding,error& err) noexcept {
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)
    return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before begin");
  if(chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS chart session needs positive private budgets");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.controller_bytes,extra)||
     !checked_add(extra,options_.score_bytes,extra))return fail(err,errc::overflow,0,"retained chart search reservation overflows");
  if(!admission(extra,false,err))return false;
  report={};report.bank=bank;report.attempted=true;timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_chart_session_owner),err);if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->bank=bank;owner->primary=primary;owner->alternate=alternate;owner->band=band;owner->limits=limits;
  owner->limits.family.kernel.cancellation={};memcpy(owner->name,name,strlen(name)+1);
  const load_options output{.memory=&primary->budget,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.family.kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.family.kernel.cancellation=cancellation.get_token();
  const bool begun=builder.begin_search(owner->value,output,alternate->budget,owner->domain,owner->query,limits,binding,err);
  report.progress=binding.session;report.domain=budget_metrics(owner->domain);report.query=budget_metrics(owner->query);
  report.output=budget_metrics(primary->budget);report.alternate=budget_metrics(alternate->budget);
  uint64_t reservation{};const bool reserved=checked_add(reserved_bytes(),owner->domain.limit(),reservation)&&
    checked_add(reservation,owner->query.limit(),reservation);
  if(!begun||!reserved){
    if(!reserved)fail(err,errc::overflow,0,"retained chart search live reservation overflows");
    owner->~rs_chart_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.domain.current_bytes=report.query.current_bytes=report.output.current_bytes=report.alternate.current_bytes=0;return false;
  }
  report.session={chart_session_generation_,this};report.bank_current=bank.owner==this&&part_bank_&&bank.generation==part_bank_generation_;
  report.limits=owner->limits;report.band=band;report.reserved_bytes=reservation;
  chart_session_=owner;result=report.session;return true;
}
const char* workspace::rs_chart_session_name() const noexcept {return chart_session_?chart_session_->name:rs_conditional_chart_session_name();}
uint64_t workspace::rs_chart_session_reserved_bytes() const noexcept {
  uint64_t result{};return !chart_session_?rs_conditional_chart_session_reserved_bytes():checked_add(chart_session_->domain.limit(),chart_session_->query.limit(),result)?result:__UINT64_MAX__;
}
uint64_t workspace::rs_chart_session_owned_bytes() const noexcept {
  uint64_t result{};return !chart_session_?rs_conditional_chart_session_owned_bytes():checked_add(chart_session_->domain.current(),chart_session_->query.current(),result)?result:__UINT64_MAX__;
}
uint64_t workspace::rs_chart_session_peak_bytes() const noexcept {
  uint64_t result{};return !chart_session_?rs_conditional_chart_session_peak_bytes():checked_add(chart_session_->domain.peak(),chart_session_->query.peak(),result)?result:__UINT64_MAX__;
}
bool workspace::rs_chart_session_uses_budget(const memory_budget* budget) const noexcept {
  return rs_conditional_chart_session_uses_budget(budget)||(chart_session_&&(budget==&chart_session_->primary->budget||budget==&chart_session_->alternate->budget));
}
void workspace::clear_rs_chart_session() noexcept {
  if(conditional_chart_session_){clear_rs_conditional_chart_session();return;}
  if(chart_session_){auto* owner=chart_session_;chart_session_=nullptr;owner->~rs_chart_session_owner();memory_->deallocate(owner);}
  if(chart_session_generation_!=__UINT64_MAX__)++chart_session_generation_;
  reclaim_rs_budgets();
}
bool workspace::valid_rs_chart_session(rs_chart_session_handle handle,error& err) const noexcept {
  return (handle.owner==this&&chart_session_&&handle.generation==chart_session_generation_)||
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS chart session handle");
}
bool workspace::lookup_rs_chart_session(const char* name,rs_chart_session_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS chart session name");
  if(!chart_session_||strcmp(chart_session_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS chart session");
  result={chart_session_generation_,this};return true;
}
bool workspace::describe_rs_chart_session(resident_rs_chart_session_report& result,error& err) const noexcept {
  if(!chart_session_)return fail(err,errc::invalid_graph,0,"RS chart session is unavailable");
  resident_rs_chart_session_report observed{};const auto& owner=*chart_session_;
  if(!owner.value.inspect(observed.progress,err))return false;
  observed.session={chart_session_generation_,this};observed.bank=owner.bank;
  observed.bank_current=owner.bank.owner==this&&part_bank_&&owner.bank.generation==part_bank_generation_;
  observed.limits=owner.limits;observed.band=owner.band;
  observed.domain=budget_metrics(owner.domain);observed.query=budget_metrics(owner.query);
  observed.output=budget_metrics(owner.primary->budget);observed.alternate=budget_metrics(owner.alternate->budget);
  observed.reserved_bytes=reserved_bytes();result=observed;return true;
}
bool workspace::inspect_rs_chart_session(rs_chart_session_handle handle,resident_rs_chart_session_report& report,error& err) const noexcept {
  return valid_rs_chart_session(handle,err)&&describe_rs_chart_session(report,err);
}
bool workspace::begin_rs_chart_session(const char* name,rs_part_bank_handle bank,rs_chart_band band,rs_chart_session_limits limits,
    rs_chart_session_handle& result,resident_rs_chart_session_report& report,error& err) noexcept {
  return begin_rs_chart_session_impl(name,bank,band,limits,result,report,err,nullptr,1,nullptr,0);
}
bool workspace::begin_rs_chart_session_impl(const char* name,rs_part_bank_handle bank,rs_chart_band band,rs_chart_session_limits limits,
    rs_chart_session_handle& result,resident_rs_chart_session_report& report,error& err,sampling_executor* executor,
    uint32_t workers,rs_chart_execution_metrics* runtime,uint64_t runtime_reservation) noexcept {
  report={};report.bank=bank;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before begin");
  if(chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  rs_part_bank_stats basis{};if(!inspect_rs_part_bank(bank,basis,err))return false;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS chart session needs positive domain, query and two output limits");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.controller_bytes,extra)||
      !checked_add(extra,options_.score_bytes,extra)||!checked_add(extra,runtime_reservation,extra))
    return fail(err,errc::overflow,0,"RS chart session reservation overflows");
  if(!admission(extra,false,err))return false;
  const auto& ceiling=part_bank_->limits;clamp_bank_kernel(limits.family.kernel,options_);
  auto& kernel=limits.family.kernel;
  if(kernel.work.max_work>ceiling.kernel.work.max_work)kernel.work=ceiling.kernel.work;
  if(kernel.max_classes>ceiling.kernel.max_classes)kernel.max_classes=ceiling.kernel.max_classes;
  if(kernel.tile_classes>ceiling.kernel.tile_classes)kernel.tile_classes=ceiling.kernel.tile_classes;
  if(limits.family.max_sources>ceiling.max_sources)limits.family.max_sources=ceiling.max_sources;
  if(limits.family.max_options>ceiling.max_options)limits.family.max_options=ceiling.max_options;
  if(limits.family.max_derivations>ceiling.max_derivations)limits.family.max_derivations=ceiling.max_derivations;
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_chart_session_owner),err);if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->bank=bank;owner->primary=primary;owner->alternate=alternate;owner->band=band;owner->limits=limits;
  owner->limits.family.kernel.cancellation={};memcpy(owner->name,name,strlen(name)+1);
  const load_options output{.memory=&primary->budget,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  report.attempted=true;const auto& active=*part_bank_->active;
  const bool begun=executor?owner->value.begin_parallel(active.carrier,active.donors.data(),active.donors.size(),band,output,
      alternate->budget,owner->domain,owner->query,limits,*executor,{workers,options_.score_bytes},report.progress,*runtime,err):
    owner->value.begin(active.carrier,active.donors.data(),active.donors.size(),band,output,alternate->budget,
      owner->domain,owner->query,limits,report.progress,err);
  if(!begun){
    report.domain=budget_metrics(owner->domain);report.query=budget_metrics(owner->query);
    report.output=budget_metrics(primary->budget);report.alternate=budget_metrics(alternate->budget);
    owner->~rs_chart_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.domain.current_bytes=report.query.current_bytes=report.output.current_bytes=report.alternate.current_bytes=0;return false;
  }
  chart_session_=owner;const auto progress=report.progress;if(!describe_rs_chart_session(report,err))return false;
  report.progress=progress;report.attempted=true;result={chart_session_generation_,this};return true;
}
bool workspace::begin_rs_chart_session_parallel(const char* name,rs_part_bank_handle bank,rs_chart_band band,
    rs_chart_session_limits limits,uint32_t workers,rs_chart_session_handle& result,
    resident_rs_chart_parallel_report& report,error& err) noexcept {
  report={};timer elapsed{report.execution.total_ns};report.execution.attempted=true;
  report.execution.workers_requested=workers;
  if(!workers||workers>64)return fail(err,errc::malformed,0,"RS chart workers must be in 1..64");
  const auto serial=[&](bool fallback) noexcept {
    sampling_executor unused;
    const bool begun=begin_rs_chart_session_impl(name,bank,band,limits,result,report.session,err,
      &unused,1,&report.execution,0);
    report.execution.workers_requested=workers;report.execution.serial_fallback=fallback;return begun;
  };
  if(workers==1)return serial(false);
  // Validate namespace and the named snapshot before acquiring worker roots.
  // The shared admission repeats these guards at its publication boundary.
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)
    return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before begin");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  rs_part_bank_stats basis{};if(!inspect_rs_part_bank(bank,basis,err))return false;
  memory_budget controller{options_.controller_bytes};sampling_batch_options options{};
  options.memory=&controller;options.workers=workers;options.aggregate_owned_bytes=options_.aggregate_bytes;
  sampling_executor_plan plan{};if(!sampling_executor::requirements(workers,options,plan,err))return false;
  uint64_t outputs{},reservation{};error nofit{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.controller_bytes,reservation)||
     !checked_add(reservation,options_.score_bytes,reservation)||!checked_add(reservation,controller.limit(),reservation))
    return fail(err,errc::overflow,0,"parallel RS chart reservation overflows");
  if(plan.owned_bytes>controller.limit()||!admission(reservation,false,nofit)){
    return serial(true);
  }
  sampling_executor executor;if(!executor.initialize(workers,options,err))return false;
  const bool begun=begin_rs_chart_session_impl(name,bank,band,limits,result,report.session,err,&executor,workers,
    &report.execution,controller.limit());
  report.execution.runtime_control_bytes=plan.owned_bytes;report.execution.runtime_stack_bytes=plan.runtime.stack_bytes;
  return begun;
}
bool workspace::advance_rs_chart_session(rs_chart_session_handle handle,uint64_t quota,resident_rs_chart_session_report& report,error& err) noexcept {
  if(!valid_rs_chart_session(handle,err))return false;
  rs_chart_session_metrics current{};if(!chart_session_->value.inspect(current,err))return false;
  if(quota&&current.phase!=rs_chart_session_phase::paused&&current.phase!=rs_chart_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"RS chart session is terminal, not resumable");
  resident_rs_chart_session_report observed{};const auto start=clock_ns();
  const bool advanced=chart_session_->value.advance(quota,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  if(describe_rs_chart_session(observed,ignored)){observed.progress=progress;observed.attempted=quota!=0;}
  observed.total_ns=clock_ns()-start;report=observed;err=cause;return advanced;
}
bool workspace::advance_rs_chart_session_parallel(rs_chart_session_handle handle,uint64_t quota,uint32_t workers,
    resident_rs_chart_parallel_report& report,error& err) noexcept {
  if(!valid_rs_chart_session(handle,err))return false;
  if(!workers||workers>64)return fail(err,errc::malformed,0,"RS chart workers must be in 1..64");
  rs_chart_session_metrics before{};if(!chart_session_->value.inspect(before,err))return false;
  if(quota&&before.phase!=rs_chart_session_phase::paused&&before.phase!=rs_chart_session_phase::complete)
    return fail(err,errc::invalid_graph,0,"RS chart session is terminal, not resumable");
  report={};timer elapsed{report.execution.total_ns};report.execution.attempted=true;
  report.execution.workers_requested=workers;
  const auto serial=[&](bool fallback) noexcept {
    sampling_executor unused;const auto started=clock_ns();
    const bool advanced=chart_session_->value.advance_parallel(quota,unused,{1,options_.score_bytes},
      report.session.progress,report.execution,err,options_.cancellation);
    const auto cause=err;const auto progress=report.session.progress;error ignored{};
    if(describe_rs_chart_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=quota!=0;}
    report.session.total_ns=clock_ns()-started;report.execution.workers_requested=workers;
    report.execution.serial_fallback=fallback;err=cause;return advanced;
  };
  if(workers==1||!quota||before.phase==rs_chart_session_phase::complete)return serial(false);
  memory_budget controller{options_.controller_bytes};sampling_batch_options options{};
  options.memory=&controller;options.workers=workers;options.aggregate_owned_bytes=options_.aggregate_bytes;
  sampling_executor_plan plan{};if(!sampling_executor::requirements(workers,options,plan,err))return false;
  error nofit{};
  if(plan.owned_bytes>controller.limit()||!admission(controller.limit(),false,nofit))return serial(true);
  sampling_executor executor;if(!executor.initialize(workers,options,err))return false;
  const auto started=clock_ns();
  const bool advanced=chart_session_->value.advance_parallel(quota,executor,{workers,options_.score_bytes},
    report.session.progress,report.execution,err,options_.cancellation);
  const auto cause=err;const auto progress=report.session.progress;error ignored{};
  if(describe_rs_chart_session(report.session,ignored)){report.session.progress=progress;report.session.attempted=true;}
  report.session.total_ns=clock_ns()-started;report.execution.runtime_control_bytes=plan.owned_bytes;
  report.execution.runtime_stack_bytes=plan.runtime.stack_bytes;err=cause;return advanced;
}
bool workspace::finish_rs_chart_session(const char* destination,rs_chart_session_handle handle,rs_fold_handle& result,
    resident_rs_chart_session_report& report,error& err) noexcept {
  if(!valid_rs_chart_session(handle,err))return false;
  rs_chart_session_metrics current{};if(!chart_session_->value.inspect(current,err))return false;
  if(current.phase==rs_chart_session_phase::finished||!current.search.witness_verified||
      (current.retained_budget!=1&&current.retained_budget!=2))return fail(err,errc::invalid_graph,0,"RS chart session cannot be finished");
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
  auto* value=::new(allocation) rs_fold{};resident_rs_chart_session_report observed{};const auto start=clock_ns();
  const bool finished=chart_session_->value.finish(*value,observed.progress,err,options_.cancellation);
  const auto cause=err;const auto progress=observed.progress;error ignored{};
  (void)describe_rs_chart_session(observed,ignored);observed.progress=progress;observed.attempted=true;
  if(!finished){value->~rs_fold();memory_->deallocate(value);observed.total_ns=clock_ns()-start;report=observed;err=cause;return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;
  object.private_budget=progress.retained_budget==1?&chart_session_->primary->budget:&chart_session_->alternate->budget;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};
  observed.result=result;observed.published=true;observed.total_ns=clock_ns()-start;report=observed;reclaim_rs_budgets();return true;
}
bool workspace::drop_rs_chart_session(rs_chart_session_handle handle,error& err) noexcept {
  if(!valid_rs_chart_session(handle,err))return false;
  clear_rs_chart_session();return true;
}
bool workspace::checkpoint_rs_chart_session(rs_chart_session_handle handle,const char* path,rs_chart_persistence_limits limits,
    resident_rs_chart_persistence_report& report,error& err) const noexcept {
  report={};timer elapsed{report.total_ns};if(!valid_rs_chart_session(handle,err))return false;
  resident_rs_chart_session_report current{};if(!describe_rs_chart_session(current,err))return false;
  report.session=handle;report.bank=current.bank;report.bank_current=current.bank_current;
  report.domain=current.domain;report.query=current.query;report.output=current.output;report.alternate=current.alternate;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS chart checkpoint needs positive IO limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))return fail(err,errc::overflow,0,"RS chart checkpoint reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  memory_budget io{options_.score_bytes};ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  report.attempted=true;const bool saved=chart_session_->value.checkpoint(path,io,limits,report.persistence,err);
  report.io=budget_metrics(io);report.domain=budget_metrics(chart_session_->domain);report.query=budget_metrics(chart_session_->query);
  report.published=saved;return saved;
}
bool workspace::restore_rs_chart_session(const char* name,rs_part_bank_handle bank,const char* path,rs_chart_persistence_limits limits,
    rs_chart_session_handle& result,resident_rs_chart_persistence_report& report,error& err) noexcept {
  report={};report.bank=bank;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(spr_session_||descent_session_||chart_session_||conditional_chart_session_)return fail(err,errc::invalid_graph,0,"an RS controller already exists; drop it before restore");
  if(chart_session_generation_==__UINT64_MAX__)return fail(err,errc::resource_limit,0,"RS chart session generation exhausted");
  uint32_t unused{};if(!graph_slot(name,unused,err,false))return false;
  rs_part_bank_stats basis{};if(!inspect_rs_part_bank(bank,basis,err))return false;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS chart restore needs positive domain, query, IO and output limits");
  uint64_t outputs{},queries{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_mul(options_.score_bytes,2,queries)||
      !checked_add(outputs,queries,extra)||!checked_add(extra,options_.controller_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS chart restore reservation overflows");
  if(!admission(extra,false,err))return false;
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_bytes>options_.input.max_input_bytes)limits.max_bytes=options_.input.max_input_bytes;
  auto* first=memory_->allocate(sizeof(rs_budget_holder),err);if(!first)return false;
  auto* primary=::new(first) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=primary;
  auto* second=memory_->allocate(sizeof(rs_budget_holder),err);if(!second){reclaim_rs_budgets();return false;}
  auto* alternate=::new(second) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=alternate;
  auto* allocation=memory_->allocate(sizeof(rs_chart_session_owner),err);if(!allocation){reclaim_rs_budgets();return false;}
  auto* owner=::new(allocation) rs_chart_session_owner{options_.controller_bytes,options_.score_bytes};
  owner->bank=bank;owner->primary=primary;owner->alternate=alternate;memcpy(owner->name,name,strlen(name)+1);
  memory_budget io{options_.score_bytes};const load_options output{.memory=&primary->budget,.storage=options_.storage,.workers=1,
    .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};limits.cancellation=cancellation.get_token();
  report.attempted=true;const auto& active=*part_bank_->active;
  bool restored=owner->value.restore(active.carrier,active.donors.data(),active.donors.size(),path,output,alternate->budget,
    owner->domain,owner->query,io,limits,report.persistence,err);
  if(restored){
    const auto& frozen=report.persistence.search_limits;const auto& cap=part_bank_->limits;
    if(frozen.family.kernel.work.max_work>options_.max_node_site_work||frozen.family.kernel.max_classes>options_.max_active_sites||
       frozen.family.kernel.tile_classes>options_.tile_sites||frozen.family.kernel.work.max_work>cap.kernel.work.max_work||
       frozen.family.kernel.max_classes>cap.kernel.max_classes||frozen.family.kernel.tile_classes>cap.kernel.tile_classes||
       frozen.family.max_sources>cap.max_sources||frozen.family.max_options>cap.max_options||frozen.family.max_derivations>cap.max_derivations){
      restored=false;report.persistence.completed=report.persistence.restored=false;report.persistence.session={};
      fail(err,errc::resource_limit,0,"RS chart restored search exceeds current workspace or bank limits");
    }
  }
  report.io=budget_metrics(io);report.domain=budget_metrics(owner->domain);report.query=budget_metrics(owner->query);
  report.output=budget_metrics(primary->budget);report.alternate=budget_metrics(alternate->budget);
  if(!restored){owner->~rs_chart_session_owner();memory_->deallocate(owner);reclaim_rs_budgets();
    report.domain.current_bytes=report.query.current_bytes=report.output.current_bytes=report.alternate.current_bytes=0;return false;}
  owner->limits=report.persistence.search_limits;owner->limits.family.kernel.cancellation={};owner->band=report.persistence.band;
  chart_session_=owner;result={chart_session_generation_,this};report.session=result;report.bank_current=true;report.published=true;return true;
}

const char* workspace::rs_part_bank_name() const noexcept {return part_bank_?part_bank_->name:nullptr;}
uint64_t workspace::rs_part_bank_reserved_bytes() const noexcept {return part_bank_?part_bank_->controller.limit():0;}
uint64_t workspace::rs_part_bank_owned_bytes() const noexcept {return part_bank_?part_bank_->controller.current():0;}
uint64_t workspace::rs_part_bank_peak_bytes() const noexcept {return part_bank_?part_bank_->controller.peak():0;}
void workspace::clear_rs_part_bank() noexcept {
  if(part_bank_){part_bank_->~rs_part_bank_owner();memory_->deallocate(part_bank_);part_bank_=nullptr;}
  if(part_bank_generation_!=__UINT64_MAX__)++part_bank_generation_;
  reclaim_rs_budgets();
}
bool workspace::lookup_rs_part_bank(const char* name,rs_part_bank_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS part bank name");
  if(!part_bank_||strcmp(part_bank_->name,name))return fail(err,errc::invalid_graph,0,"unknown RS part bank");
  result={part_bank_generation_,this};return true;
}
bool workspace::inspect_rs_part_bank(rs_part_bank_handle handle,rs_part_bank_stats& result,error& err) const noexcept {
  if(handle.owner!=this||!part_bank_||handle.generation!=part_bank_generation_)
    return fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS part bank handle");
  part_bank_->observe(*part_bank_->active,handle,result);return true;
}
bool workspace::inspect_rs_part_bank_accumulation_stream(rs_part_bank_handle handle,
    rs_part_bank_accumulation_info& result,error& err) const noexcept {
  if(handle.owner!=this||!part_bank_||handle.generation!=part_bank_generation_||!part_bank_->active)
    return fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS part bank handle");
  const rs_part_bank_accumulation_info observed{handle,part_bank_->active->number,
    part_bank_->accumulation_stream,part_bank_->accumulation_current()};
  result=observed;return true;
}
bool workspace::inspect_rs_part_bank_partition(rs_part_bank_handle handle,uint64_t partition,
    rs_part_partition_metrics& result,error& err) const noexcept {
  rs_part_bank_stats stats{};if(!inspect_rs_part_bank(handle,stats,err))return false;
  return part_bank_->active->family.inspect_partition(partition,result,err);
}
bool workspace::retire_rs_part_bank(rs_part_bank_handle handle,error& err) noexcept {
  rs_part_bank_stats stats{};if(!inspect_rs_part_bank(handle,stats,err))return false;
  clear_rs_part_bank();return true;
}
bool workspace::prepare_rs_part_bank_owner(const char* name,const rs_fold& carrier,uint64_t cut,
    rs_part_family_limits limits,rs_part_bank_mode mode,memory_budget& query,rs_context_limits kernel,
    rs_part_bank_owner*& result,resident_rs_part_bank_report& report,error& err) noexcept {
  auto* allocation=memory_->allocate(sizeof(rs_part_bank_owner),err);if(!allocation)return false;
  auto* owner=::new(allocation) rs_part_bank_owner{options_.controller_bytes,mode};
  owner->limits=limits;owner->limits.kernel.cancellation={};rs_part_bank_owner::version* staged{};
  const bool prepared=owner->stage(carrier,nullptr,nullptr,cut,kernel,query,staged,report,err);
  if(!prepared){
    owner->destroy(staged);report.controller=budget_metrics(owner->controller);
    owner->~rs_part_bank_owner();memory_->deallocate(owner);return false;
  }
  staged->number=1;owner->active=staged;memcpy(owner->name,name,strlen(name)+1);result=owner;return true;
}
bool workspace::begin_rs_part_bank(const char* name,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_part_family_limits limits,rs_part_bank_handle& result,resident_rs_part_bank_report& report,error& err) noexcept {
  return begin_rs_part_bank(name,carrier_handle,selector,limits,rs_part_bank_mode::strict,result,report,err);
}
bool workspace::begin_rs_part_bank(const char* name,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_part_family_limits limits,rs_part_bank_mode mode,rs_part_bank_handle& result,
    resident_rs_part_bank_report& report,error& err) noexcept {
  report={};report.source=carrier_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(mode!=rs_part_bank_mode::strict&&mode!=rs_part_bank_mode::partitioned)
    return fail(err,errc::invalid_graph,0,"invalid RS part bank topology mode");
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS part bank name");
  if(native_chart_name_is(name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a native chart session");
  if(part_bank_)return fail(err,errc::invalid_graph,0,"one RS part bank is already present; retire it first");
  if(part_bank_generation_==__UINT64_MAX__)return fail(err,errc::overflow,0,"RS part bank generation exhausted");
  for(const auto& object:objects_)if(object.occupied()&&!strcmp(object.name,name))
    return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an object");
  run_handle run{};error ignored{};
  if(lookup_run(name,run,ignored))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained search");
  if(merger_name()&&!strcmp(merger_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained merger");
  if(rs_spr_session_name()&&!strcmp(rs_spr_session_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS SPR session");
  if(rs_descent_session_name()&&!strcmp(rs_descent_session_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS descent session");
  if(rs_chart_session_name()&&!strcmp(rs_chart_session_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS chart session");
  if(rs_chart_builder_name()&&!strcmp(rs_chart_builder_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS chart builder");
  if(rs_local_domain_name()&&!strcmp(rs_local_domain_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a local RS domain");
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  if(!selector.leaves||carrier->metrics().root_union)
    return fail(err,errc::unsupported,selector.leaves,"RS part bank needs a positive proper clade and fixed carrier");
  clamp_bank_kernel(limits.kernel,options_);
  const rs_part_family_limits ceilings{};
  if(limits.max_sources>ceilings.max_sources)limits.max_sources=ceilings.max_sources;
  if(limits.max_options>ceilings.max_options)limits.max_options=ceilings.max_options;
  if(limits.max_derivations>ceilings.max_derivations)limits.max_derivations=ceilings.max_derivations;
  auto& kernel=limits.kernel;report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  uint64_t cut=__UINT64_MAX__;
  if(!select_part_anchor(*carrier,selector.leaves,&selector.descendant,kernel,cut,report.work,report.selector_work,report.cancelled,true,err))return false;
  if(!options_.controller_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank needs positive controller/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};rs_part_bank_owner* owner{};
  bool prepared=prepare_rs_part_bank_owner(name,*carrier,cut,limits,mode,query,kernel,owner,report,err);
  if(prepared&&cancellation.stop_requested()){
    prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
  }
  if(!prepared){
    if(owner){report.controller=budget_metrics(owner->controller);owner->~rs_part_bank_owner();memory_->deallocate(owner);report.controller.current_bytes=0;}
    report.query=budget_metrics(query);report.cancelled=report.cancelled||cancellation.stop_requested()||report.preparation.cancelled;
    withdraw_bank_preparation(report.preparation,err,report.cancelled);reclaim_rs_budgets();return false;
  }
  part_bank_=owner;
  result={part_bank_generation_,this};report.bank=result;
  (void)inspect_rs_part_bank(result,report.after,err);report.controller=report.after.controller;report.query=budget_metrics(query);
  report.completed=report.published=report.changed=true;return true;
}
bool workspace::add_rs_part_bank(rs_part_bank_handle handle,rs_fold_handle donor_handle,rs_context_limits kernel,
    resident_rs_part_bank_report& report,error& err) noexcept {
  report={};report.bank=handle;report.source=donor_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.before,err))return false;
  report.after=report.before;report.controller=report.before.controller;
  const auto* donor=rs_fold_view(donor_handle,err);if(!donor)return false;
  clamp_bank_kernel(kernel,options_);report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank add needs a positive query budget");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part bank add reservations overflow");
  if(!admission(options_.score_bytes,false,err))return false;
  auto& owner=*part_bank_;auto* previous=owner.active;
  // The carrier is separate from the external source cap. Reject before any
  // stage allocation when the actual ordered donor slice cannot be admitted.
  if(previous->donors.size()>=owner.limits.max_sources)
    return fail(err,errc::resource_limit,previous->donors.size(),"RS part bank source limit reached");
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};rs_part_bank_owner::version* staged{};
  bool prepared=owner.stage(previous->carrier,previous,donor,previous->cut,kernel,query,staged,report,err);
  if(prepared&&cancellation.stop_requested()){
    prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
  }
  if(prepared){
    // Appending any new option or partition strictly increases the checked
    // sum of products; a validated duplicate leaves the whole domain unchanged.
    if(staged->metrics.derivations<previous->metrics.derivations){
      prepared=false;fail(err,errc::invalid_graph,0,"RS part bank staged domain shrank");
    }else report.changed=staged->metrics.derivations>previous->metrics.derivations;
    if(prepared&&report.changed){
      if(previous->number==__UINT64_MAX__){prepared=false;fail(err,errc::overflow,0,"RS part bank version exhausted");}
      else if(cancellation.stop_requested()){
        prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before publication");
      }else{staged->number=previous->number+1;owner.active=staged;staged=previous;report.published=true;}
    }else if(prepared&&cancellation.stop_requested()){
      prepared=false;report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS part bank cancelled before completion");
    }
  }
  owner.destroy(staged);report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.preparation.cancelled;
  if(!prepared){report.changed=false;withdraw_bank_preparation(report.preparation,err,report.cancelled);}
  error inspect_error{};(void)inspect_rs_part_bank(handle,report.after,inspect_error);
  report.completed=prepared;reclaim_rs_budgets();return prepared;
}
bool workspace::add_rs_part_bank_chart(rs_part_bank_handle handle,rs_fold_handle donor_handle,
    uint64_t min_leaves,uint64_t max_leaves,rs_context_limits kernel,
    resident_rs_part_bank_chart_add_report& report,error& err) noexcept {
  report={};report.bank=handle;report.source=donor_handle;report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto rejected=[&]() noexcept {report.stop_error=err;return false;};
  if(!min_leaves||min_leaves>max_leaves){fail(err,errc::malformed,0,"RS chart add needs a positive inclusive band");return rejected();}
  if(!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.controller=report.before.controller;
  report.report_copy_bytes=2*sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto* donor=rs_fold_view(donor_handle,err);if(!donor)return rejected();
  auto& owner=*part_bank_;auto* previous=owner.active;
  report.normalization=previous->carrier.metrics().normalization;report.incoming_normalization=donor->metrics().normalization;
  clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  if(!options_.score_bytes){fail(err,errc::resource_limit,0,"RS chart add needs a positive query budget");return rejected();}
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS chart add reservations overflow");return rejected();
  }
  if(!admission(options_.score_bytes,false,err))return rejected();
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};rs_part_bank_owner::version* staged{};
  resident_rs_part_bank_report staging{};
  const auto take=[&]() noexcept {
    const auto before=report.work;const bool taken=bank_work(kernel,report.work,report.cancelled,err);
    report.control_work+=report.work-before;return taken;
  };
  const bool completed=[&]() noexcept {
    if(!take())return false;
    if(previous->donors.size()>64||previous->number!=previous->donors.size()+1)
      return fail(err,errc::invalid_graph,0,"RS chart add source/version invariant is invalid");
    const rs_fold* sources[64]{};
    for(size_t i=0;i<previous->donors.size();++i){
      if(!take())return false;
      sources[i]=previous->donors[i];report.input_copy_bytes+=sizeof(rs_fold*);query.note_copy(sizeof(rs_fold*));
    }
    auto inspection_limits=owner.limits;inspection_limits.kernel=kernel;
    inspection_limits.kernel.work.max_work-=report.work;
    const bool inspected=rs_part_family::inspect_chart_source(previous->carrier,sources,previous->donors.size(),*donor,
      {min_leaves,max_leaves},query,inspection_limits,report.inspection,err);
    report.inspection_work=report.inspection.work;
    if(!checked_add(report.work,report.inspection_work,report.work)||report.work>kernel.work.max_work)
      return fail(err,errc::overflow,0,"RS chart add inspection work overflows");
    report.cancelled=report.cancelled||report.inspection.cancelled;
    if(!inspected)return false;
    if(!report.inspection.admissible)
      return fail(err,errc::unsupported,report.inspection.missing_cut,
        report.inspection.observations_compatible?"RS chart source removes a current common clade in this band":
          "RS chart source observations or policy differ");
    if(report.inspection.whole_duplicate){
      if(!take())return false;
      report.whole_duplicate=true;return true;
    }
    // A duplicate needs no persistent slot; a new source must fit the unchanged
    // roster ceiling BEFORE a version/controller allocation is attempted.
    if(previous->donors.size()>=64||previous->donors.size()>=owner.limits.max_sources)
      return fail(err,errc::resource_limit,previous->donors.size(),"RS chart add source limit reached");
    uint64_t next_version{};
    if(!checked_add(previous->number,1,next_version))return fail(err,errc::overflow,0,"RS chart add version exhausted");
    staging.work=report.work;const auto stage_begin=staging.work;
    const bool prepared=owner.stage(previous->carrier,previous,donor,previous->cut,kernel,query,staged,staging,err);
    report.stage_work=staging.work-stage_begin;report.work=staging.work;
    report.preparation=staging.preparation;report.append=staging.append;
    report.report_copy_bytes+=sizeof(report.preparation)+sizeof(report.append);memory_->note_copy(sizeof(report.preparation)+sizeof(report.append));
    report.cancelled=report.cancelled||staging.cancelled||staging.preparation.cancelled;
    if(!prepared)return false;
    if(report.work>kernel.work.max_work||staged->donors.size()!=previous->donors.size()+1||
       next_version!=staged->donors.size()+1||staged->metrics.derivations<previous->metrics.derivations)
      return fail(err,errc::invalid_graph,0,"RS chart add staged source/family/version is inconsistent");
    const bool primary_changed=staged->metrics.derivations>previous->metrics.derivations;
    if(!take())return false;
    // Inspection established same-band inclusion; the primary-family guard
    // above remains independent. No fallible work follows active publication.
    staged->number=next_version;owner.active=staged;staged=previous;
    report.primary_changed=primary_changed;report.source_added=report.published=true;return true;
  }();
  owner.destroy(staged);report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  if(!completed){
    report.source_added=report.published=report.primary_changed=report.whole_duplicate=false;
    withdraw_bank_preparation(report.preparation,err,report.cancelled);report.stop_error=err;
  }
  error inspect_error{};(void)inspect_rs_part_bank(handle,report.after,inspect_error);
  report.report_copy_bytes+=sizeof(report.after);memory_->note_copy(sizeof(report.after));
  report.completed=completed;reclaim_rs_budgets();return completed;
}

bool workspace::accumulate_rs_part_bank_chart(rs_part_bank_handle handle,uint64_t seed,uint64_t max_loci,
    uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits kernel,
    resident_rs_part_bank_accumulate_report& report,error& err,rs_part_bank_accumulate_trace* trace) noexcept {
  return accumulate_rs_part_bank_chart_selected(handle,seed,max_loci,draws,min_leaves,max_leaves,kernel,report,err,trace,nullptr,nullptr);
}
bool workspace::accumulate_rs_part_bank_chart_preserving(rs_part_bank_handle handle,uint64_t seed,uint64_t max_loci,
    uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits kernel,
    resident_rs_part_bank_preserving_report& report,error& err,rs_part_bank_preserving_trace* trace) noexcept {
  report={};
  return accumulate_rs_part_bank_chart_selected(handle,seed,max_loci,draws,min_leaves,max_leaves,kernel,
    report.accumulation,err,trace?&trace->accumulation:nullptr,&report,trace);
}
bool workspace::begin_rs_part_bank_accumulation_stream(rs_part_bank_handle handle,uint64_t seed,uint64_t draws,
    uint64_t min_leaves,uint64_t max_leaves,rs_context_limits kernel,
    resident_rs_part_bank_accumulation_stream_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(handle.owner!=this||!part_bank_||handle.generation!=part_bank_generation_||!part_bank_->active){
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS accumulation stream bank");return stream_failure(report,err);
  }
  auto& owner=*part_bank_;
  report.before=owner.accumulation_stream;report.after=report.before;
  report.cursor_copy_bytes=2*sizeof(report.before);memory_->note_copy(report.cursor_copy_bytes);
  report.before_current=report.after_current=owner.accumulation_current();
  clamp_stream_kernel(kernel,options_,owner.limits);report.max_work=kernel.work.max_work;
  report.reserved_bytes=reserved_bytes();report.attempted=true;
  if(!stream_control(kernel,options_,report,err))return stream_failure(report,err);
  if(!draws||draws>64||!min_leaves||min_leaves>max_leaves){
    fail(err,errc::malformed,0,"RS accumulation stream needs a positive band and 1..64 draws");return stream_failure(report,err);
  }
  // Admit the final scalar publication before it starts. No fallible work or
  // cancellation check follows either stream assignment.
  if(!stream_control(kernel,options_,report,err))return stream_failure(report,err);
  const rs_part_bank_accumulation_stream next{seed,draws,min_leaves,max_leaves,owner.active->number,true};
  owner.accumulation_stream=next;report.after=next;
  report.cursor_copy_bytes+=2*sizeof(next);memory_->note_copy(2*sizeof(next));
  report.after_current=report.stream_committed=report.completed=true;
  report.status=rs_status::complete;report.stop=rs_part_bank_stream_stop::initialized;err={};return true;
}
bool workspace::continue_rs_part_bank_accumulation_stream(rs_part_bank_handle handle,uint64_t max_loci,
    rs_context_limits kernel,resident_rs_part_bank_accumulation_stream_report& report,error& err,
    rs_part_bank_preserving_trace* trace) noexcept {
  report={};report.bank=handle;report.continued=true;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(trace)trace->reset();
  if(handle.owner!=this||!part_bank_||handle.generation!=part_bank_generation_||!part_bank_->active){
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale RS accumulation stream bank");return stream_failure(report,err);
  }
  auto& owner=*part_bank_;
  report.before=owner.accumulation_stream;report.after=report.before;
  report.cursor_copy_bytes=2*sizeof(report.before);memory_->note_copy(report.cursor_copy_bytes);
  report.before_current=report.after_current=owner.accumulation_current();
  clamp_stream_kernel(kernel,options_,owner.limits);report.max_work=kernel.work.max_work;report.reserved_bytes=reserved_bytes();
  // Guard even an empty request; another operation must not silently rebind
  // its published basis into this stream's original policy/RNG trajectory.
  if(!report.before.configured){
    report.stop=rs_part_bank_stream_stop::unconfigured;
    fail(err,errc::unsupported,0,"RS bank has no preserving accumulation stream");return stream_failure(report,err);
  }
  if(!report.before_current){
    report.stop=rs_part_bank_stream_stop::stale;
    fail(err,errc::invalid_graph,report.before.basis_version,"RS accumulation stream basis changed; begin again");return stream_failure(report,err);
  }
  report.attempted=true;
  if(!stream_control(kernel,options_,report,err)||!stream_control(kernel,options_,report,err))return stream_failure(report,err);
  auto delegated=kernel;delegated.work.max_work-=report.control_work;
  const bool complete=accumulate_rs_part_bank_chart_preserving(handle,report.before.next_rng_state,max_loci,
    report.before.draws,report.before.min_leaves,report.before.max_leaves,delegated,report.accumulation,err,trace);
  const auto& batch=report.accumulation.accumulation;
  // The held coordinator bounds its complete/failed prefixes by the reduced
  // allowance. These fixed scalar additions cannot overflow that original cap.
  report.work=report.control_work+report.accumulation.work;
  if(batch.reserved_bytes>report.reserved_bytes)report.reserved_bytes=batch.reserved_bytes;
  report.cancelled=report.cancelled||batch.cancelled;
  if(!complete)return stream_failure(report,err);
  // Roster activation has completed. All remaining operations are nonfallible
  // value assignments, including no-source and zero-request boundaries.
  const rs_part_bank_accumulation_stream next{batch.next_rng_state,report.before.draws,report.before.min_leaves,
    report.before.max_leaves,batch.after.version,true};
  owner.accumulation_stream=next;report.after=next;
  report.cursor_copy_bytes+=2*sizeof(next);memory_->note_copy(2*sizeof(next));
  report.after_current=report.stream_committed=report.completed=true;report.status=rs_status::complete;
  report.stop=batch.stop==rs_part_bank_accumulate_stop::no_eligible?
    rs_part_bank_stream_stop::no_eligible:rs_part_bank_stream_stop::locus_limit;err={};return true;
}
bool workspace::accumulate_rs_part_bank_chart_selected(rs_part_bank_handle handle,uint64_t seed,uint64_t max_loci,
    uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_context_limits kernel,
    resident_rs_part_bank_accumulate_report& report,error& err,rs_part_bank_accumulate_trace* trace,
    resident_rs_part_bank_preserving_report* preserving,rs_part_bank_preserving_trace* preserving_trace,
    conditional_accumulation_batch* coupled) noexcept {
  report={};report.bank=handle;report.initial_rng_state=report.attempted_rng_state=seed;
  report.max_loci=max_loci;report.draws_per_locus=draws;report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  report.requested_proposals_available=checked_mul(max_loci,draws,report.requested_proposals);
  if(!report.requested_proposals_available)report.requested_proposals=0;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(preserving_trace)preserving_trace->reset();else if(trace)trace->reset();
  const auto prepare_spent=[&]() noexcept {
    return preserving?preserving->collection_work+preserving->protection_work:uint64_t{0};
  };
  const auto summarize_preserving=[&]() noexcept {
    // Every admitted phase has already checked this same cumulative sum.
    if(preserving)preserving->work=report.work+prepare_spent();
  };
  const auto rejected=[&]() noexcept {
    summarize_preserving();
    report.stop_error=err;report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.stop=report.cancelled?rs_part_bank_accumulate_stop::cancelled:
      err.code==errc::resource_limit?rs_part_bank_accumulate_stop::resource_limit:rs_part_bank_accumulate_stop::invalid;
    return false;
  };
  if(!min_leaves||min_leaves>max_leaves||!draws||draws>64){
    fail(err,errc::malformed,0,"RS accumulation needs a positive band and 1..64 draws");return rejected();
  }
  if(!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=2*sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  auto& owner=*part_bank_;auto* previous=owner.active;
  if(trace){
    if(!trace->memory||trace->memory==&owner.controller){
      fail(err,errc::invalid_graph,0,"RS accumulation trace needs a separate caller budget");return rejected();
    }
    for(const auto* holder=rs_budgets_;holder;holder=holder->next)if(trace->memory==&holder->budget){
      fail(err,errc::invalid_graph,0,"RS accumulation trace aliases a native backing budget");return rejected();
    }
  }
  clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  if(!options_.score_bytes){fail(err,errc::resource_limit,0,"RS accumulation needs a query budget");return rejected();}
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS accumulation query reservations overflow");return rejected();
  }
  if(!admission(options_.score_bytes,false,err))return rejected();
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  kernel.cancellation=cancellation.get_token();memory_budget query{options_.score_bytes};report.attempted=true;
  rs_part_bank_owner::version* staged{};
  rs_locus_protection* protection{};
  const auto take=[&]() noexcept {
    auto effective=kernel;if(preserving)effective.work.max_work-=prepare_spent();
    const auto before=report.work;const bool ok=bank_work(effective,report.work,report.cancelled,err);
    report.control_work+=report.work-before;return ok;
  };
  const auto consume=[&](uint64_t amount,uint64_t& phase) noexcept {
    uint64_t total{},part{},overall{};
    if(!checked_add(report.work,amount,total)||!checked_add(phase,amount,part)||
       !checked_add(total,prepare_spent(),overall)||overall>kernel.work.max_work)
      return fail(err,errc::overflow,report.work,"RS accumulation work accounting overflows");
    report.work=total;phase=part;return true;
  };
  const auto remaining=[&]() noexcept {auto next=kernel;next.work.max_work-=report.work;next.work.max_work-=prepare_spent();return next;};
  const auto trace_take=[&]() noexcept {
    if(!coupled||!coupled->trace)return true;
    if(!take())return false;
    return conditional_sum(coupled->trace_work,1,err);
  };
  const auto conditional_push=[&](auto& rows,const auto& row) noexcept {
    if(!trace_take())return false;
    auto& memory=*coupled->trace->memory;const auto before=memory.current(),copies=memory.tracked_copy_bytes();
    const bool pushed=rows.push(row,err);if(pushed)memory.note_copy(sizeof(row));
    if(!conditional_sum(coupled->trace->copy_bytes,memory.tracked_copy_bytes()-copies,err)||
       !conditional_sum(coupled->trace->charge_bytes,memory.current()-before,err))return false;
    return pushed;
  };
  const auto conditional_row=[&](auto& rows,size_t index,const auto& row) noexcept {
    if(!trace_take()||!conditional_sum(coupled->trace->copy_bytes,sizeof(row),err))return false;
    rows[index]=row;coupled->trace->memory->note_copy(sizeof(row));return true;
  };
  const auto check_preparation=[&]() noexcept {
    uint64_t prepared{},total{};
    return (checked_add(preserving->collection_work,preserving->protection_work,prepared)&&
      checked_add(report.work,prepared,total)&&total<=kernel.work.max_work)||
      fail(err,errc::overflow,report.work,"RS preserving preparation work accounting overflows");
  };
  const auto prepare_protection=[&]() noexcept {
    if(!preserving||protection)return true;
    if(!take())return false;
    const rs_fold* sources[64]{};buffer<uint64_t> cuts{query,true};
    const auto copied=[&](uint64_t count) noexcept {
      if(!checked_add(preserving->extra_copy_bytes,count,preserving->extra_copy_bytes))
        return fail(err,errc::overflow,0,"RS preserving preparation copies overflow");
      query.note_copy(count);return true;
    };
    for(size_t i=0;i<previous->donors.size();++i){
      if(!take())return false;
      sources[i]=previous->donors[i];if(!copied(sizeof(rs_fold*)))return false;
    }
    if(coupled){
      const bool collected=conditional_protected_cuts(coupled->builder.value,previous->carrier,coupled->binding,
        query,remaining(),preserving->collection_work,report.cancelled,cuts,err);
      coupled->plan_work=preserving->collection_work;
      if(!check_preparation()||!collected)return false;
    }else{
      auto limits=owner.limits;limits.kernel=remaining();
      const bool collected=rs_part_family::collect_chart_common_clades(previous->carrier,sources,previous->donors.size(),
        {min_leaves,max_leaves},query,limits,cuts,preserving->common,err);
      preserving->collection_work=preserving->common.work;report.cancelled=report.cancelled||preserving->common.cancelled;
      if(!check_preparation()||!collected)return false;
      if(!preserving->common.completed||!preserving->common.observations_compatible||cuts.size()!=preserving->common.common_ports)
        return fail(err,errc::invalid_graph,0,"RS preserving common-clade collection is incomplete");
    }
    const auto append=[&](uint64_t cut) noexcept {return take()&&cuts.push(cut,err)&&copied(sizeof(cut));};
    if(!coupled&&!append(previous->cut))return false;
    if(!coupled&&owner.mode==rs_part_bank_mode::strict){
      const auto* node=previous->carrier.node(previous->cut);
      if(!node||node->partition_count!=1)return fail(err,errc::invalid_graph,previous->cut,"RS preserving primary anchor is not fixed");
      const auto* part=previous->carrier.partition(node->partitions_begin);
      if(!part||part->slot_count!=2)return fail(err,errc::invalid_graph,previous->cut,"RS preserving primary anchor is not binary");
      for(unsigned side=0;side<2;++side){
        if(!take())return false;
        const auto* slot=previous->carrier.slot(part->slots_begin+side);
        if(!slot||slot->alternative_count!=1)return fail(err,errc::invalid_graph,side,"RS preserving primary child is not fixed");
        if(!append(previous->carrier.alternative(slot->alternatives_begin)))return false;
      }
    }
    auto* allocation=query.allocate(sizeof(rs_locus_protection),err);if(!allocation)return false;
    protection=::new(allocation) rs_locus_protection{query};
    const bool indexed=protection->initialize(previous->carrier,cuts.data(),cuts.size(),remaining(),preserving->protection,err);
    preserving->protection_work=preserving->protection.work;report.cancelled=report.cancelled||preserving->protection.cancelled;
    if(!check_preparation()||!indexed)return false;
    return preserving->protection.completed||fail(err,errc::invalid_graph,0,"RS preserving index is incomplete");
  };
  const auto push_row=[&](auto& rows,const auto& row) noexcept {
    const auto bytes_before=trace->memory->current(),copies_before=trace->memory->tracked_copy_bytes();
    const bool pushed=rows.push(row,err);if(pushed)trace->memory->note_copy(sizeof(row));
    const auto charge=trace->memory->current()-bytes_before,copies=trace->memory->tracked_copy_bytes()-copies_before;
    if(!checked_add(trace->charge_bytes,charge,trace->charge_bytes)||!checked_add(trace->copy_bytes,copies,trace->copy_bytes))
      return fail(err,errc::overflow,0,"RS accumulation trace accounting overflows");
    return pushed;
  };
  const auto update_row=[&](auto& rows,size_t index,const auto& row) noexcept {
    if(!trace)return true;
    if(!checked_add(trace->copy_bytes,sizeof(row),trace->copy_bytes))
      return fail(err,errc::overflow,index,"RS accumulation row copies overflow");
    rows[index]=row;trace->memory->note_copy(sizeof(row));return true;
  };
  const auto push_preserving=[&](const rs_part_bank_preserving_proposal& row) noexcept {
    if(!preserving_trace)return true;
    const auto before=trace->memory->current(),copies=trace->memory->tracked_copy_bytes();
    const bool pushed=preserving_trace->preserving.push(row,err);if(pushed)trace->memory->note_copy(sizeof(row));
    return (checked_add(preserving_trace->preserving_charge_bytes,trace->memory->current()-before,
        preserving_trace->preserving_charge_bytes)&&
      checked_add(preserving_trace->preserving_copy_bytes,trace->memory->tracked_copy_bytes()-copies,
        preserving_trace->preserving_copy_bytes))?
      pushed:fail(err,errc::overflow,0,"RS preserving trace accounting overflows");
  };
  const auto update_preserving=[&](size_t index,const rs_part_bank_preserving_proposal& row) noexcept {
    if(!preserving_trace)return true;
    if(!checked_add(preserving_trace->preserving_copy_bytes,sizeof(row),preserving_trace->preserving_copy_bytes))
      return fail(err,errc::overflow,index,"RS preserving trace row copies overflow");
    preserving_trace->preserving[index]=row;trace->memory->note_copy(sizeof(row));return true;
  };
  const auto seal_preserving_trace=[&]() noexcept {
    if(!preserving_trace)return true;
    uint64_t loci{},proposals{},extra{},capacity{},copies{},charge{};
    if(!checked_mul(trace->loci.capacity(),sizeof(rs_part_bank_accumulate_locus),loci)||
       !checked_mul(trace->proposals.capacity(),sizeof(rs_part_bank_accumulate_proposal),proposals)||
       !checked_mul(preserving_trace->preserving.capacity(),sizeof(rs_part_bank_preserving_proposal),extra)||
       !checked_add(loci,proposals,capacity)||!checked_add(capacity,extra,capacity)||
       !checked_add(trace->copy_bytes,preserving_trace->preserving_copy_bytes,copies)||
       !checked_add(trace->charge_bytes,preserving_trace->preserving_charge_bytes,charge))
      return fail(err,errc::overflow,0,"RS preserving trace totals overflow");
    preserving_trace->copy_bytes=copies;preserving_trace->capacity_bytes=capacity;preserving_trace->charge_bytes=charge;
    preserving->trace_copy_bytes=copies;preserving->trace_capacity_bytes=capacity;preserving->trace_charge_bytes=charge;
    preserving->preserving_trace_copy_bytes=preserving_trace->preserving_copy_bytes;return true;
  };
  const auto execute=[&](rs_locus_selection_index* selection_index) noexcept {
    bool index_ready{};
    if(!take())return false;
    if(previous->donors.size()>64||previous->number!=previous->donors.size()+1)
      return fail(err,errc::invalid_graph,0,"RS accumulation bank source/version invariant is invalid");
    for(uint64_t locus=0;locus<max_loci;++locus){
      if(!take())return false;
      rs_part_bank_accumulate_locus locus_row{};locus_row.ordinal=locus;
      locus_row.initial_rng_state=locus_row.final_rng_state=report.attempted_rng_state;
      locus_row.first_proposal=report.draws_attempted;const auto locus_index=trace?trace->loci.size():0;
      if(trace&&!push_row(trace->loci,locus_row))return false;
      const auto conditional_locus_index=coupled&&coupled->trace?coupled->trace->loci.size():0;
      if(coupled&&coupled->trace){rs_conditional_accumulation_locus_row initial{};initial.ordinal=locus;
        initial.first_proposal=report.draws_attempted;if(!conditional_push(coupled->trace->loci,initial))return false;}
      const auto locus_ok=[&]() noexcept {
        ++report.loci_attempted;locus_row.attempted=true;
        uint64_t preparation_work{};bool selected{};
        if(selection_index){
          if(!index_ready){
            rs_locus_selection_index_metrics preparation{};
            index_ready=selection_index->initialize(previous->carrier,min_leaves,max_leaves,remaining(),preparation,err);
            if(coupled)coupled->report.selection_index=preparation;
            preparation_work=preparation.work;report.cancelled=report.cancelled||preparation.cancelled;
            // Spend preparation before obtaining the next allowance. Failure
            // never retries the scan or refuels the draw/row-read phase.
            if(!consume(preparation_work,report.selection_work))return false;
            if(!index_ready){
              report.selection={};report.selection.status=preparation.status;
              report.selection.min_leaves=min_leaves;report.selection.max_leaves=max_leaves;
              report.selection.classes=previous->carrier.observations().class_count();
              report.selection.sites=previous->carrier.observations().site_count();
              report.selection.logical_leaves=previous->carrier.observations().leaf_count();
              report.selection.eligible_loci=preparation.eligible_loci;report.selection.cancelled=preparation.cancelled;
              report.selection.initial_rng_state=report.selection.final_rng_state=report.attempted_rng_state;
            }
          }
          if(index_ready)selected=selection_index->select(report.attempted_rng_state,remaining(),report.selection,err);
        }else selected=previous->carrier.select_spr_locus(min_leaves,max_leaves,report.attempted_rng_state,
            remaining(),report.selection,err);
        const auto selection_work=report.selection.work;
        if(!checked_add(report.selection.work,preparation_work,report.selection.work)||
           !checked_add(report.selection.scan_work,preparation_work,report.selection.scan_work))
          return fail(err,errc::overflow,locus,"RS accumulation locus preparation work overflows");
        locus_row.eligible_loci=report.selection.eligible_loci;locus_row.selected_ordinal=report.selection.selected_ordinal;
        locus_row.cut=report.selection.selected_cut;locus_row.part_leaves=report.selection.part_leaves;
        locus_row.child_leaves[0]=report.selection.child_leaves[0];locus_row.child_leaves[1]=report.selection.child_leaves[1];
        locus_row.selected=report.selection.selected;locus_row.no_eligible=report.selection.no_eligible;
        locus_row.selection_work=report.selection.work;locus_row.rng_draws=report.selection.rng_draws;
        report.cancelled=report.cancelled||report.selection.cancelled;
        if(!checked_add(report.rng_draws,report.selection.rng_draws,report.rng_draws))
          return fail(err,errc::overflow,locus,"RS accumulation RNG count overflows");
        if(!consume(selection_work,report.selection_work)||!selected)return false;
        if(report.selection.no_eligible){report.no_eligible_loci=true;return true;}
        if(!report.selection.completed||!report.selection.selected)
          return fail(err,errc::invalid_graph,locus,"RS accumulation locus selection is incomplete");
        if(!prepare_protection())return false;
        for(uint64_t draw=0;draw<draws;++draw){
          if(!take())return false;
          rs_part_bank_accumulate_proposal row{};row.locus=locus;row.draw=draw;
          row.initial_rng_state=row.final_rng_state=report.attempted_rng_state;
          const auto row_index=trace?trace->proposals.size():0;
          if(trace&&!push_row(trace->proposals,row))return false;
          const auto conditional_proposal_index=coupled&&coupled->trace?coupled->trace->proposals.size():0;
          rs_conditional_accumulation_proposal_row conditional_proposal{};
          if(coupled){
            coupled->proposal_update={};conditional_proposal.locus=locus;conditional_proposal.draw=draw;
            conditional_proposal.bank_before_version=previous->number+report.sources_staged;
            conditional_proposal.builder_before_version=coupled->builder.accumulation.basis_builder_version+report.sources_staged;
            conditional_proposal.bank_candidate_version=conditional_proposal.bank_before_version;
            conditional_proposal.builder_candidate_version=conditional_proposal.builder_before_version;
            if(coupled->trace&&!conditional_push(coupled->trace->proposals,conditional_proposal))return false;
          }
          rs_part_bank_preserving_proposal preserving_row{};preserving_row.proposal_index=report.draws_attempted;
          const auto preserving_index=preserving_trace?preserving_trace->preserving.size():0;
          if(!push_preserving(preserving_row))return false;
          const bool proposed=[&]() noexcept {
            uint64_t extra{},reserved{};
            if(!checked_add(options_.score_bytes,options_.output_bytes,extra)||
               !checked_add(reserved_bytes(),extra,reserved))
              return fail(err,errc::overflow,draw,"RS accumulation output reservations overflow");
            if(reserved>report.reserved_bytes)report.reserved_bytes=reserved;
            if(!admission(extra,false,err))return false;
            uint64_t proposal_live_before{};
            if(coupled){
              for(const auto* h=rs_budgets_;h;h=h->next){
                if(&h->budget==&coupled->builder.domain->budget)continue;
                if(!take()||!conditional_sum(proposal_live_before,h->budget.current(),err))return false;
              }
              if(proposal_live_before<coupled->proposal_baseline_current)
                return fail(err,errc::invalid_graph,draw,"conditional proposal roots retired outside their transaction");
              proposal_live_before-=coupled->proposal_baseline_current;
            }
            auto* allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!allocation)return false;
            auto* holder=::new(allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;
            rs_fold proposal{};++report.draws_attempted;++locus_row.proposals_attempted;row.attempted=true;
            const load_options output{.memory=&holder->budget,.storage=options_.storage,.workers=1,
              .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
            bool generated{};
            if(preserving){
              preserving_row.attempted=true;
              generated=proposal.spr_locus_preserving_materialize_from(*protection,report.selection.selected_cut,draw%2,
                report.attempted_rng_state,output,query,remaining(),preserving->proposal,err);
              if(!checked_add(report.report_copy_bytes,sizeof(report.proposal),report.report_copy_bytes))
                return fail(err,errc::overflow,draw,"RS preserving proposal report copies overflow");
              report.proposal=preserving->proposal.proposal;memory_->note_copy(sizeof(report.proposal));
              const auto& sampled=preserving->proposal;
              preserving_row.raw_moves[0]=sampled.proposal.eligible_moves[0];preserving_row.raw_moves[1]=sampled.proposal.eligible_moves[1];
              preserving_row.preserving_moves[0]=sampled.preserving_moves[0];preserving_row.preserving_moves[1]=sampled.preserving_moves[1];
              preserving_row.selected_raw_ordinal=sampled.proposal.selected_ordinal;
              preserving_row.selected_preserving_ordinal=sampled.selected_preserving_ordinal;
              preserving_row.count_work=sampled.count_work;preserving_row.select_work=sampled.select_work;
              preserving_row.filter_work=sampled.filter_work;preserving_row.source_copy_bytes=sampled.source_copy_bytes;
              preserving_row.tested_pairs=sampled.tested_pairs;preserving_row.accepted_pairs=sampled.accepted_pairs;
              preserving_row.raw_counts_completed=sampled.raw_counts_completed;preserving_row.counts_completed=sampled.counts_completed;
              preserving_row.raw_empty=sampled.raw_empty;preserving_row.no_preserving_pair=sampled.no_preserving_pair;
              preserving_row.completed=sampled.completed;preserving_row.cancelled=sampled.proposal.cancelled;
            }else generated=proposal.spr_locus_materialize_from(previous->carrier,report.selection.selected_cut,draw%2,
              report.attempted_rng_state,output,query,remaining(),report.proposal,err);
            row.slot=report.proposal.selected_slot;row.ordinal=report.proposal.selected_ordinal;
            row.cut=report.proposal.selected_cut;row.target=report.proposal.selected_target;
            row.rng_draws=report.proposal.rng_draws;row.generation_work=report.proposal.work;
            row.materialized=report.proposal.materialized;row.no_eligible=report.proposal.no_eligible;
            if(coupled){uint64_t peak{};
              if(!checked_add(proposal_live_before,holder->budget.peak(),peak))
                return fail(err,errc::overflow,draw,"conditional proposal peak overflows");
              if(peak>coupled->report.proposal_peak_bytes)coupled->report.proposal_peak_bytes=peak;
            }
            report.cancelled=report.cancelled||report.proposal.cancelled;
            if(!checked_add(report.rng_draws,row.rng_draws,report.rng_draws)||
               !checked_add(report.proposal_output_peak_sum,holder->budget.peak(),report.proposal_output_peak_sum)||
               !checked_add(report.proposal_output_copy_bytes,holder->budget.tracked_copy_bytes(),report.proposal_output_copy_bytes)||
               !checked_add(report.proposal_output_allocations,holder->budget.allocation_count(),report.proposal_output_allocations))
              return fail(err,errc::overflow,draw,"RS accumulation proposal metrics overflow");
            if(!consume(report.proposal.work,report.proposal_work)||!generated)return false;
            if(preserving&&preserving->proposal.no_preserving_pair){
              if(!preserving->proposal.completed||!preserving->proposal.counts_completed||
                  !report.proposal.completed||report.proposal.materialized||proposal.usable()||report.proposal.rng_draws)
                return fail(err,errc::invalid_graph,draw,"RS preserving empty domain is not complete and unmaterialized");
              ++preserving->no_preserving_proposals;return true;
            }
            if(report.proposal.no_eligible)return true;
            if(!report.proposal.completed||!row.materialized||report.proposal.verified||
                report.proposal.verification.completed||!proposal.usable())
              return fail(err,errc::invalid_graph,draw,"RS accumulation proposal is not an unscored complete whole");
            ++report.materialized;auto* base=staged?staged:previous;const rs_fold* sources[64]{};
            for(size_t i=0;i<base->donors.size();++i){
              if(!take())return false;
              if(!checked_add(report.input_copy_bytes,sizeof(rs_fold*),report.input_copy_bytes))
                return fail(err,errc::overflow,i,"RS accumulation input copies overflow");
              sources[i]=base->donors[i];query.note_copy(sizeof(rs_fold*));
            }
            auto inspection_limits=owner.limits;inspection_limits.kernel=remaining();
            bool inspected{};
            if(coupled){
              rs_conditional_chart_update_metrics update{};
              inspected=rs_conditional_chart_detail::configuration_access::append_candidate(
                coupled->candidate,proposal,query,remaining(),update,err,&coupled->limits);
              report.inspection={};report.inspection.work=update.update.work;
              report.inspection.completed=inspected;report.inspection.observations_compatible=inspected;
              report.inspection.admissible=inspected;report.inspection.whole_duplicate=update.update.whole_duplicate;
              if(!conditional_sum(coupled->builder_work,update.update.work,err)||
                 !conditional_update(coupled->report.update,update,err))inspected=false;
              coupled->proposal_update=update;
            }else inspected=rs_part_family::inspect_chart_source(previous->carrier,sources,base->donors.size(),proposal,
              {min_leaves,max_leaves},query,inspection_limits,report.inspection,err);
            row.inspection_work=report.inspection.work;row.inspection_completed=report.inspection.completed;
            row.observations_compatible=report.inspection.observations_compatible;row.admissible=report.inspection.admissible;
            row.common_ports=report.inspection.common_ports;row.preserved_ports=report.inspection.preserved_ports;
            row.missing_cut=report.inspection.missing_cut;report.cancelled=report.cancelled||report.inspection.cancelled;
            if(!consume(row.inspection_work,report.inspection_work)||!inspected)return false;
            if(!report.inspection.completed)
              return fail(err,errc::invalid_graph,draw,"RS accumulation inspection did not complete");
            if(!row.observations_compatible)
              return fail(err,errc::invalid_graph,draw,"RS accumulation generated observations or policy differ");
            if(!row.admissible){
              if(preserving)return fail(err,errc::invalid_graph,row.missing_cut,"RS preserving proposal removed a protected common clade");
              row.rejected=true;++report.rejected;return true;
            }
            ++report.admissible;
            if(report.inspection.whole_duplicate){row.whole_duplicate=true;++report.duplicates;return true;}
            if(base->donors.size()>=64||base->donors.size()>=owner.limits.max_sources)
              return fail(err,errc::resource_limit,base->donors.size(),"RS accumulation source limit reached");
            uint64_t next_version{};
            if(!checked_add(base->number,1,next_version))return fail(err,errc::overflow,draw,"RS accumulation version exhausted");
            rs_part_bank_owner::version* next{};resident_rs_part_bank_report addition{};
            const bool added=owner.stage(previous->carrier,base,&proposal,previous->cut,remaining(),query,next,addition,err,
              nullptr,coupled?&coupled->limits:nullptr);
            row.stage_work=addition.work;report.preparation=addition.preparation;
            row.append=report.append=addition.append;
            report.report_copy_bytes+=sizeof(report.preparation)+2*sizeof(report.append);
            memory_->note_copy(sizeof(report.preparation)+2*sizeof(report.append));
            if(!checked_add(report.append_work,addition.append.work,report.append_work)||
               !checked_add(report.append_copy_bytes,addition.append.metadata_copy_bytes,report.append_copy_bytes)||
               !checked_add(report.family_reuses,uint64_t(addition.append.family_reused),report.family_reuses)||
               !checked_add(report.context_reuses,uint64_t(addition.append.context_reused),report.context_reuses)||
               !checked_add(report.seed_reuses,uint64_t(addition.append.seed_reused),report.seed_reuses)||
               !checked_add(report.context_rows_reused,addition.append.context_rows_reused,report.context_rows_reused)||
               !checked_add(report.new_primary_options,addition.append.new_options,report.new_primary_options)||
               !checked_add(report.new_primary_partitions,addition.append.new_partitions,report.new_primary_partitions)){
              owner.destroy(next);return fail(err,errc::overflow,draw,"RS accumulation preparation reuse counters overflow");
            }
            report.cancelled=report.cancelled||addition.cancelled||addition.preparation.cancelled;
            if(!consume(addition.work,report.stage_work)||!added){owner.destroy(next);return false;}
            if(next->donors.size()!=base->donors.size()+1||next_version!=next->donors.size()+1||
               next->metrics.derivations<base->metrics.derivations){
              owner.destroy(next);return fail(err,errc::invalid_graph,draw,"RS accumulation staged family/version is inconsistent");
            }
            if(!take()){owner.destroy(next);return false;}
            row.primary_changed=next->metrics.derivations>base->metrics.derivations;
            if(row.primary_changed)++report.primary_changes;
            next->number=next_version;owner.destroy(staged);staged=next;row.staged=true;++report.sources_staged;return true;
          }();
          if(!checked_add(locus_row.rng_draws,row.rng_draws,locus_row.rng_draws)){
            fail(err,errc::overflow,draw,"RS accumulation locus RNG count overflows");return false;
          }
          row.final_rng_state=report.attempted_rng_state;row.cancelled=report.cancelled;row.completed=proposed;
          if(proposed){++report.proposals_completed;++locus_row.proposals_completed;}
          const auto saved_error=err;const bool recorded=trace?update_row(trace->proposals,row_index,row):true;
          const bool preserving_recorded=update_preserving(preserving_index,preserving_row);
          bool conditional_recorded=true;
          if(coupled&&coupled->trace){
            if(preserving_row.attempted)conditional_proposal.generation=preserving->proposal;
            conditional_proposal.update=coupled->proposal_update.update;
            conditional_proposal.whole_duplicate=row.whole_duplicate;conditional_proposal.staged=row.staged;
            conditional_proposal.completed=proposed;conditional_proposal.cancelled=report.cancelled;
            conditional_proposal.bank_candidate_version+=uint64_t(row.staged);
            if(coupled->proposal_update.update.attempted)
              conditional_proposal.builder_candidate_version=coupled->proposal_update.update.after.version;
            conditional_recorded=conditional_row(coupled->trace->proposals,conditional_proposal_index,conditional_proposal);
          }
          if(!proposed)err=saved_error;
          reclaim_rs_budgets();if(!proposed||!recorded||!preserving_recorded||!conditional_recorded)return false;
          if(row.no_eligible||(preserving&&preserving_row.no_preserving_pair))break;
        }
        return true;
      }();
      locus_row.final_rng_state=report.attempted_rng_state;locus_row.completed=locus_ok;locus_row.cancelled=report.cancelled;
      if(locus_ok)++report.loci_completed;
      const auto saved_error=err;
      const bool recorded=trace?update_row(trace->loci,locus_index,locus_row):true;
      bool conditional_recorded=true;
      if(coupled&&coupled->trace){rs_conditional_accumulation_locus_row value{};
        value.ordinal=locus;value.first_proposal=locus_row.first_proposal;
        value.proposals_attempted=locus_row.proposals_attempted;value.proposals_completed=locus_row.proposals_completed;
        value.selection=report.selection;value.completed=locus_ok;value.cancelled=report.cancelled;
        conditional_recorded=conditional_row(coupled->trace->loci,conditional_locus_index,value);}
      if(!locus_ok)err=saved_error;
      if(!locus_ok||!recorded||!conditional_recorded)return false;
      if(report.no_eligible_loci)break;
    }
    if(!seal_preserving_trace()||!take())return false;
    // Nothing fallible follows joint publication. The proposal stream is
    // returned metadata; this bank's primary-anchor continuation is unchanged.
    if(staged){
      if(coupled){coupled->bank_candidate=staged;staged=nullptr;}
      else{owner.active=staged;staged=previous;report.sources_published=report.sources_staged;
        report.published=report.source_added=true;report.primary_changed=owner.active->metrics.derivations>previous->metrics.derivations;}
    }
    return true;
  };
  const bool completed=[&]() noexcept {
    if(max_loci<2)return execute(nullptr);
    // Only multi-locus batches construct this owner. Its complete table and
    // pin retire before query metrics and bank/backing reclamation below.
    rs_locus_selection_index selection_index{query};return execute(&selection_index);
  }();
  owner.destroy(staged);
  if(protection){protection->~rs_locus_protection();query.deallocate(protection);}
  reclaim_rs_budgets();report.controller=budget_metrics(owner.controller);report.query=budget_metrics(query);
  error inspect_error{};(void)inspect_rs_part_bank(handle,report.after,inspect_error);
  report.report_copy_bytes+=sizeof(report.after);memory_->note_copy(sizeof(report.after));
  if(trace){
    uint64_t loci_bytes{},proposal_bytes{};
    // Both live buffer payloads are disjoint allocations in one bounded owner;
    // their sum cannot exceed its already checked current allocation charge.
    (void)checked_mul(trace->loci.capacity(),sizeof(rs_part_bank_accumulate_locus),loci_bytes);
    (void)checked_mul(trace->proposals.capacity(),sizeof(rs_part_bank_accumulate_proposal),proposal_bytes);
    (void)checked_add(loci_bytes,proposal_bytes,trace->capacity_bytes);
    trace->completed=completed;report.trace_copy_bytes=trace->copy_bytes;
    report.trace_capacity_bytes=trace->capacity_bytes;report.trace_charge_bytes=trace->charge_bytes;
  }
  if(preserving_trace){
    if(!completed){const auto saved_error=err;(void)seal_preserving_trace();err=saved_error;}
    preserving_trace->completed=completed;
  }
  summarize_preserving();
  if(!completed)return rejected();
  report.completed=report.next_rng_available=true;report.next_rng_state=report.attempted_rng_state;
  report.status=rs_status::complete;report.stop=report.no_eligible_loci?
    rs_part_bank_accumulate_stop::no_eligible:rs_part_bank_accumulate_stop::locus_limit;err={};return true;
}

bool workspace::continue_rs_conditional_chart_accumulation(rs_conditional_chart_builder_handle handle,uint64_t max_loci,
    resident_rs_conditional_accumulation_report& report,error& err,ogi::stop_token token,
    rs_conditional_accumulation_trace* trace) noexcept {
  using access=rs_conditional_chart_detail::configuration_access;
  rs_conditional_accumulation_info before{};
  if(!inspect_rs_conditional_chart_accumulation(handle,before,err))return false;
  if(!before.stream.configured)return fail(err,errc::unsupported,0,"conditional accumulation is not configured");
  if(!before.current)return fail(err,errc::invalid_graph,0,"conditional accumulation basis is stale");
  auto& builder=*conditional_chart_builder_;auto& bank=*part_bank_;const auto saved=builder.accumulation;
  if(saved.work>saved.max_work)return fail(err,errc::invalid_graph,0,"conditional accumulation used WORK is invalid");
  if(!max_loci){
    resident_rs_conditional_accumulation_report value{};value.builder=handle;value.bank=builder.bank;
    value.before=value.after=before;value.effective_work=saved.max_work;
    value.controller=budget_metrics(bank.controller);value.domain=budget_metrics(builder.domain->budget);
    value.initial_rng_state=value.attempted_rng_state=value.next_rng_state=saved.next_rng_state;
    value.status=rs_status::complete;value.stop=rs_conditional_accumulation_stop::observed;value.completed=true;
    report=value;err={};return true;
  }
  detail::conditional_bank_binding binding{};if(!describe_conditional_accumulation_bank(builder.bank,binding,err))return false;
  rs_conditional_chart_detail::configuration config{};if(!access::builder(builder.value,config,err))return false;
  const auto fits=[&](const rs_part_family_limits& limits) noexcept {
    return saved.max_work<=limits.kernel.work.max_work&&saved.max_classes<=limits.kernel.max_classes&&
      saved.tile_classes<=limits.kernel.tile_classes&&saved.max_sources<=limits.max_sources&&
      saved.max_options<=limits.max_options&&saved.max_derivations<=limits.max_derivations;
  };
  if(saved.max_work>options_.max_node_site_work||saved.max_classes>options_.max_active_sites||
     saved.tile_classes>options_.tile_sites||!fits(binding.limits)||!fits(config.limits)||
     saved.bank_controller_limit_bytes!=bank.controller.limit()||saved.domain_limit_bytes!=builder.domain->budget.limit()||
     saved.query_limit_bytes!=options_.score_bytes||saved.proposal_output_limit_bytes!=options_.output_bytes)
    return fail(err,errc::resource_limit,0,"conditional accumulation frozen policy differs from current workspace roles");
  if(trace){
    if(!trace->memory||trace->memory==memory_||trace->memory==&bank.controller||access::uses_budget(builder.value,trace->memory))
      return fail(err,errc::invalid_graph,0,"conditional accumulation trace aliases a retained owner");
    for(const auto* h=rs_budgets_;h;h=h->next)if(trace->memory==&h->budget)
      return fail(err,errc::invalid_graph,0,"conditional accumulation trace aliases source or output storage");
  }
  if(!admission(options_.score_bytes,false,err))return false;
  report={};report.builder=handle;report.bank=builder.bank;report.before=report.after=before;
  report.requested_loci=max_loci;report.requested_proposals_available=checked_mul(max_loci,saved.draws_per_locus,report.requested_proposals);
  if(!report.requested_proposals_available)report.requested_proposals=0;
  report.effective_work=saved.max_work;report.initial_rng_state=report.attempted_rng_state=report.next_rng_state=saved.next_rng_state;
  report.attempted=true;timer elapsed{report.total_ns};if(trace)trace->reset();
  rs_conditional_chart_metrics original{};
  if(!builder.value.inspect(original,err))return false;
  report.update.update.before=report.update.update.after=original.owner;
  report.update.before_active_words=report.update.after_active_words=original.active_words;
  report.update.before_active_words_available=report.update.after_active_words_available=original.active_words_available;
  report.update.mandatory_ports=original.mandatory_ports;report.update.optional_ports=original.optional_ports;
  const auto bank_copies=bank.controller.tracked_copy_bytes(),domain_copies=builder.domain->budget.tracked_copy_bytes();
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{token,stop},workspace_stop{options_.cancellation,stop};
  rs_context_limits allowance{.work={saved.max_work-saved.work},.max_classes=saved.max_classes,
    .tile_classes=saved.tile_classes,.cancellation=cancellation.get_token()};
  resident_rs_part_bank_preserving_report native{};
  const auto control=[&]() noexcept {
    const auto start=report.work;const bool result=bank_work(allowance,report.work,report.cancelled,err);
    report.control_work+=report.work-start;return result;
  };
  bool committed{};
  const bool completed=[&]() noexcept {
    conditional_accumulation_batch batch{bank,builder,report,trace};batch.binding=binding;
    batch.limits={{.work={saved.max_work},.max_classes=saved.max_classes,.tile_classes=saved.tile_classes},
      saved.max_sources,saved.max_options,saved.max_derivations};
    if(!control()||!control())return false;
    if(!access::fork(builder.value,batch.candidate,err))return false;
    for(const auto* h=rs_budgets_;h;h=h->next){
      if(!control())return false;
      if(&h->budget!=&builder.domain->budget&&!conditional_sum(batch.proposal_baseline_current,h->budget.current(),err))return false;
    }
    // Keep room for the three actual final validation/commit control gates.
    // Reservation is not WORK until those gates are actually executed.
    if(allowance.work.max_work-report.work<3)
      return fail(err,errc::resource_limit,report.work,"conditional accumulation cannot admit a complete transaction boundary");
    auto delegated=allowance;delegated.work.max_work-=report.work+3;
    const bool accumulated=accumulate_rs_part_bank_chart_selected(builder.bank,saved.next_rng_state,max_loci,
      saved.draws_per_locus,saved.min_leaves,saved.max_leaves,delegated,native.accumulation,err,
      nullptr,&native,nullptr,&batch);
    const auto& a=native.accumulation;
    if(!conditional_sum(report.work,native.work,err))return false;
    if(a.control_work<batch.trace_work||a.inspection_work!=batch.builder_work)
      return fail(err,errc::invalid_graph,0,"conditional accumulation nested phase accounting differs");
    report.control_work+=a.control_work-batch.trace_work;report.plan_work=native.collection_work;
    report.selection_work=a.selection_work;report.protection_work=native.protection_work;
    report.proposal_work=a.proposal_work;report.bank_work=a.stage_work;report.builder_work=batch.builder_work;
    report.trace_work=batch.trace_work;report.initial_rng_state=a.initial_rng_state;report.attempted_rng_state=a.attempted_rng_state;
    report.rng_draws=a.rng_draws;report.loci_attempted=a.loci_attempted;report.loci_completed=a.loci_completed;
    report.proposals_attempted=a.draws_attempted;report.proposals_completed=a.proposals_completed;
    report.materialized=a.materialized;report.whole_duplicates=a.duplicates;report.no_preserving_pairs=native.no_preserving_proposals;
    report.sources_staged=a.sources_staged;report.last_locus=a.selection;report.last_proposal=native.proposal;
    report.protection=native.protection;report.reserved_bytes=a.reserved_bytes;report.cancelled=report.cancelled||a.cancelled;
    report.query=a.query;
    if(trace){
      uint64_t left{},right{};
      if(!checked_mul(trace->loci.capacity(),sizeof(rs_conditional_accumulation_locus_row),left)||
         !checked_mul(trace->proposals.capacity(),sizeof(rs_conditional_accumulation_proposal_row),right)||
         !checked_add(left,right,trace->capacity_bytes))return fail(err,errc::overflow,0,"conditional trace capacity overflows");
      report.trace_copy_bytes=trace->copy_bytes;
    }
    uint64_t copies=bank.controller.tracked_copy_bytes()-bank_copies;
    if(!conditional_sum(copies,builder.domain->budget.tracked_copy_bytes()-domain_copies,err)||
       !conditional_sum(copies,a.query.tracked_copy_bytes,err)||
       !conditional_sum(copies,a.proposal_output_copy_bytes,err)||
       !conditional_sum(copies,report.trace_copy_bytes,err))return false;
    report.copied_bytes=copies;
    // Measured retained-builder relocation subset, not global growth.
    report.growth_copy_bytes=report.update.update.growth_copied_bytes;
    if(!accumulated)return false;
    if(!control())return false;
    rs_conditional_chart_metrics candidate{};if(!batch.candidate.inspect(candidate,err))return false;
    auto* selected=batch.bank_candidate?batch.bank_candidate:bank.active;
    if(selected->number!=binding.version+a.sources_staged||candidate.owner.version!=config.number+a.sources_staged||
       selected->donors.size()!=binding.donors+a.sources_staged||candidate.owner.donors!=selected->donors.size())
      return fail(err,errc::invalid_graph,0,"conditional accumulation staged rosters or versions diverge");
    if(!control())return false;
    auto next=saved;
    if(!conditional_sum(next.batches_committed,1,err)||!conditional_sum(next.loci_committed,a.loci_completed,err)||
       !conditional_sum(next.proposals_committed,a.proposals_completed,err)||!conditional_sum(next.sources_committed,a.sources_staged,err))return false;
    next.basis_bank_version=selected->number;next.basis_builder_version=candidate.owner.version;next.next_rng_state=a.next_rng_state;
    if(!control())return false;
    // Scalar phase sums cannot exceed the already enforced remaining cap.
    uint64_t phase_sum{};
    const uint64_t phases[]{report.control_work,report.plan_work,report.selection_work,report.protection_work,
      report.proposal_work,report.bank_work,report.builder_work,report.trace_work};
    for(auto value:phases)if(!conditional_sum(phase_sum,value,err))return false;
    if(phase_sum!=report.work||report.work>saved.max_work-saved.work)
      return fail(err,errc::invalid_graph,0,"conditional accumulation final phase sum differs");
    uint64_t* targets[]{&next.control_work,&next.plan_work,&next.selection_work,&next.protection_work,
      &next.proposal_work,&next.bank_work,&next.builder_work,&next.trace_work};
    for(size_t i=0;i<8;++i)if(!conditional_sum(*targets[i],phases[i],err))return false;
    if(!conditional_sum(next.work,report.work,err))return false;
    report.after=before;report.after.stream=next;report.after.current_bank_version=next.basis_bank_version;
    report.after.current_builder_version=next.basis_builder_version;report.after.current=true;
    report.update.update.after=candidate.owner;report.next_rng_state=next.next_rng_state;
    report.sources_published=a.sources_staged;report.published=a.sources_staged!=0;
    report.status=rs_status::complete;report.stop=a.no_eligible_loci?rs_conditional_accumulation_stop::no_eligible:
      rs_conditional_accumulation_stop::locus_limit;report.completed=report.stream_committed=true;
    if(trace)trace->completed=true;
    // One serial nonfallible boundary. Candidate destructors retire old pins
    // after all three owners have been assigned; no callback/error follows.
    if(batch.bank_candidate){auto* retired=bank.active;bank.active=batch.bank_candidate;batch.bank_candidate=retired;}
    access::exchange(builder.value,batch.candidate);builder.accumulation=next;committed=true;err={};return true;
  }();
  if(!committed){
    // Failed attempts debit only executed WORK, preserving completed RNG and
    // both published domains. All candidate owners are already destroyed.
    auto next=saved;uint64_t sum{};
    const uint64_t phases[]{report.control_work,report.plan_work,report.selection_work,report.protection_work,
      report.proposal_work,report.bank_work,report.builder_work,report.trace_work};
    uint64_t* targets[]{&next.control_work,&next.plan_work,&next.selection_work,&next.protection_work,
      &next.proposal_work,&next.bank_work,&next.builder_work,&next.trace_work};
    bool valid=report.work<=saved.max_work-saved.work;
    for(size_t i=0;i<8;++i)valid=checked_add(sum,phases[i],sum)&&checked_add(*targets[i],phases[i],*targets[i])&&valid;
    valid=valid&&sum==report.work&&checked_add(next.work,report.work,next.work);
    if(valid)builder.accumulation=next;
    else fail(err,errc::invalid_graph,0,"conditional failed-prefix accounting is inconsistent");
    report.after=before;report.after.stream=builder.accumulation;report.sources_published=0;
    report.update.update.after=report.update.update.before;report.completed=report.published=report.stream_committed=false;
    report.update.update.completed=false;
    report.stop_error=err;report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.stop=report.cancelled?rs_conditional_accumulation_stop::cancelled:
      err.code==errc::resource_limit?rs_conditional_accumulation_stop::resource_limit:rs_conditional_accumulation_stop::invalid;
    uint64_t copies=bank.controller.tracked_copy_bytes()-bank_copies;
    const auto& a=native.accumulation;
    bool copied=checked_add(copies,builder.domain->budget.tracked_copy_bytes()-domain_copies,copies)&&
      checked_add(copies,a.query.tracked_copy_bytes,copies)&&checked_add(copies,a.proposal_output_copy_bytes,copies);
    if(trace){
      report.trace_copy_bytes=trace->copy_bytes;uint64_t left{},right{};
      copied=copied&&checked_mul(trace->loci.capacity(),sizeof(rs_conditional_accumulation_locus_row),left)&&
        checked_mul(trace->proposals.capacity(),sizeof(rs_conditional_accumulation_proposal_row),right)&&
        checked_add(left,right,trace->capacity_bytes)&&checked_add(copies,trace->copy_bytes,copies);
    }
    if(copied)report.copied_bytes=copies;
    else{fail(err,errc::overflow,0,"conditional failed copy accounting overflows");report.stop_error=err;}
    report.growth_copy_bytes=report.update.update.growth_copied_bytes;
  }
  reclaim_rs_budgets();report.controller=budget_metrics(bank.controller);report.domain=budget_metrics(builder.domain->budget);
  report.update.update.after.domain_current_bytes=builder.domain->budget.current();
  report.update.update.after.domain_peak_bytes=builder.domain->budget.peak();
  return completed;
}

bool workspace::add_rs_part_bank_pair(rs_part_bank_handle handle,rs_fold_handle donor_handle,
    rs_part_anchor_selector selector,rs_context_limits kernel,resident_rs_part_bank_pair_add_report& result,error& err) noexcept {
  result={};auto& report=result.primary;report.bank=handle;report.source=donor_handle;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.before,err))return false;
  report.after=report.before;report.controller=report.before.controller;
  const auto* donor=rs_fold_view(donor_handle,err);if(!donor)return false;
  if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS part bank pair add needs a positive named second clade");
  auto& owner=*part_bank_;auto* previous=owner.active;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank pair add needs a positive query budget");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank pair add reservations overflow");
  if(!admission(options_.score_bytes,false,err))return false;
  if(previous->donors.size()>=owner.limits.max_sources)
    return fail(err,errc::resource_limit,previous->donors.size(),"RS part bank source limit reached");
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};rs_part_bank_owner::version* staged{};
  const auto secondary=[&](const rs_part_bank_owner::version& version,rs_part_family_metrics& metrics) noexcept {
    buffer<const rs_fold*> sources{query,true};
    for(const auto* source:version.donors){
      if(!bank_work(kernel,report.work,report.cancelled,err)||!sources.push(source,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
    auto construction=owner.limits;construction.kernel=kernel;
    construction.kernel.work.max_work=kernel.work.max_work-report.work;
    rs_part_family family{};
    const bool built=owner.mode==rs_part_bank_mode::partitioned?
      family.initialize_partitioned(version.carrier,result.secondary_cut,sources.data(),sources.size(),owner.controller,query,construction,metrics,err):
      family.initialize(version.carrier,result.secondary_cut,sources.data(),sources.size(),owner.controller,query,construction,metrics,err);
    if(!checked_add(report.work,metrics.work,report.work))return fail(err,errc::overflow,0,"RS part bank pair add work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part bank pair add exceeded work cap");
    report.cancelled=report.cancelled||metrics.cancelled;return built;
  };
  bool prepared=[&]() noexcept {
    if(!select_part_anchor(previous->carrier,selector.leaves,&selector.descendant,kernel,result.secondary_cut,
         report.work,result.secondary_selector_work,report.cancelled,true,err))return false;
    auto ac=previous->carrier.begin_clade(previous->cut),bc=previous->carrier.begin_clade(result.secondary_cut);
    uint64_t a{},b{};bool has_a=previous->carrier.next_clade(ac,a),has_b=previous->carrier.next_clade(bc,b);
    while(has_a&&has_b){
      if(!bank_work(kernel,report.work,report.cancelled,err))return false;
      ++result.secondary_selector_work;
      if(a==b)return fail(err,errc::unsupported,a,"RS part bank pair add anchors must be disjoint");
      if(a<b)has_a=previous->carrier.next_clade(ac,a);else has_b=previous->carrier.next_clade(bc,b);
    }
    report.selector_work=result.secondary_selector_work;
    if(!secondary(*previous,result.secondary_before))return false;
    if(!owner.stage(previous->carrier,previous,donor,previous->cut,kernel,query,staged,report,err))return false;
    if(!secondary(*staged,result.secondary_after))return false;
    if(staged->metrics.derivations<previous->metrics.derivations||
       result.secondary_after.derivations<result.secondary_before.derivations)
      return fail(err,errc::invalid_graph,0,"RS part bank pair add staged domain shrank");
    uint64_t product{};
    if(!checked_mul(staged->metrics.derivations,result.secondary_after.derivations,product)||product>owner.limits.max_derivations)
      return fail(err,errc::resource_limit,0,"RS part bank pair add derivation product exceeds limit");
    report.changed=staged->metrics.derivations>previous->metrics.derivations||
      result.secondary_after.derivations>result.secondary_before.derivations;
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS part bank pair add cancelled before publication");
    }
    if(report.changed){
      if(previous->number==__UINT64_MAX__)return fail(err,errc::overflow,0,"RS part bank version exhausted");
      staged->number=previous->number+1;owner.active=staged;staged=previous;report.published=true;
    }
    return true;
  }();
  owner.destroy(staged);report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.preparation.cancelled;
  if(!prepared){report.changed=false;withdraw_bank_preparation(report.preparation,err,report.cancelled);}
  error inspect_error{};(void)inspect_rs_part_bank(handle,report.after,inspect_error);
  report.selector_work=result.secondary_selector_work;
  report.completed=prepared;reclaim_rs_budgets();return prepared;
}
bool workspace::create_rs_sampled_round(const char* destination,const char* bank_name,rs_fold_handle carrier_handle,
    uint64_t seed,uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits limits,
    rs_part_bank_handle& bank_result,rs_fold_handle& result,resident_rs_sampled_round_report& report,error& err) noexcept {
  report={};report.source=carrier_handle;report.seed=report.initial_rng_state=report.final_rng_state=seed;
  report.draws_requested=draws;timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;return false;
  };
  if(!valid_fold_name(destination)||!valid_fold_name(bank_name)||!strcmp(destination,bank_name)){
    fail(err,errc::malformed,0,"RS sampled round needs distinct valid result and bank names");return rejected();
  }
  if(part_bank_){fail(err,errc::invalid_graph,0,"RS sampled round requires an empty bank namespace");return rejected();}
  if(part_bank_generation_==__UINT64_MAX__){fail(err,errc::overflow,0,"RS sampled round bank generation exhausted");return rejected();}
  uint32_t slot{};if(!graph_slot(destination,slot,err))return rejected();
  for(const auto& object:objects_)if(object.occupied()&&!strcmp(object.name,bank_name)){
    fail(err,errc::invalid_graph,0,"RS sampled round bank name is occupied by an object");return rejected();
  }
  run_handle run{};error ignored{};
  if(lookup_run(bank_name,run,ignored)){
    fail(err,errc::invalid_graph,0,"RS sampled round bank name is occupied by a retained search");return rejected();
  }
  if(merger_name()&&!strcmp(merger_name(),bank_name)){
    fail(err,errc::invalid_graph,0,"RS sampled round bank name is occupied by a retained merger");return rejected();
  }
  if(rs_local_domain_name()&&!strcmp(rs_local_domain_name(),bank_name)){
    fail(err,errc::invalid_graph,0,"RS sampled round bank name is occupied by a local RS domain");return rejected();
  }
  if(!draws||draws>64){fail(err,errc::malformed,draws,"RS sampled round draws must be1..64");return rejected();}
  if(limits.cache_right&&!limits.bnb){fail(err,errc::invalid_graph,0,"RS sampled round RIGHT cache requires BnB");return rejected();}
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right)){
    fail(err,errc::invalid_graph,0,"RS sampled round early bound requires cached BnB");return rejected();
  }
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return rejected();
  rs_sampled_prepared prepared{};
  if(!prepare_rs_sampled_round(bank_name,*carrier,seed,draws,min_leaves,max_leaves,limits,prepared,report,err))return false;
  if(report.no_eligible)return true;
  // Private completion has passed every fallible fence. The public wrapper
  // installs the bank and owned witness together, exactly once.
  part_bank_=prepared.bank;const rs_part_bank_handle prospective{part_bank_generation_,this};
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=prepared.fold;object.private_budget=prepared.output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};bank_result=prospective;
  report.bank=prospective;report.result=result;report.published=true;
  report.round.bank=prospective;report.round.result=result;report.round.after.handle=prospective;report.round.published=true;
  return true;
}

bool workspace::prepare_rs_sampled_round(const char* bank_name,const rs_fold& carrier,uint64_t seed,uint64_t draws,
    uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits limits,rs_sampled_prepared& result,
    resident_rs_sampled_round_report& report,error& err,const rs_search_seed_witness* seed_witness) noexcept {
  const auto source=report.source;report={};report.source=source;
  report.seed=report.initial_rng_state=report.final_rng_state=seed;report.draws_requested=draws;
  timer elapsed{report.total_ns};
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;return false;
  };
  auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  rs_part_bank_owner* owner{};rs_sampled_prepared selected{};rs_fold_handle unused{};
  const auto take=[&](uint64_t& phase) noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS sampled round cancelled");
    }
    if(report.work==kernel.work.max_work)return fail(err,errc::resource_limit,report.work,"RS sampled round work limit reached");
    ++report.work;++phase;return true;
  };
  const auto remaining=[&]() noexcept {auto next=kernel;next.work.max_work-=report.work;return next;};
  const bool prepared=[&]() noexcept {
    if(!take(report.control_work))return false;
    const bool located=carrier.select_spr_locus(min_leaves,max_leaves,report.final_rng_state,remaining(),report.selection,err);
    // Every child is capped by the exact remaining allowance. These additions
    // cannot overflow or exceed the outer cap; no post-publication check is
    // needed to commit already bounded child accounting.
    report.selection_work=report.selection.work;report.work+=report.selection_work;
    report.rng_draws=report.selection.rng_draws;report.cancelled=report.cancelled||report.selection.cancelled;
    if(!located)return false;
    if(report.selection.no_eligible){report.no_eligible=true;return true;}
    if(!report.selection.selected||!report.selection.completed)
      return fail(err,errc::invalid_graph,0,"RS sampled round locus selection did not complete");
    if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes)
      return fail(err,errc::resource_limit,0,"RS sampled round needs positive controller/query/output budgets");
    uint64_t admitted_sources{};const rs_part_family_limits ceilings{};
    if(!checked_add(draws,1,admitted_sources)||admitted_sources>ceilings.max_sources)
      return fail(err,errc::resource_limit,draws,"RS sampled round proposal and rebase donor exceed source limit");
    auto members=carrier.begin_clade(report.selection.selected_cut);uint64_t count{};
    for(;;){
      if(!take(report.binding_work))return false;
      uint64_t rank{};if(!carrier.next_clade(members,rank))break;
      if(rank>=carrier.observations().leaf_count())return fail(err,errc::invalid_graph,rank,"RS sampled round selected member is invalid");
      ++count;
    }
    if(count!=report.selection.part_leaves)
      return fail(err,errc::invalid_graph,0,"RS sampled round selected member count disagrees");
    uint64_t extra{};
    if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
      return fail(err,errc::overflow,0,"RS sampled round private preparation reservations overflow");
    if(!admission(extra,false,err))return false;
    {
      memory_budget query{options_.score_bytes};rs_part_family_limits family_limits{};family_limits.kernel=kernel;
      auto& preparation=report.preparation;const auto initial=remaining();
      preparation.source=report.source;preparation.max_work=initial.work.max_work;
      preparation.max_classes=initial.max_classes;preparation.tile_classes=initial.tile_classes;
      preparation.reserved_bytes=report.reserved_bytes;preparation.attempted=true;
      const bool built=prepare_rs_part_bank_owner(bank_name,carrier,report.selection.selected_cut,family_limits,
        rs_part_bank_mode::partitioned,query,initial,owner,preparation,err);
      report.preparation_work=preparation.work;report.work+=report.preparation_work;
      preparation.query=budget_metrics(query);report.cancelled=report.cancelled||preparation.cancelled||cancellation.stop_requested();
      if(!built){withdraw_bank_preparation(preparation.preparation,err,report.cancelled);return false;}
      preparation.completed=preparation.changed=true;preparation.controller=budget_metrics(owner->controller);
      auto& after=preparation.after;after.mode=owner->mode;after.version=owner->active->number;
      after.anchor_cut=owner->active->cut;after.donor_count=owner->active->donors.size();after.family=owner->active->metrics;
      after.controller=preparation.controller;after.owned_bytes=owner->controller.current();after.reserved_bytes=owner->controller.limit();
    }
    auto round_limits=limits;round_limits.kernel=remaining();
    const bool searched=create_rs_part_bank_round_selected(nullptr,*owner,{},report.final_rng_state,draws,
      round_limits,unused,report.round,false,false,err,&selected,seed_witness);
    report.round_work=report.round.work;report.work+=report.round_work;
    report.final_rng_state=report.round.final_rng_state;report.rng_draws+=report.round.rng_draws;
    report.cancelled=report.cancelled||report.round.cancelled;
    if(report.round.reserved_bytes>report.reserved_bytes)report.reserved_bytes=report.round.reserved_bytes;
    // A successful child has completed only private ownership swaps. Its
    // caller can now install both owners or retain them without public names.
    return searched;
  }();
  if(!prepared){
    if(owner){owner->~rs_part_bank_owner();memory_->deallocate(owner);}
    reclaim_rs_budgets();return rejected();
  }
  report.status=rs_status::complete;report.completed=true;
  if(!report.no_eligible)result=selected;
  return true;
}

rs_sampled_search_outcome workspace::create_rs_sampled_search(const char* destination,rs_fold_handle source_handle,
    uint64_t seed,uint64_t max_rounds,uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_sampled_search_report& report,error& err) noexcept {
  return create_rs_sampled_search_selected(destination,source_handle,seed,max_rounds,draws,min_leaves,max_leaves,
    limits,nullptr,result,report,err);
}
rs_sampled_search_outcome workspace::create_rs_sampled_search(const char* destination,rs_fold_handle source_handle,
    uint64_t max_rounds,rs_context_limits limits,rs_fold_handle& result,resident_rs_sampled_search_report& report,error& err) noexcept {
  report={};report.source=source_handle;report.max_rounds=max_rounds;report.continued=true;
  const auto rejected=[&]() noexcept {
    report.stop_error=err;report.status=err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.stop=rs_sampled_search_stop::invalid;return rs_sampled_search_outcome::unavailable;
  };
  if(!rs_fold_view(source_handle,err))return rejected();
  const auto& cursor=objects_[source_handle.slot].search_cursor;if(!valid_search_cursor(cursor,err))return rejected();
  if(limits.work.max_work>cursor.max_work)limits.work.max_work=cursor.max_work;
  if(limits.max_classes>cursor.max_classes)limits.max_classes=cursor.max_classes;
  if(limits.tile_classes>cursor.tile_classes)limits.tile_classes=cursor.tile_classes;
  rs_part_joint_limits policy{limits,cursor.bnb,cursor.cache_right,cursor.bound_early_cut};
  return create_rs_sampled_search_selected(destination,source_handle,cursor.next_rng_state,max_rounds,cursor.draws,
    cursor.min_leaves,cursor.max_leaves,policy,&cursor,result,report,err);
}
rs_sampled_search_outcome workspace::create_rs_sampled_search_selected(const char* destination,rs_fold_handle source_handle,
    uint64_t seed,uint64_t max_rounds,uint64_t draws,uint64_t min_leaves,uint64_t max_leaves,rs_part_joint_limits limits,
    const rs_sampled_search_cursor* previous_cursor,rs_fold_handle& result,resident_rs_sampled_search_report& report,error& err) noexcept {
  using outcome=rs_sampled_search_outcome;using stop=rs_sampled_search_stop;
  report={};report.source=source_handle;report.seed=report.initial_rng_state=report.committed_rng_state=report.attempted_rng_state=seed;
  report.continued=previous_cursor!=nullptr;
  if(previous_cursor){report.before_cursor=*previous_cursor;report.cursor_copy_bytes=sizeof(*previous_cursor);memory_->note_copy(sizeof(*previous_cursor));}
  report.max_rounds=max_rounds;report.draws_requested=draws;report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  rs_fold* current{};memory_budget* current_output{};
  const auto unavailable=[&]() noexcept {
    if(current){current->~rs_fold();memory_->deallocate(current);current=nullptr;}
    reclaim_rs_budgets();report.stop_error=err;report.outcome=outcome::unavailable;
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.stop=report.cancelled?stop::cancelled:err.code==errc::resource_limit?stop::resource_limit:stop::invalid;
    return outcome::unavailable;
  };
  if(!max_rounds||max_rounds>8||!draws||draws>64||!min_leaves||min_leaves>max_leaves){
    fail(err,errc::malformed,0,"RS sampled search needs ROUNDS1..8, DRAWS1..64 and a positive inclusive band");return unavailable();
  }
  if(limits.cache_right&&!limits.bnb){fail(err,errc::invalid_graph,0,"RS sampled search RIGHT cache requires BnB");return unavailable();}
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right)){
    fail(err,errc::invalid_graph,0,"RS sampled search early bound requires cached BnB");return unavailable();
  }
  uint32_t slot{};if(!graph_slot(destination,slot,err))return unavailable();
  const auto* source=rs_fold_view(source_handle,err);if(!source)return unavailable();
  current_output=objects_[source_handle.slot].private_budget;
  if(!current_output){fail(err,errc::unsupported,0,"RS sampled search source has no backing holder");return unavailable();}
  if(source->metrics().root_union){fail(err,errc::unsupported,0,"RS sampled search needs a fixed carrier");return unavailable();}
  auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint64_t next_calls=1,round_ceiling{},work_ceiling{};
  if(previous_cursor&&(!checked_add(previous_cursor->lineage_calls,1,next_calls)||
      !checked_add(previous_cursor->lineage_rounds,max_rounds,round_ceiling)||
      !checked_add(previous_cursor->lineage_work,kernel.work.max_work,work_ceiling))){
    fail(err,errc::overflow,0,"RS sampled-search continuation lineage ceiling overflows");return unavailable();
  }
  if(!options_.score_bytes||!options_.output_bytes||!options_.controller_bytes){
    fail(err,errc::resource_limit,0,"RS sampled search needs positive query, output and controller budgets");return unavailable();
  }
  if(source->observations().class_count()>kernel.max_classes||!kernel.tile_classes){
    fail(err,errc::resource_limit,0,"RS sampled search complete class domain exceeds the current limit");return unavailable();
  }
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS sampled search seed reservations overflow");return unavailable();
  }
  if(!admission(options_.score_bytes,false,err))return unavailable();
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS sampled search cancelled");
    }
    if(report.work==kernel.work.max_work)return fail(err,errc::resource_limit,report.work,"RS sampled search work limit reached");
    ++report.work;++report.control_work;return true;
  };
  const auto add_work=[&](uint64_t amount,uint64_t& phase) noexcept {
    uint64_t next{},part{};
    if(!checked_add(report.work,amount,next)||!checked_add(phase,amount,part)||next>kernel.work.max_work)
      return fail(err,errc::overflow,report.work,"RS sampled search cumulative work overflows");
    report.work=next;phase=part;return true;
  };
  // Pre-admit final publication/retirement before scoring the owned seed pin.
  if(!take())return unavailable();
  auto* initial=memory_->allocate(sizeof(rs_fold),err);if(!initial)return unavailable();
  current=::new(initial) rs_fold{};if(!current->share_from(*source,err))return unavailable();
  bool seeded{};{
    memory_budget query{options_.score_bytes};
    seeded=current->score({kernel.work.max_work-report.work},report.seed_verification,err,&query);
  }
  if(!add_work(report.seed_verification.work,report.seed_work)||!seeded)return unavailable();
  if(!report.seed_verification.completed){fail(err,errc::invalid_graph,0,"RS sampled search seed whole is incomplete");return unavailable();}
  report.checkpoint_verification=report.seed_verification;
  rs_search_seed_witness seed_witness{current,report.seed_verification,rs_round_seed_authority::search_initial};
  report.seed_witness_copy_bytes=sizeof(seed_witness);memory_->note_copy(sizeof(seed_witness));
  const auto publish=[&](outcome value,stop reason) noexcept {
    rs_sampled_search_cursor cursor{};
    cursor.available=true;cursor.next_rng_state=report.committed_rng_state;cursor.lineage_calls=next_calls;
    cursor.lineage_rounds=(previous_cursor?previous_cursor->lineage_rounds:0)+report.rounds_completed;
    cursor.lineage_work=(previous_cursor?previous_cursor->lineage_work:0)+report.work;
    cursor.draws=draws;cursor.min_leaves=min_leaves;cursor.max_leaves=max_leaves;
    cursor.max_work=previous_cursor?previous_cursor->max_work:kernel.work.max_work;
    cursor.max_classes=previous_cursor?previous_cursor->max_classes:kernel.max_classes;
    cursor.tile_classes=previous_cursor?previous_cursor->tile_classes:kernel.tile_classes;
    cursor.bnb=limits.bnb;cursor.cache_right=limits.cache_right;cursor.bound_early_cut=limits.bound_early_cut;
    cursor.last_outcome=value;cursor.last_stop=reason;cursor.declared_history=previous_cursor&&previous_cursor->declared_history;
    // The owned pin and all namespace admission already exist. No allocation,
    // score, stop check or other fallible operation follows this assignment.
    auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
    object.fold=current;object.private_budget=current_output;object.kind=object_kind::rs_fold;object.load_number=0;
    object.search_cursor=cursor;report.after_cursor=cursor;
    report.cursor_copy_bytes+=2*sizeof(cursor);memory_->note_copy(2*sizeof(cursor));
    current=nullptr;result={slot,object.generation,this};report.result=result;
    if(current_output)report.output=budget_metrics(*current_output);
    report.outcome=value;report.stop=reason;report.retained=report.published=true;report.checkpoint_is_initial=report.rounds_completed==0;
    report.status=value==outcome::no_eligible?rs_status::complete:rs_status::incomplete;
    report.stop_error=err;err={};reclaim_rs_budgets();return value;
  };
  const auto retain_resource=[&]() noexcept {
    report.cancelled=report.cancelled||cancellation.stop_requested();
    return publish(outcome::retained_incomplete,report.cancelled?stop::cancelled:stop::resource_limit);
  };
  resident_rs_sampled_round_report child{};
  for(uint64_t round=0;round<max_rounds;++round){
    // This fixed bounded handoff covers recording the attempted row and
    // retiring its private bank, including a failed-attempt prefix.
    if(!take())return retain_resource();
    auto& step=report.steps[report.rounds_attempted++];
    step.before_score=report.checkpoint_verification.score;step.before_ua_score=report.checkpoint_verification.ua_score;
    step.initial_rng_state=report.committed_rng_state;
    auto local=limits;local.kernel=kernel;local.kernel.work.max_work-=report.work;
    rs_sampled_prepared prepared{};child={};
    const bool searched=prepare_rs_sampled_round("",*current,report.committed_rng_state,draws,min_leaves,max_leaves,
      local,prepared,child,err,&seed_witness);
    step.selection=child.selection;step.initial_rng_state=child.initial_rng_state;step.final_rng_state=child.final_rng_state;
    step.preparation_controller=child.preparation.controller;step.preparation_query=child.preparation.query;
    step.controller=child.round.controller;step.query=child.round.query;step.output=child.round.output;
    step.rng_draws=child.rng_draws;step.selection_work=child.selection_work;step.binding_work=child.binding_work;
    step.preparation_work=child.preparation_work;step.round_work=child.round_work;step.control_work=child.control_work+1;
    step.work=child.work+1;step.no_eligible=child.no_eligible;step.cancelled=child.cancelled;
    step.proposals_completed=child.round.proposals_completed;step.proposals_retained=child.round.proposals_retained;
    step.duplicates=child.round.duplicates;step.no_eligible_proposals=child.round.no_eligible;
    step.round_seed_total=child.round.seed_total;step.round_seed_ua=child.round.seed_ua;
    step.round_seed_work=child.round.seed_work;step.round_seed_validation_work=child.round.seed_validation_work;
    step.round_seed_authority=child.round.seed_authority;step.round_seed_verified=child.round.seed_verified;
    step.round_seed_fresh_verified=child.round.seed_verification.completed;
    if(step.round_seed_verified&&step.round_seed_authority!=rs_round_seed_authority::fresh)++report.seed_reuses;
    step.bank_version=child.round.after.version;step.donor_count=child.round.after.donor_count;
    step.derivations=child.round.after.family.derivations;step.selected_partition=child.round.optimization.selected_partition;
    step.selected_derivation=child.round.optimization.selected_derivation;
    step.candidates_scored=child.round.optimization.candidates_scored;step.covered_derivations=child.round.optimization.covered_derivations;
    for(uint64_t i=0;i<step.proposals_completed;++i){
      step.proposals[i]=child.round.proposals[i];report.trace_row_copy_bytes+=sizeof(rs_part_round_proposal);
      memory_->note_copy(sizeof(rs_part_round_proposal));
    }
    const bool accounted=add_work(child.selection_work,report.selection_work)&&add_work(child.binding_work,report.binding_work)&&
      add_work(child.preparation_work,report.preparation_work)&&add_work(child.round_work,report.round_work)&&add_work(child.control_work,report.control_work);
    report.rng_draws_attempted+=child.rng_draws;report.attempted_rng_state=child.final_rng_state;
    report.cancelled=report.cancelled||child.cancelled;
    if(child.reserved_bytes>report.reserved_bytes)report.reserved_bytes=child.reserved_bytes;
    const auto discard=[&]() noexcept {
      if(prepared.bank){prepared.bank->~rs_part_bank_owner();memory_->deallocate(prepared.bank);prepared.bank=nullptr;++report.local_banks_retired;}
      if(prepared.fold){prepared.fold->~rs_fold();memory_->deallocate(prepared.fold);prepared.fold=nullptr;}
      reclaim_rs_budgets();
    };
    if(!accounted){discard();return unavailable();}
    if(!searched){
      // The private preparer has retired this fully prepared bank on failure.
      if(child.preparation.completed)++report.local_banks_retired;
      discard();return err.code==errc::resource_limit?retain_resource():unavailable();
    }
    if(child.no_eligible){discard();err={};return publish(outcome::no_eligible,stop::no_eligible);}
    if(!prepared.bank||!prepared.fold||!child.round.completed||!child.round.final_verification.completed||
        !child.round.seed_verified||child.round.seed_total!=step.before_score||child.round.seed_ua!=step.before_ua_score||
        child.round.final_verification.score>step.before_score){
      discard();fail(err,errc::invalid_graph,round,"RS sampled search current verified round contract differs");return unavailable();
    }
    step.completed=true;step.adopted=child.round.adopted;step.context_rebuilt=child.round.context_rebuilt;
    step.score=child.round.final_verification.score;step.ua_score=child.round.final_verification.ua_score;
    auto* retired=current;current=prepared.fold;current_output=prepared.output;prepared.fold=nullptr;
    report.checkpoint_verification=child.round.final_verification;++report.rounds_completed;
    // Even a neutral round emits a new owned backing. Bind its actual fresh
    // final whole before retiring the old pin or reusing the child report.
    seed_witness={current,child.round.final_verification,rs_round_seed_authority::search_previous_final};
    report.seed_witness_copy_bytes+=sizeof(seed_witness);memory_->note_copy(sizeof(seed_witness));
    if(step.adopted)++report.improvements;
    report.committed_rng_state=child.final_rng_state;report.rng_draws_completed+=child.rng_draws;
    discard();retired->~rs_fold();memory_->deallocate(retired);reclaim_rs_budgets();
    if(cancellation.stop_requested()){
      report.cancelled=true;fail(err,errc::resource_limit,report.work,"RS sampled search cancelled with a verified checkpoint");return retain_resource();
    }
  }
  fail(err,errc::resource_limit,report.rounds_completed,"RS sampled search configured round limit reached");
  return publish(outcome::retained_incomplete,stop::round_limit);
}

bool workspace::create_rs_part_bank_round(const char* destination,rs_part_bank_handle handle,uint64_t seed,uint64_t draws,
    rs_part_joint_limits limits,rs_fold_handle& result,resident_rs_part_bank_round_report& report,error& err) noexcept {
  reclaim_rs_budgets();
  rs_part_bank_stats checked{};
  if(!inspect_rs_part_bank(handle,checked,err)){
    report={};report.bank=handle;report.seed=report.initial_rng_state=report.final_rng_state=seed;report.draws_requested=draws;
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;return false;
  }
  return create_rs_part_bank_round_selected(destination,*part_bank_,handle,seed,draws,limits,result,report,false,false,err);
}
bool workspace::create_rs_part_bank_round(const char* destination,rs_part_bank_handle handle,uint64_t draws,
    rs_part_joint_limits limits,rs_fold_handle& result,resident_rs_part_bank_round_report& report,error& err) noexcept {
  reclaim_rs_budgets();rs_part_bank_stats checked{};
  if(!inspect_rs_part_bank(handle,checked,err)){
    report={};report.bank=handle;report.continued=true;report.draws_requested=draws;report.status=rs_status::invalid;return false;
  }
  return create_rs_part_bank_round_selected(destination,*part_bank_,handle,checked.next_rng_state,draws,limits,result,report,false,true,err);
}
bool workspace::create_rs_part_bank_round_selected(const char* destination,rs_part_bank_owner& owner,
    rs_part_bank_handle handle,uint64_t seed,uint64_t draws,rs_part_joint_limits limits,rs_fold_handle& result,
    resident_rs_part_bank_round_report& report,bool install_bank,bool continued,error& err,rs_sampled_prepared* detached,
    const rs_search_seed_witness* seed_witness) noexcept {
  report={};report.bank=install_bank?rs_part_bank_handle{}:handle;report.seed=report.initial_rng_state=report.final_rng_state=seed;
  report.draws_requested=draws;report.continued=continued;timer elapsed{report.total_ns};
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    return false;
  };
  if(install_bank&&(part_bank_||handle.owner!=this||handle.generation!=part_bank_generation_)){
    fail(err,errc::invalid_graph,0,"RS sampled round private bank publication context changed");return rejected();
  }
  if(detached&&(install_bank||&owner==part_bank_)){
    fail(err,errc::invalid_graph,0,"RS private round needs an uninstalled bank owner");return rejected();
  }
  auto* previous=owner.active;
  report.before.handle=report.bank;report.before.mode=owner.mode;report.before.version=previous->number;
  report.before.anchor_cut=previous->cut;report.before.donor_count=previous->donors.size();report.before.family=previous->metrics;
  report.before.controller=budget_metrics(owner.controller);report.before.owned_bytes=owner.controller.current();
  report.before.reserved_bytes=owner.controller.limit();report.before.cursor_available=owner.cursor_available;
  report.before.next_rng_state=owner.next_rng_state;report.before.lineage_rounds=owner.lineage_rounds;report.after=report.before;
  uint64_t next_lineage=1;
  if(continued){
    if(!owner.cursor_available){fail(err,errc::unsupported,0,"RS bank has no continuation cursor; supply an explicit seed");return rejected();}
    if(!checked_add(owner.lineage_rounds,1,next_lineage)){
      fail(err,errc::overflow,0,"RS bank continuation lineage exhausted; supply an explicit seed");return rejected();
    }
  }
  if(!draws||draws>64){fail(err,errc::malformed,draws,"RS round draws must be1..64");return rejected();}
  // Reserve the old identity as an explicit donor before generating anything:
  // a strict adoption must retain it when the carrier identity changes.
  uint64_t admitted_sources{};
  if(!checked_add(previous->donors.size(),draws,admitted_sources)||
      !checked_add(admitted_sources,1,admitted_sources)||admitted_sources>owner.limits.max_sources){
    fail(err,errc::resource_limit,draws,"RS round proposals and rebase donor exceed bank source limit");return rejected();
  }
  if(limits.cache_right&&!limits.bnb){fail(err,errc::invalid_graph,0,"RS round RIGHT cache requires BnB");return rejected();}
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right)){
    fail(err,errc::invalid_graph,0,"RS round early bound requires cached BnB");return rejected();
  }
  auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!detached&&!graph_slot(destination,slot,err))return rejected();
  if(!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS round needs positive query and output budgets");return rejected();
  }
  uint64_t outputs{},extra{};
  if(!checked_mul(draws,options_.output_bytes,report.proposal_output_reserved_bytes)||
      !checked_add(draws,1,outputs)||!checked_mul(outputs,options_.output_bytes,extra)||
      !checked_add(extra,options_.score_bytes,extra)||
      ((install_bank||detached)&&!checked_add(extra,owner.controller.limit(),extra))||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS round output/query reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  rs_part_bank_owner::version* staged{};bool adopt{},rebuilt{};
  const auto alive=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS round cancelled");
    }
    return true;
  };
  const auto control=[&]() noexcept {
    if(!alive())return false;
    if(report.work==kernel.work.max_work)return fail(err,errc::resource_limit,report.work,"RS round work limit reached");
    ++report.work;++report.control_work;return true;
  };
  const auto consume=[&](uint64_t amount,uint64_t& phase) noexcept {
    uint64_t total{},part{};
    if(!checked_add(report.work,amount,total)||!checked_add(phase,amount,part)||total>kernel.work.max_work)
      return fail(err,errc::overflow,report.work,"RS round phase accounting overflows");
    report.work=total;phase=part;return alive();
  };
  const auto remaining=[&]() noexcept {auto next=kernel;next.work.max_work-=report.work;return next;};
  const auto new_output=[&]() noexcept ->memory_budget* {
    auto* allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!allocation)return nullptr;
    auto* holder=::new(allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;return &holder->budget;
  };
  const auto out_options=[&](memory_budget* budget) noexcept {
    return load_options{.memory=budget,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
  };
  const bool prepared=[&]() noexcept {
    if(!control())return false;
    if(seed_witness){
      // This bounded validation uses the initial control unit above. Shared
      // immutable WHOLE backing binds topology, observations, names, original
      // reference/UA and policy, rather than an equal score or a report token.
      report.seed_validation_work=1;
      const auto& verified=seed_witness->verification;const auto& carrier=previous->carrier;
      const auto& observed=carrier.observations();
      const auto expected=carrier.metrics().normalization==rs_normalization::lexical_left_comb?
        rs_resolution::canonical_left_comb:rs_resolution::fixed_binary;
      if(seed_witness->source&&seed_witness->source->usable()&&
          (seed_witness->origin==rs_round_seed_authority::search_initial||
           seed_witness->origin==rs_round_seed_authority::search_previous_final)&&
          carrier.shares_backing(*seed_witness->source)&&verified.prepared&&verified.completed&&
          verified.status==rs_status::complete&&verified.resolution==expected&&
          verified.nodes==carrier.node_count()&&verified.edges==carrier.alternative_count()&&
          verified.logical_leaves==observed.leaf_count()&&verified.physical_leaves==observed.physical_leaf_count()&&
          verified.payloads==observed.payload_count()&&verified.sites==observed.site_count()&&
          verified.classes==observed.class_count()&&
          verified.observation_entries==carrier.metrics().observations.observation_entries){
        report.seed_total=verified.score;report.seed_ua=verified.ua_score;
        report.seed_verified=true;report.seed_authority=seed_witness->origin;
      }
    }
    if(!report.seed_verified){
      const bool seeded=previous->carrier.score({kernel.work.max_work-report.work},report.seed_verification,err,&query);
      if(!consume(report.seed_verification.work,report.seed_work)||!seeded)return false;
      report.seed_total=report.seed_verification.score;report.seed_ua=report.seed_verification.ua_score;
      report.seed_verified=report.seed_verification.completed;
    }
    if(!report.seed_verified||report.seed_total!=previous->metrics.context.identity_total||
        report.seed_ua!=previous->metrics.context.baseline_ua)
      return fail(err,errc::invalid_graph,0,"RS round source whole and bank context disagree");
    for(uint64_t draw=0;draw<draws;++draw){
      if(!control())return false;
      ++report.draws_attempted;auto* donor_budget=new_output();if(!donor_budget)return false;
      rs_fold proposal{};rs_locus_proposal_metrics generated{};
      const bool generated_ok=proposal.spr_locus_materialize_from(previous->carrier,previous->cut,draw%2,
        report.final_rng_state,out_options(donor_budget),query,remaining(),generated,err);
      if(!checked_add(report.proposal_output_peak_sum,donor_budget->peak(),report.proposal_output_peak_sum)||
          !checked_add(report.proposal_output_copy_bytes,donor_budget->tracked_copy_bytes(),report.proposal_output_copy_bytes)||
          !checked_add(report.proposal_output_allocations,donor_budget->allocation_count(),report.proposal_output_allocations)||
          !checked_add(report.rng_draws,generated.rng_draws,report.rng_draws))
        return fail(err,errc::overflow,draw,"RS round proposal metrics overflow");
      report.eligible_moves[0]=generated.eligible_moves[0];report.eligible_moves[1]=generated.eligible_moves[1];
      report.cancelled=report.cancelled||generated.cancelled;
      if(!consume(generated.work,report.proposal_work)||!generated_ok)return false;
      if(generated.no_eligible){report.no_eligible=true;break;}
      if(!generated.completed||!generated.materialized||generated.verified||generated.verification.completed||!proposal.usable())
        return fail(err,errc::invalid_graph,draw,"RS round proposal did not complete unscored materialization");
      rs_part_bank_owner::verified_whole objective{};bool reused{};
      uint64_t objective_source=__UINT64_MAX__,match_work{},fresh_work{};
      const auto match_limits=remaining();
      const bool matched=[&]() noexcept {
        // BEFORE only: staged same-round donors do not expand lookup order.
        // Every eligibility/owner/shape observation consumes this same cap.
        for(size_t source=0;source<=previous->donors.size();++source){
          if(!bank_work(match_limits,match_work,report.cancelled,err))return false;
          const auto known=source?previous->donor_objectives[source-1]:
            rs_part_bank_owner::verified_whole{report.seed_total,report.seed_ua,report.seed_verified};
          if(!known.valid)continue;
          const auto& candidate=source?*previous->donors[source-1]:previous->carrier;bool equal{};
          if(!same_whole_objective_tree(proposal,candidate,query,match_limits,match_work,report.cancelled,equal,err))return false;
          if(equal){objective=known;objective_source=source;reused=true;break;}
        }
        return true;
      }();
      if(!checked_add(report.proposal_objective_match_work,match_work,report.proposal_objective_match_work))
        return fail(err,errc::overflow,draw,"RS round whole-objective match work overflows");
      if(!consume(match_work,report.proposal_work)||!matched)return false;
      if(reused)++report.proposals_objective_reused;
      else{
        rs_score_metrics verification{};
        const bool scored=proposal.score({kernel.work.max_work-report.work},verification,err,&query);
        fresh_work=verification.work;
        if(!checked_add(report.proposal_fresh_score_work,fresh_work,report.proposal_fresh_score_work))
          return fail(err,errc::overflow,draw,"RS round fresh proposal score work overflows");
        if(!consume(fresh_work,report.proposal_work)||!scored)return false;
        if(!verification.completed)return fail(err,errc::invalid_graph,draw,"RS round fresh proposal whole is incomplete");
        objective={verification.score,verification.ua_score,true};++report.proposals_fresh_scored;
      }
      auto& row=report.proposals[report.proposals_completed++];
      row.slot=generated.selected_slot;row.ordinal=generated.selected_ordinal;row.cut=generated.selected_cut;row.target=generated.selected_target;
      row.initial_rng_state=generated.initial_rng_state;row.final_rng_state=generated.final_rng_state;row.rng_draws=generated.rng_draws;
      row.score=objective.total;row.ua_score=objective.ua;
      row.objective_reused=reused;row.objective_source=objective_source;row.objective_match_work=match_work;row.fresh_score_work=fresh_work;
      if(!checked_add(generated.work,match_work,row.work)||!checked_add(row.work,fresh_work,row.work))
        return fail(err,errc::overflow,draw,"RS round proposal row work overflows");
      if(row.score<report.seed_total)++report.better;
      else if(row.score==report.seed_total)++report.ties;
      else ++report.worse;
      if(reused){
        // BEFORE's exact whole display is already admitted. Earlier stages
        // only add sources/options at the same carrier/cut, so skipping this
        // duplicate preserves the CURRENT base's complete domain and order.
        if(!alive())return false;
        row.family_stage_skipped=true;++report.family_stages_skipped;++report.duplicates;
        continue;
      }
      auto* base=staged?staged:previous;rs_part_bank_owner::version* next{};resident_rs_part_bank_report addition{};
      // Only this genuinely fresh whole score creates a new donor record.
      const bool added=owner.stage(previous->carrier,base,&proposal,previous->cut,remaining(),query,next,addition,err,
        &objective);
      row.family_stage_work=addition.work;
      if(!consume(addition.work,report.enrichment_work)||!added){owner.destroy(next);return false;}
      if(next->metrics.derivations<base->metrics.derivations){
        owner.destroy(next);return fail(err,errc::invalid_graph,draw,"RS round staged family domain shrank");
      }
      if(next->metrics.derivations>base->metrics.derivations){
        owner.destroy(staged);staged=next;row.retained=true;++report.proposals_retained;
      }else{owner.destroy(next);++report.duplicates;}
    }
    auto* family=staged?staged:previous;
    output=new_output();if(!output)return false;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};auto probe=limits;probe.kernel=remaining();
    const bool optimized=family->family.optimize(*value,out_options(output),query,probe,report.optimization,err);
    if(!consume(report.optimization.work,report.probe_work)||!optimized)return false;
    if(!report.optimization.completed||!report.optimization.verified||!value->usable()||
        report.optimization.score>report.seed_total)
      return fail(err,errc::invalid_graph,0,"RS round collective probe lost its verified identity");
    adopt=report.optimization.score<report.seed_total;
    if(adopt){
      uint64_t new_cut=__UINT64_MAX__;const auto mapping_begin=report.work;
      const bool mapped=rs_context_detail::remap_clade(previous->carrier,previous->cut,*value,new_cut,
        kernel,report.work,report.cancelled,err);
      report.control_work+=report.work-mapping_begin;
      if(!mapped)return false;
      if(new_cut==__UINT64_MAX__||new_cut==value->root())
        return fail(err,errc::invalid_graph,0,"RS round adopted carrier lost its proper anchor");
      rs_part_bank_owner::version* rebased{};resident_rs_part_bank_report rebase{};
      const rs_part_bank_owner::verified_whole old_objective{report.seed_total,report.seed_ua,report.seed_verified};
      const bool refreshed=owner.stage(*value,family,&previous->carrier,new_cut,remaining(),query,rebased,rebase,err,&old_objective);
      report.rebase_preparation=rebase.preparation;
      if(!consume(rebase.work,report.rebase_work)||!refreshed){owner.destroy(rebased);return false;}
      if(rebased->metrics.derivations!=family->metrics.derivations||
          rebased->metrics.context.identity_total!=report.optimization.score||
          rebased->metrics.context.baseline_ua!=report.optimization.ua_score){
        owner.destroy(rebased);return fail(err,errc::invalid_graph,0,"RS round rebase changed domain or current whole authority");
      }
      owner.destroy(staged);staged=rebased;rebuilt=true;
    }
    if(!control())return false;
    const bool verified=value->score({kernel.work.max_work-report.work},report.final_verification,err,&query);
    if(!consume(report.final_verification.work,report.final_work)||!verified)return false;
    if(report.final_verification.score!=report.optimization.score||report.final_verification.ua_score!=report.optimization.ua_score)
      return fail(err,errc::invalid_graph,0,"RS round final owned TOTAL/UA verification disagrees");
    if(staged){
      // The existing saved-bank codec binds version to ordered contributors.
      // A round may add several donors at one publication, so its monotone
      // version can advance by more than one while retaining that wire format.
      if(!checked_add(staged->donors.size(),1,staged->number)||staged->number<=previous->number)
        return fail(err,errc::overflow,0,"RS round bank contributor version did not advance");
    }
    return alive();
  }();
  if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested();
  if(prepared){
    // Everything fallible has finished. These serial owner swaps, assignments
    // and retirements publish the bank and named witness as one operation.
    auto* retired=staged?previous:nullptr;
    if(staged){owner.active=staged;staged=nullptr;}
    // The stream is committed only with this verified family/witness. Failed
    // attempts may report a consumed prefix but never advance this cursor.
    owner.cursor_available=true;owner.next_rng_state=report.final_rng_state;owner.lineage_rounds=next_lineage;
    if(detached){*detached={&owner,value,output};value=nullptr;}
    else{
      if(install_bank)part_bank_=&owner;
      auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
      object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
      result={slot,object.generation,this};report.bank=handle;report.result=result;value=nullptr;
      report.published=true;
    }
    report.status=rs_status::complete;report.completed=true;
    report.enriched=report.proposals_retained!=0;report.adopted=adopt;report.context_rebuilt=rebuilt;
    owner.destroy(retired);
  }else{
    owner.destroy(staged);
    if(value){value->~rs_fold();memory_->deallocate(value);}
    report.output.current_bytes=0;rejected();
    report.optimization.completed=report.optimization.optimal=report.optimization.verified=false;
    report.optimization.selected_identity=report.optimization.improved=false;
    report.optimization.baseline_total=report.optimization.score=report.optimization.ua_score=0;
    report.optimization.selected_derivation=__UINT64_MAX__;report.optimization.choices[0]=report.optimization.choices[1]=0;
    report.optimization.identity_verification.completed=false;
    report.optimization.identity_verification.score=report.optimization.identity_verification.ua_score=0;
    report.optimization.final_display.completed=report.optimization.final_display.materialized=report.optimization.final_display.verified=false;
    report.optimization.final_display.contextual_total=report.optimization.final_display.score=report.optimization.final_display.ua_score=0;
    report.optimization.final_display.verification.completed=false;
    report.optimization.final_display.verification.score=report.optimization.final_display.verification.ua_score=0;
    report.optimization.status=report.optimization.final_display.status=report.status;
    if(report.optimization.identity_verification.prepared)report.optimization.identity_verification.status=report.status;
    if(report.optimization.final_display.verification.prepared)report.optimization.final_display.verification.status=report.status;
    if(report.rebase_preparation.prepared)withdraw_bank_preparation(report.rebase_preparation,err,report.cancelled);
    report.final_verification.completed=false;report.final_verification.score=report.final_verification.ua_score=0;
    if(report.final_verification.prepared)report.final_verification.status=report.status;
  }
  reclaim_rs_budgets();report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  const auto& active=*owner.active;
  report.after.handle=report.bank;report.after.mode=owner.mode;report.after.version=active.number;
  report.after.anchor_cut=active.cut;report.after.donor_count=active.donors.size();report.after.family=active.metrics;
  report.after.controller=report.controller;report.after.owned_bytes=owner.controller.current();report.after.reserved_bytes=owner.controller.limit();
  report.after.cursor_available=owner.cursor_available;report.after.next_rng_state=owner.next_rng_state;
  report.after.lineage_rounds=owner.lineage_rounds;
  return prepared;
}

bool workspace::create_rs_part_bank_joint(const char* destination,rs_part_bank_handle handle,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_bank_query_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  report.optimization.cache_requested=limits.cache_right;
  report.optimization.bound_early_cut_requested=limits.bound_early_cut;
  if(!inspect_rs_part_bank(handle,report.family,err))return false;
  if(limits.cache_right&&!limits.bnb)return fail(err,errc::invalid_graph,0,"RS part RIGHT cache requires BnB");
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right))return fail(err,errc::invalid_graph,0,"RS part early bound cutoff requires cached BnB");
  auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.score_bytes||!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS part bank query needs positive output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank query reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool optimized=part_bank_->active->family.optimize(*value,out,query,limits,report.optimization,err);
    report.work=report.optimization.work;if(!optimized)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part bank query cancelled before publication");
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=cancellation.stop_requested()||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();report.output.current_bytes=0;
    auto& optimization=report.optimization;
    optimization.completed=optimization.optimal=optimization.verified=optimization.selected_identity=optimization.improved=false;
    optimization.baseline_total=optimization.score=optimization.ua_score=0;optimization.selected_derivation=__UINT64_MAX__;
    optimization.choices[0]=optimization.choices[1]=0;
    optimization.identity_verification.completed=false;optimization.identity_verification.score=optimization.identity_verification.ua_score=0;
    auto& display=optimization.final_display;display.completed=display.materialized=display.verified=false;
    display.contextual_total=display.score=display.ua_score=0;display.verification.completed=false;
    display.verification.score=display.verification.ua_score=0;
    optimization.status=err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    optimization.cancelled=report.cancelled;display.status=optimization.status;
    if(optimization.identity_verification.prepared)optimization.identity_verification.status=optimization.status;
    if(display.verification.prepared)display.verification.status=optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_part_bank_joint(const char* destination,rs_part_bank_handle handle,
    rs_part_anchor_selector selector,rs_part_joint_limits limits,rs_fold_handle& result,
    resident_rs_part_bank_pair_report& report,error& err) noexcept {
  if(limits.bnb&&(!limits.bound_early_cut||limits.cache_right))
    return create_rs_part_bank_pair_bnb(destination,handle,selector,limits,result,report,err);
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.family,err))return false;
  if(limits.bnb||limits.cache_right||limits.bound_early_cut)
    return fail(err,errc::unsupported,0,"RS part pair supports exhaustive search only");
  if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS part pair needs a positive named second clade");
  auto& owner=*part_bank_;auto& active=*owner.active;auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.score_bytes||!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS part pair needs positive output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part pair reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};uint64_t preparation_begin=__UINT64_MAX__;
  const bool prepared=[&]() noexcept {
    if(!select_part_anchor(active.carrier,selector.leaves,&selector.descendant,kernel,report.second_cut,
         report.work,report.selector_work,report.cancelled,true,err))return false;
    auto left=active.carrier.begin_clade(active.cut),right=active.carrier.begin_clade(report.second_cut);uint64_t a{},b{};
    bool has_a=active.carrier.next_clade(left,a),has_b=active.carrier.next_clade(right,b);
    while(has_a&&has_b){
      if(!bank_work(kernel,report.work,report.cancelled,err))return false;
      ++report.selector_work;
      if(a==b)return fail(err,errc::unsupported,a,"RS part pair anchors must be disjoint");
      if(a<b)has_a=active.carrier.next_clade(left,a);else has_b=active.carrier.next_clade(right,b);
    }
    preparation_begin=report.work;rs_part_family second{};buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:active.donors){
      if(!bank_work(kernel,report.work,report.cancelled,err)||!sources.push(donor,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
    auto construction=owner.limits;construction.kernel=kernel;construction.kernel.work.max_work-=report.work;
    const bool built=owner.mode==rs_part_bank_mode::partitioned?
      second.initialize_partitioned(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err):
      second.initialize(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err);
    if(!checked_add(report.work,report.second_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part pair preparation work overflows");
    report.preparation_work=report.work-preparation_begin;
    if(!built)return false;
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;value=::new(allocation) rs_fold{};
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto remaining=kernel;remaining.work.max_work-=report.work;
    const bool optimized=active.family.optimize_disjoint(second,*value,out,query,remaining,owner.limits.max_derivations,report.optimization,err);
    if(!checked_add(report.work,report.optimization.work,report.work))return fail(err,errc::overflow,0,"RS part pair query work overflows");
    if(!optimized)return false;
    return !cancellation.stop_requested()||fail(err,errc::resource_limit,report.work,"RS part pair cancelled before publication");
  }();
  // The ephemeral family and contributor pointer buffer have retired. Their
  // actual old/new overlap was charged to the existing live controller/query.
  if(preparation_begin!=__UINT64_MAX__&&report.work>=preparation_begin&&report.work-preparation_begin>=report.optimization.work)
    report.preparation_work=report.work-preparation_begin-report.optimization.work;
  report.controller=budget_metrics(owner.controller);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.second_preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();report.output.current_bytes=0;
    auto& optimized=report.optimization;optimized.completed=optimized.optimal=optimized.verified=optimized.selected_identity=optimized.improved=false;
    optimized.baseline_total=optimized.score=optimized.ua_score=0;optimized.selected_derivation=__UINT64_MAX__;
    optimized.selected[0]={};optimized.selected[1]={};optimized.identity_verification.completed=optimized.verification.completed=false;
    optimized.selected_row[0]={};optimized.selected_row[1]={};
    optimized.identity_verification.score=optimized.identity_verification.ua_score=optimized.verification.score=optimized.verification.ua_score=0;
    optimized.status=err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    if(optimized.identity_verification.prepared)optimized.identity_verification.status=optimized.status;
    if(optimized.verification.prepared)optimized.verification.status=optimized.status;
    optimized.cancelled=report.cancelled;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;object.private_budget=output;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_part_bank_joint(const char* destination,rs_part_bank_handle handle,
    rs_part_anchor_selector selector_b,rs_part_anchor_selector selector_c,rs_part_joint_limits limits,rs_fold_handle& result,
    resident_rs_part_bank_triple_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.family,err))return false;
  if(limits.bnb||limits.cache_right||limits.bound_early_cut)
    return fail(err,errc::unsupported,0,"RS part triple supports exhaustive search only");
  const rs_part_anchor_selector selectors[]{selector_b,selector_c};
  for(const auto& selector:selectors)if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS part triple needs two positive named secondary clades");
  auto& owner=*part_bank_;auto& active=*owner.active;auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.score_bytes||!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS part triple needs positive output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part triple reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};uint64_t preparation_begin=__UINT64_MAX__;
  const bool prepared=[&]() noexcept {
    if(!select_part_anchor(active.carrier,selector_b.leaves,&selector_b.descendant,kernel,report.second_cut,
         report.work,report.selector_work,report.cancelled,true,err)||
       !select_part_anchor(active.carrier,selector_c.leaves,&selector_c.descendant,kernel,report.third_cut,
         report.work,report.selector_work,report.cancelled,true,err))return false;
    const uint64_t cuts[]{active.cut,report.second_cut,report.third_cut};
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j){
      auto left=active.carrier.begin_clade(cuts[i]),right=active.carrier.begin_clade(cuts[j]);uint64_t a{},b{};
      bool has_a=active.carrier.next_clade(left,a),has_b=active.carrier.next_clade(right,b);
      while(has_a&&has_b){
        if(!bank_work(kernel,report.work,report.cancelled,err))return false;
        ++report.selector_work;
        if(a==b)return fail(err,errc::unsupported,a,"RS part triple anchors must be pairwise disjoint");
        if(a<b)has_a=active.carrier.next_clade(left,a);else has_b=active.carrier.next_clade(right,b);
      }
    }
    preparation_begin=report.work;rs_part_family second{},third{};buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:active.donors){
      if(!bank_work(kernel,report.work,report.cancelled,err)||!sources.push(donor,err))return false;
      query.note_copy(sizeof(rs_fold*));
    }
    auto construction=owner.limits;construction.kernel=kernel;construction.kernel.work.max_work-=report.work;
    const bool built=owner.mode==rs_part_bank_mode::partitioned?
      second.initialize_partitioned(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err):
      second.initialize(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err);
    if(!checked_add(report.work,report.second_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part triple preparation work overflows");
    report.preparation_work=report.work-preparation_begin;
    if(!built)return false;
    construction.kernel.work.max_work=kernel.work.max_work-report.work;
    const bool third_built=owner.mode==rs_part_bank_mode::partitioned?
      third.initialize_partitioned(active.carrier,report.third_cut,sources.data(),sources.size(),owner.controller,query,construction,report.third_preparation,err):
      third.initialize(active.carrier,report.third_cut,sources.data(),sources.size(),owner.controller,query,construction,report.third_preparation,err);
    if(!checked_add(report.work,report.third_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part triple preparation work overflows");
    report.preparation_work=report.work-preparation_begin;
    if(!third_built)return false;
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;value=::new(allocation) rs_fold{};
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto remaining=kernel;remaining.work.max_work-=report.work;
    const bool optimized=active.family.optimize_disjoint(second,third,*value,out,query,remaining,owner.limits.max_derivations,report.optimization,err);
    if(!checked_add(report.work,report.optimization.work,report.work))return fail(err,errc::overflow,0,"RS part triple query work overflows");
    if(!optimized)return false;
    return !cancellation.stop_requested()||fail(err,errc::resource_limit,report.work,"RS part triple cancelled before publication");
  }();
  // The ephemeral families and contributor pointer buffer have retired. Their
  // actual old/new overlap was charged to the existing live controller/query.
  if(preparation_begin!=__UINT64_MAX__&&report.work>=preparation_begin&&report.work-preparation_begin>=report.optimization.work)
    report.preparation_work=report.work-preparation_begin-report.optimization.work;
  report.controller=budget_metrics(owner.controller);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.second_preparation.cancelled||report.third_preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();report.output.current_bytes=0;
    auto& optimized=report.optimization;optimized.completed=optimized.optimal=optimized.verified=optimized.selected_identity=optimized.improved=false;
    optimized.baseline_total=optimized.score=optimized.ua_score=0;optimized.selected_derivation=__UINT64_MAX__;
    for(unsigned side=0;side<3;++side){optimized.selected[side]={};optimized.selected_row[side]={};}
    optimized.identity_verification.completed=optimized.verification.completed=false;
    optimized.identity_verification.score=optimized.identity_verification.ua_score=optimized.verification.score=optimized.verification.ua_score=0;
    optimized.status=err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    if(optimized.identity_verification.prepared)optimized.identity_verification.status=optimized.status;
    if(optimized.verification.prepared)optimized.verification.status=optimized.status;
    optimized.cancelled=report.cancelled;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;object.private_budget=output;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_part_bank_triple_global_bnb(const char* destination,rs_part_bank_handle handle,
    rs_part_anchor_selector selector_b,rs_part_anchor_selector selector_c,rs_context_limits kernel,
    rs_fold_handle& result,resident_rs_part_bank_triple_global_report& report,error& err) noexcept {
  report={};auto& base=report.base;auto& triple=base.optimization;auto& global=report.global;
  base.bank=handle;timer elapsed{base.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,base.family,err))return false;
  const rs_part_anchor_selector selectors[]{selector_b,selector_c};
  for(const auto& selector:selectors)if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS global triple needs two positive named secondary clades");
  auto& owner=*part_bank_;auto& active=*owner.active;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  base.max_work=kernel.work.max_work;base.max_classes=kernel.max_classes;base.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.working_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS global triple needs positive working/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.working_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,base.reserved_bytes))
    return fail(err,errc::overflow,0,"RS global triple reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  base.attempted=true;memory_budget query{options_.score_bytes},working{options_.working_bytes};memory_budget* output{};rs_fold* value{};
  uint64_t preparation_begin=__UINT64_MAX__,optimization_begin=__UINT64_MAX__;
  const auto plus=[&](uint64_t& total,uint64_t amount) noexcept {
    return checked_add(total,amount,total)||fail(err,errc::overflow,0,"RS global triple counter overflows");
  };
  const auto remaining=[&]() noexcept {auto out=kernel;out.work.max_work-=base.work;return out;};
  const auto step=[&]() noexcept {return bank_work(kernel,base.work,base.cancelled,err);};
  const bool prepared=[&]() noexcept {
    if(!select_part_anchor(active.carrier,selector_b.leaves,&selector_b.descendant,kernel,base.second_cut,base.work,base.selector_work,base.cancelled,true,err)||
       !select_part_anchor(active.carrier,selector_c.leaves,&selector_c.descendant,kernel,base.third_cut,base.work,base.selector_work,base.cancelled,true,err))return false;
    const uint64_t cuts[]{active.cut,base.second_cut,base.third_cut};
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j){
      auto a=active.carrier.begin_clade(cuts[i]),b=active.carrier.begin_clade(cuts[j]);uint64_t left{},right{};
      bool has_a=active.carrier.next_clade(a,left),has_b=active.carrier.next_clade(b,right);
      while(has_a&&has_b){if(!step())return false;++base.selector_work;
        if(left==right)return fail(err,errc::unsupported,left,"RS global triple anchors must be pairwise disjoint");
        if(left<right)has_a=active.carrier.next_clade(a,left);else has_b=active.carrier.next_clade(b,right);}
    }
    preparation_begin=base.work;buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:active.donors){if(!step()||!sources.push(donor,err))return false;query.note_copy(sizeof(rs_fold*));}
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;value=::new(allocation) rs_fold{};
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const load_options prefix_out{.memory=&working,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto construction=owner.limits;construction.kernel=remaining();
    const bool optimized=active.family.prepare_and_optimize_disjoint_global_bnb(base.second_cut,base.third_cut,sources.data(),sources.size(),
      selector_c.leaves,selector_c.descendant,owner.mode==rs_part_bank_mode::partitioned,*value,out,prefix_out,
      owner.controller,query,construction,base.second_preparation,base.third_preparation,triple,global,err);
    if(!plus(base.work,base.second_preparation.work)||!plus(base.work,base.third_preparation.work))return false;
    base.preparation_work=base.work-preparation_begin;
    if(base.second_preparation.prepared&&base.third_preparation.prepared)optimization_begin=base.work;
    if(!plus(base.work,triple.work)||!optimized)return false;
    return !cancellation.stop_requested()||fail(err,errc::resource_limit,base.work,"RS global triple cancelled before publication");
  }();
  if(optimization_begin!=__UINT64_MAX__)triple.work=base.work-optimization_begin;
  else if(preparation_begin!=__UINT64_MAX__)base.preparation_work=base.work-preparation_begin;
  base.query=budget_metrics(query);base.controller=budget_metrics(owner.controller);report.working=budget_metrics(working);
  if(output)base.output=budget_metrics(*output);
  base.cancelled=base.cancelled||cancellation.stop_requested()||triple.cancelled;
  triple.status=prepared?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  triple.completed=triple.optimal=triple.verified=prepared;triple.cancelled=base.cancelled;
  if(!prepared){if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();base.output.current_bytes=0;
    triple.baseline_total=triple.score=triple.ua_score=0;triple.selected_derivation=__UINT64_MAX__;triple.selected_identity=triple.improved=false;
    for(unsigned side=0;side<3;++side){triple.selected[side]={};triple.selected_row[side]={};}
    triple.identity_verification.completed=triple.verification.completed=false;
    triple.identity_verification.score=triple.identity_verification.ua_score=triple.verification.score=triple.verification.ua_score=0;
    if(triple.identity_verification.prepared)triple.identity_verification.status=triple.status;
    if(triple.verification.prepared)triple.verification.status=triple.status;
    return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;object.private_budget=output;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};base.result=result;base.published=true;return true;
}

bool workspace::create_rs_part_bank_triple_bnb(const char* destination,rs_part_bank_handle handle,
    rs_part_anchor_selector selector_b,rs_part_anchor_selector selector_c,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_bank_triple_bnb_report& report,error& err) noexcept {
  report={};auto& base=report.base;auto& triple=base.optimization;auto& conditioned=report.conditioned;
  base.bank=handle;timer elapsed{base.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,base.family,err))return false;
  if(!limits.bnb||limits.cache_right||limits.bound_early_cut)
    return fail(err,errc::unsupported,0,"RS conditioned triple requires uncached complete-sweep BnB");
  const rs_part_anchor_selector selectors[]{selector_b,selector_c};
  for(const auto& selector:selectors)if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS conditioned triple needs two positive named secondary clades");
  auto& owner=*part_bank_;auto& active=*owner.active;auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  base.max_work=kernel.work.max_work;base.max_classes=kernel.max_classes;base.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.working_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS conditioned triple needs positive working/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.working_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,base.reserved_bytes))
    return fail(err,errc::overflow,0,"RS conditioned triple reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  base.attempted=true;memory_budget query{options_.score_bytes},working{options_.working_bytes};memory_budget* output{};rs_fold* value{};
  uint64_t preparation_begin=__UINT64_MAX__,optimization_begin=__UINT64_MAX__,best=__UINT64_MAX__,best_ua{};
  const auto plus=[&](uint64_t& total,uint64_t amount) noexcept {
    return checked_add(total,amount,total)||fail(err,errc::overflow,0,"RS conditioned triple counter overflows");
  };
  const auto charge=[&](uint64_t amount,uint64_t& phase) noexcept {return plus(base.work,amount)&&plus(phase,amount);};
  const auto remaining=[&]() noexcept {auto out=kernel;out.work.max_work-=base.work;return out;};
  const auto step=[&]() noexcept {return bank_work(kernel,base.work,base.cancelled,err);};
  const auto account_emission=[&](uint64_t nodes,uint64_t members,uint64_t copies) noexcept {
    return plus(triple.materialized_nodes,nodes)&&plus(triple.materialized_clade_members,members)&&plus(triple.topology_copy_bytes,copies);
  };
  const bool prepared=[&]() noexcept {
    if(!select_part_anchor(active.carrier,selector_b.leaves,&selector_b.descendant,kernel,base.second_cut,base.work,base.selector_work,base.cancelled,true,err)||
       !select_part_anchor(active.carrier,selector_c.leaves,&selector_c.descendant,kernel,base.third_cut,base.work,base.selector_work,base.cancelled,true,err))return false;
    const uint64_t cuts[]{active.cut,base.second_cut,base.third_cut};
    for(unsigned i=0;i<3;++i)for(unsigned j=i+1;j<3;++j){
      auto a=active.carrier.begin_clade(cuts[i]),b=active.carrier.begin_clade(cuts[j]);uint64_t left{},right{};
      bool has_a=active.carrier.next_clade(a,left),has_b=active.carrier.next_clade(b,right);
      while(has_a&&has_b){if(!step())return false;++base.selector_work;
        if(left==right)return fail(err,errc::unsupported,left,"RS conditioned triple anchors must be pairwise disjoint");
        if(left<right)has_a=active.carrier.next_clade(a,left);else has_b=active.carrier.next_clade(b,right);}
    }
    preparation_begin=base.work;rs_part_family original_b{},original_c{};buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:active.donors){if(!step()||!sources.push(donor,err))return false;query.note_copy(sizeof(rs_fold*));}
    auto construction=owner.limits;construction.kernel=remaining();
    const bool built_b=owner.mode==rs_part_bank_mode::partitioned?
      original_b.initialize_partitioned(active.carrier,base.second_cut,sources.data(),sources.size(),owner.controller,query,construction,base.second_preparation,err):
      original_b.initialize(active.carrier,base.second_cut,sources.data(),sources.size(),owner.controller,query,construction,base.second_preparation,err);
    if(!plus(base.work,base.second_preparation.work))return false;
    base.preparation_work=base.work-preparation_begin;if(!built_b)return false;
    construction.kernel=remaining();
    const bool built_c=owner.mode==rs_part_bank_mode::partitioned?
      original_c.initialize_partitioned(active.carrier,base.third_cut,sources.data(),sources.size(),owner.controller,query,construction,base.third_preparation,err):
      original_c.initialize(active.carrier,base.third_cut,sources.data(),sources.size(),owner.controller,query,construction,base.third_preparation,err);
    if(!plus(base.work,base.third_preparation.work))return false;
    base.preparation_work=base.work-preparation_begin;if(!built_c)return false;
    optimization_begin=base.work;
    const rs_part_family* families[]{&active.family,&original_b,&original_c};
    const rs_part_family_metrics* metrics[]{&active.metrics,&base.second_preparation,&base.third_preparation};
    for(unsigned side=0;side<3;++side){triple.anchor_cut[side]=cuts[side];triple.side_derivations[side]=metrics[side]->derivations;
      triple.partition_count[side]=metrics[side]->partition_count;}
    uint64_t prefixes{};const rs_part_family_limits ceilings{};
    if(!owner.limits.max_derivations||owner.limits.max_derivations>ceilings.max_derivations||
       !triple.side_derivations[0]||!triple.side_derivations[1]||!triple.side_derivations[2]||
       !checked_mul(triple.side_derivations[0],triple.side_derivations[1],prefixes)||
       !checked_mul(prefixes,triple.side_derivations[2],triple.derivations)||triple.derivations>owner.limits.max_derivations)
      return fail(err,errc::resource_limit,0,"RS conditioned triple derivation product exceeds limit");
    triple.classes=active.metrics.classes;triple.sites=active.metrics.sites;triple.logical_leaves=active.metrics.logical_leaves;
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;value=::new(allocation) rs_fold{};
    triple.output_baseline_bytes=output->current();const auto working_baseline=working.current();
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const load_options prefix_out{.memory=&working,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    // The original preparation witnesses do not establish this query's UB.
    const bool seeded=active.carrier.score({kernel.work.max_work-base.work},triple.identity_verification,err,&query);
    triple.identity_work=triple.identity_verification.work;
    if(!plus(base.work,triple.identity_work)||!seeded)return false;
    if(cancellation.stop_requested()){base.cancelled=true;return fail(err,errc::resource_limit,base.work,"RS conditioned triple cancelled before UB");}
    for(const auto* m:metrics)if(!m->seed_verified||m->seed_score!=triple.identity_verification.score||m->seed_ua_score!=triple.identity_verification.ua_score)
      return fail(err,errc::invalid_graph,0,"RS conditioned triple original seed differs");
    triple.identity_verifications=1;triple.baseline_total=best=triple.identity_verification.score;best_ua=triple.identity_verification.ua_score;
    triple.selected_derivation=0;triple.prepared=true;
    const auto resolve=[&](unsigned side,uint64_t ordinal,rs_part_pair_choice& choice) noexcept {
      for(uint64_t p=0;p<triple.partition_count[side];++p){if(!step())return false;rs_part_partition_metrics row{};
        if(!families[side]->inspect_partition(p,row,err))return false;
        if(ordinal>=row.derivation_offset&&ordinal-row.derivation_offset<row.derivations){const auto local=ordinal-row.derivation_offset;
          choice={p,local/row.slot_options[1],local%row.slot_options[1],ordinal};return true;}}
      return fail(err,errc::invalid_graph,ordinal,"RS conditioned triple original ordinal is unavailable");
    };
    for(uint64_t ordinal=0;ordinal<prefixes;++ordinal){
      rs_part_pair_choice ab[2]{};const auto control_begin=base.work;
      const bool resolved=step()&&resolve(0,ordinal/triple.side_derivations[1],ab[0])&&resolve(1,ordinal%triple.side_derivations[1],ab[1]);
      if(!plus(conditioned.prefix_control_work,base.work-control_begin)||!resolved)return false;
      const bool reuse_original=ordinal==0&&ab[0].derivation==0&&ab[1].derivation==0&&
        ab[0].partition==0&&ab[0].left==0&&ab[0].right==0&&ab[1].partition==0&&ab[1].left==0&&ab[1].right==0;
      if(!plus(conditioned.prefixes_started,1))return false;
      bool prefix_attempted{};
      const bool prefix_ok=[&]() noexcept {
        rs_part_joint_selection selection{};rs_part_joint_metrics searched{};bool optimized{};
        if(!reuse_original){
          prefix_attempted=true;construction=owner.limits;construction.kernel=remaining();rs_part_pair_prefix_select_metrics selected_prefix{};
          optimized=active.family.select_disjoint_pair_prefix(original_b,ab,original_c,sources.data(),sources.size(),
            selector_c.leaves,selector_c.descendant,owner.mode==rs_part_bank_mode::partitioned,
            prefix_out,owner.controller,query,out,construction,selection,selected_prefix,err);
          const auto& emitted=selected_prefix.prefix;const auto& selected=selected_prefix.selection;
          base.cancelled=base.cancelled||selected_prefix.cancelled;
          if(!charge(emitted.work,conditioned.ab_work)||!plus(conditioned.ab_verification_work,emitted.verification.work)||
             !charge(selected_prefix.selector_work,conditioned.c_selector_work)||
             !account_emission(emitted.materialized_nodes,emitted.materialized_clade_members,emitted.topology_copy_bytes))return false;
          if(emitted.completed&&!plus(conditioned.ab_materializations,1))return false;
          if(selected_prefix.selection_attempted&&!plus(conditioned.c_rebuilds,1))return false;
          const auto& rebuilt=selected.preparation;const auto& reused=selected.inside_reuse;
          base.cancelled=base.cancelled||selected.cancelled;
          if(!charge(rebuilt.work,conditioned.c_preparation_work)||!plus(conditioned.c_preparation_seed_work,rebuilt.seed_verification.work)||
             !plus(conditioned.c_preparation_seed_verifications,uint64_t(rebuilt.seed_verified))||
             !charge(selected.correspondence_work,conditioned.c_correspondence_work)||
             !plus(conditioned.c_context_work,rebuilt.context.work)||!plus(conditioned.c_context_binding_work,reused.binding_work)||
             !plus(conditioned.c_context_inside_reuses,uint64_t(reused.completed))||!plus(conditioned.c_context_reused_forms,reused.source_forms)||
             !plus(conditioned.c_context_evaluated_forms,reused.evaluated_forms)||!plus(conditioned.c_context_reused_classes,reused.classes_reused))return false;
          searched=selected.search;
        }else{
          const auto before=base.work;
          const bool original_children=[&]() noexcept {
            for(unsigned axis=0;axis<2;++axis){if(!step())return false;
              const auto* cut=active.carrier.node(cuts[axis]);
              const auto* part=cut&&cut->partition_count==1?active.carrier.partition(cut->partitions_begin):nullptr;
              if(!cut||cut->logical_leaf!=__UINT64_MAX__||!part||part->slot_count!=2)
                return fail(err,errc::invalid_graph,cuts[axis],"RS conditioned triple original AB cut differs");
              for(unsigned side=0;side<2;++side){if(!step())return false;rs_part_option_view option{};
                if(!families[axis]->inspect_option(0,side,0,option,err))return false;
                const auto* slot=active.carrier.slot(part->slots_begin+side);
                if(!slot||slot->alternative_count!=1||!option.source||!option.source->shares_backing(active.carrier)||
                   option.node!=active.carrier.alternative(slot->alternatives_begin)||option.node>=cuts[axis])
                  return fail(err,errc::invalid_graph,axis,"RS conditioned triple original AB child source differs");}
            }
            return true;
          }();
          if(!plus(conditioned.prefix_control_work,base.work-before)||!original_children||!plus(conditioned.original_ab_reuses,1))return false;
          uint64_t cut=__UINT64_MAX__;
          if(!select_part_anchor(active.carrier,selector_c.leaves,&selector_c.descendant,kernel,cut,base.work,conditioned.c_selector_work,base.cancelled,true,err))return false;
          if(cut!=base.third_cut)return fail(err,errc::invalid_graph,cut,"RS conditioned triple original C cut differs");
          rs_part_joint_limits search{};search.kernel=remaining();search.bnb=true;
          optimized=original_c.select(selection,out,query,search,searched,err);
        }
        base.cancelled=base.cancelled||searched.cancelled;
        if(!charge(searched.work,conditioned.c_search_work)||!plus(conditioned.c_search_identity_work,searched.identity_work)||
           !plus(conditioned.c_search_identity_verifications,searched.identity_verifications)||!plus(conditioned.c_incumbents_verified,searched.incumbents_verified)||
           !plus(conditioned.c_incumbent_work,searched.incumbent_work)||!plus(conditioned.c_incumbent_score_work,searched.incumbent_score_work)||
           !plus(conditioned.c_incumbent_node_class_cells,searched.incumbent_node_class_cells)||
           !plus(triple.candidates_scored,searched.candidates_scored)||!plus(conditioned.covered_derivations,searched.covered_derivations)||
           !plus(conditioned.bounds,searched.bounds)||!plus(conditioned.pruned_prefixes,searched.pruned_prefixes)||
           !plus(conditioned.left_branches,searched.left_branches)||!plus(conditioned.right_branches,searched.right_branches)||
           !plus(triple.temporary_restorations,searched.temporary_restorations)||
           !account_emission(searched.incumbent_materialized_nodes,searched.incumbent_materialized_clade_members,searched.incumbent_topology_copy_bytes))return false;
        if(!optimized)return false;
        if(!selection.completed||!selection.verified||searched.verified||searched.final_display.materialized||
           searched.final_display.verified||searched.final_display.verification.completed)
          return fail(err,errc::invalid_graph,ordinal,"RS conditioned triple numeric selection finish differs");
        if(searched.derivations!=triple.side_derivations[2]||(reuse_original&&
           (searched.identity_verification.score!=triple.identity_verification.score||searched.identity_verification.ua_score!=triple.identity_verification.ua_score)))
          return fail(err,errc::invalid_graph,ordinal,"RS conditioned triple C seed or domain differs from current AB");
        if(!plus(conditioned.c_selections_completed,1)||!plus(conditioned.c_selections_verified,1))return false;
        rs_part_pair_choice original_choice{};const auto correspondence_begin=base.work;
        const bool mapped=resolve(2,selection.derivation,original_choice);
        if(!plus(conditioned.prefix_control_work,base.work-correspondence_begin)||!mapped)return false;
        if(original_choice.partition!=selection.partition||original_choice.left!=selection.choices[0]||original_choice.right!=selection.choices[1])
          return fail(err,errc::invalid_graph,ordinal,"RS conditioned triple selected C ordinal differs");
        uint64_t global{};if(!checked_mul(ordinal,triple.side_derivations[2],global)||!checked_add(global,selection.derivation,global))
          return fail(err,errc::overflow,ordinal,"RS conditioned triple original tuple overflows");
        // Only the winning fresh local whole witness may improve global UB.
        if(selection.score<best){best=selection.score;best_ua=selection.ua_score;triple.selected_derivation=global;
          triple.selected[0]=ab[0];triple.selected[1]=ab[1];triple.selected[2]=original_choice;
          if(!plus(triple.incumbents_verified,1))return false;}
        return !cancellation.stop_requested()||fail(err,errc::resource_limit,base.work,"RS conditioned triple cancelled after prefix");
      }();
      if(working.current()!=working_baseline||output->current()!=triple.output_baseline_bytes)
        return fail(err,errc::invalid_graph,ordinal,"RS conditioned triple prefix backing did not retire");
      if(prefix_attempted&&!plus(conditioned.working_restorations,1))return false;
      if(!prefix_ok||!plus(conditioned.prefixes_completed,1))return false;
    }
    uint64_t coverage{};if(!checked_add(triple.candidates_scored,conditioned.covered_derivations,coverage)||coverage!=triple.derivations)
      return fail(err,errc::invalid_graph,coverage,"RS conditioned triple did not cover its complete original domain");
    rs_part_pair_display_metrics final{};
    const bool emitted=active.family.materialize_disjoint_display(original_b,original_c,triple.selected,*value,out,query,remaining(),final,err);
    triple.verification=final.verification;base.cancelled=base.cancelled||final.cancelled;
    if(!charge(final.work,triple.final_work)||!account_emission(final.materialized_nodes,final.materialized_clade_members,final.topology_copy_bytes)||!emitted)return false;
    if(final.verification.score!=best||final.verification.ua_score!=best_ua)
      return fail(err,errc::invalid_graph,triple.selected_derivation,"RS conditioned triple final ORIGINAL TOTAL/UA differs");
    for(unsigned side=0;side<3;++side)if(!families[side]->inspect_partition(triple.selected[side].partition,triple.selected_row[side],err))return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,base.work,"RS conditioned triple cancelled before publication");
    triple.score=best;triple.ua_score=best_ua;triple.selected_identity=!triple.selected_derivation;triple.improved=best<triple.baseline_total;return true;
  }();
  if(optimization_begin!=__UINT64_MAX__)triple.work=base.work-optimization_begin;
  else if(preparation_begin!=__UINT64_MAX__)base.preparation_work=base.work-preparation_begin;
  triple.candidate_work=conditioned.c_search_work;base.query=budget_metrics(query);base.controller=budget_metrics(owner.controller);report.working=budget_metrics(working);
  if(output)base.output=budget_metrics(*output);
  base.cancelled=base.cancelled||cancellation.stop_requested();
  triple.status=prepared?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  triple.completed=triple.optimal=triple.verified=prepared;triple.cancelled=base.cancelled;
  if(!prepared){if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();base.output.current_bytes=0;
    triple.baseline_total=triple.score=triple.ua_score=0;triple.selected_derivation=__UINT64_MAX__;triple.selected_identity=triple.improved=false;
    for(unsigned side=0;side<3;++side){triple.selected[side]={};triple.selected_row[side]={};}
    triple.identity_verification.completed=triple.verification.completed=false;
    triple.identity_verification.score=triple.identity_verification.ua_score=triple.verification.score=triple.verification.ua_score=0;
    if(triple.identity_verification.prepared)triple.identity_verification.status=triple.status;
    if(triple.verification.prepared)triple.verification.status=triple.status;
    return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;object.private_budget=output;
  object.kind=object_kind::rs_fold;object.load_number=0;result={slot,object.generation,this};base.result=result;base.published=true;return true;
}

bool workspace::create_rs_part_bank_pair_bnb(const char* destination,rs_part_bank_handle handle,
    rs_part_anchor_selector selector,rs_part_joint_limits limits,rs_fold_handle& result,
    resident_rs_part_bank_pair_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.family,err))return false;
  if(!selector.leaves||!selector.descendant.data||!selector.descendant.size)
    return fail(err,errc::unsupported,0,"RS part pair needs a positive named second clade");
  auto& owner=*part_bank_;auto& active=*owner.active;auto& kernel=limits.kernel;clamp_bank_kernel(kernel,options_);
  if(kernel.work.max_work>owner.limits.kernel.work.max_work)kernel.work=owner.limits.kernel.work;
  if(kernel.max_classes>owner.limits.kernel.max_classes)kernel.max_classes=owner.limits.kernel.max_classes;
  if(kernel.tile_classes>owner.limits.kernel.tile_classes)kernel.tile_classes=owner.limits.kernel.tile_classes;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!options_.working_bytes||!options_.score_bytes||!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS conditioned pair needs positive working/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.working_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS conditioned pair reservations overflow");
  if(!admission(extra,false,err))return false;
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,stop},workspace_stop{options_.cancellation,stop};kernel.cancellation=cancellation.get_token();
  report.attempted=true;memory_budget query{options_.score_bytes},working{options_.working_bytes};memory_budget* output{};rs_fold* value{};
  uint64_t preparation_begin=__UINT64_MAX__,optimization_begin=__UINT64_MAX__,best=__UINT64_MAX__,best_ua{};
  auto& pair=report.optimization;auto& conditioned=report.conditioned;
  conditioned.bound_early_cut_requested=limits.bound_early_cut;
  const auto plus=[&](uint64_t& total,uint64_t amount) noexcept {
    return checked_add(total,amount,total)||fail(err,errc::overflow,0,"RS conditioned pair counter overflows");
  };
  const auto charge=[&](uint64_t amount,uint64_t& phase) noexcept {return plus(report.work,amount)&&plus(phase,amount);};
  const auto remaining=[&]() noexcept {auto out=kernel;out.work.max_work-=report.work;return out;};
  const auto step=[&]() noexcept {return bank_work(kernel,report.work,report.cancelled,err);};
  const auto account_emission=[&](uint64_t nodes,uint64_t members,uint64_t copies) noexcept {
    return plus(pair.materialized_nodes,nodes)&&plus(pair.materialized_clade_members,members)&&plus(pair.topology_copy_bytes,copies);
  };
  const bool prepared=[&]() noexcept {
    if(!select_part_anchor(active.carrier,selector.leaves,&selector.descendant,kernel,report.second_cut,report.work,report.selector_work,report.cancelled,true,err))return false;
    auto ac=active.carrier.begin_clade(active.cut),bc=active.carrier.begin_clade(report.second_cut);uint64_t a{},b{};
    bool has_a=active.carrier.next_clade(ac,a),has_b=active.carrier.next_clade(bc,b);
    while(has_a&&has_b){if(!step())return false;++report.selector_work;
      if(a==b)return fail(err,errc::unsupported,a,"RS part pair anchors must be disjoint");
      if(a<b)has_a=active.carrier.next_clade(ac,a);else has_b=active.carrier.next_clade(bc,b);}
    preparation_begin=report.work;rs_part_family original_b{};buffer<const rs_fold*> sources{query,true};
    for(const auto* donor:active.donors){if(!step()||!sources.push(donor,err))return false;query.note_copy(sizeof(rs_fold*));}
    auto construction=owner.limits;construction.kernel=remaining();
    const bool built=owner.mode==rs_part_bank_mode::partitioned?
      original_b.initialize_partitioned(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err):
      original_b.initialize(active.carrier,report.second_cut,sources.data(),sources.size(),owner.controller,query,construction,report.second_preparation,err);
    if(!plus(report.work,report.second_preparation.work))return false;
    report.preparation_work=report.work-preparation_begin;if(!built)return false;
    optimization_begin=report.work;pair.anchor_cut[0]=active.cut;pair.anchor_cut[1]=report.second_cut;
    pair.side_derivations[0]=active.metrics.derivations;pair.side_derivations[1]=report.second_preparation.derivations;
    pair.partition_count[0]=active.metrics.partition_count;pair.partition_count[1]=report.second_preparation.partition_count;
    if(!checked_mul(pair.side_derivations[0],pair.side_derivations[1],pair.derivations)||!pair.derivations||pair.derivations>owner.limits.max_derivations)
      return fail(err,errc::resource_limit,0,"RS part pair derivation product exceeds limit");
    pair.classes=active.metrics.classes;pair.sites=active.metrics.sites;pair.logical_leaves=active.metrics.logical_leaves;
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;value=::new(allocation) rs_fold{};
    pair.output_baseline_bytes=output->current();const auto working_baseline=working.current();
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const load_options prefix_out{.memory=&working,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const auto resolve_a=[&](uint64_t ordinal,rs_part_pair_choice& choice) noexcept {
      for(uint64_t p=0;p<active.metrics.partition_count;++p){if(!step())return false;rs_part_partition_metrics row{};
        if(!active.family.inspect_partition(p,row,err))return false;
        if(ordinal>=row.derivation_offset&&ordinal-row.derivation_offset<row.derivations){const auto local=ordinal-row.derivation_offset;
          choice={p,local/row.slot_options[1],local%row.slot_options[1],ordinal};return true;}}
      return fail(err,errc::invalid_graph,ordinal,"RS conditioned A ordinal is unavailable");
    };
    const auto same_shape=[&](rs_part_option_view left,rs_part_option_view right) noexcept {
      struct nodes {uint64_t left{},right{};};buffer<nodes> pending{query,true};if(!pending.push({left.node,right.node},err))return false;query.note_copy(sizeof(nodes));
      while(!pending.empty()){if(!step())return false;const auto at=pending[pending.size()-1];pending.pop();
        const auto* x=left.source->node(at.left);const auto* y=right.source->node(at.right);
        if(!x||!y)return fail(err,errc::invalid_graph,0,"RS conditioned B option node is unavailable");
        if(x->logical_leaf!=__UINT64_MAX__||y->logical_leaf!=__UINT64_MAX__){if(x->logical_leaf!=y->logical_leaf)
            return fail(err,errc::invalid_graph,0,"RS conditioned B option order differs");
          continue;}
        const auto* xp=left.source->partition(x->partitions_begin);const auto* yp=right.source->partition(y->partitions_begin);
        if(x->partition_count!=1||y->partition_count!=1||!xp||!yp||xp->slot_count!=2||yp->slot_count!=2)
          return fail(err,errc::invalid_graph,0,"RS conditioned B option is not fixed binary");
        for(unsigned side=0;side<2;++side){const auto* xs=left.source->slot(xp->slots_begin+side);const auto* ys=right.source->slot(yp->slots_begin+side);
          if(!xs||!ys||xs->alternative_count!=1||ys->alternative_count!=1)return fail(err,errc::invalid_graph,0,"RS conditioned B option has choices");
          const auto xn=left.source->alternative(xs->alternatives_begin),yn=right.source->alternative(ys->alternatives_begin);
          if(xn>=at.left||yn>=at.right)return fail(err,errc::invalid_graph,0,"RS conditioned B option child order is invalid");
          if(!pending.push({xn,yn},err))return false;
          query.note_copy(sizeof(nodes));}}
      return true;
    };
    {
    rs_part_left_cache left_cache{query};
    struct cache_snapshot {
      const rs_part_left_cache& cache;rs_part_pair_conditioned_metrics& out;
      ~cache_snapshot(){rs_part_left_cache_metrics m{};cache.inspect(m);
        out.left_cache_entries=m.entries;
        out.left_cache_rows=m.rows;
        out.left_cache_payload_bytes=m.payload_bytes;
        out.left_cache_charge_bytes=m.charge_bytes;
        out.left_cache_work=m.work;
        out.left_cache_binding_work=m.binding_work;
        out.left_cache_tiles=m.tiles;
        out.left_cache_node_class_cells=m.node_class_cells;
        out.left_cache_topologies_prepared=m.topologies_prepared;
        out.left_cache_entries_prepared=m.entries_prepared;
        out.left_cache_hits=m.hits;
        out.left_cache_lookups=m.lookups;
        out.left_cache_dag_source_nodes=m.dag_source_nodes;
        out.left_cache_dag_unique_nodes=m.dag_unique_nodes;
        out.left_cache_dag_unique_edges=m.dag_unique_edges;
        out.left_cache_dag_intern_probes=m.dag_intern_probes;
        out.left_cache_dag_compile_work=m.dag_compile_work;
        out.left_cache_dag_batches_prepared=m.dag_batches_prepared;
      }
    } snapshot{left_cache,conditioned};
    for(uint64_t ordinal=0;ordinal<pair.side_derivations[0];++ordinal){
      if(!step())return false;
      rs_part_pair_choice a_choice{};if(!resolve_a(ordinal,a_choice))return false;
      // Only the ORIGINAL identity tuple keeps both original frozen contexts.
      // Nonzero partitions' (0,0) choices still need their actual owned prefix.
      const bool reuse_original=ordinal==0&&a_choice.partition==0&&
        a_choice.left==0&&a_choice.right==0&&a_choice.derivation==0;
      ++conditioned.prefixes_started;bool prefix_output_attempted{};
      const bool prefix_ok=[&]() noexcept {
        rs_part_joint_selection selection{};rs_part_joint_metrics searched{};rs_part_joint_limits search{};
        bool optimized{};
        if(!reuse_original){
          prefix_output_attempted=true;construction=owner.limits;construction.kernel=remaining();
          rs_part_prefix_select_metrics selected_prefix{};
          if(limits.cache_right)
            optimized=active.family.select_disjoint_prefix_with_left_cache(left_cache,a_choice,original_b,sources.data(),sources.size(),
              selector.leaves,selector.descendant,owner.mode==rs_part_bank_mode::partitioned,true,
              limits.bound_early_cut?rs_part_bound_policy::tile_prefix:rs_part_bound_policy::complete,
              prefix_out,owner.controller,query,out,construction,selection,selected_prefix,err);
          else optimized=active.family.select_disjoint_prefix(a_choice,original_b,sources.data(),sources.size(),
            selector.leaves,selector.descendant,owner.mode==rs_part_bank_mode::partitioned,false,
            prefix_out,owner.controller,query,out,construction,selection,selected_prefix,err);
          if(!charge(selected_prefix.prefix_work,conditioned.a_work)||
             !charge(selected_prefix.selector_work,conditioned.b_selector_work)||
             !account_emission(selected_prefix.materialized_nodes,selected_prefix.materialized_clade_members,
               selected_prefix.topology_copy_bytes))return false;
          if(selected_prefix.prefix_emitted)++conditioned.a_materializations;
          if(selected_prefix.selection_attempted)++conditioned.b_rebuilds;
          const auto& prepared_selection=selected_prefix.selection;
          const auto& rebuilt=prepared_selection.preparation;const auto& reused=prepared_selection.inside_reuse;
          if(!plus(conditioned.b_context_work,rebuilt.context.work)||!plus(conditioned.b_context_binding_work,reused.binding_work)||
             !plus(conditioned.b_context_inside_reuses,uint64_t(reused.completed))||!plus(conditioned.b_context_reused_forms,reused.source_forms)||
             !plus(conditioned.b_context_evaluated_forms,reused.evaluated_forms)||!plus(conditioned.b_context_reused_classes,reused.classes_reused))return false;
          if(!charge(rebuilt.work,conditioned.b_preparation_work)||
             !plus(conditioned.b_preparation_seed_work,rebuilt.seed_verification.work)||
             !charge(prepared_selection.correspondence_work,conditioned.correspondence_work))return false;
          if(rebuilt.seed_verified)++conditioned.b_preparation_seed_verifications;
          searched=prepared_selection.search;report.cancelled=report.cancelled||selected_prefix.cancelled;
        }else{
          const auto before=report.work;
          const bool original_children=[&]() noexcept {
            if(!step())return false;
            const auto* anchor=active.carrier.node(active.cut);
            const auto* part=anchor&&anchor->partition_count==1?active.carrier.partition(anchor->partitions_begin):nullptr;
            if(!anchor||anchor->logical_leaf!=__UINT64_MAX__||!part||part->slot_count!=2)
              return fail(err,errc::invalid_graph,active.cut,"RS conditioned original A cut differs");
            for(unsigned side=0;side<2;++side){
              if(!step())return false;
              rs_part_option_view option{};if(!active.family.inspect_option(0,side,0,option,err))return false;
              const auto* slot=active.carrier.slot(part->slots_begin+side);
              if(!slot||slot->alternative_count!=1||!option.source||!option.source->shares_backing(active.carrier)||
                 option.node!=active.carrier.alternative(slot->alternatives_begin)||option.node>=active.cut)
                return fail(err,errc::invalid_graph,side,"RS conditioned original A child source differs");
            }
            return true;
          }();
          if(!plus(conditioned.a_work,report.work-before)||!original_children)return false;
          // Preparation's stored seed is only a consistency check. This query
          // independently scores the owned original before establishing its UB.
          rs_score_metrics verified{};
          const bool scored=active.carrier.score({kernel.work.max_work-report.work},verified,err,&query);
          pair.identity_verification=verified;pair.identity_work=verified.work;
          if(!charge(verified.work,conditioned.a_work)||!plus(conditioned.a_verification_work,verified.work)||!scored)return false;
          if(cancellation.stop_requested()){
            report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS conditioned identity cancelled before UB");
          }
          if(verified.score!=active.metrics.seed_score||verified.ua_score!=active.metrics.seed_ua_score)
            return fail(err,errc::invalid_graph,0,"RS conditioned original seed differs");
          pair.identity_verifications=1;pair.baseline_total=best=verified.score;best_ua=verified.ua_score;
          pair.selected_derivation=0;pair.prepared=true;
          uint64_t cut=__UINT64_MAX__;
          if(!select_part_anchor(active.carrier,selector.leaves,&selector.descendant,kernel,cut,report.work,
              conditioned.b_selector_work,report.cancelled,true,err))return false;
          if(cut!=report.second_cut)return fail(err,errc::invalid_graph,cut,"RS conditioned original B cut differs");
          const auto& selected_b=original_b;
          const auto& family=report.second_preparation;
          const auto correspondence_begin=report.work;
          const bool corresponds=[&]() noexcept {
            if(family.partition_count!=report.second_preparation.partition_count||family.derivations!=report.second_preparation.derivations)
              return fail(err,errc::invalid_graph,0,"RS conditioned B domain differs from original");
            for(uint64_t p=0;p<family.partition_count;++p){if(!step())return false;rs_part_partition_metrics original{},current{};
              if(!original_b.inspect_partition(p,original,err)||!selected_b.inspect_partition(p,current,err))return false;
              if(original.slot_leaves[0]!=current.slot_leaves[0]||original.slot_leaves[1]!=current.slot_leaves[1]||
                 original.slot_options[0]!=current.slot_options[0]||original.slot_options[1]!=current.slot_options[1]||
                 original.derivation_offset!=current.derivation_offset||original.derivations!=current.derivations)
                return fail(err,errc::invalid_graph,p,"RS conditioned B row differs from original");
              for(unsigned side=0;side<2;++side)for(uint64_t choice=0;choice<original.slot_options[side];++choice){if(!step())return false;
                rs_part_option_view left{},right{};if(!original_b.inspect_option(p,side,choice,left,err)||!selected_b.inspect_option(p,side,choice,right,err)||!same_shape(left,right))return false;}}
            return true;
          }();
          if(!plus(conditioned.correspondence_work,report.work-correspondence_begin)||!corresponds)return false;
          search.kernel=remaining();search.bnb=true;search.cache_right=limits.cache_right;search.bound_early_cut=limits.bound_early_cut;
          // Conditioned modes need only the verified numeric winner here.
          // The final owned display is spliced from the original two families.
          optimized=limits.cache_right?selected_b.select_with_left_cache(left_cache,selection,out,query,search,searched,err):
            selected_b.select(selection,out,query,search,searched,err);
        }
        if(!charge(searched.work,conditioned.b_search_work)||!plus(conditioned.b_search_identity_work,searched.identity_work)||
           !plus(conditioned.b_search_identity_verifications,searched.identity_verifications)||!plus(conditioned.b_incumbents_verified,searched.incumbents_verified)||
           !plus(pair.candidates_scored,searched.candidates_scored)||!plus(conditioned.covered_derivations,searched.covered_derivations)||
           !plus(conditioned.bounds,searched.bounds)||!plus(conditioned.pruned_prefixes,searched.pruned_prefixes)||
           !plus(conditioned.left_branches,searched.left_branches)||!plus(conditioned.right_branches,searched.right_branches)||
           !plus(pair.temporary_restorations,searched.temporary_restorations)||
           !account_emission(searched.incumbent_materialized_nodes,searched.incumbent_materialized_clade_members,searched.incumbent_topology_copy_bytes)||
           !account_emission(searched.final_display.materialized_nodes,searched.final_display.materialized_clade_members,searched.final_display.topology_copy_bytes))return false;
        if(limits.bound_early_cut){
          if(!plus(conditioned.bound_class_cells,searched.bound_class_cells)||!plus(conditioned.bound_tiles,searched.bound_tiles)||
             !plus(conditioned.bound_checks,searched.bound_checks)||!plus(conditioned.bound_early_cuts,searched.bound_early_cuts)||
             !plus(conditioned.bound_skipped_classes,searched.bound_skipped_classes)||!plus(conditioned.bound_skipped_tiles,searched.bound_skipped_tiles)||
             !plus(conditioned.bound_tail_lower_bound,searched.bound_tail_lower_bound))return false;
        }
        if(limits.cache_right){
          if(searched.right_cache_rows>conditioned.right_cache_rows)conditioned.right_cache_rows=searched.right_cache_rows;
          if(searched.right_cache_payload_bytes>conditioned.right_cache_payload_bytes)conditioned.right_cache_payload_bytes=searched.right_cache_payload_bytes;
          if(searched.right_cache_charge_bytes>conditioned.right_cache_charge_bytes)conditioned.right_cache_charge_bytes=searched.right_cache_charge_bytes;
          if(!plus(conditioned.right_cache_work,searched.right_cache_work)||
             !plus(conditioned.right_cache_tiles,searched.right_cache_tiles)||
             !plus(conditioned.right_cache_node_class_cells,searched.right_cache_node_class_cells)||
             !plus(conditioned.right_topologies_prepared,searched.right_topologies_prepared)||
             !plus(conditioned.right_cache_options_completed,searched.right_cache_options_completed)||
             !plus(conditioned.right_cache_response_updates,searched.right_cache_response_updates)||
             !plus(conditioned.right_cache_lookups,searched.right_cache_lookups)||
             !plus(conditioned.right_cache_partitions_prepared,searched.right_cache_partitions_prepared)||
             !plus(conditioned.right_cache_solvers_prepared,uint64_t(searched.cache_prepared)))return false;
        }
        report.cancelled=report.cancelled||searched.cancelled;if(!optimized)return false;
        if(!selection.completed||!selection.verified||searched.verified||searched.final_display.materialized||
           searched.final_display.verified||searched.final_display.verification.completed)
          return fail(err,errc::invalid_graph,ordinal,"RS conditioned numeric selection finish differs");
        if(!plus(conditioned.b_selections_completed,1)||!plus(conditioned.b_selections_verified,1))return false;
        if(searched.derivations!=pair.side_derivations[1])return fail(err,errc::invalid_graph,ordinal,"RS conditioned B search domain differs");
        const auto local_derivation=selection.derivation;
        const auto local_score=selection.score;
        const auto local_ua=selection.ua_score;
        uint64_t global{};if(!checked_mul(ordinal,pair.side_derivations[1],global)||!checked_add(global,local_derivation,global))
          return fail(err,errc::overflow,ordinal,"RS conditioned original tuple overflows");
        if(local_score<best){best=local_score;best_ua=local_ua;pair.selected_derivation=global;
          pair.selected[0]=a_choice;pair.selected[1]=
            rs_part_pair_choice{selection.partition,selection.choices[0],selection.choices[1],selection.derivation};++pair.incumbents_verified;}
        return !cancellation.stop_requested()||fail(err,errc::resource_limit,report.work,"RS conditioned pair cancelled after prefix");
      }();
      if(working.current()!=working_baseline||output->current()!=pair.output_baseline_bytes)
        return fail(err,errc::invalid_graph,ordinal,"RS conditioned prefix backing did not retire");
      if(prefix_output_attempted)++conditioned.working_restorations;
      if(!prefix_ok)return false;
      ++conditioned.prefixes_completed;
    }
    } // LEFT rows/pins retire before final original emission.
    uint64_t coverage{};if(!checked_add(pair.candidates_scored,conditioned.covered_derivations,coverage)||coverage!=pair.derivations)
      return fail(err,errc::invalid_graph,coverage,"RS conditioned pair did not cover its complete original domain");
    rs_part_pair_display_metrics final{};const bool emitted=active.family.materialize_disjoint_display(original_b,pair.selected,*value,out,query,remaining(),final,err);
    pair.verification=final.verification;report.cancelled=report.cancelled||final.cancelled;
    if(!charge(final.work,pair.final_work)||!account_emission(final.materialized_nodes,final.materialized_clade_members,final.topology_copy_bytes)||!emitted)return false;
    if(final.verification.score!=best||final.verification.ua_score!=best_ua)return fail(err,errc::invalid_graph,pair.selected_derivation,"RS conditioned final original TOTAL/UA differs");
    if(!active.family.inspect_partition(pair.selected[0].partition,pair.selected_row[0],err)||!original_b.inspect_partition(pair.selected[1].partition,pair.selected_row[1],err))return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS conditioned pair cancelled before publication");
    pair.score=best;pair.ua_score=best_ua;pair.selected_identity=!pair.selected_derivation;pair.improved=best<pair.baseline_total;return true;
  }();
  if(optimization_begin!=__UINT64_MAX__)pair.work=report.work-optimization_begin;
  else if(preparation_begin!=__UINT64_MAX__)report.preparation_work=report.work-preparation_begin;
  pair.candidate_work=conditioned.b_search_work;report.working=budget_metrics(working);report.query=budget_metrics(query);report.controller=budget_metrics(owner.controller);
  if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested();
  pair.status=prepared?rs_status::complete:err.code==errc::resource_limit?rs_status::incomplete:err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
  pair.completed=pair.optimal=pair.verified=prepared;pair.cancelled=report.cancelled;
  if(!prepared){if(value){value->~rs_fold();memory_->deallocate(value);}reclaim_rs_budgets();report.output.current_bytes=0;
    pair.baseline_total=pair.score=pair.ua_score=0;pair.selected_derivation=__UINT64_MAX__;pair.selected[0]={};pair.selected[1]={};pair.selected_row[0]={};pair.selected_row[1]={};
    pair.selected_identity=pair.improved=false;pair.identity_verification.completed=pair.verification.completed=false;
    pair.identity_verification.score=pair.identity_verification.ua_score=pair.verification.score=pair.verification.ua_score=0;
    if(pair.identity_verification.prepared)pair.identity_verification.status=pair.status;
    if(pair.verification.prepared)pair.verification.status=pair.status;
    return false;}
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

namespace {
// This is a local bank codec, not a native graph schema. Fixed-width little
// endian fields make every length/count checked before it becomes a subview.
constexpr uint8_t bank_magic[8]{'L','3','P','B','A','N','K',0};
constexpr uint8_t bank_end[8]{'L','3','P','B','E','N','D',0};
constexpr uint64_t bank_policy=1; // Fixed binary objective, one reference UA.
constexpr uint64_t bank_partitioned_topology=1; // Separate from the objective.
constexpr uint64_t bank_accumulation_policy=2; // Distinct from PRIMARY policy1.
struct bank_meter {
  rs_checkpoint_limits limits;uint64_t& work;bool& cancelled;error& err;
  bool take(uint64_t count=1) noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,"RS part bank persistence cancelled");
    }
    if(work>limits.work.max_work||count>limits.work.max_work-work)
      return fail(err,errc::resource_limit,work,"RS part bank persistence work limit reached");
    work+=count;return true;
  }
};
struct bank_reader {
  byte_view input;size_t at{};bank_meter& meter;
  bool raw(uint64_t size,byte_view& out,bool charge=true) noexcept {
    if(size>input.size-at)return fail(meter.err,errc::malformed,at,"truncated RS part bank record");
    if(charge&&!meter.take(size))return false;
    out={input.data+at,size_t(size),input.offset+at};at+=size_t(size);return true;
  }
  bool integer(uint64_t& value) noexcept {
    byte_view bytes{};if(!meter.take()||!raw(8,bytes,false))return false;
    value=ogi::load_le_u64(bytes.data);return true;
  }
  bool literal(const uint8_t (&expected)[8]) noexcept {
    byte_view actual{};if(!raw(8,actual))return false;
    return !memcmp(actual.data,expected,8)||fail(meter.err,errc::malformed,at-8,"invalid RS part bank marker");
  }
};
struct bank_metadata {
  uint64_t value[17]{};byte_view members[3]{};uint64_t counts[3]{};
  byte_view payloads[65]{};rs_normalization normalization[65]{};
  // Version1 has no extension. Version2 appends topology/count/total and
  // six words per authoritative row before the unchanged member/source body.
  // Opt-in version3 prefixes that extension with cursor policy/state/lineage
  // and includes one checked row for strict mode as well as partitioned rows.
  // This subview lives only during the synchronous mapped-input validation.
  rs_part_bank_mode mode{rs_part_bank_mode::strict};
  uint64_t partition_count{},derivations{},anchor_leaves{};byte_view partition_rows{};
  uint64_t next_rng_state{},lineage_rounds{};
  bool cursor_available{};
  // Format4 carries scheduling metadata, never a score/index/cache packet.
  rs_part_bank_accumulation_stream accumulation_stream{};
  bool accumulation_decoded{};
};
bool equal_bank_accumulation(const rs_part_bank_accumulation_stream& left,
    const rs_part_bank_accumulation_stream& right) noexcept {
  return left.configured==right.configured&&left.next_rng_state==right.next_rng_state&&
    left.draws==right.draws&&left.min_leaves==right.min_leaves&&
    left.max_leaves==right.max_leaves&&left.basis_version==right.basis_version;
}
bool read_bank_partition(bank_reader& reader,rs_part_partition_metrics& row) noexcept {
  return reader.integer(row.slot_leaves[0])&&reader.integer(row.slot_leaves[1])&&
    reader.integer(row.slot_options[0])&&reader.integer(row.slot_options[1])&&
    reader.integer(row.derivation_offset)&&reader.integer(row.derivations);
}
bool equal_bank_partition(const rs_part_partition_metrics& left,const rs_part_partition_metrics& right) noexcept {
  return left.slot_leaves[0]==right.slot_leaves[0]&&left.slot_leaves[1]==right.slot_leaves[1]&&
    left.slot_options[0]==right.slot_options[0]&&left.slot_options[1]==right.slot_options[1]&&
    left.derivation_offset==right.derivation_offset&&left.derivations==right.derivations;
}
bool equal_bank_partitions(const rs_part_family& family,const rs_part_family_metrics& metrics,
    const bank_metadata& encoded,bank_meter& meter) noexcept {
  if(encoded.value[0]==1)return true;
  if(metrics.partition_count!=encoded.partition_count||metrics.derivations!=encoded.derivations)
    return fail(meter.err,errc::malformed,0,"RS part bank reconstructed partition domain differs");
  bank_reader reader{encoded.partition_rows,0,meter};
  for(uint64_t partition=0;partition<encoded.partition_count;++partition){
    rs_part_partition_metrics saved{},current{};
    if(!read_bank_partition(reader,saved)||!family.inspect_partition(partition,current,meter.err))return false;
    if(!equal_bank_partition(saved,current))
      return fail(meter.err,errc::malformed,partition,"RS part bank reconstructed partition row differs");
  }
  return reader.at==reader.input.size||fail(meter.err,errc::malformed,reader.at,"RS part bank partition framing differs");
}
bool read_bank(byte_view input,rs_checkpoint_limits limits,bank_metadata& out,bank_meter& meter,bool restore=false) noexcept {
  bank_reader reader{input,0,meter};
  if(!reader.literal(bank_magic))return false;
  for(unsigned i=0;i<17;++i){
    if(!reader.integer(out.value[i]))return false;
    if(restore&&i==7&&out.value[i]){
      // The16 metered prefix units needed to learn this cap remain visible
      // even when a malformed/tiny saved cap censors immediately. Never read
      // any member body after learning that the effective cap is exhausted.
      if(meter.limits.work.max_work>out.value[i])meter.limits.work.max_work=out.value[i];
      if(!meter.take(0))return false;
    }
  }
  const auto* v=out.value;const rs_part_family_limits ceilings{};
  if(v[0]!=1&&v[0]!=2&&v[0]!=3&&v[0]!=4)return fail(meter.err,errc::unsupported,v[0],"unsupported RS part bank format version");
  if(v[1]!=bank_policy)return fail(meter.err,errc::unsupported,v[1],"unsupported RS part bank policy");
  if(v[3]>ceilings.max_sources||v[4]>ceilings.max_sources||v[3]>v[4]||!v[5]||v[5]>ceilings.max_options||
     !v[6]||v[6]>ceilings.max_derivations||!v[7]||!v[8]||!v[9]||!v[10]||!v[11]||!v[12]||
     !v[13]||!v[14]||v[13]>v[5]||v[14]>v[5])
    return fail(meter.err,errc::resource_limit,0,"RS part bank saved ceilings or counts are unsupported");
  uint64_t product{};
  if(v[2]!=v[3]+1||!checked_mul(v[13],v[14],product)||product>v[6])
    return fail(meter.err,errc::malformed,0,"RS part bank version or product is inconsistent");
  if(v[0]>=2){
    uint64_t topology{};
    if(v[0]==4){
      uint64_t policy{},primary{};
      if(!reader.integer(policy))return false;
      // A version-mutated format3 begins with PRIMARY policy1. Reject that
      // discriminator before interpreting its old body as accumulation data.
      if(policy!=bank_accumulation_policy)
        return fail(meter.err,errc::unsupported,policy,"unsupported RS bank accumulation policy");
      auto& stream=out.accumulation_stream;
      if(!reader.integer(stream.next_rng_state)||!reader.integer(stream.draws)||
         !reader.integer(stream.min_leaves)||!reader.integer(stream.max_leaves)||
         !reader.integer(stream.basis_version)||!reader.integer(primary)||
         !reader.integer(out.next_rng_state)||!reader.integer(out.lineage_rounds))return false;
      if(!stream.draws||stream.draws>64||!stream.min_leaves||stream.min_leaves>stream.max_leaves)
        return fail(meter.err,errc::malformed,0,"RS bank accumulation policy parameters are invalid");
      if(stream.basis_version!=v[2])
        return fail(meter.err,errc::malformed,stream.basis_version,"RS bank accumulation basis version differs");
      if(primary>1)return fail(meter.err,errc::malformed,primary,"RS bank PRIMARY cursor flag is invalid");
      if((!primary&&(out.next_rng_state||out.lineage_rounds))||(primary&&!out.lineage_rounds))
        return fail(meter.err,errc::malformed,0,"RS bank PRIMARY cursor state is inconsistent");
      out.cursor_available=primary!=0;stream.configured=true;out.accumulation_decoded=true;
    }
    if(v[0]==3){
      uint64_t policy{};
      if(!reader.integer(policy)||!reader.integer(out.next_rng_state)||!reader.integer(out.lineage_rounds))return false;
      if(policy!=1)return fail(meter.err,errc::unsupported,policy,"unsupported RS bank continuation policy");
      if(!out.lineage_rounds)return fail(meter.err,errc::malformed,0,"RS bank continuation lineage is zero");
      out.cursor_available=true;
    }
    if(!reader.integer(topology)||!reader.integer(out.partition_count)||!reader.integer(out.derivations))return false;
    if(topology!=bank_partitioned_topology&&((v[0]!=3&&v[0]!=4)||topology!=0))
      return fail(meter.err,errc::unsupported,topology,"unsupported RS part bank topology mode");
    out.mode=topology==bank_partitioned_topology?rs_part_bank_mode::partitioned:rs_part_bank_mode::strict;
    if(!out.partition_count||out.partition_count>v[3]+1||!out.derivations||out.derivations>v[6])
      return fail(meter.err,errc::resource_limit,0,"RS part bank partition domain exceeds saved ceilings");
    if(out.mode==rs_part_bank_mode::strict&&(out.partition_count!=1||out.derivations!=product))
      return fail(meter.err,errc::malformed,0,"RS strict bank continuation partition domain differs");
    const auto begin=reader.at;uint64_t offset{};
    for(uint64_t partition=0;partition<out.partition_count;++partition){
      rs_part_partition_metrics row{};uint64_t leaves{},row_product{};
      if(!read_bank_partition(reader,row))return false;
      if(!row.slot_leaves[0]||!row.slot_leaves[1]||!checked_add(row.slot_leaves[0],row.slot_leaves[1],leaves)||leaves>=v[10]||
         !row.slot_options[0]||!row.slot_options[1]||row.slot_options[0]>v[5]||row.slot_options[1]>v[5]||
         !checked_mul(row.slot_options[0],row.slot_options[1],row_product)||row_product!=row.derivations||
         row.derivation_offset!=offset||!checked_add(offset,row_product,offset)||offset>v[6])
        return fail(meter.err,errc::malformed,partition,"RS part bank partition row is inconsistent");
      if(!partition){
        out.anchor_leaves=leaves;
        if(row.slot_options[0]!=v[13]||row.slot_options[1]!=v[14])
          return fail(meter.err,errc::malformed,0,"RS part bank identity partition options differ");
      }else if(leaves!=out.anchor_leaves)
        return fail(meter.err,errc::malformed,partition,"RS part bank partition leaf domain differs");
    }
    if(offset!=out.derivations)return fail(meter.err,errc::malformed,offset,"RS part bank partition products differ");
    out.partition_rows={input.data+begin,reader.at-begin,input.offset+begin};
  }
  for(unsigned group=0;group<3;++group){
    if(!reader.integer(out.counts[group]))return false;
    if(!out.counts[group]||out.counts[group]>v[10])
      return fail(meter.err,errc::malformed,reader.at,"RS part bank member count is invalid");
    const auto begin=reader.at;
    for(uint64_t i=0;i<out.counts[group];++i){uint64_t size{};byte_view name{};
      if(!reader.integer(size))return false;
      if(!size||size>limits.max_record_bytes)return fail(meter.err,errc::resource_limit,reader.at,"RS part bank name limit reached");
      if(!reader.raw(size,name))return false;
    }
    out.members[group]={input.data+begin,reader.at-begin,input.offset+begin};
  }
  uint64_t child_total{};
  if(!checked_add(out.counts[1],out.counts[2],child_total)||child_total!=out.counts[0]||out.counts[0]>=v[10])
    return fail(meter.err,errc::malformed,0,"RS part bank proper anchor members are inconsistent");
  if(v[0]>=2&&out.anchor_leaves!=out.counts[0])
    return fail(meter.err,errc::malformed,0,"RS part bank partition and anchor members differ");
  for(uint64_t i=0;i<=v[3];++i){uint64_t ordinal{},normalization{},policy{},size{};
    if(!reader.integer(ordinal)||!reader.integer(normalization)||!reader.integer(policy)||!reader.integer(size))return false;
    if(ordinal!=i)return fail(meter.err,errc::malformed,ordinal,"RS part bank source order is invalid");
    if(normalization>uint64_t(rs_normalization::explicit_binary)||policy!=bank_policy)
      return fail(meter.err,errc::unsupported,normalization,"RS part bank source provenance or policy is unsupported");
    if(!size||size>limits.max_output_bytes)return fail(meter.err,errc::resource_limit,size,"RS part bank source byte limit reached");
    out.normalization[i]=rs_normalization(normalization);
    // The existing native loader owns its byte/record pass. Observe stop at
    // its synchronous boundaries; do not claim that pass as RS kernel work.
    if(!meter.take()||!reader.raw(size,out.payloads[i],false))return false;
  }
  if(!reader.literal(bank_end))return false;
  return reader.at==input.size||fail(meter.err,errc::malformed,reader.at,"trailing RS part bank bytes");
}
bool fixed_children(const rs_fold& source,uint64_t cut,uint64_t (&children)[2],error& err) noexcept {
  const auto* node=source.node(cut);
  if(!node||node->logical_leaf!=__UINT64_MAX__||node->partition_count!=1)
    return fail(err,errc::malformed,cut,"RS part bank anchor is not fixed internal binary");
  const auto* part=source.partition(node->partitions_begin);
  if(!part||part->slot_count!=2)return fail(err,errc::malformed,cut,"RS part bank anchor child order is invalid");
  for(unsigned s=0;s<2;++s){const auto* slot=source.slot(part->slots_begin+s);
    if(!slot||slot->alternative_count!=1)return fail(err,errc::malformed,cut,"RS part bank anchor child is not fixed");
    children[s]=source.alternative(slot->alternatives_begin);
    if(children[s]>=cut)return fail(err,errc::malformed,cut,"RS part bank anchor child index is invalid");
  }
  return true;
}
bool equal_members(const rs_fold& carrier,uint64_t cut,byte_view saved,uint64_t count,bank_meter& meter,bool& equal) noexcept {
  equal=false;if(!meter.take())return false;
  const auto* node=carrier.node(cut);if(!node||node->clade.count!=count)return true;
  bank_reader reader{saved,0,meter};auto members=carrier.begin_clade(cut);uint64_t rank{};
  for(uint64_t i=0;i<count;++i){uint64_t length{};byte_view name{};
    if(!reader.integer(length)||!reader.raw(length,name))return false;
    if(!carrier.next_clade(members,rank))return fail(meter.err,errc::invalid_graph,cut,"RS part bank carrier member count changed");
    const auto actual=carrier.name(rank);
    if(actual.size!=name.size)return true;
    for(size_t n=0;n<name.size;++n){if(!meter.take())return false;if(name.data[n]!=actual.data[n])return true;}
  }
  if(carrier.next_clade(members,rank))return fail(meter.err,errc::invalid_graph,cut,"RS part bank carrier has extra members");
  equal=reader.at==saved.size;return true;
}
bool bank_output_integer(native_detail::writer& writer,uint64_t value,bank_meter& meter) noexcept {
  if(!meter.take())return false;
  for(unsigned i=0;i<8;++i)if(!writer.byte(uint8_t(value>>(8*i))))return false;
  return true;
}
bool bank_output_raw(native_detail::writer& writer,byte_view bytes,bank_meter& meter) noexcept {
  for(size_t at=0;at<bytes.size;){const auto left=bytes.size-at;const auto count=left<65536?left:size_t{65536};
    if(!meter.take(count)||!writer.raw({bytes.data+at,count,bytes.offset+at}))return false;
    at+=count;}
  return true;
}
// A private0700 directory contains one known verified PB at a time. Cleanup
// checks identities and never scans/removes unknown directory entries.
class bank_scratch {
  memory_budget& memory_;buffer<char> directory_,path_;uint64_t file_device_{},file_inode_{};
  bool file_owned_{};
  ogi::io::owned_temporary_directory directory_owner_;
 public:
  explicit bank_scratch(memory_budget& memory) noexcept:memory_{memory},directory_{memory,true},path_{memory,true}{}
  ~bank_scratch(){
    error ignored{};(void)clear_file(ignored);
    if(file_owned_)directory_owner_.retain();
    else (void)finish(ignored);
  }
  const char* path() const noexcept{return path_.data();}
  bool create(const char* destination,error& err) noexcept {
    size_t size{};while(size<4096&&destination[size])++size;
    if(size==4096)return fail(err,errc::resource_limit,0,"RS part bank path exceeds4095 bytes");
    constexpr char suffix[]=".bank.XXXXXX";constexpr char child[]="/source.pb";
    if(!directory_.resize(size+sizeof suffix,err)||!path_.resize(size+sizeof suffix+sizeof child,err))return false;
    memcpy(directory_.data(),destination,size);memcpy(directory_.data()+size,suffix,sizeof suffix);
    memory_.note_copy(size+sizeof suffix);
    if(directory_owner_.create(directory_.data())){
      using operation=ogi::io::owned_temporary_directory_operation;
      const auto stage=directory_owner_.error_operation();
      return fail(err,errc::io,0,stage==operation::open?"cannot open private RS part bank scratch directory":
        stage==operation::inspect?"cannot inspect RS part bank scratch directory":
        "cannot create private RS part bank scratch directory");
    }
    const auto length=strlen(directory_.data());memcpy(path_.data(),directory_.data(),length);memcpy(path_.data()+length,child,sizeof child);
    memory_.note_copy(length+sizeof child);return true;
  }
  bool remember_file(error& err) noexcept {
    struct stat status{};if(fstatat(directory_owner_.descriptor(),"source.pb",&status,AT_SYMLINK_NOFOLLOW)<0||!S_ISREG(status.st_mode))
      return fail(err,errc::io,0,"cannot inspect owned RS part bank payload");
    file_device_=uint64_t(status.st_dev);file_inode_=uint64_t(status.st_ino);file_owned_=true;return true;
  }
  bool clear_file(error& err) noexcept {
    if(!file_owned_)return true;
    struct stat status{};
    if(fstatat(directory_owner_.descriptor(),"source.pb",&status,AT_SYMLINK_NOFOLLOW)<0||
       uint64_t(status.st_dev)!=file_device_||uint64_t(status.st_ino)!=file_inode_)
      return fail(err,errc::io,0,"RS part bank payload ownership changed");
    if(unlinkat(directory_owner_.descriptor(),"source.pb",0)<0)return fail(err,errc::io,0,"cannot remove owned RS part bank payload");
    file_owned_=false;return true;
  }
  bool finish(error& err) noexcept {
    if(file_owned_)return false;
    if(!directory_owner_.finish())return true;
    using operation=ogi::io::owned_temporary_directory_operation;
    const auto stage=directory_owner_.error_operation();
    return fail(err,errc::io,0,stage==operation::close?"cannot close RS part bank scratch directory":
      stage==operation::remove?"cannot remove owned RS part bank scratch directory":
      "RS part bank scratch directory ownership changed");
  }
};
void clamp_bank_checkpoint(rs_checkpoint_limits& limits,const workspace_options& options) noexcept {
  if(limits.work.max_work>options.max_node_site_work)limits.work.max_work=options.max_node_site_work;
  if(limits.max_output_bytes>options.input.max_input_bytes)limits.max_output_bytes=options.input.max_input_bytes;
  if(limits.max_nodes>options.max_nodes)limits.max_nodes=options.max_nodes;
  if(limits.max_edges>options.max_edges)limits.max_edges=options.max_edges;
  limits.storage=options.storage;
}
}

bool workspace::checkpoint_rs_part_bank(rs_part_bank_handle handle,const char* path,rs_checkpoint_limits limits,
    resident_rs_part_bank_checkpoint_report& report,error& err) noexcept {
  return checkpoint_rs_part_bank(handle,path,rs_part_bank_checkpoint_policy::family,limits,report,err);
}
bool workspace::checkpoint_rs_part_bank(rs_part_bank_handle handle,const char* path,rs_part_bank_checkpoint_policy policy,
    rs_checkpoint_limits limits,resident_rs_part_bank_checkpoint_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!inspect_rs_part_bank(handle,report.before,err))return false;
  report.after=report.before;
  if(policy!=rs_part_bank_checkpoint_policy::family&&policy!=rs_part_bank_checkpoint_policy::continuation&&
      policy!=rs_part_bank_checkpoint_policy::accumulation)
    return fail(err,errc::malformed,0,"invalid RS bank checkpoint policy");
  const bool continuation=policy==rs_part_bank_checkpoint_policy::continuation;
  const bool accumulation=policy==rs_part_bank_checkpoint_policy::accumulation;
  if(accumulation){
    report.accumulation_stream=part_bank_->accumulation_stream;
    report.accumulation_copy_bytes=sizeof(report.accumulation_stream);memory_->note_copy(report.accumulation_copy_bytes);
    report.accumulation_current=part_bank_->accumulation_current();
    const auto& stream=report.accumulation_stream;
    if(!stream.configured)return fail(err,errc::unsupported,0,"RS bank has no accumulation stream to save");
    if(!report.accumulation_current)
      return fail(err,errc::invalid_graph,stream.basis_version,"RS bank accumulation basis changed; begin again");
    if(!stream.draws||stream.draws>64||!stream.min_leaves||stream.min_leaves>stream.max_leaves)
      return fail(err,errc::malformed,0,"RS bank accumulation policy parameters are invalid");
    if(part_bank_->cursor_available&&!part_bank_->lineage_rounds)
      return fail(err,errc::malformed,0,"RS bank PRIMARY cursor lineage is zero");
  }
  if(continuation&&(!part_bank_->cursor_available||!part_bank_->lineage_rounds))
    return fail(err,errc::unsupported,0,"RS bank has no continuation cursor to save");
  const bool primary=continuation||(accumulation&&part_bank_->cursor_available);
  report.wire_version=accumulation?4:continuation?3:part_bank_->mode==rs_part_bank_mode::partitioned?2:1;
  clamp_bank_checkpoint(limits,options_);report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS part bank checkpoint needs a file path");
  if(!options_.working_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS part bank checkpoint needs reload/query budgets");
  // The outer stream and the nested verified native writer coexist. Each
  // keeps the unchanged native64KiB buffer; this is their actual sum.
  constexpr uint64_t writer_bytes=2*native_detail::writer_budget_bytes;
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(extra,writer_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank checkpoint reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget writer_memory{writer_bytes},reload_graph{options_.working_bytes},reload_fold{options_.working_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();bank_meter meter{limits,report.work,report.cancelled,err};report.attempted=true;
  const auto& owner=*part_bank_;const auto& active=*owner.active;
  const uint64_t format=report.wire_version;
  const uint64_t values[]{format,bank_policy,active.number,uint64_t(active.donors.size()),owner.limits.max_sources,
    owner.limits.max_options,owner.limits.max_derivations,owner.limits.kernel.work.max_work,
    owner.limits.kernel.max_classes,owner.limits.kernel.tile_classes,active.metrics.logical_leaves,
    active.metrics.sites,active.metrics.classes,active.metrics.slot_options[0],active.metrics.slot_options[1],
    active.metrics.seed_score,active.metrics.seed_ua_score};
  buffer<char> temporary_path{query,true};
  bool completed=[&]() noexcept {
    if(!meter.take(0))return false;
    size_t path_size{};while(path_size<4096&&path[path_size])++path_size;
    if(path_size==4096)return fail(err,errc::resource_limit,0,"RS part bank path exceeds4095 bytes");
    if(!temporary_path.resize(path_size+sizeof ".tmp.XXXXXX",err))return false;
    bank_scratch scratch{query};native_detail::owned_native_file file{query};native_save_metrics wire{};
    const bool written=[&]() noexcept {
      native_detail::writer writer{writer_memory,err,wire,file.output()};
      if(!writer.prepare()||!scratch.create(path,err)||!file.create(path,err))return false;
      report.temp_created=true;const auto temporary=file.path();const auto length=strlen(temporary);
      memcpy(temporary_path.data(),temporary,length+1);query.note_copy(length+1);
      if(!writer.attach())return false;
      const auto room=[&](uint64_t bytes) noexcept {
        if(bytes>limits.max_output_bytes-report.wire_bytes)return fail(err,errc::resource_limit,report.wire_bytes,"RS part bank output byte limit reached");
        report.wire_bytes+=bytes;return true;
      };
      const auto integer=[&](uint64_t value) noexcept {return room(8)&&bank_output_integer(writer,value,meter);};
      const auto raw=[&](byte_view bytes) noexcept {return room(bytes.size)&&bank_output_raw(writer,bytes,meter);};
      if(!raw({bank_magic,8,0}))return false;
      for(const auto value:values)if(!integer(value))return false;
      if(accumulation){
        const auto& stream=report.accumulation_stream;
        if(!integer(bank_accumulation_policy)||!integer(stream.next_rng_state)||!integer(stream.draws)||
           !integer(stream.min_leaves)||!integer(stream.max_leaves)||!integer(stream.basis_version)||
           !integer(primary)||!integer(primary?owner.next_rng_state:0)||!integer(primary?owner.lineage_rounds:0))return false;
      }
      if(continuation){
        if(!integer(1)||!integer(owner.next_rng_state)||!integer(owner.lineage_rounds))return false;
      }
      if(accumulation||continuation||owner.mode==rs_part_bank_mode::partitioned){
        if(!integer(owner.mode==rs_part_bank_mode::partitioned?bank_partitioned_topology:0)||
            !integer(active.metrics.partition_count)||!integer(active.metrics.derivations))return false;
        for(uint64_t partition=0;partition<active.metrics.partition_count;++partition){
          rs_part_partition_metrics row{};if(!active.family.inspect_partition(partition,row,err))return false;
          if(!integer(row.slot_leaves[0])||!integer(row.slot_leaves[1])||!integer(row.slot_options[0])||
             !integer(row.slot_options[1])||!integer(row.derivation_offset)||!integer(row.derivations))return false;
        }
      }
      uint64_t children[2]{};if(!fixed_children(active.carrier,active.cut,children,err))return false;
      const uint64_t cuts[]{active.cut,children[0],children[1]};
      for(const auto cut:cuts){
        if(!integer(active.carrier.node(cut)->clade.count))return false;
        auto members=active.carrier.begin_clade(cut);uint64_t rank{},count{};
        while(active.carrier.next_clade(members,rank)){
          const auto name=active.carrier.name(rank);++count;
          if(!integer(name.size)||!raw(name))return false;
        }
        if(count!=active.carrier.node(cut)->clade.count)return fail(err,errc::invalid_graph,cut,"RS part bank member traversal is incomplete");
      }
      uint64_t total_nodes{},total_edges{};
      for(size_t i=0;i<=active.donors.size();++i){
        if(!meter.take(0))return false;
        const auto& source=i?*active.donors[i-1]:active.carrier;
        // Reserve the frame and end marker BEFORE the nested writer creates
        // any payload; the total file limit covers every contributing source.
        if(report.wire_bytes>limits.max_output_bytes||limits.max_output_bytes-report.wire_bytes<=40)
          return fail(err,errc::resource_limit,report.wire_bytes,"RS part bank payload byte limit reached");
        auto native_limits=limits;native_limits.work.max_work-=report.work;
        native_limits.max_output_bytes=limits.max_output_bytes-report.wire_bytes-40;
        native_limits.max_nodes-=total_nodes;native_limits.max_edges-=total_edges;
        rs_checkpoint_metrics native{};
        rs_checkpoint_detail::source_objective objective{};
        if(i){
          const auto& known=active.donor_objectives[i-1];
          if(known.valid)objective={&source,known.total,known.ua,true};
        }else{
          const auto& known=active.metrics.seed_verification;const auto& observed=source.observations();
          const auto expected=source.metrics().normalization==rs_normalization::lexical_left_comb?
            rs_resolution::canonical_left_comb:rs_resolution::fixed_binary;
          if(active.metrics.seed_verified&&known.completed&&known.status==rs_status::complete&&known.resolution==expected&&
             known.nodes==source.node_count()&&known.edges==source.alternative_count()&&
             known.logical_leaves==observed.leaf_count()&&known.sites==observed.site_count()&&
             known.classes==observed.class_count()&&known.score==active.metrics.seed_score&&known.ua_score==active.metrics.seed_ua_score)
            objective={&source,known.score,known.ua_score,true};
        }
        const bool saved=rs_checkpoint_detail::access::checkpoint_native(source,scratch.path(),
          {&writer_memory,&reload_graph,&reload_fold,&query},native_limits,native,err,
          objective.whole_verified?&objective:nullptr);
        if(!checked_add(report.work,native.work,report.work))return fail(err,errc::overflow,0,"RS part bank checkpoint work overflows");
        report.cancelled=report.cancelled||native.cancelled;
        if(!saved||!scratch.remember_file(err)||!meter.take(0))return false;
        if(!checked_add(report.source_scores_reused,uint64_t(native.source_score_reused),report.source_scores_reused)||
           !checked_add(report.source_scores_fresh,uint64_t(native.source_score.completed),report.source_scores_fresh)||
           !checked_add(report.reload_scores_fresh,uint64_t(native.reload_score.completed),report.reload_scores_fresh)||
           !checked_add(report.source_receipt_work,native.source_receipt_work,report.source_receipt_work))
          return fail(err,errc::overflow,0,"RS bank checkpoint verification counters overflow");
        if(!checked_add(total_nodes,native.nodes,total_nodes)||!checked_add(total_edges,native.edges,total_edges)||
           total_nodes>limits.max_nodes||total_edges>limits.max_edges)
          return fail(err,errc::resource_limit,0,"RS part bank aggregate topology limit reached");
        if(!checked_add(report.mapped_bytes,native.mapped_bytes,report.mapped_bytes))return fail(err,errc::overflow,0,"RS part bank mapping sum overflows");
        {
          input_source input{};const input_limits bounds{.max_input_bytes=native_limits.max_output_bytes,.max_spool_bytes=native_limits.max_output_bytes};
          if(!input.open(scratch.path(),bounds,query,err))return false;
          if(!checked_add(report.mapped_bytes,input.metrics().mapped_bytes,report.mapped_bytes))return fail(err,errc::overflow,0,"RS part bank mapping sum overflows");
          if(!integer(i)||!integer(uint64_t(source.metrics().normalization))||!integer(bank_policy)||!integer(input.view().size)||!raw(input.view()))return false;
        }
        if(!scratch.clear_file(err))return false;
      }
      return raw({bank_end,8,0})&&writer.finish();
    }();
    if(!written||!meter.take(0))return false;
    if(wire.encoded_bytes!=report.wire_bytes||wire.bytes_written!=report.wire_bytes)
      return fail(err,errc::invalid_graph,report.wire_bytes,"RS part bank byte plan disagrees with writer");
    // Re-open the complete outer file before publication. Native PB sections
    // have already passed their source/observation/topology/full-score checks.
    {
      input_source input{};const input_limits bounds{.max_input_bytes=limits.max_output_bytes,.max_spool_bytes=limits.max_output_bytes};
      if(!input.open(file.path(),bounds,query,err))return false;
      if(!checked_add(report.mapped_bytes,input.metrics().mapped_bytes,report.mapped_bytes))return fail(err,errc::overflow,0,"RS part bank mapping sum overflows");
      bank_metadata encoded{};if(!read_bank(input.view(),limits,encoded,meter))return false;
      if(memcmp(encoded.value,values,sizeof values))return fail(err,errc::invalid_graph,0,"RS part bank metadata changed during encoding");
      if(encoded.mode!=owner.mode)return fail(err,errc::invalid_graph,0,"RS part bank topology mode changed during encoding");
      if(encoded.cursor_available!=primary||(primary&&
          (encoded.next_rng_state!=owner.next_rng_state||encoded.lineage_rounds!=owner.lineage_rounds)))
        return fail(err,errc::invalid_graph,0,"RS bank continuation metadata changed during encoding");
      if(accumulation&&(!encoded.accumulation_decoded||!owner.accumulation_current()||
          !equal_bank_accumulation(encoded.accumulation_stream,report.accumulation_stream)||
          !equal_bank_accumulation(encoded.accumulation_stream,owner.accumulation_stream)))
        return fail(err,errc::invalid_graph,0,"RS bank accumulation metadata changed during encoding");
      if(!equal_bank_partitions(active.family,active.metrics,encoded,meter))return false;
      uint64_t children[2]{};if(!fixed_children(active.carrier,active.cut,children,err))return false;
      const uint64_t cuts[]{active.cut,children[0],children[1]};
      for(unsigned group=0;group<3;++group){bool equal{};
        if(!equal_members(active.carrier,cuts[group],encoded.members[group],encoded.counts[group],meter,equal))return false;
        if(!equal)return fail(err,errc::invalid_graph,group,"RS part bank encoded member identity changed");
      }
    }
    if(!scratch.finish(err)||!meter.take(0)||!file.publish_no_replace(err))return false;
    report.published=true;report.continuation_saved=primary;report.accumulation_saved=accumulation;return true;
  }();
  // file's destructor has now retired its call-owned temporary. A replaced
  // unrelated pathname is never removed and is reported conservatively.
  struct stat remaining{};report.temp_cleaned=!report.temp_created||
    (temporary_path.size()&&lstat(temporary_path.data(),&remaining)<0&&errno==ENOENT);
  temporary_path=buffer<char>{query,true};
  report.writer=budget_metrics(writer_memory);report.reload_graph=budget_metrics(reload_graph);
  report.reload_fold=budget_metrics(reload_fold);report.query=budget_metrics(query);
  report.completed=completed;return completed;
}

bool workspace::restore_rs_part_bank(const char* name,const char* path,rs_checkpoint_limits limits,
    rs_part_bank_handle& result,resident_rs_part_bank_restore_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS part bank name");
  if(native_chart_name_is(name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a native chart session");
  if(part_bank_)return fail(err,errc::invalid_graph,0,"one RS part bank is already present; retire it first");
  if(part_bank_generation_==__UINT64_MAX__)return fail(err,errc::overflow,0,"RS part bank generation exhausted");
  for(const auto& object:objects_)if(object.occupied()&&!strcmp(object.name,name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an object");
  run_handle run{};error ignored{};
  if(lookup_run(name,run,ignored))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained search");
  if(merger_name()&&!strcmp(merger_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a retained merger");
  if(rs_chart_session_name()&&!strcmp(rs_chart_session_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS chart session");
  if(rs_chart_builder_name()&&!strcmp(rs_chart_builder_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by an RS chart builder");
  if(rs_local_domain_name()&&!strcmp(rs_local_domain_name(),name))return fail(err,errc::invalid_graph,0,"RS part bank name is occupied by a local RS domain");
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS part bank restore needs a file path");
  clamp_bank_checkpoint(limits,options_);report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  if(!options_.working_bytes||!options_.score_bytes||!options_.controller_bytes)
    return fail(err,errc::resource_limit,0,"RS part bank restore needs positive backing/controller/query budgets");
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.controller_bytes,extra)||
     !checked_add(extra,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS part bank restore reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget reload_graph{options_.working_bytes},query{options_.score_bytes};
  rs_part_bank_owner* owner{};rs_part_bank_owner::version* staged{};rs_budget_holder* backing{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();bank_meter meter{limits,report.work,report.cancelled,err};report.attempted=true;
  const bool completed=[&]() noexcept {
    if(!meter.take(0))return false;
    input_source input{};const input_limits bounds{.max_input_bytes=limits.max_output_bytes,.max_spool_bytes=limits.max_output_bytes};
    if(!input.open(path,bounds,query,err))return false;
    report.mapped_bytes=input.metrics().mapped_bytes;report.wire_bytes=input.view().size;
    bank_metadata encoded{};const bool decoded=read_bank(input.view(),limits,encoded,meter,true);
    limits.work=meter.limits.work;report.max_work=limits.work.max_work;
    if(encoded.accumulation_decoded){
      // The prefix is declared metadata even if a later body/source check
      // fails. It cannot make an owner/current stream visible on its own.
      report.accumulation_stream=encoded.accumulation_stream;
      report.accumulation_copy_bytes=sizeof(report.accumulation_stream);memory_->note_copy(report.accumulation_copy_bytes);
      report.accumulation_decoded=true;report.wire_version=4;
    }
    if(!decoded)return false;
    const auto* v=encoded.value;
    report.wire_version=v[0];
    // Metadata remains exact; execution uses the narrower current and saved
    // caps. Tile width is an execution choice, while ALL saved classes stay
    // in scope. A larger saved work ceiling alone is not malformed.
    if(v[12]>v[8]||v[12]>options_.max_active_sites||!options_.tile_sites)
      return fail(err,errc::resource_limit,0,"RS part bank complete class domain exceeds this workspace");
    if(!meter.take(0))return false;
    auto* owner_allocation=memory_->allocate(sizeof(rs_part_bank_owner),err);if(!owner_allocation)return false;
    owner=::new(owner_allocation) rs_part_bank_owner{options_.controller_bytes,encoded.mode};
    owner->limits={{.work={v[7]},.max_classes=v[8],.tile_classes=v[9]},v[4],v[5],v[6]};
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    // One actual immutable backing owner for this complete restored bank. Its
    // existing working_bytes ceiling bounds ALL source observations/topology.
    backing=::new(holder_allocation) rs_budget_holder{options_.working_bytes,nullptr};
    auto* allocation=owner->controller.allocate(sizeof(rs_part_bank_owner::version),err);if(!allocation)return false;
    staged=::new(allocation) rs_part_bank_owner::version{owner->controller};staged->number=v[2];
    uint64_t total_nodes{},total_edges{};
    for(uint64_t i=0;i<=v[3];++i){
      if(!meter.take())return false;
      rs_fold* destination=&staged->carrier;
      if(i){
        if(i==1&&!staged->prepare_donors(size_t(v[3]),err))return false;
        const auto root=staged->donor_roots.try_emplace_back();
        if(!root)return fail(err,errc::invalid_graph,i,"RS bank restore donor prefix exceeds its prepared storage");
        destination=*root;
      }
      graph loaded{};const load_options graph_options{.memory=&reload_graph,.storage=limits.storage,.workers=1,
        .max_record_bytes=limits.max_record_bytes,.max_nodes=limits.max_nodes-total_nodes,.max_edges=limits.max_edges-total_edges};
      if(!load_native(encoded.payloads[i],graph_options,loaded,err)||!meter.take(0)||
         !finalize_graph(loaded,graph_options,err)||!meter.take(0))return false;
      if(!checked_add(total_nodes,loaded.nodes.size(),total_nodes)||!checked_add(total_edges,loaded.edges.size(),total_edges)||
         total_nodes>limits.max_nodes||total_edges>limits.max_edges)
        return fail(err,errc::resource_limit,0,"RS part bank aggregate topology limit reached");
      const load_options fold_options{.memory=&backing->budget,.storage=limits.storage,.workers=1,
        .max_record_bytes=limits.max_record_bytes,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
      rs_fold_metrics preparation{};
      const bool prepared=destination->initialize_checkpoint(loaded,fold_options,encoded.normalization[i],
        {limits.work.max_work-report.work},preparation,err);
      if(!checked_add(report.work,preparation.work,report.work))return fail(err,errc::overflow,0,"RS part bank restore work overflows");
      if(!prepared||!meter.take(0))return false;
      if(destination->observations().leaf_count()!=v[10]||destination->observations().site_count()!=v[11]||
         destination->observations().class_count()!=v[12])return fail(err,errc::malformed,i,"RS part bank source observation counts differ");
      if(i){
        // Native sections contain complete observations independently. Verify
        // each private donor before sharing the carrier observation owner;
        // retain donor topology/order while retiring duplicate payload/class
        // storage before the next section is decoded under this same cap.
        if(!rs_checkpoint_detail::access::share_observations(*destination,staged->carrier,query,
             limits,report.work,report.cancelled,err)||!meter.take(0))return false;
        if(!staged->donors.push(destination,err))return false;
        owner->controller.note_copy(sizeof(rs_fold*));
      }
    }
    staged->cut=__UINT64_MAX__;
    for(uint64_t cut=0;cut<staged->carrier.node_count();++cut){
      if(!meter.take())return false;
      if(cut==staged->carrier.root())continue;
      bool equal{};
      if(!equal_members(staged->carrier,cut,encoded.members[0],encoded.counts[0],meter,equal))return false;
      if(equal){if(staged->cut!=__UINT64_MAX__)return fail(err,errc::malformed,cut,"RS part bank exact anchor is ambiguous");staged->cut=cut;}
    }
    if(staged->cut==__UINT64_MAX__)return fail(err,errc::malformed,0,"RS part bank exact anchor is absent");
    uint64_t children[2]{};if(!fixed_children(staged->carrier,staged->cut,children,err))return false;
    for(unsigned s=0;s<2;++s){bool equal{};
      if(!equal_members(staged->carrier,children[s],encoded.members[s+1],encoded.counts[s+1],meter,equal))return false;
      if(!equal)return fail(err,errc::malformed,s,"RS part bank ordered child members differ");
    }
    resident_rs_part_bank_report preparation{};preparation.work=report.work;
    auto kernel=owner->limits.kernel;kernel.work=limits.work;kernel.cancellation=limits.cancellation;
    if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
    if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
    const bool prepared=owner->prepare(*staged,nullptr,nullptr,kernel,query,preparation,err);
    report.work=preparation.work;report.cancelled=report.cancelled||preparation.cancelled;
    if(!prepared||!meter.take(0))return false;
    const auto& family=staged->metrics;
    if(family.slot_options[0]!=v[13]||family.slot_options[1]!=v[14]||family.seed_score!=v[15]||family.seed_ua_score!=v[16]||
       !family.pinned_sources||family.pinned_sources>v[3]+1||family.sources_checked!=v[3])
      return fail(err,errc::malformed,0,"RS part bank reconstructed domain/version/source order differs");
    if(!equal_bank_partitions(staged->family,family,encoded,meter))return false;
    if(encoded.accumulation_decoded&&encoded.accumulation_stream.basis_version!=staged->number)
      return fail(err,errc::malformed,encoded.accumulation_stream.basis_version,"RS bank accumulation rebuilt basis differs");
    // No named object, handle generation or retained budget list is mutated
    // until the complete compatible family has passed every synchronous fence.
    if(!meter.take(0))return false;
    if(encoded.accumulation_decoded){
      owner->accumulation_stream=encoded.accumulation_stream;
      // Both fixed-size handoffs fit the zero-initialized report counter.
      report.accumulation_copy_bytes+=sizeof(owner->accumulation_stream);memory_->note_copy(sizeof(owner->accumulation_stream));
    }
    owner->cursor_available=encoded.cursor_available;owner->next_rng_state=encoded.next_rng_state;
    owner->lineage_rounds=encoded.lineage_rounds;
    owner->active=staged;staged=nullptr;memcpy(owner->name,name,strlen(name)+1);
    backing->next=rs_budgets_;rs_budgets_=backing;part_bank_=owner;
    result={part_bank_generation_,this};(void)inspect_rs_part_bank(result,report.after,err);
    report.published=true;report.continuation_restored=encoded.cursor_available;
    report.accumulation_current=report.accumulation_restored=encoded.accumulation_decoded;return true;
  }();
  if(owner){
    if(!completed)owner->destroy(staged);
    report.controller=budget_metrics(owner->controller);
    if(!completed){owner->~rs_part_bank_owner();memory_->deallocate(owner);}
  }
  if(backing){report.backing=budget_metrics(backing->budget);
    if(!completed){backing->~rs_budget_holder();memory_->deallocate(backing);}
  }
  report.reload_graph=budget_metrics(reload_graph);report.query=budget_metrics(query);
  report.completed=completed;return completed;
}

void workspace::reclaim_rs_budgets() noexcept {
  auto** link=&rs_budgets_;
  while(*link){
    auto* holder=*link;
    if(holder->leases||holder->budget.current()||rs_chart_session_uses_budget(&holder->budget)||rs_local_spr_session_uses_budget(&holder->budget)||
       rs_local_domain_uses_budget(&holder->budget)||(descent_session_&&
       (holder==descent_session_->primary||holder==descent_session_->alternate||
        &holder->budget==descent_session_->source_budget))){link=&holder->next;continue;}
    *link=holder->next;holder->~rs_budget_holder();memory_->deallocate(holder);
  }
}

namespace {
constexpr uint8_t search_magic[8]{'L','3','S','R','C','H',0,0};
constexpr uint8_t search_end[8]{'L','3','S','R','E','N','D',0};
constexpr uint64_t search_frame_bytes=8+24*8+8;
struct search_meter {
  rs_checkpoint_limits limits;uint64_t& work;bool& cancelled;error& err;
  bool take(uint64_t count=1) noexcept {
    if(limits.cancellation.stop_requested()){
      cancelled=true;return fail(err,errc::resource_limit,work,"RS sampled-search persistence cancelled");
    }
    if(work>limits.work.max_work||count>limits.work.max_work-work)
      return fail(err,errc::resource_limit,work,"RS sampled-search persistence work limit reached");
    work+=count;return true;
  }
};
struct search_metadata {
  uint64_t values[24]{};rs_sampled_search_cursor cursor{};byte_view payload{};
};
bool read_search(byte_view input,search_metadata& out,search_meter& meter,bool restore) noexcept {
  size_t at{};
  const auto raw=[&](uint64_t size,byte_view& bytes,bool charge=true) noexcept {
    if(size>input.size-at)return fail(meter.err,errc::malformed,at,"truncated RS sampled-search record");
    if(charge&&!meter.take(size))return false;
    bytes={input.data+at,size_t(size),input.offset+at};at+=size_t(size);return true;
  };
  byte_view marker{};if(!raw(8,marker))return false;
  if(memcmp(marker.data,search_magic,8))return fail(meter.err,errc::malformed,0,"invalid RS sampled-search marker");
  for(unsigned i=0;i<24;++i){
    byte_view bytes{};if(!meter.take()||!raw(8,bytes,false))return false;
    out.values[i]=ogi::load_le_u64(bytes.data);
    if(restore&&i==9&&out.values[i]){
      if(meter.limits.work.max_work>out.values[i])meter.limits.work.max_work=out.values[i];
      if(!meter.take(0))return false;
    }
  }
  const auto* v=out.values;
  if(v[0]!=1||v[1]!=1)return fail(meter.err,errc::unsupported,0,"unsupported RS sampled-search version or policy");
  if((v[12]&~uint64_t{7})||v[13]>2||v[14]>5||v[15]>2)
    return fail(meter.err,errc::malformed,0,"invalid RS sampled-search flags, outcome or normalization");
  auto& cursor=out.cursor;
  cursor.available=true;cursor.next_rng_state=v[2];cursor.lineage_rounds=v[3];cursor.lineage_calls=v[4];cursor.lineage_work=v[5];
  cursor.draws=v[6];cursor.min_leaves=v[7];cursor.max_leaves=v[8];cursor.max_work=v[9];cursor.max_classes=v[10];cursor.tile_classes=v[11];
  cursor.bnb=(v[12]&1)!=0;cursor.cache_right=(v[12]&2)!=0;cursor.bound_early_cut=(v[12]&4)!=0;
  cursor.last_outcome=rs_sampled_search_outcome(v[13]);cursor.last_stop=rs_sampled_search_stop(v[14]);cursor.declared_history=true;
  if(!valid_search_cursor(cursor,meter.err))return false;
  if(!v[16]||!v[17]||!v[18]||!v[19]||!v[23]||v[18]>cursor.max_classes)
    return fail(meter.err,errc::malformed,0,"RS sampled-search complete source counts are inconsistent");
  if(v[19]>meter.limits.max_nodes||v[20]>meter.limits.max_edges)
    return fail(meter.err,errc::resource_limit,0,"RS sampled-search saved topology exceeds current limits");
  if(!raw(v[23],out.payload)||!raw(8,marker))return false;
  if(memcmp(marker.data,search_end,8)||at!=input.size)
    return fail(meter.err,errc::malformed,at,"invalid RS sampled-search end or trailing bytes");
  return true;
}
}

bool workspace::checkpoint_rs_sampled_search(rs_fold_handle handle,const char* path,rs_checkpoint_limits limits,
    resident_rs_search_checkpoint_report& report,error& err) noexcept {
  report={};report.source=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  const auto& cursor=objects_[handle.slot].search_cursor;if(!valid_search_cursor(cursor,err))return false;
  report.cursor=cursor;report.cursor_copy_bytes=sizeof(cursor);memory_->note_copy(sizeof(cursor));report.wire_version=1;
  clamp_bank_checkpoint(limits,options_);report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS sampled-search checkpoint needs a file path");
  if(!options_.working_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS sampled-search checkpoint needs reload/query budgets");
  constexpr uint64_t writer_bytes=2*native_detail::writer_budget_bytes;
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
      !checked_add(extra,writer_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS sampled-search checkpoint reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget writer_memory{writer_bytes},reload_graph{options_.working_bytes},reload_fold{options_.working_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();search_meter meter{limits,report.work,report.cancelled,err};report.attempted=true;
  buffer<char> temporary_path{query,true};
  const bool completed=[&]() noexcept {
    if(!meter.take(0))return false;
    size_t path_size{};while(path_size<4096&&path[path_size])++path_size;
    if(path_size==4096)return fail(err,errc::resource_limit,0,"RS sampled-search path exceeds4095 bytes");
    if(!temporary_path.resize(path_size+sizeof ".tmp.XXXXXX",err))return false;
    bank_scratch scratch{query};native_detail::owned_native_file file{query};native_save_metrics wire{};
    uint64_t expected[24]{};
    const bool written=[&]() noexcept {
      native_detail::writer writer{writer_memory,err,wire,file.output()};
      if(!writer.prepare()||!scratch.create(path,err))return false;
      const bool created=file.create(path,err);report.temp_created=file.temporary_created();
      if(report.temp_created&&file.path()){
        const auto* temporary=file.path();const auto length=strlen(temporary);
        memcpy(temporary_path.data(),temporary,length+1);query.note_copy(length+1);
      }
      if(!created)return false;
      if(!writer.attach())return false;
      if(limits.max_output_bytes<=search_frame_bytes)
        return fail(err,errc::resource_limit,0,"RS sampled-search frame exceeds output limit");
      auto native_limits=limits;native_limits.work.max_work-=report.work;native_limits.max_output_bytes-=search_frame_bytes;
      const bool saved=source->checkpoint_native(scratch.path(),{&writer_memory,&reload_graph,&reload_fold,&query},
        native_limits,report.checkpoint,err);
      report.native_work=report.checkpoint.work;report.cancelled=report.cancelled||report.checkpoint.cancelled;
      report.mapped_bytes=report.checkpoint.mapped_bytes;
      if(!checked_add(report.work,report.native_work,report.work))return fail(err,errc::overflow,0,"RS sampled-search checkpoint work overflows");
      if(!saved||!scratch.remember_file(err)||!meter.take(0))return false;
      input_source input{};const input_limits bounds{.max_input_bytes=native_limits.max_output_bytes,.max_spool_bytes=native_limits.max_output_bytes};
      if(!input.open(scratch.path(),bounds,query,err))return false;
      if(!checked_add(report.mapped_bytes,input.metrics().mapped_bytes,report.mapped_bytes))
        return fail(err,errc::overflow,0,"RS sampled-search mapping sum overflows");
      const uint64_t values[]{1,1,cursor.next_rng_state,cursor.lineage_rounds,cursor.lineage_calls,cursor.lineage_work,
        cursor.draws,cursor.min_leaves,cursor.max_leaves,cursor.max_work,cursor.max_classes,cursor.tile_classes,
        uint64_t(cursor.bnb)|(uint64_t(cursor.cache_right)<<1)|(uint64_t(cursor.bound_early_cut)<<2),
        uint64_t(cursor.last_outcome),uint64_t(cursor.last_stop),uint64_t(source->metrics().normalization),
        source->observations().leaf_count(),source->observations().site_count(),source->observations().class_count(),
        source->node_count(),source->alternative_count(),report.checkpoint.source_score.score,report.checkpoint.source_score.ua_score,
        uint64_t(input.view().size)};
      memcpy(expected,values,sizeof expected);query.note_copy(sizeof expected);
      const auto room=[&](uint64_t bytes) noexcept {
        if(bytes>limits.max_output_bytes-report.wire_bytes)
          return fail(err,errc::resource_limit,report.wire_bytes,"RS sampled-search output byte limit reached");
        report.wire_bytes+=bytes;return true;
      };
      const auto raw=[&](byte_view bytes) noexcept {
        if(!room(bytes.size))return false;
        for(size_t at=0;at<bytes.size;){const auto left=bytes.size-at;const auto count=left<65536?left:size_t{65536};
          if(!meter.take(count)||!writer.raw({bytes.data+at,count,bytes.offset+at}))return false;
          at+=count;
        }
        return true;
      };
      if(!raw({search_magic,8,0}))return false;
      for(const auto value:values){
        if(!room(8)||!meter.take())return false;
        for(unsigned i=0;i<8;++i)if(!writer.byte(uint8_t(value>>(8*i))))return false;
      }
      return raw(input.view())&&raw({search_end,8,0})&&writer.finish();
    }();
    if(!written||!meter.take(0))return false;
    if(wire.encoded_bytes!=report.wire_bytes||wire.bytes_written!=report.wire_bytes)
      return fail(err,errc::invalid_graph,0,"RS sampled-search byte plan disagrees with writer");
    {
      input_source input{};const input_limits bounds{.max_input_bytes=limits.max_output_bytes,.max_spool_bytes=limits.max_output_bytes};
      if(!input.open(file.path(),bounds,query,err))return false;
      if(!checked_add(report.mapped_bytes,input.metrics().mapped_bytes,report.mapped_bytes))
        return fail(err,errc::overflow,0,"RS sampled-search mapping sum overflows");
      search_metadata encoded{};if(!read_search(input.view(),encoded,meter,false))return false;
      if(memcmp(encoded.values,expected,sizeof expected))
        return fail(err,errc::invalid_graph,0,"RS sampled-search encoded cursor changed");
    }
    if(!scratch.clear_file(err)||!scratch.finish(err)||!meter.take(0)||!file.publish_no_replace(err))return false;
    report.published=report.continuation_saved=true;return true;
  }();
  struct stat remaining{};report.temp_cleaned=!report.temp_created||
    (temporary_path.size()&&lstat(temporary_path.data(),&remaining)<0&&errno==ENOENT);
  temporary_path=buffer<char>{query,true};report.frame_work=report.work-report.native_work;
  report.writer=budget_metrics(writer_memory);report.reload_graph=budget_metrics(reload_graph);
  report.reload_fold=budget_metrics(reload_fold);report.query=budget_metrics(query);
  report.completed=completed;return completed;
}

bool workspace::restore_rs_sampled_search(const char* destination,const char* path,rs_checkpoint_limits limits,
    rs_fold_handle& result,resident_rs_search_restore_report& report,error& err) noexcept {
  report={};timer elapsed{report.total_ns};reclaim_rs_budgets();
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS sampled-search restore needs a file path");
  clamp_bank_checkpoint(limits,options_);report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  if(!options_.working_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS sampled-search restore needs backing/reload/query budgets");
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS sampled-search restore reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget reload_graph{options_.working_bytes},query{options_.score_bytes};rs_budget_holder* backing{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();search_meter meter{limits,report.work,report.cancelled,err};report.attempted=true;
  const bool completed=[&]() noexcept {
    if(!meter.take(0))return false;
    input_source input{};const input_limits bounds{.max_input_bytes=limits.max_output_bytes,.max_spool_bytes=limits.max_output_bytes};
    if(!input.open(path,bounds,query,err))return false;
    report.mapped_bytes=input.metrics().mapped_bytes;report.wire_bytes=input.view().size;
    search_metadata encoded{};const bool decoded=read_search(input.view(),encoded,meter,true);
    limits.work=meter.limits.work;report.max_work=limits.work.max_work;report.decode_work=report.work;
    if(!decoded)return false;
    report.wire_version=1;report.cursor=encoded.cursor;report.cursor_copy_bytes=sizeof(encoded.cursor);memory_->note_copy(sizeof(encoded.cursor));
    const auto* v=encoded.values;
    if(v[18]>options_.max_active_sites||!options_.tile_sites)
      return fail(err,errc::resource_limit,0,"RS sampled-search complete class domain exceeds this workspace");
    if(!meter.take(0))return false;
    auto* holder=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder)return false;
    backing=::new(holder) rs_budget_holder{options_.working_bytes,nullptr};
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    graph loaded{};const load_options graph_options{.memory=&reload_graph,.storage=limits.storage,.workers=1,
      .max_record_bytes=limits.max_record_bytes,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
    if(!load_native(encoded.payload,graph_options,loaded,err)||!meter.take(0)||
        !finalize_graph(loaded,graph_options,err)||!meter.take(0))return false;
    const load_options fold_options{.memory=&backing->budget,.storage=limits.storage,.workers=1,
      .max_record_bytes=limits.max_record_bytes,.max_nodes=limits.max_nodes,.max_edges=limits.max_edges};
    const bool prepared=value->initialize_checkpoint(loaded,fold_options,rs_normalization(v[15]),
      {limits.work.max_work-report.work},report.preparation,err);
    report.preparation_work=report.preparation.work;
    if(!checked_add(report.work,report.preparation_work,report.work))return fail(err,errc::overflow,0,"RS sampled-search restore work overflows");
    if(!prepared||!meter.take(0))return false;
    if(value->observations().leaf_count()!=v[16]||value->observations().site_count()!=v[17]||
        value->observations().class_count()!=v[18]||value->node_count()!=v[19]||value->alternative_count()!=v[20])
      return fail(err,errc::malformed,0,"RS sampled-search reconstructed source counts differ");
    const bool verified=value->score({limits.work.max_work-report.work},report.verification,err,&query);
    report.verification_work=report.verification.work;
    if(!checked_add(report.work,report.verification_work,report.work))return fail(err,errc::overflow,0,"RS sampled-search restore work overflows");
    if(!verified||!meter.take(0))return false;
    if(!report.verification.completed||report.verification.score!=v[21]||report.verification.ua_score!=v[22])
      return fail(err,errc::malformed,0,"RS sampled-search fresh whole disagrees with saved diagnostics");
    return true;
  }();
  if(completed){
    // No fallible operation follows joint current-tree/cursor publication.
    auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
    object.fold=value;object.private_budget=&backing->budget;object.kind=object_kind::rs_fold;object.load_number=0;
    object.search_cursor=report.cursor;report.cursor_copy_bytes+=sizeof(report.cursor);memory_->note_copy(sizeof(report.cursor));
    backing->next=rs_budgets_;rs_budgets_=backing;result={slot,object.generation,this};report.result=result;
    report.backing=budget_metrics(backing->budget);value=nullptr;backing=nullptr;report.published=report.continuation_restored=true;
  }else{
    if(value){value->~rs_fold();memory_->deallocate(value);}
    if(backing){report.backing=budget_metrics(backing->budget);backing->~rs_budget_holder();memory_->deallocate(backing);}
  }
  report.reload_graph=budget_metrics(reload_graph);report.query=budget_metrics(query);report.completed=completed;return completed;
}

rs_scaffold_outcome workspace::create_rs_scaffold_bounds(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,rs_context_limits limits,rs_fold_handle& result,
    resident_rs_scaffold_report& report,error& err,rs_scaffold_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    report.bounds.status=report.status;report.bounds.outcome=rs_scaffold_outcome::unavailable;report.bounds.completed=false;
    report.bounds.requested_complete=report.bounds.returned_identity=false;
    report.bounds.witness_verified=report.bounds.lower_bound_available=report.bounds.fixed_complete=report.bounds.equal_bounds=false;
    report.bounds.lower_bound=report.bounds.upper_bound=report.bounds.fixed_total=0;report.bounds.verification={};
    report.stop_error=err;return rs_scaffold_outcome::unavailable;
  };
  if(!min_leaves||min_leaves>max_leaves){fail(err,errc::malformed,0,"RS scaffold needs a positive inclusive part band");return rejected();}
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS scaffold needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS scaffold aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&](uint64_t& phase) noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS scaffold carve cancelled");
    }
    if(report.work==limits.work.max_work)return fail(err,errc::resource_limit,report.work,"RS scaffold carve work limit reached");
    ++report.work;++phase;return true;
  };
  const auto copied=[&](uint64_t bytes) noexcept {
    if(!checked_add(report.carve_copy_bytes,bytes,report.carve_copy_bytes))
      return fail(err,errc::overflow,0,"RS scaffold carve copy count overflows");
    controller.note_copy(bytes);return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    // Pre-admit serial publication/retirement before any owned whole exists.
    if(!take(report.control_work))return false;
    buffer<uint64_t> pending{controller,true};buffer<rs_scaffold_part> parts{controller,true};
    if(!pending.push(active.carrier.root(),err)||!copied(sizeof(uint64_t)))return false;
    while(!pending.empty()){
      if(!take(report.carve_work))return false;
      const auto cut=pending[pending.size()-1];pending.pop();++report.carve_visited_forms;
      const auto* node=active.carrier.node(cut);
      if(!node)return fail(err,errc::invalid_graph,cut,"RS scaffold carrier form is unavailable");
      if(node->logical_leaf!=__UINT64_MAX__)continue;
      if(cut!=active.carrier.root()&&node->clade.count>=min_leaves&&node->clade.count<=max_leaves){
        if(!parts.push({cut,0,0,0},err)||!copied(sizeof(rs_scaffold_part)))return false;
        report.parts=parts.size();
        continue;
      }
      uint64_t child[2]{};if(!fixed_children(active.carrier,cut,child,err))return false;
      if(!pending.push(child[1],err)||!copied(sizeof(uint64_t)))return false;
      if(!pending.push(child[0],err)||!copied(sizeof(uint64_t)))return false;
    }
    report.parts=parts.size();report.no_ports=parts.empty();report.carve_completed=true;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS scaffold bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i)donors[i]=active.donors[i];
    if(!copied(active.donors.size()*sizeof(rs_fold*)))return false;
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto part_limits=part_bank_->limits;part_limits.kernel=limits;part_limits.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::scaffold_bounds(active.carrier,donors,active.donors.size(),parts.data(),parts.size(),
      *value,options,controller,query,part_limits,report.bounds,err,trace);
    report.kernel_work=report.bounds.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS scaffold cumulative work overflows");
    report.cancelled=report.cancelled||report.bounds.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    if(!value->usable()||!report.bounds.domain_complete||!report.bounds.witness_verified||!report.bounds.verification.completed||
        ((outcome==rs_scaffold_outcome::complete)!=report.bounds.completed)||
        report.bounds.verification.score!=report.bounds.upper_bound||
        (report.bounds.lower_bound_available&&report.bounds.lower_bound>report.bounds.upper_bound))
      return fail(err,errc::invalid_graph,0,"RS scaffold returned no verified owned witness");
    report.output_normalization=value->metrics().normalization;
    return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // No fallible operation remains; source bank/cursor and all contributors
  // are unchanged. A normal empty destination carries no search cursor.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=outcome==rs_scaffold_outcome::complete?rs_status::complete:rs_status::incomplete;
  report.stop_error=report.bounds.stop_error.code==errc::none?err:report.bounds.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

rs_scaffold_outcome workspace::create_rs_scaffold_optimize(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,uint64_t max_extra_witnesses,rs_context_limits limits,
    rs_fold_handle& result,resident_rs_scaffold_optimize_report& report,error& err,rs_scaffold_trace* trace) noexcept {
  return create_rs_scaffold_optimize(destination,handle,min_leaves,max_leaves,max_extra_witnesses,
    rs_scaffold_search_mode::exhaustive,limits,result,report,err,trace);
}

rs_scaffold_outcome workspace::create_rs_scaffold_optimize(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,uint64_t max_extra_witnesses,rs_scaffold_search_mode mode,rs_context_limits limits,
    rs_fold_handle& result,resident_rs_scaffold_optimize_report& report,error& err,rs_scaffold_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;report.max_extra_witnesses=max_extra_witnesses;
  report.optimization.mode=mode;
  report.optimization.prefix_requested=mode==rs_scaffold_search_mode::prefix_bnb;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    auto& search=report.optimization;search.status=report.status;search.outcome=rs_scaffold_outcome::unavailable;
    search.completed=search.optimal=search.improved=search.returned_identity=search.witness_verified=false;
    search.lower_bound_available=false;search.lower_bound=search.upper_bound=0;search.verification={};
    if(search.stop==rs_scaffold_optimize_stop::none)
      search.stop=report.cancelled?rs_scaffold_optimize_stop::cancelled:
        err.code==errc::resource_limit?rs_scaffold_optimize_stop::resource_limit:rs_scaffold_optimize_stop::invalid;
    report.stop_error=err;return rs_scaffold_outcome::unavailable;
  };
  if(mode!=rs_scaffold_search_mode::exhaustive&&mode!=rs_scaffold_search_mode::prefix_bnb){
    fail(err,errc::unsupported,0,"RS scaffold optimization mode is unsupported");return rejected();
  }
  if(!min_leaves||min_leaves>max_leaves){fail(err,errc::malformed,0,"RS scaffold optimization needs a positive inclusive part band");return rejected();}
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS scaffold optimization needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS scaffold optimization aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop},workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&](uint64_t& phase) noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS scaffold optimization carve cancelled");
    }
    if(report.work==limits.work.max_work)return fail(err,errc::resource_limit,report.work,"RS scaffold optimization carve work limit reached");
    ++report.work;++phase;return true;
  };
  const auto copied=[&](uint64_t bytes) noexcept {
    if(!checked_add(report.carve_copy_bytes,bytes,report.carve_copy_bytes))
      return fail(err,errc::overflow,0,"RS scaffold optimization carve copy count overflows");
    controller.note_copy(bytes);return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    if(!take(report.control_work))return false;
    buffer<uint64_t> pending{controller,true};buffer<rs_scaffold_part> parts{controller,true};
    if(!pending.push(active.carrier.root(),err)||!copied(sizeof(uint64_t)))return false;
    while(!pending.empty()){
      if(!take(report.carve_work))return false;
      const auto cut=pending[pending.size()-1];pending.pop();++report.carve_visited_forms;
      const auto* node=active.carrier.node(cut);
      if(!node)return fail(err,errc::invalid_graph,cut,"RS scaffold optimization carrier form is unavailable");
      if(node->logical_leaf!=__UINT64_MAX__)continue;
      if(cut!=active.carrier.root()&&node->clade.count>=min_leaves&&node->clade.count<=max_leaves){
        if(!parts.push({cut,0,0,0},err)||!copied(sizeof(rs_scaffold_part)))return false;
        report.parts=parts.size();continue;
      }
      uint64_t child[2]{};if(!fixed_children(active.carrier,cut,child,err))return false;
      if(!pending.push(child[1],err)||!copied(sizeof(uint64_t)))return false;
      if(!pending.push(child[0],err)||!copied(sizeof(uint64_t)))return false;
    }
    report.parts=parts.size();report.no_ports=parts.empty();report.carve_completed=true;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS scaffold optimization bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i)donors[i]=active.donors[i];
    if(!copied(active.donors.size()*sizeof(rs_fold*)))return false;
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto part_limits=part_bank_->limits;part_limits.kernel=limits;part_limits.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::scaffold_optimize(active.carrier,donors,active.donors.size(),parts.data(),parts.size(),
      *value,options,controller,query,part_limits,max_extra_witnesses,mode,report.optimization,err,trace);
    report.kernel_work=report.optimization.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS scaffold optimization cumulative work overflows");
    report.cancelled=report.cancelled||report.optimization.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    const auto& search=report.optimization;
    if(!value->usable()||!search.initial.domain_complete||!search.witness_verified||!search.verification.completed||search.outcome!=outcome||
        search.mode!=mode||search.prefix_requested!=(mode==rs_scaffold_search_mode::prefix_bnb)||
        ((outcome==rs_scaffold_outcome::complete)!=search.completed)||search.completed!=search.optimal||
        (search.completed&&search.stop!=rs_scaffold_optimize_stop::root_bound&&search.stop!=rs_scaffold_optimize_stop::exhausted)||
        search.verification.score!=search.upper_bound||
        (search.lower_bound_available&&search.lower_bound>search.upper_bound)||
        (search.completed&&(!search.lower_bound_available||search.lower_bound!=search.upper_bound)))
      return fail(err,errc::invalid_graph,0,"RS scaffold optimization returned no consistent verified owned witness");
    report.output_normalization=value->metrics().normalization;return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // All query owners have retired; only this checked output holder survives.
  // This final ownership publication cannot fail and never consumes the bank.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=outcome==rs_scaffold_outcome::complete?rs_status::complete:rs_status::incomplete;
  report.stop_error=report.optimization.stop_error.code==errc::none?err:report.optimization.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

rs_scaffold_outcome workspace::create_rs_chart_bounds(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,rs_context_limits limits,rs_fold_handle& result,
    resident_rs_chart_report& report,error& err,rs_chart_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    auto& bounds=report.chart.bounds;bounds.status=report.status;bounds.outcome=rs_scaffold_outcome::unavailable;
    bounds.completed=bounds.requested_complete=bounds.returned_identity=bounds.witness_verified=false;
    bounds.lower_bound_available=bounds.fixed_complete=bounds.equal_bounds=false;
    bounds.lower_bound=bounds.upper_bound=bounds.fixed_total=0;bounds.verification={};
    report.stop_error=err;return rs_scaffold_outcome::unavailable;
  };
  if(!min_leaves||min_leaves>max_leaves){fail(err,errc::malformed,0,"RS chart needs a positive inclusive common-clade band");return rejected();}
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS chart needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS chart aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS chart cancelled before preparation");
    }
    if(report.work==limits.work.max_work)return fail(err,errc::resource_limit,report.work,"RS chart work limit reached before preparation");
    ++report.work;++report.control_work;return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    if(!take())return false;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS chart bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i){
      if(!take())return false;
      donors[i]=active.donors[i];report.input_copy_bytes+=sizeof(rs_fold*);controller.note_copy(sizeof(rs_fold*));
    }
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto construction=part_bank_->limits;construction.kernel=limits;construction.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::chart_bounds(active.carrier,donors,active.donors.size(),rs_chart_band{min_leaves,max_leaves},
      *value,options,controller,query,construction,report.chart,err,trace);
    report.kernel_work=report.chart.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS chart cumulative work overflows");
    report.cancelled=report.cancelled||report.chart.cancelled||report.chart.bounds.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    const auto& bounds=report.chart.bounds;
    if(!value->usable()||!report.chart.selected_by_band||!report.chart.selection_completed||!bounds.domain_complete||
        !bounds.witness_verified||!bounds.verification.completed||bounds.outcome!=outcome||
        ((outcome==rs_scaffold_outcome::complete)!=bounds.completed)||bounds.verification.score!=bounds.upper_bound||
        (bounds.lower_bound_available&&bounds.lower_bound>bounds.upper_bound)||
        (bounds.completed&&(!bounds.lower_bound_available||!bounds.fixed_complete||!bounds.requested_complete)))
      return fail(err,errc::invalid_graph,0,"RS chart returned no consistent verified owned witness");
    report.output_normalization=value->metrics().normalization;return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // No fallible operation remains. The chart and its borrowed source pins have
  // retired, and only this owned point is installed in the empty destination.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=outcome==rs_scaffold_outcome::complete?rs_status::complete:rs_status::incomplete;
  report.stop_error=report.chart.bounds.stop_error.code==errc::none?err:report.chart.bounds.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

rs_scaffold_outcome workspace::create_rs_chart_prefix_bounds(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,uint64_t prefix_count,uint64_t prefix_ordinal,
    rs_context_limits limits,rs_fold_handle& result,resident_rs_chart_prefix_report& report,
    error& err,rs_chart_prefix_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  report.prefix_count=prefix_count;report.prefix_ordinal=prefix_ordinal;
  timer elapsed{report.total_ns};reclaim_rs_budgets();if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    auto& prefix=report.prefix;prefix.status=report.status;prefix.outcome=rs_scaffold_outcome::unavailable;
    prefix.completed=prefix.witness_verified=prefix.prefix_lower_bound_available=prefix.prefix_refuted=prefix.returned_prefix_witness=false;
    prefix.prefix_lower_bound=prefix.global_upper_bound=prefix.global_ua_score=0;
    prefix.stop_error=report.stop_error=err;return rs_scaffold_outcome::unavailable;
  };
  if(!min_leaves||min_leaves>max_leaves){
    fail(err,errc::malformed,0,"RS chart prefix needs a positive inclusive common-clade band");return rejected();
  }
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS chart prefix needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS chart prefix aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS chart prefix cancelled before preparation");
    }
    if(report.work==limits.work.max_work)
      return fail(err,errc::resource_limit,report.work,"RS chart prefix work limit reached before preparation");
    ++report.work;++report.control_work;return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    if(!take())return false;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS chart prefix bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i){
      if(!take())return false;
      donors[i]=active.donors[i];report.input_copy_bytes+=sizeof(rs_fold*);controller.note_copy(sizeof(rs_fold*));
    }
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto construction=part_bank_->limits;construction.kernel=limits;construction.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::chart_prefix_bounds(active.carrier,donors,active.donors.size(),rs_chart_band{min_leaves,max_leaves},
      prefix_count,prefix_ordinal,*value,options,controller,query,construction,report.prefix,err,trace);
    report.kernel_work=report.prefix.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS chart prefix cumulative work overflows");
    const auto& prefix=report.prefix;const auto& initial=prefix.initial;const auto& bounds=initial.bounds;
    report.cancelled=report.cancelled||prefix.cancelled||initial.cancelled||bounds.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    if(!value->usable()||!initial.selected_by_band||!initial.selection_completed||!bounds.domain_complete||
        !bounds.witness_verified||!bounds.verification.completed||!bounds.returned_identity||!prefix.witness_verified||
        prefix.outcome!=outcome||prefix.prefix_count!=prefix_count||prefix.prefix_ordinal!=prefix_ordinal||!prefix.ranked||
        prefix.global_upper_bound!=bounds.upper_bound||prefix.global_ua_score!=bounds.verification.ua_score||
        bounds.verification.score!=bounds.upper_bound||(bounds.lower_bound_available&&bounds.lower_bound>bounds.upper_bound)||
        ((outcome==rs_scaffold_outcome::complete)!=prefix.completed)||
        (prefix.returned_prefix_witness&&(!prefix.prefix_validated||prefix_ordinal!=0))||
        (prefix.prefix_refuted&&(!prefix.completed||!prefix.prefix_lower_bound_available||prefix.prefix_lower_bound<prefix.global_upper_bound))||
        (prefix.completed&&(!bounds.completed||!prefix.prefix_validated||!prefix.prefix_lower_bound_available||
          (prefix.reused_initial_bound?(prefix_count!=0||prefix.tiles||prefix.classes_completed||prefix.node_class_cells||
             prefix.prefix_lower_bound!=bounds.lower_bound):(prefix_count==0||prefix.classes_completed!=bounds.classes)))))
      return fail(err,errc::invalid_graph,0,"RS chart prefix returned no consistent global witness and prefix proof");
    report.output_normalization=value->metrics().normalization;return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // All temporary chart borrowers have retired. Publication installs only the
  // independently owned GLOBAL identity, never an unverified prefix point.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=report.prefix.status;report.stop_error=report.prefix.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

rs_scaffold_outcome workspace::create_rs_chart_prefix_fanout(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,uint64_t parent_count,uint64_t parent_ordinal,uint64_t max_children,
    rs_context_limits limits,rs_fold_handle& result,resident_rs_chart_fanout_report& report,
    error& err,rs_chart_fanout_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  report.parent_count=parent_count;report.parent_ordinal=parent_ordinal;report.max_children=max_children;
  timer elapsed{report.total_ns};reclaim_rs_budgets();if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    auto& fanout=report.fanout;fanout.status=report.status;fanout.outcome=rs_scaffold_outcome::unavailable;
    fanout.completed=fanout.witness_verified=fanout.split_lower_bound_available=fanout.split_refuted=false;
    fanout.split_lower_bound=fanout.global_upper_bound=fanout.global_ua_score=0;
    fanout.stop_error=report.stop_error=err;return rs_scaffold_outcome::unavailable;
  };
  if(!min_leaves||min_leaves>max_leaves){
    fail(err,errc::malformed,0,"RS chart fanout needs a positive inclusive common-clade band");return rejected();
  }
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS chart fanout needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS chart fanout aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS chart fanout cancelled before preparation");
    }
    if(report.work==limits.work.max_work)
      return fail(err,errc::resource_limit,report.work,"RS chart fanout work limit reached before preparation");
    ++report.work;++report.control_work;return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    if(!take())return false;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS chart fanout bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i){
      if(!take())return false;
      donors[i]=active.donors[i];report.input_copy_bytes+=sizeof(rs_fold*);controller.note_copy(sizeof(rs_fold*));
    }
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto construction=part_bank_->limits;construction.kernel=limits;construction.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::chart_prefix_fanout(active.carrier,donors,active.donors.size(),rs_chart_band{min_leaves,max_leaves},
      parent_count,parent_ordinal,max_children,*value,options,controller,query,construction,report.fanout,err,trace);
    report.kernel_work=report.fanout.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS chart fanout cumulative work overflows");
    const auto& fanout=report.fanout;const auto& parent=fanout.parent;
    const auto& initial=parent.initial;const auto& bounds=initial.bounds;
    report.cancelled=report.cancelled||fanout.cancelled||parent.cancelled||initial.cancelled||bounds.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    if(!value->usable()||!initial.selected_by_band||!initial.selection_completed||!bounds.domain_complete||
        !bounds.witness_verified||!bounds.verification.completed||!bounds.returned_identity||!parent.witness_verified||!fanout.witness_verified||
        fanout.outcome!=outcome||fanout.max_children!=max_children||parent.prefix_count!=parent_count||
        parent.prefix_ordinal!=parent_ordinal||!parent.ranked||fanout.global_upper_bound!=parent.global_upper_bound||
        fanout.global_ua_score!=parent.global_ua_score||parent.global_upper_bound!=bounds.upper_bound||
        parent.global_ua_score!=bounds.verification.ua_score||bounds.verification.score!=bounds.upper_bound||
        (bounds.lower_bound_available&&bounds.lower_bound>bounds.upper_bound)||
        ((outcome==rs_scaffold_outcome::complete)!=fanout.completed)||
        (parent.returned_prefix_witness&&(!parent.prefix_validated||parent_ordinal!=0))||
        (parent.prefix_refuted&&(!parent.completed||!parent.prefix_lower_bound_available||parent.prefix_lower_bound<parent.global_upper_bound))||
        (parent.completed&&(!bounds.completed||!parent.prefix_validated||!parent.prefix_lower_bound_available||
          (parent.reused_initial_bound?(parent_count!=0||parent.tiles||parent.classes_completed||parent.node_class_cells||
            parent.prefix_lower_bound!=bounds.lower_bound):(parent_count==0||parent.classes_completed!=bounds.classes)))))
      return fail(err,errc::invalid_graph,0,"RS chart fanout returned no consistent global witness");
    if(fanout.children_completed>fanout.dp_attempts||fanout.dp_attempts>fanout.child_transactions||fanout.child_transactions>max_children||
        fanout.children_refuted>fanout.children_completed||
        (!parent.completed&&(fanout.child_transactions||fanout.dp_attempts||fanout.children_completed||fanout.split_lower_bound_available))||
        (fanout.completed&&!parent.completed)||
        (fanout.split_lower_bound_available&&(!fanout.completed||fanout.terminal||!parent.completed||
          !fanout.children_count_available||!fanout.children||fanout.children_completed!=fanout.children||
          fanout.split_lower_bound<parent.prefix_lower_bound))||
        (fanout.split_refuted&&(!fanout.split_lower_bound_available||fanout.split_lower_bound<fanout.global_upper_bound))||
        (fanout.completed&&fanout.terminal&&(fanout.stop!=rs_chart_fanout_stop::terminal_prefix||parent_count!=bounds.part_count||fanout.children||fanout.child_transactions||
          fanout.dp_attempts||fanout.children_completed||fanout.split_lower_bound_available||fanout.split_refuted))||
        (fanout.completed&&!fanout.terminal&&(fanout.stop!=rs_chart_fanout_stop::children_complete||!fanout.children_count_available||!fanout.children||
          fanout.children_completed!=fanout.children||!fanout.split_lower_bound_available)))
      return fail(err,errc::invalid_graph,0,"RS chart fanout returned no consistent sibling or split proof");
    report.output_normalization=value->metrics().normalization;return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // All fallible chart work and borrowers have retired. Only the fresh GLOBAL
  // identity is installed; child bounds never become an owned branch point.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=report.fanout.status;report.stop_error=report.fanout.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

rs_scaffold_outcome workspace::create_rs_chart_optimize(const char* destination,rs_part_bank_handle handle,
    uint64_t min_leaves,uint64_t max_leaves,uint64_t max_prefixes,uint64_t max_extra_witnesses,
    rs_context_limits limits,rs_fold_handle& result,resident_rs_chart_optimize_report& report,
    error& err,rs_chart_optimize_trace* trace) noexcept {
  report={};report.min_leaves=min_leaves;report.max_leaves=max_leaves;
  report.max_prefixes=max_prefixes;report.max_extra_witnesses=max_extra_witnesses;
  report.optimization.max_prefixes=max_prefixes;report.optimization.max_extra_witnesses=max_extra_witnesses;
  timer elapsed{report.total_ns};reclaim_rs_budgets();if(trace)trace->reset();
  const auto rejected=[&]() noexcept {
    report.status=err.code==errc::resource_limit?rs_status::incomplete:
      err.code==errc::unsupported?rs_status::unsupported:rs_status::invalid;
    auto& search=report.optimization;search.status=report.status;search.outcome=rs_scaffold_outcome::unavailable;
    search.completed=search.optimal=search.improved=search.lower_bound_available=search.witness_verified=search.returned_identity=false;
    search.lower_bound=search.upper_bound=0;search.verification={};search.stop_error=report.stop_error=err;
    if(search.stop==rs_chart_optimize_stop::none)search.stop=report.cancelled?rs_chart_optimize_stop::cancelled:
      err.code==errc::resource_limit?rs_chart_optimize_stop::resource_limit:rs_chart_optimize_stop::invalid;
    return rs_scaffold_outcome::unavailable;
  };
  if(!min_leaves||min_leaves>max_leaves){
    fail(err,errc::malformed,0,"RS chart optimization needs a positive inclusive common-clade band");return rejected();
  }
  uint32_t slot{};if(!graph_slot(destination,slot,err)||!inspect_rs_part_bank(handle,report.before,err))return rejected();
  report.after=report.before;report.report_copy_bytes=sizeof(report.before);memory_->note_copy(report.report_copy_bytes);
  const auto& active=*part_bank_->active;report.normalization=active.carrier.metrics().normalization;
  clamp_bank_kernel(limits,options_);
  if(limits.work.max_work>part_bank_->limits.kernel.work.max_work)limits.work=part_bank_->limits.kernel.work;
  if(limits.max_classes>part_bank_->limits.kernel.max_classes)limits.max_classes=part_bank_->limits.kernel.max_classes;
  if(limits.tile_classes>part_bank_->limits.kernel.tile_classes)limits.tile_classes=part_bank_->limits.kernel.tile_classes;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  if(!options_.controller_bytes||!options_.score_bytes||!options_.output_bytes){
    fail(err,errc::resource_limit,0,"RS chart optimization needs positive controller, query and output budgets");return rejected();
  }
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.score_bytes,extra)||!checked_add(extra,options_.output_bytes,extra)||
      !checked_add(reserved_bytes(),extra,report.reserved_bytes)){
    fail(err,errc::overflow,0,"RS chart optimization aggregate reservations overflow");return rejected();
  }
  if(!admission(extra,false,err))return rejected();
  memory_budget controller{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};const auto stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,stop},workspace_stop{options_.cancellation,stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const auto take=[&]() noexcept {
    if(cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,report.work,"RS chart optimization cancelled before preparation");
    }
    if(report.work==limits.work.max_work)
      return fail(err,errc::resource_limit,report.work,"RS chart optimization work limit reached before preparation");
    ++report.work;++report.control_work;return true;
  };
  auto outcome=rs_scaffold_outcome::unavailable;
  const bool prepared=[&]() noexcept {
    if(!take())return false;
    const rs_fold* donors[64]{};
    if(active.donors.size()>64)return fail(err,errc::resource_limit,active.donors.size(),"RS chart optimization bank source ceiling exceeded");
    for(size_t i=0;i<active.donors.size();++i){
      if(!take())return false;
      donors[i]=active.donors[i];report.input_copy_bytes+=sizeof(rs_fold*);controller.note_copy(sizeof(rs_fold*));
    }
    auto* holder_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!holder_allocation)return false;
    auto* holder=::new(holder_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    auto construction=part_bank_->limits;construction.kernel=limits;construction.kernel.work.max_work-=report.work;
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    outcome=rs_part_family::chart_optimize(active.carrier,donors,active.donors.size(),rs_chart_band{min_leaves,max_leaves},
      *value,options,controller,query,construction,max_prefixes,max_extra_witnesses,report.optimization,err,trace);
    report.kernel_work=report.optimization.work;
    if(!checked_add(report.work,report.kernel_work,report.work)||report.work>limits.work.max_work)
      return fail(err,errc::overflow,0,"RS chart optimization cumulative work overflows");
    const auto& search=report.optimization;const auto& initial=search.initial;const auto& bounds=initial.bounds;
    report.cancelled=report.cancelled||search.cancelled||initial.cancelled||bounds.cancelled;
    if(outcome==rs_scaffold_outcome::unavailable)return false;
    if(!value->usable()||!initial.selected_by_band||!initial.selection_completed||!bounds.domain_complete||
        !bounds.witness_verified||!bounds.seed_verification.completed||!bounds.returned_identity||
        !search.witness_verified||!search.verification.completed||search.outcome!=outcome||
        search.max_prefixes!=max_prefixes||search.max_extra_witnesses!=max_extra_witnesses||
        search.upper_bound!=search.verification.score||search.upper_bound>bounds.upper_bound||
        bounds.upper_bound!=bounds.seed_verification.score||
        (bounds.lower_bound_available&&bounds.lower_bound>search.upper_bound)||
        (search.lower_bound_available&&search.lower_bound>search.upper_bound)||
        ((outcome==rs_scaffold_outcome::complete)!=search.completed)||
        search.optimal!=search.completed||search.improved!=(search.improvements!=0)||
        search.returned_identity!=(search.improvements==0)||
        (search.returned_identity&&(!search.selected_derivation_available||search.selected_derivation))||
        (search.completed&&(!bounds.completed||!search.lower_bound_available||search.lower_bound!=search.upper_bound||
          (search.stop!=rs_chart_optimize_stop::root_bound&&search.stop!=rs_chart_optimize_stop::exhausted)))||
        (!bounds.completed&&(search.prefix_transactions||search.dp_attempts||search.provisional_gains||search.witness_attempts)))
      return fail(err,errc::invalid_graph,0,"RS chart optimization returned no consistent owned witness");
    if(search.prefix_transactions>max_prefixes||search.dp_attempts>search.prefix_transactions||
        search.bounds_completed>search.dp_attempts||search.pruned_prefixes>search.bounds_completed||
        search.exact_leaves_completed>search.bounds_completed||search.witness_attempts>max_extra_witnesses||
        search.emission_attempts>search.witness_attempts||search.emissions_completed>search.emission_attempts||
        search.whole_score_attempts>search.emissions_completed||search.whole_scores_completed>search.whole_score_attempts||
        search.improvements>search.whole_scores_completed||search.identity_skipped>1)
      return fail(err,errc::invalid_graph,0,"RS chart optimization returned inconsistent execution counts");
    report.output_normalization=value->metrics().normalization;return true;
  }();
  report.controller=budget_metrics(controller);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return rejected();
  }
  // All chart borrowers and staged candidates have retired. Install only the
  // retained independently whole-verified incumbent and its existing holder.
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=report.retained=true;
  report.status=report.optimization.status;report.stop_error=report.optimization.stop_error;
  err={};reclaim_rs_budgets();return outcome;
}

bool workspace::lookup_rs_fold(const char* name,rs_fold_handle& result,error& err) const noexcept {
  if(!valid_fold_name(name))return fail(err,errc::malformed,0,"invalid RS fold name (identifier, at most 63 bytes)");
  for(uint32_t i=0;i<16;++i)if(objects_[i].occupied()&&!strcmp(objects_[i].name,name)){
    if(!objects_[i].fold)return fail(err,errc::unsupported,0,"workspace object is a graph, not an RS fold");
    result={i,objects_[i].generation,this};return true;
  }
  return fail(err,errc::invalid_graph,0,"unknown workspace RS fold");
}
const rs_fold* workspace::rs_fold_view(rs_fold_handle handle,error& err) const noexcept {
  if(handle.owner!=this||handle.slot>=16||objects_[handle.slot].generation!=handle.generation||!objects_[handle.slot].occupied()){
    fail(err,errc::invalid_graph,0,"invalid, foreign or stale workspace RS fold handle");return nullptr;
  }
  if(!objects_[handle.slot].fold){fail(err,errc::unsupported,0,"graph cannot be borrowed as an RS fold");return nullptr;}
  return objects_[handle.slot].fold;
}
bool workspace::inspect_rs_fold(rs_fold_handle handle,rs_fold_metrics& report,error& err) const noexcept {
  const auto* value=rs_fold_view(handle,err);if(!value)return false;
  report=value->metrics();return true;
}
bool workspace::drop_rs_fold(rs_fold_handle handle,error& err) noexcept {
  if(!rs_fold_view(handle,err))return false;
  auto& object=objects_[handle.slot];
  object.fold->~rs_fold();memory_->deallocate(object.fold);object.fold=nullptr;
  object.private_budget=nullptr;
  object.search_cursor={};
  object.name[0]=0;object.load_number=0;object.kind=object_kind::loaded_dag;
  object.generation=detail::next_graph_generation(object.generation);
  reclaim_rs_budgets();return true;
}
bool workspace::create_rs_fold(const char* destination,object_handle source_handle,rs_limits limits,
    rs_fold_handle& result,resident_rs_fold_report& report,error& err) noexcept {
  return create_rs_fold(destination,source_handle,rs_normalization::lexical_left_comb,limits,result,report,err);
}
bool workspace::create_rs_fold(const char* destination,object_handle source_handle,rs_normalization normalization,rs_limits limits,
    rs_fold_handle& result,resident_rs_fold_report& report,error& err) noexcept {
  report={};report.source=source_handle;report.preparation.normalization=normalization;timer elapsed{report.total_ns};
  if(normalization!=rs_normalization::lexical_left_comb&&normalization!=rs_normalization::input_order_left_comb){
    report.preparation.status=rs_status::unsupported;return fail(err,errc::unsupported,0,"RS fold normalization selector is unsupported");}
  reclaim_rs_budgets();
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=graph_view(source_handle,err);if(!source)return false;
  if(objects_[source_handle.slot].kind!=object_kind::loaded_dag){
    report.preparation.status=rs_status::unsupported;
    return fail(err,errc::unsupported,0,"RS fold creation requires directly loaded original raw observations");
  }
  if(!options_.output_bytes)return fail(err,errc::resource_limit,0,"RS fold needs a positive private output limit");
  if(!checked_add(reserved_bytes(),options_.output_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS fold output reservation overflows");
  if(!admission(options_.output_bytes,false,err))return false;
  memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled at a synchronous boundary");
    }
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->initialize(*source,options,normalization,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold creation cancelled before publication");
    }
    return true;
  }();
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();
    report.output.current_bytes=0;return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::rs_score(rs_fold_handle handle,rs_limits limits,resident_rs_score_report& report,error& err) noexcept {
  report={};report.fold=handle;timer elapsed{report.total_ns};
  reclaim_rs_budgets();
  report.scoring.resolution=rs_resolution::canonical_left_comb;
  report.requested_work=limits.max_work;
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  report.effective_work=limits.max_work;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  report.normalization=source->metrics().normalization;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS fold scoring needs a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS fold query reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.scoring.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS fold scoring cancelled at a synchronous boundary");
    }
    return source->score(limits,report.scoring,err,&query);
  }();
  report.score=budget_metrics(query);report.completed=completed;return completed;
}
bool workspace::share_rs_fold(const char* destination,rs_fold_handle source_handle,rs_fold_handle& result,
    resident_rs_share_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* backing=objects_[source_handle.slot].private_budget;
  if(!backing)return fail(err,errc::invalid_graph,0,"RS source has no backing budget holder");
  report.reserved_bytes=reserved_bytes();
  if(!admission(0,false,err))return false;
  rs_fold* value{};
  const bool shared=[&]() noexcept {
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS share cancelled at a synchronous boundary");
    }
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    if(!value->share_from(*source,err))return false;
    report.shared=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS share cancelled before publication");
    }
    return true;
  }();
  if(!shared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    report.backing=budget_metrics(*backing);report.backing_references=source->reference_count();
    reclaim_rs_budgets();return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=backing;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  report.backing=budget_metrics(*backing);report.backing_references=value->reference_count();return true;
}
memory_budget* workspace::rs_fold_backing_budget(const rs_fold& source,error& err) const noexcept {
  auto* backing=rs_locus_trajectory_detail::access::backing_memory(source);
  bool owned=backing==memory_;
  for(auto* holder=rs_budgets_;holder&&!owned;holder=holder->next)owned=&holder->budget==backing;
  if(!backing||!owned){fail(err,errc::invalid_graph,0,"RS fold has no stable workspace backing provider");return nullptr;}
  return backing;
}
bool workspace::share_rs_part_bank_carrier(const char* destination,rs_part_bank_handle handle,rs_fold_handle& result,
    resident_rs_bank_carrier_report& report,error& err) noexcept {
  report={};report.bank=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  rs_part_bank_stats stats{};if(!inspect_rs_part_bank(handle,stats,err))return false;
  const auto& source=part_bank_->active->carrier;
  auto* backing=rs_fold_backing_budget(source,err);if(!backing)return false;
  report.bank_version=stats.version;report.reserved_bytes=reserved_bytes();
  if(!admission(0,false,err))return false;
  rs_fold* value{};
  const bool shared=[&]() noexcept {
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS BANK carrier sharing cancelled");}
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    if(!value->share_from(source,err))return false;
    report.shared=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;return fail(err,errc::resource_limit,0,"RS BANK carrier sharing cancelled before publication");}
    return true;
  }();
  if(!shared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    report.backing=budget_metrics(*backing);report.backing_references=source.reference_count();
    reclaim_rs_budgets();return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=backing;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  report.backing=budget_metrics(*backing);report.backing_references=value->reference_count();return true;
}
bool workspace::compatible_rs_folds(rs_fold_handle left_handle,rs_fold_handle right_handle,rs_limits limits,
    resident_rs_compat_report& report,error& err) noexcept {
  report={};report.left=left_handle;report.right=right_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.max_work>options_.max_node_site_work)limits.max_work=options_.max_node_site_work;
  const auto* left=rs_fold_view(left_handle,err);if(!left)return false;
  const auto* right=rs_fold_view(right_handle,err);if(!right)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS compatibility needs a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS compatibility reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.comparison.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS compatibility cancelled at a synchronous boundary");
    }
    return left->compatible_with(*right,query,limits,report.comparison,err);
  }();
  report.score=budget_metrics(query);report.completed=completed;return completed;
}
bool workspace::union_rs_folds(const char* destination,rs_fold_handle left_handle,rs_fold_handle right_handle,
    rs_union_limits limits,rs_fold_handle& result,resident_rs_union_report& report,error& err) noexcept {
  report={};report.left=left_handle;report.right=right_handle;timer elapsed{report.total_ns};
  reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* left=rs_fold_view(left_handle,err);if(!left)return false;
  const auto* right=rs_fold_view(right_handle,err);if(!right)return false;
  auto* left_budget=objects_[left_handle.slot].private_budget;
  auto* right_budget=objects_[right_handle.slot].private_budget;
  if(!left_budget||!right_budget)
    return fail(err,errc::invalid_graph,0,"RS union sources need backing budget holders");
  // Compatibility still runs for these candidates. Its successful fast path
  // alone may omit a new output budget and retain the existing left backing.
  const bool same_backing=left->shares_backing(*right);
  const bool fast_candidate=same_backing||
    (left->observations().leaf_count()==1&&right->observations().leaf_count()==1);
  const uint64_t query_bytes=same_backing?0:options_.score_bytes;
  if(!same_backing&&!query_bytes)return fail(err,errc::resource_limit,0,"RS union needs a positive query limit");
  if(!fast_candidate&&!options_.output_bytes)
    return fail(err,errc::resource_limit,0,"RS union needs a positive private output limit");
  uint64_t extra=query_bytes;
  if(!fast_candidate&&!checked_add(extra,options_.output_bytes,extra))
    return fail(err,errc::overflow,0,"RS union output/query reservation overflows");
  if(!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS union aggregate reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{query_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    if(!fast_candidate){
      auto* allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!allocation)return false;
      auto* holder=::new(allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
      rs_budgets_=holder;output=&holder->budget;
    }
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};report.attempted=true;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS union cancelled at a synchronous boundary");
    }
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->union_from(*left,*right,options,query,limits,report.preparation,err))return false;
    if(options_.cancellation.stop_requested()){
      report.cancelled=true;report.preparation.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,0,"RS union cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;return false;
  }
  memory_budget* retained=value->shares_backing(*left)?left_budget:output;
  if(!retained){
    value->~rs_fold();memory_->deallocate(value);reclaim_rs_budgets();
    report.output.current_bytes=0;
    return fail(err,errc::invalid_graph,0,"RS union produced no owned backing budget");
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=retained;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  // An unused provisional output holder is never a published reservation.
  if(retained!=output){
    reclaim_rs_budgets();report.output={};
    if(!checked_add(reserved_bytes(),query_bytes,report.reserved_bytes))
      report.reserved_bytes=__UINT64_MAX__;
  }
  return true;
}
bool workspace::create_rs_part_display(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  return create_rs_part_display_selected(destination,carrier_handle,part_leaves,nullptr,source0_handle,source1_handle,
    left,right,limits,result,report,err);
}
bool workspace::create_rs_part_display(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  return create_rs_part_display_selected(destination,carrier_handle,selector.leaves,&selector.descendant,source0_handle,source1_handle,
    left,right,limits,result,report,err);
}
bool workspace::create_rs_part_display_selected(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const byte_view* descendant,rs_fold_handle source0_handle,rs_fold_handle source1_handle,uint64_t left,uint64_t right,rs_part_family_limits limits,
    rs_fold_handle& result,resident_rs_part_display_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.sources[0]=source0_handle;report.sources[1]=source1_handle;report.part_leaves=part_leaves;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& kernel=limits.kernel;
  if(kernel.work.max_work>options_.max_node_site_work)kernel.work.max_work=options_.max_node_site_work;
  if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
  if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const rs_fold* sources[2]{rs_fold_view(source0_handle,err),nullptr};if(!sources[0])return false;
  sources[1]=rs_fold_view(source1_handle,err);if(!sources[1])return false;
  if(!part_leaves||carrier->metrics().root_union)return fail(err,errc::unsupported,part_leaves,"RS part display requires a positive proper-clade size and fixed carrier");
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  if(!select_part_anchor(*carrier,part_leaves,descendant,kernel,report.anchor_cut,report.work,report.selector_work,report.cancelled,false,err))return false;
  if(!options_.controller_bytes||!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS part display needs positive family/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part display reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget family_memory{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);
    if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    rs_part_family family{};auto construction=limits;construction.kernel.work.max_work=kernel.work.max_work-report.work;
    const bool built=family.initialize(*carrier,report.anchor_cut,sources,2,family_memory,query,construction,report.family_preparation,err);
    if(!checked_add(report.work,report.family_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part construction exceeded the command work cap");
    if(!built)return false;
    auto scoring=kernel;scoring.work.max_work=kernel.work.max_work-report.work;
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool displayed=family.materialize_display(left,right,*value,out,query,scoring,report.display,err);
    if(!checked_add(report.work,report.display.work,report.work))return fail(err,errc::overflow,0,"RS part command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part display exceeded the command work cap");
    if(!displayed)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part display cancelled before publication");
    return true;
  }();
  report.family=budget_metrics(family_memory);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.family_preparation.cancelled||report.display.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.display.completed=report.display.materialized=report.display.verified=false;
    report.display.contextual_total=report.display.score=report.display.ua_score=0;report.display.verification.completed=false;
    report.display.verification.score=report.display.verification.ua_score=0;
    if(err.code==errc::resource_limit){report.display.status=rs_status::incomplete;report.display.cancelled=report.cancelled;}
    if(report.display.verification.prepared)report.display.verification.status=report.display.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const rs_fold_handle sources[]{source0_handle,source1_handle};
  return create_rs_part_joint(destination,carrier_handle,part_leaves,sources,2,family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    rs_fold_handle source0_handle,rs_fold_handle source1_handle,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const rs_fold_handle sources[]{source0_handle,source1_handle};
  return create_rs_part_joint(destination,carrier_handle,selector,sources,2,family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  return create_rs_part_joint_selected(destination,carrier_handle,part_leaves,nullptr,source_handles,source_count,
    family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint(const char* destination,rs_fold_handle carrier_handle,rs_part_anchor_selector selector,
    const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  return create_rs_part_joint_selected(destination,carrier_handle,selector.leaves,&selector.descendant,source_handles,source_count,
    family_limits,limits,result,report,err);
}
bool workspace::create_rs_part_joint_selected(const char* destination,rs_fold_handle carrier_handle,uint64_t part_leaves,
    const byte_view* descendant,const rs_fold_handle* source_handles,size_t source_count,rs_part_family_limits family_limits,rs_part_joint_limits limits,
    rs_fold_handle& result,resident_rs_part_joint_report& report,error& err) noexcept {
  const bool valid_sources=source_handles&&(source_count==2||source_count==3);
  rs_fold_handle source_copy[3]{};
  if(valid_sources)for(size_t i=0;i<source_count;++i)source_copy[i]=source_handles[i];
  report={};report.carrier=carrier_handle;report.source_count=source_count;report.part_leaves=part_leaves;
  if(!valid_sources){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,source_count,"RS part joint requires exactly two or three donor handles");
  }
  for(size_t i=0;i<source_count;++i)report.sources[i]=source_copy[i];
  report.optimization.cache_requested=limits.cache_right;
  report.optimization.bound_early_cut_requested=limits.bound_early_cut;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.cache_right&&!limits.bnb){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS part RIGHT cache requires BnB");
  }
  if(limits.bound_early_cut&&(!limits.bnb||!limits.cache_right)){
    report.optimization.status=rs_status::invalid;
    return fail(err,errc::invalid_graph,0,"RS part early bound cutoff requires cached BnB");
  }
  auto& kernel=limits.kernel;
  if(kernel.work.max_work>options_.max_node_site_work)kernel.work.max_work=options_.max_node_site_work;
  if(kernel.max_classes>options_.max_active_sites)kernel.max_classes=options_.max_active_sites;
  if(kernel.tile_classes>options_.tile_sites)kernel.tile_classes=options_.tile_sites;
  report.max_work=kernel.work.max_work;report.max_classes=kernel.max_classes;report.tile_classes=kernel.tile_classes;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const rs_fold* sources[3]{};
  for(size_t i=0;i<source_count;++i){sources[i]=rs_fold_view(source_copy[i],err);if(!sources[i])return false;}
  if(!part_leaves||carrier->metrics().root_union)return fail(err,errc::unsupported,part_leaves,"RS part joint requires a positive proper-clade size and fixed carrier");
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{kernel.cancellation,request_stop};ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  kernel.cancellation=cancellation.get_token();report.attempted=true;
  if(!select_part_anchor(*carrier,part_leaves,descendant,kernel,report.anchor_cut,report.work,report.selector_work,report.cancelled,true,err))return false;
  if(!options_.controller_bytes||!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS part joint needs positive family/output/query budgets");
  uint64_t extra{};
  if(!checked_add(options_.controller_bytes,options_.output_bytes,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))return fail(err,errc::overflow,0,"RS part joint reservations overflow");
  if(!admission(extra,false,err))return false;
  memory_budget family_memory{options_.controller_bytes},query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  const bool prepared=[&]() noexcept {
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    rs_part_family family{};family_limits.kernel=kernel;family_limits.kernel.work.max_work=kernel.work.max_work-report.work;
    // Both bounded call-local donor counts admit alternative root partitions.
    const bool built=family.initialize_partitioned(*carrier,report.anchor_cut,sources,source_count,
        family_memory,query,family_limits,report.family_preparation,err);
    if(!checked_add(report.work,report.family_preparation.work,report.work))return fail(err,errc::overflow,0,"RS part joint command work overflows");
    if(report.work>kernel.work.max_work)return fail(err,errc::overflow,0,"RS part joint construction exceeded command work cap");
    if(!built)return false;
    if(report.family_preparation.partition_count>4)
      return fail(err,errc::invalid_graph,0,"RS call-local partition snapshot exceeds its donor bound");
    for(uint64_t p=0;p<report.family_preparation.partition_count;++p)
      if(!family.inspect_partition(p,report.partition[p],err))return false;
    limits.kernel.work.max_work=kernel.work.max_work-report.work;
    const load_options out{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const bool optimized=family.optimize(*value,out,query,limits,report.optimization,err);
    if(!checked_add(report.work,report.optimization.work,report.work))return fail(err,errc::overflow,0,"RS part joint command work overflows");
    if(report.work>report.max_work)return fail(err,errc::overflow,0,"RS part joint exceeded command work cap");
    if(!optimized)return false;
    if(cancellation.stop_requested())return fail(err,errc::resource_limit,report.work,"RS part joint cancelled before publication");
    return true;
  }();
  report.family=budget_metrics(family_memory);report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.cancelled||cancellation.stop_requested()||report.family_preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;auto& optimization=report.optimization;
    optimization.completed=optimization.optimal=optimization.verified=optimization.selected_identity=optimization.improved=false;
    optimization.baseline_total=optimization.score=optimization.ua_score=0;optimization.selected_derivation=__UINT64_MAX__;
    optimization.selected_partition=__UINT64_MAX__;optimization.selected_partition_derivation=0;
    optimization.choices[0]=optimization.choices[1]=0;
    optimization.identity_verification.completed=false;optimization.identity_verification.score=optimization.identity_verification.ua_score=0;
    auto& display=optimization.final_display;display.completed=display.materialized=display.verified=false;
    display.contextual_total=display.score=display.ua_score=0;display.verification.completed=false;
    display.verification.score=display.verification.ua_score=0;
    if(err.code==errc::resource_limit){optimization.status=rs_status::incomplete;optimization.cancelled=report.cancelled;}
    if(optimization.identity_verification.prepared)optimization.identity_verification.status=optimization.status;
    display.status=optimization.status;
    if(display.verification.prepared)display.verification.status=optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_spr_descent(const char* destination,rs_fold_handle source_handle,rs_spr_descent_limits limits,
    rs_fold_handle& result,resident_rs_spr_descent_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  auto& sweep=limits.sweep;
  if(sweep.work.max_work>options_.max_node_site_work)sweep.work.max_work=options_.max_node_site_work;
  if(sweep.max_classes>options_.max_active_sites)sweep.max_classes=options_.max_active_sites;
  if(sweep.tile_classes>options_.tile_sites)sweep.tile_classes=options_.tile_sites;
  report.max_work=sweep.work.max_work;report.max_sweeps=limits.max_sweeps;report.max_classes=sweep.max_classes;
  report.tile_classes=sweep.tile_classes;report.max_cuts=sweep.max_cuts;report.max_moves=sweep.max_moves;
  report.reuse_inside=sweep.reuse_inside;report.cut_batch=sweep.cut_batch;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  auto* source_budget=objects_[source_handle.slot].private_budget;
  if(!source_budget)return fail(err,errc::invalid_graph,0,"RS descent source has no backing budget holder");
  if(!options_.output_bytes||!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS descent needs positive output/query limits");
  uint64_t outputs{},extra{};
  if(!checked_mul(options_.output_bytes,2,outputs)||!checked_add(outputs,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS descent two-output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* primary{};memory_budget* alternate{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{sweep.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};sweep.cancellation=cancellation.get_token();
  const bool published=[&]() noexcept {
    report.attempted=true;
    auto* first_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!first_allocation)return false;
    auto* first=::new(first_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=first;primary=&first->budget;
    auto* second_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!second_allocation)return false;
    auto* second=::new(second_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=second;alternate=&second->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options output{.memory=primary,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    const auto outcome=value->spr_descent_from(*source,output,*alternate,query,limits,report.descent,err);
    if(outcome==rs_spr_descent_outcome::unavailable)return false;
    // A late stop preserves the verified carrier; it never revokes a useful
    // retained publication or silently certifies a cancelled plateau.
    if(cancellation.stop_requested()){
      report.descent.outcome=rs_spr_descent_outcome::retained_incomplete;report.descent.status=rs_status::incomplete;
      report.descent.stop=rs_spr_descent_stop::cancelled;report.descent.cancelled=true;
      report.descent.completed=report.descent.plateau=report.descent.no_eligible=false;
      report.descent.stop_error={errc::resource_limit,report.descent.sweeps_attempted,"RS descent cancelled before retained publication"};
    }
    return true;
  }();
  report.query=budget_metrics(query);if(primary)report.output=budget_metrics(*primary);if(alternate)report.alternate=budget_metrics(*alternate);
  report.cancelled=report.descent.cancelled;
  if(!published){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=report.alternate.current_bytes=0;return false;
  }
  auto* actual=report.descent.retained_budget==1?primary:report.descent.retained_budget==2?alternate:source_budget;
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=actual;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;
  // Only empty losers retire. The published topology and direct original
  // observation backing keep their actual registered holders alive.
  reclaim_rs_budgets();return true;
}

bool workspace::create_rs_spr_swept(const char* destination,rs_fold_handle source_handle,rs_spr_limits limits,
    rs_fold_handle& result,resident_rs_spr_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;report.tile_classes=limits.tile_classes;
  report.max_cuts=limits.max_cuts;report.max_moves=limits.max_moves;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS SPR needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||!checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS SPR output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.sweep.status=rs_status::incomplete;report.sweep.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS SPR cancelled before search");
    }
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,.max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->spr_sweep_from(*source,options,query,limits,report.sweep,err))return false;
    if(cancellation.stop_requested()){
      report.sweep.status=rs_status::incomplete;report.sweep.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS SPR cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.sweep.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.sweep.completed=report.sweep.verified=report.sweep.improved=report.sweep.plateau=report.sweep.no_eligible=false;
    report.sweep.score=report.sweep.ua_score=0;report.sweep.selected_cut=report.sweep.selected_target=__UINT64_MAX__;
    report.sweep.verification.completed=false;report.sweep.verification.score=report.sweep.verification.ua_score=0;
    if(report.sweep.verification.prepared)report.sweep.verification.status=report.sweep.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}

bool workspace::create_rs_optimized(const char* destination,rs_fold_handle source_handle,rs_joint_limits limits,
    rs_fold_handle& result,resident_rs_optimize_report& report,error& err) noexcept {
  report={};report.source=source_handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;
  report.tile_classes=limits.tile_classes;report.max_derivations=limits.max_derivations;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* source=rs_fold_view(source_handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS optimization needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS optimization output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget query{options_.score_bytes};memory_budget* output{};rs_fold* value{};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS optimization cancelled at a synchronous boundary");
    }
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    if(!value->optimize_root_from(*source,options,query,limits,report.optimization,err))return false;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS optimization cancelled before publication");
    }
    return true;
  }();
  report.query=budget_metrics(query);if(output)report.output=budget_metrics(*output);
  report.cancelled=report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.optimization.prepared=false;report.optimization.completed=false;
    report.optimization.optimal=false;report.optimization.verified=false;
    report.optimization.score=0;report.optimization.ua_score=0;
    report.optimization.selected_partition=__UINT64_MAX__;report.optimization.selected_derivation=__UINT64_MAX__;
    report.optimization.selected_slots=0;report.optimization.verification.completed=false;
    report.optimization.verification.score=0;report.optimization.verification.ua_score=0;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::create_rs_context_optimized(const char* destination,rs_fold_handle carrier_handle,uint64_t cut,
    rs_fold_handle grammar_handle,uint64_t root_partition,uint64_t root_slot,rs_joint_limits limits,
    rs_fold_handle& result,resident_rs_context_optimize_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.grammar=grammar_handle;
  report.cut=cut;report.root_partition=root_partition;report.root_slot=root_slot;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  report.max_work=limits.work.max_work;report.max_classes=limits.max_classes;
  report.tile_classes=limits.tile_classes;report.max_derivations=limits.max_derivations;
  uint32_t slot{};if(!graph_slot(destination,slot,err))return false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const auto* grammar=rs_fold_view(grammar_handle,err);if(!grammar)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS contextual optimization needs positive output and query limits");
  uint64_t extra{};
  if(!checked_mul(options_.output_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS contextual optimization reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget context_output{options_.output_bytes},query{options_.score_bytes};
  memory_budget* output{};rs_fold* value{};ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  bool prepared=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual optimization cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    const rs_context_limits preparation_limits{.work=limits.work,.max_classes=limits.max_classes,
      .tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
    if(!response.initialize(*carrier,cut,context_output,query,preparation_limits,report.preparation,err))return false;
    if(report.preparation.work>limits.work.max_work)
      return fail(err,errc::resource_limit,report.preparation.work,"RS context preparation exhausted the command work limit");
    auto* budget_allocation=memory_->allocate(sizeof(rs_budget_holder),err);if(!budget_allocation)return false;
    auto* holder=::new(budget_allocation) rs_budget_holder{options_.output_bytes,rs_budgets_};
    rs_budgets_=holder;output=&holder->budget;
    auto* allocation=memory_->allocate(sizeof(rs_fold),err);if(!allocation)return false;
    value=::new(allocation) rs_fold{};
    const load_options options{.memory=output,.storage=options_.storage,.workers=1,
      .max_nodes=options_.max_nodes,.max_edges=options_.max_edges};
    auto analysis_limits=limits;analysis_limits.work.max_work-=report.preparation.work;
    if(!response.optimize_candidate_slot(*grammar,root_partition,root_slot,*value,options,query,
        analysis_limits,report.optimization,err))return false;
    if(cancellation.stop_requested()){
      report.optimization.status=rs_status::incomplete;report.optimization.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual optimization cancelled before publication");
    }
    return true;
  }();
  if(!checked_add(report.preparation.work,report.optimization.work,report.work)){
    prepared=false;report.optimization.status=rs_status::invalid;
    fail(err,errc::overflow,0,"RS contextual optimization work counter overflows");
  }
  report.context_output=budget_metrics(context_output);report.query=budget_metrics(query);
  if(output)report.output=budget_metrics(*output);
  report.cancelled=report.preparation.cancelled||report.optimization.cancelled;
  if(!prepared){
    if(value){value->~rs_fold();memory_->deallocate(value);}
    reclaim_rs_budgets();report.output.current_bytes=0;
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
    report.optimization.prepared=false;report.optimization.completed=false;
    report.optimization.optimal=false;report.optimization.verified=false;
    report.optimization.selected_identity=false;report.optimization.improved=false;
    report.optimization.selected_candidate=__UINT64_MAX__;
    report.optimization.baseline_total=0;report.optimization.score=0;report.optimization.ua_score=0;
    report.optimization.verification.completed=false;
    report.optimization.verification.score=0;report.optimization.verification.ua_score=0;
    if(report.optimization.verification.prepared)report.optimization.verification.status=report.optimization.status;
    return false;
  }
  auto& object=objects_[slot];memcpy(object.name,destination,strlen(destination)+1);
  object.fold=value;object.private_budget=output;object.kind=object_kind::rs_fold;object.load_number=0;
  result={slot,object.generation,this};report.result=result;report.published=true;return true;
}
bool workspace::rs_checkpoint(rs_fold_handle handle,const char* path,rs_checkpoint_limits limits,
    resident_rs_checkpoint_report& report,error& err) noexcept {
  report={};report.source=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_output_bytes>options_.input.max_input_bytes)limits.max_output_bytes=options_.input.max_input_bytes;
  if(limits.max_nodes>options_.max_nodes)limits.max_nodes=options_.max_nodes;
  if(limits.max_edges>options_.max_edges)limits.max_edges=options_.max_edges;
  limits.storage=options_.storage;
  report.max_work=limits.work.max_work;report.max_output_bytes=limits.max_output_bytes;
  report.max_record_bytes=limits.max_record_bytes;report.max_nodes=limits.max_nodes;report.max_edges=limits.max_edges;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!path||!*path||!strcmp(path,"-"))return fail(err,errc::malformed,0,"RS checkpoint requires a nonempty file path");
  size_t length{};while(length<4096&&path[length])++length;
  if(length==4096)return fail(err,errc::resource_limit,0,"RS checkpoint path exceeds4095 bytes");
  if(!options_.working_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS checkpoint needs positive reload and query limits");
  uint64_t extra{};
  if(!checked_mul(options_.working_bytes,2,extra)||!checked_add(extra,options_.score_bytes,extra)||
     !checked_add(extra,native_detail::writer_budget_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS checkpoint four-budget reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget writer{native_detail::writer_budget_bytes},reload_graph{options_.working_bytes};
  memory_budget reload_fold{options_.working_bytes},query{options_.score_bytes};ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();report.attempted=true;
  const rs_checkpoint_budgets budgets{&writer,&reload_graph,&reload_fold,&query};
  const bool completed=source->checkpoint_native(path,budgets,limits,report.checkpoint,err);
  // A native link success is the commit point. Never withdraw a published
  // checkpoint merely because cancellation arrives after that operation.
  report.writer=budget_metrics(writer);report.reload_graph=budget_metrics(reload_graph);
  report.reload_fold=budget_metrics(reload_fold);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.checkpoint.cancelled;return completed;
}
bool workspace::rs_envelopes(rs_fold_handle handle,rs_envelope_limits limits,
    resident_rs_envelopes_report& report,error& err) noexcept {
  report={};report.source=handle;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  limits.retain_rows=false;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!options_.score_bytes)return fail(err,errc::resource_limit,0,"RS envelopes need a positive query limit");
  if(!checked_add(reserved_bytes(),options_.score_bytes,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS envelope query reservation overflows");
  if(!admission(options_.score_bytes,false,err))return false;
  memory_budget query{options_.score_bytes};
  // These zero-allocation registrations forward stop requests, never rows.
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS envelope query cancelled at a synchronous boundary");
    }
    buffer<rs_envelope_row> rows{query,true};
    if(!source->envelopes(query,limits,rows,report.analysis,err))return false;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.completed=false;report.analysis.cancelled=true;
      report.analysis.relaxed_total=0;report.analysis.inside_relaxation=0;report.analysis.reference_closure_adjustment=0;
      return fail(err,errc::resource_limit,0,"RS envelope query cancelled before aggregate publication");
    }
    return true;
  }();
  if(!completed){
    report.analysis.completed=false;report.analysis.relaxed_total=0;
    report.analysis.inside_relaxation=0;report.analysis.reference_closure_adjustment=0;
  }
  report.query=budget_metrics(query);report.completed=completed;report.cancelled=report.analysis.cancelled;
  return completed;
}
bool workspace::rs_context(rs_fold_handle handle,uint64_t cut,rs_context_limits limits,
    resident_rs_context_report& report,error& err) noexcept {
  report={};report.source=handle;report.cut=cut;timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  const auto* source=rs_fold_view(handle,err);if(!source)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS context needs positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS context output/query reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget output{options_.output_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  const bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS context cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    if(!response.initialize(*source,cut,output,query,limits,report.preparation,err))return false;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS context cancelled before aggregate publication");
    }
    return true;
  }();
  if(!completed){
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
  }
  report.output=budget_metrics(output);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.preparation.cancelled;return completed;
}
bool workspace::rs_context_envelopes(rs_fold_handle carrier_handle,uint64_t cut,rs_fold_handle grammar_handle,
    uint64_t root_partition,uint64_t root_slot,rs_envelope_limits limits,
    resident_rs_context_envelopes_report& report,error& err) noexcept {
  report={};report.carrier=carrier_handle;report.grammar=grammar_handle;
  report.cut=cut;report.root_partition=root_partition;report.root_slot=root_slot;
  timer elapsed{report.total_ns};reclaim_rs_budgets();
  if(limits.work.max_work>options_.max_node_site_work)limits.work.max_work=options_.max_node_site_work;
  if(limits.max_classes>options_.max_active_sites)limits.max_classes=options_.max_active_sites;
  if(limits.tile_classes>options_.tile_sites)limits.tile_classes=options_.tile_sites;
  limits.retain_rows=false;
  const auto* carrier=rs_fold_view(carrier_handle,err);if(!carrier)return false;
  const auto* grammar=rs_fold_view(grammar_handle,err);if(!grammar)return false;
  if(!options_.output_bytes||!options_.score_bytes)
    return fail(err,errc::resource_limit,0,"RS contextual envelopes need positive output and query limits");
  uint64_t extra{};
  if(!checked_add(options_.output_bytes,options_.score_bytes,extra)||
     !checked_add(reserved_bytes(),extra,report.reserved_bytes))
    return fail(err,errc::overflow,0,"RS contextual-envelope reservation overflows");
  if(!admission(extra,false,err))return false;
  memory_budget output{options_.output_bytes},query{options_.score_bytes};
  ogi::stop_source cancellation{};
  const auto request_stop=[&]() noexcept {(void)cancellation.request_stop();};
  ogi::stop_callback caller_stop{limits.cancellation,request_stop};
  ogi::stop_callback workspace_stop{options_.cancellation,request_stop};
  limits.cancellation=cancellation.get_token();
  bool completed=[&]() noexcept {
    report.attempted=true;
    if(cancellation.stop_requested()){
      report.preparation.status=rs_status::incomplete;report.preparation.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual envelopes cancelled at a synchronous boundary");
    }
    ::ogi_phylo::rs_context response{};
    const rs_context_limits preparation_limits{.work=limits.work,.max_classes=limits.max_classes,
      .tile_classes=limits.tile_classes,.cancellation=limits.cancellation};
    if(!response.initialize(*carrier,cut,output,query,preparation_limits,report.preparation,err))return false;
    if(report.preparation.work>limits.work.max_work){
      report.analysis.status=rs_status::incomplete;
      return fail(err,errc::resource_limit,report.preparation.work,"RS context preparation exhausted the command work limit");
    }
    auto analysis_limits=limits;analysis_limits.work.max_work-=report.preparation.work;
    buffer<rs_context_envelope_row> rows{query,true};
    if(!response.envelopes_candidate_slot(*grammar,root_partition,root_slot,query,analysis_limits,rows,report.analysis,err))return false;
    if(cancellation.stop_requested()){
      report.analysis.status=rs_status::incomplete;report.analysis.cancelled=true;
      return fail(err,errc::resource_limit,0,"RS contextual envelopes cancelled before aggregate publication");
    }
    return true;
  }();
  if(!checked_add(report.preparation.work,report.analysis.work,report.work)){
    completed=false;report.analysis.status=rs_status::invalid;
    fail(err,errc::overflow,0,"RS contextual-envelope work counter overflows");
  }
  if(!completed){
    report.preparation.prepared=false;report.preparation.baseline_total=0;
    report.preparation.baseline_ua=0;report.preparation.identity_total=0;
    report.analysis.completed=false;report.analysis.contextual_relaxation=0;
    report.analysis.inside_relaxation=0;report.analysis.context_adjustment=0;
  }
  report.output=budget_metrics(output);report.query=budget_metrics(query);
  report.completed=completed;report.cancelled=report.preparation.cancelled||report.analysis.cancelled;
  return completed;
}
} // namespace ogi_phylo::larch3
