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
      (verified.proof_version != 2 && verified.proof_version != 3 && verified.proof_version != 5))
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
    report.conflicts = job.conflict_pairs + job.conflict_triangles;
    report.cuts = job.cuts;
    report.exchanges = job.exchange_kept;
    report.branch_nodes = branch.nodes;
    report.branch_leaves = branch.leaves;
    report.branch_proved = branch.proved;
    report.limited = branch.limited || prior.status == topology_receipt_status::unresolved ||
                     search.stop != topology_bound_stop::none || err.code == errc::resource_limit;
  }
  // The parent meter has not advanced during the private search. Account
  // before polling its stop token, including when a deadline was reached.
  work.used += search.used;
  if (!work.take(0)) return false;
  if (!completed && !report.limited) return false;
  if (report.limited) err = {};
  if (saved.empty()) return true;
  if (!stage(candidate_path, saved, work, err)) return false;
  produced = true;
  return true;
}

} // namespace matsen::larch3
