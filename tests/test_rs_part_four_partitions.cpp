#include "rs_part_four_partitions_fixture.hpp"
#include <ogi_phylo/rs_part_family.hpp>

using namespace ogi_phylo;
namespace {
namespace f=rs_part_four_partitions_test;
constexpr uint64_t mib=uint64_t{1}<<20,none=__UINT64_MAX__;
const char* stage="setup";
[[noreturn]] void failed(const char* text,int line){fprintf(stderr,"four partition family:%d %s stage=%s\n",line,text,stage);abort();}
#define CHECK(x) do{if(!(x))failed(#x,__LINE__);}while(false)
void initialize(rs_fold& fold,memory_budget& memory,const f::tree& tree,const f::data& d,bool wire=false){
  memory_budget raw{16*mib};graph g{};error e{};rs_fold_metrics r{};
  CHECK(f::fixture(g,{.memory=&raw},e,tree,d,wire)&&fold.initialize(g,{.memory=&memory,.force_hash_collisions=true},rs_normalization::input_order_left_comb,{},r,e));
}
uint64_t members(const rs_fold& fold,uint64_t id){auto c=fold.begin_clade(id);uint64_t leaf{},bits{};while(fold.next_clade(c,leaf)){CHECK(leaf<8);bits|=uint64_t{1}<<leaf;}return bits;}
void topology(const rs_fold& fold,uint64_t id,const f::tree& tree,int expected){
  const auto* n=fold.node(id);const auto& want=tree.nodes[unsigned(expected)];CHECK(n&&members(fold,id)==f::members(tree,expected));
  if(want.leaf>=0){CHECK(n->logical_leaf==unsigned(want.leaf)&&!n->partition_count);return;}
  CHECK(n->partition_count==1);const auto* p=fold.partition(n->partitions_begin);CHECK(p&&p->slot_count==2);
  for(unsigned side=0;side<2;++side){const auto* s=fold.slot(p->slots_begin+side);CHECK(s&&s->alternative_count==1);topology(fold,fold.alternative(s->alternatives_begin),tree,side?want.right:want.left);}
}
void observations(const rs_fold& fold,const f::data& d,const f::truth& t){
  error e{};CHECK(fold.observations().leaf_count()==8&&fold.observations().site_count()==d.sites&&fold.observations().class_count()==t.classes.count);
  const auto identity=fold.observations().reference_identity();CHECK(identity.size==strlen(d.identity)&&!memcmp(identity.data,d.identity,identity.size));
  for(unsigned leaf=0;leaf<8;++leaf){char name[64]{};const auto n=snprintf(name,sizeof name,"family-complete-original-leaf-%c",'a'+int(leaf));const auto actual=fold.name(leaf);CHECK(n>0&&actual.size==unsigned(n)&&!memcmp(actual.data,name,size_t(n)));
    for(unsigned site=0;site<d.sites;++site){uint8_t mask{};CHECK(fold.mask(leaf,site+1,mask,e)&&mask==d.masks[leaf][site]&&fold.observations().site_class(site+1)==t.classes.site_class[site]);}}
  for(unsigned c=0;c<t.classes.count;++c){const auto* row=fold.observations().class_info(c);CHECK(row&&row->representative_site==t.classes.representative[c]+1&&row->weight==t.classes.weight[c]&&row->reference==d.reference[t.classes.representative[c]]);}
}
void inventory(const rs_part_family& family,const rs_part_family_metrics& r,const f::truth& t){
  error e{};CHECK(r.prepared&&r.seed_verified&&r.sources_checked==3&&r.pinned_sources==4&&r.partition_count==4&&r.derivations==4&&r.seed_score==t.values[0].total&&r.seed_ua_score==t.values[0].ua);
  for(unsigned p=0;p<4;++p){rs_part_partition_metrics row{};CHECK(family.inspect_partition(p,row,e)&&row.slot_leaves[0]==2&&row.slot_leaves[1]==4&&row.slot_options[0]==1&&row.slot_options[1]==1&&row.derivation_offset==p&&row.derivations==1);if(!p)CHECK(row.slot_leaves[0]==r.slot_leaves[0]&&row.slot_leaves[1]==r.slot_leaves[1]&&row.slot_options[0]==r.slot_options[0]&&row.slot_options[1]==r.slot_options[1]);
    const auto tree=f::display(t.order[p]);for(unsigned side=0;side<2;++side){rs_part_option_view option{};CHECK(family.inspect_option(p,side,0,option,e)&&option.source&&members(*option.source,option.node)==f::members(tree,side?tree.nodes[12].right:tree.nodes[12].left));}}
  rs_part_partition_metrics row{};rs_part_option_view option{};CHECK(!family.inspect_partition(4,row,e)&&!family.inspect_option(3,0,1,option,e));
}
void withdrawn(const rs_part_joint_metrics& r){CHECK(!r.completed&&!r.optimal&&!r.verified&&!r.score&&!r.ua_score&&!r.baseline_total&&r.selected_derivation==none&&r.selected_partition==none&&!r.selected_identity&&!r.improved&&!r.identity_verification.completed&&!r.final_display.completed&&!r.final_display.materialized&&!r.final_display.verified&&!r.final_display.score&&!r.final_display.ua_score);}
struct outcome {bool ok{};uint64_t query_peak{},output_peak{};rs_part_joint_metrics r{};};
outcome optimize(const rs_part_family& family,const rs_fold& carrier,const f::data& d,const f::truth& t,rs_part_joint_limits limits,uint64_t query_bytes=16*mib,uint64_t output_bytes=16*mib){
  memory_budget query{query_bytes},output{output_bytes};outcome out{};
  {buffer<uint8_t> sq{query},so{output};error e{};CHECK(sq.resize(11,e)&&so.resize(37,e));const auto qb=query.current(),ob=output.current();
    {rs_fold result{};out.ok=family.optimize(result,{.memory=&output},query,limits,out.r,e);out.query_peak=query.peak();out.output_peak=output.peak();const auto& r=out.r;
      CHECK(query.current()==qb&&!query.scratch_current()&&r.work<=limits.kernel.work.max_work&&family.usable());
      if(out.ok){const auto selected=t.selected;CHECK(e.code==errc::none&&r.completed&&r.optimal&&r.verified&&r.partition_count==4&&r.derivations==4&&r.selected_partition==selected&&r.selected_derivation==selected&&!r.selected_partition_derivation&&!r.choices[0]&&!r.choices[1]&&r.score==t.values[selected].total&&r.ua_score==t.values[selected].ua&&r.baseline_total==t.values[0].total&&r.selected_identity==(selected==0)&&r.improved==(r.score<r.baseline_total)&&r.candidates_scored+r.covered_derivations==4&&r.identity_verifications==1&&r.identity_verification.completed&&r.identity_verification.score==t.values[0].total&&r.identity_verification.ua_score==t.values[0].ua&&r.incumbents_verified==r.provisional_gains&&r.temporary_restorations==r.incumbents_verified&&r.output_baseline_bytes==ob);
        CHECK(r.final_display.partition==selected&&r.final_display.derivation==selected&&!r.final_display.partition_derivation&&r.final_display.verified&&r.final_display.verification.completed&&r.final_display.verification.score==r.score&&r.final_display.verification.ua_score==r.ua_score&& &result.observations()==&carrier.observations());
        topology(result,result.root(),f::display(t.order[selected]),14);observations(result,d,t);
      }else{CHECK(e.code==errc::resource_limit&&r.status==rs_status::incomplete&&!result.usable()&&output.current()==ob);withdrawn(r);}}
    CHECK(query.current()==qb&&output.current()==ob);}
  CHECK(!query.current()&&!output.current());return out;
}
struct preparation {bool ok{};uint64_t family_peak{},query_peak{},work{};};
preparation prepare(const rs_fold& carrier,const rs_fold* const* donors,const f::truth& t,rs_part_family_limits limits={},uint64_t family_bytes=16*mib,uint64_t query_bytes=16*mib){
  memory_budget family_memory{family_bytes},query{query_bytes};preparation out{};uint64_t references[4]{carrier.reference_count(),donors[0]->reference_count(),donors[1]->reference_count(),donors[2]->reference_count()};
  {buffer<uint8_t> sf{family_memory},sq{query};error e{};CHECK(sf.resize(19,e)&&sq.resize(11,e));const auto fb=family_memory.current(),qb=query.current();
    {rs_part_family family{};rs_part_family_metrics r{};out.ok=family.initialize_partitioned(carrier,12,donors,3,family_memory,query,limits,r,e);out.family_peak=family_memory.peak();out.query_peak=query.peak();out.work=r.work;
      CHECK(query.current()==qb&&!query.scratch_current()&&r.work<=limits.kernel.work.max_work);if(out.ok)inventory(family,r,t);else CHECK(!family.usable()&&!r.prepared&&r.status==rs_status::incomplete&&e.code==errc::resource_limit);}
    CHECK(family_memory.current()==fb&&query.current()==qb&&carrier.reference_count()==references[0]);for(unsigned k=0;k<3;++k)CHECK(donors[k]->reference_count()==references[k+1]);}
  CHECK(!family_memory.current()&&!query.current());return out;
}
void matrix(){
  const auto d=f::observations();memory_budget source_memory{64*mib},family_memory{16*mib},query{16*mib};
  {rs_fold carrier{},a{},b{},c{};initialize(carrier,source_memory,f::display(0),d,true);initialize(a,source_memory,f::display(1,true),d);initialize(b,source_memory,f::display(2,true),d,true);initialize(c,source_memory,f::display(3,true),d);const rs_fold* all[]{&carrier,&a,&b,&c};
    for(unsigned permutation=0;permutation<6;++permutation){stage="four literal displays / all donor permutations";const auto t=f::enumerate(d,permutation);const rs_fold* donors[]{all[t.order[1]],all[t.order[2]],all[t.order[3]]};rs_part_family family{};rs_part_family_metrics r{};error e{};CHECK(family.initialize_partitioned(carrier,12,donors,3,family_memory,query,{},r,e));inventory(family,r,t);const auto retained=family_memory.current();
      for(unsigned p=0;p<4;++p){rs_part_display_metrics score{},made{};CHECK(family.score_display(p,0,0,query,{},score,e)&&score.completed&&score.derivation==p&&score.partition==p&&!score.partition_derivation&&score.contextual_total==t.values[p].total&&!query.current());memory_budget output{16*mib};{rs_fold tree{};CHECK(family.materialize_display(p,0,0,tree,{.memory=&output},query,{},made,e)&&made.verified&&made.score==t.values[p].total&&made.ua_score==t.values[p].ua);topology(tree,tree.root(),f::display(t.order[p]),14);observations(tree,d,t);}CHECK(!output.current());}
      const unsigned widths[]{1,4,6};for(unsigned mode=0;mode<4;++mode)for(unsigned width:widths){stage="OFF BnB cached early exact ordinals / partition cache reset";rs_part_joint_limits limits{};limits.bnb=mode>0;limits.cache_right=mode>1;limits.bound_early_cut=mode>2;limits.kernel.tile_classes=width;const auto out=optimize(family,carrier,d,t,limits);CHECK(out.ok);const auto expected=f::predict(t,width,mode>0,mode>2);const auto& q=out.r;CHECK(q.partition_branches==4&&q.left_branches==(mode?3u:4u)&&q.right_branches==q.candidates_scored-1&&q.candidates_scored==expected.scored&&q.covered_derivations==expected.covered&&q.pruned_prefixes==expected.pruned&&q.provisional_gains==expected.gains&&q.bounds==(mode?3u:0u));
        if(mode>1)CHECK(q.cache_prepared&&q.right_cache_partitions_prepared==3&&q.right_topologies_prepared==3&&q.right_cache_options_completed==3&&q.right_cache_rows==t.classes.count&&q.right_cache_payload_bytes==32*t.classes.count&&q.right_cache_response_updates==12*t.classes.count);
        if(mode==3)CHECK(q.bound_class_cells==expected.cells&&q.bound_tiles==expected.tiles&&q.bound_checks==expected.checks&&q.bound_early_cuts==expected.early&&q.bound_skipped_classes==expected.skipped&&q.bound_skipped_tiles==expected.skipped_tiles&&!q.bound_tail_lower_bound&&q.right_cache_lookups==4*expected.cells);
        CHECK(family_memory.current()==retained&&!query.current());
        if(!permutation&&mode==3&&width==1){stage="exact query work bytes classes cancellation withdrawal";auto cap=limits;cap.kernel.work.max_work=q.work;CHECK(optimize(family,carrier,d,t,cap).ok);--cap.kernel.work.max_work;CHECK(!optimize(family,carrier,d,t,cap).ok);CHECK(optimize(family,carrier,d,t,limits,out.query_peak,out.output_peak).ok);CHECK(!optimize(family,carrier,d,t,limits,out.query_peak-1).ok&&!optimize(family,carrier,d,t,limits,16*mib,out.output_peak-1).ok);cap=limits;cap.kernel.max_classes=t.classes.count-1;CHECK(!optimize(family,carrier,d,t,cap).ok);ogi::stop_source stop{};CHECK(stop.request_stop());cap=limits;cap.kernel.cancellation=stop.get_token();CHECK(!optimize(family,carrier,d,t,cap).ok);}
      }
      if(!permutation){stage="exact preparation work bytes and physical source ceiling";const auto measured=prepare(carrier,donors,t);CHECK(measured.ok);rs_part_family_limits exact{};exact.max_sources=3;exact.max_options=1;exact.max_derivations=4;exact.kernel.work.max_work=measured.work;CHECK(prepare(carrier,donors,t,exact,measured.family_peak,measured.query_peak).ok);--exact.kernel.work.max_work;CHECK(!prepare(carrier,donors,t,exact).ok);CHECK(!prepare(carrier,donors,t,{},measured.family_peak-1).ok&&!prepare(carrier,donors,t,{},16*mib,measured.query_peak-1).ok);
        for(unsigned cap=0;cap<3;++cap){rs_part_family_limits l{};if(!cap)l.max_sources=2;if(cap==1)l.max_derivations=3;if(cap==2)l.kernel.max_classes=t.classes.count-1;CHECK(!prepare(carrier,donors,t,l).ok);}
        rs_part_family strict{};rs_part_family_metrics denied{};CHECK(!strict.initialize(carrier,12,donors,3,family_memory,query,{},denied,e)&&!strict.usable());
        const auto before_four=family_memory.current();{
          const rs_fold* four[]{&a,&b,&c,&a};rs_part_family admitted{};rs_part_family_metrics extra{};
          CHECK(admitted.initialize_partitioned(carrier,12,four,4,family_memory,query,{},extra,e)&&admitted.usable()&&extra.prepared&&extra.seed_verified&&extra.sources_checked==4&&extra.pinned_sources==4&&extra.partition_count==4&&extra.derivations==4&&extra.seed_score==t.values[0].total&&extra.seed_ua_score==t.values[0].ua);
          for(unsigned p=0;p<4;++p){rs_part_partition_metrics row{};rs_part_display_metrics scored{},made{};
            CHECK(admitted.inspect_partition(p,row,e)&&row.slot_leaves[0]==2&&row.slot_leaves[1]==4&&row.slot_options[0]==1&&row.slot_options[1]==1&&row.derivation_offset==p&&row.derivations==1);
            CHECK(admitted.score_display(p,0,0,query,{},scored,e)&&scored.completed&&scored.derivation==p&&scored.partition==p&&!scored.partition_derivation&&scored.contextual_total==t.values[p].total&&!query.current());
            memory_budget output{16*mib};{rs_fold tree{};CHECK(admitted.materialize_display(p,0,0,tree,{.memory=&output},query,{},made,e)&&made.verified&&made.score==t.values[p].total&&made.ua_score==t.values[p].ua);topology(tree,tree.root(),f::display(t.order[p]),14);observations(tree,d,t);}CHECK(!output.current());
          }
        }CHECK(family_memory.current()==before_four&&!query.current());
      }
    }
  }CHECK(!source_memory.current()&&!family_memory.current()&&!query.current());
}
void first_total_ties(){
  stage="duplicate third donor / first TOTAL tie retains original UA";
  namespace old=rs_part_partitions_test;
  const auto d=old::ua_tie();
  const auto identity=old::exhaustive(old::display(0,0,0),d);
  CHECK(identity.total==3&&identity.ua==1);
  for(unsigned left=0;left<2;++left)for(unsigned right=0;right<2;++right){const auto value=old::exhaustive(old::display(1,left,right),d);CHECK(value.total==3);if(!left||!right)CHECK(value.ua==0);}
  memory_budget sources{64*mib},family_memory{16*mib},query{16*mib},output{16*mib};
  {rs_fold carrier{},a{},b{};initialize(carrier,sources,old::display(0,0,0),d);initialize(a,sources,old::display(1,0,0,true),d);initialize(b,sources,old::display(1,1,1,true),d);const rs_fold* donors[]{&a,&b,&a};rs_part_family family{};rs_part_family_metrics built{};error e{};
    CHECK(family.initialize_partitioned(carrier,12,donors,3,family_memory,query,{},built,e)&&built.sources_checked==3&&built.pinned_sources==3&&built.partition_count==2&&built.derivations==5);rs_part_partition_metrics alternate{};CHECK(family.inspect_partition(1,alternate,e)&&alternate.slot_options[0]==2&&alternate.slot_options[1]==2&&alternate.derivation_offset==1&&alternate.derivations==4);
    for(unsigned mode=0;mode<4;++mode){rs_part_joint_limits limits{};limits.bnb=mode>0;limits.cache_right=mode>1;limits.bound_early_cut=mode>2;limits.kernel.tile_classes=1;
      {rs_fold result{};rs_part_joint_metrics r{};CHECK(family.optimize(result,{.memory=&output},query,limits,r,e)&&r.completed&&r.verified&&r.selected_identity&&!r.selected_partition&&!r.selected_derivation&&!r.selected_partition_derivation&&r.score==identity.total&&r.ua_score==identity.ua&&!r.improved&&!r.provisional_gains&&r.candidates_scored+r.covered_derivations==5);topology(result,result.root(),old::display(0,0,0),14);}
      CHECK(!query.current()&&!output.current());}
  }CHECK(!sources.current()&&!family_memory.current()&&!query.current()&&!output.current());
}
void retirement(){
  stage="native family survives every source wrapper; output survives family";
  const auto d=f::observations();const auto t=f::enumerate(d);
  memory_budget sources{64*mib},family_memory{16*mib},query{16*mib},output{16*mib};
  {rs_fold result{};
    {rs_part_family family{};
      {rs_fold carrier{},a{},b{},c{};initialize(carrier,sources,f::display(0),d);initialize(a,sources,f::display(1,true),d);initialize(b,sources,f::display(2,true),d);initialize(c,sources,f::display(3,true),d);const rs_fold* donors[]{&a,&b,&c};rs_part_family_metrics built{};error e{};CHECK(family.initialize_partitioned(carrier,12,donors,3,family_memory,query,{},built,e));inventory(family,built,t);}
      CHECK(sources.current()&&family.usable());rs_part_joint_limits limits{};limits.bnb=limits.cache_right=limits.bound_early_cut=true;rs_part_joint_metrics r{};error e{};CHECK(family.optimize(result,{.memory=&output},query,limits,r,e)&&r.verified&&r.score==t.values[t.selected].total&&r.ua_score==t.values[t.selected].ua&&r.selected_derivation==t.selected);
    }
    CHECK(!family_memory.current()&&!query.current()&&result.usable());topology(result,result.root(),f::display(t.order[t.selected]),14);observations(result,d,t);rs_score_metrics score{};error e{};CHECK(result.score({},score,e)&&score.completed&&score.score==t.values[t.selected].total&&score.ua_score==t.values[t.selected].ua);
  }CHECK(!sources.current()&&!family_memory.current()&&!query.current()&&!output.current());
}
}
int main(){matrix();first_total_ties();retirement();puts("three donors: four literal ordered partitions, six orders, complete independent state assignments and exact resource withdrawal");}
