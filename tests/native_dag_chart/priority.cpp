#include "fixture_graph.hpp"
#include <ogi_phylo/chart_spr_guidance.hpp>
#include <ogi_phylo/radius_spr_optimizer.hpp>
#include <ogi_phylo/sampling.hpp>

// Source-authored integration controls. An A,A,C,C star has TOTAL2 with
// reference A. With one source visit, starting at A cannot improve TOTAL;
// starting at C can join the other C for TOTAL1 and actual UA0.
namespace t=native_chart_test;
using namespace ogi_phylo;
namespace {
t::fixture star(){
  t::fixture f{};f.name="source priority AACC";f.reference="A";f.node_count=6;
  t::add(f,0,1,0);for(size_t i=2;i<6;++i)t::add(f,1,i,i-2);
  f.names[2]="a";f.names[3]="b";f.names[4]="c";f.names[5]="d";
  f.states[4]=f.states[5]="C";return f;
}
struct hint {const graph* source{};const uint64_t* nodes{};size_t count{};};
chart_spr_guidance_result guidance(const graph& source){
  t::stage="copied chart guidance";error err{};
  memory_budget controller{32*t::mib},scratch{32*t::mib},working{32*t::mib},query{32*t::mib};
  dag_fitch_chart chart{};dag_fitch_chart_metrics metrics{};
  NC_CHECK(chart.initialize(source,source,controller,scratch,{},metrics,err));
  NC_CHECK(chart.solve(scratch,metrics,err)&&metrics.optimal&&metrics.best_score==2);
  working_tree main{};NC_CHECK(main.initialize(source,t::options(working),err));
  uint64_t mapping[6]{};dag_fitch_chart_node_metrics rows[6]{};
  for(uint64_t n=0;n<6;++n){mapping[n]=n;NC_CHECK(chart.inspect_node(n,rows[n],err));}
  chart_spr_guidance_options options{};options.top_k=2;
  chart_spr_guidance_result result{};chart_spr_guidance_report report{};
  NC_CHECK(rank_chart_spr_sources(source,main,mapping,6,rows,6,query,options,result,report,err));
  NC_CHECK(result.ready&&result.count==2&&result.priority_source==&source&&result.chart_source==&source);
  NC_CHECK(result.work_sources[0]==4&&result.work_sources[1]==5&&report.completed);
  NC_CHECK(result.selected[0].frozen_attachment_records==1&&result.selected[0].attachment_records_available);
  NC_CHECK(!report.positive_gap_rows&&report.selected_sources==2&&report.work&&query.current()==0);
  for(unsigned control=0;control<4;++control){
    auto limited=options;auto changed=mapping[4];
    dag_fitch_chart_node_metrics unavailable[6]{};const auto* input=rows;
    if(control==0)mapping[4]=3;
    if(control==1)limited.max_work=1;
    if(control==2){limited.require_inside_gap=true;input=unavailable;
      for(uint64_t n=0;n<6;++n)unavailable[n].source_node=n;}
    ogi::stop_source cancellation{};if(control==3)cancellation.request_stop();
    chart_spr_guidance_result failed{};chart_spr_guidance_report observed{};
    NC_CHECK(!rank_chart_spr_sources(source,main,mapping,6,input,6,query,limited,failed,observed,err,
      control==3?cancellation.get_token():ogi::stop_token{}));
    NC_CHECK(!failed.ready&&!failed.count&&!query.current());mapping[4]=changed;
  }
  return result;
}
fitch_options algorithm(){fitch_options o{};o.tile_sites=2;o.max_active_sites=32;
  o.max_node_site_work=1000000;o.numeric_source_removal=true;return o;}
radius_spr_optimizer_options policy(){radius_spr_optimizer_options o{};
  o.radius=2;o.max_passes=1;o.max_commits=1;o.source_batch=1;
  o.max_source_visits=1;o.max_pairs=1000;o.max_publication_work=1000000;
  o.include_ancestors=true;o.normalize_zero_edges=false;return o;}
bool run(const graph& input,radius_spr_optimizer_options options,hint priority,graph& output,
    memory_budget& output_memory,radius_spr_optimizer_report& report){
  error err{};memory_budget controller{32*t::mib},working{32*t::mib},score{32*t::mib};
  bool accepted{};
  {
    sampling_executor executor{};
    sampling_batch_options batch{.memory=&controller,.workers=1,.aggregate_owned_bytes=512*t::mib};
    NC_CHECK(executor.initialize(8,batch,err));working_tree main{};
    NC_CHECK(main.initialize(input,t::options(working),err,{2}));
    const auto before_nodes=main.node_slots(),before_edges=main.edge_slots();
    radius_spr_optimizer_lane lane{&score};radius_spr_optimizer_job job{};
    job.working=&main;job.algorithm=algorithm();job.operation=options;
    job.priority_source=priority.source;job.initial_priority_sources=priority.nodes;job.initial_priority_count=priority.count;
    job.lanes=&lane;job.lane_count=1;job.output=&output;job.output_options=t::options(output_memory);
    job.output_options.root_boundary=main.boundary();
    accepted=executor.run_radius_spr_optimizer(job,err);report=job.report;
    NC_CHECK(!main.trial_pending());
    if(!accepted){NC_CHECK(err.code!=errc::none&&!output.finalized);
      NC_CHECK(main.node_slots()==before_nodes&&main.edge_slots()==before_edges);
      NC_CHECK(main.live_node_count()==input.nodes.size());}
    executor.stop();
  }
  NC_CHECK(!controller.current()&&!working.current()&&!score.current());return accepted;
}
void controls(){
  t::stage="initial source priority";error err{};const auto f=star();
  memory_budget source_memory{32*t::mib};graph source{};t::build_fixture(f,source_memory,source,err);
  const auto fingerprint=t::fingerprint(source);const auto ranked=guidance(source);const bool variants[]{false,true};
  for(bool guided:variants){
    memory_budget output_memory{32*t::mib},scratch{32*t::mib};graph output{};
    const hint priority=guided?hint{ranked.priority_source,ranked.work_sources,size_t(ranked.count)}:hint{};
    radius_spr_optimizer_report report{};NC_CHECK(run(source,policy(),priority,output,output_memory,report));
    NC_CHECK(report.published&&report.score_known&&!report.converged&&report.sources_visited==1);
    NC_CHECK(report.initial_score==2&&report.score==(guided?1:2)&&report.ua_score==0);
    NC_CHECK(report.initial_priority_applied==guided&&report.initial_priority_sources==(guided?2:0));
    NC_CHECK(report.accepted_moves==(guided?1:0)&&report.neutral_commits==0);
    NC_CHECK(report.verification.score==report.score&&report.verification.ua_score==report.ua_score);
    t::exact_leaf_observations(f,output,err);NC_CHECK(validate_semantics(output,t::options(scratch),err));
    NC_CHECK(!scratch.current()&&t::fingerprint(source)==fingerprint);
  }
  t::stage="priority basis refuses before mutation";
  for(unsigned control=0;control<7;++control){
    memory_budget output_memory{32*t::mib};graph output{},foreign{};
    auto o=policy();uint64_t chosen[]{4,5};hint priority{&source,chosen,2};
    switch(control){case 0:chosen[1]=4;break;case 1:chosen[0]=6;break;
      case 2:chosen[0]=source.root;break;case 3:chosen[0]=1;break;
      case 4:o.normalize_zero_edges=true;break;case 5:priority.source=&foreign;break;
      case 6:priority.count=65;break;}
    radius_spr_optimizer_report report{};NC_CHECK(!run(source,o,priority,output,output_memory,report));
    NC_CHECK(!output_memory.current()&&t::fingerprint(source)==fingerprint);
  }
}
}
int main(){controls();puts("native chart SPR priority Source controls PASS");}
