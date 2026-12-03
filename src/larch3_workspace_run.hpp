#pragma once

#include <larch3/larch3_workspace.hpp>
#include <larch3/anchored_retained_session.hpp>

namespace matsen::larch3 {
struct workspace::run_owner {
  memory_budget controller;
  anchored_retained_session session;
  char name[64]{};
  object_handle source{};
  uint64_t waves{}, trials{}, reservation{};
  run_phase phase{run_phase::ready};
  errc problem{errc::none};
  uint64_t problem_offset{};
  explicit run_owner(uint64_t bytes) noexcept : controller{bytes} {}
};
} // namespace matsen::larch3
