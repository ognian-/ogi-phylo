#include "rs_fold_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
namespace tt=rs_tree_test;namespace ft=rs_fold_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
const char* stage="setup";
[[noreturn]] void failed(const char* expression,int line){fprintf(stderr,"RS input-order fold:%d %s stage=%s\n",line,expression,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
struct authored {
  unsigned sites{3};uint8_t reference[8]{};
  uint8_t masks[4][8]{{2,2,1},{2,2,1},{1,1,2},{1,1,2}};
};
constexpr unsigned lexical[]{0,1,2,3},interleaved[]{2,0,3,1},alternate[]{0,2,1,3};
bool source_graph(graph& out,const load_options& options,error& err,const authored& data,const unsigned (&order)[4]){
  tt::specification spec{};spec.nodes=6;spec.sites=data.sites;
  for(unsigned c=0;c<data.sites;++c){spec.reference[c]=data.reference[c];for(unsigned i=0;i<4;++i){spec.parent[i+2]=1;spec.overrides[i+2][c]=data.masks[order[i]][c];}}
  if(!tt::fixture(out,options,err,spec))return false;
  // Sample storage remains in full-name rank order. Authored source children
  // deliberately name those samples in a different order. No masks or graph
  // adjacency are read back to construct the oracle.
  for(unsigned i=0;i<4;++i){auto& node=out.nodes[i+2];node.samples_begin=order[i];node.compat_sample=out.samples[order[i]];}
  return validate_semantics(out,options,err);
}
ft::objective direct(const authored& data,const unsigned (&order)[4]){
  ft::objective out{};
  for(unsigned c=0;c<data.sites;++c){uint64_t inside=none;uint8_t roots{};
    // Enumerate the three authored comb internal states; each independent
    // terminal chooses its allowed state, without a production Fitch/Sankoff
    // recurrence, class table, logical ordinal or normalized topology read.
    for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b)for(unsigned root=0;root<4;++root){
      const auto terminal=[&](unsigned leaf,unsigned state){return uint64_t(!(data.masks[leaf][c]&(1u<<state)));};
      const auto cost=terminal(order[0],a)+terminal(order[1],a)+uint64_t(a!=b)+terminal(order[2],b)+uint64_t(b!=root)+terminal(order[3],root);
      if(cost<inside){inside=cost;roots=uint8_t(1u<<root);}else if(cost==inside)roots|=uint8_t(1u<<root);
    }
    const auto ua=uint64_t(!(roots&(1u<<data.reference[c])));out.total+=inside+ua;out.ua+=ua;
  }return out;
}
void names_masks(const rs_fold& fold,const authored& data){
  CHECK(fold.metrics().logical_leaves==4&&fold.observations().site_count()==data.sites);error err{};
  for(unsigned rank=0;rank<4;++rank){char name[64]{};const auto n=snprintf(name,sizeof name,"same-prefix-logical-leaf-%u-0",rank+2);CHECK(n>0&&fold.name(rank).size==unsigned(n)&&!memcmp(fold.name(rank).data,name,size_t(n)));
    for(unsigned c=0;c<data.sites;++c){uint8_t mask{};CHECK(fold.mask(rank,c+1,mask,err)&&mask==data.masks[rank][c]);}}
  uint64_t count{},representative[8]{},weight[8]{},mapping[8]{};for(unsigned c=0;c<data.sites;++c){uint64_t id=none;for(uint64_t group=0;group<count;++group){bool same=data.reference[c]==data.reference[representative[group]];for(unsigned leaf=0;leaf<4;++leaf)same=same&&data.masks[leaf][c]==data.masks[leaf][representative[group]];if(same){id=group;break;}}if(id==none){id=count++;representative[id]=c;}++weight[id];mapping[c]=id;}
  CHECK(fold.observations().class_count()==count);for(uint64_t id=0;id<count;++id){const auto* cls=fold.observations().class_info(id);CHECK(cls&&cls->representative_site==representative[id]+1&&cls->weight==weight[id]&&cls->reference==data.reference[representative[id]]);}for(unsigned c=0;c<data.sites;++c)CHECK(fold.observations().site_class(c+1)==mapping[c]);
}
void comb(const rs_fold& fold,const unsigned (&order)[4]){
  uint64_t current=fold.root(),prefix=15;
  for(unsigned n=4;n>1;--n){const auto* node=fold.node(current);CHECK(node&&node->partition_count==1&&ft::members(fold,current)==prefix);const auto* part=fold.partition(node->partitions_begin);CHECK(part&&part->slot_count==2);
    const auto* left=fold.slot(part->slots_begin);const auto* right=fold.slot(part->slots_begin+1);CHECK(left&&right&&left->alternative_count==1&&right->alternative_count==1);const auto child=fold.alternative(right->alternatives_begin);CHECK(ft::members(fold,child)==(uint64_t{1}<<order[n-1]));prefix^=uint64_t{1}<<order[n-1];current=fold.alternative(left->alternatives_begin);CHECK(ft::members(fold,current)==prefix);
  }CHECK(ft::members(fold,current)==(uint64_t{1}<<order[0]));
}
bool initialize_policy(rs_fold& fold,const graph& source,const load_options& options,rs_limits work,bool input,rs_fold_metrics& r,error& err){return fold.initialize(source,options,input?rs_normalization::input_order_left_comb:rs_normalization::lexical_left_comb,work,r,err);}
uint64_t cases{};
struct receipt {rs_fold_metrics preparation{};rs_score_metrics score{};uint64_t peak{};};
receipt evaluate(const authored& data,const unsigned (&order)[4],bool input,bool variant=false){
  ++cases;memory_budget source_memory{16*mib},variant_memory{16*mib},owner{32*mib};receipt out{};
  {graph source{},reordered{};error err{};CHECK(source_graph(source,{.memory=&source_memory},err,data,order));const graph* selected=&source;
    if(variant){constexpr uint64_t remap[]{4,2,5,0,3,1};CHECK(ft::copied_variant(source,reordered,{.memory=&variant_memory,.storage=storage_backend::cdra},err,remap,true,2));selected=&reordered;}
    rs_fold fold{};CHECK(initialize_policy(fold,*selected,{.memory=&owner,.force_hash_collisions=true},{},input,out.preparation,err)&&out.preparation.prepared&&out.preparation.status==rs_status::ready&&out.preparation.normalization==(input?rs_normalization::input_order_left_comb:rs_normalization::lexical_left_comb));
    if(!input)CHECK(!out.preparation.input_order_nodes&&!out.preparation.input_order_children&&!out.preparation.input_order_names);else CHECK(out.preparation.input_order_nodes==1&&out.preparation.input_order_children==4&&!out.preparation.input_order_names);
    out.peak=owner.peak();names_masks(fold,data);comb(fold,input?order:lexical);CHECK(fold.score({},out.score,err)&&out.score.completed&&out.score.status==rs_status::complete&&out.score.resolution==(input?rs_resolution::fixed_binary:rs_resolution::canonical_left_comb));const auto exact=direct(data,input?order:lexical);CHECK(out.score.score==exact.total&&out.score.ua_score==exact.ua&&out.preparation.classes==out.score.classes&&out.preparation.logical_leaves==4&&out.preparation.auxiliary_nodes==2);
    if(variant)CHECK(out.preparation.contracted_unaries>=2);
  }CHECK(!source_memory.current()&&!variant_memory.current()&&!owner.current()&&!owner.scratch_current());return out;
}
void handcomputed_and_permuted(){stage="input children versus full-name ranks";authored data{};
  CHECK(direct(data,lexical).total==4&&direct(data,lexical).ua==1&&direct(data,interleaved).total==6&&!direct(data,interleaved).ua);
  const auto old=evaluate(data,interleaved,false),ordered=evaluate(data,interleaved,true);CHECK(old.score.score==4&&old.score.ua_score==1&&ordered.score.score==6&&!ordered.score.ua_score&&old.score.classes==2&&ordered.score.classes==2);
  const unsigned (*orders[])[4]{&lexical,&interleaved,&alternate};for(const auto* order:orders){const auto a=evaluate(data,*order,false),b=evaluate(data,*order,true),c=evaluate(data,*order,true,true);CHECK(a.score.score==4&&a.score.ua_score==1&&b.score.score==c.score.score&&b.score.ua_score==c.score.ua_score);}
  printf("input_order handcomputed lexical_total=%llu lexical_ua=%llu input_total=%llu input_ua=%llu classes=%llu sites=%llu\n",static_cast<unsigned long long>(old.score.score),static_cast<unsigned long long>(old.score.ua_score),static_cast<unsigned long long>(ordered.score.score),static_cast<unsigned long long>(ordered.score.ua_score),static_cast<unsigned long long>(ordered.score.classes),static_cast<unsigned long long>(ordered.score.sites));
}
void all_masks_reference_weights(){stage="all15 masks and reference-aware weighted columns";for(unsigned ref=0;ref<4;++ref)for(unsigned mask=1;mask<=15;++mask){authored data{};data.reference[0]=data.reference[1]=uint8_t(ref);data.reference[2]=uint8_t((ref+1)%4);for(unsigned leaf=0;leaf<4;++leaf){const auto value=uint8_t(leaf==0?mask:leaf==1?15:leaf==2?3:4);data.masks[leaf][0]=data.masks[leaf][1]=data.masks[leaf][2]=value;}const auto a=evaluate(data,interleaved,false),b=evaluate(data,interleaved,true);CHECK(a.score.classes==2&&b.score.classes==2);}}
void work_and_bytes(){stage="adapter versus normalization work and exact allocation fences";authored data{};memory_budget source_memory{16*mib};
  {graph source{};error err{};CHECK(source_graph(source,{.memory=&source_memory},err,data,interleaved));
    for(unsigned policy=0;policy<2;++policy){const auto full=evaluate(data,interleaved,policy!=0);CHECK(full.preparation.work>full.preparation.observations.work&&full.peak);
      for(unsigned mode=0;mode<5;++mode){const auto bytes=mode==4?full.peak-1:full.peak;const auto work=mode==0?full.preparation.work:mode==1?uint64_t{0}:mode==2?full.preparation.observations.work:mode==3?full.preparation.work-1:full.preparation.work;memory_budget memory{bytes};
        {rs_fold fold{};rs_fold_metrics r{};const bool ok=initialize_policy(fold,source,{.memory=&memory,.force_hash_collisions=true},{work},policy!=0,r,err);
          if(!mode)CHECK(ok&&fold.usable()&&r.prepared&&r.work==full.preparation.work);
          else {CHECK(!ok&&!fold.usable()&&!r.prepared&&r.status==rs_status::incomplete&&err.code==errc::resource_limit&&r.work<=work);if(mode==2)CHECK(r.observations.prepared&&!r.prepared);}}
        CHECK(!memory.current()&&!memory.scratch_current());
      }
    }
  }CHECK(!source_memory.current());
}
void compatible_normalized_forms(){stage="normalization provenance does not split objective compatibility";authored data{};memory_budget source_memory{16*mib},a_memory{16*mib},b_memory{16*mib},c_memory{16*mib},union_memory{16*mib},output{16*mib},query{16*mib};
  {graph source{};error err{};CHECK(source_graph(source,{.memory=&source_memory},err,data,interleaved));rs_fold a{},b{},c{},u{},winner{};rs_fold_metrics am{},bm{},cm{};
    CHECK(a.initialize(source,{.memory=&a_memory},{},am,err)&&initialize_policy(b,source,{.memory=&b_memory},{},false,bm,err)&&initialize_policy(c,source,{.memory=&c_memory},{},true,cm,err));CHECK(ft::same(a,b)&&!ft::same(a,c)&&am.normalization==rs_normalization::lexical_left_comb);
    rs_compat_metrics compatibility{};CHECK(a.compatible_with(c,query,{},compatibility,err)&&compatibility.completed&&compatibility.compatible&&compatibility.reason==rs_compatibility::compatible&&!query.current());rs_union_metrics joined{};CHECK(u.union_from(a,c,{.memory=&union_memory},query,{},joined,err)&&joined.prepared&&joined.root_partitions==2&&!query.current()&&u.metrics().normalization==rs_normalization::explicit_binary);
    rs_joint_limits limits{};limits.reduce_profiles=false;limits.reduce_dominated=false;limits.branch_and_bound=false;limits.response_cache_cells=0;rs_joint_metrics result{};CHECK(winner.optimize_root_from(u,{.memory=&output},query,limits,result,err)&&result.completed&&result.verified&&result.derivations==2&&result.derivations_scored==2&&result.selected_derivation==0&&result.score==4&&result.ua_score==1&&winner.metrics().normalization==rs_normalization::explicit_binary&&result.verification.resolution==rs_resolution::fixed_binary);names_masks(winner,data);
    const rs_normalization invalids[]{rs_normalization::explicit_binary,static_cast<rs_normalization>(255)};for(const auto invalid:invalids){memory_budget denied_memory{16*mib};{rs_fold denied{};rs_fold_metrics report{};CHECK(!denied.initialize(source,{.memory=&denied_memory},invalid,{},report,err)&&!denied.usable()&&!report.prepared&&report.status==rs_status::unsupported&&err.code==errc::unsupported);}CHECK(!denied_memory.current());}
  }CHECK(!source_memory.current()&&!a_memory.current()&&!b_memory.current()&&!c_memory.current()&&!union_memory.current()&&!output.current()&&!query.current());
}
void condensed_input_names(){stage="condensed terminal names preserve their supplied order";memory_budget source_memory{16*mib},a_memory{16*mib},b_memory{16*mib};
  {tt::specification spec{};spec.nodes=5;spec.sites=3;spec.names[2]=2;spec.parent[4]=1;spec.reference[1]=2;spec.reference[2]=1;for(unsigned c=0;c<3;++c){spec.overrides[2][c]=3;spec.overrides[3][c]=4;spec.overrides[4][c]=15;}graph source{};error err{};CHECK(tt::fixture(source,{.memory=&source_memory},err,spec));const auto first=source.samples[0];source.samples[0]=source.samples[1];source.samples[1]=first;source.nodes[2].compat_sample=source.samples[0];CHECK(validate_semantics(source,{.memory=&source_memory},err));
    rs_fold a{},b{};rs_fold_metrics am{},bm{};CHECK(initialize_policy(a,source,{.memory=&a_memory},{},false,am,err)&&initialize_policy(b,source,{.memory=&b_memory},{},true,bm,err));constexpr unsigned order[]{1,0,2,3};comb(a,lexical);comb(b,order);CHECK(am.condensed_stars==1&&bm.condensed_stars==1&&bm.input_order_nodes==1&&bm.input_order_children==3&&bm.input_order_names==2&&!am.input_order_nodes&&!am.input_order_children&&!am.input_order_names);
    authored data{};for(unsigned c=0;c<3;++c){data.reference[c]=spec.reference[c];data.masks[0][c]=data.masks[1][c]=3;data.masks[2][c]=4;data.masks[3][c]=15;}rs_score_metrics as{},bs{};CHECK(a.score({},as,err)&&b.score({},bs,err));const auto exact=direct(data,order);CHECK(as.score==exact.total&&bs.score==exact.total&&as.ua_score==exact.ua&&bs.ua_score==exact.ua);for(unsigned rank=0;rank<4;++rank){CHECK(ft::text_equal(a.name(rank),b.name(rank)));for(unsigned c=0;c<3;++c){uint8_t mask{};CHECK(b.mask(rank,c+1,mask,err)&&mask==data.masks[rank][c]);}}
  }CHECK(!source_memory.current()&&!a_memory.current()&&!b_memory.current());
}
void retired_checkpoint(){stage="input-order owned checkpoint after source retirement";authored data{};memory_budget source_memory{16*mib},owner{32*mib},query{16*mib},writer{65552},reload_graph{16*mib},reload_fold{16*mib};char path[]="/tmp/ogi-input-comb-XXXXXX";const auto fd=mkstemp(path);CHECK(fd>=0&&!close(fd)&&!unlink(path));
  {buffer<uint8_t> saved{owner};error err{};CHECK(saved.resize(37,err));const auto baseline=owner.current();{rs_fold survivor{};{graph source{};CHECK(source_graph(source,{.memory=&source_memory},err,data,interleaved));rs_fold_metrics built{};CHECK(initialize_policy(survivor,source,{.memory=&owner},{},true,built,err));}CHECK(!source_memory.current());names_masks(survivor,data);comb(survivor,interleaved);rs_score_metrics score{};CHECK(survivor.score({},score,err,&query)&&score.completed&&score.score==6&&!score.ua_score&&!query.current());
      ogi::stop_source stop{};CHECK(stop.request_stop());rs_checkpoint_limits denied{};denied.cancellation=stop.get_token();rs_checkpoint_metrics cancelled{};CHECK(!survivor.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},denied,cancelled,err)&&cancelled.cancelled&&!cancelled.completed&&!cancelled.published&&access(path,F_OK)!=0&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());
      rs_checkpoint_metrics cp{};CHECK(survivor.checkpoint_native(path,{&writer,&reload_graph,&reload_fold,&query},{},cp,err)&&cp.completed&&cp.verified&&cp.published&&cp.normalization==rs_normalization::input_order_left_comb&&cp.reload_normalization==rs_normalization::input_order_left_comb&&cp.source_score.resolution==rs_resolution::fixed_binary&&cp.reload_score.resolution==rs_resolution::fixed_binary&&cp.source_score.score==6&&!cp.source_score.ua_score&&cp.reload_score.score==6&&!cp.reload_score.ua_score&&cp.compatibility.compatible&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!query.current());CHECK(survivor.score({},score,err,&query)&&score.score==6&&!score.ua_score);
    }CHECK(owner.current()==baseline&&!owner.scratch_current());}CHECK(!owner.current()&&!source_memory.current()&&!query.current()&&!writer.current()&&!reload_graph.current()&&!reload_fold.current()&&!unlink(path));
}
}
int main(){handcomputed_and_permuted();all_masks_reference_weights();work_and_bytes();compatible_normalized_forms();condensed_input_names();retired_checkpoint();printf("RS input-order fold: %llu independently enumerated comb objectives; full-name ranks, masks, provenance, retired checkpoint and resource fences hold\n",static_cast<unsigned long long>(cases));}
