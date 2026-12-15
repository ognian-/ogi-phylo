#pragma once

#include "larch3_joint_request.hpp"
#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3 {

// A finite pilot on the incumbent plus actual compatible three-contact
// layouts. No unmeasured term has an implied cost or infeasibility.
struct joint_pilot_report {
  uint64_t pilot_sites{}, pilot_positions[8]{}, pilot_base{};
  uint64_t pilot_eligible{}, pilot_triples{}, positive_triples{}, pilot_work{}, mode_iterations{};
  bool pilot_complete{};
};

// All covers are sorted named ranks, already validated on the same basis.
// Requested is the advisory clade. Primary is the preferred implementing
// contact (possibly a crossing clade). Empty spans permit a triple-only job.
struct joint_contact_input {
  const plateau_detail::tree& initial;
  const graph& source;
  const buffer<uint64_t>& tree_names;
  const buffer<uint64_t>& source_names;
  buffer<uint64_t>& ranks;
  const buffer<joint_span>& old;
  const buffer<joint_span>& tree;
  const buffer<joint_pattern>& patterns;
  joint_span requested, primary;
  bool include;
  const joint_bundle_options& options;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  joint_pilot_report* pilot{};
};

struct joint_contact {
  uint64_t id{}, site{}, weight{}, donor{UINT64_MAX};
  joint_span key{};
  // Mask of other contacts whose productions enter this production.
  uint64_t prerequisites{};
  // An old displaced node whose projected or expanded clade is realized.
  // This is a structural recovery. It grants no numerical site credit.
  uint64_t support_node{UINT64_MAX};
  // FNV-1a-style fingerprint of the ordered rank list. Diagnostics only.
  uint64_t key_hash{};
};

// Views are callback borrows. Contact key indices remain in input.ranks.
// Edges and nodes refer to the unchanged source and incumbent respectively.
struct joint_contact_trial {
  const buffer<plateau_detail::layout_node>& layout;
  const buffer<uint64_t>& links;
  const buffer<plateau_detail::connector>& connectors;
  const buffer<uint64_t>& displaced_nodes;
  const buffer<uint64_t>& donor_edges;
  size_t count{};
  joint_contact contacts[4]{};
  uint64_t opening{}, restored{}, displaced{};
  const char* method{};
  bool nested{};
  uint64_t carrier{}, exterior_edge{};
  uint64_t credit{}, debit{};
  // In exposure mode only, sum of literal endpoint changes entering
  // displaced clades, charging a shared incoming edge once.
  uint64_t exposure{};
  // Predicted extra changes after splicing out the same forks.
  uint64_t fanout{};
  // Both are unavailable off the priced three-contact panel. Only a
  // positive term receives a one-based decoder rank.
  uint64_t pilot_total{UINT64_MAX}, mode_rank{UINT64_MAX};
};

using joint_contact_consumer = bool (*)(void*, const joint_contact_trial&, bool& stop) noexcept;
bool generate_joint_contacts(const joint_contact_input&, void* payload, joint_contact_consumer) noexcept;

} // namespace matsen::larch3
