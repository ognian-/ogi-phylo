// Independent actual-native/provenance verifier. No fitch.hpp or production DP.
#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/input.hpp>
#include <stdio.h>
using namespace ogi_phylo;
namespace {
bool number(const char* s,uint64_t& value){if(!s||!*s)return false;value=0;for(;*s;++s){if(*s<'0'||*s>'9'||value>(__UINT64_MAX__-uint64_t(*s-'0'))/10)return false;value=value*10+uint64_t(*s-'0');}return true;}
int32_t reference(uint8_t c){switch(c){case'A':case'a':return 0;case'C':case'c':return 1;case'G':case'g':return 2;case'T':case't':return 3;default:return 0;}}
bool same_text(const graph& a,text_ref x,const graph& b,text_ref y){if(x.size!=y.size)return false;
  for(uint64_t i=0;i<x.size;++i)if(a.strings[x.offset+i]!=b.strings[y.offset+i])return false;return true;}
bool lookup(const graph& g,uint64_t node,int32_t p,int32_t ref,int32_t& base,error& err){bool present{};if(!g.genome_storage.lookup(g.nodes[node].genome,p,present,base,err))return false;if(!present)base=ref;return true;}
struct reader{byte_view view;size_t cursor{8};bool integer(uint64_t& out,error& err){if(cursor>view.size||view.size-cursor<8)return fail(err,errc::malformed,cursor,"truncated Fitch map");
  out=0;for(unsigned j=0;j<8;++j)out|=uint64_t(view.data[cursor++])<<(8*j);return true;}};
struct observations{uint64_t nodes{},edges{},leaves{},active_sites{},score{},ua_score{},source_score{},source_ua_score{},genome_entries{},mutation_entries{};};
bool verify(const graph& source,const graph& candidate,byte_view map,uint64_t id,memory_budget& memory,observations& out,error& err){
  if(map.size<48||memcmp(map.data,"OGIFMAP1",8))return fail(err,errc::malformed,0,"unknown/truncated Fitch map");
  reader r{map};uint64_t mapped_id{},sn{},se{},n{},e{};if(!r.integer(mapped_id,err)||!r.integer(sn,err)||!r.integer(se,err)||!r.integer(n,err)||!r.integer(e,err))return false;
  uint64_t records{},payload{},length{};if(!checked_add(n,e,records)||!checked_mul(records,8,payload)||!checked_add(48,payload,length))return fail(err,errc::overflow,0,"Fitch map overflow");
  if(length!=map.size||mapped_id!=id||sn!=source.nodes.size()||se!=source.edges.size()||n!=sn||e!=se||n!=candidate.nodes.size()||e!=candidate.edges.size()||!n||e!=n-1)
    return fail(err,errc::invalid_graph,0,"Fitch map identity/dimensions differ");
  for(uint64_t i=0;i<n+e;++i){uint64_t value{};if(!r.integer(value,err))return false;if(value!=(i<n?i:i-n))return fail(err,errc::invalid_graph,i,"Fitch runtime map is not identity");}
  if(candidate.root!=source.root||!same_text(source,source.reference_sequence,candidate,candidate.reference_sequence)||!same_text(source,source.reference_id,candidate,candidate.reference_id))
    return fail(err,errc::invalid_graph,0,"Fitch reference/root differs");
  out.nodes=n;out.edges=e;
  for(uint64_t i=0;i<n;++i){const auto& a=source.nodes[i];const auto& b=candidate.nodes[i];
    if(b.source_id!=int64_t(i)||a.kind!=b.kind||(i==source.root?b.incoming_count!=0:b.incoming_count!=1))return fail(err,errc::invalid_graph,i,"Fitch native node identity/kind differs");
    if(a.kind==node_kind::leaf){++out.leaves;text_ref primary=a.compat_sample_present?a.compat_sample:a.sample_count?source.samples[a.samples_begin]:text_ref{};
      if(!b.compat_sample_present||!same_text(source,primary,candidate,b.compat_sample))return fail(err,errc::invalid_graph,i,"Fitch native primary sample differs");}}
  for(uint64_t i=0;i<e;++i){const auto& a=source.edges[i];const auto& b=candidate.edges[i];uint32_t x{},y{};memcpy(&x,&a.weight,4);memcpy(&y,&b.weight,4);
    if(b.source_id!=int64_t(i)||a.parent!=b.parent||a.child!=b.child||a.clade!=b.clade||x!=y)return fail(err,errc::invalid_graph,i,"Fitch edge topology/clade/weight differs");}
  buffer<uint8_t> bitmap{memory,true},masks{memory,true},assigned{memory,true};buffer<int32_t> sites{memory,true};
  buffer<uint64_t> costs{memory,true},expected_entries{memory,true},edge_cursor{memory,true};
  uint64_t cost_count{};if(!checked_mul(n,4,cost_count)||cost_count>__SIZE_MAX__||source.reference_sequence.size>__SIZE_MAX__)return fail(err,errc::overflow,0,"Fitch verifier workspace overflow");
  if(!bitmap.resize(size_t(source.reference_sequence.size),err)||!masks.resize(size_t(n),err)||!assigned.resize(size_t(n),err)||!costs.resize(size_t(cost_count),err)||
    !expected_entries.resize(size_t(n),err)||!edge_cursor.resize(size_t(e),err))return false;
  for(auto& b:bitmap)b=0;for(auto& c:expected_entries)c=0;for(auto& c:edge_cursor)c=0;
  for(uint64_t i=0;i<source.mutations.size();++i){const auto p=source.mutations[i].position;if(p<1||uint64_t(p)>bitmap.size())return fail(err,errc::invalid_graph,i,"source site invalid");bitmap[size_t(p-1)]=1;}
  for(size_t p=0;p<bitmap.size();++p)if(bitmap[p]&&!sites.push(int32_t(p+1),err))return false;
  out.active_sites=sites.size();constexpr uint64_t infinity=__UINT64_MAX__/8;
  for(const auto p:sites){const auto ref=reference(source.strings[source.reference_sequence.offset+uint64_t(p-1)]);
    // Full four-state Sankoff costs, unlike the production support-mask kernel.
    for(uint64_t j=n;j-- >0;){const auto node=source.topological[j];const auto& record=source.nodes[node];int32_t leaf{};
      if(record.kind==node_kind::leaf&&!lookup(source,node,p,ref,leaf,err))return false;
      uint64_t minimum=infinity;uint8_t mask{};
      for(int32_t state=0;state<4;++state){uint64_t cost{};
        if(record.kind==node_kind::leaf)cost=state==leaf?0:infinity;
        else for(uint64_t k=0;k<record.outgoing_count;++k){const auto child=source.edges[source.outgoing[record.outgoing_begin+k]].child;uint64_t best=infinity;
          for(int32_t b=0;b<4;++b){const auto candidate_cost=costs[size_t(child*4+uint64_t(b))]+uint64_t(state!=b);if(candidate_cost<best)best=candidate_cost;}cost+=best;}
        costs[size_t(node*4+uint64_t(state))]=cost;if(cost<minimum){minimum=cost;mask=uint8_t(1u<<state);}else if(cost==minimum)mask|=uint8_t(1u<<state);}
      masks[size_t(node)]=mask;}
    const auto site_optimum=costs[size_t(source.root*4+uint64_t(ref))];uint64_t actual_score{};
    for(uint64_t j=0;j<n;++j){const auto node=source.topological[j];int32_t state=ref;
      if(node!=source.root){const auto edge=source.incoming[source.nodes[node].incoming_begin];state=assigned[size_t(source.edges[edge].parent)];
        if(!(masks[size_t(node)]&(1u<<state))){state=0;while(!(masks[size_t(node)]&(1u<<state)))++state;}}
      assigned[size_t(node)]=uint8_t(state);int32_t actual{};if(!lookup(candidate,node,p,ref,actual,err))return false;
      if(actual!=state)return fail(err,errc::invalid_graph,node,"Fitch deterministic ancestral/leaf state differs");
      if(state!=ref)++expected_entries[size_t(node)];}
    for(uint64_t edge=0;edge<e;++edge){const auto& record=candidate.edges[edge];const auto a=assigned[size_t(record.parent)],b=assigned[size_t(record.child)];
      int32_t old_a{},old_b{};if(!lookup(source,record.parent,p,ref,old_a,err)||!lookup(source,record.child,p,ref,old_b,err))return false;
      out.source_score+=uint64_t(old_a!=old_b);if(record.parent==source.root)out.source_ua_score+=uint64_t(old_a!=old_b);
      if(a==b)continue;++actual_score;if(record.parent==source.root)++out.ua_score;
      auto& cursor=edge_cursor[size_t(edge)];if(cursor>=record.mutation_count)return fail(err,errc::invalid_graph,edge,"Fitch missing canonical mutation");
      const auto& m=candidate.mutations[record.mutation_begin+cursor++];
      // Native wire intentionally omits has_reference/reference archival fields.
      if(m.position!=p||m.parent!=a||m.allele_count!=1||candidate.alleles[m.alleles_begin]!=b||m.chromosome.size)
        return fail(err,errc::invalid_graph,edge,"Fitch canonical mutation differs");}
    if(actual_score!=site_optimum)return fail(err,errc::invalid_graph,uint64_t(p),"Fitch assignment is not globally UA-fixed optimal");out.score+=site_optimum;
  }
  for(uint64_t node=0;node<n;++node){if(candidate.nodes[node].genome.count!=expected_entries[size_t(node)])return fail(err,errc::invalid_graph,node,"Fitch extra sparse site/count differs");
    out.genome_entries+=candidate.nodes[node].genome.count;}
  for(uint64_t edge=0;edge<e;++edge)if(edge_cursor[size_t(edge)]!=candidate.edges[edge].mutation_count)return fail(err,errc::invalid_graph,edge,"Fitch extra canonical mutation");
  out.mutation_entries=candidate.mutations.size();if(candidate.mutations.size()!=out.score||candidate.alleles.size()!=out.score)return fail(err,errc::invalid_graph,0,"Fitch mutation/allele total differs");
  return true;
}
}
int main(int argc,char** argv){const char* source_path=nullptr;const char* candidate_path=nullptr;const char* map_path=nullptr;uint64_t id{},limit=uint64_t{4}<<30;
  for(int i=1;i<argc;++i){if(i+1>=argc)return 2;const auto* key=argv[i++];const auto* value=argv[i];
    if(!strcmp(key,"--source"))source_path=value;else if(!strcmp(key,"--candidate"))candidate_path=value;else if(!strcmp(key,"--map"))map_path=value;
    else if(!strcmp(key,"--id")){if(!number(value,id))return 2;}else if(!strcmp(key,"--memory-bytes")){if(!number(value,limit)||!limit)return 2;}else return 2;}
  if(!source_path||!candidate_path||!map_path){fprintf(stderr,"--source --candidate --map required\n");return 2;}
  memory_budget memory{limit};load_options options{.memory=&memory,.genomes=genome_mode::shared};input_source source_bytes{},candidate_bytes{},map_bytes{};graph source{},candidate{};error err{};observations out{};
  if(!source_bytes.open(source_path,{},memory,err)||!candidate_bytes.open(candidate_path,{},memory,err)||!map_bytes.open(map_path,{},memory,err)||
    !load_native(source_bytes.view(),options,source,err)||!finalize_graph(source,options,err)||!load_native(candidate_bytes.view(),options,candidate,err)||!finalize_graph(candidate,options,err)||
    !validate_semantics(source,options,err)||!validate_semantics(candidate,options,err)||!verify(source,candidate,map_bytes.view(),id,memory,out,err)){
    fprintf(stderr,"Fitch verification failed: %s at %llu\n",err.message,(unsigned long long)err.offset);return 1;}
  printf("verified\texact_fitch_sankoff\n");
#define FIELD(name) printf(#name "\t%llu\n",(unsigned long long)out.name)
  FIELD(nodes);FIELD(edges);FIELD(leaves);FIELD(active_sites);FIELD(score);FIELD(ua_score);FIELD(source_score);FIELD(source_ua_score);FIELD(genome_entries);FIELD(mutation_entries);
#undef FIELD
  return 0;
}
