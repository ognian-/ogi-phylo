#pragma once

#include <larch3/site_guidance.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
struct plateau_handoff;

// Mirrors best_checked after publication, including bounded runs. The exact
// flag describes the terminal owner chart, which may have a different score.
struct plateau_outcome {
  char witness[4096]{};
  ogi::uint64_t total{}, ua{}, generation{};
  bool checked{}, exact{}, qualified{};
  const char* stop{};
  bool resource_stop{}; // Exit 2 solely due to a resource limit, without a checked witness.
};

struct plateau_options {
  const char* source{};
  const char* out{};
  unsigned cpus[4]{};
  bool explicit_cpu_list{};
  ogi::uint64_t memory_mib{16384};
  ogi::uint64_t seed{799403361};
  ogi::uint64_t spr_seconds{900};
  ogi::uint64_t seconds{2400};
  bool disable_affinity{};
  ogi::uint64_t threads{}; // Zero uses the available CPU count.
  // Experimental producers, ordering and chart representation are independent.
  bool repair{}, wide_releases{}, chain_releases{}, paid_first{}, sparse_chart{};
  bool paired_seeds{}; // Match regional attempts across different job menus.
  bool repair_portfolio{}; // Check compatible proposals together.
  ogi::uint64_t repair_loss_rows{1};
  bool path_releases{}; // Indexed 3–6 edge paths, requires repair.
  ogi::uint64_t path_work{500'000'000}; // Includes the four-fifths repair allowance.
  bool adaptive_chart{}; // Owner and regional charts choose independently, excludes sparse_chart.
  // Named-clade exchanges use bounded checked SPR and enrichment history.
  // A zero spr_seconds budget explicitly hands off the exact founder.
  bool clade_exchange{}, exchange_source{};
  static constexpr unsigned donor_capacity=6;
  unsigned donor_count{};
  const char* donors[donor_capacity]{}; // Optional TREE or DAG paths borrowed for this call.
  matsen::site_guidance guide{}; // Borrowed for this call. Used for proposal ordering only.
  plateau_outcome* outcome{}; // Failure clears the receipt except for resource_stop.
  plateau_handoff* handoff{}; // Optional controller-owned budget for interleaved reconnection.
};

// Argument validation. The output path must be valid UTF-8 for the JSON receipt.
// CPU availability and filesystem checks happen at invocation.
const char* plateau_options_error(const plateau_options&) noexcept;

// 0 confirms a flat completed enrichment menu and a checked exact publication.
// 3 preserves a checked bounded witness, 2 reports an invalid or failed run.
// The invocation owns its workspace and requires a new output directory.
int optimize_plateau(const plateau_options&,ogi::io::byte_sink progress,ogi::io::byte_sink diagnostics) noexcept;
int optimize_plateau(const plateau_options&) noexcept;

} // namespace matsen::larch3
