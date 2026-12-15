#pragma once

#include "larch3_plateau_pairs.hpp"

namespace ogi::io { class json_writer; }

namespace matsen::larch3::root_detail {
using plateau_detail::none;

enum class neutral_mode { off, slots, random, positive, parent, context };
struct neutral_limits {
  neutral_mode mode{neutral_mode::off};
  uint64_t panel{8}, triples{4};
  bool rotate{};
};

struct neutral_stats {
  neutral_mode mode{neutral_mode::off};
  const char* stop{"unused"};
  const char* winner{"base"};
  bool complete{}, truncated{};
  uint64_t hub{none}, hub_cost{none}, votes{}, lift{};
  uint64_t positive{}, zero{}, panel[12]{}, panel_total{none};
  uint64_t base_total{none}, total{none}, marks[4]{none,none,none,none};
  uint64_t triple{none}, scanned{}, count{}, trials[64][4]{};
  uint64_t work{}, reserve{}, selection_work{}, panel_work{}, triple_work{};
  uint64_t products{}, rows{}, width{};
  // The fallback price and the conditional screen are included in panel
  // and selection work respectively. The screen never publishes a tree.
  uint64_t fallback[12]{}, fallback_count{}, fallback_total{none}, fallback_work{};
  uint64_t context_work{}, local{}, checks{}, distinct{}, arrow_count{}, arrows[32][5]{};
  uint64_t target_count{}, targets[24]{};
};

struct problem;
bool neutral_search(problem&, buffer<plateau_detail::layout_node>&, buffer<uint64_t>&) noexcept;
const char* neutral_name(neutral_mode) noexcept;
uint64_t neutral_trace_work(const neutral_stats&) noexcept;
void neutral_fields(ogi::io::json_writer&, const neutral_stats&) noexcept;
} // namespace matsen::larch3::root_detail
