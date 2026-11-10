#pragma once
#include "io_values.hpp"
#include "../app368/io_manifest.hpp"

namespace app369_io {
inline void emit(const char* directory){
  const auto tree=old::make_tree();const old::data input{2};const auto seed=old::score(tree,input),better=old::score(old::make_tree(1),input);IO369(better.total<seed.total);
  char source[1024]{},manifest[1024]{};path(source,directory,"source.pb");path(manifest,directory,"io-fixture.json");old::write(source,tree,input);
  for(unsigned n=1;n<=3;++n){char leaf[32]{};IO369(snprintf(leaf,sizeof leaf,"donor-%u.pb",n)>0);path(source,directory,leaf);old::write(source,old::make_tree(n),input);}
  FILE* file=fopen(manifest,"w");IO369(file);constexpr char identity[]="App368/independent-raw12/complete-masks/v1";
  IO369(fputs("{\"identity_hex\":\"",file)>=0);for(unsigned n=0;n<sizeof(identity)-1;++n)IO369(fprintf(file,"%02x",unsigned(uint8_t(identity[n])))==2);
  IO369(fputs("\",\"reference\":\"",file)>=0);for(uint64_t s=0;s<input.sites();++s)IO369(fputc("ACGT"[input.reference(input.pattern(s))],file)!=EOF);IO369(fputs("\",\"names\":[",file)>=0);
  for(unsigned leaf=0;leaf<tree.leaves;++leaf){char name[40]{};old::name(leaf,name);IO369(fprintf(file,"%s\"%s\"",leaf?",":"",name)>0);}IO369(fputs("],\"masks\":[",file)>=0);
  for(unsigned leaf=0;leaf<tree.leaves;++leaf){IO369(fputs(leaf?",[":"[",file)>=0);for(uint64_t s=0;s<input.sites();++s)IO369(fprintf(file,"%s%u",s?",":"",unsigned(input.mask(leaf,input.pattern(s))))>0);IO369(fputc(']',file)!=EOF);}
  uint64_t ordinal{},primary=old::none;auto walk=[&](auto&& self,int id)->void{if(old::members(tree,id)==0xffff)primary=ordinal;++ordinal;const auto& node=tree.nodes[unsigned(id)];if(node.leaf<0){self(self,node.left);self(self,node.right);}};walk(walk,tree.root);IO369(primary!=old::none);
  IO369(fprintf(file,"],\"primary_preorder\":%llu,\"seed_total\":%llu,\"seed_ua\":%llu,\"known_better_total\":%llu,\"known_better_ua\":%llu,\"tree\":",(unsigned long long)primary,(unsigned long long)seed.total,(unsigned long long)seed.ua,(unsigned long long)better.total,(unsigned long long)better.ua)>0);app368_io::json_tree(file,tree,tree.root);IO369(fputs("}\n",file)>=0&&!ferror(file)&&fclose(file)==0);
}
} // namespace app369_io
