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
namespace ac=all_collect_test;namespace fc=final_context_test;namespace gd=larch3::grammar_detail;namespace grammar=ckit::grammar;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
using status=larch3::resident_merger_optimize_status_report;using chunk=larch3::resident_merger_auto_chunk_report;
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"scoring policy guard at %d\n",line);++failures;}}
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
bool command(char* out,size_t cap,unsigned kind,const char* name,const char* const v[23],const char* selector=nullptr,const char* wrapper="scoring"){
  const int n=snprintf(out,cap,"%s(%s,%s,%s,%s,sampling(minimum,%s,%s),rounds(%s%s%s,%s,%s,%s,%s,execution(%s,%s,%s,%s,%s(%s,%s,%s)))",
    kind==57?"merger_optimize":kind==59?"merger_optimize_begin":"merger_optimize_drift_begin",name,v[0],v[1],v[2],v[3],v[4],selector?selector:"",selector?",":"",
    v[5],v[6],v[7],v[8],v[9],v[10],v[11],v[12],v[13],wrapper,v[14],v[15],v[16]);
  if(n<=0||size_t(n)>=cap)return false;const int end=kind==62?snprintf(out+n,cap-size_t(n),",drift(walk_only,uniform,final,%s,%s,%s,%s,%s,%s));",v[17],v[18],v[19],v[20],v[21],v[22]):snprintf(out+n,cap-size_t(n),");");
  return end>0&&size_t(end)<cap-size_t(n);}
void unchanged(const status& a,const status& b){const saved cursor{a.state};CHECK(cursor.matches(b.state)&&a.current_revision==b.current_revision&&a.status.phase==b.status.phase&&
  a.status.nodes==b.status.nodes&&a.status.edges==b.status.edges&&!memcmp(&a.status.merger,&b.status.merger,sizeof a.status.merger));}
bool read(FILE* f,char* out,size_t cap){if(fflush(f)||fseek(f,0,SEEK_SET))return false;const auto n=fread(out,1,cap-1,f);out[n]=0;return !ferror(f)&&n<cap-1;}

struct probe{unsigned kind{};grammar::status outer{},rounds{},execution{},scoring{},wrong_parent{};
  gd::optimize_rounds_syntax ladder{};gd::optimize_execution_syntax work{};gd::optimize_scoring_syntax cost{};};
void syntax_rule(ckit::context& c,ckit::delta&,void* opaque)noexcept{auto& p=*static_cast<probe*>(opaque);size_t end=c.token_count();while(end&&c.token_at(end-1).kind==ckit::token_kind::newline)--end;
  if(end&&ckit::equal(c.text(c.token_at(end-1)),ckit::literal(";")))--end;ckit::grammarlet_handle parent{};grammar::token_range range{};
  if(p.kind==57){gd::optimize_command_syntax s{};p.outer=gd::recognize_optimize_command(c,0,end,s);parent=s.outer.wrapper;range=s.rounds_range;}
  else{gd::optimize_session_command_syntax s{};p.outer=gd::recognize_optimize_session_command(c,0,end,s);parent=s.outer.wrapper;range=s.rounds_range;}
  if(p.outer!=grammar::status::matched)return;p.rounds=gd::recognize_optimize_rounds(c,range,parent,p.ladder);if(p.rounds!=grammar::status::matched)return;
  p.execution=gd::recognize_optimize_execution(c,p.ladder.execution_range,p.ladder.inner.wrapper,p.work);if(p.execution!=grammar::status::matched)return;
  p.scoring=gd::recognize_optimize_scoring(c,p.work.scoring_range,p.work.inner.wrapper,p.cost);gd::optimize_scoring_syntax bad{};
  p.wrong_parent=gd::recognize_optimize_scoring(c,p.work.scoring_range,p.ladder.inner.wrapper,bad);}
void authored_ranges(){const unsigned kinds[]{57,59,62};const char* v[23]{"1979","12","1","16777216","16777216","1","1","1","64","1","1","2","4194304","16777216","3","1","16777216","1","0","0","1000","1000000","1"};
  for(auto kind:kinds){if(kind!=57){v[2]="0";v[5]="6";v[6]="0";v[9]="0";}char source[2304]{};REQUIRE(command(source,sizeof source,kind,"builder",v));
    ckit::options o{};o.budget.source_bytes=4096;o.budget.regions=16;o.budget.tokens=256;o.budget.facts=128;o.budget.rules=1;probe p{};p.kind=kind;ckit::graph g{o};uint32_t id{};
    REQUIRE(g.valid()&&g.add_rule({0x73636f72696e6767ULL,syntax_rule,&p},&id)==ckit::result::ok&&g.set_source(ckit::literal(source))==ckit::result::ok);
    ckit::delta d;REQUIRE(g.prepare(id,g.region(0).handle,d)==ckit::result::ok&&g.commit(d)==ckit::result::ok);
    CHECK(p.outer==grammar::status::matched&&p.rounds==grammar::status::matched&&p.execution==grammar::status::matched&&p.scoring==grammar::status::matched&&
      p.wrong_parent==grammar::status::native_error&&p.work.inner.count==5&&p.cost.inner.count==3);
    for(unsigned i=0;i<3;++i){const auto r=p.cost.expressions[i];const auto rule=gd::optimize_scoring_numeric_rule(i);CHECK(r.present&&r.begin==p.work.scoring_range.begin+2+2*i&&
      r.end==r.begin+1&&rule.word==i+1&&!rule.minimum&&rule.maximum==(i<2?uint64_t{2147483647}:__UINT64_MAX__));}
  }}

void numeric_order(){memory_budget main{64*mib},parse{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::command_frontend f{parse};char source[2304]{};
    const char* v[23]{"1979","12","0","16777216","16777216","6","0","1","64","0","1","2","4194304","16777216","3","1","16777216","1","0","0","1000","1000000","1"};
    const auto reject=[&](const char* message){const auto memory=observe(main);CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&(!message||strstr(e.message,message)));
      larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&!d.committed_commands&&!w.object_count()&&same(memory,observe(main)));};
    for(unsigned i=0;i<23;++i){const auto old=v[i];v[i]="1+";REQUIRE(command(source,sizeof source,62,"builder",v));reject("expected unsigned integer");v[i]=old;}
    char long_name[65]{};memset(long_name,'x',64);v[0]="1-2";REQUIRE(command(source,sizeof source,62,long_name,v));reject("object name exceeds 63 bytes");
    v[14]="1+";REQUIRE(command(source,sizeof source,62,long_name,v));reject("expected unsigned integer");v[14]="3";
    v[0]="unknown_seed";v[10]="unknown_scan";v[14]="unknown_pc";v[17]="unknown_steps";const unsigned roles[]{0,10,14,17};
    for(auto role:roles){REQUIRE(command(source,sizeof source,62,"builder",v));CHECK(f.begin(text(source),e)&&f.refine(4,e)==larch3::parse_status::invalid&&strstr(e.message,"unknown constant name")&&e.offset==size_t(strstr(source,v[role])-source));v[role]=role==0?"1979":role==14?"3":"1";}
    for(unsigned role=14;role<16;++role){const auto old=v[role];v[role]="2147483648";REQUIRE(command(source,sizeof source,62,"builder",v));reject(role==14?"PC":"NC");v[role]="0-1";
      REQUIRE(command(source,sizeof source,62,"builder",v));reject(nullptr);v[role]=old;}
    v[16]="0";REQUIRE(command(source,sizeof source,62,"builder",v));reject("QUERY");v[16]="16777216";
    v[15]="0";REQUIRE(command(source,sizeof source,62,"builder",v)&&ready(f,source,e));v[11]="1";v[16]="0";
    REQUIRE(command(source,sizeof source,59,"builder",v)&&ready(f,source,e));
    v[14]="2147483647";v[15]="2147483647";v[16]="16777216";REQUIRE(command(source,sizeof source,59,"builder",v)&&ready(f,source,e));
    v[14]="1";v[15]="0";v[16]="0";v[11]="2";REQUIRE(command(source,sizeof source,59,"builder",v,"all_profitable")&&ready(f,source,e));
    v[14]="2";REQUIRE(command(source,sizeof source,59,"builder",v,"all_profitable"));reject("ALL requires PC1 and NC0");
    v[14]="1";v[15]="1";v[16]="16777216";REQUIRE(command(source,sizeof source,59,"builder",v,"all_profitable"));reject("ALL requires PC1 and NC0");
    v[2]="5";v[5]="1";v[6]="1";v[9]="1";REQUIRE(command(source,sizeof source,57,"builder",v));reject("COUNT");v[2]="0";v[5]="6";v[6]="0";v[9]="0";
    const char* wrappers[]{"scoring_suffix","scoring+0","(scoring)"};for(auto wrapper:wrappers){REQUIRE(command(source,sizeof source,59,"builder",v,nullptr,wrapper));reject(nullptr);}
    REQUIRE(command(source,sizeof source,59,"builder",v));char shadowed[2560]{};REQUIRE(snprintf(shadowed,sizeof shadowed,"const scoring=99;%s",source)>0&&ready(f,shadowed,e));
    REQUIRE(f.begin(text("merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,0,1,64,0,execution(1,2,4194304,16777216,scoring(3,1,"),e));
    CHECK(f.refine(4,e)==larch3::parse_status::need_input);REQUIRE(f.append(text("16777216))));"),e)&&f.refine(4,e)==larch3::parse_status::ready);
  }CHECK(!main.current()&&!parse.current());}
larch3::automatic_run_options run(uint64_t query=16*mib){larch3::automatic_run_options p{};p.total_iterations=6;auto& n=p.rounds;n.sample_seed=1979;n.max_iterations=1;n.patience=0;
  n.source_bytes=n.initial_tree_bytes=16*mib;n.explicit_scan_lanes=n.explicit_scoring=true;n.selection.switch_after=__UINT64_MAX__;n.selection.min_leaves=2;n.selection.max_leaves=8;
  n.selection.selection_seed=1979;n.selection.radius=2;n.selection.pair_cap=64;n.radii.max_stages=1;auto& s=n.radii.scoring;s.scan_lanes=1;s.evaluation_lanes=2;
  s.evaluation_work_bytes=4*mib;s.evaluation_output_bytes=16*mib;s.parsimony_coefficient=3;s.novelty_coefficient=1;s.delta_ceiling=-1;s.max_moves=1;s.query_bytes=query;return p;}
void binding_and_overflow(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk initial{};REQUIRE(w.begin_merger_automatic(h,12,run(),initial,e));status before{},after{};
    REQUIRE(w.inspect_merger_automatic(h,before,e));CHECK(before.state.operation.rounds.explicit_scoring);
    for(unsigned i=0;i<4;++i){auto bad=before.state;auto& n=bad.operation.rounds;if(i==0)n.explicit_scoring=false;if(i==1)++n.radii.scoring.parsimony_coefficient;
      if(i==2)++n.radii.scoring.novelty_coefficient;if(i==3)++n.radii.scoring.query_bytes;const saved cursor{bad};const auto memory=observe(main);chunk r{};
      CHECK(!w.collect_merger_auto_chunk(h,12,1,before.state.operation,bad,r,e)&&e.code==errc::invalid_graph&&!r.admitted&&cursor.matches(bad)&&
        !r.work.public_add_attempts&&!r.work.rounds.initial.snapshot.attempted&&same(memory,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);}
    larch3::automatic_run_state fresh{};chunk denied{};const auto memory=observe(main);
    CHECK(!w.collect_merger_auto_chunk(h,12,1,run(__UINT64_MAX__),fresh,denied,e)&&e.code==errc::overflow&&!denied.admitted&&!fresh.progress.initialized&&
      !denied.work.public_add_attempts&&!denied.work.rounds.initial.snapshot.attempted&&same(memory,observe(main)));REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);
  }CHECK(!main.current());}
void sticky(larch3::command_frontend& f,larch3::workspace& w,memory_budget& main,larch3::merger_handle h,error& e){status before{},after{};
  REQUIRE(w.inspect_merger_automatic(h,before,e));const auto memory=observe(main);larch3::dispatch_result d{};CHECK(!f.dispatch(w,nullptr,d,e)&&d.committed_commands==1&&same(memory,observe(main)));
  REQUIRE(w.inspect_merger_automatic(h,after,e));unchanged(before,after);}
void copied_responses(const char* path){memory_budget main{64*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));chunk r{};
    CHECK(!w.begin_merger_automatic(h,12,run(1),r,e)&&r.admitted&&e.code==errc::resource_limit&&!r.work.rounds.baseline_added&&!r.work.rounds.alternatives_added);
    const auto& q=r.work.rounds.last.last.evaluation_waves;REQUIRE(q.generated==2&&q.verified==1&&!q.completed&&q.queries==1&&!q.evaluated&&
      q.last[0].term.attempted&&!q.last[0].term.complete&&!q.last[1].term.attempted&&!q.working.current_bytes&&!q.assigned.current_bytes);
    char bytes[65536]{};FILE* file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_chunk_response(file,"copied",true,r)&&read(file,bytes,sizeof bytes)&&
      strstr(bytes,"explicit_scoring=1 parsimony_coefficient=3 novelty_coefficient=1 delta_ceiling=-1 query_limit_bytes=1")&&
      strstr(bytes,"last_candidate_wave_generated=2")&&strstr(bytes,"last_candidate_wave_queries=1")&&strstr(bytes,"last_candidate_wave_evaluated=0"));fclose(file);
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_response(file,"copied",r.work.rounds)&&read(file,bytes,sizeof bytes)&&strstr(bytes,"query_limit_bytes=1"));fclose(file);
    for(unsigned variant=0;variant<5;++variant){auto bad=r;auto& s=bad.operation.rounds.radii.scoring;if(variant==0)s.parsimony_coefficient=-1;if(variant==1)s.novelty_coefficient=-1;
      if(variant==2)s.delta_ceiling=0;if(variant==3)s.all_scored=true;if(variant==4)s.query_bytes=0;bad.work.rounds.operation=bad.operation.rounds;
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_chunk_response(file,"copied",true,bad)&&ftell(file)==0);fclose(file);
      file=tmpfile();REQUIRE(file);CHECK(!larch3::write_merger_optimize_response(file,"copied",bad.work.rounds)&&ftell(file)==0);fclose(file);}
    status status_report{};REQUIRE(w.inspect_merger_automatic(h,status_report,e));file=tmpfile();REQUIRE(file);
    CHECK(larch3::write_merger_optimize_status_response(file,"copied",status_report)&&read(file,bytes,sizeof bytes)&&strstr(bytes,"explicit_scoring=1")&&!strstr(bytes,"last_candidate_wave_"));fclose(file);
    for(unsigned variant=0;variant<5;++variant){auto bad=status_report;auto& s=bad.state.operation.rounds.radii.scoring;if(variant==0)s.parsimony_coefficient=-1;if(variant==1)s.novelty_coefficient=-1;
      if(variant==2)s.delta_ceiling=0;if(variant==3)s.all_scored=true;if(variant==4)s.query_bytes=0;file=tmpfile();REQUIRE(file);
      CHECK(!larch3::write_merger_optimize_status_response(file,"copied",bad)&&ftell(file)==0);fclose(file);}
    auto serial=status_report;auto& s=serial.state.operation.rounds.radii.scoring;s.evaluation_lanes=1;s.novelty_coefficient=0;s.query_bytes=__UINT64_MAX__;
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_status_response(file,"copied",serial)&&read(file,bytes,sizeof bytes)&&strstr(bytes,"query_limit_bytes=18446744073709551615"));fclose(file);
    serial.state.operation.rounds.explicit_scoring=false;s.parsimony_coefficient=-3;s.novelty_coefficient=-1;s.delta_ceiling=0;s.all_scored=true;
    file=tmpfile();REQUIRE(file);CHECK(larch3::write_merger_optimize_status_response(file,"copied",serial)&&read(file,bytes,sizeof bytes)&&!strstr(bytes,"explicit_scoring="));fclose(file);
  }CHECK(!main.current());}
void failure_and_epipe(const char* path,bool query_failure){memory_budget main{64*mib},parse{16*mib},scratch{16*mib};error e{};
  {larch3::workspace w{main,options()};larch3::merger_handle h{};REQUIRE(open(w,path,h,e));larch3::object_handle held{};REQUIRE(w.load("held",path,held,e));larch3::command_frontend f{parse};larch3::dispatch_result d{};
    const char* source=query_failure?
      "merger_optimize_begin(builder,1979,12,0,sampling(minimum,16777216,16777216),rounds(6,0,1,64,0,execution(1,2,4194304,16777216,scoring(3,1,1))));drop(held);":
      "const q=8*2097152;merger_optimize_begin(builder,1979,12,0,sampling(minimum,q,q),rounds(6,0,1,64,0,execution(1,2,4*1048576,q,scoring(1+2,3-2,q))));drop(held);";
    REQUIRE(ready(f,source,e));const auto current=main.current(),reserved=w.reserved_bytes();int descriptors[2]{};FILE* sink{};void(*previous)(int)=SIG_DFL;
    if(!query_failure){REQUIRE(!pipe(descriptors)&&!close(descriptors[0]));previous=signal(SIGPIPE,SIG_IGN);REQUIRE(previous!=SIG_ERR);sink=fdopen(descriptors[1],"w");REQUIRE(sink&&!setvbuf(sink,nullptr,_IONBF,0));}
    CHECK(!f.dispatch(w,sink,d,e)&&d.committed_commands==1&&e.code==(query_failure?errc::resource_limit:errc::io)&&main.current()==current&&w.reserved_bytes()==reserved&&w.graph_view(held,e));
    if(sink){fclose(sink);signal(SIGPIPE,previous);}status s{};REQUIRE(w.inspect_merger_automatic(h,s,e));const auto& n=s.state.operation.rounds;const auto& p=s.state.progress;
    CHECK(s.initialized&&s.ready&&s.usable&&!s.stale&&n.explicit_scoring&&n.radii.scoring.parsimony_coefficient==3&&n.radii.scoring.novelty_coefficient==1&&
      n.radii.scoring.query_bytes==(query_failure?1:16*mib)&&n.radii.scoring.delta_ceiling==-1&&p.public_add_attempts==uint64_t(!query_failure)&&p.attempted_iterations==1&&
      p.next_iteration==uint64_t(!query_failure)&&p.failed==query_failure&&p.terminal==query_failure);sticky(f,w,main,h,e);
    if(query_failure){larch3::object_handle prefix{};larch3::resident_merger_prepared_publish_report published{};larch3::resident_merger_retire_report retired{};
      REQUIRE(w.drop_graph(held,e)&&w.publish_merger_prepared("prefix",h,prefix,published,e)&&w.retire_merger(h,retired,e));const auto* g=w.graph_view(prefix,e);REQUIRE(g);
      ac::projection seed{};for(auto edge:ac::base)seed.add(edge);seed.finish();
      CHECK(!retired.released.current_bytes&&ac::science(*g,seed)&&validate_semantics(*g,{.memory=&scratch},e));}
  }CHECK(!main.current()&&!parse.current()&&!scratch.current());}
} // namespace
int main(){authored_ranges();numeric_order();char directory[]="/tmp/ogi-scoring-guards-XXXXXX";if(!mkdtemp(directory))return 1;char paths[2][512]{};
  for(unsigned i=0;i<2;++i){snprintf(paths[i],sizeof paths[i],"%s/source%u.pb",directory,i);memory_budget memory{32*mib},writer{8*mib};graph g{};error e{};
    if(!(i?ac::ct::emit(g,{.memory=&memory},e):fc::emit(constant(),g,{.memory=&memory},e))||!save_native(g,paths[i],writer,e))return 1;}
  binding_and_overflow(paths[0]);copied_responses(paths[1]);failure_and_epipe(paths[1],true);failure_and_epipe(paths[0],false);
  for(auto path:paths)CHECK(!unlink(path));CHECK(!rmdir(directory));if(!failures)puts("scoring policy guards pass");return failures?1:0;}
