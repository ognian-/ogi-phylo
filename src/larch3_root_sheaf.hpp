#pragma once

#include "larch3_root_rights.hpp"

namespace matsen::larch3::root_detail {
// One bounded panel per endpoint of the temporal edge. A successful solve
// advances history even on an intentional hold. A selected tree must pass
// verification and publication first. Writer admission remains separate.
struct sheaf_bank {
  struct contact {
    lineage_id key{};
    uint64_t first_tick{}, seen{}, partners{}, positive{}, negative{};
    bool ambiguous{};
  };
  struct quote { uint64_t own{}, other{}, both{none}; };
  struct panel {
    uint64_t baseline{};
    buffer<contact> contacts;
    buffer<quote> cells; // Directed, row-major. Missing cells have both == none.
    explicit panel(memory_budget& m, bool scratch = false) noexcept
        : contacts{m, scratch}, cells{m, scratch} {}
  };

  memory_budget& memory;
  panel previous{memory}, pending{memory};
  bool deferred{}, ready{};
  explicit sheaf_bank(memory_budget& m) noexcept : memory{m} {}
  sheaf_bank(const sheaf_bank&) = delete;
  sheaf_bank& operator=(const sheaf_bank&) = delete;

  void begin() noexcept {
    pending = panel{memory};
    ready = false;
    deferred = true;
  }
  void finish(bool success) noexcept {
    if (success && ready) previous = static_cast<panel&&>(pending);
    pending = panel{memory};
    ready = deferred = false;
  }
};
} // namespace matsen::larch3::root_detail
