#include "../../src/topology_certify_branch.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production prefix %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// Five disjoint triangles. Each has integer cover cost two, LP cost 1.5.
void build(hybrid_bank& bank, bool shifted = false) {
  bank.base = 5;
  bank.columns = bank.sites = 15;
  error err{};
  auto add = [&](size_t i, size_t j) {
    CHECK(bank.rows.push({bank.coefficients.size(), 2, 1}, err));
    CHECK(bank.coefficients.push({i, 1}, err) && bank.coefficients.push({j, 1}, err));
  };
  if (shifted) add(0, 1);
  for (size_t j = 0; j < 15; j += 3) {
    add(j, j + 1);
    add(j, j + 2);
    add(j + 1, j + 2);
  }
}

// Check every emitted witness against the reconstructed integer box.
void audit(const hybrid_bank& bank, const split_plan& plan, buffer<hybrid_range>& box,
           size_t& pos, memory_budget& memory, topology_bound_meter& work) {
  CHECK(pos < plan.nodes.size());
  const auto& node = plan.nodes[pos++];
  if (node.count) {
    error err{};
    CHECK(node.first <= plan.terms.size() && node.count <= plan.terms.size() - node.first);
    CHECK(exclude_hybrid_box(bank, plan.terms.data() + node.first, node.count, node.denominator,
                             box, 9, memory, work, err));
    return;
  }
  CHECK(node.column < box.size());
  auto& r = box[node.column];
  const auto prior = r;
  CHECK(r.low <= node.cut && node.cut < r.high);
  r.high = node.cut;
  audit(bank, plan, box, pos, memory, work);
  r = {node.cut + 1, prior.high};
  audit(bank, plan, box, pos, memory, work);
  r = prior;
}

void roundtrip() {
  memory_budget memory{64U << 20};
  topology_bound_meter work{500'000'000};
  hybrid_bank bank{memory}, grown{memory};
  build(bank);
  build(grown, true);
  split_plan plan{memory};
  branch_report r{memory};
  r.save_checkpoint = r.compact = true;
  error err{};
  auto run = [&](const hybrid_bank& b) {
    const auto start = work.used;
    CHECK(branch_boxes(b, {}, 14, memory, work, plan, r, err));
    CHECK(!r.prior && !r.prior_size && !r.revalidation_rows);
    CHECK(work.used - start == r.work && r.checkpoint_write_work <= r.work);
    CHECK(r.work <= r.work_limit && err.code == errc::none);
    if (!r.proved) {
      CHECK(plan.nodes.empty() && r.limited);
      return;
    }
    CHECK(r.lower == 15);
    buffer<hybrid_range> box{memory, true};
    CHECK(box.resize(b.columns, err));
    for (auto& range : box) range.high = 9;
    size_t pos{};
    audit(b, plan, box, pos, memory, work);
    CHECK(pos == plan.nodes.size());
  };
  auto resume = [&](const buffer<uint8_t>& bytes) {
    r.prior = bytes.data();
    r.prior_size = bytes.size();
  };
  run(bank);
  CHECK(r.proved && r.leaves > 2 && !r.checkpoint_repeats && r.checkpoint_write_work);
  const auto leaves = r.leaves, nodes = r.nodes;
  auto standard = static_cast<buffer<uint8_t>&&>(r.checkpoint);
  CHECK(!__builtin_memcmp(standard.data(), "L3BOX002", 8));
  resume(standard);
  r.prefix_compact = true;
  run(bank);
  CHECK(r.proved && !r.nodes && !r.repeated_leaves && !r.ignored_history);
  CHECK(r.checkpoint_repeats && r.checkpoint_savings && r.checkpoint_nodes == nodes);
  CHECK(r.checkpoint_bytes + r.checkpoint_savings == standard.size());
  auto compact = static_cast<buffer<uint8_t>&&>(r.checkpoint);
  CHECK(!__builtin_memcmp(compact.data(), "L3BOX003", 8) && compact_branch_checkpoint(compact));
  resume(compact);
  r.prefix_compact = false;
  r.checkpoint_limit = branch_report::large_limit;
  run(bank);
  CHECK(r.proved && !r.nodes && r.repeated_leaves && r.reused_leaves == leaves);
  CHECK(r.checkpoint.size() == standard.size() &&
        !__builtin_memcmp(standard.data(), r.checkpoint.data(), standard.size()));

  // A new physical row moves every old ordinal. The decoder expands the
  // same payments before applying the map and checking every exclusion.
  size_t mapping[15]{};
  for (size_t i = 0; i < 15; ++i) mapping[i] = i + 1;
  r.revalidate = true;
  r.revalidation_rows = mapping;
  r.revalidation_count = 15;
  r.prefix_compact = true;
  resume(compact);
  run(grown);
  CHECK(r.proved && !r.nodes && r.revalidated_leaves == leaves && r.repeated_leaves);
  r.revalidate = false;

  // Saturation between records preserves a complete, replayable forest
  // of pending siblings. Increasing the cap permits the missing suffix.
  r.checkpoint_limit = compact.size() / 2;
  run(bank);
  CHECK(r.proved && r.checkpoint_saturated && saturated_branch_checkpoint(r.checkpoint));
  const auto kept = r.checkpoint_nodes, closed = r.checkpoint_leaves;
  CHECK(closed && kept < nodes && kept + 1 > 2 * closed);
  resume(r.checkpoint);
  r.checkpoint_limit = branch_report::large_limit;
  run(bank);
  CHECK(r.proved && !r.ignored_history && r.reused_leaves == closed);
  CHECK(r.reused_leaves + r.reused_splits == kept && r.checkpoint_advanced);
  CHECK(r.checkpoint_nodes + 1 == 2 * r.checkpoint_leaves);

  // The very first multiplier cannot be a back-reference. Refuse an
  // empty slot, an out-of-range slot and a truncated reference, then
  // solve that box afresh. The sorted plan is always independently read.
  size_t offset = 89;
  auto get = [&]() {
    uint64_t value{};
    for (unsigned shift = 0; shift < 64; shift += 7) {
      CHECK(offset < compact.size());
      const auto b = compact[offset++];
      value |= uint64_t(b & 127) << shift;
      if (!(b & 128)) break;
    }
    return value;
  };
  while (get()) get();
  CHECK(get());
  get();
  CHECK(offset + 2 < compact.size());
  compact[offset] = 0;
  compact[offset + 1] = 1;
  compact[offset + 2] = 1;
  for (unsigned mode = 0; mode < 3; ++mode) {
    resume(compact);
    if (mode == 1) compact[offset + 1] = 128;
    if (mode == 2) r.prior_size = offset + 1;
    run(bank);
    CHECK(r.proved && r.ignored_history && r.discarded_leaves && !r.reused_leaves && r.nodes);
  }
  resume(compact);
  r.prior_size = branch_report::large_limit + 1;
  run(bank);
  CHECK(r.proved && r.ignored_history && !r.reused_splits);
}
} // namespace

int main() {
  roundtrip();
  return 0;
}
