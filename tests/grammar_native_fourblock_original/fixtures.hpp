#pragma once
#include "../grammar_native_reuse_original/fixtures.hpp"
#include <ogi_phylo/native_grammar_profile_bank.hpp>
namespace grammar_four_test {
using namespace grammar_reuse_test;
inline native_grammar_patch_preparation_limits prep_limits(){return {.max_nodes=32,.max_edges=64,.max_work=50000000,.max_attempts=128};}
inline native_grammar_profile_bank_limits bank_limits(){return {.max_nodes=32,.max_edges=64,.max_patterns=16,.max_work=50000000,.max_products=10000,.max_states=10000,.max_choices=10000};}
inline fixture joint(bool families=false,bool metadata=false){fixture f{"four-joint-neutral-root-pool","CCGA",families?12u:10u};
 add(f,0,1,0);add(f,1,2,0);add(f,1,9,1);add(f,2,3,0);add(f,2,4,1);add(f,3,5,0);add(f,3,6,1);add(f,4,7,0);add(f,4,8,1);
 const char* names[]{"a","c","b","d","e"};const char* states[]{"AAAA","CCCA","AAAA","CCCA","CCCA"};for(size_t i=0;i<5;++i){f.names[5+i]=names[i];f.states[5+i]=states[i];}
 if(families){add(f,3,10,0);add(f,10,5,0);add(f,4,11,0);add(f,11,7,0);}if(metadata){f.states[3]="AAAA";f.states[4]="CCCC";f.states[2]="GGGG";}return f;}
inline native_grammar_patch_request four_request(uint64_t form){return {.parent=1,.clade=0,.root=2,.nested_edge=3,.kind=native_grammar_patch_kind::four_block,.second_nested_edge=4,.topology=form};}
inline native_grammar_patch_request extra_request(){return {.parent=1,.clade=0,.root=2,.nested_edge=4,.kind=native_grammar_patch_kind::four_block,.second_nested_edge=6,.topology=10};}
// Extra actual canonical root/inner rows from the older qualified fixture.
inline fixture extras(){auto f=canonical_extras();return f;}
inline fixture collision(bool sufficient,bool unattached=false){auto f=joint(true);f.reference="C";for(size_t n=0;n<f.node_count;++n)if(f.leaf(n))f.states[n]=(n==5||n==7)?"A":"C";f.node_count=15;
 // Node12 is sufficient/insufficient (a,b);13=(c,d);14 is balanced root.
 add(f,12,5,0);add(f,12,7,1);if(sufficient){add(f,12,10,0);add(f,12,11,1);}add(f,13,6,0);add(f,13,8,1);add(f,14,12,0);add(f,14,13,1);
 if(unattached){f.node_count=16;add(f,1,15,0);add(f,15,14,0);}else add(f,1,14,0);return f;}
inline uint16_t signature(const native_grammar_four_block_form& f){uint8_t sets[7]{1,2,4,8};uint16_t result{};for(size_t i=0;i<3;++i){const auto a=f.children[i][0],b=f.children[i][1];NC_CHECK(a<4+i&&b<4+i&&!(sets[a]&sets[b]));sets[4+i]=uint8_t(sets[a]|sets[b]);if(i<2)result|=uint16_t(1u<<sets[4+i]);}NC_CHECK(sets[6]==15);return result;}
inline constexpr uint8_t clades[15][2]{{12,14},{6,14},{10,14},{3,12},{5,10},{6,7},{3,7},{5,7},{9,6},{10,11},{3,11},{9,11},{12,13},{5,13},{9,13}};
inline constexpr uint64_t scores[15]{7,7,7,7,4,7,7,4,7,7,7,7,7,4,7};
}
namespace grammar_four_test {
inline fixture expected_addition(const fixture& base,const native_grammar_four_block_form& form){auto f=base;const auto first=f.node_count;f.node_count+=3;NC_CHECK(f.node_count<=max_nodes);const uint64_t parent[4]{3,3,4,4},clade[4]{0,1,0,1};for(size_t i=0;i<3;++i)for(size_t g=0;g<2;++g){const auto token=form.children[i][g];if(token<4){for(size_t e=0;e<base.edge_count;++e)if(base.edges[e].parent==parent[token]&&base.edges[e].clade==clade[token])add(f,first+i,base.edges[e].child,g);}else add(f,first+i,first+token-4,g);}add(f,1,first+2,0);return f;}
inline function_rows bank_function(native_grammar_profile_bank& bank,const graph& candidate,const fixture& obs,const dag_fitch_chart& basis,uint64_t root,memory_budget& scratch,error& err){const auto actual=graph_fixture(obs,candidate);const auto truth=exhaustive(actual);native_grammar_profile_bank_report report{};GP_CALL(bank.inspect(report,err));NC_CHECK(report.complete&&report.pending&&report.pending_root==root);dag_fitch_chart_pattern_descriptor d[max_sites]{};const auto pc=patterns(basis,d,err);function_rows out;
 for(uint64_t r=0;r<report.pending_rows;++r){native_grammar_profile_bank_row row{};GP_CALL(bank.inspect_pending_row(r,row,err));dag_fitch_chart_profile_cell cells[max_sites]{};size_t count{};GP_CALL(bank.copy_pending_profile(r,0,cells,max_sites,count,err));NC_CHECK(count==pc);raw_profile p{};p.base=row.baseline;for(size_t k=0;k<count;++k)NC_CHECK(cells[k].pattern==d[k].pattern&&cells[k].representative_site==d[k].representative_site&&cells[k].reference==d[k].reference&&cells[k].weight==d[k].weight);
 for(size_t site=0;site<obs.sites();++site){bool found=false;for(size_t k=0;k<count;++k){const auto rep=cells[k].representative_site-1;bool equal=obs.reference[site]==obs.reference[rep];for(size_t n=0;n<obs.node_count&&equal;++n)if(obs.leaf(n))equal&=obs.sequence(n)[site]==obs.sequence(n)[rep];if(equal){p.masks[site]=cells[k].mask;found=true;break;}}NC_CHECK(found);}keep(out,p,obs.sites());
 memory_budget output{32*mib};buffer<uint64_t> edges{output};native_grammar_profile_bank_witness_report wr{};GP_CALL(bank.copy_pending_edges(r,output,scratch,edges,wr,err));NC_CHECK(wr.completed);const auto chosen=edge_mask(edges.data(),edges.size(),candidate.edges.size());NC_CHECK(same_profile(enumerate_profile(actual,chosen,root),p,obs.sites()));bool supported=false;for(size_t t=0;t<truth.count;++t)supported|=has(truth.trees[t].nodes,root)&&descendants(actual,truth.trees[t].edges,root)==chosen;NC_CHECK(supported);
 }NC_CHECK(same_function(out,exact_function(actual,root),obs.sites())&&same_function(out,cold_function(candidate,obs,root,err),obs.sites()));return out;}
}
