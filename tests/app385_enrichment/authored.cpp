#include "integration_support.hpp"
namespace t=app385;namespace i=app385_integration;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
struct transcript {char bytes[65536]{};size_t size{};};
struct dispatch_failure {errc code{errc::none};uint64_t offset{};char message[512]{};error view()const{return {code,offset,message};}};
struct output_line {const char* bytes{};size_t size{};};
bool separator(char value){return value==' '||value=='\t'||value=='\r';}
const char* stop_name(rs_local_enrichment_stop stop){
 switch(stop){
  case rs_local_enrichment_stop::none:return "none";
  case rs_local_enrichment_stop::complete:return "complete";
  case rs_local_enrichment_stop::no_addition:return "no_addition";
  case rs_local_enrichment_stop::round_limit:return "round_limit";
  case rs_local_enrichment_stop::objective_limit:return "objective_limit";
  case rs_local_enrichment_stop::work_limit:return "work_limit";
  case rs_local_enrichment_stop::retention_limit:return "retention_limit";
  case rs_local_enrichment_stop::incomplete:return "incomplete";
  case rs_local_enrichment_stop::cancelled:return "cancelled";
  case rs_local_enrichment_stop::invalid:return "invalid";
 }A385(false);return "";
}
output_line unique_line(const transcript& response,const char* prefix){
 const size_t length=::strlen(prefix);output_line result{};unsigned matches{};
 for(size_t at=0;at<response.size;){size_t end=at;while(end<response.size&&response.bytes[end]!='\n')++end;
  const size_t size=end-at;
  if(size>=length&&!::memcmp(response.bytes+at,prefix,length)&&(size==length||separator(response.bytes[at+length]))){result={response.bytes+at,size};++matches;}
  at=end<response.size?end+1:end;
 }A385(matches==1);return result;
}
uint64_t field(output_line line,const char* label){
 const size_t length=::strlen(label);uint64_t value{};unsigned matches{};
 for(size_t at=0;at<line.size;){while(at<line.size&&separator(line.bytes[at]))++at;size_t end=at;while(end<line.size&&!separator(line.bytes[end]))++end;
  if(end-at>=length+1&&!::memcmp(line.bytes+at,label,length)&&line.bytes[at+length]=='='){
   A385(end-at>=length+2&&!matches);++matches;uint64_t parsed{};
   for(size_t digit=at+length+1;digit<end;++digit){A385(line.bytes[digit]>='0'&&line.bytes[digit]<='9');uint64_t shifted{};A385(checked_mul(parsed,uint64_t{10},shifted)&&checked_add(shifted,uint64_t(line.bytes[digit]-'0'),parsed));}
   value=parsed;
  }at=end;
 }A385(matches==1);return value;
}
output_line summary_line(const transcript& response,const char* operation,const rs_local_enrichment_summary& expected){
 char prefix[160]{};const auto n=::snprintf(prefix,sizeof prefix,"%s owner385",operation);A385(n>0&&size_t(n)<sizeof prefix);
 const auto line=unique_line(response,prefix);char exact[192]{};const auto count=::snprintf(exact,sizeof exact,"%s enrichment_stop=%s",prefix,stop_name(expected.stop));A385(count>0&&size_t(count)<sizeof exact);
 A385(line.size>=size_t(count)&&!::memcmp(line.bytes,exact,size_t(count))&&(line.size==size_t(count)||separator(line.bytes[count])));
 struct expected_field {const char* label;uint64_t value;};
 const expected_field fields[]{
  {"enrichment_bound",uint64_t(expected.bound)},{"enrichment_attempts",expected.attempts},
  {"enrichment_finished",expected.finished},{"enrichment_failures",expected.failures},{"enrichment_work",expected.work},
  {"ordinary_objectives",expected.ordinary_objectives},{"ordinary_cells",expected.ordinary_cells},
  {"conditional_context_objectives",expected.context_objectives},{"captured",expected.captured},{"admitted",expected.admitted},
  {"new_contexts",expected.new_contexts},{"last_port",expected.last_port},{"input_revision",expected.input_revision},{"result_revision",expected.result_revision},
  {"max_rounds",expected.policy.max_rounds},{"max_objectives",expected.policy.max_objectives},
  {"max_cells",expected.policy.max_cells},{"max_retained",expected.policy.max_retained}
 };
 for(const auto& item:fields)A385(field(line,item.label)==item.value);return line;
}
uint64_t provider_copies(const resident_rs_local_domain_report& before,const resident_rs_local_domain_report& after){
 uint64_t copies{};for(unsigned p=0;p<8;++p){A385(after.budgets[p].tracked_copy_bytes>=before.budgets[p].tracked_copy_bytes);copies=t::add(copies,after.budgets[p].tracked_copy_bytes-before.budgets[p].tracked_copy_bytes);}return copies;
}
void call_output(const transcript& response,const rs_local_enrichment_summary& before,const rs_local_enrichment_summary& after,uint64_t copies){
 summary_line(response,"rs_local_domain_enrich",after);const auto line=unique_line(response,"rs_local_domain_enrich_call owner385");
 A385(field(line,"attempted")==1&&field(line,"finished")==1&&field(line,"published")==uint64_t(after.admitted>before.admitted));
 A385(!field(line,"cancelled")&&!field(line,"stale")&&field(line,"work")==after.work-before.work&&field(line,"copy_bytes")==copies);
 const auto baseline=field(line,"ordinary_baseline_objective"),trials=field(line,"ordinary_trial_objectives");
 A385(baseline==1&&t::add(baseline,trials)==after.ordinary_objectives-before.ordinary_objectives);
 const auto complete=field(line,"ordinary_complete"),incomplete=field(line,"ordinary_incomplete");A385(complete<=1&&incomplete<=1&&complete+incomplete==1);
 A385(field(line,"call_context_objectives")==after.context_objectives-before.context_objectives);
}
i::refusal_observation refusal_output(const transcript& response,const rs_local_enrichment_summary& before,const rs_local_enrichment_summary& after,uint64_t copies){
 summary_line(response,"rs_local_domain_enrich",after);const auto line=unique_line(response,"rs_local_domain_enrich_call owner385");
 const auto attempted=field(line,"attempted"),finished=field(line,"finished"),published=field(line,"published"),cancelled=field(line,"cancelled"),stale=field(line,"stale");A385(attempted<=1&&finished<=1&&published<=1&&cancelled<=1&&stale<=1);
 const auto baseline=field(line,"ordinary_baseline_objective"),trials=field(line,"ordinary_trial_objectives"),complete=field(line,"ordinary_complete"),incomplete=field(line,"ordinary_incomplete");A385(baseline<=1&&complete<=1&&incomplete<=1&&complete+incomplete<=1&&field(line,"copy_bytes")==copies);
 A385(after.ordinary_cells>=before.ordinary_cells&&after.captured>=before.captured&&after.admitted>=before.admitted&&after.new_contexts>=before.new_contexts);
 // Physical cells and captured-bank totals are observed through typed owner
 // history; the authored call record exposes objective completion boundaries.
 return {bool(attempted),bool(finished),bool(published),bool(cancelled),bool(stale),field(line,"work"),t::add(baseline,trials),after.ordinary_cells-before.ordinary_cells,field(line,"call_context_objectives"),after.captured-before.captured,after.admitted-before.admitted,after.new_contexts-before.new_contexts};
}
bool script(workspace& w,const char* text,bool expected,uint64_t commits,transcript* response=nullptr,dispatch_failure* failure=nullptr){
 if(failure)*failure={};memory_budget parse{16*t::mib};command_frontend frontend{parse};error e{};const byte_view source{reinterpret_cast<const uint8_t*>(text),::strlen(text),0};
 if(!frontend.begin(source,e)||frontend.refine(1,e)!=parse_status::ready){A385(!expected&&!commits);return false;}
 FILE* output=::tmpfile();A385(output);dispatch_result result{};const bool ok=frontend.dispatch(w,output,result,e);
 if(ok!=expected||result.committed_commands!=commits)::fprintf(stderr,"App385 authored ok=%u expected=%u commits=%llu expected_commits=%llu error=%u message=%s script=%s\n",unsigned(ok),unsigned(expected),(unsigned long long)result.committed_commands,(unsigned long long)commits,unsigned(e.code),e.message?e.message:"",text);
 A385(ok==expected&&result.committed_commands==commits);
 if(failure){failure->code=e.code;failure->offset=e.offset;const auto length=e.message?::strlen(e.message):0;A385(length<sizeof failure->message);if(length)::memcpy(failure->message,e.message,length);failure->message[length]=0;}
 if(response){A385(!::fflush(output)&&!::fseeko(output,0,SEEK_END));const auto size=::ftello(output);A385(size>=0&&size_t(size)<sizeof response->bytes&&!::fseeko(output,0,SEEK_SET));response->size=size_t(size);A385(::fread(response->bytes,1,response->size,output)==response->size);response->bytes[response->size]=0;}
 if(ok){const auto before=::ftello(output);dispatch_result replay{};A385(frontend.dispatch(w,output,replay,e)&&replay.committed_commands==result.committed_commands&&::ftello(output)==before);}A385(!::fclose(output));return ok;
}
void command(char(&out)[4096],uint64_t revision,uint64_t port,const char* radius="100",const char* cap="1000",const char* neutral="8",const char* improving="8",const char* work="4000000000",const char* name="owner385",const char* ordinary="ordinary385"){const auto n=::snprintf(out,sizeof out,"rs_local_domain_enrich(%s,%s,%llu,%llu,%s,%s,%s,%s,%s);",name,ordinary,(unsigned long long)revision,(unsigned long long)port,radius,cap,neutral,improving,work);A385(n>0&&size_t(n)<sizeof out);}
uint64_t minimum(const i::choices& bank,const t::literal& literal){uint64_t out=t::none;for(size_t a=0;a<bank.count[0];++a)for(size_t b=0;b<bank.count[1];++b){const auto whole=i::assemble(literal,bank.key(0,a),bank.key(1,b));const auto truth=app385_oracle::whole(whole,literal.input);A385(truth.total!=t::none);if(truth.total<out)out=truth.total;}return out;}
void run(const char* directory,bool neutral){t::fixture source{neutral};char file[1024]{},bootstrap[1024]{};t::path(file,directory,neutral?"App385-authored-neutral.pb":"App385-authored-useful.pb");t::path(bootstrap,directory,neutral?"App385-authored-neutral-bootstrap.l3":"App385-authored-useful-bootstrap.l3");t::write_native(file,source.source);{t::roles memory{};rs_local_domain owner{};rs_local_domain_metrics made{};error e{};A385(t::initialize(owner,source,memory,made,e));i::checkpoint(owner,bootstrap,memory);owner.reset();A385(memory.empty());}memory_budget memory{512*t::mib};{workspace w{memory,t::options()};error e{};object_handle ordinary{};rs_fold_handle fold{};resident_rs_fold_report folded{};A385(w.load("ordinary385",file,ordinary,e)&&w.create_rs_fold("source385",ordinary,rs_normalization::input_order_left_comb,{t::work},fold,folded,e));rs_local_domain_handle owner{};resident_rs_local_persistence_report created{};uint64_t extra{};A385(w.restore_rs_local_domain("owner385",bootstrap,t::persistence(),extra,owner,created,e)&&created.persistence.restored);i::choices old{};i::capture(w,owner,source.source,old);A385(old.count[0]==1&&old.count[1]==1);const auto cold=i::summary(w,owner);A385(!cold.bound&&!cold.attempts);char text[4096]{};
 const auto reject=[&](const char* radius,const char* cap,const char* n,const char* gain,const char* work,uint64_t port=0,uint64_t revision=UINT64_MAX,const char* name="owner385",const char* raw="ordinary385"){const auto history=i::summary(w,owner);const auto state=i::inspect(w,owner);i::choices prior{};i::capture(w,owner,source.source,prior);command(text,revision==UINT64_MAX?state.revision:revision,port,radius,cap,n,gain,work,name,raw);A385(!script(w,text,false,0));i::same(history,i::summary(w,owner));i::same_domain(state,i::inspect(w,owner));i::choices next{};i::capture(w,owner,source.source,next);i::same(prior,next);};
 reject("0","1000","8","8","4000000000");reject("100","0","8","8","4000000000");reject("100","1000","0","0","4000000000");reject("100","1000","129","0","4000000000");reject("100","1000","64","65","4000000000");reject("100","1000","8","8","0");reject("100","1000","8","8","600000000001");reject("100","18446744073709551616","8","8","4000000000");reject("100","1000","8","8","4000000000",2);reject("100","1000","8","8","4000000000",0,0);reject("100","1000","8","8","4000000000",0,UINT64_MAX,"missing385");reject("100","1000","8","8","4000000000",0,UINT64_MAX,"owner385","missing385");
 // Numeric expressions refine through authored semantics; resident object
 // arguments bind literal names even when same-spelled constants exist.
 transcript paid_status{};
 for(unsigned call=0;call<4;++call){const unsigned selected=call%2;const auto state=i::inspect(w,owner);const auto history=i::summary(w,owner);const auto trials=i::trials(w,owner);i::choices prior{};i::capture(w,owner,source.source,prior);resident_rs_local_domain_report providers_before{},providers_after{};A385(w.inspect_rs_local_domain(owner,providers_before,e));command(text,state.revision,prior.ordinal[selected],"100",call<2?"1":"cap385",call<2?"2":"16",call<2?"2":"16");char expression[8192]{};A385(::snprintf(expression,sizeof expression,"const owner385=17;const ordinary385=23;const cap385=500+500;%s",text)>0);transcript response{};A385(script(w,expression,true,1,&response)&&response.size);const auto after=i::inspect(w,owner);const auto now=i::summary(w,owner);A385(now.bound&&now.attempts==history.attempts+1&&now.finished==history.finished+1&&!now.failures&&now.policy.max_rounds==16&&now.policy.max_objectives==100000&&now.policy.max_cells==1000000000000ULL&&now.policy.max_retained==128);A385(now.work>history.work&&after.allowances.work_spent-state.allowances.work_spent==now.work-history.work&&after.score==state.score&&after.ua==state.ua);A385(w.inspect_rs_local_domain(owner,providers_after,e));call_output(response,history,now,provider_copies(providers_before,providers_after));i::same(trials,i::trials(w,owner));i::choices next{};i::capture(w,owner,source.source,next);i::subset(prior,next);i::subset(old,next);A385(next.count[1-selected]==prior.count[1-selected]);if(call>=2)A385(next.count[selected]>1);A385(script(w,"rs_local_domain_enrich_status(owner385);",true,1,&paid_status)&&paid_status.size);summary_line(paid_status,"rs_local_domain_enrich_status",now);i::same(now,i::summary(w,owner));}
 i::choices grown{};i::capture(w,owner,source.source,grown);A385(grown.count[0]>1&&grown.count[1]>1);const auto exact_minimum=minimum(grown,source.source);const auto history=i::summary(w,owner);const auto before=i::inspect(w,owner);const auto j=i::trials(w,owner);
 // The status command's completed output survives a later native refusal in
 // the same authored program. No successful prefix is replayed or refilled.
 A385(::snprintf(text,sizeof text,"rs_local_domain_enrich_status(owner385);rs_local_domain_enrich(owner385,missing385,%llu,0,100,1000,8,8,4000000000);",(unsigned long long)before.revision)>0);transcript failure{};A385(!script(w,text,false,1,&failure)&&failure.size);const auto paid_line=summary_line(paid_status,"rs_local_domain_enrich_status",history),retained_line=summary_line(failure,"rs_local_domain_enrich_status",history);A385(paid_line.size==retained_line.size&&!::memcmp(paid_line.bytes,retained_line.bytes,paid_line.size));i::same(history,i::summary(w,owner));i::same_domain(before,i::inspect(w,owner));i::same(j,i::trials(w,owner));
 resident_rs_local_query_report query{};A385(w.query_rs_local_domain(owner,before.revision,t::query_limits(),query,e)!=rs_scaffold_outcome::unavailable&&query.query.finished&&query.query.summary.last.verified);const auto adopted=i::inspect(w,owner);A385(adopted.score==exact_minimum);if(neutral)A385(!query.query.adopted&&adopted.score==before.score);else A385(query.query.adopted&&adopted.score<before.score);i::choices after{};i::capture(w,owner,source.source,after);i::subset(grown,after);i::subset(old,after);
 if(!neutral){
  const auto prior=i::inspect(w,owner);const auto prior_history=i::summary(w,owner);const auto prior_J=i::trials(w,owner);i::choices prior_choices{};i::capture(w,owner,source.source,prior_choices);auto limits=t::limits();i::enrichment_available(prior,prior_history,limits);
  resident_rs_local_domain_report providers_before{},providers_after{};A385(w.inspect_rs_local_domain(owner,providers_before,e));command(text,prior.revision,prior_choices.ordinal[0]);transcript refused{};dispatch_failure failure{};A385(!script(w,text,false,0,&refused,&failure));
  const auto current=i::inspect(w,owner);const auto current_history=i::summary(w,owner);A385(w.inspect_rs_local_domain(owner,providers_after,e));const auto observed=refusal_output(refused,prior_history,current_history,provider_copies(providers_before,providers_after));
  i::paid_refusal_observed(prior,current,prior_history,current_history,prior_J,i::trials(w,owner),observed,limits,prior_choices.ordinal[0],failure.view(),i::stale_ordinary_mismatch);i::choices unchanged{};i::capture(w,owner,source.source,unchanged);i::same(prior_choices,unchanged);i::same(after,unchanged);
 }
 rs_fold_handle output{};resident_rs_local_domain_report finished{};A385(w.finish_rs_local_domain("authored385",owner,output,finished,e));const auto whole=t::snapshot(i::view(w,output));const auto truth=t::verify(i::view(w,output),source.source);A385(truth.total==adopted.score&&truth.ua==adopted.ua);for(unsigned p=0;p<2;++p)t::find(whole,t::members(source.source.whole,source.source.part_roots[p]));A385(w.drop_rs_local_domain(owner,e)&&w.drop_rs_fold(output,e)&&w.drop_rs_fold(fold,e)&&w.drop_graph(ordinary,e));workspace_snapshot empty{};A385(w.list_objects(empty,e)&&!empty.has_local_domain&&!empty.graph_count&&!empty.fold_count&&!empty.private_owned_bytes&&!empty.private_reserved_bytes);
 }A385(!memory.current()&&::unlink(file)==0&&::unlink(bootstrap)==0);}
}
int main(int argc,char** argv){A385(argc==2);t::phase="authored-decoupled-syntax-semantics-native-useful";run(argv[1],false);t::phase="authored-neutral-structural-diversity-and-history";run(argv[1],true);::puts("App385 Original authored PASS actual_frontend_engine both_parts repeated_finite_calls literal_names checked_expressions status_paid_history later_failure_output canonical_choices strict_query_authority source_retirement");}
