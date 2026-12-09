#include <larch3/topology_bound.hpp>
#include "larch3_topology_bound_response.hpp"
#include <ogi/io/stdio_row.hpp>

namespace matsen::larch3 {
namespace {

const char* phase_name(topology_bound_phase phase) noexcept {
  switch (phase) {
    case topology_bound_phase::intake: return "intake";
    case topology_bound_phase::witness: return "witness";
    case topology_bound_phase::floor: return "floor";
    case topology_bound_phase::pairs: return "pairs";
    case topology_bound_phase::grouping: return "grouping";
    case topology_bound_phase::conflicts: return "conflicts";
    case topology_bound_phase::cover: return "cover";
    case topology_bound_phase::complete: return "complete";
  }
  return "invalid";
}

const char* stop_name(topology_bound_stop stop) noexcept {
  switch (stop) {
    case topology_bound_stop::none: return "none";
    case topology_bound_stop::work_limit: return "work_limit";
    case topology_bound_stop::memory_limit: return "memory_limit";
    case topology_bound_stop::cancelled: return "cancelled";
    case topology_bound_stop::optimum: return "optimum";
    case topology_bound_stop::deadline: return "deadline";
  }
  return "invalid";
}

void hex_digest(const ogi::sha256_digest& digest,char (&out)[65]) noexcept {
  constexpr char digits[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(digest.bytes); ++i) {
    out[2*i] = digits[digest.bytes[i] >> 4];
    out[2*i+1] = digits[digest.bytes[i] & 15];
  }
  out[64] = '\0';
}

struct field { const char* name; uint64_t value; };

} // namespace

bool write_topology_bound_response(FILE* output,const char* source,const char* witness,
    const topology_bound_report& report,const topology_bound_certificate& certificate,
    bool accepted,const error& problem) noexcept {
  ogi::io::stdio_row row{output};
  if (!row.begin("topology_bound",source) ||
      fprintf(output," scope=all_topologies scoring=unit_free_internal_fixed_reference_ua"
                     " proof_version=1 cover_algorithm=weighted_vertex_cover_v1 phase=%s stop=%s",
              phase_name(report.phase),accepted ? stop_name(report.stop) : "invalid") < 0 ||
      (witness && fprintf(output," witness=%s",witness) < 0))
    return false;

  const bool identity_available = accepted && report.identity_available;
  if (identity_available) {
    char observations[65], reference[65];
    hex_digest(report.observations_sha256,observations);
    hex_digest(report.reference_sha256,reference);
    if (fprintf(output," observations_sha256=%s reference_sha256=%s",observations,reference) < 0) return false;
  }

  const bool lower_available = accepted && report.lower_available;
  const bool upper_available = accepted && report.upper_available;
  const bool gap_available = lower_available && upper_available;
  const bool cover_upper_available = accepted && report.cover_upper_available;
  const auto lower = lower_available ? report.lower_bound : 0;
  const auto upper = upper_available ? report.upper_bound : 0;
  const auto pair_rows = accepted ? certificate.pairs.size() : 0;
  const auto group_rows = accepted ? certificate.groups.size() : 0;
  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"identity_available",identity_available},{"site_coordinate_base",1},
    {"leaves",report.leaves},{"sites",report.sites},{"active_sites",report.active_sites},
    {"ambiguous_cells",report.ambiguous_cells},{"state_words",report.state_words},{"state_set_bytes",report.state_set_bytes},
    {"lower_available",lower_available},{"lower_bound",lower},{"upper_available",upper_available},{"upper_bound",upper},
    {"actual_ua",upper_available ? report.actual_ua : 0},{"gap_available",gap_available},{"gap",gap_available ? upper-lower : 0},
    {"globally_optimal",accepted && report.globally_optimal},
    {"distinct_floor",lower_available ? report.distinct_floor : 0},{"pair_count",pair_rows},{"pair_tests",report.pair_tests},
    {"cover_floor",lower_available ? report.cover_floor : 0},{"partition_count",report.partition_count},
    {"conflict_pairs",report.conflict_pairs},{"conflict_tests",report.conflict_tests},{"conflict_edges",report.conflict_edges},
    {"graph_bytes",report.graph_bytes},{"cover_peak_estimate",report.cover_peak_estimate},{"cover_branches",report.cover_branches},
    {"compatible_weight_upper",cover_upper_available ? report.compatible_weight_upper : 0},
    {"work_limit",report.work_limit},{"work",report.work},{"bytes_limit",report.bytes_limit},{"peak_bytes",report.peak_bytes},
    {"pairs_complete",accepted && report.pairs_complete},{"grouping_complete",accepted && report.grouping_complete},
    {"conflicts_complete",accepted && report.conflicts_complete},{"cover_complete",accepted && report.cover_complete},
    {"cover_upper_available",cover_upper_available},{"proof_pair_rows",pair_rows},{"proof_group_rows",group_rows}
  };
  for (const auto& value : values) if (!row.u64(value.name,value.value)) return false;
  if (!row.finish()) return false;

  for (size_t i = 0; i < pair_rows; ++i) {
    const auto& pair = certificate.pairs[i];
    ogi::io::stdio_row proof{output};
    if (!proof.begin("topology_bound_pair",source) || !proof.u64("ordinal",i) ||
        !proof.u64("first_site",pair.left) || !proof.u64("second_site",pair.right) || !proof.finish()) return false;
  }
  for (size_t i = 0; i < group_rows; ++i) {
    const auto& group = certificate.groups[i];
    ogi::io::stdio_row proof{output};
    if (!proof.begin("topology_bound_group",source) || !proof.u64("ordinal",i) ||
        !proof.u64("representative_site",group.representative_site) ||
        !proof.u64("weight",group.weight) || !proof.finish()) return false;
  }
  return true;
}

} // namespace matsen::larch3
