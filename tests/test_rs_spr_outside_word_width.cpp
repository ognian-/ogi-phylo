// Independent App336 original: frozen behavior, public APIs and held fixtures.
#include <errno.h>
#include <stdlib.h>
#include "rs_spr_batch_fixture.hpp"
#include <ogi_phylo/rs_spr.hpp>
#include "../src/rs_attached_minimum.hpp"

namespace {
struct fault_state {
  ogi_phylo::rs_spr_metrics* report{};
  ogi::stop_source* stop{};
  size_t inside{},init{},selected{},alternate{};
  unsigned mode{},selected_attempts{},alternate_attempts{};
} injection;
}
extern "C" void* __real_malloc(size_t);
extern "C" void* __wrap_malloc(size_t bytes){
  auto& f=injection;
  if(f.mode&&f.report&&f.report->seed_verified&&
     f.report->frozen_cache_bytes==f.inside&&f.report->frozen_cache_init_work==f.init&&
     (bytes==f.selected||bytes==f.alternate)){
    if(bytes==f.selected)++f.selected_attempts;else ++f.alternate_attempts;
    if(bytes==f.selected&&f.selected_attempts==1){
      if(f.mode==1){errno=ENOMEM;return nullptr;}
      if(f.mode==2&&f.stop)(void)f.stop->request_stop();
    }
  }
  return __real_malloc(bytes);
}

namespace {
using namespace ogi_phylo;
namespace oracle=rs_spr_batch_test;
namespace fixture=rs_context_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__,prefix_work=5000000;
const char* stage="start";
unsigned complete_cases{},incomplete_cases{},init_edges{},fault_cases{},scalar_cases{};
[[noreturn]] void failed(const char* text,int line){
  fprintf(stderr,"outside word width:%d %s stage=%s\n",line,text,stage);abort();
}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)

void scalar_boundaries(){
  using match=rs_joint_detail::packed_response_match;
  struct row{uint16_t word;uint64_t minimum;uint8_t mask;match expected;};
  const row rows[]{{65535,4095,15,match::matched},{65535,4096,15,match::different},
                   {65520,none,255,match::invalid_cached_response}};
  for(const auto& r:rows){
    const auto wide=uint64_t(r.word),low=wide%16,minimum=wide/16;
    const auto expected=!low?match::invalid_cached_response:
      minimum==r.minimum&&low==r.mask?match::matched:match::different;
    CHECK(expected==r.expected&&rs_joint_detail::compare_packed_response(wide,r.minimum,r.mask)==expected);
    ++scalar_cases;
  }
  CHECK(uint64_t{4095}*16+15==65535&&uint64_t{4096}*16>65535);
}

fixture::domain tiny_data(){
  fixture::domain out{};out.sites=7;
  const uint8_t masks[4][4]{{1,2,1,2},{3,1,2,15},{15,15,3,3},{1,4,8,2}};
  const unsigned order[7]{3,2,1,1,0,0,0};const uint8_t refs[4]{1,1,2,3};
  for(unsigned site=0;site<7;++site){
    out.reference[site]=refs[order[site]];
    for(unsigned leaf=0;leaf<4;++leaf)out.masks[leaf][site]=masks[order[site]][leaf];
  }
  return out;
}
void tiny_observations(const rs_fold& fold,const fixture::domain& data){
  error err{};CHECK(fold.metrics().logical_leaves==4&&fold.observations().class_count()==4&&
                    fold.observations().site_count()==7);
  for(unsigned leaf=0;leaf<4;++leaf)for(unsigned site=0;site<7;++site){
    uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,err)&&mask==data.masks[leaf][site]);
  }
  const unsigned first[4]{1,2,3,5},weight[4]{1,1,2,3},ref[4]{3,2,1,1};
  for(unsigned i=0;i<4;++i){
    const auto c=fold.observations().site_class(first[i]);const auto* info=fold.observations().class_info(c);
    CHECK(info&&info->representative_site==first[i]&&info->weight==weight[i]&&info->reference==ref[i]);
    uint64_t count{};
    for(unsigned site=0;site<7;++site){
      bool same=data.reference[site]==data.reference[first[i]-1];
      for(unsigned leaf=0;leaf<4;++leaf)same=same&&data.masks[leaf][site]==data.masks[leaf][first[i]-1];
      if(same){++count;CHECK(fold.observations().site_class(site+1)==c);}
    }
    CHECK(count==weight[i]);
  }
}
rs_spr_metrics tiny_run(const rs_fold& source,const fixture::domain& data,
                        const oracle::optimum& expected,uint64_t bytes,bool reuse){
  memory_budget query{bytes},output{16*mib};rs_spr_metrics r{};error err{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(unsigned i=0;i<11;++i)qkeep[i]=uint8_t(41+i);
    for(unsigned i=0;i<37;++i)okeep[i]=uint8_t(101+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    {
      rs_fold winner{};rs_spr_limits limits{};limits.reuse_inside=reuse;limits.cut_batch=2;limits.tile_classes=3;
      CHECK(winner.spr_sweep_from(source,{.memory=&output},query,limits,r,err)&&err.code==errc::none);
      CHECK(r.status==rs_status::complete&&r.prepared&&r.seed_verified&&r.completed&&r.verified&&
            r.seed_score==12&&r.seed_ua_score==1&&r.score==9&&r.ua_score==1&&
            r.selected_cut==0&&r.selected_target==2&&r.cuts_completed==6&&r.moves_scored==18&&
            r.target_class_cells==72&&r.improved&&!r.plateau&&!r.no_eligible&&
            r.winner_attempts==1&&r.winner_verified==1&&r.verification.completed&&
            r.verification.score==9&&r.verification.ua_score==1&&
            r.materialized_nodes==7&&r.materialized_clade_members==oracle::clade_volume(expected.tree)&&
            r.topology_copy_bytes==oracle::topology_bytes(expected.tree));
      const bool outside=reuse&&bytes==3331;
      CHECK(r.frozen_outside_cache_word_bytes==(outside?2u:0u)&&
            r.frozen_outside_cache_bytes==(outside?100u:0u)&&r.frozen_outside_cache_ready==outside&&
            r.frozen_outside_cache_init_work==(outside?42u:0u)&&
            r.frozen_outside_node_class_cells==(outside?28u:0u)&&
            r.frozen_outside_cache_encode_work==(outside?28u:0u)&&
            r.frozen_outside_reuse_cells==(outside?25u:0u));
      if(reuse)CHECK(r.frozen_cache_bytes==100&&r.frozen_cache_ready&&r.frozen_cache_init_work==42&&
                    r.frozen_cache_encode_work==28&&r.frozen_cache_hits==4&&query.peak()==(outside?3331u:3231u));
      else CHECK(!r.frozen_cache_bytes&&!r.frozen_cache_ready&&!r.reuse_enabled);
      oracle::same_topology(winner,expected.tree);tiny_observations(winner,data);
      CHECK(&winner.observations()==&source.observations());rs_score_metrics score{};
      CHECK(winner.score({},score,err,&query)&&score.completed&&score.score==9&&score.ua_score==1&&query.current()==qb);
      ++complete_cases;
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(unsigned i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(41+i));
    for(unsigned i=0;i<37;++i)CHECK(okeep[i]==uint8_t(101+i));
  }
  CHECK(!query.current()&&!output.current());tiny_observations(source,data);return r;
}
void tiny(){
  stage="weighted ambiguity/exact two-byte fit";const auto data=tiny_data();
  const auto tree=oracle::authored_tree("(((a,b),c),d)");CHECK(tree.leaves==4&&tree.count==7);
  const auto expected=oracle::independent(tree,data);
  CHECK(expected.baseline==12&&expected.baseline_ua==1&&expected.score==9&&expected.ua==1&&
        expected.cut==0&&expected.target==2&&expected.cuts==6&&expected.moves==18);
  memory_budget owner{16*mib};
  {
    rs_fold source{};
    {memory_budget raw{16*mib};graph input{};error err{};rs_fold_metrics r{};
      CHECK(fixture::fixture(input,{.memory=&raw},err,"(((a,b),c),d)",data)&&
            source.initialize(input,{.memory=&owner},rs_normalization::input_order_left_comb,{},r,err));}
    oracle::same_topology(source,tree,true);tiny_observations(source,data);const auto baseline=owner.current();
    const auto direct=tiny_run(source,data,expected,16*mib,false);
    const auto packed=tiny_run(source,data,expected,3331,true),inside=tiny_run(source,data,expected,3330,true);
    CHECK(direct.work&&packed.work==inside.work+118&&packed.reuse_buffer_bytes==inside.reuse_buffer_bytes+100&&
          packed.reused_message_reads==inside.reused_message_reads+24&&
          packed.patched_message_reads==inside.patched_message_reads&&
          packed.reuse_plan_work==inside.reuse_plan_work&&packed.reuse_patch_work==inside.reuse_patch_work&&
          packed.reuse_copy_bytes==inside.reuse_copy_bytes&&packed.materialized_nodes==inside.materialized_nodes&&
          packed.materialized_clade_members==inside.materialized_clade_members&&
          packed.topology_copy_bytes==inside.topology_copy_bytes&&
          packed.winner_materialized_nodes==inside.winner_materialized_nodes&&
          packed.winner_topology_copy_bytes==inside.winner_topology_copy_bytes&&owner.current()==baseline);
  }
  CHECK(!owner.current());
}

struct geometry {uint64_t n{},leaves{},I{},base{},inside{},outside{},width{},fit{},hypothetical{};};
geometry storage(uint64_t n){
  geometry g{};g.n=n;g.leaves=(n+1)/2;g.I=2*n;g.width=n<=4095?2:8;
  uint64_t nc=16,ec=16,hc=16;while(nc<n)nc*=2;while(ec<n-1)ec*=2;while(n>hc/2)hc*=2;
  const auto prior=80+nc*48+ec*8+hc*8+2*n*8;
  const auto buffers=160+n*8+8+2*n*8+3*n*16+32+n*48+(n-1)*8;
  g.base=27+prior+buffers;g.inside=16+g.width*g.I;g.outside=16+g.width*g.I;
  g.fit=g.base+g.inside+g.outside;g.hypothetical=g.base+g.inside+16+2*g.I;return g;
}
bool balanced_graph(graph& out,memory_budget& memory,const geometry& g,error& err){
  const auto strings=2+5*g.leaves;
  if(!out.initialize({.nodes=g.n+1,.edges=g.n,.strings=strings,.samples=g.leaves},{.memory=&memory},err))return false;
  out.strings[0]='A';out.strings[1]='C';out.reference_sequence={0,2};
  for(uint64_t i=0;i<=g.n;++i)out.nodes[i].source_id=int64_t(i);
  for(uint64_t leaf=0;leaf<g.leaves;++leaf){
    char name[16]{};const auto n=snprintf(name,sizeof name,"w%04u",unsigned(leaf));if(n!=5)return false;
    const auto text=2+5*leaf;out.samples[leaf]={text,5};
    auto& node=out.nodes[leaf+1];node.samples_begin=leaf;node.sample_count=1;
    node.label=out.samples[leaf];node.compat_sample_present=true;node.compat_sample=out.samples[leaf];
    for(unsigned j=0;j<5;++j)out.strings[text+j]=uint8_t(name[j]);
  }
  uint64_t next=g.leaves+1,edge{};
  const auto attach=[&](uint64_t parent,uint64_t child,uint64_t slot){
    CHECK(edge<g.n);out.edges[edge]={.source_id=int64_t(edge),.parent=parent,.child=child,.clade=slot,.weight=1};++edge;
  };
  const auto build=[&](auto&& self,uint64_t first,uint64_t count)->uint64_t{
    if(count==1)return first+1;const auto left_count=count/2;
    const auto left=self(self,first,left_count),right=self(self,first+left_count,count-left_count);
    CHECK(next<=g.n);const auto id=next++;attach(id,left,0);attach(id,right,1);return id;
  };
  const auto root=build(build,0,g.leaves);attach(0,root,0);
  return root==g.n&&next==g.n+1&&edge==g.n&&finalize_graph(out,{.memory=&memory},err);
}
void large_observations(const rs_fold& source,const geometry& g){
  error err{};CHECK(source.node_count()==g.n&&source.metrics().logical_leaves==g.leaves&&
                    source.observations().class_count()==2&&source.observations().site_count()==2);
  for(uint64_t leaf=0;leaf<g.leaves;++leaf){
    char name[16]{};CHECK(snprintf(name,sizeof name,"w%04u",unsigned(leaf))==5);
    const auto actual=source.name(leaf);CHECK(actual.size==5&&!memcmp(actual.data,name,5));
    for(unsigned site=1;site<=2;++site){uint8_t mask{};CHECK(source.mask(leaf,site,mask,err)&&mask==(1u<<(site-1)));}
  }
  for(unsigned site=1;site<=2;++site){
    const auto c=source.observations().site_class(site);const auto* info=source.observations().class_info(c);
    CHECK(info&&info->representative_site==site&&info->weight==1&&info->reference==site-1);
  }
  CHECK(source.observations().site_class(1)!=source.observations().site_class(2));
  uint64_t next=g.leaves;
  const auto shape=[&](auto&& self,uint64_t first,uint64_t count)->uint64_t{
    uint64_t id=first;
    if(count>1){
      const auto left_count=count/2,left=self(self,first,left_count),right=self(self,first+left_count,count-left_count);
      id=next++;const auto* node=source.node(id);CHECK(node&&node->logical_leaf==none&&node->partition_count==1);
      const auto* part=source.partition(node->partitions_begin);CHECK(part&&part->slot_count==2);
      for(unsigned side=0;side<2;++side){const auto* slot=source.slot(part->slots_begin+side);
        CHECK(slot&&slot->alternative_count==1&&source.alternative(slot->alternatives_begin)==(side?right:left));}
    }else{const auto* node=source.node(id);CHECK(node&&node->logical_leaf==first&&!node->partition_count);}
    auto cursor=source.begin_clade(id);uint64_t leaf{},seen{};
    while(source.next_clade(cursor,leaf)){CHECK(leaf==first+seen&&seen<count);++seen;}
    CHECK(seen==count);return id;
  };
  CHECK(shape(shape,0,g.leaves)==g.n-1&&next==g.n);
}
rs_spr_metrics large_run(const rs_fold& source,const geometry& g,uint64_t bytes,uint64_t work,unsigned fault=0){
  memory_budget query{bytes},output{16*mib};rs_spr_metrics r{};error err{};ogi::stop_source stop{};
  {
    buffer<uint8_t> qkeep{query},okeep{output};CHECK(qkeep.resize(11,err)&&okeep.resize(37,err));
    for(unsigned i=0;i<11;++i)qkeep[i]=uint8_t(61+i);
    for(unsigned i=0;i<37;++i)okeep[i]=uint8_t(121+i);
    const auto qb=query.current(),ob=output.current();CHECK(qb==27&&ob==53);
    {
      rs_fold winner{};rs_spr_limits limits{};limits.reuse_inside=true;limits.cut_batch=1;
      limits.tile_classes=1;limits.work.max_work=work;
      if(fault){CHECK(g.n==4097);limits.cancellation=stop.get_token();
        injection={&r,&stop,size_t(g.inside),size_t(g.I),size_t(g.outside),size_t(16+2*g.I),fault,0,0};}
      const bool ok=winner.spr_sweep_from(source,{.memory=&output},query,limits,r,err);
      if(fault){const auto selected=injection.selected_attempts,alternate=injection.alternate_attempts;
        injection={};CHECK(selected==1&&!alternate);++fault_cases;}
      CHECK(!ok&&err.code==errc::resource_limit&&r.status==rs_status::incomplete&&!winner.usable()&&
            r.prepared&&r.seed_verified&&!r.seed_score&&!r.seed_ua_score&&
            !r.completed&&!r.verified&&!r.score&&!r.ua_score&&!r.improved&&!r.plateau&&!r.no_eligible&&
            r.selected_cut==none&&r.selected_target==none&&!r.winner_attempts&&!r.verification.completed&&
            r.work<=work&&query.peak()<=bytes&&r.cancelled==(fault==2));
      CHECK(r.nodes==g.n&&r.logical_leaves==g.leaves&&r.classes==2&&r.sites==2&&r.reuse_batch_capacity==1);
      ++incomplete_cases;
    }
    CHECK(query.current()==qb&&output.current()==ob&&!query.scratch_current());
    for(unsigned i=0;i<11;++i)CHECK(qkeep[i]==uint8_t(61+i));
    for(unsigned i=0;i<37;++i)CHECK(okeep[i]==uint8_t(121+i));
  }
  CHECK(!query.current()&&!output.current());large_observations(source,g);return r;
}
void large(uint64_t n){
  stage=n==4095?"actual narrow boundary":"actual wide boundary/failure";const auto g=storage(n);
  if(n==4095)CHECK(g.base==884891&&g.inside==16396&&g.outside==16396&&g.fit==917683);
  else CHECK(n==4097&&g.base==1147323&&g.inside==65568&&g.outside==65568&&g.fit==1278459&&g.hypothetical==1229295);
  memory_budget owner{64*mib};
  {
    rs_fold source{};
    {memory_budget raw{64*mib};graph input{};error err{};rs_fold_metrics r{};
      CHECK(balanced_graph(input,raw,g,err)&&source.initialize(input,{.memory=&owner},
            rs_normalization::input_order_left_comb,{},r,err));}
    large_observations(source,g);const auto owned=owner.current();
    const auto active=large_run(source,g,g.fit,prefix_work);
    CHECK(active.work==prefix_work&&active.frozen_cache_bytes==g.inside&&active.frozen_cache_init_work==g.I&&active.frozen_cache_ready&&
          active.frozen_cache_encode_work==g.I&&active.frozen_cache_hits>0&&
          active.frozen_outside_cache_word_bytes==g.width&&active.frozen_outside_cache_bytes==g.outside&&
          active.frozen_outside_reuse_cells>0);
    const auto edge=1+active.prepare_work+active.seed_work+g.n+g.I;CHECK(edge>1&&edge+1<prefix_work);
    for(unsigned i=0;i<3;++i){
      const auto cap=edge-1+i;const auto r=large_run(source,g,g.fit,cap);CHECK(r.work==cap&&!r.frozen_cache_ready&&
        !r.frozen_node_class_cells&&!r.frozen_outside_node_class_cells&&!r.frozen_outside_cache_encode_work&&
        !r.frozen_outside_reuse_cells&&!r.frozen_outside_cache_ready);
      CHECK(r.frozen_cache_bytes==g.inside&&r.frozen_cache_init_work==g.I-uint64_t(i==0));
      CHECK(r.frozen_outside_cache_word_bytes==(i?g.width:0)&&r.frozen_outside_cache_bytes==(i?g.outside:0)&&
            r.frozen_outside_cache_init_work==(i==2?1u:0u));++init_edges;
    }
    if(n==4097){
      const auto inside_nofit=large_run(source,g,g.base+16+2*g.I,prefix_work);
      CHECK(g.base+16+2*g.I==1163727&&inside_nofit.work==prefix_work&&
            !inside_nofit.frozen_cache_bytes&&!inside_nofit.frozen_cache_init_work&&
            !inside_nofit.frozen_cache_encode_work&&!inside_nofit.frozen_cache_hits&&!inside_nofit.frozen_cache_ready&&
            !inside_nofit.frozen_outside_cache_word_bytes&&!inside_nofit.frozen_outside_cache_bytes&&
            !inside_nofit.frozen_outside_cache_ready);
      const auto nofit=large_run(source,g,g.hypothetical,prefix_work);
      CHECK(nofit.work==prefix_work&&nofit.frozen_cache_ready&&nofit.frozen_cache_bytes==g.inside&&
            !nofit.frozen_outside_cache_word_bytes&&!nofit.frozen_outside_cache_bytes&&
            !nofit.frozen_outside_cache_init_work&&!nofit.frozen_outside_node_class_cells&&
            !nofit.frozen_outside_reuse_cells&&!nofit.frozen_outside_cache_ready);
      for(unsigned mode=1;mode<=2;++mode){
        const auto stopped=large_run(source,g,g.fit,prefix_work,mode);
        CHECK(stopped.frozen_cache_bytes==g.inside&&stopped.frozen_cache_init_work==g.I&&
              stopped.frozen_outside_cache_word_bytes==(mode==2?8u:0u)&&
              stopped.frozen_outside_cache_bytes==(mode==2?g.outside:0)&&
              !stopped.frozen_outside_cache_init_work&&!stopped.frozen_outside_node_class_cells&&
              !stopped.frozen_outside_cache_ready&&!stopped.frozen_outside_reuse_cells);
      }
    }
    CHECK(owner.current()==owned);
    printf("outside_width_prefix N=%llu width=%llu bytes=%llu WORK=%llu J=%llu incomplete=1 seed_TOTAL=0 seed_UA=0\n",
      (unsigned long long)n,(unsigned long long)active.frozen_outside_cache_word_bytes,
      (unsigned long long)active.frozen_outside_cache_bytes,(unsigned long long)active.work,
      (unsigned long long)active.frozen_outside_reuse_cells);
  }
  CHECK(!owner.current());
}
} // namespace
int main(){
  scalar_boundaries();tiny();large(4095);large(4097);
  CHECK(complete_cases==3&&incomplete_cases==12&&init_edges==6&&fault_cases==2&&scalar_cases==3);
  puts("outside_word_width complete=3 intended_incomplete=12 actual_boundary_sources=2 init_edges=6 wide_faults=2 scalar_literals=3 tiny_TOTAL=9 tiny_UA=1 fit=3331 fallback=3330 widths=0/2/8: PASS");
}
