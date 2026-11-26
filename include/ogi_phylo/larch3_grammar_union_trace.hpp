#pragma once

#include <ogi_phylo/grammar_union.hpp>
#include <ogi_phylo/dag_fitch_chart.hpp>
#include <ogi_phylo/radius_spr_optimizer.hpp>

namespace ogi_phylo {class merge_dag;}
namespace ogi_phylo::larch3 {

enum class grammar_union_trace_role : uint8_t { explicit_add, baseline, endpoint };

struct grammar_union_trace_member {
  grammar_union_trace_role role{};
  uint64_t donor{}, merger_generation{}, stage{}, sample{}, seed{}, TOTAL{}, actual_ua{};
  bool score_available{};
};

// A synchronous, exclusively created capture. The workspace borrows it for
// its lifetime. A failed capture is sticky and does not retract a native add.
class grammar_union_trace {
  const char* directory_{};
  int journal_{-1};
  uint64_t memory_bytes_{}, byte_limit_{}, written_{}, serial_{}, donor_serial_{};
  error problem_{};

  bool next(uint64_t&, error&) noexcept;
  bool write_row(int, error&, const char*, ...) noexcept;
  bool save(const graph&, const char*, memory_budget&, error&) noexcept;
  bool path(const char*, char*, size_t, error&) noexcept;
  bool stop(error&) const noexcept;
  bool refuse(error&, const error&, bool after_add) noexcept;

public:
  static constexpr uint64_t default_bytes = uint64_t{2} << 30;
  static constexpr uint64_t default_memory = uint64_t{512} << 20;
  grammar_union_trace() noexcept = default;
  ~grammar_union_trace();
  grammar_union_trace(const grammar_union_trace&) = delete;
  grammar_union_trace& operator=(const grammar_union_trace&) = delete;

  bool open(const char*, uint64_t byte_limit, uint64_t memory_bytes, error&) noexcept;
  bool finish(bool complete,error&) noexcept;
  uint64_t reserved_bytes() const noexcept { return memory_bytes_; }
  bool ready(error& err) const noexcept { return !stop(err); }
  bool new_donor(grammar_union_trace_member&, error&) noexcept;
  bool add(merge_dag&, const graph&, const grammar_union_trace_member&, const load_options&,
           ogi::stop_token, bool& added, uint64_t& receipt, error&) noexcept;
  bool begin_donor(const grammar_union_trace_member&, uint64_t baseline_receipt, uint64_t root,
                   const radius_spr_optimizer_options&, error&) noexcept;
  bool record_move(uint64_t donor, uint64_t event, const working_tree&,
                   const radius_spr_optimizer_accepted_event&, error&) noexcept;
  bool record_normalization(uint64_t donor, uint64_t event,
                            const radius_spr_optimizer_normalization_event&, error&) noexcept;
  bool end_donor(const grammar_union_trace_member&, uint64_t endpoint_receipt, const graph&,
                 uint64_t accepted, uint64_t normalized, error&) noexcept;
  bool record_chart(const graph&, const graph&, const uint64_t*, size_t,
                    const dag_fitch_chart_metrics&, uint64_t TOTAL, uint64_t actual_ua, error&) noexcept;
};

} // namespace ogi_phylo::larch3
