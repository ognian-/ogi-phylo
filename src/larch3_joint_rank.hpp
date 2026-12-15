#pragma once

#include "larch3_joint_route.hpp"
#include "larch3_root_rank.hpp"
#include "larch3_root_watch.hpp"

namespace matsen::larch3::routing {
// The pilot borrows one live degree-two chart. If wide wins it resumes
// immediately, before the loader and chart buffers go out of scope.
struct pilot {
  const menu& m;
  decision& d;
  root_detail::rank_summary s{};
  uint64_t allowance{}, work{}, prefix{}, grammar{}, chart{}, marks{}, partitions{}, roots{};
  uint64_t features[rank_features]{};
  int64_t scores[schedules]{};
  bool evaluated{}, resumed{}, reuse{true};
  root_detail::watch_bank* watch{};
  root_detail::watch_stats observed{};
  pilot(const menu&, decision&, uint64_t available) noexcept;
  bool measure(root_detail::problem&) noexcept;
  void failed(const char* stop, uint64_t used) noexcept;
  void fields(ogi::io::json_writer&) const noexcept;
};
} // namespace matsen::larch3::routing
