#pragma once

#include "larch3_root_history.hpp"

namespace matsen::larch3::root_detail {
using plateau_detail::none;

struct right {
  uint64_t mark{}, row{none}, cost{none}, single{};
  uint64_t pair_sum{}, pair_best{}, pair_count{};
  uint64_t triple_sum{}, triple_best{}, triple_count{};
  uint64_t partner{none}, other{none};
  lineage_id key{};
  uint64_t features[28]{};
  int64_t value{}, temporal{};
};
struct relation { uint64_t a{}, b{}, ca{}, cb{}, cab{}; };
enum class retain_order { direct, random, pair, triple, temporal, predictive };
struct retention_stats {
  uint64_t panel{}, eligible{}, mark{none}, rank{none}, forced_cost{none}, unmarked{none};
  uint64_t panel_work{}, price_work{}, transport_work{}, selection_work{}, layout_work{};
  lineage_id key{};
  bool skipped{};
};
struct sheaf_bank;
} // namespace matsen::larch3::root_detail
