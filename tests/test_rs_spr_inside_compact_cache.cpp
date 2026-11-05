// Independent App332 original; current producer bodies remain unread.
#include <stdlib.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
constexpr uint64_t base_bytes=3131,memo_bytes=100,inside_fit=3231,both_fit=3331;
const char* stage="start";
uint64_t complete_cases{},incomplete_cases{},prefix_calls{},pack_edges{},hot_read_edges{},retired_sources{};
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"SPR inside compact:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

fixture::domain observations(){
  fixture::domain data{};data.sites=7;
  const uint8_t masks[4][4]{{1,2,1,2},{3,1,2,15},{15,15,3,3},{1,4,8,2}};
  const unsigned pattern[7]{0,0,0,1,1,2,3};const uint8_t ref[4]{1,1,2,3};
  for(unsigned site=0;site<7;++site){
    data.reference[site]=ref[pattern[site]];
    for(unsigned leaf=0;leaf<4;++leaf)data.masks[leaf][site]=masks[pattern[site]][leaf];
  }
  return data;
}
struct truth {
  oracle::numeric tree{};oracle::optimum best{};
  explicit truth(const fixture::domain& data):tree{oracle::authored_tree("(((a,b),c),d)")}{
    CHECK(tree.leaves==4&&tree.count==7&&tree.count<=11);
    best=oracle::independent(tree,data);
    CHECK(oracle::class_count(data,4)==4&&best.baseline==12&&best.baseline_ua==1&&
          best.score==9&&best.ua==1&&best.cut==0&&best.target==2&&
          best.cuts==6&&best.eligible_cuts==5&&best.moves==18&&best.residual_cells==23);
  }
};
void observed(const rs_fold& fold,const fixture::domain& data){
  CHECK(fold.metrics().logical_leaves==4&&fold.observations().site_count()==7&&
        fold.observations().class_count()==4);error err{};uint64_t sum{},ones{},twos{},threes{};
  for(unsigned leaf=0;leaf<4;++leaf){
    char name[64]{};const auto n=snprintf(name,sizeof name,"%c-full-context-leaf",int('a')+int(leaf));
    CHECK(n>0&&fold.name(leaf).size==unsigned(n)&&!memcmp(fold.name(leaf).data,name,size_t(n)));
    for(uint64_t site=0;site<7;++site){uint8_t mask{};
      CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}
  }
  for(uint64_t c=0;c<4;++c){
    const auto* info=fold.observations().class_info(c);
    CHECK(info&&info->representative_site&&info->representative_site<=7);
    const auto rep=info->representative_site-1;CHECK(info->reference==data.reference[rep]);uint64_t weight{};
    for(uint64_t site=0;site<7;++site){bool same=data.reference[site]==data.reference[rep];
      for(unsigned leaf=0;leaf<4;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][rep];
      if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}}
    CHECK(weight==info->weight&&weight>=1&&weight<=3);sum+=weight;
    ones+=weight==1;twos+=weight==2;threes+=weight==3;
  }
  CHECK(sum==7&&ones==2&&twos==1&&threes==1);
}
void initialize(rs_fold& source,memory_budget& owner,const truth& value,const fixture::domain& data){
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics init{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,"(((a,b),c),d)",data)&&
        source.initialize(input,{.memory=&owner,.force_hash_collisions=true},
                          rs_normalization::input_order_left_comb,{},init,err));
  oracle::same_topology(source,value.tree,true);observed(source,data);
}
rs_spr_limits policy(bool reuse=true,uint64_t batch=2,uint64_t tile=3){
  rs_spr_limits out{};out.reuse_inside=reuse;out.cut_batch=batch;out.tile_classes=tile;return out;
}
void science(const rs_fold& winner,const rs_fold& source,const truth& value,
             const fixture::domain& data,const rs_spr_metrics& r){
  CHECK(r.status==rs_status::complete&&r.prepared&&r.seed_verified&&r.completed&&r.verified&&
        r.nodes==7&&r.logical_leaves==4&&r.classes==4&&r.sites==7&&
        r.seed_score==12&&r.seed_ua_score==1&&r.score==9&&r.ua_score==1&&
        r.selected_cut==0&&r.selected_target==2&&r.cuts==6&&r.cuts_completed==6&&
        r.moves==18&&r.moves_scored==18&&r.target_class_cells==72&&r.classes_completed==4&&
        r.improved&&!r.plateau&&!r.no_eligible&&r.winner_attempts==1&&r.winner_verified==1&&
        r.verification.completed&&r.verification.score==9&&r.verification.ua_score==1);
  CHECK(&winner.observations()==&source.observations());
  oracle::same_topology(winner,value.best.tree);observed(winner,data);
}
struct result {bool ok{};rs_spr_metrics r{};uint64_t query_peak{};};
result run(const rs_fold& source,const truth& value,const fixture::domain& data,
           rs_spr_limits limits,uint64_t bytes=inside_fit){
  memory_budget query{bytes},output{16*mib};result out{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};error err{};
    CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(41+i);
    for(size_t i=0;i<37;++i)okeep[i]=uint8_t(101+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    {
      rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.r,err);
      const auto& r=out.r;out.query_peak=query.peak();
      CHECK(r.work<=limits.work.max_work&&out.query_peak<=bytes&&
            r.frozen_cache_encode_work<=28);
      if(r.frozen_cache_ready)CHECK(r.frozen_cache_encode_work==28);
      if(out.ok){
        ++complete_cases;CHECK(err.code==errc::none);science(winner,source,value,data,r);
        const bool inside=limits.reuse_inside&&limits.cut_batch==2&&limits.tile_classes==3&&bytes>=inside_fit;
        const bool outside=inside&&bytes>=both_fit;
        CHECK(r.frozen_cache_bytes==(inside?memo_bytes:0)&&
              r.frozen_cache_init_work==(inside?42u:0u)&&r.frozen_cache_ready==inside&&
              r.frozen_cache_encode_work==(inside?28u:0u)&&
              r.frozen_cache_hits==(inside?4u:0u));
        CHECK(r.frozen_outside_cache_bytes==(outside?100u:0)&&
              r.frozen_outside_cache_init_work==(outside?42u:0u)&&
              r.frozen_outside_node_class_cells==(outside?28u:0u)&&
              r.frozen_outside_cache_encode_work==(outside?28u:0u)&&
              r.frozen_outside_reuse_cells==(outside?25u:0u)&&r.frozen_outside_cache_ready==outside&&
              r.outside_node_class_cells==(outside?120u:92u));
        if(limits.reuse_inside){
          const auto cap=limits.cut_batch<5?limits.cut_batch:5,batches=(5+cap-1)/cap;
          const auto width=limits.tile_classes<4?limits.tile_classes:4,tiles=(4+width-1)/width;
          CHECK(r.reuse_enabled&&r.reuse_positive_cuts==5&&r.reuse_batch_capacity==cap&&
                r.reuse_batches==batches&&r.tiles==5*tiles&&r.frozen_tiles==(inside?1:batches)*tiles&&
                r.frozen_node_class_cells==28*(inside?1:batches)&&r.patched_node_class_cells==24&&
                r.inside_node_class_cells==r.frozen_node_class_cells+24&&
                r.reused_message_reads==(outside?148u:124u)&&r.patched_message_reads==32);
        }else CHECK(!r.reuse_enabled&&!r.reuse_copy_bytes&&!r.reused_message_reads&&!r.patched_message_reads);
        rs_score_metrics fresh{};
        CHECK(winner.score({},fresh,err,&query)&&fresh.completed&&fresh.score==9&&fresh.ua_score==1&&query.current()==qb);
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
void prefixes(const rs_fold& source,const truth& value,const fixture::domain& data,uint64_t full_work){
  const auto denied=[&](uint64_t work){auto limits=policy();limits.work.max_work=work;++prefix_calls;
    const auto out=run(source,value,data,limits);CHECK(!out.ok);return out.r;};
  const uint64_t wanted[6]{1,20,21,22,27,28};
  for(unsigned hot=0;hot<2;++hot){uint64_t edge[6]{};
    stage=hot?"hot checked reads":"cold pack publication";
    for(unsigned i=0;i<6;++i){
      const auto wanted_counter=hot?uint64_t{57}+i:wanted[i];
      const auto counter=[&](const rs_spr_metrics& r){return hot?r.reused_message_reads:r.frozen_cache_encode_work;};
      uint64_t low{},high=full_work;
      while(high-low>1){const auto mid=low+(high-low)/2;
        if(counter(denied(mid))>=wanted_counter)high=mid;else low=mid;}
      CHECK(high&&high<full_work);const auto before=denied(high-1),at=denied(high);edge[i]=high;
      CHECK(counter(before)==wanted_counter-1&&counter(at)==wanted_counter&&before.work==high-1&&at.work==high&&
            at.seed_verified&&!at.winner_attempts&&at.frozen_cache_bytes==100&&
            at.frozen_cache_init_work==42&&!at.frozen_outside_cache_bytes);
      const bool tail=i>=3;
      if(!hot){
        ++pack_edges;
        CHECK(!at.frozen_cache_hits&&
              at.frozen_cache_ready==(wanted[i]==28)&&at.frozen_node_class_cells==(tail?28u:21u)&&
              at.patched_node_class_cells==(tail?12u:0u)&&at.outside_node_class_cells==(tail?30u:0u)&&
              at.target_class_cells==(tail?24u:0u)&&at.classes_completed==(tail?3u:0u)&&
              !at.cuts_completed&&!at.moves_scored);
      }else{
        ++hot_read_edges;
        CHECK(at.frozen_cache_encode_work==28&&at.frozen_cache_ready&&
              at.frozen_cache_hits==1&&at.frozen_node_class_cells==28&&
              at.patched_node_class_cells==17+i/2&&at.outside_node_class_cells==40&&
              at.target_class_cells==32&&at.classes_completed==4&&at.patched_message_reads==24&&
              at.cuts_completed==2&&at.moves_scored==8);
        if(!i)CHECK(before.frozen_cache_ready&&before.frozen_cache_hits==1&&
                    before.reused_message_reads==56&&before.target_class_cells==32);
      }
    }
    if(hot)CHECK(edge[1]-edge[0]==1&&edge[2]-edge[1]==6&&edge[3]-edge[2]==1&&edge[4]-edge[3]==6&&edge[5]-edge[4]==1);
    else CHECK(edge[1]-edge[0]==19&&edge[2]-edge[1]==1&&edge[4]-edge[3]==5&&edge[5]-edge[4]==1);
  }
  // The final take(0) creates no extra WORK slot; ready does not mean a completed sweep.
  stage="hot direct kernel first and later targets";
  const uint64_t cells[]{33,37,36},gaps[]{4,2,2};
  for(unsigned i=0;i<3;++i){
    uint64_t low{},high=full_work;
    while(high-low>1){const auto mid=low+(high-low)/2;
      if(denied(mid).target_class_cells>=cells[i])high=mid;else low=mid;}
    const auto at=denied(high),last=denied(high+gaps[i]-1),next=denied(high+gaps[i]);
    CHECK(high<full_work&&at.work==high&&at.target_class_cells==cells[i]&&
          last.work==high+gaps[i]-1&&last.target_class_cells==cells[i]&&
          next.work==high+gaps[i]&&next.target_class_cells==cells[i]+1);
    CHECK(at.seed_verified&&at.seed_score==12&&at.seed_ua_score==1&&at.frozen_cache_ready&&
          at.frozen_cache_hits==1&&at.frozen_cache_encode_work==28&&!at.frozen_outside_cache_bytes&&
          at.cuts_completed==2&&at.moves_scored==8&&!at.winner_attempts);
    if(i){const auto evaluated=denied(high+1);
      CHECK(evaluated.target_class_cells==cells[i]&&evaluated.reused_message_reads==at.reused_message_reads&&
            evaluated.patched_message_reads==at.patched_message_reads&&
            evaluated.cuts_completed==2&&evaluated.moves_scored==8&&!evaluated.winner_attempts);}
  }
}
void controls(const truth& value,const fixture::domain& data){
  stage="compact fit and WORK";memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,value,data);const auto held=owner.current();
    const auto inside=run(source,value,data,policy(),3231),uncached=run(source,value,data,policy(),3230);
    const auto both=run(source,value,data,policy(),3331),fallback=run(source,value,data,policy(),3330);
    CHECK(inside.ok&&uncached.ok&&both.ok&&fallback.ok&&inside.query_peak==3231&&
          uncached.query_peak==base_bytes&&both.query_peak==3331&&fallback.query_peak==3231);
    CHECK(inside.r.frozen_cache_encode_work==28&&
          inside.r.work+296==uncached.r.work&&both.r.work==inside.r.work+118&&
          fallback.r.work==inside.r.work&&both.r.reuse_buffer_bytes==inside.r.reuse_buffer_bytes+100);
    same_copies(inside.r,uncached.r);same_copies(inside.r,both.r);same_copies(inside.r,fallback.r);
    CHECK(run(source,value,data,policy(false),16*mib).ok);
    CHECK(run(source,value,data,policy(true,64),3483).ok&&run(source,value,data,policy(true,2,4),3835).ok);
    auto limited=policy();limited.work.max_work=inside.r.work;CHECK(run(source,value,data,limited).ok);
    --limited.work.max_work;CHECK(!run(source,value,data,limited).ok);
    limited.work.max_work=0;const auto zero=run(source,value,data,limited);
    CHECK(!zero.ok&&!zero.r.work&&!zero.r.seed_verified&&!zero.r.frozen_cache_encode_work);
    ogi::stop_source stopped{};CHECK(stopped.request_stop());limited=policy();limited.cancellation=stopped.get_token();
    const auto cancelled=run(source,value,data,limited);
    CHECK(!cancelled.ok&&cancelled.r.cancelled&&!cancelled.r.work&&!cancelled.r.seed_verified);
    prefixes(source,value,data,inside.r.work);CHECK(owner.current()==held);
  }
  CHECK(!owner.current());
}
void retirement(const truth& value,const fixture::domain& data){
  stage="source and scratch retirement";memory_budget owner{16*mib},output{16*mib};
  {
    buffer<uint8_t> keeper{output};error err{};CHECK(keeper.resize(37,err));
    for(size_t i=0;i<37;++i)keeper[i]=uint8_t(101+i);const auto ob=output.current();
    {
      rs_fold winner{};
      {
        memory_budget query{inside_fit};buffer<uint8_t> kept{query};CHECK(kept.resize(11,err));
        for(size_t i=0;i<11;++i)kept[i]=uint8_t(41+i);const auto qb=query.current();
        {
          rs_fold source{};initialize(source,owner,value,data);rs_spr_metrics r{};
          CHECK(winner.spr_sweep_from(source,{.memory=&output},query,policy(),r,err));
          science(winner,source,value,data,r);CHECK(r.frozen_cache_encode_work==28&&
            r.frozen_cache_ready&&!r.frozen_outside_cache_bytes&&query.current()==qb&&!query.scratch_current());
          ++complete_cases;
        }
        CHECK(query.current()==qb);for(size_t i=0;i<11;++i)CHECK(kept[i]==uint8_t(41+i));
      }
      CHECK(owner.current()&&output.current()>ob);memory_budget fresh_query{16*mib};rs_score_metrics score{};
      CHECK(winner.score({},score,err,&fresh_query)&&score.completed&&score.score==9&&score.ua_score==1&&
            !fresh_query.current());oracle::same_topology(winner,value.best.tree);observed(winner,data);++retired_sources;
    }
    CHECK(!owner.current()&&output.current()==ob);
    for(size_t i=0;i<37;++i)CHECK(keeper[i]==uint8_t(101+i));
  }
  CHECK(!owner.current()&&!output.current());
}
}
int main(){
  const auto data=observations();const truth value{data};controls(value,data);retirement(value,data);
  CHECK(complete_cases==9&&incomplete_cases==prefix_calls+3&&pack_edges==6&&hot_read_edges==6&&retired_sources==1);
  printf("inside_compact complete=9 intended_incomplete=%llu pack_edges=6 hot_read_edges=6 prefix_calls=%llu retired_sources=1 I=42 Q=28 P=28 inside_bytes=100 inside_fit=3231 both_fit=3331 TOTAL=9 UA=1 conversion_WORK=28 cache_delta=-296\n",
    static_cast<unsigned long long>(incomplete_cases),static_cast<unsigned long long>(prefix_calls));
}
