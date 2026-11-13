#pragma once
#include <ogi_phylo/rs_local_scaffold.hpp>
#include "rs_context_internal.hpp"
#include "rs_local_endpoint_context_internal.hpp"
#include "rs_local_contributor_internal.hpp"

namespace ogi_phylo::rs_local_scaffold_detail {
inline constexpr uint64_t none=__UINT64_MAX__;
// Exact binary atom-root raw conditional costs minus their minimum. A binary
// internal root differs by at most two; a terminal may exclude states (255).
// Each state is retained separately; this is not a selected-state mask.
struct atom_response {uint64_t baseline{};uint8_t cost[4]{};};
struct node {uint64_t atom{none},parent{none},left{none},right{none};};
struct edge {uint64_t child{},swap{};};
struct score {uint64_t total{},ua{};};
} // namespace ogi_phylo::rs_local_scaffold_detail
