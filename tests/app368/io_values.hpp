#pragma once
#include "app368_oracle.hpp"
#include "io_files.hpp"

namespace app368_io {
template<class Vector> inline void default_items(Vector& out,uint64_t count){IO368(out.empty());for(uint64_t n=0;n<count;++n)out.push_back(typename Vector::value_type{});}
inline void write_word(FILE* file,uint64_t value){uint8_t out[8]{};put_word(out,value);IO368(fwrite(out,1,8,file)==8);}
inline void write_tree(FILE* file,const app368::tree& tree,int id){
  const auto& n=tree.nodes[unsigned(id)];write_word(file,n.leaf>=0?uint64_t(n.leaf):~uint64_t{});
  if(n.leaf<0){write_tree(file,tree,n.left);write_tree(file,tree,n.right);}
}
inline int read_tree(cursor& input,app368::tree& tree,unsigned depth=0){
  IO368(depth<64);const auto leaf=input.u64();
  if(leaf!=~uint64_t{}){IO368(leaf<tree.leaves);return int(leaf);}
  const int left=read_tree(input,tree,depth+1),right=read_tree(input,tree,depth+1);
  IO368(tree.count<64);return app368::old::join(tree,left,right);
}
inline void write_language(FILE* file,const app368::language_value& language){
  write_word(file,language.ports.size());
  for(const auto& port:language.ports){
    write_word(file,port.members);write_word(file,port.parent_members);write_word(file,uint64_t(port.role));write_word(file,port.partitions.size());
    for(const auto& partition:port.partitions)for(unsigned side=0;side<2;++side){
      write_word(file,partition.members[side]);write_word(file,partition.side[side].size());
      for(const auto& context:partition.side[side]){
        write_word(file,context.members);write_word(file,context.nodes.size());
        for(const auto& node:context.nodes){write_word(file,uint64_t(node.kind));write_word(file,node.value);write_word(file,node.left);write_word(file,node.right);}
      }
    }
  }
}
inline app368::language_value read_language(cursor& input){
  namespace q=app368;q::language_value out{};const auto ports=input.u64();IO368(ports&&ports<=64);default_items(out.ports,ports);
  for(auto& port:out.ports){
    port.members=input.u64();port.parent_members=input.u64();const auto role=input.u64();IO368(role<=uint64_t(ogi_phylo::rs_conditional_port_role::optional));port.role=ogi_phylo::rs_conditional_port_role(role);
    const auto partitions=input.u64();IO368(partitions&&partitions<=100000);default_items(port.partitions,partitions);
    for(auto& partition:port.partitions)for(unsigned side=0;side<2;++side){
      partition.members[side]=input.u64();const auto contexts=input.u64();IO368(contexts&&contexts<=64);default_items(partition.side[side],contexts);
      for(auto& context:partition.side[side]){
        context.members=input.u64();const auto nodes=input.u64();IO368(nodes&&nodes<=127);default_items(context.nodes,nodes);
        for(auto& node:context.nodes){const auto kind=input.u64();IO368(kind<=uint64_t(ogi_phylo::rs_conditional_annotation_kind::selected_reference));node.kind=ogi_phylo::rs_conditional_annotation_kind(kind);node.value=input.u64();node.left=input.u64();node.right=input.u64();}
        IO368(q::annotation_members(context,context.nodes.size()-1)==context.members);
      }
    }
  }
  return out;
}
struct expected_values {
  app368::tree tree{};app368::language_value language{};
  // Original-only durable summary, ordinal fields named in the test caller.
  uint64_t summary[16]{};
  struct locus_value {uint64_t durable[13]{};app368::value_sequence<uint64_t> members{};app368::value_sequence<app368::value_sequence<uint64_t>> changed{};};
  app368::value_sequence<locus_value> loci{};
};
inline void save_values(const char* path,const expected_values& values){
  FILE* file=fopen(path,"wb");IO368(file&&fwrite("IO368V1\0",1,8,file)==8);
  write_word(file,values.tree.leaves);write_tree(file,values.tree,values.tree.root);write_language(file,values.language);
  for(auto value:values.summary)write_word(file,value);
  write_word(file,values.loci.size());for(const auto& locus:values.loci){for(auto value:locus.durable)write_word(file,value);write_word(file,locus.members.size());for(auto member:locus.members)write_word(file,member);write_word(file,locus.changed.size());for(const auto& part:locus.changed){write_word(file,part.size());for(auto member:part)write_word(file,member);}}
  IO368(!ferror(file)&&fclose(file)==0);
}
inline expected_values load_values(const char* path){
  bytes file;file.read(path);cursor input{file};input.magic("IO368V1\0");expected_values out{};
  const auto leaves=input.u64();IO368(leaves&&leaves<=32);out.tree.count=out.tree.leaves=unsigned(leaves);for(unsigned n=0;n<leaves;++n)out.tree.nodes[n].leaf=int(n);
  out.tree.root=read_tree(input,out.tree);IO368(out.tree.count==2*leaves-1);out.tree.part=out.tree.anchor=-1;
  out.language=read_language(input);for(auto& value:out.summary)value=input.u64();
  const auto loci=input.u64();IO368(loci<=16);default_items(out.loci,loci);for(auto& locus:out.loci){for(auto& value:locus.durable)value=input.u64();const auto members=input.u64();IO368(members<=32);default_items(locus.members,members);for(auto& member:locus.members){member=input.u64();IO368(member<32);}const auto parts=input.u64();IO368(parts<=64);default_items(locus.changed,parts);for(auto& part:locus.changed){const auto count=input.u64();IO368(count<=32);default_items(part,count);for(auto& member:part){member=input.u64();IO368(member<32);}}}
  input.complete();return out;
}
} // namespace app368_io
