#include "../grammar_native_literal_original/fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <sys/stat.h>

namespace {
using namespace grammar_literal_original;
uint64_t number(const char* s){NC_CHECK(s&&*s);uint64_t n{};for(;*s;++s){NC_CHECK(*s>='0'&&*s<='9');const auto d=uint64_t(*s-'0');NC_CHECK(n<=(UINT64_MAX-d)/10);n=10*n+d;}return n;}
void path(char* out,size_t cap,const char* dir,const char* name){const int n=snprintf(out,cap,"%s/%s.pb",dir,name);NC_CHECK(n>0&&size_t(n)<cap);}
size_t carrier(const fixture& f,const char* a="a",const char* b="b",const char* c="c",const char* d="d"){size_t result=f.node_count;for(size_t n=1;n<f.node_count;++n)if(!f.leaf(n)){const auto bits=leaves(f,n);if(__builtin_popcountll(bits)==4&&has(bits,leaf_named(f,a))&&has(bits,leaf_named(f,b))&&has(bits,leaf_named(f,c))&&has(bits,leaf_named(f,d))){NC_CHECK(result==f.node_count);result=n;}}NC_CHECK(result<f.node_count);return result;}
fixture exchange_part(unsigned grouped=0) {
  // Same ternary parent and binary connector as the search-kernel control.
  // Two equal informative columns and one invariant column use the existing
  // regional oracle basis and the complete exterior from whole_local().
  fixture f{"original-multifurcation-exchange","GGG",7};
  add(f,0,1,0);add(f,1,2,0);add(f,1,grouped==1?5:3,1);add(f,1,grouped==2?6:4,2);
  add(f,2,grouped==1?3:5,0);add(f,2,grouped==2?4:6,1);
  f.names[3]="d";f.names[4]="b";f.names[5]="a";f.names[6]="c";
  f.states[3]=f.states[6]="CCG";f.states[4]=f.states[5]="AAG";
  return f;
}
int export_inputs(const char* dir,const char* which){
  controls();NC_CHECK(mkdir(dir,0700)==0);const bool better=!strcmp(which,"current-better"),two=!strcmp(which,"two-region");if(two)two_controls();
  const bool exchange=!strcmp(which,"multifurcation");
  NC_CHECK(two||better||exchange||!strcmp(which,"positive")||!strcmp(which,"nonmember")||!strcmp(which,"wrong-reference")||!strcmp(which,"wrong-genome"));
  const auto sf=exchange?whole_local(exchange_part()):two?two_current():better?foreign():current();
  auto wf=exchange?sf:two?two_current():!strcmp(which,"nonmember")?whole_local(local(1)):current();
  if(exchange)NC_CHECK(whole(sf).minimum==8&&whole(whole_local(exchange_part(1))).minimum==6&&
                       whole(whole_local(exchange_part(2))).minimum==6);
  if(!strcmp(which,"wrong-reference"))wf.reference="TTG";
  if(!strcmp(which,"wrong-genome"))wf.states[leaf_named(wf,"a")]="CCG";
  memory_budget sm{32*mib},wm{32*mib},am{32*mib},qm{32*mib};graph source,witness,assigned;error err{};
  build_fixture(sf,sm,source,err);build_fixture(wf,wm,witness,err);const auto expected=whole(wf).minimum;
  tree_fitch scorer;GP_CALL(scorer.initialize(witness,options(wm),err));fitch_metrics assigned_report{};GP_CALL(scorer.reassign(assigned,options(am),{},assigned_report,err));fitch_validation_metrics verified{};GP_CALL(scorer.verify(assigned,options(qm),{},err,&verified));NC_CHECK(verified.score==expected&&!qm.current());
  const auto af=graph_fixture(wf,assigned);NC_CHECK(whole(af).count==1&&whole(af).minimum==expected&&same_topology(::grammar_endpoint_original::topology(af,whole(af).trees[0].edges),::grammar_endpoint_original::topology(wf,whole(wf).trees[0].edges)));
  const auto c=carrier(af);size_t whole_root=assigned.nodes.size();for(size_t e=0;e<assigned.edges.size();++e)if(assigned.edges[e].parent==assigned.root){NC_CHECK(whole_root==assigned.nodes.size());whole_root=assigned.edges[e].child;}NC_CHECK(whole_root<assigned.nodes.size());
  char output[4096]{};path(output,sizeof output,dir,"SOURCE");save(source,output);path(output,sizeof output,dir,"WITNESS");save(assigned,output);
  printf("{\"kind\":\"regional_fixture\",\"case\":\"%s\",\"source_value\":%llu,\"witness_value\":%llu,\"witness_ua\":%llu,\"columns\":3,\"carrier_wire\":%zu,\"second_carrier_wire\":%llu,\"whole_wire\":%zu,\"source_parent_wire\":1,\"source_anchor_wire\":2,\"source_nodes\":%zu,\"source_edges\":%zu,\"positive_q\":%u}\n",which,(unsigned long long)whole(sf).minimum,(unsigned long long)expected,(unsigned long long)verified.ua_score,c,(unsigned long long)(two?carrier(af,"u","v","w","x"):UINT64_MAX),whole_root,sf.node_count,sf.edge_count,unsigned(two?10:6));return 0;
}
size_t wire_node(const graph& g,uint64_t wire){size_t found=g.nodes.size();for(size_t n=0;n<g.nodes.size();++n)if(g.nodes[n].source_id>=0&&uint64_t(g.nodes[n].source_id)==wire){NC_CHECK(found==g.nodes.size());found=n;}NC_CHECK(found<g.nodes.size());return found;}
bool samples_equal(const graph& a,size_t an,const graph& b,size_t bn){const auto& x=a.nodes[an];const auto& y=b.nodes[bn];if(x.sample_count!=y.sample_count||x.compat_sample_present!=y.compat_sample_present)return false;if(x.compat_sample_present&&!text_equal(a,x.compat_sample,b,y.compat_sample))return false;for(size_t k=0;k<x.sample_count;++k)if(!text_equal(a,a.samples[x.samples_begin+k],b,b.samples[y.samples_begin+k]))return false;return true;}
void wire_payload(const graph& source,const graph& family,error& err){
  NC_CHECK(family.nodes.size()>=source.nodes.size()&&family.edges.size()>=source.edges.size());
  NC_CHECK(text_equal(source,source.reference_id,family,family.reference_id)&&text_equal(source,source.reference_sequence,family,family.reference_sequence));
  // The main FAMILY saver maps immutable Current runtime node indices to wire
  // IDs. SOURCE is independently loaded through the same public graph API.
  for(size_t n=0;n<source.nodes.size();++n){const auto fn=wire_node(family,n);NC_CHECK(samples_equal(source,n,family,fn));for(size_t site=0;site<3;++site)NC_CHECK(absolute(source,n,site,err)==absolute(family,fn,site,err));}
  for(size_t e=0;e<source.edges.size();++e){const auto& a=source.edges[e];size_t found=family.edges.size();
    for(size_t k=0;k<family.edges.size();++k){const auto& b=family.edges[k];if(family.nodes[b.parent].source_id==int64_t(a.parent)&&family.nodes[b.child].source_id==int64_t(a.child)&&a.clade==b.clade){NC_CHECK(found==family.edges.size());found=k;}}
    NC_CHECK(found<family.edges.size());const auto& b=family.edges[found];NC_CHECK(a.weight==b.weight&&a.mutation_count==b.mutation_count);
    for(size_t k=0;k<a.mutation_count;++k){const auto& x=source.mutations[a.mutation_begin+k];const auto& y=family.mutations[b.mutation_begin+k];NC_CHECK(x.position==y.position&&x.parent==y.parent&&x.reference==y.reference&&x.has_reference==y.has_reference&&x.allele_count==y.allele_count&&text_equal(source,x.chromosome,family,y.chromosome));for(size_t j=0;j<x.allele_count;++j)NC_CHECK(source.alleles[x.alleles_begin+j]==family.alleles[y.alleles_begin+j]);}
  }
}
int owned(const char* which,const char* sp,const char* fp,const char* cp){
  const bool better=!strcmp(which,"current-better"),two=!strcmp(which,"two-region"),exchange=!strcmp(which,"multifurcation");
  NC_CHECK(two||better||exchange||!strcmp(which,"positive"));const auto observed=exchange?whole_local(exchange_part()):two?two_current():better?foreign():current();
  memory_budget sm{32*mib},fm{32*mib},cm{32*mib};graph source,family,context;load(sp,sm,source);load(fp,fm,family);load(cp,cm,context);error err{};
  exact_leaf_observations(observed,source,err);exact_leaf_observations(observed,family,err);exact_leaf_observations(observed,context,err);wire_payload(source,family,err);
  const auto sf=graph_fixture(observed,source),ff=graph_fixture(observed,family),cf=graph_fixture(observed,context);const auto st=whole(sf),ft=whole(ff),ct=whole(cf);
  NC_CHECK(ct.count==1&&ct.minimum==ft.minimum&&language_contains(ff,cf));
  for(size_t t=0;t<st.count;++t){bool found=false;const auto key=::grammar_endpoint_original::topology(sf,st.trees[t].edges);for(size_t k=0;k<ft.count;++k)found|=same_topology(key,::grammar_endpoint_original::topology(ff,ft.trees[k].edges));NC_CHECK(found);}
  uint64_t actual{},ua{};for(size_t e=0;e<context.edges.size();++e){const auto& a=context.edges[e];for(size_t site=0;site<3;++site){const auto change=absolute(context,a.parent,site,err)!=absolute(context,a.child,site,err);actual+=change;if(a.parent==context.root)ua+=change;}}
  NC_CHECK(actual==ft.minimum);
  if(better){same_language(sf,ff);NC_CHECK(ft.minimum==6&&family.nodes.size()==source.nodes.size()&&family.edges.size()==source.edges.size());}
  else if(two){NC_CHECK(ft.minimum==8&&unique_shapes(ff)==4&&ft.count==4&&family.nodes.size()==24&&family.edges.size()==31);bool values[4]{};for(size_t t=0;t<ft.count;++t){NC_CHECK(ft.trees[t].total>=8&&ft.trees[t].total<=11);values[ft.trees[t].total-8]=true;}for(bool value:values)NC_CHECK(value);}
  else if(exchange){
    // Both unambiguous grouped families attain the same exterior price. One
    // complete steepest sweep owns exactly one of them alongside the witness.
    const auto a=whole_local(exchange_part(1)),b=whole_local(exchange_part(2));
    NC_CHECK(language_contains(ff,a)!=language_contains(ff,b));
    NC_CHECK(ft.minimum==6&&unique_shapes(ff)==2&&ft.count==2&&ua==0);
  }
  else NC_CHECK(ft.minimum==6&&unique_shapes(ff)==2&&ft.minimum<st.minimum);
  printf("{\"kind\":\"regional_owned_oracle\",\"value\":%llu,\"source_value\":%llu,\"context_value\":%llu,\"actual_ua\":%llu,\"old_span_preserved\":true,\"wire_payload_preserved\":true,\"context_member\":true,\"unique_shapes\":%zu,\"nodes\":%zu,\"edges\":%zu}\n",(unsigned long long)ft.minimum,(unsigned long long)st.minimum,(unsigned long long)actual,(unsigned long long)ua,unique_shapes(ff),family.nodes.size(),family.edges.size());return 0;
}
int mapped_port(bool two,const char* sp,const char* wp,const char* parent_text,const char* anchor_text,const char* clade_text,const char* carrier_text){
  memory_budget sm{32*mib},wm{32*mib};graph source,witness;load(sp,sm,source);load(wp,wm,witness);const auto observed=two?two_current():current(),sf=graph_fixture(observed,source),wf=graph_fixture(observed,witness);const auto parent=wire_node(source,number(parent_text)),anchor=wire_node(source,number(anchor_text)),clade=number(clade_text),wc=wire_node(witness,number(carrier_text));
  const auto st=whole(sf),wt=whole(wf);NC_CHECK(wt.count==1);const auto wanted=::grammar_endpoint_original::topology(wf,wt.trees[0].edges);bool compatible=false;
  uint64_t wseen{};const auto regional=shape_at(wf,wt.trees[0].edges,wc,wseen);
  for(size_t t=0;t<st.count;++t)if(same_topology(wanted,::grammar_endpoint_original::topology(sf,st.trees[t].edges))){for(size_t e=0;e<sf.edge_count;++e)if(has(st.trees[t].edges,e)&&sf.edges[e].parent==parent&&sf.edges[e].child==anchor&&sf.edges[e].clade==clade){uint64_t seen{};if(same_topology(regional,shape_at(sf,st.trees[t].edges,anchor,seen)))compatible=true;}}
  NC_CHECK(compatible);printf("{\"kind\":\"regional_port_oracle\",\"compatible\":true}\n");return 0;
}
}
int main(int argc,char** argv){
  NC_CHECK(argc>=2);if(!strcmp(argv[1],"export")){NC_CHECK(argc==4);return export_inputs(argv[2],argv[3]);}
  if(!strcmp(argv[1],"owned")){NC_CHECK(argc==6);return owned(argv[2],argv[3],argv[4],argv[5]);}
  if(!strcmp(argv[1],"port")||!strcmp(argv[1],"port-two")){NC_CHECK(argc==8);return mapped_port(!strcmp(argv[1],"port-two"),argv[2],argv[3],argv[4],argv[5],argv[6],argv[7]);}
  NC_CHECK(false);return 1;
}
