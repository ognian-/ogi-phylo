#pragma once

#include "larch3_plateau_pairs.hpp"

namespace ogi::io { class json_writer; }

namespace matsen::larch3::root_detail {
using plateau_detail::none;

enum class uphill_order { sum, dedup, greedy, residual, shuffle, best, conditional };
struct uphill_limits {
  uint64_t debit{}, trials{3};
  uphill_order order{uphill_order::dedup};
  bool close{};
};

struct uphill_closure {
  const char* stop{"unused"};
  bool enabled{}, attempted{}, complete{}, selected{};
  uint64_t hub{none}, votes{}, anchors[3]{none,none,none};
  uint64_t row{none}, marks[4]{none,none,none,none}, total{none}, ua{none}, savings{};
  uint64_t reserve{}, work{}, index_work{}, chart_work{}, layout_work{}, products{}, rows{}, width{};
};

struct uphill_stats {
  uphill_order order{uphill_order::dedup};
  uint64_t eligible{}, active{}, pairs{}, triples{}, contexts{}, covered{};
  uint64_t count{}, anchors[8]{}, masses[8]{};
  uint64_t conditional_hub{none}, conditional_votes{}, predicted[3]{};
  uint64_t anchor{none}, marks[3]{none,none,none}, debit{none}, row{none}, cost{none}, gain{none};
  uint64_t probe_work{}, rank_work{}, layout_work{};
  bool selected{}, fallback{};
  uphill_closure closure{};
};

struct problem;
struct expansion;
// Call after exact-use charting and price_rights(). Only a full, improving
// pair or triple can produce a layout. An uphill singleton is never emitted.
bool uphill(problem&, buffer<plateau_detail::layout_node>&, buffer<uint64_t>&) noexcept;
bool uphill_layout(problem&, const uphill_stats&, buffer<plateau_detail::layout_node>&,
                   buffer<uint64_t>&) noexcept;
bool uphill_closure_layout(problem&, const expansion&, uphill_closure&,
                           buffer<plateau_detail::layout_node>&, buffer<uint64_t>&) noexcept;
void uphill_fields(ogi::io::json_writer&, const uphill_stats&) noexcept;
const char* uphill_name(uphill_order) noexcept;
} // namespace matsen::larch3::root_detail
