#pragma once

#include "larch3_joint_profile.hpp"

namespace ogi::io { class json_writer; }

namespace matsen::larch3::routing {

// The order is part of the p1 model format. The six regression targets
// are signed utilities net of measured work, all on one common scale.
enum class arm { base, expand, wide, retain, uphill, exchange, automatic, rank, abstain,
                 wait_wide, wait_exchange, discover, off };
inline constexpr size_t arms = 6, dimensions = 12, rank_features = 48;
inline constexpr size_t schedules = 5;
inline constexpr arm rank_order[schedules]{arm::wide, arm::exchange, arm::abstain,
                                           arm::wait_wide, arm::wait_exchange};
inline constexpr bool deferred(arm a) noexcept {
  return a == arm::wait_wide || a == arm::wait_exchange;
}
inline constexpr arm continuation(arm a) noexcept {
  return a == arm::wait_wide ? arm::wide : a == arm::wait_exchange ? arm::exchange : a;
}
template<size_t N> struct predictor {
  uint64_t cost{};
  int64_t coefficients[N+1]{};
};
struct menu {
  arm policy{arm::off};
  predictor<dimensions> models[arms]{};
  predictor<rank_features> ranks[schedules]{};
  predictor<dimensions> cheap[schedules]{};
  size_t rank_rows{3}; // r1 uses the first three schedules. r2 uses all five.
  int64_t threshold{};
  uint64_t rank_work{}, panel{8}, margin{};
  bool interaction{};
  const char* token{};
  const char* gate{};
  uint64_t budget{};
};
struct gate_decision {
  int64_t scores[schedules]{}, threshold{};
  uint64_t available{}, estimate{}, gap{};
  arm choice{arm::abstain};
};
struct decision {
  uint64_t features[dimensions]{}, work{}, estimate{};
  arm choice{arm::off};
  const char* reason{"work_cap"};
  bool contested{}, gated{}, buy{};
  gate_decision gate{};
};
const char* name(arm) noexcept;
void gate_fields(ogi::io::json_writer&, const decision&) noexcept;
bool parse(menu&, const char*) noexcept;
bool decide(const menu&, const joint_profile&, const joint_profile* const*, size_t,
            uint64_t nodes, uint64_t edges, uint64_t gap, uint64_t left,
            uint64_t deadline, bool can_retain, bool previous, arm schedule,
            uint64_t previous_cost, bool stalled, decision&, error&) noexcept;
} // namespace matsen::larch3::routing
