// Independent App330 original: only frozen declarations and held fixtures read.
#include <stdlib.h>
#include <errno.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

namespace {
size_t fault_charge{};
unsigned fault_mode{},fault_seen{};
ogi::stop_source* fault_stop{};
ogi_phylo::rs_spr_metrics* fault_report{};
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  if(fault_mode&&bytes==fault_charge&&fault_report&&fault_report->seed_verified&&
     fault_report->reuse_batch_capacity==2&&fault_report->frozen_cache_bytes==148&&
     fault_report->frozen_cache_init_work==66){
    ++fault_seen;
    if(fault_seen==1){
      const auto mode=fault_mode;fault_mode=0;
      if(mode==1){errno=ENOMEM;return nullptr;}
      if(mode==2&&fault_stop)(void)fault_stop->request_stop();
    }
  }
  return __real_malloc(bytes);
}

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
uint64_t completed{},incomplete{},reference_cells{},edge_checks{},prefix_calls{},retirements{};
const char* stage="start";
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"SPR outside cache:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

fixture::domain observations(bool reverse=false,bool unknown=false,bool critical=false){
  fixture::domain data{};data.sites=7;
  const uint8_t masks[4][6]{{1,2,1,2,1,2},{3,1,2,15,4,4},
                           {15,15,3,3,2,1},{1,4,8,2,6,15}};
  const unsigned primary[7]{0,0,0,1,1,2,3},reordered[7]{3,2,1,1,0,0,0};
  for(unsigned site=0;site<7;++site){
    const auto pattern=reverse?reordered[site]:primary[site];
    data.reference[site]=uint8_t(critical&&pattern==0?1:pattern);
    for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=unknown?15:masks[pattern][leaf];
  }
  return data;
}

// Independent four-boundary endpoint assignment. Leaves are eliminated only
// by their authored masks, not by any production attached-message operation.
struct message {uint64_t minimum{};uint8_t mask{};};
bool equal(message a,message b){return a.minimum==b.minimum&&a.mask==b.mask;}
void descendants(const oracle::numeric& tree,int id,bool (&selected)[16]){
  CHECK(id>=0&&unsigned(id)<tree.count&&tree.nodes[unsigned(id)].live);
  selected[unsigned(id)]=true;const auto& node=tree.nodes[unsigned(id)];
  if(node.leaf<0){descendants(tree,node.left,selected);descendants(tree,node.right,selected);}
}
message boundary(const oracle::numeric& tree,const fixture::domain& data,
                 uint64_t site,unsigned subject,bool outside){
  CHECK(tree.count<=11&&tree.leaves<=6&&subject<tree.count&&tree.nodes[subject].live&&site<7);
  if(outside&&int(subject)==tree.root)return {0,uint8_t(1u<<data.reference[site])};
  bool selected[16]{};descendants(tree,int(subject),selected);
  if(outside)for(unsigned id=0;id<tree.count;++id)selected[id]=tree.nodes[id].live&&!selected[id];
  unsigned internal[5]{},count{};
  for(unsigned id=0;id<tree.count;++id)if(selected[id]&&tree.nodes[id].leaf<0){
    CHECK(count<5);internal[count++]=id;
  }
  uint64_t cost[4]{none,none,none,none};
  for(uint64_t code=0;code<(uint64_t{1}<<(2*count));++code){
    uint8_t state[16]{};
    for(unsigned i=0;i<count;++i)state[internal[i]]=uint8_t((code>>(2*i))&3);
    uint64_t base{};
    for(unsigned id=0;id<tree.count;++id)if(selected[id]){
      const auto& node=tree.nodes[id];
      if(node.parent>=0&&selected[unsigned(node.parent)]){
        const auto parent=state[unsigned(node.parent)];
        base+=node.leaf>=0?uint64_t(!(data.masks[unsigned(node.leaf)][site]&(1u<<parent))):
                          uint64_t(state[id]!=parent);
      }
    }
    if(outside)base+=state[unsigned(tree.root)]!=data.reference[site];
    for(unsigned end=0;end<4;++end){
      uint64_t value=base;
      if(outside){CHECK(tree.nodes[subject].parent>=0);value+=state[unsigned(tree.nodes[subject].parent)]!=end;}
      else if(tree.nodes[subject].leaf>=0)value+=!(data.masks[unsigned(tree.nodes[subject].leaf)][site]&(1u<<end));
      else value+=state[subject]!=end;
      if(value<cost[end])cost[end]=value;
    }
  }
  message out{none,0};
  for(const auto value:cost)if(value<out.minimum)out.minimum=value;
  CHECK(out.minimum!=none);
  for(unsigned end=0;end<4;++end){
    CHECK(cost[end]==out.minimum||cost[end]==out.minimum+1);
    if(cost[end]==out.minimum)out.mask|=uint8_t(1u<<end);
  }
  CHECK(out.mask);return out;
}
unsigned sibling(const oracle::numeric& tree,unsigned id){
  CHECK(id<tree.count&&tree.nodes[id].parent>=0);
  const auto& parent=tree.nodes[unsigned(tree.nodes[id].parent)];
  CHECK(parent.left==int(id)||parent.right==int(id));
  return unsigned(parent.left==int(id)?parent.right:parent.left);
}
void preorder(const oracle::numeric& tree,int id,unsigned (&ids)[16],unsigned& size){
  CHECK(size<11&&id>=0&&unsigned(id)<tree.count&&tree.nodes[unsigned(id)].live);ids[size++]=unsigned(id);
  const auto& node=tree.nodes[unsigned(id)];
  if(node.leaf<0){preorder(tree,node.left,ids,size);preorder(tree,node.right,ids,size);}
}

struct truth {
  oracle::numeric tree{};oracle::optimum best{};
  uint64_t representatives[4]{},paths{},roots{},hits{},min_only{},wrong_output{},changed_geometry{};
  uint64_t same_rows{},distinct_rows{},patched_rows{},geometry_rows{},distinct_equal_cells{};
  uint64_t parent_matched_distinct_equal_cells{},patched_equal_cells{},parent_miss_same_cells{},mask_only_sibling_misses{};
  uint64_t neutral_later[11]{};
  // Per positive cut: hot-eligible direct cells,first cells,penalty0/1/2,
  // and cells with a nonzero sum of minima. No retired memo/history model.
  uint64_t direct_events[11][6]{};
  uint64_t patch_cells[11]{};
  uint64_t incoming_cells[11]{},incoming_hits[11]{};
  struct incoming_partition {uint64_t hot_cells{},cold_hits{},hot_hits{};};
  uint64_t grid[11][4]{};
  uint64_t first_hit_cell{},first_miss_cell{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK(tree.leaves>=2&&tree.leaves<=6&&tree.count==2*tree.leaves-1&&tree.count<=11);
    best=oracle::independent(tree,data);
    unsigned classes{};
    for(uint64_t site=0;site<7;++site){
      bool found=false;
      for(unsigned c=0;c<classes;++c){
        bool same=data.reference[site]==data.reference[representatives[c]];
        for(unsigned leaf=0;leaf<tree.leaves;++leaf)
          same=same&&data.masks[leaf][site]==data.masks[leaf][representatives[c]];
        found=found||same;
      }
      if(!found){CHECK(classes<4);representatives[classes++]=site;}
    }
    CHECK(classes==4&&oracle::class_count(data,tree.leaves)==4);
    message whole_inside[11][4]{},whole_outside[11][4]{};
    for(unsigned id=0;id<tree.count;++id)for(unsigned c=0;c<4;++c){
      whole_inside[id][c]=boundary(tree,data,representatives[c],id,false);
      whole_outside[id][c]=boundary(tree,data,representatives[c],id,true);
    }
    unsigned positive{};
    for(unsigned cut=0;cut<tree.count;++cut){
      if(int(cut)==tree.root)continue;
      int bridge{};const auto rest=oracle::residual(tree,cut,bridge);
      unsigned ids[16]{},live{};preorder(rest,rest.root,ids,live);if(live<=1)continue;
      const auto positive_ordinal=positive++;
      roots+=rest.root!=bridge;
      bool patched[16]{};
      for(auto parent=tree.nodes[unsigned(tree.nodes[cut].parent)].parent;
          parent>=0;parent=tree.nodes[unsigned(parent)].parent){++paths;patched[unsigned(parent)]=true;}
      message inside[11][4]{},outside[11][4]{};
      for(unsigned row=0;row<live;++row)for(unsigned c=0;c<4;++c){
        inside[ids[row]][c]=boundary(rest,data,representatives[c],ids[row],false);
        outside[ids[row]][c]=boundary(rest,data,representatives[c],ids[row],true);
      }
      // Existing changed ancestors may combine a patched full row with an
      // unchanged frozen row. Independently retain every minimizing state.
      for(unsigned id=0;id<rest.count;++id)if(patched[id]){
        const auto& node=rest.nodes[id];
        CHECK(node.live&&node.leaf<0&&node.left>=0&&node.right>=0&&
              unsigned(node.left)<rest.count&&unsigned(node.right)<rest.count&&
              rest.nodes[unsigned(node.left)].live&&rest.nodes[unsigned(node.right)].live);
        for(unsigned c=0;c<4;++c){
          const auto a=inside[unsigned(node.left)][c],b=inside[unsigned(node.right)][c];
          CHECK(a.minimum<=tree.count&&b.minimum<=tree.count);
          const auto base=a.minimum+b.minimum;uint64_t costs[4]{},minimum=none;
          for(unsigned state=0;state<4;++state){
            costs[state]=base+uint64_t(!(a.mask&(1u<<state)))+uint64_t(!(b.mask&(1u<<state)));
            CHECK(costs[state]<=2*uint64_t(tree.count)+2);if(costs[state]<minimum)minimum=costs[state];
          }
          uint8_t states{};for(unsigned state=0;state<4;++state)if(costs[state]==minimum)states|=uint8_t(1u<<state);
          const auto intersection=a.mask&b.mask;
          const message direct{base+uint64_t(!intersection),uint8_t(intersection?intersection:(a.mask|b.mask))};
          const message exhaustive{minimum,states};
          CHECK(equal(direct,exhaustive)&&equal(exhaustive,inside[id][c]));++patch_cells[positive_ordinal];
        }
      }
      // Full-mask cut responses are constant, including nonzero minima. Check
      // every legal target independently of the production triple/fast path.
      for(unsigned c=0;c<4;++c){
        const auto cut_message=whole_inside[cut][c];if(cut_message.mask!=15)continue;
        neutral_later[positive_ordinal]+=live-2;uint64_t first=none,targets{};
        const auto root_message=inside[unsigned(rest.root)][c];
        const auto residual=root_message.minimum+uint64_t(!(root_message.mask&(1u<<data.reference[representatives[c]])));
        for(unsigned target=0;target<rest.count;++target){
          if(!rest.nodes[target].live||int(target)==bridge)continue;
          uint64_t minimum=none;
          for(unsigned state=0;state<4;++state){
            const auto a=inside[target][c],b=outside[target][c];
            const auto candidate=cut_message.minimum+a.minimum+b.minimum+
              uint64_t(!(a.mask&(1u<<state)))+uint64_t(!(b.mask&(1u<<state)));
            if(candidate<minimum)minimum=candidate;
          }
          CHECK(minimum==cut_message.minimum+residual);
          if(!targets)first=minimum;else CHECK(minimum==first);++targets;
        }
        CHECK(targets==live-1);
      }
      // Held public cut-row oracle: enumerate residual targets in breadth order.
      unsigned target_order[16]{unsigned(rest.root)},target_nodes=1;
      for(unsigned head=0;head<target_nodes;++head){
        const auto& node=rest.nodes[target_order[head]];CHECK(node.live);
        if(node.leaf<0){CHECK(target_nodes+2<=16);target_order[target_nodes++]=unsigned(node.left);target_order[target_nodes++]=unsigned(node.right);}
      }
      CHECK(target_nodes==live);
      for(unsigned c=0;c<4;++c){
        const auto cut_message=whole_inside[cut][c];if(cut_message.mask==15)continue;
        auto& events=direct_events[positive_ordinal];++events[1];unsigned targets{};
        for(unsigned row=0;row<target_nodes;++row){
          const auto target=target_order[row];if(int(target)==bridge)continue;
          const auto a=inside[target][c],b=outside[target][c];
          CHECK(cut_message.minimum<=tree.count&&a.minimum<=tree.count&&b.minimum<=tree.count);
          const auto base=cut_message.minimum+a.minimum+b.minimum;
          uint64_t minimum=none;
          for(unsigned state=0;state<4;++state){
            const auto value=base+
              uint64_t(!(cut_message.mask&(1u<<state)))+
              uint64_t(!(a.mask&(1u<<state)))+uint64_t(!(b.mask&(1u<<state)));
            CHECK(value<=3*uint64_t(tree.count)+3);
            if(value<minimum)minimum=value;
          }
          const auto all=cut_message.mask&a.mask&b.mask;
          const auto any=(cut_message.mask&a.mask)|(cut_message.mask&b.mask)|(a.mask&b.mask);
          const unsigned penalty=all?0u:any?1u:2u;
          CHECK(minimum==base+penalty&&minimum!=none&&targets<11);
          ++events[0];++events[2+penalty];events[5]+=base!=0;++targets;
        }
        CHECK(targets==live-1);
      }
      for(unsigned row=1;row<live;++row){
        const auto id=ids[row],parent=unsigned(rest.nodes[id].parent);
        CHECK(tree.nodes[id].parent>=0);
        const auto current_sibling=sibling(rest,id),original_sibling=sibling(tree,id);
        // Logical source identity: an unchanged original row. Equal values in
        // another row, including a patched ancestor, do not establish aliasing.
        const bool same_row=current_sibling==original_sibling&&!patched[current_sibling];
        same_rows+=same_row;distinct_rows+=!same_row;patched_rows+=patched[current_sibling];
        geometry_rows+=rest.nodes[id].parent!=tree.nodes[id].parent||current_sibling!=original_sibling;
        for(unsigned c=0;c<4;++c){
          const auto actual_a=outside[parent][c],actual_b=inside[sibling(rest,id)][c];
          const auto old_a=whole_outside[unsigned(tree.nodes[id].parent)][c];
          const auto old_b=whole_inside[sibling(tree,id)][c];
          const bool hit=equal(actual_a,old_a)&&equal(actual_b,old_b);
          ++incoming_cells[positive_ordinal];incoming_hits[positive_ordinal]+=hit;
          if(!hit){
            // The original parent/sibling predicate has already missed. Retain
            // every minimizing state from independent four-state sums.
            CHECK(actual_a.minimum<=tree.count&&actual_b.minimum<=tree.count);
            const auto base=actual_a.minimum+actual_b.minimum;
            uint64_t costs[4]{},minimum=none;
            for(unsigned state=0;state<4;++state){
              costs[state]=base+uint64_t(!(actual_a.mask&(1u<<state)))+uint64_t(!(actual_b.mask&(1u<<state)));
              CHECK(costs[state]<=2*uint64_t(tree.count)+2);if(costs[state]<minimum)minimum=costs[state];
            }
            uint8_t states{};for(unsigned state=0;state<4;++state)if(costs[state]==minimum)states|=uint8_t(1u<<state);
            const auto intersection=actual_a.mask&actual_b.mask;
            const message direct{base+uint64_t(!intersection),uint8_t(intersection?intersection:(actual_a.mask|actual_b.mask))};
            const message exhaustive{minimum,states};
            CHECK(equal(direct,exhaustive)&&equal(exhaustive,outside[id][c]));
          }
          if(same_row)CHECK(equal(actual_b,old_b));
          distinct_equal_cells+=!same_row&&equal(actual_b,old_b);
          parent_matched_distinct_equal_cells+=!same_row&&equal(actual_a,old_a)&&equal(actual_b,old_b);
          patched_equal_cells+=patched[current_sibling]&&equal(actual_b,old_b);
          parent_miss_same_cells+=same_row&&!equal(actual_a,old_a);
          mask_only_sibling_misses+=equal(actual_a,old_a)&&actual_b.minimum==old_b.minimum&&actual_b.mask!=old_b.mask;
          ++reference_cells;
          if(hit){
            ++hits;++grid[cut][c];
            CHECK(equal(outside[id][c],whole_outside[id][c]));
            changed_geometry+=rest.nodes[id].parent!=tree.nodes[id].parent||sibling(rest,id)!=sibling(tree,id);
          }else if(actual_a.minimum==old_a.minimum&&actual_b.minimum==old_b.minimum){
            ++min_only;wrong_output+=!equal(outside[id][c],whole_outside[id][c]);
          }
          if(c<3&&cut==0){
            const auto ordinal=uint64_t(row)*3+c+1;
            if(hit&&!first_hit_cell)first_hit_cell=ordinal;
            if(!hit&&!first_miss_cell)first_miss_cell=ordinal;
          }
        }
      }
    }
    CHECK(positive==best.eligible_cuts);
  }
  // All callers use multiple class tiles; one whole cut batch has no hot lane.
  uint64_t hot_s(uint64_t batch)const{
    CHECK(batch);const auto cap=batch<best.eligible_cuts?batch:best.eligible_cuts;
    uint64_t out{};for(auto i=cap;i<best.eligible_cuts;++i)out+=neutral_later[i];return out;
  }
  uint64_t hot_direct_count(uint64_t batch,unsigned event)const{
    CHECK(batch&&event<6);const auto cap=batch<best.eligible_cuts?batch:best.eligible_cuts;
    uint64_t out{};for(auto i=cap;i<best.eligible_cuts;++i)out+=direct_events[i][event];return out;
  }
  uint64_t hot_patch_cells(uint64_t batch)const{
    CHECK(batch);const auto cap=batch<best.eligible_cuts?batch:best.eligible_cuts;
    uint64_t out{};for(auto i=cap;i<best.eligible_cuts;++i)out+=patch_cells[i];return out;
  }
  incoming_partition incoming_counts(uint64_t batch)const{
    CHECK(batch);const auto cap=batch<best.eligible_cuts?batch:best.eligible_cuts;
    incoming_partition out{};
    for(uint64_t i=0;i<best.eligible_cuts;++i){
      if(i<cap)out.cold_hits+=incoming_hits[i];
      else{out.hot_cells+=incoming_cells[i];out.hot_hits+=incoming_hits[i];}
    }
    return out;
  }
};

void observed(const rs_fold& fold,const truth& value,const fixture::domain& data){
  CHECK(fold.metrics().logical_leaves==value.tree.leaves&&fold.observations().site_count()==7&&
        fold.observations().class_count()==4);error err{};uint64_t weights{};
  for(unsigned leaf=0;leaf<value.tree.leaves;++leaf){
    char name[64]{};const auto n=snprintf(name,sizeof name,"%c-full-context-leaf",int('a')+int(leaf));
    CHECK(n>0&&fold.name(leaf).size==unsigned(n)&&!memcmp(fold.name(leaf).data,name,size_t(n)));
    for(uint64_t site=0;site<7;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);}
  }
  for(uint64_t c=0;c<4;++c){
    const auto* info=fold.observations().class_info(c);
    CHECK(info&&info->representative_site==value.representatives[c]+1&&
          info->reference==data.reference[value.representatives[c]]);
    uint64_t weight{};
    for(uint64_t site=0;site<7;++site){
      bool same=data.reference[site]==info->reference;
      for(unsigned leaf=0;leaf<value.tree.leaves;++leaf)
        same=same&&data.masks[leaf][site]==data.masks[leaf][value.representatives[c]];
      if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}
    }
    CHECK(weight==info->weight);weights+=weight;
  }
  CHECK(weights==7);
}
void initialize(rs_fold& source,memory_budget& owner,const char* shape,
                const truth& value,const fixture::domain& data){
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics prepared{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,shape,data)&&
        source.initialize(input,{.memory=&owner,.force_hash_collisions=true},
                          rs_normalization::input_order_left_comb,{},prepared,err));
  oracle::same_topology(source,value.tree,true);observed(source,value,data);
}
rs_spr_limits policy(bool reuse=true,uint64_t batch=2){
  rs_spr_limits limits{};limits.reuse_inside=reuse;limits.cut_batch=batch;limits.tile_classes=3;return limits;
}
struct geometry {uint64_t minimum{},charge{},outside_charge{},init{},build{},tiles{},batches{},buffers{};bool inside{},outside{};};
geometry model(const truth& value,rs_spr_limits limits,uint64_t bytes){
  geometry g{};if(!limits.reuse_inside||!value.best.eligible_cuts)return g;
  const auto n=uint64_t(value.tree.count),c=uint64_t{4};
  const auto w=c<limits.tile_classes?c:limits.tile_classes;
  const auto k=value.best.eligible_cuts,cap=k<limits.cut_batch?k:limits.cut_batch;
  uint64_t nc=16,ec=16,hc=16;while(nc<n)nc*=2;while(ec<n-1)ec*=2;while(n>hc/2)hc*=2;
  const auto prior=80+nc*48+ec*8+hc*8+2*n*8;
  g.buffers=160+cap*n*8+cap*8+2*n*8+3*n*w*16+w*32+n*48+(n-1)*8;
  g.minimum=27+prior+g.buffers;g.tiles=(c+w-1)/w;g.batches=(k+cap-1)/cap;
  g.init=n*w*g.tiles;g.build=n*c;g.charge=16+g.init*(n<=4095?2:8);g.outside_charge=16+g.init*(n<=4095?2:8);
  g.inside=n<=(__UINT64_MAX__>>4)&&g.tiles>1&&g.batches>1&&bytes>=g.minimum+g.charge;
  g.outside=g.inside&&n<=(__UINT64_MAX__>>4)&&bytes>=g.minimum+g.charge+g.outside_charge;return g;
}
void complete_science(const rs_fold& winner,const rs_fold& source,const truth& value,
                      const fixture::domain& data,const rs_spr_metrics& r){
  CHECK(r.status==rs_status::complete&&r.prepared&&r.seed_verified&&r.completed&&r.verified&&
        r.seed_score==value.best.baseline&&r.seed_ua_score==value.best.baseline_ua&&
        r.score==value.best.score&&r.ua_score==value.best.ua&&
        r.selected_cut==value.best.cut&&r.selected_target==value.best.target&&
        r.cuts==value.best.cuts&&r.cuts_started==r.cuts&&r.cuts_completed==r.cuts&&
        r.moves==value.best.moves&&r.moves_scored==r.moves&&r.target_class_cells==4*r.moves&&
        r.improved==(value.best.cut!=none)&&r.no_eligible==!r.moves&&
        r.plateau==(!r.improved&&r.moves!=0)&&r.verification.completed&&
        r.verification.score==r.score&&r.verification.ua_score==r.ua_score);
  CHECK(&winner.observations()==&source.observations());
  oracle::same_topology(winner,value.best.tree);observed(winner,value,data);
}
struct result {bool ok{};rs_spr_metrics report{};uint64_t query_peak{},output_peak{},faults{};};
result run(const rs_fold& source,const truth& value,const fixture::domain& data,
           rs_spr_limits limits,uint64_t bytes=16*mib,uint64_t output_bytes=16*mib,unsigned fault=0){
  memory_budget query{bytes},output{output_bytes};result out{};ogi::stop_source stop{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};error err{};
    CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(73+i);
    for(size_t i=0;i<37;++i)okeep[i]=uint8_t(121+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    if(fault){
      const auto g=model(value,limits,bytes);CHECK(g.outside&&g.charge==148);CHECK(g.outside_charge==148&&g.init==66);
      fault_charge=size_t(g.outside_charge);fault_seen=0;fault_report=&out.report;fault_stop=&stop;
      if(fault==2)limits.cancellation=stop.get_token();fault_mode=fault;
    }
    {
      rs_fold winner{};
      out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);
      if(fault){
        CHECK(!fault_mode&&fault_seen==1);out.faults=fault_seen;
        fault_report=nullptr;fault_stop=nullptr;fault_charge=0;fault_seen=0;
      }
      out.query_peak=query.peak();out.output_peak=output.peak();const auto& r=out.report;
      CHECK(r.work<=limits.work.max_work&&out.query_peak<=bytes&&out.output_peak<=output_bytes);
      CHECK(r.frozen_outside_cache_init_work<=model(value,limits,bytes).init&&
            r.frozen_outside_node_class_cells<=model(value,limits,bytes).build&&
            r.outside_node_class_cells>=r.frozen_outside_node_class_cells);
      CHECK(r.frozen_outside_cache_encode_work<=r.frozen_outside_node_class_cells);
      if(out.ok){
        ++completed;CHECK(err.code==errc::none);complete_science(winner,source,value,data,r);
        const auto g=model(value,limits,bytes);
        CHECK(r.frozen_cache_encode_work==(g.inside?g.build:0));
        CHECK(r.frozen_outside_cache_bytes==(g.outside?g.outside_charge:0)&&
              r.frozen_outside_cache_word_bytes==(g.outside?2u:0u)&&
              r.frozen_outside_cache_init_work==(g.outside?g.init:0)&&
              r.frozen_outside_cache_encode_work==(g.outside?g.build:0)&&
              r.frozen_outside_node_class_cells==(g.outside?g.build:0)&&
              r.frozen_outside_reuse_cells==(g.outside?value.hits:0)&&
              r.frozen_outside_cache_ready==g.outside&&
              r.outside_node_class_cells==4*value.best.residual_cells+(g.outside?g.build:0));
        if(limits.reuse_inside&&value.best.eligible_cuts){
          CHECK(r.reuse_enabled&&r.frozen_cache_ready==g.inside&&
                r.frozen_cache_bytes==(g.inside?g.charge:0)&&
                r.frozen_cache_init_work==(g.inside?g.init:0)&&
                r.reuse_buffer_bytes==g.buffers+(g.inside?g.charge:0)+(g.outside?g.outside_charge:0)&&
                r.frozen_node_class_cells==4*value.tree.count*(g.inside?1:g.batches)&&
                r.patched_node_class_cells==4*value.paths&&
                r.patched_message_reads==4*(2*value.paths-value.roots)&&
                r.reused_message_reads==4*(value.best.residual_cells+2*value.roots)+(g.outside?g.build-4:0)&&
                r.tiles==g.tiles*value.best.eligible_cuts&&r.classes_completed==4);
        }else CHECK(!r.frozen_cache_bytes&&!r.frozen_outside_cache_bytes&&!r.frozen_outside_reuse_cells);
        rs_score_metrics fresh{};
        CHECK(winner.score({},fresh,err,&query)&&fresh.completed&&fresh.score==value.best.score&&
              fresh.ua_score==value.best.ua&&query.current()==qb);
      }else{
        ++incomplete;
        CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&
              !r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&
              r.selected_cut==none&&r.selected_target==none&&!r.verification.completed);
        if(r.seed_verified)CHECK(r.seed_score==value.best.baseline&&r.seed_ua_score==value.best.baseline_ua);
      }
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(73+i));
    for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(121+i));
  }
  CHECK(!query.current()&&!output.current());
  oracle::same_topology(source,value.tree,true);observed(source,value,data);return out;
}

void paired(const result& both,const result& fallback,const truth& value,const geometry& g){
  CHECK(both.ok&&fallback.ok&&both.report.frozen_cache_ready&&fallback.report.frozen_cache_ready&&
        both.report.frozen_outside_cache_ready&&!fallback.report.frozen_outside_cache_bytes);
  const auto& a=both.report;const auto& b=fallback.report;
  const auto incoming=value.incoming_counts(2);CHECK(incoming.cold_hits+incoming.hot_hits==value.hits);
  CHECK(a.work+4*incoming.cold_hits+incoming.hot_hits==b.work+g.init+7*g.build-20&&
        a.reused_message_reads==b.reused_message_reads+g.build-4&&
        a.patched_message_reads==b.patched_message_reads&&
        a.reuse_plan_work==b.reuse_plan_work&&a.reuse_patch_work==b.reuse_patch_work&&
        a.reuse_copy_bytes==b.reuse_copy_bytes&&
        a.materialized_nodes==b.materialized_nodes&&a.materialized_clade_members==b.materialized_clade_members&&
        a.topology_copy_bytes==b.topology_copy_bytes&&a.winner_materialized_nodes==b.winner_materialized_nodes&&
        a.winner_topology_copy_bytes==b.winner_topology_copy_bytes&&
        a.reuse_buffer_bytes==b.reuse_buffer_bytes+g.outside_charge&&
        a.outside_node_class_cells==b.outside_node_class_cells+g.build);
}

void literals(const truth& value,unsigned kind){
  static constexpr uint64_t balanced[10][4]{{5,7,7,1},{1,1,7,1},{4,0,0,0},{1,7,7,3},
    {1,6,1,7},{0,5,0,7},{0,0,5,0},{0,0,0,0},{0,5,0,0},{0,0,0,0}};
  static constexpr uint64_t ladder[9][4]{{3,7,7,3},{3,3,7,3},{2,2,6,2},{1,7,5,1},
    {0,0,0,0},{0,0,0,8},{2,2,5,2},{1,1,3,1},{0,0,1,0}};
  static constexpr uint64_t critical[5][4]{{1,3,3,1},{1,1,3,1},{0,2,0,0},{4,4,0,0},{0,0,1,0}};
  const auto& b=value.best;
  if(kind==0){
    CHECK(b.baseline==18&&b.baseline_ua==1&&b.score==15&&b.ua==1&&b.cut==1&&b.target==3&&
          b.moves==68&&value.paths==12&&value.roots==8&&value.hits==89&&
          value.min_only==47&&value.wrong_output==34&&value.changed_geometry==10);
  }else if(kind==1){
    CHECK(b.baseline==21&&b.baseline_ua==4&&b.score==18&&b.ua==4&&b.cut==1&&b.target==3&&
          b.moves==60&&value.paths==20&&value.roots==8&&value.hits==88&&
          value.min_only==41&&value.wrong_output==26&&value.changed_geometry==8);
  }else if(kind==2){
    CHECK(b.baseline==12&&b.baseline_ua==1&&b.score==9&&b.ua==1&&b.cut==0&&b.target==2&&
          b.moves==18&&value.hits==25&&value.min_only==19&&value.wrong_output==15&&value.changed_geometry==4);
  }
  if(kind<3){
    static constexpr uint64_t patch_hot[]{32,48,8};CHECK(value.hot_patch_cells(2)==patch_hot[kind]);
    static constexpr uint64_t incoming_hot[3][3]{{208,30,59},{176,36,52},{40,14,11}};
    const auto incoming=value.incoming_counts(2);
    CHECK(incoming.hot_cells==incoming_hot[kind][0]&&incoming.cold_hits==incoming_hot[kind][1]&&incoming.hot_hits==incoming_hot[kind][2]);
    static constexpr uint64_t saved_cells[3][4]{{26,19,19,0},{27,20,20,0},{7,4,4,0}};
    const uint64_t batch[]{1,2,3,64};
    for(unsigned i=0;i<4;++i)CHECK(value.hot_s(batch[i])==saved_cells[kind][i]);
    static constexpr uint64_t direct_counts[3][4][2]{{{210,32},{186,29},{154,25},{0,0}},
      {{176,27},{152,24},{120,20},{0,0}},{{46,13},{34,10},{18,6},{0,0}}};
    for(unsigned i=0;i<4;++i)for(unsigned event=0;event<2;++event)
      CHECK(value.hot_direct_count(batch[i],event)==direct_counts[kind][i][event]);
    static constexpr uint64_t penalties[3][4]{{33,127,26,180},{18,112,22,151},{10,20,4,26}};
    for(unsigned event=2;event<6;++event)CHECK(value.hot_direct_count(2,event)==penalties[kind][event-2]);
    CHECK(value.hot_direct_count(2,2)+value.hot_direct_count(2,3)+value.hot_direct_count(2,4)==value.hot_direct_count(2,0));
    // HOST full-cost-vector enumeration, frozen before this fixture extension.
    // Rows: same/distinct/patched/changed geometry; cells: distinct equal,
    // parent-matched distinct equal, patched equal, parent miss despite same row,
    // and parent match with equal sibling minimum but a different full mask.
    static constexpr uint64_t categories[3][9]{{48,20,4,16,20,17,7,120,13},
      {32,28,12,16,27,24,16,64,14},{8,10,2,8,9,7,3,14,9}};
    const uint64_t observed[]{value.same_rows,value.distinct_rows,value.patched_rows,value.geometry_rows,
      value.distinct_equal_cells,value.parent_matched_distinct_equal_cells,value.patched_equal_cells,
      value.parent_miss_same_cells,value.mask_only_sibling_misses};
    for(unsigned i=0;i<9;++i)CHECK(observed[i]==categories[kind][i]);
    const auto positive=kind==0?10u:kind==1?9u:5u;
    for(unsigned cut=0;cut<value.tree.count-1;++cut)for(unsigned c=0;c<4;++c){
      const auto expected=cut>=positive?0:kind==0?balanced[cut][c]:kind==1?ladder[cut][c]:critical[cut][c];
      CHECK(value.grid[cut][c]==expected);
    }
  }
}

void corpus(){
  const char* shapes[]{"(((a,b),c),((d,e),f))","(((((a,b),c),d),e),f)","(((a,b),c),d)"};
  for(unsigned kind=0;kind<3;++kind){
    stage=shapes[kind];const auto data=observations(false,false,kind==2);
    const truth value{shapes[kind],data};literals(value,kind);
    if(kind==1){
      int bridge{};const auto rest=oracle::residual(value.tree,2,bridge);
      const auto later=oracle::graft(value.tree,rest,2,10);
      const auto tie=oracle::full_assignments(later,data);
      CHECK(tie.total==18&&tie.ua==1&&value.best.ua==4&&value.best.cut==1&&value.best.target==3);
      const auto site=value.representatives[3];
      const auto neutral=boundary(value.tree,data,site,8,false);
      CHECK(site==6&&data.reference[site]==3&&neutral.minimum==3&&neutral.mask==15);
      fixture::domain one{};one.sites=1;one.reference[0]=data.reference[site];
      for(unsigned leaf=0;leaf<6;++leaf)one.masks[leaf][0]=data.masks[leaf][site];
      int neutral_bridge{};const auto residual=oracle::residual(value.tree,8,neutral_bridge);
      const unsigned targets[]{5,10};
      for(const auto target:targets){
        CHECK(residual.nodes[target].live&&int(target)!=neutral_bridge);
        const auto moved=oracle::graft(value.tree,residual,8,target);
        const auto score=oracle::full_assignments(moved,one);CHECK(score.total==4&&score.ua==1);
      }
    }
    memory_budget owner{16*mib};
    {
      rs_fold source{};initialize(source,owner,shapes[kind],value,data);const auto held=owner.current();
      const auto limits=policy();const auto g=model(value,limits,16*mib);
      const auto both=run(source,value,data,limits,g.minimum+g.charge+g.outside_charge);
      const auto fallback=run(source,value,data,limits,g.minimum+g.charge+g.outside_charge-1);
      paired(both,fallback,value,g);CHECK(run(source,value,data,policy(false)).ok);
      if(kind==0)CHECK(both.report.work==fallback.report.work+175&&both.report.reused_message_reads==416&&
                       both.report.patched_message_reads==64&&both.report.outside_node_class_cells==356);
      if(kind==1)CHECK(both.report.work==fallback.report.work+158&&both.report.reused_message_reads==380&&
                       both.report.patched_message_reads==128);
      if(kind==2)CHECK(both.report.work==fallback.report.work+151);
      CHECK(owner.current()==held);
    }
    CHECK(!owner.current());
  }
  stage="all unknown complete plateau";
  const auto unknown=observations(false,true);const truth zero{shapes[0],unknown};
  CHECK(!zero.best.score&&!zero.best.ua&&zero.best.moves==68&&zero.best.cut==none&&zero.hits==272);
  const auto unknown_incoming=zero.incoming_counts(2);
  CHECK(unknown_incoming.hot_cells==208&&unknown_incoming.cold_hits==64&&unknown_incoming.hot_hits==208);
  memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,shapes[0],zero,unknown);
    const auto g=model(zero,policy(),16*mib);
    const auto both=run(source,zero,unknown,policy());
    const auto fallback=run(source,zero,unknown,policy(),g.minimum+g.charge);
    paired(both,fallback,zero,g);CHECK(both.report.plateau&&!both.report.no_eligible&&
                                      both.report.work+110==fallback.report.work);
  }
  CHECK(!owner.current());
  stage="two leaf no eligible";const auto data=observations();const truth tiny{"(a,b)",data};
  CHECK(tiny.best.baseline==7&&tiny.best.baseline_ua==3&&!tiny.best.moves&&!tiny.hits);
  {
    rs_fold source{};initialize(source,owner,"(a,b)",tiny,data);
    const auto out=run(source,tiny,data,policy());CHECK(out.ok&&out.report.no_eligible&&!out.report.plateau&&
      !out.report.frozen_cache_bytes&&!out.report.frozen_outside_cache_bytes&&
      !out.report.frozen_outside_cache_init_work&&!out.report.frozen_outside_node_class_cells&&
      !out.report.frozen_outside_reuse_cells&&!out.report.frozen_outside_cache_ready);
  }
  CHECK(!owner.current());
}

void uniform_direct(){
  stage="all-A direct unit kernel";const char* shape="(((a,b),c),d)";
  auto data=observations();for(unsigned leaf=0;leaf<4;++leaf)for(unsigned site=0;site<7;++site)data.masks[leaf][site]=1;
  const truth value{shape,data};
  CHECK(value.best.baseline==4&&value.best.baseline_ua==4&&value.best.score==4&&value.best.ua==4&&
        value.best.cut==none&&value.best.moves==18&&!value.hot_s(2)&&
        value.hot_direct_count(2,0)==40&&value.hot_direct_count(2,1)==12);
  CHECK(value.hot_patch_cells(2)==8);
  const auto incoming=value.incoming_counts(2);
  CHECK(incoming.hot_cells==40&&incoming.cold_hits==26&&incoming.hot_hits==16);
  const uint64_t batch[]{1,2,3,64},counts[4][2]{{56,16},{40,12},{24,8},{0,0}};
  for(unsigned i=0;i<4;++i)for(unsigned event=0;event<2;++event)
    CHECK(value.hot_direct_count(batch[i],event)==counts[i][event]);
  const uint64_t penalties[]{34,6,0,24};
  for(unsigned event=2;event<6;++event)CHECK(value.hot_direct_count(2,event)==penalties[event-2]);
  memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,shape,value,data);const auto held=owner.current();const auto limits=policy();
    const auto g=model(value,limits,16*mib);CHECK(g.minimum==3131&&g.charge==100&&g.init==42&&g.build==28&&g.batches==3);
    const auto hot=run(source,value,data,limits,3231),cold=run(source,value,data,limits,3230);
    CHECK(hot.ok&&cold.ok&&hot.report.plateau&&cold.report.plateau&&!hot.report.frozen_outside_cache_bytes);
    const auto& a=hot.report;const auto& b=cold.report;
    const auto saved_inside=(g.batches-1)*(5*value.tree.count-4)*4;
    CHECK(a.work+saved_inside+3*value.hot_direct_count(2,0)+3*value.hot_patch_cells(2)+3*incoming.hot_cells==b.work+g.init+g.build&&
          a.work+442==b.work&&a.reused_message_reads==b.reused_message_reads&&a.patched_message_reads==b.patched_message_reads&&
          a.reuse_plan_work==b.reuse_plan_work&&a.reuse_copy_bytes==b.reuse_copy_bytes&&
          a.materialized_nodes==b.materialized_nodes&&a.materialized_clade_members==b.materialized_clade_members&&
          a.topology_copy_bytes==b.topology_copy_bytes&&a.winner_materialized_nodes==b.winner_materialized_nodes&&
          a.winner_topology_copy_bytes==b.winner_topology_copy_bytes);
    CHECK(owner.current()==held);
  }
  CHECK(!owner.current());
}

void reordered_and_retired(){
  stage="reordered classes and retired source/query objects";
  const char* shape="(((a,b),c),((d,e),f))";const auto data=observations(true);const truth value{shape,data};
  CHECK(value.best.score==15&&value.best.ua==1&&value.hits==89&&value.representatives[0]==0&&
        value.representatives[1]==1&&value.representatives[2]==2&&value.representatives[3]==4);
  memory_budget owner{16*mib},output{16*mib};
  {
    rs_fold winner{};
    {
      memory_budget query{16*mib};rs_fold source{};initialize(source,owner,shape,value,data);
      const auto limits=policy();error err{};rs_spr_metrics r{};
      CHECK(winner.spr_sweep_from(source,{.memory=&output},query,limits,r,err));
      complete_science(winner,source,value,data,r);CHECK(r.frozen_outside_cache_ready&&
        r.frozen_outside_reuse_cells==89&&!query.current()&&!query.scratch_current());
      // Different cut-batch capacities retain independent class/row lifetimes;
      // all-cuts B64 retires both whole caches by the existing admission rule.
      CHECK(run(source,value,data,policy(true,1)).ok&&run(source,value,data,policy(true,3)).ok&&
            run(source,value,data,policy(true,64)).ok);
    }
    CHECK(owner.current()&&output.current());
    memory_budget fresh_query{16*mib};rs_score_metrics fresh{};error err{};
    CHECK(winner.score({},fresh,err,&fresh_query)&&fresh.completed&&fresh.score==15&&fresh.ua_score==1&&
          !fresh_query.current());oracle::same_topology(winner,value.best.tree);observed(winner,value,data);++retirements;
  }
  CHECK(!owner.current()&&!output.current());
}

uint64_t reads(const rs_spr_metrics& r){return r.reused_message_reads+r.patched_message_reads;}
void boundaries(){
  stage="exact fit and ordered work/cache phases";
  const char* shape="(((a,b),c),((d,e),f))";const auto data=observations();const truth value{shape,data};
  memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,shape,value,data);const auto limits=policy();
    const auto g=model(value,limits,16*mib);
    CHECK(g.minimum==4251&&g.charge==148&&g.outside_charge==148&&g.init==66&&g.build==44&&g.tiles==2&&g.batches==5);
    const auto full=run(source,value,data,limits,4547);CHECK(full.ok&&full.query_peak==4547);
    const auto inside=run(source,value,data,limits,4399),uncached=run(source,value,data,limits,4398);
    CHECK(inside.ok&&inside.query_peak==4399&&inside.report.frozen_cache_ready&&
          !inside.report.frozen_outside_cache_bytes&&uncached.ok&&uncached.query_peak==4251&&
          !uncached.report.frozen_cache_bytes&&!uncached.report.frozen_outside_cache_bytes);
    const auto saved_inside=(g.batches-1)*(5*value.tree.count-4)*4;
    CHECK(value.hot_s(2)==19&&inside.report.work+saved_inside+4*value.hot_s(2)+3*value.hot_direct_count(2,0)+3*value.hot_patch_cells(2)+3*value.incoming_counts(2).hot_cells==
          uncached.report.work+g.init+g.build);
    CHECK(run(source,value,data,limits,4251).ok&&!run(source,value,data,limits,4250).ok);
    auto exact=limits;exact.work.max_work=full.report.work;
    CHECK(run(source,value,data,exact,4547).ok);--exact.work.max_work;CHECK(!run(source,value,data,exact,4547).ok);
    exact.work.max_work=0;const auto no_seed=run(source,value,data,exact,4547);
    CHECK(!no_seed.ok&&!no_seed.report.work&&!no_seed.report.seed_verified&&!no_seed.report.frozen_outside_cache_bytes);
    CHECK(run(source,value,data,limits,4547,full.output_peak).ok&&
          !run(source,value,data,limits,4547,full.output_peak-1).ok);
    const auto denied=[&](uint64_t cap){
      auto bounded=limits;bounded.work.max_work=cap;++prefix_calls;
      const auto out=run(source,value,data,bounded,4547);CHECK(!out.ok);return out.report;
    };
    // Locate public event edges, never choose a threshold to fit a score or a
    // timing result. Each predicate and its expected adjacent state is frozen.
    const auto first=[&](auto predicate){
      uint64_t low{},high=full.report.work;CHECK(predicate(full.report));
      while(high-low>1){const auto mid=low+(high-low)/2;if(predicate(denied(mid)))high=mid;else low=mid;}
      CHECK(high&&high<full.report.work);const auto before=denied(high-1),after=denied(high);
      CHECK(!predicate(before)&&predicate(after)&&after.seed_verified&&!after.completed&&!after.verified&&
            !after.score&&!after.ua_score&&!after.improved&&!after.plateau&&!after.no_eligible);
      ++edge_checks;return high;
    };
    const auto allocation=first([](const auto& r){return r.frozen_outside_cache_bytes!=0;});
    const auto allocated=denied(allocation);CHECK(allocated.frozen_outside_cache_bytes==148&&allocated.frozen_outside_cache_word_bytes==2&&
      allocated.frozen_cache_init_work==66&&!allocated.frozen_outside_cache_init_work&&
      !allocated.frozen_outside_node_class_cells&&!allocated.frozen_outside_cache_ready);
    const auto init=first([](const auto& r){return r.frozen_outside_cache_init_work==66;});
    CHECK(denied(init-1).frozen_outside_cache_init_work==65&&!denied(init).frozen_outside_node_class_cells);
    const auto build=first([](const auto& r){return r.frozen_outside_node_class_cells!=0;});
    const auto built=denied(build);CHECK(built.frozen_outside_node_class_cells==1&&
      built.outside_node_class_cells==1&&built.frozen_outside_cache_init_work==66&&!built.frozen_outside_cache_ready);
    const auto tile=first([](const auto& r){return r.frozen_outside_node_class_cells>=33;});
    for(uint64_t step=0;step<5;++step){const auto r=denied(tile+step);
      CHECK(r.frozen_outside_node_class_cells==33&&!r.frozen_outside_reuse_cells&&!r.frozen_outside_cache_ready);}
    const auto hit=first([](const auto& r){return r.frozen_outside_reuse_cells!=0;});
    const auto hit_before=denied(hit-1),hit_after=denied(hit);
    CHECK(hit_after.frozen_outside_reuse_cells==1&&!hit_after.frozen_outside_cache_ready&&
      hit_after.frozen_outside_node_class_cells==33&&reads(hit_after)==reads(hit_before)+1&&
      hit_after.outside_node_class_cells==hit_before.outside_node_class_cells);
    const auto ready=first([](const auto& r){return r.frozen_outside_cache_ready;});
    const auto all=denied(ready);CHECK(all.frozen_outside_cache_init_work==66&&
      all.frozen_outside_node_class_cells==44&&all.cuts_completed<all.cuts&&!all.verification.completed);
    // Independently chosen first-cut W3 hit and miss cells have two and six
    // gates respectively (cell+get, or cell+get+four pair states).
    CHECK(value.first_hit_cell==4&&value.first_miss_cell==7);
    for(unsigned mode=0;mode<2;++mode){
      const auto ordinal=mode?value.first_miss_cell:value.first_hit_cell;
      const auto edge=first([&](const auto& r){return r.outside_node_class_cells>=33+ordinal;});
      const auto outer=denied(edge),got=denied(edge+1);
      CHECK(outer.outside_node_class_cells==33+ordinal&&got.outside_node_class_cells==outer.outside_node_class_cells&&
            reads(got)==reads(outer)+1&&got.frozen_outside_node_class_cells==33&&
            got.frozen_outside_reuse_cells==outer.frozen_outside_reuse_cells+uint64_t(!mode));
      if(mode){
        for(uint64_t gate=2;gate<=5;++gate){const auto r=denied(edge+gate);
          CHECK(r.outside_node_class_cells==outer.outside_node_class_cells&&reads(r)==reads(got)&&
                r.frozen_outside_reuse_cells==outer.frozen_outside_reuse_cells);}
      }
      const auto next=denied(edge+(mode?6:2));
      CHECK(next.outside_node_class_cells==outer.outside_node_class_cells+1);
    }
    // Two completed cold cuts and the full baseline contribute72+44=116 cells.
    // Hot cut2 breadth order starts10,6,9,0,1,8: node6/class0 misses at120;
    // node8/class0 first hits at132 after12 preceding nonroot misses.
    for(unsigned hit=0;hit<2;++hit){
      const uint64_t cell=hit?132:120;
      const auto edge=first([&](const auto& r){return r.outside_node_class_cells>=cell;});
      const auto outer=denied(edge),got=denied(edge+1);
      CHECK(outer.outside_node_class_cells==cell&&got.outside_node_class_cells==cell&&
            outer.frozen_cache_ready&&outer.frozen_outside_cache_ready&&outer.frozen_cache_hits==1&&
            outer.frozen_outside_node_class_cells==44&&outer.patched_node_class_cells==19&&
            outer.target_class_cells==64&&outer.cuts_completed==2&&outer.moves_scored==16&&
            reads(got)==reads(outer)+1&&outer.frozen_outside_reuse_cells==30&&
            got.frozen_outside_reuse_cells==30+hit);
      if(!hit){const auto kernel=denied(edge+2);
        CHECK(kernel.outside_node_class_cells==cell&&reads(kernel)==reads(got)&&
              kernel.frozen_outside_reuse_cells==got.frozen_outside_reuse_cells);}
      const auto next=denied(edge+(hit?2:3));
      CHECK(next.outside_node_class_cells==cell+1);
    }
    const auto failed_allocation=run(source,value,data,limits,4547,16*mib,1);
    CHECK(!failed_allocation.ok&&failed_allocation.faults==1&&failed_allocation.report.frozen_cache_ready==false&&
      failed_allocation.report.frozen_cache_bytes==148&&failed_allocation.report.frozen_cache_init_work==66&&
      !failed_allocation.report.frozen_outside_cache_bytes&&!failed_allocation.report.frozen_outside_cache_word_bytes&&!failed_allocation.report.frozen_outside_cache_init_work&&
      !failed_allocation.report.frozen_outside_node_class_cells&&!failed_allocation.report.frozen_outside_reuse_cells);
    const auto cancelled=run(source,value,data,limits,4547,16*mib,2);
    CHECK(!cancelled.ok&&cancelled.faults==1&&cancelled.report.cancelled&&
      cancelled.report.frozen_outside_cache_bytes==148&&cancelled.report.frozen_outside_cache_word_bytes==2&&!cancelled.report.frozen_outside_cache_init_work&&
      !cancelled.report.frozen_outside_node_class_cells&&!cancelled.report.frozen_outside_cache_ready);
    ogi::stop_source stop{};CHECK(stop.request_stop());auto stopped=limits;stopped.cancellation=stop.get_token();
    const auto before=run(source,value,data,stopped,4547);
    CHECK(!before.ok&&before.report.cancelled&&!before.report.work&&!before.report.seed_verified&&
          !before.report.frozen_outside_cache_bytes&&!before.report.frozen_outside_cache_word_bytes);
  }
  CHECK(!owner.current());
}
}
int main(){
  corpus();uniform_direct();reordered_and_retired();boundaries();
  CHECK(completed==23&&incomplete==prefix_calls+7&&reference_cells==1472&&edge_checks==10&&retirements==1);
  printf("outside_cache complete=%llu intended_incomplete=%llu independent_nonroot_cells=%llu ordered_edges=%llu public_prefix_calls=%llu retired_sources=%llu\n",
    static_cast<unsigned long long>(completed),static_cast<unsigned long long>(incomplete),
    static_cast<unsigned long long>(reference_cells),static_cast<unsigned long long>(edge_checks),
    static_cast<unsigned long long>(prefix_calls),static_cast<unsigned long long>(retirements));
}
