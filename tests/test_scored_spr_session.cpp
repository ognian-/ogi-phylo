#include "session_fixture.hpp"
#include <ogi_phylo/scored_spr_session.hpp>
#include <ogi/atomic.hpp>
#include <pthread.h>
#include <sched.h>

using namespace session_test;
namespace {
int failures{};
void check(bool value,int line){if(!value){printf("Scored SPR session assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)

scored_spr_session_options options(memory_budget& control,storage_backend pool=storage_backend::chain,
                                   genome_mode mode=genome_mode::copied,uint32_t workers=4){
  return {.graphs={.storage=pool,.genomes=mode,.force_hash_collisions=true},
    .batch={.memory=&control,.workers=workers,.aggregate_owned_bytes=uint64_t{256}<<20},
    .rounds=3,.candidates=4,.seed=1,.max_attempts=64,.job_bytes=uint64_t{16}<<20,.merge_bytes=uint64_t{16}<<20};
}
void specs(scored_spr_session_candidate* out,const scored_spr_pair& pair){
  for(uint64_t slot=0;slot<4;++slot)out[slot]={.id=3-slot,.prescribed=&pair,.prescribed_count=1};
}
bool prescribed_round(scored_spr_session& session,uint64_t round,error& err){
  scored_spr_session_candidate candidates[4]{};specs(candidates,promotion_pairs[round]);
  return session.run_round(err,candidates,4);
}
bool all_rounds(scored_spr_session& session,error& err){
  for(uint64_t round=0;round<3;++round)if(!prescribed_round(session,round,err))return false;
  return true;
}
bool failure_round(scored_spr_session& session,uint64_t round,error& err){
  scored_spr_session_candidate candidates[4]{};specs(candidates,failure_pairs[round]);return session.run_round(err,candidates,4);
}

void promotions(storage_backend source_pool,genome_mode source_mode,storage_backend target_pool,genome_mode target_mode,uint32_t workers){
  memory_budget source_memory{uint64_t{32}<<20},control{uint64_t{32}<<20},final_memory{uint64_t{32}<<20};
  graph retained{};error err{};
  {load_options so{.memory=&source_memory,.storage=source_pool,.genomes=source_mode,.force_hash_collisions=true};graph source{};
    CHECK(make_session_fixture(source,so,err));CHECK(exact_score(source,6,err));frozen saved{source};
    {scored_spr_session session{};auto o=options(control,target_pool,target_mode,workers);CHECK(session.initialize(source,o,err));
      CHECK(session.score()==6&&session.generation()==0&&session.incumbent()!=&source);
      const auto* initial=session.incumbent();const auto* initial_node=&initial->nodes[0];
      uint64_t normalized_score{},normalized_ua{};CHECK(exact(source,*initial,normalized_score,normalized_ua,err));
      CHECK(normalized_score==6&&normalized_ua==3);
      const scored_spr_round_record* stable_rounds{};const scored_spr_candidate_record* stable_candidates{};uint64_t first_begin{};
      for(uint64_t round=0;round<3;++round){const auto* previous=session.incumbent();const auto* previous_node=&previous->nodes[0];
        frozen shared_incumbent{*previous};
        CHECK(prescribed_round(session,round,err));CHECK(session.last_round_source()==previous);
        CHECK(shared_incumbent.unchanged(*previous));
        CHECK(previous_node==&session.last_round_source()->nodes[0]);CHECK(exact_score(*previous,incumbent_scores[round],err));
        size_t count{};const auto* jobs=session.last_round(count);CHECK(jobs&&count==4);
        if(jobs&&count==4)for(size_t slot=0;slot<4;++slot){const auto& job=jobs[slot];
          CHECK(job.id==3-slot&&job.incumbent==previous&&job.status==scored_spr_status::scored);
          CHECK(job.metrics.reassignment.score==candidate_scores[round]&&session_exact_output(*previous,job,err));
          CHECK(job.metrics.initial_state==seed(seed(1,round),job.id));
          CHECK(job.metrics.initial_state==job.metrics.final_state);}
        const auto* journal=session.round_journal(count);CHECK(journal&&count==round+1);
        if(journal){if(!stable_rounds)stable_rounds=journal;CHECK(stable_rounds==journal);
          const auto& row=journal[round];CHECK(row.round==round&&row.completed&&row.promoted==(round<2));
          CHECK(row.score_before==incumbent_scores[round]&&row.score_after==incumbent_scores[round+1]);
          CHECK(row.generation_before==(round<2?round:2)&&row.generation_after==(round<2?round+1:2));
          CHECK(row.merge_graphs_after==1+row.generation_after&&row.merge_graphs_before==1+row.generation_before);
          CHECK(row.selection.improved==(round<2));if(round<2)CHECK(row.selection.id==0&&row.selection.slot==3);}
        const auto* candidates=session.candidate_journal(count);CHECK(candidates&&count==4*(round+1));
        if(candidates){if(!stable_candidates){stable_candidates=candidates;first_begin=candidates[0].proposal_begin;}
          CHECK(stable_candidates==candidates&&candidates[0].proposal_begin==first_begin);
          for(size_t slot=0;slot<4;++slot){const auto& candidate=candidates[4*round+slot];
            CHECK(candidate.round==round&&candidate.id==3-slot&&candidate.source_score==incumbent_scores[round]);
            CHECK(candidate.status==scored_spr_status::scored&&candidate.metrics.reassignment.score==candidate_scores[round]);
            CHECK(candidate.proposal_capacity==64);}}
        CHECK(session.score()==incumbent_scores[round+1]&&session.generation()==(round<2?round+1:2));
        if(round<2&&jobs)CHECK(session.incumbent()==jobs[3].output);else CHECK(session.incumbent()==previous);
        if(!round)CHECK(initial==previous&&initial_node==&previous->nodes[0]);
        const auto m=session.metrics();CHECK(m.completed_rounds==round+1&&m.promotions==(round<2?round+1:2));
        CHECK(m.normalization.dp_passes==2&&m.normalization.score==6&&m.normalization_validation.score==6);
        CHECK(m.owned_live_bytes<=m.owned_peak_upper_bound_bytes&&m.owned_live_bytes<=o.batch.aggregate_owned_bytes);
        CHECK(m.aggregate_admission_bytes<=o.batch.aggregate_owned_bytes&&m.merge_budget.peak<=o.merge_bytes);
        CHECK(saved.unchanged(source));
      }
      CHECK(session.merge_observations().graphs_added==3&&session.merge_observations().add_calls==3);
      CHECK(!session.run_round(err));load_options fo{.memory=&final_memory,.storage=target_pool,.genomes=target_mode};
      CHECK(session.snapshot_merged(retained,fo,err));CHECK(validate_semantics(retained,fo,err));
      CHECK(session.merge_observations().snapshot_calls==1&&saved.unchanged(source));
    }CHECK(control.current()==0&&control.scratch_current()==0);
  }CHECK(source_memory.current()==0&&source_memory.scratch_current()==0);
  load_options fo{.memory=&final_memory,.storage=target_pool,.genomes=target_mode};CHECK(validate_semantics(retained,fo,err));
  uint64_t leaves{};for(uint64_t n=0;n<retained.nodes.size();++n)if(retained.nodes[n].kind==node_kind::leaf){
    ++leaves;const auto& name=retained.nodes[n].compat_sample;CHECK(name.size==2&&retained.strings[name.offset]=='x');
    const auto sample=retained.strings[name.offset+1]-'0';CHECK(sample>=0&&sample<3);
    constexpr int32_t expected[3][3]{{1,0,0},{1,1,1},{0,1,1}};
    if(sample>=0&&sample<3)for(uint64_t p=0;p<3;++p)CHECK(base(retained,n,int32_t(p+1))==expected[sample][p]);}
  CHECK(leaves==3);
}

void no_improvement_and_exhaustion(){for(bool exhausted:booleans){memory_budget sm{uint64_t{16}<<20},control{uint64_t{16}<<20};
  load_options so{.memory=&sm};graph source{};error err{};CHECK(exhausted?single_leaf(source,so,err):make_session_fixture(source,so,err,true));frozen saved{source};
  {scored_spr_session session{};auto o=options(control);o.max_attempts=7;CHECK(session.initialize(source,o,err));const auto* initial=session.incumbent();
    for(uint64_t round=0;round<3;++round){CHECK(session.run_round(err));CHECK(session.incumbent()==initial&&session.score()==0&&session.generation()==0);
      size_t count{};const auto* jobs=session.last_round(count);CHECK(count==4);if(jobs)for(size_t i=0;i<count;++i){
        CHECK(jobs[i].metrics.initial_state==seed(seed(1,round),jobs[i].id));
        CHECK(jobs[i].status==(exhausted?scored_spr_status::exhausted:scored_spr_status::scored));
        if(exhausted)CHECK(jobs[i].metrics.attempted==7&&!jobs[i].metrics.accepted);else CHECK(session_exact_output(*session.last_round_source(),jobs[i],err));}}
    CHECK(session.metrics().completed_rounds==3&&!session.metrics().promotions&&session.merge_observations().graphs_added==1);CHECK(saved.unchanged(source));
    if(exhausted){size_t count{};const auto* jobs=session.last_round(count);memory_budget fm{uint64_t{16}<<20};load_options fo{.memory=&fm};graph final{};
      if(jobs&&count){CHECK(!session.snapshot_merged(*jobs[0].snapshot,fo,err));CHECK(!session.snapshot_merged(*jobs[0].output,fo,err));
        CHECK(!jobs[0].snapshot->finalized&&!jobs[0].output->finalized&&fm.current()==0&&!session.terminal());
        CHECK(!session.snapshot_merged(final,{.memory=jobs[0].options.snapshot.memory},err));}
      CHECK(!session.snapshot_merged(final,{.memory=&control},err));CHECK(!session.snapshot_merged(final,{.memory=&sm},err));
      CHECK(session.snapshot_merged(final,fo,err)&&validate_semantics(final,fo,err));}}
  CHECK(control.current()==0);}}

void validation_and_budgets(){memory_budget sm{uint64_t{16}<<20},control{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};
  CHECK(make_session_fixture(source,so,err));frozen saved{source};
  for(unsigned kind=0;kind<8;++kind){scored_spr_session session{};auto o=options(control);
    if(kind==0)o.rounds=0;if(kind==1)o.candidates=0;if(kind==2)o.job_bytes=0;if(kind==3)o.merge_bytes=0;
    if(kind==4)o.batch.workers=0;if(kind==5)o.graphs.memory=&sm;if(kind==6)o.batch.aggregate_owned_bytes=1;if(kind==7)o.max_attempts=0;
    CHECK(!session.initialize(source,o,err));CHECK(saved.unchanged(source));}
  uint64_t admission{},merge_peak{};
  {scored_spr_session probe{};auto o=options(control);CHECK(probe.initialize(source,o,err));CHECK(all_rounds(probe,err));
    admission=probe.metrics().aggregate_admission_bytes;merge_peak=probe.metrics().merge_budget.peak;}
  CHECK(control.current()==0&&admission>1&&merge_peak>1);
  for(bool short_one:booleans){scored_spr_session session{};auto o=options(control);o.batch.aggregate_owned_bytes=admission-uint64_t(short_one);
    bool succeeded=session.initialize(source,o,err);if(succeeded)succeeded=all_rounds(session,err);CHECK(succeeded!=short_one);
    if(short_one)CHECK(err.code==errc::resource_limit);}
  for(bool short_one:booleans){scored_spr_session session{};auto o=options(control);o.merge_bytes=merge_peak-uint64_t(short_one);
    bool succeeded=session.initialize(source,o,err);if(succeeded)succeeded=all_rounds(session,err);CHECK(succeeded!=short_one);
    if(!succeeded){CHECK(err.code==errc::resource_limit&&session.terminal());memory_budget fm{uint64_t{16}<<20};graph final{};
      CHECK(!session.snapshot_merged(final,{.memory=&fm},err));}}
  {scored_spr_session session{};CHECK(session.initialize(source,options(control),err));CHECK(prescribed_round(session,0,err));
    const auto* previous=session.incumbent();scored_spr_session_candidate candidates[4]{};specs(candidates,promotion_pairs[1]);candidates[1].id=candidates[0].id;
    CHECK(!session.run_round(err,candidates,4));CHECK(session.incumbent()==previous&&session.score()==5&&session.metrics().completed_rounds==1);
    CHECK(session.merge_observations().graphs_added==2);size_t count{};session.candidate_journal(count);CHECK(count==4);
    const auto* rows=session.round_journal(count);CHECK(count==2&&rows&&!rows[1].candidate_count&&!rows[1].completed);}
  {scored_spr_session fresh{};CHECK(fresh.initialize(source,options(control),err)&&all_rounds(fresh,err));}
  CHECK(control.current()==0&&saved.unchanged(source));
  {memory_budget common{uint64_t{32}<<20};load_options shared{.memory=&common};graph original{};CHECK(make_session_fixture(original,shared,err));
    frozen original_bytes{original};const auto before=common.current();
    {scored_spr_session session{};CHECK(session.initialize(original,options(common),err)&&all_rounds(session,err));
      bool same=true;original_bytes.transfer(original,nullptr,same);CHECK(same&&exact_score(original,6,err));}
    CHECK(common.current()==before&&common.scratch_current()==0);}
}

uint64_t private_peak(const scored_spr_session& session){uint64_t peak{};
  for(size_t i=0;i<5;++i)if(session.output_budget(i).peak>peak)peak=session.output_budget(i).peak;
  for(size_t i=0;i<4;++i)if(session.work_budget(i).peak>peak)peak=session.work_budget(i).peak;
  return peak;
}
void later_resource_and_commit_failures(){uint64_t candidate_cases{},commit_cases{};
  for(auto pool:pools)for(auto mode:modes){memory_budget sm{uint64_t{16}<<20},control{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};
    CHECK(make_failure_fixture(source,so,err)&&exact_score(source,4,err));frozen saved{source};uint64_t first_private{},later_private{},first_merge{},later_merge{};
    {scored_spr_session probe{};CHECK(probe.initialize(source,options(control,pool,mode),err));CHECK(failure_round(probe,0,err));
      CHECK(probe.score()==3&&probe.incumbent()->nodes.size()==8&&probe.merge_observations().graphs_added==2);
      first_private=private_peak(probe);first_merge=probe.metrics().merge_budget.peak;CHECK(failure_round(probe,1,err));
      CHECK(probe.score()==2&&probe.incumbent()->nodes.size()==9&&probe.merge_observations().graphs_added==3);
      later_private=private_peak(probe);later_merge=probe.metrics().merge_budget.peak;}
    printf("Session failure calibration pool=%u mode=%u private=%llu/%llu merge=%llu/%llu\n",unsigned(pool),unsigned(mode),
      (unsigned long long)first_private,(unsigned long long)later_private,(unsigned long long)first_merge,(unsigned long long)later_merge);
    for(bool short_one:booleans){scored_spr_session session{};auto o=options(control,pool,mode);o.job_bytes=later_private-uint64_t(short_one);
      bool success=session.initialize(source,o,err);if(success)success=failure_round(session,0,err);if(success)success=failure_round(session,1,err);
      CHECK(success!=short_one);if(!success)CHECK(err.code==errc::resource_limit);}
    {++candidate_cases;scored_spr_session session{};auto o=options(control,pool,mode);o.algorithm.max_node_site_work=16;
      CHECK(session.initialize(source,o,err)&&failure_round(session,0,err));const auto* previous=session.incumbent();frozen incumbent_bytes{*previous};
      // Three candidates need9*2 cells and genuinely fail Fitch admission;
      // one independently scored sibling suppresses a parent and stays8*2.
      scored_spr_session_candidate candidates[4]{};specs(candidates,failure_pairs[1]);constexpr scored_spr_pair retained_size{2,4};
      candidates[3].prescribed=&retained_size;CHECK(!session.run_round(err,candidates,4)&&err.code==errc::resource_limit);
      CHECK(session.terminal()&&session.incumbent()==previous&&session.generation()==1&&session.score()==3&&exact_score(*previous,3,err));
      CHECK(incumbent_bytes.unchanged(*previous));
      CHECK(session.metrics().completed_rounds==1&&session.merge_observations().graphs_added==2);
      size_t count{};const auto* jobs=session.last_round(count);uint64_t actual_failed{};
      if(jobs)for(size_t i=0;i<count;++i){CHECK(jobs[i].status!=scored_spr_status::pending&&jobs[i].status!=scored_spr_status::running);
        actual_failed+=jobs[i].status==scored_spr_status::failed&&jobs[i].problem.code==errc::resource_limit;}
      CHECK(actual_failed==3&&jobs&&jobs[3].status==scored_spr_status::scored&&session_exact_output(*previous,jobs[3],err));
      const auto* rows=session.round_journal(count);CHECK(rows&&count==2&&rows[0].completed&&!rows[1].completed&&!rows[1].promoted);
      memory_budget fm{uint64_t{16}<<20};graph final{};CHECK(!session.snapshot_merged(final,{.memory=&fm},err));}
    if(later_merge>first_merge){++commit_cases;scored_spr_session session{};auto o=options(control,pool,mode);o.merge_bytes=first_merge;
      CHECK(session.initialize(source,o,err)&&failure_round(session,0,err));const auto* previous=session.incumbent();frozen incumbent_bytes{*previous};
      CHECK(!failure_round(session,1,err)&&err.code==errc::resource_limit);
      CHECK(session.terminal()&&session.incumbent()==previous&&session.generation()==1&&session.score()==3&&exact_score(*previous,3,err));
      CHECK(incumbent_bytes.unchanged(*previous));
      CHECK(session.metrics().completed_rounds==1&&session.merge_observations().add_calls==3&&session.merge_observations().add_failures==1);
      size_t count{};const auto* jobs=session.last_round(count);if(jobs)for(size_t i=0;i<count;++i)CHECK(jobs[i].status==scored_spr_status::scored);
      const auto* rows=session.round_journal(count);CHECK(rows&&count==2&&rows[0].completed&&rows[1].selection.improved&&!rows[1].completed&&!rows[1].promoted);
      memory_budget fm{uint64_t{16}<<20};graph final{};CHECK(!session.snapshot_merged(final,{.memory=&fm},err));CHECK(!session.run_round(err));}
    CHECK(control.current()==0&&saved.unchanged(source));}
  printf("Session later failures: candidate=%llu merge=%llu\n",(unsigned long long)candidate_cases,(unsigned long long)commit_cases);
  CHECK(candidate_cases>0&&commit_cases>0);
}

void final_output_budgets(){memory_budget sm{uint64_t{16}<<20},control{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};
  CHECK(make_session_fixture(source,so,err));frozen saved{source};uint64_t final_peak{};
  {scored_spr_session session{};auto o=options(control);CHECK(session.initialize(source,o,err)&&all_rounds(session,err));
    const auto remaining=o.batch.aggregate_owned_bytes-session.metrics().owned_live_bytes;
    memory_budget excessive{remaining+1};graph rejected{};CHECK(!session.snapshot_merged(rejected,{.memory=&excessive},err));
    CHECK(err.code==errc::resource_limit&&!session.terminal()&&!rejected.finalized&&!excessive.current());
    memory_budget exact_admission{remaining};graph final{};CHECK(session.snapshot_merged(final,{.memory=&exact_admission},err));
    final_peak=exact_admission.peak();CHECK(session.metrics().aggregate_admission_bytes==o.batch.aggregate_owned_bytes);}
  CHECK(final_peak>1);
  for(bool short_one:booleans){scored_spr_session session{};CHECK(session.initialize(source,options(control),err)&&all_rounds(session,err));
    memory_budget fm{final_peak-uint64_t(short_one)};graph final{};CHECK(session.snapshot_merged(final,{.memory=&fm},err)!=short_one);
    if(short_one)CHECK(session.terminal()&&err.code==errc::resource_limit);else CHECK(validate_semantics(final,{.memory=&fm},err));}
  CHECK(control.current()==0&&saved.unchanged(source));
}

struct stop_context{ogi::stop_source* source{};bool go{};};
void* stop_thread(void* argument){auto& c=*static_cast<stop_context*>(argument);
  while(!ogi::atomic_load(&c.go,ogi::memory_order::acquire))sched_yield();c.source->request_stop();return nullptr;}
void cancellation(){memory_budget sm{uint64_t{16}<<20},control{uint64_t{32}<<20};load_options so{.memory=&sm};graph source{};error err{};
  CHECK(make_session_fixture(source,so,err));frozen saved{source};
  {ogi::stop_source stop{};scored_spr_session session{};auto o=options(control);o.batch.cancellation=stop.get_token();CHECK(session.initialize(source,o,err));
    CHECK(prescribed_round(session,0,err));const auto* previous=session.incumbent();CHECK(stop.request_stop());CHECK(!prescribed_round(session,1,err));
    CHECK(session.terminal()&&session.incumbent()==previous&&session.score()==5&&session.metrics().completed_rounds==1);
    CHECK(session.merge_observations().graphs_added==2);size_t count{};const auto* jobs=session.last_round(count);
    if(jobs)for(size_t i=0;i<count;++i)CHECK(jobs[i].status!=scored_spr_status::running&&jobs[i].status!=scored_spr_status::pending);}
  for(unsigned repeat=0;repeat<4;++repeat){ogi::stop_source stop{};scored_spr_session session{};auto o=options(control);o.batch.cancellation=stop.get_token();
    CHECK(session.initialize(source,o,err));stop_context context{&stop};pthread_t thread{};CHECK(pthread_create(&thread,nullptr,stop_thread,&context)==0);
    ogi::atomic_store(&context.go,true,ogi::memory_order::release);const bool success=prescribed_round(session,0,err);CHECK(pthread_join(thread,nullptr)==0);
    size_t count{};const auto* jobs=session.last_round(count);if(jobs)for(size_t i=0;i<count;++i)
      CHECK(jobs[i].status!=scored_spr_status::pending&&jobs[i].status!=scored_spr_status::running);
    CHECK(session.metrics().completed_rounds==(success?1:0)&&session.merge_observations().graphs_added==(success?2:1));}
  CHECK(control.current()==0&&saved.unchanged(source));
}
}

int main(){constexpr uint32_t worker_counts[]{1,4};for(auto sp:pools)for(auto sm:modes)for(auto tp:pools)for(auto tm:modes)for(uint32_t workers:worker_counts)
    promotions(sp,sm,tp,tm,workers);
  no_improvement_and_exhaustion();validation_and_budgets();later_resource_and_commit_failures();final_output_budgets();cancellation();
  if(!failures)printf("Scored SPR sessions: two actual promotions, replay/Sankoff, retirement and budgets passed\n");return failures?1:0;}
