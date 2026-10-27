#include "final_context_fixture.hpp"
#include "../src/larch3_grammar.hpp"
#include "../src/larch3_resume_response.hpp"
#include <ogi_phylo/larch3.hpp>
#include <ogi_phylo/save_native.hpp>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;namespace gd=larch3::grammar_detail;namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;using mode=larch3::automatic_move_policy;using status=larch3::resident_merger_optimize_status_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"exhaustive weighted script guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T>struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& v){memcpy(bytes,&v,sizeof v);}bool matches(const T& v)const{return !memcmp(bytes,&v,sizeof v);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
larch3::workspace_options options(){larch3::workspace_options o{};o.workers=4;o.storage=storage_backend::cdra;o.aggregate_bytes=768*mib;o.max_nodes=128;o.max_edges=512;
  o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool ready(larch3::command_frontend& f,const char* s,error& e){return f.begin(text(s),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool command(char* out,size_t cap,unsigned kind,const char* name,const char* const v[23],const char* selector="exhaustive_weighted",bool execution=true,bool scoring=true){
  int n=snprintf(out,cap,"%s(%s,%s,%s,%s,sampling(minimum,%s,%s),rounds(%s%s%s,%s,%s,%s,%s",
    kind==57?"merger_optimize":kind==59?"merger_optimize_begin":"merger_optimize_drift_begin",name,v[0],v[1],v[2],v[3],v[4],selector?selector:"",selector?",":"",v[5],v[6],v[7],v[8],v[9]);
  if(n<=0||size_t(n)>=cap)return false;size_t used=size_t(n);
  if(execution){n=snprintf(out+used,cap-used,",execution(%s,%s,%s,%s%s%s%s%s%s%s%s)",v[10],v[11],v[12],v[13],
    scoring?",scoring(":"",scoring?v[14]:"",scoring?",":"",scoring?v[15]:"",scoring?",":"",scoring?v[16]:"",scoring?")":"");if(n<=0||size_t(n)>=cap-used)return false;used+=size_t(n);}
  n=kind==62?snprintf(out+used,cap-used,"),drift(walk_only,uniform,final,%s,%s,%s,%s,%s,%s));",v[17],v[18],v[19],v[20],v[21],v[22]):snprintf(out+used,cap-used,"));");
  return n>0&&size_t(n)<cap-used;}
void unchanged(const status& a,const status& b){const saved state{a.state};CHECK(state.matches(b.state)&&a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&
  a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&!memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger));}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}
struct probe{unsigned kind{};grammar::status outer{},rounds{},execution{},scoring{},wrong_parent{};uint64_t candidates{};
  gd::optimize_rounds_syntax ladder{};gd::optimize_execution_syntax work{};gd::optimize_scoring_syntax cost{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;ckit::grammarlet_handle parent{};grammar::token_range range{};
  if(p.kind==57){gd::optimize_command_syntax s{};p.outer=gd::recognize_optimize_command(c,0,end,s);parent=s.outer.wrapper;range=s.rounds_range;p.candidates=s.candidates;}
  else{gd::optimize_session_command_syntax s{};p.outer=gd::recognize_optimize_session_command(c,0,end,s);parent=s.outer.wrapper;range=s.rounds_range;p.candidates=s.candidates;}
  if(p.outer!=grammar::status::matched)return;p.rounds=gd::recognize_optimize_rounds(c,range,parent,p.ladder);if(p.rounds!=grammar::status::matched)return;
  p.execution=gd::recognize_optimize_execution(c,p.ladder.execution_range,p.ladder.inner.wrapper,p.work);if(p.execution!=grammar::status::matched)return;
  p.scoring=gd::recognize_optimize_scoring(c,p.work.scoring_range,p.work.inner.wrapper,p.cost);gd::optimize_scoring_syntax bad{};
  p.wrong_parent=gd::recognize_optimize_scoring(c,p.work.scoring_range,p.ladder.inner.wrapper,bad);}
void authored_ranges(){const unsigned kinds[]{57,59,62};const char* v[23]{"1979","12","1","16777216","16777216","1","1","1","64","50","1","1","0","0","3","1","16777216","1","0","0","1000","1000000","1"};
  CHECK(unsigned(gd::optimize_move_policy::exhaustive_weighted)==2&&gd::optimize_numeric_rule(9,gd::optimize_move_policy::exhaustive_weighted).maximum==50);
  for(auto kind:kinds){if(kind!=57){v[2]="0";v[5]="6";v[6]="0";v[9]="0";}char source[2304]{};REQUIRE(command(source,sizeof source,kind,"builder",v));
    ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;probe p{};p.kind=kind;ckit::graph g{o};uint32_t id{};
    REQUIRE(g.valid()&&g.add_rule({0x6578686175737467ULL,syntax_rule,&p},&id)==ckit::result::ok&&g.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d;REQUIRE(g.prepare(id,g.region(0).handle,d)==ckit::result::ok&&g.commit(d)==ckit::result::ok);
    CHECK(p.outer==grammar::status::matched&&p.rounds==grammar::status::matched&&p.execution==grammar::status::matched&&p.scoring==grammar::status::matched&&
      p.wrong_parent==grammar::status::native_error&&p.candidates==(uint64_t{1}<<(kind-1))&&p.ladder.move_policy==gd::optimize_move_policy::exhaustive_weighted&&
      p.ladder.inner.count==7&&p.work.inner.count==5&&p.cost.inner.count==3);
    for(unsigned i=0;i<5;++i)CHECK(p.ladder.expressions[i].present&&p.ladder.expressions[i].begin==p.ladder.inner.ranges[i+1].begin&&p.ladder.expressions[i].end==p.ladder.expressions[i].begin+1);
    for(unsigned i=0;i<4;++i)CHECK(p.work.expressions[i].present&&p.work.expressions[i].begin==p.ladder.execution_range.begin+2+2*i&&p.work.expressions[i].end==p.work.expressions[i].begin+1);
    for(unsigned i=0;i<3;++i)CHECK(p.cost.expressions[i].present&&p.cost.expressions[i].begin==p.work.scoring_range.begin+2+2*i&&p.cost.expressions[i].end==p.cost.expressions[i].begin+1);
  }}
void numeric_order(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2304]{};
    const char* v[23]{"1979","12","0","16777216","16777216","6","0","1","64","0","1","1","0","0","3","1","16777216","1","0","0","1000","1000000","1"};
    const auto reject=[&](const char* message){const auto memory=observe(main);CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));
      larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(memory,observe(main)));};
    for(unsigned i=0;i<23;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,62,"builder",v));reject("expected unsigned integer");v[i]=old;}
    char long_name[65]{};memset(long_name,'x',64);v[0]="1-2";REQUIRE(command(source,sizeof source,62,long_name,v));reject("object name exceeds 63 bytes");
    v[22]="1+";REQUIRE(command(source,sizeof source,62,long_name,v));reject("expected unsigned integer");v[22]="1";
    v[0]="unknown_seed";v[10]="unknown_scan";v[14]="unknown_pc";v[17]="unknown_steps";const unsigned roles[]{0,10,14,17};
    for(auto role:roles){REQUIRE(command(source,sizeof source,62,"builder",v));CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&e.offset==size_t(strstr(source,v[role])-source));v[role]=role==0?"1979":role==14?"3":"1";}
    REQUIRE(command(source,sizeof source,59,"builder",v,"exhaustive_weighted",false));reject("requires execution and scoring");
    REQUIRE(command(source,sizeof source,59,"builder",v,"exhaustive_weighted",true,false));reject("requires scoring");
    v[15]="0";REQUIRE(command(source,sizeof source,59,"builder",v));reject("NC must be positive for exhaustive_weighted");v[15]="1";
    v[16]="0";REQUIRE(command(source,sizeof source,59,"builder",v));reject("QUERY");v[16]="16777216";
    const char* selectors[]{"exhaustive_weighted_suffix","exhaustive_weighted+0","(exhaustive_weighted)"};for(auto selector:selectors){REQUIRE(command(source,sizeof source,59,"builder",v,selector));reject(nullptr);}
    v[11]="4";v[12]="4194304";v[13]="16777216";REQUIRE(command(source,sizeof source,59,"builder",v,"exhaustive_weighted",true,false));reject("exhaustive_weighted requires scoring");
    v[15]="0";REQUIRE(command(source,sizeof source,59,"builder",v));reject("NC must be positive for exhaustive_weighted");
    const char* priority="const exhaustive_weighted=6;merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))));";
    CHECK(f.begin(text(priority),e)&&f.refine(4,e)==larch3::parse_status::invalid);larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count());
  }CHECK(!main.current()&&!parse.current());}
constexpr char begin_mode2[]="merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,6,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))));";
void bridge_and_fallback(const char* path){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};status s{};
    REQUIRE(ready(f,begin_mode2,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));CHECK(d.committed_commands==1&&s.state.operation.rounds.move_policy==mode::exhaustive_weighted);
    const char* fallback[]{
      "const exhaustive_weighted=6;merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,0,1,64,0));",
      "const exhaustive_weighted=6;merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted+0,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))));"};
    for(unsigned i=0;i<2;++i){REQUIRE(ready(f,fallback[i],e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));CHECK(d.committed_commands==1&&s.state.operation.total_iterations==6&&
      s.state.operation.rounds.move_policy==mode::weighted_best&&s.state.operation.rounds.explicit_scoring==bool(i)&&s.state.operation.rounds.explicit_scan_lanes==bool(i)&&
      s.state.operation.rounds.radii.scoring.novelty_coefficient==int32_t(i)&&s.state.progress.next_iteration==1);}
    constexpr char drift[]="merger_optimize_drift_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,6,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))),drift(walk_only,uniform,final,1,0,0,1000,1000000,1));";
    REQUIRE(ready(f,drift,e)&&f.dispatch(w,nullptr,d,e)&&w.inspect_merger_automatic(h,s,e));const auto& n=s.state.operation.rounds;
    CHECK(d.committed_commands==1&&n.move_policy==mode::exhaustive_weighted&&n.explicit_scoring&&n.explicit_scan_lanes&&n.radii.scoring.scan_lanes==1&&n.radii.scoring.evaluation_lanes==1&&
      n.radii.scoring.parsimony_coefficient==3&&n.radii.scoring.novelty_coefficient==1&&n.radii.scoring.query_bytes==16*mib&&n.radii.scoring.max_moves==1&&
      s.state.operation.drift.enabled&&s.state.operation.drift.mode==larch3::automatic_drift_mode::walk_only&&!n.patience&&s.state.progress.next_iteration==1&&!s.state.progress.terminal);
    const auto before=s;auto bad=s.state;bad.operation.rounds.move_policy=mode::weighted_best;const saved old{bad};const auto memory=observe(main);larch3::resident_merger_auto_chunk_report denied{};
    CHECK(!w.collect_merger_auto_chunk(h,12,1,s.state.operation,bad,denied,e)&&e.code==errc::invalid_graph&&!denied.admitted&&old.matches(bad)&&same(memory,observe(main)));
    REQUIRE(w.inspect_merger_automatic(h,s,e));unchanged(before,s);char bytes[16384]{};FILE* file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_optimize_status_response(file,"copied",s)&&read(file,bytes,sizeof bytes)&&strstr(bytes," move_policy=2"));fclose(file);
    for(unsigned i=0;i<3;++i){auto copied=s;if(i==0)copied.state.operation.rounds.radii.scoring.novelty_coefficient=0;if(i==1)copied.state.operation.rounds.radii.scoring.novelty_coefficient=-1;
      if(i==2)copied.state.operation.rounds.move_policy=mode(3);file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_status_response(file,"copied",copied)&&ftell(file)==0);fclose(file);}
  }CHECK(!main.current()&&!parse.current());}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed,error& e){status before{},after{};
  REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);larch3::dispatch_result d{};
  CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==committed&&same(memory,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);}
void dispatch_failures(const char* path,unsigned variant){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));
    larch3::command_frontend f{parse};larch3::dispatch_result d{};status before{},after{};if(variant<2)REQUIRE(ready(f,begin_mode2,e)&&f.dispatch(w,nullptr,d,e));
    REQUIRE(w.inspect_merger_automatic(h,before,e));const char* source=variant==0?
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,6,0,1,64,0,execution(1,1,0,0,scoring(3,1,18446744073709551615))));drop(held);":variant==1?
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,1,16777216),rounds(exhaustive_weighted,6,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))));drop(held);":
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(exhaustive_weighted,6,0,1,64,0,execution(1,1,0,0,scoring(3,1,16777216))));drop(held);";
    REQUIRE(ready(f,source,e));const auto memory=observe(main);const auto reserved=w.reserved_bytes();int descriptors[2]{};FILE* sink{};void(*previous)(int)=SIG_DFL;
    if(variant==2){REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));}
    CHECK(!f.dispatch(w,sink,d,e)&&d.committed_commands==uint64_t(variant!=0)&&e.code==(variant==0?errc::overflow:variant==1?errc::resource_limit:errc::io)&&
      main.current()==memory.current&&w.reserved_bytes()==reserved&&w.graph_view(held,e));if(sink){fclose(sink);signal(SIGPIPE,previous);}
    REQUIRE(w.inspect_merger_automatic(h,after,e));if(!variant){unchanged(before,after);CHECK(same(memory,observe(main)));}
    else{CHECK(after.initialized&&after.ready&&after.usable&&!after.stale&&after.state.operation.rounds.move_policy==mode::exhaustive_weighted&&
      after.state.progress.next_iteration==uint64_t(variant==2)&&after.state.progress.failed==bool(variant==1)&&after.state.progress.terminal==bool(variant==1)&&
      after.state.progress.attempted_iterations==1&&after.state.progress.completed_iterations==uint64_t(variant==2)&&
      after.state.progress.public_add_attempts==uint64_t(variant==2)&&after.status.nodes==6&&after.status.edges==5);}
    sticky(f,w,main,h,variant!=0,e);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){authored_ranges();numeric_order();char directory[]="/tmp/ogi-exhaustive-script-guards-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};
  snprintf(path,sizeof path,"%s/source.pb",directory);{memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};if(!fc::emit(constant(),g,{.memory=&memory},e)||!save_native(g,path,writer,e))return 1;}
  bridge_and_fallback(path);for(unsigned i=0;i<3;++i)dispatch_failures(path,i);CHECK(!unlink(path)&&!rmdir(directory));if(!failures)puts("exhaustive weighted script guards pass");return failures?1:0;}
