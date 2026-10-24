#include "final_context_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/working_fitch.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
using namespace ogi_phylo;
namespace fc=final_context_test;
namespace {
int failures{};void check(bool v,int line){if(!v){fprintf(stderr,"retained trimmed publication science assertion at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& m){return {.memory=&m,.max_nodes=64,.max_edges=128};}
bool literal_payload(const graph& g,const fc::model& m,memory_budget& scratch,error& e){
  if(g.samples.size()!=3||g.annotations.size()||g.newick.size||g.reference_id.size)return false;
  for(uint64_t n=0;n<g.nodes.size();++n){const auto& a=g.nodes[n];const bool leaf=a.kind==node_kind::leaf;
    if(a.label.size||a.annotation_count||a.sample_count!=uint64_t(leaf)||a.compat_sample_present!=leaf)return false;
    if(leaf&&(a.samples_begin>=g.samples.size()||g.samples[a.samples_begin].size!=1||g.strings[g.samples[a.samples_begin].offset]!=fc::name(g,n)))return false;}
  return fc::science(g,m,scratch,e);
}
fc::model full(){fc::model m{};m.nodes=8;m.state[2][0]=1;m.state[3][0]=2;m.state[4][0]=3;m.state[4][1]=m.state[4][2]=1;
  m.name[5]='a';m.name[6]='b';m.name[7]='c';fc::add(m,0,1,0,-0.0f);
  fc::add(m,1,2,0,7);fc::add(m,1,3,0,-3.5f);fc::add(m,1,4,0,-9);fc::add(m,1,7,1,0.0f);
  fc::add(m,2,5,0,11);fc::add(m,2,6,1,13);fc::add(m,3,5,0,17);fc::add(m,3,6,1,19);fc::add(m,4,5,0,23);fc::add(m,4,6,1,29);return m;}
// Two distinct AB genotypes each cost3; the lower-weight TCC branch costs9.
fc::model best(){fc::model m{};m.nodes=7;m.state[2][0]=1;m.state[3][0]=2;m.name[4]='a';m.name[5]='b';m.name[6]='c';
  fc::add(m,0,1,0,-0.0f);fc::add(m,1,2,0,7);fc::add(m,1,3,0,-3.5f);fc::add(m,1,6,1,0.0f);
  fc::add(m,2,4,0,11);fc::add(m,2,5,1,13);fc::add(m,3,4,0,17);fc::add(m,3,5,1,19);return m;}
void reference(){memory_budget source{32*fc::mib},state{32*fc::mib},output{32*fc::mib},scratch{16*fc::mib};graph canonical{};error e{};
  {merge_dag owner{};REQUIRE(owner.initialize(options(state),e));{graph input{};REQUIRE(fc::emit(full(),input,options(source),e)&&owner.add(input,e)&&owner.add(input,e));
      CHECK(owner.node_count()==8&&owner.edge_count()==11&&owner.metrics.graphs_added==2&&owner.metrics.source_nodes==16&&owner.metrics.source_edges==22&&
        owner.metrics.duplicate_nodes==7&&owner.metrics.duplicate_edges==11);
      for(uint64_t n=0;n<8;++n)CHECK(owner.node_at(n).source_count==2);for(uint64_t edge=0;edge<11;++edge)CHECK(owner.edge_at(edge).source_count==2);
    }CHECK(!source.current());REQUIRE(owner.snapshot(canonical,options(output),e));}
  CHECK(!state.current()&&canonical.mutations.size()==15&&literal_payload(canonical,full(),scratch,e));}
void resident(const char* path,const char* saved,storage_backend backing,unsigned workers){
  memory_budget main{64*fc::mib},scratch{16*fc::mib};error e{};auto o=larch3_test::options(backing,workers);o.aggregate_bytes=1024*fc::mib;
  {
    larch3::workspace w{main,o};larch3::object_handle input{};REQUIRE(w.load("input",path,input,e));larch3::merger_handle merger{};larch3::resident_merger_begin_report begin{};
    REQUIRE(w.begin_merger("builder",input,merger,begin,e));larch3::resident_merger_add_report add{};REQUIRE(w.add_merger(merger,input,add,e)&&w.drop_graph(input,e));
    larch3::object_handle untrimmed{};larch3::resident_merger_publish_report first{};REQUIRE(w.publish_merger("full",merger,untrimmed,first,e));
    const auto* original=w.graph_view(untrimmed,e);REQUIRE(original);CHECK(literal_payload(*original,full(),scratch,e));fitch_test::frozen unchanged{*original};
    larch3::object_handle held[14]{};for(unsigned i=0;i<14;++i){char name[24]{};snprintf(name,sizeof name,"held%u",i);REQUIRE(w.load(name,path,held[i],e));}
    const auto reservation=w.reserved_bytes(),allocations=main.allocation_count(),copies=main.tracked_copy_bytes();larch3::object_handle trimmed{};
    constexpr uint64_t source_bytes=32*fc::mib;larch3::resident_merger_trimmed_publish_report r{};
    REQUIRE(w.publish_merger_trimmed("best",merger,source_bytes,trimmed,r,e));const auto* out=w.graph_view(trimmed,e);REQUIRE(out);
    CHECK(w.object_count()==16&&r.published&&!r.cancelled&&r.problem==errc::none&&r.result.slot==trimmed.slot&&r.result.owner==trimmed.owner&&r.result.generation==trimmed.generation&&
      r.status.phase==larch3::merger_phase::ready&&r.status.nodes==8&&r.status.edges==11&&!r.status.retained.dirty&&r.reconciliation.ready&&!r.reconciliation.waiting&&
      r.reserved_bytes==reservation+source_bytes+o.controller_bytes+o.score_bytes+o.output_bytes&&r.output_nodes==7&&r.output_edges==8&&r.output_mutations==6&&r.output_alleles==6);
    CHECK(r.snapshot.attempted&&r.snapshot.complete&&r.snapshot.validated&&r.snapshot.nodes==8&&r.snapshot.edges==11&&r.snapshot.mutations==15&&r.snapshot.alleles==15&&
      r.preparation.prepared&&r.preparation.policy==minimum_sampling_policy::local_edges&&r.preparation.minimum_mutations==3&&!r.preparation.count_payload_bytes&&!r.preparation.minimum_trees&&
      r.trim.attempted&&r.trim.complete&&r.trim.source_nodes==8&&r.trim.source_edges==11&&r.trim.minimum_mutations==3&&r.trim.projection.selected_nodes==7&&r.trim.projection.selected_edges==8&&
      r.trim.projection.selected_mutations==6&&r.trim.projection.selected_alleles==6&&!r.trim.projection.rng_draws&&r.verification.complete&&
      r.verification.source_nodes==8&&r.verification.source_edges==11&&r.verification.validation.nodes==7&&r.verification.validation.edges==8&&!r.verification.budget_current_bytes);
    CHECK(r.source.limit_bytes==source_bytes&&!r.source.current_bytes&&r.source.peak_bytes&&r.controller.limit_bytes==o.controller_bytes&&!r.controller.current_bytes&&r.controller.peak_bytes&&
      r.score.limit_bytes==o.score_bytes&&!r.score.current_bytes&&r.score.peak_bytes&&r.output.limit_bytes==o.output_bytes&&r.output.current_bytes==out->memory->current()&&
      r.trim.budget_current_bytes==r.output.current_bytes&&r.merge.graphs_added==2&&r.merge.source_nodes==16&&r.merge.source_edges==22&&
      r.merge.add_calls==2&&r.merge.duplicate_nodes==7&&r.merge.duplicate_edges==11&&r.merge.snapshot_calls==2);
    larch3::object_stats kind{};REQUIRE(w.inspect(trimmed,kind,e));CHECK(kind.kind==larch3::object_kind::merged_result&&literal_payload(*out,best(),scratch,e)&&
      unchanged.unchanged(*original)&&main.allocation_count()>allocations&&main.tracked_copy_bytes()>=copies);fitch_test::frozen kept{*out};
    // A second ordinary publication proves CURRENT was not replaced by trim.
    REQUIRE(w.drop_graph(held[0],e));larch3::object_handle again{};larch3::resident_merger_publish_report ordinary{};
    REQUIRE(w.publish_merger("again",merger,again,ordinary,e));const auto* whole=w.graph_view(again,e);REQUIRE(whole);
    CHECK(ordinary.output_nodes==8&&ordinary.output_edges==11&&ordinary.output_mutations==15&&ordinary.merge.snapshot_calls==3&&
      ordinary.merge.graphs_added==2&&ordinary.merge.duplicate_nodes==7&&ordinary.merge.duplicate_edges==11&&literal_payload(*whole,full(),scratch,e)&&
      kept.unchanged(*out)&&unchanged.unchanged(*original));
    for(unsigned i=1;i<14;++i)REQUIRE(w.drop_graph(held[i],e));larch3::resident_merger_retire_report retired{};REQUIRE(w.retire_merger(merger,retired,e));
    CHECK(!retired.released.current_bytes&&w.object_count()==3&&kept.unchanged(*out)&&unchanged.unchanged(*original));
    larch3::object_handle sample{};REQUIRE(w.sample("tree",trimmed,1979,12,sample,e));const auto* tree=w.graph_view(sample,e);REQUIRE(tree);
    {memory_budget work_memory{16*fc::mib};working_tree work{};working_fitch_metrics score{};REQUIRE(work.initialize(*tree,options(work_memory),e)&&
        score_working_tree(work,scratch,{2,8,1000000},score,e));CHECK(tree->mutations.size()==3&&score.score==0);}
    REQUIRE(w.drop_graph(sample,e));CHECK(kept.unchanged(*out)&&unchanged.unchanged(*original));
    const larch3::object_handle outputs[]{untrimmed,trimmed,again};larch3::resident_validation_report validation{};REQUIRE(w.validate_graphs(outputs,3,validation,e));
    if(workers==1){memory_budget writer{fc::mib},reload{32*fc::mib};native_save_metrics metrics{};input_source file{};graph loaded{};
      REQUIRE(w.save_graph(trimmed,saved,writer,e,metrics)&&file.open(saved,{},reload,e)&&load_native(file.view(),options(reload),loaded,e)&&finalize_graph(loaded,options(reload),e));
      CHECK(literal_payload(loaded,best(),scratch,e));CHECK(!unlink(saved));}
    // The dense oracle records source copy work; run it AFTER ledger witnesses.
    CHECK(kept.unchanged(*out)&&unchanged.unchanged(*original)&&literal_payload(*out,best(),scratch,e)&&literal_payload(*original,full(),scratch,e));w.clear();
  }
  CHECK(!main.current()&&!scratch.current());
}
} // namespace
int main(){reference();char directory[]="/tmp/ogi-publish-trimmed-XXXXXX";if(!mkdtemp(directory))return 1;char input[512]{},saved[512]{};
  snprintf(input,sizeof input,"%s/input.pb",directory);snprintf(saved,sizeof saved,"%s/best.pb",directory);
  {memory_budget memory{32*fc::mib},writer{fc::mib};graph source{};error e{};if(!fc::emit(full(),source,options(memory),e)||!save_native(source,input,writer,e))return 1;}
  resident(input,saved,storage_backend::chain,1);resident(input,saved,storage_backend::cdra,4);CHECK(!unlink(input));CHECK(!rmdir(directory));
  if(!failures)puts("canonical CURRENT all-minimum publication preserves two genotypes/occurrences and independent owned siblings P1P4");return failures?1:0;}
