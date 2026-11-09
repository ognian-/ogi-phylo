#include "u334_owner_bank_fixture.hpp"

using namespace u334_test;
namespace {
int failures{};
uint64_t prefix_failures{},bank_frontiers{},normalization_failures{},joined_failures{},spr_moves{},spr_constraints{};
void check(bool yes,int line){if(!yes){printf("U334 owner-bank assertion %d failed\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t anchored_roots[]{2,3,2,3};
constexpr uint64_t retained_roots[]{2,9,1,2};

scored_spr_session_options scored_options(memory_budget& c){
  return {.graphs={.storage=storage_backend::chain,.genomes=genome_mode::shared,.force_hash_collisions=true},
    .batch={.memory=&c,.workers=4,.aggregate_owned_bytes=512*mib},
    .rounds=3,.candidates=4,.seed=1,.max_attempts=8,.job_bytes=8*mib,.merge_bytes=32*mib};
}
anchored_session_options anchor_options(memory_budget& c){
  return {.graphs={.storage=storage_backend::chain,.genomes=genome_mode::shared,.force_hash_collisions=true},
    .batch={.memory=&c,.workers=4,.aggregate_owned_bytes=512*mib},
    .roots=anchored_roots,.root_count=4,.waves=3,.width=4,.job_start=17,.generation=81,
    .max_attempts=8,.job_bytes=8*mib,.merge_bytes=32*mib};
}
sampling_session_options sample_options(memory_budget& c){
  return {.graphs={.storage=storage_backend::chain,.genomes=genome_mode::copied,.force_hash_collisions=true},
    .batch={.memory=&c,.workers=4,.aggregate_owned_bytes=256*mib},
    .waves=3,.width=4,.start=37,.seed=1979,.job_bytes=16*mib};
}
anchored_retained_session_options retained_options(memory_budget& c){
  return {.graphs={.storage=storage_backend::chain,.genomes=genome_mode::shared,.force_hash_collisions=true},
    .algorithm={.tile_sites=2},.batch={.memory=&c,.workers=4,.aggregate_owned_bytes=512*mib},
    .roots=retained_roots,.root_count=4,.waves=3,.width=4,.trajectory_start=12,.event_start=80,.generation=17,
    .seed_bytes=8*mib,.working_bytes=8*mib,.score_bytes=8*mib,.merge_bytes=32*mib};
}

// The original error and this function's stack frame expire before all public
// consumers and destruction. A facade may retain only stable session context.
template<class S,class O>
__attribute__((noinline)) bool initialize_expired_error(S& s,const graph& g,const O& o,error& result){
  error ephemeral{};const bool ok=s.initialize(g,o,ephemeral);result=ephemeral;return ok;
}
__attribute__((noinline)) void overwrite_stack(){
  volatile unsigned char bytes[2048]{};
  for(size_t i=0;i<sizeof(bytes);++i)bytes[i]=static_cast<unsigned char>(i*37u);
}

// Root's measured current pimpl sizes and unchanged slot sizes are geometry,
// not numerical output oracles. Each charge includes the existing 16-byte
// memory_budget header. Fixed positive widths must retain every bank request.
template<class S,class Factory>
void prefix_frontiers(const graph& source,Factory factory,const uint64_t* stages,size_t count,
                      size_t bank_stage,size_t second_bank=none,size_t root_stage=none){
  uint64_t preceding{};
  for(size_t stage=0;stage<count;++stage){
    CHECK(stages[stage]>0);const uint64_t limit=preceding+stages[stage]-1;
    memory_budget control{limit+47};error err{};void* sentinel=control.allocate(31,err);
    CHECK(sentinel&&control.current()==47);const auto initial_allocations=control.allocation_count();
    {
      S session{};auto o=factory(control);
      CHECK(!initialize_expired_error(session,source,o,err));overwrite_stack();
      CHECK(err.code==errc::resource_limit&&err.offset==0);
      CHECK(err.message&&!strcmp(err.message,"owned-memory budget exceeded"));
      CHECK(control.current()==47+preceding&&control.peak()==47+preceding);
      CHECK(control.allocation_count()==initial_allocations+stage);
      const uint64_t copied=root_stage!=none&&stage>root_stage?stages[root_stage]-16:0;
      CHECK(control.tracked_copy_bytes()==copied);
      ++prefix_failures;
      if(stage==bank_stage+1||(second_bank!=none&&stage==second_bank+1)){CHECK(preceding>stages[0]);++bank_frontiers;}
    }
    CHECK(control.current()==47&&!control.scratch_current());
    control.deallocate(sentinel);CHECK(!control.current());preceding+=stages[stage];
  }
}
void exact_bank_and_journal_refusals(){
  memory_budget sm{32*mib};graph scored{},anchored{},sampled{},retained{};error err{};
  CHECK(session_test::make_session_fixture(scored,{.memory=&sm},err));
  CHECK(anchored_fixture(anchored,{.memory=&sm},err));
  CHECK(sampling_test::fixture(sampled,{.memory=&sm},err,true));
  CHECK(retained_fixture(retained,{.memory=&sm},err));
  fitch_test::frozen a{scored},b{anchored},c{sampled},d{retained};
  const uint64_t scored_stages[]{3624+16,5*4360+7+16,4*4360+7+16,
    4*sizeof(scored_spr_job)+16,3*4*8*sizeof(scored_spr_proposal)+16,
    3*4*sizeof(scored_spr_candidate_record)+16,3*sizeof(scored_spr_round_record)+16};
  const uint64_t anchored_stages[]{3016+16,4*sizeof(uint64_t)+16,16*4360+7+16,
    4*sizeof(anchor_handle)+16,4*sizeof(anchored_job)+16,3*4*8*sizeof(scored_spr_proposal)+16,
    4*8*sizeof(scored_spr_pair)+16,3*4*sizeof(anchored_session_job_record)+16,
    3*sizeof(anchored_session_wave_record)+16};
  const uint64_t sample_stages[]{1040+16,4*6376+7+16,4*sizeof(sampling_job)+16,
    3*4*sizeof(sampling_session_job_record)+16,3*sizeof(sampling_session_wave_record)+16};
  const uint64_t retained_stages[]{3456+16,4*sizeof(uint64_t)+16,4*13840+7+16,
    4*sizeof(anchor_handle)+16,4*sizeof(retained_spr_job)+16,4*sizeof(working_fitch_job)+16,
    3*4*8*sizeof(retained_spr_trial)+16,3*4*sizeof(anchored_retained_session_job_record)+16,
    3*sizeof(anchored_retained_session_wave_record)+16};
  prefix_frontiers<scored_spr_session>(scored,scored_options,scored_stages,7,1,2);
  prefix_frontiers<anchored_session>(anchored,anchor_options,anchored_stages,9,2,none,1);
  prefix_frontiers<sampling_session>(sampled,sample_options,sample_stages,5,1);
  prefix_frontiers<anchored_retained_session>(retained,retained_options,retained_stages,9,2,none,1);
  // Both graph banks and every permanent journal really exist before a
  // private normalizer allocation is refused; no fewer-lane fallback exists.
  memory_budget control{32*mib};
  {
    scored_spr_session s{};auto o=scored_options(control);o.job_bytes=1;
    CHECK(!initialize_expired_error(s,scored,o,err));overwrite_stack();
    uint64_t exact{};for(auto charge:scored_stages)exact+=charge;
    CHECK(err.code==errc::resource_limit&&control.current()==exact&&control.allocation_count()==7);
    CHECK(!s.incumbent()&&s.terminal()&&!s.metrics().completed_rounds);
    for(size_t i=0;i<5;++i)CHECK(!s.output_budget(i).current);
    for(size_t i=0;i<4;++i)CHECK(!s.work_budget(i).current);
    ++normalization_failures;
  }
  CHECK(!control.current()&&!control.scratch_current());
  CHECK(a.unchanged(scored)&&b.unchanged(anchored)&&c.unchanged(sampled)&&d.unchanged(retained));
}

void scored_specs(scored_spr_session_candidate* out,const scored_spr_pair& pair){
  for(size_t s=0;s<4;++s)out[s]={.id=3-s,.prescribed=&pair,.prescribed_count=1};
}
void scored_composition(){
  memory_budget sm{32*mib},control{32*mib},fm{32*mib};graph final{};error err{};
  {
    graph source{};CHECK(session_test::make_session_fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
    {
      scored_spr_session s{};auto o=scored_options(control);
      CHECK(initialize_expired_error(s,source,o,err));overwrite_stack();
      CHECK(s.score()==6&&s.generation()==0&&s.incumbent()!=&source);
      const graph* snapshots[4]{};memory_budget* work_memory[4]{};
      scored_spr_candidate_record saved[12]{};const scored_spr_candidate_record* stable_history{};
      for(size_t round=0;round<3;++round){
        const auto* prior=s.incumbent();fitch_test::frozen prior_bytes{*prior};
        scored_spr_session_candidate specs[4]{};scored_specs(specs,session_test::promotion_pairs[round]);
        CHECK(s.run_round(err,specs,4));size_t n{};const auto* jobs=s.last_round(n);CHECK(jobs&&n==4);
        CHECK(s.last_round_source()==prior&&prior_bytes.unchanged(*prior));
        for(size_t slot=0;jobs&&slot<4;++slot){const auto& j=jobs[slot];
          CHECK(j.id==3-slot&&j.incumbent==prior&&j.status==scored_spr_status::scored);
          CHECK(j.metrics.reassignment.score==session_test::candidate_scores[round]);
          CHECK(session_test::session_exact_output(*prior,j,err));
          CHECK(j.metrics.initial_state==scored_spr_test::seed(scored_spr_test::seed(1,round),j.id));
          CHECK(j.metrics.initial_state==j.metrics.final_state);
          if(round)CHECK(j.snapshot==snapshots[slot]&&j.options.snapshot.memory==work_memory[slot]);
          snapshots[slot]=j.snapshot;work_memory[slot]=j.options.snapshot.memory;
          CHECK(j.snapshot->memory==work_memory[slot]&&j.output->memory==j.options.output.memory);
          CHECK(work_memory[slot]!=j.options.output.memory&&work_memory[slot]!=&control&&work_memory[slot]!=&sm);
        }
        const auto* rows=s.round_journal(n);CHECK(rows&&n==round+1);
        if(rows){const auto& r=rows[round];CHECK(r.completed&&r.promoted==(round<2));
          CHECK(r.score_before==session_test::incumbent_scores[round]&&r.score_after==session_test::incumbent_scores[round+1]);
          CHECK(r.merge_graphs_after==1+(round<2?round+1:2));
          if(round<2)CHECK(r.selection.slot==3&&r.selection.id==0);}
        const auto* history=s.candidate_journal(n);CHECK(history&&n==(round+1)*4);
        if(history){if(round)CHECK(history==stable_history&&!memcmp(saved,history,round*4*sizeof(*history)));
          stable_history=history;for(size_t i=0;i<4;++i){const auto& h=history[round*4+i];
            CHECK(h.round==round&&h.source_score==session_test::incumbent_scores[round]&&h.proposal_capacity==8);}
          memcpy(saved,history,n*sizeof(*history));}
        const auto m=s.metrics();uint64_t live=sm.current()+control.current()+m.merge_budget.current;
        uint64_t copies=sm.tracked_copy_bytes()+control.tracked_copy_bytes()+m.merge_budget.copies;
        uint64_t allocations=sm.allocation_count()+control.allocation_count()+m.merge_budget.allocations;
        for(size_t i=0;i<5;++i){const auto v=s.output_budget(i);live+=v.current;copies+=v.copies;allocations+=v.allocations;}
        for(size_t i=0;i<4;++i){const auto v=s.work_budget(i);live+=v.current;copies+=v.copies;allocations+=v.allocations;}
        CHECK(m.owned_live_bytes==live&&m.tracked_copy_bytes==copies&&m.allocation_count==allocations);
        CHECK(m.normalization.score==6&&m.normalization.dp_passes==2&&m.completed_rounds==round+1);
        CHECK(frozen.unchanged(source));
      }
      CHECK(s.score()==4&&s.generation()==2&&s.merge_observations().graphs_added==3);
      CHECK(s.snapshot_merged(final,{.memory=&fm},err)&&validate_semantics(final,{.memory=&fm},err));
    }
    CHECK(!control.current()&&!control.scratch_current()&&frozen.unchanged(source));
  }
  CHECK(!sm.current()&&final.finalized&&validate_semantics(final,{.memory=&fm},err));
  uint64_t leaves{};for(uint64_t n=0;n<final.nodes.size();++n)if(final.nodes[n].kind==node_kind::leaf){
    ++leaves;const auto name=final.nodes[n].compat_sample;CHECK(name.size==2&&final.strings[name.offset]=='x');
    const auto id=final.strings[name.offset+1]-'0';CHECK(id>=0&&id<3);
    constexpr int32_t states[3][3]{{1,0,0},{1,1,1},{0,1,1}};
    if(id>=0&&id<3)for(int32_t p=1;p<=3;++p)CHECK(fitch_test::base(final,n,p)==states[id][p-1]);
  }CHECK(leaves==3);
}

void anchored_composition(){
  memory_budget sm{32*mib},control{64*mib},om{32*mib},fm{32*mib};graph final{};error err{};
  {
    graph source{};CHECK(anchored_fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
    merge_dag ordinary{};load_options mo{.memory=&om,.force_hash_collisions=true};
    CHECK(ordinary.initialize(mo,err)&&ordinary.add(source,err));
    {
      anchored_session s{};auto o=anchor_options(control);uint64_t caller_roots[4]{2,3,2,3};o.roots=caller_roots;
      CHECK(initialize_expired_error(s,source,o,err));overwrite_stack();for(auto& r:caller_roots)r=0;
      CHECK(s.source()==&source&&s.atlas());const auto initial_allocations=control.allocation_count(),initial_live=control.current();
      const graph* owners[16]{};memory_budget* budgets[16]{};anchored_session_job_record saved[12]{};
      for(size_t wave=0;wave<3;++wave){
        constexpr scored_spr_pair improvement{4,7};anchored_session_candidate specs[4]{};
        for(auto& spec:specs)spec={&improvement,1};CHECK(s.run_wave(err,specs,4));
        size_t n{};const auto* jobs=s.last_wave(n);CHECK(jobs&&n==4);
        for(size_t slot=0;jobs&&slot<4;++slot){const auto& j=jobs[slot];
          CHECK(j.id==17+wave*4+slot&&j.status==anchored_job_status::succeeded&&j.improved&&j.selected);
          CHECK(j.original_score==(slot%2?4u:8u)&&j.normalized_score==(slot%2?3u:4u)&&j.selected_score==3);
          CHECK(j.selected_candidate==!(slot%2)&&j.anchor->source_node()==anchored_roots[slot]);
          CHECK(j.candidate.initial_state==scored_spr_test::seed(1979,j.id));
          const graph* phases[]{j.fragment,j.normalized,j.snapshot,j.output};
          memory_budget* phase_budgets[]{j.fragment_options.memory,j.normalization_options.memory,
            j.candidate_options.snapshot.memory,j.candidate_options.output.memory};
          for(size_t phase=0;phase<4;++phase){const auto at=slot*4+phase;
            if(wave)CHECK(phases[phase]==owners[at]&&phase_budgets[phase]==budgets[at]);
            owners[at]=phases[phase];budgets[at]=phase_budgets[phase];
            CHECK(budgets[at]&&budgets[at]!=&control&&budgets[at]!=&sm);
            CHECK(!phases[phase]->memory||phases[phase]->memory==budgets[at]);
            if(phases[phase]->finalized)CHECK(phases[phase]->memory==budgets[at]);}
          memory_budget temp{16*mib};graph full{};auto fo=mo;fo.memory=&temp;
          CHECK(full_variant(source,*s.atlas(),*j.anchor,*j.selected,full,fo,err)&&ordinary.add(full,err));
        }
        CHECK(s.merge_owner()&&same_occurrences(*s.merge_owner(),ordinary));
        const auto* history=s.job_journal(n);CHECK(history&&n==(wave+1)*4);
        if(history){CHECK(!memcmp(history,saved,wave*4*sizeof(*history)));
          for(size_t slot=0;slot<4;++slot){const auto& h=history[wave*4+slot];
            CHECK(h.committed&&h.publication_score==3&&h.proposal_begin==(wave*4+slot)*8&&h.proposal_capacity==8);
            CHECK(h.publication_kind==(slot%2?anchored_publication_kind::normalized:anchored_publication_kind::scored_candidate));
            for(size_t p=0;p<4;++p){const auto before=wave?saved[(wave-1)*4+slot].budgets[p]:anchored_budget_observation{};
              CHECK(h.budgets[p].allocations==before.allocations+h.allocation_delta[p]);
              CHECK(h.budgets[p].copies==before.copies+h.copy_delta[p]);}}
          memcpy(saved,history,n*sizeof(*history));}
        const auto m=s.metrics();uint64_t live=sm.current()+control.current()+m.merge_budget.current;
        uint64_t copies=sm.tracked_copy_bytes()+control.tracked_copy_bytes()+m.merge_budget.copies;
        for(size_t slot=0;slot<4;++slot)for(unsigned p=0;p<4;++p){const auto b=s.graph_budget(slot,p);live+=b.current;copies+=b.copies;}
        CHECK(m.owned_live_bytes==live&&m.tracked_copy_bytes==copies&&m.committed==(wave+1)*4);
        CHECK(control.current()==initial_live&&control.allocation_count()>initial_allocations);
        CHECK(control.tracked_copy_bytes()==32+(wave+1)*4*sizeof(scored_spr_pair));
        CHECK(frozen.unchanged(source));
      }
      for(size_t a=0;a<16;++a)for(size_t b=0;b<a;++b)CHECK(owners[a]!=owners[b]&&budgets[a]!=budgets[b]);
      CHECK(s.snapshot_merged(final,{.memory=&fm},err)&&validate_semantics(final,{.memory=&fm},err));
    }
    CHECK(!control.current()&&frozen.unchanged(source));
  }
  CHECK(!sm.current()&&validate_semantics(final,{.memory=&fm},err));
}

bool same_consumer(const sampling_consumer_metrics& a,const sampling_consumer_metrics& b){
  return a.nodes==b.nodes&&a.edges==b.edges&&a.leaves==b.leaves&&a.samples==b.samples&&
    a.annotations==b.annotations&&a.mutations==b.mutations&&a.alleles==b.alleles&&
    a.text_bytes==b.text_bytes&&a.genome_entries==b.genome_entries&&a.signature==b.signature;
}
void clean_directory(const char* path){
  DIR* d=opendir(path);CHECK(d);if(!d)return;dirent* ent{};
  while((ent=readdir(d))){if(!strcmp(ent->d_name,".")||!strcmp(ent->d_name,".."))continue;
    char file[512]{};const int n=snprintf(file,sizeof(file),"%s/%s",path,ent->d_name);CHECK(n>0&&size_t(n)<sizeof(file));
    if(n>0&&size_t(n)<sizeof(file))CHECK(!unlink(file));}
  CHECK(!closedir(d)&&!rmdir(path));
}
void sampling_composition(sampling_output_mode mode,bool proper_binary=false){
  memory_budget sm{32*mib},control{64*mib};error err{};graph source{};
  CHECK(proper_binary?binary_sampling_fixture(source,sm,err):sampling_test::fixture(source,{.memory=&sm},err,true));
  fitch_test::frozen frozen{source};
  char dir[]="/tmp/ogi-u334-XXXXXX";CHECK(mkdtemp(dir));char prefix[160]{};
  CHECK(snprintf(prefix,sizeof(prefix),"%s/result",dir)>0);
  {
    sampling_session s{};auto o=sample_options(control);o.width=2;o.mode=mode;o.consume=true;o.export_workers=4;o.spr_enabled=proper_binary;
    if(proper_binary)o.waves=2;
    CHECK(initialize_expired_error(s,source,o,err));overwrite_stack();
    const auto controller_allocations=control.allocation_count(),controller_live=control.current();
    const graph* owners[2]{};const sampled_tree_view* views[2]{};memory_budget* budgets[2]{};
    sampling_session_job_record saved[6]{};
    for(size_t wave=0;wave<o.waves;++wave){
      CHECK(s.run_wave(err));size_t n{};const auto* jobs=s.last_wave(n);CHECK(jobs&&n==2);if(!jobs||n!=2)break;
      CHECK(control.current()==controller_live&&control.allocation_count()==controller_allocations);
      for(size_t slot=0;slot<2;++slot){const auto& j=jobs[slot];CHECK(j.id==37+wave*2+slot&&j.status==sampling_job_status::succeeded);
        if(wave)CHECK(j.output==owners[slot]&&j.view==views[slot]&&j.options.memory==budgets[slot]);
        owners[slot]=j.output;views[slot]=j.view;budgets[slot]=j.options.memory;
        CHECK(budgets[slot]&&budgets[slot]!=&control&&budgets[slot]!=&sm);
        const auto choice=sampling_test::oracle(source,1979,j.id);
        CHECK(j.sampling.selected_nodes==choice.node_count&&j.sampling.selected_edges==choice.edge_count&&j.sampling.rng_draws==choice.draws);
        if(j.output){CHECK(sampling_test::oracle_matches(source,*j.output,1979,j.id,j.sampling));
          CHECK((proper_binary?binary_sample_literals(*j.output):sampling_test::literal_states(*j.output,true))&&sampling_test::exact_payloads(source,*j.output));}
        if(j.view){CHECK(j.view->usable()&&j.view->source()==&source&&j.view->memory()==budgets[slot]);
          CHECK(j.view->logical_id()==j.id&&j.view->node_count()==choice.node_count&&j.view->edge_count()==choice.edge_count);
          if(proper_binary)CHECK(binary_view_literals(*j.view));
          sampling_consumer_metrics c{};CHECK(consume_sample(*j.view,c,err)&&same_consumer(c,j.consumer));}
        if(mode==sampling_output_mode::source_view)CHECK(!j.output&&j.view&&!j.sampling.payload_copied_bytes);
        if(mode==sampling_output_mode::view_materialized)CHECK(j.output&&j.view&&!j.sampling.payload_copied_bytes&&j.materialization.payload_copied_bytes);
      }
      sampling_export_job exports[2]{};sampling_export_batch_metrics em{};
      CHECK(!s.export_wave(prefix,exports,1,em,err));CHECK(exports[0].status==sampling_job_status::pending);
      CHECK(s.export_wave(prefix,exports,2,em,err)&&em.succeeded==2&&em.workers_requested==4&&em.workers_used==2);
      for(size_t slot=0;slot<2;++slot){const auto& e=exports[slot];CHECK(e.sample==jobs+slot&&e.status==sampling_job_status::succeeded);
        CHECK(e.metrics.native_complete&&e.metrics.map_complete&&e.metrics.native.bytes_written&&e.metrics.map.bytes_written);
        char file[256]{};struct stat st{};
        CHECK(snprintf(file,sizeof(file),"%s.sample-%llu.pb",prefix,(unsigned long long)jobs[slot].id)>0);
        CHECK(!stat(file,&st)&&uint64_t(st.st_size)==e.metrics.native.bytes_written);
        CHECK(snprintf(file,sizeof(file),"%s.sample-%llu.map",prefix,(unsigned long long)jobs[slot].id)>0);
        CHECK(!stat(file,&st)&&uint64_t(st.st_size)==e.metrics.map.bytes_written);
        FILE* f=fopen(file,"rb");CHECK(f);if(f){char magic[8]{};CHECK(fread(magic,1,8,f)==8&&!memcmp(magic,"OGISMAP1",8));CHECK(!fclose(f));}}
      // Snapshots share the session's private quotas and die before both the
      // NEXT sample retirement and the enclosing session destructor.
      const uint64_t before_spr[2]{budgets[0]->current(),budgets[1]->current()};
      if(proper_binary){
        graph snapshots[2]{};spr_result moves[2][1]{};sampling_spr_job spr[2]{
          {.snapshot=&snapshots[0],.moves=moves[0],.move_capacity=1},
          {.snapshot=&snapshots[1],.moves=moves[1],.move_capacity=1}};
        sampling_spr_batch_metrics bm{};sampling_spr_options so{.moves=1,.seed=2718,.attempts=1000};
        CHECK(s.spr_wave(so,spr,2,bm,err)&&bm.succeeded==2&&bm.workers_requested==4&&bm.workers_used==2);
        for(size_t slot=0;slot<2;++slot){CHECK(spr[slot].sample==jobs+slot&&spr[slot].status==sampling_job_status::succeeded);
          CHECK(spr[slot].completed_moves==1&&spr[slot].initial_rng_state==scored_spr_test::seed(2718,jobs[slot].id));
          CHECK(snapshots[slot].memory==budgets[slot]&&validate_semantics(snapshots[slot],jobs[slot].options,err));
          CHECK(spr[slot].consumer.leaves==3);
          memory_budget reference_memory{16*mib};working_tree reference{};auto ro=jobs[slot].options;ro.memory=&reference_memory;
          CHECK(reference.initialize(source,ro,err,{1}));auto rng=scored_spr_test::seed(2718,jobs[slot].id);spr_result move{};
          CHECK(reference.random_step(rng,1000,move,err)&&same_move(move,moves[slot][0]));
          CHECK(rng==spr[slot].final_rng_state&&reference.verify_snapshot(snapshots[slot],err));++spr_moves;
        }
      }
      CHECK(budgets[0]->current()==before_spr[0]&&budgets[1]->current()==before_spr[1]);
      CHECK(control.current()==controller_live&&control.allocation_count()==controller_allocations);
      const auto* history=s.job_journal(n);CHECK(history&&n==(wave+1)*2);
      if(history){CHECK(!memcmp(history,saved,wave*2*sizeof(*history)));memcpy(saved,history,n*sizeof(*history));
        for(size_t slot=0;slot<2;++slot){const auto& h=history[wave*2+slot];CHECK(h.status==sampling_job_status::succeeded&&h.mode==mode);
          if(mode==sampling_output_mode::source_view)CHECK(!h.copy_delta&&!h.output.nodes);}}
      const auto m=s.metrics();uint64_t live=sm.current()+control.current()+m.preparation_budget.current;
      uint64_t copies=sm.tracked_copy_bytes()+control.tracked_copy_bytes()+m.preparation_budget.copies;
      for(size_t slot=0;slot<2;++slot){const auto b=s.graph_budget(slot);live+=b.current;copies+=b.copies;}
      CHECK(m.owned_live_bytes==live&&m.tracked_copy_bytes==copies&&m.source_preparations==1&&m.executor_preparations==1);
      CHECK(m.completed_waves==wave+1&&m.succeeded==(wave+1)*2&&frozen.unchanged(source));
    }
    size_t n{};const auto* last=s.last_wave(n);CHECK(s.terminal()&&!s.run_wave(err)&&s.last_wave(n)==last&&n==2);
  }
  CHECK(!control.current()&&!control.scratch_current()&&frozen.unchanged(source));clean_directory(dir);
}

void sampling_spr_constraints(sampling_output_mode mode){
  memory_budget sm{32*mib},control{64*mib};error err{};graph source{};
  CHECK(sampling_test::fixture(source,{.memory=&sm},err,true));fitch_test::frozen frozen{source};
  {
    sampling_session s{};auto o=sample_options(control);o.waves=1;o.width=2;o.mode=mode;o.spr_enabled=true;
    CHECK(initialize_expired_error(s,source,o,err)&&s.run_wave(err));size_t n{};const auto* jobs=s.last_wave(n);CHECK(jobs&&n==2);
    if(!jobs||n!=2)return;
    // Independent local-choice reconstruction proves each precondition before
    // invoking SPR: first selected tree has a unary inner node; the next has
    // no unary node but has two equal preferred full names.
    for(size_t slot=0;slot<2;++slot){CHECK(jobs[slot].id==37+slot&&jobs[slot].status==sampling_job_status::succeeded);
      const auto selected=sampling_test::oracle(source,1979,37+slot);
      uint64_t unary{},equal_names{};
      for(size_t a=0;a<selected.node_count;++a){const auto id=selected.nodes[a];uint64_t children{};
        for(size_t e=0;e<selected.edge_count;++e)children+=source.edges[selected.edges[e]].parent==id;
        unary+=id!=source.root&&source.nodes[id].kind==node_kind::inner&&children==1;
        if(source.nodes[id].kind!=node_kind::leaf)continue;
        for(size_t b=0;b<a;++b){const auto other=selected.nodes[b];if(source.nodes[other].kind!=node_kind::leaf)continue;
          equal_names+=sampling_test::same_text(source,source.nodes[id].compat_sample,source,source.nodes[other].compat_sample);}
      }
      CHECK(slot==0?unary>0:!unary&&equal_names>0);
    }
    uint64_t before[2]{jobs[0].options.memory->current(),jobs[1].options.memory->current()};
    graph snapshots[2]{};spr_result moves[2][1]{};sampling_spr_job records[2]{
      {.snapshot=&snapshots[0],.moves=moves[0],.move_capacity=1},
      {.snapshot=&snapshots[1],.moves=moves[1],.move_capacity=1}};
    sampling_spr_batch_metrics m{};CHECK(!s.spr_wave({.moves=1,.seed=2718,.attempts=1000},records,2,m,err));
    CHECK(m.started&&m.submitted==2&&m.failed==2&&!m.succeeded&&!m.cancelled&&s.terminal());
    for(size_t slot=0;slot<2;++slot){CHECK(records[slot].sample==jobs+slot&&records[slot].status==sampling_job_status::failed);
      CHECK(records[slot].problem.code==(slot==0?errc::unsupported:errc::invalid_graph));
      CHECK(records[slot].initial_rng_state==scored_spr_test::seed(2718,37+slot));
      CHECK(!snapshots[slot].memory&&!records[slot].completed_moves&&jobs[slot].options.memory->current()==before[slot]);}
    // Graph and source-view admission perform different validation work. Their
    // actual allocation observations do not imply a zero-allocation contract.
    printf("U334 SPR admission mode=%u allocation_deltas=%llu/%llu\n",unsigned(mode),
      (unsigned long long)records[0].allocation_delta,(unsigned long long)records[1].allocation_delta);
    CHECK(frozen.unchanged(source));++spr_constraints;
  }
  CHECK(!control.current()&&!control.scratch_current()&&frozen.unchanged(source));
}

// The reference uses the mature standalone public search kernel and separate
// working/seed/score owners. Session-produced scores never set the oracle.
void retained_composition(anchored_working_initialization init,working_fitch_leaf_access access,
                          uint64_t groups,uint64_t stride){
  memory_budget sm{32*mib},control{64*mib},atlas_memory{16*mib},om{32*mib},fm{32*mib};
  graph final{};error err{};
  {
    graph source{};CHECK(retained_fixture(source,{.memory=&sm},err));fitch_test::frozen frozen{source};
    anchored_source atlas{};CHECK(atlas.initialize(source,17,{.memory=&atlas_memory},err));
    merge_dag ordinary{};load_options mo{.memory=&om,.force_hash_collisions=true};CHECK(ordinary.initialize(mo,err)&&ordinary.add(source,err));
    {
      anchored_retained_session s{};auto o=retained_options(control);o.width=2;o.root_count=2*groups;o.groups=groups;
      o.initialization=init;o.leaf_access=access;o.publication_stride=stride;
      CHECK(initialize_expired_error(s,source,o,err));overwrite_stack();
      const working_tree* physical[2]{s.working(0),s.working(1)};const graph* seeds[2]{s.seed(0),s.seed(1)};
      const auto control_allocations=control.allocation_count(),control_live=control.current();
      anchored_retained_session_job_record saved[12]{};retained_spr_trial saved_trials[96]{};
      uint64_t committed{};
      for(size_t group=0;group<groups;++group){
        memory_budget seed_memory[2]{memory_budget{8*mib},memory_budget{8*mib}};
        memory_budget work_memory[2]{memory_budget{8*mib},memory_budget{8*mib}};
        memory_budget score_memory[2]{memory_budget{8*mib},memory_budget{8*mib}};
        graph reference_seeds[2]{};working_tree reference[2]{};anchor_handle handles[2]{};uint64_t rng[2]{};
        for(size_t slot=0;slot<2;++slot){CHECK(atlas.prepare_anchor(retained_roots[group*2+slot],handles[slot],err));
          auto wo=o.graphs;wo.memory=&work_memory[slot];wo.max_nodes=o.max_nodes;wo.max_edges=o.max_nodes*4;wo.root_boundary=atlas.boundary(handles[slot]);
          if(init==anchored_working_initialization::owned){auto so=wo;so.memory=&seed_memory[slot];anchored_extraction_metrics extraction{};
            CHECK(atlas.extract(handles[slot],reference_seeds[slot],so,extraction,err));
            CHECK(reference[slot].initialize(reference_seeds[slot],wo,err,{24}));}
          else CHECK(reference[slot].initialize(handles[slot],wo,err,{24}));
        }
        for(size_t wave=0;wave<3;++wave){const auto step=group*3+wave;const bool checkpoint=(wave+1)%stride==0||wave==2;
          uint64_t allocations[6]{},copies[6]{};
          for(size_t slot=0;slot<2;++slot)for(unsigned p=0;p<3;++p){const auto b=s.graph_budget(slot,p);allocations[slot*3+p]=b.allocations;copies[slot*3+p]=b.copies;}
          retained_spr_trial expected[2][8]{};retained_spr_job reference_jobs[2]{};
          for(size_t slot=0;slot<2;++slot){auto scoring=o.graphs;scoring.memory=&score_memory[slot];scoring.max_nodes=o.max_nodes;scoring.max_edges=o.max_nodes*4;
            scoring.root_boundary=reference[slot].boundary();auto op=o.operation;
            if(wave){op.rng_start=retained_spr_rng_start::continued;op.rng_state=rng[slot];}
            reference_jobs[slot]={.id=12+group*2+slot,.working=&reference[slot],.memory=&score_memory[slot],.options=scoring,
              .algorithm=o.algorithm,.operation=op,.mode=retained_spr_mode::direct,.leaf_access=access,.trials=expected[slot],.trial_capacity=8};
            CHECK(run_retained_spr(reference_jobs[slot]));rng[slot]=reference_jobs[slot].final_rng_state;
          }
          CHECK(s.run_wave(err)&&control.allocation_count()==control_allocations&&control.current()==control_live);
          size_t n{},tn{};const auto* searches=s.last_search(n);CHECK(searches&&n==2);const auto* pubs=s.last_publication(n);
          CHECK(bool(pubs)==checkpoint&&n==(checkpoint?2u:0u));const auto* history=s.job_journal(n);const auto* trials=s.trials(tn);
          CHECK(history&&n==(step+1)*2&&trials&&tn==groups*3*2*8);if(!history||!trials||!searches)return;
          CHECK(!memcmp(saved,history,step*2*sizeof(*history))&&!memcmp(saved_trials,trials,step*16*sizeof(*trials)));
          for(size_t slot=0;slot<2;++slot){const auto& j=searches[slot];const auto& r=reference_jobs[slot];const auto& h=history[step*2+slot];
            CHECK(s.working(slot)==physical[slot]&&s.seed(slot)==seeds[slot]&&s.active_anchor(slot)->source_node()==retained_roots[group*2+slot]);
            CHECK(s.slot_trajectory(slot)==12+group*2+slot&&j.id==r.id&&j.status==sampling_job_status::succeeded);
            CHECK(j.initial_rng_state==r.initial_rng_state&&j.final_rng_state==r.final_rng_state&&j.final_score==r.final_score&&j.final_ua_score==r.final_ua_score);
            CHECK(j.completed_trials==8&&j.query_count==9&&j.accepted+j.ties+j.worse==8);
            CHECK(h.id==80+step*2+slot&&h.trajectory_id==j.id&&h.group==group&&h.trajectory_wave==wave&&h.physical_slot==slot);
            CHECK(h.publication_requested==checkpoint&&h.publication_eligible==checkpoint&&h.committed==checkpoint&&!h.trial_pending);
            CHECK(h.publication_phase==(checkpoint?anchored_retained_publication_phase::succeeded:anchored_retained_publication_phase::not_requested));
            CHECK(h.trial_begin==(step*2+slot)*8&&h.trial_capacity==8&&h.final_score==r.final_score&&h.final_rng_state==r.final_rng_state);
            if(wave)CHECK(j.initial_rng_state==saved[(step-1)*2+slot].final_rng_state&&h.prior_score==saved[(step-1)*2+slot].final_score);
            for(size_t t=0;t<8;++t)CHECK(same_trial(j.trials[t],expected[slot][t])&&j.trials+t==trials+h.trial_begin+t);
            CHECK(s.working(slot)->validate(err)&&!s.working(slot)->trial_pending());
            if(init==anchored_working_initialization::borrowed)CHECK(!s.seed(slot)->memory&&!s.graph_budget(slot,0).current&&!s.graph_budget(slot,0).allocations);
            else CHECK(s.seed(slot)->finalized&&s.working(slot)->source()==s.seed(slot));
            for(unsigned p=0;p<3;++p){CHECK(h.budgets[p].allocations==allocations[slot*3+p]+h.allocation_delta[p]);
              CHECK(h.budgets[p].copies==copies[slot*3+p]+h.copy_delta[p]);}
            if(checkpoint){CHECK(s.projection(slot)->finalized&&s.output(slot)->finalized&&exact_assignment(*s.projection(slot),*s.output(slot)));
              CHECK(reference[slot].verify_snapshot(*s.projection(slot),err));
              memory_budget temp{16*mib};graph full{};auto fo=mo;fo.memory=&temp;
              CHECK(full_variant(source,*s.atlas(),*s.active_anchor(slot),*s.output(slot),full,fo,err)&&ordinary.add(full,err));
            }else CHECK(!s.projection(slot)->memory&&!s.output(slot)->memory&&!s.graph_budget(slot,2).current&&!h.publication_copy_delta);
          }
          if(checkpoint)committed+=2;
          CHECK(s.merge_owner()&&same_occurrences(*s.merge_owner(),ordinary));const auto m=s.metrics();
          CHECK(m.completed_waves==step+1&&m.committed==committed&&m.completed_trials==(step+1)*16&&m.query_count==(step+1)*18);
          CHECK(m.initialized_trajectories==(group+1)*2&&m.retired_working_owners==group*2&&m.live_working_owners==2&&m.peak_live_working_owners==2);
          uint64_t live=sm.current()+control.current()+m.merge_budget.current,copied=sm.tracked_copy_bytes()+control.tracked_copy_bytes()+m.merge_budget.copies;
          for(size_t slot=0;slot<2;++slot)for(unsigned p=0;p<3;++p){const auto b=s.graph_budget(slot,p);live+=b.current;copied+=b.copies;}
          CHECK(m.owned_live_bytes==live&&m.tracked_copy_bytes==copied&&frozen.unchanged(source));
          memcpy(saved,history,n*sizeof(*history));memcpy(saved_trials,trials,(step+1)*16*sizeof(*trials));
        }
      }
      CHECK(!s.run_wave(err)&&!s.terminal());CHECK(s.snapshot_merged(final,{.memory=&fm},err)&&s.terminal());
      CHECK(validate_semantics(final,{.memory=&fm},err));
    }
    CHECK(!control.current()&&!control.scratch_current()&&frozen.unchanged(source));
  }
  CHECK(!sm.current()&&!atlas_memory.current()&&!om.current()&&validate_semantics(final,{.memory=&fm},err));
  sampling_consumer_metrics consumed{};CHECK(consume_graph(final,consumed,err)&&consumed.leaves==8);
}

void joined_failure_and_cancellation(){
  error err{};memory_budget sm{32*mib};graph scored{},anchored{},sampled{},retained{};
  CHECK(session_test::make_failure_fixture(scored,{.memory=&sm},err));CHECK(anchored_fixture(anchored,{.memory=&sm},err));
  CHECK(sampling_test::fixture(sampled,{.memory=&sm},err));CHECK(retained_fixture(retained,{.memory=&sm},err));
  fitch_test::frozen fs{scored},fa{anchored},fp{sampled},fr{retained};
  {
    memory_budget c{64*mib};
    {scored_spr_session s{};auto o=scored_options(c);o.algorithm.max_node_site_work=16;
      CHECK(initialize_expired_error(s,scored,o,err));scored_spr_session_candidate specs[4]{};
      scored_specs(specs,session_test::failure_pairs[0]);CHECK(s.run_round(err,specs,4));const auto* prior=s.incumbent();
      scored_specs(specs,session_test::failure_pairs[1]);constexpr scored_spr_pair smaller{2,4};specs[3].prescribed=&smaller;
      CHECK(!s.run_round(err,specs,4)&&err.code==errc::resource_limit&&s.terminal()&&s.incumbent()==prior&&s.score()==3);
      size_t n{};const auto* jobs=s.last_round(n);uint64_t failed{},succeeded{};
      for(size_t i=0;jobs&&i<n;++i){failed+=jobs[i].status==scored_spr_status::failed;succeeded+=jobs[i].status==scored_spr_status::scored;
        CHECK(jobs[i].status!=scored_spr_status::pending&&jobs[i].status!=scored_spr_status::running);}
      CHECK(n==4&&failed==3&&succeeded==1&&s.merge_observations().graphs_added==2);++joined_failures;
    }CHECK(!c.current()&&!c.scratch_current());
  }
  // Deterministically mixed retained search: three smaller anchors score and
  // one larger source clade hits the real node-site bound. No sibling commits.
  {
    memory_budget c{64*mib};
    {anchored_retained_session s{};auto o=retained_options(c);o.algorithm.max_node_site_work=30;
      CHECK(initialize_expired_error(s,retained,o,err));CHECK(!s.run_wave(err)&&s.terminal()&&!s.metrics().committed);
      size_t n{};const auto* rows=s.job_journal(n);uint64_t good{},bad{};
      for(size_t i=0;rows&&i<n;++i){good+=rows[i].search_status==sampling_job_status::succeeded;bad+=rows[i].search_status==sampling_job_status::failed;
        CHECK(!rows[i].committed&&!rows[i].trial_pending&&s.working(i)->validate(err)&&!s.working(i)->trial_pending());}
      CHECK(n==4&&good==3&&bad==1&&s.merge_observations().graphs_added==1);++joined_failures;
    }CHECK(!c.current()&&!c.scratch_current());
  }
  // Sampling actual quota failures plus a joined later cancellation exercise
  // view/graph/executor teardown with both owning pools initialized.
  constexpr bool cancellation_cases[]{false,true};
  for(bool cancel:cancellation_cases){
    memory_budget c{64*mib};ogi::stop_source stop{};
    {sampling_session s{};auto o=sample_options(c);o.mode=sampling_output_mode::view_materialized;o.width=2;
      o.batch.cancellation=stop.get_token();if(!cancel)o.job_bytes=128;
      CHECK(initialize_expired_error(s,sampled,o,err));
      if(cancel){CHECK(s.run_wave(err));CHECK(stop.request_stop());}
      CHECK(!s.run_wave(err)&&s.terminal());size_t n{};const auto* jobs=s.last_wave(n);CHECK(jobs&&n==2);
      for(size_t i=0;jobs&&i<n;++i)CHECK(jobs[i].status==(cancel?sampling_job_status::cancelled:sampling_job_status::failed));
      CHECK(s.metrics().failed==(cancel?0u:2u)&&s.metrics().cancelled==(cancel?2u:0u));++joined_failures;
    }CHECK(!c.current()&&!c.scratch_current());
  }
  {
    memory_budget c{64*mib};ogi::stop_source stop{};
    {anchored_session s{};auto o=anchor_options(c);o.batch.cancellation=stop.get_token();
      CHECK(initialize_expired_error(s,anchored,o,err));CHECK(s.run_wave(err));const auto before=s.merge_observations().graphs_added;
      CHECK(stop.request_stop()&&!s.run_wave(err)&&s.terminal()&&s.merge_observations().graphs_added==before);
      size_t n{};const auto* jobs=s.last_wave(n);for(size_t i=0;jobs&&i<n;++i)CHECK(jobs[i].status!=anchored_job_status::running&&jobs[i].status!=anchored_job_status::pending);
      ++joined_failures;
    }CHECK(!c.current()&&!c.scratch_current());
  }
  // Cancellation at a group boundary retires the old prefix and refuses the
  // replacement group before any new working owner is initialized.
  {
    memory_budget c{64*mib};ogi::stop_source stop{};
    {anchored_retained_session s{};auto o=retained_options(c);o.width=2;o.groups=2;o.root_count=4;o.waves=1;o.batch.cancellation=stop.get_token();
      CHECK(initialize_expired_error(s,retained,o,err)&&s.run_wave(err));CHECK(stop.request_stop());
      CHECK(!s.run_wave(err)&&s.terminal());const auto m=s.metrics();
      CHECK(m.completed_waves==1&&m.committed==2&&m.initialized_trajectories==2&&m.retired_working_owners==2&&!m.live_working_owners);
      for(size_t slot=0;slot<2;++slot){CHECK(!s.working(slot)->usable()&&!s.output(slot)->finalized);
        for(unsigned p=0;p<3;++p)CHECK(!s.graph_budget(slot,p).current);}
      ++joined_failures;
    }CHECK(!c.current()&&!c.scratch_current());
  }
  CHECK(fs.unchanged(scored)&&fa.unchanged(anchored)&&fp.unchanged(sampled)&&fr.unchanged(retained));
}
} // namespace
int main(){
  exact_bank_and_journal_refusals();scored_composition();anchored_composition();
  sampling_composition(sampling_output_mode::owned);sampling_composition(sampling_output_mode::source_view);
  sampling_composition(sampling_output_mode::view_materialized);
  constexpr sampling_output_mode sampling_modes[]{sampling_output_mode::owned,sampling_output_mode::source_view,sampling_output_mode::view_materialized};
  for(auto mode:sampling_modes){sampling_composition(mode,true);sampling_spr_constraints(mode);}
  retained_composition(anchored_working_initialization::owned,working_fitch_leaf_access::point,1,1);
  retained_composition(anchored_working_initialization::borrowed,working_fitch_leaf_access::stream,1,1);
  retained_composition(anchored_working_initialization::borrowed,working_fitch_leaf_access::stream,2,2);
  joined_failure_and_cancellation();CHECK(prefix_failures==30&&bank_frontiers==5&&normalization_failures==1&&joined_failures==6&&spr_moves==12&&spr_constraints==3);
  if(!failures)printf("U334 all four public workflows: prefixes=%llu banks=%llu normalization=%llu joined=%llu spr_moves=%llu spr_constraints=%llu\n",
    (unsigned long long)prefix_failures,(unsigned long long)bank_frontiers,(unsigned long long)normalization_failures,(unsigned long long)joined_failures,
    (unsigned long long)spr_moves,(unsigned long long)spr_constraints);
  return failures?1:0;
}
