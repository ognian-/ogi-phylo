#include "larch3_certificate_improve.hpp"
#include "larch3_joint_profile.hpp"
#include "topology_certify_branch.hpp"
#include "topology_certify_wide.hpp"

#include <larch3/graph.hpp>
#include <ogi/io/prepared_output.hpp>

namespace matsen::larch3 {
namespace {

// Staged paths are private to the outer certificate transaction. A successful
// write still has no standing until its separate verification has succeeded.
bool stage(const char* path, const buffer<uint8_t>& candidate, topology_bound_meter& work,
           error& err) noexcept {
  if (!work.take(candidate.size())) return false;
  uint8_t bytes[32768];
  ogi::io::prepared_output file{};
  if (file.open_exclusive(path, 0600) || file.bind_buffer({bytes, sizeof(bytes)}))
    return fail(err, errc::io, 0, "could not prepare stronger certificate");
  for (size_t i = 0; i < candidate.size();) {
    const auto left = candidate.size() - i;
    const auto n = left < sizeof(bytes) ? left : sizeof(bytes);
    if (!work.take(0)) return false;
    if (file.raw({candidate.data() + i, n}))
      return fail(err, errc::io, i, "could not write stronger certificate");
    i += n;
  }
  if (file.finish()) return fail(err, errc::io, 0, "could not finish stronger certificate");
  return work.take(0);
}

} // namespace

bool improve_certificate(const certificate_options& staged, const topology_receipt_verification& verified,
                         const char* candidate_path, topology_bound_meter& work, memory_budget& memory,
                         bool& produced, error& err, certificate_improvement_report& report) noexcept {
  using namespace topology_receipt_detail;
  produced = false;
  report = {};
  err = {};
  if (verified.status != topology_receipt_status::verified || !verified.lower_available)
    return fail(err, errc::malformed, 0, "missing verified starting bound");
  if (verified.globally_optimal || staged.plan || !staged.improve ||
      (verified.proof_version != 2 && verified.proof_version != 3 && verified.proof_version != 5 &&
       verified.proof_version != 6 && verified.proof_version != 7))
    return true;
  if (!work.take(0)) return false;

  // Preserve a small publication allowance. Even on exhausted discovery,
  // bill every unit used by intake, premise replay, and tentative emissions.
  const auto left = work.limit - work.used;
  topology_bound_meter search{left - left / 16};
  search.cancellation = work.cancellation;
  if (work.deadline_ns) {
    const auto now = clock_ns();
    if (!now || now >= work.deadline_ns) return work.take(0);
    search.deadline_ns = work.deadline_ns - (work.deadline_ns - now) / 16;
  }
  buffer<uint8_t> saved{memory, true};
  bool completed{};
  {
    graph source{}, tree{};
    const auto* witness = staged.witness ? &tree : nullptr;
    topology_receipt_verification prior{};
    branch_report branch{memory};
    automatic_widening automatic{saved, branch};
    automatic.source = &source;
    automatic.witness = witness;
    automatic.prior_state = staged.prior_state;
    automatic.next_state = staged.next_state;
    automatic.branch_percent = staged.branch_percent;
    automatic.options = staged.campaign;
    automatic.details.temporal.policy = staged.campaign.probe;
    automatic.details.activation.mode = staged.campaign.activation;
    automatic.details.prefix = staged.campaign.prefix;
    automatic.details.paired_basis = staged.campaign.paired_basis;
    if (staged.campaign.donor_batch != UINT64_MAX)
      automatic.details.donor_batch = staged.campaign.donor_batch;
    automatic.details.diagnostic = staged.campaign.attribute;
    wide_job job{memory};
    job.automatic = &automatic;
    job.carry = true;
    job.devex = true;
    job.converge = true;
    job.residue_threshold = true;
    job.connectors = true;
    job.conflicts = true;
    job.shapes = true;
    job.pivot_override = search.limit >= 32'000'000'000ULL ? 65536 : 16384;
    const bool ok = load_joint_graph(staged.source, source, memory, search, err) &&
                    (!witness || load_joint_graph(staged.witness, tree, memory, search, err)) &&
                    discover_from_receipt(source, witness, staged.proof, memory, search, prior, job, err);
    completed = ok && prior.status == topology_receipt_status::verified;
    if (completed && (!prior.lower_available || prior.lower_bound != verified.lower_bound))
      completed = fail(err, errc::invalid_graph, 0, "starting certificate changed during discovery");
    report.solves = job.solves;
    report.pivots = job.pivots;
    report.growth = job.growth_kept;
    report.projections = job.separated_kept + automatic.adaptive;
    report.shapes = job.shape_added;
    report.conflicts = job.conflict_pairs + job.conflict_triangles + job.joint_added +
                       automatic.details.experiments.fixing.crossings;
    report.joint_work = job.joint_work;
    report.joint_triples = job.joint_triples;
    report.joint_quartets = job.joint_quartets;
    report.joint_mixed = job.joint_mixed;
    report.joint_added = job.joint_added;
    report.joint_stops = job.joint_stops;
    report.cuts = job.cuts;
    report.exchanges = job.exchange_kept;
    report.restored = automatic.restored;
    report.checkpointed = automatic.checkpointed;
    report.skipped_state = automatic.skipped_state;
    report.start_pass = automatic.start_pass;
    report.passes = automatic.passes;
    report.state_rows = automatic.state_rows;
    report.state_work = automatic.state_work;
    report.active = automatic.bank_active;
    report.carry = job.carry_restores;
    report.zero_basic = job.carry_zero;
    report.growth_starts = job.growth_starts;
    report.recovered = automatic.recovered;
    report.components = automatic.components;
    report.component_offers = automatic.component_offers;
    report.dormant = automatic.dormant;
    report.lp_restored = automatic.lp_restored;
    report.exact_restored = automatic.exact_restored;
    report.incidence = job.added;
    report.widest = job.widest;
    report.pair_probes = automatic.pair_probes;
    report.triple_probes = automatic.triple_probes;
    report.pairs = automatic.complements;
    report.triples = automatic.triples;
    report.survivors_cut = automatic.survivors_cut;
    report.survivors = automatic.survivors;
    report.network_probes = job.network_probes;
    report.network_raised = job.network_raised;
    report.network_work = job.network_work;
    report.wedges = automatic.wedges;
    report.wedge_checks = automatic.wedge_checks;
    report.repriced = automatic.repriced;
    report.stronger = automatic.stronger;
    report.aliases = automatic.aliases;
    report.regrown_checked = automatic.regrown_checked;
    report.regrown_probed = automatic.regrown_probed;
    report.regrown_offered = automatic.regrown_offered;
    report.pack_n = job.pack_n;
    report.pack_d = job.pack_d;
    report.pack_extra = job.pack_extra;
    report.branch_work = automatic.branch_work;
    report.branch_percent = automatic.branch_percent == UINT64_MAX ? 0 : automatic.branch_percent;
    report.branch_reserved_ns = automatic.reserved_ns;
    report.branch_reserved_work = automatic.reserved_work;
    report.branch_ns = automatic.branch_ns;
    report.seeded = automatic.seeded;
    report.branch_timeout = automatic.branch_timeout;
    report.interrupted_round = automatic.interrupted_round;
    report.reused_splits = branch.reused_splits;
    report.reused_leaves = branch.reused_leaves;
    report.branch_nodes = branch.nodes;
    report.branch_leaves = branch.leaves;
    report.branch_proved = branch.proved;
    report.details = automatic.details;
    report.details.snapshot_pass = automatic.rounds_saved;
    report.details.checkpoint_repeats = branch.checkpoint_repeats;
    report.details.checkpoint_savings = branch.checkpoint_savings;
    report.details.log_nodes = branch.checkpoint_nodes;
    report.details.log_leaves = branch.checkpoint_leaves;
    report.details.log_bytes = branch.checkpoint_bytes;
    report.details.log_advanced = branch.checkpoint_advanced;
    report.details.log_saturated = branch.checkpoint_saturated;
    report.details.log_truncated = branch.checkpoint_truncated;
    report.limited = branch.limited || automatic.interrupted_round ||
                     prior.status == topology_receipt_status::unresolved ||
                     search.stop != topology_bound_stop::none || err.code == errc::resource_limit;
  }
  // The parent meter has not advanced during the private search. Account
  // before polling its stop token, including when a deadline was reached.
  work.used += search.used;
  if (!work.take(0)) return false;
  if (!completed && err.code != errc::none && err.code != errc::resource_limit) {
    report.limited = false;
    return false;
  }
  if (!completed && !report.limited) return false;
  if (report.limited) err = {};
  if (saved.empty()) return true;
  if (!stage(candidate_path, saved, work, err)) return false;
  produced = true;
  return true;
}

} // namespace matsen::larch3
