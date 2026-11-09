#include "app366_fixture.hpp"
#include "app364/app364_oracle.hpp"
using namespace ogi_phylo;namespace q=app366;namespace oracle=app364;
namespace {
uint64_t topologies{},pairs{},left_cuts{},right_cuts{},changed_partitions{},optional_deleted{},strict_excluded{},ties{},work_refusals{},ua_rows{};
struct prepared {
 memory_budget backing{64*q::mib},boundary_owner{32*q::mib},query{32*q::mib},owner{32*q::mib},scratch{32*q::mib};
 rs_fold source{};rs_context context{};rs_local_spr local{};rs_local_spr_preparation_metrics metrics{};uint64_t ids[q::old::max_nodes]{};
 prepared(const q::old::tree& t,const oracle::data& d,const q::p::binding& marks,bool factored){oracle::initialize(source,backing,t,d);q::old::coordinates(source,source.root(),t,t.root,ids);error e{};rs_context_metrics cm{};rs_context_limits cl{};cl.work.max_work=1000000000;
  REQUIRE366(context.initialize(source,ids[unsigned(t.part)],boundary_owner,query,cl,cm,e)&&cm.prepared);const auto truth=oracle::score(t,d);REQUIRE366(cm.baseline_total==truth.total&&cm.baseline_ua==truth.ua);uint64_t cuts[64]{};
  for(unsigned i=0;i<marks.count;++i){const int id=q::node(t,marks.sets[i]);REQUIRE366(id>=0);cuts[i]=ids[unsigned(id)];}rs_local_spr_limits l{};l.kernel.work.max_work=1000000000;l.factor_invariant_patterns=factored;
  REQUIRE366(local.initialize_protected(context,cuts,marks.count,owner,scratch,l,metrics,e)&&metrics.prepared&&metrics.leaves==4&&metrics.nodes==7&&metrics.classes==oracle::patterns);}
};
void one(const q::old::tree& t,const oracle::data& d,unsigned mode){q::p::binding marks{};marks.add(15);marks.add(48);const auto& root=t.nodes[unsigned(t.part)];const auto a=q::old::members(t,root.left),z=q::old::members(t,root.right);
 // Whole mode protects the fixed anchor and required outside primary only.
 // Mode2 independently models a STRICT BANK by additionally preserving its two
 // old primary child sets. Mode1 leaves an existing OPTIONAL mark unprotected.
 if(mode==2){marks.add(a);marks.add(z);}prepared indexed{t,d,marks,true},dense{t,d,marks,false};const auto all=q::old::enumerate(t);unsigned accepted[256]{},count{};
 for(unsigned i=0;i<all.count;++i){int bridge{};const auto changed=q::old::graft(t,q::old::residual(t,all.rows[i].cut,bridge),all.rows[i].cut,all.rows[i].target);if(q::p::preserves(changed,marks))accepted[count++]=i;else{REQUIRE366(mode==2);++strict_excluded;}}
 for(unsigned i=0;i<count;++i)for(unsigned j=i+1;j<count;++j){const auto a_pair=all.rows[accepted[i]],z_pair=all.rows[accepted[j]];if(indexed.ids[z_pair.cut]<indexed.ids[a_pair.cut]||(indexed.ids[z_pair.cut]==indexed.ids[a_pair.cut]&&indexed.ids[z_pair.target]<indexed.ids[a_pair.target])){const auto x=accepted[i];accepted[i]=accepted[j];accepted[j]=x;}}
 // The closed preparation record's moves field is the raw geometry count;
 // protected admission has its separate initial/current eligible counters.
 REQUIRE366(indexed.metrics.moves==all.count&&dense.metrics.moves==all.count);
 REQUIRE366(indexed.metrics.protection.counts_complete&&dense.metrics.protection.counts_complete&&indexed.metrics.protection.initial_eligible_moves==count&&indexed.metrics.protection.current_eligible_moves==count&&dense.metrics.protection.initial_eligible_moves==count&&dense.metrics.protection.current_eligible_moves==count);auto best=t;auto optimum=oracle::score(t,d);rs_local_spr_pair best_pair{};const auto baseline=optimum;
 for(unsigned k=0;k<count;++k){const auto p=all.rows[accepted[k]];rs_local_spr_pair got{},control{};error e{};REQUIRE366(indexed.local.pair_at(k,got,e)&&dense.local.pair_at(k,control,e)&&got.cut==indexed.ids[p.cut]&&got.target==indexed.ids[p.target]&&control.cut==dense.ids[p.cut]&&control.target==dense.ids[p.target]);int bridge{};const auto trial=q::old::graft(t,q::old::residual(t,p.cut,bridge),p.cut,p.target);const auto wanted=oracle::score(trial,d);
  rs_context_limits l{};l.tile_classes=7;l.work.max_work=1000000000;rs_local_spr_score_metrics score{},full{};REQUIRE366(indexed.local.score_pair(got,l,score,e)&&dense.local.score_pair(control,l,full,e)&&score.completed&&full.completed&&score.classes_completed==oracle::patterns&&full.classes_completed==oracle::patterns&&score.contextual_total==wanted.total&&full.contextual_total==wanted.total);
  // Actual four-state rows include non-singleton masks and free labels. The
  // exhaustive oracle enumerates4^5 assignments, independent of the kernel DP.
  for(unsigned pattern=0;pattern<oracle::patterns;++pattern){const auto response=oracle::exhaustive(trial,d,pattern,trial.root);REQUIRE366(wanted.per_class[pattern]==oracle::minimum(response)+uint64_t(response.v[d.reference(pattern)]!=oracle::minimum(response)));ua_rows+=response.v[d.reference(pattern)]!=oracle::minimum(response);}
  if(wanted.total<optimum.total){optimum=wanted;best=trial;best_pair=got;}
  const auto cut_set=q::old::members(t,int(p.cut));left_cuts+=(cut_set&a)==cut_set;right_cuts+=(cut_set&z)==cut_set;const auto new_a=q::old::members(trial,trial.nodes[unsigned(trial.part)].left),new_z=q::old::members(trial,trial.nodes[unsigned(trial.part)].right);
  const bool root_changed=!((a==new_a&&z==new_z)||(a==new_z&&z==new_a));changed_partitions+=root_changed;if(mode==1&&q::node(trial,a)<0)++optional_deleted;if(mode==2)REQUIRE366(!root_changed);
  if(k==0&&score.work){for(uint64_t cap=0;cap<2;++cap){l.work.max_work=cap;rs_local_spr_score_metrics denied{};indexed.local.score_pair(got,l,denied,e);REQUIRE366(!denied.completed&&denied.work<=cap);++work_refusals;}}
  ++pairs;
 }
 memory_budget output{32*q::mib};{rs_fold endpoint{};rs_local_spr_metrics r{};rs_local_spr_limits l{};l.kernel.work.max_work=1000000000;error e{};REQUIRE366(indexed.local.sweep(endpoint,{.memory=&output},l,r,e)==rs_local_spr_outcome::complete&&r.completed&&r.verification.completed&&r.moves_scored==count&&r.score==optimum.total&&r.ua_score==optimum.ua);oracle::verify(endpoint,best,d);
  if(optimum.total==baseline.total){REQUIRE366(!r.improved&&r.retained_is_seed);++ties;}else REQUIRE366(r.improved&&r.selected.cut==best_pair.cut&&r.selected.target==best_pair.target);}
 REQUIRE366(!output.current());
}
}
int main(){const auto shapes=oracle::all_topologies();REQUIRE366(shapes.count==15);for(unsigned i=0;i<shapes.count;++i){const oracle::data d{};one(shapes.rows[i],d,0);one(shapes.rows[i],d,1);one(shapes.rows[i],d,2);++topologies;}const oracle::data flat{oracle::regime::all_factored};one(shapes.rows[0],flat,0);
 REQUIRE366(topologies==15&&pairs&&left_cuts&&right_cuts&&changed_partitions&&optional_deleted&&strict_excluded&&ties&&work_refusals&&ua_rows);printf("App366 numerical PASS whole_topologies=%llu exhaustive4state_pairs=%llu former_left=%llu former_right=%llu root_partition_changes=%llu optional_deleted=%llu strict_excluded=%llu TOTAL_ties=%llu WORK_refusals=%llu nonzero_UA_rows=%llu\n",(unsigned long long)topologies,(unsigned long long)pairs,(unsigned long long)left_cuts,(unsigned long long)right_cuts,(unsigned long long)changed_partitions,(unsigned long long)optional_deleted,(unsigned long long)strict_excluded,(unsigned long long)ties,(unsigned long long)work_refusals,(unsigned long long)ua_rows);}
