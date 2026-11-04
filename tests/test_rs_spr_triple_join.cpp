#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include "../src/rs_context_internal.hpp" // Held message declaration.
#include "../src/rs_attached_minimum.hpp" // Frozen API; author did not read its implementation.

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;namespace fixture=rs_context_test;
using message=rs_context_detail::message;using join_status=rs_joint_detail::attached_triple_status;
constexpr uint64_t inf=rs_envelope_infinity,mib=uint64_t{1}<<20;
uint64_t reference_checks{},mask_triples{},literal_checks{},alias_checks{},consumer_successes{},consumer_incomplete{},checkpoints{};
[[noreturn]] void fail_check(const char* expression,int line){fprintf(stderr,"SPR triple join:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))fail_check(#x,__LINE__);}while(false)
struct expected_join {join_status status;unsigned state;uint64_t minimum;};
// Deliberately enumerate the four logical states. Do not share the production
// union/intersection shortcut, bad-state bitmap, or any production arithmetic leaf.
expected_join reference_join(const message& x,const message& target,const message& incoming){
  uint64_t minimum=inf;const message* inputs[]{&x,&target,&incoming};
  for(unsigned state=0;state<4;++state){uint64_t response[3]{};
    // All three ordered operand checks precede either pair sum in this state.
    for(unsigned operand=0;operand<3;++operand){const auto& value=*inputs[operand];
      if(!value.states||value.states>15||value.minimum==inf)return {join_status::invalid_response,state,0};
      response[operand]=value.minimum;
      if(!(value.states&(1u<<state))){if(response[operand]==inf-1)return {join_status::overflow,state,0};++response[operand];}
    }
    if(response[1]>inf-1-response[0])return {join_status::overflow,state,0};
    const auto pair=response[0]+response[1];
    if(response[2]>inf-1-pair)return {join_status::overflow,state,0};
    const auto total=pair+response[2];if(total<minimum)minimum=total;
  }
  return {join_status::matched,4,minimum};
}
bool unchanged(const message& a,const message& b){return a.minimum==b.minimum&&a.states==b.states;}
rs_joint_detail::attached_triple_result verify_join(const message& x,const message& target,const message& incoming){
  const auto before_x=x,before_target=target,before_incoming=incoming;const auto expected=reference_join(x,target,incoming);
  const auto actual=rs_joint_detail::minimum_three_attached(x,target,incoming);++reference_checks;
  CHECK(actual.status==expected.status&&actual.failure_state==expected.state&&actual.minimum==expected.minimum);
  CHECK(unchanged(x,before_x)&&unchanged(target,before_target)&&unchanged(incoming,before_incoming));
  if(actual.status==join_status::matched)CHECK(actual.failure_state==4&&actual.minimum<inf);
  else CHECK(actual.failure_state<4&&!actual.minimum);
  return actual;
}
void legal_masks(){const uint64_t ordinary[][3]{{0,0,0},{1,3,7},{17,0,257},{uint64_t{1}<<40,uint64_t{1}<<32,42}};
  const uint64_t overflowing_sums[][3]{{inf-1,1,0},{inf/2+1,inf/2+1,0}};const auto began=reference_checks;
  for(unsigned a=1;a<=15;++a)for(unsigned b=1;b<=15;++b)for(unsigned c=1;c<=15;++c){++mask_triples;
    for(const auto& base:ordinary)verify_join({base[0],uint8_t(a)},{base[1],uint8_t(b)},{base[2],uint8_t(c)});
    for(unsigned position=0;position<3;++position)for(uint64_t distance=1;distance<=4;++distance){message values[]{{0,uint8_t(a)},{0,uint8_t(b)},{0,uint8_t(c)}};values[position].minimum=inf-distance;verify_join(values[0],values[1],values[2]);}
    for(const auto& base:overflowing_sums)verify_join({base[0],uint8_t(a)},{base[1],uint8_t(b)},{base[2],uint8_t(c)});
  }CHECK(mask_triples==3375&&reference_checks-began==60750);
}
void literals(){struct vector {message x,target,incoming;join_status status;unsigned state;uint64_t minimum;};
  const vector vectors[]{
    {{0,1},{0,1},{0,1},join_status::matched,4,0},
    {{0,1},{0,1},{0,2},join_status::matched,4,1},
    {{0,1},{0,2},{0,4},join_status::matched,4,2},
    {{0,3},{0,6},{0,5},join_status::matched,4,1},
    {{2,15},{3,15},{5,15},join_status::matched,4,10},
    {{inf-4,1},{0,1},{0,1},join_status::matched,4,inf-4},
    {{inf-3,1},{0,1},{0,1},join_status::overflow,1,0},
    {{inf-3,3},{0,3},{0,3},join_status::overflow,2,0},
    {{inf-3,7},{0,7},{0,7},join_status::overflow,3,0},
    {{inf-3,14},{0,14},{0,14},join_status::overflow,0,0},
    {{inf-1,15},{0,15},{0,15},join_status::matched,4,inf-1},
    {{inf-1,1},{0,15},{0,15},join_status::overflow,1,0},
    {{inf-1,15},{1,15},{0,15},join_status::overflow,0,0},
    {{inf-1,15},{inf-1,15},{0,15},join_status::overflow,0,0},
    {{inf-1,2},{0,0},{0,15},join_status::overflow,0,0},
    {{inf-1,1},{0,0},{0,15},join_status::invalid_response,0,0},
    {{inf-1,15},{1,15},{0,0},join_status::invalid_response,0,0},
    {{0,0},{inf-1,2},{0,15},join_status::invalid_response,0,0},
    {{inf,15},{0,15},{0,15},join_status::invalid_response,0,0},
    {{0,16},{0,15},{0,15},join_status::invalid_response,0,0}
  };
  for(const auto& v:vectors){const auto actual=verify_join(v.x,v.target,v.incoming);++literal_checks;CHECK(actual.status==v.status&&actual.failure_state==v.state&&actual.minimum==v.minimum);}CHECK(literal_checks==20);
}
void malformed_and_aliases(){const unsigned bad_masks[]{0,16,255};
  for(unsigned position=0;position<3;++position){for(const auto mask:bad_masks){message values[]{{0,15},{0,15},{0,15}};values[position].states=uint8_t(mask);const auto actual=verify_join(values[0],values[1],values[2]);CHECK(actual.status==join_status::invalid_response&&!actual.failure_state&&!actual.minimum);}
    message values[]{{0,15},{0,15},{0,15}};values[position].minimum=inf;const auto actual=verify_join(values[0],values[1],values[2]);CHECK(actual.status==join_status::invalid_response&&!actual.failure_state&&!actual.minimum);
  }
  const uint64_t minima[]{0,5,inf/3,inf-1};
  for(unsigned mask=1;mask<=15;++mask)for(const auto minimum:minima){message a{minimum,uint8_t(mask)},b{0,15};verify_join(a,a,a);verify_join(a,a,b);verify_join(a,b,a);verify_join(b,a,a);alias_checks+=4;}
  message a{5,1};const auto same=verify_join(a,a,a);++alias_checks;CHECK(same.status==join_status::matched&&same.failure_state==4&&same.minimum==15);
  message pair{2,3},other{0,4};const auto aliased=verify_join(pair,pair,other);++alias_checks;CHECK(aliased.status==join_status::matched&&aliased.failure_state==4&&aliased.minimum==5);
  message reserved{inf/3,15};const auto staged=verify_join(reserved,reserved,reserved);++alias_checks;CHECK(staged.status==join_status::overflow&&!staged.failure_state&&!staged.minimum);
  CHECK(alias_checks==243&&reference_checks==61025);
}
struct truth {
  oracle::numeric tree;oracle::optimum best{};uint64_t classes{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK((tree.leaves==4||tree.leaves==6)&&tree.count==2*tree.leaves-1&&tree.count<=11);
    best=oracle::independent(tree,data);classes=oracle::class_count(data,tree.leaves);
  }
};
void observations(const rs_fold& fold,const fixture::domain& data,unsigned leaves){
  CHECK(fold.metrics().logical_leaves==leaves&&fold.observations().site_count()==data.sites&&fold.observations().class_count()==oracle::class_count(data,leaves));error err{};
  for(unsigned leaf=0;leaf<leaves;++leaf){char name[64]{};const auto length=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);CHECK(length>0&&fold.name(leaf).size==unsigned(length)&&!memcmp(fold.name(leaf).data,name,size_t(length)));for(uint64_t site=0;site<data.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}}
  uint64_t total_weight{};for(uint64_t c=0;c<fold.observations().class_count();++c){const auto* cls=fold.observations().class_info(c);CHECK(cls&&cls->representative_site&&cls->representative_site<=data.sites);const auto representative=cls->representative_site-1;CHECK(cls->reference==data.reference[representative]);uint64_t weight{};
    for(uint64_t site=0;site<data.sites;++site){bool equal=data.reference[site]==data.reference[representative];for(unsigned leaf=0;leaf<leaves;++leaf)equal=equal&&data.masks[leaf][site]==data.masks[leaf][representative];if(equal){++weight;CHECK(fold.observations().site_class(site+1)==c);}}CHECK(weight==cls->weight);total_weight+=weight;
  }CHECK(total_weight==data.sites);
}
void initialize(rs_fold& fold,memory_budget& owner,const char* shape,const fixture::domain& data){memory_budget raw{16*mib};graph source{};error err{};rs_fold_metrics prepared{};CHECK(fixture::fixture(source,{.memory=&raw},err,shape,data)&&fold.initialize(source,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},prepared,err));oracle::same_topology(fold,oracle::authored_tree(shape),true);}
void scientific(const rs_fold& fold,const truth& value,const fixture::domain& data,const rs_spr_metrics& r){
  CHECK(r.completed&&r.verified&&r.seed_verified&&r.status==rs_status::complete&&r.seed_score==value.best.baseline&&r.seed_ua_score==value.best.baseline_ua&&r.score==value.best.score&&r.ua_score==value.best.ua&&r.selected_cut==value.best.cut&&r.selected_target==value.best.target&&r.cuts==value.best.cuts&&r.cuts_completed==r.cuts&&r.moves==value.best.moves&&r.moves_scored==r.moves&&r.target_class_cells==value.classes*r.moves&&(r.outside_node_class_cells-r.frozen_outside_node_class_cells)==value.classes*value.best.residual_cells&&r.improved==(value.best.cut!=inf)&&r.plateau==(!r.improved&&!r.no_eligible)&&!r.no_eligible&&r.winner_verified==uint64_t(r.improved)&&r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score);oracle::same_topology(fold,value.best.tree);observations(fold,data,value.tree.leaves);
}
struct attempt {bool ok{};rs_spr_metrics report{};};
attempt sweep(const rs_fold& source,const truth& value,const fixture::domain& data,rs_spr_limits limits,uint64_t query_bytes=16*mib){memory_budget output{16*mib},query{query_bytes};attempt out{};
  {buffer<uint8_t> osaved{output},qsaved{query};error err{};CHECK(osaved.resize(37,err)&&qsaved.resize(11,err));for(size_t i=0;i<37;++i)osaved[i]=uint8_t(41+i);for(size_t i=0;i<11;++i)qsaved[i]=uint8_t(83+i);const auto ob=output.current(),qb=query.current();
    {rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);const auto& r=out.report;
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
          oc_i=oc_n*oc_w*oc_t;oc_q=oc_n*oc_c;oc_charge=16+oc_i*8;oc_outside_charge=16+oc_i*8;oc_need=27+oc_prior+oc_buffers+oc_charge+oc_outside_charge;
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
                r.frozen_cache_encode_work==(ic_on?oc_q:0)&&
                r.frozen_cache_decode_work==(ic_on?(ic_batches-1)*oc_q:0));
        }
++consumer_successes;scientific(winner,value,data,r);CHECK(&winner.observations()==&source.observations()&&r.work<=limits.work.max_work);
        if(limits.reuse_inside){const auto tiles=(value.classes+limits.tile_classes-1)/limits.tile_classes,k=value.best.eligible_cuts,capacity=k<limits.cut_batch?k:limits.cut_batch,batches=(k+capacity-1)/capacity;const bool cached=batches>1&&tiles>1;CHECK(r.frozen_cache_ready==cached&&r.frozen_tiles==(cached?1:batches)*tiles&&r.frozen_node_class_cells==(cached?1:batches)*value.tree.count*value.classes&&r.reuse_plan_replays==k*tiles);if(cached)CHECK(r.frozen_cache_init_work==value.tree.count*limits.tile_classes*tiles&&r.frozen_cache_hits==(batches-1)*tiles&&r.frozen_cache_bytes);else CHECK(!r.frozen_cache_init_work&&!r.frozen_cache_hits&&!r.frozen_cache_bytes);}
        else CHECK(!r.reuse_enabled&&!r.frozen_cache_ready&&!r.frozen_cache_bytes&&!r.frozen_cache_init_work&&!r.frozen_cache_hits);
      }else{++consumer_incomplete;CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&!r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&r.selected_cut==inf&&r.selected_target==inf&&!r.verification.completed&&r.work<=limits.work.max_work);}
    }CHECK(output.current()==ob&&query.current()==qb&&!query.scratch_current());for(size_t i=0;i<37;++i)CHECK(osaved[i]==uint8_t(41+i));for(size_t i=0;i<11;++i)CHECK(qsaved[i]==uint8_t(83+i));
  }CHECK(!output.current()&&!query.current());return out;
}
fixture::domain rich(){fixture::domain data{};data.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned c=0;c<4;++c){data.reference[c]=uint8_t(c==3);for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][c]=columns[c][leaf];}return data;}
fixture::domain plateau(){fixture::domain data{};data.sites=3;for(unsigned leaf=0;leaf<6;++leaf)for(unsigned c=0;c<3;++c)data.masks[leaf][c]=1;data.masks[0][1]=3;data.masks[1][2]=5;return data;}
void real_consumers(){const char* shapes[]{"(((a,b),c),((d,e),f))","(((((a,b),c),d),e),f)","(((a,b),c),d)"};
  for(unsigned mode=0;mode<3;++mode){const auto data=mode==2?plateau():rich();const truth value{shapes[mode],data};CHECK(value.classes==3);if(!mode)CHECK(value.best.baseline==7&&value.best.baseline_ua==1&&value.best.score==5&&value.best.ua==1&&value.best.cut==0&&value.best.target==2);if(mode==2)CHECK(!value.best.score&&value.best.cut==inf);
    memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shapes[mode],data);
      for(unsigned policy=0;policy<3;++policy){rs_spr_limits limits{};limits.tile_classes=2;limits.reuse_inside=policy!=0;limits.cut_batch=policy==2?2:64;const auto full=sweep(source,value,data,limits);CHECK(full.ok);auto exact=limits;exact.work.max_work=full.report.work;CHECK(sweep(source,value,data,exact).ok);--exact.work.max_work;const auto short_work=sweep(source,value,data,exact);CHECK(!short_work.ok&&short_work.report.seed_verified);
        if(!mode){ogi::stop_source stopped{};CHECK(stopped.request_stop());auto cancel=limits;cancel.cancellation=stopped.get_token();const auto halted=sweep(source,value,data,cancel);CHECK(!halted.ok&&halted.report.cancelled&&!halted.report.work&&!halted.report.seed_verified);}
      }
    }CHECK(!owner.current());
  }CHECK(consumer_successes==18&&consumer_incomplete==12);
}
void retired_checkpoint(){const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib},output{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib},score_query{16*mib};char path[]="/tmp/ogi-triple-join-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold winner{};{rs_fold source{};initialize(source,owner,shape,data);{memory_budget query{16*mib};error err{};rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=2;limits.tile_classes=2;rs_spr_metrics r{};CHECK(winner.spr_sweep_from(source,{.memory=&output},query,limits,r,err));scientific(winner,value,data,r);CHECK(r.frozen_cache_ready&&r.frozen_cache_hits==8&&!query.current());}}
    CHECK(owner.current());rs_score_metrics score{};error err{};CHECK(winner.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1&&!score_query.current());rs_checkpoint_metrics cp{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&score_query},{},cp,err)&&cp.completed&&cp.verified&&cp.published&&cp.source_score.score==5&&cp.source_score.ua_score==1&&cp.reload_score.score==5&&cp.reload_score.ua_score==1&&cp.compatibility.compatible);++checkpoints;
  }CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current());
  {input_source input{};graph restored{};rs_fold fold{};error err{};rs_fold_metrics ready{};const load_options load{.memory=&reload_graph};CHECK(input.open(path,{},score_query,err)&&load_native(input.view(),load,restored,err)&&finalize_graph(restored,load,err)&&validate_semantics(restored,load,err)&&fold.initialize(restored,{.memory=&reload_fold},rs_normalization::input_order_left_comb,{},ready,err));oracle::same_topology(fold,value.best.tree);observations(fold,data,6);rs_score_metrics score{};CHECK(fold.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1);}
  CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current()&&!unlink(path));
}
}
int main(){legal_masks();literals();malformed_and_aliases();real_consumers();retired_checkpoint();printf("triple_join references=%llu mask_triples=%llu literals=%llu aliases=%llu consumer_successes=%llu intended_incomplete=%llu retired_checkpoints=%llu\n",static_cast<unsigned long long>(reference_checks),static_cast<unsigned long long>(mask_triples),static_cast<unsigned long long>(literal_checks),static_cast<unsigned long long>(alias_checks),static_cast<unsigned long long>(consumer_successes),static_cast<unsigned long long>(consumer_incomplete),static_cast<unsigned long long>(checkpoints));}
