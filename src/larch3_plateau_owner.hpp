#pragma once

#include <larch3/larch3_workspace.hpp>
#include "larch3_joint_trace.hpp"

namespace matsen::larch3::plateau {

struct plateau_tree {
  object_handle handle{};
  uint64_t total{}, ua{};
};

// Count absolute genome endpoint changes over an owned finalized ordinary tree.
bool plateau_tree_score(const graph&, uint64_t& total, uint64_t& ua, error&) noexcept;

struct plateau_owner_limits {
  uint64_t max_source_nodes{120000}, max_source_edges{240000};
  uint64_t max_snapshot_bytes{uint64_t{128} << 20};
  uint64_t repair_events{131072}, max_repair_slices{512};
  uint64_t membership_work{200000000};
  uint64_t membership_owner_bytes{uint64_t{64} << 20};
  uint64_t membership_query_bytes{uint64_t{128} << 20};
  size_t max_batch{3};
  ogi::stop_token cancellation{};
  joint_trace* trace{};
};

struct plateau_admission {
  bool accepted{}, unchanged{}, pending{}, verified{};
  uint64_t generation{}, nodes{}, edges{}, serialized_bytes{};
  uint64_t added{}, best_total{}, best_ua{}, extension_work{}, membership_work{};
};

// One serial Source and chart. The workspace must outlive the owner. Successful
// open/adopt transfers the Source handle; callers retain offered handle inputs.
// Trees returned by checked_tree/exact_tree remain borrowed until replaced by
// a later admission or materialization, or until this owner is destroyed.
class plateau_owner {
 public:
  plateau_owner(workspace& space, const plateau_owner_limits& limits = {}) noexcept
      :space_{space}, limits_{limits} {}
  ~plateau_owner();
  plateau_owner(const plateau_owner&) = delete;
  plateau_owner& operator=(const plateau_owner&) = delete;

  bool open(object_handle source, error&) noexcept;
  bool settle(uint64_t deadline_ns, error&) noexcept;
  bool exact_tree(plateau_tree&, error&) noexcept;
  bool checked_tree(plateau_tree&) const noexcept;
  bool offer(const object_handle*, size_t count, plateau_admission&, error&) noexcept;
  bool offer(const char* const* paths, size_t count, plateau_admission&, error&) noexcept;
  // An optional actual donor (TREE or DAG) must also embed in the adopted
  // Source. Its handle stays with the caller.
  bool adopt(object_handle prospective, plateau_admission&, error&, object_handle donor = {}) noexcept;
  bool finish(plateau_tree&, error&) noexcept;

  // Session-wide credit remaining before one more atomic offer.
  void restrict_membership(uint64_t left) noexcept {
    if (left < limits_.membership_work) limits_.membership_work = left;
  }
  workspace& space() const noexcept { return space_; }
  object_handle source() const noexcept { return source_; }
  uint64_t generation() const noexcept { return generation_; }
  bool healthy() const noexcept { return healthy_ && session_.owner; }
  bool exact() const noexcept;
  uint64_t exact_total() const noexcept { return exact() ? chart_.family_lower_bound : __UINT64_MAX__; }
  const resident_native_chart_session_report& chart() const noexcept { return chart_; }

 private:
  workspace& space_;
  plateau_owner_limits limits_;
  object_handle source_{};
  native_chart_session_handle session_{};
  resident_native_chart_session_report chart_{};
  plateau_tree witness_{};
  uint64_t generation_{}, upper_{__UINT64_MAX__}, work_slices_{};
  bool healthy_{true}, finished_{};

  bool shape(object_handle, plateau_admission&, error&) const noexcept;
  bool observe(const resident_native_chart_session_report&, error&) noexcept;
  bool can_offer(plateau_admission&, error&) const noexcept;
  bool map(const graph& old, const graph& candidate, uint64_t& work,
           bool& changed, error&, joint_trace_record* = nullptr, object_handle input = {},
           joint_trace_kind = joint_trace_kind::donor) const noexcept;
  bool extend(object_handle, uint64_t checked_upper, plateau_admission&, error&) noexcept;
  bool offer_loaded(const object_handle*, size_t, bool owned,
                    plateau_admission&, error&) noexcept;
  bool materialize(bool finishing, plateau_tree&, error&) noexcept;
};

} // namespace matsen::larch3::plateau
