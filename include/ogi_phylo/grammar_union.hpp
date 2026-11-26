#pragma once

#include <ogi_phylo/dag_fitch_chart_extension.hpp>

namespace ogi_phylo {

struct grammar_union_limits {
  uint64_t max_nodes{1000000}, max_edges{4000000}, max_work{800000000};
};

struct grammar_union_origin {
  uint64_t old_preimages{}, donor_preimages{};
};

struct grammar_union_entity_counts {
  uint64_t shared{}, old_only{}, donor_only{}, old_folds{}, donor_folds{}, unexplained{};
};

struct grammar_union_report {
  dag_fitch_chart_extension_stop stop{dag_fitch_chart_extension_stop::none};
  dag_fitch_chart_extension_report old_map{}, donor_map{};
  grammar_union_entity_counts nodes{}, groups{}, edges{};
  uint64_t work{}, provenance_work{}, copy_bytes{}, total_ns{};
  uint64_t owner_current_bytes{}, owner_peak_bytes{}, query_peak_bytes{};
  bool attempted{}, completed{}, cancelled{};
};

struct grammar_union_view {
  dag_fitch_chart_extension_view old_map{}, donor_map{};
  const grammar_union_origin* nodes{};
  const grammar_union_origin* groups{};
  const grammar_union_origin* edges{};
};

// Check one completed ordinary canonical merge of OLD and its actual admitted
// DONOR graph (TREE or DAG). All three finalized graphs and their providers stay
// immutable and live through every use of the view. Inherited and freshly
// assigned ancestral states are both supported in the actual donor. A separately
// reassigned topology does not identify the admitted productions.
//
// Both maps check exact reference sequence, original observations and actual
// production embeddings. The ordinary merger can omit the opaque reference ID:
// a different ID is accepted only when the output ID is empty. A projection
// is recorded per map. These maps serve provenance only. Output nodes,
// flattened groups and edges must have at least one preimage. Folds count
// additional preimages in each input after its first, separately from sharing
// between inputs. The views expose new runtime indices, including the common
// flattened group offsets in both maps. The certificate covers canonical
// numerical productions, with the same payload/multiplicity limits as the
// underlying extension maps. It supplies no parsimony score or proof that all
// possible output parses already existed in either input.
//
// OWNER and QUERY are distinct finite providers and differ from all graph
// providers. OWNER keeps both checked mappings and the tally arrays. QUERY
// retains no scratch after initialize. WORK is shared by both mappings and the
// provenance scans; underlying semantic validation is separately timed. Memory
// counters are provider-lifetime observations, and MAX reflects copy saturation.
// Configuration refusal leaves a fresh object and preserves REPORT. An admitted
// failure is destroy-only, with no usable view. No source is owned or retired.
class grammar_union_provenance {
  struct state;
  state* state_{};
  memory_budget* memory_{};
  bool attempted_{};

public:
  grammar_union_provenance() noexcept = default;
  ~grammar_union_provenance();
  grammar_union_provenance(const grammar_union_provenance&) = delete;
  grammar_union_provenance& operator=(const grammar_union_provenance&) = delete;

  bool initialize(const graph& old_source, const graph& new_source, const graph& donor,
                  memory_budget& owner, memory_budget& query, grammar_union_limits,
                  grammar_union_report&, error&, ogi::stop_token = {}) noexcept;
  bool fresh() const noexcept { return !attempted_; }
  bool usable() const noexcept;
  bool is_for(const graph& old_source, const graph& new_source, const graph& donor) const noexcept;
  grammar_union_view view() const noexcept;
};

} // namespace ogi_phylo
