#pragma once

#include "topology_certify_verify.hpp"
#include "topology_certify_campaign.hpp"
#include "topology_certify_dicut.hpp"
#ifdef LARCH3_RESEARCH_CONTROLS
#include "larch3_certificate_portfolio.hpp"
#endif
#include <larch3/topology_certify.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {

namespace topology_receipt_detail { struct verified_opening; }

// Use the same input paths, optional pin checks and bounded graph reader as
// standalone replay. Preserve the verified rows for subsequent refitting.
bool open_refit_input(const char* root, topology_receipt_detail::verified_opening&,
                      bool& witness, bool& plan, memory_budget&, topology_bound_meter&, error&) noexcept;

struct certificate_improvement_report {
  const char* diagnostic{""};
  uint64_t solves{}, pivots{}, growth{}, projections{}, shapes{}, conflicts{}, cuts{}, exchanges{},
      branch_nodes{}, branch_leaves{};
  bool branch_proved{}, limited{};
  bool restored{}, checkpointed{}, skipped_state{};
  uint64_t start_pass{}, passes{}, state_rows{}, state_work{}, active{}, carry{}, zero_basic{};
  uint64_t growth_starts{}, recovered{}, components{}, component_offers{}, dormant{}, lp_restored{}, exact_restored{};
  uint64_t incidence{}, widest{}, pair_probes{}, triple_probes{}, pairs{}, triples{}, survivors_cut{}, survivors{};
  uint64_t joint_work{}, joint_triples{}, joint_quartets{}, joint_mixed{}, joint_added{}, joint_stops{};
  uint64_t network_probes{}, network_raised{}, branch_work{}, reused_splits{}, reused_leaves{};
  uint64_t repriced{}, stronger{}, aliases{}, regrown_checked{}, regrown_probed{}, regrown_offered{}, network_work{};
  uint64_t branch_percent{}, branch_reserved_ns{}, branch_reserved_work{}, branch_ns{}, seeded{};
  bool branch_timeout{}, interrupted_round{};
  uint64_t wedges{}, wedge_checks{};
  uint64_t pack_n{}, pack_d{}, pack_extra{};
  topology_receipt_detail::campaign_report details{};
};

struct certificate_options {
  const char *source{}, *out{}, *witness{}, *plan{}, *proof{};
  uint64_t work{12'000'000'000ULL}, verify_work{24'000'000'000ULL}, memory_mib{1024}, seconds{60};
  bool improve{true};
#ifdef LARCH3_RESEARCH_CONTROLS
  bool portfolio{}, restart_race{}, adaptive_restart{};
  bool completion_restart{}, keep_incumbent{};
#endif
  topology_site_prices* prices{};
  // For continuation, set resume to the old receipt directory and out
  // to a fresh destination. Input files are taken from the old bundle.
  const char* resume{};
  // Optional private search history. The verifier never reads these files.
  const char *prior_state{}, *next_state{};
  // Only for the autonomous producer. UINT64_MAX selects the adaptive share.
  uint64_t starter_work{}, starter_seconds{}, branch_percent{UINT64_MAX};
  topology_starter starter{topology_starter::automatic};
  topology_receipt_detail::campaign_options campaign{};
};

struct certificate_result {
  topology_receipt_verification verified{};
  uint64_t certify_work{}, peak_bytes{};
  char source_sha256[65]{}, proof_sha256[65]{}, witness_sha256[65]{}, plan_sha256[65]{};
  uint64_t improvement_work{}, verify_work{}, elapsed_ns{}, replay_ns{};
  uint64_t starter_limit{}, starter_time_ns{}, starter_lower{}, starter_blocks{}, starter_structure{};
  dicut_search_report starter_dicut{};
  topology_starter starter{topology_starter::automatic};
  bool improved{};
  const char* improvement_status{"skipped"};
  certificate_improvement_report discovery{};
#ifdef LARCH3_RESEARCH_CONTROLS
  certificate_portfolio_report portfolio{};
#endif
  char observations_sha256[65]{}, reference_sha256[65]{};
  char prior_proof_sha256[65]{}, donor_proof_sha256[65]{};
};

// Optional gzip decoding of a graph file whose original bytes are already
// hashed. Success leaves a native protobuf for the checker or guidance.
bool decode_certificate_graph(buffer<uint8_t>&, memory_budget&, topology_bound_meter&, error&) noexcept;

// Shared serializer for ordinary discovery and automatic repricing.
bool write_portfolio_result(const char* path, const certificate_result&, error&) noexcept;

// Both functions return true only on complete verification. The producer
// requires a fresh directory. Standalone replay accepts either that directory
// in out, or an explicit source and proof. No diagnostics go to stdout here.
bool certify_directory(const certificate_options&, certificate_result&, error&) noexcept;
bool verify_certificate(const certificate_options&, certificate_result&, error&) noexcept;
int certificate_cli(int argc, char** argv, ogi::io::byte_sink output,
                    ogi::io::byte_sink diagnostics) noexcept;

} // namespace matsen::larch3
