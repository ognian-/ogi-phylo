#include "bootstrap_fixture.hpp"
#include "app368/app368_fixture.hpp"
namespace q=app372_bootstrap;
using namespace ogi_phylo;
namespace {
void selected_policy(){
  error e{};const auto p=q::policy(16);
  CHECK372(p.experiment==rs_locus_experiment_kind::moderate&&p.domain==rs_locus_search_domain::whole_locus&&p.endpoint_storage==rs_locus_endpoint_storage::owned_local);
  CHECK372(p.max_loci==16&&p.whole.min_leaves==101&&p.whole.max_leaves==300&&p.whole.retain_per_locus==2);
  CHECK372(p.search.starts==10&&p.search.max_sweeps==3&&p.search.perturbations==16&&p.search.max_keys==128&&p.search.max_donors==16);
  CHECK372(p.search.local.cut_batch==8&&p.search.local.max_nodes==100000&&p.search.local.max_moves==599*599&&p.search.local.max_trials==12672320);
  CHECK372(p.search.local.kernel.work.max_work==q::work&&p.search.local.kernel.max_classes==64&&p.search.local.kernel.tile_classes==4);
  const uint64_t rejected_counts[]{0,17,q::none};for(uint64_t count:rejected_counts){rs_locus_trajectory_limits ignored{};CHECK372(!rs_moderate_locus_policy(count,q::calls(),ignored,e));}
}
void initial_language(const rs_local_domain& owner,const rs_fold& original,uint64_t primary,const q::tree& literal,const q::data& input,uint64_t ports){
  error e{};const auto m=q::inspect(owner);const auto* carrier=owner.carrier_view(e);const auto* language=owner.language_view(e);CHECK372(carrier&&language&&m.ready&&m.retained&&m.legacy_donors==0&&m.carrier_handles==1&&m.loci==0&&m.moves==0&&m.starts==0);
  q::verify(*carrier,literal,input);rs_conditional_chart_metrics cm{};CHECK372(language->inspect(cm,e)&&cm.owner.ready&&cm.owner.ports==ports&&cm.mandatory_ports==ports&&cm.optional_ports==0&&cm.active_words_available&&cm.active_words==1);
  for(uint64_t port=0;port<ports;++port){rs_conditional_port_metrics pm{};CHECK372(language->inspect_port(port,pm,e)&&pm.role==rs_conditional_port_role::mandatory&&pm.partitions==1&&pm.active_words_available&&pm.active_words==1);CHECK372(pm.leaves>1&&pm.leaves<=101);for(unsigned side=0;side<2;++side){rs_conditional_partition_metrics p{};CHECK372(language->inspect_partition(port,0,p,e)&&p.slot_contexts[side]==1);}}
  rs_conditional_port_metrics pm{};CHECK372(language->inspect_port(0,pm,e));CHECK372(q::members(*carrier,pm.carrier_cut)==q::members(original,primary));
}
void fresh_initialization(){
  q::roles a{},b{};memory_budget backing{128*q::mib};q::tree literal=q::make_tree();q::data input{};rs_fold carrier{};q::initialize(carrier,backing,literal,input);const auto primary=q::cut(carrier,q::members(literal,literal.primary));CHECK372(primary!=carrier.root());
  const rs_conditional_port_spec first[]{{primary,rs_conditional_port_role::mandatory}};error e{};rs_local_domain old{},fresh{};rs_local_domain_metrics m{};
  CHECK372(old.initialize_experiment(carrier,first,1,{101,300},primary,nullptr,0,19,q::policy(),q::allowance(113,227),a.budgets(),a.output(),m,e));
  const auto initial_delta=m.work;CHECK372(m.allowances.work_spent==q::plus(113,initial_delta));
  initial_language(old,carrier,primary,literal,input,1);const auto old_boundary=q::inspect(old);CHECK372(old_boundary.allowances.work_limit==q::work&&old_boundary.allowances.persistence_limit==q::work&&old_boundary.allowances.work_spent>113&&old_boundary.allowances.persistence_spent>=227);
  CHECK372(old_boundary.work==old_boundary.allowances.work_spent&&old_boundary.work==q::plus(113,initial_delta));
  const auto repeated=q::inspect(old);q::same_boundary(repeated,old_boundary);CHECK372(repeated.work==old_boundary.work);
  rs_locus_trajectory_limits got{};rs_local_experiment_geometry geometry{};CHECK372(old.inspect_policy(got,geometry,e));CHECK372(got.experiment==rs_locus_experiment_kind::moderate&&got.search.starts==10&&got.search.local.cut_batch==8&&got.max_loci==2&&geometry.local_nodes==599&&geometry.raw_moves==358801&&geometry.per_locus_trials==10764030&&geometry.cumulative_trials==12672320&&geometry.maximum_history_members==600);
  CHECK372(fresh.initialize_experiment(carrier,first,1,{101,300},primary,nullptr,0,23,q::policy(1),q::allowance(311,419),b.budgets(),b.output(),m,e));initial_language(fresh,carrier,primary,literal,input,1);q::same_boundary(q::inspect(old),old_boundary);
  // A second begin cannot replace/refuel an existing experiment or consume its
  // old language. The newly supplied allowances are not an old-owner top-up.
  CHECK372(!old.initialize_experiment(carrier,first,1,{101,300},primary,nullptr,0,29,q::policy(1),{q::work,0,q::work,0},a.budgets(),a.output(),m,e));q::same_boundary(q::inspect(old),old_boundary);
  q::retire(carrier);error finished_error{};rs_fold detached{};CHECK372(old.finish(detached,m,finished_error));old.reset();fresh.reset();q::verify(detached,literal,input);q::retire(detached);CHECK372(a.empty()&&b.empty()&&!backing.current());
}
void failed_new_owner(){
  memory_budget backing{128*q::mib};const auto literal=q::make_tree();q::data input{};rs_fold carrier{};q::initialize(carrier,backing,literal,input);const auto primary=q::cut(carrier,q::members(literal,literal.primary));const rs_conditional_port_spec good[]{{primary,rs_conditional_port_role::mandatory}};
  for(unsigned variant=0;variant<9;++variant){q::roles r{};rs_local_domain rejected{};error e{};rs_local_domain_metrics m{};auto p=q::policy();auto allowed=q::allowance();auto root=primary;auto count=size_t{1};const rs_conditional_port_spec* plan=good;rs_conditional_port_spec duplicate[]{good[0],good[0]};
    if(variant==0)root=carrier.root();if(variant==1){plan=duplicate;count=2;}if(variant==2)p.whole.min_leaves=100;if(variant==3)p.whole.max_leaves=301;if(variant==4)p.search.local.cut_batch=0;if(variant==5)p.search.local.cut_batch=9;if(variant==6)allowed.work_spent=allowed.work_limit+1;if(variant==7)allowed.persistence_spent=allowed.persistence_limit+1;if(variant==8)p.experiment=rs_locus_experiment_kind::legacy;
    CHECK372(!rejected.initialize_experiment(carrier,plan,count,{101,300},root,nullptr,0,19,p,allowed,r.budgets(),r.output(),m,e));CHECK372(!m.published);rejected.reset();CHECK372(r.empty());q::verify(carrier,literal,input);
  }
  q::retire(carrier);CHECK372(!backing.current());
}
void legacy_separation(){
  // This completed pre-App372 fixture gives the old <=100 experiment a
  // separately owned carrier/language. The new API cannot widen it in place.
  namespace old=app368;old::fixture f{};f.setup(old::data{},0,1,3);const auto before=old::inspect(f.domain);error e{};rs_locus_trajectory_limits p{};rs_local_experiment_geometry g{};CHECK372(f.domain.inspect_policy(p,g,e)&&p.experiment==rs_locus_experiment_kind::legacy&&p.search.starts==3&&p.whole.max_leaves==100&&p.search.perturbations==1);
  old::memory_roles roles{};rs_local_domain rejected{};rs_local_domain_metrics m{};const auto primary=old::cut(f.carrier,0xffff);
  CHECK372(!rejected.initialize(f.builder,f.carrier,primary,nullptr,0,19,q::policy(1),old::allowances(),roles.budgets(),roles.output(),m,e));rejected.reset();CHECK372(roles.empty());q::same_boundary(old::inspect(f.domain),before);f.domain.reset();f.retire_legacy();CHECK372(f.roles.empty()&&!f.legacy_backing.current());
}
}
int main(int argc,char** argv){
  if((argc==3||argc==4)&&!::strcmp(argv[1],"--write-native")){const auto literal=q::make_tree();const q::data original{};q::write_native(argv[2],literal,original);const auto coordinates=q::public_checkpoint_coordinates(argv[2],literal,original);if(argc==4)q::write_coordinate_metadata(argv[3],argv[2],coordinates);::printf("App372 bootstrap original input written: primary101 outside2 total103 sites11\n");return 0;}
  CHECK372(argc==1);q::phase="exact-selected-policy";selected_policy();q::phase="fresh-distinct-experiment";fresh_initialization();q::phase="failed-new-owner-cleanup";failed_new_owner();q::phase="old-range-and-owner-preserved";legacy_separation();::printf("App372 bootstrap/native originals PASS primary101 outside2 nonzero_UA=1 legacy_range_preserved=1 separate_PLAN_and_WP=1\n");
}
