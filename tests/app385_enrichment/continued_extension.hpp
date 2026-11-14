#pragma once
#include "wire.hpp"

// Optional App385 Original continued-large development case. All history is
// paid through public operations; no archive field is retagged or fabricated.
namespace app385_continued {
namespace t=app385;namespace i=app385_integration;namespace w=app385_wire;
using namespace ogi_phylo;
constexpr unsigned leaf_count=404,primary_leaves=301,other_leaves=101;
constexpr size_t key_capacity=4*app385_oracle::max_leaves-2;
static_assert(app385_oracle::max_leaves>=leaf_count);
struct member_set {uint64_t bits[(app385_oracle::max_leaves+63)/64]{};unsigned count{};};
inline void add(member_set& out,uint64_t rank){A385(rank<app385_oracle::max_leaves);const auto bit=uint64_t{1}<<(rank%64);A385(!(out.bits[rank/64]&bit));out.bits[rank/64]|=bit;++out.count;}
inline bool equal(const member_set& a,const member_set& b){return a.count==b.count&&!::memcmp(a.bits,b.bits,sizeof a.bits);}
inline member_set interval(unsigned first,unsigned count){member_set out{};for(unsigned n=0;n<count;++n)add(out,first+n);return out;}
inline member_set members(const t::tree& tree,int at){member_set out{};const auto visit=[&](auto&& self,int node)->void{A385(node>=0&&unsigned(node)<tree.count);const auto& v=tree.nodes[node];if(v.leaf>=0)add(out,unsigned(v.leaf));else{self(self,v.left);self(self,v.right);}};visit(visit,at);return out;}
inline member_set members(const rs_fold& fold,uint64_t at){member_set out{};auto cursor=fold.begin_clade(at);uint64_t rank{};while(fold.next_clade(cursor,rank))add(out,rank);return out;}
inline uint64_t cut(const rs_fold& fold,const member_set& wanted){uint64_t out=t::none;for(uint64_t n=0;n<fold.node_count();++n)if(equal(members(fold,n),wanted)){A385(out==t::none);out=n;}A385(out!=t::none);return out;}
inline int cut(const t::tree& tree,const member_set& wanted){int out=-1;for(unsigned n=0;n<tree.count;++n)if(equal(members(tree,int(n)),wanted)){A385(out<0);out=int(n);}A385(out>=0);return out;}
inline int balanced(t::tree& tree,const int* roots,unsigned first,unsigned count){A385(count);if(count==1)return roots[first];const auto half=count/2;const auto a=balanced(tree,roots,first,half),b=balanced(tree,roots,first+half,count-half);return t::join(tree,a,b);}
struct literal {
 t::tree whole{};t::observations observations{};member_set parts[2]{interval(1,primary_leaves),interval(1+primary_leaves,other_leaves)},protected_pairs[2]{interval(1,2),interval(1+primary_leaves,2)};
 literal(){
  whole.leaves=whole.count=observations.leaves=leaf_count;observations.patterns=3;
  constexpr uint64_t weights[]{3,5,7};constexpr uint8_t reference[]{0,1,2};
  for(unsigned p=0;p<3;++p){observations.weights[p]=weights[p];observations.reference[p]=reference[p];}
  // Every topology has one UA change per class, while ordinary discovery
  // still sees15 active nonreference sites instead of an empty numerical case.
  for(unsigned l=0;l<leaf_count;++l){whole.nodes[l].leaf=int(l);for(unsigned p=0;p<3;++p)observations.masks[l][p]=uint8_t(1u<<((reference[p]+1)%4));}
  int roots[2]{};for(unsigned p=0;p<2;++p){const unsigned first=p?1+primary_leaves:1,count=p?other_leaves:primary_leaves;int atoms[primary_leaves]{};atoms[0]=t::join(whole,int(first),int(first+1));for(unsigned n=2;n<count;++n)atoms[n-1]=int(first+n);roots[p]=balanced(whole,atoms,0,count-1);}
  const auto inside=t::join(whole,roots[0],roots[1]),outside=t::join(whole,0,int(leaf_count-1));whole.root=t::join(whole,inside,outside);A385(whole.count==2*leaf_count-1);
  const auto truth=app385_oracle::whole(whole,observations);A385(truth.total==t::sites(observations)&&truth.ua==t::sites(observations));
 }
};
inline t::tree snapshot(const rs_fold& fold){
 t::tree out{};out.count=out.leaves=unsigned(fold.observations().leaf_count());A385(out.leaves==leaf_count);for(unsigned l=0;l<out.leaves;++l)out.nodes[l].leaf=int(l);
 const auto visit=[&](auto&& self,uint64_t at)->int{const auto* n=fold.node(at);A385(n);if(n->logical_leaf!=t::none){A385(n->logical_leaf<out.leaves);return int(n->logical_leaf);}A385(n->partition_count==1);const auto* p=fold.partition(n->partitions_begin);A385(p&&p->slot_count==2);int child[2]{};for(unsigned s=0;s<2;++s){const auto* slot=fold.slot(p->slots_begin+s);A385(slot&&slot->alternative_count==1);child[s]=self(self,fold.alternative(slot->alternatives_begin));}return t::join(out,child[0],child[1]);};out.root=visit(visit,fold.root());A385(out.count==2*out.leaves-1);return out;
}
struct key {uint64_t words[key_capacity]{};size_t count{};};
inline unsigned smallest(const t::tree& tree,int at){const auto& n=tree.nodes[at];if(n.leaf>=0)return unsigned(n.leaf);const auto a=smallest(tree,n.left),b=smallest(tree,n.right);return a<b?a:b;}
inline key canonical(const t::tree& tree,int root){key out{};const auto visit=[&](auto&& self,int at)->void{A385(out.count+2<=key_capacity);const auto& n=tree.nodes[at];out.words[out.count++]=n.leaf>=0?0:1;out.words[out.count++]=n.leaf>=0?uint64_t(n.leaf):0;if(n.leaf<0){const bool swap=smallest(tree,n.right)<smallest(tree,n.left);self(self,swap?n.right:n.left);self(self,swap?n.left:n.right);}};visit(visit,root);return out;}
inline bool equal(const key& a,const key& b){return a.count==b.count&&!::memcmp(a.words,b.words,a.count*sizeof(uint64_t));}
inline t::objective verify(const rs_fold& fold,const literal& original){
 const auto& o=original.observations;A385(fold.observations().leaf_count()==leaf_count&&fold.observations().site_count()==t::sites(o)&&fold.observations().class_count()==o.patterns);
 const auto identity=fold.observations().reference_identity();A385(identity.size==sizeof(t::reference_identity)-1&&!::memcmp(identity.data,t::reference_identity,identity.size));error e{};
 for(unsigned l=0;l<leaf_count;++l){char name[48]{};t::name(l,name);const auto got=fold.name(l);A385(got.size==::strlen(name)&&!::memcmp(got.data,name,got.size));for(uint64_t s=0;s<t::sites(o);++s){uint8_t mask{};A385(fold.mask(l,s+1,mask,e)&&mask==o.masks[l][t::pattern(o,s)]);}}
 uint64_t start{};for(unsigned p=0;p<o.patterns;++p){const auto id=fold.observations().site_class(start+1);const auto* info=fold.observations().class_info(id);A385(info&&info->weight==o.weights[p]&&info->reference==o.reference[p]);for(uint64_t n=0;n<o.weights[p];++n)A385(fold.observations().site_class(start+n+1)==id);start+=o.weights[p];}
 const auto tree=snapshot(fold);for(unsigned p=0;p<2;++p){cut(tree,original.parts[p]);const auto wanted=cut(original.whole,original.protected_pairs[p]),actual=cut(tree,original.protected_pairs[p]);A385(equal(canonical(original.whole,wanted),canonical(tree,actual)));}
 const auto outside=interval(0,1);member_set pair=outside;add(pair,leaf_count-1);cut(tree,pair);
 const auto truth=app385_oracle::whole(tree,o);A385(truth.total==t::sites(o)&&truth.ua==t::sites(o));return truth;
}
inline uint64_t port(const rs_local_domain& owner,const member_set& wanted){error e{};const auto* chart=owner.language_view(e);A385(chart);rs_conditional_chart_metrics m{};A385(chart->inspect(m,e)&&m.owner.ports==2&&m.mandatory_ports==2&&!m.optional_ports);uint64_t result=t::none;for(uint64_t p=0;p<2;++p){rs_conditional_port_metrics pm{};A385(chart->inspect_port(p,pm,e)&&pm.role==rs_conditional_port_role::mandatory&&pm.parent==t::none);member_set got{};for(uint64_t n=0;n<pm.leaves;++n){uint64_t rank{};A385(chart->inspect_member(p,n,rank,e));add(got,rank);}if(equal(got,wanted)){A385(result==t::none);result=p;}}A385(result!=t::none);return result;}
struct language {
 static constexpr size_t capacity=16;memory_budget memory{8*t::mib};buffer<key> keys{memory};size_t count{};uint64_t words{},port_words[2]{};
 language(){error e{};A385(keys.resize(capacity,e));}language(const language&)=delete;language& operator=(const language&)=delete;
};
inline void capture(const rs_local_domain& owner,const literal& original,language& out){
 A385(!out.count&&!out.words);error e{};const auto* chart=owner.language_view(e);A385(chart);rs_conditional_chart_metrics aggregate{};A385(chart->inspect(aggregate,e)&&aggregate.owner.ports==2&&aggregate.mandatory_ports==2&&!aggregate.optional_ports&&aggregate.active_words_available);
 const uint64_t ordinals[]{port(owner,original.parts[0]),port(owner,original.parts[1])};A385(ordinals[0]!=ordinals[1]);rs_conditional_port_metrics ports[2]{};for(unsigned p=0;p<2;++p){A385(chart->inspect_port(ordinals[p],ports[p],e)&&ports[p].active_words_available);out.port_words[p]=ports[p].active_words;}
 for(uint64_t a=0;a<ports[0].partitions;++a){rs_conditional_partition_metrics first{};A385(chart->inspect_partition(ordinals[0],a,first,e));for(uint64_t b=0;b<ports[1].partitions;++b){rs_conditional_partition_metrics second{};A385(chart->inspect_partition(ordinals[1],b,second,e));for(uint64_t l=0;l<first.slot_contexts[0];++l)for(uint64_t r=0;r<first.slot_contexts[1];++r)for(uint64_t x=0;x<second.slot_contexts[0];++x)for(uint64_t y=0;y<second.slot_contexts[1];++y){A385(out.words++<language::capacity);rs_conditional_chart_choice word[2]{};word[ordinals[0]]={ordinals[0],a,l,r};word[ordinals[1]]={ordinals[1],b,x,y};memory_budget output{64*t::mib},scratch{64*t::mib};{rs_fold displayed{};rs_conditional_chart_query_metrics report{};A385(chart->display(word,2,displayed,{.memory=&output,.max_nodes=10000,.max_edges=40000},scratch,t::calls(),report,e)&&report.completed&&report.verified);const auto truth=verify(displayed,original);A385(report.total==truth.total&&report.ua==truth.ua);const auto tree=snapshot(displayed);const auto key=canonical(tree,tree.root);bool duplicate{};for(size_t n=0;n<out.count;++n)duplicate|=equal(key,out.keys[n]);if(!duplicate){A385(out.count<language::capacity);out.keys[out.count++]=key;}}A385(!output.current()&&!scratch.current());}}}
 A385(aggregate.active_words==out.words&&out.words==t::mul(out.port_words[0],out.port_words[1]));
}
inline void subset(const language& before,const language& after){for(size_t n=0;n<before.count;++n){unsigned matches{};for(size_t k=0;k<after.count;++k)matches+=equal(before.keys[n],after.keys[k]);A385(matches==1);}}
inline void same(const language& a,const language& b){A385(a.count==b.count&&a.words==b.words&&a.port_words[0]==b.port_words[0]&&a.port_words[1]==b.port_words[1]);subset(a,b);}
inline rs_locus_trajectory_limits policy(){rs_locus_trajectory_limits p{};error e{};A385(rs_large_locus_policy(1,t::calls(),p,e));p.search.local.max_trials=1;p.search.local.factor_invariant_patterns=false;return p;}
inline void actual_one(const rs_local_domain& owner,uint64_t ceiling){const auto trials=i::trials(owner);A385(trials.acquisition_trials==1&&!trials.refinement_candidates&&!trials.refinement_seed_evaluations&&trials.joint_trials==1&&trials.joint_ceiling==ceiling);}
inline void query(const rs_local_domain& owner,rs_local_query_summary& out){error e{};A385(owner.inspect_query(out,e));}
inline void query_same(const rs_local_domain& a,const rs_local_domain& b){rs_local_query_summary x{},y{};query(a,x);query(b,y);uint64_t left[27]{},right[27]{};i::query_cells(x,left);i::query_cells(y,right);A385(!::memcmp(left,right,sizeof left));}

inline void run(const char* directory){
 t::phase="optional-continued-large-real-positive-J-v4-v6";literal original{};memory_budget source_memory{64*t::mib},backing{64*t::mib};graph ordinary{};t::graph_for(ordinary,source_memory,original.whole,original.observations);rs_fold carrier{};error e{};rs_fold_metrics folded{};A385(carrier.initialize(ordinary,{.memory=&backing,.max_nodes=10000,.max_edges=40000},rs_normalization::input_order_left_comb,{t::work},folded,e)&&folded.prepared);verify(carrier,original);
 t::roles memory{};rs_local_domain owner{};rs_conditional_port_spec plan[2]{};uint64_t protections[2]{};for(unsigned p=0;p<2;++p){plan[p]={cut(carrier,original.parts[p]),rs_conditional_port_role::mandatory};protections[p]=cut(carrier,original.protected_pairs[p]);}
 rs_local_domain_metrics initialized{};A385(t::admitted(owner.initialize_experiment(carrier,plan,2,{101,1300},plan[0].carrier_cut,protections,2,38501,policy(),t::allowances(),memory.budgets(),memory.output(),initialized,e),e,"continued initialize")&&initialized.ready&&initialized.ports==2&&initialized.score==t::sites(original.observations)&&initialized.ua==t::sites(original.observations));
 const auto held=i::trials(owner);A385(!held.joint_trials&&held.joint_ceiling==1);language initial{};capture(owner,original,initial);A385(initial.count==1&&initial.words==1);
 // One genuine complete CURRENT seed uses the positive held J1 allowance.
 const auto prepared_basis=t::basis(owner);const rs_local_prepared_start start{};rs_local_prepared_limits prepared_limits{t::calls(),1,1,1,rs_local_prepared_spr_policy::best_complete};rs_local_prepared_metrics prepared{};
 A385(owner.begin_prepared_refinement(prepared_basis,port(owner,original.parts[1]),&start,1,prepared_limits,prepared,e)&&prepared.open&&!prepared.seed_evaluations);
 for(unsigned n=0;n<8&&prepared.seed_evaluations!=1;++n)A385(owner.advance_prepared_refinement(prepared_basis,1,t::calls(),prepared,e)!=rs_local_refinement_outcome::unavailable&&prepared.open);
 A385(prepared.open&&prepared.seed_evaluations==1&&!prepared.candidates_scored);actual_one(owner,1);
 A385(owner.discard_prepared_refinement(prepared,e)&&!prepared.open&&prepared.summary.discards==1&&prepared.summary.seed_evaluations==1&&!prepared.summary.candidates_scored);actual_one(owner,1);
 language after_paid_seed{};capture(owner,original,after_paid_seed);same(initial,after_paid_seed);
 rs_local_query_metrics verified_query{};A385(owner.query_and_adopt(t::basis(owner),t::query_limits(),verified_query,e)!=rs_scaffold_outcome::unavailable&&verified_query.finished&&verified_query.summary.last.verified&&!verified_query.adopted);actual_one(owner,1);
 const auto before_continuation=t::inspect(owner);rs_local_continuation_metrics continued{};
 A385(t::admitted(owner.admit_prepared_continuation(t::basis(owner),verified_query.summary.last.ordinal,1,1,100,t::work,continued,e),e,"continued grant")&&continued.published&&continued.admission.present&&continued.admission.joint_trials==1&&continued.admission.old_ceiling==1&&continued.admission.new_ceiling==100&&continued.work);
 A385(t::inspect(owner).allowances.work_spent==t::add(before_continuation.allowances.work_spent,continued.work));actual_one(owner,100);
 rs_locus_trajectory_limits current_policy{};rs_local_experiment_geometry geometry{};A385(owner.inspect_policy(current_policy,geometry,e)&&current_policy.experiment==rs_locus_experiment_kind::continued_large&&current_policy.search.local.max_trials==100);
 char v4_file[1024]{},v6_file[1024]{},bad_file[1024]{};t::path(v4_file,directory,"App385-continued-ACTUAL-paid-J1-v4.l3");t::path(v6_file,directory,"App385-continued-ACTUAL-enrichment-v6.l3");t::path(bad_file,directory,"App385-continued-rejected-profile.l3");
 i::checkpoint(owner,v4_file,memory);w::bytes v4{};w::read(v4_file,v4);const auto old_layout=w::parse(v4);A385(old_layout.valid&&old_layout.version==4&&old_layout.tag==3);
 const auto v4_saved=t::inspect(owner);t::roles old_memory{};rs_local_domain old_restored{};const auto v4_extra=i::restore(old_restored,v4_file,old_memory);auto old_expected=v4_saved;old_expected.allowances.persistence_spent=t::add(old_expected.allowances.persistence_spent,v4_extra);i::same_domain(old_expected,t::inspect(old_restored));actual_one(old_restored,100);query_same(owner,old_restored);
 const auto unbound=t::summary(old_restored);A385(!unbound.bound&&!unbound.attempts&&!unbound.work&&!unbound.ordinary_objectives&&!unbound.context_objectives&&!unbound.captured&&!unbound.admitted);language old_language{};capture(old_restored,original,old_language);same(initial,old_language);old_restored.reset();A385(old_memory.empty());
 // Ordinary and exact contextual objectives add zero RS joint J.
 const auto before_enrichment=t::inspect(owner);const auto before_trials=i::trials(owner);auto limits=t::limits(64,4,0);limits.cumulative.max_rounds=1;limits.radius=2;rs_local_enrichment_metrics enriched{};
 A385(t::admitted(owner.enrich_ordinary_part(t::basis(owner),ordinary,port(owner,original.parts[1]),limits,enriched,e),e,"continued enrich")&&enriched.attempted&&enriched.finished&&enriched.summary.bound&&enriched.summary.attempts==1&&enriched.summary.policy.max_rounds==1);
 i::same(before_trials,i::trials(owner));actual_one(owner,100);const auto after_enrichment=t::inspect(owner);A385(after_enrichment.allowances.work_spent==t::add(before_enrichment.allowances.work_spent,enriched.work)&&enriched.work&&enriched.bridge_work&&enriched.capture_work&&enriched.context_work&&enriched.summary.ordinary_objectives&&enriched.summary.ordinary_cells&&enriched.summary.context_objectives&&after_enrichment.score==t::sites(original.observations)&&after_enrichment.ua==t::sites(original.observations));
 language enriched_language{};capture(owner,original,enriched_language);subset(initial,enriched_language);A385(enriched.published&&enriched.admitted&&enriched_language.count>initial.count&&enriched_language.port_words[0]==initial.port_words[0]);
 i::checkpoint(owner,v6_file,memory);w::bytes v6{};w::read(v6_file,v6);const auto layout=w::parse(v6);A385(layout.valid&&layout.version==6&&layout.tag==3);w::summary_matches(layout,t::summary(owner));
 for(unsigned variant=0;variant<3;++variant){w::bytes bad{};w::clone(v6,bad);if(variant==0)w::set(bad,16,1);if(variant==1)w::set(bad,layout.section[5],5);if(variant==2)w::set(bad,layout.section[5]+307*8,0);w::seal(bad);w::reject(bad_file,bad);}
 const auto saved=t::inspect(owner);const auto history=t::summary(owner);t::roles restored_memory{};rs_local_domain restored{};const auto extra=i::restore(restored,v6_file,restored_memory);auto expected=saved;expected.allowances.persistence_spent=t::add(expected.allowances.persistence_spent,extra);i::same_domain(expected,t::inspect(restored));i::same(history,t::summary(restored));actual_one(restored,100);query_same(owner,restored);
 rs_local_continuation_metrics saved_continuation{},restored_continuation{};A385(owner.inspect_continuation(saved_continuation,e)&&restored.inspect_continuation(restored_continuation,e));A385(saved_continuation.admission.present&&restored_continuation.admission.present&&restored_continuation.admission.joint_trials==1&&restored_continuation.admission.old_ceiling==1&&restored_continuation.admission.new_ceiling==100&&restored_continuation.admission.work==saved_continuation.admission.work);
 language restored_language{};capture(restored,original,restored_language);same(enriched_language,restored_language);const auto* whole=restored.carrier_view(e);A385(whole);verify(*whole,original);const auto restored_tree=snapshot(*whole);A385(equal(canonical(restored_tree,restored_tree.root),canonical(original.whole,original.whole.root)));
 const auto before_refusal=t::inspect(restored);auto wider=limits;wider.cumulative.max_rounds=16;rs_local_enrichment_metrics refused{};A385(!restored.enrich_ordinary_part(t::basis(restored),ordinary,port(restored,original.parts[1]),wider,refused,e)&&!refused.attempted&&!refused.work&&!refused.published);i::same_domain(before_refusal,t::inspect(restored));i::same(history,t::summary(restored));actual_one(restored,100);
 restored.reset();owner.reset();A385(restored_memory.empty()&&memory.empty());t::retire(carrier);A385(!backing.current());ordinary.~graph();::new(static_cast<void*>(&ordinary))graph{};A385(!source_memory.current());A385(::unlink(v4_file)==0&&::unlink(v6_file)==0);
 ::puts("App385 Original continued extension PASS ACTUAL_paid_J1_exhaustion fresh_verified_query positive_1_to_100_continuation ACTUAL_v4_restore ACTUAL_v6_summary19 ordinary_adds_zero_J exact_old_language names_masks_topology W_P_RNG held_round_refusal");
}
} // namespace app385_continued
