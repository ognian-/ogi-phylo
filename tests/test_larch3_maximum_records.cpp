#include "minimum_sampling_fixture.hpp"
#include "fitch_fixture.hpp"
#include "larch3_science_fixture.hpp"
#include <ogi_phylo/input.hpp>
#include <ogi_phylo/save_native.hpp>
#include <ogi_phylo/sampling_view.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace mt=minimum_test;
namespace {
constexpr uint64_t mib=uint64_t{1}<<20;
int failures{};
void check(bool value,int line){if(!value){fprintf(stderr,"maximum records science at %d\n",line);++failures;}}
#define CHECK(v) check(bool(v),__LINE__)
#define REQUIRE(v) do{if(!(v)){check(false,__LINE__);return;}}while(false)
load_options options(memory_budget& memory,storage_backend storage=storage_backend::chain,const graph* source=nullptr){
  load_options o{.memory=&memory,.storage=storage,.workers=1,.max_nodes=512,.max_edges=2048};
  if(source)o.root_boundary={&source->genome_storage,source->nodes[source->root].genome};return o;}
mt::model model(bool boundary=false){auto m=mt::tied();m.state[3][0]=m.state[4][0]=1;m.state[0][0]=boundary?1:0;m.arcs[0].weight=99;m.arcs[1].weight=-0.0f;return m;}
uint64_t maximum(const mt::worlds& all){uint64_t best{};for(uint64_t i=0;i<all.count;++i)if(all.values[i].cost>best)best=all.values[i].cost;return best;}
mt::worlds optimal(const mt::worlds& all,bool high){mt::worlds chosen{};const auto best=high?maximum(all):all.minimum();for(uint64_t i=0;i<all.count;++i)if(all.values[i].cost==best)chosen.values[chosen.count++]=all.values[i];return chosen;}
// Union the independently enumerated physical worlds, retaining each source
// node once and traversing source edge order. No plan/cost/trim helper is used.
bool united(const graph& source,const mt::worlds& chosen,mt::tree& out){bool edges[mt::edge_cap]{},nodes[mt::node_cap]{};out={};
  for(uint64_t i=0;i<chosen.count;++i)for(uint64_t e=0;e<chosen.values[i].edge_count;++e)edges[chosen.values[i].edges[e]]=true;
  nodes[source.root]=true;out.nodes[out.node_count++]=source.root;
  for(uint64_t head=0;head<out.node_count;++head){const auto& p=source.nodes[out.nodes[head]];for(uint64_t k=0;k<p.outgoing_count;++k){const auto e=source.outgoing[p.outgoing_begin+k];if(!edges[e])continue;
      if(out.edge_count==mt::edge_cap)return false;out.edges[out.edge_count++]=e;out.cost+=source.edges[e].mutation_count;const auto c=source.edges[e].child;
      if(!nodes[c]){if(out.node_count==mt::node_cap)return false;nodes[c]=true;out.nodes[out.node_count++]=c;}}}return true;}
bool bytes(const graph& g,text_ref text,const char* value){const auto n=strlen(value);if(text.size!=n||text.offset>g.strings.size()||n>g.strings.size()-text.offset)return false;for(uint64_t i=0;i<n;++i)if(g.strings[text.offset+i]!=uint8_t(value[i]))return false;return true;}
// After the producer is gone, check owned text/genomes/endpoints against the
// original literal model, using copied source coordinates, not pointer hashes.
bool detached(const graph& g,const mt::tree& expected,const mt::model& m){if(!g.finalized||g.root||g.nodes.size()!=expected.node_count||g.edges.size()!=expected.edge_count||g.mutations.size()!=expected.cost||g.alleles.size()!=expected.cost||!bytes(g,g.reference_sequence,"AAA")||!bytes(g,g.reference_id,"ref")||g.newick.size)return false;
  for(uint64_t n=0;n<expected.node_count;++n){const auto original=expected.nodes[n];const auto& node=g.nodes[n];const char label[]{char('A'+original),0};
    if(node.source_id!=int64_t(original)||!bytes(g,node.label,label)||node.annotation_count!=1||!bytes(g,g.annotations[node.annotations_begin],original%2?"xy":"tag"))return false;
    for(int32_t p=1;p<=3;++p)if(fitch_test::base(g,n,p)!=m.state[original][p-1])return false;
    if(m.name[original]){const char name[]{char(m.name[original]),0};if(!node.compat_sample_present||node.sample_count!=1||!bytes(g,node.compat_sample,name)||!bytes(g,g.samples[node.samples_begin],name))return false;}
    else if(node.compat_sample_present||node.sample_count)return false;}
  for(uint64_t e=0;e<expected.edge_count;++e){const auto original=expected.edges[e];const auto& a=m.arcs[original];const auto& b=g.edges[e];
    if(b.source_id!=int64_t(original)||expected.nodes[b.parent]!=a.parent||expected.nodes[b.child]!=a.child||b.clade!=a.clade||larch3_test::float_bits(b.weight)!=larch3_test::float_bits(a.weight))return false;
    uint64_t cursor{};for(unsigned p=0;p<3;++p)if(m.state[a.parent][p]!=m.state[a.child][p]){if(cursor>=b.mutation_count)return false;const auto& v=g.mutations[b.mutation_begin+cursor++];
      if(v.position!=int32_t(p+1)||v.parent!=m.state[a.parent][p]||!v.has_reference||v.reference||v.allele_count!=1||g.alleles[v.alleles_begin]!=m.state[a.child][p]||!bytes(g,v.chromosome,"tag"))return false;}if(cursor!=b.mutation_count)return false;}
  return true;}
bool payload(const fitch_test::frozen& frozen,const graph& g){bool same=frozen.count==fitch_test::frozen::size(g);if(same)frozen.transfer(g,nullptr,same);return same;}
void plan_report(const mutation_record_plan& plan,const mutation_record_report& r,uint64_t cost,uint64_t full,uint64_t trees){CHECK(r.attempted&&r.prepared&&!r.cancelled&&r.objective==mutation_record_objective::maximum&&r.optimal_mutations==cost&&r.optimal_mutations_including_ua==full&&r.optimal_trees==trees&&!r.minimum_mutations&&!r.minimum_mutations_including_ua&&!r.minimum_trees);
  CHECK(plan.objective()==mutation_record_objective::maximum&&plan.optimal_mutations()==cost&&plan.optimal_mutations_including_ua()==full&&plan.optimal_trees()==trees&&!plan.minimum_mutations()&&!plan.minimum_mutations_including_ua()&&!plan.minimum_trees());}
void assigned(const graph& source,memory_budget& output,memory_budget& setup,storage_backend storage,uint64_t score,error& e){graph result{};tree_fitch fitch{};fitch_metrics report{};REQUIRE(fitch.initialize(source,options(setup,storage,&source),e)&&fitch.reassign(result,options(output,storage,&source),{},report,e)&&fitch.verify(result,options(output,storage,&source),{},e));
  CHECK(report.source_score==source.mutations.size()&&report.score==score&&report.ua_score==score&&result.mutations.size()==score&&fitch_test::payload(source,result));
  for(uint64_t n=0;n<result.nodes.size();++n)for(int32_t p=1;p<=3;++p)CHECK(fitch_test::base(result,n,p)==(n==result.root&&p==1?int32_t(score):0));}
void native_science(storage_backend storage,bool boundary){memory_budget source_memory{32*mib},plan_memory{16*mib},output_memory{64*mib},scratch{16*mib},assigned_memory{32*mib};error e{};
  {graph kept[2]{},trimmed{};mt::tree expected[2]{},union_expected{};const auto literal=model(boundary);
    {graph source{};REQUIRE(mt::emit(literal,source,options(source_memory,storage),e));fitch_test::frozen frozen{source};mt::worlds all{};REQUIRE(all.enumerate(source));CHECK(all.count==3&&all.values[0].cost==uint64_t(boundary)&&all.values[1].cost==2+uint64_t(boundary)&&all.values[2].cost==2+uint64_t(boundary));const auto high=optimal(all,true);CHECK(high.count==2);REQUIRE(united(source,high,union_expected));CHECK(union_expected.node_count==8&&union_expected.edge_count==8&&union_expected.cost==4+uint64_t(boundary));
      mutation_record_plan plan{};mutation_record_report prepared{};REQUIRE(plan.initialize(source,options(plan_memory,storage,&source),mutation_record_objective::maximum,mutation_record_root_policy::include_ua,minimum_sampling_policy::full_optimal_trees,tree_count_scope::optimal,prepared,e));plan_report(plan,prepared,2+uint64_t(boundary),2+uint64_t(boundary),2);
      tree_sampler sampler{};REQUIRE(sampler.initialize(plan,e));CHECK(sampler.sampling_domain()==tree_sampling_domain::maximum_records);
      for(uint64_t id=0;id<2;++id){sampling_metrics r{};REQUIRE(mt::oracle(source,high,1979,id,expected[id])&&sampler.sample(1979,id,kept[id],options(output_memory,storage,&source),r,e));CHECK(mt::exact(source,kept[id],expected[id])&&mt::observations(r,expected[id])&&r.rng_draws==1&&expected[id].edges[1]==(id?5u:6u));REQUIRE(sampler.verify(kept[id],options(scratch,storage,&source),e));}
      mutation_record_trim_report tr{};mutation_record_trim_validation_report proof{};REQUIRE(plan.trim(trimmed,options(output_memory,storage,&source),tr,e)&&plan.verify_trim(trimmed,options(scratch,storage,&source),proof,e));CHECK(tr.complete&&proof.complete&&tr.objective==mutation_record_objective::maximum&&proof.objective==mutation_record_objective::maximum&&tr.optimal_mutations==plan.optimal_mutations()&&!tr.minimum_mutations&&tr.projection.selected_mutations==union_expected.cost&&mt::exact(source,trimmed,union_expected));
      // Local maximum and counted maximum select the same two physical ties.
      {mutation_record_plan local{};mutation_record_report r{};REQUIRE(local.initialize(source,options(scratch,storage,&source),mutation_record_objective::maximum,mutation_record_root_policy::include_ua,minimum_sampling_policy::local_edges,tree_count_scope::none,r,e));plan_report(local,r,2+uint64_t(boundary),2+uint64_t(boundary),0);tree_sampler s{};REQUIRE(s.initialize(local,e));memory_budget own{16*mib};graph out{};sampling_metrics sampled{};REQUIRE(s.sample(1979,0,out,options(own,storage,&source),sampled,e));CHECK(mt::exact(source,out,expected[0])&&mt::observations(sampled,expected[0]));
        if(!boundary){memory_budget view_memory{8*mib},validation{8*mib};sampled_tree_view view{};graph materialized{};sampling_metrics observed{};
          REQUIRE(s.sample_view(1979,0,view,options(view_memory,storage,&source),observed,e)&&s.verify_view(view,options(validation,storage,&source),e));CHECK(mt::observations(observed,expected[0]));
          REQUIRE(s.materialize_view(view,materialized,options(own,storage,&source),observed,e));CHECK(mt::exact(source,materialized,expected[0])&&mt::observations(observed,expected[0])&&!validation.current());}}
      if(boundary){mutation_record_plan exclude{};mutation_record_report r{};REQUIRE(exclude.initialize(source,options(scratch,storage,&source),mutation_record_objective::maximum,mutation_record_root_policy::exclude_ua,minimum_sampling_policy::full_optimal_trees,tree_count_scope::optimal,r,e));plan_report(exclude,r,2,3,2);tree_sampler s{};REQUIRE(s.initialize(exclude,e));memory_budget own{16*mib};graph out{};sampling_metrics sampled{};REQUIRE(s.sample(1979,1,out,options(own,storage,&source),sampled,e));CHECK(mt::exact(source,out,expected[1])&&mt::observations(sampled,expected[1])&&sampled.selected_mutations==3);}
      else{minimum_mutation_plan old{};minimum_mutation_report r{};REQUIRE(old.initialize(source,options(scratch,storage,&source),minimum_sampling_policy::local_edges,tree_count_scope::all,r,e));CHECK(r.objective==mutation_record_objective::minimum&&!r.minimum_mutations&&r.all_trees==3&&old.all_trees()==3);tree_sampler low{},every{};REQUIRE(low.initialize(old,e)&&every.initialize(old,tree_sampling_domain::all_uniform,e));memory_budget own{32*mib};graph min_tree{},min_trim{},all_tree{};sampling_metrics sampled{};mt::tree low_expected{},low_union{};const auto low_worlds=optimal(all,false);REQUIRE(mt::oracle(source,all,1979,0,low_expected)&&low.sample(1979,0,min_tree,options(own,storage,&source),sampled,e));CHECK(mt::exact(source,min_tree,low_expected)&&sampled.selected_mutations==0);minimum_trim_report trimmed_report{};REQUIRE(united(source,low_worlds,low_union)&&old.trim(min_trim,options(own,storage,&source),trimmed_report,e));CHECK(mt::exact(source,min_trim,low_union)&&min_trim.nodes.size()==5&&min_trim.edges.size()==4);
        REQUIRE(every.sample(1979,0,all_tree,options(own,storage,&source),sampled,e));CHECK(every.sampling_domain()==tree_sampling_domain::all_uniform);bool found{};for(uint64_t i=0;i<all.count;++i)found|=mt::exact(source,all_tree,all.values[i]);CHECK(found);}
      CHECK(frozen.unchanged(source));
    }CHECK(!source_memory.current()&&!plan_memory.current()&&!scratch.current());
    for(unsigned i=0;i<2;++i){CHECK(detached(kept[i],expected[i],literal));REQUIRE(validate_semantics(kept[i],options(scratch,storage,&kept[i]),e));}CHECK(detached(trimmed,union_expected,literal));mt::worlds retained{};REQUIRE(retained.enumerate(trimmed));CHECK(retained.count==2&&retained.values[0].cost==2+uint64_t(boundary)&&retained.values[1].cost==2+uint64_t(boundary));
    assigned(kept[0],assigned_memory,scratch,storage,boundary?1:0,e);CHECK(!assigned_memory.current()&&!scratch.current());
  }CHECK(!output_memory.current());}
byte_view text(const char* s){return {reinterpret_cast<const uint8_t*>(s),strlen(s)};}
bool submit(larch3::command_frontend& front,larch3::workspace& w,const char* source,unsigned workers,error& e){larch3::dispatch_result result{};if(!front.begin(text(source),e)||front.refine(workers,e)!=larch3::parse_status::ready||!front.dispatch(w,nullptr,result,e)){fprintf(stderr,"maximum command %s: %s\n",source,e.message);return false;}return result.committed_commands==1;}
void resident(const char* path,bool authored){memory_budget main{64*mib},parse{16*mib};error e{};const unsigned workers=authored?4:1;
  {auto o=larch3_test::options(authored?storage_backend::cdra:storage_backend::chain,workers);o.aggregate_bytes=1024*mib;larch3::workspace w{main,o};larch3::command_frontend front{parse};larch3::object_handle source{},samples[4]{},trimmed{},again[4]{};REQUIRE(w.load("source",path,source,e));const auto* input=w.graph_view(source,e);REQUIRE(input);fitch_test::frozen frozen{*input};const auto* stable=&input->nodes[input->root];mt::worlds all{};REQUIRE(all.enumerate(*input));CHECK(all.count==3&&all.minimum()==0&&maximum(all)==2);const auto high=optimal(all,true);mt::tree expected[2]{},union_expected{};REQUIRE(mt::oracle(*input,high,1979,0,expected[0])&&mt::oracle(*input,high,1979,1,expected[1])&&united(*input,high,union_expected));
    if(authored){REQUIRE(submit(front,w,"sample_max_many(maxes,source,1979,0,2);",workers,e)&&w.lookup("maxes_0",samples[0],e)&&w.lookup("maxes_1",samples[1],e));REQUIRE(submit(front,w,"trim_max(trimmed,source);",workers,e)&&w.lookup("trimmed",trimmed,e));}
    else{larch3::resident_maximum_sample_report r{};REQUIRE(w.sample_max_trees("maxes",source,1979,0,2,samples,r,e));CHECK(r.common.published==2&&r.common.batch.succeeded==2&&!r.common.controller.current_bytes&&r.preparation.objective==mutation_record_objective::maximum&&r.preparation.optimal_mutations==2&&r.preparation.optimal_trees==2&&!r.preparation.minimum_mutations&&!r.preparation.minimum_trees);for(unsigned i=0;i<2;++i)CHECK(mt::observations(r.common.jobs[i].sampling,expected[i]));larch3::resident_record_trim_report t{};REQUIRE(w.trim_max_graph("trimmed",source,trimmed,t,e));CHECK(t.attempted&&t.completed&&t.published&&t.trim.complete&&t.verification.complete&&t.preparation.optimal_mutations==2&&t.trim.projection.selected_mutations==4&&!t.controller.current_bytes&&!t.score.current_bytes&&t.output.current_bytes);}
    const auto* a=w.graph_view(samples[0],e);const auto* b=w.graph_view(samples[1],e);const auto* t=w.graph_view(trimmed,e);REQUIRE(a&&b&&t);CHECK(mt::exact(*input,*a,expected[0])&&mt::exact(*input,*b,expected[1])&&mt::exact(*input,*t,union_expected)&&payload(frozen,*input)&&&input->nodes[input->root]==stable);fitch_test::frozen copied_a{*a},copied_b{*b},copied_trim{*t};
    REQUIRE(w.drop_graph(source,e));CHECK(payload(copied_a,*a)&&payload(copied_b,*b)&&payload(copied_trim,*t));
    if(authored){REQUIRE(submit(front,w,"sample_max_many(again,trimmed,1979,0,2);",workers,e)&&w.lookup("again_0",again[0],e)&&w.lookup("again_1",again[1],e));}
    else{larch3::resident_maximum_sample_report r{};REQUIRE(w.sample_max_trees("again",trimmed,1979,0,2,again,r,e));CHECK(r.preparation.optimal_trees==2&&r.preparation.optimal_mutations==2);}
    mt::worlds after{};REQUIRE(after.enumerate(*t));for(unsigned i=0;i<2;++i){mt::tree selected{};const auto* out=w.graph_view(again[i],e);REQUIRE(out&&mt::oracle(*t,after,1979,i,selected));CHECK(mt::exact(*t,*out,selected));}REQUIRE(w.drop_graph(trimmed,e));
    larch3::object_handle assigned{};if(authored){REQUIRE(submit(front,w,"fitch(assigned,maxes_0);",workers,e)&&w.lookup("assigned_0",assigned,e));}
    else{larch3::resident_fitch_request job{samples[0],"assigned_0"};larch3::object_handle out[4]{};larch3::resident_fitch_report report{};REQUIRE(w.fitch_trees(&job,1,out,report,e));assigned=out[0];CHECK(report.jobs[0].reassignment.source_score==2&&!report.jobs[0].reassignment.score&&!report.jobs[0].reassignment.ua_score);}
    const auto* fitted=w.graph_view(assigned,e);REQUIRE(fitted);uint64_t score{},ua{};CHECK(fitch_test::exact(*a,*fitted,score,ua,e)&&!score&&!ua&&fitted->mutations.size()==0&&fitted->nodes.size()==7&&fitted->edges.size()==6&&payload(copied_a,*a));
    for(unsigned i=0;i<2;++i){REQUIRE(w.drop_graph(samples[i],e)&&w.drop_graph(again[i],e));}REQUIRE(w.drop_graph(assigned,e));CHECK(!w.object_count());
  }CHECK(!main.current()&&!parse.current());}
}
int main(){char directory[]="/tmp/ogi-max-record-science-XXXXXX";if(!mkdtemp(directory))return 1;char path[512]{};snprintf(path,sizeof path,"%s/source.pb",directory);
  {memory_budget source_memory{32*mib},writer{8*mib};graph source{};error e{};if(!mt::emit(model(),source,options(source_memory),e)||!save_native(source,path,writer,e))return 1;}
  native_science(storage_backend::chain,false);native_science(storage_backend::cdra,true);resident(path,false);resident(path,true);CHECK(!unlink(path)&&!rmdir(directory));
  if(!failures)puts("maximum stored-record worlds/ties/owned trim versus Fitch, legacy minimum/ALL and native/resident/authored lifetimes pass");return failures?1:0;}
