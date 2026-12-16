#include "larch3_plateau_regions.hpp"
#include "context_geometry_plan.hpp"
#include "larch3_plateau_owner.hpp"
#include "native_context_checked.hpp"
#include <larch3/dag_fitch_chart.hpp>
#include <larch3/native_witness.hpp>
#include <larch3/sampling.hpp>
#include <larch3/save_native.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/file_path.hpp>
#include <ogi/sort.hpp>

namespace matsen {
namespace {
constexpr uint64_t max_nodes=100000,max_edges=400000,map_work_cap=10000000;
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr size_t target_capacity=64,outcomes_per_target=3;

struct roles {
  memory_budget chart,scratch,raw,baseline,maps,observations,context,query,output,writer,verification;
  explicit roles(uint64_t bytes) noexcept : chart{bytes},scratch{bytes},raw{bytes},
    baseline{bytes},maps{bytes},observations{bytes},context{bytes},query{bytes},
    output{bytes},writer{bytes},verification{bytes} {}
  bool retired(uint64_t& peaks) const noexcept {
    const memory_budget* budgets[]{&chart,&scratch,&raw,&baseline,&maps,
      &observations,&context,&query,&output,&writer,&verification};
    bool empty=true;
    for(const auto* budget:budgets){
      empty=empty&&!budget->current();
      peaks+=budget->peak();
    }
    return empty;
  }
};

load_options native(memory_budget& memory) noexcept {
  return {.memory=&memory,.storage=storage_backend::chain,.workers=1,
          .max_nodes=max_nodes,.max_edges=max_edges};
}

fitch_options assignment_options() noexcept {
  return {.tile_sites=16,.max_active_sites=1000000,.max_node_site_work=1000000000,
    .genome_access=fitch_genome_access::stream_bulk,.emission=fitch_emission::transition_journal,
    .max_journal_entries=10000000};
}

struct outcome_row {
  uint64_t total{},actual_ua{},target{},index{},bytes{};
  native_context_stop stop{};
  bool complete_neighborhood{};
};

bool outcome_path(char (&path)[4096],const char* prefix,const outcome_row& row,error& err) noexcept {
  char target[20],outcome[20];
  const auto target_size=ogi::try_format_decimal_u64_padded(target,sizeof(target),row.target,3);
  const auto outcome_size=ogi::try_format_decimal_u64_padded(outcome,sizeof(outcome),row.index,3);
  if(!target_size||!outcome_size)return fail(err,errc::overflow,row.target,"regional offer ID too long");
  const ogi::string_view parts[]{prefix,".target-",{target,*target_size},
    row.index?".outcome-":".endpoint",{outcome,row.index?*outcome_size:0},".pb"};
  return ogi::try_build_c_string(path,sizeof(path),parts,sizeof(parts)/sizeof(parts[0]))||
    fail(err,errc::overflow,row.target,"regional offer path too long");
}

struct comparison_file {
  char path[4096]{};
  bool owned{};
  ~comparison_file(){if(owned)(void)ogi::io::remove_file(path);}
};

bool same_bytes(const char* left,const char* right,uint64_t max_bytes,bool& same,error& err) noexcept {
  uint8_t x[8192],y[8192];
  return !ogi::io::compare_regular_files(left,right,{x,sizeof(x)},{y,sizeof(y)},max_bytes,same)||
    fail(err,errc::io,0,"cannot compare regional offers for deduplication");
}

struct run {
  const plateau_region_options& options;
  plateau_region_result& result;
  roles& memory;
  ogi::stop_token stop;
  uint64_t retain_bytes{},retain_count{},expected{};
  outcome_row outcomes[target_capacity*outcomes_per_target]{};
  size_t outcomes_count{};

  bool interrupted() const noexcept {
    return stop.stop_requested()||(options.deadline_ns&&clock_ns()>=options.deadline_ns);
  }
  bool joined(error& err) const noexcept {
    return !interrupted()||fail(err,errc::resource_limit,0,"regional phase deadline reached");
  }
  uint64_t remaining() const noexcept {
    return options.aggregate_work ? options.aggregate_work-result.work : __UINT64_MAX__;
  }
  uint64_t grant(uint64_t cap) const noexcept {
    return remaining()<cap?remaining():cap;
  }
  bool available(error& err,uint64_t minimum=1) const noexcept {
    return remaining()>=minimum||fail(err,errc::resource_limit,result.work,"regional aggregate exhausted");
  }
  bool add_work(uint64_t units,error& err) noexcept {
    if(units>remaining())return fail(err,errc::overflow,result.work,"regional subjob exceeded its grant");
    return checked_add(result.work,units,result.work)||
      fail(err,errc::overflow,result.work,"regional work counter overflow");
  }
  bool save(const graph& endpoint,const graph& baseline,outcome_row row,error& err) noexcept {
    uint64_t total{},ua{};
    if(!native_tree_records(endpoint,total,ua,err)||
       !check_native_observations(baseline,endpoint,memory.verification,err))return false;
    if(total!=row.total||ua!=row.actual_ua)
      return fail(err,errc::invalid_graph,row.target,"regional offer differs from checked literal TOTAL/UA");
    if(!row.index&&total==expected){
      ++result.skipped_incumbent_primary;
      return true;
    }
    if(total>expected&&total-expected>options.regret)return true;
    if(outcomes_count==sizeof(outcomes)/sizeof(*outcomes))
      return fail(err,errc::overflow,row.target,"regional offer catalog exceeded its declared capacity");
    char path[4096]{};
    native_save_metrics metrics{};
    if(!outcome_path(path,options.prefix,row,err)||
       !save_native_bounded_atomic(endpoint,path,__UINT64_MAX__,memory.writer,err,metrics))
      return false;
    row.bytes=metrics.bytes_written;
    if(!checked_add(result.retained_bytes,row.bytes,result.retained_bytes))
      return fail(err,errc::overflow,row.target,"regional offer byte accounting overflow");
    outcomes[outcomes_count++]=row;
    return true;
  }
  bool choose_offers(const graph& witness,error& err) noexcept {
    if(!outcomes_count)return true;
    ogi::heap_sort_in_place(outcomes,outcomes+outcomes_count,[](const auto& a,const auto& b){
      if(a.total!=b.total)return a.total<b.total;
      if(a.target!=b.target)return a.target<b.target;
      return a.index<b.index;
    });
    uint64_t witness_bytes{},neutrals{};
    comparison_file comparison;
    const char* incumbent=nullptr;
    for(size_t i=0;i<outcomes_count&&result.offer_count<options.offers;++i){
      const auto& row=outcomes[i];
      if(row.total>=expected&&neutrals>=options.neutrals)continue;
      if(row.total==expected&&!incumbent){
        if(options.witness_path){
          ogi::io::readonly_file_status info{};
          if(ogi::io::inspect_path(options.witness_path,info)||!info.regular||info.negative_size)
            return fail(err,errc::io,0,"regional witness file is unavailable");
          incumbent=options.witness_path;
          witness_bytes=info.bytes;
        }else{
          const ogi::string_view parts[]{options.prefix,".incumbent.pb"};
          if(!ogi::try_build_c_string(comparison.path,sizeof(comparison.path),parts,2))
            return fail(err,errc::overflow,0,"regional incumbent comparison path too long");
          native_save_metrics metrics{};
          if(!save_native_bounded_atomic(witness,comparison.path,__UINT64_MAX__,memory.writer,err,metrics))
            return false;
          comparison.owned=true;
          incumbent=comparison.path;
          witness_bytes=metrics.bytes_written;
        }
      }
      plateau_region_offer offer{};
      if(!outcome_path(offer.path,options.prefix,row,err))return false;
      bool duplicate=false;
      if(row.total==expected&&row.bytes==witness_bytes&&
         !same_bytes(offer.path,incumbent,row.bytes,duplicate,err))return false;
      for(size_t n=0;!duplicate&&n<result.offer_count;++n){
        const auto& kept=result.offers[n];
        if(row.bytes==kept.bytes&&!same_bytes(offer.path,kept.path,row.bytes,duplicate,err))return false;
      }
      if(duplicate)continue;
      offer.total=row.total;offer.actual_ua=row.actual_ua;
      offer.target=row.target;offer.outcome=row.index;offer.bytes=row.bytes;
      offer.stop=row.stop;offer.complete_neighborhood=row.complete_neighborhood;
      result.offers[result.offer_count++]=offer;
      neutrals+=row.total>=expected;
    }
    return true;
  }
};
struct outcome_sink {
  run& phase;
  const graph& baseline;
  uint64_t ordinal{};
  uint64_t last{};
  error failure{};

  static bool receive(void* context,const graph& endpoint,const native_context_outcome& outcome,
      error& err) noexcept {
    auto& sink=*static_cast<outcome_sink*>(context);
    if(outcome.index<=sink.last||outcome.index>=sink.phase.retain_count||
       outcome.score!=outcome.assignment.score||outcome.ua_score!=outcome.assignment.ua_score||
       outcome.score!=outcome.verification.score||outcome.ua_score!=outcome.verification.ua_score)
      fail(err,errc::invalid_graph,outcome.index,"regional secondary lacks a whole-verified outcome slot");
    else if(sink.phase.save(endpoint,sink.baseline,{outcome.score,outcome.ua_score,sink.ordinal,
              outcome.index,0,outcome.stop,outcome.complete_neighborhood},err)){
      sink.last=outcome.index;
      return true;
    }
    sink.failure=err;
    return false;
  }
};

bool search_target(run& phase,const graph& baseline,const dag_witness_tension_row& target,
    uint64_t ordinal,const native_context_boundary* boundary,uint64_t carrier,error& err) noexcept {
  if(!phase.joined(err))return false;
  const auto& options=phase.options;
  auto& memory=phase.memory;
  const bool full=target.subtree_leaves<=50;
  native_context_limits limits{};
  limits.engine=full?native_context_engine::full:native_context_engine::incremental;
  limits.starts=full?options.small_starts:options.large_starts;
  limits.rounds=full?options.full_sweeps:options.inc_phases;
  limits.seed=options.seed;
  limits.sampled_targets=options.sample_destinations;
  limits.max_target_leaves=options.max_leaves;
  limits.max_nodes=max_nodes;
  limits.max_work=limits.max_publication_work=options.max_work;
  limits.max_trials=options.max_trials;
  limits.max_scan_ns=options.scan_ns;
  limits.outcomes={.max_count=phase.retain_count,.max_regret=options.regret,
    .max_bytes=phase.retain_bytes,.max_work=10000000,.max_publication_work=options.max_work};
  if(options.aggregate_work){
    // Four independent counters may run in one joined context search.
    // Grant disjoint maxima. Recycle actual savings at the next target.
    if(!phase.available(err,16))return false;
    const auto left=phase.remaining();
    const auto retain=left/16<limits.outcomes.max_work?left/16:limits.outcomes.max_work;
    const auto publish=phase.grant(options.max_work)/8;
    limits.outcomes.max_work=retain;
    limits.outcomes.max_publication_work=2*publish;
    limits.max_publication_work=publish;
    const auto cap=left-3*publish-retain;
    if(cap<limits.max_work)limits.max_work=cap;
  }
  outcome_sink sink{phase,baseline,ordinal};
  limits.outcome_sink=&outcome_sink::receive;
  limits.outcome_context=&sink;

  graph endpoint;
  native_context_report report{};
  const bool searched=boundary
    ? boundary->search(memory.context,memory.query,endpoint,native(memory.output),
        limits,{},report,err,phase.stop)
    : search_native_context(baseline,target.witness_node,memory.context,memory.query,
        endpoint,native(memory.output),limits,report,err,phase.stop);
  phase.result.attempted_targets+=report.attempted;
  phase.result.completed_targets+=report.completed;
  if(report.outcomes.peak_bytes>phase.result.outcome_peak_bytes)
    phase.result.outcome_peak_bytes=report.outcomes.peak_bytes;
  if(!phase.add_work(report.work,err)||!phase.add_work(report.publication_work,err)||
     !phase.add_work(report.outcomes.work,err)||!phase.add_work(report.outcomes.publication_work,err)||
     !checked_add(phase.result.trials,report.trials,phase.result.trials))
    return err.code!=errc::none?false:fail(err,errc::overflow,ordinal,"regional trial counter overflow");
  if(!searched)return false;
  if(!report.published||!report.whole_verified||report.cancelled||report.target!=carrier||
     report.target_leaves!=target.subtree_leaves||report.engine!=limits.engine||
     report.requested_starts!=limits.starts||report.initial_score!=phase.expected||
     report.initial_score<report.score||report.score!=report.assignment.score||
     report.ua_score!=report.assignment.ua_score||report.score!=report.verification.score||
     report.ua_score!=report.verification.ua_score||report.trials>limits.max_trials||
     report.accepted>limits.max_accepts||report.work>limits.max_work||
     report.publication_work>limits.max_publication_work)
    return fail(err,errc::invalid_graph,ordinal,"regional primary differs from the checked target or allowance");
  if(!phase.save(endpoint,baseline,{report.score,report.ua_score,ordinal,0,0,report.stop,false},err))
    return false;
  if(sink.failure.code!=errc::none){err=sink.failure;return false;}
  return phase.joined(err);
}

bool search_geometry(run& phase,const native_context_detail::checked_context_session& checked,
    const buffer<uint64_t>& fresh_to_raw,const buffer<dag_witness_tension_row>& rows,
    const buffer<uint64_t>& selected,const graph& baseline,error& err) noexcept {
  constexpr size_t capacity=8;
  native_context_boundary_limits limits{.max_nodes=max_nodes,
    .max_target_leaves=phase.options.max_leaves,.max_classes=1000000,.max_work=phase.options.max_work};
  const auto* shared=checked.shared();
  const auto* original=checked.original();
  if(!shared||!original||!shared->is_for(*original))
    return fail(err,errc::invalid_graph,0,"regional geometry lacks the checked original observations");
  for(size_t first=0;first<selected.size();first+=capacity){
    if(!phase.joined(err))return false;
    const auto left=selected.size()-first;
    const auto count=left<capacity?left:capacity;
    native_context_boundary boundaries[capacity];
    native_context_boundary* views[capacity]{};
    native_context_boundary_report exact[capacity]{};
    uint64_t carriers[capacity]{};
    for(size_t i=0;i<count;++i){
      const auto id=rows[size_t(selected[first+i])].witness_node;
      if(id>=fresh_to_raw.size()||fresh_to_raw[size_t(id)]>=original->nodes.size())
        return fail(err,errc::invalid_graph,id,"regional geometry lacks a checked original carrier");
      carriers[i]=fresh_to_raw[size_t(id)];
      views[i]=&boundaries[i];
    }
    if(!phase.available(err))return false;
    limits.max_work=phase.grant(phase.options.max_work);
    native_context_boundary_batch_report batch{};
    const bool ready=native_context_detail::checked_context_access::initialize_batch(*shared,
      carriers,views,count,phase.memory.chart,phase.memory.scratch,limits,
      native_context_preparation_mode::active,{},exact,batch,err,phase.stop);
    if(!phase.add_work(batch.work,err)||!ready)return false;
    if(!batch.completed||batch.prepared!=count||(!batch.projected&&!batch.full_fallback))
      return fail(err,errc::invalid_graph,first,"regional geometry outside batch did not fully prepare");
    for(size_t i=0;i<count;++i){
      const auto ordinal=first+i;
      const auto& row=rows[size_t(selected[ordinal])];
      if(!exact[i].prepared||exact[i].target!=carriers[i]||exact[i].target_leaves!=row.subtree_leaves||
         exact[i].identity_total!=phase.expected)
        return fail(err,errc::invalid_graph,ordinal,"regional geometry boundary differs from the checked cut");
      if(!search_target(phase,baseline,row,ordinal,&boundaries[i],carriers[i],err))return false;
    }
  }
  return true;
}

// Only the freshly reassigned TREE has one record per scored transition.
// Accumulate once, including each clade's incoming edge. A transition in a
// nested cut can steer both cuts. These burdens have no bound semantics.
bool order_targets(run& phase,const graph& baseline,const buffer<context_target>& plan,
    buffer<uint64_t>& selected,error& err) noexcept {
  const auto& guide=phase.options.guide;
  if(!guide.active()||selected.empty())return true;
  const auto n=baseline.nodes.size(),count=selected.size();
  if(count!=plan.size()||count>target_capacity||n>max_nodes||baseline.topological.size()!=n)
    return fail(err,errc::invalid_graph,count,"regional guide needs a complete target plan and TREE");

  // Precharge initialization, reverse traversal, the checked literal TOTAL
  // and a quadratic bound on the at-most-64-target stable insertion sort.
  // If this extra pass would exceed its allowance, use the unmodified plan.
  const uint64_t fixed=3*n+count*(count+3);
  const auto available=phase.grant(phase.options.max_work);
  if(fixed>available||phase.expected>available-fixed)return true;
  if(!phase.add_work(fixed+phase.expected,err))return false;
  buffer<uint64_t> burden{phase.memory.query,true};
  if(!burden.resize(n,err))return false;
  uint64_t visits{};
  for(size_t at=n;at;--at){
    if(!(++visits%1024)&&!phase.joined(err))return false;
    const auto id=baseline.topological[at-1];
    if(id==baseline.root)continue;
    const auto& node=baseline.nodes[id];
    const auto& edge=baseline.edges[baseline.incoming[node.incoming_begin]];
    auto& score=burden[id];
    for(uint64_t j=0;j<edge.mutation_count;++j){
      if(!(++visits%1024)&&!phase.joined(err))return false;
      const auto site=baseline.mutations[edge.mutation_begin+j].position;
      if(!checked_add(score,guide.priority(uint64_t(site)),score))
        return fail(err,errc::overflow,id,"regional mutation priority overflow");
    }
    if(!checked_add(burden[edge.parent],score,burden[edge.parent]))
      return fail(err,errc::overflow,id,"regional subtree priority overflow");
  }
  if(!phase.joined(err))return false;

  // Preserve the planner's coverage prefix and all selected row identities.
  // Keep the original ranking when guidance has no preference.
  uint64_t priority[target_capacity]{};
  for(size_t i=0;i<count;++i){
    const auto& target=plan[i];
    if(target.witness_node>=n||target.tension_row!=selected[i])
      return fail(err,errc::invalid_graph,i,"regional guide lost the selected target identity");
    const auto score=burden[target.witness_node];
    phase.result.guided_targets+=score!=0;
    if(score>phase.result.top_priority)phase.result.top_priority=score;
    size_t j=i;
    while(j&&plan[j-1].origin==target.origin&&priority[j-1]<score){
      priority[j]=priority[j-1];
      selected[j]=selected[j-1];
      --j;
    }
    priority[j]=score;
    selected[j]=target.tension_row;
  }
  for(size_t i=0;i<count;++i)phase.result.moved_targets+=selected[i]!=plan[i].tension_row;
  return true;
}

bool execute(run& phase,const graph& source,const graph& witness,uint64_t expected_ua,error& err) noexcept {
  const auto& options=phase.options;
  auto& memory=phase.memory;
  auto& result=phase.result;
  uint64_t input_total{},input_ua{};
  if(!phase.joined(err))return false;
  result.status=plateau_region_status::basis_unverified;
  if(!source.finalized||expected_ua>phase.expected)
    return fail(err,errc::invalid_graph,0,"regional basis needs a finalized Source and ordinary TREE");
  // Retained optimizer witnesses may carry terminal observation records in
  // addition to scored transitions. Verify their decoded endpoint genomes.
  if(!larch3::plateau::plateau_tree_score(witness,input_total,input_ua,err)||
     !check_native_observations(source,witness,memory.query,err))return false;
  if(input_total!=phase.expected||input_ua!=expected_ua)
    return fail(err,errc::invalid_graph,input_total,"regional input witness differs from checked TOTAL/UA");

  const auto& basis=options.geometry_plan?witness:source;
  dag_fitch_chart chart;
  dag_fitch_chart_metrics charted{};
  const dag_fitch_chart_limits chart_limits{.max_work=phase.grant(options.max_work),
    .max_combinations=1000000,.max_states=1000000,.max_patterns=1000000,
    .max_nodes=max_nodes,.max_edges=max_edges,.cancellation=phase.stop,
    .sparse_profiles=options.sparse_profiles,.adaptive_profiles=options.adaptive_profiles};
  const auto record_chart=[&]() noexcept {
    result.sparse_profiles=charted.sparse_profiles;
    result.adaptive_profiles=charted.adaptive_profiles;
    result.chart_stop=unsigned(charted.stop);
    result.chart_work=charted.work;
  };
  const bool initialized=chart.initialize(basis,basis,memory.chart,memory.scratch,chart_limits,charted,err);
  if(!initialized||!charted.initialized){
    record_chart();
    if(!phase.add_work(charted.work,err)||!initialized)return false;
    return fail(err,errc::resource_limit,0,"regional chart basis did not initialize");
  }
  const bool solved=options.geometry_plan?chart.seed_witness(memory.scratch,charted,err,phase.stop):
    chart.solve(memory.scratch,charted,err,phase.stop);
  record_chart();
  if(!solved||!charted.pattern_descriptors_ready||!charted.witness_available||
     (!options.geometry_plan&&(!charted.completed||!charted.optimal||!charted.relaxation_complete))){
    if(!phase.add_work(charted.work,err)||!solved)return false;
    return fail(err,errc::resource_limit,0,"regional chart basis did not attain its declared scope");
  }
  graph raw;
  buffer<uint64_t> raw_to_source{memory.raw},fresh_to_raw{memory.maps},fresh_to_source{memory.maps};
  dag_fitch_chart_witness_metrics emitted{};
  const bool materialized=chart.materialize_source_witness(raw,native(memory.raw),memory.scratch,
    emitted,err,&raw_to_source,nullptr,phase.stop);
  if(!phase.add_work(charted.work,err)||!phase.add_work(emitted.work,err)||!materialized)return false;
  {
    tree_sampler sampler;
    if(!sampler.initialize(basis,native(memory.scratch),err)||
       !sampler.verify(raw,native(memory.scratch),err))return false;
  }

  if(!phase.available(err))return false;
  native_context_detail::checked_context_session checked;
  const native_context_witness_limits witness_limits{.max_nodes=max_nodes,.max_classes=1000000,
    .max_work=options.max_work};
  if(!checked.initialize_baseline(raw,native(memory.baseline),native(memory.scratch),
        assignment_options(),memory.observations,witness_limits,err,phase.stop))return false;
  const auto& baseline=*checked.canonical();
  if(checked.receipt().assignment.score!=phase.expected||charted.best_score!=phase.expected)
    return fail(err,errc::invalid_graph,charted.best_score,"regional basis did not reproduce the agreed TOTAL");
  uint64_t map_work{};
  if(!check_native_observations(basis,baseline,memory.query,err))return false;
  const bool mapped=compose_native_witness_map(raw,baseline,raw_to_source,memory.maps,fresh_to_raw,fresh_to_source,
       phase.grant(map_work_cap),map_work,err);
  if(!phase.add_work(map_work,err)||!mapped||!phase.available(err))return false;

  context_target_limits plan_limits{.min_leaves=options.min_leaves,.max_leaves=options.max_leaves,
    .max_hot_carriers=options.target_count,.max_targets=options.target_count,
    .coverage_targets=options.target_count/2,.max_witness_nodes=max_nodes};
  plan_limits.max_work=phase.grant(plan_limits.max_work);
  buffer<dag_witness_tension_row> rows{memory.observations};
  buffer<uint64_t> selected{memory.maps};
  buffer<context_target> planned{memory.maps};
  if(options.geometry_plan){
    uint64_t work{};
    const bool formed=native_context_detail::plan_geometry_context_targets(baseline,fresh_to_source,
      plan_limits,native_context_none,memory.query,rows,selected,planned,work,err,phase.stop);
    if(!phase.add_work(work,err)||!formed)return false;
  }else{
    dag_witness_tension_metrics tension{};
    const dag_witness_tension_limits limits{.max_work=phase.grant(options.max_work),.max_source_nodes=max_nodes,
      .max_source_edges=max_edges,.max_witness_nodes=max_nodes,.max_patterns=1000000,.max_rows=max_nodes};
    const bool measured=compute_dag_witness_tension(chart,basis,basis,baseline,fresh_to_source.data(),
      fresh_to_source.size(),phase.expected,memory.query,limits,rows,tension,err,phase.stop);
    if(!phase.add_work(tension.work,err)||!measured)return false;
    if(!tension.completed||!tension.telescoping_verified||!tension.witness_total_verified||
       tension.final_clamped_total!=phase.expected||tension.initial_lower_bound!=charted.relaxed_lower_bound||
       tension.initial_lower_bound>phase.expected||tension.tau_sum!=phase.expected-tension.initial_lower_bound)
      return fail(err,errc::invalid_graph,0,"regional tension did not close the checked chart witness gap");

    if(!phase.available(err))return false;
    plan_limits.max_work=phase.grant(plan_limits.max_work);
    context_target_report plan{};
    const bool formed=plan_context_targets(baseline,rows.data(),rows.size(),memory.query,
      plan_limits,planned,plan,err,phase.stop);
    if(!phase.add_work(plan.work,err)||!formed)return false;
    if(!plan.completed||plan.selected!=planned.size())
      return fail(err,errc::resource_limit,0,"regional tension target plan did not complete");
    for(const auto& target:planned){
      if(target.tension_row>=rows.size()||rows[size_t(target.tension_row)].witness_node!=target.witness_node)
        return fail(err,errc::invalid_graph,target.tension_row,"regional tension plan names a different generation");
      if(!selected.push(target.tension_row,err))return false;
    }
  }
  result.selected=selected.size();
  result.status=plateau_region_status::incomplete;
  chart.reset();
  if(!phase.joined(err)||!order_targets(phase,baseline,planned,selected,err))return false;
  if(options.geometry_plan&&!selected.empty()){
    if(!phase.available(err))return false;
    checked.restrict_shared_work(phase.remaining());
    const bool prepared=checked.prepare_shared(err,phase.stop);
    if(!phase.add_work(checked.receipt().observations.work,err)||!prepared||
       !search_geometry(phase,checked,fresh_to_raw,rows,selected,baseline,err))return false;
  }else for(size_t ordinal=0;ordinal<selected.size();++ordinal){
    const auto& row=rows[size_t(selected[ordinal])];
    if(!search_target(phase,baseline,row,ordinal,nullptr,row.witness_node,err))return false;
  }
  return true;
}
} // namespace

bool plateau_search_regions(const graph& source,const graph& witness,uint64_t expected_total,
    uint64_t expected_ua,const plateau_region_options& options,plateau_region_result& result,
    error& err,ogi::stop_token stop) noexcept {
  const auto began=clock_ns();
  result={};err={};
  if(!options.prefix||!*options.prefix||options.min_leaves<2||options.min_leaves>options.max_leaves||
     options.max_leaves>max_nodes||!options.target_count||options.target_count>target_capacity||
     !options.small_starts||options.small_starts>native_context_max_starts||!options.large_starts||
     options.large_starts>native_context_max_starts||!options.full_sweeps||options.full_sweeps>100000||
     !options.inc_phases||options.inc_phases>100000||!options.sample_destinations||
     options.sample_destinations>100000||options.scan_ns==native_context_none||
     !options.max_work||options.max_work==native_context_none||!options.max_trials||
     options.max_trials==native_context_none||!options.offers||options.offers>plateau_region_offer_capacity||
     options.neutrals>options.offers||options.regret==native_context_none)
    return fail(err,errc::invalid_graph,0,"invalid regional scope or resource allowance");

  const auto retention=options.memory_bytes/32<16*mib?options.memory_bytes/32:16*mib;
  if(options.memory_bytes<32*mib+retention+13*4*mib||retention<mib){
    result.status=plateau_region_status::memory_budget;
    return fail(err,errc::resource_limit,0,"regional memory allowance does not fit minimum roles");
  }
  const auto per_role=(options.memory_bytes-32*mib-retention)/13;
  roles memory{per_role<512*mib?per_role:512*mib};
  const auto requested=1+options.neutrals+uint64_t(options.offers>1);
  run phase{options,result,memory,stop,retention,
    requested<outcomes_per_target?requested:outcomes_per_target,expected_total};
  const bool done=execute(phase,source,witness,expected_ua,err);
  error offer_error{};
  const bool offered=phase.choose_offers(witness,offer_error);
  const bool retired=memory.retired(result.summed_role_peaks);
  result.elapsed_ns=clock_ns()-began;
  if(!retired)return fail(err,errc::invalid_graph,0,"regional private roles did not retire");
  if(!offered){err=offer_error;return false;}
  if(phase.interrupted()&&(err.code==errc::none||err.code==errc::resource_limit||err.code==errc::unsupported)){
    result.status=plateau_region_status::time_budget;
    return fail(err,errc::resource_limit,err.offset,"regional phase deadline reached");
  }
  if(!done)return false;
  result.registered_plan_complete=result.selected==result.attempted_targets;
  if(!result.registered_plan_complete)
    return fail(err,errc::invalid_graph,result.attempted_targets,"registered regional coverage differs from target attempts");
  result.status=result.completed_targets==result.attempted_targets?
    plateau_region_status::complete:plateau_region_status::bounded_targets;
  return true;
}
} // namespace matsen
