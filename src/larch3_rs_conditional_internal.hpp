#pragma once
#include <ogi_phylo/larch3_workspace.hpp>
#include "rs_conditional_chart_internal.hpp"

// One synchronous compiled bridge. These IDs borrow the exact live BANK;
// only logical member lists and scalar policy are encoded in an archive.
namespace ogi_phylo::larch3::detail {
struct conditional_bank_binding {
  rs_part_family_limits limits{};
  rs_part_bank_mode mode{rs_part_bank_mode::strict};
  uint64_t version{},donors{},controller_limit{},anchor{},children[2]{};
  uint64_t primary_options[2]{},primary_derivations{};
};
}
namespace ogi_phylo::larch3 {
struct workspace::rs_conditional_chart_builder_owner {
  char name[64]{};rs_part_bank_handle bank{};rs_budget_holder* domain{};
  rs_chart_band band{};rs_part_family_limits limits{};
  rs_conditional_chart_builder value;
  rs_conditional_accumulation_state accumulation{};
};
}
