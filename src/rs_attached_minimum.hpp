#pragma once
#include <ogi/type_traits.hpp>

namespace ogi_phylo {
struct error;
namespace rs_envelope_detail {struct message;}
namespace rs_context_detail {struct message;}
namespace rs_joint_detail {
// Exact minimum of ATTACHED unit-edge responses m+[state outside mask].
// Only masks at the minimum baseline are united. This relaxed response is not
// a child choice, raw inside row, observed mask or witness. Callers own the
// complete input traversal, work/cancellation admission and parent-state joins.
class attached_minimum {
  ogi::uint64_t minimum_{};
  ogi::uint8_t states_{};
 public:
  // Every input must be added, even after baseline0 or mask15. Validate its
  // entire four-state finite response before changing this scalar state.
  // On failure the accumulator is unchanged; callers must propagate failure.
  bool add(const rs_envelope_detail::message&,error&,ogi::uint64_t class_id) noexcept;
  // Empty fails without changing the output. Successful calls preserve error.
  bool finish(rs_envelope_detail::message&,error&,ogi::uint64_t class_id) const noexcept;
};

enum class attached_pair_status : ogi::uint8_t { matched, invalid_response, overflow };
struct attached_pair_result {
  attached_pair_status status{attached_pair_status::invalid_response};
  ogi::uint8_t failure_state{};
  ogi::uint64_t minimum{};
  ogi::uint8_t states{};
};
// Pure two-response sum followed by attachment. All four raw state sums must
// be finite, including losing states. Failure identifies the first logical
// state; success uses state4 and returns its minimum and minimizing mask.
// Callers retain ordered work gates and diagnostic publication. Values may
// come from aliased inputs; no source storage is mutated or retained.
attached_pair_result combine_two_attached(rs_context_detail::message,
    rs_context_detail::message) noexcept;

enum class attached_triple_status : ogi::uint8_t { matched, invalid_response, overflow };
struct attached_triple_result {
  attached_triple_status status{attached_triple_status::invalid_response};
  ogi::uint8_t failure_state{};
  ogi::uint64_t minimum{};
};
// Pure three-response join. Failure identifies the first logical state whose
// legacy evaluation fails; success uses state4. Callers retain their work gates
// and diagnostic publication. Values may come from aliased inputs; no source
// storage is mutated or retained.
attached_triple_result minimum_three_attached(rs_context_detail::message,
    rs_context_detail::message,rs_context_detail::message) noexcept;

enum class packed_response_match : ogi::uint8_t { invalid_cached_response, different, matched };
// Compare the exact compact response without expanding it to a message.
// Cached-mask validity precedes current-side guards. Wide current minima and
// invalid masks cannot be packed, even when truncation would appear to match.
inline packed_response_match compare_packed_response(ogi::uint64_t packed,
    ogi::uint64_t current_minimum,ogi::uint8_t current_states) noexcept {
  if(!(packed&15))return packed_response_match::invalid_cached_response;
  if(current_minimum>(__UINT64_MAX__>>4)||!current_states||current_states>15)
    return packed_response_match::different;
  return packed==((current_minimum<<4)|ogi::uint64_t(current_states))?
    packed_response_match::matched:packed_response_match::different;
}
} // namespace rs_joint_detail
} // namespace ogi_phylo
