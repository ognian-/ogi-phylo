#pragma once
#include "../grammar_native_port_original/fixtures.hpp"
namespace grammar_reuse_test {
using namespace grammar_port_test;
// Sufficient canonical I/G have actual extra complete profiles, not only ties.
inline fixture canonical_extras(){
 fixture f{"canonical-reused-inner-root-extra-profiles","C",18};
 add(f,0,1,0);add(f,1,2,0);add(f,1,9,0);add(f,1,15,1);
 add(f,2,3,0);add(f,2,14,1);add(f,3,4,0);add(f,3,13,1);
 add(f,4,6,0);add(f,4,11,1);add(f,6,10,0);add(f,6,12,1);
 add(f,5,7,0);add(f,5,12,1);add(f,7,10,0);add(f,7,11,1);
 add(f,8,4,0);add(f,8,5,0);add(f,8,14,1);add(f,9,8,0);add(f,9,13,1);add(f,9,17,0);add(f,17,7,0);add(f,17,16,1);add(f,16,12,0);add(f,16,14,1);
 const char* names[]{"a0","a1","a2","b","c","d"};const char* states[]{"A","A","C","A","C","C"};
 for(size_t i=0;i<6;++i){f.names[10+i]=names[i];f.states[10+i]=states[i];}return f;
}
inline fixture weighted_three_blocks(){auto f=three_blocks(true);f.name="weighted-fresh-three-blocks";f.reference="CCGA";f.states[4]=f.states[6]="AAAA";f.states[5]=f.states[7]="CCCA";return f;}
inline fixture multiprofile_family(){auto f=canonical_extras();add(f,3,5,0);return f;}
inline native_grammar_patch_request extras_request(){return {.parent=1,.clade=0,.root=2,.nested_edge=4,.reassociation=native_grammar_reassociation::a_with_c};}
struct function_rows {raw_profile rows[64]{};size_t count{};};
inline bool masks_equal(const raw_profile& a,const raw_profile& b,size_t sites){for(size_t i=0;i<sites;++i)if(a.masks[i]!=b.masks[i])return false;return true;}
inline void keep(function_rows& out,raw_profile p,size_t sites){size_t i{};while(i<out.count&&!masks_equal(out.rows[i],p,sites))++i;if(i==out.count){NC_CHECK(i<64);out.rows[out.count++]=p;}else if(p.base<out.rows[i].base)out.rows[i]=p;}
inline function_rows exact_function(const fixture& f,size_t root){const auto whole=exhaustive(f);function_rows out;
 for(size_t t=0;t<whole.count;++t)if(has(whole.trees[t].nodes,root))keep(out,enumerate_profile(f,descendants(f,whole.trees[t].edges,root),root),f.sites());return out;
}
inline bool same_function(const function_rows& a,const function_rows& b,size_t sites){if(a.count!=b.count)return false;for(size_t i=0;i<a.count;++i){bool found=false;for(size_t j=0;j<b.count;++j)found|=same_profile(a.rows[i],b.rows[j],sites);if(!found)return false;}return true;}
inline function_rows cold_function(const graph& actual,const fixture& observed,size_t root,error& err){
 memory_budget owner{32*mib},scratch{32*mib};dag_fitch_chart chart;dag_fitch_chart_metrics m{};GP_CALL(chart.initialize(actual,actual,owner,scratch,chart_limits(),m,err));GP_CALL(chart.solve(scratch,m,err));NC_CHECK(m.completed&&m.optimal);dag_fitch_chart_node_metrics node{};GP_CALL(chart.inspect_node(root,node,err));NC_CHECK(node.frontier_complete);function_rows out;
 for(size_t r=0;r<node.frontier_rows;++r){dag_fitch_chart_frontier_row row{};GP_CALL(chart.inspect_frontier(root,r,row,err));dag_fitch_chart_profile_cell cells[max_sites]{};size_t copied{};GP_CALL(chart.copy_profile(root,r,0,cells,max_sites,copied,err));raw_profile p{};p.base=row.baseline;
  for(size_t s=0;s<observed.sites();++s){size_t pattern=copied;for(size_t k=0;k<copied;++k){const auto rep=cells[k].representative_site-1;bool equal=observed.reference[s]==observed.reference[rep];for(size_t n=0;n<observed.node_count&&equal;++n)if(observed.leaf(n))equal&=observed.sequence(n)[s]==observed.sequence(n)[rep];if(equal){pattern=k;break;}}NC_CHECK(pattern<copied);p.masks[s]=cells[pattern].mask;}keep(out,p,observed.sites());}
 return out;
}
inline bool same_tree(const fixture& a,uint64_t ae,size_t an,const fixture& b,uint64_t be,size_t bn){
 if(a.leaf(an)||b.leaf(bn))return a.leaf(an)&&b.leaf(bn)&&strcmp(a.names[an],b.names[bn])==0;
 size_t ac[max_nodes]{},bc[max_nodes]{},na{},nb{};for(size_t e=0;e<a.edge_count;++e)if(has(ae,e)&&a.edges[e].parent==an)ac[na++]=a.edges[e].child;for(size_t e=0;e<b.edge_count;++e)if(has(be,e)&&b.edges[e].parent==bn)bc[nb++]=b.edges[e].child;if(na!=nb)return false;bool used[max_nodes]{};for(size_t i=0;i<na;++i){bool found=false;for(size_t j=0;j<nb;++j)if(!used[j]&&same_tree(a,ae,ac[i],b,be,bc[j])){used[j]=true;found=true;break;}if(!found)return false;}return true;
}
inline bool same_span(const fixture& a,const fixture& b){const auto aa=exhaustive(a),bb=exhaustive(b);for(size_t i=0;i<aa.count;++i){bool found=false;for(size_t j=0;j<bb.count;++j)found|=same_tree(a,aa.trees[i].edges,0,b,bb.trees[j].edges,0);if(!found)return false;}for(size_t i=0;i<bb.count;++i){bool found=false;for(size_t j=0;j<aa.count;++j)found|=same_tree(a,aa.trees[j].edges,0,b,bb.trees[i].edges,0);if(!found)return false;}return true;}
inline void preserve(const fixture& f,const graph& a,const graph& b,error& err){NC_CHECK(b.nodes.size()>=a.nodes.size()&&b.edges.size()>=a.edges.size());
 for(size_t i=0;i<a.edges.size();++i){const auto x=a.edges[i],y=b.edges[i];NC_CHECK(x.parent==y.parent&&x.child==y.child&&x.clade==y.clade&&x.source_id==y.source_id&&x.weight==y.weight&&x.mutation_begin==y.mutation_begin&&x.mutation_count==y.mutation_count);}
 for(size_t i=0;i<a.strings.size();++i)NC_CHECK(a.strings[i]==b.strings[i]);for(size_t i=0;i<a.alleles.size();++i)NC_CHECK(a.alleles[i]==b.alleles[i]);
 for(size_t i=0;i<a.samples.size();++i)NC_CHECK(a.samples[i].offset==b.samples[i].offset&&a.samples[i].size==b.samples[i].size);for(size_t i=0;i<a.annotations.size();++i)NC_CHECK(a.annotations[i].offset==b.annotations[i].offset&&a.annotations[i].size==b.annotations[i].size);
 for(size_t i=0;i<a.mutations.size();++i){const auto x=a.mutations[i],y=b.mutations[i];NC_CHECK(x.position==y.position&&x.parent==y.parent&&x.reference==y.reference&&x.has_reference==y.has_reference&&x.alleles_begin==y.alleles_begin&&x.allele_count==y.allele_count&&x.chromosome.offset==y.chromosome.offset&&x.chromosome.size==y.chromosome.size);}
 for(size_t n=0;n<a.nodes.size();++n){const auto x=a.nodes[n],y=b.nodes[n];NC_CHECK(x.source_id==y.source_id&&x.kind==y.kind&&x.label.offset==y.label.offset&&x.label.size==y.label.size&&x.compat_sample.offset==y.compat_sample.offset&&x.compat_sample.size==y.compat_sample.size&&x.compat_sample_present==y.compat_sample_present&&x.samples_begin==y.samples_begin&&x.sample_count==y.sample_count&&x.annotations_begin==y.annotations_begin&&x.annotation_count==y.annotation_count);for(size_t site=0;site<f.sites();++site){bool ap{},bp{};int32_t av{},bv{};GP_CALL(a.genome_storage.lookup(x.genome,int32_t(site+1),ap,av,err));GP_CALL(b.genome_storage.lookup(y.genome,int32_t(site+1),bp,bv,err));NC_CHECK((ap?av:base(f.reference[site]))==(bp?bv:base(f.reference[site])));}}
 const auto old=exhaustive(graph_fixture(f,a)),now=exhaustive(graph_fixture(f,b));for(size_t t=0;t<old.count;++t){bool found=false;for(size_t j=0;j<now.count;++j)found|=old.trees[t].edges==now.trees[j].edges;NC_CHECK(found);}exact_leaf_observations(f,b,err);
}

}
