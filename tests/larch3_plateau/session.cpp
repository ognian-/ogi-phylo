#include "../native_dag_chart/fixture_graph.hpp"
#include "../../src/larch3_plateau_session.hpp"
#include <larch3/dag_fitch_chart_extension.hpp>
#include <larch3/larch3_workspace.hpp>
#include <larch3/save_native.hpp>
#include <ftw.h>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;

void checked(bool value,const error& err) {
  if(!value)fprintf(stderr,"plateau session error %u: %s\n",unsigned(err.code),err.message);
  NC_CHECK(value);
}

fixture literal(char key) {
  // G1 five-tip example. X and Y tie at seven, W costs eight, Z costs six.
  fixture f{"shared", "AAAA", 10};
  const char* names[]{"a","b","c","d","z"};
  const char* states[]{"CCCC","CCAA","AACA","AAAC","AAAA"};
  for(size_t i=0;i<5;++i){
    f.names[i+5]=names[i];
    f.states[i+5]=states[i];
  }
  add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);
  add(f,2,3,0);
  if(key=='W'){
    add(f,2,6,1);add(f,3,4,0);add(f,3,5,1);
    add(f,4,7,0);add(f,4,8,1);
  }else{
    add(f,2,4,1);add(f,3,5,0);
    add(f,3,key=='X'?7:key=='Y'?8:6,1);
    add(f,4,key=='Z'?7:6,0);add(f,4,key=='Y'?7:8,1);
    f.states[3]=key=='X'?"AACA":key=='Y'?"AAAC":"CCAA";
  }
  return f;
}

void record(const char* path,fixture f) {
  memory_budget provider{32*mib};
  graph graph;
  error err{};
  build_fixture(f,provider,graph,err);
  checked(save_native(graph,path,provider,err),err);
}

void embeds(const char* original,const char* extended) {
  memory_budget load{64*mib},retained{8*mib},scratch{16*mib};
  workspace reader{load,{}};
  object_handle before{},after{};
  error err{};
  checked(reader.load("old",original,before,err),err);
  checked(reader.load("new",extended,after,err),err);
  const auto* old=reader.graph_view(before,err);
  const auto* next=reader.graph_view(after,err);
  NC_CHECK(old&&next);
  dag_fitch_chart_extension map;
  dag_fitch_chart_extension_report report{};
  checked(map.initialize(*old,*next,retained,scratch,{},report,err),err);
  NC_CHECK(report.completed&&report.observations_preserved&&report.productions_preserved);
}

void exercise() {
  error err{};
  const auto end=clock_ns()+60'000'000'000ULL;
  plateau_options p{.source="X.pb",.memory_mib=1920,.spr_seconds=0,.seconds=24,.threads=1,
                    .adaptive_chart=true,.clade_exchange=true};
  stage="persistent-additive-admission";
  plateau_session session;
  checked(session.open(p,end,err,{.jobs_per_slice=1}),err);
  plateau_snapshot old{},tie{},more{},gain{};
  checked(session.verify_member("reassigned.pb",err),err);
  NC_CHECK(!session.verify_member("Y.pb",err)&&err.code==errc::invalid_graph);
  checked(session.checkpoint("base",old,err),err);
  NC_CHECK(old.best.checked&&old.exact&&old.total==7&&old.generation==0&&old.chart_work);
  NC_CHECK(old.reserved_bytes==session.reserved_bytes()&&old.reserved_bytes<1024*mib);
  checked(session.admit("Y.pb","tie",tie,err),err);
  NC_CHECK(tie.accepted&&tie.generation==1&&tie.exact&&tie.total==7&&tie.edges>old.edges);
  checked(session.admit("W.pb","more",more,err),err);
  NC_CHECK(more.accepted&&more.generation==2&&more.total==7&&more.edges>tie.edges);
  NC_CHECK(more.chart_work>tie.chart_work&&tie.chart_work>old.chart_work);
  NC_CHECK(more.membership_work>tie.membership_work&&more.trace_retained>0&&more.trace_work>0);
  embeds("X.pb","more/source.pb");
  embeds("Y.pb","more/source.pb");
  embeds("W.pb","more/source.pb");
  stage="rejected-observations-preserve-grammar";
  plateau_snapshot refused{};
  NC_CHECK(!session.admit("wrong.pb","refused",refused,err)&&!refused.best.checked);
  checked(session.checkpoint("intact",refused,err),err);
  NC_CHECK(refused.exact&&refused.generation==more.generation&&refused.total==7);
  embeds("more/source.pb","intact/source.pb");
  stage="attainment-and-sliced-menu";
  checked(session.admit("Z.pb","gain",gain,err),err);
  NC_CHECK(gain.accepted&&gain.generation==3&&gain.exact&&gain.total==6&&gain.best.total==6);
  embeds("more/source.pb","gain/source.pb");
  embeds("Z.pb","gain/source.pb");
  p.out="first";
  plateau_snapshot first{},second{};
  checked(session.advance_slice(p,first,err),err);
  NC_CHECK(first.exact&&first.total==6&&!first.best.qualified&&first.jobs==1);
  p.out="second";
  checked(session.advance_slice(p,second,err),err);
  NC_CHECK(second.exact&&second.total==6&&!second.best.qualified&&second.jobs==2);
  NC_CHECK(second.producer_work>=first.producer_work&&second.chart_work>=first.chart_work);
  embeds("gain/source.pb","second/source.pb");
  session.close();
  NC_CHECK(!session.reserved_bytes()&&!session.checkpoint("invalid",second,err)&&!second.best.checked);

  stage="dag-bootstrap-and-dag-seeding";
  p.source="more/source.pb";
  checked(session.open(p,end,err),err);
  checked(session.verify_member("more/witness.pb",err),err);
  checked(session.verify_member("Y.pb",err),err);
  NC_CHECK(!session.verify_member("Z.pb",err)&&err.code==errc::invalid_graph);
  checked(session.checkpoint("restored",old,err),err);
  NC_CHECK(old.total==7&&old.exact);
  embeds("more/source.pb","restored/source.pb");
  checked(session.admit("gain/source.pb","expanded",gain,err),err);
  NC_CHECK(gain.accepted&&gain.total==6&&gain.exact);
  embeds("gain/source.pb","expanded/source.pb");
  session.close();

  stage="pending-repair-retains-last-durable-grammar";
  p.source="X.pb";
  checked(session.open(p,end,err,{.repair_slices=1}),err);
  checked(session.checkpoint("committed",old,err),err);
  checked(session.admit("Z.pb","pending",gain,err),err);
  NC_CHECK(gain.accepted&&gain.pending&&gain.exhausted&&!gain.exact&&gain.generation==1);
  NC_CHECK(gain.best.checked&&!gain.best.qualified&&gain.best.total==6);
  NC_CHECK(access("pending/witness.pb",F_OK)!=0&&access("committed/witness.pb",F_OK)==0);
  embeds("committed/source.pb","pending/source.pb");
  embeds("Z.pb","pending/source.pb");
  p.out="unavailable";
  NC_CHECK(!session.advance_slice(p,second,err)&&err.code==errc::resource_limit&&!second.best.checked);
  {
    auto repair=p;
    repair.repair=repair.path_releases=true;
    repair.out="literal";
    checked(session.repair_literal(repair,second,err),err);
    NC_CHECK(second.best.checked&&second.best.total==6&&second.pending&&second.exhausted);
    NC_CHECK(!second.exact&&!second.accepted&&second.generation==gain.generation);
    NC_CHECK(second.jobs==1&&second.chart_work==gain.chart_work&&second.combinations==gain.combinations);
    NC_CHECK(second.producer_work>0&&second.producer_work<=repair.path_work);
    embeds("pending/source.pb","literal/source.pb");
    repair.out="duplicate";
    NC_CHECK(!session.repair_literal(repair,second,err)&&err.code==errc::resource_limit);
  }
  session.close();
  p.source="committed/source.pb";
  checked(session.open(p,end,err),err);
  checked(session.checkpoint("restart",old,err),err);
  NC_CHECK(old.total==7&&old.exact);
  session.close();

  stage="paused-repair-resumes-before-next-menu";
  p.source="X.pb";
  checked(session.open(p,end,err,{.jobs_per_slice=1}),err);
  checked(session.admit("Z.pb","paused",gain,err,1),err);
  NC_CHECK(gain.accepted&&gain.pending&&!gain.exhausted&&!gain.exact&&gain.best.total==6);
  p.out="resumed";
  checked(session.advance_slice(p,second,err),err);
  NC_CHECK(second.exact&&!second.pending&&second.total==6&&second.jobs==1);
  NC_CHECK(second.generation==gain.generation&&second.chart_work>gain.chart_work);
  embeds("paused/source.pb","resumed/source.pb");
  session.close();

  stage="one-complete-unchanged-menu-spans-slices";
  p.source="Z.pb";
  checked(session.open(p,end,err,{.jobs_per_slice=1}),err);
  for(unsigned i=1;i<=7;++i){
    char folder[32]{};
    NC_CHECK(snprintf(folder,sizeof(folder),"slice-%u",i)>0);
    p.out=folder;
    checked(session.advance_slice(p,second,err),err);
    NC_CHECK(second.jobs==i&&second.exact&&second.total==6);
    NC_CHECK(second.rounds==(i==7?1u:0u)&&second.best.qualified==(i==7));
  }
}

int erase(const char* path,const struct stat*,int,struct FTW*) {return remove(path);}
} // namespace

int main() {
  char folder[]="/tmp/larch3-plateau-session-XXXXXX";
  NC_CHECK(mkdtemp(folder)&&!chdir(folder));
  record("X.pb",literal('X'));record("Y.pb",literal('Y'));
  record("W.pb",literal('W'));record("Z.pb",literal('Z'));
  auto same=literal('X');same.states[3]="AAAA";
  record("reassigned.pb",same);
  auto wrong=literal('Y');wrong.states[5]="GCCC";
  record("wrong.pb",wrong);
  exercise();
  NC_CHECK(!chdir("/")&&!nftw(folder,erase,16,FTW_DEPTH|FTW_PHYS));
  puts("persistent plateau session checks passed");
}
