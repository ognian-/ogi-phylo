#include "fixture.hpp"
#include "wire.hpp"
namespace t=app378;namespace w=continued378_wire;using namespace ogi_phylo;
namespace {
const char* phase="setup";uint64_t rejected{};
[[noreturn]] void fail(const char* s,int line){::fprintf(stderr,"App378 ORIGINAL wire:%d %s phase=%s\n",line,s,phase);::abort();}
#define W378(x) do{if(!(x))fail(#x,__LINE__);}while(false)
uint64_t add(uint64_t a,uint64_t b){uint64_t n{};W378(w::old::add64(a,b,n));return n;}
void path(char(&out)[1024],const char* directory,const char* name){const auto n=::snprintf(out,sizeof out,"%s/%s",directory,name);W378(n>0&&size_t(n)<sizeof out&&::access(out,F_OK)!=0);}
w::layout read378(const char* file,w::bytes& b){W378(w::old::read(file,b));const auto l=w::parse(b);W378(l.valid);return l;}
rs_local_continuation_metrics continuation(const rs_local_domain& d){rs_local_continuation_metrics m{};error e{};W378(d.inspect_continuation(m,e));return m;}
void policy(const rs_local_domain& d,const w::layout& l){rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};error e{};W378(d.inspect_policy(p,g,e));W378(p.experiment==rs_locus_experiment_kind::continued_large&&p.search.local.max_trials==w::v(l,173)&&p.search.local.cut_batch==w::e(l,37));}
void closed_state(const rs_local_domain& d){const auto m=t::prepared(d);W378(!m.open&&!m.work&&!m.starts&&!m.candidates_scored&&!m.seed_evaluations&&!m.node_class_cells&&!m.edge_class_cells);}
void same_bank(const w::bytes& a,const w::layout& x,const w::bytes& b,const w::layout& z){for(unsigned i=197;i<307;++i)W378(w::v(x,i)==w::v(z,i));const auto an=x.prefix.sections[5].offset+x.prefix.sections[5].size-x.held_end,bn=z.prefix.sections[5].offset+z.prefix.sections[5].size-z.held_end;W378(an==bn&&!::memcmp(a.data+x.held_end,b.data+z.held_end,an));}
// This controlled publication has exactly one CURRENT start. Its own saved
// incumbent is the freshly adopted current local tree. Historical scores are
// compared with independent whole scoring here, never used as score authority.
void one_current_bank(const rs_local_domain& d,const w::bytes& b,const w::layout& l,const t::members& part){const auto m=t::prepared(d);W378(m.terminal_count==1&&m.terminal_attempt==m.summary.last.ordinal&&m.summary.last.published&&m.summary.last.adopted&&w::matches(l,m));
  const auto truth=t::verify(d);W378(truth.total==10&&truth.ua==3&&m.terminal[0].total==truth.total&&m.terminal[0].ua==truth.ua);error e{};const auto* whole=d.carrier_view(e);W378(whole);const auto key=t::local_key(t::snapshot(*whole));const auto& row=l.terminal[0];W378(row.count==part.size()&&row.words==key.count);
  for(size_t i=0;i<part.size();++i)W378(w::old::u64(b,row.members+8*i)==part[i]);for(size_t i=0;i<key.count;++i)W378(w::old::u64(b,row.key+8*i)==key.words[i]);
}
void reject(const char* file,const w::bytes& b){W378(w::old::write(file,b));t::roles memory{};t::io_roles io{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics m{};error e{};
  W378(!d.restore(file,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(),extra,m,e)&&!m.published&&!m.restored&&extra==m.work);error absent{};W378(!d.carrier_view(absent)&&memory.empty()&&io.empty());d.reset();W378(memory.empty()&&io.empty()&&::unlink(file)==0);++rejected;
}
void corruptions(const char* file,const w::bytes& original,const w::layout& l){struct change{unsigned area,index;uint64_t value;};const change cases[]{
    {0,2,2},{0,2,4},{1,1,3},{1,36,2},{2,0,3},{1,25,w::v(l,173)-1},{2,1,0},{2,2,add(w::v(l,173),1)},{2,2,UINT64_MAX},{2,3,1},
    {2,168,0},{2,168,2},{2,170,0},{2,171,add(w::v(l,172),1)},{2,173,w::new_joint+1},{2,173,w::v(l,172)},{2,174,UINT64_MAX},{2,175,w::v(l,174)},{2,176,12},
    {2,177,1},{2,179,add(w::v(l,178),1)},{2,180,2},{2,181,1},{2,197,0},{2,200,2},{2,201,9},{2,202,2},
    {2,203,8},{2,210,UINT64_MAX},{2,211,UINT64_MAX},{2,213,add(w::v(l,212),1)},{2,214,7},{2,215,11},{2,216,1},
    {0,10,w::closed::large_ceiling+1},{0,13,add(w::h(l,12),1)},{0,37,add(w::h(l,37),8)}};
  for(const auto& c:cases){w::bytes b{};W378(w::old::clone(original,b));const bool changed=c.area==0?w::set_h(b,l,c.index,c.value):c.area==1?w::set_e(b,l,c.index,c.value):w::set(b,l,c.index,c.value);W378(changed&&w::seal(b)&&!w::parse(b).valid);reject(file,b);w::old::release(b);}
  for(unsigned which=0;which<6;++which){w::bytes b{};W378(w::old::clone(original,b));if(which==0)--b.count;if(which==1)b.data[l.prefix.sections[5].offset+23]^=1;
    if(which==2){auto* p=static_cast<uint8_t*>(::realloc(b.data,b.count+1));W378(p);b.data=p;b.data[b.count++]=0x46;}if(which==3)W378(w::old::set(b,l.prefix.body,l.prefix.body+8));
    if(which==4)W378(w::old::set(b,l.terminal[0].key,2)&&w::seal(b));if(which==5)W378(l.terminal[0].count>1&&w::old::set(b,l.terminal[0].members+8,w::old::u64(b,l.terminal[0].members))&&w::seal(b));
    W378(!w::parse(b).valid);reject(file,b);w::old::release(b);}
}
void failed_prefix(const char* file,const w::layout& l,const rs_local_domain_metrics& saved,uint64_t ordinary_work){t::roles memory{};t::io_roles io{};rs_local_domain d{};uint64_t extra{};bool positive{};error e{};
  for(uint64_t fraction=1;fraction<=7&&!positive;++fraction){const auto cap=ordinary_work/8*fraction+(ordinary_work%8*fraction)/8;if(!cap)continue;const auto before=extra;rs_local_domain_persistence_metrics m{};const bool ok=d.restore(file,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(cap),extra,m,e);W378(extra==add(before,m.work)&&m.work<=cap);
    if(!ok){W378(!m.published&&!m.restored&&memory.empty()&&io.empty());positive=m.work>0;}d.reset();W378(memory.empty()&&io.empty());}
  W378(positive);const auto before=extra;rs_local_domain_persistence_metrics m{};W378(d.restore(file,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(),extra,m,e)&&m.restored&&extra==add(before,m.work));t::same_domain(saved,t::inspect(d),0,extra);policy(d,l);closed_state(d);W378(w::matches(l,t::prepared(d))&&w::matches(l,continuation(d).admission));const auto truth=t::verify(d);W378(truth.total==10&&truth.ua==3);d.reset();W378(memory.empty()&&io.empty());
}
void continued_fork_refusal378(const char* file,const w::layout& l){t::roles memory{};t::io_roles io{};rs_local_domain child{};uint64_t extra{};rs_local_fork_metrics m{};error e{};rs_local_fork_request request{};
  request.added_work=1;request.inherited_actual_trials=add(add(w::v(l,2),w::v(l,35)),w::v(l,90));
  W378(!child.fork_checkpoint(file,request,memory.budgets(),memory.output(),io.budgets(memory.scratch),io.io,t::persistence(),extra,m,e)&&!m.published);error absent{};W378(!child.carrier_view(absent)&&memory.empty()&&io.empty());
  const auto paid=extra;child.reset();W378(extra==paid&&memory.empty()&&io.empty());::printf("App378 ORIGINAL continued-fork refused EXTRA_P=%llu\n",(unsigned long long)extra);++rejected;
}
void restart_after_restore(t::fixture& f,const char* file,const w::bytes& bank_bytes,const w::layout& bank){const auto saved_bank=t::prepared(f.owner);const auto admitted=continuation(f.owner).admission;
  rs_local_prepared_start terminal{};terminal.kind=rs_local_refinement_seed_kind::prepared_terminal;terminal.terminal_attempt=saved_bank.terminal_attempt;terminal.terminal_index=0;error e{};
  // A valid historical 101-member certificate cannot authorize the current
  // existing 301-member primary port. Diagnostic costs may still be charged.
  const auto wrong_before=t::inspect(f.owner);const auto wrong_tree=t::snapshot(*f.owner.carrier_view(e));rs_local_prepared_metrics wrong{};
  W378(!f.owner.begin_prepared_refinement(t::basis(f.owner),t::port(f.owner,f.primary),&terminal,1,t::limits(1,0,16,rs_local_prepared_spr_policy::best_complete),wrong,e)&&!wrong.open&&!wrong.published&&!wrong.adopted&&!wrong.candidates_scored&&!wrong.seed_evaluations);
  const auto wrong_after=t::inspect(f.owner);W378(wrong_after.allowances.work_spent>=wrong_before.allowances.work_spent&&wrong_after.allowances.work_spent<=wrong_after.allowances.work_limit);t::same_domain(wrong_before,wrong_after,wrong_after.allowances.work_spent-wrong_before.allowances.work_spent);const auto held=t::prepared(f.owner);
  W378(!held.open&&held.terminal_attempt==saved_bank.terminal_attempt&&held.terminal_part==saved_bank.terminal_part&&held.terminal_count==saved_bank.terminal_count&&held.summary.candidates_scored==saved_bank.summary.candidates_scored&&held.summary.seed_evaluations==saved_bank.summary.seed_evaluations);
  for(unsigned i=0;i<8;++i){const auto& x=saved_bank.terminal[i];const auto& z=held.terminal[i];W378(x.declaration==z.declaration&&x.seed_identity==z.seed_identity&&x.generator_seed==z.generator_seed&&x.generator_depth==z.generator_depth&&x.generator_next_rng==z.generator_next_rng&&x.generator_draws==z.generator_draws&&x.generator_edits==z.generator_edits&&x.members==z.members&&x.key_words==z.key_words&&x.total==z.total&&x.ua==z.ua&&x.seed_kind==z.seed_kind&&x.stop==z.stop);}
  const auto unchanged=t::snapshot(*f.owner.carrier_view(e));W378(wrong_tree.root==unchanged.root&&wrong_tree.nodes.size()==unchanged.nodes.size());for(size_t i=0;i<wrong_tree.nodes.size();++i)W378(wrong_tree.nodes[i].leaf==unchanged.nodes[i].leaf&&wrong_tree.nodes[i].left==unchanged.nodes[i].left&&wrong_tree.nodes[i].right==unchanged.nodes[i].right);
  const auto before=t::inspect(f.owner);const auto truth=t::verify(f.owner);const auto b=t::basis(f.owner);rs_local_prepared_metrics m{};
  W378(f.owner.begin_prepared_refinement(b,t::port(f.owner,f.part),&terminal,1,t::limits(1,0,16,rs_local_prepared_spr_policy::best_complete),m,e)&&m.open&&!m.seed_evaluations&&!m.candidates_scored);
  W378(f.owner.advance_prepared_refinement(b,1,t::calls(),m,e)!=rs_local_refinement_outcome::unavailable&&m.open&&m.seed_evaluations==1&&m.start[0].seed_ready&&m.start[0].seed_kind==rs_local_refinement_seed_kind::prepared_terminal&&!m.start[0].generator_draws&&!m.start[0].generator_edits);
  W378(m.start[0].seed_total==truth.total&&m.start[0].seed_ua==truth.ua);W378(f.owner.discard_prepared_refinement(m,e)&&!m.open&&!m.published&&!m.adopted);t::same_domain(before,t::inspect(f.owner),m.work);W378(t::prepared(f.owner).terminal_attempt==saved_bank.terminal_attempt&&w::matches(bank,continuation(f.owner).admission));
  t::io_roles io{};t::save378(f.owner,file,f.memory,io);w::bytes bytes{};const auto l=read378(file,bytes);same_bank(bank_bytes,bank,bytes,l);W378(w::matches(l,t::prepared(f.owner))&&w::matches(l,admitted)&&w::v(l,181)==terminal.terminal_attempt&&!w::v(l,182)&&w::v(l,144)==6&&w::v(l,180)==0&&w::v(l,202)==1&&w::v(l,2)==add(w::v(bank,2),add(m.candidates_scored,m.seed_evaluations)));
  const auto saved=t::inspect(f.owner);t::roles memory{};t::io_roles imported_io{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics restored{};W378(d.restore(file,memory.budgets(),memory.output(),imported_io.budgets(memory.scratch),imported_io.io,t::persistence(),extra,restored,e)&&restored.restored&&extra==restored.work);t::same_domain(saved,t::inspect(d),0,extra);W378(w::matches(l,t::prepared(d))&&w::matches(l,continuation(d).admission));policy(d,l);closed_state(d);t::verify(d);d.reset();W378(memory.empty()&&imported_io.empty()&&io.empty());w::old::release(bytes);
}
void continued_roundtrip(const char* directory){char old[1024]{},admitted_file[1024]{},published_file[1024]{},restart_file[1024]{},bad[1024]{};path(old,directory,"kind2-before-admission.bin");path(admitted_file,directory,"continued-immediate307.bin");path(published_file,directory,"continued-terminal-bank.bin");path(restart_file,directory,"continued-terminal-restart-discard.bin");path(bad,directory,"continued-invalid.bin");
  t::fixture f{};f.retire();t::io_roles io{};t::save378(f.owner,old,f.memory,io);w::bytes old_bytes{};const auto old_wire=read378(old,old_bytes);W378(old_wire.prefix.tag==2&&w::v(old_wire,0)==2&&!w::e(old_wire,25));
  const auto grant=t::grant(f);t::save378(f.owner,admitted_file,f.memory,io);w::bytes admitted_bytes{};const auto immediate=read378(admitted_file,admitted_bytes);W378(immediate.prefix.tag==3&&w::e(immediate,1)==4&&w::e(immediate,36)==3&&w::v(immediate,0)==4&&immediate.prefix.sections[5].size==307*8&&!w::v(immediate,201)&&w::matches(immediate,t::prepared(f.owner))&&w::matches(immediate,grant.admission));policy(f.owner,immediate);
  for(unsigned i=1;i<101;++i)W378(w::v(old_wire,i)==w::v(immediate,i));const auto publication=t::run_current(f);const auto public_bank=t::prepared(f.owner);W378(publication.summary.last.spr_policy==rs_local_prepared_spr_policy::first_improving_cut&&public_bank.terminal_count==1&&public_bank.summary.spr_improving_prefixes>0);
  t::save378(f.owner,published_file,f.memory,io);w::bytes bytes{};const auto l=read378(published_file,bytes);const auto saved=t::inspect(f.owner);W378(w::matches(l,public_bank)&&w::matches(l,grant.admission)&&w::v(l,178)>0&&w::v(l,2)==add(public_bank.summary.candidates_scored,public_bank.summary.seed_evaluations)&&!w::e(l,9)&&!w::e(l,10));one_current_bank(f.owner,bytes,l,f.part);
  const auto old_basis=t::basis(f.owner);f.owner.reset();W378(f.memory.empty());uint64_t extra{};rs_local_domain_persistence_metrics restored{};error e{};auto wider=t::persistence(w::closed::legacy_ceiling);wider.max_bytes*=2;wider.max_record_bytes*=2;
  W378(f.owner.restore(published_file,f.memory.budgets(),f.memory.output(),io.budgets(f.memory.scratch),io.io,wider,extra,restored,e)&&restored.restored&&extra==restored.work);t::same_domain(saved,t::inspect(f.owner),0,extra);W378(t::basis(f.owner).generation!=old_basis.generation);closed_state(f.owner);policy(f.owner,l);W378(w::matches(l,continuation(f.owner).admission));one_current_bank(f.owner,bytes,l,f.part);
  failed_prefix(published_file,l,saved,restored.work);restart_after_restore(f,restart_file,bytes,l);continued_fork_refusal378(published_file,l);corruptions(bad,bytes,l);w::old::release(bytes);w::old::release(admitted_bytes);w::old::release(old_bytes);W378(io.empty()&&::unlink(old)==0&&::unlink(admitted_file)==0&&::unlink(published_file)==0&&::unlink(restart_file)==0);
}
void old_kind2_control(const char* directory){char file[1024]{},bad[1024]{};path(file,directory,"old-kind2-prepared-payload3.bin");path(bad,directory,"old-kind2-mixed-continuation.bin");t::fixture f{w::old_joint};f.retire();const rs_local_prepared_start current{};t::begin(f,&current,1,t::limits(1,0,16,rs_local_prepared_spr_policy::best_complete));t::discard(f);t::io_roles io{};t::save378(f.owner,file,f.memory,io);w::bytes bytes{};const auto l=read378(file,bytes);W378(l.prefix.tag==2&&w::e(l,1)==3&&w::e(l,36)==2&&w::v(l,0)==3&&w::matches(l,t::prepared(f.owner)));
  t::roles memory{};t::io_roles load{};rs_local_domain d{};uint64_t extra{};rs_local_domain_persistence_metrics m{};error e{};W378(d.restore(file,memory.budgets(),memory.output(),load.budgets(memory.scratch),load.io,t::persistence(),extra,m,e)&&m.restored);W378(w::matches(l,t::prepared(d)));closed_state(d);const auto truth=t::verify(d);W378(truth.total==17&&truth.ua==3);d.reset();W378(memory.empty()&&load.empty());
  W378(w::set_h(bytes,l,2,3)&&w::seal(bytes)&&!w::parse(bytes).valid);reject(bad,bytes);w::old::release(bytes);W378(io.empty()&&::unlink(file)==0);
}
}
int main(int argc,char** argv){W378(argc==2);phase="continued307-admission-terminal-tail-restart-and-private-import";continued_roundtrip(argv[1]);phase="old-kind2-payload2-and3-held-profile-control";old_kind2_control(argv[1]);::printf("App378 ORIGINAL wire PASS rejected=%llu terminal_restart_is_new_descent_no_cursor_refill\n",(unsigned long long)rejected);}
