// Independent App368 archive/epoch/workspace original. Authored only from
// baseline public declarations, English contracts and new original fixtures.
// Root alone compiles/runs after the reviewed originals commit.
#include "app368_fixture.hpp"
#include "app368_oracle.hpp"
#include "io_files.hpp"
#include "io_fault.hpp"
#include "io_manifest.hpp"
#include "io_values.hpp"
#include "io_wire.hpp"
#include "io_outside.hpp"
#include <ogi_phylo/larch3_workspace.hpp>
#include <errno.h>
#include <inttypes.h>

namespace q=app368;namespace io=app368_io;namespace l=ogi_phylo::larch3;
using namespace ogi_phylo;
namespace {
uint64_t saves{},restores{},refusals{},wire_refusals{},whole_checks{},workspace_cases{};
const char* mutation_label="none";
struct transient {
  memory_budget writer,reload_graph,reload_fold,io;
  explicit transient(uint64_t cap=64*q::mib):writer{cap},reload_graph{cap},reload_fold{cap},io{cap}{}
  explicit transient(const uint64_t (&caps)[4]):writer{caps[0]},reload_graph{caps[1]},reload_fold{caps[2]},io{caps[3]}{}
  rs_checkpoint_budgets budgets(memory_budget& query){return {&writer,&reload_graph,&reload_fold,&query};}
  void empty()const{IO368(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!io.current());}
};
rs_chart_persistence_limits persistence(){rs_chart_persistence_limits out{};out.work.max_work=q::work;out.max_bytes=32*q::mib;out.max_record_bytes=4*q::mib;return out;}
const rs_fold& carrier(const rs_local_domain& owner){error e{};const auto* view=owner.carrier_view(e);IO368(view);return *view;}
const rs_conditional_chart_builder& language(const rs_local_domain& owner){error e{};const auto* view=owner.language_view(e);IO368(view);return *view;}
q::native_domain_metrics inspect(const rs_local_domain& owner){return q::inspect(owner);}
void live_value(const rs_local_domain& owner,const q::data& input){
  const auto& view=carrier(owner);const auto tree=q::old::read_tree(view);q::verify(view,tree,input);
  const auto metrics=inspect(owner);const auto answer=q::score(tree,input);IO368(metrics.score==answer.total&&metrics.ua==answer.ua);q::check_current_geometry(language(owner),view,metrics.ports);
  q::survivor_plan(q::literal_language(),q::capture(language(owner),metrics.ports));++whole_checks;
}
void positive_advance_diagnostic(rs_local_spr_outcome outcome,const q::native_domain_metrics& metrics,const error& problem){
  fprintf(stderr,"App368 positive advance failure phase=%s outcome=%u stop=%u error=%u offset=%llu message=%s stop_error=%u stop_message=%s loci=%llu starts=%llu W_spent=%llu P_spent=%llu\n",q::phase,unsigned(outcome),unsigned(metrics.stop),unsigned(problem.code),(unsigned long long)problem.offset,problem.message?problem.message:"",unsigned(metrics.stop_error.code),metrics.stop_error.message?metrics.stop_error.message:"",(unsigned long long)metrics.loci,(unsigned long long)metrics.starts,(unsigned long long)metrics.allowances.work_spent,(unsigned long long)metrics.allowances.persistence_spent);
}
rs_local_spr_outcome advance(rs_local_domain& owner,uint64_t count,q::native_domain_metrics& metrics,error& problem,uint64_t expected_loci){
  const auto outcome=owner.advance(count,metrics,problem);if(outcome==rs_local_spr_outcome::unavailable||metrics.loci!=expected_loci)positive_advance_diagnostic(outcome,metrics,problem);return outcome;
}
io::expected_values snapshot(const rs_local_domain& owner){
  io::expected_values out{};const auto m=inspect(owner);out.tree=q::old::read_tree(carrier(owner));out.language=q::capture(language(owner),m.ports);
  const uint64_t summary[]{m.allowances.work_limit,m.allowances.work_spent,m.allowances.persistence_limit,m.allowances.persistence_spent,m.revision,m.loci,m.moves,m.starts,m.adoptions,m.next_rng,m.score,m.ua,m.new_contexts,m.changed_parts,m.outside_projections,m.no_change};
  for(unsigned n=0;n<16;++n)out.summary[n]=summary[n];io::default_items(out.loci,m.loci);error e{};
  for(uint64_t n=0;n<m.loci;++n){rs_local_locus_metrics got{};IO368(owner.inspect_locus(n,got,e));auto& row=out.loci[size_t(n)];
    const uint64_t fields[]{got.initial_rng,got.next_rng,got.moves,got.starts,got.new_contexts,got.changed_parts,got.member_count,got.score,got.ua,uint64_t(got.committed),uint64_t(got.adopted),uint64_t(got.outside_changed),uint64_t(got.no_change)};
    for(unsigned k=0;k<13;++k)row.durable[k]=fields[k];io::default_items(row.members,got.member_count);
    for(uint64_t k=0;k<got.member_count;++k)IO368(owner.inspect_locus_member(n,k,row.members[size_t(k)],e));
    io::default_items(row.changed,got.changed_parts);for(uint64_t p=0;p<got.changed_parts;++p){uint64_t count{};IO368(owner.changed_member_count(n,p,count,e));auto& part=row.changed[size_t(p)];io::default_items(part,count);for(uint64_t k=0;k<count;++k)IO368(owner.inspect_changed_member(n,p,k,part[size_t(k)],e));}
  }
  return out;
}
void same_durable(const io::expected_values& want,const rs_local_domain& owner,bool /*restored*/,uint64_t added_p=0){
  const auto got=snapshot(owner);IO368(q::same_ordered(want.tree,want.tree.root,got.tree,got.tree.root)&&q::same_language(want.language,got.language));
  for(unsigned n=0;n<16;++n)IO368(got.summary[n]==want.summary[n]+(n==3?added_p:0));
  IO368(got.loci.size()==want.loci.size());error e{};
  for(size_t n=0;n<want.loci.size();++n){const auto& a=want.loci[n];const auto& b=got.loci[n];rs_local_locus_metrics m{};IO368(owner.inspect_locus(n,m,e)&&m.member_count==a.members.size()&&m.selection.part_leaves==a.members.size());for(unsigned k=0;k<13;++k){if(!m.detail_available&&(k==7||k==8))continue;IO368(a.durable[k]==b.durable[k]);}IO368(a.members.size()==b.members.size()&&a.changed.size()==b.changed.size());for(size_t k=0;k<a.members.size();++k)IO368(a.members[k]==b.members[k]);for(size_t p=0;p<a.changed.size();++p){IO368(a.changed[p].size()==b.changed[p].size());for(size_t k=0;k<a.changed[p].size();++k)IO368(a.changed[p][k]==b.changed[p][k]);}if(!m.detail_available)IO368(m.starts==a.durable[3]&&m.moves==a.durable[2]);}
}
void outside(const char* path,const rs_local_domain& owner){io::bytes file;file.read(path);const auto layout=io::inspect_archive(file);const auto actual=io::outside_value(file,layout);const auto current=snapshot(owner);const auto expected=io::literal_outside(current.tree,current.language);IO368(q::same_context(actual,expected));}
void same_logical(const io::expected_values& before,const rs_local_domain& owner,uint64_t added_p){same_durable(before,owner,false,added_p);}
q::native_persistence_metrics save(rs_local_domain& owner,q::memory_roles& roles,transient& temporary,const char* path,rs_chart_persistence_limits limits=persistence(),const char* call="ordinary-save"){
  const auto before=snapshot(owner);q::native_domain_metrics prior{};error prior_error{};const bool prior_inspected=owner.inspect(prior,prior_error);error e{};q::native_persistence_metrics out{};
  const bool checkpoint_ok=owner.checkpoint(path,temporary.budgets(roles.scratch),temporary.io,limits,out,e);
  q::native_domain_metrics after{};error inspect_error{};const bool inspected=owner.inspect(after,inspect_error);
  if(!(checkpoint_ok&&out.attempted&&out.completed&&out.published&&!out.restored&&out.temporary_created&&out.temporary_cleaned)){const char* base=strrchr(path,'/');base=base?base+1:path;fprintf(stderr,"App368 save failure call=%s phase=%s path=%s ok=%u error=%u offset=%llu message=%s attempted=%u completed=%u published=%u restored=%u temporary_created=%u temporary_cleaned=%u work=%llu bytes=%llu work_limit=%llu max_bytes=%llu max_record_bytes=%llu W_before=%llu W_after=%llu P_before=%llu P_after=%llu W_limit=%llu P_limit=%llu before_inspected=%u ready_before=%u retained_before=%u after_inspected=%u ready_after=%u retained_after=%u\n",call,q::phase,base,unsigned(checkpoint_ok),unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",unsigned(out.attempted),unsigned(out.completed),unsigned(out.published),unsigned(out.restored),unsigned(out.temporary_created),unsigned(out.temporary_cleaned),(unsigned long long)out.work,(unsigned long long)out.bytes,(unsigned long long)limits.work.max_work,(unsigned long long)limits.max_bytes,(unsigned long long)limits.max_record_bytes,(unsigned long long)before.summary[1],(unsigned long long)after.allowances.work_spent,(unsigned long long)before.summary[3],(unsigned long long)after.allowances.persistence_spent,(unsigned long long)before.summary[0],(unsigned long long)before.summary[2],unsigned(prior_inspected),unsigned(prior.ready),unsigned(prior.retained),unsigned(inspected),unsigned(after.ready),unsigned(after.retained));}
  IO368(checkpoint_ok&&out.attempted&&out.completed&&out.published&&!out.restored&&out.temporary_created&&out.temporary_cleaned);
  IO368(out.work&&out.work<=limits.work.max_work&&out.bytes&&out.carrier.verified&&out.carrier.source_score.completed&&out.carrier.reload_score.completed&&!out.carrier.source_score_reused);
  same_logical(before,owner,out.work);outside(path,owner);temporary.empty();++saves;return out;
}
void failed_save(rs_local_domain& owner,q::memory_roles& roles,transient& temporary,const char* path,rs_chart_persistence_limits limits,io::fault fault=io::fault::none,ogi::stop_source* stop=nullptr){
  const auto before=snapshot(owner);const bool occupied=io::exists(path);io::bytes old;if(occupied)old.read(path);
  error e{};q::native_persistence_metrics out{};io::arm(fault,nullptr,stop);
  const bool ok=owner.checkpoint(path,temporary.budgets(roles.scratch),temporary.io,limits,out,e);const auto seen=io::disarm();
  IO368(!ok&&!out.completed&&!out.published&&out.work<=limits.work.max_work&&e.code!=errc::none&&!seen.active_mappings);
  same_logical(before,owner,out.work);temporary.empty();if(occupied){io::bytes after;after.read(path);IO368(old.size==after.size&&!memcmp(old.data,after.data,old.size));}else IO368(!io::exists(path));
  if(fault==io::fault::write_error)IO368(seen.triggered&&seen.written==17&&seen.interrupts==1);
  if(fault==io::fault::cancel_after_write)IO368(seen.triggered&&out.cancelled);
  if(out.temporary_created)IO368(out.temporary_cleaned);++refusals;
}
q::native_persistence_metrics restore(rs_local_domain& owner,q::memory_roles& roles,transient& temporary,const char* path,uint64_t& extra,rs_chart_persistence_limits limits=persistence(),io::fault fault=io::fault::none,ogi::stop_source* stop=nullptr,const load_options* output_override=nullptr,unsigned raw_mode=0){
  error e{};q::native_persistence_metrics out{};const auto incoming=extra;io::arm(fault,path,stop);
  auto options=roles.output();if(output_override){options=*output_override;options.memory=&roles.primary;}
  const bool ok=owner.restore(path,roles.budgets(),options,temporary.budgets(roles.scratch),temporary.io,limits,extra,out,e);const auto seen=io::disarm();
  IO368(ok&&out.attempted&&out.completed&&out.published&&out.restored&&out.carrier.verified&&out.carrier.reload_score.completed);
  const auto installed=inspect(owner);IO368(installed.ready&&installed.retained);
  IO368(extra==q::add(incoming,out.work)&&seen.maps&&seen.maps==seen.unmaps&&!seen.active_mappings&&seen.closes&&out.work<=limits.work.max_work);outside(path,owner);live_value(owner,q::data{raw_mode});temporary.empty();++restores;return out;
}
void check_saved_roundtrip(const char* path,const io::expected_values& expected,transient& temporary,unsigned raw_mode){
  q::memory_roles roles{};rs_local_domain owner{};uint64_t extra{};
  (void)restore(owner,roles,temporary,path,extra,persistence(),io::fault::none,nullptr,nullptr,raw_mode);
  same_durable(expected,owner,true,extra);owner.reset();IO368(roles.empty());
}
uint64_t failed_restore(const char* path,uint64_t extra,rs_chart_persistence_limits limits=persistence(),io::fault fault=io::fault::none,ogi::stop_source* stop=nullptr,const load_options* output_override=nullptr,const uint64_t* role_caps=nullptr,const uint64_t* transient_caps=nullptr,bool semantic=false,errc expected_error=errc::none){
  uint64_t caps[8]{},transient_limits[4]{};for(unsigned n=0;n<8;++n)caps[n]=role_caps?role_caps[n]:64*q::mib;for(unsigned n=0;n<4;++n)transient_limits[n]=transient_caps?transient_caps[n]:64*q::mib;q::memory_roles roles{caps};transient temporary{transient_limits};rs_local_domain empty{};error e{};q::native_persistence_metrics out{};const auto before=extra;auto options=roles.output();if(output_override){options=*output_override;options.memory=&roles.primary;}
  io::arm(fault,path,stop);const bool ok=empty.restore(path,roles.budgets(),options,temporary.budgets(roles.scratch),temporary.io,limits,extra,out,e);const auto seen=io::disarm();
  const bool debit_fits=out.work<=q::none-before;
  const bool refusal_expected=!ok&&!out.completed&&!out.restored&&!out.published&&e.code!=errc::none&&debit_fits&&extra==before+out.work&&out.work<=limits.work.max_work&&!seen.active_mappings&&seen.maps==seen.unmaps;
  const bool expected_code=expected_error==errc::none||e.code==expected_error;
  const bool semantic_attempt=!semantic||(seen.maps&&out.work&&!out.cancelled&&e.code!=errc::io);
  if(!refusal_expected||!expected_code||!semantic_attempt){const char* base=strrchr(path,'/');base=base?base+1:path;fprintf(stderr,"App368 failed_restore mismatch mutation=%s phase=%s path=%s fault=%u ok=%u error=%u offset=%llu message=%s attempted=%u completed=%u published=%u restored=%u cancelled=%u temporary_created=%u temporary_cleaned=%u before_extra=%llu after_extra=%llu work=%llu limit=%llu maps=%llu unmaps=%llu active=%llu triggered=%u\n",mutation_label,q::phase,base,unsigned(fault),unsigned(ok),unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"",unsigned(out.attempted),unsigned(out.completed),unsigned(out.published),unsigned(out.restored),unsigned(out.cancelled),unsigned(out.temporary_created),unsigned(out.temporary_cleaned),(unsigned long long)before,(unsigned long long)extra,(unsigned long long)out.work,(unsigned long long)limits.work.max_work,(unsigned long long)seen.maps,(unsigned long long)seen.unmaps,(unsigned long long)seen.active_mappings,unsigned(seen.triggered));}
  IO368(!ok&&!out.completed&&!out.restored&&!out.published&&e.code!=errc::none&&extra==q::add(before,out.work)&&out.work<=limits.work.max_work&&!seen.active_mappings&&seen.maps==seen.unmaps);
  if(expected_error!=errc::none)IO368(e.code==expected_error);
  if(semantic)IO368(seen.maps&&out.work&&!out.cancelled&&e.code!=errc::io);
  q::native_domain_metrics missing{};IO368(!empty.inspect(missing,e));temporary.empty();IO368(roles.empty());
  if(fault==io::fault::read_close_error)IO368(seen.triggered&&seen.maps&&seen.closes);
  if(fault==io::fault::cancel_after_map)IO368(seen.triggered&&out.cancelled);++refusals;return extra;
}
void first_failed_policy(const char* directory){
  q::phase="first-admitted-failed-save-policy";q::fixture fixture{};fixture.setup(q::data{1},3,2,1,q::allowances(17,23));fixture.retire_legacy();transient temporary{};char failed[1024]{},later[1024]{};io::path(failed,directory,"first-failed.local");io::path(later,directory,"larger-after-failure.local");
  auto limited=persistence();limited.work.max_work=1;failed_save(fixture.domain,fixture.roles,temporary,failed,limited);
  const auto before=inspect(fixture.domain);failed_save(fixture.domain,fixture.roles,temporary,later,persistence());const auto after=inspect(fixture.domain);
  IO368(after.allowances.persistence_spent-before.allowances.persistence_spent<=1&&!io::exists(later));
}
void native_lifecycle(const char* directory){
  q::phase="archive-live-epoch-and-transport";q::fixture fixture{};fixture.setup(q::data{},3,4,1,q::allowances(17,23));error e{};
  IO368(q::same_language(q::literal_language(),q::capture(language(fixture.domain))));
  q::native_domain_metrics current{};IO368(advance(fixture.domain,1,current,e,1)!=rs_local_spr_outcome::unavailable&&current.loci==1);live_value(fixture.domain,fixture.input);fixture.retire_legacy();
  char saved[1024]{},again[1024]{},bad[1024]{},short_file[1024]{};io::path(saved,directory,"native.local");io::path(again,directory,"native-again.local");io::path(bad,directory,"native-failed.local");io::path(short_file,directory,"native-short.local");transient temporary{};
  io::arm(io::fault::short_writes);q::native_persistence_metrics written{};const auto before=snapshot(fixture.domain);
  IO368(fixture.domain.checkpoint(saved,temporary.budgets(fixture.roles.scratch),temporary.io,persistence(),written,e));const auto seen=io::disarm();
  IO368(written.completed&&written.published&&seen.interrupts==1&&seen.partials&&seen.written>=written.bytes&&!seen.active_mappings);same_logical(before,fixture.domain,written.work);outside(saved,fixture.domain);temporary.empty();++saves;
  const auto expected=snapshot(fixture.domain);failed_save(fixture.domain,fixture.roles,temporary,saved,persistence());
  failed_save(fixture.domain,fixture.roles,temporary,bad,persistence(),io::fault::write_error);
  ogi::stop_source late{};auto cancelled=persistence();cancelled.cancellation=late.get_token();failed_save(fixture.domain,fixture.roles,temporary,bad,cancelled,io::fault::cancel_after_write,&late);
  ogi::stop_source early{};IO368(early.request_stop());cancelled=persistence();cancelled.cancellation=early.get_token();failed_save(fixture.domain,fixture.roles,temporary,bad,cancelled);
  // The same retained policy can recover after a failed IO attempt; neither
  // the failed prefix nor occupied-path work is refunded.
  const auto final_save=save(fixture.domain,fixture.roles,temporary,again);const auto final_expected=snapshot(fixture.domain);
  q::memory_roles roles{};transient reload{};rs_local_domain restored{};uint64_t extra{};const auto loaded=restore(restored,roles,reload,again,extra);
  IO368(extra==loaded.work);same_durable(final_expected,restored,true,extra);live_value(restored,fixture.input);
  rs_fold alias{};q::native_domain_metrics finished{};IO368(restored.finish(alias,finished,e));const auto answer=q::old::read_tree(alias);restored.reset();q::verify(alias,answer,fixture.input);q::retire(alias);IO368(roles.empty());
  // A saved checkpoint contains its successful save's own charge. Reading it
  // after subsequent live failures cannot borrow those later debits.
  q::memory_roles older_roles{};rs_local_domain older{};uint64_t older_extra{};const auto older_load=restore(older,older_roles,reload,saved,older_extra);same_durable(expected,older,true,older_load.work);older.reset();IO368(older_roles.empty());
  io::bytes wire;wire.read(again);for(const auto cut:{uint64_t{0},uint64_t{7},uint64_t{15},wire.size/2,wire.size-1}){io::truncate(again,short_file,cut);(void)failed_restore(short_file,0);++wire_refusals;}io::trailing(again,short_file);(void)failed_restore(short_file,0);++wire_refusals;io::patch_byte(again,short_file,0);(void)failed_restore(short_file,0);++wire_refusals;
  auto limit=persistence();limit.work.max_work=24;const auto prefix=failed_restore(again,0,limit);IO368(prefix>0&&prefix<=24);const auto twice=failed_restore(again,prefix,limit);IO368(twice>prefix&&twice-prefix<=24);
  q::memory_roles retry_roles{};rs_local_domain retry{};uint64_t carried=twice;const auto retried=restore(retry,retry_roles,reload,again,carried);IO368(carried==q::add(twice,retried.work));same_durable(final_expected,retry,true,carried);live_value(retry,fixture.input);retry.reset();IO368(retry_roles.empty());
  (void)failed_restore(again,0,persistence(),io::fault::read_close_error);ogi::stop_source mapped{};auto stopped=persistence();stopped.cancellation=mapped.get_token();(void)failed_restore(again,0,stopped,io::fault::cancel_after_map,&mapped);
  limit=persistence();limit.max_bytes=wire.size-1;(void)failed_restore(again,0,limit);limit=persistence();limit.max_record_bytes=1;(void)failed_restore(again,0,limit);
  for(unsigned kind=0;kind<3;++kind){load_options output{};if(kind==0)output.max_nodes=1;if(kind==1)output.max_edges=1;if(kind==2)output.max_record_bytes=1;(void)failed_restore(again,0,persistence(),io::fault::none,nullptr,&output);}
  IO368(final_save.work&&final_save.bytes==wire.size);
}
// Wire schema and resident workspace cases are below. Their constants come
// only from Root's public format supplement, never selected producer bodies.
void wire_cases(const char* directory){
  q::phase="framing-valid-semantic-cross-bindings";q::fixture fixture{};fixture.setup(q::data{1},3,4,1);error e{};q::native_domain_metrics m{};
  IO368(advance(fixture.domain,2,m,e,2)!=rs_local_spr_outcome::unavailable&&m.loci==2);fixture.retire_legacy();transient temporary{};
  char good[1024]{},bad[1024]{},limited[1024]{},roundtrip[1024]{};io::path(good,directory,"schema.local");io::path(bad,directory,"schema-bad.local");io::path(limited,directory,"small-cumulative.local");io::path(roundtrip,directory,"small-cumulative-again.local");const auto saved=save(fixture.domain,fixture.roles,temporary,good);
  io::bytes original;original.read(good);const auto layout=io::inspect_archive(original);
  IO368(layout.version==2); // Native checkpoints use the completed v2 format.
  const auto original_values=snapshot(fixture.domain);
  IO368(layout.header[4]==32&&layout.header[10]==m.allowances.work_spent&&layout.header[12]==inspect(fixture.domain).allowances.persistence_spent&&layout.header[13]==persistence().work.max_work&&layout.epoch[30]==2&&layout.epoch[34]==7);
  for(unsigned role=0;role<8;++role)IO368(layout.header[14+role]==64*q::mib);
  q::memory_roles measuring_roles{};rs_local_domain measured{};uint64_t no_extra{};transient reload{};const auto acquired=restore(measured,measuring_roles,reload,good,no_extra,persistence(),io::fault::none,nullptr,nullptr,1);measured.reset();IO368(measuring_roles.empty());
  auto reject_semantic=[&](const char* label){const auto* previous=mutation_label;mutation_label=label;(void)failed_restore(bad,0,persistence(),io::fault::none,nullptr,nullptr,nullptr,nullptr,true);mutation_label=previous;++wire_refusals;};
  auto reject_word=[&](uint64_t offset,uint64_t value,errc expected=errc::none){char label[128]{};IO368(snprintf(label,sizeof label,"word-offset-%llu-value-%llu",(unsigned long long)offset,(unsigned long long)value)>0);const auto* previous=mutation_label;mutation_label=label;io::semantic_word(good,bad,offset,value);(void)failed_restore(bad,0,persistence(),io::fault::none,nullptr,nullptr,nullptr,nullptr,true,expected);mutation_label=previous;++wire_refusals;};
  auto head=[&](unsigned index){return uint64_t{8}+uint64_t(index)*8;};
  auto epoch=[&](unsigned index){return layout.section[3]+uint64_t(index)*8;};
  auto values=[&](unsigned index){return layout.section[2]+uint64_t(index)*8;};
  // Valid checksum and honest section sizes reach enum/dimension/accounting
  // and model/epoch cross-binding checks rather than trailer rejection.
  reject_word(head(0),3);reject_word(head(1),2);reject_word(head(2),3);reject_word(head(3),99);
  reject_word(head(10),layout.header[9]+1);reject_word(head(12),layout.header[11]+1);
  // v2 inserts the query-section length at header[35]; later fields shift.
  reject_word(head(36),layout.header[36]+1);reject_word(head(38),layout.header[38]+1);
  reject_word(head(43),99);reject_word(head(44),99);reject_word(values(0),2);reject_word(values(2),33);
  reject_word(values(16+1),~uint64_t{});reject_word(values(16+6),~uint64_t{});
  IO368(layout.bank_count[1]==7&&layout.bank_count[4]);
  reject_word(layout.bank[1]+9*8,2); // invalid current role
  reject_word(layout.bank[1]+9*8,1); // current M changed to O; initial M remains
  reject_word(layout.bank[1]+4*8,0); // current port0 parent self-cycle
  reject_word(layout.bank[4],3);    // invalid annotation kind
  reject_word(epoch(7),layout.epoch[7]^1);reject_word(epoch(6),layout.epoch[6]^1);
  reject_word(epoch(12),99);reject_word(epoch(13),99);reject_word(epoch(25),5);reject_word(epoch(26),2);
  reject_word(epoch(3),layout.epoch[3]+1);reject_word(epoch(5),layout.epoch[5]+1);
  reject_word(layout.roles,1); // original required becomes optional, current M
  reject_word(layout.roles,2); // original role enum
  reject_word(layout.rows+9*8,2);reject_word(layout.rows+10*8,2); // bool enums
  reject_word(layout.rows+4*8,layout.epoch[6]^1); // initial RNG chain
  // Both original keys remain individually valid and retain mandatory roles;
  // swapping their ordinal positions invalidates the ordered survivor law.
  {io::bytes file;file.read(good);uint8_t first[16]{};memcpy(first,file.data+layout.keys,16);memcpy(file.data+layout.keys,file.data+layout.keys+16,16);memcpy(file.data+layout.keys+16,first,16);io::reseal(file);file.write(bad);reject_semantic("initial-key-order-first-two-swapped");}
  // Two in-bounds equal row slices violate exact selected-member exclusion.
  {io::bytes file;file.read(good);memcpy(file.data+layout.rows+11*8,file.data+layout.rows,16);io::reseal(file);file.write(bad);reject_semantic("completed-locus-second-members-repeat-first");}
  constexpr char identity[]="App368/independent-raw12/complete-masks/v1";
  for(unsigned section=0;section<2;++section){io::bytes file;file.read(good);const auto at=io::find_literal(file,layout.section[section],layout.header[31+section],identity);file.data[at]='Z';io::reseal(file);file.write(bad);reject_semantic(section?"original-observation-identity-byte":"embedded-carrier-identity-byte");}
  // All outside kinds and logical ranks stay legal. Swapping two leaves
  // retains complete members but changes fixed ordered outside geometry.
  {io::bytes file;file.read(good);uint64_t leaf[2]{q::none,q::none},reference=q::none;unsigned count{};for(uint64_t n=0;n<layout.bank_count[5];++n){const auto at=layout.bank[5]+n*4*8,kind=io::word(file.data+at);if(kind==0&&count<2)leaf[count++]=at+8;if(kind==2&&reference==q::none)reference=at+8;}IO368(count==2&&reference!=q::none);const auto first=io::word(file.data+leaf[0]);io::put_word(file.data+leaf[0],io::word(file.data+leaf[1]));io::put_word(file.data+leaf[1],first);io::reseal(file);file.write(bad);reject_semantic("outside-same-members-ordered-leaf-swap");reject_word(reference,1);}
  // CURRENT identity0 is distinguished from the later represented choices.
  // Rebuild the complete ordered banks when reversing its child domains;
  // merely swapping context-range pointers would be a structural error.
  {io::bytes file;file.read(good);io::reverse_partition(original,file,layout,io::partition_at(original,layout,0,0));io::reseal(file);file.write(bad);reject_semantic("current-identity0-partition-child-order");}
  {io::bytes file;file.read(good);const auto part=io::partition_at(original,layout,2,0),context=io::context_at(original,layout,part,0,0);IO368(io::range_at(original,layout.bank[3]+context*4*8).count==3);io::swap_context_cherry(file,layout,context);io::reseal(file);file.write(bad);reject_semantic("current-identity0-context0-same-members-leaf-order");}
  // The existing alternate child slice {0,1,4,5} is sorted, unique, proper,
  // in-bounds and entirely inside the primary16, but is not a current clade.
  io::wire_range absent{};for(uint64_t part=0;part<layout.bank_count[2]&&!absent.count;++part)for(unsigned side=0;side<2;++side){const auto candidate=io::range_at(original,layout.bank[2]+part*8*8+side*2*8);if(io::member_mask(original,layout,candidate)==0x33){absent=candidate;break;}}
  IO368(absent.count==4&&io::member_mask(original,layout,absent)==0x33&&q::find(original_values.tree,0x33)<0);
  {io::bytes file;file.read(good);io::put_word(file.data+values(14),absent.first);io::put_word(file.data+values(15),absent.count);io::reseal(file);file.write(bad);reject_semantic("primary-members-0-1-4-5-not-current-clade");}
  {io::bytes file;file.read(good);IO368(layout.bank_count[0]>=2);for(uint64_t p=0;p<layout.bank_count[0];++p)if(p!=1)IO368(io::member_mask(original,layout,io::range_at(original,layout.bank[0]+p*2*8))!=0x33);io::put_word(file.data+layout.bank[0]+1*2*8,absent.first);io::put_word(file.data+layout.bank[0]+1*2*8+8,absent.count);io::reseal(file);file.write(bad);reject_semantic("protected-members-0-1-4-5-not-current-clade");}
  // Reindexing is legal when all child references preserve ordered structure.
  char noncanonical[1024]{},positive_again[1024]{},alternative[1024]{};io::path(noncanonical,directory,"noncanonical-numbering.local");io::path(positive_again,directory,"geometry-positive-again.local");io::path(alternative,directory,"later-alternative.local");
  {io::bytes file;file.read(good);io::reindex_outside_cherry(original,file,layout);IO368(memcmp(file.data+layout.bank[5],original.data+layout.bank[5],layout.bank_count[5]*4*8));IO368(q::same_context(io::outside_value(original,layout),io::outside_value(file,layout)));io::reseal(file);file.write(noncanonical);q::memory_roles roles{};rs_local_domain owner{};uint64_t extra{};(void)restore(owner,roles,reload,noncanonical,extra,persistence(),io::fault::none,nullptr,nullptr,1);same_durable(original_values,owner,true,extra);(void)save(owner,roles,reload,positive_again);const auto saved_expected=snapshot(owner);owner.reset();IO368(roles.empty());check_saved_roundtrip(positive_again,saved_expected,reload,1);io::erase(positive_again);}
  // The same within-context order change remains a legal LATER alternative.
  {io::bytes file;file.read(good);const auto part=io::partition_at(original,layout,2,1),context=io::context_at(original,layout,part,0,0);IO368(io::range_at(original,layout.bank[3]+context*4*8).count==3);io::swap_context_cherry(file,layout,context);io::reseal(file);file.write(alternative);auto expected=original_values;auto& choice=expected.language.ports[2].partitions[1].side[0][0];IO368(choice.nodes.size()==3);const auto root=choice.nodes[2];IO368(root.kind==rs_conditional_annotation_kind::binary&&root.left<2&&root.right<2&&choice.nodes[size_t(root.left)].kind==rs_conditional_annotation_kind::logical_leaf&&choice.nodes[size_t(root.right)].kind==rs_conditional_annotation_kind::logical_leaf);const auto left=choice.nodes[size_t(root.left)].value;choice.nodes[size_t(root.left)].value=choice.nodes[size_t(root.right)].value;choice.nodes[size_t(root.right)].value=left;IO368(!q::same_language(original_values.language,expected.language));q::memory_roles roles{};rs_local_domain owner{};uint64_t extra{};(void)restore(owner,roles,reload,alternative,extra,persistence(),io::fault::none,nullptr,nullptr,1);same_durable(expected,owner,true,extra);(void)save(owner,roles,reload,positive_again);const auto saved_expected=snapshot(owner);owner.reset();IO368(roles.empty());check_saved_roundtrip(positive_again,saved_expected,reload,1);io::erase(positive_again);}
  // Current output geometry, native-record cap and outer wire-record cap are
  // separate fields. Each too-small frozen cap must refuse after resealing.
  for(unsigned field=14;field<=26;++field)reject_word(head(field),1,errc::resource_limit);
  reject_word(head(27),99);reject_word(head(28),1);reject_word(head(29),1);reject_word(head(30),1);reject_word(head(45),original.size-1);reject_word(head(46),1);
  // Policy is a durable per-operation ceiling, not remaining cumulative P.
  const auto reserve=q::add(1024,q::multiply(8,q::add(acquired.work,saved.work)));IO368(reserve<layout.header[13]&&layout.header[12]<=q::none-reserve);
  {io::bytes file;file.read(good);const auto ceiling=layout.header[12]+reserve;io::put_word(file.data+head(11),ceiling);io::put_word(file.data+epoch(4),ceiling);io::reseal(file);file.write(limited);}
  for(unsigned role=0;role<8;++role){uint64_t caps[8]{};for(auto& cap:caps)cap=64*q::mib;caps[role]=128*q::mib;(void)failed_restore(good,0,persistence(),io::fault::none,nullptr,nullptr,caps,nullptr,false,errc::resource_limit);}
  for(unsigned role=0;role<4;++role){uint64_t caps[4]{};for(auto& cap:caps)cap=64*q::mib;caps[role]=128*q::mib;(void)failed_restore(good,0,persistence(),io::fault::none,nullptr,nullptr,nullptr,caps,false,errc::resource_limit);}
  {q::memory_roles same_roles{};rs_local_domain clamped{};uint64_t debit{};auto excess=persistence();excess.work.max_work*=2;excess.max_bytes*=2;excess.max_record_bytes*=2;auto output=same_roles.output();++output.max_nodes;++output.max_edges;++output.max_record_bytes;(void)restore(clamped,same_roles,reload,good,debit,excess,io::fault::none,nullptr,&output,1);(void)save(clamped,same_roles,reload,roundtrip,excess,"retained-output-and-archive-clamp");io::bytes file;file.read(roundtrip);const auto caps=io::inspect_archive(file);for(const unsigned field:{13u,28u,29u,30u,45u,46u})IO368(caps.header[field]==layout.header[field]);clamped.reset();IO368(same_roles.empty());io::erase(roundtrip);}
  // Current geometry can be honestly smaller than the saved ceiling while
  // still admitting all actual native records. Native record and wire record
  // limits remain distinct through another complete save.
  {q::memory_roles exact_roles{};rs_local_domain exact{};uint64_t debit{};auto output=exact_roles.output();output.max_nodes=64;output.max_edges=63;output.max_record_bytes=8*q::mib;auto exact_bytes=persistence();exact_bytes.max_bytes=original.size;(void)restore(exact,exact_roles,reload,good,debit,exact_bytes,io::fault::none,nullptr,&output,1);(void)save(exact,exact_roles,reload,roundtrip,exact_bytes,"exact-native-geometry-and-wire-bytes");io::bytes file;file.read(roundtrip);const auto geometry=io::inspect_archive(file);IO368(geometry.header[28]==64&&geometry.header[29]==63&&geometry.header[30]==8*q::mib&&geometry.header[45]==original.size&&geometry.header[46]==4*q::mib);exact.reset();IO368(exact_roles.empty());io::erase(roundtrip);}
  q::memory_roles held{};rs_local_domain bounded{};uint64_t extra{};auto generous=persistence();generous.work.max_work=2*q::work;const auto resumed=restore(bounded,held,reload,limited,extra,generous,io::fault::none,nullptr,nullptr,1);IO368(extra==resumed.work&&resumed.work<=layout.header[13]);
  const auto checked=inspect(bounded);IO368(checked.allowances.persistence_limit-checked.allowances.persistence_spent<layout.header[13]);(void)save(bounded,held,reload,roundtrip,generous,"cumulative-P-remaining-distinct-from-policy");
  io::bytes rewritten;rewritten.read(roundtrip);const auto retained=io::inspect_archive(rewritten);IO368(retained.header[13]==layout.header[13]&&retained.header[11]==layout.header[12]+reserve&&retained.header[12]==inspect(bounded).allowances.persistence_spent);
  for(unsigned role=0;role<8;++role)IO368(retained.header[14+role]==layout.header[14+role]);for(unsigned role=0;role<5;++role)IO368(retained.header[22+role]<=layout.header[22+role]);
  IO368(retained.header[28]==layout.header[28]&&retained.header[29]==layout.header[29]&&retained.header[30]==layout.header[30]&&retained.header[45]==layout.header[45]&&retained.header[46]==layout.header[46]);bounded.reset();IO368(held.empty());
  const auto exhausted=layout.header[11]-layout.header[12];(void)failed_restore(good,exhausted);(void)failed_restore(good,q::none);
}
l::workspace_options workspace_options(){l::workspace_options out{};out.aggregate_bytes=2*q::mib*1024;out.controller_bytes=out.working_bytes=out.score_bytes=out.output_bytes=out.seed_bytes=out.merge_bytes=64*q::mib;out.max_node_site_work=q::work;out.tile_sites=4;return out;}
l::rs_fold_handle load(l::workspace& workspace,const char* name,const char* file){error e{};l::object_handle raw{};l::rs_fold_handle out{};l::resident_rs_fold_report report{};IO368(workspace.load("raw",file,raw,e)&&workspace.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{q::work},out,report,e)&&report.published&&workspace.drop_graph(raw,e));return out;}
uint64_t workspace_source_serial{};
struct workspace_fixture {
  l::rs_fold_handle source{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};
  char source_path[1024]{};
  void setup(l::workspace& w,const char* directory,const q::data& input=q::data{}){
    IO368(workspace_source_serial<q::none);char owned_name[80]{};const auto length=snprintf(owned_name,sizeof owned_name,"workspace-source-%llu.pb",(unsigned long long)++workspace_source_serial);IO368(length>0&&size_t(length)<sizeof owned_name);io::path(source_path,directory,owned_name);
    const bool occupied=io::exists(source_path);if(occupied)fprintf(stderr,"App368 fixture source write collision phase=%s path=%s fixture=%llu\n",q::phase,source_path,(unsigned long long)workspace_source_serial);IO368(!occupied);
    char file[1024]{};q::write(source_path,q::make_tree(),input);source=load(w,"carrier",source_path);error e{};const auto* fold=w.rs_fold_view(source,e);IO368(fold);char leaf[40]{};q::name(0,leaf);l::resident_rs_part_bank_report begun{};const byte_view text{reinterpret_cast<const uint8_t*>(leaf),strlen(leaf)};
    IO368(w.begin_rs_part_bank("bank",source,{text,16},q::family(),l::rs_part_bank_mode::partitioned,bank,begun,e));
    for(unsigned n=1;n<=3;++n){char name[32]{};IO368(snprintf(name,sizeof name,"workspace-donor-%u.pb",n)>0);io::path(file,directory,name);q::write(file,q::make_tree(n),input);const auto donor=load(w,"donor",file);l::resident_rs_part_bank_chart_add_report added{};IO368(w.add_rs_part_bank_chart(bank,donor,16,16,q::calls(),added,e)&&w.drop_rs_fold(donor,e));io::erase(file);}
    fold=w.rs_fold_view(source,e);IO368(fold);rs_conditional_port_spec plan[7]{};q::plan(*fold,plan);l::resident_rs_conditional_builder_report report{};
    IO368(w.begin_rs_conditional_chart_builder("builder",bank,plan,7,{4,16},q::family(),builder,report,e));
  }
  void retire(l::workspace& w){error e{};IO368(w.drop_rs_conditional_chart_builder(builder,e)&&w.retire_rs_part_bank(bank,e)&&w.drop_rs_fold(source,e));builder={};bank={};source={};}
};
l::resident_rs_local_domain_report workspace_inspect(l::workspace& w,l::rs_local_domain_handle handle){error e{};l::resident_rs_local_domain_report report{};IO368(w.inspect_rs_local_domain(handle,report,e));return report;}
void same_frontier(const l::resident_rs_local_domain_report& before,const l::resident_rs_local_domain_report& after){const auto& a=before.domain;const auto& b=after.domain;IO368(a.revision==b.revision&&a.loci==b.loci&&a.moves==b.moves&&a.starts==b.starts&&a.adoptions==b.adoptions&&a.next_rng==b.next_rng&&a.score==b.score&&a.ua==b.ua&&a.new_contexts==b.new_contexts&&a.changed_parts==b.changed_parts&&a.allowances.work_spent==b.allowances.work_spent&&a.allowances.persistence_spent==b.allowances.persistence_spent);}
void observed_budgets(const l::resident_rs_local_domain_report& report){uint64_t total{};for(const auto& budget:report.budgets){IO368(budget.limit_bytes&&budget.current_bytes<=budget.peak_bytes&&budget.peak_bytes<=budget.limit_bytes);total=q::add(total,budget.limit_bytes);}IO368(report.reserved_bytes>=total&&report.reserved_bytes<=workspace_options().aggregate_bytes);}
l::resident_rs_local_retirement_report inventory(l::workspace& w,l::rs_local_domain_handle handle){const auto before=workspace_inspect(w,handle);error e{};l::resident_rs_local_retirement_report report{};IO368(w.inspect_rs_local_domain_retirement(handle,q::calls(),report,e)&&report.completed&&!report.cancelled&&report.current_root_topologies&&report.all_root_topologies>=report.current_root_topologies&&report.extra_topologies==report.all_root_topologies-report.current_root_topologies&&report.backing_records>=report.all_root_topologies&&report.topology_record_capacity_bytes&&report.provider_current_bytes);
  const auto after=workspace_inspect(w,handle);IO368(after.domain.allowances.work_spent==before.domain.allowances.work_spent&&after.domain.allowances.persistence_spent==q::add(before.domain.allowances.persistence_spent,report.work));return report;}
void workspace_empty(l::workspace& w){error e{};l::workspace_snapshot report{};IO368(w.list_objects(report,e)&&!w.object_count()&&!report.graph_count&&!report.fold_count&&!report.has_part_bank&&!report.has_run&&!report.has_merger&&!report.private_owned_bytes&&!report.private_reserved_bytes);}
struct runtime_clade_geometry {uint64_t nodes{},leaves{},members{};};
runtime_clade_geometry current_runtime_clade(const graph& source,uint64_t root,unsigned depth=0){
  IO368(source.plan.nodes<=64&&root<source.plan.nodes&&root!=source.root&&depth<64);const auto& node=source.nodes[root];
  if(node.kind==node_kind::leaf){IO368(!node.outgoing_count);return {1,1,uint64_t{1}<<root};}
  IO368(node.kind==node_kind::inner&&node.outgoing_count==2&&node.outgoing_begin<=source.plan.edges&&node.outgoing_count<=source.plan.edges-node.outgoing_begin);runtime_clade_geometry children[2]{};
  for(unsigned side=0;side<2;++side){const auto edge_id=source.outgoing[node.outgoing_begin+side];IO368(edge_id<source.plan.edges&&source.edges[edge_id].parent==root);children[side]=current_runtime_clade(source,source.edges[edge_id].child,depth+1);}
  IO368(!(children[0].members&children[1].members));return {1+children[0].nodes+children[1].nodes,children[0].leaves+children[1].leaves,children[0].members|children[1].members};
}
void workspace_names(const char* directory){
  q::phase="workspace-handles-and-reciprocal-run-merger-names";memory_budget memory{256*q::mib},foreign_memory{256*q::mib};{
    l::workspace w{memory,workspace_options()},foreign{foreign_memory,workspace_options()};workspace_fixture fixture{};fixture.setup(w,directory);error e{};const char* source=fixture.source_path;char archive[1024]{};io::path(archive,directory,"workspace.local");
    {const auto equal_values=load(w,"same_values",source);l::rs_local_domain_handle output{991,nullptr};l::resident_rs_local_domain_report rejected{};IO368(!w.begin_rs_local_domain("bad_source",fixture.builder,equal_values,19,q::policy(),q::allowances(),output,rejected,e)&&output.generation==991&&!output.owner&&w.drop_rs_fold(equal_values,e));}
    l::object_handle raw{},tree{};IO368(w.load("science_raw",source,raw,e)&&w.sample("science_tree",raw,19,4,tree,e)&&w.drop_graph(raw,e));const auto* graph=w.graph_view(tree,e);IO368(graph&&graph->root<graph->plan.nodes);const auto& ua=graph->nodes[graph->root];IO368(ua.kind==node_kind::ua&&ua.outgoing_count==1);
    l::clade_query query{};query.min_leaves=query.max_leaves=4;query.scan_nodes=4096;query.limit=16;l::clade_row rows[16]{};l::clade_page page{};
    IO368(w.inventory(tree,query,rows,16,page,e)&&page.row_count>=4&&page.row_count<=16&&page.source.owner==tree.owner&&page.source.slot==tree.slot&&page.source.generation==tree.generation);
    uint64_t roots[4]{},root_members[4]{};for(unsigned n=0;n<4;++n){roots[n]=rows[n].node;IO368(roots[n]<graph->plan.nodes&&graph->nodes[roots[n]].kind==node_kind::inner);const auto actual=current_runtime_clade(*graph,roots[n]);IO368(actual.leaves==4&&actual.nodes==7&&rows[n].subtree_leaves==actual.leaves&&rows[n].subtree_nodes==actual.nodes&&q::population(actual.members)==4);root_members[n]=actual.members;for(unsigned prior=0;prior<n;++prior)IO368(!(root_members[prior]&root_members[n]));}
    uint64_t previous{};
    for(unsigned kind=0;kind<2;++kind){l::rs_local_domain_handle local{};l::resident_rs_local_domain_report report{};IO368(w.begin_rs_local_domain("shared",fixture.builder,fixture.source,19,q::policy(2,1),q::allowances(),local,report,e)&&local.generation!=previous);previous=local.generation;observed_budgets(report);const auto before=workspace_inspect(w,local);l::rs_local_domain_handle looked_up{};IO368(w.lookup_rs_local_domain("shared",looked_up,e)&&looked_up.generation==local.generation&&looked_up.owner==local.owner);
      l::run_handle run{};l::merger_handle merger{};l::resident_merger_begin_report merger_report{};
      if(kind==0)IO368(!w.begin_run("shared",tree,roots,4,1,1,19,run,e));else IO368(!w.begin_merger("shared",tree,merger,merger_report,e));same_frontier(before,workspace_inspect(w,local));
      l::rs_local_domain_handle untouched{991,nullptr};l::resident_rs_local_domain_report denied{};IO368(!foreign.begin_rs_local_domain("foreign",fixture.builder,fixture.source,19,q::policy(),q::allowances(),untouched,denied,e)&&untouched.generation==991&&!untouched.owner);
      l::resident_rs_local_persistence_report wrong{};l::rs_fold_handle sentinel{881,771,nullptr};IO368(!foreign.inspect_rs_local_domain(local,denied,e)&&foreign.advance_rs_local_domain(local,1,denied,e)==rs_local_spr_outcome::unavailable&&!foreign.checkpoint_rs_local_domain(local,"/unreachable/foreign",persistence(),wrong,e)&&!foreign.finish_rs_local_domain("foreign",local,sentinel,denied,e)&&sentinel.slot==881&&sentinel.generation==771&&!sentinel.owner&&!foreign.drop_rs_local_domain(local,e));same_frontier(before,workspace_inspect(w,local));workspace_empty(foreign);
      IO368(w.drop_rs_local_domain(local,e)&&!w.inspect_rs_local_domain(local,denied,e)&&w.advance_rs_local_domain(local,1,denied,e)==rs_local_spr_outcome::unavailable&&!w.drop_rs_local_domain(local,e));
      const bool admitted=kind==0?w.begin_run("shared",tree,roots,4,1,1,19,run,e):w.begin_merger("shared",tree,merger,merger_report,e);
      if(!admitted)fprintf(stderr,"App368 valid namespace admission failed kind=%s phase=%s name=shared tree_slot=%u tree_generation=%llu error=%u offset=%llu message=%s\n",kind==0?"run":"merger",q::phase,unsigned(tree.slot),(unsigned long long)tree.generation,unsigned(e.code),(unsigned long long)e.offset,e.message?e.message:"");
      IO368(admitted);
      IO368(!w.begin_rs_local_domain("shared",fixture.builder,fixture.source,19,q::policy(),q::allowances(),untouched,denied,e)&&untouched.generation==991&&!untouched.owner);
      if(kind==0)IO368(w.retire_run(run,e));else{l::resident_merger_retire_report retired{};IO368(w.retire_merger(merger,retired,e));}
      IO368(w.begin_rs_local_domain("shared",fixture.builder,fixture.source,19,q::policy(2,1),q::allowances(),local,report,e)&&local.generation!=previous);previous=local.generation;
      IO368(w.checkpoint_rs_local_domain(local,archive,persistence(),wrong,e)&&wrong.persistence.completed&&wrong.persistence.published);io::erase(archive);IO368(w.drop_rs_local_domain(local,e));++workspace_cases;
    }
    l::rs_local_domain_handle local{};l::resident_rs_local_domain_report report{};IO368(w.begin_rs_local_domain("local",fixture.builder,{},19,q::policy(2,1),q::allowances(),local,report,e));
    for(const char* occupied:{"carrier","builder","bank","science_tree"}){l::rs_local_domain_handle untouched{991,nullptr};l::resident_rs_local_domain_report denied{};IO368(!w.begin_rs_local_domain(occupied,fixture.builder,{},19,q::policy(),q::allowances(),untouched,denied,e)&&untouched.generation==991&&!untouched.owner);}
    const auto before=workspace_inspect(w,local);l::rs_fold_handle untouched{881,771,nullptr};IO368(!w.finish_rs_local_domain("carrier",local,untouched,report,e)&&untouched.slot==881&&untouched.generation==771&&!untouched.owner);same_frontier(before,workspace_inspect(w,local));
    const auto advanced=w.advance_rs_local_domain(local,1,report,e);if(advanced==rs_local_spr_outcome::unavailable)positive_advance_diagnostic(advanced,report.domain,e);IO368(advanced!=rs_local_spr_outcome::unavailable);l::resident_rs_local_persistence_report saved{};IO368(w.checkpoint_rs_local_domain(local,archive,persistence(),saved,e)&&saved.persistence.completed&&saved.persistence.published);observed_budgets(saved.common);
    for(const auto& budget:saved.temporary)IO368(budget.current_bytes<=budget.peak_bytes&&budget.peak_bytes<=budget.limit_bytes);for(unsigned n:{0u,1u,2u,4u})IO368(!saved.temporary[n].current_bytes);IO368(saved.temporary[3].limit_bytes==saved.common.budgets[5].limit_bytes);
    auto byte_cap=persistence();byte_cap.max_bytes=1;l::resident_rs_local_persistence_report rejected{};const auto frontier=workspace_inspect(w,local);IO368(!w.checkpoint_rs_local_domain(local,"/unreachable/byte-cap",byte_cap,rejected,e));const auto changed=workspace_inspect(w,local);IO368(changed.domain.allowances.persistence_spent==q::add(frontier.domain.allowances.persistence_spent,rejected.persistence.work)&&changed.domain.revision==frontier.domain.revision);
    l::rs_fold_handle finished{};IO368(w.finish_rs_local_domain("finished",local,finished,report,e)&&w.drop_rs_local_domain(local,e));fixture.retire(w);const auto* view=w.rs_fold_view(finished,e);IO368(view);q::verify(*view,q::old::read_tree(*view),q::data{});IO368(w.drop_rs_fold(finished,e)&&w.drop_graph(tree,e));workspace_empty(w);
    uint64_t extra{};l::rs_local_domain_handle restored{};IO368(w.restore_rs_local_domain("restored",archive,persistence(),extra,restored,saved,e)&&saved.persistence.completed&&saved.persistence.published&&saved.persistence.restored&&extra==saved.persistence.work&&saved.extra_persistence_work==extra);const auto retained=workspace_inspect(w,restored);IO368(retained.domain.ready&&retained.domain.retained);uint64_t ignored{};l::rs_local_domain_handle output{991,nullptr};IO368(!w.restore_rs_local_domain("restored",archive,persistence(),ignored,output,rejected,e)&&output.generation==991&&!output.owner);same_frontier(retained,workspace_inspect(w,restored));IO368(w.drop_rs_local_domain(restored,e));workspace_empty(w);++workspace_cases;
  }IO368(!memory.current()&&!foreign_memory.current());
}
void workspace_inventory(const char* directory){
  q::phase="actual-root-inventory-conditional-emitted-witness";memory_budget memory{256*q::mib};{
    l::workspace w{memory,workspace_options()};workspace_fixture fixture{};fixture.setup(w,directory);error e{};l::rs_local_domain_handle local{};l::resident_rs_local_domain_report begun{};IO368(w.begin_rs_local_domain("local",fixture.builder,{},19,q::policy(2,1),q::allowances(),local,begun,e));const auto legacy=inventory(w,local);IO368(legacy.extra_topologies>0);
    rs_chart_session_limits search{};search.family=q::family();l::rs_conditional_chart_session_handle paused{};l::resident_rs_conditional_session_report status{};IO368(w.begin_rs_conditional_chart_search("paused",fixture.builder,search,paused,status,e)&&status.progress.search.witness_verified&&status.primary.current_bytes&&status.domain.current_bytes&&status.query.current_bytes<=status.query.peak_bytes&&status.query.peak_bytes<=status.query.limit_bytes);
    const auto with_witness=inventory(w,local);IO368(with_witness.all_root_topologies>legacy.all_root_topologies&&with_witness.root_handles>legacy.root_handles);
    fixture.retire(w);IO368(w.inspect_rs_conditional_chart_session(paused,status,e)&&status.primary.current_bytes&&status.domain.current_bytes&&status.query.current_bytes<=status.query.peak_bytes&&status.query.peak_bytes<=status.query.limit_bytes);const auto held=inventory(w,local);IO368(held.extra_topologies>0);
    IO368(w.drop_rs_conditional_chart_session(paused,e));const auto clean=inventory(w,local);IO368(clean.all_root_topologies==clean.current_root_topologies&&!clean.extra_topologies&&clean.all_root_topologies<held.all_root_topologies);
    l::rs_fold_handle alias{};l::resident_rs_local_domain_report finished{};IO368(w.finish_rs_local_domain("alias",local,alias,finished,e));const auto aliased=inventory(w,local);IO368(aliased.root_handles>clean.root_handles&&aliased.all_root_topologies==clean.all_root_topologies&&aliased.backing_records==clean.backing_records&&aliased.topology_record_capacity_bytes==clean.topology_record_capacity_bytes);
    IO368(w.drop_rs_fold(alias,e)&&w.drop_rs_local_domain(local,e));workspace_empty(w);++workspace_cases;
  }IO368(!memory.current());
  // Public counters establish a partial emission attempt, but cannot establish
  // whether its private witness owns storage or is usable. Observe inventory
  // completion/refusal honestly; that precise private branch remains unproven.
  q::phase="strict-open-partial-emission-allocation-faults";
  memory_budget fault_memory{256*q::mib};bool partial_emission{};uint64_t scope_completed{},scope_refused{};{
    const q::data strict{2};const auto seed_tree=q::make_tree(0),known_better=q::make_tree(1);const auto represented=q::literal_language(3);const auto finite_words=q::words(represented);const auto seed=q::score(seed_tree,strict),known=q::score(known_better,strict);auto best=seed;uint64_t improving_words{};bool known_represented{};
    for(const auto& word:finite_words){const auto tree=q::emit(represented,seed_tree,word);const auto answer=q::score(tree,strict);if(answer.total<seed.total)++improving_words;if(answer.total<best.total)best=answer;known_represented=known_represented||q::same_ordered(tree,tree.root,known_better,known_better.root);}
    IO368(strict.sites()==197&&finite_words.size()==25&&seed.total==788&&!seed.ua&&known.total==591&&!known.ua&&known_represented&&improving_words&&best.total==known.total&&!best.ua);
    l::workspace w{fault_memory,workspace_options()};workspace_fixture fixture{};fixture.setup(w,directory,strict);error e{};const auto* source=w.rs_fold_view(fixture.source,e);IO368(source);q::verify(*source,seed_tree,strict);l::rs_local_domain_handle local{};l::resident_rs_local_domain_report begun{};IO368(w.begin_rs_local_domain("local",fixture.builder,{},19,q::policy(2,1),q::allowances(),local,begun,e)&&begun.domain.score==seed.total&&begun.domain.ua==seed.ua&&!begun.domain.loci&&begun.domain.next_rng==19);rs_chart_session_limits search{};search.family=q::family();
    l::rs_fold_handle prior_alias{};uint64_t loop_cases{},rejected_cases{},valid_result_cases{},maximum_emissions{},maximum_completed{},maximum_allocations{},no_hit_at{};unsigned last_phase{},last_stop{},last_error{};
    for(uint64_t allocation=1;allocation<=256&&!partial_emission;++allocation){l::rs_conditional_chart_session_handle session{};l::resident_rs_conditional_session_report status{};e={};const bool started=w.begin_rs_conditional_chart_search("partial",fixture.builder,search,session,status,e);const auto initial=status.progress.search;const auto initial_work=status.progress.work;
      const bool open=started&&status.progress.phase==rs_chart_session_phase::paused&&!initial.completed&&initial.witness_verified&&initial.verification.completed&&initial.verification.score==seed.total&&initial.verification.ua_score==seed.ua&&initial.upper_bound==seed.total;
      if(allocation==1||!open)fprintf(stderr,"App368 partial baseline allocation=%llu mode=2 words=%llu improving_words=%llu seed=%llu seed_ua=%llu optimum=%llu gap=%llu admitted=%u phase=%u open=%u completed=%u lower_available=%u lower=%llu upper=%llu error=%u message=%s\n",(unsigned long long)allocation,(unsigned long long)finite_words.size(),(unsigned long long)improving_words,(unsigned long long)seed.total,(unsigned long long)seed.ua,(unsigned long long)best.total,(unsigned long long)(seed.total-best.total),unsigned(started),unsigned(status.progress.phase),unsigned(open),unsigned(initial.completed),unsigned(initial.lower_bound_available),(unsigned long long)initial.lower_bound,(unsigned long long)initial.upper_bound,unsigned(e.code),e.message?e.message:"");
      IO368(open);if(initial.lower_bound_available)IO368(initial.lower_bound<=best.total&&initial.lower_bound<initial.upper_bound);
      e={};io::reject_allocation(allocation);const bool advance_ok=w.advance_rs_conditional_chart_session(session,4096,status,e);const auto advance_error=e;const auto observed=io::finish_allocation();
      error inspection_error{};const bool inspected=w.inspect_rs_conditional_chart_session(session,status,inspection_error);const auto& progress=status.progress.search;
      const bool emission_gap=observed.rejected&&progress.emission_attempts>progress.emissions_completed;
      const bool retained_resource=advance_ok&&advance_error.code==errc::none&&status.progress.phase==rs_chart_session_phase::stopped&&progress.status==rs_status::incomplete&&progress.outcome==rs_scaffold_outcome::retained_incomplete&&progress.stop==rs_chart_optimize_stop::resource_limit&&progress.stop_error.code==errc::resource_limit&&progress.stop_error.message&&*progress.stop_error.message&&progress.witness_verified&&!progress.completed&&!progress.optimal;
      const bool partial=emission_gap&&retained_resource;
      ++loop_cases;rejected_cases+=observed.rejected!=0;valid_result_cases+=advance_ok;if(progress.emission_attempts>maximum_emissions)maximum_emissions=progress.emission_attempts;if(progress.emissions_completed>maximum_completed)maximum_completed=progress.emissions_completed;if(observed.attempts>maximum_allocations)maximum_allocations=observed.attempts;last_phase=unsigned(status.progress.phase);last_stop=unsigned(progress.stop);last_error=unsigned(advance_error.code);if(!observed.rejected)no_hit_at=allocation;
      if(allocation==1||emission_gap||!observed.rejected||allocation==256||!inspected)fprintf(stderr,"App368 partial loop allocation=%llu call_ok=%u malloc_attempts=%llu rejected=%llu inspected=%u phase=%u status=%u outcome=%u stop=%u error=%u offset=%llu message=%s stop_error=%u stop_message=%s witness_verified=%u completed=%u optimal=%u emission_attempts=%llu emissions_completed=%llu retained_resource=%u partial=%u upper=%llu work_before=%llu work_after=%llu\n",(unsigned long long)allocation,unsigned(advance_ok),(unsigned long long)observed.attempts,(unsigned long long)observed.rejected,unsigned(inspected),unsigned(status.progress.phase),unsigned(progress.status),unsigned(progress.outcome),unsigned(progress.stop),unsigned(advance_error.code),(unsigned long long)advance_error.offset,advance_error.message?advance_error.message:"",unsigned(progress.stop_error.code),progress.stop_error.message?progress.stop_error.message:"",unsigned(progress.witness_verified),unsigned(progress.completed),unsigned(progress.optimal),(unsigned long long)progress.emission_attempts,(unsigned long long)progress.emissions_completed,unsigned(retained_resource),unsigned(partial),(unsigned long long)progress.upper_bound,(unsigned long long)initial_work,(unsigned long long)status.progress.work);
      IO368(inspected);
      if(emission_gap)IO368(retained_resource&&progress.upper_bound==seed.total&&!progress.improvements&&status.progress.work>initial_work&&status.progress.work<=search.family.kernel.work.max_work&&progress.work>=initial.work&&progress.work<=search.family.kernel.work.max_work);
      if(partial){const auto stopped=status.progress;l::resident_rs_local_retirement_report scope{};const auto before=workspace_inspect(w,local);const bool complete=w.inspect_rs_local_domain_retirement(local,q::calls(),scope,e);IO368(complete==scope.completed);const auto after=workspace_inspect(w,local);IO368(after.domain.allowances.persistence_spent==q::add(before.domain.allowances.persistence_spent,scope.work));if(complete){IO368(scope.current_root_topologies&&scope.all_root_topologies>=scope.current_root_topologies&&scope.extra_topologies==scope.all_root_topologies-scope.current_root_topologies);++scope_completed;}else{IO368(e.code!=errc::none);++scope_refused;}l::resident_rs_conditional_session_report finished{};e={};IO368(w.finish_rs_conditional_chart_session("prior_partial",session,prior_alias,finished,e)&&finished.published&&finished.progress.phase==rs_chart_session_phase::finished&&!finished.progress.search.completed&&!finished.progress.search.optimal);IO368(stopped.phase==rs_chart_session_phase::stopped&&stopped.search.stop==rs_chart_optimize_stop::resource_limit);partial_emission=true;}
      IO368(w.drop_rs_conditional_chart_session(session,e));
      if(!observed.rejected)break;
    }
    const char* reason=partial_emission?"partial-observed":no_hit_at?"no-allocation-hit":maximum_emissions?"no-partial-before-cap":"no-emission";
    fprintf(stderr,"App368 partial final reason=%s cases=%llu cap=256 rejected_cases=%llu valid_result_cases=%llu max_malloc_attempts=%llu max_emission_attempts=%llu max_emissions_completed=%llu no_hit_at=%llu last_phase=%u last_stop=%u last_error=%u partial=%u scope_completed=%llu scope_refused=%llu\n",reason,(unsigned long long)loop_cases,(unsigned long long)rejected_cases,(unsigned long long)valid_result_cases,(unsigned long long)maximum_allocations,(unsigned long long)maximum_emissions,(unsigned long long)maximum_completed,(unsigned long long)no_hit_at,last_phase,last_stop,last_error,unsigned(partial_emission),(unsigned long long)scope_completed,(unsigned long long)scope_refused);
    IO368(partial_emission&&scope_completed+scope_refused==1);fixture.retire(w);const auto* prior=w.rs_fold_view(prior_alias,e);IO368(prior);q::verify(*prior,seed_tree,strict);IO368(w.drop_rs_fold(prior_alias,e));(void)inventory(w,local);IO368(w.drop_rs_local_domain(local,e));workspace_empty(w);++workspace_cases;
  }IO368(!fault_memory.current());
  printf("App368 partial emission inventory completed=%llu refused=%llu allocated_unready_private_witness=runtime_unproven\n",(unsigned long long)scope_completed,(unsigned long long)scope_refused);
}
void workspace_cases_run(const char* directory){workspace_names(directory);workspace_inventory(directory);}

void produce(const char* directory){
  q::phase="fresh-process-epoch-producer";q::fixture fixture{};fixture.setup(q::data{1},3,4,1,q::allowances(17,23));error e{};q::native_domain_metrics m{};IO368(advance(fixture.domain,1,m,e,1)!=rs_local_spr_outcome::unavailable&&m.loci==1);fixture.retire_legacy();live_value(fixture.domain,fixture.input);
  char archive[1024]{},values[1024]{};io::path(archive,directory,"epoch.local");io::path(values,directory,"epoch.values");transient temporary{};(void)save(fixture.domain,fixture.roles,temporary,archive);const auto expected=snapshot(fixture.domain);io::save_values(values,expected);
  fixture.domain.reset();IO368(fixture.roles.empty());printf("{\"status\":\"PASS\",\"legacy_retired\":1,\"active_mappings\":0,\"loci\":%llu,\"W_spent\":%llu,\"P_spent\":%llu}\n",(unsigned long long)expected.summary[5],(unsigned long long)expected.summary[1],(unsigned long long)expected.summary[3]);
}
uint64_t decimal(const char* text){errno=0;char* end{};const auto value=strtoull(text,&end,10);IO368(text[0]&&end&&!*end&&!errno);return value;}
void consume(const char* directory,uint64_t extra,bool fail){
  char archive[1024]{},values[1024]{};io::path(archive,directory,"epoch.local");io::path(values,directory,"epoch.values");
  if(fail){auto limits=persistence();limits.work.max_work=24;const auto after=failed_restore(archive,extra,limits);IO368(after>extra);printf("{\"status\":\"PASS\",\"extra_P\":%llu,\"active_mappings\":0}\n",(unsigned long long)after);return;}
  const auto expected=io::load_values(values);q::memory_roles roles{};transient temporary{};rs_local_domain owner{};const auto loaded=restore(owner,roles,temporary,archive,extra,persistence(),io::fault::none,nullptr,nullptr,1);same_durable(expected,owner,true,extra);live_value(owner,q::data{1});const auto resumed=inspect(owner);
  error e{};q::native_domain_metrics next{};const auto outcome=advance(owner,1,next,e,resumed.loci+1);const bool cumulative=next.allowances.work_spent>=resumed.allowances.work_spent&&next.allowances.persistence_spent>=resumed.allowances.persistence_spent;if(!cumulative)positive_advance_diagnostic(outcome,next,e);IO368(outcome!=rs_local_spr_outcome::unavailable&&next.loci>resumed.loci&&cumulative);live_value(owner,q::data{1});
  rs_fold alias{};IO368(owner.finish(alias,next,e));owner.reset();q::verify(alias,q::old::read_tree(alias),q::data{1});q::retire(alias);IO368(roles.empty());
  printf("{\"status\":\"PASS\",\"extra_P\":%llu,\"active_mappings\":0,\"continued_loci\":%llu,\"W_spent\":%llu,\"P_spent\":%llu,\"restore_work\":%llu}\n",(unsigned long long)extra,(unsigned long long)next.loci,(unsigned long long)next.allowances.work_spent,(unsigned long long)resumed.allowances.persistence_spent,(unsigned long long)loaded.work);
}
}
int main(int argc,char** argv){
  if(argc==3&&!strcmp(argv[1],"--emit")){io::emit(argv[2]);return 0;}
  if(argc==3&&!strcmp(argv[1],"--produce")){produce(argv[2]);return 0;}
  if(argc==4&&(!strcmp(argv[1],"--failed-restore")||!strcmp(argv[1],"--consume"))){consume(argv[2],decimal(argv[3]),!strcmp(argv[1],"--failed-restore"));return 0;}
  IO368(argc==1);char directory[]="/tmp/ogi-app368-archive-XXXXXX";IO368(mkdtemp(directory));first_failed_policy(directory);native_lifecycle(directory);wire_cases(directory);workspace_cases_run(directory);
  IO368(saves>=3&&restores>=3&&refusals>=16&&wire_refusals>=7&&whole_checks>=3&&workspace_cases);
  printf("App368 archive PASS saves=%llu restores=%llu refusals=%llu wire_refusals=%llu complete_whole_checks=%llu workspace_cases=%llu artifacts=%s\n",(unsigned long long)saves,(unsigned long long)restores,(unsigned long long)refusals,(unsigned long long)wire_refusals,(unsigned long long)whole_checks,(unsigned long long)workspace_cases,directory);
}
