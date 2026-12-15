#pragma once

#include "larch3_root_screen.hpp"

namespace matsen::larch3::root_detail {
enum class access_mode { observe, new_single, single, pair };
inline constexpr size_t access_panel_limit = 64;

struct access_limits : limits {
  access_mode mode{access_mode::observe};
  bool screen{}, singleton{}, incremental{};
};

struct access_result : result, reuse_stats {
  uint64_t a[3]{none, none, none}, newly{}, selected[2]{none, none};
  uint64_t screen_work{}, identity_work{}, quote_work{}, publication_work{};
  bool complete{};
};

// Retain only the last successful observation on one checked basis. The
// named fingerprints guide eligibility but never authorize a derivation.
struct access_bank {
  struct entry { lineage_id id{}; uint64_t index{}; };
  struct tracked { lineage_id id{}; bool ambiguous{}; };
  memory_budget& memory;
  buffer<entry> edges{memory}, roots{memory};
  buffer<tracked> contacts{memory};
  screen_bank cache{memory};
  bool valid{};

  explicit access_bank(memory_budget& m) noexcept : memory{m} {}
  void invalidate() noexcept {
    valid = false;
    cache = screen_bank{memory};
    edges.clear();
    roots.clear();
    contacts.clear();
  }
};

const char* access_name(access_mode) noexcept;
// A true result with verified=false reports an observation or no strict gain.
// A failed observation invalidates the transition to the following stage.
bool access(const char* const* paths, size_t count, const char* output, const char* trace,
            const access_limits&, access_bank&, access_result&, error&) noexcept;

// Shared grammar, identity, and checked row extraction for the access pass.
bool build_root_grammar(problem&, const char* const*, size_t) noexcept;
bool lineage(problem&, buffer<lineage_id>* rules) noexcept;
bool access_layout(problem&, uint64_t id, buffer<plateau_detail::layout_node>&,
                   buffer<uint64_t>&) noexcept;
} // namespace matsen::larch3::root_detail
