// Independent App369 IO original. Root alone compiles and executes after review.
#include "io_query.hpp"
#include "io_workspace.hpp"
#include "io_emit.hpp"
#include "../app368/io_wire.hpp"
#include <errno.h>
#include <inttypes.h>

namespace io=app369_io;namespace q=app368;namespace f=app368_io;
using namespace ogi_phylo;
namespace {
uint64_t semantic_refusals{},transport_refusals{},fresh_checks{};
uint64_t decimal(const char* text){errno=0;char* end{};const auto out=strtoull(text,&end,10);IO369(text[0]&&end&&!*end&&!errno);return out;}
void save_sidecars(const char* directory,const rs_local_domain& owner,const char* archive){
  char values[1024]{},query[1024]{};io::path(values,directory,"query.values");io::path(query,directory,"query.cells");
  f::save_values(values,io::snapshot(owner));io::bytes file;file.read(archive);const auto wire=io::inspect(file);io::wire_summary(wire,io::summary(owner));io::save_query_cells(query,wire.query);
}
void native_archive(const char* directory,bool producer_only=false){
  q::phase="App369-query-archive";q::fixture fixture{};fixture.setup(q::data{1},3,4,1,q::allowances(17,23));error e{};
  q::native_domain_metrics advanced{};IO369(fixture.domain.advance(1,advanced,e)!=rs_local_spr_outcome::unavailable&&advanced.loci==1);
  io::verify(fixture.domain,1);io::transient temporary{};
  char unqueried[1024]{},old[1024]{},saved[1024]{},bad[1024]{},again[1024]{};
  io::path(unqueried,directory,"unqueried.local");io::path(old,directory,"bounded-v1.local");io::path(saved,directory,"query.local");io::path(bad,directory,"refused.local");io::path(again,directory,"query-again.local");
  (void)io::save(fixture.domain,fixture.roles,temporary,unqueried);io::v1_from_unbound_v2(unqueried,old);
  io::bytes before_wire;before_wire.read(unqueried);const auto before_layout=io::inspect(before_wire);IO369(!before_layout.query[1]);
  const auto initial=io::snapshot(fixture.domain);const auto alias_tree=initial.tree;rs_fold alias{};q::native_domain_metrics aliased{};IO369(fixture.domain.finish(alias,aliased,e));
  fixture.retire_legacy();
  const auto searched=io::query(fixture.domain,io::query_limits(),1);IO369(searched.summary.last.verified);
  (void)io::save(fixture.domain,fixture.roles,temporary,saved,io::persistence(),f::fault::short_writes);
  io::bytes queried;queried.read(saved);const auto saved_layout=io::inspect(queried);io::epoch_literal_equal(before_wire,before_layout,queried,saved_layout);io::wire_summary(saved_layout,io::summary(fixture.domain));io::wire_policy(saved_layout,io::query_limits());
  const auto saved_values=io::snapshot(fixture.domain);save_sidecars(directory,fixture.domain,saved);
  if(producer_only){
    const auto attempts=io::summary(fixture.domain).attempts;fixture.domain.reset();q::verify(alias,alias_tree,q::data{1});q::retire(alias);IO369(fixture.roles.empty());
    printf("{\"status\":\"PASS\",\"legacy_retired\":1,\"active_mappings\":0,\"query_attempts\":%llu,\"loci\":%llu,\"next_rng\":%llu,\"W_spent\":%llu,\"P_spent\":%llu}\n",(unsigned long long)attempts,(unsigned long long)saved_values.summary[5],(unsigned long long)saved_values.summary[9],(unsigned long long)saved_values.summary[1],(unsigned long long)saved_values.summary[3]);return;
  }
  // No-replace and an actual 17-byte IO prefix preserve the completed query
  // record and logical model while charging their real persistence work.
  const auto complete_summary=io::summary(fixture.domain);(void)io::failed_save(fixture.domain,fixture.roles,temporary,saved);
  const auto partial=io::failed_save(fixture.domain,fixture.roles,temporary,bad,io::persistence(),f::fault::write_error);IO369(partial.work);io::summary_equal(complete_summary,io::summary(fixture.domain));
  (void)io::save(fixture.domain,fixture.roles,temporary,again);
  // The basis remains a process-local guard. Restore in this same native
  // C++ lifetime installs a different generation before another query.
  const auto old_basis=io::basis(fixture.domain);const auto ready_before=io::snapshot(fixture.domain);uint64_t no_extra{};rs_local_domain_persistence_metrics ready_refusal{};
  IO369(!fixture.domain.restore(saved,fixture.roles.budgets(),fixture.roles.output(),temporary.budgets(fixture.roles.scratch),temporary.io,io::persistence(),no_extra,ready_refusal,e)&&!ready_refusal.attempted&&!ready_refusal.work&&!no_extra);io::same_durable(ready_before,fixture.domain);io::summary_equal(complete_summary,io::summary(fixture.domain));IO369(io::basis(fixture.domain).generation==old_basis.generation);temporary.empty();
  fixture.domain.reset();uint64_t extra{};
  const auto loaded=io::restore(fixture.domain,fixture.roles,temporary,saved,extra);IO369(extra==loaded.work);io::same_durable(saved_values,fixture.domain,extra);io::summary_equal(complete_summary,io::summary(fixture.domain));io::guard_refusal(fixture.domain,old_basis);
  const auto fresh=io::basis(fixture.domain);IO369(fresh.generation!=old_basis.generation);io::verify(fixture.domain,1);++fresh_checks;
  // A zero-prefix request is a new bounded transaction over the restored
  // language. It consumes W but does not create another acquisition locus.
  const auto root_only=io::query(fixture.domain,io::narrow_query_limits(),1);IO369(root_only.summary.attempts==complete_summary.attempts+1);
  char narrowed[1024]{};io::path(narrowed,directory,"query-narrowed.local");(void)io::save(fixture.domain,fixture.roles,temporary,narrowed);
  io::bytes narrow_wire;narrow_wire.read(narrowed);const auto narrow=io::inspect(narrow_wire);io::wire_policy(narrow,io::narrow_query_limits());
  fixture.domain.reset();uint64_t narrowed_extra{};(void)io::restore(fixture.domain,fixture.roles,temporary,narrowed,narrowed_extra);
  (void)io::query(fixture.domain,io::query_limits(8192,32),1);char held[1024]{};io::path(held,directory,"query-held.local");(void)io::save(fixture.domain,fixture.roles,temporary,held);io::bytes held_wire;held_wire.read(held);const auto held_policy=io::inspect(held_wire);io::wire_policy(held_policy,io::narrow_query_limits());
  fixture.domain.reset();q::verify(alias,alias_tree,q::data{1});q::retire(alias);IO369(fixture.roles.empty());
}
void malformed_query(const char* directory){
  char good[1024]{},bad[1024]{};io::path(good,directory,"query.local");io::path(bad,directory,"bad-query.local");io::bytes file;file.read(good);const auto wire=io::inspect(file);IO369(wire.query[1]&&wire.query[10]&&wire.query[11]&&!wire.query[12]&&!wire.query[35]);
  struct mutation {unsigned field;uint64_t value;const char* label;};
  const mutation cases[]{
    {0,2,"query-format"},{1,2,"bound-flag"},{2,0,"zero-work-policy"},{3,0,"zero-class-policy"},{4,0,"zero-tile-policy"},{5,0,"zero-source-policy"},{6,0,"zero-option-policy"},{7,0,"zero-derivation-policy"},
    {10,0,"zero-attempts"},{11,wire.query[10]+1,"finished-sum"},{12,wire.query[10]+1,"failure-sum"},{13,wire.query[11]+1,"adoption-count"},
    {14,0,"aggregate-work"},{15,wire.query[10]+1,"last-ordinal"},{16,0,"input-revision"},{17,0,"result-revision"},{18,wire.epoch[30]+1,"last-loci"},
    {19,q::none,"work-overflow"},{20,0,"after-work"},{21,0,"last-work"},{22,wire.query[24]+1,"before-objective"},{23,wire.query[22]+1,"before-UA"},
    {24,wire.query[24]+1,"current-objective"},{25,wire.query[24]+1,"after-UA"},{26,0,"candidate-UA-versus-TOTAL"},{27,wire.query[26]+1,"candidate-UA"},
    {29,q::none,"outcome-enum"},{30,q::none,"stop-enum"},{31,0,"success-unverified"},{32,2,"rank-flag"},{33,2,"complete-flag"},{34,2,"optimal-flag"},{35,2,"adopted-flag"},{36,2,"cancelled-flag"}
  };
  IO369(wire.query[27]>0); // makes the candidate-TOTAL mutation invalid by UA.
  for(const auto& value:cases){fprintf(stderr,"App369 semantic mutation=%s field=%u\n",value.label,value.field);io::mutate_query(good,bad,value.field,value.value);rs_local_domain_persistence_metrics observed{};(void)io::failed_restore(bad,0,io::persistence(),f::fault::none,true,&observed);IO369(observed.work);++semantic_refusals;}
  // Historical rank is opaque. Its full u64 range is accepted while fresh
  // restore scoring/binding supplies current authority independently.
  io::mutate_query(good,bad,28,q::none);q::memory_roles roles{};io::transient temporary{};rs_local_domain owner{};uint64_t extra{};(void)io::restore(owner,roles,temporary,bad,extra);io::verify(owner,1);IO369(io::summary(owner).last.rank==q::none);const auto historical_attempts=io::summary(owner).attempts;(void)io::query(owner,io::query_limits(0,0),1);IO369(io::summary(owner).attempts==historical_attempts+1);owner.reset();IO369(roles.empty());++fresh_checks;
  // Every unbound cell must be zero except query-format1. This framing-valid
  // alternative explicitly refuses pretending that bound history is empty.
  io::mutate_query(good,bad,1,0);(void)io::failed_restore(bad,0,io::persistence(),f::fault::none,true);++semantic_refusals;
  f::patch_byte(good,bad,0);(void)io::failed_restore(bad);++transport_refusals;
  f::truncate(good,bad,file.size-1);(void)io::failed_restore(bad);++transport_refusals;
  f::trailing(good,bad);(void)io::failed_restore(bad);++transport_refusals;
  // A short per-call P cap retains only its actual prefix. The same caller
  // carries both failed attempts before the successful exact-file retry.
  auto short_call=io::persistence();short_call.work.max_work=24;const auto first=io::failed_restore(good,0,short_call);const auto second=io::failed_restore(good,first,short_call);IO369(first&&second>first&&second-first<=24);
  uint64_t carried=second;const auto loaded=io::restore(owner,roles,temporary,good,carried);IO369(carried==io::plus(second,loaded.work));const auto m=q::inspect(owner);IO369(m.allowances.work_spent==wire.head[10]&&m.allowances.persistence_spent==io::plus(wire.head[12],carried));owner.reset();IO369(roles.empty());++fresh_checks;
  (void)io::failed_restore(good,0,io::persistence(),f::fault::read_close_error);
}
void saved_minima(const char* directory){
  char archive[1024]{},roundtrip[1024]{};io::path(archive,directory,"query.local");io::path(roundtrip,directory,"query-minima.local");io::bytes original;original.read(archive);const auto saved=io::inspect(original);
  q::memory_roles roles{};io::transient temporary{};rs_local_domain owner{};uint64_t extra{};auto larger=io::persistence();larger.work.max_work*=2;larger.max_bytes*=2;larger.max_record_bytes*=2;
  auto output=roles.output();++output.max_nodes;++output.max_edges;++output.max_record_bytes;
  (void)io::restore(owner,roles,temporary,archive,extra,larger,f::fault::none,&output);io::wire_summary(saved,io::summary(owner));
  (void)io::save(owner,roles,temporary,roundtrip,larger);io::bytes actual;actual.read(roundtrip);const auto retained=io::inspect(actual);
  for(unsigned n:{13u,28u,29u,30u,45u,46u})IO369(saved.head[n]==retained.head[n]);
  for(unsigned n=14;n<22;++n)IO369(saved.head[n]==retained.head[n]);for(unsigned n=22;n<27;++n)IO369(retained.head[n]<=saved.head[n]);io::query_equal(saved.query,retained.query);
  owner.reset();IO369(roles.empty());auto refused_output=roles.output();refused_output.max_nodes=1;(void)io::failed_restore(archive,0,io::persistence(),f::fault::none,false,nullptr,&refused_output,errc::resource_limit);++fresh_checks;
}
void consume(const char* directory,uint64_t extra,bool fail){
  char archive[1024]{},values[1024]{},query[1024]{};io::path(archive,directory,"query.local");io::path(values,directory,"query.values");io::path(query,directory,"query.cells");
  if(fail){auto limits=io::persistence();limits.work.max_work=24;const auto after=io::failed_restore(archive,extra,limits);IO369(after>extra);printf("{\"status\":\"PASS\",\"extra_P\":%llu,\"active_mappings\":0}\n",(unsigned long long)after);return;}
  const auto expected=f::load_values(values);uint64_t cells[37]{};io::load_query_cells(query,cells);q::memory_roles roles{};io::transient temporary{};rs_local_domain owner{};
  const auto loaded=io::restore(owner,roles,temporary,archive,extra);io::same_durable(expected,owner,extra);io::verify(owner,1);uint64_t summary[27]{};io::summary_cells(io::summary(owner),summary);for(unsigned n=0;n<27;++n)IO369(summary[n]==cells[10+n]);
  const auto restored=q::inspect(owner);const auto attempts=io::summary(owner).attempts;const auto continued=io::query(owner,io::query_limits(0,0),1);const auto after=q::inspect(owner);rs_fold alias{};q::native_domain_metrics finished{};error e{};IO369(owner.finish(alias,finished,e));const auto tree=q::old::read_tree(alias);owner.reset();q::verify(alias,tree,q::data{1});q::retire(alias);IO369(roles.empty());
  printf("{\"status\":\"PASS\",\"extra_P\":%llu,\"restore_work\":%llu,\"active_mappings\":0,\"query_attempts\":%llu,\"continued_attempts\":%llu,\"continued_loci\":%llu,\"next_rng\":%llu,\"restored_W\":%llu,\"restored_P\":%llu}\n",(unsigned long long)extra,(unsigned long long)loaded.work,(unsigned long long)attempts,(unsigned long long)continued.summary.attempts,(unsigned long long)after.loci,(unsigned long long)after.next_rng,(unsigned long long)restored.allowances.work_spent,(unsigned long long)restored.allowances.persistence_spent);
}
void consume_v1(const char* directory){
  char archive[1024]{};io::path(archive,directory,"bounded-v1.local");io::bytes file;file.read(archive);const auto wire=f::inspect_archive(file);q::memory_roles roles{};io::transient temporary{};rs_local_domain owner{};uint64_t extra{};
  const auto loaded=io::restore(owner,roles,temporary,archive,extra);io::verify(owner,1);const auto query=io::summary(owner);uint64_t cells[27]{};io::summary_cells(query,cells);for(auto value:cells)IO369(!value);const auto m=q::inspect(owner);IO369(m.allowances.work_spent==wire.header[10]&&m.allowances.persistence_spent==io::plus(wire.header[12],loaded.work));
  char rewritten[1024]{};io::path(rewritten,directory,"imported-v1-saved-v2.local");(void)io::save(owner,roles,temporary,rewritten);io::bytes v2;v2.read(rewritten);const auto imported=io::inspect(v2);IO369(imported.query[0]==1&&!imported.query[1]);for(unsigned n=2;n<37;++n)IO369(!imported.query[n]);
  IO369(imported.head[34]==wire.header[34]);for(unsigned n=0;n<35;++n)if(n!=5)IO369(imported.epoch[n]==wire.epoch[n]);IO369(imported.section[4]-imported.rows==wire.body-wire.rows&&!memcmp(v2.data+imported.rows,file.data+wire.rows,wire.body-wire.rows));
  owner.reset();IO369(roles.empty());printf("{\"status\":\"PASS\",\"query_attempts\":0,\"query_bound\":0,\"W_spent\":%llu,\"saved_W\":%llu,\"P_spent\":%llu,\"saved_P\":%llu,\"restore_work\":%llu}\n",(unsigned long long)m.allowances.work_spent,(unsigned long long)wire.header[10],(unsigned long long)m.allowances.persistence_spent,(unsigned long long)wire.header[12],(unsigned long long)loaded.work);
}
}
int main(int argc,char** argv){
  if(argc==3&&!strcmp(argv[1],"--emit")){io::emit(argv[2]);return 0;}
  if(argc==3&&!strcmp(argv[1],"--produce")){native_archive(argv[2],true);return 0;}
  if(argc==3&&!strcmp(argv[1],"--consume-v1")){consume_v1(argv[2]);return 0;}
  if(argc==4&&(!strcmp(argv[1],"--consume")||!strcmp(argv[1],"--failed-restore"))){consume(argv[2],decimal(argv[3]),!strcmp(argv[1],"--failed-restore"));return 0;}
  IO369(argc==1);char directory[]="/tmp/ogi-app369-archive-XXXXXX";IO369(mkdtemp(directory));native_archive(directory);malformed_query(directory);saved_minima(directory);consume_v1(directory);io::workspace_guards(directory);
  IO369(semantic_refusals>=30&&transport_refusals==3&&fresh_checks>=3);printf("App369 archive PASS semantic_refusals=%llu transport_refusals=%llu fresh_checks=%llu artifacts=%s\n",(unsigned long long)semantic_refusals,(unsigned long long)transport_refusals,(unsigned long long)fresh_checks,directory);
}
