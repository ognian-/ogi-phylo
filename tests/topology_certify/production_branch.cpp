#include "../../src/topology_certify_branch.hpp"
#include "../../src/topology_certify_verify_internal.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production branch %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t full = 100000000;

void edge(hybrid_bank& bank, size_t i, size_t j, uint64_t divisor = 1) {
  error err{};
  CHECK(bank.rows.push({bank.coefficients.size(), 2, 1, divisor}, err));
  CHECK(bank.coefficients.push({i, 1}, err));
  CHECK(bank.coefficients.push({j, 1}, err));
}

void triangles(hybrid_bank& bank, size_t n) {
  bank.base = 5;
  bank.columns = bank.sites = n * 3;
  for (size_t i = 0; i < bank.columns; i += 3) {
    edge(bank, i, i + 1, 3);
    edge(bank, i, i + 2, 5);
    edge(bank, i + 1, i + 2, 7);
  }
}

// Reconstruct boxes in preorder using a separate recursive traversal.
void audit(const hybrid_bank& bank, const split_plan& plan, buffer<hybrid_range>& box, uint64_t budget,
           size_t& next, memory_budget& memory) {
  CHECK(next < plan.nodes.size());
  const auto node = plan.nodes[next++];
  if (!node.count) {
    CHECK(node.column < box.size());
    const auto saved = box[node.column];
    CHECK(saved.low <= node.cut && node.cut < saved.high);
    box[node.column].high = node.cut;
    audit(bank, plan, box, budget, next, memory);
    box[node.column] = {node.cut + 1, saved.high};
    audit(bank, plan, box, budget, next, memory);
    box[node.column] = saved;
    return;
  }
  CHECK(node.first <= plan.terms.size() && node.count <= plan.terms.size() - node.first);
  topology_bound_meter work{full};
  error err{};
  CHECK(exclude_hybrid_box(bank, plan.terms.data() + node.first, node.count, node.denominator, box, budget,
                           memory, work, err));
}

void exact(const hybrid_bank& bank, uint64_t budget, memory_budget& memory) {
  topology_bound_meter work{full};
  branch_report report{memory};
  error err{};
  split_plan plan{memory};
  CHECK(branch_boxes(bank, {}, bank.base + budget, memory, work, plan, report, err));
  CHECK(report.proved && !report.limited && !report.survived && report.survivor.empty());
  CHECK(report.nodes == plan.nodes.size() && report.leaves * 2 == report.nodes + 1);
  CHECK(report.lower == bank.base + budget + 1 && report.work == work.used);
  if (report.nodes > 1) CHECK(report.restored && report.depth);
  buffer<hybrid_range> box{memory, true};
  CHECK(box.resize(bank.columns, err));
  for (auto& r : box) r.high = budget;
  size_t next{};
  audit(bank, plan, box, budget, next, memory);
  CHECK(next == plan.nodes.size());
}

void mixed() {
  // Fractional value 1 for two independent half-integral occurrences.
  // The sites each pay for the corresponding nonnegative occurrence.
  memory_budget memory;
  hybrid_bank bank{memory};
  bank.sites = 2;
  bank.columns = 4;
  error err{};
  for (size_t i = 0; i < 2; ++i) {
    CHECK(bank.rows.push({bank.coefficients.size(), 1, 1, 7}, err));
    CHECK(bank.coefficients.push({i + 2, 2}, err));
    CHECK(bank.rows.push({bank.coefficients.size(), 2, 0, 3}, err));
    CHECK(bank.coefficients.push({i, 1}, err));
    CHECK(bank.coefficients.push({i + 2, -1}, err));
  }
  exact(bank, 1, memory);
  topology_bound_meter work{full};
  branch_report report{memory};
  split_plan plan{memory};
  CHECK(branch_boxes(bank, {}, 2, memory, work, plan, report, err));
  CHECK(report.survived && report.survivor.size() == 4 && !report.proved && plan.nodes.empty());
  for (auto v : report.survivor) CHECK(v == 1);
}

void limits() {
  memory_budget memory;
  hybrid_bank bank{memory};
  triangles(bank, 3);
  exact(bank, 5, memory);
  topology_bound_meter work{full};
  branch_report report{memory};
  split_plan plan{memory};
  error err{};
  auto run = [&](topology_bound_meter& w, memory_budget& m) {
    err = {};
    return branch_boxes(bank, {}, 10, m, w, plan, report, err);
  };
  CHECK(run(work, memory) && report.proved && report.nodes >= 7);
  const auto measured = report.work;
  report.nodes_limit = 3;
  CHECK(run(work, memory) && report.limited && report.nodes <= 3 && !report.proved);
  CHECK(plan.nodes.empty() && plan.terms.empty() && report.lower == 0);
  report.nodes_limit = 127;
  report.pivot_limit = 1;
  CHECK(run(work, memory) && report.limited && report.pivots <= 1 && !report.proved);
  report.pivot_limit = 4096;
  report.work_limit = 1;
  CHECK(run(work, memory) && report.limited && report.work <= 1 && !report.proved);
  CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  report.work_limit = full;
  topology_bound_meter hard{1};
  CHECK(!run(hard, memory) && hard.stop == topology_bound_stop::work_limit);
  topology_bound_meter deadline{full};
  deadline.deadline_ns = 1;
  CHECK(!run(deadline, memory) && deadline.stop == topology_bound_stop::deadline);
  memory_budget tiny{1};
  CHECK(run(work, tiny) && report.limited && !report.proved && !tiny.current());
  CHECK(!plan.nodes.size() && !plan.terms.size());
  topology_bound_meter again{full};
  CHECK(run(again, memory) && report.proved && report.work == measured);
}

void graph_oracle() {
  // Compare exact exclusions and integer challengers against all vertex
  // covers of every nonempty simple graph on five vertices.
  for (unsigned mask = 1; mask < 1024; ++mask) {
    memory_budget memory;
    hybrid_bank bank{memory};
    bank.columns = bank.sites = 5;
    unsigned k{};
    for (size_t a = 0; a < 5; ++a)
      for (size_t b = a + 1; b < 5; ++b, ++k)
        if (mask & (1u << k)) edge(bank, a, b, k + 1);
    unsigned best = 6;
    for (unsigned x = 0; x < 32; ++x) {
      bool feasible = true;
      for (const auto& r : bank.rows) {
        const auto i = bank.coefficients[r.first].column, j = bank.coefficients[r.first + 1].column;
        if (!(x & (1u << i)) && !(x & (1u << j))) feasible = false;
      }
      if (feasible && unsigned(__builtin_popcount(x)) < best) best = unsigned(__builtin_popcount(x));
    }
    exact(bank, best - 1, memory);
    branch_report report{memory};
    split_plan plan{memory};
    topology_bound_meter work{full};
    error err{};
    CHECK(branch_boxes(bank, {}, best, memory, work, plan, report, err));
    CHECK(report.survived && !report.limited && !report.proved && report.survivor.size() == 5);
    uint64_t cost{};
    for (auto x : report.survivor) cost += x;
    CHECK(cost == best);
    for (const auto& r : bank.rows)
      CHECK(report.survivor[bank.coefficients[r.first].column] +
                report.survivor[bank.coefficients[r.first + 1].column] >=
            1);
  }
}

// Exercise the actual q-row encoder, split compaction and cold hybrid
// decoder on four taxa. The outer frame is deliberately a minimal stub.
void encode(bool cut) {
  const topology_bound_deviation a[]{{0, 2}, {1, 2}}, b[]{{0, 2}, {2, 2}}, c[]{{1, 2}, {2, 2}};
  const topology_bound_column cols[]{{a, 2, 1}, {b, 2, 1}, {c, 2, 1}, {a, 2, 1}, {b, 2, 1}, {c, 2, 1}};
  const topology_bound_input input{cols, 6, 4};
  memory_budget memory;
  error err{};
  topology_bound_meter work{full};
  structural_check structure{memory};
  weighted_check weights{memory};
  structure.complete = weights.complete = true;
  wide_recipe recipe{memory};
  for (size_t group = 0; group < 6; group += 3)
    for (size_t i = group; i < group + 3; ++i)
      for (size_t j = i + 1; j < group + 3; ++j) {
        CHECK(recipe.primitives.push({hybrid_kind::shape, 4, recipe.labels.size(), 6}, err));
        for (size_t l = 0; l < 4; ++l) CHECK(recipe.labels.push({0, l}, err));
        CHECK(recipe.labels.push({i + 1, 1}, err));
        CHECK(recipe.labels.push({j + 1, 1}, err));
      }
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure.bank, weights.proof.bank, recipe.primitives.data(),
                          recipe.primitives.size(), recipe.labels.data(), recipe.labels.size(), memory, work,
                          bank, err));
  CHECK(bank.base == 6 && bank.rows.size() == 6);
  for (size_t i = 0; i < 6; ++i) CHECK(recipe.selection.push({i, {1, 2}}, err));
  if (cut) {
    for (size_t i = 0; i < 3; ++i) CHECK(recipe.inputs.push({i, 1}, err));
    CHECK(recipe.cuts.push({0, 3, 2}, err));
    CHECK(append_hybrid_cut(bank, recipe.inputs.data(), 3, 2, memory, work, err));
  }
  frame start{memory};
  claim old{};
  old.version = 3;
  old.have_lower = true;
  old.lower = 9;
  old.base = 6;
  start.counts[size_t(row_kind::structure)][0] = 1;
  CHECK(start.header.parse("work=1 distinct_floor=6", 0, work, err));
  branch_report out{memory};
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, out, err));
  CHECK(out.proved && out.lower == 10 && out.nodes == (cut ? 1 : 3));
  // A local allowance shorter than the full emission must keep the
  // parent meter usable and leave no partial candidate behind.
  branch_report short_run{memory};
  short_run.work_limit = out.work - 1;
  const auto before = work.used;
  CHECK(branch_hybrid(start, old, recipe, bank, 9, memory, work, short_run, err));
  CHECK(!short_run.proved && short_run.limited && !short_run.lower && short_run.candidate.empty());
  CHECK(short_run.work <= short_run.work_limit && short_run.work == work.used - before);
  CHECK(work.stop == topology_bound_stop::none && err.code == errc::none);
  auto replay = [&]() {
    err = {};
    frame checked{memory};
    const string_view bytes{reinterpret_cast<const char*>(out.candidate.data()), out.candidate.size()};
    if (!checked.read(bytes, "S", memory, work, err)) return false;
    bool complete{};
    uint64_t lower{};
    return checked.header.find("proof_version") == "6" &&
           check_hybrid(checked, input, structure, weights, memory, work, lower, complete, err, nullptr) &&
           complete && lower == 10;
  };
  CHECK(replay());
  const string_view bytes{reinterpret_cast<const char*>(out.candidate.data()), out.candidate.size()};
  const auto field = bytes.find(" kind=leaf d=");
  CHECK(field != string_view::npos);
  out.candidate[field + 13] = '9';
  CHECK(!replay());
}

} // namespace

int main() {
  mixed();
  limits();
  graph_oracle();
  encode(false);
  encode(true);
}
