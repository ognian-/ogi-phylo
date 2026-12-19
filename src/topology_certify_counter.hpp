#pragma once

#include "topology_certify_wide_recipe.hpp"
#include "topology_certify_repack.hpp"

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::topology_receipt_detail {

struct wide_job;

struct counter_tokens {
  ogi::string_view text;
  size_t offset{};
  static bool space(char c) noexcept { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
  ogi::string_view next() noexcept {
    while (offset < text.size() && space(text[offset])) ++offset;
    const auto first = offset;
    while (offset < text.size() && !space(text[offset])) ++offset;
    return {text.data() + first, offset - first};
  }
  bool number(uint64_t& v) noexcept { return ogi::parse_decimal_u64(next(), v); }
};

// POINTS1 provides site hints. POINTS2 also specifies occurrences and
// is checked against every active inequality. Neither format grants proof
// credit. "viable" is monotone as the bank grows across repacks.
struct counter_points {
  size_t count{}, sites{}, stride{};
  bool full{};
  uint64_t viable{};
  uint64_t bytes{}, covered{}, hits[64]{};
  buffer<uint32_t> coordinates;
  explicit counter_points(memory_budget& m) noexcept : coordinates{m, true} {}

  bool survivors(const hybrid_bank&, uint64_t& live, topology_bound_meter&, error&) const noexcept;
  bool filter(const hybrid_bank&, wide_job&, bool initial, topology_bound_meter&, error&) noexcept;
#ifdef LARCH3_RESEARCH_CONTROLS
  bool load(const char* path, size_t columns, topology_bound_meter&, error&) noexcept;
#endif
  bool parse(ogi::string_view, size_t columns, topology_bound_meter&, error&) noexcept;
};

#ifdef LARCH3_RESEARCH_CONTROLS
// In standalone mode also import the primitive catalog. Both modes require
// snapshot_counter to compare every byte with the reconstructed matrix.
bool resume_counter(const char*, wide_recipe&, wide_job&, topology_bound_meter&, error&,
                    bool standalone = false) noexcept;
bool snapshot_counter(const hybrid_bank&, const wide_recipe&, wide_job&, topology_bound_meter&, error&) noexcept;

// Evaluate every historical projection against the observations before
// ranking a sparse bundle. Append selected shape recipes to the live bank.
bool import_projections(topology_bound_input, const topology_structure_bank&, const topology_weighted_bank&,
                        const hybrid_bank&, const counter_points&, wide_recipe&, wide_job&,
                        memory_budget&, topology_bound_meter&, error&) noexcept;
#endif

// Propose shared shapes, incompatible pairs and triangle cuts. Original
// shape ordinals in [0,built) agree with the checked bank. Caller shifts
// existing cut selections by the number of new primitives on success.
bool separate_counter(topology_bound_input, const hybrid_bank&, size_t built, const hybrid_repack&,
                      counter_points&, wide_recipe&, wide_job&, uint64_t pass,
                      memory_budget&, topology_bound_meter&, error&) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
