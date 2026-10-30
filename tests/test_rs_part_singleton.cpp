#include "rs_part_partitions_fixture.hpp"
#include <ogi_phylo/rs_part_family.hpp>
#include <string.h>

using namespace ogi_phylo;
namespace {
namespace f=rs_part_partitions_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
[[noreturn]] void failed(const char* text,int line){fprintf(stderr,"singleton part family:%d %s\n",line,text);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
uint64_t members(const rs_fold& fold,uint64_t id){auto cursor=fold.begin_clade(id);uint64_t leaf{},bits{};while(fold.next_clade(cursor,leaf)){CHECK(leaf<8);bits|=uint64_t{1}<<leaf;}return bits;}
void topology(const rs_fold& fold,uint64_t id,const f::tree& tree,int expected){
  const auto* node=fold.node(id);const auto& want=tree.nodes[unsigned(expected)];CHECK(node&&members(fold,id)==f::members(tree,expected));
  if(want.leaf>=0){CHECK(node->logical_leaf==unsigned(want.leaf)&&!node->partition_count);return;}
  CHECK(node->partition_count==1);const auto* part=fold.partition(node->partitions_begin);CHECK(part&&part->slot_count==2);
  for(unsigned side=0;side<2;++side){const auto* slot=fold.slot(part->slots_begin+side);CHECK(slot&&slot->alternative_count==1);topology(fold,fold.alternative(slot->alternatives_begin),tree,side?want.right:want.left);}
}
void observations(const rs_fold& fold,const f::data& data){
  const auto classes=f::weighted_classes(data);error e{};CHECK(fold.node_count()==15&&fold.observations().leaf_count()==8&&fold.observations().site_count()==data.sites&&fold.observations().class_count()==classes.count);
  const auto reference=fold.observations().reference_identity();CHECK(reference.size==strlen(data.identity)&&!memcmp(reference.data,data.identity,reference.size));
  for(unsigned leaf=0;leaf<8;++leaf){char name[64]{};const auto length=snprintf(name,sizeof name,"family-complete-original-leaf-%c",'a'+int(leaf));const auto actual=fold.name(leaf);CHECK(length>0&&actual.size==unsigned(length)&&!memcmp(actual.data,name,size_t(length)));
    for(unsigned site=0;site<data.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,e)&&mask==data.masks[leaf][site]&&fold.observations().site_class(site+1)==classes.site_class[site]);}}
  for(unsigned c=0;c<classes.count;++c){const auto* row=fold.observations().class_info(c);CHECK(row&&row->representative_site==classes.representative[c]+1&&row->weight==classes.weight[c]&&row->reference==data.reference[classes.representative[c]]);}
}
void success(const rs_part_joint_metrics& r,const f::data& data,const f::objective& truth,unsigned mode,uint64_t baseline){
  const auto classes=f::classes(data);CHECK(r.status==rs_status::complete&&r.prepared&&r.completed&&r.optimal&&r.verified&&r.derivations==1&&r.partition_count==1&&r.partition_branches==1&&r.candidates_scored==1&&!r.covered_derivations&&r.selected_identity&&!r.selected_partition&&!r.selected_derivation&&!r.selected_partition_derivation&&!r.choices[0]&&!r.choices[1]&&!r.improved&&r.score==truth.total&&r.ua_score==truth.ua&&r.baseline_total==truth.total&&r.output_baseline_bytes==baseline);
  CHECK(r.bnb==(mode>0)&&r.cache_requested==(mode>1)&&r.bound_early_cut_requested==(mode>2)&&!r.cancelled&&r.left_branches==uint64_t(mode==0)&&!r.right_branches&&!r.bounds&&!r.pruned_prefixes&&!r.score_work&&!r.bound_work&&!r.tiles&&!r.max_tile_classes&&!r.node_class_cells);
  CHECK(!r.cache_prepared&&!r.right_cache_rows&&!r.right_cache_payload_bytes&&!r.right_cache_charge_bytes&&!r.right_cache_work&&!r.right_cache_tiles&&!r.right_cache_node_class_cells&&!r.right_topologies_prepared&&!r.right_cache_options_completed&&!r.right_cache_response_updates&&!r.right_cache_lookups&&!r.right_cache_partitions_prepared);
  CHECK(!r.bound_class_cells&&!r.bound_tiles&&!r.bound_checks&&!r.bound_early_cuts&&!r.bound_skipped_classes&&!r.bound_skipped_tiles&&!r.bound_tail_lower_bound&&!r.provisional_gains&&!r.incumbents_verified&&!r.incumbent_work&&!r.incumbent_score_work&&!r.incumbent_node_class_cells&&!r.incumbent_materialized_nodes&&!r.incumbent_topology_copy_bytes&&!r.temporary_restorations);
  CHECK(r.classes==classes&&r.identity_verifications==1&&r.identity_work&&r.identity_verification.completed&&r.identity_verification.nodes==15&&r.identity_verification.classes==classes&&r.identity_verification.score==truth.total&&r.identity_verification.ua_score==truth.ua);
  CHECK(r.final_display.completed&&r.final_display.materialized&&r.final_display.verified&&r.final_display.materialized_nodes==15&&r.final_display.verification.completed&&r.final_display.verification.nodes==15&&r.final_display.verification.classes==classes&&r.final_display.verification.score==truth.total&&r.final_display.verification.ua_score==truth.ua&&r.final_display.verification.work&&r.final_display.work>=r.final_display.verification.work);
  CHECK(r.work==1+r.left_branches+r.identity_work+r.final_display.work);
}
void withdrawn(const rs_part_joint_metrics& r){CHECK(r.status==rs_status::incomplete&&!r.completed&&!r.optimal&&!r.verified&&!r.score&&!r.ua_score&&!r.baseline_total&&r.selected_derivation==none&&r.selected_partition==none&&!r.selected_identity&&!r.improved&&!r.identity_verification.completed&&!r.identity_verification.score&&!r.identity_verification.ua_score&&!r.final_display.completed&&!r.final_display.materialized&&!r.final_display.verified&&!r.final_display.score&&!r.final_display.ua_score&&!r.final_display.verification.completed&&!r.final_display.verification.score&&!r.final_display.verification.ua_score);}
struct outcome {bool ok{};uint64_t query_peak{},output_peak{};rs_part_joint_metrics report{};};
outcome attempt(const rs_part_family& family,const f::data& data,const f::objective& truth,unsigned mode,rs_part_joint_limits limits,uint64_t query_bytes=16*mib,uint64_t output_bytes=16*mib){
  outcome out{};memory_budget query{query_bytes},output{output_bytes};
  {buffer<uint8_t> saved_query{query},saved_output{output};error e{};CHECK(saved_query.resize(11,e)&&saved_output.resize(37,e));const auto qb=query.current(),ob=output.current();
    {rs_fold result{};out.ok=family.optimize(result,{.memory=&output},query,limits,out.report,e);out.query_peak=query.peak();out.output_peak=output.peak();CHECK(query.current()==qb&&!query.scratch_current()&&out.report.work<=limits.kernel.work.max_work&&family.usable());
      if(out.ok){CHECK(e.code==errc::none);success(out.report,data,truth,mode,ob);topology(result,result.root(),f::display(),14);observations(result,data);}else{CHECK(e.code==errc::resource_limit&&!result.usable()&&output.current()==ob);withdrawn(out.report);}}
    CHECK(query.current()==qb&&output.current()==ob);}
  CHECK(!query.current()&&!output.current());return out;
}
void singleton(bool partitioned,unsigned mode){
  const auto data=f::observations(true);const auto tree=f::display();const auto truth=f::exhaustive(tree,data);CHECK(truth.total==20&&truth.ua==2&&f::classes(data)==6);
  memory_budget source_memory{32*mib},family_memory{16*mib},preparation_query{16*mib},query{16*mib},output{16*mib};
  {buffer<uint8_t> saved_output{output};error e{};CHECK(saved_output.resize(37,e));const auto baseline=output.current();
    {rs_fold retained{};
      {rs_part_family family{};
        {memory_budget raw{16*mib};graph input{};rs_fold carrier{};rs_fold_metrics fold_report{};CHECK(f::fixture(input,{.memory=&raw},e,tree,data,true)&&carrier.initialize(input,{.memory=&source_memory},rs_normalization::input_order_left_comb,{},fold_report,e));rs_part_family_metrics built{};
          const bool prepared=partitioned?family.initialize_partitioned(carrier,12,nullptr,0,family_memory,preparation_query,{},built,e):family.initialize(carrier,12,nullptr,0,family_memory,preparation_query,{},built,e);
          CHECK(prepared&&built.prepared&&built.seed_verified&&built.seed_verification.completed&&built.sources_checked==0&&built.pinned_sources==1&&built.partition_count==1&&built.slot_options[0]==1&&built.slot_options[1]==1&&built.derivations==1&&built.seed_score==truth.total&&built.seed_ua_score==truth.ua&&!preparation_query.current());}
        CHECK(source_memory.current()&&family.usable());rs_part_joint_limits limits{};limits.bnb=mode>0;limits.cache_right=mode>1;limits.bound_early_cut=mode>2;limits.kernel.tile_classes=1;
        const auto full=attempt(family,data,truth,mode,limits);CHECK(full.ok);auto exact=limits;exact.kernel.work.max_work=full.report.work;const auto tight=attempt(family,data,truth,mode,exact,full.query_peak,full.output_peak);CHECK(tight.ok&&tight.report.work==full.report.work);
        --exact.kernel.work.max_work;const auto late=attempt(family,data,truth,mode,exact);CHECK(!late.ok&&late.report.identity_verifications==1&&late.report.candidates_scored==1);
        auto capped=limits;capped.kernel.max_classes=f::classes(data)-1;const auto classes=attempt(family,data,truth,mode,capped);CHECK(!classes.ok&&!classes.report.identity_verifications&&!classes.report.identity_work);
        ogi::stop_source stopped{};CHECK(stopped.request_stop());capped=limits;capped.kernel.cancellation=stopped.get_token();const auto cancelled=attempt(family,data,truth,mode,capped);CHECK(!cancelled.ok&&cancelled.report.cancelled&&!cancelled.report.work&&!cancelled.report.identity_verifications&&!cancelled.report.partition_branches);
        CHECK(!attempt(family,data,truth,mode,limits,full.query_peak-1).ok&&!attempt(family,data,truth,mode,limits,16*mib,full.output_peak-1).ok);
        rs_part_joint_metrics result{};CHECK(family.optimize(retained,{.memory=&output},query,limits,result,e)&&!query.current());success(result,data,truth,mode,baseline);
      }
      CHECK(!family_memory.current()&&!preparation_query.current()&&retained.usable()&&source_memory.current());topology(retained,retained.root(),tree,14);observations(retained,data);rs_score_metrics scored{};CHECK(retained.score({},scored,e,&query)&&scored.completed&&scored.score==truth.total&&scored.ua_score==truth.ua&&!query.current());
    }
    CHECK(!source_memory.current()&&output.current()==baseline);}
  CHECK(!source_memory.current()&&!family_memory.current()&&!preparation_query.current()&&!query.current()&&!output.current());
}
}
int main(){for(unsigned partitioned=0;partitioned<2;++partitioned)for(unsigned mode=0;mode<4;++mode)singleton(partitioned!=0,mode);puts("singleton strict/partitioned p0: four policies, full seed/final verification, exact skipped work, censors and source-free owned outputs");}
