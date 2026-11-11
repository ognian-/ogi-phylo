#include "bootstrap_fixture.hpp"
#include <unistd.h>
namespace q=app372_bootstrap;using namespace ogi_phylo;using namespace ogi_phylo::larch3;
namespace {
struct coordinates{uint64_t primary{},preorder{};};
coordinates same_pb_coordinates(const char* path,const q::tree& literal,const q::data& input){
  memory_budget main{256*q::mib};coordinates out{};
  {
    workspace mapping{main,q::workspace_options()};object_handle raw{};rs_fold_handle fold{};resident_rs_fold_report report{};error e{};
    CHECK372(mapping.load("raw",path,raw,e)&&mapping.create_rs_fold("coordinates",raw,rs_normalization::input_order_left_comb,{q::work},fold,report,e));
    const auto* f=mapping.rs_fold_view(fold,e);CHECK372(f);q::verify(*f,literal,input);
    out.primary=q::cut(*f,q::members(literal,literal.primary));out.preorder=q::preorder(*f,out.primary);CHECK372(out.primary!=out.preorder);
    // These are deterministic value coordinates reconstructed from this exact
    // binary PB. They do not claim an alias or identity across two owners.
  }
  CHECK372(!main.current());return out;
}
void bootstrap(const char* path){
  const auto literal=q::make_tree();q::data input{};q::write_native(path,literal,input);const auto coordinates=same_pb_coordinates(path,literal,input);
  memory_budget main{256*q::mib};
  {
    workspace ws{main,q::workspace_options()};error e{};rs_local_domain_handle handle{};resident_rs_local_domain_report report{};
    const rs_conditional_port_spec plan[]{{coordinates.primary,rs_conditional_port_role::mandatory}};
    CHECK372(ws.begin_rs_local_experiment("fresh",path,plan,1,{101,300},coordinates.primary,19,q::policy(2),q::allowance(113,227),handle,report,e));
    CHECK372(report.published&&report.domain.ready&&report.domain.retained&&report.domain.leaves==103&&report.domain.ports==1&&report.domain.legacy_donors==0&&report.domain.loci==0);
    CHECK372(report.experiment_input_opened&&report.experiment_loaded&&report.experiment_finalized&&report.experiment_preparation.prepared&&report.experiment_verification.completed);
    CHECK372(report.domain.allowances.work_limit==q::work&&report.domain.allowances.persistence_limit==q::work);
    CHECK372(report.domain.allowances.work_spent==q::plus(113,report.domain.work));
    CHECK372(report.domain.allowances.persistence_spent==q::plus(227,report.experiment_persistence_work));
    CHECK372(report.experiment_persistence_work==q::plus(5,q::plus(report.experiment_preparation.work,report.experiment_verification.work)));
    const auto expected=q::score(literal,input);CHECK372(report.domain.score==expected.total&&report.domain.ua==expected.ua);
    const auto admitted_nodes=q::minimum(100000,q::workspace_options().max_search_nodes);CHECK372(admitted_nodes==4096);
    rs_locus_trajectory_limits saved{};rs_local_experiment_geometry geometry{};const bool inspected=ws.inspect_rs_local_domain_policy(handle,saved,geometry,e);
    const bool matches=saved.experiment==rs_locus_experiment_kind::moderate&&saved.search.starts==10&&saved.search.perturbations==16&&saved.search.local.cut_batch==8&&saved.search.local.max_nodes==admitted_nodes&&saved.max_loci==2&&geometry.local_nodes==599&&geometry.raw_moves==358801&&geometry.per_locus_trials==10764030&&geometry.cumulative_trials==12672320&&geometry.maximum_history_members==600;
    if(!inspected||!matches){
      ::fprintf(stderr,"App372 workspace policy mismatch inspected=%u error=%u:%s primary=%llu preorder=%llu leaves103 requested_loci2 source_cap100000 preset_cap100000 expected_search_nodes=%llu expected_moderate_starts10_depth16_batch8_geometry599/358801/10764030/12672320/600\n",unsigned(inspected),unsigned(e.code),e.message?e.message:"",(unsigned long long)coordinates.primary,(unsigned long long)coordinates.preorder,(unsigned long long)admitted_nodes);
      ::fprintf(stderr,"App372 saved experiment=%u domain=%u endpoint_storage=%u max_loci=%llu leaves=%llu..%llu retain=%llu starts=%llu sweeps=%llu perturbations=%llu keys=%llu donors=%llu nodes=%llu moves=%llu trials=%llu workers=%u factor=%u WORK=%llu classes=%llu tile=%llu\n",unsigned(saved.experiment),unsigned(saved.domain),unsigned(saved.endpoint_storage),(unsigned long long)saved.max_loci,(unsigned long long)saved.whole.min_leaves,(unsigned long long)saved.whole.max_leaves,(unsigned long long)saved.whole.retain_per_locus,(unsigned long long)saved.search.starts,(unsigned long long)saved.search.max_sweeps,(unsigned long long)saved.search.perturbations,(unsigned long long)saved.search.max_keys,(unsigned long long)saved.search.max_donors,(unsigned long long)saved.search.local.max_nodes,(unsigned long long)saved.search.local.max_moves,(unsigned long long)saved.search.local.max_trials,saved.search.local.workers,unsigned(saved.search.local.factor_invariant_patterns),(unsigned long long)saved.search.local.kernel.work.max_work,(unsigned long long)saved.search.local.kernel.max_classes,(unsigned long long)saved.search.local.kernel.tile_classes);
      ::fprintf(stderr,"App372 geometry local_nodes=%llu raw_moves=%llu per_locus_trials=%llu cumulative_trials=%llu maximum_history_members=%llu\n",(unsigned long long)geometry.local_nodes,(unsigned long long)geometry.raw_moves,(unsigned long long)geometry.per_locus_trials,(unsigned long long)geometry.cumulative_trials,(unsigned long long)geometry.maximum_history_members);
    }
    CHECK372(inspected);CHECK372(matches);
    const auto before=report.domain;resident_rs_local_domain_report rejected{};rs_local_domain_handle ignored{};
    CHECK372(!ws.begin_rs_local_experiment("replacement",path,plan,1,{101,300},coordinates.primary,23,q::policy(1),q::allowance(0,0),ignored,rejected,e));
    CHECK372(ws.inspect_rs_local_domain(handle,report,e));q::same_boundary(report.domain,before);
    workspace_snapshot inventory{};CHECK372(ws.list_objects(inventory,e)&&inventory.has_local_domain&&inventory.fold_count==0&&inventory.graph_count==0);
    rs_fold_handle result{};CHECK372(ws.finish_rs_local_domain("detached",handle,result,report,e));CHECK372(ws.drop_rs_local_domain(handle,e));
    const auto* carrier=ws.rs_fold_view(result,e);CHECK372(carrier);q::verify(*carrier,literal,input);CHECK372(ws.drop_rs_fold(result,e));CHECK372(ws.list_objects(inventory,e)&&!inventory.has_local_domain&&!inventory.fold_count&&!inventory.graph_count);
    CHECK372(!ws.inspect_rs_local_domain(handle,report,e));
  }
  CHECK372(!main.current());
}
void failed_phase_prefixes(const char* path){
  const auto literal=q::make_tree();const auto coordinates=same_pb_coordinates(path,literal,q::data{});
  for(uint64_t extra=0;extra<4;++extra){memory_budget main{256*q::mib};{
    workspace ws{main,q::workspace_options()};error e{};rs_local_domain_handle handle{};resident_rs_local_domain_report m{};const rs_conditional_port_spec plan[]{{coordinates.primary,rs_conditional_port_role::mandatory}};
    auto allowance=q::allowance(113,227);allowance.persistence_limit=227+extra;
    CHECK372(!ws.begin_rs_local_experiment("no_P",path,plan,1,{101,300},coordinates.primary,19,q::policy(1),allowance,handle,m,e));CHECK372(!m.published&&m.domain.allowances.persistence_spent<=allowance.persistence_limit);
    CHECK372(m.experiment_input_opened==(extra>=1));CHECK372(m.experiment_loaded==(extra>=2));CHECK372(m.experiment_finalized==(extra>=3));
    CHECK372(!m.experiment_preparation.prepared&&!m.experiment_verification.completed);
    workspace_snapshot inventory{};CHECK372(ws.list_objects(inventory,e)&&!inventory.has_local_domain&&!inventory.fold_count&&!inventory.graph_count);
  }CHECK372(!main.current());}
}
}
int main(int argc,char** argv){CHECK372(argc==2);q::phase="direct-PB-bootstrap-and-independent-ID-members";bootstrap(argv[1]);q::phase="exact-entered-P-phase-prefixes";failed_phase_prefixes(argv[1]);CHECK372(::unlink(argv[1])==0);::printf("App372 workspace bootstrap originals PASS one_PB explicit_actual_IDs initial_WP exact_phase_P no_refill cleanup\n");}
