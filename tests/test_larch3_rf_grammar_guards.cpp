#include "rf_sampling_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace gd=larch3::grammar_detail;
namespace gram=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using status=larch3::resident_merger_optimize_status_report;
const char* modes[]{"rf_minsum","rf_minsum_uniform","rf_maxsum","rf_maxsum_uniform"};
int failures{};
void check(bool value,int line) { if (!value) { fprintf(stderr,"RF grammar guard at %d\n",line); ++failures; } }
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do { if (!(v)) { check(false,__LINE__); return; } } while (false)
struct ledger { uint64_t current,peak,allocations,copies,scratch,scratch_peak; };
ledger observe(const memory_budget& m) { return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()}; }
bool same(ledger a,ledger b) { return !memcmp(&a,&b,sizeof a); }
bool same_state(const status& a,const status& b) {
  return !memcmp(&a.state,&b.state,sizeof a.state) && a.current_revision==b.current_revision &&
    a.initialized==b.initialized && a.stale==b.stale && a.ready==b.ready && a.usable==b.usable &&
    a.status.nodes==b.status.nodes && a.status.edges==b.status.edges && a.status.phase==b.status.phase;
}
byte_view text(const char* s) { return {reinterpret_cast<const uint8_t*>(s),strlen(s)}; }
larch3::workspace_options options() {
  larch3::workspace_options o{}; o.storage=storage_backend::cdra; o.workers=1; o.aggregate_bytes=512*mib;
  o.max_nodes=128; o.max_edges=512; o.merge_bytes=32*mib; o.output_bytes=o.controller_bytes=16*mib;
  o.working_bytes=o.score_bytes=o.seed_bytes=8*mib; o.max_search_nodes=64; o.max_search_leaves=8; o.tile_sites=2; return o;
}
bool ready(larch3::command_frontend& f,const char* s,error& e) { return f.begin(text(s),e) && f.refine(4,e)==larch3::parse_status::ready; }
bool open(larch3::workspace& w,const char* path,larch3::object_handle& base,larch3::merger_handle& h,error& e) {
  larch3::resident_merger_begin_report r{}; return w.load("base",path,base,e) && w.begin_merger("builder",base,h,r,e);
}
struct command_case {
  bool begin{}; const char* name="builder"; const char* mode="rf_minsum";
  const char* number[10]{"1979","12","1","16777216","16777216","1","1","1","64","1"};
};
void command(char* out,size_t cap,const command_case& c,const char* suffix="") {
  const auto n=snprintf(out,cap,"%s(%s,%s,%s,%s,sampling(%s,%s,%s),rounds(%s,%s,%s,%s,%s));%s",
    c.begin ? "merger_optimize_begin" : "merger_optimize",c.name,c.number[0],c.number[1],c.number[2],c.mode,
    c.number[3],c.number[4],c.number[5],c.number[6],c.number[7],c.number[8],c.number[9],suffix);
  CHECK(n>0 && size_t(n)<cap);
}
command_case begin_case(const char* mode) {
  command_case c{}; c.begin=true; c.mode=mode; c.number[2]="0"; c.number[5]="6"; c.number[6]="10"; c.number[9]="0"; return c;
}
void dispatch(larch3::command_frontend& f,larch3::workspace& w,const char* s,uint64_t committed,error& e) {
  larch3::dispatch_result r{}; REQUIRE(ready(f,s,e) && f.dispatch(w,nullptr,r,e)); CHECK(r.committed_commands==committed);
}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed) {
  error e{}; status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); const auto memory=observe(main);
  larch3::dispatch_result r{}; CHECK(!f.dispatch(w,nullptr,r,e) && r.committed_commands==committed && same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
}

// These literal completed facts exercise authored meanings only. They are
// never injected into a workspace or used as scientific fixture authority.
struct probe {
  bool meaning{}; uint64_t kind=57,calls{}; gram::status result{},sampling{};
  gd::optimize_command_syntax ordinary{}; gd::optimize_session_command_syntax session{}; gd::optimize_sampling_syntax source{};
};
gram::native_result leaf(ckit::context&,void* opaque,uint16_t action,const ckit::fact_value* inputs,size_t count,
                         ckit::fact_value& output,ckit::diagnostic&) noexcept {
  auto& p=*static_cast<probe*>(opaque); CHECK(!action && inputs && count==2); ++p.calls; output.words[14]=inputs[1].words[14]+9; return gram::native_result::ready;
}
void rule(ckit::context& context,ckit::delta& delta,void* opaque) noexcept {
  auto& p=*static_cast<probe*>(opaque);
  if (!p.meaning) {
    auto end=context.token_count(); while (end && context.token_at(end-1).kind==ckit::token_kind::newline) --end;
    if (end && ckit::equal(context.text(context.token_at(end-1)),ckit::literal(";"))) --end;
    if (p.kind==57) {
      p.result=gd::recognize_optimize_command(context,0,end,p.ordinary);
      if (p.result==gram::status::matched) p.sampling=gd::recognize_optimize_sampling(context,p.ordinary.sampling_range,p.ordinary.outer.wrapper,p.source);
    } else {
      p.result=gd::recognize_optimize_session_command(context,0,end,p.session);
      if (p.result==gram::status::matched) p.sampling=gd::recognize_optimize_sampling(context,p.session.sampling_range,p.session.outer.wrapper,p.source);
    }
    return;
  }
  const gram::input_binding inputs[]{{context.subject().handle,true},{{},false}};
  const auto& description=p.kind==57 ? gd::optimize_command_semantics() : p.kind==59 ? gd::optimize_session_command_semantics() : gd::optimize_drift_command_semantics();
  p.result=gram::apply(description,{inputs,2,{},leaf,&p,3},context,delta);
}
ckit::options grammar_options() {
  ckit::options o{}; o.budget.source_bytes=4096; o.budget.regions=16; o.budget.tokens=256; o.budget.facts=128; o.budget.rules=1; return o;
}
void grammar_modes_and_facts() {
  const char* all[]{"minimum","minimum_uniform","all_local","all_uniform","edge_weight","edge_weight_uniform",
                    "rf_minsum","rf_minsum_uniform","rf_maxsum","rf_maxsum_uniform","minimum_ua_free","minimum_ua_free_uniform"};
  CHECK(uint64_t(gd::optimize_sampling_mode::rf_minsum)==6 && uint64_t(gd::optimize_sampling_mode::rf_maxsum_uniform)==9);
  constexpr uint8_t words[]{6,7,8,9,10,11,12,3,4,5};
  for (unsigned mode=0;mode<12;++mode) for (unsigned session=0;session<2;++session) {
    probe p{}; p.kind=session ? 59 : 57; ckit::graph graph{grammar_options()}; uint32_t id{}; char source[2048]{};
    auto c=session ? begin_case(all[mode]) : command_case{}; c.mode=all[mode]; command(source,sizeof source,c);
    REQUIRE(graph.valid() && graph.add_rule({0x72666772616d0001ULL,rule,&p},&id)==ckit::result::ok && graph.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d; const auto owner=graph.region(0).handle;
    REQUIRE(graph.prepare(id,owner,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);
    CHECK(p.result==gram::status::matched && p.sampling==gram::status::matched && uint64_t(p.source.mode)==mode && p.source.inner.count==3);
    constexpr size_t begins[]{14,16};
    for (unsigned i=0;i<2;++i) CHECK(p.source.expressions[i].present && p.source.expressions[i].begin==begins[i] && p.source.expressions[i].end==begins[i]+1);
    for (unsigned i=0;i<10;++i) CHECK((session ? gd::optimize_session_numeric_rule(i) : gd::optimize_numeric_rule(i)).word==words[i]);
  }
  constexpr uint64_t kinds[]{57,59,62};
  for (auto kind:kinds) for (unsigned mode=0;mode<=12;++mode) {
    probe p{}; p.meaning=true; p.kind=kind; ckit::graph graph{grammar_options()}; uint32_t id{};
    REQUIRE(graph.valid() && graph.add_rule({0x72666772616d0002ULL,rule,&p},&id)==ckit::result::ok && graph.set_source(ckit::literal("use;"))==ckit::result::ok);
    const auto owner=graph.region(0).handle; ckit::fact_value input{}; for (unsigned i=0;i<16;++i) input.words[i]=100+i;
    input.words[0]=kind; input.words[5]=4; input.words[13]=mode; input.words[15]=1;
    REQUIRE(graph.publish_fact(owner,gd::syntax_key,input,ckit::fact_domain::syntax)==ckit::result::ok);
    ckit::delta d; REQUIRE(graph.prepare(id,owner,d)==ckit::result::ok && graph.commit(d)==ckit::result::ok);
    const auto output=graph.fact(owner,gd::command_key); const bool matched=mode<12;
    CHECK(p.result==(matched ? gram::status::matched : gram::status::no_match) && p.calls==uint64_t(matched) && output.present==matched);
    if (matched) for (unsigned i=0;i<16;++i) CHECK(output.value.words[i]==(i==14 ? 9u : input.words[i]));
  }
}
void numeric_and_literal_order() {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::command_frontend front{parse}; char source[4096]{}; uint64_t rejected_offset{};
    const auto reject=[&](const command_case& c,const char* message) {
      command(source,sizeof source,c); const auto memory=observe(main); larch3::dispatch_result r{};
      CHECK(front.begin(text(source),e) && front.refine(4,e)==larch3::parse_status::invalid && (!message || strstr(e.message,message)));
      rejected_offset=e.offset;
      CHECK(!front.dispatch(w,nullptr,r,e) && !r.committed_commands && !w.object_count() && same(memory,observe(main)));
    };
    for (unsigned m=0;m<4;++m) for (unsigned session=0;session<2;++session) {
      auto c=session ? begin_case(modes[m]) : command_case{}; c.mode=modes[m];
      for (unsigned i=0;i<10;++i) { const auto saved=c.number[i]; c.number[i]="1+"; reject(c,"expected unsigned integer"); c.number[i]=saved; }
      char name64[65]{}; memset(name64,'n',64); c.name=name64; c.number[0]="0-1"; c.number[9]="1+"; reject(c,"expected unsigned integer");
      c.number[9]=session ? "0" : "1"; reject(c,"object name exceeds 63 bytes"); c.name="builder"; reject(c,"subtraction underflow");
      c.number[0]="0*(18446744073709551615+1)"; reject(c,"addition overflow");
      c.number[0]="MISSING_SEED"; c.number[3]="MISSING_SOURCE"; reject(c,"unknown constant name");
      CHECK(rejected_offset==uint64_t(strstr(source,"MISSING_SEED")-source)); c.number[0]="1979"; c.number[3]="16777216";
      const char* invalid[]{"rf_minsum_extra","rf_minsum+0","(rf_maxsum_uniform)","\"rf_maxsum\""};
      for (auto bad:invalid) { c.mode=bad; reject(c,nullptr); }
    }
  }
  CHECK(!main.current() && !parse.current());
}
void cheap_and_admitted(const char* path,unsigned mode) {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::object_handle base{}; larch3::merger_handle h{}; REQUIRE(open(w,path,base,h,e));
    larch3::command_frontend front{parse}; auto c=begin_case(modes[mode]); char source[2048]{}; command(source,sizeof source,c); dispatch(front,w,source,1,e);
    status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e));
    CHECK(before.state.count==1 && before.state.progress.next_iteration==1 && before.state.progress.objective_observed &&
      !before.state.progress.observed_sampled_rf_sum && !before.state.progress.best_sampled_rf_sum &&
      before.state.operation.rounds.sampling_domain==(mode<2 ? tree_sampling_domain::minimum_rf_sum : tree_sampling_domain::maximum_rf_sum) &&
      before.state.operation.rounds.sampling_policy==(mode%2 ? minimum_sampling_policy::full_minimum_trees : minimum_sampling_policy::local_edges));
    const auto once_memory=observe(main); larch3::dispatch_result repeated{};
    CHECK(front.dispatch(w,nullptr,repeated,e) && repeated.committed_commands==1 && same(once_memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
    const unsigned counts[]{0,5};
    for (auto bad_count:counts) {
      auto bad=command_case{}; bad.mode=modes[mode]; bad.number[2]=bad_count ? "5" : "0"; command(source,sizeof source,bad,"drop(base);");
      const auto memory=observe(main); larch3::dispatch_result r{};
      CHECK(front.begin(text(source),e) && front.refine(4,e)==larch3::parse_status::invalid && strstr(e.message,"COUNT must be 1..4") &&
        !front.dispatch(w,nullptr,r,e) && !r.committed_commands && same(memory,observe(main)) && w.graph_view(base,e));
      REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after)); sticky(front,w,main,h,0);
    }
    snprintf(source,sizeof source,"merger_optimize_drift_begin(builder,1979,12,0,sampling(%s,16777216,16777216),rounds(6,10,1,64,0),drift(uniform,final,1,0,0,1000,900000,1));drop(base);",modes[mode]);
    const auto memory=observe(main); larch3::dispatch_result r{};
    CHECK(front.begin(text(source),e) && front.refine(4,e)==larch3::parse_status::invalid && strstr(e.message,"automatic drift requires minimum or minimum_uniform") &&
      !front.dispatch(w,nullptr,r,e) && !r.committed_commands && same(memory,observe(main)) && w.graph_view(base,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
    c.number[3]="1"; command(source,sizeof source,c,"drop(base);"); REQUIRE(ready(front,source,e)); const auto live=main.current(),held=w.reserved_bytes();
    CHECK(!front.dispatch(w,nullptr,r,e) && e.code==errc::resource_limit && r.committed_commands==1);
    REQUIRE(w.inspect_merger_automatic(h,after,e));
    CHECK(after.initialized && after.ready && after.usable && !after.stale && after.state.progress.failed && after.state.progress.terminal &&
      after.state.progress.attempted_iterations==1 && !after.state.progress.completed_iterations && !after.state.progress.public_add_attempts &&
      after.state.operation.rounds.source_bytes==1 && main.current()==live && w.reserved_bytes()==held && w.graph_view(base,e));
    sticky(front,w,main,h,1);
    auto once=command_case{}; once.mode=modes[mode]; once.number[3]="1"; command(source,sizeof source,once,"drop(base);"); REQUIRE(ready(front,source,e));
    CHECK(!front.dispatch(w,nullptr,r,e) && e.code==errc::resource_limit && !r.committed_commands && main.current()==live && w.graph_view(base,e));
    status unchanged{}; REQUIRE(w.inspect_merger_automatic(h,unchanged,e)); CHECK(same_state(after,unchanged)); sticky(front,w,main,h,0);
    c.number[3]="16777216"; command(source,sizeof source,c); dispatch(front,w,source,1,e);
    REQUIRE(w.inspect_merger_automatic(h,before,e)); CHECK(!before.state.progress.failed && !before.state.progress.terminal && before.state.progress.next_iteration==1);
    dispatch(front,w,"merger_optimize_step(builder,2);",1,e); REQUIRE(w.inspect_merger_automatic(h,before,e)); CHECK(before.state.progress.next_iteration==3);
    larch3::resident_merger_add_report added{}; REQUIRE(w.add_merger(h,base,added,e) && w.inspect_merger_automatic(h,before,e)); CHECK(before.stale);
    REQUIRE(ready(front,"merger_optimize_step(builder,1);drop(base);",e)); const auto stale=observe(main);
    CHECK(!front.dispatch(w,nullptr,r,e) && !r.committed_commands && same(stale,observe(main)) && w.graph_view(base,e));
    REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after)); sticky(front,w,main,h,0);
    command(source,sizeof source,c); dispatch(front,w,source,1,e); REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(!after.stale && after.state.progress.next_iteration==1);
  }
  CHECK(!main.current() && !parse.current());
}
void closed_pipe(const char* path,unsigned mode,unsigned variant) {
  memory_budget main{64*mib},parse{16*mib}; error e{};
  {
    larch3::workspace w{main,options()}; larch3::object_handle base{}; larch3::merger_handle h{}; REQUIRE(open(w,path,base,h,e));
    larch3::command_frontend front{parse}; char source[2048]{}; auto c=begin_case(modes[mode]);
    if (variant>=2) { command(source,sizeof source,c); dispatch(front,w,source,1,e); }
    if (!variant) { auto once=command_case{}; once.mode=modes[mode]; command(source,sizeof source,once,"drop(base);"); }
    else if (variant==1) command(source,sizeof source,c,"drop(base);");
    else snprintf(source,sizeof source,"%sdrop(base);",variant==2 ? "merger_optimize_step(builder,2);" : "merger_optimize_status(builder);");
    REQUIRE(ready(front,source,e)); int descriptors[2]{}; REQUIRE(!pipe(descriptors) && !close(descriptors[0]));
    const auto prior=signal(SIGPIPE,SIG_IGN); REQUIRE(prior!=SIG_ERR); FILE* sink=fdopen(descriptors[1],"w"); REQUIRE(sink && !setvbuf(sink,nullptr,_IONBF,0));
    larch3::dispatch_result r{}; CHECK(!front.dispatch(w,sink,r,e) && e.code==errc::io && r.committed_commands==uint64_t(variant!=3));
    fclose(sink); signal(SIGPIPE,prior); status before{},after{}; REQUIRE(w.inspect_merger_automatic(h,before,e)); CHECK(w.graph_view(base,e));
    if (variant) CHECK(before.initialized && !before.stale && before.state.progress.next_iteration==(variant==2 ? 3u : 1u));
    else CHECK(!before.initialized);
    sticky(front,w,main,h,uint64_t(variant!=3)); REQUIRE(w.inspect_merger_automatic(h,after,e)); CHECK(same_state(before,after));
  }
  CHECK(!main.current() && !parse.current());
}
fc::model simple() {
  fc::model m{}; m.nodes=6; m.name[3]='c'; m.name[4]='a'; m.name[5]='b';
  fc::add(m,0,1,0,-.5f); fc::add(m,1,2,0,0); fc::add(m,1,3,1,0); fc::add(m,2,4,0,0); fc::add(m,2,5,1,0); return m;
}
} // namespace
int main() {
  char directory[]="/tmp/ogi-rf-grammar-guards-XXXXXX"; if (!mkdtemp(directory)) return 1; char path[512]{};
  snprintf(path,sizeof path,"%s/source.pb",directory);
  { memory_budget source{16*mib},writer{8*mib}; graph input{}; error e{};
    if (!fc::emit(simple(),input,{.memory=&source},e) || !save_native(input,path,writer,e)) return 1; }
  grammar_modes_and_facts(); numeric_and_literal_order();
  for (unsigned mode=0;mode<4;++mode) { cheap_and_admitted(path,mode); for (unsigned variant=0;variant<4;++variant) closed_pipe(path,mode,variant); }
  CHECK(!unlink(path) && !rmdir(directory));
  if (!failures) puts("RF grammar guards pass: twelve literal modes/fact16, original numeric captures/order, min/max local/full dispatch, cheap drift/count versus admitted SOURCE failure, stale/reset and sticky optimize/begin/step/status EPIPE");
  return failures ? 1 : 0;
}
