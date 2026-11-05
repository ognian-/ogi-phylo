// Independent App346 original. Only frozen public declarations and predecessor
// test oracles were read; no selected session/reuse/grammar implementation.
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

namespace {
bool allocation_armed{};
uint64_t allocation_ordinal{},allocation_failure{},allocation_calls{};
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes) {
  if(allocation_armed) {
    ++allocation_calls;
    if(allocation_calls==allocation_ordinal) {
      ++allocation_failure;errno=ENOMEM;return nullptr;
    }
  }
  return __real_malloc(bytes);
}

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
constexpr const char* rich_shape="(((a,b),c),((d,e),f))";
constexpr uint64_t batches[]{1,2,64},tiles[]{1,2},chunks[]{1,2,7},early_boundaries[]{0,1};
const char* stage="setup";
uint64_t completed{},retained_seeds{},soft_yields{},allocation_cases{},checkpoints{};
[[noreturn]] void failed(const char* expression,int line) {
  fprintf(stderr,"SPR session:%d %s stage=%s\n",line,expression,stage);abort();
}
#define CHECK(x) do {if(!(x))failed(#x,__LINE__);} while(false)

fixture::domain rich() {
  fixture::domain d{};d.sites=4;
  const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},
                            {1,1,1,2,1,2},{3,1,1,1,1,1}};
  for(unsigned c=0;c<4;++c) {
    d.reference[c]=uint8_t(c==3);
    for(unsigned leaf=0;leaf<6;++leaf)d.masks[leaf][c]=columns[c][leaf];
  }
  return d;
}
void initialize(rs_fold& fold,memory_budget& owner,const char* shape,
                const fixture::domain& data,bool collisions=true) {
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics built{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,shape,data));
  CHECK(fold.initialize(input,{.memory=&owner,.force_hash_collisions=collisions},
      rs_normalization::input_order_left_comb,{},built,err));
  oracle::same_topology(fold,oracle::authored_tree(shape),true);
}
void observations(const rs_fold& fold,const fixture::domain& data,unsigned leaves) {
  error err{};
  CHECK(fold.observations().leaf_count()==leaves&&
        fold.observations().site_count()==data.sites&&
        fold.observations().class_count()==oracle::class_count(data,leaves));
  for(unsigned leaf=0;leaf<leaves;++leaf) {
    char name[64]{};
    const auto size=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);
    CHECK(size>0&&fold.name(leaf).size==unsigned(size)&&
          !memcmp(fold.name(leaf).data,name,size_t(size)));
    for(uint64_t site=0;site<data.sites;++site) {
      uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);
      const auto* cls=fold.observations().class_info(fold.observations().site_class(site+1));
      CHECK(cls&&cls->reference==data.reference[site]);
    }
  }
}
void witness(const rs_fold& value,const fixture::domain& data,
             const oracle::numeric& tree,uint64_t total,uint64_t ua) {
  CHECK(value.usable());oracle::same_topology(value,tree);
  observations(value,data,tree.leaves);
  const auto exhaustive=oracle::full_assignments(tree,data);
  CHECK(exhaustive.total==total&&exhaustive.ua==ua);
  memory_budget scratch{8*mib};rs_score_metrics scored{};error err{};
  CHECK(value.score({},scored,err,&scratch)&&scored.completed&&
        scored.score==total&&scored.ua_score==ua&&!scratch.current());
}

// Public search counters, not planner geometry or a model of producer DP.
// Legacy terminal winner materialization/verification has a different contract
// from session finish and is intentionally not compared here.
#define SEARCH_COUNTERS(F) \
  F(nodes) F(classes) F(sites) F(logical_leaves) F(cuts) F(moves) \
  F(cuts_started) F(cuts_completed) F(moves_scored) F(classes_completed) \
  F(tiles) F(max_tile_classes) F(inside_node_class_cells) \
  F(outside_node_class_cells) F(target_class_cells) \
  F(reuse_batch_capacity) F(reuse_batches) F(reuse_positive_cuts) \
  F(reuse_scalar_cells) F(reuse_scalar_bytes) F(reuse_buffer_bytes) \
  F(frozen_tiles) F(frozen_node_class_cells) F(patched_node_class_cells) \
  F(reused_message_reads) F(patched_message_reads) \
  F(frozen_cache_bytes) F(frozen_cache_hits) F(frozen_cache_init_work) \
  F(frozen_cache_encode_work) F(frozen_outside_cache_bytes) \
  F(frozen_outside_cache_init_work) F(frozen_outside_cache_encode_work) \
  F(frozen_outside_cache_word_bytes) F(frozen_outside_node_class_cells) \
  F(frozen_outside_reuse_cells) F(reuse_plan_replays) F(reuse_plan_work) \
  F(reuse_patch_work) F(reuse_copy_bytes) F(reuse_work) \
  F(prepare_work) F(search_work) F(seed_work) F(seed_score) F(seed_ua_score)
void same_search(const rs_spr_metrics& a,const rs_spr_metrics& b) {
#define SAME(name) CHECK(a.name==b.name);
  SEARCH_COUNTERS(SAME)
#undef SAME
  CHECK(a.reuse_enabled==b.reuse_enabled&&a.frozen_cache_ready==b.frozen_cache_ready&&
        a.frozen_outside_cache_ready==b.frozen_outside_cache_ready);
}
void same_progress(const rs_spr_session_metrics& a,const rs_spr_session_metrics& b) {
  CHECK(a.phase==b.phase&&a.stop==b.stop&&a.next_source==b.next_source&&
        a.advances==b.advances&&a.completed_batches==b.completed_batches&&
        a.retained_score==b.retained_score&&a.retained_ua_score==b.retained_ua_score&&
        a.neighborhood_complete==b.neighborhood_complete&&a.retained==b.retained&&
        a.retained_is_seed==b.retained_is_seed&&a.stop_error.code==b.stop_error.code&&
        a.stop_error.offset==b.stop_error.offset);
  same_search(a.sweep,b.sweep);
  CHECK(a.sweep.work==b.sweep.work&&a.sweep.selected_cut==b.sweep.selected_cut&&
        a.sweep.selected_target==b.sweep.selected_target&&
        a.sweep.winner_work==b.sweep.winner_work&&
        a.sweep.verification.work==b.sweep.verification.work&&
        a.sweep.verified==b.sweep.verified&&a.sweep.improved==b.sweep.improved&&
        a.sweep.plateau==b.sweep.plateau&&a.sweep.cancelled==b.sweep.cancelled);
}
void pure_observations(rs_spr_session& session,const rs_spr_session_metrics& current,
                       memory_budget& query) {
  const auto live=query.current(),allocations=query.allocation_count();error err{};
  rs_spr_session_metrics observed{};
  CHECK(session.inspect(observed,err));same_progress(observed,current);
  CHECK(session.advance(0,observed,err));same_progress(observed,current);
  CHECK(query.current()==live&&query.allocation_count()==allocations);
  if(current.phase==rs_spr_session_phase::scanned) {
    CHECK(session.advance(none,observed,err));same_progress(observed,current);
    CHECK(query.current()==live&&query.allocation_count()==allocations);
  }
}
void rejected_advance_is_atomic(rs_spr_session& session,
                               const rs_spr_session_metrics& current) {
  error err{};rs_spr_session_metrics report{};
  report.next_source=919;report.advances=717;report.retained_score=313;
  unsigned char before[sizeof report];memcpy(before,&report,sizeof report);
  CHECK(!session.advance(1,report,err)&&!memcmp(before,&report,sizeof report));
  rs_spr_session_metrics observed{};CHECK(session.inspect(observed,err));
  same_progress(observed,current);
}
struct trace {
  bool began{},finished{};
  rs_spr_session_metrics start{},scanned{},final{};
  uint64_t query_peak{},output_peak{},calls{},allocations{};
};
trace run(const rs_fold& source,const fixture::domain& data,
          const oracle::optimum& truth,rs_spr_limits limits,uint64_t chunk,
          uint64_t early_after=none,uint64_t qbytes=16*mib,uint64_t obytes=16*mib,
          uint64_t fail_allocation=0,const char* seed_shape=rich_shape) {
  memory_budget query{qbytes},output{obytes};trace out{};
  {buffer<uint8_t> qsentinel{query},osentinel{output};error err{};
    if(qbytes>=27)CHECK(qsentinel.resize(11,err));
    if(obytes>=53)CHECK(osentinel.resize(37,err));
    const auto qc=query.current(),oc=output.current();
    {rs_spr_session session{};rs_fold retained{};
      allocation_calls=allocation_failure=0;allocation_ordinal=fail_allocation;
      allocation_armed=fail_allocation!=0;
      out.began=session.begin(source,query,limits,out.start,err);
      auto now=out.start;
      if(out.began) {
        CHECK(now.sweep.seed_verified&&now.sweep.seed_score==truth.baseline&&
              now.sweep.seed_ua_score==truth.baseline_ua&&!now.retained);
        if(!allocation_armed)pure_observations(session,now,query);
        while(now.phase==rs_spr_session_phase::paused&&out.calls!=early_after) {
          const auto previous=now;err={};CHECK(session.advance(chunk,now,err));++out.calls;
          CHECK(out.calls<=truth.cuts+2&&now.sweep.work>=previous.sweep.work&&
                now.sweep.work<=limits.work.max_work&&
                now.sweep.cuts_completed>=previous.sweep.cuts_completed&&
                now.sweep.moves_scored>=previous.sweep.moves_scored&&
                now.completed_batches>=previous.completed_batches&&!now.retained);
          if(now.phase==rs_spr_session_phase::paused) {
            ++soft_yields;
            CHECK(!now.neighborhood_complete&&
                  now.completed_batches-previous.completed_batches<=chunk);
          }
          if(!allocation_armed)pure_observations(session,now,query);
        }
        out.scanned=now;
        err={};out.finished=session.finish(retained,
            {.memory=&output,.force_hash_collisions=true},out.final,err);
      }
      out.allocations=allocation_calls;allocation_armed=false;
      if(out.began) {
        CHECK(out.finished&&out.final.phase==rs_spr_session_phase::finished&&
              out.final.retained&&out.final.sweep.work<=limits.work.max_work);
        const bool complete=out.final.stop==rs_spr_session_stop::none;
        if(complete) {
          CHECK(out.final.neighborhood_complete&&out.final.retained_score==truth.score&&
                out.final.retained_ua_score==truth.ua&&out.final.sweep.verified&&
                out.final.sweep.selected_cut==truth.cut&&
                out.final.sweep.selected_target==truth.target&&
                out.final.sweep.cuts_completed==truth.cuts&&
                out.final.sweep.moves_scored==truth.moves&&
                out.final.sweep.improved==(truth.cut!=none)&&
                out.final.sweep.no_eligible==!truth.moves&&
                out.final.sweep.plateau==(truth.cut==none&&truth.moves!=0));
          witness(retained,data,truth.tree,truth.score,truth.ua);++completed;
        } else {
          CHECK(out.final.retained_is_seed&&out.final.retained_score==truth.baseline&&
                out.final.retained_ua_score==truth.baseline_ua&&
                !out.final.sweep.improved&&!out.final.sweep.plateau);
          witness(retained,data,oracle::authored_tree(seed_shape),truth.baseline,truth.baseline_ua);
          ++retained_seeds;
        }
        pure_observations(session,out.final,query);
        rejected_advance_is_atomic(session,out.final);
      } else {
        CHECK(!retained.usable()&&err.code!=errc::none);
      }
      if(fail_allocation&&fail_allocation!=none)CHECK(allocation_failure==1);
      out.query_peak=query.peak();out.output_peak=output.peak();
      session.reset();session.reset();CHECK(query.current()==qc&&!query.scratch_current());
      // Reset, unlike finish, allows a new begin. The original output remains
      // usable throughout the second independent controller's retirement.
      if(out.began&&!fail_allocation) {
        rs_spr_session_metrics second{};err={};
        CHECK(session.begin(source,query,limits,second,err));session.reset();
        CHECK(query.current()==qc);
      }
    }CHECK(query.current()==qc&&output.current()==oc);
  }CHECK(!query.current()&&!output.current());return out;
}

void matrix() {
  stage="independent whole-state winner and search-equivalent soft partitions";
  const auto data=rich();const auto numeric=oracle::authored_tree(rich_shape);
  const auto truth=oracle::independent(numeric,data);
  CHECK(truth.baseline==7&&truth.baseline_ua==1&&truth.score==5&&truth.ua==1&&
        truth.cut==0&&truth.target==2&&truth.cuts==10&&truth.moves==68);
  for(unsigned collision=0;collision<2;++collision) {
    memory_budget owner{16*mib};
    {rs_fold source{};initialize(source,owner,rich_shape,data,collision!=0);
      for(uint64_t batch:batches)
        for(uint64_t tile:tiles) {
          rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=batch;limits.tile_classes=tile;
          memory_budget query{16*mib},output{16*mib};rs_spr_metrics legacy{};error err{};
          {rs_fold result{};CHECK(result.spr_sweep_from(source,{.memory=&output},query,limits,legacy,err));
            witness(result,data,truth.tree,truth.score,truth.ua);}
          CHECK(!query.current()&&!output.current());
          const auto all=run(source,data,truth,limits,none);CHECK(all.began&&all.finished);
          same_search(all.final.sweep,legacy);
          for(uint64_t chunk:chunks) {
            const auto stepped=run(source,data,truth,limits,chunk);
            CHECK(stepped.began&&stepped.finished);same_search(stepped.final.sweep,all.final.sweep);
            // Numerical search is identical across call partitions. Terminal
            // materialization/verification is measured separately, never forced
            // to match the legacy winner/rebuild sequence.
            CHECK(stepped.scanned.sweep.work==all.scanned.sweep.work);
          }
        }
    }CHECK(!owner.current());
  }
}
void masks_and_empty_domains() {
  stage="all15 masks, all four references, plateau and noeligible";
  const char* shape="(((a,b),c),d)";
  for(unsigned ref=0;ref<4;++ref)for(unsigned mask=1;mask<=15;++mask) {
    fixture::domain data{};data.sites=3;
    for(unsigned site=0;site<3;++site) {
      data.reference[site]=uint8_t(site==2?(ref+1)%4:ref);
      const uint8_t states[]{uint8_t(mask),15,6,4};
      for(unsigned leaf=0;leaf<4;++leaf)data.masks[leaf][site]=states[leaf];
    }
    const auto truth=oracle::independent(oracle::authored_tree(shape),data);
    memory_budget owner{16*mib};
    {rs_fold source{};initialize(source,owner,shape,data);
      rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=2;limits.tile_classes=1;
      const auto value=run(source,data,truth,limits,1,none,16*mib,16*mib,0,shape);
      CHECK(value.began&&value.finished);
    }CHECK(!owner.current());
  }
  auto data=rich();
  for(unsigned leaf=0;leaf<6;++leaf)for(uint64_t site=0;site<data.sites;++site)
    data.masks[leaf][site]=uint8_t(1u<<data.reference[site]);
  const char* zero_shapes[]{rich_shape,"a"};
  for(const char* zero_shape:zero_shapes) {
    memory_budget owner{16*mib};
    {rs_fold source{};initialize(source,owner,zero_shape,data);
      const auto truth=oracle::independent(oracle::authored_tree(zero_shape),data);
      CHECK(!truth.score&&!truth.ua&&truth.cut==none);
      for(uint64_t batch:batches) {
        rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=batch;
        const auto value=run(source,data,truth,limits,1,none,16*mib,16*mib,0,zero_shape);
        CHECK(value.began&&value.finished&&value.final.neighborhood_complete);
      }
    }CHECK(!owner.current());
  }
}
void early_and_hard_stops() {
  stage="early finish, cumulative hard cap and candidate finish fallback";
  const auto data=rich();const auto truth=oracle::independent(oracle::authored_tree(rich_shape),data);
  memory_budget owner{16*mib};
  {rs_fold source{};initialize(source,owner,rich_shape,data);
    rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=1;limits.tile_classes=1;
    const auto full=run(source,data,truth,limits,1);CHECK(full.began&&full.finished);
    for(uint64_t early:early_boundaries) {
      const auto value=run(source,data,truth,limits,1,early);
      CHECK(value.began&&value.finished&&value.final.stop==rs_spr_session_stop::early_finish&&
            !value.final.neighborhood_complete&&value.final.retained_is_seed);
    }
    const uint64_t caps[]{0,1,full.start.sweep.work,full.start.sweep.work+1,
                          full.final.sweep.work/2,full.final.sweep.work-1,
                          full.final.sweep.work};
    uint64_t hard_stops{};
    for(auto cap:caps) {
      auto capped=limits;capped.work.max_work=cap;
      const auto value=run(source,data,truth,capped,1);
      if(value.began&&value.final.stop==rs_spr_session_stop::resource_limit) {
        ++hard_stops;CHECK(value.final.retained_is_seed&&value.final.stop_error.code==errc::resource_limit);
      }
      if(cap==full.final.sweep.work)CHECK(value.began&&value.final.stop==rs_spr_session_stop::none);
    }
    CHECK(hard_stops);
    const auto no_output=run(source,data,truth,limits,none,none,16*mib,1);
    CHECK(no_output.began&&no_output.finished&&no_output.final.neighborhood_complete&&
          no_output.final.stop==rs_spr_session_stop::resource_limit&&no_output.final.retained_is_seed);
    const auto no_query=run(source,data,truth,limits,none,none,1);
    CHECK(!no_query.began&&!no_query.finished);
  }CHECK(!owner.current());
}
void lifecycle_and_staging() {
  stage="pure observation, repeated begin, output aliases and call-scoped cancellation";
  const auto data=rich();const auto truth=oracle::independent(oracle::authored_tree(rich_shape),data);
  memory_budget owner{16*mib},query{16*mib},output{16*mib};
  {rs_fold source{};initialize(source,owner,rich_shape,data);rs_spr_limits limits{};
    limits.reuse_inside=true;limits.cut_batch=1;limits.tile_classes=1;
    rs_spr_session session{};rs_spr_session_metrics report{};error err{};
    report.advances=919;unsigned char saved[sizeof report];memcpy(saved,&report,sizeof report);
    CHECK(!session.inspect(report,err)&&!memcmp(saved,&report,sizeof report));
    CHECK(!session.advance(0,report,err)&&!memcmp(saved,&report,sizeof report));
    ogi::stop_source begin_stop{};limits.cancellation=begin_stop.get_token();
    CHECK(session.begin(source,query,limits,report,err));const auto initial=report;
    CHECK(begin_stop.request_stop());
    rs_spr_session_metrics denied{};denied.advances=919;
    CHECK(!session.begin(source,query,limits,denied,err)&&denied.advances!=919);
    CHECK(session.inspect(report,err));same_progress(report,initial);
    // Requesting the old begin token must not cancel a later default-token call.
    CHECK(session.advance(1,report,err)&&report.phase==rs_spr_session_phase::paused);
    const auto paused=report;pure_observations(session,paused,query);
    for(unsigned alias=0;alias<3;++alias) {
      rs_fold fresh{};auto options=load_options{};
      options.memory=alias==0?nullptr:alias==1?&query:&owner;
      rs_spr_session_metrics held{};held.advances=919;held.retained_score=313;
      unsigned char bytes[sizeof held];memcpy(bytes,&held,sizeof held);
      CHECK(!session.finish(fresh,options,held,err)&&!fresh.usable()&&
            !memcmp(bytes,&held,sizeof held));
      CHECK(session.inspect(report,err));same_progress(report,paused);
    }
    rs_spr_session_metrics held{};held.advances=919;
    unsigned char bytes[sizeof held];memcpy(bytes,&held,sizeof held);
    CHECK(!session.finish(source,{.memory=&output},held,err)&&
          !memcmp(bytes,&held,sizeof held));
    CHECK(session.inspect(report,err));same_progress(report,paused);
    {ogi::stop_source cancel{};CHECK(cancel.request_stop());
      CHECK(session.advance(1,report,err,cancel.get_token())&&
            report.phase==rs_spr_session_phase::stopped&&
            report.stop==rs_spr_session_stop::cancelled&&
            report.stop_error.code==errc::resource_limit);
    }
    const auto stopped=report;pure_observations(session,stopped,query);
    rejected_advance_is_atomic(session,stopped);
    {rs_fold result{};CHECK(session.finish(result,{.memory=&output},report,err)&&
                          report.phase==rs_spr_session_phase::finished&&
                          report.stop==rs_spr_session_stop::cancelled&&report.retained_is_seed);
      witness(result,data,oracle::authored_tree(rich_shape),truth.baseline,truth.baseline_ua);
      pure_observations(session,report,query);
      auto fresh_token_limits=limits;fresh_token_limits.cancellation={};
      CHECK(!session.begin(source,query,fresh_token_limits,denied,err));
    }
    session.reset();CHECK(!query.current()&&!output.current());
    limits.cancellation={};CHECK(session.begin(source,query,limits,report,err));
    CHECK(session.advance(none,report,err)&&report.phase==rs_spr_session_phase::scanned);
    {ogi::stop_source cancel{};CHECK(cancel.request_stop());rs_fold result{};
      CHECK(session.finish(result,{.memory=&output},report,err,cancel.get_token())&&
            report.phase==rs_spr_session_phase::finished&&report.retained_is_seed&&
            report.stop==rs_spr_session_stop::cancelled);
      witness(result,data,oracle::authored_tree(rich_shape),truth.baseline,truth.baseline_ua);
    }
    session.reset();CHECK(!query.current()&&!output.current());
    for(unsigned mode=0;mode<4;++mode) {
      auto bad=limits;if(mode==0)bad.reuse_inside=false;
      if(mode==1)bad.cut_batch=0;if(mode==2)bad.cut_batch=65;if(mode==3)bad.tile_classes=0;
      denied.advances=919;CHECK(!session.begin(source,query,bad,denied,err)&&denied.advances!=919);
      session.reset();CHECK(!query.current());
    }
  }CHECK(!owner.current()&&!query.current()&&!output.current());
}
void allocation_failures() {
  stage="ordinal allocation failures through begin/advance/finish";
  const auto data=rich();const auto truth=oracle::independent(oracle::authored_tree(rich_shape),data);
  memory_budget owner{16*mib};
  {rs_fold source{};initialize(source,owner,rich_shape,data);rs_spr_limits limits{};
    limits.reuse_inside=true;limits.cut_batch=2;limits.tile_classes=1;
    const auto measured=run(source,data,truth,limits,1,none,16*mib,16*mib,none);
    CHECK(measured.began&&measured.finished&&measured.allocations);
    for(uint64_t nth=1;nth<=measured.allocations;++nth) {
      const auto value=run(source,data,truth,limits,1,none,16*mib,16*mib,nth);
      CHECK(!value.began||value.final.retained_is_seed);++allocation_cases;
    }
  }CHECK(!owner.current());
}
void retired_source_and_checkpoint() {
  stage="source/session retirement and independently checked owned checkpoint";
  const auto data=rich();const auto truth=oracle::independent(oracle::authored_tree(rich_shape),data);
  memory_budget owner{16*mib},query{16*mib},output{16*mib},writer{65552},raw{16*mib},reload{16*mib};
  char path[]="/tmp/ogi-rs-session-XXXXXX";
  const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold result{};
    {rs_spr_session session{};rs_spr_session_metrics report{};error err{};
      {rs_fold source{};initialize(source,owner,rich_shape,data);rs_spr_limits limits{};
        limits.reuse_inside=true;limits.cut_batch=1;limits.tile_classes=1;
        CHECK(session.begin(source,query,limits,report,err));
        CHECK(session.advance(1,report,err)&&report.phase==rs_spr_session_phase::paused);
      }
      CHECK(owner.current()&&query.current());
      CHECK(session.advance(none,report,err)&&report.phase==rs_spr_session_phase::scanned);
      CHECK(session.finish(result,{.memory=&output},report,err)&&report.retained&&
            report.retained_score==truth.score&&report.retained_ua_score==truth.ua);
      session.reset();CHECK(!query.current());
    }
    CHECK(owner.current());witness(result,data,truth.tree,truth.score,truth.ua);
    rs_checkpoint_metrics saved{};error err{};
    CHECK(result.checkpoint_native(path,{&writer,&raw,&reload,&query},{},saved,err)&&
          saved.completed&&saved.verified&&saved.published&&
          saved.source_score.score==truth.score&&saved.source_score.ua_score==truth.ua&&
          saved.reload_score.score==truth.score&&saved.reload_score.ua_score==truth.ua&&
          saved.compatibility.compatible&&!writer.current()&&!raw.current()&&
          !reload.current()&&!query.current());++checkpoints;
  }CHECK(!owner.current()&&!query.current()&&!output.current()&&!unlink(path));
}
}
int main() {
  matrix();masks_and_empty_domains();early_and_hard_stops();lifecycle_and_staging();
  allocation_failures();retired_source_and_checkpoint();
  printf("SPR session completed=%llu seed_stops=%llu soft_yields=%llu allocation_failures=%llu checkpoints=%llu\n",
      static_cast<unsigned long long>(completed),static_cast<unsigned long long>(retained_seeds),
      static_cast<unsigned long long>(soft_yields),static_cast<unsigned long long>(allocation_cases),
      static_cast<unsigned long long>(checkpoints));
}
