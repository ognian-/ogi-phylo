#include "oracle.hpp"
#include <ogi_phylo/dag_witness_tension.hpp>
#include <ogi_phylo/fitch.hpp>
namespace {
using namespace context_original;
#define T_CALL(x) do {if(!(x)){fprintf(stderr,"tension error=%u at=%llu: %s\n",unsigned(err.code),static_cast<unsigned long long>(err.offset),err.message);NC_CHECK(false);}}while(false)
fixture compact_parse(const fixture& f,uint64_t mask,uint64_t* source){fixture w{f.name,f.reference};uint64_t to[max_nodes]{};
  const auto m=fixture_model(f,mask);for(size_t n=0;n<f.node_count;++n)if(m.active[n]){to[n]=w.node_count;source[w.node_count]=n;w.states[w.node_count]=f.states[n];w.names[w.node_count]=f.names[n];++w.node_count;}
  for(size_t e=0;e<f.edge_count;++e)if(has(mask,e)){const auto a=f.edges[e];add(w,to[a.parent],to[a.child],a.clade);}return w;
}
void compose_map(const fixture& f,const graph& raw,const graph& fresh,const uint64_t* raw_to_source,buffer<uint64_t>& mapping,error& err){
  NC_CHECK(raw.nodes.size()==fresh.nodes.size()&&raw.edges.size()==fresh.edges.size());T_CALL(mapping.resize(fresh.nodes.size(),err));const auto a=model_of(f,raw),b=model_of(f,fresh);
  uint64_t ra[max_nodes]{},rb[max_nodes]{};size_t count=1;ra[0]=raw.root;rb[0]=fresh.root;
  for(size_t at=0;at<count;++at){const auto x=ra[at],y=rb[at];NC_CHECK(raw.nodes[x].kind==fresh.nodes[y].kind&&a.leaves_under(x)==b.leaves_under(y));mapping[size_t(y)]=raw_to_source[x];
    uint64_t ac[region_live]{},bc[region_live]{};const auto n=a.children(x,ac);NC_CHECK(n==b.children(y,bc));for(size_t i=0;i<n;++i){size_t found=n;for(size_t j=0;j<n;++j)if(a.leaves_under(ac[i])==b.leaves_under(bc[j])){NC_CHECK(found==n);found=j;}NC_CHECK(found<n&&count<max_nodes);ra[count]=ac[i];rb[count++]=bc[found];}}
  NC_CHECK(count==fresh.nodes.size());
}
struct harness {
  fixture input;oracle_result truth;error problem{};uint64_t chosen{};
  memory_budget source_memory{64*mib},raw_memory{32*mib},witness_memory{32*mib},chart_memory{64*mib},scratch{64*mib},query{64*mib},row_memory{32*mib},map_memory{32*mib};
  graph source,raw,witness;dag_fitch_chart chart;buffer<uint64_t> mapping{map_memory};buffer<dag_witness_tension_row> rows{row_memory};dag_witness_tension_metrics metrics{};uint64_t preorder[max_nodes]{};size_t count{};clamp_chain expected{};
  harness(const fixture& f,bool select_nested=false):input{f},truth{exhaustive(f)}{auto& err=problem;chosen=truth.trees[0].edges;
    if(select_nested){bool found=false;for(size_t t=0;t<truth.count;++t){const auto edges=truth.trees[t].edges;bool outer=false,inner=false;for(size_t e=0;e<f.edge_count;++e)if(has(edges,e)){outer|=f.edges[e].parent==2&&f.edges[e].child==3;inner|=f.edges[e].parent==5&&f.edges[e].child==7;}if(outer&&inner){chosen=edges;found=true;}}NC_CHECK(found);}
    build_fixture(input,source_memory,source,err);uint64_t raw_to_source[max_nodes]{};const auto w=compact_parse(input,chosen,raw_to_source);build_fixture(w,raw_memory,raw,err);
    tree_fitch assignment;T_CALL(assignment.initialize(raw,options(scratch),err));fitch_metrics fm{};T_CALL(assignment.reassign(witness,options(witness_memory),{},fm,err));T_CALL(assignment.verify(witness,options(scratch),{},err));compose_map(input,raw,witness,raw_to_source,mapping,err);
    dag_fitch_chart_metrics cm{};T_CALL(chart.initialize(source,source,chart_memory,scratch,{},cm,err));T_CALL(chart.solve(scratch,cm,err));NC_CHECK(cm.completed&&cm.optimal&&cm.best_score==truth.minimum);
    uint64_t pending[max_nodes]{};size_t used=1;pending[0]=witness.root;while(used){const auto n=pending[--used];preorder[count++]=mapping[size_t(n)];const auto& node=witness.nodes[n];for(uint64_t k=node.outgoing_count;k-->0;){const auto e=witness.outgoing[node.outgoing_begin+k];pending[used++]=witness.edges[e].child;}}
    expected=clamping(input,truth,chosen,preorder,count);NC_CHECK(expected.final==fm.score);
  }
  bool run(dag_witness_tension_limits limits={},ogi::stop_token stop={}){return compute_dag_witness_tension(chart,source,source,witness,mapping.begin(),mapping.size(),expected.final,query,limits,rows,metrics,problem,stop);}
};
void positive_controls(){
  fixture cases[]{nested_tension(),unary(),weighted_reference_classes(),four_state_star()};
  for(size_t which=0;which<4;++which){stage="context-tension-independent-parses";harness h{cases[which],which==0};auto& err=h.problem;const auto before=fingerprint(h.source),witness_before=fingerprint(h.witness);T_CALL(h.run());
    const auto& m=h.metrics;NC_CHECK(m.completed&&m.telescoping_verified&&m.witness_total_verified&&!m.cancelled&&m.stop==dag_witness_tension_stop::none);
    NC_CHECK(m.initial_lower_bound==h.expected.initial&&m.final_clamped_total==h.expected.final&&m.checked_witness_total==h.expected.final&&m.tau_sum==h.expected.sum&&m.rows==h.count&&h.rows.size()==h.count);
    const auto model=model_of(h.input,h.witness);size_t positive{};bool outer=false,inner=false;
    for(size_t i=0;i<h.rows.size();++i){const auto& r=h.rows[i];const auto& expected=h.expected.rows[i];NC_CHECK(r.complete&&r.preorder==i&&r.source_node==h.preorder[i]&&r.source_node==expected.source&&r.tau==expected.tau&&r.witness_node<h.witness.nodes.size()&&h.mapping[size_t(r.witness_node)]==r.source_node);
      NC_CHECK(r.parent_witness==model.parent[r.witness_node]&&r.subtree_leaves==uint64_t(__builtin_popcountll(model.leaves_under(r.witness_node))));uint64_t nodes{};for(uint64_t n=0;n<model.slots;++n)nodes+=model.active[n]&&model.below(n,r.witness_node);NC_CHECK(r.subtree_nodes==nodes);
      NC_CHECK(r.is_ua==(r.witness_node==model.ua)&&r.is_tree_root==(r.witness_node==model.whole_root())&&r.is_leaf==(model.leaf[r.witness_node]>=0));NC_CHECK(r.proper==(!r.is_ua&&!r.is_tree_root&&!r.is_leaf));if(r.is_leaf)NC_CHECK(!r.tau);if(r.tau)++positive;
      if(which==0&&r.source_node==2){outer=true;NC_CHECK(r.proper&&r.tau==1&&r.subtree_leaves==5);}if(which==0&&r.source_node==5){inner=true;NC_CHECK(r.proper&&r.tau==1&&r.subtree_leaves==4);}
    }
    if(which==0)NC_CHECK(h.truth.count==3&&h.truth.minimum==5&&h.truth.independent_site_minimum==3&&m.patterns==2&&positive==2&&outer&&inner);
    if(which==1)NC_CHECK(m.initial_lower_bound==1&&m.tau_sum==0&&endpoint_score(h.input,h.witness,err)==(region_score{1,1}));
    NC_CHECK(fingerprint(h.source)==before&&fingerprint(h.witness)==witness_before&&!h.query.current());exact_leaf_observations(h.input,h.witness,err);
  }
}
void refusals(){
  stage="context-tension-bounds-cancel-and-currentness";
  for(unsigned kind=0;kind<6;++kind){harness h{nested_tension(),true};auto& err=h.problem;const auto before=fingerprint(h.source),witness_before=fingerprint(h.witness);dag_witness_tension_limits limits{};ogi::stop_source cancellation{};
    if(kind==0)limits.max_work=1;if(kind==1)limits.max_rows=1;if(kind==2)h.mapping[1]=h.mapping[0];if(kind==3)cancellation.request_stop();
    bool ok{};
    if(kind==4){memory_budget tiny{1};ok=compute_dag_witness_tension(h.chart,h.source,h.source,h.witness,h.mapping.begin(),h.mapping.size(),h.expected.final,tiny,limits,h.rows,h.metrics,err);NC_CHECK(!tiny.current());}
    else if(kind==5)ok=compute_dag_witness_tension(h.chart,h.source,h.source,h.witness,h.mapping.begin(),h.mapping.size(),h.expected.final+1,h.query,limits,h.rows,h.metrics,err);
    else ok=h.run(limits,kind==3?cancellation.get_token():ogi::stop_token{});
    NC_CHECK(!ok&&!h.metrics.completed&&!h.metrics.telescoping_verified);for(const auto& row:h.rows)NC_CHECK(!row.complete);NC_CHECK(!h.query.current()&&fingerprint(h.source)==before&&fingerprint(h.witness)==witness_before);
    if(kind==3)NC_CHECK(h.metrics.cancelled&&h.metrics.stop==dag_witness_tension_stop::cancelled);
  }
  harness h{nested_tension(),true};auto& err=h.problem;h.metrics.work=71;h.metrics.completed=true;T_CALL(h.rows.push({.tau=93,.complete=true},err));dag_witness_tension_limits invalid{};invalid.max_work=0;
  NC_CHECK(!h.run(invalid)&&h.rows.size()==1&&h.rows[0].tau==93&&h.rows[0].complete&&h.metrics.work==71&&h.metrics.completed);
}
} // namespace
int main(){positive_controls();refusals();puts("native witness tension independent controls passed");return 0;}
