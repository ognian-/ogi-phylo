#pragma once

#include <stdint.h>

namespace matsen::larch3 {
// These are producer schedules, never new axioms or receipt types.
enum class lower_method : uint8_t { ordinary, witness_blocks, support_blocks, cover, complement };

inline const char* lower_method_name(lower_method method) noexcept {
  switch (method) {
    case lower_method::ordinary: return "ordinary";
    case lower_method::witness_blocks: return "witness_blocks";
    case lower_method::support_blocks: return "support_blocks";
    case lower_method::cover: return "cover";
    case lower_method::complement: return "complement";
  }
  return "unknown";
}

struct lower_probe {
  lower_method method{lower_method::ordinary};
  uint64_t selection{}, distance{}, selection_ns{};
};

struct lower_feedback {
  uint64_t leaves{}, blocks{}, shortlist{}, width{}, intake{};
  bool cover_won{};
};
} // namespace matsen::larch3
