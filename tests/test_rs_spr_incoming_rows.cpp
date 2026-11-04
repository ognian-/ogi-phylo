#include <stdlib.h>
#include <unistd.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>

using namespace ogi_phylo;
namespace {
namespace oracle=rs_spr_batch_test;namespace fixture=rs_context_test;
constexpr uint64_t none=__UINT64_MAX__,mib=uint64_t{1}<<20;
uint64_t successes{},incomplete{},geometry{},probes{},completed_discoveries{},checkpoints{};
[[noreturn]] void fail_check(const char* text,int line){fprintf(stderr,"SPR incoming rows:%d %s\n",line,text);abort();}
#define CHECK(x) do{if(!(x))fail_check(#x,__LINE__);}while(false)
struct truth {
  oracle::numeric tree;oracle::optimum best{};uint64_t classes{},positive{},paths{},roots{},residuals{},moves{},frozen{},patched{};
  unsigned first_root{},first_bridge{},first_path{},first_targets{};
  truth(const char* shape,const fixture::domain& data):tree{oracle::authored_tree(shape)}{
    CHECK((tree.leaves==3||tree.leaves==6)&&tree.count==2*tree.leaves-1&&tree.count<=11);
    best=oracle::independent(tree,data);classes=oracle::class_count(data,tree.leaves);
    for(unsigned cut=0;cut<tree.count;++cut){if(int(cut)==tree.root)continue;int bridge{};const auto rest=oracle::residual(tree,cut,bridge);uint64_t count{},path{},covered[16]{};
      for(unsigned id=0;id<rest.count;++id)if(rest.nodes[id].live)++count;
      if(count==1)continue;
      for(auto id=tree.nodes[unsigned(tree.nodes[cut].parent)].parent;id>=0;id=tree.nodes[unsigned(id)].parent)++path;
      // Every live nonroot response is acquired as a sibling in incoming
      // propagation, exactly once. The residual root has no incoming proof.
      for(unsigned id=0;id<rest.count;++id){if(!rest.nodes[id].live||int(id)==rest.root)continue;const auto parent=rest.nodes[id].parent;CHECK(parent>=0);const auto& p=rest.nodes[unsigned(parent)];const auto sibling=p.left==int(id)?p.right:p.left;CHECK(sibling>=0&&rest.nodes[unsigned(sibling)].live);++covered[unsigned(sibling)];}
      for(unsigned id=0;id<rest.count;++id)if(rest.nodes[id].live)CHECK(covered[id]==uint64_t(int(id)!=rest.root));
      CHECK((count&1)&&count>=3&&((path!=0)==(rest.root!=bridge)));
      if(!positive){CHECK(cut==0);first_root=unsigned(rest.root);first_bridge=unsigned(bridge);first_path=unsigned(path);first_targets=unsigned(count-1);}
      ++positive;paths+=path;roots+=path!=0;residuals+=count;moves+=count-1;
    }
    frozen=residuals+2*roots;patched=2*paths-roots;
    CHECK(positive==best.eligible_cuts&&moves==best.moves&&residuals==best.residual_cells);
  }
};
fixture::domain data(){fixture::domain out{};out.sites=4;const uint8_t columns[][6]{{2,1,2,1,1,1},{2,1,2,1,1,1},{1,1,1,2,1,2},{3,1,1,1,1,1}};for(unsigned c=0;c<4;++c){out.reference[c]=uint8_t(c==3);for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][c]=columns[c][leaf];}return out;}
void observed(const rs_fold& fold,const fixture::domain& input,unsigned leaves){error err{};CHECK(fold.metrics().logical_leaves==leaves&&fold.observations().site_count()==input.sites&&fold.observations().class_count()==3);
  for(unsigned leaf=0;leaf<leaves;++leaf){char name[64]{};const auto length=snprintf(name,sizeof name,"%c-full-context-leaf",'a'+leaf);CHECK(length>0&&fold.name(leaf).size==unsigned(length)&&!memcmp(fold.name(leaf).data,name,size_t(length)));for(uint64_t site=0;site<input.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==input.masks[leaf][site]);}}
  uint64_t total{};for(uint64_t c=0;c<3;++c){const auto* cls=fold.observations().class_info(c);CHECK(cls&&cls->representative_site&&cls->representative_site<=input.sites);const auto representative=cls->representative_site-1;CHECK(cls->reference==input.reference[representative]);uint64_t weight{};for(uint64_t site=0;site<input.sites;++site){bool same=input.reference[site]==input.reference[representative];for(unsigned leaf=0;leaf<leaves;++leaf)same=same&&input.masks[leaf][site]==input.masks[leaf][representative];if(same){++weight;CHECK(fold.observations().site_class(site+1)==c);}}CHECK(cls->weight==weight);total+=weight;}CHECK(total==4);
}
void initialize(rs_fold& fold,memory_budget& owner,const char* shape,const fixture::domain& input){memory_budget raw{16*mib};graph graph{};error err{};rs_fold_metrics prepared{};CHECK(fixture::fixture(graph,{.memory=&raw},err,shape,input)&&fold.initialize(graph,{.memory=&owner,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},prepared,err));oracle::same_topology(fold,oracle::authored_tree(shape),true);}
void science(const rs_fold& fold,const truth& expected,const fixture::domain& input,const rs_spr_metrics& r){CHECK(r.prepared&&r.seed_verified&&r.completed&&r.verified&&r.status==rs_status::complete&&r.seed_score==expected.best.baseline&&r.seed_ua_score==expected.best.baseline_ua&&r.score==expected.best.score&&r.ua_score==expected.best.ua&&r.selected_cut==expected.best.cut&&r.selected_target==expected.best.target&&r.cuts==expected.best.cuts&&r.cuts_completed==r.cuts&&r.moves==expected.moves&&r.moves_scored==r.moves&&r.improved==(expected.best.cut!=none)&&r.no_eligible==!expected.moves&&r.plateau==(!r.improved&&r.moves!=0)&&r.target_class_cells==expected.classes*expected.moves&&(r.outside_node_class_cells-r.frozen_outside_node_class_cells)==expected.classes*expected.residuals&&r.winner_verified==uint64_t(r.improved)&&r.winner_attempts==r.winner_verified&&r.verification.completed&&r.verification.score==r.score&&r.verification.ua_score==r.ua_score);oracle::same_topology(fold,expected.best.tree);observed(fold,input,expected.tree.leaves);}
struct result {bool ok{};rs_spr_metrics report{};};
result run(const rs_fold& source,const truth& expected,const fixture::domain& input,rs_spr_limits limits,uint64_t query_bytes=16*mib){memory_budget query{query_bytes},output{16*mib};result out{};
  {buffer<uint8_t> qkeep{query},okeep{output};error err{};CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));for(size_t i=0;i<11;++i)qkeep[i]=uint8_t(23+i);for(size_t i=0;i<37;++i)okeep[i]=uint8_t(53+i);const auto qb=query.current(),ob=output.current();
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
        if(limits.reuse_inside){++geometry;CHECK((r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==expected.classes*expected.frozen&&r.patched_message_reads==expected.classes*expected.patched&&r.patched_node_class_cells==expected.classes*expected.paths);const auto capacity=expected.positive<limits.cut_batch?expected.positive:limits.cut_batch,batches=(expected.positive+capacity-1)/capacity;const bool cached=batches>1;CHECK(r.reuse_positive_cuts==expected.positive&&r.reuse_batch_capacity==capacity&&r.reuse_batches==batches&&r.frozen_cache_ready==cached&&r.frozen_tiles==(cached?1:batches)*2&&r.frozen_node_class_cells==(cached?1:batches)*expected.tree.count*expected.classes&&r.frozen_cache_hits==(cached?(batches-1)*2:0));}
        else CHECK(!r.reuse_enabled&&!(r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))&&!r.patched_message_reads&&!r.frozen_cache_ready&&!r.frozen_cache_bytes);
      }else{++incomplete;CHECK(err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&!r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&r.selected_cut==none&&r.selected_target==none&&!r.verification.completed&&r.work<=limits.work.max_work);}
    }CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());for(size_t i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(23+i));for(size_t i=0;i<37;++i)CHECK(okeep[i]==uint8_t(53+i));
  }CHECK(!query.current()&&!output.current());return out;
}
rs_spr_limits policy(unsigned mode){rs_spr_limits limits{};limits.tile_classes=2;limits.reuse_inside=mode!=0;limits.cut_batch=mode==2?2:64;return limits;}
void complete(const rs_fold& source,const truth& expected,const fixture::domain& input){for(unsigned mode=0;mode<3;++mode){auto limits=policy(mode);const auto full=run(source,expected,input,limits);CHECK(full.ok);limits.work.max_work=full.report.work;CHECK(run(source,expected,input,limits).ok);--limits.work.max_work;CHECK(!run(source,expected,input,limits).ok);}ogi::stop_source stop{};CHECK(stop.request_stop());auto limits=policy(2);limits.cancellation=stop.get_token();const auto cancelled=run(source,expected,input,limits);CHECK(!cancelled.ok&&cancelled.report.cancelled&&!cancelled.report.work&&!cancelled.report.seed_verified);}
uint64_t reads(const rs_spr_metrics& r){return r.reused_message_reads+r.patched_message_reads;}
void prefix(const rs_fold& source,const truth& expected,const fixture::domain& input,unsigned mode){auto limits=policy(mode);const uint64_t prefix_bytes=mode==2?(expected.tree.count==11?3795u:2419u):16*mib;
  // Complete science has a roomy controller; tight admission budgets select only
  // the incoming/target prefix, not a later winner-publication memory floor.
  const auto full=run(source,expected,input,limits);CHECK(full.ok);const bool root=expected.first_path!=0;const unsigned cells=root?5:4;uint64_t edge[5]{};
  const auto observe=[&](uint64_t cap){auto bounded=limits;bounded.work.max_work=cap;++probes;const auto out=run(source,expected,input,bounded,prefix_bytes);CHECK(!out.report.frozen_outside_cache_word_bytes&&!out.report.frozen_outside_cache_bytes&&!out.report.frozen_outside_node_class_cells);return out;};
  const auto discover=[&](uint64_t cap){const auto out=observe(cap);if(out.ok)++completed_discoveries;return out.report;};
  const auto probe=[&](uint64_t cap){const auto out=observe(cap);CHECK(!out.ok);return out.report;};
  for(unsigned k=0;k<cells;++k){uint64_t low{},high=full.report.work;while(high-low>1){const auto mid=low+(high-low)/2;if(discover(mid).target_class_cells>=k+1)high=mid;else low=mid;}edge[k]=high;CHECK(high<full.report.work);const auto before=probe(high-1),after=probe(high);CHECK(before.target_class_cells==k&&after.target_class_cells==k+1&&after.seed_verified&&after.seed_score==expected.best.baseline&&after.seed_ua_score==expected.best.baseline_ua&&!after.cuts_completed&&!after.moves_scored&&!after.winner_attempts);}
  CHECK(edge[1]-edge[0]==(root?7:6)&&edge[2]-edge[1]==(root?7:6)&&edge[3]-edge[2]==5);if(root)CHECK(edge[4]-edge[3]==5);
  const auto first=probe(edge[0]),cut=probe(edge[0]+1),part=probe(edge[0]+2),later=probe(edge[2]),borrow=probe(edge[2]+1),state=probe(edge[2]+2);const auto frozen_before=root?20:4,patched_before=root?4:0;
  CHECK(first.reused_message_reads==unsigned(frozen_before)&&first.patched_message_reads==unsigned(patched_before)&&cut.reused_message_reads==first.reused_message_reads+1&&cut.patched_message_reads==first.patched_message_reads&&part.reused_message_reads==cut.reused_message_reads&&part.patched_message_reads==cut.patched_message_reads+uint64_t(root));
  CHECK(later.reused_message_reads==unsigned(frozen_before+2)&&later.patched_message_reads==unsigned(patched_before+2*unsigned(root))&&reads(borrow)==reads(later)&&reads(state)==reads(later));
}
void checkpoint(const truth& expected,const fixture::domain& input){const char* shape="(((a,b),c),((d,e),f))";memory_budget owner{16*mib},output{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib},score_query{16*mib};char path[]="/tmp/ogi-incoming-rows-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {rs_fold winner{};{rs_fold source{};initialize(source,owner,shape,input);{memory_budget query{16*mib};rs_spr_metrics r{};error err{};CHECK(winner.spr_sweep_from(source,{.memory=&output},query,policy(2),r,err));science(winner,expected,input,r);CHECK((r.reused_message_reads-(r.frozen_outside_node_class_cells?r.frozen_outside_node_class_cells-r.classes:0))==282&&r.patched_message_reads==48&&!query.current());}}
    CHECK(owner.current());rs_score_metrics score{};error err{};CHECK(winner.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1);rs_checkpoint_metrics cp{};CHECK(winner.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&score_query},{},cp,err)&&cp.completed&&cp.verified&&cp.published&&cp.source_score.score==5&&cp.source_score.ua_score==1&&cp.reload_score.score==5&&cp.reload_score.ua_score==1&&cp.compatibility.compatible);++checkpoints;
  }CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current());
  {input_source input_source{};graph graph{};rs_fold fold{};error err{};rs_fold_metrics ready{};const load_options load{.memory=&reload_graph};CHECK(input_source.open(path,{},score_query,err)&&load_native(input_source.view(),load,graph,err)&&finalize_graph(graph,load,err)&&validate_semantics(graph,load,err)&&fold.initialize(graph,{.memory=&reload_fold},rs_normalization::input_order_left_comb,{},ready,err));oracle::same_topology(fold,expected.best.tree);observed(fold,input,6);rs_score_metrics score{};CHECK(fold.score({},score,err,&score_query)&&score.completed&&score.score==5&&score.ua_score==1);}
  CHECK(!owner.current()&&!output.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!score_query.current()&&!unlink(path));
}
}
int main(){const auto input=data();const char* shapes[]{"(((a,b),c),((d,e),f))","(a,(b,c))"};for(unsigned mode=0;mode<2;++mode){const truth expected{shapes[mode],input};CHECK(expected.classes==3);if(!mode)CHECK(expected.positive==10&&expected.paths==12&&expected.roots==8&&expected.residuals==78&&expected.moves==68&&expected.frozen==94&&expected.patched==16&&expected.first_root==10&&expected.first_bridge==1&&expected.first_path==2&&expected.first_targets==8&&expected.classes*(expected.moves-expected.roots)==180&&expected.best.score==5&&expected.best.ua==1&&expected.best.cut==0&&expected.best.target==2);else CHECK(expected.positive==3&&expected.paths==2&&expected.roots==2&&expected.residuals==9&&expected.moves==6&&expected.frozen==13&&expected.patched==2&&expected.first_root==3&&expected.first_bridge==3&&!expected.first_path&&expected.first_targets==2);
    memory_budget owner{16*mib};{rs_fold source{};initialize(source,owner,shapes[mode],input);complete(source,expected,input);prefix(source,expected,input,1);prefix(source,expected,input,2);}CHECK(!owner.current());if(!mode)checkpoint(expected,input);
  }CHECK(successes==16+completed_discoveries&&geometry==12+completed_discoveries&&incomplete+completed_discoveries==probes+8&&checkpoints==1);printf("incoming_rows successes=%llu intended_incomplete=%llu geometry=%llu prefix_probes=%llu completed_discoveries=%llu retired_checkpoints=%llu balanced_frozen=282 balanced_patched=48 removed_target_getter_units=180\n",static_cast<unsigned long long>(successes),static_cast<unsigned long long>(incomplete),static_cast<unsigned long long>(geometry),static_cast<unsigned long long>(probes),static_cast<unsigned long long>(completed_discoveries),static_cast<unsigned long long>(checkpoints));}
