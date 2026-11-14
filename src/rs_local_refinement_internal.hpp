#pragma once
#include <ogi_phylo/rs_local_refinement.hpp>
#include <ogi_phylo/rs_local_prepared_refinement.hpp>
#include <ogi_phylo/rs_local_ordinary_enrichment.hpp>
#include "rs_local_contributor_epoch.hpp"
#include "rs_local_contributor_search.hpp"

namespace ogi_phylo::rs_local_contributor_detail {
struct query_state;
inline constexpr uint64_t refinement_legacy_terminal_cells=58,refinement_legacy_fixed_cells=84;
inline constexpr uint64_t refinement_terminal_cells=74,refinement_fixed_cells=101;
struct refinement_state {
  bool trials_known{true},fork_present{},bound{};
  uint64_t acquisition_trials{};
  uint64_t legacy_attempts{};
  rs_local_fork_record fork{};rs_local_refinement_limits policy{};
  rs_local_refinement_summary summary{};
  rs_local_prepared_summary prepared{};
  rs_local_continuation_record continuation{};
  rs_local_enrichment_summary enrichment{};
  terminal_bank terminals{};
  buffer<uint64_t> members,seed_key,endpoint_key;
  buffer<rs_conditional_chart_choice> seed_word,endpoint_word;
  explicit refinement_state(memory_budget& m) noexcept
    :members{m,true},seed_key{m,true},endpoint_key{m,true},seed_word{m,true},endpoint_word{m,true}{}
};
bool validate_refinement(const refinement_state&,const values&,const epoch&,const query_state&,
    uint64_t total,uint64_t ua,memory_budget&,rs_context_limits,metrics&,error&) noexcept;
bool refinement_payload(codec,refinement_state&,const values&,const epoch&,const query_state&,
    uint64_t total,uint64_t ua,memory_budget&,rs_context_limits,metrics&,error&) noexcept;
// The same ordered linear expansion is used by current seed/restore checks.
// EXPECTED empty produces a key. Otherwise compare GLOBAL logical leaf values
// directly in O(1); the decoder proves complete unique member coverage.
bool refinement_word_key(const values&,uint64_t,ogi::span<const rs_conditional_chart_choice>,
    ogi::span<const uint64_t> members,ogi::span<const uint64_t> expected,
    buffer<uint64_t>* key,memory_budget&,rs_context_limits,metrics&,error&) noexcept;
} // namespace ogi_phylo::rs_local_contributor_detail
