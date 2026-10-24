#pragma once

#include <ogi_phylo/fitch.hpp>

namespace ogi_phylo::fitch_verify_detail {

struct expected_counts {
  buffer<uint64_t> nodes{}, edges{};
};
// Call-local source/candidate borrows survive full join/finish. One sites list
// uses controller memory; per-owner expected counts use each lane's budget.
struct prepared {
  memory_budget& memory;
  const graph* source{};
  const graph* candidate{};
  fitch_options algorithm{};
  bool fixed_boundary{}, ready{};
  uint64_t leaves{}, width{}, tiles{};
  buffer<int32_t> sites;
  expected_counts expected[64]{};
  explicit prepared(memory_budget& budget) noexcept : memory{budget}, sites{budget,true} {}
  void bind(const tree_fitch&) noexcept;
  void release() noexcept;
};

bool prepare(const tree_fitch&, const graph&, const load_options&, const fitch_options&,
             prepared&, fitch_validation_metrics&, error&) noexcept;
bool run_lane(prepared&, size_t index, fitch_verify_lane&, ogi::stop_token) noexcept;
// All active lanes must have joined successfully. Assigns checked score/UA SUM;
// the executor aggregates remaining metrics once and releases before observing
// retired budgets. Inactive ranges contribute zero without any count buffers.
bool finish(prepared&, const fitch_verify_lane*, size_t count,
            fitch_validation_metrics&, error&) noexcept;

} // namespace ogi_phylo::fitch_verify_detail

namespace ogi_phylo {
struct working_fitch_job;
namespace working_fitch_detail {
// Preparation/reassignment only. Success remains RUNNING; owner/source borrows
// survive the joined verifier and only its success publishes job success.
bool prepare_output(working_fitch_job&, tree_fitch&) noexcept;
}
}
