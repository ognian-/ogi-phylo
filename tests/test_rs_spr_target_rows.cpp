// Independent App329 target-prefix original; selected new producer body unread.
#include <stdlib.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
uint64_t completed{},prefix_runs{},prefix_edges{};
const char* stage="start";
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"SPR target rows:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

fixture::domain observations(bool reverse=false){
  fixture::domain data{};data.sites=7;
  const uint8_t masks[4][6]{{1,2,1,2,1,2},{3,1,2,15,4,4},
                           {15,15,3,3,2,1},{1,4,8,2,6,15}};
  const unsigned primary[7]{0,0,0,1,1,2,3},reordered[7]{3,2,1,1,0,0,0};
  for(unsigned site=0;site<7;++site){
    const auto pattern=reverse?reordered[site]:primary[site];
    data.reference[site]=uint8_t(pattern);
    for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=masks[pattern][leaf];
  }
  return data;
}

struct truth {
  oracle::numeric tree;
  oracle::optimum best{};
  uint64_t positive{},paths{},roots{},residuals{},moves{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK(tree.leaves>=2&&tree.leaves<=6&&tree.count==2*tree.leaves-1&&tree.count<=11);
    // Enumerates complete four-state internal assignments at every legal
    // numeric prune/graft; no production attached-message operation is used.
    best=oracle::independent(tree,data);
    CHECK(oracle::class_count(data,tree.leaves)==4);
    for(unsigned cut=0;cut<tree.count;++cut){
      if(int(cut)==tree.root)continue;
      int bridge{};const auto rest=oracle::residual(tree,cut,bridge);
      uint64_t live{},path{};
      for(unsigned id=0;id<rest.count;++id)live+=rest.nodes[id].live;
      if(live<=1)continue;
      for(auto ancestor=tree.nodes[unsigned(tree.nodes[cut].parent)].parent;
          ancestor>=0;ancestor=tree.nodes[unsigned(ancestor)].parent)++path;
      ++positive;paths+=path;roots+=rest.root!=bridge;residuals+=live;moves+=live-1;
    }
    CHECK(moves==best.moves&&positive==best.eligible_cuts&&residuals==best.residual_cells);
    if(tree.leaves==6){
      CHECK(positive==10&&paths==12&&roots==8&&moves==68&&residuals==78);
      CHECK(best.baseline==18&&best.baseline_ua==1&&best.score==15&&best.ua==1&&
            best.cut==1&&best.target==3);
    }else{
      CHECK(tree.leaves==3&&positive==3&&paths==2&&roots==2&&moves==6&&residuals==9);
      CHECK(best.baseline==8&&best.baseline_ua==1&&best.score==8&&best.ua==1&&
            best.cut==none&&best.target==none);
    }
  }
};

void observed(const rs_fold& fold,const truth& expected,const fixture::domain& data){
  CHECK(fold.metrics().logical_leaves==expected.tree.leaves&&
        fold.observations().site_count()==7&&fold.observations().class_count()==4);
  error err{};
  for(unsigned leaf=0;leaf<expected.tree.leaves;++leaf){
    char name[64]{};const auto n=snprintf(name,sizeof name,"%c-full-context-leaf",int('a')+int(leaf));
    CHECK(n>0&&fold.name(leaf).size==unsigned(n)&&!memcmp(fold.name(leaf).data,name,size_t(n)));
    for(uint64_t site=0;site<data.sites;++site){
      uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);
    }
  }
  uint64_t total{},weights{};
  for(uint64_t c=0;c<4;++c){
    const auto* cls=fold.observations().class_info(c);
    CHECK(cls&&cls->representative_site&&cls->representative_site<=7);
    const auto representative=cls->representative_site-1;
    CHECK(cls->reference==data.reference[representative]);
    uint64_t weight{};
    for(uint64_t site=0;site<7;++site){
      bool same=data.reference[site]==data.reference[representative];
      for(unsigned leaf=0;leaf<expected.tree.leaves;++leaf)
        same=same&&data.masks[leaf][site]==data.masks[leaf][representative];
      if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}
    }
    CHECK(weight==cls->weight&&weight>=1&&weight<=3);total+=weight;weights|=uint64_t{1}<<weight;
  }
  CHECK(total==7&&weights==14);
}

void initialize(rs_fold& source,memory_budget& owner,const char* shape,
                const truth& expected,const fixture::domain& data){
  memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics prepared{};
  CHECK(fixture::fixture(input,{.memory=&raw},err,shape,data)&&
        source.initialize(input,{.memory=&owner,.force_hash_collisions=true},
                          rs_normalization::input_order_left_comb,{},prepared,err));
  oracle::same_topology(source,expected.tree,true);observed(source,expected,data);
}

rs_spr_limits policy(bool reuse,uint64_t batch){
  rs_spr_limits out{};out.reuse_inside=reuse;out.cut_batch=batch;out.tile_classes=3;return out;
}
struct result {bool ok{};rs_spr_metrics report{};uint64_t query_peak{};};
result run(const rs_fold& source,const truth& expected,const fixture::domain& data,
           rs_spr_limits limits,uint64_t query_limit=16*mib){
  memory_budget query{query_limit},output{16*mib};result out{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};error err{};
    CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(73+i);
    for(size_t i=0;i<37;++i)okeep[i]=uint8_t(121+i);
    const auto qb=query.current(),ob=output.current();
    {
      rs_fold winner{};
      out.ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,out.report,err);
      out.query_peak=query.peak();const auto& r=out.report;
      CHECK(r.work<=limits.work.max_work&&out.query_peak<=query_limit);
      if(out.ok){
        ++completed;
        CHECK(err.code==errc::none&&r.status==rs_status::complete&&r.prepared&&r.seed_verified&&
              r.completed&&r.verified&&r.seed_score==expected.best.baseline&&
              r.seed_ua_score==expected.best.baseline_ua&&r.score==expected.best.score&&r.ua_score==expected.best.ua);
        CHECK(r.nodes==expected.tree.count&&r.classes==4&&r.sites==7&&r.logical_leaves==expected.tree.leaves&&
              r.selected_cut==expected.best.cut&&r.selected_target==expected.best.target&&
              r.cuts==expected.best.cuts&&r.cuts_completed==r.cuts&&r.moves==expected.moves&&
              r.moves_scored==r.moves&&r.target_class_cells==4*expected.moves&&
              r.outside_node_class_cells==4*expected.residuals&&r.classes_completed==4);
        CHECK(r.improved==(expected.best.cut!=none)&&r.plateau==!r.improved&&!r.no_eligible&&
              r.winner_attempts==uint64_t(r.improved)&&r.winner_verified==r.winner_attempts&&
              r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score);
        CHECK(&winner.observations()==&source.observations());
        oracle::same_topology(winner,expected.best.tree);observed(winner,expected,data);
        if(limits.reuse_inside){
          const auto capacity=expected.positive<limits.cut_batch?expected.positive:limits.cut_batch;
          const auto batches=(expected.positive+capacity-1)/capacity;
          const bool cached=expected.tree.leaves==6&&query_limit>=4795;
          CHECK(r.reuse_enabled&&r.max_tile_classes==3&&r.tiles==2*expected.positive&&
                r.reuse_positive_cuts==expected.positive&&r.reuse_batch_capacity==capacity&&
                r.reuse_batches==batches&&r.reuse_plan_replays==r.tiles&&
                r.reused_message_reads==4*(expected.residuals+2*expected.roots)&&
                r.patched_message_reads==4*(2*expected.paths-expected.roots)&&
                r.patched_node_class_cells==4*expected.paths);
          CHECK(r.frozen_cache_ready==cached&&r.frozen_cache_bytes==(cached?544u:0u)&&
                r.frozen_cache_init_work==(cached?66u:0u)&&
                r.frozen_cache_hits==(cached?8u:0u)&&r.frozen_tiles==(cached?2:2*batches)&&
                r.frozen_node_class_cells==4*expected.tree.count*(cached?1:batches)&&
                r.inside_node_class_cells==r.frozen_node_class_cells+r.patched_node_class_cells);
          CHECK(r.frozen_cache_encode_work==(cached?4*expected.tree.count:0)&&
                r.frozen_cache_decode_work==(cached?(batches-1)*4*expected.tree.count:0));
        }else CHECK(!r.reuse_enabled&&!r.reused_message_reads&&!r.patched_message_reads&&
                    !r.frozen_cache_ready&&!r.frozen_cache_bytes);
        rs_score_metrics fresh{};
        CHECK(winner.score({},fresh,err,&query)&&fresh.completed&&fresh.score==expected.best.score&&
              fresh.ua_score==expected.best.ua&&query.current()==qb);
      }else{
        CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&
              !r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&
              r.selected_cut==none&&r.selected_target==none&&!r.verification.completed);
        if(r.seed_verified)CHECK(r.seed_score==expected.best.baseline&&r.seed_ua_score==expected.best.baseline_ua);
      }
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(73+i));
    for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(121+i));
  }
  CHECK(!query.current()&&!output.current());
  oracle::same_topology(source,expected.tree,true);observed(source,expected,data);return out;
}

void target_prefixes(const rs_fold& source,const truth& expected,const fixture::domain& data,
                     rs_spr_limits limits,uint64_t query_limit,const result& full,
                     uint64_t first_cell,uint64_t frozen_before,uint64_t patched_before,bool root_get){
  CHECK(full.ok&&limits.reuse_inside&&limits.tile_classes==3);
  const auto denied=[&](uint64_t cap){
    auto bounded=limits;bounded.work.max_work=cap;++prefix_runs;
    auto out=run(source,expected,data,bounded,query_limit);CHECK(!out.ok);return out.report;
  };
  uint64_t edge[6]{};rs_spr_metrics at[6]{};
  for(unsigned i=0;i<6;++i){
    const auto cells=first_cell+i;uint64_t low{},high=full.report.work;
    while(high-low>1){
      const auto mid=low+(high-low)/2;
      if(denied(mid).target_class_cells>=cells)high=mid;else low=mid;
    }
    CHECK(high&&high<full.report.work);
    const auto before=denied(high-1);at[i]=denied(high);edge[i]=high;++prefix_edges;
    CHECK(before.target_class_cells==cells-1&&at[i].target_class_cells==cells&&
          at[i].seed_verified&&at[i].work==high&&!at[i].cuts_completed&&!at[i].moves_scored&&
          !at[i].winner_attempts&&!at[i].completed&&!at[i].frozen_cache_ready);
    CHECK(at[i].classes_completed==(root_get?0u:3u));
  }
  // First target still acquires every previously unvisited cut column. An
  // established row base cannot stand in for the separate checked-cell prefix.
  for(unsigned i=0;i<3;++i){
    const auto f=frozen_before+i,p=patched_before+(root_get?i:0);
    CHECK(at[i].reused_message_reads==f&&at[i].patched_message_reads==p);
    const auto check=[&](uint64_t extra,uint64_t frozen,uint64_t patched){
      const auto r=denied(edge[i]+extra);
      CHECK(r.work==edge[i]+extra&&r.target_class_cells==first_cell+i&&
            r.reused_message_reads==frozen&&r.patched_message_reads==patched&&
            r.seed_verified&&!r.cuts_completed&&!r.moves_scored&&!r.winner_attempts);
    };
    check(1,f+1,p); // cut get, cold at col0 and hot at col1/col2
    if(root_get)check(2,f+1,p+1); // root get follows cut, never pre-acquired
    for(uint64_t state=0;state<4;++state)
      check((root_get?3u:2u)+state,f+1,p+uint64_t(root_get));
  }
  // Incoming already checked the next nonroot target; both its row and the
  // three acquired cut columns borrow without new message-read events.
  for(unsigned i=3;i<6;++i){
    const auto f=frozen_before+3,p=patched_before+(root_get?3u:0u);
    CHECK(at[i].reused_message_reads==f&&at[i].patched_message_reads==p);
    for(uint64_t gate=1;gate<=4;++gate){
      const auto r=denied(edge[i]+gate);
      CHECK(r.work==edge[i]+gate&&r.target_class_cells==first_cell+i&&
            r.reused_message_reads==f&&r.patched_message_reads==p);
    }
  }
  const auto acquisition_width=root_get?7u:6u;
  CHECK(edge[1]-edge[0]==acquisition_width&&edge[2]-edge[1]==acquisition_width&&
        edge[3]-edge[2]==acquisition_width&&edge[4]-edge[3]==5&&edge[5]-edge[4]==5);
}

void balanced(){
  stage="balanced W3 cold/hot and tail";
  const char* shape="(((a,b),c),((d,e),f))";
  const auto data=observations();const truth expected{shape,data};
  memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,shape,expected,data);const auto owned=owner.current();
    const auto limits=policy(true,2);
    const auto cached=run(source,expected,data,limits,4795);
    const auto tiled=run(source,expected,data,limits,4794);
    CHECK(cached.ok&&tiled.ok&&cached.query_peak==4795&&tiled.query_peak==4251&&
          cached.report.reused_message_reads==376&&cached.report.patched_message_reads==64&&
          cached.report.reuse_copy_bytes==tiled.report.reuse_copy_bytes&&
          cached.report.reuse_plan_work==tiled.report.reuse_plan_work&&
          cached.report.reuse_patch_work==tiled.report.reuse_patch_work);
    CHECK(run(source,expected,data,policy(false,2)).ok);
    target_prefixes(source,expected,data,limits,4795,cached,1,30,6,true);
    target_prefixes(source,expected,data,limits,4794,tiled,1,30,6,true);
    CHECK(owner.current()==owned);
  }
  CHECK(!owner.current());
  // A distinct source/observation order prevents a previous call or tile from
  // supplying row metadata. It retains the held weighted scientific objective.
  stage="reordered source reset";
  const auto reordered=observations(true);const truth reverse{shape,reordered};
  {
    rs_fold source{};initialize(source,owner,shape,reverse,reordered);
    CHECK(run(source,reverse,reordered,policy(true,2),4795).ok);
  }
  CHECK(!owner.current());
}

void bridge_root(){
  stage="three-leaf root bridge skip";
  const char* shape="((a,b),c)";const auto data=observations();const truth expected{shape,data};
  // Literal independent four-state arithmetic gives 8/UA1 for the source and
  // every one of its six legal moves. Rank therefore retains the identity.
  for(unsigned cut=0;cut<expected.tree.count;++cut){
    if(int(cut)==expected.tree.root)continue;
    int bridge{};const auto rest=oracle::residual(expected.tree,cut,bridge);
    for(unsigned target=0;target<rest.count;++target){
      if(!rest.nodes[target].live||int(target)==bridge)continue;
      const auto score=oracle::full_assignments(oracle::graft(expected.tree,rest,cut,target),data);
      CHECK(score.total==8&&score.ua==1);
    }
  }
  memory_budget owner{16*mib};
  {
    rs_fold source{};initialize(source,owner,shape,expected,data);const auto owned=owner.current();
    const auto limits=policy(true,3);const auto full=run(source,expected,data,limits);
    CHECK(full.ok&&full.report.plateau&&full.report.reused_message_reads==52&&
          full.report.patched_message_reads==8&&!full.report.frozen_cache_bytes&&
          full.report.selected_cut==none&&full.report.selected_target==none);
    CHECK(run(source,expected,data,policy(false,3)).ok);
    // Batch3 first tile: cuts0/1 each visit two targets x3columns (12cells).
    // Cut2 leaves root==bridge3; target0 is the first admitted nonroot target.
    target_prefixes(source,expected,data,limits,16*mib,full,13,36,6,false);
    CHECK(owner.current()==owned);
  }
  CHECK(!owner.current());
}
} // namespace

int main(){
  balanced();bridge_root();
  CHECK(completed==6&&prefix_edges==18&&prefix_runs>18);
  printf("SPR target rows complete=%llu target_edges=%llu resource_prefix_runs=%llu "
         "balanced=15/1 bridge_plateau=8/1 C297_original_predecessor_migrations=0\n",
         static_cast<unsigned long long>(completed),static_cast<unsigned long long>(prefix_edges),
         static_cast<unsigned long long>(prefix_runs));
}

