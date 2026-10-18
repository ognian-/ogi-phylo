#include "scored_spr_fixture.hpp"
using namespace scored_spr_test;
namespace {
int failures{};void check(bool value,int line){if(!value){printf("Scored SPR assertion failed at %d\n",line);++failures;}}
#define CHECK(x) check(bool(x),__LINE__)
void crossing(storage_backend sp,storage_backend op,genome_mode sm,genome_mode om,bool collision){
  memory_budget memory{uint64_t{32}<<20};
  {load_options o{.memory=&memory,.storage=sp,.genomes=sm,.force_hash_collisions=collision};graph source{};error err{};CHECK(scored_fixture(source,o,err));
    frozen saved{source};const auto* stable_node=&source.nodes[5];const auto* stable_edge=&source.edges[0];
    constexpr scored_spr_pair pairs[]{{5,5},{0,4},{2,4},{5,7}};output_record result{};auto work=job(result,source,17,pairs,4,op,om,collision);
    CHECK(score_spr_candidate(work,err));CHECK(work.status==scored_spr_status::scored&&work.metrics.attempted==4&&work.metrics.rejected==3&&work.metrics.accepted==1);
    CHECK(work.metrics.initial_state==seed(1979,17)&&work.metrics.final_state==work.metrics.initial_state);
    for(size_t i=0;i<4;++i){const auto& p=result.proposals[i];CHECK(p.attempt==i+1&&p.src==pairs[i].src&&p.dst==pairs[i].dst);
      CHECK(p.state_before==work.metrics.initial_state&&p.state_after==work.metrics.initial_state&&p.accepted==(i==3));CHECK(p.code==(i==3?errc::none:errc::invalid_graph));}
    CHECK(exact_output(source,work,err)&&work.metrics.reassignment.score==1&&work.metrics.reassignment.source_score>=1);
    CHECK(work.metrics.working.planned_additional_node_slots==1&&work.metrics.working.inventory_growths==0);
    CHECK(saved.unchanged(source)&&stable_node==&source.nodes[5]&&stable_edge==&source.edges[0]);
    const auto* sn=&result.snapshot.nodes[0];const auto* on=&result.output.nodes[0];tree_fitch owner{};CHECK(owner.initialize(result.snapshot,work.options.snapshot,err));
    CHECK(owner.verify(result.output,work.options.output,{},err));CHECK(sn==&result.snapshot.nodes[0]&&on==&result.output.nodes[0]);
    CHECK(!score_spr_candidate(work,err));CHECK(saved.unchanged(source));
  }CHECK(memory.current()==0&&memory.scratch_current()==0);
}
void scores_selection(){memory_budget memory{uint64_t{32}<<20};load_options o{.memory=&memory};graph bad{},good{};error err{};
  CHECK(scored_fixture(bad,o,err));CHECK(scored_fixture(good,o,err,true));constexpr scored_spr_pair pairs[4]{{5,7},{7,5},{4,6},{4,7}};
  output_record records[4]{};scored_spr_job jobs[4]{};for(size_t i=0;i<4;++i){jobs[i]=job(records[i],bad,9-i,&pairs[i],1);CHECK(score_spr_candidate(jobs[i],err));CHECK(exact_output(bad,jobs[i],err));}
  CHECK(jobs[0].metrics.reassignment.score==1&&jobs[1].metrics.reassignment.score==1&&jobs[2].metrics.reassignment.score==2);
  scored_spr_selection selected{};CHECK(select_scored_spr(jobs,4,2,selected,err));CHECK(selected.improved&&selected.id==8&&selected.slot==1&&selected.score==1);
  CHECK(select_scored_spr(jobs,4,1,selected,err)&&!selected.improved&&selected.score==1);
  constexpr scored_spr_status statuses[]{scored_spr_status::pending,scored_spr_status::running,scored_spr_status::failed,scored_spr_status::cancelled};
  for(auto status:statuses){
    auto saved=jobs[3].status;jobs[3].status=status;CHECK(!select_scored_spr(jobs,4,2,selected,err));jobs[3].status=saved;}
  jobs[3].id=jobs[0].id;CHECK(!select_scored_spr(jobs,4,2,selected,err));jobs[3].id=6;
  constexpr scored_spr_pair worse{6,2},equal{4,2};output_record more[2]{};auto a=job(more[0],good,0,&worse,1),b=job(more[1],good,1,&equal,1);
  CHECK(score_spr_candidate(a,err)&&score_spr_candidate(b,err));CHECK(exact_output(good,a,err)&&exact_output(good,b,err));
  CHECK(a.metrics.reassignment.score==2&&b.metrics.reassignment.score==1);scored_spr_job not_better[]{a,b};
  CHECK(select_scored_spr(not_better,2,1,selected,err)&&!selected.improved&&selected.score==1);
}
void random_exhaustion_and_limits(){memory_budget memory{uint64_t{32}<<20};load_options o{.memory=&memory};graph source{},single{};error err{};
  CHECK(scored_fixture(source,o,err));CHECK(single_leaf(single,o,err));frozen saved{source};
  for(uint64_t id=0;id<8;++id){output_record result{};auto work=job(result,source,id);CHECK(score_spr_candidate(work,err));CHECK(exact_output(source,work,err));
    uint64_t state=seed(1979,id);for(uint64_t a=0;a<work.metrics.attempted;++a){const auto& p=result.proposals[a];CHECK(p.state_before==state);
      const auto src=draw(state)%8,dst=draw(state)%8;CHECK(p.src==src&&p.dst==dst&&p.state_after==state);}CHECK(work.metrics.final_state==state);}
  {output_record result{};auto work=job(result,single,0);work.options.max_attempts=7;CHECK(score_spr_candidate(work,err));
    CHECK(work.status==scored_spr_status::exhausted&&work.metrics.attempted==7&&work.metrics.rejected==7&&!work.metrics.accepted);
    CHECK(!result.snapshot.finalized&&!result.output.finalized&&work.metrics.working.exhausted==1);scored_spr_selection s{};
    CHECK(select_scored_spr(&work,1,0,s,err)&&!s.improved);}
  constexpr scored_spr_pair accepted{5,7};
  for(unsigned variant=0;variant<18;++variant){output_record result{};auto work=job(result,source,0,&accepted,1);memory_budget tiny{1};
    if(variant==0)work.options.snapshot.memory=&tiny;if(variant==1)work.options.output.memory=&tiny;
    if(variant==2)work.options.snapshot.memory=&memory;if(variant==3)work.options.output.memory=&memory;
    if(variant==4)work.options.output.memory=work.options.snapshot.memory;if(variant==5)work.snapshot=work.output;
    if(variant==6)work.snapshot=&source;if(variant==7)work.output=&source;if(variant==8)work.proposals=nullptr;
    if(variant==9)work.proposal_capacity=0;if(variant==10)work.options.max_attempts=0;if(variant==11)work.options.algorithm.tile_sites=0;
    if(variant==12)work.options.prescribed_count=65;if(variant==13)work.options.prescribed=nullptr;
    if(variant==14)work.options.snapshot.workers=0;if(variant==15){work.options.prescribed=nullptr;work.options.prescribed_count=0;
      work.options.max_attempts=__UINT64_MAX__;work.proposal_capacity=__SIZE_MAX__;}
    if(variant==16)work.proposals=reinterpret_cast<scored_spr_proposal*>(&source);
    if(variant==17)work.proposals=reinterpret_cast<scored_spr_proposal*>(&result.output);
    CHECK(!score_spr_candidate(work,err));CHECK(saved.unchanged(source));}
  {output_record result{};auto work=job(result,source,0,&accepted,1);ogi::stop_source stop{};CHECK(stop.request_stop());
    CHECK(!score_spr_candidate(work,err,stop.get_token())&&work.status==scored_spr_status::cancelled);CHECK(saved.unchanged(source));}
}
void narrow_eligibility(){for(unsigned kind=0;kind<3;++kind){memory_budget sm{uint64_t{16}<<20};load_options o{.memory=&sm};graph source{};error err{};
  CHECK(source.initialize({.nodes=kind==2?uint64_t{4}:uint64_t{3},.edges=kind==2?uint64_t{3}:uint64_t{2},.strings=3,.samples=2},o,err));
  source.strings[0]='A';source.strings[1]='a';source.strings[2]='b';source.reference_sequence={0,1};source.samples[0]={1,1};source.samples[1]={2,1};
  source.edges[0]={.parent=0,.child=1};source.edges[1]={.parent=kind==0?uint64_t{0}:uint64_t{1},.child=2,.clade=kind==0?uint64_t{1}:uint64_t{0}};
  if(kind==2)source.edges[2]={.parent=1,.child=3,.clade=1};
  const auto first=kind==0?uint64_t{1}:uint64_t{2};for(uint64_t n=first;n<source.nodes.size();++n){source.nodes[n].sample_count=1;source.nodes[n].samples_begin=n-first;
    source.nodes[n].compat_sample_present=true;source.nodes[n].compat_sample=source.samples[n-first];}
  CHECK(finalize_graph(source,o,err)&&validate_semantics(source,o,err));
  if(kind==2)source.nodes[3].compat_sample=source.nodes[2].compat_sample;
  frozen saved{source};output_record out{};auto j=job(out,source,0);CHECK(!score_spr_candidate(j,err));
  CHECK(j.status==scored_spr_status::failed&&saved.unchanged(source));CHECK(err.code==(kind==2?errc::invalid_graph:errc::unsupported));}}
void exact_budgets_and_lifetime(storage_backend pool,genome_mode mode){
  memory_budget source_memory{uint64_t{32}<<20};load_options so{.memory=&source_memory};graph source{};error err{};CHECK(scored_fixture(source,so,err));frozen saved{source};
  constexpr scored_spr_pair pair{5,7};uint64_t work_peak{},output_peak{};
  {output_record probe{};auto j=job(probe,source,0,&pair,1,pool,mode);CHECK(score_spr_candidate(j,err));work_peak=probe.work_memory.peak();output_peak=probe.output_memory.peak();}
  for(unsigned kind=0;kind<3;++kind){memory_budget wm{work_peak-uint64_t(kind==1)},om{output_peak-uint64_t(kind==2)};
    {graph snapshot{},out{};scored_spr_proposal proposals[1]{};scored_spr_job j{.incumbent=&source,.snapshot=&snapshot,.output=&out,
      .options={.snapshot={.memory=&wm,.storage=pool,.genomes=mode},.output={.memory=&om,.storage=pool,.genomes=mode},.prescribed=&pair,.prescribed_count=1},
      .proposals=proposals,.proposal_capacity=1};CHECK(score_spr_candidate(j,err)==(kind==0));if(kind)CHECK(err.code==errc::resource_limit);else CHECK(exact_output(source,j,err));}
    CHECK(wm.current()==0&&om.current()==0&&saved.unchanged(source));}
  output_record retained{};
  {memory_budget sm{uint64_t{32}<<20};load_options o{.memory=&sm};graph borrowed{};CHECK(scored_fixture(borrowed,o,err));auto j=job(retained,borrowed,0,&pair,1,pool,mode);CHECK(score_spr_candidate(j,err));CHECK(exact_output(borrowed,j,err));}
  load_options sn{.memory=&retained.work_memory,.storage=pool,.genomes=mode},on{.memory=&retained.output_memory,.storage=pool,.genomes=mode};
  CHECK(validate_semantics(retained.snapshot,sn,err)&&validate_semantics(retained.output,on,err));uint64_t score{},ua{};CHECK(exact(retained.snapshot,retained.output,score,ua,err)&&score==1);
}
}
int main(){for(auto sp:pools)for(auto op:pools)for(auto sm:modes)for(auto om:modes)for(bool collision:booleans)crossing(sp,op,sm,om,collision);
  scores_selection();random_exhaustion_and_limits();narrow_eligibility();for(auto pool:pools)for(auto mode:modes)exact_budgets_and_lifetime(pool,mode);
  if(!failures)printf("Scored SPR independent replay/Sankoff/selection tests passed\n");return failures?1:0;}
