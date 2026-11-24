#include "larch3_grammar_regional.hpp"
#include <limits.h>
namespace grammar_regional {
namespace {
bool number(const char* s,uint64_t& x) noexcept {x=0;if(!s||!*s)return false;for(;*s;++s){if(*s<'0'||*s>'9'||x>(none-uint64_t(*s-'0'))/10)return false;x=x*10+uint64_t(*s-'0');}return true;}
}
void usage() noexcept {fprintf(stderr,"usage: larch3-grammar-regional-experiment SOURCE.pb WITNESS.pb REPORT.jsonl [--output-prefix P] [--producer solver|multifurcation] [--engine auto|full|inc] [--carrier WIRE_ID] [--work N] [--seconds N] [--search-work N] [--starts N] [--rounds N] [--seed N]\n");}
bool parse(int argc,char** argv,settings& p) noexcept {
 if(argc<4||!*argv[1]||!*argv[2]||!*argv[3]||(argc-4)%2)return false;
 for(int i=4;i<argc;i+=2){const auto* k=argv[i];const auto* v=argv[i+1];if(!*v)return false;
  if(!strcmp(k,"--output-prefix")){p.prefix=v;continue;}
  if(!strcmp(k,"--producer")){
   if(!strcmp(v,"solver"))p.multifurcation_exchange=false;
   else if(!strcmp(v,"multifurcation"))p.multifurcation_exchange=true;
   else return false;
   continue;
  }
  if(!strcmp(k,"--engine")){if(!strcmp(v,"auto"))p.engine=native_context_engine::automatic;else if(!strcmp(v,"full"))p.engine=native_context_engine::full;else if(!strcmp(v,"inc"))p.engine=native_context_engine::incremental;else return false;continue;}
  uint64_t n{};if(!number(v,n))return false;
  if(!strcmp(k,"--seed")){p.seed=n;continue;}
  if(!strcmp(k,"--carrier")){if(n>INT64_MAX||p.carrier_count==8)return false;for(uint64_t j=0;j<p.carrier_count;++j)if(p.carriers[j]==n)return false;p.carriers[p.carrier_count++]=n;continue;}
  if(!strcmp(k,"--starts")){if(n>8)return false;p.starts=n;continue;}
  if(!strcmp(k,"--rounds")){if(n>1000000)return false;p.rounds=n;continue;}
  if(!finite(n))return false;
  if(!strcmp(k,"--work"))p.work=n;else if(!strcmp(k,"--seconds")){if(!checked_mul(n,1000000000ULL,p.ns)||!finite(p.ns))return false;}
  else if(!strcmp(k,"--call-work"))p.call=n;else if(!strcmp(k,"--search-work"))p.search_work=n;
  else if(!strcmp(k,"--trials"))p.trials=n;else if(!strcmp(k,"--accepts"))p.accepts=n;
  else if(!strcmp(k,"--sampled-targets")){if(n>2048)return false;p.sampled=n;}
  else if(!strcmp(k,"--min-leaves")){if(n<2||n>2048)return false;p.minimum=n;}
  else if(!strcmp(k,"--max-leaves")){if(n<2||n>2048)return false;p.maximum=n;}
  else if(!strcmp(k,"--regions")){if(n>8)return false;p.regions=n;}
  else if(!strcmp(k,"--outcomes")){if(n>16)return false;p.outcomes=n;}
  else if(!strcmp(k,"--macros")){if(n>16)return false;p.macros=n;}
  else if(!strcmp(k,"--production-nodes")){if(n>128)return false;p.production_nodes=n;}
  else if(!strcmp(k,"--production-edges")){if(n>1024)return false;p.production_edges=n;}
  else return false;
 }
 return p.minimum<=p.maximum&&(!p.multifurcation_exchange||
  (p.starts<=1&&p.engine!=native_context_engine::incremental));
}
bool meter::live(error& e) const noexcept {if(!remaining()||clock_ns()-began>=p.ns)return fail(e,errc::resource_limit,work.spent,"regional cumulative WORK/deadline exhausted");return true;}
bool meter::debit(uint64_t n,error& e) noexcept {return work.debit(n,e);}
void phase(meter& w,const char* name,const char* parent,uint64_t region_id,uint64_t outcome,uint64_t ns,uint64_t work,uint64_t copies,bool top,bool complete) noexcept {
 json_row r{w.out.stream,w.out.okay,"regional_phase"};r.s("phase",name);r.s("parent_phase",parent);r.u("region",region_id);r.u("outcome",outcome);r.u("ns",ns);r.u("work",work);r.u("copy_bytes",copies);r.b("top_level",top);r.b("complete",complete);
}
bool memory::retired() const noexcept {
 const memory_budget* all[]{&source,&input_witness,&working_witness,&chart,&candidate0,&candidate1,&query,&metadata,&witness_preparation,&boundaries,&boundary_scratch,&search,&search_scratch,&topology_capture,&response_copy,&local_literal,&literal_preparation,&literal_plan,&witness_map,&raw,&publication,&verification,&writer};
 for(auto* p:all)if(p->current())return false;
 return retention.drained&&response.drained&&response_scratch.drained&&!retention.current&&!response.current&&!response_scratch.current;
}
void memory::report(report_file& out) const noexcept {
 const memory_budget* all[]{&source,&input_witness,&working_witness,&chart,&candidate0,&candidate1,&query,&metadata,&witness_preparation,&boundaries,&boundary_scratch,&search,&search_scratch,&topology_capture,&response_copy,&local_literal,&literal_preparation,&literal_plan,&witness_map,&raw,&publication,&verification,&writer};
 const char* names[]{"source","input_witness","working_witness","chart","candidate0","candidate1","query","metadata","witness_preparation","boundaries","boundary_scratch","search","search_scratch","topology_capture","response_copy","local_literal","literal_preparation","literal_plan","witness_map","raw","publication","verification","writer"};
 for(size_t i=0;i<23;++i){const auto copies=all[i]->tracked_copy_bytes();json_row r{out.stream,out.okay,"budget"};r.s("role",names[i]);r.u("limit_bytes",all[i]->limit());r.u("current_bytes",all[i]->current());r.u("peak_bytes",all[i]->peak());r.u("copy_bytes",copies);r.s("scope","consumer_lifetime");r.s("copy_scope","provider_reported");r.b("copy_counter_saturated",copies==none);}
 const native_usage* private_roles[]{&retention,&response,&response_scratch};const char* private_names[]{"native_retention","native_response_owner","native_response_scratch"};const uint64_t limits[]{32*mib,32*mib,16*mib};
 for(size_t i=0;i<3;++i){const auto& x=*private_roles[i];json_row r{out.stream,out.okay,"budget"};r.s("role",private_names[i]);r.u("limit_bytes",limits[i]);r.u("current_bytes",x.current);r.u("peak_bytes",x.peak);r.u("copy_bytes",x.copies);r.s("scope",i?"native_response_capture_lifetimes":"native_retention_lifetimes");r.s("copy_scope",i==1?"combined_response_owner_and_scratch_reported_once":i==2?"included_in_native_response_owner":"provider_reported");r.b("copy_counter_saturated",x.saturated);}
}
}
int main(int argc,char** argv){
 using namespace grammar_regional;settings p;if(!parse(argc,argv,p)){grammar_regional::usage();return 2;}
 report_file out;error e{};if(!out.open(argv[3],e)){fprintf(stderr,"%s\n",e.message);return 1;}
 memory m;meter w{p,out};statistics s;
 const bool succeeded=execute(argv[1],argv[2],m,w,s,e);
 if(!succeeded){out.problem("regional_failure",e);fprintf(stderr,"regional failed: %s\n",e.message?e.message:"unknown");s.stop="failure";s.complete=false;}
 {json_row r{out.stream,out.okay,"regional_summary"};r.s("stop",s.stop);r.u("macros",s.macros);r.u("regions_selected",s.selected);r.u("regions_attempted",s.attempted);r.u("regions_completed",s.completed);r.u("regions_censored",s.censored);r.u("initial_value",s.initial);r.u("final_value",s.value);r.u("working_value",s.working);r.u("lower",s.exact?s.value:0);r.u("upper",s.value);r.u("work",w.work.spent);r.u("trials",w.trials);r.u("accepted",w.accepted);r.u("ns",clock_ns()-w.began);r.b("value_exact",s.exact);r.b("source_member",s.source_member);r.b("schedule_complete",s.schedule_complete);r.b("complete",s.complete);r.b("capped",s.capped);r.b("published",s.published);r.b("whole_verified",s.whole_verified);r.b("search_exhausted",false);}
 m.report(out);const bool retired=m.retired();{json_row r{out.stream,out.okay,"retirement"};r.b("execute_succeeded",succeeded);r.b("all_owned_roles_retired",retired);}
 if(!retired&&!e.message)fail(e,errc::invalid_graph,0,"regional ownership did not retire");const bool written=out.finish(e);return succeeded&&retired&&written?0:1;
}
