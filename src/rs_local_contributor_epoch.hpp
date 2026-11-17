#pragma once
#include "rs_local_contributor_internal.hpp"
#include "rs_local_session_internal.hpp"
#include <ogi_phylo/rs_locus_trajectory.hpp>
#include <ogi_phylo/rs_locus_round.hpp>

namespace ogi_phylo::rs_local_contributor_detail {
enum class work_role : uint8_t { acquisition,persistence };
bool valid_epoch_policy(const rs_locus_trajectory_limits&,error&) noexcept;
struct work_allowance {uint64_t limit{},spent{};};
struct epoch_row {
  range members{},changed_parts{};
  uint64_t initial_rng{},next_rng{},moves{},starts{},new_contexts{};
  bool adopted{},outside_changed{};
};
// Only completed-boundary selection/history and cumulative native allowances.
// Historical C335 loci remain external diagnostics and never bias selection.
// Whole authority stays with the enclosing freshly verified current carrier.
struct epoch {
  memory_budget& memory;
  rs_locus_trajectory_limits policy{};
  work_allowance acquisition{},persistence{};
  uint64_t original_leaves{},initial_rng{},next_rng{},moves{},starts{},adoptions{};
  buffer<epoch_row> rows;
  buffer<uint64_t> history_members,part_members,changed_parts;
  buffer<range> part_keys;
  buffer<uint8_t> part_roles;
  session_cursor session;
  explicit epoch(memory_budget& m) noexcept
    :memory{m},rows{m,true},history_members{m,true},part_members{m,true},
     changed_parts{m,true},part_keys{m,true},part_roles{m,true},session{m}{}
  epoch(const epoch&)=delete;epoch& operator=(const epoch&)=delete;
  uint64_t remaining(work_role,uint64_t operation_limit) const noexcept;
  bool absorb(work_role,uint64_t,error&) noexcept;
  // Explicit initial spent values include import/conversion already performed.
  // No invocation default grants fresh W/P, and restore never calls begin().
  bool begin(const values&,uint64_t seed,rs_locus_trajectory_limits,
      work_allowance W,work_allowance P,rs_context_limits,metrics&,error&) noexcept;
  bool history(rs_locus_member_view (&)[16],size_t&,error&) const noexcept;
  // Caller stages this private owner with its language/current-carrier pair.
  // Valid no-change/outside completions still commit this row/RNG/history.
  bool append(ogi::span<const uint64_t> selection,
      ogi::span<const rs_locus_member_view> changed_part_members,uint64_t next_rng,
      uint64_t scored_moves,uint64_t genuine_starts,uint64_t new_contexts,
      bool adopted,bool outside_changed,rs_context_limits,metrics&,error&) noexcept;
};
bool copy_epoch(epoch&,const epoch&,rs_context_limits,metrics&,error&) noexcept;
bool validate_epoch(const epoch&,uint64_t original_leaves,rs_context_limits,metrics&,error&) noexcept;
// Cross-binds separately validated completed-boundary values/history. Current
// PLAN ports must be an exact ordered surviving subset of the initial member
// keys with their literal initial roles. Only optional keys may disappear.
// The enclosing carrier/snapshot still binds original observations.
bool validate_epoch_model(const values&,const epoch&,rs_context_limits,metrics&,error&) noexcept;
// Separate additive section, under the same fixed-u64 codec contract. Exact
// original data identity and fresh whole verification remain outer obligations.
bool epoch_payload(codec,epoch&,uint64_t original_leaves,rs_context_limits,metrics&,error&,
                   bool with_session=false) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
