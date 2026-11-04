#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include "../src/rs_context_internal.hpp" // sizeof only; no production DP oracle.

namespace {
size_t injected_charge{},injected_other_charge{};unsigned injected_mode{},injected_matches{},injected_candidates{},injected_alternates{};
ogi_phylo::memory_budget* injected_memory{};uint64_t injected_minimum{};
ogi::stop_source* injected_stop{};
ogi_phylo::rs_spr_metrics* injected_report{};
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  if(injected_mode&&injected_report&&injected_memory&&injected_report->seed_verified&&
     injected_report->reuse_batch_capacity==2&&!injected_report->frozen_cache_bytes&&
     !injected_report->frozen_cache_init_work&&injected_memory->current()==injected_minimum&&
     (bytes==injected_charge||bytes==injected_other_charge)){
    if(bytes!=injected_charge)++injected_alternates;
    else if(++injected_candidates==1){++injected_matches;if(injected_mode==1)return nullptr;
      if(injected_mode==2&&injected_stop)(void)injected_stop->request_stop();}
  }
  return __real_malloc(bytes);
}
using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;namespace fixture=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
uint64_t successful{},incomplete{},geometries{},checkpoints{},phase_probes{};
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"frozen-cache SPR:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct truth {
  oracle::numeric tree;oracle::optimum best;uint64_t classes{},paths{},max_path{},empty_paths{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)},best{oracle::independent(tree,data)},classes{oracle::class_count(data,tree.leaves)} {
    for(unsigned cut=0;cut<tree.count;++cut){if(int(cut)==tree.root)continue;int bridge{};const auto rest=oracle::residual(tree,cut,bridge);unsigned live{};for(unsigned i=0;i<rest.count;++i)live+=rest.nodes[i].live;if(live<=1)continue;
      uint64_t path{};for(auto p=tree.nodes[unsigned(tree.nodes[cut].parent)].parent;p>=0;p=tree.nodes[unsigned(p)].parent)++path;
      paths+=path;if(path>max_path)max_path=path;if(!path)++empty_paths;
    }
  }
};
struct geometry {uint64_t copies{},repeated_copies{},singletons{},batches{},tiles{};};
geometry model(const truth& value,rs_spr_limits limits){
  const auto positive=value.best.eligible_cuts;
  const auto capacity=positive<limits.cut_batch?positive:limits.cut_batch;
  const auto width=value.classes<limits.tile_classes?value.classes:limits.tile_classes;
  geometry out{};out.tiles=(value.classes+width-1)/width;out.batches=positive?(positive+capacity-1)/capacity:0;
  out.copies=out.repeated_copies=positive*sizeof(uint64_t);uint64_t ordinal{};
  for(unsigned cut=0;cut<value.tree.count;++cut){if(int(cut)==value.tree.root)continue;int bridge{};const auto rest=oracle::residual(value.tree,cut,bridge);uint64_t nodes{};for(unsigned i=0;i<rest.count;++i)nodes+=rest.nodes[i].live;if(nodes<=1)continue;
    uint64_t path{};for(auto p=value.tree.nodes[unsigned(value.tree.nodes[cut].parent)].parent;p>=0;p=value.tree.nodes[unsigned(p)].parent)++path;
    const auto remaining=positive-(ordinal/capacity)*capacity;
    const bool singleton=(remaining<capacity?remaining:capacity)==1;
    const auto bytes=path*sizeof(uint64_t)+nodes*sizeof(rs_context_detail::fixed_node)+(nodes-1)*sizeof(uint64_t);
    out.copies+=(singleton?1:out.tiles)*bytes;out.repeated_copies+=out.tiles*bytes;out.singletons+=singleton;++ordinal;
  }
  CHECK(ordinal==positive);return out;
}
void observed(const rs_fold& fold,const fixture::domain& data,unsigned leaves){
  CHECK(fold.metrics().logical_leaves==leaves&&fold.observations().site_count()==data.sites&&fold.observations().class_count()==oracle::class_count(data,leaves));error err{};
  for(unsigned leaf=0;leaf<leaves;++leaf){char name[64]{};const auto length=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);CHECK(length>0&&fold.name(leaf).size==unsigned(length)&&!memcmp(fold.name(leaf).data,name,size_t(length)));
    for(uint64_t site=0;site<data.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}
  }
  uint64_t weights{};for(uint64_t c=0;c<fold.observations().class_count();++c){const auto* info=fold.observations().class_info(c);CHECK(info&&info->representative_site&&info->representative_site<=data.sites);const auto representative=info->representative_site-1;CHECK(info->reference==data.reference[representative]);uint64_t weight{};
    for(uint64_t site=0;site<data.sites;++site){bool equal=data.reference[site]==data.reference[representative];for(unsigned leaf=0;leaf<leaves;++leaf)equal=equal&&data.masks[leaf][site]==data.masks[leaf][representative];if(equal){++weight;CHECK(fold.observations().site_class(site+1)==c);}}
    CHECK(weight==info->weight);weights+=weight;
  }CHECK(weights==data.sites);
}
void initialize(rs_fold& fold,memory_budget& memory,const char* shape,const fixture::domain& data){memory_budget raw{16*mib};graph source{};error err{};rs_fold_metrics report{};CHECK(fixture::fixture(source,{.memory=&raw},err,shape,data)&&fold.initialize(source,{.memory=&memory,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},report,err));oracle::same_topology(fold,oracle::authored_tree(shape),true);}
void science(const rs_fold& winner,const rs_spr_metrics& r,const truth& value,const fixture::domain& data){
  CHECK(r.prepared&&r.seed_verified&&r.completed&&r.verified&&r.status==rs_status::complete&&r.seed_score==value.best.baseline&&r.seed_ua_score==value.best.baseline_ua&&r.score==value.best.score&&r.ua_score==value.best.ua&&r.selected_cut==value.best.cut&&r.selected_target==value.best.target&&r.cuts==value.best.cuts&&r.cuts_completed==r.cuts&&r.moves==value.best.moves&&r.moves_scored==r.moves&&r.improved==(value.best.cut!=none)&&r.plateau==(!r.improved&&r.moves!=0)&&!r.no_eligible&&r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score&&r.winner_attempts==uint64_t(r.improved)&&r.winner_verified==r.winner_attempts);
  CHECK(r.target_class_cells==value.classes*r.moves&&(r.outside_node_class_cells-r.frozen_outside_node_class_cells)==value.classes*value.best.residual_cells);oracle::same_topology(winner,value.best.tree);observed(winner,data,value.tree.leaves);
}
// Independent charge model for the held budget/buffer ABI and fixed-tree capacities.
uint64_t fixture_capacity(uint64_t required){uint64_t capacity=16;while(capacity<required)capacity*=2;return capacity;}
struct frozen_geometry {uint64_t tiles{},batches{},cells{},bytes{},tiled_bytes{},minimum{},fit{};bool cached{};};
frozen_geometry frozen_expected(uint64_t n,uint64_t classes,uint64_t positive,rs_spr_limits limits,uint64_t query_bytes){
  frozen_geometry out{};if(!positive)return out;const auto width=classes<limits.tile_classes?classes:limits.tile_classes,capacity=positive<limits.cut_batch?positive:limits.cut_batch;
  out.tiles=(classes+width-1)/width;out.batches=(positive+capacity-1)/capacity;
  uint64_t hash_capacity=16;while(n>hash_capacity/2)hash_capacity*=2;
  const auto prior=5*uint64_t{16}+fixture_capacity(n)*sizeof(rs_context_detail::fixed_node)+fixture_capacity(n-1)*sizeof(uint64_t)+hash_capacity*sizeof(uint64_t)+2*n*sizeof(uint64_t);
  out.tiled_bytes=10*uint64_t{16}+capacity*n*sizeof(uint64_t)+capacity*sizeof(uint64_t)+2*n*sizeof(uint64_t)+3*n*width*sizeof(rs_context_detail::message)+width*sizeof(rs_context_detail::cost_row)+n*sizeof(rs_context_detail::fixed_node)+(n-1)*sizeof(uint64_t);
  out.minimum=27+prior+out.tiled_bytes; // Required search-admission charge, including the11-byte sentinel/header; later publication may need more.
  out.cells=out.tiles*n*width;out.bytes=16+out.cells*(n<=4095?2:8);out.fit=out.minimum+out.bytes;
  out.cached=n<=(__UINT64_MAX__>>4)&&out.tiles>1&&out.batches>1&&query_bytes>=out.fit;return out;
}
struct outcome {bool ok{};rs_spr_metrics report{};uint64_t query_peak{},output_peak{},injections{};};
outcome sweep(const rs_fold& source,const truth& value,const fixture::domain& data,rs_spr_limits limits,uint64_t query_bytes=16*mib,uint64_t output_bytes=16*mib,unsigned fault=0){
  memory_budget query{query_bytes},output{output_bytes};outcome out{};ogi::stop_source stop{};
  {buffer<uint8_t> qkeep{query},okeep{output};error err{};CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(29+i);for(size_t i=0;i<37;++i)okeep[i]=uint8_t(61+i);const auto qb=query.current(),ob=output.current();
    if(fault){const auto cache=frozen_expected(value.tree.count,value.classes,value.best.eligible_cuts,limits,query_bytes);CHECK(cache.cached);injected_charge=size_t(cache.bytes);injected_other_charge=size_t(16+8*cache.cells);injected_memory=&query;injected_minimum=cache.minimum;injected_matches=0;injected_candidates=0;injected_alternates=0;injected_stop=&stop;injected_report=&out.report;if(fault==2)limits.cancellation=stop.get_token();injected_mode=fault;}
    {rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);out.injections=fault?injected_matches:0;if(fault){CHECK(out.injections==1&&injected_candidates==1&&!injected_alternates);injected_mode=0;injected_candidates=0;injected_alternates=0;injected_stop=nullptr;injected_report=nullptr;injected_memory=nullptr;injected_charge=0;injected_other_charge=0;injected_minimum=0;}out.query_peak=query.peak();out.output_peak=output.peak();auto& r=out.report;
      if(out.ok){
        // Independent held ABI geometry: header16,node48,message16,costrow32.
        const uint64_t oc_n=source.node_count(),oc_c=source.observations().class_count(),oc_k=value.best.eligible_cuts;
        uint64_t oc_i{},oc_q{},oc_charge{},oc_outside_charge{},oc_need{};bool oc_on=false;
        if(limits.reuse_inside&&oc_k){
          const auto oc_w=oc_c<limits.tile_classes?oc_c:limits.tile_classes;
          const auto oc_cap=oc_k<limits.cut_batch?oc_k:limits.cut_batch;
          const auto oc_t=(oc_c+oc_w-1)/oc_w;
          uint64_t oc_nc=16,oc_ec=16,oc_hc=16;
          while(oc_nc<oc_n)oc_nc*=2;while(oc_ec<oc_n-1)oc_ec*=2;while(oc_n>oc_hc/2)oc_hc*=2;
          const auto oc_prior=80+oc_nc*48+oc_ec*8+oc_hc*8+2*oc_n*8;
          const auto oc_buffers=160+oc_cap*oc_n*8+oc_cap*8+2*oc_n*8+3*oc_n*oc_w*16+oc_w*32+oc_n*48+(oc_n-1)*8;
          oc_i=oc_n*oc_w*oc_t;oc_q=oc_n*oc_c;oc_charge=16+oc_i*(oc_n<=4095?2:8);oc_outside_charge=16+oc_i*(oc_n<=4095?2:8);oc_need=27+oc_prior+oc_buffers+oc_charge+oc_outside_charge;
          oc_on=oc_n<=(__UINT64_MAX__>>4)&&oc_k>oc_cap&&oc_t>1&&query.limit()>=oc_need;
        }
        CHECK(r.frozen_outside_cache_bytes==(oc_on?oc_outside_charge:0)&&
              r.frozen_outside_cache_init_work==(oc_on?oc_i:0)&&
              r.frozen_outside_cache_encode_work==(oc_on?oc_q:0)&&
              r.frozen_outside_node_class_cells==(oc_on?oc_q:0)&&r.frozen_outside_cache_ready==oc_on&&
              r.frozen_outside_reuse_cells<=(oc_on?r.moves*r.classes:0));
        if(oc_on)CHECK(query.peak()>=oc_need);
        {
          uint64_t ic_batches{},ic_tiles{};bool ic_on=false;
          if(limits.reuse_inside&&oc_k){
            const auto ic_cap=oc_k<limits.cut_batch?oc_k:limits.cut_batch;
            const auto ic_w=oc_c<limits.tile_classes?oc_c:limits.tile_classes;
            ic_batches=(oc_k+ic_cap-1)/ic_cap;ic_tiles=(oc_c+ic_w-1)/ic_w;
            ic_on=oc_n<=(__UINT64_MAX__>>4)&&ic_batches>1&&ic_tiles>1&&
                  query.limit()>=oc_need-oc_outside_charge;
          }
          CHECK(r.frozen_cache_bytes==(ic_on?oc_charge:0)&&
                r.frozen_cache_init_work==(ic_on?oc_i:0)&&r.frozen_cache_ready==ic_on&&
                r.frozen_cache_hits==(ic_on?(ic_batches-1)*ic_tiles:0)&&
                r.frozen_cache_encode_work==(ic_on?oc_q:0));
        }
++successful;science(winner,r,value,data);CHECK(&winner.observations()==&source.observations());
        if(limits.reuse_inside){const auto wanted=model(value,limits);const auto cache=frozen_expected(value.tree.count,value.classes,value.best.eligible_cuts,limits,query_bytes);++geometries;CHECK(r.reuse_copy_bytes==wanted.copies&&r.reuse_plan_replays==value.best.eligible_cuts*wanted.tiles&&r.reuse_batches==wanted.batches&&r.frozen_node_class_cells==value.tree.count*value.classes*(cache.cached?1:wanted.batches)&&r.frozen_tiles==(cache.cached?1:wanted.batches)*wanted.tiles&&(r.reuse_buffer_bytes-r.frozen_outside_cache_bytes)==cache.tiled_bytes+(cache.cached?cache.bytes:0)&&r.frozen_cache_bytes==(cache.cached?cache.bytes:0)&&r.frozen_cache_init_work==(cache.cached?cache.cells:0)&&r.frozen_cache_hits==(cache.cached?(wanted.batches-1)*wanted.tiles:0)&&r.frozen_cache_ready==cache.cached&&r.patched_node_class_cells==value.paths*value.classes&&r.inside_node_class_cells==r.frozen_node_class_cells+r.patched_node_class_cells&&r.reuse_copy_bytes<=wanted.repeated_copies);if(wanted.singletons&&wanted.tiles>1)CHECK(r.reuse_copy_bytes<wanted.repeated_copies);}
        else CHECK(!r.reuse_enabled&&!r.reuse_copy_bytes&&!r.reuse_plan_work&&!r.reuse_plan_replays&&!r.frozen_node_class_cells&&!r.patched_node_class_cells&&!r.frozen_cache_bytes&&!r.frozen_cache_hits&&!r.frozen_cache_init_work&&!r.frozen_cache_ready);
      }else{++incomplete;CHECK(err.code==errc::resource_limit&&!winner.usable()&&r.status==rs_status::incomplete&&!r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&r.selected_cut==none&&r.selected_target==none&&!r.verification.completed&&r.work<=limits.work.max_work);}
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(29+i));for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(61+i));
  }CHECK(!query.current()&&!output.current());return out;
}
fixture::domain rich(){fixture::domain out{};out.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned c=0;c<4;++c){out.reference[c]=uint8_t(c==3);for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][c]=columns[c][leaf];}return out;}
fixture::domain plateau(){fixture::domain out{};out.sites=3;for(unsigned leaf=0;leaf<6;++leaf)for(unsigned c=0;c<3;++c)out.masks[leaf][c]=1;out.masks[0][1]=3;out.masks[1][2]=5;return out;}
void allocator_contract(){memory_budget memory{64};error err{};void* one=memory.allocate(1,err);CHECK(one&&memory.current()==17);memory.deallocate(one);CHECK(!memory.current());}
void matrix(){const char* shapes[]{"(((a,b),c),((d,e),f))","(((((a,b),c),d),e),f)","(((a,b),c),d)"};const uint64_t batches[]{1,2,3,64};
  for(unsigned mode=0;mode<3;++mode){const auto data=mode==2?plateau():rich();const truth value{shapes[mode],data};CHECK(value.classes==3&&value.empty_paths);if(!mode)CHECK(value.best.baseline==7&&value.best.baseline_ua==1&&value.best.score==5&&value.best.ua==1&&value.best.cut==0&&value.best.target==2);if(mode==1)CHECK(value.max_path==4);if(mode==2)CHECK(!value.best.score&&value.best.cut==none);
    memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shapes[mode],data);rs_spr_limits off{};off.tile_classes=2;CHECK(sweep(source,value,data,off).ok);
      for(const auto batch:batches)for(uint64_t width=1;width<=3;++width){rs_spr_limits cap{};cap.reuse_inside=true;cap.cut_batch=batch;cap.tile_classes=width;const auto expected=frozen_expected(value.tree.count,value.classes,value.best.eligible_cuts,cap,16*mib);const auto actual=sweep(source,value,data,cap);CHECK(actual.ok&&actual.report.frozen_cache_ready==expected.cached);
        if(expected.cached){
          // Search admission is not a whole-call verification/publication floor.
          // Compare the same pre-cold-DP phase, adding only the admitted I gates.
          const auto before=1+actual.report.prepare_work+actual.report.seed_work+value.tree.count;
          auto bounded=cap;bounded.work.max_work=before+expected.cells;
          const auto fit=sweep(source,value,data,bounded,expected.fit);
          bounded.work.max_work=before;const auto tiled=sweep(source,value,data,bounded,expected.fit-1);
          CHECK(!fit.ok&&!tiled.ok&&fit.report.work==before+expected.cells&&tiled.report.work==before&&
                fit.report.frozen_cache_bytes==expected.bytes&&fit.report.frozen_cache_init_work==expected.cells&&
                !tiled.report.frozen_cache_bytes&&!tiled.report.frozen_cache_init_work&&
                fit.report.reuse_copy_bytes==tiled.report.reuse_copy_bytes&&fit.report.reuse_plan_work==tiled.report.reuse_plan_work);
          const rs_spr_metrics* reports[]{&fit.report,&tiled.report};
          for(const auto* r:reports)CHECK(r->seed_verified&&r->seed_score==value.best.baseline&&r->seed_ua_score==value.best.baseline_ua&&
                !r->frozen_cache_ready&&!r->frozen_cache_hits&&!r->frozen_node_class_cells&&!r->patched_node_class_cells&&
                !r->target_class_cells&&!r->cuts_completed&&!r->moves_scored&&!r->winner_attempts&&!r->verification.work&&
                !r->frozen_outside_cache_bytes&&!r->frozen_outside_node_class_cells);
        }
      }
    }CHECK(!owner.current());
  }
}
void masks_and_references(){const char* shape="(((a,b),c),d)";
  for(unsigned reference=0;reference<4;++reference)for(unsigned mask=1;mask<=15;++mask){fixture::domain data{};data.sites=3;data.reference[0]=data.reference[1]=uint8_t(reference);data.reference[2]=uint8_t((reference+1)%4);for(unsigned leaf=0;leaf<4;++leaf)for(unsigned site=0;site<3;++site)data.masks[leaf][site]=uint8_t(!leaf?mask:leaf==1?15:leaf==2?6:4);const truth value{shape,data};CHECK(value.classes==2&&value.best.eligible_cuts==5);memory_budget owner{16*mib};
    {rs_fold source{};initialize(source,owner,shape,data);rs_spr_limits cap{};cap.tile_classes=1;CHECK(sweep(source,value,data,cap).ok);cap.reuse_inside=true;cap.cut_batch=2;const auto cached=sweep(source,value,data,cap);CHECK(cached.ok&&cached.report.frozen_cache_ready&&cached.report.frozen_cache_hits==4);}
    CHECK(!owner.current());
  }
}
unsigned phase(const rs_spr_metrics& r,unsigned selected,uint64_t cells){
  if(selected==0)return r.frozen_cache_init_work==cells;
  if(selected==1)return r.frozen_node_class_cells>0;
  if(selected==2)return r.frozen_cache_ready;
  if(selected==3)return r.frozen_cache_hits>0;
  if(selected==4)return r.winner_materialized_nodes>0;
  return r.verification.work>0;
}
void limits(){const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib};
  {rs_fold source{};initialize(source,owner,shape,data);rs_spr_limits cap{};cap.reuse_inside=true;cap.cut_batch=2;cap.tile_classes=2;const auto expected=frozen_expected(value.tree.count,value.classes,value.best.eligible_cuts,cap,16*mib);CHECK(expected.minimum==3691&&expected.fit==3795&&expected.bytes==104&&expected.cells==44);
    const auto full=sweep(source,value,data,cap);CHECK(full.ok&&full.report.frozen_cache_ready&&full.report.frozen_cache_hits==8);
    const auto before=1+full.report.prepare_work+full.report.seed_work+value.tree.count;
    auto admission=cap;admission.work.max_work=before+expected.cells;const auto fit=sweep(source,value,data,admission,expected.fit);
    admission.work.max_work=before;const auto one_less=sweep(source,value,data,admission,expected.fit-1),minimum=sweep(source,value,data,admission,expected.minimum);
    CHECK(!fit.ok&&!one_less.ok&&!minimum.ok&&fit.report.work==before+44&&one_less.report.work==before&&minimum.report.work==before&&
          fit.report.frozen_cache_bytes==104&&fit.report.frozen_cache_init_work==44&&
          !one_less.report.frozen_cache_bytes&&!one_less.report.frozen_cache_init_work&&!minimum.report.frozen_cache_bytes&&!minimum.report.frozen_cache_init_work&&
          fit.report.reuse_copy_bytes==one_less.report.reuse_copy_bytes&&one_less.report.reuse_copy_bytes==minimum.report.reuse_copy_bytes&&
          fit.report.reuse_plan_work==one_less.report.reuse_plan_work&&one_less.report.reuse_plan_work==minimum.report.reuse_plan_work&&
          !sweep(source,value,data,cap,expected.minimum-1).ok);
    const rs_spr_metrics* reports[]{&fit.report,&one_less.report,&minimum.report};
    for(const auto* r:reports)CHECK(r->seed_verified&&r->seed_score==7&&r->seed_ua_score==1&&
          !r->frozen_cache_ready&&!r->frozen_cache_hits&&!r->frozen_node_class_cells&&!r->patched_node_class_cells&&
          !r->target_class_cells&&!r->cuts_completed&&!r->moves_scored&&!r->winner_attempts&&!r->verification.work&&
          !r->frozen_outside_cache_bytes&&!r->frozen_outside_node_class_cells);
    auto exact=cap;exact.work.max_work=full.report.work;CHECK(sweep(source,value,data,exact).ok);--exact.work.max_work;CHECK(!sweep(source,value,data,exact).ok);exact.work.max_work=0;const auto zero=sweep(source,value,data,exact);CHECK(!zero.ok&&!zero.report.work&&!zero.report.seed_verified);
    CHECK(sweep(source,value,data,cap,16*mib,full.output_peak).ok&&!sweep(source,value,data,cap,16*mib,full.output_peak-1).ok);
    const auto denied=[&](uint64_t work){auto bounded=cap;bounded.work.max_work=work;++phase_probes;const auto out=sweep(source,value,data,bounded);CHECK(!out.ok);return out.report;};
    for(unsigned p=0;p<6;++p){uint64_t low{},high=full.report.work;CHECK(phase(full.report,p,expected.cells));while(high-low>1){const auto mid=low+(high-low)/2;if(phase(denied(mid),p,expected.cells))high=mid;else low=mid;}const auto before=denied(low),after=denied(high);CHECK(high<full.report.work&&!phase(before,p,expected.cells)&&phase(after,p,expected.cells)&&after.seed_verified&&after.seed_score==7&&after.seed_ua_score==1&&!after.completed&&!after.verified);if(p==0)CHECK(before.frozen_cache_bytes==104&&before.frozen_cache_init_work==43&&!before.frozen_cache_ready&&!before.frozen_node_class_cells&&!before.frozen_cache_hits);if(p==1)CHECK(after.frozen_cache_init_work==44&&!after.frozen_cache_ready&&!after.frozen_cache_hits);if(p==2)CHECK(after.frozen_node_class_cells==33&&!after.frozen_cache_hits);if(p==3)CHECK(after.frozen_cache_ready&&after.cuts_completed==2&&after.moves_scored==16&&after.frozen_cache_hits==1);if(p==4)CHECK(!after.winner_verified&&!after.verification.work);if(p==5)CHECK(after.winner_verified==1&&after.materialized_nodes==11&&!after.verification.completed);}
    const auto allocation_failed=sweep(source,value,data,cap,16*mib,16*mib,1);CHECK(!allocation_failed.ok&&allocation_failed.injections==1&&!allocation_failed.report.frozen_cache_bytes&&!allocation_failed.report.frozen_cache_init_work&&!allocation_failed.report.frozen_cache_ready&&!allocation_failed.report.frozen_cache_hits&&!allocation_failed.report.frozen_tiles&&!allocation_failed.report.frozen_outside_cache_bytes);
    const auto cancelled=sweep(source,value,data,cap,16*mib,16*mib,2);CHECK(!cancelled.ok&&cancelled.injections==1&&cancelled.report.cancelled&&cancelled.report.frozen_cache_bytes==104&&!cancelled.report.frozen_cache_init_work&&!cancelled.report.frozen_cache_ready&&!cancelled.report.frozen_cache_hits&&!cancelled.report.frozen_tiles&&!cancelled.report.frozen_outside_cache_bytes);
    ogi::stop_source stopped{};CHECK(stopped.request_stop());auto cancel=cap;cancel.cancellation=stopped.get_token();const auto initial=sweep(source,value,data,cancel);CHECK(!initial.ok&&initial.report.cancelled&&!initial.report.work&&!initial.report.seed_verified);
  }CHECK(!owner.current());
}
void owned_checkpoint(){const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib},output{16*mib},query{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib};char path[]="/tmp/ogi-frozen-cache-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold winner{};{rs_fold source{};initialize(source,owner,shape,data);rs_spr_limits cap{};cap.reuse_inside=true;cap.cut_batch=1;cap.tile_classes=1;rs_spr_metrics r{};error err{};CHECK(winner.spr_sweep_from(source,{.memory=&output},query,cap,r,err));science(winner,r,value,data);CHECK(r.reuse_copy_bytes==model(value,cap).copies&&r.frozen_cache_ready&&r.frozen_cache_hits==27);}
    CHECK(owner.current()&&!query.current());rs_score_metrics score{};error err{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==5&&score.ua_score==1);rs_checkpoint_metrics saved{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},saved,err)&&saved.completed&&saved.verified&&saved.published&&saved.source_score.score==5&&saved.source_score.ua_score==1&&saved.reload_score.score==5&&saved.reload_score.ua_score==1&&saved.compatibility.compatible);++checkpoints;
  }CHECK(!owner.current()&&!output.current()&&!query.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current());
  {input_source input{};graph restored{};rs_fold fold{};error err{};rs_fold_metrics init{};const load_options load{.memory=&reload_graph};CHECK(input.open(path,{},query,err)&&load_native(input.view(),load,restored,err)&&finalize_graph(restored,load,err)&&validate_semantics(restored,load,err)&&fold.initialize(restored,{.memory=&reload_fold},rs_normalization::input_order_left_comb,{},init,err));oracle::same_topology(fold,value.best.tree);observed(fold,data,6);rs_score_metrics score{};CHECK(fold.score({},score,err,&query)&&score.completed&&score.score==5&&score.ua_score==1);}
  CHECK(!owner.current()&&!output.current()&&!query.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!unlink(path));
}
}
int main(){allocator_contract();matrix();masks_and_references();limits();owned_checkpoint();printf("frozen_cache_spr successes=%llu incomplete=%llu exact_geometry=%llu retired_checkpoints=%llu phase_probes=%llu\n",static_cast<unsigned long long>(successful),static_cast<unsigned long long>(incomplete),static_cast<unsigned long long>(geometries),static_cast<unsigned long long>(checkpoints),static_cast<unsigned long long>(phase_probes));}
