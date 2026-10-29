#pragma once
#include <ogi/type_traits.hpp>

namespace ogi_phylo {
struct error;
namespace rs_envelope_detail {struct message;}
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
} // namespace rs_joint_detail
} // namespace ogi_phylo
