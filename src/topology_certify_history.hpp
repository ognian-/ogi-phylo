#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/string_view.hpp>

namespace matsen {
struct hybrid_bank;
struct hybrid_repack;
namespace larch3::topology_receipt_detail {

struct verified_opening;
struct wide_recipe;
struct dependency_transfer;
struct completion_stats;

struct history_part {
  const verified_opening& opening;
  const wide_recipe& rows;
  const hybrid_bank& bank;
};

struct history_report {
  uint64_t frames{}, bytes{}, work{};
  char sha256[65]{};
};

// Diagnostic only. There is deliberately no restore API for this file.
// start() snapshots both banks before any transfer or warm-start changes.
// record() follows each completed solve and distribution of exact masses.
// The caller keeps each partition fixed and only appends rows between fits.
class refit_history {
  memory_budget& memory;
  struct extent {
    size_t primitives{}, cuts{}, columns{};
  } seen[2]{};
  history_report report{};
  bool joint{}, importing{}, transferred{}, active{};
  char target[4096]{}, temporary[4096]{};
  buffer<uint8_t> scratch{memory, true};
  ogi::io::prepared_output file;

  bool settle(bool ok, uint64_t before, topology_bound_meter&, error&) noexcept;

 public:
  explicit refit_history(memory_budget& m) noexcept : memory{m} {}
  bool start(const char* root, ogi::string_view mode, history_part a, const history_part* b,
             topology_bound_meter&, error&) noexcept;
  bool transfer(const dependency_transfer&, topology_bound_meter&, error&) noexcept;
  bool record(history_part a, const history_part* b, const hybrid_repack&, const completion_stats&,
              topology_bound_meter&, error&) noexcept;
  bool finish(history_report&, topology_bound_meter&, error&) noexcept;
};

} // namespace larch3::topology_receipt_detail
} // namespace matsen
