#include "fitch_fixture.hpp"
#include "final_context_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_walk_response.hpp"
#include "../src/larch3_weighted_response.hpp"
#include "../src/larch3_checkpoint_response.hpp"
#include "../src/larch3_fanout_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace gd=larch3::grammar_detail;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
constexpr uint64_t invalid_steps[]{0,65};
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"final walk step guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=1;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
radius_spr_walk_options walk(uint64_t steps=64){return {2,64,steps,1979,0,0};}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle source{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,source,e)&&w.begin_merger("builder",source,h,r,e)&&w.drop_graph(source,e);}
bool payload(const graph& g,memory_budget& scratch,error& e){if(!g.finalized||g.root>=g.nodes.size()||g.nodes[g.root].kind!=node_kind::ua)return false;uint64_t leaves{},names{};
  for(uint64_t n=0;n<g.nodes.size();++n){for(int32_t p=1;p<=3;++p)if(fitch_test::base(g,n,p)!=(n==g.root?0:p==1?1:0))return false;
    if(g.nodes[n].kind==node_kind::leaf){const auto name=fc::name(g,n);if(name<'a'||name>'c'||(names&(uint64_t{1}<<(name-'a'))))return false;names|=uint64_t{1}<<(name-'a');++leaves;}}
  return leaves==3&&names==7&&validate_semantics(g,{.memory=&scratch},e)&&validate_semantics_dense(g,{.memory=&scratch},e);}
void cheap_and_grammar(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes(),held=w.reserved_bytes();
    for(const auto steps:invalid_steps){larch3::resident_merger_walk_report r{};CHECK(!w.walk_merger(h,1979,16,1,walk(steps),r,e)&&!r.initial.attempted&&e.code==errc::resource_limit);
      FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_budgeted_response(f,"copied",r)&&ftell(f)==0);fclose(f);
      auto weighted=walk(steps);weighted.selection=radius_spr_walk_selection::random_weighted;larch3::resident_merger_walk_report q{};
      CHECK(!w.walk_merger(h,1979,16,1,weighted,q,e)&&!q.initial.attempted);f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_weighted_response(f,"copied",q)&&ftell(f)==0);fclose(f);}
    larch3::resident_merger_walk_checkpoints_report checkpoint{};CHECK(!w.walk_merger_checkpoints(h,1979,16,1,walk(5),checkpoint,e)&&!checkpoint.initial.attempted&&e.code==errc::resource_limit);
    FILE* f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_checkpoints_response(f,"copied",checkpoint)&&ftell(f)==0);fclose(f);
    larch3::resident_merger_walk_report count{};CHECK(!w.walk_merger(h,1979,16,5,walk(),count,e)&&!count.initial.attempted&&e.code==errc::resource_limit);
    larch3::resident_merger_walk_fanout_report fanout{};CHECK(!w.walk_merger_fanout(h,1979,16,1,walk(),{2,64,51},fanout,e)&&!fanout.common.initial.attempted&&e.code==errc::resource_limit);
    CHECK(main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.reserved_bytes()==held);
    CHECK(gd::optimize_drift_numeric_rule(0).maximum==64&&gd::optimize_drift_numeric_rule(0,gd::optimize_drift_emission::checkpoints).maximum==4&&
      gd::budgeted_numeric_rule(49,6).guard==gd::budgeted_guard::steps&&gd::budgeted_numeric_rule(50,6).guard==gd::budgeted_guard::checkpoint_steps&&
      gd::budgeted_numeric_rule(51,6).guard==gd::budgeted_guard::steps&&gd::budgeted_numeric_rule(52,6).guard==gd::budgeted_guard::checkpoint_steps);
    larch3::command_frontend front{parse};const char* accepted[]{"merger_walk_neutral(builder,1979,1979,16,1,2,64,64);",
      "merger_walk_budgeted(builder,1979,1979,16,1,2,64,budget(64,0,0));","merger_walk_fanout(builder,1979,1979,16,1,2,64,search(64,0,0,50));",
      "merger_walk_weighted(builder,1979,1979,16,1,2,64,anneal(64,0,0,1000,900000));"};
    for(const auto* command:accepted)CHECK(front.begin(text(command),e)&&front.refine(4,e)==larch3::parse_status::ready);
    const char* rejected[]{"merger_walk_checkpoints(builder,1979,1979,16,1,2,64,budget(5,0,0));","merger_walk_checkpoints_fanout(builder,1979,1979,16,1,2,64,search(5,0,0,50));"};
    for(const auto* command:rejected)CHECK(front.begin(text(command),e)&&front.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"MAX_STEPS must be 1..4"));
  }CHECK(!main.current()&&!parse.current());}
void sixty_four(const char* path){memory_budget main{64*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::resident_merger_walk_report r{};const auto current=main.current(),held=w.reserved_bytes();
    REQUIRE(w.walk_merger(h,1979,16,1,walk(),r,e));const auto& row=r.phase.jobs[0];const auto& s=row.search;
    CHECK(r.completed&&r.operation.max_steps==64&&r.baseline_added==1&&r.endpoint_eligible==1&&r.endpoint_added==1&&s.attempted_steps==64&&s.completed_steps==64&&s.accepted_steps==64&&
      s.neutral_commits==64&&!s.profitable_commits&&!s.worsening_commits&&!s.worsening_spent&&s.score_known&&s.initial_score==1&&s.initial_ua_score==1&&s.score==1&&s.ua_score==1&&
      s.step_limit_reached&&!s.no_eligible&&row.working.trial_committed==64&&row.working.trial_started==row.working.trial_rolled_back+64&&
      r.endpoint[0].attempted&&r.endpoint[0].verified&&r.endpoint[0].added&&r.endpoint[0].nodes==6&&r.endpoint[0].edges==5&&r.endpoint[0].mutations==1&&
      r.merge.graphs_added==3&&r.merge.add_calls==3&&!r.merge.add_failures&&r.merge.source_nodes==18&&r.merge.source_edges==15&&
      !r.source_budget.current_bytes&&!r.controller.current_bytes&&!r.working[0].current_bytes&&!r.assigned[0].current_bytes&&main.current()==current&&w.reserved_bytes()==held);
    FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_budgeted_response(f,"copied",r));fclose(f);
    for(const auto steps:invalid_steps){auto bad=r;bad.operation.max_steps=bad.max_steps=steps;f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_walk_budgeted_response(f,"copied",bad)&&ftell(f)==0);fclose(f);}
    larch3::object_handle out{};larch3::resident_merger_prepared_publish_report pub{};larch3::resident_merger_retire_report retired{};
    REQUIRE(w.publish_merger_prepared("owned",h,out,pub,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(out,e);REQUIRE(g);CHECK(!retired.released.current_bytes&&payload(*g,scratch,e));
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_walk_budgeted_response(f,"copied",r));fclose(f);
  }CHECK(!main.current()&&!scratch.current());}
larch3::automatic_run_options policy(){larch3::automatic_run_options p{};p.total_iterations=3;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;
  auto& d=p.drift;d.enabled=true;d.mode=larch3::automatic_drift_mode::walk_only;d.every_step=false;d.max_attempts=1;d.sample_seed=1979;d.objective_source_bytes=16*mib;d.walk=walk();return p;}
void saved_policy(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=policy();larch3::resident_merger_auto_chunk_report r{};REQUIRE(w.begin_merger_automatic(h,12,p,r,e));p=r.operation;
    larch3::resident_merger_optimize_status_report before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.operation.drift.walk.max_steps==64&&!r.work.attempted_drifts);
    auto bad=before.state;bad.operation.drift.walk.max_steps=63;const saved old{bad};const saved owned{before.state};const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!w.collect_merger_auto_chunk(h,12,1,p,bad,r,e)&&!r.admitted&&e.code==errc::invalid_graph&&old.matches(bad)&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies);
    auto invalid=p;invalid.drift.max_attempts=5;CHECK(!w.begin_merger_automatic(h,12,invalid,r,e)&&!r.admitted&&e.code==errc::resource_limit&&main.current()==current&&main.allocation_count()==allocations);
    REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(owned.matches(after.state));FILE* f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",after));fclose(f);
    for(unsigned i=0;i<3;++i){auto copied=after;if(i==0)copied.state.operation.drift.walk.max_steps=0;if(i==1)copied.state.operation.drift.walk.max_steps=65;if(i==2)copied.state.operation.drift.every_step=true;
      f=tmpfile();REQUIRE(f);CHECK(!larch3::write_merger_optimize_status_response(f,"copied",copied)&&ftell(f)==0);fclose(f);}
    auto disabled=after;disabled.state.operation.drift.enabled=false;disabled.state.operation.drift.walk.max_steps=__UINT64_MAX__;
    f=tmpfile();REQUIRE(f);CHECK(larch3::write_merger_optimize_status_response(f,"copied",disabled));fclose(f);
  }CHECK(!main.current());}
void once(const char* path){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle prior{};larch3::resident_merger_prepared_publish_report published{};
    REQUIRE(w.publish_merger_prepared("prior",h,prior,published,e));const auto* original=w.graph_view(prior,e);REQUIRE(original);fitch_test::frozen frozen{*original};larch3::command_frontend f{parse};
    REQUIRE(f.begin(text("merger_walk_budgeted(builder,1979,1979,16,1,2,64,budget(64,0,0));drop(prior);"),e)&&f.refine(4,e)==larch3::parse_status::ready);
    int pipes[2]{};REQUIRE(!pipe(pipes)&&!close(pipes[0]));const auto handler=signal(SIGPIPE,SIG_IGN);REQUIRE(handler!=SIG_ERR);FILE* output=fdopen(pipes[1],"w");REQUIRE(output&&!setvbuf(output,nullptr,_IONBF,0));
    larch3::dispatch_result d{};CHECK(!f.dispatch(w,output,d,e)&&d.committed_commands==1&&e.code==errc::io&&frozen.unchanged(*original)&&w.object_count()==1);fclose(output);signal(SIGPIPE,handler);
    const auto code=e.code;const auto offset=e.offset;const auto current=main.current(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();
    CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&e.code==code&&e.offset==offset&&main.current()==current&&main.allocation_count()==allocations&&main.tracked_copy_bytes()==copies&&w.object_count()==1);
    larch3::object_handle out{};larch3::resident_merger_retire_report retired{};REQUIRE(w.publish_merger_prepared("owned",h,out,published,e));
    CHECK(published.common.merge.graphs_added==3&&published.common.merge.source_nodes==18&&published.common.merge.source_edges==15&&!published.common.merge.add_failures);
    REQUIRE(w.retire_merger(h,retired,e));const auto* graph=w.graph_view(out,e);REQUIRE(graph);CHECK(!retired.released.current_bytes&&payload(*graph,scratch,e)&&frozen.unchanged(*original));
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){CHECK(larch3::final_walk_step_capacity==64);char directory[]="/tmp/ogi-final-walk-step-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(constant(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  cheap_and_grammar(path);sixty_four(path);saved_policy(path);once(path);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("final-only 64-step guards pass");return failures?1:0;}
