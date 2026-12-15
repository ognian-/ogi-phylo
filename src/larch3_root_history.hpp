#pragma once

#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3::root_detail {
struct lineage_id { uint64_t hi{}, lo{}; };
struct history_read {
  uint64_t seen{}, age{}, enabled{}, displaced{}, attempts{}, adoptions{};
};
struct history_stats { uint64_t matched{}, changed{}, present{}, expired{}, size{}; };

// Advisory, single-writer memory. Neither the keys nor the effects authorize
// a production, a numerical profile cache hit or a topology bound.
struct history_bank {
  struct record {
    lineage_id id{};
    history_read data{};
    uint64_t measured{}, last{}, positive{}, negative{}, partners{};
    bool present{};
  };

  memory_budget& memory;
  const uint64_t capacity;
  buffer<record> records{memory}, pending{memory};
  uint64_t generation{}, tick{}, next_tick{};
  bool deferred{}, ready{};

  explicit history_bank(memory_budget& m, uint64_t limit = 32768) noexcept
      : memory{m}, capacity{limit < 65536 ? limit : 65536} {}
  history_bank(const history_bank&) = delete;
  history_bank& operator=(const history_bank&) = delete;

  // The solve may still fail during trace output or whole-tree verification.
  void begin() noexcept {
    pending = buffer<record>{memory};
    ready = false;
    deferred = true;
  }
  void finish(bool success) noexcept {
    if (success && ready) {
      records = static_cast<buffer<record>&&>(pending);
      ++generation;
      tick = next_tick;
    }
    pending = buffer<record>{memory};
    ready = deferred = false;
  }
};
} // namespace matsen::larch3::root_detail
