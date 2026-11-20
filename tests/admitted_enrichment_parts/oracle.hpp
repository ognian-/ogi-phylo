#pragma once
#include "../bounded_enrichment_round/oracle.hpp"
// Deliberate reuse of independently reviewed tiny exhaustive four-state helpers.
namespace admitted_original {
using namespace bounded_round_original;
inline fixture local_family(){auto f=frontier_profile_choices();f.name="local-reference-UA-competes-with-exterior";f.states[1]="G";return f;}
inline fixture whole_family(){
  const auto local=local_family();fixture f{"whole-exterior-prefers-other-root-mask",local.reference,local.node_count+3};
  add(f,0,1,0);add(f,1,2,0);add(f,1,16,1);add(f,1,17,2);
  for(size_t e=0;e<local.edge_count;++e){const auto a=local.edges[e];if(a.parent)add(f,size_t(a.parent)+1,size_t(a.child)+1,a.clade);}
  for(size_t n=1;n<local.node_count;++n){f.states[n+1]=local.states[n];f.names[n+1]=local.names[n];}
  f.states[1]="T";f.states[2]="G";f.states[16]=f.states[17]="C";f.names[16]="outside-c1";f.names[17]="outside-c2";return f;
}
inline uint64_t closed_nodes(const fixture& f,size_t root){uint64_t nodes=uint64_t{1}<<root;bool change=true;while(change){change=false;for(size_t e=0;e<f.edge_count;++e)if(has(nodes,f.edges[e].parent)&&!has(nodes,f.edges[e].child)){nodes|=uint64_t{1}<<f.edges[e].child;change=true;}}return nodes;}
inline uint64_t closed_edges(const fixture& f,uint64_t nodes){uint64_t edges{};for(size_t e=0;e<f.edge_count;++e)if(has(nodes,f.edges[e].parent)){NC_CHECK(has(nodes,f.edges[e].child));edges|=uint64_t{1}<<e;}return edges;}
inline void original_base(const graph& g,uint64_t node,size_t site,uint8_t wanted,error& err){bool present{};int32_t code{};require(g.genome_storage.lookup(g.nodes[node].genome,int32_t(site+1),present,code,err),err);NC_CHECK((present?code:base(char(g.strings[g.reference_sequence.offset+site])))==wanted);}
} // namespace admitted_original
