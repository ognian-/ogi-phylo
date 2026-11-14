#include "wire.hpp"
namespace t=prep376;namespace w=prepared376_wire;using namespace ogi_phylo;
namespace {
const char* phase="setup";
[[noreturn]] void fail(const char* s,int line){::fprintf(stderr,"App376 ORIGINAL wire:%d %s phase=%s\n",line,s,phase);::abort();}
#define W376(x) do{if(!(x))fail(#x,__LINE__);}while(false)
uint64_t mutations{};
void path(char (&out)[1024],const char* directory,const char* name){t::old::path(out,directory,name);}
void save_checkpoint376(rs_local_domain& d,const char* file,t::old::roles& roles,t::io_roles& io){t::old::checkpoint(d,file,roles,io);}
rs_local_prepared_metrics inspect(const rs_local_domain& d){rs_local_prepared_metrics m{};error e{};W376(d.inspect_prepared_refinement(m,e));return m;}
void truth(const rs_local_domain& d,const t::fixture& f){error e{};const auto* whole=d.carrier_view(e);W376(whole);const auto score=t::old::verify(*whole,f.observations,f.part);const auto actual=t::inspect(d);W376(actual.score==score.total&&actual.ua==score.ua);}
rs_local_prepared_start declarations[3]{{rs_local_refinement_seed_kind::current,0,0},{rs_local_refinement_seed_kind::independent,103,0},{rs_local_refinement_seed_kind::perturbed,709,5}};
rs_local_prepared_metrics session(t::fixture& f,bool discard){
  const auto b=t::basis(f.owner);rs_local_prepared_metrics m{};error e{};
  W376(f.owner.begin_prepared_refinement(b,t::port(f.owner,f.part),declarations,3,t::limits(12,3,16),m,e)&&m.open&&!m.seed_evaluations);
  for(unsigned i=0;i<128&&!m.completed;++i){const auto result=f.owner.advance_prepared_refinement(b,1,t::calls(),m,e);W376(result!=rs_local_refinement_outcome::unavailable&&m.open);if(discard)break;}
  if(discard){W376(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&m.summary.last.discarded);}
  else{W376(m.completed&&m.retained);W376(f.owner.publish_prepared_refinement(b,t::calls(),m,e)!=rs_local_refinement_outcome::unavailable&&m.published&&!m.open);}
  const auto closed=inspect(f.owner);W376(!closed.open&&!closed.node_class_cells&&!closed.edge_class_cells&&!closed.preparation_work&&!closed.search_work);
  return m;
}
void reject(const char* file,const w::bytes& b){
  W376(w::old::write(file,b));t::old::roles roles{};t::io_roles io{};rs_local_domain d{};uint64_t extra{};
  rs_local_domain_persistence_metrics m{};error e{};
  W376(!d.restore(file,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,m,e)&&!m.published&&!m.restored);
  error empty{};W376(!d.carrier_view(empty));d.reset();W376(roles.empty()&&io.empty()&&::unlink(file)==0);++mutations;
}
rs_local_trial_accounting trials(const rs_local_domain& d){rs_local_trial_accounting out{};error e{};W376(d.inspect_trials(out,e));return out;}
void same_trials(const rs_local_trial_accounting& a,const rs_local_trial_accounting& b){
  W376(a.acquisition_trials==b.acquisition_trials&&a.refinement_candidates==b.refinement_candidates&&a.refinement_seed_evaluations==b.refinement_seed_evaluations&&a.joint_trials==b.joint_trials&&a.joint_ceiling==b.joint_ceiling);
}
void unknown_trials(const rs_local_domain& d){
  const auto before=t::inspect(d);rs_local_trial_accounting out{101,103,107,109,113};error e{};
  W376(!d.inspect_trials(out,e)&&e.code==errc::unsupported&&out.acquisition_trials==101&&out.refinement_candidates==103&&out.refinement_seed_evaluations==107&&out.joint_trials==109&&out.joint_ceiling==113);
  t::old::canonical(before,t::inspect(d),true);
}
void cold_checkpoint(rs_local_domain& d,const char* file,t::old::roles& roles,t::io_roles& io){
  const auto before=t::inspect(d);rs_local_domain_persistence_metrics m{};error e{};
  W376(d.checkpoint(file,io.budgets(roles.scratch),io.io,t::persistence(),m,e)&&m.completed&&m.published&&m.work&&io.empty());
  auto expected=before;expected.allowances.persistence_spent=t::add(before.allowances.persistence_spent,m.work);t::old::canonical(expected,t::inspect(d),true);
}
// Public value construction, not an old producer artifact: remove the sixth
// section and its length cell from a checked empty rich image. No scientific,
// epoch, query, profile, W or P cell is edited. Old formats carry no known bit.
void constructed_old_outer(const w::bytes& source,const w::layout& l,unsigned version,w::bytes& out){
  W376(l.valid&&l.version==2&&(version==1||version==2)&&w::at(l,2)==1&&!w::at(l,3));
  for(unsigned cell=4;cell<=101;++cell)W376(!w::at(l,cell));
  const unsigned sections=version==2?5:4,header=version==2?47:46;
  const auto first=l.held.sections[0].offset,last=l.held.sections[sections-1].offset+l.held.sections[sections-1].size;
  W376(last>=first&&last<=l.held.body_size);out.count=8+8*header+(last-first)+24;out.data=static_cast<uint8_t*>(::malloc(out.count));W376(out.data);
  ::memcpy(out.data,version==2?"L3LOCA2\0":"L3LOCA1\0",8);
  unsigned next{};for(unsigned i=0;i<48;++i){if(i==36||(version==1&&i==35))continue;auto value=l.held.header[i];if(i==0)value=version;if(i==2)value=sections;W376(w::old::set(out,8+8*next++,value));}W376(next==header);
  ::memcpy(out.data+8+8*header,source.data+first,last-first);
  const auto body=out.count-24;W376(w::old::set(out,body,body)&&w::old::set(out,body+8,w::old::checksum(out.data,body)));::memcpy(out.data+body+16,version==2?"L3LOCE2\0":"L3LOCE1\0",8);
}
void old_outer_frame(const w::bytes& b,unsigned version){
  W376(w::old::bounded(b)&&(version==1||version==2));const unsigned header=version==2?47:46,sections=version==2?5:4;W376(b.count>=8+8*header+24);
  const auto body=b.count-24;W376(!::memcmp(b.data,version==2?"L3LOCA2\0":"L3LOCA1\0",8)&&!::memcmp(b.data+body+16,version==2?"L3LOCE2\0":"L3LOCE1\0",8));
  W376(w::old::u64(b,body)==body&&w::old::u64(b,body+8)==w::old::checksum(b.data,body)&&w::old::u64(b,8)==version&&w::old::u64(b,24)==sections);
  size_t cursor=8+8*header;for(unsigned i=0;i<sections;++i){const auto n=w::old::u64(b,8+8*(31+i));W376(n&&cursor<=body&&n<=body-cursor);cursor+=size_t(n);}W376(cursor==body);
}
void cold_known_and_constructed_old_readers(const char* directory){
  char original[1024]{},resaved[1024]{},legacy[1024]{};path(original,directory,"cold-known-zero-outer3.bin");path(resaved,directory,"cold-resaved.bin");path(legacy,directory,"CONSTRUCTED-cold-old-outer.bin");
  t::fixture f{};f.retire();const auto known=trials(f.owner);const auto initial=t::inspect(f.owner);
  W376(!known.acquisition_trials&&!known.refinement_candidates&&!known.refinement_seed_evaluations&&!known.joint_trials&&known.joint_ceiling&&known.joint_ceiling<=t::joint&&!initial.moves);
  t::io_roles io{};cold_checkpoint(f.owner,original,f.memory,io);same_trials(known,trials(f.owner));const auto saved=t::inspect(f.owner);w::bytes bytes{};W376(w::old::read(original,bytes));const auto rich=w::parse(bytes);
  W376(rich.valid&&rich.version==2&&w::at(rich,2)==1&&!w::at(rich,3)&&rich.held.sections[5].size==101*8&&w::matches(rich,inspect(f.owner).summary));
  {t::old::roles roles{};t::io_roles load{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics m{};error e{};
    W376(d.restore(original,roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,t::persistence(),extra,m,e)&&m.restored&&extra==m.work&&extra);
    auto expected=saved;expected.allowances.persistence_spent=t::add(saved.allowances.persistence_spent,extra);t::old::canonical(expected,t::inspect(d),true);same_trials(known,trials(d));truth(d,f);
    const auto prepared=inspect(d);W376(!prepared.open&&!prepared.summary.attempts&&!prepared.summary.work);cold_checkpoint(d,resaved,roles,load);same_trials(known,trials(d));w::bytes again{};W376(w::old::read(resaved,again));const auto output=w::parse(again);W376(output.valid&&output.version==2&&w::at(output,2)==1&&!w::at(output,3)&&w::matches(output,prepared.summary));
    d.reset();W376(roles.empty()&&load.empty());w::old::release(again);W376(::unlink(resaved)==0);}
  for(unsigned version=1;version<=2;++version){w::bytes old{};constructed_old_outer(bytes,rich,version,old);old_outer_frame(old,version);W376(w::old::write(legacy,old));
    t::old::roles roles{};t::io_roles load{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics m{};error e{};
    W376(d.restore(legacy,roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,t::persistence(),extra,m,e)&&m.restored&&extra==m.work&&extra);
    auto expected=saved;expected.allowances.persistence_spent=t::add(saved.allowances.persistence_spent,extra);t::old::canonical(expected,t::inspect(d),true);unknown_trials(d);truth(d,f);
    const auto prepared=inspect(d);W376(!prepared.open&&!prepared.summary.attempts&&!prepared.summary.work);cold_checkpoint(d,resaved,roles,load);unknown_trials(d);w::bytes again{};W376(w::old::read(resaved,again));old_outer_frame(again,2);
    d.reset();W376(roles.empty()&&load.empty());w::old::release(again);w::old::release(old);W376(::unlink(legacy)==0&&::unlink(resaved)==0);}
  w::old::release(bytes);W376(io.empty()&&::unlink(original)==0);
}
void roundtrip_and_corrupt(const char* directory){
  char file[1024]{},bad[1024]{};path(file,directory,"completed-prepared-v3.bin");path(bad,directory,"rejected-prepared-v3.bin");
  t::fixture f{};f.retire();const auto published=session(f,false);W376(published.summary.attempts==1&&published.summary.finished==1&&!published.summary.failures&&!published.summary.discards);
  const auto discarded=session(f,true);W376(discarded.summary.attempts==2&&discarded.summary.finished==1&&discarded.summary.discards==1&&discarded.summary.last.work>=96);
  t::io_roles io{};save_checkpoint376(f.owner,file,f.memory,io);w::bytes bytes{};W376(w::old::read(file,bytes));const auto layout=w::parse(bytes);
  const auto saved=t::inspect(f.owner);const auto history=inspect(f.owner).summary;
  W376(layout.valid&&layout.version==3&&w::matches(layout,history));
  // None of the three completed start objectives is an old one-shot call.
  const auto actual_trials=t::add(history.candidates_scored,history.seed_evaluations);
  W376(w::at(layout,27)==0&&w::at(layout,3)==actual_trials&&w::at(layout,102)==2&&w::at(layout,105)==1);
  const auto basis=t::basis(f.owner);f.owner.reset();W376(f.memory.empty());
  uint64_t extra{};rs_local_domain_persistence_metrics restored{};error e{};
  W376(f.owner.restore(file,f.memory.budgets(),f.memory.output(),io.budgets(f.memory.scratch),io.io,t::persistence(),extra,restored,e)&&restored.restored&&extra==restored.work);
  auto expected=saved;expected.allowances.persistence_spent=t::old::add(saved.allowances.persistence_spent,extra);t::old::canonical(expected,t::inspect(f.owner),true);
  const auto fresh=inspect(f.owner);W376(!fresh.open&&w::matches(layout,fresh.summary)&&!fresh.work&&!fresh.starts&&!fresh.retained&&!fresh.node_class_cells&&!fresh.edge_class_cells);
  W376(t::basis(f.owner).generation!=basis.generation);t::verify(f);
  // Actual completed histories survive; a fresh owner needs a new cold begin.
  const auto cold=session(f,true);W376(cold.summary.attempts==history.attempts+1&&cold.summary.discards==history.discards+1&&cold.summary.work>history.work);
  const unsigned cells[]{102,103,104,105,106,107,108,109,110,111,112,113,114,115,119,120,121,123,125,126,127,128,129,130,133,137,138,139,140,141,142,143,144,145,146,147,154,168};
  const uint64_t values[]{0,3,3,3,3,0,UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX,0,UINT64_MAX,0,0,UINT64_MAX,UINT64_MAX,9,9,9,UINT64_MAX,UINT64_MAX,17,513,129,17,2,1,1,2,7,3,1,1,1,1};
  static_assert(sizeof cells/sizeof *cells==sizeof values/sizeof *values);
  for(unsigned i=0;i<sizeof cells/sizeof *cells;++i){w::bytes changed{};W376(w::old::clone(bytes,changed)&&w::set(changed,layout,cells[i],values[i])&&w::old::seal(changed));W376(!w::parse(changed).valid);reject(bad,changed);w::old::release(changed);}
  // Integrity and extent are checked independently of legal scalar metadata.
  for(unsigned variant=0;variant<4;++variant){w::bytes changed{};W376(w::old::clone(bytes,changed));if(variant==0)--changed.count;if(variant==1)changed.data[layout.held.refinement_offset+17]^=1;if(variant==2)W376(w::old::set(changed,8+36*8,layout.held.header[36]+8)&&w::old::seal(changed));if(variant==3){auto* grown=static_cast<uint8_t*>(::realloc(changed.data,changed.count+1));W376(grown);changed.data=grown;changed.data[changed.count++]=0xa3;}W376(!w::parse(changed).valid);reject(bad,changed);w::old::release(changed);}
  // Public-format synthetic history at the hard cap establishes admission
  // arithmetic, not a claim that this fixture executed twelve million trials.
  w::bytes cap{};W376(w::old::clone(bytes,cap)&&w::set(cap,layout,3,12672320)&&w::old::seal(cap));
  char capped[1024]{};path(capped,directory,"CONSTRUCTED-prepared-exact-joint.bin");W376(w::old::write(capped,cap));
  {t::old::roles roles{};t::io_roles load{};rs_local_domain d{};uint64_t cost{};rs_local_domain_persistence_metrics m{};
    W376(d.restore(capped,roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,t::persistence(),cost,m,e));truth(d,f);const auto before=t::inspect(d);const auto old=inspect(d).summary;
    rs_local_prepared_metrics refused{};W376(!d.begin_prepared_refinement(t::basis(d),t::port(d,f.part),declarations,3,t::limits(),refused,e)&&e.code==errc::resource_limit&&!refused.open&&!refused.attempted&&!refused.work);
    t::old::canonical(before,t::inspect(d),true);W376(inspect(d).summary.attempts==old.attempts);d.reset();W376(roles.empty()&&load.empty());}
  W376(::unlink(capped)==0);W376(w::set(cap,layout,3,12672321)&&w::old::seal(cap));reject(bad,cap);W376(w::set(cap,layout,3,UINT64_MAX)&&w::old::seal(cap));reject(bad,cap);
  w::old::release(cap);w::old::release(bytes);W376(io.empty()&&::unlink(file)==0);
}
void open_checkpoint_fence(const char* directory){
  char file[1024]{};path(file,directory,"open-session-must-not-exist.bin");t::fixture f{};f.retire();const auto b=t::basis(f.owner);rs_local_prepared_metrics m{};error e{};
  W376(f.owner.begin_prepared_refinement(b,t::port(f.owner,f.part),declarations,3,t::limits(),m,e));
  t::io_roles io{};rs_local_domain_persistence_metrics refused{};const auto before=t::inspect(f.owner);
  W376(!f.owner.checkpoint(file,io.budgets(f.memory.scratch),io.io,t::persistence(),refused,e)&&!refused.published&&::access(file,F_OK)!=0&&io.empty());
  const auto still=inspect(f.owner);W376(still.open&&!still.summary.attempts);t::old::canonical(before,t::inspect(f.owner),true);
  W376(f.owner.discard_prepared_refinement(m,e)&&!m.open&&m.summary.last.discarded);save_checkpoint376(f.owner,file,f.memory,io);W376(::unlink(file)==0);
}
void cancelled_history(const char* directory){
  char file[1024]{};path(file,directory,"cancelled-prepared-v3.bin");t::fixture f{};f.retire();const auto before=t::inspect(f.owner);const auto basis=t::basis(f.owner);
  rs_local_prepared_metrics m{};error e{};W376(f.owner.begin_prepared_refinement(basis,t::port(f.owner,f.part),declarations,3,t::limits(),m,e));
  ogi::stop_source stop{};W376(stop.request_stop());W376(f.owner.advance_prepared_refinement(basis,1,t::calls(),m,e,stop.get_token())==rs_local_refinement_outcome::unavailable&&!m.open&&m.cancelled&&!m.published&&!m.adopted);
  const auto summary=inspect(f.owner).summary;W376(summary.attempts==1&&summary.failures==1&&!summary.finished&&!summary.discards&&summary.last.cancelled&&summary.last.work>=96);
  const auto spent=t::inspect(f.owner);t::old::canonical(before,spent);W376(spent.allowances.work_spent>before.allowances.work_spent);
  t::io_roles io{};save_checkpoint376(f.owner,file,f.memory,io);w::bytes bytes{};W376(w::old::read(file,bytes));const auto parsed=w::parse(bytes);W376(parsed.valid&&parsed.version==3&&w::matches(parsed,summary));
  t::old::roles roles{};t::io_roles load{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics restored{};W376(d.restore(file,roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,t::persistence(),extra,restored,e)&&restored.restored);
  const auto imported=inspect(d);W376(!imported.open&&w::matches(parsed,imported.summary));truth(d,f);d.reset();W376(roles.empty()&&load.empty());w::old::release(bytes);W376(::unlink(file)==0);
}
// Construct old payload1 from a newly authored legal CURRENT payload2. This
// is a public wire conversion, explicitly not an old producer artifact.
void legacy_inner_versions(const char* directory){
  char modern[1024]{},legacy[1024]{},resaved[1024]{};path(modern,directory,"legacy-current-inner2.bin");path(legacy,directory,"CONSTRUCTED-current-inner1.bin");path(resaved,directory,"legacy-import-resaved-inner2.bin");
  t::fixture f{};f.retire();error e{};rs_local_refinement_metrics r{};auto policy=t::old::limits(1,0);W376(f.owner.refine_part(t::basis(f.owner),t::port(f.owner,f.part),{},policy,r,e)!=rs_local_refinement_outcome::unavailable&&r.finished);
  t::io_roles io{};save_checkpoint376(f.owner,modern,f.memory,io);w::bytes bytes{};W376(w::old::read(modern,bytes));const auto original=w::parse(bytes);W376(original.valid&&original.version==2&&w::matches(original,inspect(f.owner).summary));
  const auto held=t::old::summary(f.owner);W376(w::old::matches(original.held,held));
  w::bytes old{};old.count=bytes.count-17*8;old.data=static_cast<uint8_t*>(::malloc(old.count));W376(old.data);const auto offset=original.held.refinement_offset;
  ::memcpy(old.data,bytes.data,offset+84*8);::memcpy(old.data+offset+84*8,bytes.data+offset+101*8,bytes.count-offset-101*8);
  W376(w::old::set(old,offset,1)&&w::old::set(old,8+36*8,original.held.header[36]-17*8)&&w::old::seal(old)&&w::parse(old).valid&&w::old::write(legacy,old));
  for(unsigned variant=0;variant<2;++variant){const char* input=variant?legacy:modern;t::old::roles roles{};t::io_roles load{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics m{};
    W376(d.restore(input,roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,t::persistence(),extra,m,e)&&m.restored);const auto s=inspect(d);W376(!s.open&&!s.summary.attempts&&!s.summary.work);truth(d,f);
    W376(t::old::summary(d).attempts==held.attempts&&t::old::summary(d).work==held.work);save_checkpoint376(d,resaved,roles,load);w::bytes output{};W376(w::old::read(resaved,output));const auto p=w::parse(output);W376(p.valid&&p.version==2&&w::at(p,85)==(variant?held.attempts:0)&&w::matches(p,s.summary));
    for(unsigned cell=2;cell<=84;++cell)W376(w::at(p,cell)==w::at(original,cell));
    const auto bank_bytes=bytes.count-w::old::footer_bytes-original.held.member_offset;W376(bank_bytes==output.count-w::old::footer_bytes-p.held.member_offset&&!::memcmp(bytes.data+original.held.member_offset,output.data+p.held.member_offset,bank_bytes));
    d.reset();W376(roles.empty()&&load.empty());w::old::release(output);W376(::unlink(resaved)==0);}
  w::old::release(old);w::old::release(bytes);W376(::unlink(modern)==0&&::unlink(legacy)==0);
}
}
int main(int argc,char** argv){W376(argc==2);phase="cold-known-zero-rich-and-CONSTRUCTED-old-unknown-readers";cold_known_and_constructed_old_readers(argv[1]);phase="completed-v3-scalar-history-fresh-load-and-corruption";roundtrip_and_corrupt(argv[1]);phase="open-preparation-checkpoint-fence";open_checkpoint_fence(argv[1]);phase="cancelled-v3-failed-boundary";cancelled_history(argv[1]);phase="CONSTRUCTED-old-inner1-and-inner2-preserve-literal-banks";legacy_inner_versions(argv[1]);::printf("App376 ORIGINAL wire PASS mutations=%llu constructed_history_not_executed_trials\n",(unsigned long long)mutations);}
