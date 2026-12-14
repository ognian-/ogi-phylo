#include "../../src/larch3_joint_condition.hpp"
#include "../../src/larch3_joint_profile.hpp"
#include "../native_dag_chart/fixture_graph.hpp"

#include <inttypes.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
constexpr uint64_t allowance = 100'000'000;

// Branch 1's two alternatives have an optional parent. In the other
// root branch a third resolution takes their place. All share leaf 5.
fixture optional_slot() {
  fixture f{"optional-slot","ACGTAC",13};
  add(f,0,1,0); add(f,0,2,0);
  add(f,1,3,0); add(f,1,4,0); add(f,1,5,1);
  add(f,2,6,0); add(f,2,5,1);
  const size_t inner[]{3,4,6};
  for (size_t n = 0; n < 3; ++n) {
    add(f,inner[n],10+n,0);
    add(f,inner[n],7+(n+2)%3,1);
    add(f,10+n,7+n,0);
    add(f,10+n,7+(n+1)%3,1);
  }
  f.states[5]="ACGTTC"; f.names[5]="a";
  f.states[7]="GCGCAC"; f.names[7]="b";
  f.states[8]="GTATAC"; f.names[8]="c";
  f.states[9]="ATACAC"; f.names[9]="d";
  // A historical internal state isn't a required state.
  f.states[3]="TTTTTT";
  return f;
}

// Physical version of the two-switch control in docs/atg/lift_controls.py.
// P requires equal switches for cost 3. Q requires unequal switches.
void linked_switches() {
  stage = "two-switches";
  fixture f{stage,"AA",19};
  add(f,0,1,0); add(f,1,2,0); add(f,1,3,0);
  add(f,1,4,1); add(f,1,5,1); add(f,1,6,2);
  f.names[6]="z"; f.states[6]="CC";
  for (size_t side = 0; side < 2; ++side) {
    const size_t p=2+2*side, leaf=7+4*side, cherry=15+2*side;
    add(f,p,leaf,0); add(f,p,leaf+1,1); add(f,p,cherry,2);
    add(f,cherry,leaf+2,0); add(f,cherry,leaf+3,1);
    add(f,p+1,cherry+1,0); add(f,p+1,leaf+2,1); add(f,p+1,leaf+3,2);
    add(f,cherry+1,leaf,0); add(f,cherry+1,leaf+1,1);
  }
  const char* names[]{"a","b","c","d","e","f","g","h"};
  const char* states[]{"AA","AA","CC","CC","AC","AC","CA","CA"};
  for (size_t i = 0; i < 8; ++i) {
    f.names[7+i]=names[i];
    f.states[7+i]=states[i];
  }
  memory_budget memory{16*mib};
  topology_bound_meter work{allowance};
  error err{};
  graph g;
  build_fixture(f,memory,g,err);
  const auto truth = exhaustive(f);
  NC_CHECK(truth.count == 4 && truth.minimum == 7 && truth.independent_site_minimum == 6);
  joint_condition_result r{memory};
  const uint64_t sites[]{1,2};
  for (size_t i = 0; i < 2; ++i) {
    NC_CHECK(joint_condition(g,{.sites=sites+i,.count=1},memory,work,r,err));
    NC_CHECK(r.minimum == 3 && r.actions.size() == 6);
    for (const auto& a : r.actions) NC_CHECK(a.minimum == (a.edge == UINT64_MAX ? UINT64_MAX : 3));
  }
  NC_CHECK(joint_condition(g,{.sites=sites,.count=2},memory,work,r,err));
  NC_CHECK(r.minimum == 7 && r.actions.size() == 6);
  // Each optimal joint mask omits exactly one binary word, although
  // projecting the two coordinates separately would keep both bases.
  constexpr uint64_t expected[]{19,50,49,35};
  for (const auto& a : r.actions) if (a.edge != UINT64_MAX) {
    NC_CHECK(a.edge >= 1 && a.edge <= 4 && a.minimum == 7);
    NC_CHECK(a.parent_words == expected[a.edge-1]);
  }
}

uint64_t exact(const oracle_result& oracle, const joint_condition_query& q,
               const joint_condition_action* a = nullptr, uint64_t selected = 0) {
  uint64_t best = UINT64_MAX;
  for (size_t t = 0; t < oracle.count; ++t) {
    const auto& d = oracle.trees[t];
    bool legal = !selected || selected == d.edges;
    for (size_t i = 0; i < q.required_count; ++i) legal &= has(d.edges,q.required[i]);
    for (size_t i = 0; i < q.forbidden_count; ++i) legal &= !has(d.edges,q.forbidden[i]);
    for (size_t i = 0; i < q.bypass_count; ++i) legal &= !has(d.nodes,q.bypass[i]);
    if (a) legal &= a->edge == UINT64_MAX ? !has(d.nodes,a->parent) : has(d.edges,a->edge);
    uint64_t cost{};
    for (size_t i = 0; i < q.count; ++i) cost += d.site_scores[q.sites[i]-1];
    if (legal && cost < best) best = cost;
  }
  return best;
}

void check_trace(const fixture& f, const oracle_result& oracle, const joint_condition_query& q,
                 const joint_condition_result& result) {
  uint64_t seen{}, total{};
  uint32_t labels[max_nodes]{};
  const auto word = [&](size_t n) {
    uint32_t w{};
    for (size_t i = 0; i < q.count; ++i) w |= uint32_t(base(f.sequence(n)[q.sites[i]-1])) << (2*i);
    return w;
  };
  labels[0] = word(0);
  for (const auto& step : result.trace) {
    NC_CHECK(step.edge < f.edge_count && !has(seen,step.edge));
    seen |= uint64_t{1} << step.edge;
    const auto& a = f.edges[step.edge];
    NC_CHECK(labels[a.parent] == step.parent_word);
    labels[a.child] = step.child_word;
    if (f.leaf(a.child)) NC_CHECK(word(a.child) == step.child_word);
    for (size_t i = 0; i < q.count; ++i)
      total += ((step.parent_word ^ step.child_word) & (3u << (2*i))) != 0;
  }
  NC_CHECK(seen && total == result.minimum && total == exact(oracle,q,nullptr,seen));
}

void check(const fixture& f) {
  stage = f.name;
  memory_budget memory{32*mib};
  error err{};
  graph g;
  build_fixture(f,memory,g,err);
  const auto before = fingerprint(g);
  const auto oracle = exhaustive(f);
  uint64_t sites[]{1,2,3,4,5,6};
  joint_condition_result result{memory};
  size_t actions{};
  for (size_t e = 0; e < f.edge_count; ++e) {
    size_t alternatives{};
    for (size_t j = 0; j < f.edge_count; ++j)
      alternatives += f.edges[e].parent == f.edges[j].parent && f.edges[e].clade == f.edges[j].clade;
    if (alternatives > 1) {
      ++actions;
      bool first = true;
      for (size_t j = 0; j < e; ++j)
        first &= f.edges[e].parent != f.edges[j].parent || f.edges[e].clade != f.edges[j].clade;
      actions += first;
    }
  }
  auto evaluate = [&](joint_condition_query q) {
    memory_budget scratch{32*mib};
    topology_bound_meter work{allowance};
    NC_CHECK(joint_condition(g,q,scratch,work,result,err));
    NC_CHECK(!scratch.current() && work.used && err.code == errc::none);
    NC_CHECK(result.minimum == exact(oracle,q));
    NC_CHECK(result.feasible == (result.minimum != UINT64_MAX));
    NC_CHECK(result.actions.size() == (q.marginals ? actions : 0));
    if (result.feasible && q.trace) check_trace(f,oracle,q,result);
    else NC_CHECK(result.trace.empty());
    for (const auto& a : result.actions) {
      NC_CHECK(a.parent < f.node_count);
      NC_CHECK(a.minimum == exact(oracle,q,&a));
      if (a.edge != UINT64_MAX) {
        NC_CHECK(a.edge < f.edge_count && f.edges[a.edge].parent == a.parent);
        NC_CHECK(f.edges[a.edge].child == a.child && f.edges[a.edge].clade == a.slot);
        NC_CHECK(bool(a.parent_words) == (a.minimum != UINT64_MAX && q.count <= 3));
        if (a.parent == g.root && a.parent_words) {
          size_t reference{};
          for (size_t i = 0; i < q.count; ++i)
            reference |= size_t(base(f.reference[q.sites[i]-1])) << (2*i);
          NC_CHECK(a.parent_words == (uint64_t{1} << reference));
        }
      } else NC_CHECK(a.child == UINT64_MAX && !a.parent_words);
    }
  };
  for (size_t width = 1; width <= f.sites(); ++width)
    evaluate({.sites=sites,.count=width,.trace=true});
  const auto count = f.sites() > 2 ? 2 : f.sites();
  evaluate({.sites=sites,.count=count,.marginals=false,.trace=true});
  for (uint64_t p = 0; p < f.node_count; ++p)
    evaluate({.sites=sites,.count=count,.bypass=&p,.bypass_count=1,.trace=true});
  for (uint64_t e = 0; e < f.edge_count; ++e) {
    evaluate({.sites=sites,.count=count,.forbidden=&e,.forbidden_count=1,.trace=true});
    evaluate({.sites=sites,.count=count,.required=&e,.required_count=1,.trace=true});
    for (uint64_t j = e; j < f.edge_count; ++j) {
      const uint64_t pin[]{e,j};
      evaluate({.sites=sites,.count=count,.required=pin,.required_count=2,.trace=true});
      evaluate({.sites=sites,.count=count,.required=&e,.required_count=1,
                .forbidden=&j,.forbidden_count=1,.trace=true});
    }
  }
  NC_CHECK(fingerprint(g) == before);
}

void resources() {
  stage = "limits-and-invalid";
  const auto f = optional_slot();
  memory_budget memory{32*mib};
  error err{};
  graph g;
  build_fixture(f,memory,g,err);
  const uint64_t sites[]{2,1,4,6,3,5,1};
  joint_condition_query q{.sites=sites,.count=2,.trace=true};
  joint_condition_result r{memory};
  memory_budget small{16384};
  topology_bound_meter good{allowance};
  NC_CHECK(joint_condition(g,q,small,good,r,err));
  const auto price = r.minimum;
  auto reject = [&](joint_condition_query request, topology_bound_meter w, topology_bound_stop stop) {
    NC_CHECK(!joint_condition(g,request,small,w,r,err));
    NC_CHECK(err.code != errc::none && w.stop == stop && !small.current());
    NC_CHECK(!r.feasible && r.minimum == UINT64_MAX && r.trace.empty() && r.actions.empty());
  };
  using stop = topology_bound_stop;
  reject(q,{good.used-1},stop::work_limit);
  reject(q,{.limit=allowance,.deadline_ns=1},stop::deadline);
  ogi::stop_source cancellation{};
  NC_CHECK(cancellation.request_stop());
  reject(q,{.limit=allowance,.cancellation=cancellation.get_token()},stop::cancelled);
  reject({.sites=sites,.count=6},{allowance},stop::memory_limit);
  NC_CHECK(joint_condition(g,q,small,good,r,err) && r.minimum == price);
  const uint64_t bad[]{0,7,1,1};
  for (size_t i = 0; i < 3; ++i)
    reject({.sites=bad+i,.count=2},{allowance},stop::none);
  reject({.sites=sites,.count=7},{allowance},stop::none);
  reject({.sites=sites,.count=2,.forbidden_count=1},{allowance},stop::none);
  const uint64_t absent = UINT64_MAX;
  reject({.sites=sites,.count=2,.required=&absent,.required_count=1},{allowance},stop::none);
  reject({.sites=sites,.count=2,.forbidden=&absent,.forbidden_count=1},{allowance},stop::none);
  reject({.sites=sites,.count=2,.bypass=&absent,.bypass_count=1},{allowance},stop::none);
  NC_CHECK(g.mutations.size() && g.alleles.size() > 1);
  g.mutations[0].allele_count = 2;
  const uint64_t position = uint64_t(g.mutations[0].position);
  reject({.sites=&position,.count=1},{allowance},stop::none);
  NC_CHECK(err.code == errc::unsupported);
  fixture multi{"multiple-UA-slots","A",3};
  add(multi,0,1,0); add(multi,0,2,1);
  multi.names[1]="a"; multi.names[2]="b";
  multi.states[1]="A"; multi.states[2]="C";
  graph two;
  build_fixture(multi,memory,two,err);
  NC_CHECK(!joint_condition(two,{.sites=sites+1,.count=1},small,good,r,err));
  NC_CHECK(err.code == errc::invalid_graph);
}

// Optional archived DAG driver. Physical source labels, not table indexes,
// let the independent reader compare complete per-slot prices.
void archive(const char* path) {
  stage = "archive";
  memory_budget memory{2'048*mib};
  topology_bound_meter intake{120'000'000'000};
  error err{};
  graph g;
  if (!load_joint_graph(path,g,memory,intake,err)) {
    fprintf(stderr,"%s\n",err.message);
    NC_CHECK(false);
  }
  printf("source %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
         g.nodes.size(),g.edges.size(),intake.used,memory.peak());
  size_t mode{}, count{}, k{};
  while (scanf("%zu %zu",&mode,&count) == 2) {
    NC_CHECK(mode <= 1 && count && count <= 6);
    uint64_t sites[6]{};
    for (size_t i = 0; i < count; ++i) NC_CHECK(scanf("%" SCNu64,&sites[i]) == 1);
    joint_condition_query q{.sites=sites,.count=count,.marginals=bool(mode),.trace=true};
    memory_budget scratch{2'048*mib};
    topology_bound_meter work{120'000'000'000};
    joint_condition_result r{scratch};
    if (!joint_condition(g,q,scratch,work,r,err)) {
      fprintf(stderr,"%zu %s\n",k,err.message);
      NC_CHECK(false);
    }
    NC_CHECK(r.feasible && !r.trace.empty());
    printf("query %zu %" PRIu64 " %" PRIu64 " %" PRIu64 " %zu\n",
           k++,r.minimum,work.used,scratch.peak(),r.trace.size());
    for (const auto& a : r.actions)
      printf("action %" PRId64 " %" PRIu64 " %" PRId64 " %" PRIu64 " %" PRIu64 "\n",
          g.nodes[a.parent].source_id,a.slot,a.edge == UINT64_MAX ? int64_t{-1} : g.nodes[a.child].source_id,
          a.minimum,a.parent_words);
  }
  NC_CHECK(feof(stdin));
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 3 && !strcmp(argv[1],"--archive")) {
    archive(argv[2]);
    return 0;
  }
  NC_CHECK(argc == 1);
  const fixture fixtures[]{cross_pattern(),nested_shared(),unary(),star(),
                                       weighted_reference_classes(),optional_slot()};
  for (const auto& f : fixtures) check(f);
  linked_switches();
  resources();
  puts("Joint physical prices, masks, bypasses, linked pins, traces and limits passed");
}
