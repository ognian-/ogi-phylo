#pragma once
// Closed, released Original helpers supply storage plumbing and an independent
// scalar Sankoff/label-enumeration oracle. No production implementation is read.
#include "../grammar_native_endpoint_original/oracle.hpp"
#include <ogi_phylo/save_native.hpp>

namespace grammar_literal_original {
using namespace grammar_endpoint_original;

inline fixture local(unsigned form=0,unsigned unary=0) {
  // 0: crossed, 1: grouped, 2: literal hard four-star. Every raw column is
  // retained: two equal varied columns and one locally invariant column.
  NC_CHECK(form<3&&unary<3);
  fixture f{"original-local-literal","GGG",form==2?6u:8u};
  add(f,0,1,0);
  if(form==2) {
    const char* names[]{"a","b","c","d"};
    for(size_t i=0;i<4;++i){add(f,1,2+i,i);f.names[2+i]=names[i];f.states[2+i]=i<2?"AAG":"CCG";}
  } else {
    add(f,1,2,0);add(f,1,3,1);
    add(f,2,4,0);add(f,2,5,1);add(f,3,6,0);add(f,3,7,1);
    const char* crossed[]{"a","c","b","d"};
    const char* grouped[]{"a","b","c","d"};
    for(size_t i=0;i<4;++i){f.names[4+i]=(form?grouped:crossed)[i];f.states[4+i]=!strcmp(f.names[4+i],"a")||!strcmp(f.names[4+i],"b")?"AAG":"CCG";}
  }
  // Add each wrapper above the previous region root, retaining the real arity.
  size_t root=1;
  for(unsigned i=0;i<unary;++i){const size_t n=f.node_count++;f.edges[0].child=uint8_t(n);add(f,n,root,0);root=n;}
  // Nonoptimal local labels deliberately differ from the Current anchor.
  for(size_t n=1;n<f.node_count;++n)if(!f.leaf(n))f.states[n]="TTT";
  return f;
}
inline size_t local_root(const fixture& f){NC_CHECK(f.edge_count&&f.edges[0].parent==0);return f.edges[0].child;}

inline fixture whole_local(const fixture& part) {
  fixture f{"original-fixed-exterior","GGG",part.node_count+3};
  add(f,0,1,0);add(f,1,local_root(part)+1,0);
  for(size_t e=0;e<part.edge_count;++e)if(part.edges[e].parent)add(f,part.edges[e].parent+1,part.edges[e].child+1,part.edges[e].clade);
  for(size_t n=1;n<part.node_count;++n){f.names[n+1]=part.names[n];if(part.leaf(n))f.states[n+1]=part.states[n];}
  const size_t a=part.node_count+1,b=part.node_count+2;
  f.names[a]="e";f.states[a]="GGG";f.names[b]="f";f.states[b]="TTG";
  add(f,1,a,1);add(f,1,b,2);return f;
}
inline fixture current() {return whole_local(local());}
inline size_t leaf_named(const fixture& f,const char* name) {
  size_t answer=f.node_count;
  for(size_t n=0;n<f.node_count;++n)if(f.names[n]&&!strcmp(f.names[n],name)){NC_CHECK(answer==f.node_count);answer=n;}
  NC_CHECK(answer<f.node_count);return answer;
}
inline fixture foreign(bool extras=false,bool insufficient=false,bool attached=false) {
  auto f=current();f.name="original-compatible-and-foreign-carriers";
  // A second whole exterior is binary (R,(e,f)), whereas W is the hard
  // three-way (R,e,f). Equal regional names do not make those ports equivalent.
  f.node_count=extras||insufficient?17:16;
  add(f,0,11,0);add(f,11,12,0);add(f,11,15,1);
  add(f,12,13,0);add(f,12,14,1);
  if(!insufficient)add(f,13,5,0);add(f,13,7,1);
  add(f,14,6,0);add(f,14,8,1);add(f,15,9,0);add(f,15,10,1);
  if(extras||insufficient){add(f,13,16,0);add(f,16,5,0);}
  if(attached)add(f,1,12,0);
  return f;
}
inline fixture with_unary_port() {
  auto f=current();f.name="original-proper-unary-port";f.node_count=12;
  f.edges[1].child=11;add(f,11,2,0);return f;
}
inline fixture two_current() {
  fixture f{"original-two-frozen-regions","GGG",18};
  add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);add(f,1,16,2);add(f,1,17,3);
  add(f,2,3,0);add(f,2,4,1);add(f,3,5,0);add(f,3,6,1);add(f,4,7,0);add(f,4,8,1);
  add(f,9,10,0);add(f,9,11,1);add(f,10,12,0);add(f,10,13,1);add(f,11,14,0);add(f,11,15,1);
  const char* names[]{"a","c","b","d","u","w","v","x","e","f"};
  const size_t nodes[]{5,6,7,8,12,13,14,15,16,17};
  const char* states[]{"AGG","CGG","AGG","CGG","AAG","CCG","AAG","CCG","GGG","TTG"};
  for(size_t i=0;i<10;++i){f.names[nodes[i]]=names[i];f.states[nodes[i]]=states[i];}return f;
}
inline fixture two_additions(unsigned mask) {
  NC_CHECK(mask<4);auto f=two_current();
  for(unsigned region=0;region<2;++region)if(mask&(1u<<region)){
    const size_t a=region?12:5,b=region?14:7,c=region?13:6,d=region?15:8,n=f.node_count;f.node_count+=3;
    add(f,n,a,0);add(f,n,b,1);add(f,n+1,c,0);add(f,n+1,d,1);add(f,n+2,n,0);add(f,n+2,n+1,1);add(f,1,n+2,region);
  }return f;
}
inline void two_controls() {
  const uint64_t values[]{11,10,9,8};const size_t counts[]{1,2,2,4};
  for(unsigned mask=0;mask<4;++mask){const auto f=two_additions(mask);const auto all=whole(f);NC_CHECK(all.minimum==values[mask]&&all.count==counts[mask]);}
  NC_CHECK(two_current().node_count==18&&two_current().edge_count==17&&two_additions(3).node_count==24&&two_additions(3).edge_count==31);
  original_column_check(two_current());
}
inline fixture expected_addition(const fixture& old,const fixture& part,size_t parent=1,size_t clade=0) {
  auto f=old;size_t map[max_nodes]{};
  for(size_t n=1;n<part.node_count;++n)if(part.leaf(n))map[n]=leaf_named(old,part.names[n]);else{NC_CHECK(f.node_count<max_nodes);map[n]=f.node_count++;}
  for(size_t e=0;e<part.edge_count;++e)if(part.edges[e].parent)add(f,map[part.edges[e].parent],map[part.edges[e].child],part.edges[e].clade);
  add(f,parent,map[local_root(part)],clade);return f;
}
inline bool language_contains(const fixture& family,const fixture& tree) {
  const auto all=whole(family),wanted=whole(tree);NC_CHECK(wanted.count==1);
  const auto key=::grammar_endpoint_original::topology(tree,wanted.trees[0].edges);
  for(size_t t=0;t<all.count;++t)if(same_topology(key,::grammar_endpoint_original::topology(family,all.trees[t].edges)))return true;
  return false;
}
inline size_t unique_shapes(const fixture& f) {
  const auto all=whole(f);size_t count{};
  for(size_t t=0;t<all.count;++t){bool prior=false;const auto k=::grammar_endpoint_original::topology(f,all.trees[t].edges);for(size_t p=0;p<t;++p)prior|=same_topology(k,::grammar_endpoint_original::topology(f,all.trees[p].edges));count+=!prior;}
  return count;
}
inline void same_language(const fixture& a,const fixture& b) {
  const auto aa=whole(a),bb=whole(b);
  for(size_t i=0;i<aa.count;++i){bool found=false;const auto k=::grammar_endpoint_original::topology(a,aa.trees[i].edges);for(size_t j=0;j<bb.count;++j)found|=same_topology(k,::grammar_endpoint_original::topology(b,bb.trees[j].edges));NC_CHECK(found);}
  for(size_t i=0;i<bb.count;++i){bool found=false;const auto k=::grammar_endpoint_original::topology(b,bb.trees[i].edges);for(size_t j=0;j<aa.count;++j)found|=same_topology(k,::grammar_endpoint_original::topology(a,aa.trees[j].edges));NC_CHECK(found);}
  NC_CHECK(aa.minimum==bb.minimum);
}
inline void controls() {
  const auto a=current(),b=whole_local(local(1)),s=whole_local(local(2));
  NC_CHECK(a.node_count==11&&a.edge_count==10);
  NC_CHECK(whole(a).minimum==8&&whole(b).minimum==6&&whole(s).minimum==8);
  NC_CHECK(whole(local(1)).minimum==4&&whole(b).minimum!=whole(local(1)).minimum);
  const auto ap=profile(a,descendants(a,whole(a).trees[0].edges,2),2);
  const auto bp=profile(b,descendants(b,whole(b).trees[0].edges,2),2);
  const auto sp=profile(s,descendants(s,whole(s).trees[0].edges,2),2);
  NC_CHECK(ap.base==4&&bp.base==2&&sp.base==4);
  NC_CHECK(bp.masks[0]==3&&bp.masks[1]==3&&bp.masks[2]==4);
  original_column_check(a);original_column_check(b);original_column_check(s);
  NC_CHECK(whole(foreign()).minimum==6&&whole(foreign()).count==2);
  NC_CHECK(whole(foreign(true)).count==3&&unique_shapes(foreign(true))==3);
}
inline void load(const char* path,memory_budget& memory,graph& g) {
  static uint8_t wire[4*mib];FILE* input=fopen(path,"rb");NC_CHECK(input);
  const size_t n=fread(wire,1,sizeof wire,input);NC_CHECK(n&&fgetc(input)==EOF&&!ferror(input));NC_CHECK(fclose(input)==0);
  error err{};GP_CALL(load_native({wire,n},options(memory),g,err));GP_CALL(finalize_graph(g,options(memory),err));GP_CALL(validate_semantics(g,options(memory),err));GP_CALL(validate_genome_consistency(g,options(memory),err));
}
inline void save(const graph& g,const char* path) {
  memory_budget writer{mib};error err{};native_save_metrics report{};GP_CALL(save_native(g,path,writer,err,report));NC_CHECK(report.bytes_written&&!writer.current());
}
inline uint64_t absolute(const graph& g,size_t n,size_t site,error& err) {
  bool found{};int32_t value{};GP_CALL(g.genome_storage.lookup(g.nodes[n].genome,int32_t(site+1),found,value,err));return uint64_t(found?value:base(char(g.strings[g.reference_sequence.offset+site])));
}
inline bool same_ref(text_ref a,text_ref b){return a.offset==b.offset&&a.size==b.size;}
inline void old_payload(const graph& old,const graph& now) {
  NC_CHECK(now.nodes.size()>=old.nodes.size()&&now.mutations.size()>=old.mutations.size());
  NC_CHECK(old.root==now.root&&old.format==now.format&&same_ref(old.reference_id,now.reference_id)&&same_ref(old.reference_sequence,now.reference_sequence)&&same_ref(old.newick,now.newick));
  for(size_t n=0;n<old.nodes.size();++n){const auto& a=old.nodes[n];const auto& b=now.nodes[n];NC_CHECK(a.source_id==b.source_id&&same_ref(a.label,b.label)&&a.compat_sample_present==b.compat_sample_present&&same_ref(a.compat_sample,b.compat_sample)&&a.samples_begin==b.samples_begin&&a.sample_count==b.sample_count&&a.annotations_begin==b.annotations_begin&&a.annotation_count==b.annotation_count);}
  for(size_t m=0;m<old.mutations.size();++m){const auto& a=old.mutations[m];const auto& b=now.mutations[m];NC_CHECK(a.position==b.position&&a.parent==b.parent&&a.reference==b.reference&&a.has_reference==b.has_reference&&a.alleles_begin==b.alleles_begin&&a.allele_count==b.allele_count&&same_ref(a.chromosome,b.chromosome));}
}
inline void new_payload(const graph& old,const graph& now,size_t anchor,error& err) {
  for(size_t n=old.nodes.size();n<now.nodes.size();++n){const auto& a=old.nodes[anchor];const auto& b=now.nodes[n];NC_CHECK(b.kind==node_kind::inner&&text_equal(old,a.label,now,b.label)&&a.sample_count==b.sample_count&&a.annotation_count==b.annotation_count&&a.compat_sample_present==b.compat_sample_present);
    for(size_t k=0;k<a.annotation_count;++k)NC_CHECK(text_equal(old,old.annotations[a.annotations_begin+k],now,now.annotations[b.annotations_begin+k]));
    for(size_t k=0;k<a.sample_count;++k)NC_CHECK(text_equal(old,old.samples[a.samples_begin+k],now,now.samples[b.samples_begin+k]));
    for(size_t site=0;site<old.reference_sequence.size;++site)NC_CHECK(absolute(old,anchor,site,err)==absolute(now,n,site,err));
  }
}
} // namespace grammar_literal_original
