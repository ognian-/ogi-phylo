#pragma once

#include <ogi_phylo/native_enrichment_round.hpp>
#include <ogi_phylo/native_grammar_price.hpp>
#include <ogi_phylo/larch3_native_dag_chart.hpp>

namespace ogi_phylo::larch3 {
// One joined structural probe. The source handle is observed, never retained.
struct resident_native_grammar_price_report {
  native_grammar_price_limits policy{};
  native_grammar_price_report price{};
  native_dag_chart_budget query{};
  uint32_t source_slot{__UINT32_MAX__};uint64_t source_generation{};
  uint64_t reserved_bytes{},total_ns{};bool attempted{};
};
// Core checkpoint authority and workspace publication authority are separate.
// A native checkpoint can be discarded if either output cannot be staged.
// On PUBLISHED both named graphs own their distinct private providers. The
// ordinary source and optional prior incumbent may retire independently.
struct resident_native_enrichment_report {
  native_enrichment_round_policy policy{};
  native_enrichment_round_report round{};
  native_dag_chart_budget family{},best{};
  uint32_t source_slot{__UINT32_MAX__},incumbent_slot{__UINT32_MAX__};
  uint32_t family_slot{__UINT32_MAX__},best_slot{__UINT32_MAX__};
  uint64_t source_generation{},incumbent_generation{},family_generation{},best_generation{};
  uint64_t reserved_bytes{},private_reserved_bytes{},total_ns{};
  bool attempted{},incumbent_supplied{},published{};
};
} // namespace ogi_phylo::larch3
