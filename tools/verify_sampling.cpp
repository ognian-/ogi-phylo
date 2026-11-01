// Independent complete native-projection/source-embedding verifier. Deliberately
// does not include sampling.hpp or invoke the implementation under test.
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <ogi/load_le_u64.hpp>
#include <stdio.h>

using namespace ogi_phylo;
namespace {
bool number(const char* s,uint64_t& value){
  if(!s||!*s)return false;value=0;
  for(;*s;++s){if(*s<'0'||*s>'9'||value>(__UINT64_MAX__-uint64_t(*s-'0'))/10)return false;value=value*10+uint64_t(*s-'0');}return true;
}
bool same_text(const graph& a,text_ref x,const graph& b,text_ref y){
  if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;return true;
}
uint64_t mix(uint64_t x){x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
struct map_reader {
  byte_view bytes;size_t position{};
  bool u64(uint64_t& value,error& err){
    if(position>bytes.size||bytes.size-position<8)return fail(err,errc::malformed,position,"truncated sampling map");
    value=ogi::load_le_u64(bytes.data+position);position+=8;return true;
  }
};
bool verify(const graph& source,const graph& candidate,byte_view map,uint64_t seed,uint64_t id,
            memory_budget& memory,uint64_t& genome_entries,uint64_t& mutation_entries,error& err){
  if(map.size<40||memcmp(map.data,"OGISMAP1",8))return fail(err,errc::malformed,0,"unknown/truncated sampling provenance map");
  map_reader reader{map,8};uint64_t mapped_seed{},mapped_id{},nodes{},edges{};
  if(!reader.u64(mapped_seed,err)||!reader.u64(mapped_id,err)||!reader.u64(nodes,err)||!reader.u64(edges,err))return false;
  uint64_t records{},payload{},required{};
  if(!checked_add(nodes,edges,records)||!checked_mul(records,8,payload)||!checked_add(40,payload,required))
    return fail(err,errc::overflow,0,"sampling map dimensions overflow");
  if(required!=map.size||mapped_seed!=seed||mapped_id!=id||nodes!=candidate.nodes.size()||edges!=candidate.edges.size()||
     !nodes||edges!=nodes-1||nodes>source.nodes.size()||edges>source.edges.size())
    return fail(err,errc::invalid_graph,0,"sampling map identity/dimensions differ");
  buffer<uint64_t> node_map{memory,true},edge_map{memory,true},reverse{memory,true};
  if(!node_map.resize(size_t(nodes),err)||!edge_map.resize(size_t(edges),err)||!reverse.resize(size_t(source.nodes.size()),err))return false;
  for(uint64_t i=0;i<source.nodes.size();++i)reverse[size_t(i)]=__UINT64_MAX__;
  for(uint64_t i=0;i<nodes;++i){
    if(!reader.u64(node_map[size_t(i)],err))return false;const auto original=node_map[size_t(i)];
    if(original>=source.nodes.size()||reverse[size_t(original)]!=__UINT64_MAX__)
      return fail(err,errc::invalid_graph,i,"sampling node map is not injective/in range");
    reverse[size_t(original)]=i;
  }
  for(uint64_t i=0;i<edges;++i)if(!reader.u64(edge_map[size_t(i)],err))return false;
  if(candidate.root>=nodes||node_map[size_t(candidate.root)]!=source.root||candidate.root!=0||node_map[0]!=source.root||
     !same_text(source,source.reference_sequence,candidate,candidate.reference_sequence)||
     !same_text(source,source.reference_id,candidate,candidate.reference_id))
    return fail(err,errc::invalid_graph,0,"sampling reference/root projection differs");
  uint64_t leaves{};
  for(uint64_t i=0;i<source.nodes.size();++i)if(source.nodes[i].kind==node_kind::leaf){
    ++leaves;if(reverse[size_t(i)]==__UINT64_MAX__)return fail(err,errc::invalid_graph,i,"source runtime leaf omitted");
  }
  uint64_t actual_leaves{};
  for(uint64_t i=0;i<nodes;++i){
    const auto& s=source.nodes[node_map[size_t(i)]];const auto& n=candidate.nodes[i];
    if(n.source_id!=int64_t(i)||n.kind!=s.kind||(i==candidate.root?n.incoming_count!=0:n.incoming_count!=1))
      return fail(err,errc::invalid_graph,i,"native node kind/dense ID/tree degree differs");
    if(n.kind==node_kind::leaf){
      ++actual_leaves;text_ref primary{};
      if(s.compat_sample_present)primary=s.compat_sample;
      else if(s.sample_count)primary=source.samples[s.samples_begin];
      if(!n.compat_sample_present||!same_text(source,primary,candidate,n.compat_sample))
        return fail(err,errc::invalid_graph,i,"native scientific primary sample differs");
    }
    // Every internal and leaf genome is compared entry-for-entry, across stores.
    if(s.genome.count!=n.genome.count)return fail(err,errc::invalid_graph,i,"sampling genome count differs");
    auto a=source.genome_storage.begin(s.genome),b=candidate.genome_storage.begin(n.genome);genome_entry x{},y{};
    for(;;){const bool have_a=source.genome_storage.next(a,x),have_b=candidate.genome_storage.next(b,y);
      if(have_a!=have_b||(have_a&&(x.position!=y.position||x.base!=y.base)))
        return fail(err,errc::invalid_graph,i,"sampling exact node genome differs");
      if(!have_a)break;++genome_entries;}
  }
  if(leaves!=actual_leaves)return fail(err,errc::invalid_graph,0,"sampling runtime leaf coverage differs");
  for(uint64_t i=0;i<edges;++i){
    if(edge_map[size_t(i)]>=source.edges.size())return fail(err,errc::invalid_graph,i,"source edge map out of range");
    const auto& s=source.edges[edge_map[size_t(i)]];const auto& e=candidate.edges[i];uint32_t a{},b{};
    memcpy(&a,&s.weight,4);memcpy(&b,&e.weight,4);
    if(e.source_id!=int64_t(i)||e.parent>=nodes||e.child>=nodes||node_map[size_t(e.parent)]!=s.parent||
       node_map[size_t(e.child)]!=s.child||e.clade!=s.clade||a!=b||e.mutation_count!=s.mutation_count)
      return fail(err,errc::invalid_graph,i,"sampling source edge/endpoints/clade/weight differs");
    for(uint64_t j=0;j<e.mutation_count;++j){
      const auto& x=source.mutations[s.mutation_begin+j];const auto& y=candidate.mutations[e.mutation_begin+j];
      // Native wire intentionally has no archival ref_nuc/has_reference field.
      if(x.position!=y.position||x.parent!=y.parent||x.allele_count!=y.allele_count||
         !same_text(source,x.chromosome,candidate,y.chromosome))
        return fail(err,errc::invalid_graph,i,"sampling native mutation record/order differs");
      for(uint64_t k=0;k<x.allele_count;++k)if(source.alleles[x.alleles_begin+k]!=candidate.alleles[y.alleles_begin+k])
        return fail(err,errc::invalid_graph,i,"sampling native allele order differs");
      ++mutation_entries;
    }
  }
  // Separate deterministic-choice oracle: BFS visits reached nodes; finalized
  // adjacency is ascending clade then source runtime edge ID. No sampler call.
  uint64_t state=seed^mix(id+0x9e3779b97f4a7c15ULL),edge_cursor{},node_cursor=1;
  for(uint64_t i=0;i<nodes;++i){
    const auto& s=source.nodes[node_map[size_t(i)]];uint64_t selected_clades{};
    for(uint64_t begin=0;begin<s.outgoing_count;){
      const auto first=source.outgoing[s.outgoing_begin+begin];uint64_t end=begin+1;
      while(end<s.outgoing_count&&source.edges[source.outgoing[s.outgoing_begin+end]].clade==source.edges[first].clade)++end;
      const auto bound=end-begin;uint64_t offset{};
      if(bound>1){uint64_t draw{};do{state+=0x9e3779b97f4a7c15ULL;draw=mix(state);}while(draw<(uint64_t(0)-bound)%bound);offset=draw%bound;}
      const auto expected=source.outgoing[s.outgoing_begin+begin+offset];
      if(edge_cursor>=edges||node_cursor>=nodes||edge_map[size_t(edge_cursor)]!=expected||
         candidate.edges[edge_cursor].parent!=i||candidate.edges[edge_cursor].child!=node_cursor||
         node_map[size_t(node_cursor)]!=source.edges[expected].child)
        return fail(err,errc::invalid_graph,i,"sampling local choice/BFS/clade coverage differs");
      ++edge_cursor;++node_cursor;++selected_clades;begin=end;
    }
    if(candidate.nodes[i].outgoing_count!=selected_clades)return fail(err,errc::invalid_graph,i,"sampling reached clade omitted/repeated");
  }
  return (edge_cursor==edges&&node_cursor==nodes)||fail(err,errc::invalid_graph,0,"sampling has extra unmapped nodes/edges");
}
}
int main(int argc,char** argv){
  const char* source_path=nullptr;const char* candidate_path=nullptr;const char* map_path=nullptr;
  uint64_t seed=1979,id=0,limit=uint64_t{16}<<30;
  for(int i=1;i<argc;++i){
    if(i+1>=argc){fprintf(stderr,"missing verifier argument\n");return 2;}
    const char* key=argv[i++];const char* value=argv[i];
    if(!strcmp(key,"--source"))source_path=value;else if(!strcmp(key,"--candidate"))candidate_path=value;
    else if(!strcmp(key,"--map"))map_path=value;
    else if(!strcmp(key,"--seed")){if(!number(value,seed))return 2;}
    else if(!strcmp(key,"--id")){if(!number(value,id))return 2;}
    else if(!strcmp(key,"--memory-bytes")){if(!number(value,limit)||!limit)return 2;}
    else {fprintf(stderr,"unknown sampling verifier option: %s\n",key);return 2;}
  }
  if(!source_path||!candidate_path||!map_path){fprintf(stderr,"--source --candidate --map required\n");return 2;}
  memory_budget memory{limit};load_options options{.memory=&memory,.genomes=genome_mode::shared};error err{};
  input_source source_bytes{},candidate_bytes{},map_bytes{};graph source{},candidate{};uint64_t genomes{},mutations{};
  if(!source_bytes.open(source_path,{},memory,err)||!candidate_bytes.open(candidate_path,{},memory,err)||
     !map_bytes.open(map_path,{},memory,err)||!load_native(source_bytes.view(),options,source,err)||
     !finalize_graph(source,options,err)||!load_native(candidate_bytes.view(),options,candidate,err)||
     !finalize_graph(candidate,options,err)||!validate_semantics(source,options,err)||
     !validate_semantics(candidate,options,err)||!verify(source,candidate,map_bytes.view(),seed,id,memory,genomes,mutations,err)){
    fprintf(stderr,"sampling verification failed: %s at %llu\n",err.message,(unsigned long long)err.offset);return 1;
  }
  printf("verified\texact\nnodes\t%llu\nedges\t%llu\ngenome_entries\t%llu\nmutation_entries\t%llu\n",
    (unsigned long long)candidate.nodes.size(),(unsigned long long)candidate.edges.size(),
    (unsigned long long)genomes,(unsigned long long)mutations);
  return 0;
}
