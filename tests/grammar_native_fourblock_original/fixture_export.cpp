// Independent tiny fixture/owned-output check. Public Native API and older
// qualified raw-state fixture helpers only; never a caller implementation oracle.
#include "fixtures.hpp"
#include <ogi_phylo/fitch.hpp>
#include <ogi_phylo/save_native.hpp>
#include <sys/stat.h>
#include <errno.h>
#include <stdio.h>

namespace {
using namespace grammar_reuse_test;
using grammar_four_test::joint;
uint64_t assigned_edges(const graph& g,const fixture& f,uint64_t& ua,error& err){
  uint64_t total{};ua=0;
  for(size_t n=0;n<g.nodes.size();++n){auto cursor=g.genome_storage.begin(g.nodes[n].genome);genome_entry entry{};
    while(g.genome_storage.next(cursor,entry))NC_CHECK(entry.position>0&&uint64_t(entry.position)<=f.sites());
  }
  for(size_t e=0;e<g.edges.size();++e){const auto& edge=g.edges[e];
    for(size_t s=0;s<f.sites();++s){int32_t states[2]{};
      const uint64_t nodes[]{edge.parent,edge.child};
      for(size_t k=0;k<2;++k){bool present{};int32_t state{};
        GP_CALL(g.genome_storage.lookup(g.nodes[nodes[k]].genome,int32_t(s+1),present,state,err));
        states[k]=present?state:base(f.reference[s]);NC_CHECK(states[k]>=0&&states[k]<4);
      }
      const uint64_t change=states[0]!=states[1];total+=change;
      if(edge.parent==g.root)ua+=change;
    }
  }
  return total;
}
int check_context(const char* path){
  stage="four-block-caller-owned-context-check";
  FILE* input=fopen(path,"rb");if(!input){fprintf(stderr,"four fixture read errno=%d\n",errno);return 1;}
  uint8_t wire[65536]{};const size_t count=fread(wire,1,sizeof wire,input);
  const bool okay=count&&fgetc(input)==EOF&&!ferror(input);const bool closed=fclose(input)==0;
  NC_CHECK(okay&&closed);
  const auto f=joint();memory_budget owner{32*mib},verify{32*mib};graph actual;error err{};
  GP_CALL(load_native({wire,count},options(owner),actual,err));
  GP_CALL(finalize_graph(actual,options(owner),err));
  GP_CALL(validate_semantics(actual,options(verify),err));NC_CHECK(!verify.current());
  exact_leaf_observations(f,actual,err);
  NC_CHECK(actual.text_equal(actual.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
  NC_CHECK(actual.nodes.size()<=max_nodes&&actual.edges.size()<=max_edges);
  const auto truth=exhaustive(graph_fixture(f,actual));
  NC_CHECK(truth.count==1&&truth.minimum==4);
  uint64_t ua{};NC_CHECK(assigned_edges(actual,f,ua,err)==4&&ua==1);
  puts("{\"kind\":\"owned_context_check\",\"complete\":true,\"observations_preserved\":true,\"raw_optimum\":4,\"assigned_total\":4,\"actual_ua\":1,\"leaves\":5,\"sites\":4}");
  return 0;
}
}
int main(int argc,char** argv){
  using namespace grammar_reuse_test;
using grammar_four_test::joint;
  if(argc==3&&!strcmp(argv[1],"--check-context"))return check_context(argv[2]);
  if(argc!=2){fprintf(stderr,"usage: %s NEW_DIRECTORY | --check-context CONTEXT.pb\n",argv[0]);return 2;}
  char source_path[4096]{},witness_path[4096]{};
  const int a=snprintf(source_path,sizeof source_path,"%s/SOURCE.pb",argv[1]);
  const int b=snprintf(witness_path,sizeof witness_path,"%s/WITNESS.pb",argv[1]);
  if(!argv[1][0]||a<0||b<0||size_t(a)>=sizeof source_path||size_t(b)>=sizeof witness_path)return 2;
  if(mkdir(argv[1],0700)!=0){fprintf(stderr,"four fixture exclusive mkdir errno=%d\n",errno);return 2;}
  stage="four-block-caller-fixture-export";
  const auto f=joint();const auto truth=exhaustive(f);
  NC_CHECK(truth.count==1&&truth.minimum==7&&f.sites()==4);
  harness h{f};auto& err=h.err;const auto before=fingerprint(h.source);
  dag_fitch_chart_metrics chart{};GP_CALL(h.inside.inspect(chart,err));
  NC_CHECK(chart.completed&&chart.optimal&&chart.best_score==7);
  memory_budget selected_memory{32*mib},witness_memory{32*mib},verify_memory{32*mib},writer{mib};
  graph selected,witness;dag_fitch_chart_witness_metrics emitted{};
  GP_CALL(h.inside.materialize_source_witness(selected,options(selected_memory),h.scratch,emitted,err));
  NC_CHECK(emitted.completed&&!h.scratch.current());exact_leaf_observations(f,selected,err);
  const auto member=exhaustive(graph_fixture(f,selected));NC_CHECK(member.count==1&&member.minimum==7);
  tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(selected_memory),err));
  fitch_metrics assigned{};GP_CALL(scorer.reassign(witness,options(witness_memory),{},assigned,err));
  NC_CHECK(assigned.score==7&&assigned.ua_score==1);
  fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify_memory),{},err,&checked));
  NC_CHECK(checked.score==7&&checked.ua_score==1&&!verify_memory.current());exact_leaf_observations(f,witness,err);
  uint64_t literal_ua{};NC_CHECK(assigned_edges(witness,f,literal_ua,err)==7&&literal_ua==1);
  GP_CALL(validate_semantics(witness,options(verify_memory),err));NC_CHECK(!verify_memory.current());
  native_save_metrics source_saved{},witness_saved{};
  GP_CALL(save_native(h.source,source_path,writer,err,source_saved));
  GP_CALL(save_native(witness,witness_path,writer,err,witness_saved));
  NC_CHECK(!writer.current()&&source_saved.bytes_written&&witness_saved.bytes_written&&fingerprint(h.source)==before);
  puts("{\"kind\":\"fixture_export\",\"complete\":true,\"source_parses\":1,\"leaves\":5,\"sites\":4,\"source_optimum\":7,\"witness_score\":7,\"witness_ua\":1,\"four_optimum\":4}");
  return 0;
}
