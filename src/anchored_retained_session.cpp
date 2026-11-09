#include <ogi_phylo/anchored_retained_session.hpp>
#include <ogi/owned_object_array.hpp>

namespace ogi_phylo {
namespace {
uint64_t add(uint64_t a,uint64_t b) noexcept {return b>__UINT64_MAX__-a?__UINT64_MAX__:a+b;}
anchored_budget_observation observe(const memory_budget& m) noexcept {
  return {m.limit(),m.current(),m.peak(),m.scratch_peak(),m.allocation_count(),m.tracked_copy_bytes()};
}
anchored_graph_observation observe(const graph& g) noexcept {
  return {g.nodes.size(),g.edges.size(),g.mutations.size(),g.alleles.size(),g.pool.metrics.planned_bytes,
    g.pool.metrics.reserved_bytes,g.pool.metrics.metadata_bytes,g.genome_storage.index_bytes(),g.pool.metrics.virtual_bytes};
}
bool fresh(const graph& g) noexcept {
  return !g.memory&&!g.finalized&&!g.nodes.size()&&!g.edges.size()&&!g.mutations.size()&&!g.alleles.size()&&
    !g.strings.size()&&!g.samples.size()&&!g.annotations.size()&&!g.incoming.size()&&!g.outgoing.size()&&!g.topological.size();
}
bool valid_span(const void* pointer,uint64_t count,uint64_t width,uint64_t alignment) noexcept {
  uint64_t bytes{};const auto begin=reinterpret_cast<uintptr_t>(pointer);
  return pointer&&!(begin%alignment)&&checked_mul(count,width,bytes)&&bytes<=__SIZE_MAX__&&bytes<=__UINTPTR_MAX__-begin;
}
anchored_retained_publication_phase publication_phase(sampling_job_status status) noexcept {
  switch(status){
    case sampling_job_status::succeeded:return anchored_retained_publication_phase::succeeded;
    case sampling_job_status::failed:return anchored_retained_publication_phase::failed;
    case sampling_job_status::cancelled:return anchored_retained_publication_phase::cancelled;
    default:return anchored_retained_publication_phase::pending;
  }
}
struct retained_slot {
  memory_budget seed_memory,working_memory,score_memory;
  graph seed{};
  working_tree working{};
  graph projection{},output{};
  anchored_extraction_metrics extraction{};
  genome_work original_work{};
  uint64_t original_score{},original_ua_score{},final_score{},final_ua_score{},rng_state{};
  explicit retained_slot(const anchored_retained_session_options& o) noexcept
    :seed_memory{o.seed_bytes},working_memory{o.working_bytes},score_memory{o.score_bytes}{}
  memory_budget& budget(unsigned phase) noexcept {
    return phase==0?seed_memory:phase==1?working_memory:score_memory;
  }
  const memory_budget& budget(unsigned phase) const noexcept {
    return phase==0?seed_memory:phase==1?working_memory:score_memory;
  }
};
}

struct anchored_retained_session_impl {
  memory_budget& controller;
  const graph& original;
  anchored_retained_session_options options;
  anchored_source source_atlas{};
  memory_budget merge_memory;
  merge_dag merger{};
  sampling_executor executor{};
  // The fixed bank never moves slots containing budgets borrowed by workers.
  error slot_allocation_error{};
  ogi::owned_object_array<retained_slot> slots;
  size_t last_count{},last_publication_count{},record_count{};
  size_t group{};
  buffer<uint64_t> roots;
  buffer<anchor_handle> handles;
  buffer<retained_spr_job> searches;
  buffer<working_fitch_job> publications;
  buffer<retained_spr_trial> logs;
  buffer<anchored_retained_session_job_record> records;
  buffer<anchored_retained_session_wave_record> waves;
  anchored_retained_session_metrics observations{};
  bool ready{},failed{},finished{};

  anchored_retained_session_impl(memory_budget& m,const graph& source,const anchored_retained_session_options& o) noexcept
    :controller{m},original{source},options{o},merge_memory{o.merge_bytes},roots{m},handles{m},searches{m},
      publications{m},logs{m},records{m},waves{m}{options.graphs.memory=&controller;observations.generation=o.generation;}
  anchored_retained_session_impl(const anchored_retained_session_impl&)=delete;
  anchored_retained_session_impl& operator=(const anchored_retained_session_impl&)=delete;
  anchored_retained_session_impl(anchored_retained_session_impl&&)=delete;
  anchored_retained_session_impl& operator=(anchored_retained_session_impl&&)=delete;
  ~anchored_retained_session_impl(){
    executor.stop();
    slots.reset();
  }
  bool prepare_slots(size_t count,error& err) noexcept {
    slot_allocation_error={};
    const ogi::byte_callback_allocator provider{this,
      [](void* context,size_t bytes) noexcept -> void* {
        auto& self=*static_cast<anchored_retained_session_impl*>(context);
        return self.controller.allocate(bytes,self.slot_allocation_error);
      },[](void* context,void* allocation) noexcept {
        static_cast<anchored_retained_session_impl*>(context)->controller.deallocate(allocation);
      }};
    const auto allocated=slots.try_allocate(count,provider);
    if(!allocated) {
      if(slot_allocation_error.code!=errc::none){err=slot_allocation_error;return false;}
      return fail(err,allocated.error()==ogi::resource_errc::arithmetic_overflow?errc::overflow:errc::resource_limit,
        0,"anchored retained slot span cannot be prepared");
    }
    for(size_t i=0;i<count;++i)if(!slots.try_emplace_back(options))
      return fail(err,errc::invalid_graph,i,"anchored retained slot prefix exceeds prepared storage");
    return true;
  }
  uint64_t external_current() const noexcept {return original.memory==&controller?0:original.memory->current();}
  uint64_t live() const noexcept {
    uint64_t n=add(add(controller.current(),external_current()),merge_memory.current());
    for(size_t i=0;i<slots.size();++i)for(unsigned p=0;p<3;++p)n=add(n,slots[i].budget(p).current());
    return n;
  }
  uint64_t virtual_live() const noexcept {
    uint64_t n=add(add(original.pool.metrics.virtual_bytes,merger.metrics.virtual_bytes),executor.metrics().virtual_bytes);
    for(size_t i=0;i<slots.size();++i){const auto& s=slots[i];
      n=add(n,add(s.seed.pool.metrics.virtual_bytes,add(s.working.metrics.virtual_bytes,
        add(s.projection.pool.metrics.virtual_bytes,s.output.pool.metrics.virtual_bytes))));}
    return n;
  }
  uint64_t retained_index() const noexcept {
    uint64_t n=add(source_atlas.metrics().index_bytes,add(original.genome_storage.index_bytes(),merger.metrics.index_bytes));
    for(size_t i=0;i<slots.size();++i){const auto& s=slots[i];n=add(n,add(s.working.metrics.working_index_bytes,
      add(s.seed.genome_storage.index_bytes(),add(s.projection.genome_storage.index_bytes(),s.output.genome_storage.index_bytes()))));}
    return n;
  }
  bool quotas(uint64_t& n,error& err) const noexcept {
    uint64_t per_slot{};
    return (checked_add(options.seed_bytes,options.working_bytes,per_slot)&&
      checked_add(per_slot,options.score_bytes,per_slot)&&checked_mul(options.width,per_slot,n))||
      fail(err,errc::overflow,0,"anchored retained private quota overflow");
  }
  load_options local_options(memory_budget& memory) const noexcept {
    auto result=options.graphs;result.memory=&memory;
    // Scope is explicit: graphs caps apply to original source/cumulative merger,
    // these caps to independent private clades. Multiplication was preflighted.
    result.max_nodes=options.max_nodes;result.max_edges=options.max_nodes*4;
    return result;
  }
  bool admission(error& err,uint64_t extra=0) noexcept {
    uint64_t n{},private_quotas{};
    if(!quotas(private_quotas,err))return false;
    if(!checked_add(controller.current(),external_current(),n)||!checked_add(n,private_quotas,n)||
        !checked_add(n,options.merge_bytes,n)||!checked_add(n,extra,n))
      return fail(err,errc::overflow,0,"anchored retained complete admission overflow");
    if(n>options.batch.aggregate_owned_bytes)
      return fail(err,errc::resource_limit,0,"anchored retained complete quotas exceed aggregate cap");
    if(n>observations.aggregate_admission_bytes)observations.aggregate_admission_bytes=n;
    return true;
  }
  bool atlas_workspace(uint64_t& workspace,error& err) const noexcept {
    const auto n=original.nodes.size(),e=original.edges.size();
    if(!n||original.root>=n||e!=n-1||original.incoming.size()!=e||original.outgoing.size()!=e||
        original.topological.size()!=n||original.nodes[original.root].outgoing_count!=1)
      return fail(err,errc::unsupported,0,"anchored retained source needs an ordinary eligible tree");
    for(uint64_t id=0;id<n;++id){const auto& node=original.nodes[id];
      if(node.incoming_count!=(id==original.root?0:1)||node.outgoing_begin>e||node.outgoing_count>e-node.outgoing_begin||
          node.incoming_begin>e||node.incoming_count>e-node.incoming_begin||(id!=original.root&&node.outgoing_count==1))
        return fail(err,errc::unsupported,id,"anchored retained source has non-tree adjacency");
      for(uint64_t k=0;k<node.outgoing_count;++k){const auto edge=original.outgoing[node.outgoing_begin+k];
        if(edge>=e||original.edges[edge].parent!=id||original.edges[edge].clade!=k)
          return fail(err,errc::unsupported,id,"anchored retained source has alternatives or invalid adjacency");}
      for(uint64_t k=0;k<node.incoming_count;++k){const auto edge=original.incoming[node.incoming_begin+k];
        if(edge>=e||original.edges[edge].child!=id)
          return fail(err,errc::unsupported,id,"anchored retained source incoming adjacency is invalid");}
    }
    uint64_t maximum_mutations{},mutation_bytes{};
    for(uint64_t i=0;i<e;++i)if(original.edges[i].mutation_count>maximum_mutations)maximum_mutations=original.edges[i].mutation_count;
    // Same conservative TREE-validation/atlas setup envelope as anchored_session:
    // tree validation, mutation-write growth, leaf IDs, four atlas indexes+DFS.
    return (checked_mul(n,40,workspace)&&checked_add(workspace,e,workspace)&&
      checked_mul(maximum_mutations,32,mutation_bytes)&&checked_add(workspace,mutation_bytes,workspace)&&
      checked_add(workspace,4096,workspace))||fail(err,errc::overflow,0,"anchored retained atlas workspace overflow");
  }
  bool observe_original(retained_slot& s,error& err) noexcept {
    const auto& store=s.working.source()->genome_storage;
    for(uint64_t i=0;i<s.working.edge_slots();++i)if(s.working.edge_at(i).active){const auto& edge=s.working.edge_at(i);
      genome_difference_cursor cursor{};genome_difference item{};
      if(!store.begin_difference(s.working.node_at(edge.parent).genome,s.working.node_at(edge.child).genome,cursor,err))return false;
      while(store.next_difference(cursor,item,&s.original_work))
        if(!checked_add(s.original_score,1,s.original_score)||
            (edge.parent==s.working.root()&&!checked_add(s.original_ua_score,1,s.original_ua_score)))
          return fail(err,errc::overflow,i,"anchored retained original assignment score overflow");
    }
    return true;
  }
  // Private budgets belong to physical slots, not trajectories. Destroying only
  // their owners keeps allocation/copy counters and independent peaks honest
  // across replacement, without summing peaks of nonoverlapping groups.
  bool retire_group(error& err) noexcept {
    for(size_t i=0;i<slots.size();++i){auto& s=slots[i];const auto seed=observe(s.seed);const auto& work=s.working.metrics;
      auto acquired=[&](uint64_t planned,uint64_t reserved,uint64_t metadata,uint64_t index,uint64_t virt) noexcept {
        observations.acquired_planned_bytes=add(observations.acquired_planned_bytes,planned);
        observations.acquired_reserved_bytes=add(observations.acquired_reserved_bytes,reserved);
        observations.acquired_metadata_bytes=add(observations.acquired_metadata_bytes,metadata);
        observations.acquired_index_bytes=add(observations.acquired_index_bytes,index);
        observations.acquired_virtual_bytes=add(observations.acquired_virtual_bytes,virt);};
      acquired(seed.planned_bytes,seed.reserved_bytes,seed.metadata_bytes,seed.index_bytes,seed.virtual_bytes);
      acquired(work.planned_bytes,work.reserved_bytes,work.metadata_bytes,work.working_index_bytes,work.virtual_bytes);
      observations.acquired_working_index_bytes=add(observations.acquired_working_index_bytes,work.working_index_bytes);
      if(s.working.usable()){++observations.retired_working_owners;--observations.live_working_owners;}
      s.working.~working_tree();::new(static_cast<void*>(&s.working))working_tree{};
      s.seed.~graph();::new(static_cast<void*>(&s.seed))graph{};
      s.extraction={};s.original_work={};s.original_score=s.original_ua_score=s.final_score=s.final_ua_score=s.rng_state=0;
    }
    for(size_t i=0;i<slots.size();++i)if(slots[i].seed_memory.current()||slots[i].working_memory.current())
      return fail(err,errc::invalid_graph,i,"retired anchored group retains private owner charges");
    return true;
  }
  bool prepare_group(error& err) noexcept {
    uint64_t capacity{};
    if(!checked_mul(options.waves,options.operation.trials,capacity))return fail(err,errc::overflow,0,"anchored retained slot capacity overflow");
    for(size_t i=0;i<slots.size();++i){auto& s=slots[i];const auto& handle=handles[group*slots.size()+i];
      auto seed_options=local_options(s.seed_memory),work_options=local_options(s.working_memory);
      seed_options.root_boundary=work_options.root_boundary=source_atlas.boundary(handle);
      if(options.batch.cancellation.stop_requested())return fail(err,errc::unsupported,i,"anchored retained cancelled before slot preparation");
      if(options.initialization==anchored_working_initialization::owned){
        if(!source_atlas.extract(handle,s.seed,seed_options,s.extraction,err)||
            !s.working.initialize(s.seed,work_options,err,{capacity}))return false;
      }else if(!s.working.initialize(handle,work_options,err,{capacity}))return false;
      ++observations.initialized_trajectories;++observations.live_working_owners;
      if(observations.live_working_owners>observations.peak_live_working_owners)
        observations.peak_live_working_owners=observations.live_working_owners;
      if(!observe_original(s,err))return false;
    }
    return true;
  }
  bool prepare(error& err) noexcept {
    uint64_t total{},steps{},root_count{},trial_count{},slot_bytes{},planned{},private_quotas{},workspace{},checkpoints{},occurrences{};
    sampling_executor_plan runtime_plan{};
    if(!checked_mul(options.groups,options.waves,steps)||!checked_mul(options.groups,options.width,root_count)||
        !checked_mul(options.width,steps,total)||!checked_mul(total,options.operation.trials,trial_count)||
        !checked_mul(options.waves/options.publication_stride+uint64_t(options.waves%options.publication_stride!=0),
          root_count,checkpoints)||!checked_add(checkpoints,1,occurrences)||
        trial_count>__SIZE_MAX__||!checked_mul(options.width,sizeof(retained_slot),slot_bytes)||
        !checked_add(slot_bytes,alignof(retained_slot)-1,slot_bytes)||slot_bytes>__SIZE_MAX__||
        !checked_add(controller.current(),external_current(),planned)||!quotas(private_quotas,err)||
        !sampling_executor::requirements(size_t(options.width),options.batch,runtime_plan,err))
      return err.code!=errc::none?false:fail(err,errc::overflow,0,"anchored retained complete journal plan overflow");
    observations.planned_publications=checkpoints;
    auto charge=[&](uint64_t count,uint64_t width) noexcept {uint64_t bytes{};
      return checked_mul(count,width,bytes)&&checked_add(bytes,16,bytes)&&checked_add(planned,bytes,planned);};
    if(!charge(1,slot_bytes)||!charge(root_count,sizeof(uint64_t))||!charge(root_count,sizeof(anchor_handle))||
        !charge(options.width,sizeof(retained_spr_job))||!charge(options.width,sizeof(working_fitch_job))||
        !charge(trial_count,sizeof(retained_spr_trial))||!charge(total,sizeof(anchored_retained_session_job_record))||
        !charge(steps,sizeof(anchored_retained_session_wave_record))||
        !checked_add(planned,runtime_plan.owned_bytes,planned)||!checked_add(planned,private_quotas,planned)||
        !checked_add(planned,options.merge_bytes,planned))
      return fail(err,errc::overflow,0,"anchored retained metadata/quota plan overflow");
    if(planned>options.batch.aggregate_owned_bytes)
      return fail(err,errc::resource_limit,0,"anchored retained permanent journals exceed aggregate cap");
    if(planned>observations.aggregate_admission_bytes)observations.aggregate_admission_bytes=planned;
    if(!atlas_workspace(workspace,err)||!checked_add(planned,workspace,planned))
      return err.code!=errc::none?false:fail(err,errc::overflow,0,"anchored retained atlas admission overflow");
    if(planned>options.batch.aggregate_owned_bytes)
      return fail(err,errc::resource_limit,0,"anchored retained atlas setup exceeds aggregate cap");
    if(planned>observations.aggregate_admission_bytes)observations.aggregate_admission_bytes=planned;
    if(options.batch.cancellation.stop_requested())
      return fail(err,errc::unsupported,0,"anchored retained cancelled before source preparation");
    if(!roots.resize(size_t(root_count),err))return false;
    memcpy(roots.data(),options.roots,roots.size()*sizeof(uint64_t));controller.note_copy(roots.size()*sizeof(uint64_t));
    options.roots=nullptr;options.root_count=0;
    if(!prepare_slots(size_t(options.width),err))return false;
    if(!handles.resize(roots.size(),err)||!searches.resize(size_t(options.width),err)||!publications.resize(size_t(options.width),err)||
        !logs.resize(size_t(trial_count),err)||!records.resize(size_t(total),err)||!waves.resize(size_t(steps),err))return false;
    auto stage=clock_ns();
    if(!source_atlas.initialize(original,options.generation,options.graphs,err))return false;
    observations.source_prepare_ns=clock_ns()-stage;
    // Resolve every root before irreversible initial source ingestion.
    for(size_t i=0;i<handles.size();++i){
      if(!source_atlas.prepare_anchor(roots[i],handles[i],err))return false;
      uint64_t nodes{};
      if(!checked_add(source_atlas.subtree_nodes(roots[i]),1,nodes))return fail(err,errc::overflow,i,"anchored retained local node count overflow");
      if(nodes>options.max_nodes||source_atlas.subtree_leaves(roots[i])>options.max_leaves)
        return fail(err,errc::resource_limit,i,"anchored retained anchor exceeds local node/leaf caps");
    }
    if(!admission(err,runtime_plan.owned_bytes))return false;
    if(options.batch.cancellation.stop_requested())return fail(err,errc::unsupported,0,"anchored retained cancelled before merger preparation");
    auto merge_options=options.graphs;merge_options.memory=&merge_memory;stage=clock_ns();
    if(!merger.initialize(merge_options,err)||!merger.bind_source(source_atlas,err))return false;
    for(size_t i=0;i<handles.size();++i)if(!merger.prepare_anchor(roots[i],handles[i],err))return false;
    observations.merger_prepare_ns=clock_ns()-stage;
    stage=clock_ns();if(!prepare_group(err))return false;
    observations.slot_prepare_ns=clock_ns()-stage;
    auto runtime_options=options.batch;runtime_options.aggregate_owned_bytes-=options.merge_bytes;stage=clock_ns();
    if(!admission(err,runtime_plan.owned_bytes)||!executor.initialize(size_t(options.width),runtime_options,err))return false;
    observations.executor_prepare_ns=clock_ns()-stage;observations.runtime=executor.metrics();
    if(!admission(err))return false;
    observations.acquired_planned_bytes=add(original.pool.metrics.planned_bytes,observations.runtime.planned_bytes);
    observations.acquired_reserved_bytes=add(original.pool.metrics.reserved_bytes,observations.runtime.reserved_bytes);
    observations.acquired_metadata_bytes=add(original.pool.metrics.metadata_bytes,observations.runtime.metadata_bytes);
    observations.acquired_virtual_bytes=add(original.pool.metrics.virtual_bytes,observations.runtime.virtual_bytes);
    observations.acquired_index_bytes=add(original.genome_storage.index_bytes(),source_atlas.metrics().index_bytes);
    observations.runtime_virtual_bytes=observations.runtime.virtual_bytes;
    observations.virtual_peak_upper_bound_bytes=virtual_live();ready=true;return true;
  }
  void capture(size_t wave,const uint64_t* allocations,const uint64_t* copies) noexcept {
    auto& wr=waves[wave];
    for(size_t i=0;i<last_count;++i){const auto& s=slots[i];const auto& j=searches[i];const auto& p=publications[i];auto& h=records[wr.job_begin+i];
      h.search_status=j.status;
      if(h.publication_requested){h.publication_status=p.status;h.publication_phase=publication_phase(p.status);}
      h.status=j.status!=sampling_job_status::succeeded||!h.publication_requested?j.status:p.status;
      const auto problem=j.status!=sampling_job_status::succeeded||!h.publication_requested?j.problem:p.problem;
      h.problem={problem.code,problem.offset};
      h.original_score=s.original_score;h.original_ua_score=s.original_ua_score;
      h.initial_rng_state=j.initial_rng_state;h.final_rng_state=j.final_rng_state;
      h.initial_node_slots=j.initial_node_slots;h.initial_edge_slots=j.initial_edge_slots;
      h.final_score=j.final_score;h.final_ua_score=j.final_ua_score;h.initial=j.initial;
      h.completed_trials=j.completed_trials;h.accepted=j.accepted;h.ties=j.ties;h.worse=j.worse;h.query_count=j.query_count;h.exhausted=j.exhausted;
      h.compact=p.compact;h.reassignment=p.reassignment;h.validation=p.validation;h.working=s.working.metrics;
      h.trial_pending=s.working.trial_pending();
      h.search_initial_score_ns=j.initial_score_ns;h.search_trials_ns=j.trials_ns;h.search_validation_ns=j.validation_ns;
      h.search_allocation_delta=j.allocation_delta;h.search_copy_delta=j.copy_delta;
      h.publication_snapshot_ns=p.snapshot_ns;h.publication_verification_ns=p.verification_ns;
      h.publication_initialize_ns=p.initialize_ns;h.publication_score_ns=p.score_ns;
      h.publication_allocation_delta=p.allocation_delta;h.publication_copy_delta=p.copy_delta;
      h.graphs[0]=observe(s.seed);h.graphs[1]=observe(s.projection);h.graphs[2]=observe(s.output);
      h.trajectory_ns=j.total_ns;h.publication_ns=p.total_ns;h.total_ns=add(j.total_ns,p.total_ns);
      for(unsigned phase=0;phase<3;++phase){h.budgets[phase]=observe(s.budget(phase));
        h.allocation_delta[phase]=h.budgets[phase].allocations-allocations[i*3+phase];
        h.copy_delta[phase]=h.budgets[phase].copies-copies[i*3+phase];}
      // Only newly acquired disposable graphs accumulate each wave. Persistent
      // source/runtime/seed/working/merger geometry is visited once in metrics.
      for(unsigned g=1;g<3;++g){const auto& value=h.graphs[g];
        observations.acquired_planned_bytes=add(observations.acquired_planned_bytes,value.planned_bytes);
        observations.acquired_reserved_bytes=add(observations.acquired_reserved_bytes,value.reserved_bytes);
        observations.acquired_metadata_bytes=add(observations.acquired_metadata_bytes,value.metadata_bytes);
        observations.acquired_virtual_bytes=add(observations.acquired_virtual_bytes,value.virtual_bytes);
        observations.acquired_index_bytes=add(observations.acquired_index_bytes,value.index_bytes);}
      ++observations.evaluated_jobs;
      if(h.status==sampling_job_status::succeeded)++observations.succeeded;
      else if(h.status==sampling_job_status::failed)++observations.failed;
      else if(h.status==sampling_job_status::cancelled)++observations.cancelled;
      observations.completed_trials=add(observations.completed_trials,j.completed_trials);
      observations.accepted=add(observations.accepted,j.accepted);observations.ties=add(observations.ties,j.ties);
      observations.worse=add(observations.worse,j.worse);observations.query_count=add(observations.query_count,j.query_count);
      observations.exhausted=add(observations.exhausted,j.exhausted);
    }
  }
};

anchored_retained_session::~anchored_retained_session(){if(impl_){impl_->~anchored_retained_session_impl();memory_->deallocate(impl_);}}
bool anchored_retained_session::initialize(const graph& source,const anchored_retained_session_options& o,error& err) noexcept {
  err={};const auto started=clock_ns();uint64_t total{},steps{},root_count{},last{},planned{},private_quotas{},per_slot{},capacity{},local_edges{};
  if(!checked_mul(o.groups,o.width,root_count)||!checked_mul(o.groups,o.waves,steps))
    return fail(err,errc::overflow,0,"anchored retained group plan overflow");
  if(impl_||!source.memory||!source.finalized||!source.nodes.size()||!o.batch.memory||source.memory==o.batch.memory||
      (o.graphs.memory&&o.graphs.memory!=o.batch.memory)||!o.waves||o.waves>64||!o.width||o.width>64||
      !o.groups||o.groups>64||o.root_count!=root_count||!valid_span(o.roots,o.root_count,sizeof(uint64_t),alignof(uint64_t))||
      !o.seed_bytes||!o.working_bytes||!o.score_bytes||!o.merge_bytes||!o.algorithm.tile_sites||!o.max_nodes||!o.max_leaves||
      !o.operation.trials||o.operation.trials>64||!o.operation.attempts||!o.publication_stride||
      (o.operation.rng_start!=retained_spr_rng_start::keyed&&o.operation.rng_start!=retained_spr_rng_start::continued)||
      (o.initialization!=anchored_working_initialization::owned&&o.initialization!=anchored_working_initialization::borrowed)||
      (o.leaf_access!=working_fitch_leaf_access::point&&o.leaf_access!=working_fitch_leaf_access::stream)||
      !o.graphs.workers||o.graphs.workers>256||o.graphs.root_boundary.storage||o.graphs.root_boundary.genome.id||
      o.graphs.root_boundary.genome.count||(o.graphs.storage!=storage_backend::chain&&o.graphs.storage!=storage_backend::cdra)||
      (o.graphs.genomes!=genome_mode::copied&&o.graphs.genomes!=genome_mode::shared)||
      !o.batch.workers||o.batch.workers>64||!o.batch.aggregate_owned_bytes||!o.batch.worker_stack_bytes||
      o.batch.worker_stack_bytes>__SIZE_MAX__||!o.batch.maximum_frame_bytes||o.batch.maximum_frame_bytes>__SIZE_MAX__)
    return fail(err,errc::invalid_graph,0,"invalid anchored retained session source or plan");
  if(!checked_mul(steps,o.width,total)||total>4096||!checked_add(o.event_start,total-1,last)||
      !checked_add(o.trajectory_start,root_count-1,last)||!checked_mul(o.waves,o.operation.trials,capacity)||!checked_mul(o.max_nodes,4,local_edges)||
      !checked_add(o.seed_bytes,o.working_bytes,per_slot)||!checked_add(per_slot,o.score_bytes,per_slot)||
      !checked_mul(o.width,per_slot,private_quotas)||
      !checked_add(o.batch.memory->current(),source.memory==o.batch.memory?0:source.memory->current(),planned)||
      !checked_add(planned,sizeof(anchored_retained_session_impl)+16,planned)||
      !checked_add(planned,private_quotas,planned)||!checked_add(planned,o.merge_bytes,planned))
    return fail(err,errc::overflow,0,"anchored retained identities, capacity or quotas overflow");
  if(planned>o.batch.aggregate_owned_bytes)return fail(err,errc::resource_limit,0,"anchored retained initial quota exceeds aggregate cap");
  memory_=o.batch.memory;auto* allocation=memory_->allocate(sizeof(anchored_retained_session_impl),err);if(!allocation)return false;
  impl_=::new(allocation)anchored_retained_session_impl{*memory_,source,o};
  const bool ok=impl_->prepare(err);impl_->observations.initialize_ns=clock_ns()-started;if(!ok)impl_->failed=true;return ok;
}
bool anchored_retained_session::run_wave(error& err) noexcept {
  err={};
  if(!impl_||!impl_->ready||impl_->failed||impl_->finished)
    return fail(err,errc::invalid_graph,0,"anchored retained session is unprepared, finished or terminal");
  auto& s=*impl_;const auto wave=size_t(s.observations.attempted_waves);
  if(wave>=s.waves.size())return fail(err,errc::invalid_graph,wave,"all bounded anchored retained waves already ran");
  const auto group=wave/size_t(s.options.waves),trajectory_wave=wave%size_t(s.options.waves);
  const bool checkpoint=(trajectory_wave+1)%s.options.publication_stride==0||trajectory_wave+1==s.options.waves;
  // This phase preflight does not retire last-wave consumers or mutate history.
  for(size_t i=0;i<s.slots.size();++i){const auto& w=s.slots[i].working;
    if(!w.usable()||w.trial_pending())return fail(err,errc::invalid_graph,i,"anchored retained incumbent is unusable or pending");
    if(w.live_node_count()>s.options.max_nodes||w.live_edge_count()>s.options.max_nodes*4)
      return fail(err,errc::resource_limit,i,"anchored retained incumbent exceeds graph limits");}
  if(!s.admission(err))return false;
  const auto started=clock_ns();++s.observations.attempted_waves;auto& wr=s.waves[wave];
  wr.wave=wave;wr.group=group;wr.trajectory_wave=trajectory_wave;wr.job_begin=s.record_count;wr.publication_requested=checkpoint;
  wr.merge_graphs_before=wr.merge_graphs_after=s.merger.metrics.graphs_added;
  auto finish_failure=[&]() noexcept {s.failed=true;wr.problem={err.code,err.offset};wr.total_ns=clock_ns()-started;
    wr.merge_graphs_after=s.merger.metrics.graphs_added;wr.owned_live_bytes=s.live();wr.retained_virtual_bytes=s.virtual_live();
    wr.aggregate_admission_bytes=s.observations.aggregate_admission_bytes;
    if(wr.retained_virtual_bytes>s.observations.virtual_peak_upper_bound_bytes)s.observations.virtual_peak_upper_bound_bytes=wr.retained_virtual_bytes;
    return false;};
  uint64_t allocations[192]{},copies[192]{};
  for(size_t i=0;i<s.slots.size();++i)for(unsigned p=0;p<3;++p){
    allocations[i*3+p]=s.slots[i].budget(p).allocation_count();copies[i*3+p]=s.slots[i].budget(p).tracked_copy_bytes();}
  const auto retiring=clock_ns();s.last_count=s.last_publication_count=0;
  for(size_t i=0;i<s.slots.size();++i){auto& slot=s.slots[i];
    slot.output.~graph();::new(static_cast<void*>(&slot.output))graph{};
    slot.projection.~graph();::new(static_cast<void*>(&slot.projection))graph{};
    if(slot.score_memory.current()){fail(err,errc::invalid_graph,i,"retired anchored publication retains score charges");return finish_failure();}}
  wr.retirement_ns=clock_ns()-retiring;s.observations.retirement_ns=add(s.observations.retirement_ns,wr.retirement_ns);
  if(group!=s.group){
    auto stage=clock_ns();const bool retired=s.retire_group(err);
    wr.group_retirement_ns=clock_ns()-stage;
    s.observations.group_retirement_ns=add(s.observations.group_retirement_ns,wr.group_retirement_ns);
    if(!retired)return finish_failure();
    s.group=group;s.observations.current_group=group;
    stage=clock_ns();const bool prepared=s.prepare_group(err);wr.group_prepare_ns=clock_ns()-stage;
    s.observations.group_prepare_ns=add(s.observations.group_prepare_ns,wr.group_prepare_ns);
    if(!prepared)return finish_failure();
  }
  for(size_t i=0;i<s.slots.size();++i){auto& slot=s.slots[i];const auto event=s.options.event_start+wave*s.options.width+i;
    const auto trajectory=s.options.trajectory_start+group*s.options.width+i;const auto trial_begin=(wave*s.slots.size()+i)*size_t(s.options.operation.trials);
    auto scoring=s.local_options(slot.score_memory);scoring.root_boundary=slot.working.boundary();
    auto operation=s.options.operation;
    if(trajectory_wave){operation.rng_start=retained_spr_rng_start::continued;operation.rng_state=slot.rng_state;}
    s.searches[i]={.id=trajectory,.working=&slot.working,.memory=&slot.score_memory,.options=scoring,.algorithm=s.options.algorithm,
      .operation=operation,.mode=retained_spr_mode::direct,.leaf_access=s.options.leaf_access,
      .trials=s.logs.data()+trial_begin,.trial_capacity=size_t(s.options.operation.trials)};
    s.publications[i]={};
    if(checkpoint)s.publications[i]={.id=event,.input=&slot.working,.memory=&slot.score_memory,.options=scoring,.algorithm=s.options.algorithm,
      .mode=working_fitch_mode::compact_snapshot,.projection=&slot.projection,.output=&slot.output};
    auto& h=s.records[wr.job_begin+i];const auto& a=s.handles[group*s.slots.size()+i];
    h.wave=wave;h.id=event;h.trajectory_id=trajectory;h.source_node=a.source_node();h.source_parent=a.source_parent();
    h.group=group;h.trajectory_wave=trajectory_wave;h.physical_slot=i;
    h.publication_requested=checkpoint;
    if(checkpoint)h.publication_phase=anchored_retained_publication_phase::pending;
    h.source_edge=a.source_edge();h.generation=a.generation();h.preorder_begin=a.preorder_begin();h.preorder_end=a.preorder_end();
    h.trial_begin=trial_begin;h.trial_capacity=s.options.operation.trials;h.prior_score=slot.final_score;h.prior_ua_score=slot.final_ua_score;
  }
  wr.job_count=s.slots.size();s.last_count=s.slots.size();s.record_count+=s.slots.size();
  s.last_publication_count=checkpoint?s.slots.size():0;
  if(checkpoint)s.observations.requested_publications+=s.slots.size();
  else s.observations.skipped_publications+=s.slots.size();
  auto stage=clock_ns();const bool searched=s.executor.run_retained_spr(s.searches.data(),s.searches.size(),wr.search,err);
  wr.dispatch_ns=clock_ns()-stage;s.observations.dispatch_ns=add(s.observations.dispatch_ns,wr.dispatch_ns);
  bool consistent=searched;
  if(searched)for(size_t i=0;i<s.slots.size();++i){const auto& j=s.searches[i];const auto& slot=s.slots[i];
    if((!trajectory_wave&&j.initial.score>slot.original_score)||(trajectory_wave&&(j.initial.score!=slot.final_score||j.initial.ua_score!=slot.final_ua_score))){
      auto& bad=s.searches[i];bad.status=sampling_job_status::failed;
      fail(bad.problem,errc::invalid_graph,bad.id,"anchored retained initial minimum changed across waves");
      if(consistent)err=bad.problem;
      consistent=false;}}
  bool publication_ok=!checkpoint;
  if(consistent&&!s.options.batch.cancellation.stop_requested()){
    if(checkpoint){
      stage=clock_ns();publication_ok=s.executor.run_working_fitch(s.publications.data(),s.publications.size(),wr.publication,err);
      wr.publication_ns=clock_ns()-stage;s.observations.publication_ns=add(s.observations.publication_ns,wr.publication_ns);
      if(publication_ok)for(size_t i=0;i<s.slots.size();++i){const auto& j=s.searches[i];auto& p=s.publications[i];
        if(p.score!=j.final_score||p.ua_score!=j.final_ua_score){p.status=sampling_job_status::failed;
          fail(p.problem,errc::invalid_graph,p.id,"anchored retained publication disagrees with chosen minimum");
          if(publication_ok)err=p.problem;
          publication_ok=false;}}
    }
  }else if(consistent){publication_ok=false;fail(err,errc::unsupported,wave,"anchored retained cancelled before wave completion");}
  // A requested phase that did not run is cancelled, never a successful job.
  // A non-checkpoint has no publication phase and is not cancelled by fiction.
  if(checkpoint&&!publication_ok)for(auto& p:s.publications)if(p.status==sampling_job_status::pending){
    p.status=sampling_job_status::cancelled;p.problem=err;}
  s.capture(wave,allocations,copies);
  if(!consistent||!publication_ok)return finish_failure();
  if(s.options.batch.cancellation.stop_requested()){
    fail(err,errc::unsupported,wave,"anchored retained cancelled before committing wave");return finish_failure();}
  for(size_t i=0;i<s.slots.size();++i){auto& slot=s.slots[i];const auto& j=s.searches[i];
    slot.final_score=j.final_score;slot.final_ua_score=j.final_ua_score;slot.rng_state=j.final_rng_state;
    if(checkpoint){s.records[wr.job_begin+i].publication_eligible=true;++s.observations.publication_eligible;}}
  // Join/drain and cancellation fence precede the first irreversible add. Do
  // not interrupt a serial committed prefix or invent rollback after failure.
  stage=clock_ns();bool committed=true;
  for(size_t i=0;checkpoint&&i<s.slots.size();++i){auto& h=s.records[wr.job_begin+i];
    if(!s.merger.add_anchored(s.handles[group*s.slots.size()+i],s.slots[i].output,err)){committed=false;break;}
    h.committed=true;++wr.committed;++s.observations.committed;
    if(h.final_score<h.original_score)++s.observations.published_better;
    else if(h.final_score==h.original_score)++s.observations.published_equal;else ++s.observations.published_worse;}
  if(checkpoint){wr.commit_ns=clock_ns()-stage;s.observations.commit_ns=add(s.observations.commit_ns,wr.commit_ns);}
  if(!committed)return finish_failure();
  wr.completed=true;++s.observations.completed_waves;wr.merge_graphs_after=s.merger.metrics.graphs_added;
  wr.owned_live_bytes=s.live();wr.retained_virtual_bytes=s.virtual_live();wr.aggregate_admission_bytes=s.observations.aggregate_admission_bytes;
  wr.total_ns=clock_ns()-started;
  if(wr.retained_virtual_bytes>s.observations.virtual_peak_upper_bound_bytes)s.observations.virtual_peak_upper_bound_bytes=wr.retained_virtual_bytes;
  return true;
}

const graph* anchored_retained_session::source() const noexcept{return impl_?&impl_->original:nullptr;}
const anchored_source* anchored_retained_session::atlas() const noexcept{return impl_&&impl_->ready?&impl_->source_atlas:nullptr;}
const anchor_handle* anchored_retained_session::anchors(size_t& n) const noexcept{n=impl_&&impl_->ready?impl_->handles.size():0;return n?impl_->handles.data():nullptr;}
uint64_t anchored_retained_session::current_group() const noexcept{return impl_?impl_->group:0;}
uint64_t anchored_retained_session::slot_trajectory(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?
  impl_->options.trajectory_start+impl_->group*impl_->options.width+i:spr_no_id;}
const anchor_handle* anchored_retained_session::active_anchor(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?
  impl_->handles.data()+impl_->group*impl_->slots.size()+i:nullptr;}
const working_tree* anchored_retained_session::working(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?&impl_->slots[i].working:nullptr;}
const graph* anchored_retained_session::seed(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?&impl_->slots[i].seed:nullptr;}
const graph* anchored_retained_session::projection(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?&impl_->slots[i].projection:nullptr;}
const graph* anchored_retained_session::output(size_t i) const noexcept{return impl_&&impl_->ready&&i<impl_->slots.size()?&impl_->slots[i].output:nullptr;}
const retained_spr_job* anchored_retained_session::last_search(size_t& n) const noexcept{n=impl_?impl_->last_count:0;return n?impl_->searches.data():nullptr;}
const working_fitch_job* anchored_retained_session::last_publication(size_t& n) const noexcept{n=impl_?impl_->last_publication_count:0;return n?impl_->publications.data():nullptr;}
const anchored_retained_session_wave_record* anchored_retained_session::wave_journal(size_t& n) const noexcept{n=impl_?size_t(impl_->observations.attempted_waves):0;return n?impl_->waves.data():nullptr;}
const anchored_retained_session_job_record* anchored_retained_session::job_journal(size_t& n) const noexcept{n=impl_?impl_->record_count:0;return n?impl_->records.data():nullptr;}
const retained_spr_trial* anchored_retained_session::trials(size_t& n) const noexcept{n=impl_?impl_->logs.size():0;return n?impl_->logs.data():nullptr;}
anchored_retained_session_metrics anchored_retained_session::metrics() const noexcept {
  if(!impl_)return {};
  const auto& s=*impl_;auto out=s.observations;
  auto account=[&](const memory_budget& m) noexcept {out.owned_live_bytes=add(out.owned_live_bytes,m.current());
    out.owned_peak_upper_bound_bytes=add(out.owned_peak_upper_bound_bytes,m.peak());
    out.scratch_peak_upper_bound_bytes=add(out.scratch_peak_upper_bound_bytes,m.scratch_peak());
    out.allocation_count=add(out.allocation_count,m.allocation_count());out.tracked_copy_bytes=add(out.tracked_copy_bytes,m.tracked_copy_bytes());};
  auto geometry=[&](uint64_t planned,uint64_t reserved,uint64_t metadata,uint64_t index,uint64_t virt) noexcept {
    out.acquired_planned_bytes=add(out.acquired_planned_bytes,planned);out.acquired_reserved_bytes=add(out.acquired_reserved_bytes,reserved);
    out.acquired_metadata_bytes=add(out.acquired_metadata_bytes,metadata);out.acquired_index_bytes=add(out.acquired_index_bytes,index);
    out.acquired_virtual_bytes=add(out.acquired_virtual_bytes,virt);};
  account(s.controller);if(s.original.memory!=&s.controller)account(*s.original.memory);account(s.merge_memory);
  for(size_t i=0;i<s.slots.size();++i){const auto& slot=s.slots[i];for(unsigned p=0;p<3;++p)account(slot.budget(p));
    const auto seed=observe(slot.seed);geometry(seed.planned_bytes,seed.reserved_bytes,seed.metadata_bytes,seed.index_bytes,seed.virtual_bytes);
    const auto& work=slot.working.metrics;geometry(work.planned_bytes,work.reserved_bytes,work.metadata_bytes,work.working_index_bytes,work.virtual_bytes);
    out.acquired_working_index_bytes=add(out.acquired_working_index_bytes,work.working_index_bytes);}
  geometry(s.merger.metrics.planned_bytes,s.merger.metrics.reserved_bytes,s.merger.metrics.metadata_bytes,s.merger.metrics.index_bytes,s.merger.metrics.virtual_bytes);
  out.retained_virtual_bytes=s.virtual_live();out.retained_index_bytes=s.retained_index();out.merge_budget=observe(s.merge_memory);
  return out;
}
anchored_budget_observation anchored_retained_session::graph_budget(size_t slot,unsigned phase) const noexcept{
  return impl_&&slot<impl_->slots.size()&&phase<3?observe(impl_->slots[slot].budget(phase)):anchored_budget_observation{};
}
const merge_metrics& anchored_retained_session::merge_observations() const noexcept{static const merge_metrics empty{};return impl_?impl_->merger.metrics:empty;}
const merge_dag* anchored_retained_session::merge_owner() const noexcept{return impl_&&impl_->ready?&impl_->merger:nullptr;}
bool anchored_retained_session::terminal() const noexcept{return !impl_||impl_->failed||impl_->finished;}
bool anchored_retained_session::snapshot_merged(graph& destination,const load_options& o,error& err) const noexcept{
  err={};if(!impl_||!impl_->ready||impl_->failed||impl_->finished||!impl_->observations.completed_waves||
      impl_->observations.completed_waves!=impl_->observations.attempted_waves)
    return fail(err,errc::invalid_graph,0,"anchored retained final snapshot requires a fully successful wave prefix");
  auto& s=*impl_;if(s.options.batch.cancellation.stop_requested()){
    s.failed=true;return fail(err,errc::unsupported,0,"anchored retained cancelled before final snapshot");}
  auto* m=o.memory;bool aliases=!m||m==&s.controller||m==s.original.memory||m==&s.merge_memory||&destination==&s.original;
  for(size_t i=0;i<s.slots.size();++i){const auto& slot=s.slots[i];for(unsigned p=0;p<3;++p)aliases=aliases||m==&slot.budget(p);
    aliases=aliases||&destination==&slot.seed||&destination==&slot.projection||&destination==&slot.output;}
  if(aliases||m->current()||!fresh(destination))return fail(err,errc::invalid_graph,0,"anchored retained final graph/budget must be fresh and independent");
  uint64_t admission{};if(!checked_add(s.live(),m->limit(),admission))return fail(err,errc::overflow,0,"anchored retained final output admission overflow");
  if(admission>s.options.batch.aggregate_owned_bytes)return fail(err,errc::resource_limit,0,"anchored retained final output quota exceeds aggregate cap");
  if(admission>s.observations.aggregate_admission_bytes)s.observations.aggregate_admission_bytes=admission;
  auto stage=clock_ns();const bool snapped=s.merger.snapshot(destination,o,err);s.observations.final_snapshot_ns=clock_ns()-stage;
  if(!snapped){s.failed=true;return false;}stage=clock_ns();const bool valid=validate_semantics(destination,o,err);
  s.observations.final_validation_ns=clock_ns()-stage;if(!valid){s.failed=true;return false;}s.finished=true;return true;
}

} // namespace ogi_phylo
