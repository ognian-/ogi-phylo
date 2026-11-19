#include "fixture_graph.hpp"
#include <ogi_phylo/larch3_frontend.hpp>
#include <ogi_phylo/larch3_workspace.hpp>
#include <ogi_phylo/save_native.hpp>
#include <errno.h>
#include <unistd.h>

// Source-authored integration controls. Expected scores are explicit fixture
// contracts; this file does not execute the independent numerical oracle.
namespace t=native_chart_test;
using namespace ogi_phylo;
using namespace ogi_phylo::larch3;
namespace {
workspace_options policy(storage_backend storage=storage_backend::chain){
  workspace_options p{};p.storage=storage;p.aggregate_bytes=512*t::mib;
  p.controller_bytes=p.working_bytes=p.score_bytes=p.output_bytes=32*t::mib;
  p.max_nodes=4096;p.max_edges=16384;p.max_node_site_work=1000000;
  p.native_chart.limits={.max_work=10000000,.max_combinations=100000,.max_states=100000,
    .max_patterns=100000,.max_nodes=4096,.max_edges=16384};return p;
}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool same(object_handle a,object_handle b){return a.owner==b.owner&&a.slot==b.slot&&a.generation==b.generation;}
void fixture_file(const t::fixture& f,const char* path){
  // This path belongs to this test's private temporary directory. Native save
  // deliberately refuses replacement, so retire the previous case explicitly.
  NC_CHECK(!unlink(path)||errno==ENOENT);
  memory_budget source{16*t::mib},writer{8*t::mib};error e{};
  {graph g{};t::build_fixture(f,source,g,e);NC_CHECK(save_native(g,path,writer,e));}
  NC_CHECK(!source.current()&&!writer.current());
}
struct score {uint64_t total{},ua{};};
score assigned_score(const graph& g,error& e){
  score result{};
  for(uint64_t edge_id=0;edge_id<g.edges.size();++edge_id){const auto& edge=g.edges[edge_id];
    for(uint64_t site=0;site<g.reference_sequence.size;++site){
      const int32_t reference=t::base(char(g.strings[g.reference_sequence.offset+site]));
      bool pp{},cp{};int32_t parent{},child{};
      NC_CHECK(g.genome_storage.lookup(g.nodes[edge.parent].genome,int32_t(site+1),pp,parent,e));
      NC_CHECK(g.genome_storage.lookup(g.nodes[edge.child].genome,int32_t(site+1),cp,child,e));
      const bool changed=(pp?parent:reference)!=(cp?child:reference);
      result.total+=changed;if(edge.parent==g.root)result.ua+=changed;
    }
  }return result;
}
void retired(const resident_native_dag_chart_report& r){
  NC_CHECK(!r.controller.current_bytes&&!r.scratch.current_bytes&&!r.working.current_bytes);
  const native_dag_chart_budget* budgets[]{&r.controller,&r.scratch,&r.working,&r.output};
  for(const auto* b:budgets)NC_CHECK(b->current_bytes<=b->peak_bytes&&b->peak_bytes<=b->limit_bytes&&b->scratch_peak_bytes<=b->peak_bytes);
}
void typed(const t::fixture& fixture,uint64_t expected,const char* path,storage_backend storage){
  t::stage="workspace-detached-fresh-Fitch";fixture_file(fixture,path);
  memory_budget memory{64*t::mib};error e{};
  {workspace w{memory,policy(storage)};object_handle source{},winner{};
    NC_CHECK(w.load("source",path,source,e));const auto* before=w.graph_view(source,e);NC_CHECK(before);
    const auto frozen=t::fingerprint(*before),loads=w.load_count();const auto* stable=&before->nodes[before->root];
    resident_native_dag_chart_report r{};NC_CHECK(w.chart_free("winner",source,winner,r,e));
    NC_CHECK(r.outcome==native_dag_chart_outcome::exact_witness&&r.published&&r.verified&&r.source_verified&&r.reassigned);
    NC_CHECK(r.chart.completed&&r.chart.optimal&&r.chart.best_score==expected&&r.verification.score==expected);
    NC_CHECK(r.output_slot==winner.slot&&r.output_generation==winner.generation&&r.source_slot==source.slot);
    NC_CHECK(t::fingerprint(*before)==frozen&&&before->nodes[before->root]==stable&&w.load_count()==loads);
    retired(r);NC_CHECK(r.output.current_bytes&&r.reserved_bytes<=policy(storage).aggregate_bytes);
    const auto* output=w.graph_view(winner,e);NC_CHECK(output&&output->memory!=before->memory);
    t::exact_leaf_observations(fixture,*output,e);const auto score=assigned_score(*output,e);
    NC_CHECK(score.total==expected&&score.ua==r.verification.ua_score);
    NC_CHECK(w.drop_graph(source,e));NC_CHECK(!w.graph_view(source,e));
    output=w.graph_view(winner,e);NC_CHECK(output);t::exact_leaf_observations(fixture,*output,e);
    memory_budget validation{8*t::mib};NC_CHECK(validate_semantics(*output,t::options(validation),e));
    NC_CHECK(assigned_score(*output,e).total==expected&&!validation.current());
    const auto sentinel=winner;resident_native_dag_chart_report bad{};
    NC_CHECK(!w.chart_free("absent",source,winner,bad,e)&&same(winner,sentinel)&&!bad.published&&
      bad.outcome==native_dag_chart_outcome::invalid&&w.object_count()==1);
    NC_CHECK(w.drop_graph(winner,e)&&!w.object_count());
  }NC_CHECK(!memory.current());
}
void limits(const t::fixture& fixture,const char* path){
  t::stage="workspace-score-only-and-failed-output-retirement";fixture_file(fixture,path);
  const uint64_t expected=3;
  for(unsigned mode=0;mode<4;++mode){memory_budget memory{64*t::mib};error e{};auto p=policy();
    if(mode==0)p.native_chart.max_outputs=0;if(mode==1)p.output_bytes=128;
    if(mode==2)p.native_chart.limits.max_work=1;if(mode==3)p.aggregate_bytes=64*t::mib;
    {workspace w{memory,p};object_handle input{},result{7,19,nullptr};NC_CHECK(w.load("input",path,input,e));
      const auto sentinel=result;const auto* g=w.graph_view(input,e);NC_CHECK(g);const auto fingerprint=t::fingerprint(*g);
      resident_native_dag_chart_report r{};const bool accepted=w.chart_free("output",input,result,r,e);
      NC_CHECK(!r.published&&same(result,sentinel)&&w.object_count()==1&&t::fingerprint(*g)==fingerprint);
      if(mode==0)NC_CHECK(accepted&&r.outcome==native_dag_chart_outcome::exact_score_only&&
        r.score_available&&r.chart.best_score==expected&&!r.materialization.attempted&&!r.verified);
      if(mode==1)NC_CHECK(!accepted&&r.outcome==native_dag_chart_outcome::exact_score_only&&
        r.chart.best_score==expected&&r.score_available&&!r.output.current_bytes);
      if(mode==2)NC_CHECK(!r.chart.optimal&&!r.verified&&!r.score_available&&r.outcome==native_dag_chart_outcome::incomplete_no_witness);
      if(mode==3)NC_CHECK(!accepted&&!r.attempted&&e.code==errc::resource_limit);
      retired(r);NC_CHECK(w.drop_graph(input,e));
    }NC_CHECK(!memory.current());
  }
  t::stage="workspace-captured-cancellation";
  for(unsigned mode=0;mode<2;++mode){memory_budget memory{64*t::mib};error e{};ogi::stop_source stop{};auto p=policy();
    if(mode)p.native_chart.limits.cancellation=stop.get_token();else p.cancellation=stop.get_token();
    {workspace w{memory,p};object_handle input{},result{};NC_CHECK(w.load("input",path,input,e));stop.request_stop();
      resident_native_dag_chart_report r{};NC_CHECK(!w.chart_free("output",input,result,r,e));
      NC_CHECK(r.cancelled&&!r.published&&!r.verified&&r.outcome==native_dag_chart_outcome::incomplete_no_witness);
      retired(r);NC_CHECK(w.object_count()==1&&w.drop_graph(input,e));}
    NC_CHECK(!memory.current());
  }
}
bool contains(FILE* file,const char* value){NC_CHECK(!fflush(file)&&!fseek(file,0,SEEK_SET));char row[16384]{};
  while(fgets(row,sizeof row,file))if(strstr(row,value))return true;return false;}
bool dispatch(command_frontend& f,workspace& w,const char* command,uint64_t commits,FILE* out,error& e){
  NC_CHECK(f.begin(text(command),e));const auto status=f.refine(1,e);dispatch_result result{};
  if(status!=parse_status::ready){NC_CHECK(status==parse_status::invalid&&!commits);return false;}
  const bool ok=f.dispatch(w,out,result,e);NC_CHECK(result.committed_commands==commits);return ok;
}
void authored(const t::fixture& fixture,const char* path){
  t::stage="workspace-authored-grammar-append-and-failed-suffix";fixture_file(fixture,path);
  memory_budget memory{64*t::mib},parse{16*t::mib};error e{};
  {workspace w{memory,policy()};object_handle input{},winner{};NC_CHECK(w.load("input",path,input,e));
    command_frontend f{parse};NC_CHECK(f.begin(text("chart_free(winner,"),e)&&f.refine(1,e)==parse_status::need_input);
    NC_CHECK(f.append(text("input);\n"),e)&&f.refine(4,e)==parse_status::ready);
    dispatch_result result{};FILE* out=tmpfile();NC_CHECK(out&&f.dispatch(w,out,result,e)&&result.committed_commands==1);
    NC_CHECK(contains(out,"outcome=exact_witness")&&contains(out,"source_verified=1")&&
      contains(out,"whole_total_available=1")&&contains(out,"max_outputs=1"));
    NC_CHECK(f.dispatch(w,out,result,e)&&result.committed_commands==1&&w.object_count()==2);NC_CHECK(!fclose(out));
    const char* bad[]{"chart_free();","chart_free(out);","chart_free(out,input,extra);",
      "chart_free(1,input);","chart_free(out,(input));","chart_free(out,input,);"};
    for(const auto* command:bad)NC_CHECK(!dispatch(f,w,command,0,nullptr,e)&&w.object_count()==2);
    out=tmpfile();NC_CHECK(out&&!dispatch(f,w,"stats(input);chart_free(absent,missing);drop(input);",1,out,e));
    NC_CHECK(contains(out,"outcome=invalid")&&contains(out,"published=0")&&w.object_count()==2);NC_CHECK(!fclose(out));
    NC_CHECK(w.lookup("winner",winner,e)&&w.drop_graph(input,e));const auto* g=w.graph_view(winner,e);NC_CHECK(g);
    t::exact_leaf_observations(fixture,*g,e);NC_CHECK(w.drop_graph(winner,e));
  }NC_CHECK(!memory.current()&&!parse.current());
}
#if defined(OGI_PHYLO_HAVE_FOPENCOOKIE) && OGI_PHYLO_HAVE_FOPENCOOKIE
void machine(const t::fixture& fixture,const char* path){
  t::stage="workspace-framed-machine-session-same-command";fixture_file(fixture,path);
  memory_budget memory{64*t::mib},parse{16*t::mib};error e{};
  {workspace w{memory,policy()};object_handle input{};NC_CHECK(w.load("input",path,input,e));command_frontend f{parse};
    FILE* requests=tmpfile();FILE* output=tmpfile();FILE* diagnostics=tmpfile();NC_CHECK(requests&&output&&diagnostics);
    const char* commands[]{"chart_free(winner,input);\n","drop(input);validate(winner);\n"};
    for(unsigned i=0;i<2;++i)NC_CHECK(fprintf(requests,"request %u %zu\n%s",i+1,strlen(commands[i]),commands[i])>0);
    NC_CHECK(!fflush(requests)&&!fseek(requests,0,SEEK_SET)&&run_machine_session(requests,output,diagnostics,w,f,1,e));
    NC_CHECK(contains(output,"outcome=exact_witness")&&contains(output,"done id=1 ok=1")&&contains(output,"done id=2 ok=1"));
    object_handle winner{};NC_CHECK(w.lookup("winner",winner,e));const auto* g=w.graph_view(winner,e);NC_CHECK(g);
    t::exact_leaf_observations(fixture,*g,e);NC_CHECK(w.drop_graph(winner,e));
    NC_CHECK(!fclose(requests)&&!fclose(output)&&!fclose(diagnostics));
  }NC_CHECK(!memory.current()&&!parse.current());
}
#endif
}
int main(){
  char directory[]="/tmp/ogi-native-chart-workspace-XXXXXX";NC_CHECK(mkdtemp(directory));
  char path[1024]{};NC_CHECK(snprintf(path,sizeof path,"%s/fixture.pb",directory)>0);
  typed(t::recombination(),2,path,storage_backend::chain);typed(t::weighted_reference_classes(),10,path,storage_backend::cdra);
  limits(t::cross_pattern(),path);authored(t::cross_pattern(),path);
#if defined(OGI_PHYLO_HAVE_FOPENCOOKIE) && OGI_PHYLO_HAVE_FOPENCOOKIE
  machine(t::cross_pattern(),path);
#endif
  NC_CHECK(!unlink(path)&&!rmdir(directory));puts("native DAG chart workspace PASS");
}
