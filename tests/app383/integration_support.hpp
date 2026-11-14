#pragma once
// App383 ORIGINAL integration transport; own literal and public SDK only.
#include "fixture.hpp"
namespace app383_integration {
namespace t=app383;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
struct roles {
 memory_budget controller{64*t::mib},domain{64*t::mib},observations{64*t::mib},context{64*t::mib},local{64*t::mib},scratch{64*t::mib},primary{64*t::mib},alternate{64*t::mib};
 rs_local_domain_budgets budgets(){return {&controller,&domain,&observations,&context,&local,&scratch,&primary,&alternate};}
 load_options output(){return {.memory=&primary,.max_nodes=10000,.max_edges=40000};}
 bool empty()const{return !controller.current()&&!domain.current()&&!observations.current()&&!context.current()&&!local.current()&&!scratch.current()&&!primary.current()&&!alternate.current();}
};
struct io_roles {memory_budget writer{uint64_t{1}<<30},raw{64*t::mib},fold{64*t::mib},io{64*t::mib};rs_checkpoint_budgets budgets(memory_budget& query){return {&writer,&raw,&fold,&query};}bool empty()const{return !writer.current()&&!raw.current()&&!fold.current()&&!io.current();}};
inline rs_locus_trajectory_limits policy(){rs_locus_trajectory_limits p{};error e{};A383(rs_large_locus_policy(1,t::calls(),p,e));p.experiment=rs_locus_experiment_kind::scaffold;return p;}
inline rs_chart_session_limits query_limits(){rs_chart_session_limits p{};p.family.kernel=t::calls();return p;}
inline rs_local_domain_metrics inspect(const rs_local_domain& d){rs_local_domain_metrics m{};error e{};A383(d.inspect(m,e));return m;}
inline rs_local_domain_metrics inspect(workspace& w,rs_local_domain_handle h){resident_rs_local_domain_report r{};error e{};A383(w.inspect_rs_local_domain(h,r,e));return r.domain;}
inline rs_local_query_basis basis(const rs_local_domain& d){rs_local_query_basis b{};error e{};A383(d.query_basis(b,e));return b;}
inline void same(const rs_local_domain_metrics&,const rs_local_domain_metrics&);
inline void same(const rs_local_trial_accounting& a,const rs_local_trial_accounting& b){A383(a.acquisition_trials==b.acquisition_trials&&a.refinement_candidates==b.refinement_candidates&&a.refinement_seed_evaluations==b.refinement_seed_evaluations&&a.joint_trials==b.joint_trials&&a.joint_ceiling==b.joint_ceiling);}
inline uint64_t complete_objectives(const t::manual& independent){return independent.count+1+uint64_t(independent.minimum<independent.scores[0].total);}
inline rs_local_trial_accounting trials(const rs_local_domain& owner,uint64_t expected,roles* providers=nullptr){const auto before=app383_integration::inspect(owner);memory_budget* budgets[8]{};uint64_t allocations[8]{},copies[8]{},current[8]{};if(providers){const auto b=providers->budgets();memory_budget* values[]{b.controller,b.domain,b.observations,b.context,b.local_owner,b.scratch,b.primary,b.alternate};for(unsigned n=0;n<8;++n){budgets[n]=values[n];allocations[n]=values[n]->allocation_count();copies[n]=values[n]->tracked_copy_bytes();current[n]=values[n]->current();}}error e{};rs_local_trial_accounting out{};for(unsigned n=0;n<64;++n)A383(owner.inspect_trials(out,e));rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};A383(owner.inspect_policy(p,g,e));A383(out.acquisition_trials==expected&&!out.refinement_candidates&&!out.refinement_seed_evaluations&&out.joint_trials==expected&&out.joint_ceiling==p.search.local.max_trials);app383_integration::same(before,app383_integration::inspect(owner));if(providers)for(unsigned n=0;n<8;++n)A383(budgets[n]->allocation_count()==allocations[n]&&budgets[n]->tracked_copy_bytes()==copies[n]&&budgets[n]->current()==current[n]);return out;}
inline rs_local_trial_accounting trials(workspace& w,rs_local_domain_handle h,uint64_t expected){error e{};resident_rs_local_domain_report before{},after{};A383(w.inspect_rs_local_domain(h,before,e));rs_local_trial_accounting out{};for(unsigned n=0;n<64;++n)A383(w.inspect_rs_local_domain_trials(h,out,e));A383(w.inspect_rs_local_domain(h,after,e));app383_integration::same(before.domain,after.domain);for(unsigned n=0;n<8;++n)A383(before.budgets[n].allocations==after.budgets[n].allocations&&before.budgets[n].tracked_copy_bytes==after.budgets[n].tracked_copy_bytes&&before.budgets[n].current_bytes==after.budgets[n].current_bytes);rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};A383(w.inspect_rs_local_domain_policy(h,p,g,e));A383(out.acquisition_trials==expected&&!out.refinement_candidates&&!out.refinement_seed_evaluations&&out.joint_trials==expected&&out.joint_ceiling==p.search.local.max_trials);return out;}
// PRIMARY is a genuine frozen source atom, independent of ordinary acquisition size.
inline uint64_t primary(const t::literal& original,const rs_fold& source){
 unsigned selected{};size_t largest{};
 for(unsigned a=0;a<original.input.atoms;++a){const auto members=t::leaf_members(original.whole,original.atoms[a]);if(members.count<=1300&&members.count>largest){largest=members.count;selected=a;}}
 A383(largest>=2);return t::cut(source,t::leaf_members(original.whole,original.atoms[selected]));
}
struct coordinates {
 uint64_t envelope{},primary{},atoms[t::max_atoms]{},old_required[t::max_atoms]{},required[3]{};
 t::members genuine[3]{};size_t atom_count{},old_count{},required_count{};
 coordinates(const t::literal& original,const rs_fold& source){
  envelope=t::cut(source,original.part);primary=app383_integration::primary(original,source);atom_count=original.input.atoms;
  for(unsigned a=0;a<atom_count;++a)atoms[a]=t::cut(source,t::leaf_members(original.whole,original.atoms[atom_count-1-a]));
  for(unsigned n=original.small.atoms;n<original.small.count;++n)if(int(n)!=original.small.root)old_required[old_count++]=t::cut(source,t::skeleton_members(original,original.small,int(n)));
  old_required[old_count++]=primary;A383(old_count<=t::max_atoms);
  const int protected_ids[]{original.protected_outer,original.protected_inner};for(const auto id:protected_ids)if(id>=0){genuine[required_count]=t::skeleton_members(original,original.small,id);required[required_count]=t::cut(source,genuine[required_count]);++required_count;}
  genuine[required_count]=t::leaf_members(source,primary);required[required_count++]=primary;
  A383(envelope!=source.root()&&primary!=envelope&&required_count<=3);
 }
 rs_scaffold_nni_spec spec(bool old=false)const{return {envelope,atoms,atom_count,old?old_required:required,old?old_count:required_count};}
 rs_conditional_port_spec plan()const{return {envelope,rs_conditional_port_role::mandatory};}
};
inline rs_scaffold_nni_limits limits(size_t atoms){auto out=t::limits();out.max_atoms=atoms;out.retain=2;return out;}
inline t::manual independent(const t::literal& original,const coordinates& c){return t::constrained_neighbors(original,original.small,c.genuine,c.required_count);}
inline void same(const rs_local_domain_metrics& a,const rs_local_domain_metrics& b){A383(a.ready==b.ready&&a.revision==b.revision&&a.leaves==b.leaves&&a.sites==b.sites&&a.classes==b.classes&&a.ports==b.ports&&a.partitions==b.partitions&&a.contexts==b.contexts&&a.logical_local_entries==b.logical_local_entries&&a.loci==b.loci&&a.moves==b.moves&&a.starts==b.starts&&a.adoptions==b.adoptions&&a.next_rng==b.next_rng&&a.score==b.score&&a.ua==b.ua&&a.allowances.work_limit==b.allowances.work_limit&&a.allowances.work_spent==b.allowances.work_spent&&a.allowances.persistence_limit==b.allowances.persistence_limit&&a.allowances.persistence_spent==b.allowances.persistence_spent);}
inline void profile(const rs_local_domain& owner){rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};error e{};A383(owner.inspect_policy(p,g,e)&&p.experiment==rs_locus_experiment_kind::scaffold&&p.whole.min_leaves==301&&p.whole.max_leaves==1300);}
inline void profile(workspace& w,rs_local_domain_handle owner){rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};error e{};A383(w.inspect_rs_local_domain_policy(owner,p,g,e)&&p.experiment==rs_locus_experiment_kind::scaffold&&p.whole.min_leaves==301&&p.whole.max_leaves==1300);}
inline const rs_fold& view(workspace& w,rs_fold_handle h){error e{};const auto* f=w.rs_fold_view(h,e);A383(f);return *f;}
inline t::key key(const rs_fold& f,const t::literal& original){const auto tree=t::snapshot(f);int envelope=-1;for(unsigned n=tree.leaves;n<tree.count;++n)if(t::leaf_members(tree,int(n))==original.part){A383(envelope<0);envelope=int(n);}A383(envelope>=0);return t::canonical(tree,envelope);}
inline void frozen(const rs_fold& f,const t::literal& original){const auto tree=t::snapshot(f);for(unsigned a=0;a<original.input.atoms;++a){const auto wanted=t::leaf_members(original.whole,original.atoms[a]);int found=-1;for(unsigned n=0;n<tree.count;++n)if(t::leaf_members(tree,int(n))==wanted){A383(found<0);found=int(n);}A383(found>=0&&t::equal(t::canonical(tree,found),t::canonical(original.whole,original.atoms[a])));}}
// A generous explicit fixture bound controls oracle storage; it is no API limit.
struct language_values {
 static constexpr size_t capacity=512;memory_budget storage{64*t::mib};buffer<t::key> keys{storage};t::objective scores[capacity]{};size_t count{};uint64_t word_count{},minimum{t::none};
 language_values()=default;language_values(const language_values&)=delete;language_values& operator=(const language_values&)=delete;
};
inline void language(const rs_local_domain& owner,const t::literal& original,language_values& out){
 A383(!out.count);error e{};const auto* chart=owner.language_view(e);A383(chart);rs_conditional_chart_metrics m{};
 A383(chart->inspect(m,e)&&m.owner.ports==1&&m.mandatory_ports==1&&!m.optional_ports);rs_conditional_port_metrics port{};
 A383(chart->inspect_port(0,port,e)&&port.leaves==original.part.count);
 for(size_t n=0;n<original.part.count;++n){uint64_t rank{};A383(chart->inspect_member(0,n,rank,e)&&rank==original.part[n]);}
 uint64_t words{};
 for(uint64_t p=0;p<port.partitions;++p){
  rs_conditional_partition_metrics split{};A383(chart->inspect_partition(0,p,split,e));uint64_t product{};
  A383(checked_mul(split.slot_contexts[0],split.slot_contexts[1],product)&&product&&product<=language_values::capacity-words);words+=product;
  for(uint64_t left=0;left<split.slot_contexts[0];++left)for(uint64_t right=0;right<split.slot_contexts[1];++right){
   memory_budget output{64*t::mib},scratch{64*t::mib};
   {rs_fold f{};rs_conditional_chart_choice choice{0,p,left,right};rs_conditional_chart_query_metrics displayed{};
    A383(chart->display(&choice,1,f,{.memory=&output,.max_nodes=10000,.max_edges=40000},scratch,t::calls(),displayed,e)&&displayed.completed&&displayed.verified&&out.count<language_values::capacity);
    const auto truth=t::verify(f,original);app383_integration::frozen(f,original);const auto key=app383_integration::key(f,original);bool duplicate=false;
    for(size_t n=0;n<out.count;++n)if(t::equal(out.keys[n],key)){A383(out.scores[n].total==truth.total&&out.scores[n].ua==truth.ua);duplicate=true;}
    if(!duplicate){A383(out.keys.push(key,e));out.scores[out.count++]=truth;}
    if(truth.total<out.minimum)out.minimum=truth.total;
   }A383(!output.current()&&!scratch.current());
  }
 }
 A383(port.active_words_available&&port.active_words==words&&m.active_words_available&&m.active_words==words&&out.keys.size()==out.count);out.word_count=words;
}
struct language_expectation {size_t count{};uint64_t minimum{};};
inline void same(const language_values& a,const language_values& b){A383(a.count==b.count&&a.word_count==b.word_count&&a.minimum==b.minimum);for(size_t i=0;i<a.count;++i){unsigned matches{};for(size_t j=0;j<b.count;++j)matches+=t::equal(a.keys[i],b.keys[j])&&a.scores[i].total==b.scores[j].total&&a.scores[i].ua==b.scores[j].ua;A383(matches==1);}}
inline void gates(const rs_local_scaffold_metrics& m,const t::literal& original){A383(m.attempted&&m.published&&!m.cancelled&&m.domain.ready&&m.round.completed&&m.round.work&&m.final.completed&&m.final.work&&m.round.score==m.domain.score&&m.round.ua_score==m.domain.ua&&m.final.score==m.domain.score&&m.final.ua_score==m.domain.ua);const auto initial=t::scalar_score(original.whole,original.input);if(m.adopted)A383(m.winner.completed&&m.winner.work&&m.winner.score==m.domain.score&&m.winner.ua_score==m.domain.ua&&m.domain.score<initial.total);else A383(!m.winner.completed&&!m.winner.work&&m.domain.score==initial.total&&m.domain.ua==initial.ua);A383(m.scaffold.logical_leaves==original.part.count&&m.scaffold.classes==t::patterns&&m.scaffold.atoms==original.input.atoms&&m.scaffold.candidates&&m.scaffold.retained&&m.scaffold.source_bindings&&m.scaffold.expanded_keys>=m.scaffold.retained&&m.scaffold.descriptor_duplicates<=m.scaffold.descriptor_candidates);if(m.scaffold.candidates>2)A383(m.scaffold.descriptor_candidates);}
inline void roles_report(const resident_rs_local_domain_report& r){for(const auto& b:r.budgets)A383(b.current_bytes<=b.peak_bytes&&b.peak_bytes<=b.limit_bytes&&b.scratch_peak_bytes<=b.peak_bytes);A383(!r.budgets[5].current_bytes&&r.experiment_from_fold&&!r.result.owner);A383(!r.experiment_input_opened&&!r.experiment_loaded&&!r.experiment_finalized&&!r.experiment_persistence_work);}
inline void drain(workspace& w){workspace_snapshot s{};error e{};A383(w.list_objects(s,e)&&!s.has_local_domain&&!s.graph_count&&!s.fold_count&&!s.private_owned_bytes&&!s.private_reserved_bytes);}
inline t::literal repartition(const t::literal& original,const rs_fold& source){
 A383(original.input.atoms<t::max_atoms);t::members protected_members[2]{};
 const int original_protected[]{original.protected_outer,original.protected_inner};
 for(unsigned n=0;n<2;++n)if(original_protected[n]>=0)protected_members[n]=t::skeleton_members(original,original.small,original_protected[n]);
 t::literal next=original;next.whole=t::snapshot(source);next.whole.envelope=-1;
 for(unsigned n=next.whole.leaves;n<next.whole.count;++n)if(t::leaf_members(next.whole,int(n))==original.part)next.whole.envelope=int(n);
 A383(next.whole.envelope>=0);const auto first=t::leaf_members(original.whole,original.atoms[0]);int split=-1;
 for(unsigned n=next.whole.leaves;n<next.whole.count;++n)if(t::leaf_members(next.whole,int(n))==first)split=int(n);
 A383(split>=0);const auto saved=next.whole.nodes[split];next.atoms[0]=saved.left;next.atoms[1]=saved.right;
 for(unsigned a=1;a<original.input.atoms;++a){const auto wanted=t::leaf_members(original.whole,original.atoms[a]);int found=-1;for(unsigned n=0;n<next.whole.count;++n)if(t::leaf_members(next.whole,int(n))==wanted)found=int(n);A383(found>=0);next.atoms[a+1]=found;}
 next.input.atoms=original.input.atoms+1;next.small={};next.small.atoms=next.small.count=next.input.atoms;
 for(unsigned a=0;a<next.small.atoms;++a)next.small.nodes[a].leaf=int(a);
 const auto contract=[&](auto&& self,int id)->int{for(unsigned a=0;a<next.input.atoms;++a)if(next.atoms[a]==id)return int(a);const auto& n=next.whole.nodes[id];A383(n.leaf<0);return t::join(next.small,self(self,n.left),self(self,n.right));};
 next.small.root=contract(contract,next.whole.envelope);A383(next.small.count==2*next.small.atoms-1);
 next.protected_outer=next.protected_inner=-1;
 for(unsigned n=next.small.atoms;n<next.small.count;++n){const auto members=t::skeleton_members(next,next.small,int(n));if(members==protected_members[0])next.protected_outer=int(n);if(members==protected_members[1])next.protected_inner=int(n);}
 for(unsigned n=0;n<2;++n)if(original_protected[n]>=0)A383((n?next.protected_inner:next.protected_outer)>=0);
 for(unsigned leaf=0;leaf<original.input.leaves;++leaf)for(unsigned p=0;p<t::patterns;++p)A383(next.input.mask(leaf,p)==original.input.mask(leaf,p));
 return next;
}
}
