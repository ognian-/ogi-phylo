#include "../native_dag_chart/fixture_graph.hpp"
#include "../../src/larch3_plateau_owner.hpp"
#include <larch3/save_native.hpp>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3;
using namespace matsen::larch3::plateau;
static_assert(sizeof(joint_trace) < 4096);

void checked(bool value, const error& err) {
  if (!value) fprintf(stderr, "trace error %u: %s\n", unsigned(err.code), err.message);
  NC_CHECK(value);
}

void write_fixture(const fixture& f, const char* path) {
  memory_budget memory{16*mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  checked(save_native(g, path, memory, err), err);
}

void inspect(const graph& g, const joint_trace& trace) {
  const auto report = trace.report();
  NC_CHECK(report.nodes == g.nodes.size() && report.edges == g.edges.size());
  for (size_t i = 0; i < report.retained; ++i) {
    const auto* row = trace.record(i);
    NC_CHECK(row && row->id && !row->choices.empty());
    bool selected[max_edges]{};
    for (const auto& c : row->choices) {
      NC_CHECK(c.edge < g.edges.size() && c.edge < max_edges && !selected[c.edge]);
      selected[c.edge] = true;
      const auto& edge = g.edges[c.edge];
      NC_CHECK(edge.parent == c.parent && edge.child == c.child && edge.clade == c.slot);
    }
    for (const auto& c : row->choices) {
      if (c.parent == g.root) NC_CHECK(c.incoming == joint_trace_choice::none);
      else NC_CHECK(c.incoming < g.edges.size() && selected[c.incoming] && g.edges[c.incoming].child == c.parent);
      for (const auto& e : g.edges) if (e.parent == c.parent) {
        size_t matches{};
        for (const auto& sibling : row->choices)
          matches += sibling.parent == c.parent && sibling.slot == e.clade;
        NC_CHECK(matches == 1);
      }
    }
  }
}

void trace_control(const char* root, const char* donor, const char* foreign,
                   const char* snapshot, const char* journal, uint64_t cap) {
  memory_budget memory{32*mib}, tape{4*mib};
  joint_trace trace{tape, cap};
  workspace space{memory, {.aggregate_bytes=512*mib, .controller_bytes=32*mib,
      .working_bytes=32*mib, .score_bytes=32*mib, .merge_bytes=32*mib, .output_bytes=32*mib}};
  plateau_owner owner{space, {.trace=&trace}};
  error err{};
  object_handle first{};
  checked(space.load("founder", root, first, err), err);
  checked(owner.open(first, err), err);
  checked(owner.settle(0, err), err);
  NC_CHECK(owner.exact_total()==3 && trace.report().unknown_dags==1 && !trace.report().captured);
  plateau_tree current{};
  checked(owner.exact_tree(current, err), err);
  const auto pinned = trace.report().witness_id;
  if (cap > 1) {
    const auto* g = space.graph_view(owner.source(), err);
    NC_CHECK(g && pinned && trace.report().charted==1);
    inspect(*g, trace);
    const auto* r = trace.record(0);
    uint64_t literal{};
    for (const auto& c : r->choices) {
      NC_CHECK(c.original_edge==c.edge);
      literal += g->edges[c.edge].mutation_count;
    }
    NC_CHECK(literal==4 && r->score_known && r->total==3 && !r->ua);
  }
  plateau_admission offer{};
  const auto before = trace.report();
  NC_CHECK(!owner.offer(&foreign, 1, offer, err));
  NC_CHECK(!owner.generation() && owner.exact() && trace.report().captured==before.captured);
  checked(owner.offer(&donor, 1, offer, err), err);
  NC_CHECK(offer.accepted && offer.verified && offer.best_total==4 && owner.generation()==1);
  checked(owner.settle(0, err), err);
  plateau_tree again{};
  checked(owner.exact_tree(again, err), err);
  NC_CHECK(again.total==3 && again.handle.slot==current.handle.slot &&
           again.handle.generation==current.handle.generation && trace.report().witness_id==pinned);
  if (cap==1) {
    NC_CHECK(trace.report().work<=cap && trace.report().dropped && !trace.report().retained);
    return;
  }
  const auto* g = space.graph_view(owner.source(), err);
  NC_CHECK(g && trace.report().settled && trace.report().remaps==1 && trace.report().folds==1);
  inspect(*g, trace);
  NC_CHECK(trace.record(1)->kind==joint_trace_kind::donor && trace.record(1)->changed);
  for (size_t i=0; i<joint_trace::capacity; ++i) {
    checked(owner.offer(&donor, 1, offer, err), err);
    NC_CHECK(offer.unchanged && !offer.accepted);
  }
  NC_CHECK(trace.report().evicted && trace.report().retained==joint_trace::capacity &&
           trace.record(0)->id==pinned && trace.report().generation==owner.generation());
  inspect(*g, trace);
  checked(save_native(*g, snapshot, memory, err), err);
  checked(trace.save(journal, err, snapshot), err);
  NC_CHECK(!trace.save(journal, err, snapshot));
}

// Replay frozen input TREEs in order. The caller checks their hashes and
// compares the emitted stars to the input languages independently.
void replay(int argc, char** argv, bool force_chart) {
  stage="physical-trace-frozen-history";
  memory_budget memory{128*mib}, tape{64*mib};
  joint_trace trace{tape};
  workspace_options settings{.aggregate_bytes=2048*mib, .controller_bytes=512*mib,
      .working_bytes=128*mib, .score_bytes=256*mib, .merge_bytes=256*mib, .output_bytes=128*mib};
  settings.native_chart.limits={.max_work=300000000000, .max_combinations=1000000,
      .max_states=1000000, .max_nodes=120000, .max_edges=240000, .relaxation=false,
      .adaptive_profiles=true};
  workspace space{memory, settings};
  plateau_owner owner{space, {.trace=&trace}};
  error err{};
  object_handle first{};
  checked(space.load("founder", argv[4], first, err), err);
  checked(owner.open(first, err), err);
  checked(owner.settle(0, err), err);
  for (int i=5; i<argc; ++i) {
    plateau_admission offer{};
    const char* path=argv[i];
    if (force_chart) {
      // Borrowed handles cannot become the owner's cached literal. This
      // exercises fresh traceback even when the last input ties the optimum.
      object_handle donor{};
      checked(space.load("input_tree", path, donor, err), err);
      checked(owner.offer(&donor, 1, offer, err), err);
      checked(space.drop_graph(donor, err), err);
    } else checked(owner.offer(&path, 1, offer, err), err);
    NC_CHECK(offer.verified && (offer.accepted || offer.unchanged));
    checked(owner.settle(0, err), err);
  }
  plateau_tree witness{};
  checked(owner.exact_tree(witness, err), err);
  const auto* g = space.graph_view(owner.source(), err);
  NC_CHECK(g && trace.report().settled && !trace.report().dropped);
  NC_CHECK(!force_chart || trace.report().charted==1);
  checked(save_native(*g, argv[2], memory, err), err);
  checked(trace.save(argv[3], err, argv[2]), err);
  printf("%llu\n", static_cast<unsigned long long>(witness.total));
}
} // namespace

int main(int argc, char** argv) {
  if (argc>=5 && (!strcmp(argv[1],"--replay") || !strcmp(argv[1],"--chart-replay"))) {
    replay(argc, argv, !strcmp(argv[1],"--chart-replay"));
    return 0;
  }
  NC_CHECK(argc==1);
  char directory[]="/tmp/larch3-trace.XXXXXX";
  NC_CHECK(mkdtemp(directory));
  char paths[5][160]{};
  for (size_t i=0; i<5; ++i) NC_CHECK(snprintf(paths[i],sizeof(paths[i]),"%s/%zu",directory,i)>0);
  auto source = cross_pattern();
  // Duplicate one physical node. The canonical union folds it back, while
  // the chart's original, pre-reassignment four-transition parse must survive.
  ++source.node_count;
  add(source,0,11,0);add(source,11,3,0);add(source,11,4,1);
  write_fixture(source, paths[0]);
  fixture donor{"star","AA",6};
  add(donor,0,1,0);
  for (size_t i=0; i<4; ++i) {
    add(donor,1,i+2,i);
    donor.states[i+2]=source.states[i+7];
    donor.names[i+2]=source.names[i+7];
  }
  write_fixture(donor, paths[1]);
  donor.names[2]="unrelated";
  write_fixture(donor, paths[2]);
  stage="physical-star-adoption";
  trace_control(paths[0], paths[1], paths[2], paths[3], paths[4], 100000);
  stage="physical-trace-budget-independent";
  trace_control(paths[0], paths[1], paths[2], paths[3], paths[4], 1);
  for (auto& path : paths) NC_CHECK(!unlink(path));
  NC_CHECK(!rmdir(directory));
  puts("plateau physical trace checks passed");
}
