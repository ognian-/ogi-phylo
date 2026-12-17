#include "larch3_joint_widen.hpp"

#include "larch3_joint_profile.hpp"
#include "topology_certify_wide.hpp"

#include <larch3/graph.hpp>
#include <ogi/c_string_build.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using topology_receipt_detail::wide_job;
using topology_receipt_detail::projection_mode;

int invalid(io::byte_sink diagnostics, const char* message) noexcept {
  if (diagnostics.write("joint --widen failed, ") && diagnostics.write(message) && diagnostics.write("\n"))
    (void)diagnostics.flush();
  return 2;
}

bool positive(const char* arg, uint64_t& n) noexcept {
  return ogi::parse_decimal_u64(arg, n) && n && n < UINT64_MAX;
}

const char* reason(topology_bound_stop stop) noexcept {
  switch (stop) {
  case topology_bound_stop::none:
    return "none";
  case topology_bound_stop::work_limit:
    return "work_limit";
  case topology_bound_stop::memory_limit:
    return "memory_limit";
  case topology_bound_stop::deadline:
    return "deadline";
  case topology_bound_stop::cancelled:
    return "cancelled";
  case topology_bound_stop::optimum:
    return "optimum";
  }
  return "unknown";
}

bool publish(const char* path, const buffer<uint8_t>& candidate, topology_bound_meter& work,
             error& err) noexcept {
  char tmp[4096];
  const ogi::string_view parts[]{path, ".XXXXXX"};
  uint8_t bytes[32 * 1024];
  io::prepared_output file{};
  if (!work.take(candidate.size())) return false;
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) || file.create_temporary(path, tmp) ||
      file.bind_buffer({bytes, sizeof(bytes)}))
    return fail(err, errc::io, 0, "could not prepare output");
  size_t offset{};
  while (offset < candidate.size()) {
    if (!work.take(0)) return false;
    const auto left = candidate.size() - offset;
    const auto count = left < sizeof(bytes) ? left : sizeof(bytes);
    if (file.raw({candidate.data() + offset, count}))
      return fail(err, errc::io, offset, "receipt write failed");
    offset += count;
  }
  if (file.finish()) return fail(err, errc::io, offset, "receipt close failed");
  // Only rename after the writer is closed and the shared deadline still
  // permits publication. An earlier file at path must survive unchanged.
  if (!work.take(0)) return false;
  return !file.publish_no_replace() || fail(err, errc::io, offset, "receipt publication failed");
}

struct widening {
  memory_budget& memory;
  topology_bound_meter& work;
  wide_job job{memory};
  error err{};
  topology_receipt_verification prior{}, checked{};
  uint64_t intake{}, discovery{}, replay{}, writing{};
  bool published{}, bank_published{}, archive_published{}, compact_published{};

  bool run(char** argv, const char* witness_path) noexcept {
    graph source{}, tree{};
    const auto* witness = witness_path ? &tree : nullptr;
    const bool loaded = load_joint_graph(argv[3], source, memory, work, err) &&
                        (!witness || load_joint_graph(witness_path, tree, memory, work, err));
    intake = work.used;
    if (!loaded || !work.take(0)) return false;
    const bool discovered = topology_receipt_detail::discover_from_receipt(source, witness, argv[4], memory,
                                                                           work, prior, job, err);
    discovery = work.used - intake;
    if (!discovered || !work.take(0)) return false;
    if (prior.status != topology_receipt_status::verified) return false;
    if (!prior.lower_available)
      return fail(err, errc::malformed, 0, "receipt has no verified lower endpoint");
    if (job.candidate.empty()) return save_bank();

    // No discovery row or numerical price is an input to this second pass.
    // The verifier sees the ordinary serialized frame and the same graphs.
    const auto before = work.used;
    const bool accepted =
        verify_topology_receipt(source, witness, {job.candidate.data(), job.candidate.size()}, "S", nullptr,
                                memory, work, checked, err);
    replay = work.used - before;
    if (!accepted || !work.take(0)) return false;
    if (checked.status != topology_receipt_status::verified) return false;
    if (!checked.lower_available || checked.lower_bound < prior.lower_bound ||
        (job.conflicts && checked.lower_bound == prior.lower_bound))
      return fail(err, errc::malformed, 0, "widening lost a verified lower endpoint");
    if (!save_bank()) return false;
    const auto write_start = work.used;
    published = publish(argv[5], job.candidate, work, err);
    writing += work.used - write_start;
    return published;
  }

  bool save_bank() noexcept {
    if (!job.bank_out) return true;
    if (job.checkpoint.empty()) return fail(err, errc::malformed, 0, "missing bank data");
    const auto start = work.used;
    bank_published = publish(job.bank_out, job.checkpoint, work, err);
    if (bank_published && job.archive_out)
      archive_published = publish(job.archive_out, job.archive_history, work, err);
    const bool ready = bank_published && (!job.archive_out || archive_published);
    if (ready && job.compact_out)
      compact_published = publish(job.compact_out, job.compact_index, work, err);
    writing += work.used - start;
    return ready && (!job.compact_out || compact_published);
  }

  bool limited() const noexcept {
    return work.stop != topology_bound_stop::none || err.code == errc::resource_limit ||
           prior.status == topology_receipt_status::unresolved ||
           checked.status == topology_receipt_status::unresolved;
  }

  bool report(io::byte_sink out, bool ok) const noexcept {
    const auto field = [&](const char* name, uint64_t value) noexcept {
      return out.write(" ") && out.write(name) && out.write("=") && io::decimal_u64(out, value);
    };
    auto stop = work.stop;
    if (stop == topology_bound_stop::none) stop = checked.stop;
    if (stop == topology_bound_stop::none) stop = prior.stop;
    if (stop == topology_bound_stop::none && err.code == errc::resource_limit)
      stop = topology_bound_stop::memory_limit;
    if (!out.write(ok ? "widen status=verified" : "widen status=unresolved") ||
        !field("published", published))
      return false;
    if (prior.status == topology_receipt_status::verified && prior.lower_available &&
        !field("prior", prior.lower_bound))
      return false;
    if (ok && !field("lower", published ? checked.lower_bound : prior.lower_bound)) return false;
    const auto& j = job;
    if (!out.write(" stop=") || !out.write(reason(stop))) return false;
    struct counter {
      const char* name;
      uint64_t value;
    };
    const counter stats[]{{"width", j.limits.width},
                          {"group_limit", j.limits.groups},
                          {"emission_limit", j.limits.emissions},
                          {"rounds", j.rounds},
                          {"solves", j.solves},
                          {"iterations", j.iterations},
                          {"pivots", j.pivots},
                          {"converged", j.converged},
                          {"groups", j.groups},
                          {"widest", j.widest},
                          {"seeds", j.seeds},
                          {"pairs", j.pairs},
                          {"extensions", j.extensions},
                          {"glues", j.glues},
                          {"doubles", j.doubles},
                          {"circuits", j.circuits},
                          {"duplicates", j.duplicates},
                          {"truncated", j.truncated},
                          {"added", j.added},
                          {"cuts", j.cuts},
                          {"primitives", j.primitives},
                          {"selected", j.selected},
                          {"prime", j.prime},
                          {"dp_attempts", j.dp_attempts},
                          {"dp_complete", j.dp_complete},
                          {"candidate_bytes", j.candidate.size()},
                          {"intake_work", intake},
                          {"discovery_work", discovery},
                          {"replay_work", replay},
                          {"write_work", writing},
                          {"work", work.used},
                          {"peak_bytes", memory.peak()}};
    for (const auto& stat : stats)
      if (!field(stat.name, stat.value)) return false;
    if (j.shapes &&
        (!field("shape_panels", j.shape_panels) || !field("shape_candidates", j.shape_candidates) ||
         !field("shape_added", j.shape_added) || !field("shape_widest", j.shape_widest)))
      return false;
    if (j.conflicts &&
        (!field("conflict_probes", j.conflict_probes) || !field("conflict_pairs", j.conflict_pairs) ||
         !field("conflict_triangles", j.conflict_triangles) || !field("spread_moves", j.spread_moves) ||
         !field("price_vectors", j.price_vectors) || !field("bundle_rows", j.bundle_rows) ||
         !field("complementary", j.complementary) || (ok && !field("best_lower", j.best_lower))))
      return false;
    if (j.point_path &&
        (!field("point_bytes", j.point_bytes) || !field("point_count", j.point_count) ||
         !field("point_covered", j.point_covered) || !field("point_single", j.point_single) ||
         !field("point_offers", j.point_offers) || !field("point_hits", j.point_hits) ||
         !field("point_kept", j.point_kept) || !field("point_bundles", j.point_bundles)))
      return false;
    if ((j.converge || j.pivot_override) &&
        (!field("converge", j.converge) || !field("pivot_limit", j.pivot_limit()))) return false;
    if (j.round_path &&
        (!field("round_bytes", j.round_bytes) || !field("round_read", j.round_read) ||
         !field("round_terms", j.round_terms))) return false;
    if (j.warm_path &&
        (!field("warm_bytes", j.warm_bytes) || !field("warm_count", j.warm_count) ||
         !field("warm_basis", j.warm_basis) || !field("warm_pivots", j.warm_pivots) ||
         !field("warm_n", j.warm_n) || !field("warm_d", j.warm_d) ||
         !field("warm_used", j.warm_used) || !field("warm_restarted", j.warm_restarted))) return false;
    if (j.devex && !field("devex", 1)) return false;
    if (j.carry &&
        (!field("carry_restores", j.carry_restores) || !field("carry_fallbacks", j.carry_fallbacks) ||
         !field("carry_basics", j.carry_basics) || !field("carry_zero", j.carry_zero) ||
         !field("carry_work", j.carry_work))) return false;
    if (j.archive_path &&
        (!field("archive_limit", j.archive_limit) || !field("archive_bytes", j.archive_bytes) ||
         !field("archive_read", j.archive_read) || !field("archive_unique", j.archive_unique) ||
         !field("archive_active", j.archive_active) || !field("archive_exact", j.archive_exact) ||
         !field("archive_priced", j.archive_priced) || !field("archive_kept", j.archive_kept) ||
         !field("archive_history_bytes", j.archive_history.size()) || !field("archive_work", j.archive_work) ||
         !field("archive_published", archive_published))) return false;
    if (j.residue_threshold &&
        (!field("threshold_checks", j.threshold_checks) || !field("threshold_hits", j.threshold_hits)))
      return false;
    if (j.regrow_limit &&
        (!field("regrow_limit", j.regrow_limit) || !field("regrow_seed", j.regrow_seed) ||
         !field("regrow_reserve", j.regrow_reserve) || !field("regrow_starts", j.regrow_starts) ||
         !field("regrow_checks", j.regrow_checks) || !field("regrow_offered", j.regrow_offered)))
      return false;
    if (j.connectors &&
        (!field("probe_connectors", j.probe_connectors) || !field("connector_probes", j.connector_probes) ||
         !field("connector_scans", j.connector_scans) || !field("connector_raised", j.connector_raised) ||
         !field("connector_extra", j.connector_extra) || !field("connector_cuts", j.connector_cuts)))
      return false;
    if (j.equiv_limit &&
        (!field("equiv_limit", j.equiv_limit) || !field("equiv_patterns", j.equiv_patterns) ||
         !field("equiv_scans", j.equiv_scans) || !field("equiv_offered", j.equiv_offered) ||
         !field("equiv_kept", j.equiv_kept) || !field("equiv_work", j.equiv_work))) return false;
    if (j.network_limit) {
      const counter network[]{{"network_width", j.network_width},
                              {"network_limit", j.network_limit},
                              {"network_budget", j.network_budget},
                              {"network_eligible", j.network_eligible},
                              {"network_probes", j.network_probes},
                              {"network_work", j.network_work},
                              {"network_probe_work", j.network_probe_work},
                              {"network_stops", j.network_stops},
                              {"network_capped", j.network_capped},
                              {"network_raised", j.network_raised},
                              {"network_extra", j.network_extra},
                              {"network_hits", j.network_hits},
                              {"network_missed", j.network_missed},
                              {"network_mask", j.network_mask},
                              {"network_cuts", j.network_cuts}};
      for (const auto& stat : network)
        if (!field(stat.name, stat.value)) return false;
      if (j.network_screen_limit &&
          (!field("network_screen_limit", j.network_screen_limit) ||
           !field("network_screened", j.network_screened) ||
           !field("network_screen_skipped", j.network_screen_skipped) ||
           !field("network_screen_tight", j.network_screen_tight) ||
           !field("network_nominated", j.network_nominated) ||
           !field("network_screen_work", j.network_screen_work))) return false;
    }
    if (j.compact_out) {
      const counter active[]{{"compact_bytes", j.compact_bytes},
                             {"compact_published", compact_published},
                             {"compact_loaded", j.compact_loaded},
                             {"compact_kept", j.compact_kept},
                             {"compact_paid", j.compact_paid},
                             {"compact_basics", j.compact_basics},
                             {"compact_dependencies", j.compact_dependencies},
                             {"compact_forced", j.compact_forced},
                             {"compact_exact", j.compact_exact},
                             {"compact_hits", j.compact_hits},
                             {"reactivate", j.reactivate},
                             {"compact_priced", j.compact_priced},
                             {"compact_restored", j.compact_restored},
                             {"active_rows", j.active_rows},
                             {"compact_work", j.compact_work}};
      for (const auto& stat : active)
        if (!field(stat.name, stat.value)) return false;
    }
    if (j.exchange_passes &&
        (!field("exchange_passes", j.exchange_passes) || !field("exchange_limit", j.exchange_limit) ||
         !field("exchange_scans", j.exchange_scans) || !field("exchange_starts", j.exchange_starts) ||
         !field("exchange_patterns", j.exchange_patterns) || !field("exchange_offered", j.exchange_offered) ||
         !field("exchange_kept", j.exchange_kept) || !field("exchange_work", j.exchange_work)))
      return false;
    if (j.growth_passes &&
        (!field("growth_passes", j.growth_passes) || !field("growth_width", j.growth_width) ||
         !field("growth_limit", j.growth_limit) || !field("growth_seed", j.growth_seed) ||
         !field("growth_scans", j.growth_scans) || !field("growth_patterns", j.growth_patterns) ||
         !field("growth_starts", j.growth_starts) || !field("growth_offered", j.growth_offered) ||
         !field("growth_kept", j.growth_kept) || !field("growth_work", j.growth_work))) return false;
    if (j.parity_passes &&
        (!field("parity_passes", j.parity_passes) || !field("parity_limit", j.parity_limit) ||
         !field("parity_attempts", j.parity_attempts) || !field("parity_candidates", j.parity_candidates) ||
         !field("parity_priced", j.parity_priced) || !field("parity_added", j.parity_added) ||
         !field("parity_terms", j.parity_terms) || !field("parity_work", j.parity_work))) return false;
    if (j.mod_passes &&
        (!field("mod_passes", j.mod_passes) || !field("mod_limit", j.mod_limit) ||
         !field("mod_attempts", j.mod_attempts) || !field("mod_candidates", j.mod_candidates) ||
         !field("mod_priced", j.mod_priced) || !field("mod_added", j.mod_added) ||
         !field("mod_terms", j.mod_terms))) return false;
    if (j.diversity_passes &&
        (!field("diversity_scans",j.diversity_scans) || !field("diversity_kept",j.diversity_kept)))
      return false;
    if (j.separation_passes &&
        (!field("separation_passes", j.separation_passes) ||
         !field("separate_projections", j.separate_projections) ||
         !field("separated_scans", j.separated_scans) || !field("separated_pairs", j.separated_pairs) ||
         !field("separated_triples", j.separated_triples) ||
         !field("separated_four", j.separated_four) ||
         !field("separated_weighted", j.separated_weighted) ||
         !field("separated_kept", j.separated_kept))) return false;
    if (j.target_d) {
      const counter target[]{{"target_n", j.target_n}, {"target_d", j.target_d},
                             {"target_solved", j.target_solved}, {"target_passes", j.target_passes},
                             {"target_full_n", j.target_full_n}, {"target_full_d", j.target_full_d},
                             {"target_first", j.target_first}, {"target_second", j.target_second},
                             {"target_kept", j.target_kept}, {"target_stage", j.target_stage},
                             {"target_reached", j.target_reached}, {"target_fallback", j.target_fallback}};
      for (const auto& stat : target)
        if (!field(stat.name, stat.value)) return false;
    }
    if (j.projection_path) {
      const counter projections[]{{"proj_limit", j.proj_limit},
                                  {"proj_bytes", j.proj_bytes},
                                  {"proj_read", j.proj_read},
                                  {"proj_unique", j.proj_unique},
                                  {"proj_violating", j.proj_violating},
                                  {"proj_tight", j.proj_tight},
                                  {"proj_kept", j.proj_kept},
                                  {"proj_kept_tight", j.proj_kept_tight},
                                  {"proj_covered", j.proj_covered},
                                  {"proj_mask", j.proj_mask}};
      for (const auto& stat : projections)
        if (!field(stat.name, stat.value)) return false;
    }
    if (j.bank_out) {
      const counter checkpoint[]{{"bank_rows", j.bank_rows},
                                 {"bank_columns", j.bank_columns},
                                 {"bank_base", j.bank_base},
                                 {"bank_bytes", j.checkpoint.size()},
                                 {"bank_loaded", j.bank_loaded},
                                 {"bank_published", bank_published},
                                 {"point_initial", j.point_initial},
                                 {"point_live", j.point_live},
                                 {"point_stale", j.point_stale},
                                 {"point_eliminated", j.point_eliminated},
                                 {"pack_n", j.pack_n},
                                 {"pack_d", j.pack_d},
                                 {"pack_extra", j.pack_extra},
                                 {"pack_prime", j.pack_prime}};
      for (const auto& stat : checkpoint)
        if (!field(stat.name, stat.value)) return false;
    }
    return out.write("\n") && out.flush();
  }
};
} // namespace

int widen_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  uint64_t width{}, groups{}, rounds{}, units{}, bytes{}, millis{}, delta{}, deadline{};
  const auto now = clock_ns();
  const char *points{}, *bank_in{}, *bank_out{}, *projections{}, *rounded{}, *warm{};
  uint64_t mod_passes{}, mod_limit{}, separation_passes{}, separate_projections{};
  uint64_t diversity_passes{}, diversity_width{}, diversity_starts{};
  uint64_t projection_limit{}, target_n{}, target_d{};
  projection_mode mode{};
  bool converge{}, carry{}, devex{}, connectors{}, threshold{};
  const char *archive{}, *archive_out{}, *compact_in{}, *compact_out{};
  uint64_t reactivate{}, probe_connectors{};
  uint64_t regrow_limit{}, regrow_seed{}, regrow_reserve{};
  uint64_t network_width{}, network_limit{}, network_budget{}, network_screen_limit{}, equiv_limit{};
  uint64_t archive_limit{}, pivot_override{}, parity_passes{}, parity_limit{};
  uint64_t exchange_passes{}, exchange_limit{};
  uint64_t growth_passes{}, growth_width{}, growth_limit{}, growth_seed{};
  if (ogi::string_view{argv[2]} == "--widen-counter") {
    if (argc < 14 || ogi::string_view{argv[argc-2]} != "--points" || !*argv[argc-1])
      return invalid(diagnostics, "expected --points FILE at the end of the command");
    points = argv[argc-1];
    argc -= 2;
    if (argc >= 13 && ogi::string_view{argv[argc-1]} == "--residue-threshold") {
      threshold = true;
      --argc;
    }
    if (argc >= 13 && ogi::string_view{argv[argc-1]} == "--converge") {
      converge = true;
      --argc;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--pivots") {
      if (!positive(argv[argc-1], pivot_override) || pivot_override > 131072)
        return invalid(diagnostics, "expected --pivots COUNT in 1..131072");
      argc -= 2;
    }
    if (argc >= 13 && ogi::string_view{argv[argc-1]} == "--devex") {
      devex = true;
      --argc;
    }
    if (argc >= 13 && ogi::string_view{argv[argc-1]} == "--carry") {
      carry = true;
      --argc;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--reactivate") {
      if (!positive(argv[argc-1], reactivate) || reactivate > 65536)
        return invalid(diagnostics, "expected --reactivate LIMIT in 1..65536");
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--compact-in") {
      compact_in = argv[argc-1];
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--compact-out") {
      compact_out = argv[argc-1];
      carry = true;
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--equiv") {
      if (!positive(argv[argc-1], equiv_limit) || equiv_limit > 65536)
        return invalid(diagnostics, "expected --equiv LIMIT in 1..65536");
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--screen-networks") {
      if (!positive(argv[argc-1], network_screen_limit) || network_screen_limit > 1000000)
        return invalid(diagnostics, "expected --screen-networks LIMIT in 1..1000000");
      argc -= 2;
    }
    if (argc >= 16 && ogi::string_view{argv[argc-4]} == "--networks") {
      if (!positive(argv[argc-3], network_width) || network_width < 2 || network_width > 32 ||
          !positive(argv[argc-2], network_limit) || network_limit > 1000000 ||
          !positive(argv[argc-1], network_budget))
        return invalid(diagnostics, "expected --networks WIDTH LIMIT WORK in 2..32, 1..1000000, positive u64");
      argc -= 4;
    }
    if (argc >= 16 && ogi::string_view{argv[argc-4]} == "--regrow-connectors") {
      if (!positive(argv[argc-3], regrow_limit) || regrow_limit > 1000000 ||
          !ogi::parse_decimal_u64(argv[argc-2], regrow_seed) ||
          !ogi::parse_decimal_u64(argv[argc-1], regrow_reserve))
        return invalid(diagnostics, "expected --regrow-connectors CHECKS SEED RESERVED");
      argc -= 4;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--probe-connectors") {
      if (!positive(argv[argc-1], probe_connectors) || probe_connectors > 1000000)
        return invalid(diagnostics, "expected --probe-connectors LIMIT in 1..1000000");
      argc -= 2;
    }
    if (argc >= 13 && ogi::string_view{argv[argc-1]} == "--connectors") {
      connectors = true;
      --argc;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--exchange-growth") {
      if (!positive(argv[argc-2], exchange_passes) || exchange_passes > 16 ||
          !positive(argv[argc-1], exchange_limit) || exchange_limit > 65536)
        return invalid(diagnostics, "expected --exchange-growth PASSES LIMIT in 1..16 and 1..65536");
      argc -= 3;
    }
    if (argc >= 17 && ogi::string_view{argv[argc-5]} == "--growth") {
      if (!positive(argv[argc-4], growth_passes) || growth_passes > 128 ||
          !positive(argv[argc-3], growth_width) || growth_width < 2 || growth_width > 32 ||
          !positive(argv[argc-2], growth_limit) || growth_limit > 65536 ||
          !ogi::parse_decimal_u64(argv[argc-1], growth_seed))
        return invalid(diagnostics, "expected --growth PASSES WIDTH STARTS SEED in 1..128, 2..32, 1..65536, u64");
      argc -= 5;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--archive-out") {
      archive_out = argv[argc-1];
      argc -= 2;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--archive") {
      archive = argv[argc-2];
      if (!*archive || !ogi::parse_decimal_u64(argv[argc-1], archive_limit) || archive_limit > 65536)
        return invalid(diagnostics, "expected --archive FILE LIMIT in 0..65536");
      argc -= 3;
    }
    if (argc >= 16 && ogi::string_view{argv[argc-4]} == "--diversity") {
      if (!positive(argv[argc-3],diversity_passes) || diversity_passes > 32 ||
          !positive(argv[argc-2],diversity_width) || diversity_width < 2 || diversity_width > 32 ||
          !positive(argv[argc-1],diversity_starts) || diversity_starts > 4096)
        return invalid(diagnostics, "expected --diversity PASSES WIDTH STARTS in 1..32, 2..32 and 1..4096");
      argc -= 4;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--separate-projections") {
      if (!positive(argv[argc-2], separation_passes) || separation_passes > 16 ||
          !positive(argv[argc-1], separate_projections) || separate_projections > 4096)
        return invalid(diagnostics, "expected --separate-projections PASSES LIMIT in 1..16 and 1..4096");
      argc -= 3;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--parity") {
      if (!positive(argv[argc-2], parity_passes) || parity_passes > 16 ||
          !positive(argv[argc-1], parity_limit) || parity_limit > 200)
        return invalid(diagnostics, "expected --parity PASSES LIMIT in 1..16 and 1..200");
      argc -= 3;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--modular") {
      if (!positive(argv[argc-2], mod_passes) || mod_passes > 16 ||
          !positive(argv[argc-1], mod_limit) || mod_limit > 200)
        return invalid(diagnostics, "expected --modular PASSES LIMIT in 1..16 and 1..200");
      argc -= 3;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--warm") {
      warm = argv[argc-1];
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--rounded") {
      rounded = argv[argc-1];
      argc -= 2;
    }
    if (argc >= 15 && ogi::string_view{argv[argc-3]} == "--target") {
      if (!ogi::parse_decimal_u64(argv[argc-2], target_n) || !positive(argv[argc-1], target_d) ||
          (!target_n && target_d != 1))
        return invalid(diagnostics, "expected --target N D with N,D positive or 0 1 for full support");
      argc -= 3;
    }
    if (argc >= 16 && ogi::string_view{argv[argc - 4]} == "--projections") {
      projections = argv[argc - 3];
      if (!*projections || !positive(argv[argc - 2], projection_limit) || projection_limit > 65536)
        return invalid(diagnostics, "expected --projections FILE LIMIT MODE with limit 1..65536");
      const auto policy = ogi::string_view{argv[argc - 1]};
      if (policy == "violating")
        mode = projection_mode::violating;
      else if (policy == "combined")
        mode = projection_mode::combined;
      else if (policy != "all")
        return invalid(diagnostics, "expected projection mode all, violating or combined");
      argc -= 4;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--bank-in") {
      bank_in = argv[argc-1];
      argc -= 2;
    }
    if (argc >= 14 && ogi::string_view{argv[argc-2]} == "--bank-out") {
      bank_out = argv[argc-1];
      argc -= 2;
    }
    if (archive_out && (!archive || !*archive_out || ogi::string_view{archive_out} == argv[5] ||
                        (bank_out && ogi::string_view{archive_out} == bank_out)))
      return invalid(diagnostics, "expected --archive FILE LIMIT before a separate --archive-out FILE");
    if (regrow_limit && (!connectors || !exchange_passes || regrow_reserve >= exchange_limit))
      return invalid(diagnostics, "regrowth requires connector exchange with RESERVED below LIMIT");
    if (probe_connectors && (!connectors || !exchange_passes))
      return invalid(diagnostics, "--probe-connectors requires --exchange-growth and --connectors");
    if (network_screen_limit && !network_limit)
      return invalid(diagnostics, "--screen-networks requires --networks");
    if (network_limit && !connectors)
      return invalid(diagnostics, "--networks requires --connectors");
    if (equiv_limit && !bank_out)
      return invalid(diagnostics, "--equiv requires --bank-out");
    if ((compact_in && (!*compact_in || !bank_in)) || ((compact_in || reactivate) && !compact_out) ||
        (compact_out && (!*compact_out || !bank_out || ogi::string_view{compact_out} == bank_out ||
                         ogi::string_view{compact_out} == argv[5] ||
                         (archive_out && ogi::string_view{compact_out} == archive_out) ||
                         (compact_in && ogi::string_view{compact_out} == compact_in) ||
                         (bank_in && ogi::string_view{compact_out} == bank_in))))
      return invalid(diagnostics, "expected separate --compact-out FILE [--compact-in FILE] [--reactivate LIMIT] with matching bank files");
    if (target_d && !projections)
      return invalid(diagnostics, "--target requires --projections FILE LIMIT MODE");
    const bool need_bank = mod_passes || parity_passes || separation_passes || diversity_passes ||
                           archive || growth_passes || exchange_passes || carry || devex || pivot_override || connectors;
    if ((warm && (!*warm || !bank_out)) || (need_bank && !bank_out) ||
        (rounded && (!*rounded || !bank_out)) || (projections && !bank_out) ||
        (bank_in && (!*bank_in || !bank_out)) ||
        (bank_out && (!*bank_out || ogi::string_view{bank_out} == argv[5])))
      return invalid(diagnostics, "expected separate --bank-out FILE [--bank-in FILE] before points");
  }
  const bool conflicts = points || ogi::string_view{argv[2]} == "--widen-conflicts";
  const bool shapes = conflicts || ogi::string_view{argv[2]} == "--widen-shapes";
  uint64_t tips{}, panels{};
  if (shapes && (argc == 15 || argc == 16)) {
    if (ogi::string_view{argv[argc - 3]} != "--panels" || !positive(argv[argc - 2], tips) ||
        tips < 4 || tips > 7 || !positive(argv[argc - 1], panels) || panels > 1000000)
      return invalid(diagnostics, "expected --panels TIPS COUNT with 4..7 tips and 1..1000000 panels");
    argc -= 3;
  }
  if ((argc != 12 && argc != 13) || !*argv[3] || !*argv[4] || !*argv[5] || (argc == 13 && !*argv[12]) ||
      (shapes && argc == 13 && ogi::string_view{argv[12]} == "--panels") ||
      (points && argc == 13 && argv[12][0] == '-' && argv[12][1] == '-') ||
      !positive(argv[6], width) || width < 2 || width > 16 || !positive(argv[7], groups) ||
      !ogi::parse_decimal_u64(argv[8], rounds) || (!rounds && !bank_out) || rounds > 64 || !positive(argv[9], units) || !positive(argv[10], bytes) ||
      !positive(argv[11], millis) || !now || !checked_mul(millis, 1'000'000, delta) ||
      !checked_add(now, delta, deadline))
    return invalid(diagnostics,
                   "expected SOURCE RECEIPT OUTPUT WIDTH GROUPS ROUNDS WORK BYTES MILLIS [WITNESS]");
  memory_budget memory{bytes};
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  widening task{memory, work};
  task.job.limits.width = width;
  task.job.limits.groups = groups;
  task.job.rounds = rounds;
  task.job.shapes = shapes;
  task.job.conflicts = conflicts;
  task.job.point_path = points;
  task.job.pivot_override = pivot_override;
  task.job.connectors = connectors;
  task.job.residue_threshold = threshold;
  task.job.probe_connectors = probe_connectors;
  task.job.regrow_limit = regrow_limit;
  task.job.regrow_seed = regrow_seed;
  task.job.regrow_reserve = regrow_reserve;
  task.job.network_width = network_width;
  task.job.network_limit = network_limit;
  task.job.network_budget = network_budget;
  task.job.network_screen_limit = network_screen_limit;
  task.job.equiv_limit = equiv_limit;
  task.job.compact_in = compact_in;
  task.job.compact_out = compact_out;
  task.job.reactivate = reactivate;
  task.job.carry = carry;
  task.job.devex = devex;
  task.job.archive_path = archive;
  task.job.archive_limit = archive_limit;
  task.job.archive_out = archive_out;
  task.job.exchange_passes = exchange_passes;
  task.job.exchange_limit = exchange_limit;
  task.job.growth_passes = growth_passes;
  task.job.growth_width = growth_width;
  task.job.growth_limit = growth_limit;
  task.job.growth_seed = growth_seed;
  task.job.parity_passes = parity_passes;
  task.job.parity_limit = parity_limit;
  task.job.converge = converge;
  task.job.projection_path = projections;
  task.job.proj_limit = projection_limit;
  task.job.target_n = target_n;
  task.job.target_d = target_d;
  task.job.round_path = rounded;
  task.job.warm_path = warm;
  task.job.mod_passes = mod_passes;
  task.job.mod_limit = mod_limit;
  task.job.diversity_passes = diversity_passes;
  task.job.diversity_width = diversity_width;
  task.job.diversity_starts = diversity_starts;
  task.job.separation_passes = separation_passes;
  task.job.separate_projections = separate_projections;
  task.job.mode = mode;
  task.job.bank_in = bank_in;
  task.job.bank_out = bank_out;
  task.job.tips = tips;
  task.job.panels = panels;
  const bool ok = task.run(argv, argc == 13 ? argv[12] : nullptr);
  if (!ok && !task.limited())
    return invalid(diagnostics, task.err.code == errc::none ? "receipt rejected" : task.err.message);
  return task.report(output, ok) ? 0 : 2;
}
} // namespace matsen::larch3
