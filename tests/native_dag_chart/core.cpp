#include "fixture_graph.hpp"
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/fitch.hpp>
#include <ogi/type_traits.hpp>

// Source-authored independent fixtures: Root alone builds/runs and reads data.
namespace {
using namespace native_chart_test;
constexpr dag_fitch_chart_limits generous{.max_work=1000000000,.max_combinations=100000,
  .max_states=100000,.max_patterns=64,.max_nodes=4096,.max_edges=16384};
static_assert(!ogi::is_constructible_v<dag_fitch_chart,const dag_fitch_chart&>);
#define NC_CALL(x) do {if(!(x)){fprintf(stderr,"error=%u offset=%llu message=%s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}}while(false)
const topology& selected_topology(const oracle_result& oracle,const buffer<uint64_t>& edges){
  uint64_t mask{};for(size_t e=0;e<edges.size();++e){NC_CHECK(edges[e]<max_edges&&!has(mask,edges[e]));mask|=uint64_t{1}<<edges[e];}
  for(size_t t=0;t<oracle.count;++t)if(oracle.trees[t].edges==mask)return oracle.trees[t];NC_CHECK(false);return oracle.trees[0];}
void provenance(const graph& source,const graph& selected,const buffer<uint64_t>& nodes,const buffer<uint64_t>& edges,error& err){
  NC_CHECK(nodes.size()==selected.nodes.size()&&edges.size()==selected.edges.size());
  NC_CHECK(text_equal(source,source.reference_sequence,selected,selected.reference_sequence)&&text_equal(source,source.reference_id,selected,selected.reference_id));bool seen[max_nodes]{};
  for(uint64_t n=0;n<selected.nodes.size();++n){NC_CHECK(nodes[n]<source.nodes.size()&&!seen[nodes[n]]);seen[nodes[n]]=true;
    const auto& a=source.nodes[nodes[n]];const auto& b=selected.nodes[n];
    NC_CHECK(b.source_id==int64_t(nodes[n])&&a.kind==b.kind&&text_equal(source,a.label,selected,b.label));
    int genome_order{};NC_CALL(source.genome_storage.compare(a.genome,selected.genome_storage,b.genome,genome_order,err));NC_CHECK(genome_order==0);
    NC_CHECK(a.sample_count==b.sample_count&&a.annotation_count==b.annotation_count&&a.compat_sample_present==b.compat_sample_present);
    NC_CHECK(text_equal(source,a.compat_sample,selected,b.compat_sample));
    for(uint64_t i=0;i<a.sample_count;++i)NC_CHECK(text_equal(source,source.samples[a.samples_begin+i],selected,selected.samples[b.samples_begin+i]));
    for(uint64_t i=0;i<a.annotation_count;++i)NC_CHECK(text_equal(source,source.annotations[a.annotations_begin+i],selected,selected.annotations[b.annotations_begin+i]));}
  for(uint64_t e=0;e<selected.edges.size();++e){NC_CHECK(edges[e]<source.edges.size());const auto& a=source.edges[edges[e]];const auto& b=selected.edges[e];
    NC_CHECK(b.source_id==int64_t(edges[e])&&nodes[b.parent]==a.parent&&nodes[b.child]==a.child&&a.clade==b.clade&&memcmp(&a.weight,&b.weight,sizeof(float))==0);}}
void one_success(const fixture& f,uint64_t literal,size_t trees){
  stage=f.name;const auto oracle=exhaustive(f);NC_CHECK(oracle.minimum==literal&&oracle.count==trees);
  memory_budget source_memory{64*mib},owner_memory{64*mib},scratch_memory{64*mib},witness_memory{64*mib},output_memory{64*mib},verify_memory{64*mib};
  error err{};graph output;
  {
    graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);
    const auto source_current=source_memory.current(),source_allocations=source_memory.allocation_count();
    dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};NC_CALL(chart.initialize(source,source,owner_memory,scratch_memory,generous,metrics,err));
    NC_CHECK(metrics.attempted&&metrics.initialized&&!metrics.cancelled&&metrics.nodes==f.node_count&&metrics.edges==f.edge_count&&!scratch_memory.current());
    NC_CALL(chart.solve(scratch_memory,metrics,err));
    NC_CHECK(metrics.completed&&metrics.optimal&&metrics.witness_available&&metrics.best_score==literal&&metrics.status==dag_fitch_chart_status::optimal&&metrics.stop==dag_fitch_chart_stop::none&&!scratch_memory.current());
    dag_fitch_chart_metrics inspected{};NC_CALL(chart.inspect(inspected,err));NC_CHECK(inspected.best_score==literal&&inspected.optimal);
    {
      graph selected;buffer<uint64_t> nodes{witness_memory},edges{witness_memory};dag_fitch_chart_witness_metrics witness{};
      NC_CALL(chart.materialize_source_witness(selected,options(witness_memory),scratch_memory,witness,err,&nodes,&edges));
      NC_CHECK(witness.attempted&&witness.completed&&selected.finalized&&witness.nodes==selected.nodes.size()&&witness.edges==selected.edges.size()&&!scratch_memory.current());
      const auto& topology=selected_topology(oracle,edges);NC_CHECK(topology.score==literal);provenance(source,selected,nodes,edges,err);exact_leaf_observations(f,selected,err);
      tree_fitch fitch;NC_CALL(fitch.initialize(selected,options(witness_memory),err));fitch_metrics assigned{};
      NC_CALL(fitch.reassign(output,options(output_memory),{},assigned,err));NC_CHECK(assigned.score==literal&&assigned.source_score==topology.fixed_score);
      if(!strcmp(f.name,"unary-UA-once"))NC_CHECK(assigned.ua_score==1);
      NC_CALL(fitch.verify(output,options(verify_memory),{},err));exact_leaf_observations(f,output,err);
    }
    NC_CHECK(!witness_memory.current()&&!verify_memory.current()&&!scratch_memory.current());
    NC_CHECK(fingerprint(source)==before&&source_memory.current()==source_current&&source_memory.allocation_count()==source_allocations);
    chart.reset();NC_CHECK(!owner_memory.current());chart.reset();
  }
  // Fully owned output survives both borrowed providers and its chart owner.
  NC_CHECK(!source_memory.current()&&!owner_memory.current());NC_CALL(validate_semantics(output,options(verify_memory),err));exact_leaf_observations(f,output,err);
}
void oracle_controls(){
  stage="literal-oracle-controls";
  const auto cross=exhaustive(cross_pattern());NC_CHECK(cross.count==2&&cross.minimum==3&&cross.independent_site_minimum==2);
  const auto fixed=exhaustive(outside_fixed_minimum());NC_CHECK(fixed.minimum==1&&fixed.fixed_minimum==2);
  bool overlap=false;for(size_t t=0;t<fixed.count;++t)overlap|=fixed.trees[t].score==fixed.minimum&&fixed.trees[t].fixed_score==fixed.fixed_minimum;NC_CHECK(!overlap);
  const auto recombined=exhaustive(recombination());NC_CHECK(recombined.count==4&&recombined.minimum==2);
  size_t included{};for(size_t t=0;t<recombined.count;++t){const auto mask=recombined.trees[t].edges;
    // Root option-edge indices 1/2 select good/bad left, 3/4 good/bad right.
    if((has(mask,2)&&has(mask,3))||(has(mask,1)&&has(mask,4))){NC_CHECK(recombined.trees[t].score==3);++included;}}
  NC_CHECK(included==2);
}
void numeric_refusals(){
  stage="positive-numeric-caps-release-every-attempt";const auto f=cross_pattern();
  memory_budget source_memory{64*mib},owner_memory{64*mib},scratch_memory{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);
    // Both active original columns are distinct (AACC and ACAC, reference A).
    // The source has multiple coherent choices and more than one retained
    // state/combination. First qualify these PUBLIC resource observations.
    {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};NC_CALL(chart.initialize(source,source,owner_memory,scratch_memory,generous,metrics,err));
      NC_CALL(chart.solve(scratch_memory,metrics,err));NC_CHECK(metrics.optimal&&metrics.best_score==3&&metrics.patterns>1&&metrics.combinations>1&&metrics.states>1&&metrics.work>1);
      chart.reset();}NC_CHECK(!owner_memory.current()&&!scratch_memory.current());
    for(unsigned round=0;round<3;++round)for(unsigned kind=0;kind<4;++kind){
      auto cap=generous;dag_fitch_chart_stop wanted{};
      if(kind==0){cap.max_work=1;wanted=dag_fitch_chart_stop::work_limit;}
      if(kind==1){cap.max_combinations=1;wanted=dag_fitch_chart_stop::combination_limit;}
      if(kind==2){cap.max_states=1;wanted=dag_fitch_chart_stop::state_limit;}
      if(kind==3){cap.max_patterns=1;wanted=dag_fitch_chart_stop::pattern_limit;}
      {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};NC_CALL(chart.initialize(source,source,owner_memory,scratch_memory,cap,metrics,err));
        if(metrics.initialized)NC_CALL(chart.solve(scratch_memory,metrics,err));
        NC_CHECK(metrics.attempted&&!metrics.completed&&!metrics.optimal&&metrics.status==dag_fitch_chart_status::incomplete&&metrics.stop==wanted&&metrics.work<=cap.max_work);
        NC_CHECK(!scratch_memory.current());chart.reset();chart.reset();}
      NC_CHECK(!owner_memory.current()&&!scratch_memory.current()&&fingerprint(source)==before);}
    stage="zero-and-sentinel-numeric-limits-explicitly-invalid";
    for(unsigned round=0;round<3;++round)for(unsigned bad=0;bad<12;++bad){auto cap=generous;
      const unsigned kind=bad%6;const uint64_t bound=bad<6?0:UINT64_MAX;
      if(kind==0)cap.max_work=bound;if(kind==1)cap.max_combinations=bound;if(kind==2)cap.max_states=bound;
      if(kind==3)cap.max_patterns=bound;if(kind==4)cap.max_nodes=bound;if(kind==5)cap.max_edges=bound;
      {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};
        NC_CHECK(!chart.initialize(source,source,owner_memory,scratch_memory,cap,metrics,err));
        NC_CHECK(err.code==errc::invalid_graph&&metrics.status==dag_fitch_chart_status::invalid&&metrics.stop==dag_fitch_chart_stop::invalid&&!metrics.initialized&&!metrics.completed&&!metrics.optimal);
        NC_CHECK(!scratch_memory.current());chart.reset();chart.reset();}
      NC_CHECK(!owner_memory.current()&&!scratch_memory.current()&&fingerprint(source)==before);}
  }NC_CHECK(!source_memory.current());
}
void allocation_and_cancellation_refusals(){
  stage="allocation-cancellation-release-every-attempt";const auto f=cross_pattern();
  memory_budget source_memory{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);
    for(unsigned round=0;round<3;++round){
      for(unsigned kind=0;kind<2;++kind){memory_budget owner{kind?64*mib:1},scratch{kind?1:64*mib};
        {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};NC_CHECK(!chart.initialize(source,source,owner,scratch,generous,metrics,err));
          NC_CHECK(err.code==errc::resource_limit&&!metrics.optimal&&!scratch.current());chart.reset();}
        NC_CHECK(!owner.current()&&!scratch.current());}
      for(unsigned phase=0;phase<3;++phase){memory_budget owner{64*mib},scratch{64*mib},out_memory{64*mib};ogi::stop_source stop;NC_CHECK(stop.request_stop());
        {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};auto cap=generous;
          if(phase==0){cap.cancellation=stop.get_token();NC_CHECK(!chart.initialize(source,source,owner,scratch,cap,metrics,err));NC_CHECK(metrics.cancelled&&!metrics.optimal);}
          else {NC_CALL(chart.initialize(source,source,owner,scratch,cap,metrics,err));
            if(phase==1){NC_CHECK(!chart.solve(scratch,metrics,err,stop.get_token()));NC_CHECK(metrics.cancelled&&!metrics.optimal);}
            else {NC_CALL(chart.solve(scratch,metrics,err));graph out;buffer<uint64_t> nodes{out_memory},edges{out_memory};dag_fitch_chart_witness_metrics m{};
              NC_CHECK(!chart.materialize_source_witness(out,options(out_memory),scratch,m,err,&nodes,&edges,stop.get_token()));NC_CHECK(!m.completed&&nodes.empty()&&edges.empty());}}
          NC_CHECK(!scratch.current());chart.reset();}
        NC_CHECK(!owner.current()&&!scratch.current()&&!out_memory.current());}
      NC_CHECK(fingerprint(source)==before);
    }
  }NC_CHECK(!source_memory.current());
}
void observation_binding_and_domain(){
  stage="independent-original-observations-whole-reference-and-leaves";
  const auto f=cross_pattern();fixture obs{"independent-observation-star","AA",6};add(obs,0,1,0);
  for(size_t k=0;k<4;++k){add(obs,1,2+k,k);obs.names[2+k]=f.names[7+k];obs.states[2+k]=f.states[7+k];}
  memory_budget source_memory{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);
    for(unsigned kind=0;kind<5;++kind){memory_budget observation_memory{64*mib},owner{64*mib},scratch{64*mib};
      auto data=obs;
      if(kind==1)data.states[3]="AA"; // One original observation differs at the LAST position.
      if(kind==2)data.reference="AC"; // Same named leaves, a different exact reference.
      if(kind==3)data.names[3]="wrong";
      if(kind==4)data.names[3]="a"; // Physical leaves are distinct; names are duplicated.
      {graph original;build_fixture(data,observation_memory,original,err);const auto original_before=fingerprint(original);
        {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};
          if(kind==0){NC_CALL(chart.initialize(source,original,owner,scratch,generous,metrics,err));NC_CALL(chart.solve(scratch,metrics,err));NC_CHECK(metrics.optimal&&metrics.best_score==3);}
          else {NC_CHECK(!chart.initialize(source,original,owner,scratch,generous,metrics,err));NC_CHECK(!metrics.optimal&&!metrics.completed&&
            (err.code==errc::invalid_graph||err.code==errc::unsupported));}
          NC_CHECK(!scratch.current());chart.reset();}
        NC_CHECK(!owner.current()&&fingerprint(original)==original_before);}
      NC_CHECK(!observation_memory.current());}
    NC_CHECK(fingerprint(source)==before);
  }NC_CHECK(!source_memory.current());
  for(unsigned kind=0;kind<3;++kind){memory_budget source_budget{64*mib},owner{64*mib},scratch{64*mib};
    {auto data=f;if(kind==0)data.names[8]="a";graph source;build_fixture(data,source_budget,source,err);
      if(kind==1)source.nodes[7].sample_count=2; // Valid ordinary payload, condensed physical leaf.
      if(kind==2){source.nodes[7].sample_count=0;source.nodes[7].compat_sample_present=false;source.nodes[7].compat_sample={};}
      const auto before=fingerprint(source);{dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};
        NC_CHECK(!chart.initialize(source,source,owner,scratch,generous,metrics,err));NC_CHECK(!metrics.optimal&&!metrics.completed&&err.code==errc::unsupported);
        NC_CHECK(!scratch.current());chart.reset();}NC_CHECK(!owner.current()&&fingerprint(source)==before);}
    NC_CHECK(!source_budget.current());}
}
void source_and_output_caps(){
  stage="source-and-owned-output-caps";const auto f=cross_pattern();memory_budget source_memory{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto before=fingerprint(source);
    for(unsigned round=0;round<3;++round)for(unsigned kind=0;kind<2;++kind){memory_budget owner{64*mib},scratch{64*mib};
      {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};auto cap=generous;
        if(kind==0)cap.max_nodes=f.node_count-1;else cap.max_edges=f.edge_count-1;
        const bool ok=chart.initialize(source,source,owner,scratch,cap,metrics,err);
        NC_CHECK(!metrics.optimal&&!metrics.completed&&((!ok&&err.code==errc::resource_limit)||
          (ok&&metrics.status==dag_fitch_chart_status::incomplete&&metrics.stop==dag_fitch_chart_stop::memory_limit)));
        chart.reset();}NC_CHECK(!owner.current()&&!scratch.current());}
    for(unsigned kind=0;kind<3;++kind){memory_budget owner{64*mib},scratch{64*mib},out_memory{kind==2?1:64*mib};
      {dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};NC_CALL(chart.initialize(source,source,owner,scratch,generous,metrics,err));NC_CALL(chart.solve(scratch,metrics,err));
        {graph out;buffer<uint64_t> nodes{out_memory},edges{out_memory};dag_fitch_chart_witness_metrics m{};auto cap=options(out_memory);
          if(kind==0)cap.max_nodes=1;if(kind==1)cap.max_edges=1;
          NC_CHECK(!chart.materialize_source_witness(out,cap,scratch,m,err,&nodes,&edges));
          NC_CHECK(err.code==errc::resource_limit&&!m.completed&&nodes.empty()&&edges.empty()&&!scratch.current());}
        chart.reset();}NC_CHECK(!owner.current()&&!scratch.current()&&!out_memory.current());}
    NC_CHECK(fingerprint(source)==before);
  }NC_CHECK(!source_memory.current());
}
} // namespace
int main(){
  oracle_controls();one_success(cross_pattern(),3,2);one_success(outside_fixed_minimum(),1,2);
  one_success(star(),2,1);one_success(star(true),1,1);one_success(unary(),1,1);
  one_success(weighted_reference_classes(),10,1);one_success(nested_shared(),3,4);one_success(recombination(),2,4);
  auto zero=unary();zero.name="zero-active-sites";zero.states[3]="A";one_success(zero,0,1);
  numeric_refusals();allocation_and_cancellation_refusals();observation_binding_and_domain();source_and_output_caps();
  puts("native_dag_chart independent exhaustive fixtures passed");return 0;
}
