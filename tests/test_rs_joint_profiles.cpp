#include "rs_joint_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS joint profiles:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct classes {uint64_t count{},site[8]{},weight[8]{};};
classes dense_classes(const ef::configuration& data){classes out{};
  for(uint64_t site=0;site<data.sites;++site){uint64_t selected=none;
    for(uint64_t id=0;id<out.count;++id){bool equal=data.reference[site]==data.reference[out.site[id]];
      for(unsigned leaf=0;leaf<6;++leaf)equal=equal&&data.masks[leaf][site]==data.masks[leaf][out.site[id]];if(equal){selected=id;break;}}
    if(selected==none){selected=out.count++;out.site[selected]=site;}++out.weight[selected];
  }return out;
}
rs_joint_limits batch_limits(){rs_joint_limits out{};out.branch_and_bound=false;out.response_cache_cells=0;out.bound_completion=false;out.candidate_completion=false;out.reduce_dominated=false;return out;}
void fixed(rs_fold& out,memory_budget& owner,const char* shape,const ef::configuration& data,bool collision){
  memory_budget raw{16*mib};graph source{};rs_fold_metrics prepared{};error err{};
  CHECK(cf::fixture(source,{.memory=&raw},err,shape,jf::direct_domain(data))&&out.initialize(source,{.memory=&owner,.force_hash_collisions=collision},{},prepared,err));
}
void unite(rs_fold& out,memory_budget& owner,const rs_fold& a,const rs_fold& b,memory_budget& query,bool collision){error err{};rs_union_metrics report{};CHECK(out.union_from(a,b,{.memory=&owner,.force_hash_collisions=collision},query,{},report,err));CHECK(!query.current());}
struct response {uint64_t baseline{};uint8_t masks[8]{};};
response direct_profile(const char* shape,const ef::configuration& data,const classes& global){response out{};
  for(uint64_t id=0;id<global.count;++id){const auto row=ef::exhaustive(shape,data,global.site[id]);uint64_t minimum=none;uint8_t mask{};
    for(unsigned state=0;state<4;++state){if(row.inside[state]<minimum){minimum=row.inside[state];mask=0;}if(row.inside[state]==minimum)mask|=uint8_t(1u<<state);}
    out.baseline+=global.weight[id]*minimum;out.masks[id]=mask;
  }return out;
}
bool same_masks(const response& a,const response& b,uint64_t count){for(uint64_t i=0;i<count;++i)if(a.masks[i]!=b.masks[i])return false;return true;}
struct reduction {bool keep[8][2][64]{};uint64_t alternatives{},groups{},removed{},retained{};};
reduction independent_reduction(const rs_fold& grammar,const ef::configuration& data,const jf::derivations& raw){
  reduction out{};const auto global=dense_classes(data);error err{};rs_form_view root{};CHECK(grammar.form_view(grammar.root_form(),root,err)&&root.partition_count<=8);
  for(uint64_t p=0;p<root.partition_count;++p){rs_partition_ref partition{};rs_partition_view pv{};CHECK(grammar.partition_at(grammar.root_form(),p,partition,err)&&grammar.partition_view(partition,pv,err)&&pv.slot_count==2);
    for(uint64_t s=0;s<2;++s){rs_slot_ref slot{};rs_slot_view sv{};CHECK(grammar.slot_at(partition,s,slot,err)&&grammar.slot_view(slot,sv,err)&&sv.alternative_count<=64);response profiles[64]{};
      for(uint64_t a=0;a<sv.alternative_count;++a){rs_form_ref ref{};char shape[128]{};CHECK(grammar.alternative_at(slot,a,ref,err)&&jf::fixed_display(grammar,ref,shape,err));profiles[a]=direct_profile(shape,data,global);}
      uint64_t kept{};for(uint64_t a=0;a<sv.alternative_count;++a){bool dominated{};
        for(uint64_t b=0;b<sv.alternative_count;++b)if(same_masks(profiles[a],profiles[b],global.count)&&(profiles[b].baseline<profiles[a].baseline||(profiles[b].baseline==profiles[a].baseline&&b<a))){dominated=true;break;}
        out.keep[p][s][a]=!dominated;kept+=!dominated;
      }
      if(sv.alternative_count>1){out.alternatives+=sv.alternative_count;out.groups+=kept;out.removed+=sv.alternative_count-kept;}
    }
  }
  for(uint64_t id=0;id<raw.count;++id)out.retained+=out.keep[raw.partitions[id]][0][raw.choices[id][0]]&&out.keep[raw.partitions[id]][1][raw.choices[id][1]];
  return out;
}
void empty(const rs_fold& witness,const rs_joint_metrics& r){CHECK(!witness.usable()&&!r.prepared&&!r.completed&&!r.optimal&&!r.verified&&!r.score&&!r.ua_score&&!r.verification.completed&&!r.verification.score&&!r.verification.ua_score);}
void profile_zero(const rs_joint_metrics& r){CHECK(!r.profile_alternatives&&!r.profile_groups&&!r.profile_removed&&!r.profile_hash_cells&&!r.profile_comparisons&&!r.profile_equality_passes&&!r.profile_work);}
void verify(const rs_fold& grammar,const rs_fold& winner,const ef::configuration& data,const rs_joint_limits& limits,const rs_joint_metrics& r,memory_budget& query){
  error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));const auto expected=jf::exhaustive(raw,data);const auto profile=independent_reduction(grammar,data,raw);const auto global=dense_classes(data);
  CHECK(r.status==rs_status::complete&&r.completed&&r.prepared&&r.optimal&&r.verified&&winner.usable());
  CHECK(r.derivations==raw.count&&r.retained_derivations==(limits.reduce_profiles?profile.retained:raw.count)&&r.derivations_scored==r.retained_derivations);
  CHECK(r.score==expected.total&&r.ua_score==expected.ua&&r.selected_derivation==expected.ordinal&&r.selected_partition==raw.partitions[expected.ordinal]);
  CHECK(jf::topology(winner,raw.trees[expected.ordinal],err)&&r.verification.completed&&r.verification.score==expected.total&&r.verification.ua_score==expected.ua);
  CHECK(r.classes==global.count&&r.classes_completed==global.count&&r.class_derivation_cells==global.count*r.retained_derivations);
  CHECK(r.batch_capacity&&r.batch_capacity<=64&&r.batch_capacity<=limits.batch_derivations&&r.batches==(r.retained_derivations+r.batch_capacity-1)/r.batch_capacity);
  const auto profile_passes=limits.reduce_profiles&&profile.alternatives?1+r.profile_equality_passes:0;
  const auto passes=r.batches+profile_passes;const auto width=global.count<limits.tile_classes?global.count:limits.tile_classes;
  CHECK(r.max_tile_classes==width&&r.tiles==((global.count+width-1)/width)*passes&&r.node_class_cells==r.reachable_forms*global.count*passes);
  CHECK(r.reachable_forms==ef::reachable(grammar,grammar.root_form(),err));
  if(limits.reduce_profiles&&profile.alternatives){CHECK(r.profile_alternatives==profile.alternatives&&r.profile_groups==profile.groups&&r.profile_removed==profile.removed&&r.profile_hash_cells==profile.alternatives*global.count&&r.profile_work&&r.work>=r.profile_work);}
  else profile_zero(r);
  rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);CHECK(!query.current());
}
uint64_t full_envelopes(const rs_fold& grammar,const ef::configuration& data){
  memory_budget query{16*mib};error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));const auto global=dense_classes(data);uint64_t expected{};
  {buffer<rs_envelope_row> rows{};rs_envelope_metrics metrics{};CHECK(grammar.envelopes(query,{},rows,metrics,err)&&metrics.completed&&rows.size()==global.count);
    for(uint64_t id=0;id<global.count;++id){uint64_t inside[4]{none,none,none,none},message[4]{none,none,none,none};
      for(uint64_t alternative=0;alternative<raw.count;++alternative){const auto row=ef::exhaustive(raw.trees[alternative],data,global.site[id]);for(unsigned state=0;state<4;++state){if(row.inside[state]<inside[state])inside[state]=row.inside[state];if(row.message[state]<message[state])message[state]=row.message[state];}}
      uint64_t best=none;CHECK(rows[id].representative_site==global.site[id]+1&&rows[id].weight==global.weight[id]);
      for(unsigned state=0;state<4;++state){CHECK(rows[id].inside[state]==inside[state]&&rows[id].message[state]==message[state]);const auto cost=inside[state]+uint64_t(state!=data.reference[global.site[id]]);if(cost<best)best=cost;}expected+=best*global.weight[id];
    }CHECK(metrics.relaxed_total==expected);
  }CHECK(!query.current());return expected;
}
void matrix(const rs_fold& grammar,const ef::configuration& data,bool collision){
  const bool reductions[]{false,true};const uint64_t tiles[]{1,4},batches[]{1,3,1000};memory_budget out{16*mib},query{16*mib};
  const auto before=full_envelopes(grammar,data);
  for(bool reduction:reductions)for(auto tile:tiles)for(auto batch:batches){rs_fold winner{};error err{};rs_joint_limits limits=batch_limits();limits.reduce_profiles=reduction;limits.tile_classes=tile;limits.batch_derivations=batch;rs_joint_metrics report{};
    CHECK(winner.optimize_root_from(grammar,{.memory=&out,.force_hash_collisions=collision},query,limits,report,err));verify(grammar,winner,data,limits,report,query);
  }
  CHECK(!out.current()&&!query.current()&&full_envelopes(grammar,data)==before);
}
constexpr const char* left_right="(((a,b),c),((d,e),f))";
constexpr const char* alternate="((a,(b,c)),(d,(e,f)))";
constexpr const char* quartet_a="(((a,b),(c,d)),(e,f))";
constexpr const char* quartet_b="(((a,c),(b,d)),(e,f))";
ef::configuration quartets(unsigned first_weight,unsigned second_weight){ef::configuration data{};data.sites=first_weight+second_weight;CHECK(data.sites<=8);
  for(uint64_t site=0;site<data.sites;++site){data.reference[site]=0;const uint8_t first[]{1,1,2,2,1,1},second[]{1,2,1,2,1,1};for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=site<first_weight?first[leaf]:second[leaf];}return data;
}
void exact_profiles_weighted_shifts_and_raw_ties(){
  stage="all-A duplicate derivations versus topologies";const bool collisions[]{false,true};
  for(bool collision:collisions){memory_budget a_memory{16*mib},b_memory{16*mib},copy_memory{16*mib},u_memory{16*mib},v_memory{16*mib},cross_memory{16*mib},w_memory{16*mib},query{16*mib};
    {const auto data=jf::observations(jf::scenario::tie);rs_fold a{},b{},copy{},u{},v{};fixed(a,a_memory,left_right,data,collision);fixed(b,b_memory,alternate,data,collision);fixed(copy,copy_memory,left_right,data,collision);unite(u,u_memory,a,b,query,collision);unite(v,v_memory,u,copy,query,collision);
      jf::derivations raw{};uf::language distinct{};error err{};CHECK(jf::enumerate_current(v,raw,err)&&raw.count==9&&uf::enumerate(v,v.root_form(),distinct,err)&&distinct.count==4);const auto profiles=independent_reduction(v,data,raw);CHECK(profiles.retained==1&&profiles.alternatives==6&&profiles.groups==2&&profiles.removed==4);matrix(v,data,collision);matrix(a,data,collision);
      rs_fold cross{},w{};fixed(cross,cross_memory,"(((a,d),e),((b,c),f))",data,collision);unite(w,w_memory,v,cross,query,collision);jf::derivations across{};CHECK(jf::enumerate_current(w,across,err)&&across.count==10&&independent_reduction(w,data,across).retained==2);matrix(w,data,collision);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!copy_memory.current()&&!u_memory.current()&&!v_memory.current()&&!cross_memory.current()&&!w_memory.current()&&!query.current());
  }
  stage="gap and mixed direct products";const jf::scenario scenarios[]{jf::scenario::gap,jf::scenario::mixed};
  for(auto scenario:scenarios)for(bool collision:collisions){memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},cross_memory{16*mib},v_memory{16*mib},query{16*mib};
    {const auto data=jf::observations(scenario);rs_fold a{},b{},u{},cross{},v{};fixed(a,a_memory,left_right,data,collision);fixed(b,b_memory,alternate,data,collision);unite(u,u_memory,a,b,query,collision);jf::derivations raw{};error err{};CHECK(jf::enumerate_current(u,raw,err)&&raw.count==4);
      if(scenario==jf::scenario::mixed){const uint64_t totals[]{19,21,16,21};for(unsigned i=0;i<4;++i)CHECK(cf::full_score(raw.trees[i],jf::direct_domain(data)).total==totals[i]);}
      else CHECK(full_envelopes(u,data)==7&&jf::exhaustive(raw,data).total==9);matrix(u,data,collision);
      fixed(cross,cross_memory,"(((a,d),e),((b,c),f))",data,collision);unite(v,v_memory,u,cross,query,collision);matrix(v,data,collision);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!cross_memory.current()&&!v_memory.current()&&!query.current());
  }
  stage="opposing per-class minima with equal attached profiles";const unsigned weights[][2]{{1,1},{1,2},{2,1}};
  for(const auto& pair:weights)for(bool collision:collisions){const auto data=quartets(pair[0],pair[1]);const auto first=ef::exhaustive("((a,b),(c,d))",data,0),other=ef::exhaustive("((a,c),(b,d))",data,0);
    // Raw I rows are not a constant shift; the incoming unit-edge M rows are.
    const uint64_t i0[]{1,1,2,2},i1[]{2,2,4,4},m0[]{1,1,2,2},m1[]{2,2,3,3};for(unsigned state=0;state<4;++state)CHECK(first.inside[state]==i0[state]&&other.inside[state]==i1[state]&&first.message[state]==m0[state]&&other.message[state]==m1[state]);
    const auto global=dense_classes(data);const auto a_profile=direct_profile("((a,b),(c,d))",data,global),b_profile=direct_profile("((a,c),(b,d))",data,global);CHECK(global.count==2&&same_masks(a_profile,b_profile,2)&&a_profile.masks[0]==3&&a_profile.masks[1]==3&&a_profile.baseline==pair[0]+2*pair[1]&&b_profile.baseline==2*pair[0]+pair[1]);
    memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};
    {rs_fold a{},b{},u{};fixed(a,a_memory,quartet_a,data,collision);fixed(b,b_memory,quartet_b,data,collision);unite(u,u_memory,a,b,query,collision);jf::derivations raw{};error err{};CHECK(jf::enumerate_current(u,raw,err));const auto exact=jf::exhaustive(raw,data);CHECK(exact.ordinal==(pair[0]<pair[1]?2:0)&&exact.total==(pair[0]==pair[1]?3:4)&&full_envelopes(u,data)==pair[0]+pair[1]);matrix(u,data,collision);}
    CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
  stage="early/late-only profile mismatch across tiles";const bool orders[]{false,true};
  for(bool reversed:orders){auto data=jf::observations(jf::scenario::tie);data.sites=2;const auto changed=reversed?0:1;data.masks[0][changed]=data.masks[1][changed]=2;memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};
    {rs_fold a{},b{},u{};fixed(a,a_memory,left_right,data,true);fixed(b,b_memory,alternate,data,true);unite(u,u_memory,a,b,query,true);jf::derivations raw{};error err{};CHECK(jf::enumerate_current(u,raw,err)&&independent_reduction(u,data,raw).retained==2);matrix(u,data,true);}CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
  stage="TOTAL tie preserves earlier UA1 source";auto data=jf::observations();data.sites=1;const uint8_t masks[]{1,1,2,2,1,2};for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][0]=masks[leaf];memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};
  {rs_fold a{},b{},u{};fixed(a,a_memory,left_right,data,true);fixed(b,b_memory,alternate,data,true);unite(u,u_memory,a,b,query,true);jf::derivations raw{};error err{};CHECK(jf::enumerate_current(u,raw,err));const auto original=cf::full_score(raw.trees[0],jf::direct_domain(data)),later=cf::full_score(raw.trees[2],jf::direct_domain(data));CHECK(original.total==3&&original.ua==1&&later.total==3&&!later.ua);matrix(u,data,true);}
  CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
}
bool reached(unsigned phase,const rs_joint_metrics& r){
  if(phase==0)return r.profile_hash_cells!=0;if(phase==1)return r.profile_equality_passes!=0;
  if(phase==2)return r.class_derivation_cells!=0;if(phase==3)return r.materialized_nodes!=0;return r.verification.work!=0;
}
void phase_censors_are_never_witnesses(){
  stage="phase work/query/output/cancel censors";memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib},out{16*mib};
  {const auto data=jf::observations();rs_fold a{},b{},grammar{};fixed(a,a_memory,left_right,data,true);fixed(b,b_memory,alternate,data,true);unite(grammar,u_memory,a,b,query,true);
    rs_joint_limits limits=batch_limits();limits.batch_derivations=1;limits.tile_classes=1;rs_joint_metrics full{};error err{};uint64_t query_peak{},output_peak{};
    {memory_budget measured_query{16*mib},measured_out{16*mib};{rs_fold winner{};CHECK(winner.optimize_root_from(grammar,{.memory=&measured_out},measured_query,limits,full,err));query_peak=measured_query.peak();output_peak=measured_out.peak();verify(grammar,winner,data,limits,full,measured_query);}CHECK(!measured_query.current()&&!measured_out.current());}
    CHECK(full.profile_hash_cells&&full.profile_equality_passes&&full.verification.work&&query_peak&&output_peak);
    const auto denied=[&](uint64_t cap)->rs_joint_metrics{auto bounded=limits;bounded.work.max_work=cap;rs_joint_metrics report{};
      {rs_fold witness{};CHECK(!witness.optimize_root_from(grammar,{.memory=&out},query,bounded,report,err)&&err.code==errc::resource_limit&&report.status==rs_status::incomplete&&report.work<=cap);empty(witness,report);}
      CHECK(!query.current()&&!query.scratch_current()&&!out.current()&&grammar.usable());return report;
    };
    CHECK(!denied(0).work);denied(full.work-1);const auto verification_cut=denied(full.work-full.verification.work);CHECK(verification_cut.materialized_nodes&&!verification_cut.verification.completed);
    // Discover deterministic admission boundaries from metered counters rather
    // than assuming one work unit has a fixed wall-time or instruction cost.
    for(unsigned phase=0;phase<5;++phase){uint64_t low{},high=full.work;
      while(high-low>1){const auto middle=low+(high-low)/2;const auto report=denied(middle);if(reached(phase,report))high=middle;else low=middle;}
      CHECK(high<full.work&&!reached(phase,denied(low))&&reached(phase,denied(high)));
    }
    {memory_budget exact_query{query_peak},exact_out{output_peak};{rs_fold winner{};auto exact=limits;exact.work.max_work=full.work;rs_joint_metrics report{};CHECK(winner.optimize_root_from(grammar,{.memory=&exact_out},exact_query,exact,report,err));verify(grammar,winner,data,exact,report,exact_query);CHECK(report.work==full.work);}CHECK(!exact_query.current()&&!exact_out.current());}
    {memory_budget tiny_query{query_peak-1};{rs_fold denied_output{};rs_joint_metrics report{};CHECK(!denied_output.optimize_root_from(grammar,{.memory=&out},tiny_query,limits,report,err)&&err.code==errc::resource_limit&&report.status==rs_status::incomplete);empty(denied_output,report);}CHECK(!tiny_query.current()&&!out.current());}
    {memory_budget tiny_output{output_peak-1};{rs_fold denied_output{};rs_joint_metrics report{};CHECK(!denied_output.optimize_root_from(grammar,{.memory=&tiny_output},query,limits,report,err)&&err.code==errc::resource_limit&&report.status==rs_status::incomplete);empty(denied_output,report);}CHECK(!query.current()&&!tiny_output.current());}
    {ogi::stop_source stop{};CHECK(stop.request_stop());auto stopped=limits;stopped.cancellation=stop.get_token();rs_fold denied_output{};rs_joint_metrics report{};CHECK(!denied_output.optimize_root_from(grammar,{.memory=&out},query,stopped,report,err)&&report.cancelled&&report.status==rs_status::incomplete);empty(denied_output,report);}
    {auto invalid=limits;invalid.batch_derivations=0;rs_fold denied_output{};rs_joint_metrics report{};CHECK(!denied_output.optimize_root_from(grammar,{.memory=&out},query,invalid,report,err)&&report.status==rs_status::invalid);empty(denied_output,report);}
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!out.current()&&!query.current());
}
void bounded_batches_without_product_sized_storage(){
  stage="4096 raw products with bounded scalar batches";memory_budget construction{16*mib},out{16*mib};memory_budget owners[63],input_owners[64];constexpr const char* pressure_shape="(a,b)";
  {const auto data=jf::observations(jf::scenario::tie);rs_fold inputs[64]{},tree[63]{};
    // Normal union deduplicates identical qualified forms. Independent input
    // backings supply64 distinct alternatives in EACH singleton root slot.
    for(unsigned i=0;i<64;++i)fixed(inputs[i],input_owners[i],pressure_shape,data,true);
    for(unsigned i=0;i<32;++i)unite(tree[i],owners[i],inputs[2*i],inputs[2*i+1],construction,true);
    unsigned begin{},count=32,next=32;
    while(count>1){const auto level=next;for(unsigned i=0;i<count/2;++i){unite(tree[next],owners[next],tree[begin+2*i],tree[begin+2*i+1],construction,true);++next;}begin=level;count/=2;}
    CHECK(next==63);const auto& grammar=tree[62];CHECK(grammar.metrics().parent_depth==6);error shape_error{};rs_partition_ref partition{};rs_partition_view partition_view{};
    CHECK(grammar.partition_at(grammar.root_form(),0,partition,shape_error)&&grammar.partition_view(partition,partition_view,shape_error)&&partition_view.slot_count==2);
    for(unsigned s=0;s<2;++s){rs_slot_ref slot{};rs_slot_view view{};CHECK(grammar.slot_at(partition,s,slot,shape_error)&&grammar.slot_view(slot,view,shape_error)&&view.alternative_count==64);}
    const bool reductions[]{false,true};const uint64_t batches[]{1,1000};
    for(bool reduction:reductions)for(auto batch:batches){memory_budget query{16*mib};rs_joint_limits limits=batch_limits();limits.reduce_profiles=reduction;limits.batch_derivations=batch;limits.max_derivations=4096;rs_joint_metrics report{};error err{};
      {rs_fold winner{};CHECK(winner.optimize_root_from(grammar,{.memory=&out},query,limits,report,err));CHECK(report.completed&&report.verified&&report.optimal&&report.derivations==4096&&report.retained_derivations==(reduction?1:4096)&&report.derivations_scored==report.retained_derivations&&!report.selected_derivation&&!report.score&&!report.ua_score&&report.reachable_forms==129&&jf::topology(winner,pressure_shape,err));
        CHECK(report.batch_capacity==(reduction||batch==1?1:64)&&report.batches==(report.retained_derivations+report.batch_capacity-1)/report.batch_capacity&&report.classes==1&&report.classes_completed==1&&report.class_derivation_cells==report.retained_derivations);
        const auto passes=report.batches+(reduction?1+report.profile_equality_passes:0);CHECK(report.tiles==passes&&report.node_class_cells==report.reachable_forms*passes);
        if(reduction)CHECK(report.profile_alternatives==128&&report.profile_groups==2&&report.profile_removed==126&&report.profile_hash_cells==128);else profile_zero(report);
        // The retired eager totals[D] block alone needed65536bytes. The full
        // measured query peak here, including metadata and verification, fits
        // below that charge, in both reduced and exhaustive bounded modes.
        CHECK(query.peak()<4096*16&&query.current()==0);
        printf("profile batch pressure reduced=%u raw=%llu retained=%llu capacity=%llu batches=%llu forms=%llu query_peak_bytes=%llu work=%llu\n",unsigned(reduction),static_cast<unsigned long long>(report.derivations),static_cast<unsigned long long>(report.retained_derivations),static_cast<unsigned long long>(report.batch_capacity),static_cast<unsigned long long>(report.batches),static_cast<unsigned long long>(report.reachable_forms),static_cast<unsigned long long>(query.peak()),static_cast<unsigned long long>(report.work));
        rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&!score.score&&!score.ua_score);
      }CHECK(!query.current()&&!out.current());
    }
    {memory_budget query{16*mib};rs_fold denied_output{};rs_joint_limits limits=batch_limits();limits.max_derivations=4095;rs_joint_metrics report{};error err{};CHECK(!denied_output.optimize_root_from(grammar,{.memory=&out},query,limits,report,err)&&report.status==rs_status::incomplete);empty(denied_output,report);CHECK(!report.profile_hash_cells&&!query.current());}
  }CHECK(!construction.current()&&!out.current());for(const auto& owner:owners)CHECK(!owner.current());for(const auto& owner:input_owners)CHECK(!owner.current());
}
void source_retired_reduced_witness_checkpoint(){
  stage="owned reduced winner after source retirement";const auto data=quartets(1,2);memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},out{16*mib},query{16*mib},writer{65552},reload_graph{8*mib},reload_fold{8*mib};
  char path[]="/tmp/ogi-rs-profile-checkpoint-XXXXXX";const auto descriptor=mkstemp(path);CHECK(descriptor>=0&&!close(descriptor)&&!unlink(path));
  {rs_fold winner{};error err{};
    {rs_fold a{},b{},grammar{};fixed(a,a_memory,quartet_a,data,true);fixed(b,b_memory,quartet_b,data,true);unite(grammar,u_memory,a,b,query,true);rs_joint_limits limits=batch_limits();limits.batch_derivations=1;limits.tile_classes=1;rs_joint_metrics report{};CHECK(winner.optimize_root_from(grammar,{.memory=&out},query,limits,report,err));verify(grammar,winner,data,limits,report,query);CHECK(report.retained_derivations==1&&report.selected_derivation==2&&report.score==4&&!report.ua_score);}
    CHECK(a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==4&&!score.ua_score&&jf::topology(winner,quartet_b,err));
    rs_checkpoint_metrics checkpoint{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},checkpoint,err)&&checkpoint.completed&&checkpoint.verified&&checkpoint.published&&checkpoint.source_score.score==4&&checkpoint.reload_score.score==4&&!checkpoint.reload_score.ua_score);CHECK(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
    memory_budget repeated_memory{16*mib};
    {rs_fold copy{};rs_joint_metrics report{};CHECK(copy.optimize_root_from(winner,{.memory=&repeated_memory},query,batch_limits(),report,err)&&report.derivations==1&&report.retained_derivations==1&&report.score==4);profile_zero(report);}
    CHECK(!repeated_memory.current());
  }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!out.current()&&!query.current()&&!unlink(path));
}
} // namespace
int main(){exact_profiles_weighted_shifts_and_raw_ties();phase_censors_are_never_witnesses();bounded_batches_without_product_sized_storage();source_retired_reduced_witness_checkpoint();puts("RS joint complete profiles: exact raw-order weighted reduction, bounded exhaustive batches and independently verified owned witnesses hold");}
