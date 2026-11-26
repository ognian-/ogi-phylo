#include "../grammar_native_literal_original/fixtures.hpp"
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/grammar_union.hpp>
#include <ogi_phylo/merge.hpp>

namespace {
using namespace grammar_literal_original;

void require(bool okay,const error& problem) {
  if(!okay)fprintf(stderr,"union fixture error=%u offset=%llu message=%s\n",
    unsigned(problem.code),static_cast<unsigned long long>(problem.offset),problem.message);
  NC_CHECK(okay);
}

void check_counts(const grammar_union_entity_counts& observed,uint64_t shared,
                  uint64_t exclusive) {
  NC_CHECK(observed.shared==shared&&observed.old_only==exclusive&&observed.donor_only==exclusive);
  NC_CHECK(!observed.old_folds&&!observed.donor_folds&&!observed.unexplained);
}

void check_edge_mapping(const graph& input,const graph& merged,
                        const dag_fitch_chart_extension_view& map) {
  NC_CHECK(map.old_nodes==input.nodes.size()&&map.old_edges==input.edges.size());
  NC_CHECK(map.new_nodes==merged.nodes.size()&&map.new_edges==merged.edges.size());
  NC_CHECK(map.nodes[input.root]==merged.root);
  for(uint64_t e=0;e<input.edges.size();++e){
    const auto& before=input.edges[e];
    const auto destination=map.edges[e];
    NC_CHECK(destination<merged.edges.size());
    const auto& after=merged.edges[destination];
    NC_CHECK(after.parent==map.nodes[before.parent]&&after.child==map.nodes[before.child]);
    const auto old_group=map.old_group_offsets[before.parent]+before.clade;
    const auto new_group=map.new_group_offsets[after.parent]+after.clade;
    NC_CHECK(old_group<map.old_groups&&new_group<map.new_groups&&map.groups[old_group]==new_group);
  }
}

void check_origin_columns(const grammar_union_origin* origin,uint64_t output_count,
                          const uint64_t* old_map,uint64_t old_count,
                          const uint64_t* donor_map,uint64_t donor_count) {
  NC_CHECK(origin&&old_map&&donor_map);
  for(uint64_t n=0;n<output_count;++n){
    uint64_t old{},donor{};
    for(uint64_t i=0;i<old_count;++i)old+=old_map[i]==n;
    for(uint64_t i=0;i<donor_count;++i)donor+=donor_map[i]==n;
    NC_CHECK(old+donor&&origin[n].old_preimages==old&&origin[n].donor_preimages==donor);
  }
}

void chart_witness(const graph& merged,const grammar_union_view& provenance,
                   const fixture& expected,error& problem) {
  stage="coherent optima draw private edges from both input Sources";
  memory_budget chart_memory{32*mib},scratch{32*mib},output{32*mib};
  dag_fitch_chart chart;
  dag_fitch_chart_metrics metrics{};
  require(chart.initialize(merged,merged,chart_memory,scratch,{},metrics,problem),problem);
  require(chart.solve(scratch,metrics,problem),problem);
  NC_CHECK(metrics.completed&&metrics.optimal&&metrics.best_score==whole(expected).minimum);

  graph witness;
  buffer<uint64_t> nodes{output},edges{output};
  dag_fitch_chart_witness_metrics proof{};
  require(chart.materialize_source_witness(witness,options(output),scratch,proof,problem,&nodes,&edges),problem);
  NC_CHECK(proof.completed&&witness.finalized&&edges.size()==17&&nodes.size()==18);
  exact_leaf_observations(expected,witness,problem);
  uint64_t old_only{},donor_only{},shared{};
  for(uint64_t e=0;e<witness.edges.size();++e){
    const auto mapped=edges[e];
    NC_CHECK(mapped<merged.edges.size());
    const auto& row=merged.edges[mapped];
    const auto& literal=witness.edges[e];
    NC_CHECK(nodes[literal.parent]==row.parent&&nodes[literal.child]==row.child);
    const auto& origin=provenance.edges[mapped];
    shared+=bool(origin.old_preimages&&origin.donor_preimages);
    old_only+=bool(origin.old_preimages&&!origin.donor_preimages);
    donor_only+=bool(!origin.old_preimages&&origin.donor_preimages);
  }
  NC_CHECK(shared==3&&old_only==7&&donor_only==7&&!scratch.current());
}

void guards(const graph& old,const graph& merged,const graph& donor,error& problem) {
  stage="union configuration and admitted work refusals";
  memory_budget owner{32*mib},query{32*mib};
  {
    grammar_union_provenance candidate;
    grammar_union_report report{};
    report.work=7;
    NC_CHECK(!candidate.initialize(old,merged,donor,owner,owner,{},report,problem));
    NC_CHECK(problem.code==errc::invalid_graph&&candidate.fresh()&&report.work==7&&!report.attempted);
    grammar_union_limits limits{};
    limits.max_work=1;
    NC_CHECK(!candidate.initialize(old,merged,donor,owner,query,limits,report,problem));
    NC_CHECK(report.attempted&&!report.completed&&report.work<=limits.max_work);
    NC_CHECK(report.stop==dag_fitch_chart_extension_stop::work_limit&&problem.code==errc::resource_limit);
    NC_CHECK(!candidate.fresh()&&!candidate.usable()&&!candidate.view().edges&&!query.current());
  }
  NC_CHECK(!owner.current()&&!query.current());
  stage="two valid embeddings cannot explain an unadmitted production";
  {
    grammar_union_provenance candidate;
    grammar_union_report report{};
    NC_CHECK(!candidate.initialize(old,merged,old,owner,query,{},report,problem));
    NC_CHECK(report.attempted&&!report.completed&&report.old_map.completed&&report.donor_map.completed);
    NC_CHECK(report.stop==dag_fitch_chart_extension_stop::unsupported&&problem.code==errc::unsupported);
    NC_CHECK(report.nodes.unexplained==3&&report.groups.unexplained==6&&report.edges.unexplained==7);
    NC_CHECK(!candidate.usable()&&!candidate.is_for(old,merged,old)&&!candidate.view().nodes&&!query.current());
  }
  NC_CHECK(!owner.current()&&!query.current());
}

void check_reference_projection(const graph& old,const graph& merged,const graph& donor,
                                error& problem) {
  stage="ordinary extension retains exact reference ID";
  NC_CHECK(old.reference_id.size&&text_equal(old,old.reference_id,donor,donor.reference_id));
  NC_CHECK(!merged.reference_id.size);
  NC_CHECK(text_equal(old,old.reference_sequence,merged,merged.reference_sequence));
  NC_CHECK(text_equal(donor,donor.reference_sequence,merged,merged.reference_sequence));
  memory_budget owner{32*mib},query{32*mib};
  {
    dag_fitch_chart_extension strict;
    dag_fitch_chart_extension_report report{};
    NC_CHECK(!strict.initialize(old,merged,owner,query,{},report,problem));
    NC_CHECK(report.attempted&&!report.completed&&!report.observations_preserved);
    NC_CHECK(report.stop==dag_fitch_chart_extension_stop::unsupported&&problem.code==errc::unsupported);
    NC_CHECK(!strict.usable()&&!strict.view().nodes);
  }
  NC_CHECK(!owner.current()&&!query.current());
}
} // namespace

int main() {
  stage="canonical union of disjoint independently scored choices";
  const auto old_fixture=two_additions(1),donor_fixture=two_additions(2),expected=two_additions(3);
  NC_CHECK(whole(old_fixture).minimum==10&&whole(donor_fixture).minimum==9);
  const auto exact=whole(expected);
  NC_CHECK(exact.count==4&&exact.minimum==8);
  memory_budget old_memory{32*mib},donor_memory{32*mib},merge_memory{32*mib},output{32*mib},clone_memory{32*mib};
  memory_budget owner{32*mib},query{32*mib};
  error problem{};
  graph old,donor,merged,clone;
  build_fixture(old_fixture,old_memory,old,problem);
  build_fixture(donor_fixture,donor_memory,donor,problem);
  const auto old_before=fingerprint(old),donor_before=fingerprint(donor);
  {
    merge_dag merger;
    require(merger.initialize(options(merge_memory),problem),problem);
    require(merger.add(old,problem),problem);
    require(merger.add(donor,problem),problem);
    require(merger.snapshot(merged,options(output),problem),problem);
    require(merger.snapshot(clone,options(clone_memory),problem),problem);
  }
  NC_CHECK(merged.nodes.size()==24&&merged.edges.size()==31&&!merge_memory.current());
  check_reference_projection(old,merged,donor,problem);
  stage="canonical union permits omitted reference metadata and preserves observations";
  const auto united_before=fingerprint(merged);
  {
    grammar_union_provenance provenance;
    grammar_union_report report{};
    require(provenance.initialize(old,merged,donor,owner,query,{},report,problem),problem);
    NC_CHECK(report.attempted&&report.completed&&!report.cancelled&&report.provenance_work>0);
    NC_CHECK(report.old_map.reference_id_projected&&report.donor_map.reference_id_projected);
    NC_CHECK(report.old_map.observations_preserved&&report.donor_map.observations_preserved);
    NC_CHECK(report.work==report.old_map.work+report.donor_map.work+report.provenance_work);
    NC_CHECK(provenance.usable()&&provenance.is_for(old,merged,donor)&&!query.current());
    NC_CHECK(!provenance.is_for(old,clone,donor)&&!provenance.is_for(donor,merged,old));
    check_counts(report.nodes,18,3);
    check_counts(report.groups,17,6);
    check_counts(report.edges,17,7);
    const auto view=provenance.view();
    const auto a=view.old_map,b=view.donor_map;
    check_edge_mapping(old,merged,a);
    check_edge_mapping(donor,merged,b);
    for(uint64_t n=0;n<=merged.nodes.size();++n)NC_CHECK(a.new_group_offsets[n]==b.new_group_offsets[n]);
    check_origin_columns(view.nodes,a.new_nodes,a.nodes,a.old_nodes,b.nodes,b.old_nodes);
    check_origin_columns(view.groups,a.new_groups,a.groups,a.old_groups,b.groups,b.old_groups);
    check_origin_columns(view.edges,a.new_edges,a.edges,a.old_edges,b.edges,b.old_edges);
    chart_witness(merged,view,expected,problem);
  }
  NC_CHECK(!owner.current()&&!query.current());
  guards(old,merged,donor,problem);
  NC_CHECK(fingerprint(old)==old_before&&fingerprint(donor)==donor_before&&fingerprint(merged)==united_before);
  puts("canonical grammar union provenance and coherent witness checks passed");
  return 0;
}
