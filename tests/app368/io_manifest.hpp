#pragma once
#include "app368_fixture.hpp"
#include "io_files.hpp"

namespace app368_io {
inline void json_tree(FILE* file,const app368::tree& tree,int id){
  const auto& node=tree.nodes[unsigned(id)];
  if(node.leaf>=0){IO368(fprintf(file,"%u",unsigned(node.leaf))>0);return;}
  IO368(fputc('[',file)!=EOF);json_tree(file,tree,node.left);IO368(fputc(',',file)!=EOF);
  json_tree(file,tree,node.right);IO368(fputc(']',file)!=EOF);
}
// The descriptor is written from literal original data and topology. No
// native/current language, metric or file decoder supplies its observations.
inline void emit(const char* directory){
  namespace q=app368;const auto tree=q::make_tree();const q::data input{};
  char source[1024]{},manifest[1024]{};path(source,directory,"source.pb");path(manifest,directory,"io-fixture.json");
  q::write(source,tree,input);FILE* file=fopen(manifest,"w");IO368(file);
  constexpr char identity[]="App368/independent-raw12/complete-masks/v1";
  IO368(fputs("{\"identity_hex\":\"",file)>=0);for(unsigned i=0;i<sizeof(identity)-1;++i)IO368(fprintf(file,"%02x",unsigned(uint8_t(identity[i])))==2);
  IO368(fputs("\",\"reference\":\"",file)>=0);for(uint64_t s=0;s<input.sites();++s)IO368(fputc("ACGT"[input.reference(input.pattern(s))],file)!=EOF);
  IO368(fputs("\",\"names\":[",file)>=0);
  for(unsigned leaf=0;leaf<tree.leaves;++leaf){char text[40]{};q::name(leaf,text);IO368(fprintf(file,"%s\"%s\"",leaf?",":"",text)>0);}
  IO368(fputs("],\"masks\":[",file)>=0);
  for(unsigned leaf=0;leaf<tree.leaves;++leaf){IO368(fputs(leaf?",[":"[",file)>=0);for(uint64_t s=0;s<input.sites();++s)IO368(fprintf(file,"%s%u",s?",":"",unsigned(input.mask(leaf,input.pattern(s))))>0);IO368(fputc(']',file)!=EOF);}
  uint64_t ordinal{},primary=q::none;auto walk=[&](auto&& self,int id)->void{if(q::members(tree,id)==0xffff)primary=ordinal;++ordinal;const auto& n=tree.nodes[unsigned(id)];if(n.leaf<0){self(self,n.left);self(self,n.right);}};walk(walk,tree.root);IO368(primary!=q::none);
  IO368(fprintf(file,"],\"primary_preorder\":%llu,\"tree\":",(unsigned long long)primary)>0);
  json_tree(file,tree,tree.root);IO368(fputs("}\n",file)>=0&&!ferror(file)&&fclose(file)==0);
}
} // namespace app368_io
