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
using status=larch3::resident_merger_optimize_status_report;
using chunk=larch3::resident_merger_auto_chunk_report;
int failures{};
void check(bool good,int line){if(!good){fprintf(stderr,"execution policy guard at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
template<class T> struct saved{unsigned char bytes[sizeof(T)]{};explicit saved(const T& x){memcpy(bytes,&x,sizeof x);}bool matches(const T& x)const{return !memcmp(bytes,&x,sizeof x);}};
struct ledger{uint64_t current,peak,allocations,copies,scratch,scratch_peak;};
ledger observe(const memory_budget& m){return {m.current(),m.peak(),m.allocation_count(),m.tracked_copy_bytes(),m.scratch_current(),m.scratch_peak()};}
bool same(ledger a,ledger b){return a.current==b.current&&a.peak==b.peak&&a.allocations==b.allocations&&a.copies==b.copies&&a.scratch==b.scratch&&a.scratch_peak==b.scratch_peak;}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
larch3::workspace_options options(){larch3::workspace_options o{};o.storage=storage_backend::cdra;o.workers=4;o.aggregate_bytes=768*mib;
  o.max_nodes=128;o.max_edges=512;o.merge_bytes=32*mib;o.controller_bytes=o.output_bytes=16*mib;o.working_bytes=o.seed_bytes=o.score_bytes=8*mib;
  o.max_search_nodes=64;o.max_search_leaves=8;o.tile_sites=2;return o;}
fc::model constant(){fc::model m{};m.nodes=6;for(unsigned n=1;n<6;++n)m.state[n][0]=1;m.name[3]='c';m.name[4]='a';m.name[5]='b';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,2);fc::add(m,1,3,1,3);fc::add(m,2,4,0,4);fc::add(m,2,5,1,5);return m;}
bool open(larch3::workspace& w,const char* path,larch3::merger_handle& h,error& e){larch3::object_handle g{};larch3::resident_merger_begin_report r{};
  return w.load("source",path,g,e)&&w.begin_merger("builder",g,h,r,e)&&w.drop_graph(g,e);}
bool ready(larch3::command_frontend& f,const char* s,error& e){return f.begin(text(s),e)&&f.refine(4,e)==larch3::parse_status::ready;}
bool command(char* out,size_t capacity,unsigned kind,const char* name,const char* selector,const char* const v[20],const char* wrapper="execution"){
  const int n=snprintf(out,capacity,"%s(%s,%s,%s,%s,sampling(minimum,%s,%s),rounds(%s%s%s,%s,%s,%s,%s,%s(%s,%s,%s,%s))%s%s%s%s%s%s%s%s%s%s%s%s%s);",
    kind==57?"merger_optimize":kind==59?"merger_optimize_begin":"merger_optimize_drift_begin",name,v[0],v[1],v[2],v[3],v[4],
    selector?selector:"",selector?",":"",v[5],v[6],v[7],v[8],v[9],wrapper,v[10],v[11],v[12],v[13],
    kind==62?",drift(walk_only,uniform,final,":"",kind==62?v[14]:"",kind==62?",":"",kind==62?v[15]:"",kind==62?",":"",
    kind==62?v[16]:"",kind==62?",":"",kind==62?v[17]:"",kind==62?",":"",kind==62?v[18]:"",kind==62?",":"",kind==62?v[19]:"",kind==62?")":"");
  return n>0&&size_t(n)<capacity;}
void unchanged(const status& a,const status& b){const saved cursor{a.state};CHECK(cursor.matches(b.state)&&a.current_revision==b.current_revision&&
  a.status.phase==b.status.phase&&a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&
  !memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger));}
bool read(FILE* file,char* out,size_t capacity){if(fflush(file)||fseek(file,0,SEEK_SET))return false;const auto n=fread(out,1,capacity-1,file);out[n]=0;
  return !ferror(file)&&n<capacity-1;}

struct syntax_probe{unsigned kind{};grammar::status outer{},rounds{},execution{},wrong_parent{};
  gd::optimize_command_syntax ordinary{};gd::optimize_session_command_syntax session{};
  gd::optimize_rounds_syntax ladder{};gd::optimize_execution_syntax policy{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<syntax_probe*>(opaque);size_t end=c.token_count();
  while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;
  ckit::grammarlet_handle parent{};grammar::token_range range{};
  if(p.kind==57){p.outer=gd::recognize_optimize_command(c,0,end,p.ordinary);parent=p.ordinary.outer.wrapper;range=p.ordinary.rounds_range;}
  else{p.outer=gd::recognize_optimize_session_command(c,0,end,p.session);parent=p.session.outer.wrapper;range=p.session.rounds_range;}
  if(p.outer!=grammar::status::matched)return;p.rounds=gd::recognize_optimize_rounds(c,range,parent,p.ladder);
  if(p.rounds!=grammar::status::matched)return;
  p.execution=gd::recognize_optimize_execution(c,p.ladder.execution_range,p.ladder.inner.wrapper,p.policy);
  gd::optimize_execution_syntax bad{};p.wrong_parent=gd::recognize_optimize_execution(c,p.ladder.execution_range,parent,bad);}
void authored_ranges(){const unsigned kinds[]{57,59,62};const char* v[20]{"1979","12","1","16777216","16777216","1","1","1","64","0","1","2","4194304","16777216","1","0","0","1000","1000000","1"};
  for(auto kind:kinds){if(kind!=57){v[2]="0";v[5]="6";v[6]="0";}char source[2048]{};REQUIRE(command(source,sizeof source,kind,"builder","all_profitable",v));
    ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;
    syntax_probe p{};p.kind=kind;ckit::graph g{o};uint32_t id{};REQUIRE(g.valid()&&g.add_rule({0x65786563706f6c67ULL,syntax_rule,&p},&id)==ckit::result::ok&&g.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d;REQUIRE(g.prepare(id,g.region(0).handle,d)==ckit::result::ok&&g.commit(d)==ckit::result::ok);
    CHECK(p.outer==grammar::status::matched&&p.rounds==grammar::status::matched&&p.execution==grammar::status::matched&&p.wrong_parent==grammar::status::native_error&&
      p.ladder.move_policy==gd::optimize_move_policy::all_profitable&&p.ladder.inner.count==7&&p.policy.inner.count==4);
    for(unsigned i=0;i<4;++i){const auto r=p.policy.expressions[i];const auto rule=gd::optimize_execution_numeric_rule(i);
      CHECK(r.present&&r.begin==p.ladder.execution_range.begin+2+2*i&&r.end==r.begin+1&&rule.word==i+1&&rule.minimum==(i<2?1u:0u)&&rule.maximum==(i==0?64u:i==1?4u:__UINT64_MAX__));}
  }}

void numeric_order(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2048]{};
    const char* v[20]{"1979","12","0","16777216","16777216","6","0","1","64","0","1","2","4194304","16777216","1","0","0","1000","1000000","1"};
    const auto reject=[&](const char* message){const auto before=observe(main);CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&
        (!message||strstr(e.message,message)));larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&same(before,observe(main))&&!w.object_count());};
    for(unsigned i=0;i<20;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,62,"builder","all_profitable",v));reject("expected unsigned integer");v[i]=old;}
    char long_name[65]{};memset(long_name,'x',64);v[0]="1-2";
    REQUIRE(command(source,sizeof source,62,long_name,"all_profitable",v));reject("object name exceeds 63 bytes");
    v[19]="1+";REQUIRE(command(source,sizeof source,62,long_name,"all_profitable",v));reject("expected unsigned integer");v[19]="1";
    v[0]="unknown_seed";v[10]="unknown_scan";v[14]="unknown_steps";
    const unsigned ordered_roles[]{0,10,14};for(unsigned role:ordered_roles){REQUIRE(command(source,sizeof source,62,"builder","all_profitable",v));
      CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&
        e.offset==size_t(strstr(source,v[role])-source));v[role]=role==0?"1979":"1";}
    const unsigned roles[]{10,10,11,11,12,13};const char* invalid[]{"0","65","0","5","0","0"};const char* messages[]{"SCAN","SCAN","B","B","WORK","OUTPUT"};
    for(unsigned i=0;i<6;++i){const auto old=v[roles[i]];v[roles[i]]=invalid[i];REQUIRE(command(source,sizeof source,62,"builder","all_profitable",v));reject(messages[i]);v[roles[i]]=old;}
    const char* wrappers[]{"execution_suffix","execution+0","(execution)"};for(const char* wrapper:wrappers){REQUIRE(command(source,sizeof source,62,"builder","all_profitable",v,wrapper));reject(nullptr);}
    REQUIRE(command(source,sizeof source,59,"builder",nullptr,v));reject("B > 1 requires all_profitable");
    v[2]="5";v[5]="1";v[6]="1";REQUIRE(command(source,sizeof source,57,"builder","all_profitable",v));reject("COUNT");
    v[2]="0";v[5]="6";v[6]="0";v[11]="1";v[12]=v[13]="0";
    REQUIRE(command(source,sizeof source,59,"builder",nullptr,v)&&ready(f,source,e));
    v[11]="2";v[12]="18446744073709551615";v[13]="1";
    REQUIRE(command(source,sizeof source,59,"builder","all_profitable",v));reject("candidate wave LIMIT plan exceeds uint64");
    v[12]="4194304";v[13]="16777216";char shadowed[2304]{};
    REQUIRE(command(source,sizeof source,59,"builder","all_profitable",v)&&snprintf(shadowed,sizeof shadowed,"const execution=99;%s",source)>0&&ready(f,shadowed,e));
    REQUIRE(f.begin(text("merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,6,0,1,64,0,execution(1,2,"),e));
    CHECK(f.refine(4,e)==larch3::parse_status::need_input);
    REQUIRE(f.append(text("4194304,16777216)));"),e)&&f.refine(4,e)==larch3::parse_status::ready);
  }CHECK(!main.current()&&!parse.current());}

larch3::automatic_run_options run(){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.explicit_scan_lanes=true;n.move_policy=larch3::automatic_move_policy::all_profitable;
  n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;
  n.radii.max_stages=1;auto& q=n.radii.scoring;q.scan_lanes=1;q.parsimony_coefficient=1;q.novelty_coefficient=0;q.delta_ceiling=-1;q.max_moves=0;
  q.evaluation_lanes=2;q.evaluation_work_bytes=4*mib;q.evaluation_output_bytes=16*mib;return p;}
void explicit_binding(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk initial{};REQUIRE(w.begin_merger_automatic(h,12,run(),initial,e));
    status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.operation.rounds.explicit_scan_lanes&&before.state.operation.rounds.radii.scoring.scan_lanes==1);
    for(unsigned variant=0;variant<2;++variant){auto bad=before.state;if(!variant)bad.operation.rounds.explicit_scan_lanes=false;else bad.operation.rounds.radii.scoring.scan_lanes=4;
      const saved cursor{bad};const auto memory=observe(main);chunk r{};
      CHECK(!w.collect_merger_auto_chunk(h,12,1,before.state.operation,bad,r,e)&&e.code==errc::invalid_graph&&!r.admitted&&cursor.matches(bad)&&
        !r.work.public_add_attempts&&!r.work.rounds.initial.snapshot.attempted&&same(memory,observe(main)));
      REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);}
  }CHECK(!main.current());}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,uint64_t committed,error& e){
  status before{},after{};REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);larch3::dispatch_result d{};
  CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==committed&&same(memory,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);}
void copied_responses(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));auto p=run();p.rounds.radii.scoring.evaluation_output_bytes=1;chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,p,r,e)&&r.admitted&&e.code==errc::resource_limit&&!r.work.rounds.baseline_added&&!r.work.rounds.alternatives_added);
    const auto& waves=r.work.rounds.last.last.evaluation_waves;REQUIRE(waves.attempted==1&&waves.last_count==2&&waves.failed==2&&!waves.generated);
    char bytes[65536]{};FILE* file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"explicit_scan_lanes=1")&&strstr(bytes,"evaluation_lanes=2 evaluation_work_limit_bytes=4194304 evaluation_output_limit_bytes=1")&&
      strstr(bytes,"last_candidate_wave_lanes=2")&&strstr(bytes,"last_candidate_wave_failed=2")&&strstr(bytes,"last_candidate_wave_count=2"));fclose(file);
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_response(file,"copied",r.work.rounds)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"last_candidate_wave_failed=2")&&strstr(bytes,"last_candidate_wave_generated=0"));fclose(file);
    for(unsigned variant=0;variant<15;++variant){auto bad=r;auto& q=bad.work.rounds.last.last.evaluation_waves;
      if(variant==0)bad.operation.rounds.radii.scoring.scan_lanes=0;
      if(variant==1)bad.operation.rounds.radii.scoring.evaluation_lanes=5;
      if(variant==2)bad.operation.rounds.radii.scoring.evaluation_work_bytes=0;
      if(variant==3)bad.operation.rounds.radii.scoring.evaluation_output_bytes=0;
      if(variant==4)bad.operation.rounds.radii.scoring.evaluation_work_bytes=__UINT64_MAX__;
      if(variant==5)q.last_count=5;if(variant==6)++q.lane_reserved_bytes;if(variant==7)q.verified=2;
      if(variant==8)q.working.current_bytes=1;if(variant==9)q.assigned.owners=3;
      if(variant==10)q.last_batch.submitted=3;if(variant==11)q.last[2].initialized=true;
      if(variant==12)q.last[0].replay.assignment.status=sampling_job_status(255);
      if(variant==13)q.last[0].term.attempted=true;if(variant==14)q.queries=1;
      bad.work.rounds.operation=bad.operation.rounds;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_response(file,"copied",bad.work.rounds)&&ftell(file)==0);fclose(file);
    }
    status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_optimize_status_response(file,"copied",s)&&read(file,bytes,sizeof bytes)&&strstr(bytes,"explicit_scan_lanes=1")&&
      strstr(bytes,"evaluation_lanes=2")&&!strstr(bytes,"last_candidate_wave_"));fclose(file);
    for(unsigned variant=0;variant<3;++variant){auto bad=s;auto& q=bad.state.operation.rounds.radii.scoring;
      if(variant==0)q.scan_lanes=65;if(variant==1)q.evaluation_lanes=0;if(variant==2)q.evaluation_output_bytes=0;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_status_response(file,"copied",bad)&&ftell(file)==0);fclose(file);}
    auto serial=s;serial.state.operation.rounds.radii.scoring.evaluation_lanes=1;
    serial.state.operation.rounds.radii.scoring.evaluation_work_bytes=serial.state.operation.rounds.radii.scoring.evaluation_output_bytes=__UINT64_MAX__;
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_status_response(file,"copied",serial)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"evaluation_lanes=1 evaluation_work_limit_bytes=18446744073709551615 evaluation_output_limit_bytes=18446744073709551615"));fclose(file);
    serial.state.operation.rounds.explicit_scan_lanes=false;file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_optimize_status_response(file,"copied",serial)&&read(file,bytes,sizeof bytes)&&!strstr(bytes,"explicit_scan_lanes=")&&!strstr(bytes,"evaluation_lanes="));fclose(file);
  }CHECK(!main.current());}
void admitted_and_epipe(const char* path,bool output_failure){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));
    larch3::command_frontend f{parse};larch3::dispatch_result d{};
    const char* source=output_failure?
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,6,0,1,64,0,execution(1,2,4194304,1)));drop(held);":
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(all_profitable,6,0,1,64,0,execution(3-2,1+1,4*1048576,8*2097152)));drop(held);";
    REQUIRE(ready(f,source,e));const auto current=main.current(),reserved=w.reserved_bytes();FILE* sink{};int descriptors[2]{};void(*previous)(int)=SIG_DFL;
    if(!output_failure){REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);
      sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));}
    CHECK(!f.dispatch(w,sink,d,e)&&d.committed_commands==1&&e.code==(output_failure?errc::resource_limit:errc::io)&&
      main.current()==current&&w.reserved_bytes()==reserved&&w.graph_view(held,e));
    if(sink){fclose(sink);signal(SIGPIPE,previous);}status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));
    CHECK(s.initialized&&s.ready&&s.usable&&!s.stale&&s.state.operation.rounds.explicit_scan_lanes&&s.state.operation.rounds.radii.scoring.scan_lanes==1&&
      s.state.operation.rounds.radii.scoring.evaluation_lanes==2&&s.state.operation.rounds.radii.scoring.evaluation_work_bytes==4*mib&&
      s.state.operation.rounds.radii.scoring.evaluation_output_bytes==(output_failure?1:16*mib)&&s.state.progress.attempted_iterations==1&&s.state.progress.public_add_attempts==uint64_t(!output_failure)&&
      s.state.progress.next_iteration==uint64_t(!output_failure)&&s.state.progress.failed==output_failure&&s.state.progress.terminal==output_failure);
    sticky(f,w,main,h,1,e);
  }CHECK(!main.current()&&!parse.current());}
} // namespace
int main(){authored_ranges();numeric_order();char directory[]="/tmp/ogi-execution-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):fc::emit(constant(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  explicit_binding(paths[0]);copied_responses(paths[1]);admitted_and_epipe(paths[1],true);admitted_and_epipe(paths[0],false);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("execution policy guards pass");return failures?1:0;}
