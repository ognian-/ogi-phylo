#pragma once
#include "io_query.hpp"
#include <ogi_phylo/larch3_workspace.hpp>

namespace app369_io {
namespace l=ogi_phylo::larch3;
inline l::workspace_options workspace_options(){l::workspace_options out{};out.aggregate_bytes=2*old::mib*1024;out.controller_bytes=out.working_bytes=out.score_bytes=out.output_bytes=out.seed_bytes=out.merge_bytes=64*old::mib;out.max_node_site_work=old::work;out.tile_sites=4;return out;}
inline l::rs_fold_handle load(l::workspace& w,const char* name,const char* file){error e{};l::object_handle raw{};l::rs_fold_handle out{};l::resident_rs_fold_report report{};IO369(w.load("raw",file,raw,e)&&w.create_rs_fold(name,raw,rs_normalization::input_order_left_comb,{old::work},out,report,e)&&report.published&&w.drop_graph(raw,e));return out;}
struct workspace_fixture {
  l::rs_fold_handle source{};l::rs_part_bank_handle bank{};l::rs_conditional_chart_builder_handle builder{};
  void setup(l::workspace& w,const char* directory){
    char file[1024]{};path(file,directory,"workspace-source.pb");old::write(file,old::make_tree(),old::data{1});source=load(w,"carrier",file);error e{};char leaf[40]{};old::name(0,leaf);l::resident_rs_part_bank_report bank_report{};
    IO369(w.begin_rs_part_bank("bank",source,{{reinterpret_cast<const uint8_t*>(leaf),strlen(leaf)},16},old::family(),l::rs_part_bank_mode::partitioned,bank,bank_report,e));
    for(unsigned n=1;n<=3;++n){char name[64]{};IO369(snprintf(name,sizeof name,"workspace-donor-%u.pb",n)>0);path(file,directory,name);old::write(file,old::make_tree(n),old::data{1});const auto donor=load(w,"donor",file);l::resident_rs_part_bank_chart_add_report report{};IO369(w.add_rs_part_bank_chart(bank,donor,16,16,old::calls(),report,e)&&w.drop_rs_fold(donor,e));erase(file);}
    const auto* fold=w.rs_fold_view(source,e);IO369(fold);rs_conditional_port_spec plan[7]{};old::plan(*fold,plan);l::resident_rs_conditional_builder_report report{};IO369(w.begin_rs_conditional_chart_builder("builder",bank,plan,7,{4,16},old::family(),builder,report,e));
  }
  void retire(l::workspace& w){error e{};IO369(w.drop_rs_conditional_chart_builder(builder,e)&&w.retire_rs_part_bank(bank,e)&&w.drop_rs_fold(source,e));}
};
inline l::resident_rs_local_domain_report inspect(l::workspace& w,l::rs_local_domain_handle handle){error e{};l::resident_rs_local_domain_report out{};IO369(w.inspect_rs_local_domain(handle,out,e));return out;}
inline rs_local_query_summary summary(l::workspace& w,l::rs_local_domain_handle handle){error e{};rs_local_query_summary out{};IO369(w.inspect_rs_local_query(handle,out,e));return out;}
inline void workspace_equal(const l::resident_rs_local_domain_report& a,const l::resident_rs_local_domain_report& b){
  IO369(a.domain.allowances.work_spent==b.domain.allowances.work_spent&&a.domain.allowances.persistence_spent==b.domain.allowances.persistence_spent&&a.domain.revision==b.domain.revision&&a.domain.loci==b.domain.loci&&a.domain.next_rng==b.domain.next_rng&&a.domain.score==b.domain.score&&a.domain.ua==b.domain.ua);
}
inline l::resident_rs_local_retirement_report inventory(l::workspace& w,l::rs_local_domain_handle handle){
  const auto before=inspect(w,handle);error e{};l::resident_rs_local_retirement_report out{};IO369(w.inspect_rs_local_domain_retirement(handle,old::calls(),out,e)&&out.completed&&out.current_root_topologies&&out.all_root_topologies>=out.current_root_topologies&&out.extra_topologies==out.all_root_topologies-out.current_root_topologies);
  const auto after=inspect(w,handle);IO369(before.domain.allowances.work_spent==after.domain.allowances.work_spent&&after.domain.allowances.persistence_spent==plus(before.domain.allowances.persistence_spent,out.work));return out;
}
inline void workspace_guards(const char* directory){
  memory_budget memory{256*old::mib},foreign_memory{256*old::mib};{
    l::workspace w{memory,workspace_options()},foreign{foreign_memory,workspace_options()};workspace_fixture fixture{};fixture.setup(w,directory);error e{};
    l::rs_local_domain_handle handle{};l::resident_rs_local_domain_report begun{};IO369(w.begin_rs_local_domain("local",fixture.builder,{},31,old::policy(2,1),old::allowances(),handle,begun,e));
    const auto before=inspect(w,handle);const auto previous=summary(w,handle);l::resident_rs_local_query_report refused{};
    IO369(foreign.query_rs_local_domain(handle,before.domain.revision,query_limits(),refused,e)==rs_scaffold_outcome::unavailable&&!refused.query.attempted&&!refused.query.work);
    IO369(w.query_rs_local_domain(handle,before.domain.revision+1,query_limits(),refused,e)==rs_scaffold_outcome::unavailable&&!refused.query.attempted&&!refused.query.work);
    workspace_equal(before,inspect(w,handle));summary_equal(previous,summary(w,handle));
    l::rs_fold_handle alias{};l::resident_rs_local_domain_report finished{};IO369(w.finish_rs_local_domain("owned_alias",handle,alias,finished,e));const auto held=inventory(w,handle);IO369(held.root_handles>0);
    const auto start=inspect(w,handle);l::resident_rs_local_query_report queried{};const auto outcome=w.query_rs_local_domain(handle,start.domain.revision,query_limits(),queried,e);
    IO369(outcome!=rs_scaffold_outcome::unavailable&&queried.query.finished&&queried.query.retained&&!queried.query.secondary.current);
    const auto end=inspect(w,handle);IO369(end.domain.loci==start.domain.loci&&end.domain.next_rng==start.domain.next_rng&&end.domain.allowances.work_spent==plus(start.domain.allowances.work_spent,queried.query.work)&&end.domain.allowances.persistence_spent==start.domain.allowances.persistence_spent);
    IO369(queried.common.reserved_bytes==start.reserved_bytes&&queried.query.secondary.limit==start.budgets[3].limit_bytes);
    const auto& untouched=start.budgets[3];const auto& context=end.budgets[3];IO369(untouched.current_bytes==0&&context.current_bytes==0&&context.allocations==untouched.allocations&&context.tracked_copy_bytes==untouched.tracked_copy_bytes&&context.peak_bytes==untouched.peak_bytes&&context.scratch_peak_bytes==untouched.scratch_peak_bytes);
    uint64_t actual_copies=queried.query.secondary.copy_bytes;
    for(unsigned n=0;n<8;++n){IO369(end.budgets[n].current_bytes<=end.budgets[n].peak_bytes&&end.budgets[n].peak_bytes<=end.budgets[n].limit_bytes&&end.budgets[n].tracked_copy_bytes>=start.budgets[n].tracked_copy_bytes);actual_copies=plus(actual_copies,end.budgets[n].tracked_copy_bytes-start.budgets[n].tracked_copy_bytes);}
    IO369(queried.query.copy_bytes==actual_copies);
    char archive[1024]{};path(archive,directory,"workspace-query.local");l::resident_rs_local_persistence_report saved{};IO369(w.checkpoint_rs_local_domain(handle,archive,persistence(),saved,e));const auto saved_summary=summary(w,handle);const auto stale=handle;
    IO369(w.drop_rs_local_domain(handle,e));fixture.retire(w);
    uint64_t extra{};l::rs_local_domain_handle restored{};IO369(w.restore_rs_local_domain("local",archive,persistence(),extra,restored,saved,e)&&restored.generation!=stale.generation);summary_equal(saved_summary,summary(w,restored));
    const auto restored_before=inspect(w,restored);IO369(w.query_rs_local_domain(stale,restored_before.domain.revision,query_limits(),refused,e)==rs_scaffold_outcome::unavailable&&!refused.query.attempted&&!refused.query.work);workspace_equal(restored_before,inspect(w,restored));
    const auto current_inventory=inventory(w,restored);IO369(current_inventory.current_root_topologies==1&&current_inventory.root_handles>=2&&current_inventory.all_root_topologies>=current_inventory.current_root_topologies);
    IO369(w.drop_rs_local_domain(restored,e));const auto* view=w.rs_fold_view(alias,e);IO369(view);old::verify(*view,old::make_tree(),old::data{1});IO369(w.drop_rs_fold(alias,e));
    l::workspace_snapshot empty{};IO369(w.list_objects(empty,e)&&!empty.private_owned_bytes&&!empty.private_reserved_bytes&&!empty.fold_count&&!empty.graph_count&&!empty.has_part_bank);
  }IO369(!memory.current()&&!foreign_memory.current());
}
} // namespace app369_io
