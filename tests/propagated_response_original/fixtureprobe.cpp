#include "chart_expectations.hpp"
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/fitch.hpp>
namespace {
using namespace propagated_response_original;
void load_file(const char* path,memory_budget& memory,graph& g,error& err){
 FILE* file=fopen(path,"rb");PR_CHECK(file&&fseek(file,0,SEEK_END)==0);const auto size=ftell(file);
 PR_CHECK(size>0&&size<2097152&&fseek(file,0,SEEK_SET)==0);auto* bytes=static_cast<uint8_t*>(malloc(size_t(size)));PR_CHECK(bytes);
 PR_CHECK(fread(bytes,1,size_t(size),file)==size_t(size)&&fclose(file)==0);
 const bool loaded=load_native({bytes,size_t(size)},options(memory),g,err);free(bytes);
 require(loaded,err);require(finalize_graph(g,options(memory),err),err);require(validate_semantics(g,options(memory),err),err);
}
size_t original_leaf(const fixture& f,const graph& g,uint64_t n){
 PR_CHECK(n<g.nodes.size()&&g.nodes[n].kind==node_kind::leaf);size_t found=f.node_count;
 for(size_t k=0;k<f.node_count;++k)if(f.leaf(k)&&g.text_equal(g.nodes[n].compat_sample,{reinterpret_cast<const uint8_t*>(f.names[k]),strlen(f.names[k])})){PR_CHECK(found==f.node_count);found=k;}
 PR_CHECK(found<f.node_count);return found;
}
uint64_t carrier(const fixture& f,const graph& g){
 PR_CHECK(g.nodes.size()<=64);uint64_t taxa[64]{},found=UINT64_MAX;const uint64_t wanted=(uint64_t{1}<<2)|(uint64_t{1}<<3)|(uint64_t{1}<<4)|(uint64_t{1}<<5);
 for(uint64_t k=g.topological.size();k;--k){const auto n=g.topological[k-1];
  if(g.nodes[n].kind==node_kind::leaf)taxa[n]=uint64_t{1}<<original_leaf(f,g,n);
  else{for(uint64_t e=0;e<g.edges.size();++e)if(g.edges[e].parent==n)taxa[n]|=taxa[g.edges[e].child];if(taxa[n]==wanted){PR_CHECK(found==UINT64_MAX);found=n;}}}
 PR_CHECK(found!=UINT64_MAX);return found;
}
uint64_t independent_minimum(const fixture& observations,const graph& g,error& err){
 native_chart_test::exact_leaf_observations(observations,g,err);
 PR_CHECK(g.nodes.size()<=32&&g.edges.size()<=64);uint64_t map[32]{};size_t next=1;map[g.root]=0;
 for(uint64_t n=0;n<g.nodes.size();++n)if(n!=g.root)map[n]=next++;
 fixture f{"decoded-literal-family",observations.reference,size_t(g.nodes.size())};
 for(uint64_t n=0;n<g.nodes.size();++n)if(g.nodes[n].kind==node_kind::leaf){const auto original=original_leaf(observations,g,n);f.names[map[n]]=observations.names[original];f.states[map[n]]=observations.sequence(original);}
 for(uint64_t e=0;e<g.edges.size();++e){const auto a=g.edges[e];add(f,map[a.parent],map[a.child],a.clade);}
 uint64_t best=UINT64_MAX;
 for(size_t e=0;e<f.edge_count;++e)if(!f.edges[e].parent){const auto d=literal_dictionary(f,f.edges[e].child);
  for(size_t r=0;r<d.count;++r){uint64_t total=d.rows[r].baseline;
   // A fixed-reference UA is exactly one unit edge above this FREE root.
   for(size_t s=0;s<f.sites();++s)total+=!(d.rows[r].masks[s]&(1u<<base(f.reference[s])));
   if(total<best)best=total;}}
 PR_CHECK(best!=UINT64_MAX);return best;
}
void write_fixtures(const char* source_path,const char* witness_path){
 stage="write-literal-frontend-fixtures";const auto f=weighted_family(primary_a);error err{};
 memory_budget sm{64*mib},wm{64*mib},query{64*mib},writer{mib};graph source,witness;build_fixture(f,sm,source,err);
 PR_CHECK(independent_minimum(f,source,err)==6);tree_fitch fit;require(fit.initialize(source,options(query),err),err);fitch_metrics assigned{};
 require(fit.reassign(witness,options(wm),{},assigned,err),err);require(fit.verify(witness,options(query),{},err),err);PR_CHECK(assigned.score==6&&assigned.ua_score==2);
 require(save_native(source,source_path,writer,err),err);require(save_native(witness,witness_path,writer,err),err);PR_CHECK(!writer.current()&&!query.current());
 memory_budget rs{64*mib},rw{64*mib};graph actual_source,actual_witness;load_file(source_path,rs,actual_source,err);load_file(witness_path,rw,actual_witness,err);
 PR_CHECK(independent_minimum(f,actual_source,err)==6&&independent_minimum(f,actual_witness,err)==6);
 printf("propagation_fixture source_root=%llu witness_root=%llu sites=6 total=6 actual_ua=2\n",(unsigned long long)carrier(f,actual_source),(unsigned long long)carrier(f,actual_witness));
 puts("propagation_reference sequence=AAAAAC");
 for(uint64_t n=0;n<actual_witness.nodes.size();++n)if(actual_witness.nodes[n].kind==node_kind::leaf){const auto original=original_leaf(f,actual_witness,n);
  printf("propagation_leaf witness_runtime=%llu name_hex=",(unsigned long long)n);for(const unsigned char* p=reinterpret_cast<const unsigned char*>(f.names[original]);*p;++p)printf("%02x",unsigned(*p));printf(" sequence=%s\n",f.sequence(original));}
}
} // namespace
int main(int argc,char** argv){
 if(argc==4&&!strcmp(argv[1],"--write-fixtures")){write_fixtures(argv[2],argv[3]);return 0;}
 if(argc==3&&!strcmp(argv[1],"--verify-family")){const auto f=weighted_family(primary_a);memory_budget memory{64*mib};graph g;error err{};load_file(argv[2],memory,g,err);const auto minimum=independent_minimum(f,g,err);PR_CHECK(minimum==6);printf("propagation_family original_observations=1 minimum=%llu\n",(unsigned long long)minimum);return 0;}
 PR_CHECK(false);
}
