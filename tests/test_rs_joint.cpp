#include "rs_joint_fixture.hpp"
#include <ogi_phylo/rs_context.hpp>
#include <stdlib.h>
using namespace ogi_phylo;
namespace {
namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;constexpr uint64_t mib=uint64_t{1}<<20;
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS joint:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
rs_joint_limits exhaustive_limits(){rs_joint_limits limits{};limits.reduce_profiles=false;limits.branch_and_bound=false;limits.response_cache_cells=0;limits.bound_completion=false;limits.candidate_completion=false;return limits;}
void fixed(rs_fold& fold,memory_budget& memory,const ef::configuration& data){memory_budget raw{32*mib};graph g{};error err{};rs_fold_metrics metrics{};
  CHECK(ef::fixture(g,{.memory=&raw},err,data)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},{},metrics,err));}
void joined(rs_fold& fold,const rs_fold& a,const rs_fold& b,memory_budget& memory,memory_budget& query){error err{};rs_union_metrics report{};CHECK(fold.union_from(a,b,{.memory=&memory,.force_hash_collisions=true},query,{},report,err));}
void zero(const rs_fold& out,const rs_joint_metrics& r){CHECK(!out.usable()&&!r.prepared&&!r.completed&&!r.optimal&&!r.verified&&!r.score&&!r.ua_score&&!r.verification.score&&!r.verification.ua_score);}
void verify(const rs_fold& source,const rs_fold& result,const ef::configuration& data,const rs_joint_metrics& report,memory_budget& query){error err{};jf::derivations displays{};
  CHECK(jf::enumerate_current(source,displays,err));const auto oracle=jf::exhaustive(displays,data);CHECK(oracle.ordinal!=cf::none&&report.completed&&report.prepared&&report.optimal&&report.verified&&report.status==rs_status::complete);
  CHECK(report.derivations==displays.count&&report.derivations_scored==displays.count&&report.selected_derivation==oracle.ordinal&&report.selected_partition==displays.partitions[oracle.ordinal]);
  CHECK(report.score==oracle.total&&report.ua_score==oracle.ua&&report.verification.completed&&report.verification.score==oracle.total&&report.verification.ua_score==oracle.ua);
  CHECK(result.usable()&&!result.metrics().root_union&&result.metrics().direct_parents==1&&result.metrics().parent_depth==1&& &result.observations()==&source.observations());
  CHECK(jf::topology(result,displays.trees[oracle.ordinal],err)&&report.materialized_nodes==result.node_count()&&report.materialized_partitions==result.partition_count()&&report.materialized_slots==result.slot_count()&&report.materialized_alternatives==result.alternative_count());
  rs_score_metrics independently_scored{};CHECK(result.score({},independently_scored,err,&query)&&independently_scored.completed&&independently_scored.score==oracle.total&&independently_scored.ua_score==oracle.ua);
  CHECK(report.classes==source.observations().class_count()&&report.classes_completed==report.classes&&report.class_derivation_cells==report.classes*report.derivations&&report.sites==data.sites);
  CHECK(report.reachable_forms==ef::reachable(source,source.root_form(),err)&&report.node_class_cells==report.reachable_forms*report.classes);
  CHECK(report.topology_copy_bytes==result.node_count()*sizeof(rs_fold_node)+result.partition_count()*sizeof(rs_fold_partition)+result.slot_count()*sizeof(rs_fold_slot)+result.alternative_count()*sizeof(uint64_t));
}
void gap_mixed_tiles_and_crossing(){const jf::scenario modes[]{jf::scenario::gap,jf::scenario::mixed};
  for(auto mode:modes){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},cross_memory{32*mib},v_memory{32*mib},out{32*mib},query{32*mib};
    {auto data=jf::observations(mode),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);joined(u,a,b,u_memory,query);
      const uint64_t tiles[]{1,4};for(auto tile:tiles){rs_fold winner{};rs_joint_limits limits=exhaustive_limits();limits.tile_classes=tile;rs_joint_metrics report{};error err{};
        const auto a_copies=a_memory.tracked_copy_bytes(),b_copies=b_memory.tracked_copy_bytes(),u_copies=u_memory.tracked_copy_bytes();
        CHECK(winner.optimize_root_from(u,{.memory=&out},query,limits,report,err));verify(u,winner,data,report,query);CHECK(report.derivations==4&&report.tiles==(tile==1?2:1));
        CHECK(a_memory.tracked_copy_bytes()==a_copies&&b_memory.tracked_copy_bytes()==b_copies&&u_memory.tracked_copy_bytes()==u_copies&&report.node_class_cells==42);
        if(mode==jf::scenario::gap){CHECK(report.score==9&&jf::topology(winner,uf::product_trees[2],err));buffer<rs_envelope_row> rows{};rs_envelope_metrics relaxation{};
          CHECK(u.envelopes(query,{},rows,relaxation,err)&&relaxation.relaxed_total==7&&relaxation.relaxed_total<report.score);}
        else CHECK(report.score==16&&report.selected_derivation==2&&jf::topology(winner,uf::product_trees[2],err));}
      auto crossed=data;crossed.topology.crossing=true;rs_fold cross{},v{},winner{};fixed(cross,cross_memory,crossed);joined(v,u,cross,v_memory,query);error err{};rs_joint_metrics report{};
      CHECK(winner.optimize_root_from(v,{.memory=&out},query,exhaustive_limits(),report,err));verify(v,winner,data,report,query);CHECK(report.derivations==5&&report.root_partitions==2&&report.score<=(mode==jf::scenario::gap?9:16));
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!cross_memory.current()&&!v_memory.current()&&!out.current()&&!query.current());}
}
void duplicate_derivations_and_first_ties(){memory_budget a_memory{32*mib},b_memory{32*mib},copy_memory{32*mib},u_memory{32*mib},v_memory{32*mib},out{32*mib},query{32*mib};
  {auto data=jf::observations(jf::scenario::tie),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},copy{},u{},v{};fixed(a,a_memory,data);fixed(b,b_memory,other);fixed(copy,copy_memory,data);
    joined(u,a,b,u_memory,query);joined(v,u,copy,v_memory,query);jf::derivations displays{};error err{};CHECK(jf::enumerate_current(v,displays,err)&&displays.count==9);
    uf::language distinct{};CHECK(uf::enumerate(v,v.root_form(),distinct,err)&&distinct.count==4);rs_fold winner{};rs_joint_metrics report{};
    CHECK(winner.optimize_root_from(v,{.memory=&out},query,exhaustive_limits(),report,err));verify(v,winner,data,report,query);CHECK(report.derivations==9&&!report.selected_derivation&&!report.score&&!report.ua_score&&jf::topology(winner,uf::product_trees[0],err));
    rs_fold denied{};rs_joint_limits limits=exhaustive_limits();limits.max_derivations=8;CHECK(!denied.optimize_root_from(v,{.memory=&out},query,limits,report,err));zero(denied,report);CHECK(report.status==rs_status::incomplete);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!copy_memory.current()&&!u_memory.current()&&!v_memory.current()&&!out.current()&&!query.current());
}
void total_ties_do_not_use_ua(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},out{32*mib},query{32*mib};
  {auto data=jf::observations();data.sites=1;const uint8_t masks[]{1,1,2,2,1,2};for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][0]=masks[leaf];auto other=data;other.topology.left=other.topology.right=1;
    rs_fold a{},b{},u{},winner{};fixed(a,a_memory,data);fixed(b,b_memory,other);joined(u,a,b,u_memory,query);error err{};jf::derivations displays{};CHECK(jf::enumerate_current(u,displays,err));
    const auto domain=jf::direct_domain(data);CHECK(cf::full_score(displays.trees[0],domain).total==3&&cf::full_score(displays.trees[0],domain).ua==1&&cf::full_score(displays.trees[2],domain).total==3&&!cf::full_score(displays.trees[2],domain).ua);
    rs_joint_metrics report{};CHECK(winner.optimize_root_from(u,{.memory=&out},query,exhaustive_limits(),report,err));verify(u,winner,data,report,query);CHECK(!report.selected_derivation&&report.score==3&&report.ua_score==1);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!out.current()&&!query.current());}
void complete_only_limits(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},out{32*mib},query{32*mib};
  {auto data=jf::observations(),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);joined(u,a,b,u_memory,query);error err{};rs_joint_metrics full{};
    {rs_fold winner{};CHECK(winner.optimize_root_from(u,{.memory=&out},query,exhaustive_limits(),full,err));verify(u,winner,data,full,query);}CHECK(!out.current()&&!query.current());
    for(unsigned v=0;v<9;++v){rs_joint_limits limits=exhaustive_limits();ogi::stop_source stop{};if(v==0)limits.work.max_work=full.work-1;if(v==1)limits.max_classes=1;if(v==2)limits.tile_classes=0;
      if(v==3)limits.max_derivations=3;if(v==4){CHECK(stop.request_stop());limits.cancellation=stop.get_token();}memory_budget tiny{64};
      load_options output{.memory=v==5?&tiny:&out};if(v==6)output.max_nodes=10;if(v==7)output.max_edges=9;if(v==8)output.root_boundary.genome.id=1;
      {rs_fold denied{};rs_joint_metrics report{};CHECK(!denied.optimize_root_from(u,output,query,limits,report,err));zero(denied,report);if(v==0)CHECK(report.work<=limits.work.max_work);if(v==4)CHECK(report.cancelled);}
      CHECK(!out.current()&&!tiny.current()&&!query.current()&&!query.scratch_current()&&u.usable());}
    {memory_budget tiny{64};rs_fold denied{};rs_joint_metrics report{};CHECK(!denied.optimize_root_from(u,{.memory=&out},tiny,exhaustive_limits(),report,err));zero(denied,report);}CHECK(!out.current());
    {rs_fold denied{};rs_joint_metrics report{};CHECK(!denied.optimize_root_from(u,{.memory=&a_memory},query,exhaustive_limits(),report,err));zero(denied,report);}
    {rs_fold winner{};rs_joint_metrics report{};CHECK(winner.optimize_root_from(u,{.memory=&out},query,exhaustive_limits(),report,err));verify(u,winner,data,report,query);}
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!out.current()&&!query.current());}
void source_free_flattened_witness(){memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},first_output{32*mib},second_output{32*mib},query{32*mib};
  {rs_fold second{};const rs_tree* original{};auto data=jf::observations(jf::scenario::mixed);error err{};
    {rs_fold winner{};
      {auto other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{};fixed(a,a_memory,data);fixed(b,b_memory,other);joined(u,a,b,u_memory,query);original=&a.observations();rs_joint_metrics report{};
        CHECK(winner.optimize_root_from(u,{.memory=&first_output},query,exhaustive_limits(),report,err));verify(u,winner,data,report,query);}
      CHECK(a_memory.current()&&!b_memory.current()&&!u_memory.current()&& &winner.observations()==original);rs_joint_metrics repeated{};
      CHECK(second.optimize_root_from(winner,{.memory=&second_output},query,exhaustive_limits(),repeated,err));verify(winner,second,data,repeated,query);CHECK(repeated.derivations==1&&repeated.score==16);
    }
    CHECK(a_memory.current()&&!first_output.current()&&!b_memory.current()&&!u_memory.current()&& &second.observations()==original);rs_score_metrics score{};CHECK(second.score({},score,err,&query)&&score.score==16);
    buffer<rs_envelope_row> rows{};rs_envelope_metrics envelopes{};CHECK(second.envelopes(query,{},rows,envelopes,err)&&envelopes.relaxed_total==score.score);
    memory_budget context_output{32*mib};rs_context context{};rs_context_metrics preparation{};CHECK(context.initialize(second,second.root(),context_output,query,{},preparation,err)&&preparation.identity_total==16&&preparation.baseline_ua==score.ua_score);
    memory_budget new_memory{32*mib},union_memory{32*mib};rs_fold other{},united{};auto crossed=data;crossed.topology.crossing=true;fixed(other,new_memory,crossed);rs_compat_metrics compatible{};
    CHECK(second.compatible_with(other,query,{},compatible,err)&&compatible.completed&&compatible.compatible);joined(united,second,other,union_memory,query);jf::derivations language{};CHECK(jf::enumerate_current(united,language,err)&&language.count==2);
    rs_envelope_metrics further{};buffer<rs_envelope_row> later{};CHECK(united.envelopes(query,{},later,further,err)&&further.relaxed_total<=16);
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!first_output.current()&&!second_output.current()&&!query.current());}
void masks_reference_classes_and_singletons(){
  {memory_budget a_memory{32*mib},b_memory{32*mib},u_memory{32*mib},out{32*mib},query{32*mib};
    {auto data=jf::observations(jf::scenario::ambiguous),other=data;other.topology.left=other.topology.right=1;rs_fold a{},b{},u{},winner{};fixed(a,a_memory,data);fixed(b,b_memory,other);joined(u,a,b,u_memory,query);rs_joint_metrics report{};error err{};
      CHECK(winner.optimize_root_from(u,{.memory=&out},query,exhaustive_limits(),report,err));verify(u,winner,data,report,query);CHECK(report.classes==5&&report.score==3&&report.ua_score==3);}
    CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!out.current()&&!query.current());}
  for(unsigned mask=1;mask<16;++mask)for(unsigned reference=0;reference<4;++reference){memory_budget raw{32*mib},source{32*mib},out{32*mib},query{32*mib};
    {auto data=jf::observations();data.sites=1;data.reference[0]=uint8_t(reference);data.masks[0][0]=uint8_t(mask);const auto domain=jf::direct_domain(data);graph g{};error err{};rs_fold fixed_leaf{},winner{};rs_fold_metrics prepared{};rs_joint_metrics report{};
      CHECK(cf::fixture(g,{.memory=&raw},err,"a",domain)&&fixed_leaf.initialize(g,{.memory=&source},{},prepared,err));CHECK(winner.optimize_root_from(fixed_leaf,{.memory=&out},query,exhaustive_limits(),report,err));verify(fixed_leaf,winner,data,report,query);
      CHECK(report.derivations==1&&report.selected_partition==cf::none&&!report.selected_slots&&report.materialized_nodes==1&&report.score==uint64_t(!(mask&(1u<<reference)))&&report.ua_score==report.score);}
    CHECK(!raw.current()&&!source.current()&&!out.current()&&!query.current());}
}
}
int main(){gap_mixed_tiles_and_crossing();duplicate_derivations_and_first_ties();total_ties_do_not_use_ua();complete_only_limits();source_free_flattened_witness();masks_reference_classes_and_singletons();
  puts("RS joint: exhaustive current derivations, mixed products, canonical TOTAL-only ties, independently verified fixed witnesses and flattened original observations hold");}
