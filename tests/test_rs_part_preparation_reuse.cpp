#include "rs_preparation_reuse_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <unistd.h>
using namespace ogi_phylo;
namespace p=preparation356;
namespace f=rs_part_family_test;
namespace {
uint64_t appends{},reuses{},extensions{},whole_checks{},denials{},reused_allocations{},reused_metadata_copy_bytes{};
rs_part_family_metrics inspect(const rs_part_family& family) {
  rs_part_family_metrics r{};error e{};REQUIRE356(family.inspect(r,e)&&family.usable()&&r.prepared&&r.seed_verified);return r;
}
void same_domain(const rs_part_family_metrics& a,const rs_part_family_metrics& b) {
  REQUIRE356(a.anchor_cut==b.anchor_cut&&a.part_leaves==b.part_leaves&&a.partition_count==b.partition_count);
  REQUIRE356(a.derivations==b.derivations&&a.slot_options[0]==b.slot_options[0]&&a.slot_options[1]==b.slot_options[1]);
  REQUIRE356(a.seed_score==b.seed_score&&a.seed_ua_score==b.seed_ua_score);
}
rs_part_family_append_metrics append(rs_part_family& out,const rs_part_family& before,
    const rs_fold& incoming,memory_budget& family,memory_budget& query,bool reuse,
    uint64_t new_options,uint64_t new_partitions=0) {
  error e{};rs_part_family_metrics preparation{};rs_part_family_append_metrics r{};++appends;
  const auto owned_before=family.current(),allocations_before=family.allocation_count();
  REQUIRE356(out.append_from(before,incoming,family,query,{},preparation,r,e));
  REQUIRE356(r.attempted&&r.completed&&r.family_reused==reuse&&r.context_reused&&r.seed_reused&&!r.cancelled);
  REQUIRE356(r.new_options==new_options&&r.new_partitions==new_partitions&&r.context_rows_reused==preparation.context.classes);
  REQUIRE356(r.work>0&&r.compatibility_work>0&&r.classification_work>0);
  REQUIRE356(r.work>=r.compatibility_work&&r.work>=r.classification_work);
  REQUIRE356(preparation.prepared&&preparation.seed_verified&&out.usable()&&!query.current());
  const auto old=inspect(before);
  REQUIRE356(preparation.context.work==old.context.work&&preparation.context_work==old.context_work);
  REQUIRE356(preparation.seed_verification.work==old.seed_verification.work);
  REQUIRE356(preparation.seed_score==old.seed_score&&preparation.seed_ua_score==old.seed_ua_score);
  if(reuse){++reuses;REQUIRE356(family.current()==owned_before&&!r.new_options&&!r.new_partitions);
    reused_allocations+=family.allocation_count()-allocations_before;
    reused_metadata_copy_bytes+=r.metadata_copy_bytes;same_domain(preparation,old);}
  else{++extensions;REQUIRE356(r.metadata_copy_bytes>0);}
  return r;
}
void scores(const rs_part_family& warm,const rs_part_family& cold,const f::data& data,
            unsigned lefts,unsigned rights,bool rotated,memory_budget& query) {
  const auto a=inspect(warm),b=inspect(cold);same_domain(a,b);
  REQUIRE356(a.partition_count==1+unsigned(rotated)&&a.derivations==lefts*rights+unsigned(rotated));
  error e{};rs_part_partition_metrics row{};
  REQUIRE356(warm.inspect_partition(0,row,e)&&row.slot_options[0]==lefts&&row.slot_options[1]==rights);
  REQUIRE356(row.derivations==lefts*rights&&!row.derivation_offset);
  uint64_t best=p::none,best_rank{},rank{};
  for(unsigned part=0;part<1+unsigned(rotated);++part) {
    const unsigned nx=part?1:lefts,ny=part?1:rights;
    if(part){REQUIRE356(warm.inspect_partition(part,row,e)&&row.derivation_offset==lefts*rights&&row.derivations==1);}
    for(unsigned x=0;x<nx;++x)for(unsigned y=0;y<ny;++y,++rank) {
      const auto literal=f::display(part?1:x,part?0:y,false,bool(part));
      const auto truth=f::exhaustive(literal,data);
      if(truth.total<best){best=truth.total;best_rank=rank;}
      rs_context_limits limits{};limits.tile_classes=1;
      rs_part_display_metrics w{},c{};
      REQUIRE356(warm.score_display(part,x,y,query,limits,w,e)&&cold.score_display(part,x,y,query,limits,c,e));
      REQUIRE356(w.completed&&c.completed&&w.contextual_total==truth.total&&c.contextual_total==truth.total);
      REQUIRE356(w.derivation==rank&&c.derivation==rank&&w.classes_completed==a.classes);
      memory_budget output{32*p::mib};
      {rs_fold point{};rs_part_display_metrics made{};
       REQUIRE356(warm.materialize_display(part,x,y,point,{.memory=&output,.force_hash_collisions=true},query,limits,made,e));
       REQUIRE356(made.completed&&made.materialized&&made.verified&&made.score==truth.total&&made.ua_score==truth.ua);
       p::verify(point,literal,data);++whole_checks;}
      REQUIRE356(!output.current()&&!query.current());
    }
  }
  memory_budget incumbent{32*p::mib};rs_part_joint_limits limits{};limits.kernel.tile_classes=2;
  rs_part_joint_selection selected{};rs_part_joint_metrics search{};
  REQUIRE356(warm.select(selected,{.memory=&incumbent},query,limits,search,e));
  REQUIRE356(selected.completed&&selected.verified&&selected.score==best&&selected.derivation==best_rank);
  REQUIRE356(search.completed&&search.optimal&&search.identity_verifications==1&&!incumbent.current()&&!query.current());
}
void matrix(storage_backend storage) {
  p::phase="exact unchanged/changed primary alternatives, cold and full-state oracle";
  const auto data=f::observations();
  memory_budget source{128*p::mib},family{64*p::mib},cold_owner{64*p::mib},query{64*p::mib};
  {
    rs_fold base{},same{},left{},right{},other{},rotation{};
    p::make_fold(base,source,f::display(0,0),data,storage,true);
    p::make_fold(same,source,f::display(0,0,true),data,storage);
    p::make_fold(left,source,f::display(1,0,true),data,storage,true);
    p::make_fold(right,source,f::display(0,1,true),data,storage);
    p::make_fold(other,source,f::display(2,0,true),data,storage,true);
    p::make_fold(rotation,source,f::display(1,0,true,true),data,storage);
    rs_part_family a{},b{},c{},d{},e{},g{};rs_part_family_metrics origin{};error err{};
    REQUIRE356(a.initialize_partitioned(base,12,nullptr,0,family,query,{},origin,err));
    REQUIRE356(origin.prepared&&origin.seed_verified&&origin.context_work&&origin.seed_verification.work);
    append(b,a,same,family,query,true,0);
    append(c,b,left,family,query,false,1);
    append(d,c,right,family,query,false,1);
    append(e,d,other,family,query,false,1);
    append(g,e,rotation,family,query,false,2,1);
    const rs_fold* donors[]{&same,&left,&right,&other,&rotation};
    {
      rs_part_family cold{};rs_part_family_metrics built{};
      REQUIRE356(cold.initialize_partitioned(base,12,donors,5,cold_owner,query,{},built,err));
      scores(g,cold,data,3,2,true,query);
    }
    REQUIRE356(!cold_owner.current());
    {
      rs_part_family cold{};rs_part_family_metrics built{};
      REQUIRE356(cold.initialize_partitioned(base,12,donors,2,cold_owner,query,{},built,err));
      scores(c,cold,data,2,1,false,query);
    }
    // All earlier immutable versions keep their original domain and fresh query.
    REQUIRE356(inspect(a).derivations==1&&inspect(b).derivations==1);
    REQUIRE356(inspect(c).derivations==2&&inspect(d).derivations==4&&inspect(e).derivations==6);
    same_domain(inspect(a),origin);
  }
  REQUIRE356(!source.current()&&!family.current()&&!cold_owner.current()&&!query.current());
}
void equal_score_miss() {
  p::phase="equal scores and counts do not identify topology";
  auto data=f::observations();data.sites=1;
  for(auto& row:data.masks)row[0]=2;
  REQUIRE356(f::exhaustive(f::display(0,0),data).total==1);
  REQUIRE356(f::exhaustive(f::display(1,0,true),data).total==1);
  REQUIRE356(f::exhaustive(f::display(2,0,true),data).total==1);
  memory_budget source{64*p::mib},family{64*p::mib},query{64*p::mib};
  {rs_fold base{},one{},two{};p::make_fold(base,source,f::display(0,0),data);
   p::make_fold(one,source,f::display(1,0,true),data);p::make_fold(two,source,f::display(2,0,true),data);
   rs_part_family a{},b{},c{};rs_part_family_metrics r{};error err{};
   REQUIRE356(a.initialize_partitioned(base,12,nullptr,0,family,query,{},r,err));
   append(b,a,one,family,query,false,1);append(c,b,two,family,query,false,1);
   REQUIRE356(inspect(b).derivations==2&&inspect(c).derivations==3);}
  REQUIRE356(!source.current()&&!family.current()&&!query.current());
}
void failures() {
  p::phase="one-shot admission, exact incompatibility, quota, resource and cancellation rollback";
  const auto data=f::observations();memory_budget source{128*p::mib},family{64*p::mib},query{64*p::mib},foreign{64*p::mib};
  {rs_fold base{},same{},changed{};p::make_fold(base,source,f::display(0,0),data);
   p::make_fold(same,source,f::display(0,0,true),data);p::make_fold(changed,source,f::display(1,0,true),data);
   rs_part_family a{},b{};rs_part_family_metrics origin{};error err{};
   REQUIRE356(a.initialize_partitioned(base,12,nullptr,0,family,query,{},origin,err));
   const auto retained=family.current();
   auto deny=[&](const rs_part_family& predecessor,const rs_fold& incoming,memory_budget& fowner,memory_budget& qowner,rs_part_family_limits limits) {
     {rs_part_family dest{};rs_part_family_metrics result{};rs_part_family_append_metrics fresh{};error e{};
      REQUIRE356(!dest.append_from(predecessor,incoming,fowner,qowner,limits,result,fresh,e));
      REQUIRE356(!dest.usable()&&!fresh.completed&&!fresh.family_reused&&!fresh.context_reused&&!fresh.seed_reused);
      REQUIRE356(!result.prepared&&!result.seed_verified&&fresh.work<=limits.kernel.work.max_work);++denials;}
     same_domain(inspect(a),origin);REQUIRE356(family.current()==retained&&!query.current()&&!foreign.current());
   };
   rs_part_family absent{};rs_fold unready{};
   deny(absent,same,family,query,{});deny(a,unready,family,query,{});
   deny(a,same,foreign,query,{});deny(a,same,family,family,{});deny(a,same,family,source,{});
   for(unsigned variant=0;variant<4;++variant) {
     auto wrong=data;
     if(variant==0)wrong.masks[7][7]=1; // Non-primary observation still matters.
     if(variant==1)wrong.reference[0]=1;
     if(variant==2)wrong.identity="foreign-preparation356-reference";
     if(variant==3)wrong.rename_last=true;
     rs_fold incoming{};p::make_fold(incoming,source,f::display(1,0,true),wrong);
     deny(a,incoming,family,query,{});
   }
   for(unsigned variant=0;variant<6;++variant) {
     rs_part_family_limits limits{};
     if(variant==0)limits.max_sources=0;
     if(variant==1)limits.max_options=1;
     if(variant==2)limits.max_derivations=1;
     if(variant==3)limits.kernel.max_classes=1;
     if(variant==4)limits.kernel.tile_classes=0;
     if(variant==5)limits.kernel.work.max_work=0;
     deny(a,changed,family,query,limits);
   }
   ogi::stop_source stop{};REQUIRE356(stop.request_stop());rs_part_family_limits cancelled{};
   cancelled.kernel.cancellation=stop.get_token();deny(a,changed,family,query,cancelled);
   // Exhaust the original family budget while its immutable preparation lives.
   const auto available=family.limit()-family.current();REQUIRE356(family.charge(available,err));
   {rs_part_family shared{};append(shared,a,same,family,query,true,0);
    REQUIRE356(family.current()==family.limit());}
   {rs_part_family out{};rs_part_family_metrics r{};rs_part_family_append_metrics fresh{};
    REQUIRE356(!out.append_from(a,changed,family,query,{},r,fresh,err)&&!out.usable()&&!fresh.completed);++denials;}
   REQUIRE356(family.current()==family.limit());family.uncharge(available);
   REQUIRE356(family.current()==retained&&!query.current());
   append(b,a,same,family,query,true,0);
   {const auto before=inspect(b);rs_part_family_metrics r{};rs_part_family_append_metrics fresh{};
    REQUIRE356(!b.append_from(a,same,family,query,{},r,fresh,err)&&!fresh.completed);
    same_domain(inspect(b),before);++denials;}
   // Logical source ceilings include earlier primary-nongrowing appends.
   rs_part_family_limits single{};single.max_sources=1;
   {rs_part_family out{};rs_part_family_metrics r{};rs_part_family_append_metrics fresh{};
    REQUIRE356(!out.append_from(b,same,family,query,single,r,fresh,err)&&!out.usable()&&!fresh.completed);++denials;}
   // A successful retry has a fresh operation allowance, not an inherited prefix.
   {rs_part_family out{};const auto good=append(out,a,changed,family,query,false,1);
    rs_part_family_limits short_work{};short_work.kernel.work.max_work=good.work-1;
    const auto before_retry=family.current();
    {rs_part_family denied{};rs_part_family_metrics r{};rs_part_family_append_metrics fresh{};
     REQUIRE356(!denied.append_from(a,changed,family,query,short_work,r,fresh,err)&&!fresh.completed);++denials;}
    REQUIRE356(family.current()==before_retry&&!query.current());}
  }
  REQUIRE356(!source.current()&&!family.current()&&!query.current()&&!foreign.current());
}
void retirement() {
  p::phase="shared preparation survives source and predecessor retirement";
  const auto data=f::observations();memory_budget source{128*p::mib},family{64*p::mib},query{64*p::mib},output{32*p::mib};
  {rs_fold point{};
   {rs_part_family final{};
   {rs_fold base{},same{},left{},right{};p::make_fold(base,source,f::display(0,0),data);
    p::make_fold(same,source,f::display(0,0,true),data);p::make_fold(left,source,f::display(1,0,true),data);
    p::make_fold(right,source,f::display(0,1,true),data);
    rs_part_family a{},b{},c{};rs_part_family_metrics r{};error e{};
    REQUIRE356(a.initialize_partitioned(base,12,nullptr,0,family,query,{},r,e));
    append(b,a,same,family,query,true,0);append(c,b,left,family,query,false,1);append(final,c,right,family,query,false,1);}
   REQUIRE356(source.current()>0&&family.current()>0&&!query.current());
   {rs_part_display_metrics r{};error e{};
    REQUIRE356(final.materialize_display(0,1,1,point,{.memory=&output},query,{},r,e));
    REQUIRE356(r.completed&&r.verified);}
   }
   REQUIRE356(!family.current()&&!query.current()&&source.current()>0);
   p::verify(point,f::display(1,1),data);++whole_checks;
   {error e{};
    char path[]="/tmp/preparation356-owned-XXXXXX";const int fd=mkstemp(path);
    REQUIRE356(fd>=0&&!close(fd)&&!unlink(path));
    memory_budget writer{65552},reload_graph{32*p::mib},reload_fold{32*p::mib};rs_checkpoint_metrics saved{};
    REQUIRE356(point.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},saved,e));
    const auto truth=f::exhaustive(f::display(1,1),data);
    REQUIRE356(saved.completed&&saved.verified&&saved.published&&saved.reload_score.score==truth.total&&saved.reload_score.ua_score==truth.ua);
    REQUIRE356(!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current()&&!unlink(path));}
  }
  REQUIRE356(!source.current()&&!family.current()&&!query.current()&&!output.current());
}
void hard_source_ceiling() {
  p::phase="partitioned hard64 donor ceiling includes unchanged-primary appends";
  const auto data=f::observations();memory_budget source{64*p::mib},family{64*p::mib},query{64*p::mib};
  {rs_fold base{},same{};p::make_fold(base,source,f::display(0,0),data);
   p::make_fold(same,source,f::display(0,0,true),data);
   const rs_fold* donors[64]{};for(auto& donor:donors)donor=&same;
   rs_part_family origin{},denied{};rs_part_family_limits limits{};limits.max_sources=128;
   rs_part_family_metrics built{},failed{};rs_part_family_append_metrics fresh{};error e{};
   REQUIRE356(origin.initialize_partitioned(base,12,donors,64,family,query,limits,built,e));
   const auto before=inspect(origin);
   REQUIRE356(!denied.append_from(origin,same,family,query,limits,failed,fresh,e));
   REQUIRE356(!denied.usable()&&!fresh.completed&&!fresh.family_reused&&!fresh.context_reused&&!fresh.seed_reused);
   same_domain(inspect(origin),before);REQUIRE356(!query.current());++denials;}
  REQUIRE356(!source.current()&&!family.current()&&!query.current());
}
}
int main() {
  matrix(storage_backend::chain);matrix(storage_backend::cdra);equal_score_miss();failures();retirement();hard_source_ceiling();
  REQUIRE356(appends>=18&&reuses>=5&&extensions>=12&&whole_checks>=19&&denials>=19);
  printf("preparation356 native appends=%llu reuse=%llu extensions=%llu full_witnesses=%llu denials=%llu reused_allocations=%llu reused_metadata_copy_bytes=%llu PASS\n",
    (unsigned long long)appends,(unsigned long long)reuses,(unsigned long long)extensions,
    (unsigned long long)whole_checks,(unsigned long long)denials,
    (unsigned long long)reused_allocations,(unsigned long long)reused_metadata_copy_bytes);
}
