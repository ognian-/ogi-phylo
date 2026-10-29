#pragma once
#include "rs_context_fixture.hpp"
#include "rs_envelope_fixture.hpp"

namespace rs_joint_test {
using namespace ogi_phylo;namespace ef=rs_envelope_test;namespace cf=rs_context_test;namespace uf=rs_union_test;
enum class scenario {gap,mixed,tie,ambiguous};
inline ef::configuration observations(scenario mode=scenario::gap){ef::configuration out{};
  if(mode==scenario::mixed)for(unsigned site=0;site<7;++site){out.masks[3][site]=out.masks[4][site]=2;out.masks[5][site]=1;}
  if(mode==scenario::tie)for(unsigned site=0;site<7;++site)for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=1;
  if(mode==scenario::ambiguous){out.sites=5;const uint8_t reference[]{0,1,0,2,3};for(unsigned site=0;site<5;++site){out.reference[site]=reference[site];for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=site<2?1:((site==4&&!leaf)?15:3);}}
  return out;}
inline cf::domain direct_domain(const ef::configuration& input){cf::domain out{};out.sites=input.sites;out.identity=input.topology.identity;
  for(uint64_t site=0;site<input.sites&&site<8;++site){out.reference[site]=input.reference[site];for(unsigned leaf=0;leaf<6;++leaf)out.masks[leaf][site]=input.masks[leaf][site];}return out;}
// This list preserves DERIVATIONS, including byte-identical displays. The
// current root partition order and rightmost-fastest listed product order
// define first-tie behavior. No production scoring or optimizer rows are read.
struct derivations {char trees[64][128]{};uint64_t partitions[64]{},choices[64][2]{},count{};
  bool add(const char* tree,uint64_t partition,uint64_t left,uint64_t right){if(count==64||strlen(tree)>=sizeof trees[0])return false;
    memcpy(trees[count],tree,strlen(tree)+1);partitions[count]=partition;choices[count][0]=left;choices[count][1]=right;++count;return true;}};
inline bool fixed_display(const rs_fold& fold,rs_form_ref form,char (&out)[128],error& err,unsigned depth=0){if(depth>16)return false;rs_form_view node{};if(!fold.form_view(form,node,err))return false;
  if(node.logical_leaf!=cf::none)return node.logical_leaf<6&&!node.partition_count&&snprintf(out,sizeof out,"%c",'a'+int(node.logical_leaf))==1;
  if(node.partition_count!=1)return false;rs_partition_ref p{};rs_partition_view part{};if(!fold.partition_at(form,0,p,err)||!fold.partition_view(p,part,err)||part.slot_count!=2)return false;
  char children[2][128]{};for(unsigned slot=0;slot<2;++slot){rs_slot_ref s{};rs_slot_view view{};rs_form_ref child{};
    if(!fold.slot_at(p,slot,s,err)||!fold.slot_view(s,view,err)||view.alternative_count!=1||!fold.alternative_at(s,0,child,err)||!fixed_display(fold,child,children[slot],err,depth+1))return false;}
  const auto size=snprintf(out,sizeof out,"(%s,%s)",children[0],children[1]);return size>=0&&size<int(sizeof out);}
inline bool enumerate_current(const rs_fold& fold,derivations& out,error& err){rs_form_view root{};if(!fold.form_view(fold.root_form(),root,err))return false;
  if(root.logical_leaf!=cf::none){char leaf[128]{};return fixed_display(fold,fold.root_form(),leaf,err)&&out.add(leaf,cf::none,0,0);}
  for(uint64_t pi=0;pi<root.partition_count;++pi){rs_partition_ref p{};rs_partition_view part{};if(!fold.partition_at(fold.root_form(),pi,p,err)||!fold.partition_view(p,part,err)||part.slot_count!=2)return false;
    rs_slot_ref slots[2]{};rs_slot_view views[2]{};for(unsigned slot=0;slot<2;++slot)if(!fold.slot_at(p,slot,slots[slot],err)||!fold.slot_view(slots[slot],views[slot],err))return false;
    for(uint64_t left=0;left<views[0].alternative_count;++left)for(uint64_t right=0;right<views[1].alternative_count;++right){char children[2][128]{},tree[128]{};const uint64_t ids[]{left,right};
      for(unsigned slot=0;slot<2;++slot){rs_form_ref child{};if(!fold.alternative_at(slots[slot],ids[slot],child,err)||!fixed_display(fold,child,children[slot],err))return false;}
      const auto size=snprintf(tree,sizeof tree,"(%s,%s)",children[0],children[1]);if(size<0||size>=int(sizeof tree)||!out.add(tree,pi,left,right))return false;}}
  return out.count!=0;}
struct optimum {uint64_t total{cf::none},ua{cf::none},ordinal{cf::none};};
inline optimum exhaustive(const derivations& all,const ef::configuration& observations){optimum out{};const auto domain=direct_domain(observations);
  for(uint64_t i=0;i<all.count;++i){const auto score=cf::full_score(all.trees[i],domain);if(score.total<out.total)out={score.total,score.ua,i};}return out;}
inline bool topology(const rs_fold& fixed,const char* expected,error& err){char actual[128]{};return fixed_display(fixed,fixed.root_form(),actual,err)&&!strcmp(actual,expected);}
} // namespace rs_joint_test
