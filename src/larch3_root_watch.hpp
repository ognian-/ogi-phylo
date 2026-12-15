#pragma once

#include "larch3_root_rank.hpp"

namespace matsen::larch3::root_detail {
// Fingerprints are advisory within a single checked observation basis.
// A local mark is valid only in the chart that supplied it.
enum class watch_status : uint8_t { absent, missing, present, ambiguous };
struct watch_contact {
  uint64_t hi{}, lo{}, mark{none}, single_gain{none}, conditional_gain{none};
  watch_status status{watch_status::absent};
};

// Fixed initial panel. Slot zero is the hub, followed by its voters in
// initial order. A successful no-hub pilot fixes an empty panel.
struct watch_bank {
  bool initialized{};
  uint64_t count{};
  watch_contact contacts[13]{};
};
struct watch_stats {
  bool complete{}, initial{};
  uint64_t work{}, baseline{none}, count{}, present{}, missing{}, absent{}, ambiguous{};
  uint64_t changed_single{}, changed_conditional{};
  watch_contact contacts[13]{};
};

bool watch(problem&, const rank_summary&, watch_bank&, watch_stats&) noexcept;
void watch_fields(ogi::io::json_writer&, const watch_stats&) noexcept;
} // namespace matsen::larch3::root_detail
