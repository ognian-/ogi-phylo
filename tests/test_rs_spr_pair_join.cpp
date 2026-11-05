#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include "../src/rs_context_internal.hpp" // Held message declaration.
#include "../src/rs_attached_minimum.hpp" // Frozen declarations; producer body unread.

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;namespace fixture=rs_context_test;
using message=rs_context_detail::message;using disposition=rs_joint_detail::attached_pair_status;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
uint64_t references{},mask_pairs{},matrix_checks{},literals{},malformed{},aliases{};
uint64_t successes{},incomplete{},geometry{},prefix_probes{},checkpoints{};
[[noreturn]] void fail_check(const char* expression,int line){fprintf(stderr,"SPR pair join:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))fail_check(#x,__LINE__);}while(false)
struct expected_pair {disposition status;unsigned state;uint64_t minimum;uint8_t states;};
// Literal four-state enumeration: do not use a mask intersection/union shortcut,
// first-bad-state bitmap, or any production arithmetic/response helper.
expected_pair reference(const message& first,const message& second){
  uint64_t best=none;uint8_t mask{};const message* ordered[]{&first,&second};
  for(unsigned state=0;state<4;++state){uint64_t cost[2]{};
    for(unsigned operand=0;operand<2;++operand){const auto& value=*ordered[operand];
      if(!value.states||value.states>15||value.minimum==none)return {disposition::invalid_response,state,0,0};
      cost[operand]=value.minimum;
      if(!(value.states&(1u<<state))){if(cost[operand]==none-1)return {disposition::overflow,state,0,0};++cost[operand];}
    }
    if(cost[1]>none-1-cost[0])return {disposition::overflow,state,0,0};
    const auto total=cost[0]+cost[1];
    if(total<best){best=total;mask=uint8_t(1u<<state);}else if(total==best)mask|=uint8_t(1u<<state);
  }
  return {disposition::matched,4,best,mask};
}
bool same(const message& a,const message& b){return a.minimum==b.minimum&&a.states==b.states;}
rs_joint_detail::attached_pair_result verify(const message& first,const message& second){
  const auto saved_first=first,saved_second=second;const auto expected=reference(first,second);
  const auto actual=rs_joint_detail::combine_two_attached(first,second);++references;
  CHECK(actual.status==expected.status&&actual.failure_state==expected.state&&actual.minimum==expected.minimum&&actual.states==expected.states);
  CHECK(same(first,saved_first)&&same(second,saved_second));
  if(actual.status==disposition::matched)CHECK(actual.failure_state==4&&actual.minimum<none&&actual.states&&actual.states<=15);
  else CHECK(actual.failure_state<4&&!actual.minimum&&!actual.states);
  return actual;
}
void matrix(){
  const uint64_t ordinary[][2]{{0,0},{1,3},{17,257},{uint64_t{1}<<40,uint64_t{1}<<32}};
  const uint64_t overflowing[][2]{{none-1,1},{none/2+1,none/2+1}};
  const auto began=references;
  for(unsigned a=1;a<=15;++a)for(unsigned b=1;b<=15;++b){++mask_pairs;
    for(const auto& base:ordinary)verify({base[0],uint8_t(a)},{base[1],uint8_t(b)});
    for(unsigned position=0;position<2;++position)for(uint64_t distance=1;distance<=4;++distance){message values[]{{0,uint8_t(a)},{0,uint8_t(b)}};values[position].minimum=none-distance;verify(values[0],values[1]);}
    for(const auto& base:overflowing)verify({base[0],uint8_t(a)},{base[1],uint8_t(b)});
  }
  matrix_checks=references-began;CHECK(mask_pairs==225&&matrix_checks==3150);
}
void literal_cases(){
  struct row {message first,second;disposition status;unsigned state;uint64_t minimum;uint8_t states;};
  const row cases[]{
    {{0,1},{0,1},disposition::matched,4,0,1},
    {{0,1},{0,2},disposition::matched,4,1,3},
    {{0,3},{0,6},disposition::matched,4,0,2},
    {{2,15},{3,15},disposition::matched,4,5,15},
    {{none-3,1},{0,1},disposition::matched,4,none-3,1},
    {{none-2,1},{0,1},disposition::overflow,1,0,0},
    {{none-2,3},{0,3},disposition::overflow,2,0,0},
    {{none-2,7},{0,7},disposition::overflow,3,0,0},
    {{none-2,14},{0,14},disposition::overflow,0,0,0},
    {{none-1,15},{0,15},disposition::matched,4,none-1,15},
    {{none-1,1},{0,15},disposition::overflow,1,0,0},
    {{none-1,15},{1,15},disposition::overflow,0,0,0},
    {{none-1,2},{0,0},disposition::overflow,0,0,0},
    {{none-1,1},{0,0},disposition::invalid_response,0,0,0},
    {{0,0},{none-1,2},disposition::invalid_response,0,0,0},
    {{none,15},{0,15},disposition::invalid_response,0,0,0},
    {{0,16},{0,15},disposition::invalid_response,0,0,0}
  };
  for(const auto& row:cases){const auto value=verify(row.first,row.second);++literals;CHECK(value.status==row.status&&value.failure_state==row.state&&value.minimum==row.minimum&&value.states==row.states);}
  CHECK(literals==17);
}
void malformed_and_aliases(){
  const unsigned bad_masks[]{0,16,255};
  for(unsigned position=0;position<2;++position){
    for(unsigned mask:bad_masks){message values[]{{0,15},{0,15}};values[position].states=uint8_t(mask);const auto value=verify(values[0],values[1]);++malformed;CHECK(value.status==disposition::invalid_response&&!value.failure_state);}
    message values[]{{0,15},{0,15}};values[position].minimum=none;const auto value=verify(values[0],values[1]);++malformed;CHECK(value.status==disposition::invalid_response&&!value.failure_state);
  }
  const uint64_t minima[]{0,5,none/2,none-1};
  for(unsigned mask=1;mask<=15;++mask)for(const auto minimum:minima){const message value{minimum,uint8_t(mask)};verify(value,value);++aliases;}
  CHECK(malformed==8&&aliases==60&&references==3235);
}
struct truth {
  oracle::numeric tree;oracle::optimum best{};uint64_t classes{},positive{},paths{},roots{},residuals{},moves{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK((tree.leaves==3||tree.leaves==4||tree.leaves==6)&&tree.count==2*tree.leaves-1&&tree.count<=11);
    best=oracle::independent(tree,data);classes=oracle::class_count(data,tree.leaves);
    for(unsigned cut=0;cut<tree.count;++cut){if(int(cut)==tree.root)continue;int bridge{};const auto rest=oracle::residual(tree,cut,bridge);uint64_t nodes{},path{};
      for(unsigned id=0;id<rest.count;++id)nodes+=rest.nodes[id].live;
      if(nodes==1)continue;
      for(auto id=tree.nodes[unsigned(tree.nodes[cut].parent)].parent;id>=0;id=tree.nodes[unsigned(id)].parent)++path;
      ++positive;paths+=path;roots+=path!=0;residuals+=nodes;moves+=nodes-1;
    }
    CHECK(positive==best.eligible_cuts&&moves==best.moves&&residuals==best.residual_cells);
  }
};
fixture::domain rich(){fixture::domain out{};out.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned site=0;site<4;++site){out.reference[site]=uint8_t(site==3);for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=columns[site][leaf];}return out;}
fixture::domain plateau(){fixture::domain out{};out.sites=3;for(unsigned leaf=0;leaf<6;++leaf)for(unsigned site=0;site<3;++site)out.masks[leaf][site]=1;out.masks[0][1]=3;out.masks[1][2]=5;return out;}
void observations(const rs_fold& fold,const truth& expected,const fixture::domain& input){
  CHECK(fold.metrics().logical_leaves==expected.tree.leaves&&fold.observations().site_count()==input.sites&&fold.observations().class_count()==expected.classes);error err{};
  for(unsigned leaf=0;leaf<expected.tree.leaves;++leaf){char name[64]{};const auto size=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);CHECK(size>0&&fold.name(leaf).size==unsigned(size)&&!memcmp(fold.name(leaf).data,name,size_t(size)));for(uint64_t site=0;site<input.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==input.masks[leaf][site]);}}
  uint64_t total{};
  for(uint64_t c=0;c<expected.classes;++c){const auto* cls=fold.observations().class_info(c);CHECK(cls&&cls->representative_site&&cls->representative_site<=input.sites);const auto representative=cls->representative_site-1;CHECK(cls->reference==input.reference[representative]);uint64_t weight{};
    for(uint64_t site=0;site<input.sites;++site){bool equal=input.reference[site]==input.reference[representative];for(unsigned leaf=0;leaf<expected.tree.leaves;++leaf)equal=equal&&input.masks[leaf][site]==input.masks[leaf][representative];if(equal){++weight;CHECK(fold.observations().site_class(site+1)==c);}}
    CHECK(weight==cls->weight);total+=weight;
  }CHECK(total==input.sites);
}
void initialize(rs_fold& fold,memory_budget& owner,const char* shape,const fixture::domain& input){memory_budget raw{16*mib};graph graph{};error err{};rs_fold_metrics report{};CHECK(fixture::fixture(graph,{.memory=&raw},err,shape,input)&&fold.initialize(graph,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},report,err));oracle::same_topology(fold,oracle::authored_tree(shape),true);}
void science(const rs_fold& fold,const truth& expected,const fixture::domain& input,const rs_spr_metrics& r){
  CHECK(r.prepared&&r.seed_verified&&r.completed&&r.verified&&r.status==rs_status::complete&&r.seed_score==expected.best.baseline&&r.seed_ua_score==expected.best.baseline_ua&&r.score==expected.best.score&&r.ua_score==expected.best.ua);
  CHECK(r.selected_cut==expected.best.cut&&r.selected_target==expected.best.target&&r.cuts==expected.best.cuts&&r.cuts_completed==r.cuts&&r.moves==expected.moves&&r.moves_scored==r.moves&&r.target_class_cells==expected.classes*expected.moves&&(r.outside_node_class_cells-r.frozen_outside_node_class_cells)==expected.classes*expected.residuals);
  CHECK(r.improved==(expected.best.cut!=none)&&r.no_eligible==!expected.moves&&r.plateau==(!r.improved&&r.moves!=0)&&r.winner_attempts==uint64_t(r.improved)&&r.winner_verified==r.winner_attempts&&r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score);
  oracle::same_topology(fold,expected.best.tree);observations(fold,expected,input);
}
rs_spr_limits policy(unsigned mode){rs_spr_limits out{};out.tile_classes=2;out.reuse_inside=mode!=0;out.cut_batch=mode==2?2:64;return out;}
struct attempt {bool ok{};rs_spr_metrics report{};};
attempt run(const rs_fold& source,const truth& expected,const fixture::domain& input,rs_spr_limits limits,uint64_t query_bytes=16*mib){memory_budget query{query_bytes},output{16*mib};attempt out{};
  {buffer<uint8_t> qs{query},os{output};error err{};CHECK(qs.resize(11,err)&&os.resize(37,err));for(size_t i=0;i<11;++i)qs[i]=uint8_t(23+i);for(size_t i=0;i<37;++i)os[i]=uint8_t(53+i);const auto qb=query.current(),ob=output.current();
    {rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);const auto& r=out.report;
      if(out.ok){
        // Independent held ABI geometry: header16,node48,message16,costrow32.
        const uint64_t oc_n=source.node_count(),oc_c=source.observations().class_count(),oc_k=expected.positive;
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
++successes;science(winner,expected,input,r);CHECK(&winner.observations()==&source.observations()&&r.work<=limits.work.max_work);
        if(limits.reuse_inside){++geometry;const auto tiles=(expected.classes+limits.tile_classes-1)/limits.tile_classes,capacity=expected.positive<limits.cut_batch?expected.positive:limits.cut_batch,batches=(expected.positive+capacity-1)/capacity;const bool cached=tiles>1&&batches>1;
          CHECK(r.patched_node_class_cells==expected.classes*expected.paths&&(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==expected.classes*(expected.residuals+2*expected.roots)&&r.patched_message_reads==expected.classes*(2*expected.paths-expected.roots));
          CHECK(r.reuse_positive_cuts==expected.positive&&r.reuse_batch_capacity==capacity&&r.reuse_batches==batches&&r.reuse_plan_replays==expected.positive*tiles&&r.frozen_cache_ready==cached&&r.frozen_tiles==(cached?1:batches)*tiles&&r.frozen_node_class_cells==(cached?1:batches)*expected.tree.count*expected.classes);
          if(cached)CHECK(r.frozen_cache_init_work==expected.tree.count*limits.tile_classes*tiles&&r.frozen_cache_hits==(batches-1)*tiles&&r.frozen_cache_bytes);else CHECK(!r.frozen_cache_init_work&&!r.frozen_cache_hits&&!r.frozen_cache_bytes);
        }else CHECK(!r.reuse_enabled&&!(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))&&!r.patched_message_reads&&!r.frozen_cache_ready&&!r.frozen_cache_bytes);
      }else{++incomplete;CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&!r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&r.selected_cut==none&&r.selected_target==none&&!r.verification.completed&&r.work<=limits.work.max_work);}
    }CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());for(size_t i=0;i<11;++i)CHECK(qs[i]==uint8_t(23+i));for(size_t i=0;i<37;++i)CHECK(os[i]==uint8_t(53+i));
  }CHECK(!query.current()&&!output.current());return out;
}
void gates(const rs_fold& source,const truth& expected,const fixture::domain& input,const rs_spr_metrics& complete){
  uint64_t full_work=complete.work;
  if(complete.frozen_outside_cache_ready){
    // Actual authored domain: first cold batch owns29 of unchanged total J107.
    CHECK(complete.classes==3&&complete.frozen_outside_reuse_cells==107);
    full_work=complete.work+complete.frozen_outside_reuse_cells+3*29-complete.frozen_outside_cache_init_work-complete.frozen_outside_cache_encode_work-(6*complete.frozen_outside_node_class_cells-5*complete.classes);
  }
  // These legacy pair gates deliberately exercise the inside-only fallback.
  const auto threshold=[&](bool patch,uint64_t wanted){uint64_t low{},high=full_work;
    const auto probe=[&](uint64_t cap){auto limits=policy(2);limits.work.max_work=cap;++prefix_probes;const auto r=run(source,expected,input,limits,3795);CHECK(!r.ok);return patch?r.report.patched_node_class_cells:r.report.outside_node_class_cells;};
    while(high-low>1){const auto mid=low+(high-low)/2;if(probe(mid)>=wanted)high=mid;else low=mid;}
    CHECK(high<full_work&&probe(high-1)==wanted-1&&probe(high)==wanted);return high;
  };
  const auto patch1=threshold(true,1),patch2=threshold(true,2),incoming1=threshold(false,3),incoming2=threshold(false,4);
  // Two columns in the first patch row: one outer+two getters+four states.
  // After the two reference-root columns, each nonroot incoming column uses
  // one outer+one getter+four states. No new private instrumentation is used.
  CHECK(patch2-patch1==7&&incoming2-incoming1==6);
}
void consumers(){
  const char* shapes[]{"(((a,b),c),((d,e),f))","(a,(b,c))","(((a,b),c),d)"};
  for(unsigned shape=0;shape<3;++shape){const auto input=shape==2?plateau():rich();const truth expected{shapes[shape],input};CHECK(expected.classes==3);
    if(!shape)CHECK(expected.positive==10&&expected.paths==12&&expected.residuals==78&&expected.moves==68&&expected.classes*expected.paths==36&&expected.classes*(expected.residuals-expected.positive)==204&&expected.classes*(expected.paths+expected.residuals-expected.positive)==240&&expected.best.baseline==7&&expected.best.baseline_ua==1&&expected.best.score==5&&expected.best.ua==1&&expected.best.cut==0&&expected.best.target==2);
    if(shape==1)CHECK(expected.positive==3&&expected.paths==2&&expected.residuals==9&&expected.moves==6);
    if(shape==2)CHECK(!expected.best.score&&!expected.best.ua&&expected.best.cut==none);
    memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shapes[shape],input);
      for(unsigned mode=0;mode<3;++mode){auto limits=policy(mode);const auto full=run(source,expected,input,limits);CHECK(full.ok);limits.work.max_work=full.report.work;CHECK(run(source,expected,input,limits).ok);--limits.work.max_work;CHECK(!run(source,expected,input,limits).ok);
        if(!shape){ogi::stop_source stopped{};CHECK(stopped.request_stop());limits=policy(mode);limits.cancellation=stopped.get_token();const auto halt=run(source,expected,input,limits);CHECK(!halt.ok&&halt.report.cancelled&&!halt.report.work&&!halt.report.seed_verified);if(mode==2)gates(source,expected,input,full.report);}
      }
    }CHECK(!owner.current());
  }
  CHECK(successes==18&&geometry==12&&incomplete==prefix_probes+12);
}
void checkpoint(){
  const auto input=rich();const char* shape="(((a,b),c),((d,e),f))";const truth expected{shape,input};memory_budget owner{16*mib},output{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib},query{16*mib};char path[]="/tmp/ogi-pair-join-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold winner{};{rs_fold source{};initialize(source,owner,shape,input);{memory_budget search{16*mib};rs_spr_metrics r{};error err{};CHECK(winner.spr_sweep_from(source,{.memory=&output},search,policy(2),r,err));science(winner,expected,input,r);CHECK((r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==282&&r.patched_message_reads==48&&r.frozen_cache_ready&&r.frozen_cache_hits==8&&!search.current());}}
    CHECK(owner.current());error err{};rs_score_metrics score{};CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==5&&score.ua_score==1&&!query.current());rs_checkpoint_metrics report{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},report,err)&&report.completed&&report.verified&&report.published&&report.source_score.score==5&&report.source_score.ua_score==1&&report.reload_score.score==5&&report.reload_score.ua_score==1&&report.compatibility.compatible);++checkpoints;
  }CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
  {input_source file{};graph graph{};rs_fold restored{};error err{};rs_fold_metrics prepared{};const load_options load{.memory=&reload_graph};CHECK(file.open(path,{},query,err)&&load_native(file.view(),load,graph,err)&&finalize_graph(graph,load,err)&&validate_semantics(graph,load,err)&&restored.initialize(graph,{.memory=&reload_fold},rs_normalization::input_order_left_comb,{},prepared,err));oracle::same_topology(restored,expected.best.tree);observations(restored,expected,input);rs_score_metrics score{};CHECK(restored.score({},score,err,&query)&&score.completed&&score.score==5&&score.ua_score==1);}
  CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current()&&!unlink(path));
}
}
int main(){matrix();literal_cases();malformed_and_aliases();consumers();checkpoint();CHECK(checkpoints==1);printf("pair_join references=%llu mask_pairs=%llu matrix=%llu literals=%llu malformed=%llu aliases=%llu consumer_successes=%llu intended_incomplete=%llu geometry=%llu prefix_probes=%llu retired_checkpoints=%llu balanced_pair_cells=240 general_pair_reference_gates=960 balanced_frozen=282 balanced_patched=48 patch_gap=7 incoming_gap=6\n",static_cast<unsigned long long>(references),static_cast<unsigned long long>(mask_pairs),static_cast<unsigned long long>(matrix_checks),static_cast<unsigned long long>(literals),static_cast<unsigned long long>(malformed),static_cast<unsigned long long>(aliases),static_cast<unsigned long long>(successes),static_cast<unsigned long long>(incomplete),static_cast<unsigned long long>(geometry),static_cast<unsigned long long>(prefix_probes),static_cast<unsigned long long>(checkpoints));}
