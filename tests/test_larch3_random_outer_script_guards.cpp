#include "collect_all_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_automatic_response.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace ac=all_collect_test;
namespace fc=final_context_test;
namespace gd=larch3::grammar_detail;
namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using report=larch3::resident_merger_random_rounds_report;
using status=larch3::resident_merger_optimize_status_report;
int failures{};
void check(bool good,int line) { if(!good) { fprintf(stderr,"random outer script guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if(!(v)) { check(false,__LINE__); return; } } while(false)
template<class T> struct saved {
  unsigned char bytes[sizeof(T)]{};explicit saved(const T& value) { memcpy(bytes,&value,sizeof value); }
  bool matches(const T& value) const { return !memcmp(bytes,&value,sizeof value); }
};
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak; }
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
larch3::workspace_options options() {
  larch3::workspace_options o{};o.storage=storage_backend::chain;o.workers=1;o.aggregate_bytes=512*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=8*mib;o.score_bytes=0;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;
}
fc::model two_leaf() {
  fc::model m{};m.nodes=4;for(unsigned n=1;n<4;++n)m.state[n][0]=1;m.name[2]='a';m.name[3]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);return m;
}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e) {
  larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);
}
bool ready(larch3::command_frontend& f,const char* source,error& e,unsigned workers=4) {
  return f.begin(text(source),e)&&f.refine(workers,e)==larch3::parse_status::ready;
}
bool command(char* out,size_t capacity,const char* name,const char* mode,const char* const v[9]) {
  const int n=snprintf(out,capacity,"merger_optimize_random(%s,%s,%s,%s,sampling(%s,%s,%s),random(%s,%s,%s,%s));",
    name,v[0],v[1],v[2],mode,v[3],v[4],v[5],v[6],v[7],v[8]);return n>0&&size_t(n)<capacity;
}
struct probe {
  bool meaning{};uint64_t calls{};
  grammar::status outer{},sampling{},random{},wrong_parent{};
  gd::optimize_random_command_syntax command{};gd::optimize_sampling_syntax source{};gd::optimize_random_syntax policy{};
};
ckit::options grammar_options() {
  ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;return o;
}
grammar::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
                            ckit::fact_value& output,ckit::diagnostic&) noexcept {
  auto& p=*static_cast<probe*>(opaque);CHECK(!action&&count==2&&inputs);++p.calls;output.words[14]=9;return grammar::native_result::ready;
}
void rule(ckit::context& c,ckit::delta& d,void* opaque) noexcept {
  auto& p=*static_cast<probe*>(opaque);
  if(p.meaning) {
    const grammar::input_binding inputs[]{{c.subject().handle,true},{{},false}};
    p.outer=grammar::apply(gd::optimize_random_command_semantics(),{inputs,2,{},leaf,&p,1},c,d);return;
  }
  size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
  p.outer=gd::recognize_optimize_random_command(c,0,end,p.command);if(p.outer!=grammar::status::matched)return;
  p.sampling=gd::recognize_optimize_sampling(c,p.command.sampling_range,p.command.outer.wrapper,p.source);
  p.random=gd::recognize_optimize_random(c,p.command.random_range,p.command.outer.wrapper,p.policy);
  gd::optimize_random_syntax other{};
  p.wrong_parent=gd::recognize_optimize_random(c,p.command.random_range,p.source.inner.wrapper,other);
}
uint32_t install(ckit::graph& graph,probe& p,const char* source) {
  uint32_t id{};CHECK(graph.valid()&&graph.add_rule({0x72616e6473637267ULL,rule,&p},&id)==ckit::result::ok&&
    graph.set_source(ckit::literal(source))==ckit::result::ok);return id;
}
void commit(ckit::graph& graph,uint32_t id) {
  ckit::delta d;CHECK(graph.prepare(id,graph.region(0).handle,d)==ckit::result::ok&&graph.commit(d)==ckit::result::ok);
}
void meaning_case(uint64_t kind,uint64_t mode,uint64_t names,bool allowed) {
  probe p{};p.meaning=true;ckit::graph graph{grammar_options()};const auto id=install(graph,p,"use;");
  ckit::fact_value value{};for(unsigned i=0;i<16;++i)value.words[i]=100+i;
  value.words[0]=kind;value.words[5]=0;value.words[13]=mode;value.words[15]=names;
  REQUIRE(graph.publish_fact(graph.region(0).handle,gd::syntax_key,value,ckit::fact_domain::syntax)==ckit::result::ok);
  commit(graph,id);CHECK(p.outer==(allowed?grammar::status::matched:grammar::status::no_match)&&p.calls==uint64_t(allowed));
  const auto output=graph.fact(graph.region(0).handle,gd::command_key);CHECK(output.present==allowed);
  if(output.present)for(unsigned i=0;i<16;++i)CHECK(output.value.words[i]==(i==14?9:value.words[i]));
}
void authored_sources_and_ranges() {
  CHECK(gd::merger_optimize_random_kind==63);
  constexpr const char* modes[]{"minimum","minimum_uniform","all_local","all_uniform","edge_weight","edge_weight_uniform",
    "rf_minsum","rf_minsum_uniform","rf_maxsum","rf_maxsum_uniform","minimum_ua_free","minimum_ua_free_uniform"};
  const char* v[9]{"1979","2718","12","16777216","16777216","1","1","10","100"};
  for(unsigned mode=0;mode<12;++mode) {
    meaning_case(63,mode,1,true);char source[1024]{};REQUIRE(command(source,sizeof source,"builder",modes[mode],v));
    probe p{};ckit::graph graph{grammar_options()};const auto id=install(graph,p,source);commit(graph,id);
    CHECK(p.outer==grammar::status::matched&&p.sampling==grammar::status::matched&&p.random==grammar::status::matched&&
      p.wrong_parent==grammar::status::native_error&&p.command.candidates==(uint64_t{1}<<62)&&p.command.outer.count==6&&
      p.source.inner.count==3&&p.policy.inner.count==4&&uint64_t(p.source.mode)==mode);
    constexpr size_t starts[]{4,6,8,14,16,21,23,25,27};constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4};
    constexpr uint64_t minimums[]{0,0,0,1,1,1,1,1,1},maximums[]{__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,__UINT64_MAX__,4,4,10,100};
    for(unsigned i=0;i<9;++i) {
      const auto range=i<3?p.command.expressions[i]:i<5?p.source.expressions[i-3]:p.policy.expressions[i-5];
      const auto numeric=gd::optimize_random_numeric_rule(i);
      CHECK(range.present&&range.begin==starts[i]&&range.end==starts[i]+1&&numeric.word==words[i]&&
        numeric.minimum==minimums[i]&&numeric.maximum==maximums[i]);
    }
  }
  constexpr uint64_t invalid[]{12,255,uint64_t{1}<<32,(uint64_t{1}<<32)|3,uint64_t{1}<<31,uint64_t{1}<<63,__UINT64_MAX__};
  for(auto mode:invalid)meaning_case(63,mode,1,false);
  meaning_case(57,0,1,false);meaning_case(63,0,0,false);meaning_case(63,0,2,false);
  CHECK(gd::optimize_random_numeric_rule(9).word==grammar::no_input);
}

void numeric_order_and_literals(unsigned workers) {
  memory_budget main{32*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2048]{};
    const char* v[9]{"1979","2718","12","16777216","16777216","1","1","10","100"};
    const auto reject=[&](const char* input,const char* message,const char* at=nullptr) {
      const auto memory=observe(main);CHECK(f.begin(text(input),e)&&f.refine(workers,e)==larch3::parse_status::invalid&&
        (!message||strstr(e.message,message))&&(!at||e.offset==size_t(strstr(input,at)-input)));
      larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(memory,observe(main)));
    };
    for(unsigned i=0;i<9;++i) { const auto prior=v[i];v[i]="1+";
      REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"expected unsigned integer");v[i]=prior;
    }
    char name[65]{};memset(name,'x',64);v[0]="1-2";
    REQUIRE(command(source,sizeof source,name,"minimum",v));reject(source,"object name exceeds 63 bytes");
    v[8]="1+";REQUIRE(command(source,sizeof source,name,"minimum",v));reject(source,"expected unsigned integer");
    v[8]="100";v[0]="missing_sample";v[7]="missing_alternatives";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"unknown constant name","missing_sample");
    v[0]="1979";v[1]="missing_move";v[8]="missing_attempts";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"unknown constant name","missing_move");
    v[1]="2718";v[3]="0";v[5]="missing_iterations";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"SOURCE_BYTES must be positive");
    v[3]="16777216";v[5]="1";v[7]="10";v[8]="100";
    constexpr const char* messages[]{"SOURCE_BYTES","TREE_BYTES","ITERATIONS","PATIENCE","ALTERNATIVES","TOTAL_ATTEMPTS"};
    constexpr const char* highs[]{"0","0","5","5","11","101"};
    for(unsigned i=3;i<9;++i) { const auto prior=v[i];v[i]="0";
      REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,messages[i-3]);
      v[i]=highs[i-3];REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,messages[i-3]);v[i]=prior;
    }
    v[2]="18446744073709551573";v[5]="4";v[7]="10";v[8]="missing_attempts";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"START + ITERATIONS * (ALTERNATIVES + 1)","10");
    v[2]="18446744073709551572";v[8]="100";
    REQUIRE(command(source,sizeof source,"builder","minimum",v)&&ready(f,source,e,workers));
    v[2]="18446744073709551614";v[5]="1";v[7]="1";
    REQUIRE(command(source,sizeof source,"builder","minimum",v)&&ready(f,source,e,workers));
    v[2]="18446744073709551615";
    REQUIRE(command(source,sizeof source,"builder","minimum",v));reject(source,"exceeds uint64");
    v[2]="12";v[7]="10";
    constexpr const char* invalid_modes[]{"minimum+0","(minimum)","minimum_suffix","all_profitable","0"};
    for(auto mode:invalid_modes) { REQUIRE(command(source,sizeof source,"builder",mode,v));reject(source,nullptr); }
    reject("merger_optimize_random(builder,1979,2718,12,random(1,1,10,100),sampling(minimum,16777216,16777216));",nullptr);
    reject("merger_optimize_random(builder,1979,2718,12,sampling(minimum,16777216,16777216),random(1,1,10,100,0));",nullptr);
    REQUIRE(ready(f,"const minimum=99;const bytes=16777216;merger_optimize_random(builder,1900+79,2700+18,3*4,sampling(minimum,bytes,bytes),random(1,1,10,100));",e,workers));
    REQUIRE(f.begin(text("merger_optimize_random(builder,1979,2718,12,sampling(minimum,16777216,16777216),random(1,1,"),e));
    CHECK(f.refine(workers,e)==larch3::parse_status::need_input);
    REQUIRE(f.append(text("10,100));"),e)&&f.refine(workers,e)==larch3::parse_status::ready);
  }
  CHECK(!main.current()&&!parse.current());
}

bool read(FILE* file,char* out,size_t capacity) {
  if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto n=fread(out,1,capacity-1,file);out[n]=0;
  return !ferror(file)&&n<capacity-1;
}
report copied() {
  // Arithmetic-only copied response fixture: four traces and ten LAST records.
  report r{};auto& o=r.operation;o.sample_seed=1979;o.move_seed=2718;o.max_iterations=o.patience=4;
  o.source_bytes=o.tree_bytes=16*mib;r.start=12;r.admitted=r.attempted=r.completed=true;
  r.attempted_iterations=r.completed_iterations=4;r.attempted_pairs=r.generated=r.alternatives_added=40;
  r.baseline_added=4;r.public_add_attempts=44;r.rng_draws=80;r.initial_rng_state=1;r.final_rng_state=5;
  for(unsigned i=0;i<4;++i) { auto& t=r.iterations[i];t.attempted=t.prepared=t.completed=true;t.iteration=i;t.sample_id=12+11*i;
    t.attempted_pairs=t.generated=t.alternatives_added=t.ties=10;t.baseline_added=1;t.public_add_attempts=11;
    t.rng_draws=20;t.initial_rng_state=i+1;t.final_rng_state=i+2;
  }
  auto& x=r.last;x.attempted=x.prepared=x.completed=true;x.sample_id=45;x.attempted_pairs=x.generated=x.alternatives_added=x.ties=10;
  x.baseline_added=1;x.public_add_attempts=11;x.rng_draws=20;x.initial_rng_state=4;x.final_rng_state=5;
  x.initial.count=1;x.initial.rows[0].active=true;x.initial.rows[0].id=45;
  x.initial.rows[0].sample_status=sampling_job_status::succeeded;x.initial.rows[0].score=4;x.initial.rows[0].ua_score=1;
  x.last_proposal.attempt=10;x.last_proposal.src=2;x.last_proposal.dst=3;x.last_proposal.rng_draws=2;
  x.last_proposal.status=scored_spr_status::scored;
  x.baseline.attempted=x.baseline.verified=x.baseline.add_attempted=x.baseline.added=true;
  for(unsigned i=0;i<10;++i) { auto& a=x.alternatives[i];a.id=46+i;a.ordinal=i;a.attempt=i+1;a.src=2;a.dst=3;
    a.generated=a.add_attempted=a.added=true;a.status=scored_spr_status::scored;a.score=4;a.ua_score=1;
  }
  return r;
}
void copied_response_guards() {
  const auto r=copied();FILE* file=tmpfile();REQUIRE(file);char bytes[32768]{};
  report empty{};CHECK(larch3::write_merger_optimize_random_response(file,"empty",empty)&&read(file,bytes,sizeof bytes)&&
    strchr(bytes,'\n')&&!strchr(strchr(bytes,'\n')+1,'\n'));fclose(file);
  for(unsigned variant=0;variant<5;++variant) { auto bad=empty;
    if(variant==0)bad.last.initial.count=1;if(variant==1)bad.last.initial.rows[0].active=true;
    if(variant==2)bad.last.attempted=true;if(variant==3)bad.last.last_proposal.attempt=1;if(variant==4)bad.last.baseline.attempted=true;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_random_response(file,"empty",bad)&&ftell(file)==0);fclose(file);
  }
  file=tmpfile();REQUIRE(file);
  REQUIRE(larch3::write_merger_optimize_random_response(file,"copied",r)&&read(file,bytes,sizeof bytes));fclose(file);
  unsigned lines{};for(const char* p=bytes;*p;++p)lines+=*p=='\n';
  const auto* alternative=strstr(bytes,"merger_optimize_random_alternative copied id=46 ordinal=0 attempt=1");
  const auto* baseline=strstr(bytes,"merger_optimize_random_baseline copied ");
  CHECK(lines==19&&strstr(bytes,"attempted_pairs=40 rejected_pairs=0 generated=40 alternatives_added=40 baseline_added=4 public_add_attempts=44")&&
    strstr(bytes,"merger_optimize_random_iteration copied index=3 iteration=3 sample_id=45")&&
    strstr(bytes,"merger_optimize_random_alternative copied id=55 ordinal=9 attempt=10")&&alternative&&baseline&&alternative<baseline&&
    !strstr(bytes,"max_moves=")&&!strstr(bytes,"last_all_")&&!strstr(bytes,"query_"));
  for(unsigned variant=0;variant<36;++variant) { auto bad=r;auto& x=bad.last;auto& t=bad.iterations[3];auto& a=x.alternatives[9];
    if(variant==0)bad.count=2;
    if(variant==1)bad.operation.max_iterations=5;
    if(variant==2)bad.attempted_iterations=5;
    if(variant==3)bad.completed_iterations=5;
    if(variant==4)bad.operation.max_alternatives=11;
    if(variant==5)bad.operation.total_attempts=101;
    if(variant==6)bad.operation.source_bytes=0;
    if(variant==7)bad.operation.sampling_policy=minimum_sampling_policy(255);
    if(variant==8)bad.operation.sampling_domain=tree_sampling_domain(255);
    if(variant==9)bad.operation.root_policy=mutation_record_root_policy(255);
    if(variant==10) { bad.operation.sampling_domain=tree_sampling_domain::all_uniform;bad.operation.sampling_policy=minimum_sampling_policy::full_minimum_trees; }
    if(variant==11) { bad.operation.sampling_domain=tree_sampling_domain::minimum_edge_weight;bad.operation.root_policy=mutation_record_root_policy::exclude_ua; }
    if(variant==12)bad.start=__UINT64_MAX__-42;
    if(variant==13)t.iteration=2;
    if(variant==14)t.sample_id=44;
    if(variant==15)t.attempted=false;
    if(variant==16)bad.generated=41;
    if(variant==17)bad.public_add_attempts=45;
    if(variant==18)bad.rng_draws=81;
    if(variant==19)t.ties=9;
    if(variant==20)x.generated=11;
    if(variant==21)x.initial.count=2;
    if(variant==22)x.initial.rows[3].active=true;
    if(variant==23)x.initial.rows[0].id=44;
    if(variant==24)x.last_proposal.attempt=101;
    if(variant==25)x.last_proposal.rng_draws=21;
    if(variant==26)x.baseline.added=false;
    if(variant==27)x.baseline.add_attempted=false;
    if(variant==28)a.id=54;
    if(variant==29)a.ordinal=8;
    if(variant==30)a.attempt=11;
    if(variant==31)a.generated=false;
    if(variant==32)a.status=scored_spr_status::failed;
    if(variant==33)a.ua_score=5;
    if(variant==34)a.add_attempted=false;
    if(variant==35)a.added=false;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_random_response(file,"copied",bad)&&ftell(file)==0);fclose(file);
  }
  // A failed OUTPUT record is visible after the generated prefix, without an import.
  auto failed=r;auto& x=failed.last;auto& t=failed.iterations[3];
  --failed.generated;--failed.alternatives_added;--failed.public_add_attempts;
  --x.generated;--x.alternatives_added;--x.public_add_attempts;--x.ties;
  --t.generated;--t.alternatives_added;--t.public_add_attempts;--t.ties;
  failed.completed=x.completed=t.completed=false;failed.completed_iterations=3;
  --failed.baseline_added;--failed.public_add_attempts;--x.baseline_added;--x.public_add_attempts;--t.baseline_added;--t.public_add_attempts;
  x.baseline.add_attempted=x.baseline.added=false;
  auto& a=x.alternatives[9];a.generated=a.add_attempted=a.added=false;a.status=scored_spr_status::failed;
  file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_random_response(file,"failed",failed)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"merger_optimize_random_alternative failed id=55 ordinal=9 attempt=10 src=2 dst=3 generated=0"));fclose(file);
  for(unsigned variant=0;variant<2;++variant) { auto bad=failed;
    if(!variant)bad.last.alternatives[9].add_attempted=true;else bad.last.alternatives[9].status=scored_spr_status::scored;
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_random_response(file,"failed",bad)&&ftell(file)==0);fclose(file);
  }
  auto weighted=r;weighted.operation.sampling_domain=tree_sampling_domain::minimum_edge_weight;weighted.objective_observed=true;
  weighted.observed_sampled_edge_weight=1.25;weighted.best_sampled_edge_weight=.5;
  weighted.last.initial.weight_preparation.prepared=true;weighted.last.initial.weight_preparation.minimum_weight=.5;
  weighted.last.initial.rows[0].sampling.selected_edge_weight=1.25;
  file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_random_response(file,"weight",weighted)&&read(file,bytes,sizeof bytes)&&
    strstr(bytes,"observed_sampled_edge_weight=1.25 best_sampled_edge_weight=0.5"));fclose(file);
  for(unsigned variant=0;variant<4;++variant) { auto bad=weighted;
    if(variant==0)bad.observed_sampled_edge_weight=__builtin_nan("");
    if(variant==1) { bad.iterations[2].objective_observed=true;bad.iterations[2].best_sampled_edge_weight=__builtin_huge_val(); }
    if(variant==2)bad.last.initial.weight_preparation.minimum_weight=__builtin_huge_val();
    if(variant==3)bad.last.initial.rows[0].sampling.selected_edge_weight=__builtin_nan("");
    file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_random_response(file,"weight",bad)&&ftell(file)==0);fclose(file);
  }
}
void legacy_response_bytes() {
  status r{};r.handle={7,reinterpret_cast<const larch3::workspace*>(&r)};r.initialized=r.ready=r.usable=true;
  r.state.start=12;r.state.count=1;r.state.operation.total_iterations=6;r.state.operation.rounds.patience=10;
  auto& p=r.state.progress;p.initialized=p.objective_observed=true;p.next_iteration=p.attempted_iterations=p.completed_iterations=1;
  p.best_observed_objective=p.public_add_attempts=1;
  constexpr char legacy[]=
    "merger_optimize_status copied builder_generation=7 initialized=1 stale=0 ready=1 usable=1 start=12 count=1\n"
    "optimizer_progress copied initialized=1 next_iteration=1 total_iterations=6 terminal=0 failed=0 objective_observed=1 best_objective=1 idle_iterations=0 patience=10 patience_triggered=0 iteration_limit_reached=0 pending_resume=0 attempted_iterations=1 completed_iterations=1 public_add_attempts=1 scan_lanes=1\n";
  FILE* file=tmpfile();REQUIRE(file);char bytes[4096]{};
  CHECK(larch3::write_merger_optimize_status_response(file,"copied",r)&&read(file,bytes,sizeof bytes)&&!strcmp(bytes,legacy));fclose(file);
}
void unchanged(const status& a,const status& b) {
  const saved cursor{a.state};CHECK(cursor.matches(b.state)&&a.current_revision==b.current_revision&&
    a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t count,error& e) {
  status a{},b{};REQUIRE(w.inspect_merger_automatic(h,a,e));const auto memory=observe(main);larch3::dispatch_result d{};
  CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==count&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,b,e));unchanged(a,b);
}
void dispatch_failures(const char* path,unsigned variant) {
  auto o=options();if(variant==1)o.output_bytes=1;if(variant==2)o.max_nodes=32;
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,o};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));const auto* graph=w.graph_view(held,e);REQUIRE(graph);
    fitch_test::frozen frozen{*graph};larch3::command_frontend f{parse};larch3::dispatch_result d{};
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const saved cursor{before.state};
    const char* source=variant==0?
      "merger_optimize_random(builder,1979,1979,12,sampling(minimum,18446744073709551615,16777216),random(1,1,10,100));drop(held);":
      "merger_optimize_random(builder,1979,1979,12,sampling(minimum,16777216,16777216),random(1,1,10,100));drop(held);";
    REQUIRE(ready(f,source,e));const auto memory=observe(main);const auto reserved=w.reserved_bytes();FILE* file=tmpfile();REQUIRE(file);
    CHECK(!f.dispatch(w,file,d,e)&&d.committed_commands==uint64_t(variant==2)&&
      e.code==(variant==0?errc::overflow:errc::resource_limit)&&ftell(file)==0&&main.current()==memory.current&&w.reserved_bytes()==reserved);
    if(!variant)CHECK(strstr(e.message,"random-round LIMIT plan overflows")&&same(memory,observe(main)));
    fclose(file);REQUIRE(w.inspect_merger_automatic(h,after,e));CHECK(cursor.matches(after.state)&&w.graph_view(held,e)&&frozen.unchanged(*graph));
    if(variant!=2)unchanged(before,after);
    else CHECK(after.status.phase==larch3::merger_phase::failed&&!after.usable&&after.status.nodes<=32);
    sticky(f,w,main,h,variant==2,e);
    if(variant==2) {
      const auto retiring=observe(main);larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(h,retired,e));
      REQUIRE(w.graph_view(held,e)==graph);bool payload=fitch_test::frozen::size(*graph)==frozen.count;
      if(payload)frozen.transfer(*graph,nullptr,payload);
      CHECK(payload&&!memcmp(&frozen.metrics,&graph->metrics,sizeof frozen.metrics)&&
        !memcmp(&frozen.genomes,&graph->genome_storage.metrics(),sizeof frozen.genomes));
      // The survivor shares MAIN; retirement frees the builder owner and budget there.
      larch3::workspace_snapshot inventory{};REQUIRE(w.list_objects(inventory,e));
      auto expected=retiring;expected.current=main.current();
      CHECK(expected.current<retiring.current&&same(expected,observe(main))&&!retired.released.current_bytes&&
        !inventory.has_merger&&w.reserved_bytes()+o.merge_bytes==reserved&&w.object_count()==1);
    }
  }
  CHECK(!main.current()&&!parse.current());
}
void epipe_once(const char* path) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,"merger_optimize_random(builder,1979,2718,12,sampling(all_uniform,16777216,16777216),random(1,1,1,1));drop(held);",e));
    int descriptors[2]{};REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));const auto previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
    FILE* sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));
    CHECK(!f.dispatch(w,sink,d,e)&&e.code==errc::io&&d.committed_commands==1);fclose(sink);signal(SIGPIPE,previous);
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));CHECK(!s.initialized&&s.ready&&s.usable&&w.graph_view(held,e));sticky(f,w,main,h,1,e);
  }
  CHECK(!main.current()&&!parse.current());
}
void dispatch_bridge(const char* path) {
  memory_budget main{64*mib},parse{16*mib};error e{};
  {
    larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));
    larch3::command_frontend f{parse};larch3::dispatch_result d{};
    REQUIRE(ready(f,"const bytes=16777216;merger_optimize_random(builder,1900+79,2700+18,3*4,sampling(all_uniform,bytes,bytes),random(1,1,1,1));",e));
    FILE* file=tmpfile();REQUIRE(file);char bytes[16384]{};
    CHECK(f.dispatch(w,file,d,e)&&d.committed_commands==1&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"sample_seed=1979 move_seed=2718 start=12 count=1 max_iterations=1 patience=1 max_alternatives=1 total_attempts=1 sampling_domain=2 sampling_policy=0 root_policy=0")&&
      strstr(bytes,"source_limit_bytes=16777216 tree_limit_bytes=16777216 admitted=1 attempted=1 completed=1")&&
      strstr(bytes,"attempted_pairs=1 rejected_pairs=1 generated=0 alternatives_added=0 baseline_added=1 public_add_attempts=1")&&
      !strstr(bytes,"merger_optimize_random_alternative ")&&!strstr(bytes,"max_moves="));fclose(file);
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(!before.initialized&&before.ready&&before.usable);
    const auto memory=observe(main);const auto rules=f.metrics().rule_runs;
    CHECK(f.refine(4,e)==larch3::parse_status::ready&&f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&
      f.metrics().rule_runs==rules&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
  }
  CHECK(!main.current()&&!parse.current());
}
} // namespace

int main() {
  authored_sources_and_ranges();numeric_order_and_literals(1);numeric_order_and_literals(4);copied_response_guards();legacy_response_bytes();
  char directory[]="/tmp/ogi-random-outer-script-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  snprintf(paths[0],sizeof paths[0],"%s/two.pb",directory);snprintf(paths[1],sizeof paths[1],"%s/choice.pb",directory);
  { memory_budget source{32*mib},writer{8*mib};graph g{};error e{};
    if(!fc::emit(two_leaf(),g,{.memory=&source},e)||!save_native(g,paths[0],writer,e))return 1; }
  { memory_budget source{64*mib},writer{8*mib};graph g{};error e{};
    if(!ac::ct::emit(g,{.memory=&source},e)||!save_native(g,paths[1],writer,e))return 1; }
  dispatch_bridge(paths[0]);for(unsigned variant=0;variant<3;++variant)dispatch_failures(paths[1],variant);epipe_once(paths[0]);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));
  if(!failures)puts("random outer script guards pass: exact source grammar, nine ordered numeric roles, copied prewrite bounds, legacy bytes, and public-effect commit/once-only response failures");
  return failures?1:0;
}
