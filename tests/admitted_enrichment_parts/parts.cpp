#include "oracle.hpp"
#include <ogi_phylo/native_chart_part.hpp>
namespace {
using namespace admitted_original;
size_t bin(uint64_t n){NC_CHECK(n);size_t b{};while(n>>=1)++b;return b;}
void scoped_math(){stage="part-local-and-whole-objectives-choose-different-parses";const auto local=local_family(),whole=whole_family();const auto l=exhaustive(local),w=exhaustive(whole);
  NC_CHECK(local.node_count==15&&local.edge_count==19&&whole.node_count==18&&whole.edge_count==22&&l.count==2&&w.count==2&&l.minimum==2&&w.minimum==3);
  for(size_t t=0;t<l.count;++t){size_t matched=w.count;for(size_t u=0;u<w.count;++u){bool same=true;for(size_t e=1;e<local.edge_count;++e)same&=has(l.trees[t].edges,e)==has(w.trees[u].edges,e+3);if(same){NC_CHECK(matched==w.count);matched=u;}}
    NC_CHECK(matched<w.count&&w.trees[matched].score==(l.trees[t].score==2?4:3));}
}
struct part_owner {
  memory_budget memory{32*mib},query{32*mib};graph value;buffer<uint64_t> nodes{memory},edges{memory};native_chart_part_extraction_report report{};error err{};
  bool extract(const graph& source,uint64_t root=2,native_chart_part_extraction_limits p={}){return extract_native_chart_part(source,root,value,options(memory),query,p,report,err,&nodes,&edges);}
};
void extraction_geometry(const fixture& f,const graph& source,const part_owner& p){
  const auto& g=p.value;const auto selected=closed_nodes(f,2),selected_edges=closed_edges(f,selected);uint64_t inverse[max_nodes]{};for(auto& n:inverse)n=none;
  NC_CHECK(p.report.completed&&p.report.emitted&&p.report.validated&&p.report.closure_complete&&p.report.maps_ready&&p.report.source_validated&&!p.report.whole_context_gain_available&&!p.report.source_bound_available);
  NC_CHECK(p.report.selected_nodes==14&&p.report.selected_edges==18&&p.report.selected_leaves==5&&p.report.output_nodes==15&&p.report.output_edges==19&&p.report.root_genome_entries==1);
  NC_CHECK(g.nodes.size()==15&&g.edges.size()==19&&p.nodes.size()==15&&p.edges.size()==19&&p.nodes[0]==none&&p.edges[0]==none&&g.root==0&&p.nodes[1]==2);
  size_t at=1;for(uint64_t t=0;t<source.topological.size();++t){const auto n=source.topological[t];if(has(selected,n)){NC_CHECK(at<p.nodes.size()&&p.nodes[at]==n&&n<source.nodes.size()&&inverse[n]==none);inverse[n]=at++;}}
  NC_CHECK(at==p.nodes.size());error err{};memory_budget verify{32*mib};require(validate_semantics(g,options(verify),err),err);exact_leaf_observations(local_family(),g,err);NC_CHECK(g.text_equal(g.reference_id,{reinterpret_cast<const uint8_t*>("ref"),3}));
  for(uint64_t n=0;n<g.nodes.size();++n)original_base(g,n,0,n?base(f.sequence(size_t(p.nodes[n]))[0]):base(f.reference[0]),err);
  NC_CHECK(g.edges[0].parent==0&&g.edges[0].child==1&&g.edges[0].clade==0&&g.edges[0].mutation_count==1);
  const auto& attachment=g.mutations[g.edges[0].mutation_begin];NC_CHECK(attachment.position==1&&attachment.parent==0&&(!attachment.has_reference||attachment.reference==0)&&attachment.allele_count==1&&g.alleles[attachment.alleles_begin]==2);
  at=1;for(size_t e=0;e<f.edge_count;++e)if(has(selected_edges,e)){NC_CHECK(at<p.edges.size()&&p.edges[at]==e);const auto& old=source.edges[e];const auto& copied=g.edges[at++];NC_CHECK(copied.parent==inverse[old.parent]&&copied.child==inverse[old.child]&&copied.clade==old.clade);}
  NC_CHECK(at==p.edges.size()&&inverse[0]==none&&inverse[1]==none&&inverse[16]==none&&inverse[17]==none&&!p.query.current()&&!verify.current());
}
void planning(){stage="natural-source-root-ranking-and-truncation";error err{};memory_budget input{32*mib},query{32*mib};graph source;const auto f=whole_family();build_fixture(f,input,source,err);const auto before=fingerprint(source);
  native_chart_part_selection_limits p{};p.min_leaves=4;p.max_leaves=5;p.max_parts=8;native_chart_part_selection_report r{};require(plan_native_chart_parts(source,query,p,r,err),err);
  const uint64_t roots[]{2,3,4,5,8};NC_CHECK(r.attempted&&r.completed&&r.source_validated&&!r.truncated&&r.count==5&&r.eligible==5&&r.omitted==0&&r.source_leaves==7&&r.source_nodes==18&&r.source_edges==22);
  for(size_t i=0;i<5;++i){const auto& row=r.selected[i];NC_CHECK(row.source_root==roots[i]&&row.leaves==(i<3?5:4)&&row.derivations.value==(i?1:2)&&!row.derivations.capped&&row.alternative_edges==(i?0:1));}
  NC_CHECK(!query.current()&&r.query_entry_bytes==r.query_exit_bytes&&r.work<=p.max_work);
  p.max_parts=2;require(plan_native_chart_parts(source,query,p,r,err),err);NC_CHECK(r.completed&&r.truncated&&r.count==2&&r.eligible==5&&r.omitted==3&&r.selected[0].source_root==2&&r.selected[1].source_root==3);
  p.max_parts=8;p.min_leaves=6;p.max_leaves=7;require(plan_native_chart_parts(source,query,p,r,err),err);NC_CHECK(r.completed&&!r.truncated&&r.count==0&&r.eligible==0);
  p={};p.min_leaves=4;p.max_leaves=5;p.max_parts=8;p.max_work=1;NC_CHECK(!plan_native_chart_parts(source,query,p,r,err)&&!r.completed&&!query.current());
  native_chart_part_selection_report marker{};marker.count=713;marker.selected[0].source_root=937;const auto saved=marker;p.max_work=0;NC_CHECK(!plan_native_chart_parts(source,query,p,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0);
  p.max_work=1000000;NC_CHECK(!plan_native_chart_parts(source,input,p,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0);NC_CHECK(fingerprint(source)==before);
}
void summary_view(const graph& g,const dag_fitch_chart& chart){
  error err{};dag_fitch_chart_metrics before{},after{};require(chart.inspect(before,err),err);native_chart_frontier_summary r{};require(summarize_native_chart_frontiers(g,chart,{},r,err),err);require(chart.inspect(after,err),err);
  NC_CHECK(r.completed&&r.attempted&&r.nodes==g.nodes.size()&&r.nonua_nodes==g.nodes.size()-1&&!r.whole_context_gain_available&&!r.source_bound_available&&!r.future_frontier_prediction_available&&!r.whole_peak_prediction_available);
  uint64_t started{},complete{},unstarted{},zero{},total{},maximum{},hist[64]{},width[max_nodes]{};bool positive[max_nodes]{},complete_node[max_nodes]{};
  for(uint64_t n=0;n<g.nodes.size();++n)if(n!=g.root){dag_fitch_chart_node_metrics row{};require(chart.inspect_node(n,row,err),err);started+=row.frontier_started;complete+=row.frontier_complete;unstarted+=!row.frontier_started;zero+=row.frontier_started&&!row.frontier_rows;
    total+=row.frontier_rows;complete_node[n]=row.frontier_complete;if(row.frontier_rows>maximum)maximum=row.frontier_rows;if(row.frontier_started&&row.frontier_rows){++hist[bin(row.frontier_rows)];positive[n]=true;width[n]=row.frontier_rows;}}
  NC_CHECK(r.started_nodes==started&&r.complete_nodes==complete&&r.unstarted_nodes==unstarted&&r.started_zero_width_nodes==zero&&r.frontier_rows==total&&r.max_frontier_rows==maximum&&r.all_nonua_frontiers_complete==(complete==g.nodes.size()-1));
  uint64_t positives{};for(bool yes:positive)positives+=yes;NC_CHECK(r.heavy_count==(positives<8?positives:8));
  for(size_t b=0;b<64;++b)NC_CHECK(r.frontier_histogram[b]==hist[b]);
  for(size_t rank=0;rank<r.heavy_count;++rank){uint64_t found=none;for(uint64_t n=0;n<g.nodes.size();++n)if(positive[n]){uint64_t earlier{};for(uint64_t k=0;k<g.nodes.size();++k)if(positive[k])earlier+=width[k]>width[n]||(width[k]==width[n]&&k<n);if(earlier==rank){NC_CHECK(found==none);found=n;}}NC_CHECK(found!=none&&r.heavy[rank].local_node==found&&r.heavy[rank].rows==width[found]&&r.heavy[rank].complete==complete_node[found]);}
  NC_CHECK(r.chart.work==before.work&&r.chart.combinations==before.combinations&&r.chart.states==before.states&&r.chart.owner_peak_bytes==before.owner_peak_bytes);
  NC_CHECK(after.work==before.work&&after.materialization_work==before.materialization_work&&after.combinations==before.combinations&&after.states==before.states&&after.events==before.events&&after.advances==before.advances&&after.owner_current_bytes==before.owner_current_bytes);
}
void chart_whole(const fixture& observations,const graph& source,uint64_t total,uint64_t ua){
  memory_budget owner{64*mib},scratch{64*mib},raw_memory{32*mib},out{32*mib},verify{32*mib};error err{};dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};require(chart.initialize(source,source,owner,scratch,{},metrics,err),err);require(chart.solve(scratch,metrics,err),err);NC_CHECK(metrics.completed&&metrics.optimal&&metrics.best_score==total);
  graph raw,witness;dag_fitch_chart_witness_metrics emitted{};require(chart.materialize_source_witness(raw,options(raw_memory),scratch,emitted,err),err);tree_fitch f;fitch_metrics assigned{};require(f.initialize(raw,options(verify),err),err);require(f.reassign(witness,options(out),{},assigned,err),err);require(f.verify(witness,options(verify),{},err),err);const auto exact=check_whole(observations,witness,err);NC_CHECK(exact.total==total&&exact.ua==ua&&!scratch.current()&&!verify.current());
}
void extract_and_chart(){stage="owned-closed-part-and-explicit-local-reference-UA";const auto global=whole_family(),local=local_family();part_owner part;memory_budget source_memory{32*mib},expected_memory{32*mib};
  {error err{};graph source,expected;build_fixture(global,source_memory,source,err);build_fixture(local,expected_memory,expected,err);const auto before=fingerprint(source);require(part.extract(source),part.err);extraction_geometry(global,source,part);preserves_span(local,expected,part.value);NC_CHECK(exhaustive(source_fixture(local,part.value)).count==2&&fingerprint(source)==before);chart_whole(global,source,3,1);}
  NC_CHECK(!source_memory.current()&&!expected_memory.current());error err{};exact_leaf_observations(local,part.value,err);original_base(part.value,1,0,2,err);
  memory_budget owner{64*mib},scratch{64*mib};dag_fitch_chart chart;dag_fitch_chart_metrics metrics{};require(chart.initialize(part.value,part.value,owner,scratch,{},metrics,err),err);summary_view(part.value,chart);
  native_chart_frontier_summary first{};require(summarize_native_chart_frontiers(part.value,chart,{},first,err),err);NC_CHECK(first.completed&&!first.chart.completed&&first.unstarted_nodes==14&&first.started_nodes==0&&first.frontier_rows==0&&first.heavy_count==0);
  require(chart.seed_witness(scratch,metrics,err),err);summary_view(part.value,chart);bool partial=false;
  for(size_t step=0;step<256&&!metrics.completed;++step){require(chart.advance(1,scratch,metrics,err),err);dag_fitch_chart_node_metrics root{};require(chart.inspect_node(1,root,err),err);if(root.frontier_started&&root.frontier_rows&&!root.frontier_complete){partial=true;summary_view(part.value,chart);native_chart_frontier_summary prefix{};require(summarize_native_chart_frontiers(part.value,chart,{},prefix,err),err);NC_CHECK(prefix.completed&&!prefix.chart.completed&&!prefix.all_nonua_frontiers_complete);break;}}
  NC_CHECK(partial);require(chart.solve(scratch,metrics,err),err);summary_view(part.value,chart);NC_CHECK(metrics.completed&&metrics.optimal&&metrics.best_score==2);
  native_chart_frontier_summary done{};require(summarize_native_chart_frontiers(part.value,chart,{},done,err),err);NC_CHECK(done.all_nonua_frontiers_complete&&done.complete_nodes==14&&done.frontier_rows==15&&done.max_frontier_rows==2&&done.frontier_histogram[0]==13&&done.frontier_histogram[1]==1);
  dag_fitch_chart_frontier_row rows[2]{};size_t count{};require(chart.copy_frontier(1,0,rows,2,count,err),err);NC_CHECK(count==2);bool seen_a=false,seen_c=false;
  for(size_t i=0;i<count;++i){dag_fitch_chart_profile_cell cell{};size_t cells{};require(chart.copy_profile(1,rows[i].ordinal,0,&cell,1,cells,err),err);NC_CHECK(cells==1&&rows[i].baseline==2&&cell.representative_site==1&&cell.weight==1&&cell.reference==0);seen_a|=cell.mask==1;seen_c|=cell.mask==2;}
  NC_CHECK(seen_a&&seen_c);chart_whole(local,part.value,2,0);NC_CHECK(!scratch.current());
  stage="pure-summary-identity-cap-and-uninitialized-chart";memory_budget other_memory{32*mib};graph other;build_fixture(local,other_memory,other,err);native_chart_frontier_summary refused{};NC_CHECK(!summarize_native_chart_frontiers(other,chart,{},refused,err)&&!refused.completed);dag_fitch_chart_metrics untouched{};require(chart.inspect(untouched,err),err);NC_CHECK(untouched.work==metrics.work&&untouched.combinations==metrics.combinations&&untouched.states==metrics.states);
  native_chart_frontier_summary_limits limit{};limit.max_work=1;NC_CHECK(!summarize_native_chart_frontiers(part.value,chart,limit,refused,err)&&!refused.completed&&refused.work<=1);native_chart_frontier_summary marker{};marker.frontier_rows=719;const auto saved=marker;limit.max_work=0;NC_CHECK(!summarize_native_chart_frontiers(part.value,chart,limit,marker,err)&&memcmp(&marker,&saved,sizeof marker)==0);
  memory_budget cold_owner{32*mib};dag_fitch_chart cold;dag_fitch_chart_limits short_budget{};short_budget.max_work=1;dag_fitch_chart_metrics cold_status{};require(cold.initialize(part.value,part.value,cold_owner,scratch,short_budget,cold_status,err),err);NC_CHECK(!cold_status.initialized);NC_CHECK(!summarize_native_chart_frontiers(part.value,cold,{},refused,err)&&!refused.completed&&refused.chart.work==cold_status.work&&!refused.whole_context_gain_available&&!refused.source_bound_available);
}
void extraction_refusals(){stage="part-map-provider-preflight-and-admitted-cap";const auto f=whole_family();error err{};memory_budget input{32*mib},output{32*mib},query{32*mib};graph source,destination;build_fixture(f,input,source,err);const auto before=fingerprint(source);buffer<uint64_t> nodes{output},edges{output};require(nodes.resize(1,err)&&edges.resize(1,err),err);nodes[0]=77;edges[0]=88;
  const uint64_t improper[]{0,1,16,1002};for(uint64_t root:improper){part_owner rejected;NC_CHECK(!rejected.extract(source,root)&&!rejected.report.completed&&!rejected.report.maps_ready&&!rejected.query.current());}
  native_chart_part_extraction_report marker{};marker.source_root=931;const auto saved=marker;native_chart_part_extraction_limits p{};p.max_work=0;
  NC_CHECK(!extract_native_chart_part(source,2,destination,options(output),query,p,marker,err,&nodes,&edges)&&memcmp(&marker,&saved,sizeof marker)==0&&nodes.size()==1&&edges.size()==1&&nodes[0]==77&&edges[0]==88);
  p={};NC_CHECK(!extract_native_chart_part(source,2,destination,options(output),input,p,marker,err,&nodes,&edges)&&memcmp(&marker,&saved,sizeof marker)==0&&nodes[0]==77&&edges[0]==88);
  NC_CHECK(!extract_native_chart_part(source,2,destination,options(output),query,p,marker,err,&nodes,&nodes)&&memcmp(&marker,&saved,sizeof marker)==0&&nodes[0]==77&&edges[0]==88);
  p.max_part_leaves=4;NC_CHECK(!extract_native_chart_part(source,2,destination,options(output),query,p,marker,err,&nodes,&edges)&&!marker.completed&&!marker.maps_ready&&nodes.size()==0&&edges.size()==0&&!query.current());
  part_owner small;native_chart_part_extraction_limits cap{};cap.max_work=1;NC_CHECK(!small.extract(source,2,cap)&&!small.report.completed&&!small.nodes.size()&&!small.edges.size()&&!small.query.current());
  part_owner stopped;ogi::stop_source stop;NC_CHECK(stop.request_stop());NC_CHECK(!extract_native_chart_part(source,2,stopped.value,options(stopped.memory),stopped.query,{},stopped.report,stopped.err,&stopped.nodes,&stopped.edges,stop.get_token())&&!stopped.report.completed&&stopped.report.cancelled&&!stopped.query.current());
  NC_CHECK(fingerprint(source)==before);
}
}
int main(){scoped_math();planning();extract_and_chart();extraction_refusals();puts("independent natural chart parts passed");return 0;}
