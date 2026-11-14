#include "fixture.hpp"
#include "wire.hpp"
// Closed App376's independently authored seven-tip fixture supplies only the
// legacy control. The new large source, observations and whole-score oracle
// come from this campaign's explicitly shared fixture.hpp.
#include "app376_prepared/fixture.hpp"
namespace t=large377;namespace w=large377_wire;namespace legacy=prep376;using namespace ogi_phylo;
namespace {
const char* phase="setup";uint64_t refused{};
[[noreturn]] void fail(const char* s,int line){::fprintf(stderr,"App377 ORIGINAL wire:%d %s phase=%s\n",line,s,phase);::abort();}
#define W377(x) do{if(!(x))fail(#x,__LINE__);}while(false)
void path(char (&out)[1024],const char* directory,const char* leaf){const int n=::snprintf(out,sizeof out,"%s/%s",directory,leaf);W377(n>0&&size_t(n)<sizeof out&&::access(out,F_OK)!=0);}
uint64_t add(uint64_t a,uint64_t b){uint64_t n{};W377(w::old::add64(a,b,n));return n;}
void canonical(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b,bool same_p=true){
  W377(a.revision==b.revision&&a.leaves==b.leaves&&a.sites==b.sites&&a.classes==b.classes&&a.ports==b.ports&&a.partitions==b.partitions&&a.contexts==b.contexts&&
      a.logical_local_entries==b.logical_local_entries&&a.loci==b.loci&&a.moves==b.moves&&a.starts==b.starts&&a.adoptions==b.adoptions&&a.next_rng==b.next_rng&&
      a.score==b.score&&a.ua==b.ua&&a.allowances.work_limit==b.allowances.work_limit&&a.allowances.work_spent==b.allowances.work_spent&&a.allowances.persistence_limit==b.allowances.persistence_limit);
  if(same_p)W377(a.allowances.persistence_spent==b.allowances.persistence_spent);
}
void cold_history(const rs_local_domain& d,uint64_t seed){rs_local_query_summary q{};rs_local_refinement_summary old{};error e{};const auto m=t::inspect(d);const auto p=t::prepared(d);
  W377(!m.loci&&!m.moves&&!m.starts&&!m.adoptions&&m.next_rng==seed&&!p.open&&!p.summary.attempts&&!p.summary.work&&!p.work&&!p.starts&&!p.node_class_cells&&!p.edge_class_cells);
  W377(d.inspect_query(q,e)&&!q.attempts&&!q.work&&d.inspect_refinement(old,e)&&!old.attempts&&!old.work);
}
void same_trials(const rs_local_trial_accounting& a,const rs_local_trial_accounting& b){
  W377(a.acquisition_trials==b.acquisition_trials&&a.refinement_candidates==b.refinement_candidates&&
      a.refinement_seed_evaluations==b.refinement_seed_evaluations&&a.joint_trials==b.joint_trials&&a.joint_ceiling==b.joint_ceiling);
}
rs_local_trial_accounting known_cold_trials(const rs_local_domain& owner){
  rs_local_trial_accounting actual{};rs_locus_trajectory_limits policy{};rs_local_experiment_geometry geometry{};error e{};
  W377(owner.inspect_trials(actual,e)&&owner.inspect_policy(policy,geometry,e));
  W377(!actual.acquisition_trials&&!actual.refinement_candidates&&!actual.refinement_seed_evaluations&&!actual.joint_trials&&actual.joint_ceiling&&actual.joint_ceiling<=policy.search.local.max_trials);
  W377(actual.acquisition_trials==t::inspect(owner).moves);return actual;
}
void unknown_trials(const rs_local_domain& owner){
  const rs_local_trial_accounting sentinel{101,103,107,109,113};auto actual=sentinel;error e{};
  W377(!owner.inspect_trials(actual,e)&&e.code==errc::unsupported);same_trials(sentinel,actual);
}
void cold_checkpoint_accounting(const rs_local_domain_metrics& before,const rs_local_domain_metrics& after,const rs_local_domain_persistence_metrics& report){
  W377(report.completed&&report.published&&report.work);auto expected=before;
  expected.allowances.persistence_spent=add(before.allowances.persistence_spent,report.work);canonical(expected,after);
}
void restore_large_cold(const char* file,const rs_local_domain_metrics& saved,const rs_local_trial_accounting& trials,uint64_t seed){
  t::roles roles{};t::io_roles io{};rs_local_domain restored{};uint64_t extra{};error e{};rs_local_domain_persistence_metrics report{};
  W377(restored.restore(file,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,report,e)&&report.restored&&extra==report.work&&extra);
  auto expected=saved;expected.allowances.persistence_spent=add(saved.allowances.persistence_spent,extra);canonical(expected,t::inspect(restored));
  cold_history(restored,seed);same_trials(trials,known_cold_trials(restored));const auto truth=t::verify(restored);W377(truth.total==saved.score&&truth.ua==saved.ua);
  restored.reset();W377(roles.empty()&&io.empty());
}
void inspect_policy(const rs_local_domain& d,const w::layout& l){rs_locus_trajectory_limits p{};rs_local_experiment_geometry geometry{};error e{};W377(d.inspect_policy(p,geometry,e));
  W377(p.experiment==rs_locus_experiment_kind::large&&p.whole.min_leaves==301&&p.whole.max_leaves==1300&&p.search.local.kernel.work.max_work<=w::legacy_ceiling&&
      p.search.local.cut_batch>=1&&p.search.local.cut_batch<=8&&w::e(l,37)==p.search.local.cut_batch&&w::e(l,25)==p.search.local.max_trials);
}
w::layout load_layout377(const char* file,w::bytes& b){W377(w::old::read(file,b));const auto l=w::parse(b);W377(l.valid);return l;}
void reject(const char* file,const w::bytes& b){W377(w::old::write(file,b));t::roles roles{};t::io_roles io{};rs_local_domain d{};uint64_t extra{};error e{};rs_local_domain_persistence_metrics m{};
  W377(!d.restore(file,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,m,e)&&!m.published&&!m.restored);error empty{};W377(!d.carrier_view(empty));
  W377(roles.empty()&&io.empty());d.reset();W377(roles.empty()&&io.empty()&&::unlink(file)==0);++refused;
}
void malformed(const char* file,const w::bytes& source,const w::layout& l){
  struct mutation {unsigned area,cell;uint64_t value;};
  const mutation cases[]{
    {0,1,2},{0,2,0},{0,2,1},{0,2,3},{0,3,5},{0,10,w::large_ceiling+1},{0,12,w::large_ceiling+1},
    {0,11,w::large_ceiling+1},{0,13,w::large_ceiling+1},{0,14,w::legacy_ceiling+1},{0,35,w::h(l,35)+8},{0,37,w::h(l,37)+8},
    {1,1,1},{1,1,2},{1,36,0},{1,36,1},{1,36,3},{1,37,0},{1,37,9},{1,3,w::e(l,3)+1},{1,4,w::e(l,4)+1},
    {1,5,w::e(l,5)+1},{1,6,w::e(l,6)+1},{1,15,300},{1,16,1301},{1,28,w::legacy_ceiling+1},{1,30,65},
    {2,1,2},{2,1,4},{2,3,12672321},{2,102,0},{2,107,0},{2,121,0},{2,140,2},{2,141,0},{2,144,7},{2,145,3}};
  for(const auto& change:cases){w::bytes b{};W377(w::old::clone(source,b));const bool changed=change.area==0?w::set_h(b,l,change.cell,change.value):change.area==1?w::set_e(b,l,change.cell,change.value):w::set_r(b,l,change.cell,change.value);
    W377(changed&&w::seal(b)&&!w::parse(b).valid);reject(file,b);w::old::release(b);}
  for(unsigned kind=0;kind<4;++kind){w::bytes b{};W377(w::old::clone(source,b));if(kind==0)--b.count;if(kind==1)b.data[l.sections[5].offset+19]^=1;
    if(kind==2){auto* grown=static_cast<uint8_t*>(::realloc(b.data,b.count+1));W377(grown);b.data=grown;b.data[b.count++]=0x73;}if(kind==3)W377(w::old::set(b,l.body,l.body+8));
    W377(!w::parse(b).valid);reject(file,b);w::old::release(b);}
}
void refused_fork(const char* file,const w::layout& l){t::roles roles{};t::io_roles io{};rs_local_domain child{};uint64_t extra{};rs_local_fork_metrics m{};error e{};
  rs_local_fork_request request{};request.added_work=1;request.inherited_actual_trials=add(add(w::r(l,3),w::r(l,36)),w::r(l,91));
  W377(!child.fork_checkpoint(file,request,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,m,e)&&!m.published);error empty{};W377(!child.carrier_view(empty)&&roles.empty()&&io.empty());child.reset();W377(roles.empty()&&io.empty());++refused;
}
void paid_failed_import(const char* file,const w::layout& l,const rs_local_domain_metrics& saved,uint64_t ordinary_work){
  t::roles roles{};t::io_roles io{};rs_local_domain owner{};uint64_t extra{};bool positive_failure{};error e{};
  for(uint64_t fraction=1;fraction<=7&&!positive_failure;++fraction){const auto cap=ordinary_work/8*fraction+(ordinary_work%8*fraction)/8;if(!cap)continue;const auto prefix=extra;rs_local_domain_persistence_metrics m{};
    const bool ok=owner.restore(file,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(cap),extra,m,e);W377(extra==add(prefix,m.work)&&m.work<=cap);
    if(!ok){W377(!m.published&&!m.restored&&roles.empty()&&io.empty());positive_failure=m.work>0;}owner.reset();W377(roles.empty()&&io.empty());}
  W377(positive_failure);const auto prefix=extra;rs_local_domain_persistence_metrics m{};
  W377(owner.restore(file,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(w::legacy_ceiling),extra,m,e)&&m.restored&&extra==add(prefix,m.work));
  auto expected=saved;expected.allowances.persistence_spent=add(saved.allowances.persistence_spent,extra);canonical(expected,t::inspect(owner));W377(!t::prepared(owner).open&&w::matches(l,t::prepared(owner).summary));
  const auto truth=t::verify(owner);W377(truth.total==10&&truth.ua==3);owner.reset();W377(roles.empty()&&io.empty());
}
void zero_policy_readonly(const char* directory,const w::bytes& original,const w::layout& source,const rs_local_domain_metrics& saved,const rs_local_prepared_summary& history,const t::members& part){
  char constructed[1024]{},resaved[1024]{};path(constructed,directory,"CONSTRUCTED-large-zero-local-trial-policy.bin");path(resaved,directory,"large-zero-local-trial-policy-resaved.bin");
  w::bytes zero{};W377(w::old::clone(original,zero)&&w::set_e(zero,source,25,0)&&w::seal(zero));const auto z=w::parse(zero);
  W377(z.valid&&!w::e(z,25)&&w::r(z,3)==w::r(source,3)&&w::r(z,3)==add(history.candidates_scored,history.seed_evaluations)&&w::matches(z,history)&&w::old::write(constructed,zero));
  t::roles roles{};t::io_roles io{};rs_local_domain owner{};uint64_t extra{};error e{};rs_local_domain_persistence_metrics imported{};
  W377(owner.restore(constructed,roles.budgets(),roles.output(),io.budgets(roles.scratch),io.io,t::persistence(),extra,imported,e)&&imported.restored&&extra==imported.work);
  auto expected=saved;expected.allowances.persistence_spent=add(saved.allowances.persistence_spent,extra);canonical(expected,t::inspect(owner));inspect_policy(owner,z);W377(w::matches(z,t::prepared(owner).summary));
  const auto restored_truth=t::verify(owner);W377(restored_truth.total==10&&restored_truth.ua==3);const auto before=t::inspect(owner);const auto before_tree=t::snapshot(*owner.carrier_view(e));
  const rs_local_prepared_start independent{rs_local_refinement_seed_kind::independent,109,0};rs_local_prepared_metrics denied{};
  W377(!owner.begin_prepared_refinement(t::basis(owner),t::port(owner,part),&independent,1,t::limits(),denied,e)&&e.code==errc::resource_limit&&!denied.open&&!denied.published&&!denied.adopted&&
      !denied.candidates_scored&&!denied.seed_evaluations&&!denied.accepted_nni&&!denied.accepted_spr&&!denied.retained&&!denied.start[0].generator_draws);
  const auto after=t::inspect(owner);W377(after.allowances.work_spent>=before.allowances.work_spent&&after.allowances.work_spent<=after.allowances.work_limit);const auto refusal_work=after.allowances.work_spent-before.allowances.work_spent;
  expected=before;expected.allowances.work_spent=after.allowances.work_spent;canonical(expected,after);const auto current=t::prepared(owner);const auto post_history=current.summary;
  W377(!current.open&&!current.node_class_cells&&!current.edge_class_cells&&!roles.context.current()&&!roles.scratch.current()&&post_history.candidates_scored==history.candidates_scored&&
      post_history.seed_evaluations==history.seed_evaluations&&post_history.accepted_nni==history.accepted_nni&&post_history.accepted_spr==history.accepted_spr&&post_history.retained==history.retained&&post_history.adoptions==history.adoptions);
  const auto after_tree=t::snapshot(*owner.carrier_view(e));W377(before_tree.root==after_tree.root&&before_tree.nodes.size()==after_tree.nodes.size());
  for(size_t n=0;n<before_tree.nodes.size();++n)W377(before_tree.nodes[n].leaf==after_tree.nodes[n].leaf&&before_tree.nodes[n].left==after_tree.nodes[n].left&&before_tree.nodes[n].right==after_tree.nodes[n].right);
  inspect_policy(owner,z);const auto refusal_truth=t::verify(owner);W377(refusal_truth.total==10&&refusal_truth.ua==3);
  // Refusal may add failure diagnostics and actual bookkeeping WORK. Preserve
  // that exact resulting boundary rather than demanding zero cost or attempts.
  t::save377(owner,resaved,roles,io);w::bytes roundtrip{};const auto post=load_layout377(resaved,roundtrip);const auto paid=t::inspect(owner);
  W377(!w::e(post,25)&&w::r(post,3)==w::r(source,3)&&w::matches(post,post_history)&&w::h(post,11)==after.allowances.work_spent&&w::h(post,13)==paid.allowances.persistence_spent);
  for(unsigned cell=1;cell<=37;++cell)if(cell!=4&&cell!=6)W377(w::e(post,cell)==w::e(z,cell));
  t::roles fresh_roles{};t::io_roles fresh_io{};rs_local_domain fresh{};uint64_t fresh_extra{};rs_local_domain_persistence_metrics fresh_import{};
  W377(fresh.restore(resaved,fresh_roles.budgets(),fresh_roles.output(),fresh_io.budgets(fresh_roles.scratch),fresh_io.io,t::persistence(),fresh_extra,fresh_import,e)&&fresh_import.restored&&fresh_extra==fresh_import.work);
  expected=paid;expected.allowances.persistence_spent=add(paid.allowances.persistence_spent,fresh_extra);canonical(expected,t::inspect(fresh));inspect_policy(fresh,post);const auto fresh_state=t::prepared(fresh);
  W377(!fresh_state.open&&!fresh_state.node_class_cells&&!fresh_state.edge_class_cells&&w::matches(post,fresh_state.summary));const auto fresh_truth=t::verify(fresh);W377(fresh_truth.total==10&&fresh_truth.ua==3);
  ::printf("App377 ORIGINAL zero-local-policy historical_trials=%llu refusal_W_delta=%llu refusal_metric_work=%llu post_attempts=%llu import_P=%llu/%llu\n",(unsigned long long)w::r(source,3),(unsigned long long)refusal_work,(unsigned long long)denied.work,(unsigned long long)post_history.attempts,(unsigned long long)extra,(unsigned long long)fresh_extra);
  fresh.reset();owner.reset();W377(fresh_roles.empty()&&fresh_io.empty()&&roles.empty()&&io.empty());w::old::release(roundtrip);w::old::release(zero);W377(::unlink(constructed)==0&&::unlink(resaved)==0);
}
void large_roundtrip(const char* directory){
  char cold[1024]{},closed[1024]{},resaved[1024]{},bad[1024]{},blocked[1024]{},fresh[1024]{};
  path(cold,directory,"large-cold-inner2.bin");path(closed,directory,"large-completed-inner3.bin");path(resaved,directory,"large-restored-held-ceilings.bin");path(bad,directory,"large-rejected.bin");path(blocked,directory,"large-open-must-not-exist.bin");path(fresh,directory,"large-new-carried-cold.bin");
  t::fixture f{};f.retire();cold_history(f.owner,41);const auto initial=t::inspect(f.owner);W377(initial.score==17&&initial.ua==3&&initial.allowances.work_limit==1200000000000ULL&&initial.allowances.persistence_limit==1300000000000ULL&&initial.allowances.work_spent>=600000000011ULL&&initial.allowances.persistence_spent>=600000000029ULL);
  const auto cold_trials=known_cold_trials(f.owner);t::io_roles io{};rs_local_domain_persistence_metrics cold_saved_report{};error cold_error{};
  W377(f.owner.checkpoint(cold,io.budgets(f.memory.scratch),io.io,t::persistence(),cold_saved_report,cold_error)&&cold_saved_report.completed&&cold_saved_report.published&&io.empty());
  const auto cold_saved=t::inspect(f.owner);cold_checkpoint_accounting(initial,cold_saved,cold_saved_report);same_trials(cold_trials,known_cold_trials(f.owner));
  w::bytes cold_bytes{};const auto cold_layout=load_layout377(cold,cold_bytes);inspect_policy(f.owner,cold_layout);
  W377(cold_layout.version==3&&cold_layout.tag==2&&w::e(cold_layout,1)==3&&w::e(cold_layout,36)==2&&w::r(cold_layout,1)==2&&w::r(cold_layout,2)==1&&!w::r(cold_layout,3)&&cold_layout.sections[5].size==101*8&&w::matches(cold_layout,t::prepared(f.owner).summary)&&w::h(cold_layout,14)<=t::work&&w::h(cold_layout,13)==cold_saved.allowances.persistence_spent);
  restore_large_cold(cold,cold_saved,cold_trials,41);
  const rs_local_prepared_start current{};const auto b=t::basis(f.owner);rs_local_prepared_metrics m{};error e{};W377(f.owner.begin_prepared_refinement(b,t::port(f.owner,f.part),&current,1,t::limits(),m,e)&&m.open);
  const auto open=t::inspect(f.owner);rs_local_domain_persistence_metrics fence{};W377(!f.owner.checkpoint(blocked,io.budgets(f.memory.scratch),io.io,t::persistence(),fence,e)&&!fence.published&&::access(blocked,F_OK)!=0);canonical(open,t::inspect(f.owner));
  W377(f.owner.discard_prepared_refinement(m,e)&&!m.open&&m.summary.last.discarded);t::run_current(f);const auto done=t::inspect(f.owner);const auto history=t::prepared(f.owner).summary;
  W377(done.score==10&&done.ua==3&&history.attempts==2&&history.finished==1&&history.discards==1&&history.adoptions==1&&history.last.published&&history.last.adopted&&history.last.before_total==17&&history.last.after_total==10);
  t::save377(f.owner,closed,f.memory,io);w::bytes bytes{};const auto l=load_layout377(closed,bytes);const auto saved=t::inspect(f.owner);const auto saved_basis=t::basis(f.owner);inspect_policy(f.owner,l);
  W377(l.tag==2&&l.version==3&&w::e(l,1)==3&&w::e(l,36)==2&&w::r(l,1)==3&&w::matches(l,history)&&w::h(l,10)==saved.allowances.work_limit&&w::h(l,11)==saved.allowances.work_spent&&w::h(l,12)==saved.allowances.persistence_limit&&w::h(l,13)==saved.allowances.persistence_spent);
  W377(!w::e(l,9)&&!w::e(l,10)&&w::e(l,7)==41&&w::e(l,8)==41&&!w::r(l,27)&&w::r(l,3)==add(history.candidates_scored,history.seed_evaluations));
  W377(!w::r(l,80)&&!w::r(l,81)&&!w::r(l,82)&&!w::r(l,83)&&!w::r(l,84)&&l.sections[5].size==168*8);
  f.owner.reset();W377(f.memory.empty());uint64_t extra{};rs_local_domain_persistence_metrics restored{};auto wider=t::persistence(w::legacy_ceiling);wider.max_bytes*=2;wider.max_record_bytes*=2;
  W377(f.owner.restore(closed,f.memory.budgets(),f.memory.output(),io.budgets(f.memory.scratch),io.io,wider,extra,restored,e)&&restored.restored&&extra==restored.work&&extra>0);
  auto expected=saved;expected.allowances.persistence_spent=add(saved.allowances.persistence_spent,extra);canonical(expected,t::inspect(f.owner));W377(t::basis(f.owner).generation!=saved_basis.generation);
  const auto closed_state=t::prepared(f.owner);W377(!closed_state.open&&!closed_state.work&&!closed_state.starts&&!closed_state.retained&&!closed_state.node_class_cells&&!closed_state.edge_class_cells&&w::matches(l,closed_state.summary));
  const auto verified=t::verify(f.owner);W377(verified.total==10&&verified.ua==3);rs_local_domain_persistence_metrics saved_again{};W377(f.owner.checkpoint(resaved,io.budgets(f.memory.scratch),io.io,wider,saved_again,e)&&saved_again.completed&&saved_again.published&&io.empty());w::bytes again{};const auto held=load_layout377(resaved,again);
  W377(held.tag==2&&w::h(held,10)==w::h(l,10)&&w::h(held,12)==w::h(l,12)&&w::h(held,14)<=w::h(l,14)&&w::h(held,47)==w::h(l,47)&&w::h(held,48)==w::h(l,48)&&w::e(held,28)==w::e(l,28)&&w::h(held,11)==w::h(l,11)&&w::h(held,13)>w::h(l,13)&&w::matches(held,history));
  paid_failed_import(closed,l,saved,restored.work);
  // Carry only already paid costs into a newly declared experiment. Old trial,
  // locus, query and prepared histories do not migrate with the whole carrier.
  {t::roles roles{};t::io_roles fresh_io{};rs_local_domain owner{};const auto paid=t::inspect(f.owner);const auto* whole=f.owner.carrier_view(e);W377(whole);
    rs_local_domain_metrics initialized{};W377(t::initialize_new(owner,*whole,f.source,roles,97,{w::large_ceiling,paid.allowances.work_spent,w::large_ceiling,paid.allowances.persistence_spent},initialized,e));cold_history(owner,97);
    const auto new_state=t::inspect(owner);W377(new_state.allowances.work_limit==w::large_ceiling&&new_state.allowances.persistence_limit==w::large_ceiling&&new_state.allowances.work_spent>=paid.allowances.work_spent&&new_state.allowances.persistence_spent>=paid.allowances.persistence_spent&&new_state.score==10&&new_state.ua==3);
    // The source owner's wrapper retires here. Its external providers remain
    // alive until the new owner's last retained view has also retired.
    f.owner.reset();const auto independent=t::verify(owner);W377(independent.total==10&&independent.ua==3);
    const auto fresh_trials=known_cold_trials(owner);rs_local_domain_persistence_metrics fresh_checkpoint{};
    W377(owner.checkpoint(fresh,fresh_io.budgets(roles.scratch),fresh_io.io,t::persistence(),fresh_checkpoint,e)&&fresh_checkpoint.completed&&fresh_checkpoint.published&&fresh_io.empty());
    const auto fresh_saved=t::inspect(owner);cold_checkpoint_accounting(new_state,fresh_saved,fresh_checkpoint);same_trials(fresh_trials,known_cold_trials(owner));
    w::bytes fresh_bytes{};const auto new_wire=load_layout377(fresh,fresh_bytes);W377(new_wire.version==3&&new_wire.tag==2&&w::r(new_wire,1)==2&&w::r(new_wire,2)==1&&!w::r(new_wire,3)&&!w::r(new_wire,102)&&new_wire.sections[5].size==101*8&&w::e(new_wire,7)==97&&w::e(new_wire,8)==97&&w::h(new_wire,10)==w::large_ceiling&&w::h(new_wire,12)==w::large_ceiling&&w::h(new_wire,13)==fresh_saved.allowances.persistence_spent);
    restore_large_cold(fresh,fresh_saved,fresh_trials,97);
    rs_local_prepared_metrics new_session{};W377(owner.begin_prepared_refinement(t::basis(owner),t::port(owner,f.part),&current,1,t::limits(),new_session,e)&&new_session.open&&!new_session.seed_evaluations&&!new_session.candidates_scored);W377(owner.discard_prepared_refinement(new_session,e)&&new_session.summary.attempts==1&&new_session.summary.discards==1);
    owner.reset();W377(roles.empty()&&fresh_io.empty()&&f.memory.empty());w::old::release(fresh_bytes);}
  zero_policy_readonly(directory,bytes,l,saved,history,f.part);malformed(bad,bytes,l);refused_fork(closed,l);w::old::release(again);w::old::release(bytes);w::old::release(cold_bytes);W377(io.empty()&&::unlink(cold)==0&&::unlink(closed)==0&&::unlink(resaved)==0&&::unlink(fresh)==0);
}
// Independently frame the public OLD outer2 representation of this exact
// canonical cold state. This is a constructed compatibility control, never a
// historical producer image. No scientific/profile/allowance cell is retagged.
// Removing an actually nonempty refinement/prepared history is forbidden.
void constructed_outer2(const w::bytes& original,const w::layout& l,w::bytes& out){
  W377(l.valid&&l.version==3&&l.tag==1&&l.header_cells==48&&l.section_count==6&&l.refinement_cells==101&&
      w::r(l,1)==2&&w::r(l,2)==1&&!w::r(l,3)&&w::old::zero(l.refinement+3,98)&&l.sections[5].size==101*8);
  const auto rich=l.sections[5].size;W377(original.count>=8+rich+24);out.count=original.count-8-rich;
  out.data=static_cast<uint8_t*>(::malloc(out.count));W377(out.data);::memcpy(out.data,"L3LOCA2\0",8);
  unsigned next{};for(unsigned old=0;old<48;++old)if(old!=36){auto value=l.header[old];if(old==0)value=2;if(old==2)value=5;W377(w::old::set(out,8+8*next++,value));}W377(next==47);
  const auto count=l.sections[5].offset-l.sections[0].offset;::memcpy(out.data+8+47*8,original.data+l.sections[0].offset,count);
  W377(w::seal(out));const auto framed=w::parse(out,1,4,4);
  W377(framed.valid&&framed.version==2&&framed.tag==l.tag&&framed.section_count==5&&w::e(framed,1)==w::e(l,1));
  for(unsigned section=0;section<5;++section)W377(framed.sections[section].size==l.sections[section].size&&
      !::memcmp(out.data+framed.sections[section].offset,original.data+l.sections[section].offset,l.sections[section].size));
}
void constructed_outer1(const w::bytes& original,const w::layout& l,w::bytes& out){W377(l.version==2&&l.section_count==5);const auto query=l.sections[4].size;out.count=original.count-8-query;out.data=static_cast<uint8_t*>(::malloc(out.count));W377(out.data);::memcpy(out.data,"L3LOCA1\0",8);
  for(unsigned old=0,next=0;old<47;++old)if(old!=35){auto value=l.header[old];if(old==0)value=1;if(old==2)value=4;W377(w::old::set(out,8+8*next++,value));}
  const auto count=l.sections[4].offset-l.sections[0].offset;::memcpy(out.data+8+46*8,original.data+l.sections[0].offset,count);W377(w::seal(out)&&w::parse(out,1,4,4).valid);
}
void legacy_tags(const char* directory){
  char original[1024]{},old2[1024]{},old[1024]{},restored[1024]{},completed[1024]{},bad[1024]{};
  path(original,directory,"legacy-known-cold-outer3.bin");path(old2,directory,"CONSTRUCTED-legacy-tag1-outer2.bin");path(old,directory,"CONSTRUCTED-legacy-tag1-outer1.bin");path(restored,directory,"legacy-import-resaved.bin");path(completed,directory,"legacy-tag1-prepared-outer3.bin");path(bad,directory,"legacy-cross-tag-rejected.bin");
  legacy::fixture f{};f.retire();cold_history(f.owner,83);const auto before=t::inspect(f.owner);const auto cold_trials=known_cold_trials(f.owner);legacy::io_roles io{};rs_local_domain_persistence_metrics cold_saved_report{};error cold_error{};
  W377(f.owner.checkpoint(original,io.budgets(f.memory.scratch),io.io,legacy::persistence(),cold_saved_report,cold_error)&&cold_saved_report.completed&&cold_saved_report.published&&io.empty());
  const auto cold_saved=t::inspect(f.owner);cold_checkpoint_accounting(before,cold_saved,cold_saved_report);same_trials(cold_trials,known_cold_trials(f.owner));
  w::bytes bytes{};W377(w::old::read(original,bytes));const auto l=w::parse(bytes,1,4,4);
  W377(l.valid&&l.version==3&&l.tag==1&&w::e(l,1)==1&&w::r(l,1)==2&&w::r(l,2)==1&&!w::r(l,3)&&l.sections[5].size==101*8&&
      w::h(l,10)<=w::legacy_ceiling&&w::h(l,12)<=w::legacy_ceiling&&w::h(l,11)==cold_saved.allowances.work_spent&&w::h(l,13)==cold_saved.allowances.persistence_spent);
  w::bytes v2{},v1{};constructed_outer2(bytes,l,v2);const auto old2_layout=w::parse(v2,1,4,4);W377(w::old::write(old2,v2));constructed_outer1(v2,old2_layout,v1);W377(w::old::write(old,v1));
  const char* inputs[]{original,old2,old};
  for(unsigned version=0;version<3;++version){const bool known=version==0;t::roles roles{};t::io_roles load{};rs_local_domain owner{};uint64_t extra{};error e{};rs_local_domain_persistence_metrics m{};
    W377(owner.restore(inputs[version],roles.budgets(),roles.output(),load.budgets(roles.scratch),load.io,legacy::persistence(),extra,m,e)&&m.restored&&extra==m.work&&extra);
    auto expected=cold_saved;expected.allowances.persistence_spent=add(cold_saved.allowances.persistence_spent,extra);canonical(expected,t::inspect(owner));cold_history(owner,83);
    if(known)same_trials(cold_trials,known_cold_trials(owner));else unknown_trials(owner);
    const auto truth=legacy::old::verify(*owner.carrier_view(e),f.observations,f.part);W377(truth.total==t::inspect(owner).score&&truth.ua==t::inspect(owner).ua);
    const auto imported=t::inspect(owner);rs_local_domain_persistence_metrics resaved_report{};
    W377(owner.checkpoint(restored,load.budgets(roles.scratch),load.io,t::persistence(),resaved_report,e)&&resaved_report.completed&&resaved_report.published&&load.empty());
    const auto paid=t::inspect(owner);cold_checkpoint_accounting(imported,paid,resaved_report);
    if(known)same_trials(cold_trials,known_cold_trials(owner));else unknown_trials(owner);
    w::bytes b{};W377(w::old::read(restored,b));const auto after=w::parse(b,1,4,4);
    W377(after.valid&&after.version==(known?3:2)&&after.tag==1&&w::e(after,1)==1&&w::h(after,10)==w::h(l,10)&&w::h(after,12)==w::h(l,12)&&w::h(after,11)==paid.allowances.work_spent&&w::h(after,13)==paid.allowances.persistence_spent);
    if(known)W377(w::r(after,1)==2&&w::r(after,2)==1&&!w::r(after,3)&&after.sections[5].size==101*8);
    owner.reset();W377(roles.empty()&&load.empty()&&::unlink(restored)==0);w::old::release(b);}
  for(unsigned field=0;field<3;++field){w::bytes b{};W377(w::old::clone(v2,b));W377(w::set_h(b,old2_layout,field==0?2:field==1?10:12,field==0?2:w::legacy_ceiling+1));if(field)W377(w::set_e(b,old2_layout,field==1?3:5,w::legacy_ceiling+1));W377(w::seal(b)&&!w::parse(b,1,4,4).valid);reject(bad,b);w::old::release(b);}
  const rs_local_prepared_start current{};legacy::begin(f,&current,1);legacy::discard(f);legacy::checkpoint(f,completed,io);w::bytes b{};W377(w::old::read(completed,b));const auto v3=w::parse(b,1,4,4);W377(v3.valid&&v3.version==3&&v3.tag==1&&w::e(v3,1)==1&&w::r(v3,1)==3);
  W377(w::set_h(b,v3,2,2)&&w::seal(b)&&!w::parse(b,1,4,4).valid);reject(bad,b);w::old::release(b);w::old::release(v1);w::old::release(v2);w::old::release(bytes);W377(io.empty()&&::unlink(original)==0&&::unlink(old2)==0&&::unlink(old)==0&&::unlink(completed)==0);
}
}
int main(int argc,char** argv){W377(argc==2);phase="large-kind2-cold-completed-held-cost-roundtrip";large_roundtrip(argv[1]);phase="legacy-tags-unchanged-and-cross-profile-private-refusal";legacy_tags(argv[1]);::printf("App377 ORIGINAL wire PASS refused=%llu exact303tips_nested101 carried_costs_not_history known0_rich_cold typed_trials constructed_outer1_outer2_not_historical_producer\n",(unsigned long long)refused);}
