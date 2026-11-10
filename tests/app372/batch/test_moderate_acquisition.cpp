// Independent original: bounded real acquisition, not actual science input.
#include "../bootstrap/bootstrap_fixture.hpp"
namespace q=app372_bootstrap;
using namespace ogi_phylo;
namespace {
constexpr char identity[]="App372 independent 101-leaf all-A actual-locus control";
void all_a(rs_fold& result,memory_budget& backing,const q::tree& t){
 memory_budget raw{64*q::mib};
 {graph g{};error e{};uint64_t bytes=1+sizeof(identity)-1;for(unsigned leaf=0;leaf<t.leaves;++leaf)bytes=q::plus(bytes,q::name(leaf).size());
  load_options options{.memory=&raw,.max_nodes=100000,.max_edges=400000};
  CHECK372(g.initialize({.nodes=t.nodes.size()+1,.edges=t.nodes.size(),.mutations=0,.alleles=0,.strings=bytes,.samples=t.leaves},options,e));
  uint64_t at{};g.reference_sequence={at,1};g.strings[at++]='A';g.reference_id={at,sizeof(identity)-1};for(unsigned n=0;n<sizeof(identity)-1;++n)g.strings[at++]=uint8_t(identity[n]);
  for(unsigned leaf=0;leaf<t.leaves;++leaf){const auto name=q::name(leaf);g.samples[leaf]={at,name.size()};for(auto c:name)g.strings[at++]=uint8_t(c);auto& n=g.nodes[leaf+1];n.samples_begin=leaf;n.sample_count=1;n.compat_sample_present=true;n.compat_sample=g.samples[leaf];}
  uint64_t edge{};const auto emit=[&](uint64_t parent,int child,unsigned side){g.edges[edge]={.source_id=int64_t(3721000+edge),.parent=parent,.child=uint64_t(child)+1,.clade=side,.weight=1};++edge;};
  emit(0,t.root,0);for(size_t n=t.leaves;n<t.nodes.size();++n){emit(n+1,t.nodes[n].left,0);emit(n+1,t.nodes[n].right,1);}
  CHECK372(edge==t.nodes.size()&&at==bytes&&finalize_graph(g,options,e));rs_fold_metrics m{};CHECK372(result.initialize(g,{.memory=&backing},rs_normalization::input_order_left_comb,{q::work},m,e)&&m.prepared);
 }
 CHECK372(!raw.current());
}
void zero(const rs_fold& f){
 // Every edge cost is nonnegative, while assigning A to every terminal and
 // free internal state attains zero including the original-reference edge.
 // This is a direct complete-state witness and lower bound, independent of DP.
 CHECK372(f.usable()&&f.observations().leaf_count()==103&&f.observations().site_count()==1);error e{};
 const auto ref=f.observations().reference_identity();CHECK372(ref.size==sizeof(identity)-1&&!std::memcmp(ref.data,identity,ref.size));
 CHECK372(f.observations().class_count()==1);const auto* c=f.observations().class_info(f.observations().site_class(1));CHECK372(c&&c->reference==0&&c->weight==1);
 for(uint64_t leaf=0;leaf<103;++leaf){const auto expected=q::name(unsigned(leaf));const auto actual=f.name(leaf);CHECK372(actual.size==expected.size()&&!std::memcmp(actual.data,expected.data(),actual.size));uint8_t mask{};CHECK372(f.mask(leaf,1,mask,e)&&mask==1);}
 memory_budget scratch{64*q::mib};rs_score_metrics scored{};CHECK372(f.score({q::work},scored,e,&scratch)&&scored.completed&&!scored.score&&!scored.ua_score&&!scratch.current());
}
}
int main(){
 q::phase="actual101-locus geometry and global remaining trial allowance";
 const auto literal=q::make_tree();memory_budget backing{128*q::mib};q::roles roles{};rs_local_domain owner{};error e{};
 {
  rs_fold source{};all_a(source,backing,literal);zero(source);
  const auto primary=q::cut(source,q::members(literal,literal.primary));CHECK372(primary!=source.root());const rs_conditional_port_spec plan[]{{primary,rs_conditional_port_role::mandatory}};
  rs_local_domain_metrics m{};CHECK372(owner.initialize_experiment(source,plan,1,{101,300},primary,nullptr,0,19,q::policy(2),q::allowance(113,227),roles.budgets(),roles.output(),m,e));CHECK372(m.ready&&m.retained&&!m.loci&&!m.moves&&!m.score&&!m.ua);q::retire(source);
 }
 const auto before=q::inspect(owner);
 {q::roles cancelled_roles{};rs_local_domain cancelled{};const auto* source=owner.carrier_view(e);CHECK372(source);const auto primary=q::cut(*source,q::members(literal,literal.primary));const rs_conditional_port_spec plan[]{{primary,rs_conditional_port_role::mandatory}};rs_local_domain_metrics initial{};
  CHECK372(cancelled.initialize_experiment(*source,plan,1,{101,300},primary,nullptr,0,23,q::policy(2),q::allowance(313,419),cancelled_roles.budgets(),cancelled_roles.output(),initial,e));
  ogi::stop_source stop{};CHECK372(stop.request_stop());rs_local_domain_metrics stopped{};
  CHECK372(cancelled.advance(1,stopped,e,stop.get_token())!=rs_local_spr_outcome::complete&&stopped.cancelled&&!stopped.published);
  const auto retained=q::inspect(cancelled);CHECK372(retained.revision==initial.revision&&retained.loci==initial.loci&&retained.moves==initial.moves&&retained.next_rng==initial.next_rng&&!retained.score&&!retained.ua);
  CHECK372(retained.allowances.work_spent>=initial.allowances.work_spent&&retained.allowances.work_spent<=retained.allowances.work_limit&&retained.allowances.persistence_spent==initial.allowances.persistence_spent&&retained.allowances.persistence_spent<=retained.allowances.persistence_limit);
  rs_fold held{};CHECK372(cancelled.finish(held,stopped,e));cancelled.reset();zero(held);q::retire(held);CHECK372(cancelled_roles.empty());
 }
 q::same_boundary(q::inspect(owner),before);
 rs_local_domain_metrics advanced{};const auto outcome=owner.advance(1,advanced,e);
 CHECK372(outcome!=rs_local_spr_outcome::unavailable&&advanced.ready&&advanced.retained&&advanced.published&&advanced.loci==1&&!advanced.score&&!advanced.ua);
 CHECK372(advanced.allowances.work_limit==before.allowances.work_limit&&advanced.allowances.persistence_limit==before.allowances.persistence_limit&&advanced.allowances.work_spent>=before.allowances.work_spent&&advanced.allowances.work_spent<=advanced.allowances.work_limit&&advanced.allowances.persistence_spent==before.allowances.persistence_spent&&advanced.allowances.persistence_spent<=advanced.allowances.persistence_limit);
 rs_local_locus_metrics row{};CHECK372(owner.inspect_locus(0,row,e)&&row.committed&&row.member_count==101&&row.selection.part_leaves==101);
 uint64_t members[101]{};for(uint64_t n=0;n<101;++n){members[n]=q::none;CHECK372(owner.inspect_locus_member(0,n,members[n],e)&&members[n]==n);}
 const uint64_t actual_nodes=2*row.member_count-1;const uint64_t geometric=q::times(q::times(10,3),q::times(actual_nodes,actual_nodes));const uint64_t remaining=12672320-before.moves;
 const auto admitted=std::min(geometric,remaining);CHECK372(actual_nodes==201&&geometric==1212030&&row.moves==row.search.moves_scored&&row.moves<=admitted&&advanced.moves-before.moves==row.moves&&advanced.moves<=12672320);
 CHECK372(row.starts==row.search.starts_attempted&&row.starts>=1&&row.starts<=10&&row.search.patterns.prepared&&row.search.patterns.enabled&&!row.search.patterns.active_classes);
 CHECK372(!row.adopted&&row.search.retained_is_seed&&!row.search.improved&&!row.score&&!row.ua);
 const auto* carrier=owner.carrier_view(e);CHECK372(carrier);zero(*carrier);
 // Proper101 PRIMARY is the only eligible >=101 current clade in this
 // carrier. Its exact member history excludes a second acquisition.
 rs_local_domain_metrics exhausted{};owner.advance(1,exhausted,e);const auto final=q::inspect(owner);
 CHECK372(final.loci==1&&final.moves==advanced.moves&&final.next_rng==advanced.next_rng&&!final.score&&!final.ua);
 CHECK372(final.allowances.work_limit==before.allowances.work_limit&&final.allowances.persistence_limit==before.allowances.persistence_limit&&final.allowances.work_spent>=advanced.allowances.work_spent&&final.allowances.work_spent<=final.allowances.work_limit&&final.allowances.persistence_spent==before.allowances.persistence_spent&&final.allowances.persistence_spent<=final.allowances.persistence_limit);
 rs_fold detached{};rs_local_domain_metrics finished{};CHECK372(owner.finish(detached,finished,e));owner.reset();zero(detached);q::retire(detached);CHECK372(roles.empty()&&!backing.current());
 std::printf("App372 independent actual-locus control PASS leaves101 nodes201 per_locus_ceiling1212030 global_ceiling12672320 scored=%llu starts=%llu no_refill no_repeat owned_zero_total\n",(unsigned long long)row.moves,(unsigned long long)row.starts);
}
