// Independent original-column scalar oracle; current production bodies unread.
#include "fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/native_context_witness.hpp>
#include <ogi_phylo/native_chart_part.hpp>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>
namespace {
using namespace grammar_continuation_test;
constexpr size_t node_cap=32,edge_cap=64;
uint64_t assigned_edges(const graph&,const fixture&,uint64_t&,error&);
bool same_payload(const graph&,const edge&,const graph&,const edge&);
void source_map_member(const graph& source,const graph& tree,const buffer<uint64_t>& nodes,const buffer<uint64_t>& edges,size_t sites,memory_budget& query_owner,error& err){
 NC_CHECK(tree.nodes.size()==source.nodes.size()&&tree.edges.size()==source.edges.size()&&nodes.size()==tree.nodes.size()&&edges.size()==tree.edges.size()&&tree.root<tree.nodes.size()&&nodes[tree.root]==source.root);
 NC_CHECK(text_equal(source,source.reference_id,tree,tree.reference_id)&&text_equal(source,source.reference_sequence,tree,tree.reference_sequence));bool seen_nodes[node_cap]{},seen_edges[edge_cap]{};NC_CHECK(source.nodes.size()<=node_cap&&source.edges.size()<=edge_cap);
 for(size_t n=0;n<tree.nodes.size();++n){const auto s=nodes[n];NC_CHECK(s<source.nodes.size()&&!seen_nodes[s]);seen_nodes[s]=true;const auto& a=source.nodes[s];const auto& b=tree.nodes[n];NC_CHECK(a.source_id==b.source_id&&a.kind==b.kind&&text_equal(source,a.label,tree,b.label)&&a.compat_sample_present==b.compat_sample_present&&a.sample_count==b.sample_count&&a.annotation_count==b.annotation_count);if(a.compat_sample_present)NC_CHECK(text_equal(source,a.compat_sample,tree,b.compat_sample));for(uint64_t i=0;i<a.sample_count;++i)NC_CHECK(text_equal(source,source.samples[a.samples_begin+i],tree,tree.samples[b.samples_begin+i]));for(uint64_t i=0;i<a.annotation_count;++i)NC_CHECK(text_equal(source,source.annotations[a.annotations_begin+i],tree,tree.annotations[b.annotations_begin+i]));
  for(size_t site=0;site<sites;++site){bool ap{},bp{};int32_t av{},bv{};GP_CALL(source.genome_storage.lookup(a.genome,int32_t(site+1),ap,av,err));GP_CALL(tree.genome_storage.lookup(b.genome,int32_t(site+1),bp,bv,err));const auto ref=base(char(source.strings[source.reference_sequence.offset+site]));NC_CHECK((ap?av:ref)==(bp?bv:ref));}auto cursor=tree.genome_storage.begin(b.genome);genome_entry entry{};while(tree.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=sites);
 }
 for(size_t e=0;e<tree.edges.size();++e){const auto s=edges[e];NC_CHECK(s<source.edges.size()&&!seen_edges[s]);seen_edges[s]=true;const auto& a=source.edges[s];const auto& b=tree.edges[e];NC_CHECK(b.parent<tree.nodes.size()&&b.child<tree.nodes.size()&&nodes[b.parent]==a.parent&&nodes[b.child]==a.child&&a.clade==b.clade&&a.source_id==b.source_id&&same_payload(source,a,tree,b));}
 for(size_t n=0;n<tree.nodes.size();++n)NC_CHECK(tree.nodes[n].incoming_count==(n==tree.root?0:1));GP_CALL(validate_semantics(tree,options(query_owner),err));GP_CALL(validate_genome_consistency(tree,options(query_owner),err));NC_CHECK(!query_owner.current());
}
void sdk_geometry(const fixture& f,const graph& source_graph){
 const auto previous_stage=stage;const auto original_payload=fingerprint(source_graph);stage="continuation-sdk-raw-geometry";error err{};
 memory_budget tree_owner{32*mib},owner{32*mib},query_owner{32*mib},clone_owner{32*mib},poison_owner{32*mib},bad_owner{32*mib};
 graph raw,clone;buffer<uint64_t> node_map{tree_owner},edge_map{tree_owner},clone_nodes{clone_owner},clone_edges{clone_owner};uint64_t selected[edge_cap]{};NC_CHECK(source_graph.edges.size()<=edge_cap);for(size_t e=0;e<source_graph.edges.size();++e)selected[e]=e;
 native_grammar_tree_report emitted{},cloned{};GP_CALL(emit_native_grammar_tree(source_graph,selected,size_t(source_graph.edges.size()),raw,options(tree_owner),query_owner,tree_limits(),emitted,err,&node_map,&edge_map));
 NC_CHECK(emitted.completed&&emitted.observations_preserved&&emitted.maps_ready&&node_map.size()==raw.nodes.size()&&!query_owner.current());
 GP_CALL(emit_native_grammar_tree(source_graph,selected,size_t(source_graph.edges.size()),clone,options(clone_owner),query_owner,tree_limits(),cloned,err,&clone_nodes,&clone_edges));NC_CHECK(cloned.completed&&cloned.observations_preserved&&cloned.maps_ready&&!query_owner.current());const auto raw_payload=fingerprint(raw);
 native_context_witness prepared;native_context_witness_report report{};
 const native_context_witness_limits limits{.max_nodes=32,.max_classes=16,.max_work=50000000};
 GP_CALL(prepared.initialize(raw,owner,query_owner,limits,report,err));NC_CHECK(report.prepared&&prepared.usable()&&prepared.is_for(raw)&&!query_owner.current());
 NC_CHECK(!prepared.is_for(clone));
 source_map_member(source_graph,raw,node_map,edge_map,f.sites(),query_owner,err);source_map_member(source_graph,clone,clone_nodes,clone_edges,f.sites(),query_owner,err);
 auto poisoned=f;for(size_t n=1;n<poisoned.node_count;++n)if(!poisoned.leaf(n))poisoned.states[n]=f.sites()==3?"AAA":"A";
 graph poison;build_fixture(poisoned,poison_owner,poison,err);
 for(size_t n=0;n<raw.nodes.size();++n)if(raw.nodes[n].kind==node_kind::leaf){const auto& leaf=raw.nodes[n];NC_CHECK(leaf.compat_sample_present&&leaf.sample_count==1&&text_equal(raw,leaf.compat_sample,raw,raw.samples[leaf.samples_begin]));}
 const graph* sources[]{&source_graph,&poison};const uint64_t roots[]{2,9};
 for(const graph* source:sources)for(uint64_t root:roots){
  uint64_t direct_work{},extracted_work{},direct=UINT64_MAX,extracted=UINT64_MAX;
  uint64_t expected=UINT64_MAX;for(size_t n=0;n<node_map.size();++n)if(node_map[n]==root){NC_CHECK(expected==UINT64_MAX);expected=n;}NC_CHECK(expected!=UINT64_MAX);
  GP_CALL(prepared.match_clade(*source,root,query_owner,50000000,direct_work,direct,err));NC_CHECK(direct==expected&&!query_owner.current());
  memory_budget part_owner{32*mib};graph part;native_chart_part_extraction_report extraction{};
  GP_CALL(extract_native_chart_part(*source,root,part,options(part_owner),query_owner,
   {.max_source_nodes=32,.max_source_edges=64,.max_part_nodes=32,.max_part_edges=64,.max_part_leaves=9,.max_work=50000000},extraction,err));
  NC_CHECK(extraction.completed&&!query_owner.current());GP_CALL(prepared.match_clade(part,query_owner,50000000,extracted_work,extracted,err));NC_CHECK(extracted==direct&&!query_owner.current());
 }
 auto wrong=f;wrong.states[5]=f.sites()==3?"AAG":"C";graph bad;build_fixture(wrong,bad_owner,bad,err);uint64_t work{},carrier=UINT64_MAX;err={};NC_CHECK(!prepared.match_clade(bad,2,query_owner,50000000,work,carrier,err));NC_CHECK(prepared.usable()&&prepared.is_for(raw)&&!query_owner.current());
 prepared.reset();NC_CHECK(!prepared.usable()&&!owner.current());err={};native_context_witness_report failed{};
 NC_CHECK(!prepared.initialize(raw,owner,query_owner,{.max_nodes=32,.max_classes=16,.max_work=1},failed,err));NC_CHECK(!prepared.usable()&&!owner.current()&&!query_owner.current());prepared.reset();
 err={};GP_CALL(prepared.initialize(clone,owner,query_owner,limits,report,err));NC_CHECK(prepared.is_for(clone)&&!prepared.is_for(raw));prepared.reset();NC_CHECK(!owner.current()&&!query_owner.current());
 uint64_t ua{};err={};const auto literal=assigned_edges(raw,f,ua,err);const auto optimum=whole(f).minimum;NC_CHECK(literal==9*f.sites()&&ua==0&&optimum==4*f.sites()&&literal>optimum&&fingerprint(source_graph)==original_payload&&fingerprint(raw)==raw_payload);
 printf("{\"kind\":\"sdk_geometry_control\",\"columns\":%zu,\"raw_literal_total\":%llu,\"raw_literal_ua\":%llu,\"optimum\":%llu,\"score_authority\":false,\"source_member\":true,\"direct_extracted_equal\":true,\"internal_state_ignored\":true,\"leaf_mismatch_refused\":true,\"compat_sample_aliases\":true,\"identity_guard\":true,\"reset_drained\":true,\"failed_init_drained\":true}\n",f.sites(),(unsigned long long)literal,(unsigned long long)ua,(unsigned long long)optimum);stage=previous_stage;
}
uint64_t assigned_edges(const graph& g,const fixture& f,uint64_t& ua,error& err){
  uint64_t total{};ua=0;
  for(size_t n=0;n<g.nodes.size();++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};
    while(g.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());}
  for(size_t e=0;e<g.edges.size();++e){const auto& edge=g.edges[e];for(size_t s=0;s<f.sites();++s){int32_t states[2]{};const uint64_t nodes[]{edge.parent,edge.child};
    for(size_t k=0;k<2;++k){bool present{};int32_t state{};GP_CALL(g.genome_storage.lookup(g.nodes[nodes[k]].genome,int32_t(s+1),present,state,err));states[k]=present?state:base(f.reference[s]);NC_CHECK(states[k]>=0&&states[k]<4);}
    if(edge.parent==g.root)NC_CHECK(states[0]==base(f.reference[s]));
    const uint64_t change=states[0]!=states[1];total+=change;if(edge.parent==g.root)ua+=change;}}
  return total;
}
void load(const char* path,memory_budget& owner,memory_budget& verify,graph& actual,error& err){
  static uint8_t wire[4*mib];FILE* input=fopen(path,"rb");NC_CHECK(input);const size_t n=fread(wire,1,sizeof wire,input);
  const bool okay=n&&fgetc(input)==EOF&&!ferror(input);const bool closed=fclose(input)==0;NC_CHECK(okay&&closed);
  GP_CALL(load_native({wire,n},options(owner),actual,err));GP_CALL(finalize_graph(actual,options(owner),err));
  GP_CALL(validate_semantics(actual,options(verify),err));GP_CALL(validate_genome_consistency(actual,options(verify),err));NC_CHECK(!verify.current());
}
// save_native writes CURRENT dense IDs, not source provenance. On reload
// source_id names that serialized origin, independently of local table order.
uint64_t dense_origin(const graph& g,uint64_t n){
  NC_CHECK(n<g.nodes.size()&&g.nodes[n].source_id>=0&&uint64_t(g.nodes[n].source_id)<g.nodes.size());
  return uint64_t(g.nodes[n].source_id);
}
uint64_t origin_node(const graph& g,uint64_t origin){
  uint64_t result=UINT64_MAX;
  for(size_t n=0;n<g.nodes.size();++n)if(g.nodes[n].source_id>=0&&uint64_t(g.nodes[n].source_id)==origin){NC_CHECK(result==UINT64_MAX);result=n;}
  NC_CHECK(result!=UINT64_MAX);return result;
}
bool same_payload(const graph& a,const edge& x,const graph& b,const edge& y){
  if(x.weight!=y.weight||x.mutation_count!=y.mutation_count)return false;
  for(uint64_t i=0;i<x.mutation_count;++i){const auto& u=a.mutations[x.mutation_begin+i];const auto& v=b.mutations[y.mutation_begin+i];
    if(u.position!=v.position||u.parent!=v.parent||u.reference!=v.reference||u.has_reference!=v.has_reference||u.allele_count!=v.allele_count||!text_equal(a,u.chromosome,b,v.chromosome))return false;
    for(uint64_t j=0;j<u.allele_count;++j)if(a.alleles[u.alleles_begin+j]!=b.alleles[v.alleles_begin+j])return false;
  }
  return true;
}
void old_span(const graph& old,const graph& now,const fixture& f,error& err){
  NC_CHECK(now.nodes.size()>=old.nodes.size()&&now.nodes.size()<=node_cap&&now.edges.size()>=old.edges.size()&&now.edges.size()<=edge_cap);
  NC_CHECK(text_equal(old,old.reference_id,now,now.reference_id)&&text_equal(old,old.reference_sequence,now,now.reference_sequence));
  uint64_t mapped[node_cap]{};bool origins[node_cap]{},old_origins[node_cap]{},used[edge_cap]{};
  for(size_t n=0;n<now.nodes.size();++n){const auto origin=dense_origin(now,n);NC_CHECK(!origins[origin]);origins[origin]=true;
    auto cursor=now.genome_storage.begin(now.nodes[n].genome);genome_entry entry{};
    while(now.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());
  }
  for(size_t n=0;n<old.nodes.size();++n){const auto origin=dense_origin(old,n);NC_CHECK(!old_origins[origin]);old_origins[origin]=true;
    // Literal requests use original runtime1/2/9. Verify
    // its input wire-origin binding rather than assuming it from table order.
    NC_CHECK(origin==n);mapped[n]=origin_node(now,origin);const auto& a=old.nodes[n];const auto& b=now.nodes[mapped[n]];NC_CHECK(text_equal(old,a.label,now,b.label));
    NC_CHECK(a.kind==b.kind&&a.sample_count==b.sample_count&&a.annotation_count==b.annotation_count&&a.compat_sample_present==b.compat_sample_present);for(uint64_t i=0;i<a.annotation_count;++i)NC_CHECK(text_equal(old,old.annotations[a.annotations_begin+i],now,now.annotations[b.annotations_begin+i]));
    if(a.compat_sample_present)NC_CHECK(text_equal(old,a.compat_sample,now,b.compat_sample));
    for(uint64_t i=0;i<a.sample_count;++i)NC_CHECK(text_equal(old,old.samples[a.samples_begin+i],now,now.samples[b.samples_begin+i]));
    for(size_t site=0;site<f.sites();++site){bool ap{},bp{};int32_t av{},bv{};
      GP_CALL(old.genome_storage.lookup(a.genome,int32_t(site+1),ap,av,err));GP_CALL(now.genome_storage.lookup(b.genome,int32_t(site+1),bp,bv,err));
      NC_CHECK((ap?av:base(f.reference[site]))==(bp?bv:base(f.reference[site])));
    }
  }
  NC_CHECK(now.root==mapped[old.root]);
  for(size_t e=0;e<old.edges.size();++e){const auto& a=old.edges[e];NC_CHECK(a.source_id==int64_t(e));size_t match=now.edges.size();
    for(size_t j=0;j<now.edges.size();++j){const auto& b=now.edges[j];if(!used[j]&&b.parent==mapped[a.parent]&&b.child==mapped[a.child]&&b.clade==a.clade&&same_payload(old,a,now,b)){match=j;break;}}
    NC_CHECK(match<now.edges.size());used[match]=true;
  }
  // New alternatives may extend an old group; a new mandatory product group
  // at an old parent would remove old displays and is forbidden.
  for(size_t e=0;e<now.edges.size();++e)if(!used[e]){const auto& a=now.edges[e];const auto parent=dense_origin(now,a.parent);if(parent<old.nodes.size()){
    NC_CHECK(parent==1&&(a.clade==0||a.clade==1));bool existing{};for(size_t j=0;j<old.edges.size();++j)existing|=dense_origin(old,old.edges[j].parent)==parent&&old.edges[j].clade==a.clade;NC_CHECK(existing);
  }}
}
uint64_t number(const char* text){NC_CHECK(text&&*text);uint64_t n{};for(const char* p=text;*p;++p){NC_CHECK(*p>='0'&&*p<='9');const auto digit=uint64_t(*p-'0');NC_CHECK(n<=(UINT64_MAX-digit)/10);n=n*10+digit;}return n;}
unsigned repeats(const graph& g){NC_CHECK(g.reference_sequence.size==1||g.reference_sequence.size==3);for(size_t s=0;s<g.reference_sequence.size;++s)NC_CHECK(g.strings[g.reference_sequence.offset+s]=='G');return unsigned(g.reference_sequence.size);}
uint64_t edge_origin(const graph& g,size_t e){NC_CHECK(e<g.edges.size()&&g.edges[e].source_id>=0&&uint64_t(g.edges[e].source_id)<g.edges.size());return uint64_t(g.edges[e].source_id);}
void original_binding(const graph& g){NC_CHECK(g.nodes.size()==17&&g.edges.size()==16);for(size_t n=0;n<g.nodes.size();++n)NC_CHECK(dense_origin(g,n)==n);for(size_t e=0;e<g.edges.size();++e)NC_CHECK(edge_origin(g,e)==e);}
fixture prefix_fixture(const fixture& obs,const graph& g,uint64_t nodes,uint64_t edges,error& err){NC_CHECK(nodes>=17&&nodes<=29&&nodes<=g.nodes.size()&&edges>=16&&edges<=44&&edges<=g.edges.size()&&g.nodes.size()<=node_cap&&g.edges.size()<=edge_cap);fixture out{"current-wire-prefix",obs.reference,size_t(nodes)};bool seen_nodes[node_cap]{},seen_edges[edge_cap]{};size_t node_map[node_cap]{},edge_map[edge_cap]{};
 for(size_t n=0;n<g.nodes.size();++n){const auto origin=dense_origin(g,n);NC_CHECK(!seen_nodes[origin]);seen_nodes[origin]=true;node_map[origin]=n;}for(size_t e=0;e<g.edges.size();++e){const auto origin=edge_origin(g,e);NC_CHECK(!seen_edges[origin]);seen_edges[origin]=true;edge_map[origin]=e;}NC_CHECK(dense_origin(g,g.root)==0);
 for(size_t n=0;n<nodes;++n){NC_CHECK(seen_nodes[n]);const auto& a=g.nodes[node_map[n]];if(a.kind==node_kind::leaf){size_t k{};while(k<obs.node_count&&(!obs.leaf(k)||!g.text_equal(a.compat_sample,{reinterpret_cast<const uint8_t*>(obs.names[k]),strlen(obs.names[k])})))++k;NC_CHECK(k<obs.node_count&&n==k);out.names[n]=obs.names[k];out.states[n]=obs.states[k];}else for(size_t s=0;s<obs.sites();++s){bool present{};int32_t value{};GP_CALL(g.genome_storage.lookup(a.genome,int32_t(s+1),present,value,err));NC_CHECK((present?value:base(obs.reference[s]))==2);}}
 for(size_t e=0;e<edges;++e){NC_CHECK(seen_edges[e]);const auto a=g.edges[edge_map[e]];const auto p=dense_origin(g,a.parent),c=dense_origin(g,a.child);NC_CHECK(p<nodes&&c<nodes&&a.clade<(p==0?1u:(p==1?3u:2u)));add(out,p,c,a.clade);}for(size_t n=0;n<nodes;++n)if(!out.leaf(n)){size_t groups{},last=SIZE_MAX;for(size_t group=0;group<3;++group){size_t count{};for(size_t e=0;e<out.edge_count;++e)count+=out.edges[e].parent==n&&out.edges[e].clade==group;if(count){++groups;last=group;if(n!=1)NC_CHECK(count==1);}}NC_CHECK(n==0?(groups==1&&last==0):(n==1?(groups==3&&last==2):(groups==2&&last==1)));}NC_CHECK(leaves(out,1)==((uint64_t{1}<<5)|(uint64_t{1}<<6)|(uint64_t{1}<<7)|(uint64_t{1}<<8)|(uint64_t{1}<<12)|(uint64_t{1}<<13)|(uint64_t{1}<<14)|(uint64_t{1}<<15)|(uint64_t{1}<<16)));return out;
}
size_t child(const fixture& f,size_t node,uint64_t clade){size_t result=SIZE_MAX;for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==node&&f.edges[e].clade==clade){NC_CHECK(result==SIZE_MAX);result=f.edges[e].child;}NC_CHECK(result!=SIZE_MAX);return result;}
void terminal_blocks(const fixture& f,size_t root,uint64_t expanded,native_grammar_patch_block* out,size_t& count,size_t& seen){++seen;for(size_t clade=0;clade<2;++clade){const auto n=child(f,root,clade);if(has(expanded,n))terminal_blocks(f,n,expanded,out,count,seen);else{NC_CHECK(count<4);out[count++]={root,clade};}}}
fixture hypothesis(const fixture& f,native_grammar_patch_request req){NC_CHECK(req.parent==1&&req.clade<2&&req.root<f.node_count);bool attached=false;for(size_t e=0;e<f.edge_count;++e)attached|=f.edges[e].parent==req.parent&&f.edges[e].clade==req.clade&&f.edges[e].child==req.root;NC_CHECK(attached);const auto region=leaves(f,req.root);NC_CHECK(__builtin_popcountll(region)==4);auto out=f;const auto n=out.node_count;
 if(req.kind==native_grammar_patch_kind::four_block){NC_CHECK(req.topology<15&&req.nested_edge<f.edge_count&&req.second_nested_edge<f.edge_count&&req.nested_edge!=req.second_nested_edge);const auto a=f.edges[req.nested_edge],b=f.edges[req.second_nested_edge];NC_CHECK(a.child!=b.child&&a.child!=req.root&&b.child!=req.root);const auto expanded=(uint64_t{1}<<req.root)|(uint64_t{1}<<a.child)|(uint64_t{1}<<b.child);NC_CHECK(has(expanded,a.parent)&&has(expanded,b.parent));native_grammar_patch_block blocks[4]{};size_t count{},seen{};terminal_blocks(f,req.root,expanded,blocks,count,seen);NC_CHECK(count==4&&seen==3);uint64_t covered{};for(size_t i=0;i<4;++i){const auto bits=leaves(f,child(f,blocks[i].parent,blocks[i].clade));NC_CHECK(bits&&!(bits&covered));covered|=bits;}NC_CHECK(covered==region);out.node_count+=3;NC_CHECK(out.node_count<=max_nodes);for(size_t i=0;i<3;++i)for(size_t group=0;group<2;++group){const auto t=descriptors[req.topology][i][group];add(out,n+i,t<4?child(f,blocks[t].parent,blocks[t].clade):n+t-4,group);}}
 else{const size_t count=req.kind==native_grammar_patch_kind::donor_join?2:3;NC_CHECK(req.kind==native_grammar_patch_kind::donor_join||req.kind==native_grammar_patch_kind::donor_fragment);uint64_t combined{};for(size_t i=0;i<count;++i){NC_CHECK(req.donors[i].parent<f.node_count);const auto bits=leaves(f,child(f,req.donors[i].parent,req.donors[i].clade));NC_CHECK(bits&&bits!=region&&!(bits&~region)&&!(bits&combined));combined|=bits;}NC_CHECK(combined==region);out.node_count+=count-1;NC_CHECK(out.node_count<=max_nodes);if(count==2){add(out,n,child(f,req.donors[0].parent,req.donors[0].clade),0);add(out,n,child(f,req.donors[1].parent,req.donors[1].clade),1);}else{NC_CHECK(req.topology<3);const uint8_t forms[3][2][2]{{{0,1},{3,2}},{{0,2},{3,1}},{{1,2},{3,0}}};for(size_t i=0;i<2;++i)for(size_t group=0;group<2;++group){const auto t=forms[req.topology][i][group];add(out,n+i,t==3?n:child(f,req.donors[t].parent,req.donors[t].clade),group);}}}
 add(out,req.parent,out.node_count-1,req.clade);return out;
}
void print_rows(const function_rows& rows,size_t sites,bool compressed){putchar('[');for(size_t i=0;i<rows.count;++i){if(i)putchar(',');printf("{\"baseline\":%llu,\"masks\":[",(unsigned long long)rows.rows[i].base);for(size_t s=0;s<(compressed?1:sites);++s){if(s)putchar(',');printf("%u",unsigned(rows.rows[i].masks[s]));}printf("]}");}putchar(']');}
void retained_rows(const fixture& model,const dag_fitch_chart& chart,uint64_t root,size_t sites,function_rows& out,uint64_t& imported,error& err){
 dag_fitch_chart_node_metrics node{};GP_CALL(chart.inspect_node(root,node,err));NC_CHECK(node.frontier_complete&&node.frontier_rows==1);
 const auto mathematical=function(model,root);
 for(uint64_t r=0;r<node.frontier_rows;++r){dag_fitch_chart_frontier_row row{};dag_fitch_chart_profile_cell cells[max_sites]{};size_t copied{};GP_CALL(chart.inspect_frontier(root,r,row,err));GP_CALL(chart.copy_profile(root,r,0,cells,max_sites,copied,err));NC_CHECK(copied==1&&cells[0].representative_site==1&&cells[0].reference==2&&cells[0].weight==sites);raw_profile p{};p.base=row.baseline;for(size_t s=0;s<sites;++s)p.masks[s]=cells[0].mask;bool member=false;for(size_t i=0;i<mathematical.count;++i)member|=same_profile(p,mathematical.rows[i],sites);NC_CHECK(member);keep(out,p,sites);++imported;}
}
void print_retained_response(const fixture& f,const fixture& candidate,native_grammar_patch_request req){
 harness current{f},trial{candidate};auto& err=current.err;function_rows united{},function{};uint64_t roots{},imported{},trial_imported{};
 for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==req.parent&&f.edges[e].clade==req.clade){++roots;retained_rows(f,current.inside,f.edges[e].child,f.sites(),united,imported,err);}
 retained_rows(candidate,trial.inside,candidate.node_count-1,f.sites(),function,trial_imported,err);NC_CHECK(roots&&imported==roots&&trial_imported==1);
 printf(",\"current_roots\":%llu,\"current_imported_rows\":%llu,\"retained_current_rows\":",(unsigned long long)roots,(unsigned long long)imported);print_rows(united,f.sites(),true);printf(",\"retained_trial_rows\":");print_rows(function,f.sites(),true);
}
int query(int argc,char** argv){NC_CHECK(argc==19);stage="continuation-independent-current-prefix-query";memory_budget om{32*mib},cm{32*mib},verify{32*mib};graph original,current;error err{};load(argv[2],om,verify,original,err);load(argv[3],cm,verify,current,err);original_binding(original);const auto observed=siblings(repeats(original));exact_leaf_observations(observed,original,err);exact_leaf_observations(observed,current,err);old_span(original,current,observed,err);const auto n=number(argv[4]),e=number(argv[5]);const auto f=prefix_fixture(observed,current,n,e,err);native_grammar_patch_request req{};req.parent=number(argv[6]);req.clade=number(argv[7]);req.root=number(argv[8]);if(!strcmp(argv[9],"four"))req.kind=native_grammar_patch_kind::four_block;else if(!strcmp(argv[9],"join"))req.kind=native_grammar_patch_kind::donor_join;else{NC_CHECK(!strcmp(argv[9],"fragment"));req.kind=native_grammar_patch_kind::donor_fragment;}
 req.topology=number(argv[10]);req.nested_edge=number(argv[11]);req.second_nested_edge=number(argv[12]);for(size_t i=0;i<3;++i)req.donors[i]={number(argv[13+2*i]),number(argv[14+2*i])};const auto u=hypothesis(f,req);const auto root=u.node_count-1;const auto fn=function(u,root);NC_CHECK(fn.count==1);for(size_t s=0;s<observed.sites();++s)NC_CHECK(fn.rows[0].masks[s]==fn.rows[0].masks[0]);
 printf("{\"kind\":\"literal_query\",\"complete\":true,\"current_value\":%llu,\"exact_value\":%llu,\"proper_rows\":%zu,\"original_sites\":%zu,\"patterns\":1,\"pattern_weight\":%zu,\"current_nodes\":%llu,\"current_edges\":%llu,\"parent\":%llu,\"clade\":%llu,\"root\":%llu,\"operator\":\"%s\",\"topology\":%llu,\"nested_edge\":%llu,\"second_nested_edge\":%llu",(unsigned long long)whole(f).minimum,(unsigned long long)through(u,root),fn.count,observed.sites(),observed.sites(),(unsigned long long)n,(unsigned long long)e,(unsigned long long)req.parent,(unsigned long long)req.clade,(unsigned long long)req.root,argv[9],(unsigned long long)req.topology,(unsigned long long)req.nested_edge,(unsigned long long)req.second_nested_edge);for(size_t i=0;i<3;++i)printf(",\"donor%zu_parent\":%llu,\"donor%zu_clade\":%llu",i,(unsigned long long)req.donors[i].parent,i,(unsigned long long)req.donors[i].clade);printf(",\"rows\":");print_rows(fn,observed.sites(),true);printf(",\"raw_rows\":");print_rows(fn,observed.sites(),false);print_retained_response(f,u,req);printf("}\n");return 0;
}
void emit_model(unsigned count){const fixture frames[]{siblings(count),after_a(count),after_b(siblings(count)),after_b(after_a(count))};const char* names[]{"base","a","b","ab"};const uint64_t expected[]{4,4,4,3};for(size_t k=0;k<4;++k){const auto all=whole(frames[k]);const auto brute=exhaustive(frames[k]);NC_CHECK(all.minimum==expected[k]*count&&brute.minimum==all.minimum&&brute.count==all.count);for(size_t i=0;i<all.count;++i){bool found=false;for(size_t j=0;j<brute.count;++j)if(all.trees[i].edges==brute.trees[j].edges){found=true;NC_CHECK(all.trees[i].total==brute.trees[j].score);}NC_CHECK(found);}const auto fn=function(frames[k],1);printf("{\"kind\":\"literal_model\",\"case\":\"%s\",\"source_nodes\":%zu,\"source_edges\":%zu,\"source_parses\":%zu,\"value\":%llu,\"original_sites\":%u,\"parent_rows\":",names[k],frames[k].node_count,frames[k].edge_count,all.count,(unsigned long long)all.minimum,count);print_rows(fn,count,false);printf("}\n");}
 const auto before=function(frames[2],18),fresh=function(frames[3],21);NC_CHECK(before.count==1&&same_function(before,fresh,count)&&before.rows[0].base==count&&before.rows[0].masks[0]==3&&through(frames[2],18)==4*count&&through(frames[3],21)==3*count);printf("{\"kind\":\"literal_interaction\",\"complete\":true,\"proper_baseline\":%u,\"proper_mask\":3,\"stale_value\":%u,\"fresh_value\":%u,\"actual_ua\":%u}\n",count,4*count,3*count,count);}
int check(char** argv){stage="continuation-owned-payload-span-language-score-check";memory_budget om{32*mib},fm{32*mib},cm{32*mib},verify{32*mib};graph old,family,context;error err{};load(argv[2],om,verify,old,err);load(argv[3],fm,verify,family,err);load(argv[4],cm,verify,context,err);original_binding(old);const auto observed=siblings(repeats(old));const auto expected=number(argv[5]),expected_ua=number(argv[6]);NC_CHECK(old.nodes.size()==17&&old.edges.size()==16);exact_leaf_observations(observed,old,err);exact_leaf_observations(observed,family,err);exact_leaf_observations(observed,context,err);old_span(old,family,observed,err);NC_CHECK(text_equal(old,old.reference_id,context,context.reference_id)&&text_equal(old,old.reference_sequence,context,context.reference_sequence));const auto a=prefix_fixture(observed,old,17,16,err),b=prefix_fixture(observed,family,family.nodes.size(),family.edges.size(),err),c=graph_fixture(observed,context);const auto at=whole(a),bt=whole(b),ct=whole(c);NC_CHECK(at.count==1&&at.minimum==4*observed.sites()&&ct.count==1&&bt.minimum==ct.minimum&&ct.minimum==expected);for(size_t n=0;n<context.nodes.size();++n)NC_CHECK(context.nodes[n].incoming_count==(n==context.root?0:1));
 bool old_member=false,context_member=false;for(size_t i=0;i<bt.count;++i){old_member|=same_tree(a,at.trees[0].edges,0,b,bt.trees[i].edges,0);context_member|=same_tree(b,bt.trees[i].edges,0,c,ct.trees[0].edges,0);}NC_CHECK(old_member&&context_member);uint64_t ua{};const auto assigned=assigned_edges(context,observed,ua,err);uint64_t stored{},stored_ua{};for(const auto& edge:context.edges){stored+=edge.mutation_count;if(edge.parent==context.root)stored_ua+=edge.mutation_count;}NC_CHECK(assigned==expected&&ua==expected_ua&&ua==observed.sites()&&stored==expected&&stored_ua==expected_ua);
 printf("{\"kind\":\"owned_check\",\"complete\":true,\"observations_preserved\":true,\"old_payload_preserved\":true,\"old_span_preserved\":true,\"context_source_member\":true,\"source_optimum\":%llu,\"context_optimum\":%llu,\"assigned_total\":%llu,\"actual_ua\":%llu,\"stored_total\":%llu,\"stored_ua\":%llu,\"source_parses\":%zu,\"source_nodes\":%zu,\"source_edges\":%zu}\n",(unsigned long long)bt.minimum,(unsigned long long)ct.minimum,(unsigned long long)assigned,(unsigned long long)ua,(unsigned long long)stored,(unsigned long long)stored_ua,bt.count,family.nodes.size(),family.edges.size());return 0;
}
}
namespace {
int check_entry(char** argv){
 stage="continuation-preexisting-span-owned-check";memory_budget om{32*mib},fm{32*mib},cm{32*mib},verify{32*mib};graph old,family,context;error err{};
 load(argv[2],om,verify,old,err);load(argv[3],fm,verify,family,err);load(argv[4],cm,verify,context,err);
 NC_CHECK(old.nodes.size()==22&&old.edges.size()==28);for(size_t n=0;n<old.nodes.size();++n)NC_CHECK(dense_origin(old,n)==n);for(size_t e=0;e<old.edges.size();++e)NC_CHECK(edge_origin(old,e)==e);
 const auto observed=siblings(repeats(old));const auto expected=number(argv[5]),expected_ua=number(argv[6]);NC_CHECK(expected==3*observed.sites()&&expected_ua==observed.sites());
 exact_leaf_observations(observed,old,err);exact_leaf_observations(observed,family,err);exact_leaf_observations(observed,context,err);old_span(old,family,observed,err);
 NC_CHECK(text_equal(old,old.reference_id,context,context.reference_id)&&text_equal(old,old.reference_sequence,context,context.reference_sequence));
 const auto a=prefix_fixture(observed,old,22,28,err),b=prefix_fixture(observed,family,family.nodes.size(),family.edges.size(),err),c=graph_fixture(observed,context),literal=after_b(after_a(repeats(old)));
 const auto at=whole(a),bt=whole(b),ct=whole(c),lt=whole(literal);NC_CHECK(at.count==4&&lt.count==4&&at.minimum==expected&&lt.minimum==expected&&bt.minimum==expected&&ct.count==1&&ct.minimum==expected);
 for(size_t i=0;i<at.count;++i){bool literal_member=false,retained=false;for(size_t j=0;j<lt.count;++j)literal_member|=same_tree(a,at.trees[i].edges,0,literal,lt.trees[j].edges,0);for(size_t j=0;j<bt.count;++j)retained|=same_tree(a,at.trees[i].edges,0,b,bt.trees[j].edges,0);NC_CHECK(literal_member&&retained);}
 bool context_member=false;for(size_t i=0;i<bt.count;++i)context_member|=same_tree(b,bt.trees[i].edges,0,c,ct.trees[0].edges,0);NC_CHECK(context_member);
 for(size_t n=0;n<context.nodes.size();++n)NC_CHECK(context.nodes[n].incoming_count==(n==context.root?0:1));
 uint64_t ua{};const auto assigned=assigned_edges(context,observed,ua,err);uint64_t stored{},stored_ua{};for(const auto& edge:context.edges){stored+=edge.mutation_count;if(edge.parent==context.root)stored_ua+=edge.mutation_count;}NC_CHECK(assigned==expected&&ua==expected_ua&&stored==expected&&stored_ua==expected_ua);
 printf("{\"kind\":\"input_source_check\",\"complete\":true,\"source_optimum\":%llu,\"source_parses\":4,\"all_four_parses_preserved\":true}\n",(unsigned long long)at.minimum);
 printf("{\"kind\":\"owned_check\",\"complete\":true,\"observations_preserved\":true,\"old_payload_preserved\":true,\"old_span_preserved\":true,\"context_source_member\":true,\"source_optimum\":%llu,\"context_optimum\":%llu,\"assigned_total\":%llu,\"actual_ua\":%llu,\"stored_total\":%llu,\"stored_ua\":%llu,\"source_parses\":%zu,\"source_nodes\":%zu,\"source_edges\":%zu}\n",(unsigned long long)bt.minimum,(unsigned long long)ct.minimum,(unsigned long long)assigned,(unsigned long long)ua,(unsigned long long)stored,(unsigned long long)stored_ua,bt.count,family.nodes.size(),family.edges.size());return 0;
}
int export_entry(const char* directory){
 stage="continuation-preexisting-span-export";char sp[4096]{},wp[4096]{},op[4096]{};const int a=snprintf(sp,sizeof sp,"%s/SOURCE.pb",directory),b=snprintf(wp,sizeof wp,"%s/WITNESS.pb",directory),c=snprintf(op,sizeof op,"%s/ORIGINAL.pb",directory);
 if(a<0||b<0||c<0||size_t(a)>=sizeof sp||size_t(b)>=sizeof wp||size_t(c)>=sizeof op||mkdir(directory,0700)!=0)return 2;
 const auto base=siblings(),united=after_b(after_a());const auto all=whole(united),base_all=whole(base);const auto brute=exhaustive(united);NC_CHECK(all.count==4&&brute.count==4&&all.minimum==3&&brute.minimum==3&&base_all.count==1&&base_all.minimum==4);
 bool member=false;for(size_t i=0;i<all.count;++i)member|=same_tree(base,base_all.trees[0].edges,0,united,all.trees[i].edges,0);NC_CHECK(member);
 harness old{base},enriched{united};auto& err=old.err;const auto before=fingerprint(old.source),enriched_before=fingerprint(enriched.source);
 dag_fitch_chart_metrics m{};GP_CALL(enriched.inside.inspect(m,err));NC_CHECK(m.completed&&m.optimal&&m.best_score==3);
 memory_budget sm{32*mib},wm{32*mib},verify{32*mib},writer{mib};graph selected,witness;dag_fitch_chart_witness_metrics emitted{};GP_CALL(old.inside.materialize_source_witness(selected,options(sm),old.scratch,emitted,err));NC_CHECK(emitted.completed&&!old.scratch.current());
 tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(sm),err));fitch_metrics assigned{};GP_CALL(scorer.reassign(witness,options(wm),{},assigned,err));fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify),{},err,&checked));NC_CHECK(checked.score==4&&checked.ua_score==1&&!verify.current());
 exact_leaf_observations(base,witness,err);uint64_t ua{};NC_CHECK(assigned_edges(witness,base,ua,err)==4&&ua==1);
 native_save_metrics ss{},ws{},os{};GP_CALL(save_native(enriched.source,sp,writer,err,ss));GP_CALL(save_native(witness,wp,writer,err,ws));GP_CALL(save_native(old.source,op,writer,err,os));NC_CHECK(!writer.current()&&ss.bytes_written&&ws.bytes_written&&os.bytes_written&&fingerprint(old.source)==before&&fingerprint(enriched.source)==enriched_before);
 printf("{\"kind\":\"entry_fixture_export\",\"complete\":true,\"source_nodes\":22,\"source_edges\":28,\"source_parses\":4,\"source_optimum\":3,\"witness_score\":4,\"witness_ua\":1,\"witness_source_member\":true,\"bootstrap_span_gain\":1,\"interface_lower_bound\":3}\n");return 0;
}
}
int main(int argc,char** argv){if(argc==19&&!strcmp(argv[1],"query"))return query(argc,argv);if(argc==7&&!strcmp(argv[1],"check"))return check(argv);if(argc==7&&!strcmp(argv[1],"check-entry"))return check_entry(argv);if(argc==3&&!strcmp(argv[1],"entry"))return export_entry(argv[2]);if(argc!=2&&!(argc==3&&!strcmp(argv[2],"3")))return 2;const unsigned count=argc==3?3:1;char sp[4096]{},wp[4096]{};const int a=snprintf(sp,sizeof sp,"%s/SOURCE.pb",argv[1]),b=snprintf(wp,sizeof wp,"%s/WITNESS.pb",argv[1]);if(a<0||b<0||size_t(a)>=sizeof sp||size_t(b)>=sizeof wp||mkdir(argv[1],0700)!=0)return 2;
 stage="continuation-literal-fixture-export";emit_model(count);const auto f=siblings(count);harness h{f};auto& err=h.err;sdk_geometry(f,h.source);const auto before=fingerprint(h.source);dag_fitch_chart_metrics m{};GP_CALL(h.inside.inspect(m,err));NC_CHECK(m.completed&&m.optimal&&m.best_score==4*count);memory_budget sm{32*mib},wm{32*mib},verify{32*mib},writer{mib};graph selected,witness;dag_fitch_chart_witness_metrics emitted{};GP_CALL(h.inside.materialize_source_witness(selected,options(sm),h.scratch,emitted,err));NC_CHECK(emitted.completed&&!h.scratch.current());tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(sm),err));fitch_metrics assigned{};GP_CALL(scorer.reassign(witness,options(wm),{},assigned,err));
 fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify),{},err,&checked));NC_CHECK(checked.score==4*count&&checked.ua_score==count&&!verify.current());exact_leaf_observations(f,witness,err);uint64_t ua{};NC_CHECK(assigned_edges(witness,f,ua,err)==4*count&&ua==count);native_save_metrics ss{},ws{};GP_CALL(save_native(h.source,sp,writer,err,ss));GP_CALL(save_native(witness,wp,writer,err,ws));NC_CHECK(!writer.current()&&ss.bytes_written&&ws.bytes_written&&fingerprint(h.source)==before);
 printf("{\"kind\":\"fixture_export\",\"complete\":true,\"source_nodes\":17,\"source_edges\":16,\"source_parses\":1,\"source_optimum\":%u,\"continuation_optimum\":%u,\"sites\":%u,\"patterns\":1,\"pattern_weight\":%u,\"leaves\":9,\"witness_score\":%u,\"witness_ua\":%llu}\n",4*count,3*count,count,count,4*count,(unsigned long long)ua);return 0;
}
