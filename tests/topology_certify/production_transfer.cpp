#include "../../src/topology_certify_transfer.hpp"
#include "../../src/topology_certify_verify_internal.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

namespace {
using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "production transfer %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

// A syntactically sealed hint frame, deliberately NOT a valid proof. The
// block floors, donor payment and weighted excesses are all fabricated.
void donor(const char* path, unsigned site = 3, bool seal = true, unsigned width = 4) {
  FILE* f = fopen(path, "w");
  CHECK(f);
  CHECK(fprintf(f,
      "topology_certify S proof_version=5 accepted=1 lower_available=1 upper_available=0 ua_available=0 "
      "target_available=0 globally_optimal=0 gap_available=0 identity_available=1 source_pin_available=0 "
      "witness_pin_available=0 plan_available=0 source_total_available=0 source_ua_available=0 "
      "source_total=0 source_actual_ua=0 lower_bound=999 upper_bound=0 actual_ua=0 target=0 leaves=16 "
      "sites=%u active_sites=4 distinct_floor=4 cover_floor=0 gap=0 site_coordinate_base=1 leaf_rank_base=0 "
      "scope=all_topologies scoring=unit_free_internal_fixed_reference_ua status=bounded incumbent=none "
      "observations_sha256=aa%062d reference_sha256=bb%062d work=10 choice_rows=0 pair_rows=0 group_rows=0 "
      "complement_site_rows=0 trial_rows=0 stage_rows=0 multiblock_rows=0 multiblock_pair_rows=0 "
      "structural_rows=2 structural_rank_rows=0 structural_clause_rows=0 structural_cut_rows=0 "
      "structural_allocation_rows=0 structural_binding_rows=0 weight_rows=%u weight_marker_rows=0 "
      "weight_component_rows=0 weight_selection_rows=0 weight_dual_rows=0 weight_bank_rows=0 "
      "weight_congruence_rows=0 reprice_rows=0 refinement_rows=0 complement_components_rows=0 "
      "complement_component_rows=0 continuation_rows=0 hybrid_rows=1\n"
      "topology_certify_connector S domain=full\ntopology_certify_connector S domain=retained\n"
      "topology_certify_mixed S domain=full\ntopology_certify_mixed S domain=complement\n"
      "topology_certify_structural_block S ordinal=0 width=2 lower=999\n"
      "topology_certify_structural_site S block=0 ordinal=0 site=2\n"
      "topology_certify_structural_site S block=0 ordinal=1 site=1\n"
      "topology_certify_structural_block S ordinal=1 width=2 lower=999\n"
      "topology_certify_structural_site S block=1 ordinal=0 site=4\n"
      "topology_certify_structural_site S block=1 ordinal=1 site=3\n",
      width, 0, 0, width == 4 ? 3 : width * (width - 1) / 2) > 0);
  unsigned i{};
  const auto emit = [&](unsigned a, unsigned b, unsigned c = 0) {
    const unsigned coordinates[]{a, b, c};
    const unsigned n = c ? 3 : 2;
    CHECK(fprintf(f, "topology_certify_weight_row S ordinal=%u count=%u kind=0 numerator=999 denominator=1\n",
                  i, n) > 0);
    for (unsigned j = 0; j < n; ++j)
      CHECK(fprintf(f, "topology_certify_weight_site S row=%u ordinal=%u site=%u numerator=1 denominator=1\n",
                    i, j, coordinates[j]) > 0);
    ++i;
  };
  if (width == 4) {
    emit(1, 2);
    emit(1, site);
    emit(1, 2, 3);
  } else {
    for (unsigned a = 1; a < width; ++a)
      for (unsigned b = a + 1; b <= width; ++b) emit(a, b);
  }
  CHECK(fputs("topology_certify_hybrid S ordinal=0 kind=q index=4 n=999 d=1 "
              "terms=0:0,0:1,0:2,0:3,1:1,2:2\n", f) >= 0);
  if (seal) CHECK(fputs("topology_certify_end S work=10\n", f) >= 0);
  CHECK(fclose(f) == 0);
}

void exercise(const char* path) {
  memory_budget memory{1 << 24};
  constexpr uint64_t full = 10'000'000;
  topology_bound_meter work{full};
  error err{};
  topology_bound_column cols[4]{};
  topology_bound_deviation deviations[4][8]{};
  for (size_t s = 0; s < 4; ++s) {
    size_t n{};
    for (size_t i = 0; i < 16; ++i)
      if (i & (1u << s)) deviations[s][n++] = {i, 2};
    cols[s] = {deviations[s], n, 1};
  }
  topology_bound_input input{cols, 4, 16};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t pair[]{1, 2};
  CHECK(price_topology_weighted_projection(input, pair, 2, weights, memory, work, err));
  claim old{};
  old.identity = true;
  old.sites = 4;
  old.leaves = 16;
  old.observation.bytes[0] = 0xaa;
  old.reference.bytes[0] = 0xbb;
  hybrid_repack opt{memory};
  CHECK(opt.dual.resize(4, err));
  wide_recipe batch{memory};
  transfer_report report{};
  const auto transfer = [&](uint64_t cap = 10) {
    err = {};
    return transfer_projections(input, old, path, weights, opt, cap, memory, work, batch, report, err);
  };
  donor(path);
  work = topology_bound_meter{full};
  CHECK(transfer());
  const auto ordinary_cost = work.used;
  CHECK(report.bytes && report.supports == 6 && report.proposed == 4 && report.shapes == 1 &&
        report.skipped == 2 && report.violated == 4 && !report.truncated);
  CHECK(batch.cuts.empty() && batch.selection.empty() && batch.inputs.empty());
  hybrid_bank bank{memory};
  CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                          batch.labels.data(), batch.labels.size(), memory, work, bank, err));
  CHECK(bank.rows.size() == 4 && bank.rows[0].rhs == 4);
  for (size_t j = 1; j < 4; ++j) CHECK(bank.rows[j].rhs == 1);
  // An exact shape or connector already present in the resumed bank
  // must not consume any minibatch slots. A weaker P5 can still improve.
  wide_recipe retained = static_cast<wide_recipe&&>(batch);
  batch = wide_recipe{memory};
  transfer_session duplicate{memory};
  duplicate.bind(retained);
  CHECK(transfer_projections(input, old, path, weights, opt, 32, memory, work, batch, report, err, &duplicate));
  CHECK(!report.proposed && !report.shapes && !duplicate.next(0, full));
  retained.primitives[0].kind = hybrid_kind::diversity;
  --retained.primitives[0].index;
  CHECK(build_hybrid_rows(input, structure, weights, retained.primitives.data(), retained.primitives.size(),
                          retained.labels.data(), retained.labels.size(), memory, work, bank, err));
  transfer_session upgrade{memory};
  upgrade.bind(retained);
  CHECK(transfer_projections(input, old, path, weights, opt, 32, memory, work, batch, report, err, &upgrade));
  CHECK(report.proposed == 1 && !report.shapes && batch.primitives[0].index == 4);
  // The target recomputes 8 distinct tuples minus UA minus three singleton
  // floors. Neither the donor's debit nor its stated payment survives.
  CHECK(transfer(1) && report.proposed == 1 && batch.primitives[0].kind == hybrid_kind::connector);
  CHECK(batch.primitives[0].index == 4);
  ++batch.primitives[0].index;
  CHECK(!build_hybrid_rows(input, structure, weights, batch.primitives.data(), 1, batch.labels.data(),
                           batch.labels.size(), memory, work, bank, err));
  opt.dual[2] = 1;
  opt.dual[3] = 0.25;
  CHECK(transfer() && report.proposed == 3 && report.violated == 2);
  ++old.reference.bytes[0];
  CHECK(!transfer() && err.code == errc::malformed && batch.primitives.empty());
  --old.reference.bytes[0];
  ++old.observation.bytes[0];
  CHECK(!transfer() && err.code == errc::malformed && batch.labels.empty());
  --old.observation.bytes[0];
  donor(path, 5);
  CHECK(!transfer() && err.code == errc::malformed && !report.proposed);
  donor(path, 3, false);
  CHECK(!transfer() && err.code == errc::malformed);
  donor(path);
  CHECK(transfer());
  // Sweep private pricing boundaries. Any successful truncated batch
  // must be consumable by the regular replay with no unfinished terms.
  bool partial{};
  for (auto bound = ordinary_cost; bound > ordinary_cost / 2 && !partial; bound -= 64) {
    work = topology_bound_meter{bound};
    if (!transfer()) {
      CHECK(work.stop == topology_bound_stop::work_limit && batch.primitives.empty());
      continue;
    }
    CHECK(work.stop == topology_bound_stop::none && work.used <= bound && work.limit == bound);
    if (!report.truncated || !report.proposed) continue;
    topology_bound_meter replay{full};
    CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                            batch.labels.data(), batch.labels.size(), memory, replay, bank, err));
    partial = true;
  }
  CHECK(partial);
  work = topology_bound_meter{8};
  CHECK(!transfer() && work.stop == topology_bound_stop::work_limit && batch.primitives.empty());
  work = topology_bound_meter{full};
  work.deadline_ns = 1;
  CHECK(!transfer() && work.stop == topology_bound_stop::deadline && batch.labels.empty());
}
// Ten copies of each character. There are 600 crossing pairs, one
// already proved in the target, plus the donor's weighted shape.
void minibatches(const char* path) {
  constexpr uint64_t full = 10'000'000;
  memory_budget memory{1 << 24};
  topology_bound_meter work{full};
  error err{};
  topology_bound_column cols[40]{};
  topology_bound_deviation deviations[4][8]{};
  for (size_t s = 0; s < 4; ++s) {
    size_t n{};
    for (size_t i = 0; i < 16; ++i)
      if (i & (1u << s)) deviations[s][n++] = {i, 2};
    for (size_t j = s; j < 40; j += 4) cols[j] = {deviations[s], n, 1};
  }
  topology_bound_input input{cols, 40, 16};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  CHECK(initialize_topology_weighted(input, weights, memory, work, err));
  const uint64_t pair[]{1, 2};
  CHECK(price_topology_weighted_projection(input, pair, 2, weights, memory, work, err));
  claim old{};
  old.identity = true;
  old.sites = 40;
  old.leaves = 16;
  old.observation.bytes[0] = 0xaa;
  old.reference.bytes[0] = 0xbb;
  hybrid_repack opt{memory};
  CHECK(opt.dual.resize(40, err));
  opt.dual[39] = 2;
  wide_recipe batch{memory};
  transfer_report report{};
  const auto issue = [&](transfer_session& cache, uint64_t cap) {
    work = topology_bound_meter{full};
    err = {};
    return transfer_projections(input, old, path, weights, opt, cap, memory, work, batch, report, err, &cache);
  };
  donor(path, 3, true, 40);
  transfer_session adaptive{memory};
  CHECK(!adaptive.next(8, full) && !adaptive.next(0, 0));
  for (const unsigned cap : {32U, 128U, 512U}) {
    transfer_session fixed{memory};
    CHECK(fixed.next(cap, full) == cap && issue(fixed, cap) && report.proposed == cap);
    fixed.observe(cap, cap, work.used, 100, 101, 100, 1, 101, 1);
    CHECK(!fixed.next(cap, full));
  }
  // Controlled feedback exposes both fractional progress and a stagnant fit.
  transfer_session stalled{memory};
  CHECK(issue(stalled, 32));
  stalled.observe(32, 1, work.used, 100, 100, 999, 10, 100, 1);
  CHECK(stalled.next(0, full) == 32);
  CHECK(issue(stalled, 32));
  stalled.observe(32, 1, work.used, 100, 100, 100, 1, 100, 1);
  CHECK(!stalled.next(0, full));
  transfer_session unpaid{memory};
  CHECK(issue(unpaid, 32));
  unpaid.observe(32, 0, work.used, 100, 101, 100, 1, 101, 1);
  CHECK(!unpaid.next(0, full));
  bool seen[41][41]{};
  const auto replay = [&]() {
    topology_bound_meter meter{full};
    hybrid_bank bank{memory};
    CHECK(build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                            batch.labels.data(), batch.labels.size(), memory, meter, bank, err));
    CHECK(bank.rows.size() == report.proposed);
    size_t recovered{};
    for (const auto& p : batch.primitives) {
      const auto i = batch.labels[p.first + p.count - 2].block;
      const auto j = batch.labels[p.first + p.count - 1].block;
      CHECK(i && i < j && j <= 40 && !seen[i][j]);
      seen[i][j] = true;
      recovered += j == 40;
    }
    return recovered;
  };
  CHECK(adaptive.next(0, full) == 32 && issue(adaptive, 32));
  CHECK(report.bytes && report.proposed == 32 && report.priced == 781 && !report.truncated);
  const auto initial = work.used;
  CHECK(!replay() && !adaptive.next(0, full));
  adaptive.observe(32, 8, initial, 100, 101, 100, 1, 101, 1);
  CHECK(!adaptive.next(0, initial) && adaptive.next(0, 2 * initial) == 32);
  CHECK(adaptive.next(0, 8 * initial) == 128);
  // A limited private pricing slice retains completed work only. The
  // next batch resumes at the first unfinished item and reprices the rest.
  transfer_session partial{memory};
  work = topology_bound_meter{initial};
  CHECK(transfer_projections(input, old, path, weights, opt, 32, memory, work, batch, report, err, &partial));
  CHECK(report.truncated && report.proposed == 32 && work.used <= initial);
  const auto priced = report.priced;
  partial.observe(32, 8, work.used, 100, 101, 100, 1, 101, 1);
  CHECK(issue(partial, 128) && !report.truncated && !report.bytes && report.reused);
  CHECK(report.priced && report.priced + priced == 781);
  partial.observe(128, 24, 3 * initial, 101, 102, 101, 1, 102, 1);
  CHECK(partial.next(0, 100 * initial) == 32); // fading gain per work
  ++old.reference.bytes[0];
  CHECK(!issue(partial, 32) && batch.primitives.empty() && err.code == errc::malformed);
  --old.reference.bytes[0];

  // A changed file cannot replace the frozen donor mid-loop. The new
  // prices bring all 30 previously slack supports touching site 40 back.
  donor(path, 5, false);
  for (auto& x : opt.dual) x = 0.25;
  opt.dual[39] = 0;
  CHECK(issue(adaptive, 128));
  CHECK(!report.bytes && !report.priced && report.reused == 568 && report.proposed == 128);
  CHECK(work.used < initial && replay() == 30);
  adaptive.observe(128, 24, work.used, 101, 102, 101, 1, 102, 1);
  CHECK(adaptive.next(0, full) == 512 && issue(adaptive, 512));
  CHECK(!report.priced && report.reused == 440 && report.proposed == 440 && !replay());
  adaptive.observe(440, 220, work.used, 102, 103, 102, 1, 103, 1);
  CHECK(!adaptive.next(0, full));
  transfer_session fresh{memory};
  CHECK(!issue(fresh, 32) && batch.primitives.empty() && err.code == errc::malformed);
}
} // namespace

int main() {
  char path[] = "/tmp/larch3-transfer-XXXXXX";
  const auto fd = mkstemp(path);
  CHECK(fd >= 0 && !close(fd));
  exercise(path);
  minibatches(path);
  CHECK(!remove(path));
}
