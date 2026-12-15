#pragma once

#include "larch3_plateau_pairs.hpp"
#include "larch3_root_rank_cost.hpp"

namespace matsen::larch3::root_detail {
using plateau_detail::none;

// A diagnostic of optional chart replies, with costs including the UA.
// Root reply counts refer to surviving rows, not distinct named trees.
struct rank_summary {
  const char* stop{"unused"};
  bool complete{};
  uint64_t baseline{none}, incumbent{none}, cheapest{none}, root_replies{}, root_width{};
  uint64_t at_baseline{}, at_incumbent{}, at_cheapest{};       // At or below.
  uint64_t near_baseline{}, near_incumbent{}, near_cheapest{}; // At or below +1.
  uint64_t root_gain{}, single_gain{}, singles{}, strict{}, joint_only{};
  uint64_t hub{none}, hub_cost{none}, votes{}, vote_gain{}, count{};
  uint64_t lift{}, complements{};
  uint64_t ids[12]{}, gains[12]{};
  int64_t matrix[12][12]{};
  uint64_t picks[3]{}, predicted[3]{}, chosen{};
  uint64_t rank{}, positive{}, negative{}, modular{}, distinct{}, mass{};
  uint64_t participation_ppm{}, stable_ppm{}, largest_ppm{};
  uint64_t products{}, rows{}, width{}, active{}, reused{};
  uint64_t structure_work{}, collect_work{}, index_work{}, chart_work{}, matrix_work{}, spectrum_work{}, work{};
  rank_cost cost{};
};

bool rank_spectrum(problem&, rank_summary&) noexcept;
// Select the interaction hub and its positive voters without expanding it.
bool rank_nominate(problem&, size_t panel, rank_summary&) noexcept;
// The optional expansion is temporary. Its response IDs never escape.
bool rank_probe(problem&, size_t panel, rank_summary&, bool interaction = false) noexcept;
} // namespace matsen::larch3::root_detail
