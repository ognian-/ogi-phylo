#pragma once

#include <larch3/fitch.hpp>
#include <larch3/site_guidance.hpp>

namespace matsen::plateau_detail {

inline constexpr uint64_t none = __UINT64_MAX__;

struct meter {
  uint64_t limit{}, spent{}, deadline{}, started{};
  const char* stop{};
  error& problem;
  ogi::stop_token cancellation{};
  uint64_t next_check{};
  // Suspend before the first charge crossing the frontier. Resume on the
  // same stack with all profiles and enumeration cursors still live.
  uint64_t frontier{};
  void* checkpoint{};
  bool (*release)(void*, meter&) noexcept{};
  bool take(uint64_t amount = 1) noexcept;
};

struct row_span { size_t begin{}, count{}; };
struct mask_entry { int32_t site{}; uint8_t mask{}; };
struct original_count { int32_t site{}; uint64_t cost{}; };

// Read-only preorder and sparse absolute tip observations of an ordinary TREE.
// Sites use original one-based reference coordinates throughout.
struct tree {
  memory_budget& memory;
  const graph* input{};
  uint64_t ua{}, root{}, total{}, actual_ua{}, named_observations{}, tree_events{}, tip_cells{};
  buffer<uint64_t> order, parents;
  buffer<row_span> leaf_rows;
  buffer<mask_entry> leaf_masks;
  buffer<original_count> original_costs;
  explicit tree(memory_budget& m) noexcept
      : memory{m}, order{m, true}, parents{m, true}, leaf_rows{m, true}, leaf_masks{m, true}, original_costs{m, true} {}
  bool initialize(const graph&, meter&) noexcept;
  uint8_t reference(int32_t site) const noexcept;
  uint64_t degree(uint64_t node) const noexcept;
  uint64_t child(uint64_t node, size_t index) const noexcept;
};

struct layout_node { uint64_t atom{none}; size_t first{}, count{}; };
struct connector { uint64_t carrier{}, root{}; };

// Expand each replacement connector, retain unchanged atoms and exact named
// leaf observations, then independently assign and verify the resulting TREE.
// Publication validates the connector really partitions the original carrier.
// All input, scratch, staging and output graph providers must differ.
bool publish(const tree&, const buffer<layout_node>&, const buffer<uint64_t>& children,
    const buffer<connector>&, graph& output, const load_options&, memory_budget& scratch,
    memory_budget& staging, fitch_options, meter& publication, uint64_t& total, uint64_t& ua) noexcept;

struct pair_policy {
  bool deep{true};
  int rung{-1}; // Zero-based. -1 runs the full selected menu.
  uint64_t search_work{}, publication_work{}, deadline_ns{};
  // Optional comparison arms. Wide is a separate two-release pass on
  // debits 9..20. Chains further restricts it to nested releases and at
  // most four potential pair rows. A repair-only job has its own meter.
  bool replacement{}, wide{}, chains{}, repair_only{};
  uint64_t repair_limit{20'000'000}; // Included in search_work.
  bool portfolio{}; // Combine disjoint strict repairs after a fresh joint quote.
  uint64_t loss_rows{1}; // Resolve each of the top 1..3 weighted losses independently.
  bool skip_tiny{}; // Live repair job paired with a separate exact enumeration job.
  uint64_t path_step{};
  void* sink{};
  bool (*save_step)(void*, const graph&, uint64_t, uint64_t, error&) noexcept{};
  bool paths{}; // Separate indexed 3..6-release repair job, debit <=40, width <=48.
  matsen::site_guidance guide{}; // Ordering only. Zero priority preserves the existing order.
};

struct pair_rung_report {
  uint64_t index{}, width{}, debit{}, pairs_per_region{}, opened_edges{};
  uint64_t inspected{}, eligible_scopes{}, eligible{}, pair_quotes{}, candidate_quotes{}, strict{}, tiny_skipped{};
  uint64_t all_original_scopes_started{}, all_original_scopes_completed{}, all_original_scopes_deferred{};
  uint64_t all_original_scopes_over_policy{}, all_original_shapes{}, all_original_bound_closed{};
  bool allow_zero_debit{}, unbounded_pair_prefix{};
  const char* status{"completed"};
};

struct pair_report {
  const char* stop{"unresolved"};
  bool verified{}, completed_menu{};
  uint64_t total{}, ua{}, work{}, publication_work{};
  uint64_t incumbent{}, original_columns{}, named_observations{}, carrier{}, depth{}, debit{}, active_originals{};
  int32_t first_original{}, second_original{};
  int64_t delta{};
  const char* method{};
  uint64_t repair_scopes{}, repair_quotes{}, repair_seeds{}, repair_strict{}, repair_work{};
  uint64_t repair_restored{}, repair_resolved{}, repair_duplicates{}, repair_seed_pairs{};
  uint64_t repair_open{};
  const char* repair_stop{};
  uint64_t portfolio_members{}, portfolio_work{};
  int64_t portfolio_delta{};
  uint64_t step_work{}, step_gain{}, step_publication{}, step_total{}, step_ua{};
  bool step_saved{}, step_resumed{}, step_reused{};
  uint64_t path_nominated{}, path_seed_rows{}, path_joins{};
  // Inspected openings and compiled seed masks with a positive priority.
  // The first visited opening reports its highest-priority nominating site.
  uint64_t guided_paths{}, guided_seeds{}, first_path_site{};
  size_t depth_count{};
  pair_rung_report depths[4]{};
};

bool produce_pairs(const graph& witness, graph& output, const load_options&, memory_budget& scratch,
    memory_budget& staging, fitch_options, const pair_policy&, pair_report&, error&,
    ogi::stop_token = {}) noexcept;

} // namespace matsen::plateau_detail
