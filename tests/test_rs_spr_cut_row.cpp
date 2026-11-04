#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include "../src/rs_context_internal.hpp" // Held record sizes only; no production DP calls.

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
uint64_t successful{},incomplete{},geometry_checks{},prefix_probes{},controller_checks{},checkpoints{};
[[noreturn]] void fail_check(const char* expression,int line){fprintf(stderr,"SPR cut row:%d %s\n",line,expression);abort();}
#define CHECK(x) do{if(!(x))fail_check(#x,__LINE__);}while(false)
struct reads {uint64_t frozen{},patched{};};
struct cut_model {
  unsigned cut{},bridge{},residual_nodes{},path_count{},target_count{};
  unsigned path[16]{},targets[16]{};reads patch{},incoming{},target{};
  bool patched(unsigned source) const {for(unsigned i=0;i<path_count;++i)if(path[i]==source)return true;return false;}
  void get(reads& output,unsigned source) const {if(patched(source))++output.patched;else ++output.frozen;}
};
cut_model independent_cut(const oracle::numeric& source,unsigned cut){cut_model out{};out.cut=cut;int bridge{};const auto rest=oracle::residual(source,cut,bridge);CHECK(bridge>=0);out.bridge=unsigned(bridge);
  const auto parent=source.nodes[cut].parent;CHECK(parent>=0);const auto& p=source.nodes[unsigned(parent)];const auto sibling=p.left==int(cut)?p.right:p.left;
  for(auto ancestor=p.parent;ancestor>=0;ancestor=source.nodes[unsigned(ancestor)].parent){CHECK(out.path_count<16);out.path[out.path_count++]=unsigned(ancestor);}
  for(unsigned i=0;i<rest.count;++i)out.residual_nodes+=rest.nodes[i].live;
  if(out.residual_nodes==1)return out;
  CHECK(out.residual_nodes>=3&&(out.residual_nodes&1));
  // Binary ancestor recurrences need both child responses, after suppression.
  for(unsigned i=0;i<out.path_count;++i){const auto& node=source.nodes[out.path[i]];auto left=node.left,right=node.right;if(left==parent)left=sibling;if(right==parent)right=sibling;CHECK(left>=0&&right>=0);out.get(out.patch,unsigned(left));out.get(out.patch,unsigned(right));}
  // Enumerate the residual tree independently in breadth order. Each nonroot
  // outside recurrence checks its sibling; only the root needs a target getter.
  unsigned queue[16]{unsigned(rest.root)},used=1;
  for(unsigned head=0;head<used;++head){const auto id=queue[head];const auto& node=rest.nodes[id];CHECK(node.live);
    if(head){CHECK(node.parent>=0);const auto& above=rest.nodes[unsigned(node.parent)];const auto other=above.left==int(id)?above.right:above.left;CHECK(other>=0);out.get(out.incoming,unsigned(other));}
    if(id!=out.bridge){CHECK(out.target_count<16);out.targets[out.target_count++]=id;if(!head)out.get(out.target,id);}
    if(node.leaf<0){CHECK(node.left>=0&&node.right>=0&&used+2<=16);queue[used++]=unsigned(node.left);queue[used++]=unsigned(node.right);}
  }CHECK(used==out.residual_nodes&&out.target_count==out.residual_nodes-1&&!(out.target_count&1));return out;
}
struct truth {
  oracle::numeric tree;oracle::optimum best{};uint64_t classes{},positive{},paths{},residual_nodes{},moves{},minimum_targets{none};
  cut_model cuts[16]{};reads patch{},incoming{},target{};uint64_t frozen{},patched{},old_frozen{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK(tree.leaves>=1&&tree.leaves<=6&&tree.count==2*tree.leaves-1&&tree.count<=11);best=oracle::independent(tree,data);classes=oracle::class_count(data,tree.leaves);
    for(unsigned cut=0;cut<tree.count;++cut){if(int(cut)==tree.root)continue;const auto plan=independent_cut(tree,cut);if(!plan.target_count)continue;CHECK(positive<16);cuts[positive++]=plan;paths+=plan.path_count;residual_nodes+=plan.residual_nodes;moves+=plan.target_count;if(plan.target_count<minimum_targets)minimum_targets=plan.target_count;
      patch.frozen+=plan.patch.frozen;patch.patched+=plan.patch.patched;incoming.frozen+=plan.incoming.frozen;incoming.patched+=plan.incoming.patched;target.frozen+=plan.target.frozen;target.patched+=plan.target.patched;
      frozen+=plan.patch.frozen+plan.incoming.frozen+plan.target.frozen+1;patched+=plan.patch.patched+plan.incoming.patched+plan.target.patched;old_frozen+=plan.patch.frozen+plan.incoming.frozen+plan.target.frozen+plan.target_count;
    }CHECK(positive==best.eligible_cuts&&moves==best.moves&&residual_nodes==best.residual_cells&&old_frozen-frozen==moves-positive);
  }
};
struct storage_model {uint64_t width{},tiles{},capacity{},batches{},buffer_bytes{},cache_cells{},cache_bytes{},search_charge{},cache_fit{};bool cached{};};
uint64_t capacity(uint64_t required){uint64_t value=16;while(value<required)value*=2;return value;}
storage_model storage(const truth& value,rs_spr_limits limits,uint64_t query_bytes){storage_model out{};out.width=value.classes<limits.tile_classes?value.classes:limits.tile_classes;out.tiles=(value.classes+out.width-1)/out.width;if(!value.positive)return out;const auto n=value.tree.count;out.capacity=value.positive<limits.cut_batch?value.positive:limits.cut_batch;out.batches=(value.positive+out.capacity-1)/out.capacity;
  out.buffer_bytes=10*uint64_t{16}+out.capacity*n*sizeof(uint64_t)+out.capacity*sizeof(uint64_t)+2*n*sizeof(uint64_t)+3*n*out.width*sizeof(rs_context_detail::message)+out.width*sizeof(rs_context_detail::cost_row)+n*sizeof(rs_context_detail::fixed_node)+(n-1)*sizeof(uint64_t);
  uint64_t hash_capacity=16;while(n>hash_capacity/2)hash_capacity*=2;const auto fixed_bytes=5*uint64_t{16}+capacity(n)*sizeof(rs_context_detail::fixed_node)+capacity(n-1)*sizeof(uint64_t)+hash_capacity*sizeof(uint64_t)+2*n*sizeof(uint64_t);
  out.search_charge=27+fixed_bytes+out.buffer_bytes; // Search admission only, not a general whole-call bound.
  out.cache_cells=n*out.width*out.tiles;out.cache_bytes=16+out.cache_cells*(n<=4095?2:8);out.cache_fit=out.search_charge+out.cache_bytes;out.cached=n<=(__UINT64_MAX__>>4)&&out.batches>1&&out.tiles>1&&query_bytes>=out.cache_fit;return out;
}
uint64_t structural_copies(const truth& value,const storage_model& space){uint64_t bytes=value.positive*sizeof(uint64_t);for(uint64_t i=0;i<value.positive;++i){const auto remaining=value.positive-(i/space.capacity)*space.capacity,used=remaining<space.capacity?remaining:space.capacity;const auto& cut=value.cuts[i];const auto one=cut.path_count*sizeof(uint64_t)+cut.residual_nodes*sizeof(rs_context_detail::fixed_node)+(cut.residual_nodes-1)*sizeof(uint64_t);bytes+=(used==1?1:space.tiles)*one;}return bytes;}
void observed(const rs_fold& fold,const fixture::domain& data,unsigned leaves){error err{};CHECK(fold.metrics().logical_leaves==leaves&&fold.observations().site_count()==data.sites&&fold.observations().class_count()==oracle::class_count(data,leaves));
  for(unsigned leaf=0;leaf<leaves;++leaf){char name[64]{};const auto length=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);CHECK(length>0&&fold.name(leaf).size==unsigned(length)&&!memcmp(fold.name(leaf).data,name,size_t(length)));for(uint64_t site=0;site<data.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}}
  uint64_t all_weight{};for(uint64_t c=0;c<fold.observations().class_count();++c){const auto* cls=fold.observations().class_info(c);CHECK(cls&&cls->representative_site&&cls->representative_site<=data.sites);const auto representative=cls->representative_site-1;CHECK(cls->reference==data.reference[representative]);uint64_t weight{};for(uint64_t site=0;site<data.sites;++site){bool same=data.reference[site]==data.reference[representative];for(unsigned leaf=0;leaf<leaves;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][representative];if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}}CHECK(weight==cls->weight);all_weight+=weight;}CHECK(all_weight==data.sites);
}
void initialize(rs_fold& fold,memory_budget& owner,const char* shape,const fixture::domain& data){memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics prepared{};CHECK(fixture::fixture(input,{.memory=&raw},err,shape,data)&&fold.initialize(input,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},prepared,err));oracle::same_topology(fold,oracle::authored_tree(shape),true);}
void science(const rs_fold& winner,const truth& value,const fixture::domain& data,const rs_spr_metrics& r){CHECK(r.prepared&&r.seed_verified&&r.completed&&r.verified&&r.status==rs_status::complete&&r.seed_score==value.best.baseline&&r.seed_ua_score==value.best.baseline_ua&&r.score==value.best.score&&r.ua_score==value.best.ua&&r.selected_cut==value.best.cut&&r.selected_target==value.best.target&&r.cuts==value.best.cuts&&r.cuts_completed==r.cuts&&r.moves==value.moves&&r.moves_scored==r.moves&&r.improved==(value.best.cut!=none)&&r.no_eligible==!value.moves&&r.plateau==(!r.improved&&r.moves!=0)&&r.target_class_cells==value.classes*value.moves&&(r.outside_node_class_cells-r.frozen_outside_node_class_cells)==value.classes*value.residual_nodes&&r.winner_verified==uint64_t(r.improved)&&r.winner_attempts==r.winner_verified&&r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score);oracle::same_topology(winner,value.best.tree);observed(winner,data,value.tree.leaves);}
struct result {bool ok{};rs_spr_metrics report{};uint64_t query_peak{},output_peak{};};
result run(const rs_fold& source,const truth& value,const fixture::domain& data,rs_spr_limits limits,uint64_t query_bytes=16*mib,uint64_t output_bytes=16*mib){memory_budget query{query_bytes},output{output_bytes};result out{};
  {buffer<uint8_t> qkeep{query},okeep{output};error err{};CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(23+i);for(size_t i=0;i<37;++i)okeep[i]=uint8_t(53+i);const auto qb=query.current(),ob=output.current();
    {rs_fold winner{};out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);out.query_peak=query.peak();out.output_peak=output.peak();const auto& r=out.report;
      if(out.ok){
        // Independent held ABI geometry: header16,node48,message16,costrow32.
        const uint64_t oc_n=source.node_count(),oc_c=source.observations().class_count(),oc_k=value.positive;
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
++successful;science(winner,value,data,r);CHECK(&winner.observations()==&source.observations()&&r.work<=limits.work.max_work);const auto space=storage(value,limits,query_bytes);CHECK(r.tiles==value.positive*space.tiles);
        if(limits.reuse_inside){++geometry_checks;CHECK((r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==value.classes*value.frozen&&r.patched_message_reads==value.classes*value.patched&&value.classes*value.old_frozen-(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==value.classes*(value.moves-value.positive));
          if(value.positive){CHECK(r.reuse_positive_cuts==value.positive&&r.reuse_batch_capacity==space.capacity&&r.reuse_batches==space.batches&&r.reuse_scalar_cells==space.capacity*value.tree.count&&r.reuse_scalar_bytes==16+space.capacity*value.tree.count*sizeof(uint64_t)&&(r.reuse_buffer_bytes-r.frozen_outside_cache_bytes)==space.buffer_bytes+(space.cached?space.cache_bytes:0)&&r.reuse_copy_bytes==structural_copies(value,space)&&r.reuse_plan_replays==value.positive*space.tiles&&r.frozen_tiles==(space.cached?1:space.batches)*space.tiles&&r.frozen_node_class_cells==(space.cached?1:space.batches)*value.tree.count*value.classes&&r.patched_node_class_cells==value.paths*value.classes&&r.inside_node_class_cells==r.frozen_node_class_cells+r.patched_node_class_cells&&r.frozen_cache_ready==space.cached&&r.frozen_cache_bytes==(space.cached?space.cache_bytes:0)&&r.frozen_cache_init_work==(space.cached?space.cache_cells:0)&&r.frozen_cache_hits==(space.cached?(space.batches-1)*space.tiles:0));}
          else CHECK(!r.reuse_positive_cuts&&!r.reuse_batch_capacity&&!r.reuse_batches&&!(r.reuse_buffer_bytes-r.frozen_outside_cache_bytes)&&!r.reuse_copy_bytes&&!r.reuse_plan_replays&&!r.frozen_tiles&&!r.frozen_node_class_cells&&!r.patched_node_class_cells&&!r.frozen_cache_bytes&&!r.frozen_cache_init_work&&!r.frozen_cache_hits&&!r.frozen_cache_ready);
        }else CHECK(!r.reuse_enabled&&!(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))&&!r.patched_message_reads&&!r.reuse_copy_bytes&&!r.frozen_cache_bytes&&!r.frozen_cache_ready&&r.inside_node_class_cells==(value.tree.count-1)*value.classes*value.positive);
      }else{++incomplete;CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&!r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&r.selected_cut==none&&r.selected_target==none&&!r.verification.completed&&r.work<=limits.work.max_work);}
    }CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(23+i));for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(53+i));
  }CHECK(!query.current()&&!output.current());return out;
}
fixture::domain rich(){fixture::domain data{};data.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned c=0;c<4;++c){data.reference[c]=uint8_t(c==3);for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][c]=columns[c][leaf];}return data;}
fixture::domain plateau(){fixture::domain data{};data.sites=3;for(unsigned leaf=0;leaf<6;++leaf)for(unsigned c=0;c<3;++c)data.masks[leaf][c]=1;data.masks[0][1]=3;data.masks[1][2]=5;return data;}
void matrix(){const char* shapes[]{"a","(a,b)","((a,b),c)","(((a,b),c),((d,e),f))","(((((a,b),c),d),e),f)","(((a,b),c),d)"};struct policy {uint64_t width,batch;};const policy policies[]{{1,1},{2,1},{3,1},{1,2},{2,2},{2,3},{2,64}};
  for(unsigned mode=0;mode<6;++mode){const auto data=mode==5?plateau():rich();const truth value{shapes[mode],data};CHECK(value.classes==3);if(mode<2)CHECK(!value.positive&&!value.moves);if(mode==2)CHECK(value.minimum_targets==2);if(mode==3)CHECK(value.positive==10&&value.paths==12&&value.residual_nodes==78&&value.moves==68&&value.patch.frozen==20&&value.patch.patched==4&&value.incoming.frozen==64&&value.incoming.patched==4&&value.target.frozen==0&&value.target.patched==8&&value.frozen==94&&value.patched==16&&value.classes*(value.old_frozen-value.frozen)==174&&value.best.score==5&&value.best.ua==1&&value.best.cut==0&&value.best.target==2);
    memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shapes[mode],data);rs_spr_limits direct{};direct.tile_classes=2;CHECK(run(source,value,data,direct).ok);for(const auto policy:policies){auto limits=direct;limits.tile_classes=policy.width;limits.reuse_inside=true;limits.cut_batch=policy.batch;CHECK(run(source,value,data,limits).ok);}}CHECK(!owner.current());
  }
}
void masks(){const char* shape="(((a,b),c),d)";for(unsigned reference=0;reference<4;++reference)for(unsigned mask=1;mask<=15;++mask){fixture::domain data{};data.sites=3;data.reference[0]=data.reference[1]=uint8_t(reference);data.reference[2]=uint8_t((reference+1)%4);for(unsigned leaf=0;leaf<4;++leaf)for(unsigned c=0;c<3;++c)data.masks[leaf][c]=uint8_t(!leaf?mask:leaf==1?15:leaf==2?6:4);const truth value{shape,data};CHECK(value.classes==2&&value.minimum_targets==2);memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shape,data);rs_spr_limits limits{};limits.tile_classes=1;limits.reuse_inside=true;limits.cut_batch=2;CHECK(run(source,value,data,limits).ok);}CHECK(!owner.current());}}
uint64_t total_reads(const rs_spr_metrics& r){return r.reused_message_reads+r.patched_message_reads;}
uint64_t prefix_edges(const rs_fold& source,const truth& value,const fixture::domain& data,rs_spr_limits limits,uint64_t query_bytes){const auto full=run(source,value,data,limits,query_bytes);CHECK(full.ok);uint64_t edge[5]{};
  const auto denied=[&](uint64_t cap){auto bounded=limits;bounded.work.max_work=cap;++prefix_probes;const auto out=run(source,value,data,bounded,query_bytes);CHECK(!out.ok&&out.report.seed_verified&&out.report.seed_score==7&&out.report.seed_ua_score==1);return out.report;};
  // Tiny caps used during the search may precede seed verification; keep that
  // separate from the exact target-phase observations below.
  const auto visibility=[&](uint64_t cap,uint64_t cells){auto bounded=limits;bounded.work.max_work=cap;++prefix_probes;const auto out=run(source,value,data,bounded,query_bytes);CHECK(!out.ok);return out.report.target_class_cells>=cells;};
  for(uint64_t cells=1;cells<=5;++cells){uint64_t low{},high=full.report.work;while(high-low>1){const auto mid=low+(high-low)/2;if(visibility(mid,cells))high=mid;else low=mid;}edge[cells-1]=high;CHECK(high<full.report.work);const auto before=denied(high-1),after=denied(high);CHECK(before.target_class_cells==cells-1&&after.target_class_cells==cells&&!after.cuts_completed&&!after.moves_scored&&!after.winner_attempts&&!after.completed);}
  CHECK(edge[1]-edge[0]==7&&edge[2]-edge[1]==7&&edge[3]-edge[2]==5&&edge[4]-edge[3]==5);
  const auto& cut=value.cuts[0];CHECK(cut.cut==0&&cut.path_count==2&&cut.targets[0]==10&&cut.targets[1]==7);const auto frozen_before=2*(cut.patch.frozen+cut.incoming.frozen),patched_before=2*(cut.patch.patched+cut.incoming.patched);CHECK(frozen_before==20&&patched_before==4);
  const auto first=denied(edge[0]),first_cut=denied(edge[0]+1),first_target=denied(edge[0]+2);CHECK(first.reused_message_reads==frozen_before&&first.patched_message_reads==patched_before&&first_cut.reused_message_reads==frozen_before+1&&first_cut.patched_message_reads==patched_before&&first_target.reused_message_reads==frozen_before+1&&first_target.patched_message_reads==patched_before+1);
  const auto next_column=denied(edge[1]),checked_next=denied(edge[1]+1);CHECK(checked_next.reused_message_reads==next_column.reused_message_reads+1&&checked_next.patched_message_reads==next_column.patched_message_reads);
  const auto later=denied(edge[2]),borrowed=denied(edge[2]+1),state_gate=denied(edge[2]+2);CHECK(later.reused_message_reads==frozen_before+2&&later.patched_message_reads==patched_before+2&&borrowed.reused_message_reads==later.reused_message_reads&&borrowed.patched_message_reads==later.patched_message_reads&&total_reads(state_gate)==total_reads(borrowed));
  return edge[2]+2;
}
uint64_t budgets_and_prefixes(){uint64_t cut_prefix{};const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shape,data);rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=2;limits.tile_classes=2;const auto full=run(source,value,data,limits);CHECK(full.ok&&(full.report.reused_message_reads-(full.report.frozen_outside_node_class_cells?full.report.frozen_outside_node_class_cells-full.report.classes:0))==282&&full.report.patched_message_reads==48);const auto space=storage(value,limits,16*mib);CHECK(space.search_charge==3691&&space.cache_fit==3795);
    const auto exact_cache=run(source,value,data,limits,space.cache_fit),tiled=run(source,value,data,limits,space.cache_fit-1),known_minimum=run(source,value,data,limits,space.search_charge);CHECK(exact_cache.ok&&exact_cache.report.frozen_cache_ready&&tiled.ok&&!tiled.report.frozen_cache_bytes&&known_minimum.ok&&!known_minimum.report.frozen_cache_bytes&&!run(source,value,data,limits,space.search_charge-1).ok&&exact_cache.report.reuse_copy_bytes==tiled.report.reuse_copy_bytes&&exact_cache.report.reuse_plan_work==tiled.report.reuse_plan_work);
    auto exact=limits;exact.work.max_work=full.report.work;CHECK(run(source,value,data,exact).ok);--exact.work.max_work;CHECK(!run(source,value,data,exact).ok);CHECK(run(source,value,data,limits,16*mib,full.output_peak).ok&&!run(source,value,data,limits,16*mib,full.output_peak-1).ok);ogi::stop_source stopped{};CHECK(stopped.request_stop());auto cancel=limits;cancel.cancellation=stopped.get_token();const auto halt=run(source,value,data,cancel);CHECK(!halt.ok&&halt.report.cancelled&&!halt.report.work&&!halt.report.seed_verified);
    cut_prefix=prefix_edges(source,value,data,limits,space.cache_fit);prefix_edges(source,value,data,limits,space.cache_fit-1);
  }CHECK(!owner.current());return cut_prefix;}
rs_spr_descent_metrics controller(const rs_fold& source,const truth& value,const fixture::domain& data,rs_spr_descent_limits limits,bool seed){memory_budget a{16*mib},b{16*mib},query{storage(value,limits.sweep,16*mib).cache_fit};rs_spr_descent_metrics report{};
  {buffer<uint8_t> sa{a},sb{b},sq{query};error err{};CHECK(sa.resize(37,err)&&sb.resize(23,err)&&sq.resize(11,err));const auto ac=a.current(),bc=b.current(),qc=query.current();{rs_fold retained{};const auto outcome=retained.spr_descent_from(source,{.memory=&a},b,query,limits,report,err);++controller_checks;CHECK(outcome==rs_spr_descent_outcome::retained_incomplete&&report.retained&&report.seed_verified&&!report.completed&&!report.plateau&&!report.no_eligible&&err.code==errc::none&&report.work==report.prepare_work+report.seed_work+report.controller_work+report.sweep_work&&report.work<=limits.sweep.work.max_work&&report.sweeps_attempted==1&&!report.last_sweep.frozen_outside_cache_word_bytes&&!report.last_sweep.frozen_outside_cache_bytes&&!report.last_sweep.frozen_outside_node_class_cells);
      if(seed){CHECK(report.stop==rs_spr_descent_stop::resource_limit&&report.retained_is_seed&&!report.retained_budget&&!report.improvements&&!report.sweeps_completed&&report.score==7&&report.ua_score==1&&!report.last_sweep.completed&&!report.last_sweep.score&&!report.last_sweep.ua_score);oracle::same_topology(retained,value.tree);}else{CHECK(report.stop==rs_spr_descent_stop::sweep_limit&&!report.retained_is_seed&&report.retained_budget==1&&report.improvements==1&&report.sweeps_completed==1&&report.score==5&&report.ua_score==1);oracle::same_topology(retained,value.best.tree);}observed(retained,data,6);CHECK(query.current()==qc&&(a.current()>ac)==!seed&&b.current()==bc);}
    CHECK(a.current()==ac&&b.current()==bc&&query.current()==qc);
  }CHECK(!a.current()&&!b.current()&&!query.current());return report;
}
void retained_prefix(uint64_t cut_prefix){const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shape,data);rs_spr_descent_limits limits{};limits.max_sweeps=1;limits.sweep.reuse_inside=true;limits.sweep.cut_batch=2;limits.sweep.tile_classes=2;const auto full=controller(source,value,data,limits,false);limits.sweep.work.max_work=full.work-full.sweep_work+cut_prefix;const auto partial=controller(source,value,data,limits,true);CHECK(partial.last_sweep.work==cut_prefix&&partial.last_sweep.target_class_cells==3&&partial.last_sweep.reused_message_reads==22&&partial.last_sweep.patched_message_reads==6);}CHECK(!owner.current());}
void retired_checkpoint(){const auto data=rich();const char* shape="(((a,b),c),((d,e),f))";const truth value{shape,data};memory_budget owner{16*mib},output{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib},score_query{16*mib};char path[]="/tmp/ogi-cut-row-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold winner{};{rs_fold source{};initialize(source,owner,shape,data);{memory_budget query{16*mib};rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=2;limits.tile_classes=2;rs_spr_metrics r{};error err{};CHECK(winner.spr_sweep_from(source,{.memory=&output},query,limits,r,err));science(winner,value,data,r);CHECK((r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==282&&r.patched_message_reads==48&&!query.current());}}
    CHECK(owner.current());rs_score_metrics score{};error err{};CHECK(winner.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1);rs_checkpoint_metrics cp{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&score_query},{},cp,err)&&cp.completed&&cp.verified&&cp.published&&cp.source_score.score==5&&cp.source_score.ua_score==1&&cp.reload_score.score==5&&cp.reload_score.ua_score==1&&cp.compatibility.compatible);++checkpoints;
  }CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current());
  {input_source input{};graph graph{};rs_fold fold{};error err{};rs_fold_metrics ready{};const load_options load{.memory=&reload_graph};CHECK(input.open(path,{},score_query,err)&&load_native(input.view(),load,graph,err)&&finalize_graph(graph,load,err)&&validate_semantics(graph,load,err)&&fold.initialize(graph,{.memory=&reload_fold},rs_normalization::input_order_left_comb,{},ready,err));oracle::same_topology(fold,value.best.tree);observed(fold,data,6);rs_score_metrics score{};CHECK(fold.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1);}
  CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current()&&!unlink(path));
}
}
int main(){matrix();masks();const auto cut_prefix=budgets_and_prefixes();retained_prefix(cut_prefix);retired_checkpoint();CHECK(controller_checks==2&&checkpoints==1);printf("cut_row successes=%llu intended_incomplete=%llu geometry=%llu prefix_probes=%llu retained_controllers=%llu retired_checkpoints=%llu balanced_frozen=282 balanced_patched=48 removed_getter_units=174\n",static_cast<unsigned long long>(successful),static_cast<unsigned long long>(incomplete),static_cast<unsigned long long>(geometry_checks),static_cast<unsigned long long>(prefix_probes),static_cast<unsigned long long>(controller_checks),static_cast<unsigned long long>(checkpoints));}
