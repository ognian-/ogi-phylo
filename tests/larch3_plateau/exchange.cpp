#include "../native_dag_chart/fixture_graph.hpp"
#include "../../src/larch3_plateau_exchange.hpp"
#include <larch3/input.hpp>
#include <larch3/native_witness.hpp>
#include <larch3/save_native.hpp>
#include <inttypes.h>
#include <unistd.h>

namespace {
using namespace native_chart_test;
using namespace matsen::larch3::plateau;

// Each input has one useful cherry. Both have an ABC slot but the two
// partitions immediately above it differ. Exchange can use both cherries.
fixture example(bool ab, bool de) {
  fixture f{"exchange", "AAA", size_t(9 + ab + de)};
  add(f, 0, 1, 0);
  add(f, 1, 2, 0);
  if (ab) {
    add(f, 2, 9, 0); add(f, 9, 3, 0); add(f, 9, 4, 1); add(f, 2, 5, 1);
  } else {
    add(f, 2, 3, 0); add(f, 2, 4, 1); add(f, 2, 5, 2);
  }
  if (de) {
    add(f, 1, 9 + ab, 1); add(f, 9 + ab, 6, 0); add(f, 9 + ab, 7, 1); add(f, 1, 8, 2);
  } else {
    add(f, 1, 6, 1); add(f, 1, 7, 2); add(f, 1, 8, 3);
  }
  const char* names[]{"A", "B", "C", "D", "E", "F"};
  const char* states[]{"CAT", "CAT", "AAT", "ACT", "ACT", "AAT"};
  for (size_t i = 0; i < 6; ++i) {
    f.names[i + 3] = names[i];
    f.states[i + 3] = states[i];
  }
  return f;
}

void write_fixture(const fixture& f, const char* path, bool other_id = false) {
  memory_budget memory{32 * mib};
  graph g;
  error err{};
  build_fixture(f, memory, g, err);
  if (other_id) g.strings[g.reference_id.offset] = 'R';
  NC_CHECK(save_native(g, path, memory, err));
}

// Two three-tip clades. Each admits three different cherry choices.
fixture twin(size_t left, size_t right) {
  fixture f{"cover", "A", 12};
  add(f, 0, 1, 0);
  const char* names[]{"A","B","C","D","E","F"};
  for (size_t side=0; side<2; ++side) {
    const auto offset=6+3*side;
    const auto tip=side ? right : left;
    add(f, 1, 2+side, side);
    add(f, 2+side, 4+side, 0);
    add(f, 2+side, offset+tip, 1);
    add(f, 4+side, offset+(tip+1)%3, 0);
    add(f, 4+side, offset+(tip+2)%3, 1);
    for (size_t i=0; i<3; ++i) {
      f.names[offset+i]=names[side*3+i];
      f.states[offset+i]=i ? "C" : "A";
    }
  }
  return f;
}

// Eight slots each admit two equal-cost, incomparable replies. Under the
// first grouping the two original masks are AC,C. Under the second they
// are C,AC. An extra C,C tip forces C on both sites across all 256 tuples.
void write_fan(const char* path, bool reverse, bool forced) {
  memory_budget memory{32 * mib};
  graph g;
  error err{};
  constexpr size_t groups = 8, nodes = 3 + 5 * groups, leaves = 1 + 3 * groups;
  const size_t mutations = groups * 4 + 2 * forced;
  NC_CHECK(g.initialize({nodes, nodes - 1, mutations, mutations, 5 + leaves, leaves, 0},
                        options(memory), err));
  size_t text{}, sample{}, next{}, changes{};
  g.reference_id = append_text(g, text, "ref", 3);
  g.reference_sequence = append_text(g, text, "AA", 2);
  for (size_t i = 0; i < nodes; ++i) g.nodes[i].source_id = int64_t(i);
  const auto branch = [&](size_t parent, size_t child, size_t clade, int state = -1) {
    auto& e = g.edges[next];
    e = {.source_id = int64_t(next), .parent = parent, .child = child, .clade = clade,
         .mutation_begin = changes, .weight = 1};
    ++next;
    if (state < 0) return;
    auto& tip = g.nodes[child];
    const char name = char('A' + child);
    tip.samples_begin = sample;
    tip.sample_count = 1;
    tip.compat_sample_present = true;
    tip.compat_sample = append_text(g, text, &name, 1);
    g.samples[sample++] = tip.compat_sample;
    for (int site = 0; site < 2; ++site) if (state & (1 << site)) {
      g.mutations[changes] = {.position = site + 1, .has_reference = true,
                              .alleles_begin = changes, .allele_count = 1};
      g.alleles[changes++] = 1;
      ++e.mutation_count;
    }
  };
  branch(0, 1, 0);
  branch(1, 2, 0, forced ? 3 : 0);
  for (size_t i = 0; i < groups; ++i) {
    const auto u = 3 + i * 5;
    branch(1, u, i + 1);
    branch(u, u + 1, 0);
    branch(u + 1, u + 2, 0, 3);
    branch(u + 1, u + 3 + reverse, 1, reverse ? 2 : 1);
    branch(u, u + 4 - reverse, 1, reverse ? 1 : 2);
  }
  NC_CHECK(finalize_graph(g, options(memory), err) && validate_semantics(g, options(memory), err));
  NC_CHECK(save_native(g, path, memory, err));
}

int driver(int argc, char** argv) {
  if (argc < 4 || strcmp(argv[1], "--out")) {
    fprintf(stderr, "usage: %s --out NEW.pb TREE.pb [TREE_OR_DAG.pb ...]\n", argv[0]);
    return 2;
  }
  exchange_result report{};
  error err{};
  const auto started = clock_ns();
  const bool ok = exchange(argv + 3, size_t(argc - 3), argv[2], {}, report, err);
  printf("stop=%s verified=%d TOTAL=%" PRIu64 " actual_UA=%" PRIu64 " work=%" PRIu64
         " products=%" PRIu64 " rows=%" PRIu64 " width=%" PRIu64 " peak_bytes=%" PRIu64
         " elapsed_ns=%" PRIu64 "\n", report.stop, report.verified, report.total, report.ua,
         report.work, report.products, report.rows, report.width, report.peak_bytes, clock_ns() - started);
  if (!ok) fprintf(stderr, "exchange failed (%u): %s\n", unsigned(err.code), err.message);
  return ok ? 0 : 1;
}

void controls() {
  char directory[] = "/tmp/larch3-exchange.XXXXXX";
  NC_CHECK(mkdtemp(directory));
  char paths[4][128]{};
  for (unsigned i = 0; i < 4; ++i)
    NC_CHECK(snprintf(paths[i], sizeof(paths[i]), "%s/%u.pb", directory, i) > 0);
  const char* inputs[]{paths[0], paths[1]};
  stage = "reverse-delete-partitions";
  {
    write_fixture(twin(0,0), paths[0]);
    write_fixture(twin(1,1), paths[1]);
    write_fixture(twin(1,2), paths[2]);
    write_fixture(twin(2,1), paths[3]);
    const char* cover[]{paths[0],paths[1],paths[2],paths[3],paths[0]};
    const uint64_t scores[]{4,4,4,4,4};
    error issue{};
    clade_report plain{}, kept{}, audit{};
    NC_CHECK(measure_clades(cover,5,scores,0,0,4,{},plain,issue,true));
    NC_CHECK(plain.selected==15);
    NC_CHECK(measure_clades(cover,5,scores,0,0,4,{},kept,issue,true,true));
    NC_CHECK(kept.selected==13 && kept.pruned==2 && kept.work>plain.work);
    NC_CHECK(!kept.private_partitions[1] && !kept.marginal_partitions[1]);
    for (unsigned i=0; i<4; ++i) if (i!=1) NC_CHECK(kept.private_partitions[i]==4);
    NC_CHECK(kept.marginal_partitions[2]==4 && kept.marginal_partitions[3]==4);
    NC_CHECK(!measure_clades(cover,5,scores,0,0,4,{.work_limit=kept.work-1},audit,issue,true,true));
    NC_CHECK(audit.work<kept.work);
    NC_CHECK(measure_clades(cover,5,scores,0,0,0,{},audit,issue,true,true));
    NC_CHECK(audit.different[0]==14 && audit.different[4]==14 && audit.different[1]==29);
    // At nomination time all four families still count. Repeating the
    // first input must not make any of its four private rules shared.
    NC_CHECK(measure_clades(cover,5,scores,0,0,0,{},audit,issue,true,true,true));
    NC_CHECK(audit.private_partitions[0]==4 && audit.private_partitions[4]==4);
    NC_CHECK(audit.private_partitions[1]==0 && audit.private_partitions[2]==2 &&
             audit.private_partitions[3]==2);
    NC_CHECK(!measure_clades(cover,5,scores,0,0,4,{},audit,issue,true,true,true));
    for (const auto& file : paths) NC_CHECK(!unlink(file));
  }
  const auto x = example(false, true), y = example(true, false), both = example(true, true);
  NC_CHECK(exhaustive(x).minimum == 4 && exhaustive(y).minimum == 4 && exhaustive(both).minimum == 3);
  write_fixture(x, inputs[0]);
  write_fixture(y, inputs[1]);
  exchange_result report{};
  error err{};
  stage = "strict-exchange";
  if (!exchange(inputs, 2, paths[2], {}, report, err)) fprintf(stderr, "%s\n", err.message);
  NC_CHECK(report.verified && report.total == 3 && report.ua == 1 && report.rows && report.products);
  {
    input_source file;
    graph g;
    memory_budget memory{32 * mib};
    NC_CHECK(file.open(paths[2], {}, memory, err) && load_native(file.view(), options(memory), g, err));
    NC_CHECK(finalize_graph(g, options(memory), err) && validate_semantics(g, options(memory), err));
    exact_leaf_observations(both, g, err);
    uint64_t score{}, ua{};
    NC_CHECK(native_tree_records(g, score, ua, err) && score == report.total && ua == report.ua);
  }
  stage = "exclusive-output";
  NC_CHECK(!exchange(inputs, 2, paths[2], {}, report, err) && !report.verified);
  NC_CHECK(!unlink(paths[2]));
  const auto reject = [&](exchange_limits limits) {
    NC_CHECK(!exchange(inputs, 2, paths[2], limits, report, err));
    NC_CHECK(!report.verified && err.code != errc::none && access(paths[2], F_OK) != 0);
    NC_CHECK(report.peak_bytes <= limits.memory_bytes && report.work <= limits.work_limit);
  };
  // The inputs disagree at the ABC and ABCDEF covers. Depending on which
  // rule we force, the result must keep both cherries or lose both. It
  // must never use the unrestricted union to rescue a losing intervention.
  stage = "one-shared-partition";
  const auto neither=example(false,false);
  NC_CHECK(exhaustive(neither).minimum==5);
  bool seen[2]{};
  for (uint64_t rank=1;rank<=2;++rank) {
    NC_CHECK(exchange(inputs,2,paths[2],{.replace_rule=rank},report,err));
    const auto& rule=report.replacement;
    NC_CHECK(report.verified && rule.alternatives==2 && (rule.leaves==3 || rule.leaves==6));
    const bool abc=rule.leaves==3;
    NC_CHECK(!seen[abc] && report.total==(abc ? 3u : 5u));
    NC_CHECK(rule.original_arity==3 && rule.donor_arity==(abc ? 2u : 4u));
    NC_CHECK(rule.contracted_change==(rank<=rule.contracted_changes));
    seen[abc]=true;
    const auto limit=report.work;
    NC_CHECK(!unlink(paths[2]));
    reject({.work_limit=limit-1,.replace_rule=rank});
  }
  reject({.replace_rule=3});
  NC_CHECK(report.replacement.alternatives==2 && err.code==errc::unsupported);
  NC_CHECK(!exchange(inputs,1,paths[2],{.replace_rule=1},report,err) && !report.verified);
  stage = "caps-never-publish";
  reject({.work_limit = 1});
  {
    // Loading the first donor must debit its own clade checks against
    // the same meter as chart construction and subsequent donors.
    input_source file;
    graph g;
    memory_budget memory{32 * mib};
    NC_CHECK(file.open(inputs[0], {}, memory, err) && load_native(file.view(), options(memory), g, err));
    const auto import_work = file.view().size + g.metrics.native_clade_repair_work;
    NC_CHECK(import_work > file.view().size);
    reject({.work_limit = import_work});
    NC_CHECK(report.work == import_work);
  }
  reject({.deadline_ns = 1});
  reject({.memory_bytes = 128});
  reject({.max_products = 1});
  reject({.max_rows = 1});
  reject({.max_width = 0});
  stage = "all-donors-must-match";
  inputs[1] = paths[3];
  for (unsigned k = 0; k < 4; ++k) {
    auto bad = y;
    if (k == 0) bad.states[8] = "GAT";
    if (k == 1) bad.names[7] = "wrong";
    if (k == 2) bad.reference = "ACA";
    write_fixture(bad, paths[3], k == 3);
    reject({});
    NC_CHECK(!unlink(paths[3]));
  }
  stage = "repeated-donor";
  inputs[1] = paths[0];
  NC_CHECK(exchange(inputs, 2, paths[2], {}, report, err) && report.total == 4 && report.ua == 1);
  for (unsigned i = 0; i < 3; ++i) NC_CHECK(!unlink(paths[i]));
  stage = "forced-vote-product";
  write_fan(paths[0], false, true);
  write_fan(paths[1], true, true);
  inputs[1] = paths[1];
  reject({.max_products = 32});
  NC_CHECK(exchange(inputs, 2, paths[2], {.max_products = 33}, report, err));
  NC_CHECK(report.products == 33 && report.width == 2 && report.total == 18 && report.ua == 2);
  for (unsigned i = 0; i < 3; ++i) NC_CHECK(!unlink(paths[i]));
  stage = "unforced-vote-product";
  write_fan(paths[0], false, false);
  write_fan(paths[1], true, false);
  reject({.max_products = 33});
  NC_CHECK(exchange(inputs, 2, paths[2], {}, report, err));
  NC_CHECK(report.products == 288 && report.total == 18);
  for (unsigned i = 0; i < 3; ++i) NC_CHECK(!unlink(paths[i]));
  NC_CHECK(!rmdir(directory));
}
} // namespace

int main(int argc, char** argv) {
  if (argc > 1) return driver(argc, argv);
  controls();
  puts("plateau exchange controls passed");
}
