// Independent App333 original; selected producer bodies remain unread.
#include <stdlib.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20;
const char* stage="start";
unsigned complete_cases{},retired_sources{};
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"SPR direct rows:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

fixture::domain observations(){
  fixture::domain out{};out.sites=7;
  const uint8_t masks[4][4]{{1,2,1,2},{3,1,2,15},{15,15,3,3},{1,4,8,2}};
  const unsigned order[7]{3,2,1,1,0,0,0};const uint8_t ref[4]{1,1,2,3};
  for(unsigned site=0;site<7;++site){
    out.reference[site]=ref[order[site]];
    for(unsigned leaf=0;leaf<4;++leaf)out.masks[leaf][site]=masks[order[site]][leaf];
  }
  return out;
}
struct truth {
  oracle::numeric tree{oracle::authored_tree("(((a,b),c),d)")};
  oracle::optimum best{};
  explicit truth(const fixture::domain& data){
    CHECK(tree.leaves==4&&tree.count==7&&tree.count<=11);
    best=oracle::independent(tree,data);
    CHECK(oracle::class_count(data,4)==4&&best.baseline==12&&best.baseline_ua==1&&
          best.score==9&&best.ua==1&&best.cut==0&&best.target==2&&best.cuts==6&&
          best.eligible_cuts==5&&best.moves==18&&best.residual_cells==23);
  }
};
void observed(const rs_fold& fold,const fixture::domain& data){
  CHECK(fold.metrics().logical_leaves==4&&fold.observations().site_count()==7&&
        fold.observations().class_count()==4);error err{};uint64_t total{};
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
    CHECK(weight==info->weight);total+=weight;
  }
  CHECK(total==7);
  const uint64_t first[4]{1,2,3,5},weights[4]{1,1,2,3},refs[4]{3,2,1,1};
  for(unsigned i=0;i<4;++i){
    const auto id=fold.observations().site_class(first[i]);const auto* info=fold.observations().class_info(id);
    CHECK(info&&info->representative_site==first[i]&&info->weight==weights[i]&&info->reference==refs[i]);
    for(unsigned j=0;j<i;++j)CHECK(id!=fold.observations().site_class(first[j]));
  }
}
void initialize(rs_fold& source,memory_budget& owner,const truth& expected,const fixture::domain& data){
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics init{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,"(((a,b),c),d)",data)&&
        source.initialize(input,{.memory=&owner,.force_hash_collisions=true},
                          rs_normalization::input_order_left_comb,{},init,err));
  oracle::same_topology(source,expected.tree,true);observed(source,data);
}
rs_spr_limits policy(bool reuse=true){
  rs_spr_limits out{};out.reuse_inside=reuse;out.cut_batch=2;out.tile_classes=3;return out;
}
void science(const rs_fold& winner,const rs_fold& source,const truth& expected,
             const fixture::domain& data,const rs_spr_metrics& r){
  CHECK(r.status==rs_status::complete&&r.prepared&&r.seed_verified&&r.completed&&r.verified&&
        r.nodes==7&&r.logical_leaves==4&&r.classes==4&&r.sites==7&&r.seed_score==12&&
        r.seed_ua_score==1&&r.score==9&&r.ua_score==1&&r.selected_cut==0&&r.selected_target==2&&
        r.cuts==6&&r.cuts_completed==6&&r.moves==18&&r.moves_scored==18&&r.target_class_cells==72&&
        r.classes_completed==4&&r.improved&&!r.plateau&&!r.no_eligible&&
        r.winner_attempts==1&&r.winner_verified==1&&r.verification.completed&&
        r.verification.score==9&&r.verification.ua_score==1&&
        r.materialized_nodes==7&&r.materialized_clade_members==oracle::clade_volume(expected.best.tree)&&
        r.topology_copy_bytes==oracle::topology_bytes(expected.best.tree));
  CHECK(&winner.observations()==&source.observations());
  oracle::same_topology(winner,expected.best.tree);observed(winner,data);
}
void metrics(const rs_spr_metrics& r,bool reuse,uint64_t bytes){
  const bool inside=reuse&&bytes>=3483,outside=inside&&bytes>=3583;
  CHECK(r.frozen_cache_bytes==(inside?352u:0u)&&r.frozen_cache_init_work==(inside?42u:0u)&&
        r.frozen_cache_encode_work==(inside?28u:0u)&&r.frozen_cache_hits==(inside?4u:0u)&&
        r.frozen_cache_ready==inside&&r.frozen_outside_cache_bytes==(outside?100u:0u)&&
        r.frozen_outside_cache_init_work==(outside?42u:0u)&&
        r.frozen_outside_node_class_cells==(outside?28u:0u)&&
        r.frozen_outside_cache_encode_work==(outside?28u:0u)&&
        r.frozen_outside_reuse_cells==(outside?25u:0u)&&r.frozen_outside_cache_ready==outside);
  if(reuse){
    CHECK(r.reuse_enabled&&r.reuse_positive_cuts==5&&r.reuse_batch_capacity==2&&r.reuse_batches==3&&
          r.frozen_tiles==(inside?2u:6u)&&r.frozen_node_class_cells==(inside?28u:84u)&&
          r.patched_node_class_cells==24&&r.inside_node_class_cells==r.frozen_node_class_cells+24&&
          r.outside_node_class_cells==(outside?120u:92u)&&r.reused_message_reads==(outside?148u:124u)&&
          r.patched_message_reads==32&&r.reuse_plan_replays==10&&r.tiles==10);
  }else CHECK(!r.reuse_enabled&&!r.reuse_copy_bytes&&!r.reused_message_reads&&!r.patched_message_reads);
}
void same_copies(const rs_spr_metrics& a,const rs_spr_metrics& b){
  CHECK(a.reuse_copy_bytes==b.reuse_copy_bytes&&a.materialized_nodes==b.materialized_nodes&&
        a.materialized_clade_members==b.materialized_clade_members&&a.topology_copy_bytes==b.topology_copy_bytes&&
        a.winner_materialized_nodes==b.winner_materialized_nodes&&a.winner_topology_copy_bytes==b.winner_topology_copy_bytes);
}
rs_spr_metrics run(const rs_fold& source,const truth& expected,const fixture::domain& data,
                   uint64_t bytes,bool reuse=true){
  memory_budget query{bytes},output{16*mib};rs_spr_metrics result{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};error err{};
    CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(41+i);
    for(size_t i=0;i<37;++i)okeep[i]=uint8_t(101+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    {
      rs_fold winner{};CHECK(winner.spr_sweep_from(source,{.memory=&output},query,policy(reuse),result,err)&&err.code==errc::none);
      science(winner,source,expected,data,result);metrics(result,reuse,bytes);++complete_cases;
      if(reuse)CHECK(query.peak()==(bytes>=3583?3583u:bytes>=3483?3483u:3131u));
      rs_score_metrics fresh{};
      CHECK(winner.score({},fresh,err,&query)&&fresh.completed&&fresh.score==9&&fresh.ua_score==1&&query.current()==qb);
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(41+i));
    for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(101+i));
  }
  CHECK(!query.current()&&!output.current());oracle::same_topology(source,expected.tree,true);observed(source,data);
  return result;
}
void retirement(const truth& expected,const fixture::domain& data){
  stage="packed rows die before retained observations";memory_budget owner{16*mib},output{16*mib};
  {
    buffer<uint8_t> kept_output{output};error err{};CHECK(kept_output.resize(37,err));
    for(size_t i=0;i<37;++i)kept_output[i]=uint8_t(101+i);const auto ob=output.current();
    {
      rs_fold winner{};
      {
        memory_budget query{3483};buffer<uint8_t> kept_query{query};CHECK(kept_query.resize(11,err));
        for(size_t i=0;i<11;++i)kept_query[i]=uint8_t(41+i);const auto qb=query.current();
        {
          rs_fold source{};initialize(source,owner,expected,data);rs_spr_metrics r{};
          CHECK(winner.spr_sweep_from(source,{.memory=&output},query,policy(),r,err));
          science(winner,source,expected,data,r);metrics(r,true,3483);++complete_cases;
        }
        CHECK(query.current()==qb&&!query.scratch_current());
        for(size_t i=0;i<11;++i)CHECK(kept_query[i]==uint8_t(41+i));
      }
      CHECK(owner.current()&&output.current()>ob);memory_budget fresh_query{16*mib};rs_score_metrics score{};
      CHECK(winner.score({},score,err,&fresh_query)&&score.completed&&score.score==9&&score.ua_score==1&&!fresh_query.current());
      oracle::same_topology(winner,expected.best.tree);observed(winner,data);++retired_sources;
    }
    CHECK(!owner.current()&&output.current()==ob);
    for(size_t i=0;i<37;++i)CHECK(kept_output[i]==uint8_t(101+i));
  }
  CHECK(!owner.current()&&!output.current());
}
}
int main(){
  const auto data=observations();const truth expected{data};memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,expected,data);const auto held=owner.current();
    stage="reordered packed/full/direct branches";
    const auto packed=run(source,expected,data,3483),both=run(source,expected,data,3583),
      fallback=run(source,expected,data,3482),direct=run(source,expected,data,16*mib,false);
    CHECK(packed.work+178==fallback.work&&both.work==packed.work+118&&direct.work);
    same_copies(packed,both);same_copies(packed,fallback);CHECK(owner.current()==held);
  }
  CHECK(!owner.current());retirement(expected,data);CHECK(complete_cases==5&&retired_sources==1);
  printf("direct_rows complete=5 retired_sources=1 first_seen_weights=1/1/2/3 I=42 Q=28 P=28 frozen_reads=124 patched_reads=32 J=25 inside_fit=3483 both_fit=3583 TOTAL=9 UA=1 cache_delta=-178 outside_delta=118\n");
}
