#pragma once

#include "larch3_joint_profile.hpp"

namespace matsen::larch3::routing {

// The order is part of the p1 model format. The six regression targets
// are signed utilities net of measured work, all on one common scale.
enum class arm { base, expand, wide, retain, uphill, exchange, automatic, rank, abstain, off };
inline constexpr size_t arms = 6, dimensions = 12, rank_features = 48;
template<size_t N> struct predictor {
  uint64_t cost{};
  int64_t coefficients[N+1]{};
};
struct menu {
  arm policy{arm::off};
  predictor<dimensions> models[arms]{};
  predictor<rank_features> ranks[3]{}; // wide, exchange, abstain
  uint64_t rank_work{}, panel{8}, margin{};
  bool interaction{};
  const char* token{};
  uint64_t budget{};
};
struct decision {
  uint64_t features[dimensions]{}, work{}, estimate{};
  arm choice{arm::off};
  const char* reason{"work_cap"};
  bool contested{};
};
const char* name(arm) noexcept;
bool parse(menu&, const char*) noexcept;
bool decide(const menu&, const joint_profile&, const joint_profile* const*, size_t,
            uint64_t nodes, uint64_t edges, uint64_t gap, uint64_t left,
            uint64_t deadline, bool can_retain, bool previous, arm schedule,
            uint64_t previous_cost, bool stalled, decision&, error&) noexcept;
} // namespace matsen::larch3::routing
