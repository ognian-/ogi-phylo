#include "fixtures.hpp"
namespace {
using namespace grammar_port_test;
bool same_text_ref(text_ref a,text_ref b){return a.offset==b.offset&&a.size==b.size;}
void prefix(const fixture& f,const graph& a,const graph& b,error& err){
 NC_CHECK(b.nodes.size()>=a.nodes.size()&&b.edges.size()>=a.edges.size()&&b.root==a.root&&same_text_ref(a.reference_id,b.reference_id)&&same_text_ref(a.reference_sequence,b.reference_sequence));
 for(size_t i=0;i<a.strings.size();++i)NC_CHECK(a.strings[i]==b.strings[i]);
 for(size_t i=0;i<a.samples.size();++i)NC_CHECK(same_text_ref(a.samples[i],b.samples[i]));for(size_t i=0;i<a.annotations.size();++i)NC_CHECK(same_text_ref(a.annotations[i],b.annotations[i]));for(size_t i=0;i<a.alleles.size();++i)NC_CHECK(a.alleles[i]==b.alleles[i]);
 for(size_t i=0;i<a.mutations.size();++i){const auto x=a.mutations[i],y=b.mutations[i];NC_CHECK(x.position==y.position&&x.parent==y.parent&&x.reference==y.reference&&x.has_reference==y.has_reference&&x.alleles_begin==y.alleles_begin&&x.allele_count==y.allele_count&&same_text_ref(x.chromosome,y.chromosome));}
 for(size_t i=0;i<a.nodes.size();++i){const auto& x=a.nodes[i];const auto& y=b.nodes[i];NC_CHECK(x.source_id==y.source_id&&x.kind==y.kind&&same_text_ref(x.label,y.label)&&same_text_ref(x.compat_sample,y.compat_sample)&&x.compat_sample_present==y.compat_sample_present&&x.samples_begin==y.samples_begin&&x.sample_count==y.sample_count&&x.annotations_begin==y.annotations_begin&&x.annotation_count==y.annotation_count);
  for(size_t site=0;site<f.sites();++site){bool ap{},bp{};int32_t av{},bv{};GP_CALL(a.genome_storage.lookup(x.genome,int32_t(site+1),ap,av,err));GP_CALL(b.genome_storage.lookup(y.genome,int32_t(site+1),bp,bv,err));NC_CHECK((ap?av:base(f.reference[site]))==(bp?bv:base(f.reference[site])));}}
 for(size_t i=0;i<a.edges.size();++i){const auto x=a.edges[i],y=b.edges[i];NC_CHECK(x.source_id==y.source_id&&x.parent==y.parent&&x.child==y.child&&x.clade==y.clade&&x.mutation_begin==y.mutation_begin&&x.mutation_count==y.mutation_count&&x.weight==y.weight);}
}
uint64_t leaf_set(const graph& g,uint64_t node){if(g.nodes[node].kind==node_kind::leaf)return uint64_t{1}<<node;uint64_t set{};for(size_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==node)set|=leaf_set(g,g.edges[e].child);return set;}
size_t partition(const graph& g,size_t node,uint64_t* parts){uint64_t clades[max_edges]{};size_t count{};for(size_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==node){size_t k{};while(k<count&&clades[k]!=g.edges[e].clade)++k;if(k==count){clades[count]=g.edges[e].clade;parts[count++]=leaf_set(g,g.edges[e].child);}else NC_CHECK(parts[k]==leaf_set(g,g.edges[e].child));}
 for(size_t i=0;i<count;++i)for(size_t j=i+1;j<count;++j)if(parts[j]<parts[i]){const auto t=parts[i];parts[i]=parts[j];parts[j]=t;}return count;}
void canonical_unique(const fixture& f,const graph& g,error& err){for(size_t a=0;a<g.nodes.size();++a)for(size_t b=a+1;b<g.nodes.size();++b)if(g.nodes[a].kind==node_kind::inner&&g.nodes[b].kind==node_kind::inner){uint64_t pa[max_edges]{},pb[max_edges]{};const auto ac=partition(g,a,pa),bc=partition(g,b,pb);bool equal=ac==bc;for(size_t p=0;p<ac&&equal;++p)equal&=pa[p]==pb[p];
 for(size_t s=0;s<f.sites()&&equal;++s){bool ap{},bp{};int32_t av{},bv{};GP_CALL(g.genome_storage.lookup(g.nodes[a].genome,int32_t(s+1),ap,av,err));GP_CALL(g.genome_storage.lookup(g.nodes[b].genome,int32_t(s+1),bp,bv,err));equal&=(ap?av:base(f.reference[s]))==(bp?bv:base(f.reference[s]));}NC_CHECK(!equal);}}
bool family(const graph& g,uint64_t parent,const uint64_t* expected,size_t count){
 uint64_t group=UINT64_MAX;for(size_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==parent&&g.edges[e].child==expected[0])group=g.edges[e].clade;
 if(group==UINT64_MAX)return false;size_t actual{};for(size_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==parent&&g.edges[e].clade==group){++actual;bool found=false;for(size_t i=0;i<count;++i)found|=g.edges[e].child==expected[i];if(!found)return false;}return actual==count;
}
void families_match(const graph& g,const native_grammar_patch_report& r,bool multiple,bool side){
 const uint64_t a[]{4,8},b[]{5},c[]{6,9},inner[]{r.inner};
 NC_CHECK(family(g,r.inner,side?b:a,side?1u:(multiple?2u:1u))&&family(g,r.inner,c,multiple?2:1));
 NC_CHECK(family(g,r.root,inner,1)&&family(g,r.root,side?a:b,side?(multiple?2u:1u):1u));
 uint64_t p[max_edges]{};NC_CHECK(partition(g,r.inner,p)==2&&partition(g,r.root,p)==2);
}
void price_new_root(const fixture& f,const graph& source,const graph& patched,const native_grammar_patch_report& r,const oracle_result& whole,bool side,error& err){
 memory_budget inside_memory{32*mib},scratch{32*mib},outside_memory{32*mib};dag_fitch_chart inside;dag_fitch_chart_metrics m{};GP_CALL(inside.initialize(source,source,inside_memory,scratch,chart_limits(),m,err));GP_CALL(inside.solve(scratch,m,err));NC_CHECK(m.completed&&m.optimal);native_grammar_outside outside;native_grammar_outside_report report{};GP_CALL(outside.initialize(source,source,inside,{1,0},outside_memory,scratch,outside_limits(),report,err));NC_CHECK(report.completed);
 const auto after=graph_fixture(f,patched);size_t t{};while(t<whole.count&&!has(whole.trees[t].edges,r.attachment_edge))++t;NC_CHECK(t<whole.count);const auto p=enumerate_profile(after,descendants(after,whole.trees[t].edges,r.root),r.root);NC_CHECK(p.base==1&&p.masks[0]==(side?1u:3u));dag_fitch_chart_pattern_descriptor d[max_sites]{};const auto count=patterns(inside,d,err);uint8_t masks[max_sites]{};compressed_masks(p,d,count,masks);native_grammar_outside_query q{};GP_CALL(outside.query(source,source,inside,p.base,masks,count,q,err));NC_CHECK(q.complete&&q.exact&&q.upper_bound==(side?2u:1u));const auto old=exhaustive(f);NC_CHECK((q.upper_bound<old.minimum?q.upper_bound:old.minimum)==whole.minimum&&!scratch.current());
}
void patches(){
 for(unsigned families=0;families<2;++families)for(unsigned side=0;side<2;++side){stage="patch-direct-three-blocks-and-whole-families";const auto f=three_blocks(families);memory_budget source_memory{32*mib},output_memory{32*mib},query{32*mib};graph source,output;error err{};build_fixture(f,source_memory,source,err);const auto old=exhaustive(f);NC_CHECK(old.minimum==2&&old.count==(families?4u:1u));const auto before=fingerprint(source);
  native_grammar_patch_report r{};GP_CALL(patch_native_grammar(source,request(side?native_grammar_reassociation::b_with_c:native_grammar_reassociation::a_with_c),output,options(output_memory),query,patch_limits(),r,err));NC_CHECK(r.completed&&r.changed&&r.prefix_preserved&&r.observations_preserved&&r.single_port&&r.canonical_keys_unique&&r.added_nodes==2&&r.added_edges==(families?7u:5u));prefix(f,source,output,err);canonical_unique(f,output,err);families_match(output,r,families,side);exact_leaf_observations(f,output,err);NC_CHECK(fingerprint(source)==before&&!query.current());
  const auto all=exhaustive(graph_fixture(f,output));price_new_root(f,source,output,r,all,side,err);NC_CHECK(all.count==2*old.count&&all.minimum==(side?2u:1u));for(size_t t=0;t<old.count;++t){bool preserved=false;for(size_t u=0;u<all.count;++u)preserved|=old.trees[t].edges==all.trees[u].edges;NC_CHECK(preserved);}
  size_t old_parent_additions{};for(size_t e=source.edges.size();e<output.edges.size();++e)if(output.edges[e].parent<source.nodes.size()){++old_parent_additions;NC_CHECK(output.edges[e].parent==1&&output.edges[e].clade==0&&output.edges[e].child==r.root);}NC_CHECK(old_parent_additions==1&&r.attachment_edge>=source.edges.size());
  for(size_t t=0;t<all.count;++t)NC_CHECK(has(all.trees[t].edges,0)&&has(all.trees[t].edges,2));
 }
}
void collisions(){
 for(unsigned kind=1;kind<=2;++kind){stage="patch-canonical-collision-refusal-and-sufficient-reuse";const auto f=three_blocks(true,kind);memory_budget source_memory{32*mib},output_memory{32*mib},query{32*mib};graph source,output;error err{};build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);native_grammar_patch_report r{};
  const auto ok=patch_native_grammar(source,request(),output,options(output_memory),query,patch_limits(),r,err);NC_CHECK(fingerprint(source)==before&&!query.current());
  if(kind==1){NC_CHECK(!ok&&!r.completed&&r.stop==native_grammar_patch_stop::unsupported);}
  else{NC_CHECK(ok&&r.completed&&!r.changed&&r.reused_root&&r.reused_inner&&r.root==11&&r.inner==10&&!r.added_nodes&&!r.added_edges);prefix(f,source,output,err);canonical_unique(f,output,err);const auto truth=exhaustive(graph_fixture(f,output));NC_CHECK(truth.count==8&&truth.minimum==1);}
 }
}
void refusals(){
 for(unsigned kind=0;kind<7;++kind){stage="patch-caps-invalid-ports-and-cancellation";const auto f=three_blocks();memory_budget source_memory{32*mib},output_memory{32*mib},query{32*mib};graph source,output;error err{};build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);native_grammar_patch_report r{};auto limits=patch_limits();auto req=request();ogi::stop_source stop;
  if(kind==0)limits.max_output_nodes=f.node_count;if(kind==1)limits.max_work=1;if(kind==2)NC_CHECK(stop.request_stop());if(kind==3)req.nested_edge=0;if(kind==4)req.clade=99;if(kind==5)limits.max_source_nodes=f.node_count-1;
  auto out=options(kind==6?source_memory:output_memory);NC_CHECK(!patch_native_grammar(source,req,output,out,query,limits,r,err,stop.get_token())&&!r.completed&&fingerprint(source)==before&&!query.current());if(kind==2)NC_CHECK(r.cancelled);
 }
}
void owned_tree_and_selection_refusals(){
 stage="patch-owned-whole-tree-after-providers-retire";const auto f=three_blocks(true);memory_budget output_memory{32*mib},query{32*mib};graph output;buffer<uint64_t> node_map{output_memory},edge_map{output_memory};error err{};
 {memory_budget source_memory{32*mib},patch_memory{32*mib};graph source,patched;build_fixture(f,source_memory,source,err);native_grammar_patch_report r{};GP_CALL(patch_native_grammar(source,request(),patched,options(patch_memory),query,patch_limits(),r,err));const auto truth=exhaustive(graph_fixture(f,patched));NC_CHECK(truth.minimum==1);const auto selected_mask=truth.witness;uint64_t selected[max_edges]{};size_t count{};for(size_t e=0;e<patched.edges.size();++e)if(has(selected_mask,e))selected[count++]=e;
  native_grammar_tree_report emitted{};GP_CALL(emit_native_grammar_tree(patched,selected,count,output,options(output_memory),query,tree_limits(),emitted,err,&node_map,&edge_map));NC_CHECK(emitted.completed&&emitted.observations_preserved&&emitted.maps_ready&&node_map.size()==output.nodes.size()&&edge_map.size()==output.edges.size()&&!query.current());
  for(unsigned kind=0;kind<3;++kind){memory_budget bad_memory{32*mib};graph bad;native_grammar_tree_report br{};uint64_t list[max_edges]{};size_t n=count;for(size_t i=0;i<n;++i)list[i]=selected[i];if(kind==0)--n;if(kind==1)list[n++]=selected[0];if(kind==2){list[n++]=1;NC_CHECK(!has(selected_mask,1));}
   NC_CHECK(!emit_native_grammar_tree(patched,list,n,bad,options(bad_memory),query,tree_limits(),br,err)&&!br.completed&&!query.current());}
 }
 GP_CALL(validate_semantics(output,options(output_memory),err));exact_leaf_observations(f,output,err);const auto truth=exhaustive(graph_fixture(f,output));NC_CHECK(truth.count==1&&truth.minimum==1&&truth.fixed_minimum==2);
}
}
int main(){patches();collisions();refusals();owned_tree_and_selection_refusals();puts("grammar native patch independent fixtures passed");}
