#include "../../src/topology_certify_near_floor.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "near-floor connector oracle at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

unsigned distance(uint64_t a, uint64_t b, size_t width) noexcept {
  unsigned n{};
  for (size_t i = 0; i < width; ++i) n += ((a >> (2 * i)) & 3) != ((b >> (2 * i)) & 3);
  return n;
}

void projection(topology_counted_block& block, memory_budget& memory,
                const uint64_t* rows, size_t count, size_t width, const uint64_t* labels,
                size_t names, topology_bound_meter& work, error& err) {
  CHECK(count_topology_packed_rows(rows, count, width, memory, work, block, err));
  for (size_t i = 0; i < names; ++i) CHECK(block.names_to_row.push(labels[i], err));
}

struct oracle {
  const topology_network_scope* scopes{};
  size_t count{};
  bool* survives{};
  size_t shapes{}, repeats{}, distinct{}, width{};
};

bool visit(void* raw, const topology_near_floor_shape& shape, bool&, error&) noexcept {
  auto& state = *static_cast<oracle*>(raw);
  ++state.shapes;
  CHECK(shape.vertices == shape.score + 1);
  CHECK(shape.order[0] == shape.root && shape.parents[shape.root] == SIZE_MAX);
  CHECK(shape.mask_words == 1);
  CHECK(shape.names > 1 && shape.names < 64);
  const auto ua = uint64_t{1} << (shape.names - 1);
  CHECK(shape.groups[shape.root] & ua);
  CHECK(!(*shape.free_names & ua));
  size_t seen{};
  for (size_t i = 0; i < shape.vertices; ++i) {
    const auto vertex = shape.order[i];
    CHECK(!(seen & (size_t{1} << vertex)));
    if (i) {
      const auto parent = shape.parents[vertex];
      CHECK(parent < shape.vertices && (seen & (size_t{1} << parent)));
      CHECK(distance(shape.genomes[vertex], shape.genomes[parent], state.width) == 1);
      CHECK(!(shape.sides[vertex] & ua));
    }
    seen |= size_t{1} << vertex;
  }
  if (shape.first_clone == SIZE_MAX) {
    CHECK(shape.second_clone == SIZE_MAX && !*shape.free_names);
    ++state.distinct;
  } else {
    ++state.repeats;
    CHECK(shape.genomes[shape.first_clone] == shape.genomes[shape.second_clone]);
    CHECK(!shape.groups[shape.second_clone]);
    CHECK(__builtin_popcountll(shape.groups[shape.first_clone]) <= 1);
  }

  // Materialize every allowed placement on this small numeric graph. The
  // production check solves the same compatibility conditions symbolically.
  const auto free = *shape.free_names;
  for (uint64_t left = free;; left = (left - 1) & free) {
    for (size_t i = 0; i < state.count; ++i) {
      if (state.survives[i]) continue;
      const auto& scope = state.scopes[i];
      bool possible = true;
      for (size_t r = 0; r < scope.required_count; ++r)
        for (size_t b = 0; b < scope.forbidden_count; ++b)
          possible &= scope.required[r] != scope.forbidden[b];
      for (size_t v = 0; v < shape.vertices && possible; ++v) {
        if (v == shape.root) continue;
        auto side = shape.sides[v];
        if (shape.tags[v] & 1) side |= left;
        if (shape.tags[v] & 2) side |= free ^ left;
        for (size_t j = 0; j < scope.required_count; ++j) {
          const auto cut = scope.required[j];
          const auto both = cut & side;
          possible &= !both || both == cut || both == side;
        }
        for (size_t j = 0; j < scope.forbidden_count; ++j) possible &= side != scope.forbidden[j];
      }
      state.survives[i] = possible;
    }
    if (!left) break;
  }
  return true;
}

void symbolic_control() {
  // Opposite corners of the binary square. Either missing corner gives an
  // exact score-2 support. The larger support has four spanning trees and
  // each repeated exact support has six spanning trees across its clones.
  constexpr uint64_t genomes[]{0, 5};
  constexpr uint64_t labels[]{0, 0, 0, 1, 1, 0, 1};
  constexpr uint64_t required[]{3, 5, 6, 12, 14, 19, 22, 38, 48, 55};
  constexpr uint64_t forbidden[]{3, 5, 6, 12, 14, 19, 22, 38, 48, 55};
  topology_network_scope scopes[25]{};
  size_t used{};
  for (size_t i = 0; i < 10; ++i) {
    scopes[used++] = {required + i, nullptr, 1, 0};
    scopes[used++] = {required + i, forbidden + ((i + 1) % 10), 1, 1};
  }
  scopes[used++] = {};
  scopes[used++] = {required + 4, forbidden, 1, 10};
  scopes[used++] = {required + 2, required + 2, 1, 1};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{50'000'000};
  error err{};
  topology_counted_block block{memory};
  projection(block, memory, genomes, 2, 2, labels, 7, work, err);
  CHECK(block.components == 2 && block.lower == 2);

  constexpr uint64_t scores[]{2, 3};
  for (const auto score : scores) {
    bool expected[25]{};
    oracle state{scopes, used, expected, 0, 0, 0, 2};
    topology_near_floor_report report{};
    CHECK(visit_topology_near_floor(block, 2, 2, score, memory, work, report, visit, &state, err));
    CHECK(report.complete && report.catalogue_complete && !report.retained);
    CHECK(report.shapes == state.shapes);
    if (score == 2) CHECK(state.distinct == 2 && state.repeats == 0);
    else CHECK(state.distinct == 4 && state.repeats == 12 && report.repeated_families == 6);

    topology_near_floor_outcome actual[25]{};
    CHECK(check_topology_near_floor(block, 2, 2, score, score, scopes, used,
                                    memory, work, report, actual, err));
    CHECK(report.complete && report.retained);
    for (size_t i = 0; i < used; ++i)
      CHECK(actual[i] == (expected[i] ? topology_near_floor_outcome::relaxed_survivor :
                                        topology_near_floor_outcome::excluded));

    // Test each scope independently so an unrelated survivor cannot
    // mask a spurious veto. This includes a repeated reference and an
    // unobserved (hence freely colored) repeated connector.
    topology_near_floor_limits filtered{};
    filtered.cut_basis = true;
    for (size_t i = 0; i < used; ++i) {
      topology_near_floor_outcome found{};
      CHECK(check_topology_near_floor(block, 2, 2, score, score, scopes + i, 1,
                                      memory, work, report, &found, err, filtered));
      CHECK(report.complete && found == actual[i]);
    }
  }
}

void common_basis() {
  // The square 0-1-5-4-0 has a pendant UA at 16. Each of the two
  // nested cuts permits a tree, but each requires breaking a different
  // edge of the square. No single spanning tree serves both.
  constexpr uint64_t genomes[]{0, 1, 4, 5, 16}, names[]{0, 1, 2, 3, 4};
  constexpr uint64_t cuts[]{3, 11};
  const topology_network_scope scopes[]{{cuts, nullptr, 2, 0}, {cuts, nullptr, 1, 0},
                                        {cuts + 1, nullptr, 1, 0}};
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block block{memory};
  projection(block, memory, genomes, 5, 3, names, 5, work, err);
  topology_near_floor_report report{};
  topology_near_floor_outcome actual[3]{};
  CHECK(check_topology_near_floor(block, 3, 4, 4, 4, scopes, 3, memory, work, report, actual, err));
  CHECK(report.complete && report.shapes == 4 && !report.basis_ranks);
  CHECK(actual[0] == topology_near_floor_outcome::excluded);
  CHECK(actual[1] == topology_near_floor_outcome::relaxed_survivor && actual[1] == actual[2]);
  topology_near_floor_limits limits{};
  limits.cut_basis = true;
  topology_near_floor_outcome compared[3]{};
  CHECK(check_topology_near_floor(block, 3, 4, 4, 4, scopes, 3, memory, work, report, compared, err, limits));
  CHECK(report.complete && !report.basis_vetoes && report.shapes == 4);
  for (size_t i = 0; i < 3; ++i) CHECK(compared[i] == actual[i]);

  limits.edge_sets = 0;
  const auto before = work.used;
  CHECK(check_topology_near_floor(block, 3, 4, 4, 4, scopes, 1, memory, work, report, compared, err, limits));
  CHECK(report.complete && !report.edge_sets && !report.shapes && report.basis_families == 1);
  CHECK(report.basis_vetoes == 1 && report.basis_pairs == 1 && !report.basis_singles);
  CHECK(compared[0] == topology_near_floor_outcome::excluded);
  topology_bound_meter short_work{work.used - before - 1};
  CHECK(!check_topology_near_floor(block, 3, 4, 4, 4, scopes, 1, memory, short_work,
                                   report, compared, err, limits));
  CHECK(!report.complete && short_work.stop == topology_bound_stop::work_limit);
  CHECK(compared[0] == topology_near_floor_outcome::open);
  CHECK(check_topology_near_floor(block, 3, 4, 4, 4, scopes + 1, 1, memory, work, report, compared, err, limits));
  CHECK(!report.complete && report.cap == topology_near_floor_cap::edge_sets);
  CHECK(compared[0] == topology_near_floor_outcome::open);
}

void over_word_survivor() {
  // A 65-vertex induced path exceeds the one-word graphic filter. Take
  // 33 Gray words with each bit doubled and subdivide every transition.
  // The unfiltered checker still has to find the required cut.
  uint64_t rows[65]{}, names[65]{};
  for (size_t i = 1; i < 33; ++i) {
    const uint64_t code = i ^ (i >> 1);
    uint64_t packed{};
    for (size_t j = 0; j < 6; ++j)
      if ((code >> j) & 1) packed |= uint64_t{5} << (4 * j);
    rows[2 * i] = packed;
    const auto prior = rows[2 * i - 2];
    rows[2 * i - 1] = prior ^ (uint64_t{1} << __builtin_ctzll(prior ^ packed));
  }
  for (size_t i = 0; i < 65; ++i) {
    names[i] = i;
    const auto row = rows[i];
    auto j = i;
    while (j && rows[j - 1] > row) { rows[j] = rows[j - 1]; --j; }
    rows[j] = row;
  }
  memory_budget memory{4 * 1024 * 1024};
  topology_bound_meter work{10'000'000};
  error err{};
  topology_counted_block block{memory};
  projection(block, memory, rows, 65, 12, names, 65, work, err);
  constexpr uint64_t cut[]{3, 0};
  const topology_network_scope scope{cut, nullptr, 1, 0};
  topology_near_floor_limits limits{};
  limits.cut_basis = true;
  topology_near_floor_report report{};
  topology_near_floor_outcome actual{};
  CHECK(check_topology_near_floor(block, 12, 64, 64, 64, &scope, 1, memory, work, report, &actual, err, limits));
  CHECK(report.complete && !report.basis_families && !report.basis_vetoes && report.shapes == 1);
  CHECK(actual == topology_near_floor_outcome::relaxed_survivor);
}

void wide_names_and_caps() {
  constexpr uint64_t genomes[]{0, 1};
  uint64_t labels[67]{};
  labels[0] = labels[65] = 1;
  constexpr uint64_t cut[]{1, 2};
  topology_network_scope scopes[2]{{cut, nullptr, 1, 0}, {nullptr, cut, 0, 1}};
  memory_budget memory{2 * 1024 * 1024};
  topology_bound_meter work{5'000'000};
  error err{};
  topology_counted_block block{memory};
  projection(block, memory, genomes, 2, 1, labels, 67, work, err);
  topology_near_floor_report report{};
  topology_near_floor_outcome outcomes[2]{};
  CHECK(check_topology_near_floor(block, 1, 1, 1, 1, scopes, 2, memory, work, report, outcomes, err));
  CHECK(report.complete && outcomes[0] == topology_near_floor_outcome::relaxed_survivor);
  CHECK(outcomes[1] == topology_near_floor_outcome::excluded);

  topology_near_floor_limits limits{};
  limits.shapes = 0;
  CHECK(check_topology_near_floor(block, 1, 1, 1, 1, scopes, 2, memory, work, report, outcomes, err, limits));
  CHECK(!report.complete && report.cap == topology_near_floor_cap::shapes);
  CHECK(outcomes[0] == topology_near_floor_outcome::open && outcomes[1] == topology_near_floor_outcome::open);

  CHECK(check_topology_near_floor(block, 1, 1, 1, 3, scopes, 2, memory, work, report, outcomes, err));
  CHECK(!report.complete && report.cap == topology_near_floor_cap::score_range);

  limits = {};
  limits.edge_sets = 0;
  CHECK(check_topology_near_floor(block, 1, 1, 1, 1, scopes, 2, memory, work, report, outcomes, err, limits));
  CHECK(!report.complete && report.cap == topology_near_floor_cap::edge_sets);

  topology_bound_meter no_work{};
  CHECK(!check_topology_near_floor(block, 1, 1, 1, 1, scopes, 2, memory, no_work, report, outcomes, err));
  CHECK(no_work.stop == topology_bound_stop::work_limit && !report.complete);
}

void dpll_cap() {
  constexpr uint64_t genomes[]{0, 1};
  constexpr uint64_t labels[]{1, 1, 0, 0};
  constexpr uint64_t cut = 5;
  topology_network_scope scope{&cut, nullptr, 1, 0};
  memory_budget memory{2 * 1024 * 1024};
  topology_bound_meter work{5'000'000};
  error err{};
  topology_counted_block block{memory};
  projection(block, memory, genomes, 2, 1, labels, 4, work, err);
  topology_near_floor_report report{};
  topology_near_floor_outcome found{};
  topology_near_floor_limits limits{};
  limits.dpll_states = 0;
  CHECK(check_topology_near_floor(block, 1, 1, 2, 2, &scope, 1, memory, work, report, &found, err, limits));
  CHECK(!report.complete && report.cap == topology_near_floor_cap::dpll && found == topology_near_floor_outcome::open);
  CHECK(check_topology_near_floor(block, 1, 1, 2, 2, &scope, 1, memory, work, report, &found, err));
  CHECK(report.complete && found == topology_near_floor_outcome::relaxed_survivor && report.symbolic_states > 0);
}

// Exercise an externally retained projection and its checked cutoff scopes
// without reproducing the upstream selection and pricing in this unit test.
void replay_fixture(const char* path) {
  auto* input = fopen(path, "r");
  CHECK(input);
  const auto read = [&]() noexcept {
    unsigned long long value{};
    CHECK(fscanf(input, "%llu", &value) == 1);
    return uint64_t(value);
  };
  const auto width = read(), floor = read(), lower = read(), upper = read();
  const auto count = read(), names = read(), scopes_count = read();
  CHECK(count > 0 && count <= 1024 && names > 0 && names <= 1'000'000);
  CHECK(scopes_count > 0 && scopes_count <= 64);
  memory_budget memory{512 * 1024 * 1024};
  topology_bound_meter work{1'000'000'000};
  error err{};
  buffer<uint64_t> rows{memory}, labels{memory}, masks[64];
  CHECK(rows.resize(size_t(count), err) && labels.resize(size_t(names), err));
  for (auto& row : rows) row = read();
  for (auto& label : labels) label = read();
  const auto words = size_t((names - 1) / 64 + 1);
  topology_network_scope scopes[64]{};
  for (size_t i = 0; i < scopes_count; ++i) {
    const auto required = read(), forbidden = read();
    CHECK(required <= 10'000 && forbidden <= 10'000);
    masks[i] = buffer<uint64_t>{memory};
    CHECK(masks[i].resize(words * size_t(required + forbidden), err));
    for (auto& word : masks[i]) word = read();
    scopes[i] = {masks[i].data(), forbidden ? masks[i].data() + required * words : nullptr,
                 size_t(required), size_t(forbidden)};
  }
  CHECK(fclose(input) == 0);
  topology_counted_block block{memory};
  projection(block, memory, rows.data(), rows.size(), size_t(width), labels.data(), labels.size(), work, err);
  const auto projection_work = work.used, projection_peak = memory.peak();
  topology_near_floor_report report{};
  topology_near_floor_outcome actual[64]{};
  const bool finished = check_topology_near_floor(block, size_t(width), floor, lower, upper, scopes,
                                                   size_t(scopes_count), memory, work, report, actual, err);
  printf("complete=%d cap=%u families=%zu repeated=%zu edge_sets=%zu shapes=%zu shared_vetoes=%zu "
         "scoped_checks=%zu states=%zu work=%llu peak=%llu\n",
         report.complete, unsigned(report.cap), report.families, report.repeated_families, report.edge_sets,
         report.shapes, report.shared_vetoes, report.scoped_checks, report.symbolic_states,
         static_cast<unsigned long long>(work.used), static_cast<unsigned long long>(memory.peak()));
  CHECK(finished && report.complete);
  for (size_t i = 0; i < scopes_count; ++i) CHECK(actual[i] == topology_near_floor_outcome::excluded);

  topology_near_floor_limits limits{};
  limits.cut_basis = true;
  topology_bound_meter filtered{work.limit, projection_work};
  const auto previous = memory.begin_peak_window();
  CHECK(check_topology_near_floor(block, size_t(width), floor, lower, upper, scopes,
                                  size_t(scopes_count), memory, filtered, report, actual, err, limits));
  const auto peak = memory.end_peak_window(previous);
  printf("basis complete=%d families=%zu checked=%zu vetoed=%zu single=%zu pair=%zu max_unpinned=%zu "
         "assignments=%zu ranks=%zu edge_sets=%zu shapes=%zu work=%llu peak=%llu\n",
         report.complete, report.families, report.basis_families, report.basis_vetoes, report.basis_singles,
         report.basis_pairs, report.basis_max_unpinned, report.basis_assignments, report.basis_ranks,
         report.edge_sets, report.shapes, static_cast<unsigned long long>(filtered.used),
         static_cast<unsigned long long>(peak > projection_peak ? peak : projection_peak));
  CHECK(report.complete);
  for (size_t i = 0; i < scopes_count; ++i) CHECK(actual[i] == topology_near_floor_outcome::excluded);
}

} // namespace

int main(int argc, char** argv) {
  symbolic_control();
  common_basis();
  over_word_survivor();
  wide_names_and_caps();
  dpll_cap();
  if (argc == 2) replay_fixture(argv[1]);
}
