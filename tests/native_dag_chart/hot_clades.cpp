#include "fixture_graph.hpp"
#include <ogi_phylo/chart_hot_clades.hpp>
#include <ogi_phylo/fitch.hpp>

// Source integration controls for ranking/portfolio mechanics. Two independent
// four-leaf cross-pattern grammars each have coherent inside3/relaxed inside2.
// Each carrier has one constant outside leaf to keep ordinary-SPR binary
// geometry. Their proper ten-leaf parent has6/4, but a larger pair envelope. The
// portfolio should retain the two disjoint smaller carriers, not their parent.
namespace t=native_chart_test;
using namespace ogi_phylo;
namespace {
t::fixture model(){
  t::fixture f{"two proper hot clades","AA",28};
  t::add(f,0,1,0);t::add(f,1,2,0);t::add(f,1,25,1);
  t::add(f,2,3,0);t::add(f,2,4,1);
  t::add(f,3,26,1);t::add(f,4,27,1);
  const auto q=t::cross_pattern();const char* names[]{"a","b","c","d","e","f","g","h"};
  for(size_t copy=0;copy<2;++copy){
    const size_t base=5+10*copy,hot=3+copy;
    for(size_t e=0;e<q.edge_count;++e){const auto a=q.edges[e];
      t::add(f,a.parent?base+a.parent-1:hot,base+a.child-1,a.clade);}
    for(size_t n=1;n<q.node_count;++n){f.states[base+n-1]=q.states[n];
      if(q.leaf(n))f.names[base+n-1]=names[copy*4+n-7];}
  }
  f.names[25]="z";f.names[26]="j";f.names[27]="k";
  f.states[25]=f.states[26]=f.states[27]="AA";return f;
}
void run(){
  t::stage="actual copied hot-clade portfolio";error err{};const auto f=model();
  memory_budget source_memory{32*t::mib},controller{32*t::mib},scratch{32*t::mib};
  memory_budget raw_memory{32*t::mib},fixed_memory{32*t::mib},query{32*t::mib};
  graph source{},raw{},fixed{};t::build_fixture(f,source_memory,source,err);
  const auto fingerprint=t::fingerprint(source);
  dag_fitch_chart chart{};dag_fitch_chart_metrics charted{};
  NC_CHECK(chart.initialize(source,source,controller,scratch,{},charted,err));
  NC_CHECK(chart.solve(scratch,charted,err)&&charted.optimal&&charted.best_score==6);
  buffer<uint64_t> mapping{raw_memory};dag_fitch_chart_witness_metrics emitted{};
  NC_CHECK(chart.materialize_source_witness(raw,t::options(raw_memory),scratch,emitted,err,&mapping));
  tree_fitch fitch{};fitch_metrics assigned{};
  NC_CHECK(fitch.initialize(raw,t::options(scratch),err));
  NC_CHECK(fitch.reassign(fixed,t::options(fixed_memory),{},assigned,err));
  NC_CHECK(fitch.verify(fixed,t::options(scratch),{},err)&&assigned.score==6&&assigned.ua_score==0);
  NC_CHECK(fixed.nodes.size()==raw.nodes.size()&&fixed.edges.size()==raw.edges.size());
  for(uint64_t e=0;e<raw.edges.size();++e)NC_CHECK(raw.edges[e].parent==fixed.edges[e].parent&&
    raw.edges[e].child==fixed.edges[e].child&&raw.edges[e].clade==fixed.edges[e].clade);
  dag_fitch_chart_node_metrics rows[28]{};
  for(uint64_t n=0;n<28;++n)NC_CHECK(chart.inspect_node(n,rows[n],err));
  NC_CHECK(rows[2].coherent_inside==6&&rows[2].relaxed_inside==4);
  for(uint64_t n=3;n<=4;++n)NC_CHECK(rows[n].coherent_inside==3&&rows[n].relaxed_inside==2);
  chart_hot_clade_options options{};options.min_leaves=4;options.max_leaves=10;
  chart_hot_clade_result result{};chart_hot_clade_report report{};
  NC_CHECK(rank_chart_hot_clades(source,fixed,mapping.begin(),mapping.size(),rows,28,
    query,options,result,report,err));
  NC_CHECK(result.ready&&result.count==2&&result.candidate_count==3&&!result.candidate_truncated);
  NC_CHECK(result.region_source==&fixed&&result.chart_source==&source);
  NC_CHECK(result.selected[0].source_node==3&&result.selected[1].source_node==4);
  NC_CHECK(result.covered_leaves==10&&report.completed&&report.overlap_rejections);
  for(size_t i=0;i<2;++i){const auto& c=result.selected[i];
    NC_CHECK(c.subtree_leaves==5&&c.subtree_nodes==9&&c.inside_gap==1&&c.estimated_pairs==64);
    NC_CHECK(c.internal_records==3&&c.witness_root==result.work_roots[i]);
    NC_CHECK(c.preorder_begin<c.preorder_end&&c.preorder_end-c.preorder_begin==c.subtree_nodes);}
  const auto& a=result.selected[0];const auto& b=result.selected[1];
  NC_CHECK(a.preorder_end<=b.preorder_begin||b.preorder_end<=a.preorder_begin);
  NC_CHECK(!query.current()&&report.work);
  auto limited=options;limited.max_candidates=1;limited.max_clades=1;
  chart_hot_clade_result one{};chart_hot_clade_report observed{};
  NC_CHECK(rank_chart_hot_clades(source,fixed,mapping.begin(),mapping.size(),rows,28,
    query,limited,one,observed,err));
  NC_CHECK(one.count==1&&one.candidate_count==1&&one.candidate_truncated&&one.selected[0].source_node==3);
  auto larger=options;larger.min_leaves=6;
  NC_CHECK(rank_chart_hot_clades(source,fixed,mapping.begin(),mapping.size(),rows,28,
    query,larger,one,observed,err));
  NC_CHECK(one.count==1&&one.selected[0].source_node==2&&one.selected[0].subtree_leaves==10);
  for(unsigned failure=0;failure<4;++failure){
    auto cap=options;const auto old=mapping[1];ogi::stop_source stop{};
    if(failure==0)cap.max_work=1;
    if(failure==1)cap.min_leaves=cap.max_leaves=11;
    if(failure==2)mapping[1]=mapping[0];
    if(failure==3)stop.request_stop();
    chart_hot_clade_result refused{};chart_hot_clade_report prefix{};
    NC_CHECK(!rank_chart_hot_clades(source,fixed,mapping.begin(),mapping.size(),rows,28,
      query,cap,refused,prefix,err,failure==3?stop.get_token():ogi::stop_token{}));
    NC_CHECK(!refused.ready&&!refused.count&&!query.current());mapping[1]=old;
  }
  memory_budget tiny{1};chart_hot_clade_result refused{};chart_hot_clade_report prefix{};
  NC_CHECK(!rank_chart_hot_clades(source,fixed,mapping.begin(),mapping.size(),rows,28,
    tiny,options,refused,prefix,err)&&!refused.ready&&!tiny.current());
  NC_CHECK(t::fingerprint(source)==fingerprint);t::exact_leaf_observations(f,fixed,err);
}
}
int main(){run();puts("chart hot-clade ranking Source controls PASS");}
