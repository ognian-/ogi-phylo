#pragma once
#include "rs_part_partitions_fixture.hpp"

// Four literal ordered partitions of proper {a,b,c,d,e,f}; {g,h} is frozen.
// Every child is the ascending left comb of its explicit member list.
namespace rs_part_four_partitions_test {
using tree=rs_part_partitions_test::tree;
using data=rs_part_partitions_test::data;
using objective=rs_part_partitions_test::objective;
constexpr unsigned permutations[6][3]{{1,2,3},{1,3,2},{2,1,3},{2,3,1},{3,1,2},{3,2,1}};
inline tree display(unsigned partition,bool donor=false){
  if(partition>=4)rs_part_partitions_test::failed("four literal partitions",__LINE__);
  tree out{};for(unsigned leaf=0;leaf<8;++leaf)out.nodes[leaf].leaf=int(leaf);
  const unsigned pair[]{0,partition+1};
  unsigned rest[4]{},count{};for(unsigned leaf=0;leaf<6;++leaf)if(leaf!=pair[0]&&leaf!=pair[1])rest[count++]=leaf;
  const auto left=rs_part_family_test::join(out,int(pair[0]),int(pair[1]));
  auto right=rs_part_family_test::join(out,int(rest[0]),int(rest[1]));
  right=rs_part_family_test::join(out,right,int(rest[2]));
  right=rs_part_family_test::join(out,right,int(rest[3]));
  out.anchor=rs_part_family_test::join(out,left,right);
  if(donor){const auto outside=rs_part_family_test::join(out,6,7);out.root=rs_part_family_test::join(out,out.anchor,outside);}
  else{const auto outside=rs_part_family_test::join(out,out.anchor,6);out.root=rs_part_family_test::join(out,outside,7);}
  return out;
}
inline data observations(){return rs_part_partitions_test::observations(true);}
inline objective exhaustive(const tree& t,const data& d){return rs_part_partitions_test::exhaustive(t,d);}
inline uint64_t members(const tree& t,int id){return rs_part_partitions_test::members(t,id);}
inline bool fixture(ogi_phylo::graph& g,const ogi_phylo::load_options& o,ogi_phylo::error& e,const tree& t,const data& d,bool wire=false){return rs_part_partitions_test::fixture(g,o,e,t,d,wire);}
struct truth {
  objective values[4]{};rs_part_partitions_test::class_table classes{};
  uint64_t cell[4][8]{};unsigned selected{},order[4]{};
};
inline truth enumerate(const data& d,unsigned permutation=0){
  truth out{};out.classes=rs_part_partitions_test::weighted_classes(d);out.order[0]=0;
  for(unsigned p=1;p<4;++p)out.order[p]=permutations[permutation][p-1];
  for(unsigned p=0;p<4;++p){const auto t=rs_part_four_partitions_test::display(out.order[p]);out.values[p]=rs_part_four_partitions_test::exhaustive(t,d);
    for(unsigned c=0;c<out.classes.count;++c)out.cell[p][c]=out.values[p].site_total[out.classes.representative[c]]*out.classes.weight[c];
    if(out.values[p].total<out.values[out.selected].total)out.selected=p;
  }return out;
}
struct prediction {uint64_t scored{1},covered{},pruned{},gains{},cells{},tiles{},checks{},early{},skipped{},skipped_tiles{};};
inline prediction predict(const truth& t,unsigned width,bool bounded,bool early){
  prediction out{};auto upper=t.values[0].total;
  for(unsigned p=0;p<4;++p){if(bounded&&!p)continue;uint64_t lower{};
    if(bounded)for(unsigned start=0;start<t.classes.count;start+=width){const auto end=start+width<t.classes.count?start+width:t.classes.count;++out.tiles;
      for(unsigned c=start;c<end;++c){lower+=t.cell[p][c];++out.cells;}
      if(early&&end<t.classes.count){++out.checks;if(lower>=upper){++out.early;out.skipped+=t.classes.count-end;break;}}
    }
    if(bounded&&lower>=upper){++out.pruned;out.covered+=p!=0;continue;}
    if(p){++out.scored;if(t.values[p].total<upper){upper=t.values[p].total;++out.gains;}}
  }
  out.skipped_tiles=bounded?3*((t.classes.count+width-1)/width)-out.tiles:0;
  return out;
}
} // namespace rs_part_four_partitions_test
