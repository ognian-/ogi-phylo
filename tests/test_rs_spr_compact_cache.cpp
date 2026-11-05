// Independent App331 compact-cache original; selected producer bodies unread.
#include <stdlib.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr uint64_t base_bytes=3131,inside_bytes=100,outside_bytes=100,both_fit=3331;
constexpr uint64_t padded=42,valid=28,exact_hits=25;
const char* stage="start";
uint64_t complete_cases{},incomplete_cases{},prefix_calls{},pack_edges{},retired_sources{};
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"SPR compact cache:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

fixture::domain observations(){
  fixture::domain data{};data.sites=7;
  const uint8_t masks[4][4]{{1,2,1,2},{3,1,2,15},{15,15,3,3},{1,4,8,2}};
  const unsigned pattern[7]{0,0,0,1,1,2,3};
  const uint8_t reference[4]{1,1,2,3};
  for(unsigned site=0;site<7;++site){
    data.reference[site]=reference[pattern[site]];
    for(unsigned leaf=0;leaf<4;++leaf)data.masks[leaf][site]=masks[pattern[site]][leaf];
  }
  return data;
}
struct truth {
  oracle::numeric tree{};oracle::optimum best{};
  explicit truth(const fixture::domain& data):tree{oracle::authored_tree("(((a,b),c),d)")}{
    CHECK(tree.leaves==4&&tree.count==7&&tree.count<=11);
    // Existing exhaustive internal-state oracle, not a codec/DP imitation.
    best=oracle::independent(tree,data);
    CHECK(oracle::class_count(data,4)==4&&best.baseline==12&&best.baseline_ua==1&&
          best.score==9&&best.ua==1&&best.cut==0&&best.target==2&&
          best.cuts==6&&best.eligible_cuts==5&&best.moves==18&&best.residual_cells==23);
  }
};
void observed(const rs_fold& fold,const fixture::domain& data){
  CHECK(fold.metrics().logical_leaves==4&&fold.observations().site_count()==7&&
        fold.observations().class_count()==4);error err{};uint64_t weights{};
  for(unsigned leaf=0;leaf<4;++leaf){
    char name[64]{};const auto size=snprintf(name,sizeof name,"%c-full-context-leaf",int('a')+int(leaf));
    CHECK(size>0&&fold.name(leaf).size==unsigned(size)&&!memcmp(fold.name(leaf).data,name,size_t(size)));
    for(uint64_t site=0;site<7;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}
  }
  for(uint64_t c=0;c<4;++c){
    const auto* info=fold.observations().class_info(c);
    CHECK(info&&info->representative_site&&info->representative_site<=7);
    const auto representative=info->representative_site-1;CHECK(info->reference==data.reference[representative]);
    uint64_t weight{};
    for(uint64_t site=0;site<7;++site){
      bool same=data.reference[site]==data.reference[representative];
      for(unsigned leaf=0;leaf<4;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][representative];
      if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}
    }
    CHECK(info->weight==weight&&weight>=1&&weight<=3);weights+=weight;
  }
  CHECK(weights==7);
}
void initialize(rs_fold& source,memory_budget& owner,const truth& value,const fixture::domain& data){
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics prepared{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,"(((a,b),c),d)",data)&&
        source.initialize(input,{.memory=&owner,.force_hash_collisions=true},
                          rs_normalization::input_order_left_comb,{},prepared,err));
  oracle::same_topology(source,value.tree,true);observed(source,data);
}
rs_spr_limits policy(bool reuse=true){
  rs_spr_limits limits{};limits.reuse_inside=reuse;limits.cut_batch=2;limits.tile_classes=3;return limits;
}
void science(const rs_fold& winner,const rs_fold& source,const truth& value,
             const fixture::domain& data,const rs_spr_metrics& r){
  CHECK(r.status==rs_status::complete&&r.prepared&&r.seed_verified&&r.completed&&r.verified&&
        r.nodes==7&&r.logical_leaves==4&&r.classes==4&&r.sites==7&&
        r.seed_score==12&&r.seed_ua_score==1&&r.score==9&&r.ua_score==1&&
        r.selected_cut==0&&r.selected_target==2&&r.cuts==6&&r.cuts_started==6&&
        r.cuts_completed==6&&r.moves==18&&r.moves_scored==18&&r.target_class_cells==72&&
        r.improved&&!r.plateau&&!r.no_eligible&&r.winner_attempts==1&&r.winner_verified==1&&
        r.verification.completed&&r.verification.score==9&&r.verification.ua_score==1);
  CHECK(&winner.observations()==&source.observations());
  oracle::same_topology(winner,value.best.tree);observed(winner,data);
}
struct result {bool ok{};rs_spr_metrics r{};uint64_t query_peak{},output_peak{};};
result run(const rs_fold& source,const truth& value,const fixture::domain& data,
           rs_spr_limits limits,uint64_t query_bytes=both_fit,uint64_t output_bytes=16*mib){
  memory_budget query{query_bytes},output{output_bytes};result out{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};error err{};
    CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(41+i);
    for(size_t i=0;i<37;++i)okeep[i]=uint8_t(101+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    {
      rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.r,err);
      out.query_peak=query.peak();out.output_peak=output.peak();const auto& r=out.r;
      CHECK(r.work<=limits.work.max_work&&out.query_peak<=query_bytes&&out.output_peak<=output_bytes&&
            r.frozen_outside_cache_init_work<=padded&&r.frozen_outside_node_class_cells<=valid&&
            r.frozen_outside_cache_encode_work<=r.frozen_outside_node_class_cells);
      if(r.frozen_outside_cache_ready)CHECK(r.frozen_outside_cache_encode_work==valid);
      if(r.frozen_outside_reuse_cells)CHECK(r.frozen_outside_cache_encode_work>=21);
      if(out.ok){
        ++complete_cases;CHECK(err.code==errc::none);science(winner,source,value,data,r);
        const bool inside=limits.reuse_inside&&query_bytes>=base_bytes+inside_bytes;
        const bool compact=inside&&query_bytes>=both_fit;
        CHECK(r.frozen_cache_encode_work==(inside?valid:0));
        CHECK(r.frozen_outside_cache_bytes==(compact?outside_bytes:0)&&
              r.frozen_outside_cache_init_work==(compact?padded:0)&&
              r.frozen_outside_node_class_cells==(compact?valid:0)&&
              r.frozen_outside_cache_encode_work==(compact?valid:0)&&
              r.frozen_outside_reuse_cells==(compact?exact_hits:0)&&
              r.frozen_outside_cache_ready==compact&&r.outside_node_class_cells==(compact?120:92));
        if(limits.reuse_inside){
          CHECK(r.reuse_enabled&&r.reuse_positive_cuts==5&&r.reuse_batch_capacity==2&&
                r.reuse_batches==3&&r.tiles==10&&r.max_tile_classes==3&&r.classes_completed==4&&
                r.frozen_cache_bytes==(inside?inside_bytes:0)&&r.frozen_cache_init_work==(inside?padded:0)&&
                r.frozen_cache_ready==inside&&r.frozen_cache_hits==(inside?4u:0u)&&
                r.frozen_node_class_cells==valid*(inside?1u:3u)&&r.patched_node_class_cells==24&&
                r.inside_node_class_cells==r.frozen_node_class_cells+24&&
                r.reused_message_reads==(compact?148u:124u)&&r.patched_message_reads==32);
        }else CHECK(!r.reuse_enabled&&!r.reused_message_reads&&!r.patched_message_reads&&
                    !r.frozen_cache_bytes&&!r.reuse_copy_bytes);
        rs_score_metrics fresh{};
        CHECK(winner.score({},fresh,err,&query)&&fresh.completed&&fresh.score==9&&fresh.ua_score==1&&
              query.current()==qb);
      }else{
        ++incomplete_cases;
        CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&
              !r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&
              r.selected_cut==none&&r.selected_target==none&&!r.verification.completed);
        if(r.seed_verified)CHECK(r.seed_score==12&&r.seed_ua_score==1);
      }
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(41+i));
    for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(101+i));
  }
  CHECK(!query.current()&&!output.current());
  oracle::same_topology(source,value.tree,true);observed(source,data);return out;
}
void same_copies(const rs_spr_metrics& a,const rs_spr_metrics& b){
  CHECK(a.reuse_copy_bytes==b.reuse_copy_bytes&&a.materialized_nodes==b.materialized_nodes&&
        a.materialized_clade_members==b.materialized_clade_members&&a.topology_copy_bytes==b.topology_copy_bytes&&
        a.winner_materialized_nodes==b.winner_materialized_nodes&&a.winner_topology_copy_bytes==b.winner_topology_copy_bytes);
}
void fit_and_pack(const truth& value,const fixture::domain& data){
  stage="compact charge, full WORK and complete-versus-pack prefixes";memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,value,data);const auto held=owner.current();const auto limits=policy();
    const auto full=run(source,value,data,limits),inside=run(source,value,data,limits,3231);
    const auto one_less=run(source,value,data,limits,3330),uncached=run(source,value,data,limits,3230);
    CHECK(full.ok&&inside.ok&&one_less.ok&&uncached.ok&&full.query_peak==3331&&
          inside.query_peak==3231&&one_less.query_peak==3231&&uncached.query_peak==3131);
    // First cold cut batch contributes14 hits, hot batches11: total J25 stays.
    CHECK(exact_hits==14+11&&full.r.work+4*14+11==inside.r.work+padded+7*valid-5*4&&
          full.r.work==inside.r.work+151&&one_less.r.work==inside.r.work&&
          full.r.reuse_buffer_bytes==inside.r.reuse_buffer_bytes+outside_bytes&&
          full.r.reused_message_reads==inside.r.reused_message_reads+valid-4&&
          full.r.patched_message_reads==inside.r.patched_message_reads&&
          full.r.reuse_plan_work==inside.r.reuse_plan_work&&full.r.reuse_patch_work==inside.r.reuse_patch_work);
    same_copies(full.r,inside.r);same_copies(inside.r,one_less.r);same_copies(inside.r,uncached.r);
    CHECK(run(source,value,data,limits,3131).ok&&!run(source,value,data,limits,3130).ok);
    CHECK(run(source,value,data,policy(false),16*mib).ok&&run(source,value,data,limits,16*mib).ok);
    auto bounded=limits;bounded.work.max_work=full.r.work;
    CHECK(run(source,value,data,bounded).ok);--bounded.work.max_work;CHECK(!run(source,value,data,bounded).ok);
    bounded.work.max_work=0;const auto zero=run(source,value,data,bounded);
    CHECK(!zero.ok&&!zero.r.work&&!zero.r.seed_verified&&!zero.r.frozen_outside_cache_bytes);
    CHECK(run(source,value,data,limits,both_fit,full.output_peak).ok&&
          !run(source,value,data,limits,both_fit,full.output_peak-1).ok);
    ogi::stop_source stopped{};CHECK(stopped.request_stop());bounded=limits;bounded.cancellation=stopped.get_token();
    const auto cancelled=run(source,value,data,bounded);
    CHECK(!cancelled.ok&&cancelled.r.cancelled&&!cancelled.r.work&&!cancelled.r.seed_verified);
    const auto denied=[&](uint64_t work){
      auto cap=limits;cap.work.max_work=work;++prefix_calls;
      const auto out=run(source,value,data,cap);CHECK(!out.ok);return out.r;
    };
    const uint64_t wanted[6]{1,20,21,22,27,28};uint64_t edge[6]{};rs_spr_metrics at[6]{};
    for(unsigned i=0;i<6;++i){
      uint64_t low{},high=full.r.work;
      while(high-low>1){const auto mid=low+(high-low)/2;
        if(denied(mid).frozen_outside_cache_encode_work>=wanted[i])high=mid;else low=mid;
      }
      CHECK(high&&high<full.r.work);const auto before=denied(high-1);at[i]=denied(high);edge[i]=high;++pack_edges;
      CHECK(before.work==high-1&&at[i].work==high&&
            before.frozen_outside_cache_encode_work==wanted[i]-1&&
            at[i].frozen_outside_cache_encode_work==wanted[i]&&at[i].seed_verified&&
            at[i].frozen_outside_cache_bytes==100&&at[i].frozen_outside_cache_init_work==42&&
            !at[i].completed&&!at[i].verified&&!at[i].score&&!at[i].ua_score&&!at[i].improved&&
            !at[i].plateau&&!at[i].no_eligible&&!at[i].cuts_completed&&!at[i].moves_scored&&
            !at[i].winner_attempts&&at[i].selected_cut==none&&at[i].selected_target==none);
      if(i<3){
        CHECK(at[i].frozen_outside_node_class_cells==21&&at[i].outside_node_class_cells==21&&
              !at[i].frozen_outside_cache_ready&&!at[i].frozen_outside_reuse_cells&&
              !at[i].patched_node_class_cells&&!at[i].patched_message_reads&&
              at[i].reused_message_reads==18&&!at[i].target_class_cells);
      }else{
        // Prior cut0/1 first-three-class hit counts are7+5 from the held,
        // independently assigned-state per-cut table, not measured producer data.
        CHECK(at[i].frozen_outside_node_class_cells==28&&at[i].outside_node_class_cells==58&&
              at[i].frozen_outside_reuse_cells==12&&at[i].target_class_cells==24&&
              at[i].classes_completed==3&&at[i].frozen_outside_cache_ready==(wanted[i]==28));
      }
    }
    CHECK(edge[1]-edge[0]==19&&edge[2]-edge[1]==1&&edge[4]-edge[3]==5&&edge[5]-edge[4]==1);
    // Publication's final take(0) has no separate WORK slot. At the last
    // valid pack gate, ready may be true while the sweep remains incomplete.
    CHECK(at[5].frozen_outside_cache_ready&&!at[5].completed&&!at[5].verification.completed);
    CHECK(owner.current()==held);
  }
  CHECK(!owner.current());
}
void retired(const truth& value,const fixture::domain& data){
  stage="compact query/source retirement then fresh whole winner score";
  memory_budget owner{16*mib},output{16*mib};
  {
    rs_fold winner{};
    {
      memory_budget query{16*mib};rs_fold source{};initialize(source,owner,value,data);
      error err{};rs_spr_metrics r{};
      CHECK(winner.spr_sweep_from(source,{.memory=&output},query,policy(),r,err));
      science(winner,source,value,data,r);CHECK(r.frozen_outside_cache_bytes==100&&
        r.frozen_outside_cache_encode_work==28&&r.frozen_outside_reuse_cells==25&&
        r.frozen_outside_cache_ready&&!query.current()&&!query.scratch_current());++complete_cases;
    }
    CHECK(owner.current()&&output.current());memory_budget fresh_query{16*mib};rs_score_metrics score{};error err{};
    CHECK(winner.score({},score,err,&fresh_query)&&score.completed&&score.score==9&&score.ua_score==1&&
          !fresh_query.current());oracle::same_topology(winner,value.best.tree);observed(winner,data);++retired_sources;
  }
  CHECK(!owner.current()&&!output.current());
}
}
int main(){
  const auto data=observations();const truth value{data};fit_and_pack(value,data);retired(value,data);
  CHECK(complete_cases==10&&incomplete_cases==prefix_calls+5&&pack_edges==6&&retired_sources==1);
  printf("compact_cache complete=10 intended_incomplete=%llu pack_edges=6 prefix_calls=%llu retired_sources=1 I=42 Q=28 inside_bytes=100 outside_bytes=100 fit=3331 fallback=3330 TOTAL=9 UA=1 J=25 extra_WORK=151\n",
    static_cast<unsigned long long>(incomplete_cases),static_cast<unsigned long long>(prefix_calls));
}
