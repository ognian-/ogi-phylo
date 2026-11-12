#include "fixture.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
// Reuse notice: the closed App375 frontend stream/capture pattern is adapted
// here. Commands, malformed declarations, report checks and graphs are App376.
namespace t=prep376;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
workspace_options options(){auto out=t::old::prior::workspace_options();out.working_bytes=out.score_bytes=16*t::mib;return out;}
struct reference {t::data observations{};t::members part{};rs_local_domain_metrics domain{};rs_local_prepared_summary summary{};};
reference parent(const char* path){t::fixture f{};f.retire();const rs_local_prepared_start start{};t::begin(f,&start,1);t::step(f,t::basis(f.owner));t::discard(f);
 t::io_roles io{};t::checkpoint(f,path,io);return {f.observations,f.part,t::inspect(f.owner),t::prepared(f.owner).summary};}
void budgets(const resident_rs_local_domain_report& r){uint64_t sum{};for(const auto& b:r.budgets){A376(b.limit_bytes&&b.current_bytes<=b.peak_bytes&&b.peak_bytes<=b.limit_bytes&&b.scratch_peak_bytes<=b.peak_bytes);sum=t::add(sum,b.limit_bytes);}A376(sum<=r.reserved_bytes&&r.reserved_bytes<=options().aggregate_bytes);}
void close(workspace& ws,rs_local_domain_handle owner,const reference& ref,const char* name){error e{};resident_rs_local_domain_report report{};rs_fold_handle output{};
 A376(ws.finish_rs_local_domain(name,owner,output,report,e)&&ws.drop_rs_local_domain(owner,e));const auto* whole=ws.rs_fold_view(output,e);A376(whole);const auto truth=t::old::verify(*whole,ref.observations,ref.part);
 A376(truth.total==report.domain.score&&truth.ua==report.domain.ua&&ws.drop_rs_fold(output,e));workspace_snapshot all{};A376(ws.list_objects(all,e)&&!all.has_local_domain&&!all.fold_count&&!all.graph_count);
 A376(!ws.inspect_rs_local_domain(owner,report,e));}
struct native_result {rs_local_prepared_metrics metrics{};rs_local_domain_metrics domain{};};
native_result native(const char* path,const rs_local_prepared_start* starts,size_t count){t::old::roles roles{};t::io_roles io{};rs_local_domain owner{};uint64_t extra{};error e{};rs_local_domain_persistence_metrics restored{};
 A376(owner.restore(path,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,restored,e));const auto b=t::basis(owner);rs_local_prepared_metrics m{};
 A376(owner.begin_prepared_refinement(b,0,starts,count,t::limits(),m,e));for(unsigned i=0;!m.completed&&i<1024;++i)A376(owner.advance_prepared_refinement(b,512,t::calls(),m,e)!=rs_local_refinement_outcome::unavailable);
 A376(m.completed&&owner.publish_prepared_refinement(b,t::calls(),m,e)!=rs_local_refinement_outcome::unavailable&&m.published);native_result out{m,t::inspect(owner)};owner.reset();A376(roles.empty()&&io.empty());return out;}
void same_summary(const rs_local_prepared_summary& a,const rs_local_prepared_summary& b){A376(a.attempts==b.attempts&&a.finished==b.finished&&a.failures==b.failures&&a.discards==b.discards&&a.adoptions==b.adoptions&&a.candidates_scored==b.candidates_scored&&a.seed_evaluations==b.seed_evaluations&&a.starts_started==b.starts_started&&a.starts_completed==b.starts_completed&&a.accepted_nni==b.accepted_nni&&a.accepted_spr==b.accepted_spr&&a.retained==b.retained);
 const auto& x=a.last;const auto& y=b.last;A376(x.starts==y.starts&&x.starts_completed==y.starts_completed&&x.candidates_scored==y.candidates_scored&&x.seed_evaluations==y.seed_evaluations&&x.before_total==y.before_total&&x.before_ua==y.before_ua&&x.after_total==y.after_total&&x.after_ua==y.after_ua&&x.published==y.published&&x.adopted==y.adopted&&x.retained==y.retained);}
void typed(const char* directory){char path[1024]{};t::old::path(path,directory,"workspace-native-parent.bin");const auto ref=parent(path);const auto starts=t::declarations();const auto expected=native(path,starts.rows,starts.count);memory_budget memory{256*t::mib};
 {workspace ws{memory,options()};rs_local_domain_handle owner{};resident_rs_local_persistence_report restored{};uint64_t extra{};error e{};A376(ws.restore_rs_local_domain("resident",path,t::persistence(),extra,owner,restored,e));
  const auto before=restored.common.domain;resident_rs_local_prepared_report r{};A376(ws.begin_rs_local_prepared_refinement(owner,before.revision,0,starts.rows,starts.count,t::limits(),r,e)&&r.prepared.open);budgets(r.common);
  resident_rs_local_prepared_report stale{};A376(ws.advance_rs_local_prepared_refinement(owner,before.revision+1,1,t::calls(),stale,e)==rs_local_refinement_outcome::unavailable&&stale.prepared.stale&&stale.prepared.work==r.prepared.work);t::same_live(stale.prepared,r.prepared);
  {workspace other{memory,options()};resident_rs_local_prepared_report foreign{};A376(other.publish_rs_local_prepared_refinement(owner,before.revision,t::calls(),foreign,e)==rs_local_refinement_outcome::unavailable&&!foreign.prepared.work);}
  resident_rs_local_query_report query{};A376(ws.query_rs_local_domain(owner,before.revision,{},query,e)==rs_scaffold_outcome::unavailable&&!query.query.published);
  resident_rs_local_refinement_report old{};A376(ws.refine_rs_local_domain(owner,before.revision,0,{},t::old::limits(),old,e)==rs_local_refinement_outcome::unavailable&&!old.refinement.published);
  resident_rs_local_domain_report acquisition{};A376(ws.advance_rs_local_domain(owner,1,acquisition,e)==rs_local_spr_outcome::unavailable);
  for(unsigned i=0;!r.prepared.completed&&i<1024;++i){A376(ws.advance_rs_local_prepared_refinement(owner,before.revision,1+(i%3),t::calls(),r,e)!=rs_local_refinement_outcome::unavailable);budgets(r.common);}
  A376(r.prepared.completed);t::same_live(r.prepared,expected.metrics);A376(ws.publish_rs_local_prepared_refinement(owner,before.revision,t::calls(),r,e)!=rs_local_refinement_outcome::unavailable&&r.prepared.published&&!r.prepared.open);
  same_summary(r.prepared.summary,expected.metrics.summary);A376(r.common.domain.score==expected.domain.score&&r.common.domain.ua==expected.domain.ua&&r.common.domain.revision==expected.domain.revision);t::epoch(before,r.common.domain);budgets(r.common);
  const auto revision=r.common.domain.revision;A376(ws.begin_rs_local_prepared_refinement(owner,revision,0,starts.rows,1,t::limits(),r,e));A376(ws.advance_rs_local_prepared_refinement(owner,revision,1,t::calls(),r,e)!=rs_local_refinement_outcome::unavailable);
  const auto spent=r.common.domain.allowances.work_spent;A376(ws.discard_rs_local_prepared_refinement(owner,r,e)&&!r.prepared.open&&r.common.domain.allowances.work_spent>=spent);
  close(ws,owner,ref,"typed_whole");}
 A376(!memory.current()&&::unlink(path)==0);}
struct output {char* data{};size_t count{};~output(){::free(data);}void read(FILE* stream){A376(::fflush(stream)==0&&::fseeko(stream,0,SEEK_END)==0);const auto n=::ftello(stream);A376(n>=0&&uint64_t(n)<t::mib&&::fseeko(stream,0,SEEK_SET)==0);count=size_t(n);data=static_cast<char*>(::malloc(count+1));A376(data&&::fread(data,1,count,stream)==count);data[count]=0;}};
bool script(workspace& ws,const char* source,uint64_t commits,output* capture=nullptr){memory_budget memory{32*t::mib};bool ok{};{command_frontend front{memory};error e{};A376(front.begin({reinterpret_cast<const uint8_t*>(source),::strlen(source)},e));const auto status=front.refine(1,e);
 if(status==parse_status::ready){FILE* stream=::tmpfile();A376(stream);dispatch_result r{};ok=front.dispatch(ws,stream,r,e);if(r.committed_commands!=commits)::fprintf(stderr,"App376 authored commits=%llu expected=%llu err=%u message=%s SOURCE=%s\n",(unsigned long long)r.committed_commands,(unsigned long long)commits,unsigned(e.code),e.message?e.message:"",source);A376(r.committed_commands==commits);if(capture)capture->read(stream);A376(::fclose(stream)==0);}else A376(status==parse_status::invalid&&!commits);}A376(!memory.current());return ok;}
void contains(const output& out,const char* text){A376(out.data&&::strstr(out.data,text));}
void authored(const char* directory){char path[1024]{};t::old::path(path,directory,"workspace-authored-parent.bin");const auto ref=parent(path);memory_budget memory{256*t::mib};
 {workspace ws{memory,options()};char source[8192]{};A376(::snprintf(source,sizeof source,"rs_local_domain_restore(authored,\"%s\",0);rs_local_prepare(authored,%llu+0,0,\"current;independent:11;perturbed:17:2\",24,8,16,4000000000-0);rs_local_refine_prepared_status(authored);",path,(unsigned long long)ref.domain.revision)>0);output opened{};A376(script(ws,source,3,&opened));contains(opened,"rs_local");
  error e{};rs_local_domain_handle owner{};A376(ws.lookup_rs_local_domain("authored",owner,e));resident_rs_local_prepared_report before{};A376(ws.inspect_rs_local_prepared_refinement(owner,before,e)&&before.prepared.open&&before.prepared.starts==3);
  // A valid first command remains committed when the following domain action
  // is refused. The open preparation and carrier survive the failed suffix.
  A376(::snprintf(source,sizeof source,"rs_local_refine_prepared_status(authored);rs_local_refine_next(authored,%llu,1,4000000000);",(unsigned long long)(ref.domain.revision+1))>0);A376(!script(ws,source,1));
  resident_rs_local_prepared_report now{};A376(ws.inspect_rs_local_prepared_refinement(owner,now,e)&&now.prepared.open&&now.prepared.work==before.prepared.work);
  for(unsigned n=0;!now.prepared.completed&&n<1024;++n){A376(::snprintf(source,sizeof source,"rs_local_refine_next(authored,%llu,1,4000000000);",(unsigned long long)ref.domain.revision)>0);A376(script(ws,source,1));A376(ws.inspect_rs_local_prepared_refinement(owner,now,e));}
  A376(now.prepared.completed);A376(::snprintf(source,sizeof source,"rs_local_refine_publish(authored,%llu,4000000000);rs_local_refine_prepared_status(authored);",(unsigned long long)ref.domain.revision)>0);output published{};A376(script(ws,source,2,&published));contains(published,"rs_local");
  A376(ws.inspect_rs_local_prepared_refinement(owner,now,e)&&!now.prepared.open&&now.prepared.summary.last.published&&now.prepared.summary.last.starts==3);const auto revision=now.common.domain.revision;
  const char* bad[]{"","last","root:0","independent","independent:-1","independent:18446744073709551616","independent:1:2","perturbed:1:0","perturbed:1:65","current:1","current;;independent:1","current;current;current;current;current;current;current;current;current"};
  for(const char* declaration:bad){A376(::snprintf(source,sizeof source,"rs_local_prepare(authored,%llu,0,\"%s\",24,8,16,4000000000);",(unsigned long long)revision,declaration)>0);const auto model=now.common.domain;
   A376(!script(ws,source,0));A376(ws.inspect_rs_local_prepared_refinement(owner,now,e)&&!now.prepared.open);t::old::canonical(model,now.common.domain,true);}
  A376(::snprintf(source,sizeof source,"rs_local_prepare(authored,%llu,0,\"current\",1,0,1,4000000000);rs_local_refine_next(authored,%llu,1,4000000000);rs_local_refine_discard(authored);rs_local_refine_prepared_status(authored);",(unsigned long long)revision,(unsigned long long)revision)>0);output discarded{};A376(script(ws,source,4,&discarded));contains(discarded,"rs_local");
  A376(ws.inspect_rs_local_prepared_refinement(owner,now,e)&&!now.prepared.open&&now.prepared.summary.last.discarded&&now.prepared.summary.discards==ref.summary.discards+1);
  close(ws,owner,ref,"authored_whole");}
 A376(!memory.current()&&::unlink(path)==0);}
}
int main(int argc,char** argv){A376(argc==2);t::phase="typed-workspace-cold-native-equivalence";typed(argv[1]);t::phase="five-authored-commands-parser-prefix-rollback";authored(argv[1]);::puts("App376 ORIGINAL workspace PASS");}
