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
using grammar_trial_test::joint;
fixture make_fixture(bool worsening){
  auto f=joint();
  if(worsening){
    f.name="two-split-unique-optimum";f.reference="CC";
    for(size_t n=0;n<f.node_count;++n){
      if(!f.leaf(n)){f.states[n]=nullptr;continue;}
      if(!strcmp(f.names[n],"e"))f.states[n]="CC";
      else if(!strcmp(f.names[n],"a")||!strcmp(f.names[n],"c"))f.states[n]="AC";
      else {NC_CHECK(!strcmp(f.names[n],"b")||!strcmp(f.names[n],"d"));f.states[n]="CA";}
    }
  }
  return f;
}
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
int check_context(const char* path,bool worsening,bool baseline){
  stage="trial-caller-owned-context-check";
  FILE* input=fopen(path,"rb");if(!input){fprintf(stderr,"four fixture read errno=%d\n",errno);return 1;}
  uint8_t wire[65536]{};const size_t count=fread(wire,1,sizeof wire,input);
  const bool okay=count&&fgetc(input)==EOF&&!ferror(input);const bool closed=fclose(input)==0;
  NC_CHECK(okay&&closed);
  const auto f=make_fixture(worsening);const uint64_t expected=worsening?2:(baseline?7:4),expected_ua=worsening?0:1;
  memory_budget owner{32*mib},verify{32*mib};graph actual;error err{};
  GP_CALL(load_native({wire,count},options(owner),actual,err));
  GP_CALL(finalize_graph(actual,options(owner),err));
  GP_CALL(validate_semantics(actual,options(verify),err));NC_CHECK(!verify.current());
  exact_leaf_observations(f,actual,err);
  NC_CHECK(actual.text_equal(actual.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
  NC_CHECK(actual.nodes.size()<=max_nodes&&actual.edges.size()<=max_edges);
  const auto truth=exhaustive(graph_fixture(f,actual));
  NC_CHECK(truth.count==1&&truth.minimum==expected);
  uint64_t ua{};const uint64_t literal=assigned_edges(actual,f,ua,err);NC_CHECK(literal==expected&&ua==expected_ua);
  printf("{\"kind\":\"owned_context_check\",\"complete\":true,\"observations_preserved\":true,\"raw_optimum\":%llu,\"assigned_total\":%llu,\"actual_ua\":%llu,\"leaves\":5,\"sites\":%zu}\n",
    static_cast<unsigned long long>(truth.minimum),static_cast<unsigned long long>(literal),static_cast<unsigned long long>(ua),f.sites());
  return 0;
}
}
int main(int argc,char** argv){
  using namespace grammar_reuse_test;
  if(argc>=3&&!strcmp(argv[1],"--check-context")){
    bool worsening{},baseline{};
    for(int i=3;i<argc;++i){
      if(!strcmp(argv[i],"--worsening")&&!worsening)worsening=true;
      else if(!strcmp(argv[i],"--baseline")&&!baseline)baseline=true;
      else return 2;
    }
    return check_context(argv[2],worsening,baseline);
  }
  if(argc<2||argc>3||(argc==3&&strcmp(argv[2],"--worsening"))){
    fprintf(stderr,"usage: %s NEW_DIRECTORY [--worsening] | --check-context CONTEXT.pb [--worsening] [--baseline]\n",argv[0]);return 2;
  }
  const bool worsening=argc==3;
  char source_path[4096]{},witness_path[4096]{};
  const int a=snprintf(source_path,sizeof source_path,"%s/SOURCE.pb",argv[1]);
  const int b=snprintf(witness_path,sizeof witness_path,"%s/WITNESS.pb",argv[1]);
  if(!argv[1][0]||a<0||b<0||size_t(a)>=sizeof source_path||size_t(b)>=sizeof witness_path)return 2;
  if(mkdir(argv[1],0700)!=0){fprintf(stderr,"four fixture exclusive mkdir errno=%d\n",errno);return 2;}
  stage="trial-caller-fixture-export";
  const auto f=make_fixture(worsening);const auto truth=exhaustive(f);
  const uint64_t expected=worsening?2:7,expected_ua=worsening?0:1;
  NC_CHECK(truth.count==1&&truth.minimum==expected&&f.sites()==(worsening?2:4));
  size_t leaves{};for(size_t n=0;n<f.node_count;++n)leaves+=f.leaf(n);NC_CHECK(leaves==5);
  harness h{f};auto& err=h.err;const auto before=fingerprint(h.source);
  dag_fitch_chart_metrics chart{};GP_CALL(h.inside.inspect(chart,err));
  NC_CHECK(chart.completed&&chart.optimal&&chart.best_score==expected);
  memory_budget selected_memory{32*mib},witness_memory{32*mib},verify_memory{32*mib},writer{mib};
  graph selected,witness;dag_fitch_chart_witness_metrics emitted{};
  GP_CALL(h.inside.materialize_source_witness(selected,options(selected_memory),h.scratch,emitted,err));
  NC_CHECK(emitted.completed&&!h.scratch.current());exact_leaf_observations(f,selected,err);
  const auto member=exhaustive(graph_fixture(f,selected));NC_CHECK(member.count==1&&member.minimum==expected);
  tree_fitch scorer;GP_CALL(scorer.initialize(selected,options(selected_memory),err));
  fitch_metrics assigned{};GP_CALL(scorer.reassign(witness,options(witness_memory),{},assigned,err));
  NC_CHECK(assigned.score==expected&&assigned.ua_score==expected_ua);
  fitch_validation_metrics checked{};GP_CALL(scorer.verify(witness,options(verify_memory),{},err,&checked));
  NC_CHECK(checked.score==expected&&checked.ua_score==expected_ua&&!verify_memory.current());exact_leaf_observations(f,witness,err);
  uint64_t literal_ua{};NC_CHECK(assigned_edges(witness,f,literal_ua,err)==expected&&literal_ua==expected_ua);
  GP_CALL(validate_semantics(witness,options(verify_memory),err));NC_CHECK(!verify_memory.current());
  native_save_metrics source_saved{},witness_saved{};
  GP_CALL(save_native(h.source,source_path,writer,err,source_saved));
  GP_CALL(save_native(witness,witness_path,writer,err,witness_saved));
  NC_CHECK(!writer.current()&&source_saved.bytes_written&&witness_saved.bytes_written&&fingerprint(h.source)==before);
  printf("{\"kind\":\"fixture_export\",\"complete\":true,\"fixture\":\"%s\",\"source_parses\":1,\"leaves\":5,\"sites\":%zu,\"source_optimum\":%llu,\"witness_score\":%llu,\"witness_ua\":%llu,\"four_optimum\":%llu}\n",
    worsening?"worsening":"gain",f.sites(),static_cast<unsigned long long>(expected),static_cast<unsigned long long>(assigned.score),
    static_cast<unsigned long long>(assigned.ua_score),static_cast<unsigned long long>(worsening?2:4));
  return 0;
}
