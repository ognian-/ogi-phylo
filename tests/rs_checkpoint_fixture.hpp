#pragma once
#include "rs_joint_fixture.hpp"
#include <ogi_phylo/rs_checkpoint.hpp>
#include <ogi_phylo/input.hpp>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
namespace rs_checkpoint_test {
using namespace ogi_phylo;namespace tf=rs_tree_test;namespace ff=rs_fold_test;
struct cursor {const uint8_t* data{};size_t size{},at{};
  bool integer(uint64_t& value){value=0;for(unsigned shift=0;shift<70;shift+=7){if(at==size)return false;const auto byte=data[at++];if(shift==63&&(byte&254))return false;value|=uint64_t(byte&127)<<shift;if(!(byte&128))return true;}return false;}
  bool field(unsigned& number,unsigned& kind,uint64_t& value,byte_view& bytes){uint64_t key{};if(!integer(key)||!(key>>3)||key>>3>__UINT32_MAX__)return false;number=unsigned(key>>3);kind=unsigned(key&7);bytes={};
    if(!kind)return integer(value);if(kind==2){uint64_t count{};if(!integer(count)||count>size-at)return false;bytes={data+at,size_t(count)};at+=size_t(count);return true;}
    if(kind==5){if(size-at<4)return false;at+=4;return true;}return false;}};
struct wire {
  static constexpr unsigned capacity=64,sites_cap=16;
  struct edge {uint64_t id{},parent{},clade{},mutations{};uint8_t masks[sites_cap]{},before[sites_cap]{};bool present{};} edges[capacity]{};
  struct node {uint8_t name[128]{};size_t length{};unsigned samples{};bool present{};} nodes[capacity]{};
  uint8_t reference[sites_cap]{},identity[128]{};size_t sites{},identity_size{};uint64_t edge_count{},node_count{},entries{},alleles{};
  bool mutation(byte_view bytes,edge& out){cursor c{bytes.data,bytes.size};uint64_t position{},parent{};uint8_t mask{};unsigned previous=4,count{};bool have_position{},have_parent{};
    const auto allele=[&](uint64_t state){if(state>3||(count&&state<=previous))return false;previous=unsigned(state);mask|=uint8_t(1u<<state);++count;++alleles;return true;};
    while(c.at<c.size){unsigned f{},k{};uint64_t value{};byte_view text{};if(!c.field(f,k,value,text))return false;
      if(f==1&&!k&&!have_position){position=value;have_position=true;}else if(f==2&&!k&&!have_parent){parent=value;have_parent=true;}
      else if(f==3&&!k){if(!allele(value))return false;}else if(f==3&&k==2){cursor packed{text.data,text.size};while(packed.at<packed.size){if(!packed.integer(value)||!allele(value))return false;}}
      else return false;}
    if(!have_position||!have_parent||!position||position>sites_cap||parent>3||!count||out.masks[position-1])return false;
    out.masks[position-1]=mask;out.before[position-1]=uint8_t(parent);++out.mutations;++entries;return true;}
  bool edge_record(byte_view bytes){cursor c{bytes.data,bytes.size};edge out{};uint64_t child{};bool seen[4]{};
    while(c.at<c.size){unsigned f{},k{};uint64_t value{};byte_view text{};if(!c.field(f,k,value,text))return false;
      if(f>=1&&f<=4&&!k&&!seen[f-1]){seen[f-1]=true;if(f==1)out.id=value;if(f==2)out.parent=value;if(f==3)out.clade=value;if(f==4)child=value;}
      else if(f==5&&k==2){if(!mutation(text,out))return false;}else if(f==6&&k==5){}else return false;}
    for(bool b:seen)if(!b)return false;if(!child||child>=capacity||out.parent>=capacity||edges[child].present)return false;out.present=true;edges[child]=out;++edge_count;return true;}
  bool node_record(byte_view bytes){cursor c{bytes.data,bytes.size};node out{};uint64_t id{};bool seen{};
    while(c.at<c.size){unsigned f{},k{};uint64_t value{};byte_view text{};if(!c.field(f,k,value,text))return false;
      if(f==1&&!k&&!seen){seen=true;id=value;}else if(f==2&&k==2){if(++out.samples!=1||text.size>sizeof out.name)return false;out.length=text.size;memcpy(out.name,text.data,text.size);}else return false;}
    if(!seen||id>=capacity||nodes[id].present)return false;out.present=true;nodes[id]=out;++node_count;return true;}
  bool parse(byte_view bytes){cursor c{bytes.data,bytes.size};bool ref{},id{};
    while(c.at<c.size){unsigned f{},k{};uint64_t value{};byte_view text{};if(!c.field(f,k,value,text)||k!=2)return false;
      if(f==1){if(!edge_record(text))return false;}else if(f==2){if(!node_record(text))return false;}
      else if(f==3&&!id&&text.size<=sizeof identity){id=true;identity_size=text.size;memcpy(identity,text.data,text.size);}
      else if(f==4&&!ref&&text.size<=sites_cap){ref=true;sites=text.size;memcpy(reference,text.data,text.size);}else return false;}return ref;}
};
inline bool inspect_wire(const rs_fold& fold,const char* path,wire& result,error& err){memory_budget memory{uint64_t{4}<<20};input_source file{};if(!file.open(path,{},memory,err)||!result.parse(file.view()))return false;
  const auto n=fold.node_count(),leaves=fold.observations().leaf_count(),sites=fold.observations().site_count();if(n+1>wire::capacity||sites>wire::sites_cap||result.node_count!=n+1||result.edge_count!=n||result.sites!=sites||!result.nodes[0].present||result.nodes[0].samples||result.edges[0].present)return false;
  const auto identity=fold.observations().reference_identity();if(identity.size!=result.identity_size||(identity.size&&memcmp(identity.data,result.identity,identity.size)))return false;
  uint64_t parents[wire::capacity]{},clades[wire::capacity]{},entries{},alleles{};for(uint64_t id=0;id<n;++id){const auto* node=fold.node(id);if(!node)return false;
    if(node->logical_leaf!=tf::none)continue;const auto* p=fold.partition(node->partitions_begin);if(!p||node->partition_count!=1)return false;
    for(uint64_t s=0;s<p->slot_count;++s){const auto* slot=fold.slot(p->slots_begin+s);if(!slot||slot->alternative_count!=1)return false;const auto child=fold.alternative(slot->alternatives_begin);if(child>=n)return false;parents[child]=id+1;clades[child]=s;}}
  for(uint64_t site=1;site<=sites;++site){const auto ref=ff::reference(fold,site);if(ref>3||result.reference[site-1]!=uint8_t("ACGT"[ref]))return false;}
  for(uint64_t id=0;id<n;++id){const auto wire_id=id+1;const auto& edge=result.edges[wire_id];const auto& node=result.nodes[wire_id];if(!edge.present||!node.present||edge.parent!=(id==fold.root()?0:parents[id])||edge.clade!=(id==fold.root()?0:clades[id]))return false;
    const auto* original=fold.node(id);if(original->logical_leaf==tf::none){if(node.samples||edge.mutations)return false;continue;}if(node.samples!=1||original->logical_leaf>=leaves)return false;
    const auto name=fold.name(original->logical_leaf);if(name.size!=node.length||(name.size&&memcmp(name.data,node.name,name.size)))return false;
    for(uint64_t site=1;site<=sites;++site){uint8_t mask{};if(!fold.mask(original->logical_leaf,site,mask,err))return false;const auto ref=ff::reference(fold,site),encoded=edge.masks[site-1];
      if(mask==uint8_t(1u<<ref)){if(encoded)return false;}else{if(encoded!=mask||edge.before[site-1]!=ref)return false;++entries;alleles+=tf::population(mask);}}}
  return entries==result.entries&&alleles==result.alleles;
}
inline unsigned directory_entries(const char* path){auto* dir=opendir(path);if(!dir)return unsigned(-1);unsigned count{};while(auto* entry=readdir(dir))if(strcmp(entry->d_name,".")&&strcmp(entry->d_name,".."))++count;closedir(dir);return count;}
inline bool literal(const wire& input,uint64_t node,char (&out)[128],unsigned depth=0){if(depth>16||node>=wire::capacity||!input.nodes[node].present)return false;
  if(input.nodes[node].samples)return node>=1&&node<=6&&snprintf(out,sizeof out,"%c",'a'+int(node-1))==1;
  uint64_t children[2]{},count{};for(uint64_t child=1;child<wire::capacity;++child)if(input.edges[child].present&&input.edges[child].parent==node){if(input.edges[child].clade>1||children[input.edges[child].clade])return false;children[input.edges[child].clade]=child;++count;}
  if(count!=2||!children[0]||!children[1])return false;char left[128]{},right[128]{};if(!literal(input,children[0],left,depth+1)||!literal(input,children[1],right,depth+1))return false;const auto size=snprintf(out,sizeof out,"(%s,%s)",left,right);return size>=0&&size<int(sizeof out);}
inline rs_context_test::objective direct_score(const wire& input){uint64_t root{};for(uint64_t child=1;child<wire::capacity;++child)if(input.edges[child].present&&!input.edges[child].parent){if(root)return {tf::none,tf::none};root=child;}
  char topology[128]{};if(!root||input.sites>8||!literal(input,root,topology))return {tf::none,tf::none};rs_context_test::domain data{};data.sites=input.sites;
  for(uint64_t site=0;site<input.sites;++site){unsigned state{};while(state<4&&input.reference[site]!=uint8_t("ACGT"[state]))++state;if(state==4)return {tf::none,tf::none};data.reference[site]=uint8_t(state);
    for(unsigned leaf=0;leaf<6;++leaf)data.masks[leaf][site]=input.edges[leaf+1].masks[site]?input.edges[leaf+1].masks[site]:uint8_t(1u<<state);}
  return rs_context_test::full_score(topology,data);}
inline bool clone_raw(const graph& source,graph& out,const load_options& options,byte_view identity,bool nul_name,error& err){
  if(!out.initialize({.nodes=source.nodes.size(),.edges=source.edges.size(),.mutations=source.mutations.size(),.alleles=source.alleles.size(),.strings=source.strings.size()+identity.size,.samples=source.samples.size()},options,err))return false;
  out.reference_sequence=source.reference_sequence;out.reference_id={source.strings.size(),identity.size};for(size_t i=0;i<source.strings.size();++i)out.strings[i]=source.strings[i];for(size_t i=0;i<identity.size;++i)out.strings[source.strings.size()+i]=identity.data[i];
  for(size_t i=0;i<source.samples.size();++i)out.samples[i]=source.samples[i];for(size_t i=0;i<source.nodes.size();++i){auto node=source.nodes[i];node.outgoing_begin=node.outgoing_count=node.incoming_begin=node.incoming_count=0;node.genome={};out.nodes[i]=node;}
  for(size_t i=0;i<source.edges.size();++i)out.edges[i]=source.edges[i];for(size_t i=0;i<source.mutations.size();++i)out.mutations[i]=source.mutations[i];for(size_t i=0;i<source.alleles.size();++i)out.alleles[i]=source.alleles[i];
  if(nul_name&&out.samples.size()&&out.samples[0].size>1)out.strings[out.samples[0].offset+1]=0;return finalize_graph(out,options,err);
}
} // namespace rs_checkpoint_test
