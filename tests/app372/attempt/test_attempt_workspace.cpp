#include "attempt_fixture.hpp"
namespace a=attempt372;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
uint64_t write_source(const char* file,const a::old::tree& literal,const a::masks& masks){
 memory_budget raw{64*a::mib};{graph g{};a::graph_for(g,raw,literal,masks);error e{};A372(save_native(g,file,raw,e));}A372(!raw.current());
 // PRIMARY is an actual ID from this exact public checkpoint reconstruction;
 // no equivalence between normalization IDs and preorder is assumed.
 memory_budget fold_memory{128*a::mib};uint64_t primary{};
 {input_source input{};graph g{};rs_fold f{};error e{};rs_fold_metrics m{};const load_options options{.memory=&raw,.max_nodes=100000,.max_edges=400000};
  A372(input.open(file,{},raw,e)&&load_native(input.view(),options,g,e)&&finalize_graph(g,options,e));
  A372(f.initialize_checkpoint(g,{.memory=&fold_memory},rs_normalization::explicit_binary,{a::work},m,e)&&m.prepared);a::observations(f,masks);primary=a::old::cut(f,a::old::members(literal,literal.primary));A372(primary!=f.root());}
 A372(!raw.current()&&!fold_memory.current());return primary;
}
rs_local_domain_metrics inspect(workspace& ws,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};A372(ws.inspect_rs_local_domain(h,r,e));return r.domain;}
void invalid(workspace& ws,rs_local_domain_handle h,const rs_local_domain_metrics& before){
 const uint64_t requests[]{0,17,__UINT64_MAX__};for(auto n:requests){resident_rs_local_domain_report r{};error e{};A372(ws.advance_rs_local_domain(h,n,r,e)!=rs_local_spr_outcome::complete);const auto got=inspect(ws,h);a::canonical(before,got);a::same_attempt(before.attempt,got.attempt);}
}
}
int main(int argc,char** argv){
 A372(argc==2);char source[1024]{},saved_file[1024]{};a::path(source,argv[1],"original-attempt.workspace.pb");a::path(saved_file,argv[1],"original-attempt.workspace.archive");
 const auto literal=a::old::make_tree(101,2);const a::masks masks{false,101};const auto primary=write_source(source,literal,masks);memory_budget main{256*a::mib};
 {workspace ws{main,a::old::workspace_options()};error e{};rs_local_domain_handle h{};resident_rs_local_domain_report begin{};const rs_conditional_port_spec plan[]{{primary,rs_conditional_port_role::mandatory}};
  a::phase="moderate workspace initialization and empty diagnostic";
  const bool initialized=ws.begin_rs_local_experiment("attempt-original",source,plan,1,{101,300},primary,19,a::old::policy(2),a::old::allowance(113,227),h,begin,e);
  if(!initialized||!begin.published)fprintf(stderr,"App372 ORIGINAL workspace initialization returned=%u error=%u offset=%llu message=%s attempted=%u published=%u ready=%u retained=%u outcome=%u stop=%u input_opened=%u loaded=%u finalized=%u prepared=%u verified=%u work=%llu W=%llu/%llu P=%llu/%llu\n",unsigned(initialized),unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",unsigned(begin.attempted),unsigned(begin.published),unsigned(begin.domain.ready),unsigned(begin.domain.retained),unsigned(begin.domain.outcome),unsigned(begin.domain.stop),unsigned(begin.experiment_input_opened),unsigned(begin.experiment_loaded),unsigned(begin.experiment_finalized),unsigned(begin.experiment_preparation.prepared),unsigned(begin.experiment_verification.completed),(unsigned long long)begin.domain.work,(unsigned long long)begin.domain.allowances.work_spent,(unsigned long long)begin.domain.allowances.work_limit,(unsigned long long)begin.domain.allowances.persistence_spent,(unsigned long long)begin.domain.allowances.persistence_limit);
  A372(initialized&&begin.published);
  a::empty(begin.domain.attempt);auto before=inspect(ws,h);a::empty(before.attempt);A372(before.allowances.work_spent>113);invalid(ws,h,before);
  a::phase="workspace admitted cancellation forwarding";ogi::stop_source stop{};A372(stop.request_stop());resident_rs_local_domain_report cancelled{};
  ws.advance_rs_local_domain(h,1,cancelled,e,stop.get_token());const auto stopped=inspect(ws,h);a::closed(before,cancelled.domain,stopped);a::canonical(before,stopped,false);
  A372(cancelled.domain.cancelled&&cancelled.domain.attempt.cancelled&&!cancelled.domain.attempt.preparation_entered&&!cancelled.domain.attempt.profile_complete&&!cancelled.domain.attempt.committed);invalid(ws,h,stopped);
  a::phase="workspace actual101 complete active0 profile and publication";resident_rs_local_domain_report advanced{};const auto status=ws.advance_rs_local_domain(h,1,advanced,e);const auto after=inspect(ws,h);
  A372(status!=rs_local_spr_outcome::unavailable&&advanced.domain.published&&after.loci==1);a::closed(stopped,advanced.domain,after);rs_local_locus_metrics row{};A372(ws.inspect_rs_local_domain_locus(h,0,row,e));a::committed(stopped,advanced.domain,row,masks);
  A372(after.score==3&&after.ua==3&&advanced.domain.attempt.member_count==101&&advanced.domain.attempt.local_nodes==201&&!advanced.domain.attempt.active_classes&&advanced.domain.attempt.invariant_classes==3);
  for(uint64_t i=0;i<101;++i){uint64_t leaf=__UINT64_MAX__;A372(ws.inspect_rs_local_domain_locus_member(h,0,i,leaf,e)&&leaf==i);}
  workspace_snapshot snapshot{};A372(ws.list_objects(snapshot,e)&&snapshot.has_local_domain);a::same_attempt(after.attempt,snapshot.local_domain.domain.attempt);a::same_attempt(after.attempt,inspect(ws,h).attempt);invalid(ws,h,after);
  a::phase="workspace checkpoint keeps diagnostic local; fresh restore empty";resident_rs_local_persistence_report saved{};
  A372(ws.checkpoint_rs_local_domain(h,saved_file,a::persistence(),saved,e)&&saved.persistence.completed&&saved.persistence.published);a::same_attempt(after.attempt,saved.persistence.domain.attempt);
  archive372::bytes bytes;bytes.read(saved_file);const auto wire=archive372::outer(bytes);A372(wire.version==2&&wire.epoch_words==37&&wire.epoch[30]==1);
  const auto held=inspect(ws,h);a::same_attempt(after.attempt,held.attempt);A372(ws.drop_rs_local_domain(h,e));
  uint64_t extra{};rs_local_domain_handle fresh{};resident_rs_local_persistence_report restored{};
  A372(ws.restore_rs_local_domain("attempt-restored",saved_file,a::persistence(),extra,fresh,restored,e)&&restored.persistence.completed&&restored.persistence.restored);const auto got=inspect(ws,fresh);
  a::empty(got.attempt);a::empty(restored.persistence.domain.attempt);A372(got.loci==held.loci&&got.revision==held.revision&&got.moves==held.moves&&got.starts==held.starts&&got.next_rng==held.next_rng&&got.score==held.score&&got.ua==held.ua&&got.allowances.work_spent==held.allowances.work_spent);
  a::empty(inspect(ws,fresh).attempt);A372(ws.drop_rs_local_domain(fresh,e));archive372::bytes unchanged;unchanged.read(saved_file);A372(unchanged.size==bytes.size&&!memcmp(unchanged.data,bytes.data,size_t(bytes.size)));
 }
 A372(!main.current()&&unlink(source)==0&&unlink(saved_file)==0);printf("App372 ORIGINAL attempt/workspace PASS moderate101 active0 initial_empty cancelled_closed forwarding_snapshot invalid_preservation restore_empty unchanged_wire\n");
}
