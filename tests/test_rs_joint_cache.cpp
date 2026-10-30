#include "rs_joint_fixture.hpp"
#include "../src/rs_envelope_internal.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace {
namespace jf=rs_joint_test;namespace ef=rs_envelope_test;namespace cf=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,cell_bytes=sizeof(rs_envelope_detail::message);
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS response cache:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
constexpr const char* first="(((a,b),c),((d,e),f))";
constexpr const char* second="(((a,c),b),((d,f),e))";
ef::configuration multiclass(){ef::configuration out{};out.sites=7;const uint8_t references[]{0,1,0,2,3,1,3};const uint8_t columns[][6]{{1,2,1,2,1,2},{2,1,2,1,2,1},{2,2,1,1,1,1},{1,2,2,1,1,1},{1,2,1,2,1,2},{2,1,2,1,2,1},{1,2,1,2,1,2}};
  for(unsigned site=0;site<7;++site){out.reference[site]=references[site];for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=columns[site][leaf];}return out;
}
rs_joint_limits replay_limits(){rs_joint_limits out{};out.bound_completion=false;out.candidate_completion=false;out.reduce_dominated=false;return out;}
void fixed(rs_fold& out,memory_budget& memory,const char* shape,const ef::configuration& data,bool collision){memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics report{};CHECK(cf::fixture(input,{.memory=&raw},err,shape,jf::direct_domain(data))&&out.initialize(input,{.memory=&memory,.force_hash_collisions=collision},{},report,err));}
void unite(rs_fold& out,memory_budget& memory,const rs_fold& a,const rs_fold& b,memory_budget& query,bool collision){error err{};rs_union_metrics report{};CHECK(out.union_from(a,b,{.memory=&memory,.force_hash_collisions=collision},query,{},report,err)&&!query.current());}
void zero_cache(const rs_joint_metrics& r){CHECK(!r.response_forms&&!r.response_cached_classes&&!r.response_capacity_cells&&!r.response_capacity_bytes&&!r.response_prepare_work&&!r.response_fill_cells&&!r.response_restore_cells&&!r.response_hit_tiles&&!r.response_copy_bytes&&!r.response_work&&!r.response_requests);}
struct outcome {rs_joint_metrics r{};uint64_t query_peak{},output_peak{},output_retained{};char tree[128]{};bool ok{};};
outcome attempt(const rs_fold& grammar,const ef::configuration& data,rs_joint_limits limits,uint64_t query_bytes=16*mib,uint64_t output_bytes=16*mib){memory_budget query{query_bytes},output{output_bytes};outcome result{};error err{};
  {buffer<uint8_t> saved{output};CHECK(saved.resize(37,err));const auto baseline=output.current();
    {rs_fold winner{};result.ok=winner.optimize_root_from(grammar,{.memory=&output},query,limits,result.r,err);result.query_peak=query.peak();result.output_peak=output.peak();
      if(result.ok){jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));const auto expected=jf::exhaustive(raw,data);const auto& r=result.r;CHECK(r.completed&&r.prepared&&r.optimal&&r.verified&&r.status==rs_status::complete&&r.derivations==raw.count&&r.selected_derivation==expected.ordinal&&r.score==expected.total&&r.ua_score==expected.ua&&r.derivations_scored+r.derivations_pruned==r.retained_derivations);
        CHECK(jf::fixed_display(winner,winner.root_form(),result.tree,err)&&!strcmp(result.tree,raw.trees[expected.ordinal])&&r.verification.completed&&r.verification.score==expected.total&&r.verification.ua_score==expected.ua);result.output_retained=output.current()-baseline;CHECK(query.tracked_copy_bytes()>=r.response_copy_bytes);
        rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==expected.total&&score.ua_score==expected.ua);
      }else CHECK(err.code==errc::resource_limit&&result.r.status==rs_status::incomplete&&!winner.usable()&&!result.r.completed&&!result.r.prepared&&!result.r.optimal&&!result.r.verified&&!result.r.score&&!result.r.ua_score&&!result.r.verification.completed&&!result.r.verification.score&&!result.r.verification.ua_score);
    }CHECK(output.current()==baseline&&!query.current()&&!query.scratch_current());
  }CHECK(!output.current()&&!query.current());return result;
}
void same_decisions(const outcome& a,const outcome& b){CHECK(a.ok&&b.ok&&!strcmp(a.tree,b.tree)&&a.output_retained==b.output_retained);
#define SAME(x) CHECK(a.r.x==b.r.x)
  SAME(derivations);SAME(retained_derivations);SAME(derivations_scored);SAME(derivations_pruned);SAME(selected_partition);SAME(selected_derivation);SAME(score);SAME(ua_score);SAME(classes);SAME(classes_completed);SAME(sites);SAME(logical_leaves);SAME(branched);SAME(prefixes_visited);SAME(prefixes_pruned);SAME(partial_prefixes_pruned);SAME(max_prefix_depth);SAME(bound_passes);SAME(bound_class_cells);SAME(class_derivation_cells);SAME(seed_derivations);SAME(seed_derivation);SAME(incumbent_attempts);SAME(incumbents_verified);SAME(incumbent_score_work);SAME(incumbent_materialized_nodes);SAME(incumbent_topology_copy_bytes);SAME(profile_alternatives);SAME(profile_groups);SAME(profile_removed);SAME(profile_hash_cells);SAME(profile_comparisons);SAME(profile_equality_passes);SAME(materialized_nodes);SAME(topology_copy_bytes);SAME(batches);SAME(batch_capacity);SAME(verification.work);
#undef SAME
}
uint64_t passes(const rs_joint_metrics& r){return (r.profile_alternatives?1+r.profile_equality_passes:0)+(r.branched?r.bound_passes+r.derivations_scored:r.batches);}
uint64_t prefix(uint64_t cap,uint64_t forms,uint64_t classes,uint64_t width){uint64_t selected{};const auto allowed=cap/forms;while(selected<classes){const auto remaining=classes-selected,count=remaining<width?remaining:width;if(count>allowed-selected)break;selected+=count;}return selected;}
void accounting(const outcome& out,const rs_joint_limits& limits,uint64_t forms,uint64_t occurrences){CHECK(out.ok);const auto& r=out.r;const auto q=passes(r),c=r.classes,w=c<limits.tile_classes?c:limits.tile_classes,total_tiles=(c+w-1)/w;
  if(!limits.response_cache_cells||r.derivations==1){zero_cache(r);CHECK(r.tiles==q*total_tiles&&r.node_class_cells==r.reachable_forms*c*q);return;}
  const auto cached=prefix(limits.response_cache_cells,forms,c,w),tiles=(cached+w-1)/w,cells=forms*cached;
  CHECK(r.response_forms==forms&&r.response_cached_classes==cached&&r.response_capacity_cells==cells&&r.response_capacity_cells<=limits.response_cache_cells);
  CHECK(r.response_requests==q*total_tiles&&r.response_hit_tiles==(q-1)*tiles&&r.tiles==total_tiles*q-r.response_hit_tiles&&r.node_class_cells==r.reachable_forms*(cached+q*(c-cached)));
  CHECK(r.response_fill_cells==cells&&r.response_restore_cells==(q-1)*cells&&r.response_copy_bytes==occurrences*sizeof(uint64_t)+(r.response_fill_cells+r.response_restore_cells)*cell_bytes);
  CHECK(r.response_capacity_bytes==occurrences*sizeof(uint64_t)+16+(cells?cells*cell_bytes+16:0)&&r.response_prepare_work&&r.response_work>=r.response_prepare_work&&r.work>=r.response_work);
}
uint64_t envelope(const rs_fold& grammar,const ef::configuration& data){memory_budget query{16*mib};error err{};jf::derivations raw{};CHECK(jf::enumerate_current(grammar,raw,err));uint64_t expected{};
  for(uint64_t site=0;site<data.sites;++site){auto single=data;single.sites=1;single.reference[0]=data.reference[site];for(unsigned leaf=0;leaf<6;++leaf)single.masks[leaf][0]=data.masks[leaf][site];expected+=jf::exhaustive(raw,single).total;}
  {buffer<rs_envelope_row> rows{};rs_envelope_metrics report{};CHECK(grammar.envelopes(query,{},rows,report,err)&&report.completed&&report.relaxed_total==expected);}CHECK(!query.current());return expected;
}
void matrix_boundaries(){stage="C5/W2/U4 exact whole-tile cache prefixes";const bool modes[]{false,true};const uint64_t caps[]{0,7,8,19,20};
  for(bool collision:modes){memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};const auto data=multiclass();
    {rs_fold a{},b{},grammar{};fixed(a,a_memory,first,data,collision);fixed(b,b_memory,second,data,collision);unite(grammar,u_memory,a,b,query,collision);const auto before=envelope(grammar,data);
      for(bool reduction:modes)for(bool branch:modes){rs_joint_limits limits=replay_limits();limits.reduce_profiles=reduction;limits.branch_and_bound=branch;limits.batch_derivations=3;limits.tile_classes=2;limits.response_cache_cells=0;const auto direct=attempt(grammar,data,limits);CHECK(direct.r.classes==5&&direct.r.reachable_forms==21);accounting(direct,limits,4,4);
        for(auto cap:caps){limits.response_cache_cells=cap;const auto actual=cap?attempt(grammar,data,limits):direct;same_decisions(direct,actual);accounting(actual,limits,4,4);
          if(!collision&&reduction&&branch&&(cap==0||cap==8||cap==20))printf("response_cache cap=%llu classes=%llu cached_classes=%llu forms=%llu raw=%llu retained=%llu scored=%llu pruned=%llu requests=%llu hits=%llu tiles=%llu node_cells=%llu work=%llu query_peak_bytes=%llu capacity_bytes=%llu\n",static_cast<unsigned long long>(cap),static_cast<unsigned long long>(actual.r.classes),static_cast<unsigned long long>(actual.r.response_cached_classes),static_cast<unsigned long long>(actual.r.response_forms),static_cast<unsigned long long>(actual.r.derivations),static_cast<unsigned long long>(actual.r.retained_derivations),static_cast<unsigned long long>(actual.r.derivations_scored),static_cast<unsigned long long>(actual.r.derivations_pruned),static_cast<unsigned long long>(actual.r.response_requests),static_cast<unsigned long long>(actual.r.response_hit_tiles),static_cast<unsigned long long>(actual.r.tiles),static_cast<unsigned long long>(actual.r.node_class_cells),static_cast<unsigned long long>(actual.r.work),static_cast<unsigned long long>(actual.query_peak),static_cast<unsigned long long>(actual.r.response_capacity_bytes));
        }
      }
      if(!collision){const uint64_t widths[]{1,3};for(auto width:widths){rs_joint_limits limits=replay_limits();limits.tile_classes=width;limits.response_cache_cells=0;const auto direct=attempt(grammar,data,limits);const uint64_t variants[]{width==1?uint64_t{8}:uint64_t{12},20,none};for(auto cap:variants){limits.response_cache_cells=cap;const auto actual=attempt(grammar,data,limits);same_decisions(direct,actual);accounting(actual,limits,4,4);}}}
      CHECK(envelope(grammar,data)==before);
    }CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
}
void tail_and_identity(){stage="cached-only and uncached-tail-only profile differences";const bool orders[]{false,true};
  for(bool late:orders){auto data=jf::observations(jf::scenario::tie);data.sites=5;const uint8_t changed[]{1,2,1,2,1,2};for(unsigned site=0;site<5;++site){const bool active=site==(late?4u:0u);data.reference[site]=uint8_t(active?0:(late?site:site-1));for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=active?uint8_t(changed[leaf]<<(late?2:0)):1;}
    memory_budget a_memory{16*mib},b_memory{16*mib},u_memory{16*mib},query{16*mib};{rs_fold a{},b{},grammar{};fixed(a,a_memory,first,data,true);fixed(b,b_memory,second,data,true);unite(grammar,u_memory,a,b,query,true);rs_joint_limits limits=replay_limits();limits.tile_classes=2;limits.response_cache_cells=0;const auto direct=attempt(grammar,data,limits);CHECK(direct.r.classes==5&&direct.r.retained_derivations==4);const uint64_t caps[]{16,20};for(auto cap:caps){limits.response_cache_cells=cap;const auto actual=attempt(grammar,data,limits);same_decisions(direct,actual);accounting(actual,limits,4,4);}}CHECK(!a_memory.current()&&!b_memory.current()&&!u_memory.current()&&!query.current());
  }
  stage="qualified FORM identity versus same clade and public alias dedup";const auto data=multiclass();memory_budget a_memory{16*mib},b_memory{16*mib},copy_memory{16*mib},u_memory{16*mib},v_memory{16*mib},w_memory{16*mib},query{16*mib};
  {rs_fold a{},b{},copy{},grammar{},alias_union{},copied_union{};fixed(a,a_memory,first,data,true);fixed(b,b_memory,second,data,true);fixed(copy,copy_memory,first,data,true);unite(grammar,u_memory,a,b,query,true);unite(alias_union,v_memory,grammar,a,query,true);unite(copied_union,w_memory,grammar,copy,query,true);
    rs_joint_limits limits=replay_limits();limits.tile_classes=2;limits.response_cache_cells=0;const auto original=attempt(grammar,data,limits),aliased=attempt(alias_union,data,limits);same_decisions(original,aliased);CHECK(aliased.r.derivations==4);limits.response_cache_cells=20;const auto cached_alias=attempt(alias_union,data,limits);same_decisions(aliased,cached_alias);accounting(cached_alias,limits,4,4);
    limits.response_cache_cells=0;const auto copied=attempt(copied_union,data,limits);CHECK(copied.r.derivations==9&&copied.r.reachable_forms==31);const uint64_t caps[]{12,30};for(auto cap:caps){limits.response_cache_cells=cap;const auto actual=attempt(copied_union,data,limits);same_decisions(copied,actual);accounting(actual,limits,6,6);}
  }CHECK(!a_memory.current()&&!b_memory.current()&&!copy_memory.current()&&!u_memory.current()&&!v_memory.current()&&!w_memory.current()&&!query.current());
}
void frontier_and_bypass(){stage="gap7<9 and earlier-UA1 controls";
  for(unsigned test=0;test<2;++test){auto data=jf::observations();if(test){data.sites=1;const uint8_t masks[]{1,1,2,2,1,2};for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][0]=masks[leaf];}memory_budget am{16*mib},bm{16*mib},um{16*mib},query{16*mib};
    {rs_fold a{},b{},u{};fixed(a,am,first,data,true);fixed(b,bm,"((a,(b,c)),(d,(e,f)))",data,true);unite(u,um,a,b,query,true);rs_joint_limits limits=replay_limits();limits.tile_classes=1;limits.response_cache_cells=0;const auto direct=attempt(u,data,limits);CHECK(envelope(u,data)==(test?3:7)&&direct.r.score==(test?3:9)&&direct.r.ua_score==(test?1:0));limits.response_cache_cells=4*direct.r.classes;const auto cached=attempt(u,data,limits);same_decisions(direct,cached);accounting(cached,limits,4,4);CHECK(envelope(u,data)==(test?3:7));}CHECK(!am.current()&&!bm.current()&&!um.current()&&!query.current());
  }
  stage="positive earliest retained seed2 across ROOT partitions";auto data=multiclass();data.sites=3;const uint8_t x[]{1,1,2,2,1,1},y[]{1,2,1,2,1,1};for(unsigned site=0;site<3;++site){data.reference[site]=0;for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=site?y[leaf]:x[leaf];}
  {memory_budget am{16*mib},bm{16*mib},um{16*mib},cm{16*mib},vm{16*mib},query{16*mib};{rs_fold a{},b{},u{},c{},v{};fixed(a,am,"(((a,b),(c,d)),(e,f))",data,true);fixed(b,bm,"(((a,c),(b,d)),(e,f))",data,true);unite(u,um,a,b,query,true);fixed(c,cm,"(((a,d),e),((b,c),f))",data,true);unite(v,vm,u,c,query,true);rs_joint_limits limits=replay_limits();limits.tile_classes=1;limits.response_cache_cells=0;const auto direct=attempt(v,data,limits);CHECK(direct.r.branched&&direct.r.seed_derivation==2&&direct.r.retained_derivations==2);limits.response_cache_cells=12;const auto cached=attempt(v,data,limits);same_decisions(direct,cached);accounting(cached,limits,6,6);}CHECK(!am.current()&&!bm.current()&&!um.current()&&!cm.current()&&!vm.current()&&!query.current());}
  stage="root leaf and fixed D1 cache bypass";const char* shapes[]{"a",first};for(const auto shape:shapes){memory_budget memory{16*mib};{rs_fold source{};const auto input=multiclass();fixed(source,memory,shape,input,true);rs_joint_limits limits=replay_limits();limits.tile_classes=2;limits.response_cache_cells=0;const auto direct=attempt(source,input,limits);limits.response_cache_cells=65536;const auto cached=attempt(source,input,limits);same_decisions(direct,cached);CHECK(cached.r.derivations==1);accounting(cached,limits,0,0);}CHECK(!memory.current());}
}
void censors_and_checkpoint(){stage="cache fill/replay work and byte fences";const auto data=multiclass();memory_budget am{16*mib},bm{16*mib},um{16*mib},query{16*mib};
  {rs_fold a{},b{},u{};fixed(a,am,first,data,true);fixed(b,bm,second,data,true);unite(u,um,a,b,query,true);rs_joint_limits limits=replay_limits();limits.tile_classes=2;limits.response_cache_cells=20;const auto full=attempt(u,data,limits);CHECK(full.ok&&full.r.response_fill_cells&&full.r.response_restore_cells);accounting(full,limits,4,4);
    auto exact=limits;exact.work.max_work=full.r.work;const auto bounded=attempt(u,data,exact,full.query_peak,full.output_peak);same_decisions(full,bounded);CHECK(bounded.r.work==full.r.work);
    auto short_work=limits;short_work.work.max_work=full.r.work-1;CHECK(!attempt(u,data,short_work).ok);CHECK(!attempt(u,data,limits,full.query_peak-1).ok);CHECK(!attempt(u,data,limits,16*mib,full.output_peak-1).ok);
    for(unsigned phase=0;phase<2;++phase){uint64_t low{},high=full.r.work;const auto reached=[&](const outcome& r){return phase?r.r.response_restore_cells!=0:r.r.response_fill_cells!=0;};
      while(high-low>1){const auto middle=low+(high-low)/2;auto cap=limits;cap.work.max_work=middle;const auto denied=attempt(u,data,cap);CHECK(!denied.ok&&denied.r.work<=middle);if(reached(denied))high=middle;else low=middle;}
      auto before=limits,after=limits;before.work.max_work=low;after.work.max_work=high;const auto x=attempt(u,data,before),y=attempt(u,data,after);CHECK(high<full.r.work&&!x.ok&&!y.ok&&!reached(x)&&reached(y)&&!y.r.materialized_nodes&&!y.r.score&&!y.r.ua_score);
      if(!phase)CHECK(y.r.response_fill_cells<8&&!y.r.response_cached_classes);else CHECK(y.r.response_restore_cells<8&&y.r.response_cached_classes==5&&!y.r.response_hit_tiles);
    }
    // The prepared21-node/tile2 plane is already live when the320-byte value
    // payload is admitted. Locate its byte fence without assuming total peak
    // belongs to the cache rather than later incumbent/final scratch.
    {uint64_t low{},high=full.query_peak;while(high-low>1){const auto middle=low+(high-low)/2;const auto trial=attempt(u,data,limits,middle);if(trial.r.response_capacity_cells)high=middle;else low=middle;}
      const auto denied=attempt(u,data,limits,low),admitted=attempt(u,data,limits,high);CHECK(!denied.ok&&denied.r.response_forms==4&&!denied.r.response_capacity_cells&&!denied.r.response_cached_classes&&denied.r.response_capacity_bytes==48&&!denied.r.response_requests&&admitted.r.response_capacity_cells==20);
    }
    {ogi::stop_source stop{};CHECK(stop.request_stop());auto cancelled=limits;cancelled.cancellation=stop.get_token();const auto denied=attempt(u,data,cancelled);CHECK(!denied.ok&&denied.r.cancelled);}
  }CHECK(!am.current()&&!bm.current()&&!um.current()&&!query.current());
  stage="source-retired cached winner and checkpoint";memory_budget output{16*mib},writer{65552},reload_graph{8*mib},reload_fold{8*mib};char path[]="/tmp/ogi-rs-cache-checkpoint-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {buffer<uint8_t> saved{output};error err{};CHECK(saved.resize(37,err));const auto baseline=output.current();{rs_fold winner{};{rs_fold a{},b{},u{};fixed(a,am,first,data,true);fixed(b,bm,second,data,true);unite(u,um,a,b,query,true);rs_joint_limits limits=replay_limits();limits.tile_classes=2;limits.response_cache_cells=20;rs_joint_metrics report{};CHECK(winner.optimize_root_from(u,{.memory=&output},query,limits,report,err)&&report.completed&&report.response_cached_classes==5);}
      CHECK(am.current()&&!bm.current()&&!um.current()&&!query.current());rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==16&&score.ua_score==3);rs_checkpoint_metrics report{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},report,err)&&report.completed&&report.verified&&report.published&&report.reload_score.score==16&&report.reload_score.ua_score==3);CHECK(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());}CHECK(output.current()==baseline);}
  CHECK(!am.current()&&!bm.current()&&!um.current()&&!query.current()&&!output.current()&&!unlink(path));
}
} // namespace
int main(){matrix_boundaries();tail_and_identity();frontier_and_bypass();censors_and_checkpoint();puts("RS root response cache: exact whole-tile policy, immutable FORM/class responses, actual work/copy accounting and owned resource honesty hold");}
