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
  const auto wrapped=wrapped_cross_pattern();const auto whole=exhaustive(wrapped);const auto inner=exhaustive_subtree(wrapped,whole,1);
  NC_CHECK(whole.minimum==3&&inner.coherent_inside==3&&inner.relaxed_inside==2);
  for(size_t r=0;r<inner.count;++r)NC_CHECK(inner.rows[r].baseline==3&&inner.rows[r].masks[0]==3&&inner.rows[r].masks[1]==3);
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
int existing_core_suite(){
  oracle_controls();one_success(cross_pattern(),3,2);one_success(outside_fixed_minimum(),1,2);
  one_success(star(),2,1);one_success(star(true),1,1);one_success(unary(),1,1);
  one_success(weighted_reference_classes(),10,1);one_success(nested_shared(),3,4);one_success(recombination(),2,4);one_success(frontier_profile_choices(),2,2);
  auto zero=unary();zero.name="zero-active-sites";zero.states[3]="A";one_success(zero,0,1);
  numeric_refusals();allocation_and_cancellation_refusals();observation_binding_and_domain();source_and_output_caps();
  puts("native_dag_chart independent exhaustive fixtures passed");return 0;
}

namespace {
struct progress_snapshot {
  uint64_t work{},preparation{},search{},materialization{},combinations{},states{},deduplicated{},copies{};
  uint64_t advances{},events{},seed{},bound{},frontier{},patterns{},seeded_nodes{},completed_nodes{},node{},pattern{},best{},lower{},relaxed{};
  dag_fitch_chart_status status{};dag_fitch_chart_stop stop{};dag_fitch_chart_phase phase{};
  bool completed{},optimal{},witness{},paused{},terminal{},quota{},lower_available{},relaxation_complete{},cancelled{};
  friend bool operator==(const progress_snapshot&,const progress_snapshot&)=default;
};
progress_snapshot progress(const dag_fitch_chart_metrics& m){
  return {m.work,m.preparation_work,m.search_work,m.materialization_work,m.combinations,m.states,m.deduplicated,m.copy_bytes,
    m.advances,m.events,m.seed_work,m.bound_work,m.frontier_work,m.bound_patterns_completed,m.seeded_nodes,m.completed_nodes,
    m.current_node,m.current_pattern,m.best_score,m.lower_bound,m.relaxed_lower_bound,m.status,m.stop,m.phase,
    m.completed,m.optimal,m.witness_available,m.paused,m.terminal,m.quota_reached,m.lower_bound_available,m.relaxation_complete,m.cancelled};
}
void certified_bounds(const dag_fitch_chart_metrics& m,const oracle_result& oracle){
  if(!m.relaxation_complete)NC_CHECK(!m.lower_bound_available);
  if(m.lower_bound_available){NC_CHECK(m.relaxation_complete&&m.lower_bound<=oracle.minimum&&m.relaxed_lower_bound==oracle.independent_site_minimum);}
  if(m.witness_available)NC_CHECK(m.best_score>=oracle.minimum);
  if(m.lower_bound_available&&m.witness_available)NC_CHECK(m.lower_bound<=m.best_score);
  if(m.completed&&m.optimal)NC_CHECK(m.witness_available&&m.lower_bound_available&&m.lower_bound==m.best_score&&m.best_score==oracle.minimum);
}
uint64_t verified_incumbent(dag_fitch_chart& chart,const fixture& f,const graph& source,const oracle_result& oracle,memory_budget& scratch,error& err){
  memory_budget candidate_memory{64*mib},output_memory{64*mib},verify_memory{64*mib};uint64_t selected_mask{};
  {graph selected,assigned;buffer<uint64_t> nodes{candidate_memory},edges{candidate_memory};dag_fitch_chart_witness_metrics wm{};
    dag_fitch_chart_metrics m{};NC_CALL(chart.inspect(m,err));NC_CHECK(m.witness_available);
    NC_CALL(chart.materialize_source_witness(selected,options(candidate_memory),scratch,wm,err,&nodes,&edges));
    const auto& t=selected_topology(oracle,edges);NC_CHECK(t.score==m.best_score);selected_mask=t.edges;
    provenance(source,selected,nodes,edges,err);tree_fitch fitch;NC_CALL(fitch.initialize(selected,options(candidate_memory),err));fitch_metrics fm{};
    NC_CALL(fitch.reassign(assigned,options(output_memory),{},fm,err));NC_CHECK(fm.score==m.best_score);
    NC_CALL(fitch.verify(assigned,options(verify_memory),{},err));exact_leaf_observations(f,assigned,err);
  }NC_CHECK(!candidate_memory.current()&&!output_memory.current()&&!verify_memory.current()&&!scratch.current());return selected_mask;
}
bool same_column(const fixture& f,size_t a,size_t b){
  if(f.reference[a]!=f.reference[b])return false;
  for(size_t n=0;n<f.node_count;++n)if(f.leaf(n)&&f.sequence(n)[a]!=f.sequence(n)[b])return false;return true;
}
void inspected_frontiers(dag_fitch_chart& chart,const fixture& f,const oracle_result& oracle,memory_budget& owner,error& err){
  dag_fitch_chart_metrics before{};NC_CALL(chart.inspect(before,err));const auto saved=progress(before);
  const auto owned=owner.current(),allocations=owner.allocation_count();
  for(size_t node=0;node<f.node_count;++node){dag_fitch_chart_node_metrics nm{};NC_CALL(chart.inspect_node(node,nm,err));
    NC_CHECK(nm.source_node==node&&nm.is_ua==(node==0)&&nm.frontier_rows<=max_trees);
    size_t groups{};for(size_t e=0;e<f.edge_count;++e)if(f.edges[e].parent==node&&groups<=f.edges[e].clade)groups=size_t(f.edges[e].clade)+1;
    NC_CHECK(nm.child_groups==groups);const auto expected=exhaustive_subtree(f,oracle,node);
    if(nm.coherent_inside_available){NC_CHECK(nm.coherent_inside>=expected.coherent_inside);bool realized=false;
      for(size_t r=0;r<expected.count;++r)realized|=expected.rows[r].baseline==nm.coherent_inside;NC_CHECK(realized);}
    if(nm.frontier_complete&&node)NC_CHECK(nm.coherent_inside_available&&nm.coherent_inside==expected.coherent_inside);
    if(nm.relaxed_inside_available)NC_CHECK(before.relaxation_complete&&nm.relaxed_inside==expected.relaxed_inside);
    if(!before.relaxation_complete)NC_CHECK(!nm.relaxed_inside_available);
    if(node==0)NC_CHECK(!nm.frontier_rows);
    dag_fitch_chart_frontier_row rows[max_trees]{};size_t copied=91;
    NC_CALL(chart.copy_frontier(node,0,rows,max_trees,copied,err));NC_CHECK(copied==nm.frontier_rows);
    size_t at_end=91;NC_CALL(chart.copy_frontier(node,nm.frontier_rows,nullptr,0,at_end,err));NC_CHECK(!at_end);
    for(size_t r=0;r<copied;++r){const auto row=rows[r];dag_fitch_chart_frontier_row direct{};NC_CALL(chart.inspect_frontier(node,r,direct,err));
      NC_CHECK(row.source_node==node&&row.ordinal==r&&row.state_id==direct.state_id&&row.baseline==direct.baseline&&row.child_choices==groups);
      dag_fitch_chart_profile_cell cells[max_sites]{};size_t cell_count=91;
      NC_CALL(chart.copy_profile(node,r,0,cells,max_sites,cell_count,err));NC_CHECK(cell_count==before.patterns&&cell_count<=f.sites());
      uint64_t weight_sum{};bool representatives[max_sites]{};
      for(size_t p=0;p<cell_count;++p){const auto cell=cells[p];NC_CHECK(cell.pattern==p&&cell.representative_site>0&&cell.representative_site<=f.sites()&&cell.mask&&cell.mask<16);
        const size_t site=size_t(cell.representative_site-1);NC_CHECK(!representatives[site]);representatives[site]=true;
        size_t first=f.sites(),weight{};for(size_t s=0;s<f.sites();++s)if(same_column(f,site,s)){if(first==f.sites())first=s;++weight;}
        NC_CHECK(first==site&&cell.weight==weight&&cell.reference==base(f.reference[site]));weight_sum+=cell.weight;}
      NC_CHECK(weight_sum==f.sites());bool signature_realized=false;
      for(size_t s=0;s<expected.count;++s)if(expected.rows[s].baseline==row.baseline){bool same=true;
        for(size_t p=0;p<cell_count;++p)same&=expected.rows[s].masks[cells[p].representative_site-1]==cells[p].mask;
        signature_realized|=same;}
      NC_CHECK(signature_realized);
      dag_fitch_chart_choice_row choices[max_edges]{};size_t choice_count=91;
      NC_CALL(chart.copy_choices(node,r,0,choices,max_edges,choice_count,err));NC_CHECK(choice_count==groups);bool chosen[max_edges]{};uint64_t chosen_edges{};
      for(size_t c=0;c<choice_count;++c){const auto choice=choices[c];NC_CHECK(choice.ordinal==c&&choice.source_edge<f.edge_count);
        const auto edge=f.edges[choice.source_edge];NC_CHECK(edge.parent==node&&edge.child==choice.child_source_node&&!chosen[edge.clade]);chosen[edge.clade]=true;chosen_edges|=uint64_t{1}<<choice.source_edge;}
      for(size_t g=0;g<groups;++g)NC_CHECK(chosen[g]);
      bool joint_signature=false;for(size_t s=0;s<expected.count;++s)if(expected.rows[s].baseline==row.baseline&&(expected.rows[s].edges&chosen_edges)==chosen_edges){bool same=true;
        for(size_t p=0;p<cell_count;++p)same&=expected.rows[s].masks[cells[p].representative_site-1]==cells[p].mask;joint_signature|=same;}NC_CHECK(joint_signature);
      if(cell_count){dag_fitch_chart_profile_cell one{};size_t count=91;NC_CALL(chart.copy_profile(node,r,cell_count-1,&one,1,count,err));
        NC_CHECK(count==1&&one.pattern==cells[cell_count-1].pattern&&one.mask==cells[cell_count-1].mask&&one.weight==cells[cell_count-1].weight);
        count=91;NC_CALL(chart.copy_profile(node,r,cell_count,nullptr,0,count,err));NC_CHECK(!count);
        one={.pattern=71,.representative_site=72,.weight=73,.reference=2,.mask=4};const auto untouched=one;count=91;
        NC_CHECK(!chart.copy_profile(node,r,cell_count+1,&one,1,count,err)&&count==91&&one.pattern==untouched.pattern&&one.representative_site==untouched.representative_site&&one.weight==untouched.weight&&one.reference==untouched.reference&&one.mask==untouched.mask);}
      if(choice_count){dag_fitch_chart_choice_row one{};size_t count=91;NC_CALL(chart.copy_choices(node,r,choice_count-1,&one,1,count,err));
        NC_CHECK(count==1&&one.source_edge==choices[choice_count-1].source_edge);
        one={71,72,73,74};const auto untouched_choice=one;count=91;
        NC_CHECK(!chart.copy_choices(node,r,choice_count+1,&one,1,count,err)&&count==91&&!memcmp(&one,&untouched_choice,sizeof one));
        count=91;NC_CALL(chart.copy_choices(node,r,choice_count,nullptr,0,count,err));NC_CHECK(!count);}
    }
    dag_fitch_chart_frontier_row failed{71,72,73,74,75};const auto untouched=failed;size_t count=91;
    NC_CHECK(!chart.copy_frontier(node,nm.frontier_rows+1,&failed,1,count,err)&&count==91&&!memcmp(&failed,&untouched,sizeof failed));
    NC_CHECK(!chart.inspect_frontier(node,nm.frontier_rows,failed,err)&&!memcmp(&failed,&untouched,sizeof failed));
  }
  dag_fitch_chart_frontier_row cell{71,72,73,74,75};const auto untouched=cell;size_t count=91;
  NC_CHECK(!chart.copy_frontier(f.node_count,0,&cell,1,count,err)&&count==91&&!memcmp(&cell,&untouched,sizeof cell));
  dag_fitch_chart_metrics after{};NC_CALL(chart.inspect(after,err));NC_CHECK(progress(after)==saved&&owner.current()==owned&&owner.allocation_count()==allocations);
}
void no_event_observation(dag_fitch_chart& chart,memory_budget& scratch,dag_fitch_chart_metrics& m,error& err){
  const auto before=progress(m);NC_CALL(chart.advance(0,scratch,m,err));NC_CHECK(progress(m)==before&&!scratch.current());
}
void quota_semantics(const dag_fitch_chart_metrics& before,const dag_fitch_chart_metrics& after,uint64_t quota){
  if(before.witness_available)NC_CHECK(after.witness_available&&after.best_score<=before.best_score);
  if(before.lower_bound_available)NC_CHECK(after.lower_bound_available&&after.lower_bound>=before.lower_bound);
  NC_CHECK(after.work>=before.work&&after.combinations>=before.combinations&&after.states>=before.states&&after.events>=before.events&&after.bound_patterns_completed>=before.bound_patterns_completed);
  const auto combinations=after.combinations-before.combinations,patterns=after.bound_patterns_completed-before.bound_patterns_completed;
  NC_CHECK(combinations+patterns<=quota);
}
void refused_emission_preserves_cursor(dag_fitch_chart& chart,memory_budget& scratch,error& err){
  for(unsigned kind=0;kind<2;++kind){dag_fitch_chart_metrics before{},after{};NC_CALL(chart.inspect(before,err));NC_CHECK(before.witness_available&&!before.completed&&!before.terminal);
    memory_budget refused_memory{64*mib};
    {graph refused;buffer<uint64_t> nodes{refused_memory},edges{refused_memory};dag_fitch_chart_witness_metrics wm{};auto cap=options(refused_memory);ogi::stop_source stop;
      if(kind==0)cap.max_nodes=1;else NC_CHECK(stop.request_stop());
      NC_CHECK(!chart.materialize_source_witness(refused,cap,scratch,wm,err,&nodes,&edges,stop.get_token()));
      NC_CHECK(!wm.completed&&nodes.empty()&&edges.empty()&&!scratch.current());
      if(kind==0)NC_CHECK(err.code==errc::resource_limit);else NC_CHECK(wm.stop==dag_fitch_chart_stop::cancelled);}
    NC_CHECK(!refused_memory.current());NC_CALL(chart.inspect(after,err));
    NC_CHECK(after.status==before.status&&after.stop==before.stop&&after.phase==before.phase&&after.terminal==before.terminal&&after.cancelled==before.cancelled);
    NC_CHECK(after.combinations==before.combinations&&after.states==before.states&&after.events==before.events&&after.bound_patterns_completed==before.bound_patterns_completed&&after.current_node==before.current_node&&after.current_pattern==before.current_pattern);
    NC_CHECK(after.witness_available&&after.best_score==before.best_score&&after.lower_bound_available==before.lower_bound_available&&after.lower_bound==before.lower_bound&&after.work>=before.work);
  }
}
void resumed_exact(const fixture& f,bool unique_winner){
  stage="retained-quota-monolithic-independent-oracle";const auto oracle=exhaustive(f);
  memory_budget source_memory{64*mib},mono_owner{64*mib},step_owner{64*mib},scratch{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto source_before=fingerprint(source);
    const auto source_bytes=source_memory.current(),source_allocations=source_memory.allocation_count();
    dag_fitch_chart_metrics monolithic{},stepped{};uint64_t mono_mask{},step_mask{};
    {dag_fitch_chart chart;NC_CALL(chart.initialize(source,source,mono_owner,scratch,generous,monolithic,err));NC_CALL(chart.solve(scratch,monolithic,err));
      NC_CHECK(monolithic.completed&&monolithic.optimal);certified_bounds(monolithic,oracle);inspected_frontiers(chart,f,oracle,mono_owner,err);
      mono_mask=verified_incumbent(chart,f,source,oracle,scratch,err);chart.reset();}
    NC_CHECK(!mono_owner.current()&&!scratch.current());
    {dag_fitch_chart chart;NC_CALL(chart.initialize(source,source,step_owner,scratch,generous,stepped,err));
      no_event_observation(chart,scratch,stepped,err);bool verified_partial=false,saw_relaxed_gap=false;size_t calls{};
      while(!stepped.completed&&!stepped.terminal){NC_CHECK(++calls<100000);const auto before=stepped;
        NC_CALL(chart.advance(1,scratch,stepped,err));quota_semantics(before,stepped,1);certified_bounds(stepped,oracle);
        NC_CHECK(!scratch.current());no_event_observation(chart,scratch,stepped,err);
        if(stepped.relaxation_complete&&!stepped.completed){NC_CHECK(stepped.lower_bound_available);saw_relaxed_gap|=stepped.lower_bound<oracle.minimum;
          if(stepped.witness_available&&!verified_partial){refused_emission_preserves_cursor(chart,scratch,err);(void)verified_incumbent(chart,f,source,oracle,scratch,err);verified_partial=true;NC_CALL(chart.inspect(stepped,err));}}
        if(stepped.witness_available||stepped.relaxation_complete)inspected_frontiers(chart,f,oracle,step_owner,err);
      }
      NC_CHECK(stepped.completed&&stepped.optimal&&stepped.phase==dag_fitch_chart_phase::complete);certified_bounds(stepped,oracle);
      if(oracle.independent_site_minimum<oracle.minimum)NC_CHECK(saw_relaxed_gap&&verified_partial);
      // Scheduling pauses and pure inspection cannot replay preparation, seed,
      // relaxed patterns, full products, root closures or retained state work.
      NC_CHECK(stepped.events==monolithic.events&&stepped.combinations==monolithic.combinations&&stepped.states==monolithic.states&&stepped.deduplicated==monolithic.deduplicated);
      NC_CHECK(stepped.preparation_work==monolithic.preparation_work&&stepped.seed_work==monolithic.seed_work&&stepped.bound_work==monolithic.bound_work&&stepped.frontier_work==monolithic.frontier_work&&stepped.search_work==monolithic.search_work);
      NC_CHECK(stepped.work-stepped.materialization_work==monolithic.work-monolithic.materialization_work);
      inspected_frontiers(chart,f,oracle,step_owner,err);step_mask=verified_incumbent(chart,f,source,oracle,scratch,err);
      if(unique_winner)NC_CHECK(step_mask==mono_mask);NC_CALL(chart.inspect(stepped,err));no_event_observation(chart,scratch,stepped,err);chart.reset();chart.reset();
    }
    NC_CHECK(!step_owner.current()&&!scratch.current()&&fingerprint(source)==source_before&&source_memory.current()==source_bytes&&source_memory.allocation_count()==source_allocations);
  }NC_CHECK(!source_memory.current());
}
// Reach a certified relaxation using quota1 without materialization charges.
// This PUBLIC prefix supplies positive hard caps which admit both certificates
// and then stop before the complete coherent frontier; no private count formula.
dag_fitch_chart_metrics relaxed_prefix(const graph& source,memory_budget& owner,memory_budget& scratch,error& err){
  dag_fitch_chart chart;dag_fitch_chart_metrics m{};NC_CALL(chart.initialize(source,source,owner,scratch,generous,m,err));size_t calls{};
  while(!m.relaxation_complete&&!m.terminal&&!m.completed){NC_CHECK(++calls<100000);const auto before=m;NC_CALL(chart.advance(1,scratch,m,err));quota_semantics(before,m,1);}
  NC_CHECK(m.relaxation_complete&&m.lower_bound_available&&m.witness_available&&!m.completed&&!m.terminal&&m.lower_bound==2&&m.best_score==3);
  chart.reset();NC_CHECK(!owner.current()&&!scratch.current());return m;
}
void retained_caps_and_cancel(){
  stage="retained-partial-bounds-hard-caps-cancel-cleanup";const auto f=cross_pattern();const auto oracle=exhaustive(f);
  memory_budget source_memory{64*mib},owner{64*mib},scratch{64*mib};error err{};
  {graph source;build_fixture(f,source_memory,source,err);const auto source_before=fingerprint(source);const auto prefix=relaxed_prefix(source,owner,scratch,err);
    dag_fitch_chart_metrics full{};{dag_fitch_chart chart;NC_CALL(chart.initialize(source,source,owner,scratch,generous,full,err));NC_CALL(chart.solve(scratch,full,err));chart.reset();}
    NC_CHECK(full.work>prefix.work&&full.combinations>prefix.combinations&&full.states>prefix.states&&prefix.work&&prefix.combinations&&prefix.states);
    for(unsigned round=0;round<3;++round)for(unsigned kind=0;kind<3;++kind){auto cap=generous;dag_fitch_chart_stop wanted{};
      if(kind==0){cap.max_work=prefix.work;wanted=dag_fitch_chart_stop::work_limit;}
      if(kind==1){cap.max_combinations=prefix.combinations;wanted=dag_fitch_chart_stop::combination_limit;}
      if(kind==2){cap.max_states=prefix.states;wanted=dag_fitch_chart_stop::state_limit;}
      {dag_fitch_chart chart;dag_fitch_chart_metrics m{};NC_CALL(chart.initialize(source,source,owner,scratch,cap,m,err));size_t calls{};
        while(!m.terminal&&!m.completed){NC_CHECK(++calls<100000);const auto before=m;NC_CALL(chart.advance(1,scratch,m,err));quota_semantics(before,m,1);certified_bounds(m,oracle);}
        NC_CHECK(m.terminal&&!m.completed&&!m.optimal&&m.stop==wanted&&m.lower_bound_available&&m.lower_bound==2&&m.relaxed_lower_bound==2&&m.witness_available&&m.best_score==3);
        const auto stopped=m;(void)chart.advance(1,scratch,m,err);NC_CALL(chart.inspect(m,err));
        NC_CHECK(m.terminal&&m.stop==stopped.stop&&m.work==stopped.work&&m.events==stopped.events&&m.combinations==stopped.combinations&&m.states==stopped.states&&m.bound_patterns_completed==stopped.bound_patterns_completed&&m.lower_bound==stopped.lower_bound&&m.best_score==stopped.best_score);no_event_observation(chart,scratch,m,err);
        inspected_frontiers(chart,f,oracle,owner,err);
        if(kind){(void)verified_incumbent(chart,f,source,oracle,scratch,err);NC_CALL(chart.inspect(m,err));NC_CHECK(m.lower_bound==2&&m.best_score==3&&m.terminal&&!m.optimal);}
        chart.reset();chart.reset();}
      NC_CHECK(!owner.current()&&!scratch.current()&&fingerprint(source)==source_before);}
    for(unsigned round=0;round<3;++round){
      {dag_fitch_chart chart;dag_fitch_chart_metrics m{};NC_CALL(chart.initialize(source,source,owner,scratch,generous,m,err));size_t calls{};
        while(!m.relaxation_complete&&!m.terminal){NC_CHECK(++calls<100000);NC_CALL(chart.advance(1,scratch,m,err));}
        NC_CHECK(m.lower_bound_available&&m.witness_available&&!m.completed);(void)verified_incumbent(chart,f,source,oracle,scratch,err);NC_CALL(chart.inspect(m,err));
        ogi::stop_source stop;NC_CHECK(stop.request_stop());NC_CHECK(!chart.advance(1,scratch,m,err,stop.get_token()));
        NC_CHECK(m.terminal&&m.cancelled&&m.stop==dag_fitch_chart_stop::cancelled&&!m.optimal&&m.lower_bound_available&&m.lower_bound==2&&m.best_score==3);
        certified_bounds(m,oracle);no_event_observation(chart,scratch,m,err);inspected_frontiers(chart,f,oracle,owner,err);chart.reset();chart.reset();}
      NC_CHECK(!owner.current()&&!scratch.current()&&fingerprint(source)==source_before);
    }
  }NC_CHECK(!source_memory.current());
}
void partial_owned_lifetime(){
  stage="retained-seed-owned-materialization-retirement";const auto f=cross_pattern();const auto oracle=exhaustive(f);
  memory_budget source_memory{64*mib},owner{64*mib},scratch{64*mib},candidate_memory{64*mib},output_memory{64*mib},verify_memory{64*mib};error err{};graph owned;
  {graph source;build_fixture(f,source_memory,source,err);dag_fitch_chart chart;dag_fitch_chart_metrics m{};
    NC_CALL(chart.initialize(source,source,owner,scratch,generous,m,err));size_t calls{};
    while(!m.witness_available&&!m.terminal){NC_CHECK(++calls<100000);NC_CALL(chart.advance(1,scratch,m,err));}
    NC_CHECK(m.witness_available&&!m.completed&&!m.optimal&&!m.lower_bound_available);
    {graph candidate;buffer<uint64_t> nodes{candidate_memory},edges{candidate_memory};dag_fitch_chart_witness_metrics wm{};
      NC_CALL(chart.materialize_source_witness(candidate,options(candidate_memory),scratch,wm,err,&nodes,&edges));
      const auto& selected=selected_topology(oracle,edges);NC_CHECK(selected.score==m.best_score&&m.best_score==3);provenance(source,candidate,nodes,edges,err);
      tree_fitch fitch;NC_CALL(fitch.initialize(candidate,options(candidate_memory),err));fitch_metrics fm{};NC_CALL(fitch.reassign(owned,options(output_memory),{},fm,err));NC_CHECK(fm.score==3);
      NC_CALL(fitch.verify(owned,options(verify_memory),{},err));}
    NC_CHECK(!candidate_memory.current());chart.reset();NC_CHECK(!owner.current());
  }
  NC_CHECK(!source_memory.current()&&!owner.current()&&!scratch.current());NC_CALL(validate_semantics(owned,options(verify_memory),err));exact_leaf_observations(f,owned,err);
}
void retained_suite(){
  resumed_exact(cross_pattern(),false);resumed_exact(wrapped_cross_pattern(),false);resumed_exact(outside_fixed_minimum(),true);
  resumed_exact(weighted_reference_classes(),true);resumed_exact(nested_shared(),false);resumed_exact(frontier_profile_choices(),true);
  auto all_reference=weighted_reference_classes();all_reference.name="retained-all-reference-weighted-classes";
  for(size_t n=0;n<all_reference.node_count;++n)if(all_reference.leaf(n))all_reference.states[n]=all_reference.reference;resumed_exact(all_reference,true);
  retained_caps_and_cancel();partial_owned_lifetime();
}
} // namespace
int main(){NC_CHECK(existing_core_suite()==0);retained_suite();puts("native_dag_chart retained bounds/frontier fixtures passed");return 0;}
