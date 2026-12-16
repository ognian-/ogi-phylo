#pragma once

#include "larch3_joint_portfolio.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3::portfolio {

// Paths borrow the menu's private byte buffer. Only a selected live action
// can cause a path to be opened. Replay observations are advice throughout.
struct menu {
  buffer<char> text;
  buffer<model> forecast;
  bool annotated{};
  struct action {
    const char* paths[8]{};
    size_t count{};
    bool sense_slot{}, proof{};
    trajectory response{};
  } actions[64]{};

  explicit menu(memory_budget& m) noexcept : text{m,true}, forecast{m,true} {}
  bool load(const char* path, const char* feedback, memory_budget&, error&) noexcept;
  bool trace(ogi::io::byte_sink, const state&, decision) const noexcept;
};

} // namespace matsen::larch3::portfolio
