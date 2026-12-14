#pragma once

#include <larch3/larch3_workspace.hpp>

namespace matsen::larch3 {
namespace plateau { class plateau_owner; }

enum class joint_trace_kind : uint8_t { founder, donor, chart, seed };

// All references except original_edge refer to the current source.pb.
// One complete physical star is the set of choices with a common parent
// and incoming edge. Only the UA has no incoming edge.
struct joint_trace_choice {
  static constexpr uint32_t none = __UINT32_MAX__;
  uint32_t incoming{none}, parent{}, slot{}, edge{none}, child{}, original_edge{};
};

struct joint_trace_record {
  joint_trace_kind kind{};
  uint64_t id{}, origin_generation{}, input_slot{}, input_generation{};
  uint64_t total{}, ua{};
  bool score_known{}, changed{}, unknown_dag{};
  buffer<joint_trace_choice> choices;
};

struct joint_trace_report {
  uint64_t generation{}, source_slot{}, source_generation{}, nodes{}, edges{};
  uint64_t retained{}, captured{}, charted{}, donors{}, unknown_dags{}, dropped{}, evicted{};
  uint64_t remaps{}, folds{}, work{}, peak_bytes{}, witness_id{};
  bool settled{};
};

// Bounded, optional observations. Failure to acquire a complete trace loses
// evidence only. No incomplete tree, provisional donor or stale edge survives.
// The dedicated provider outlives this trace and the plateau owner borrowing it.
class joint_trace {
 public:
  static constexpr size_t capacity = 16;
  explicit joint_trace(memory_budget& dedicated, uint64_t max_work = 2'000'000'000) noexcept
      : memory_{dedicated}, limit_{max_work} {}
  joint_trace_report report() const noexcept;
  const joint_trace_record* record(size_t index) const noexcept {
    return index < stats_.retained ? &records_[index] : nullptr;
  }
  // The caller supplies the just-published Source file of this generation.
  // Dense edge IDs reference its exact contents. No implicit resume from a
  // premerged DAG or a witness with a matching score.
  bool save(const char* new_path, error&, const char* source_path = nullptr) const noexcept;

 private:
  friend class plateau::plateau_owner;
  memory_budget& memory_;
  uint64_t limit_{};
  joint_trace_report stats_{};
  joint_trace_record records_[capacity]{};
  bool take(uint64_t) noexcept;
  void open(object_handle, const graph&) noexcept;
  void advance(object_handle, const graph&, const dag_fitch_chart_extension_view&) noexcept;
  void stage_tree(joint_trace_record&, object_handle, const graph&, const graph&,
                  const dag_fitch_chart_extension_view*, joint_trace_kind) noexcept;
  void stage_chart(joint_trace_record&, workspace&, native_chart_session_handle,
                   object_handle, ogi::stop_token) noexcept;
  bool collect(joint_trace_record&, const graph&, const uint64_t* edges, size_t count) noexcept;
  uint64_t commit(joint_trace_record&, bool changed) noexcept;
};

} // namespace matsen::larch3
