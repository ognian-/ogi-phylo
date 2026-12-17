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
void donor(const char* path, unsigned site = 3, bool seal = true) {
  FILE* f = fopen(path, "w");
  CHECK(f);
  CHECK(fprintf(f,
      "topology_certify S proof_version=5 accepted=1 lower_available=1 upper_available=0 ua_available=0 "
      "target_available=0 globally_optimal=0 gap_available=0 identity_available=1 source_pin_available=0 "
      "witness_pin_available=0 plan_available=0 source_total_available=0 source_ua_available=0 "
      "source_total=0 source_actual_ua=0 lower_bound=999 upper_bound=0 actual_ua=0 target=0 leaves=16 "
      "sites=4 active_sites=4 distinct_floor=4 cover_floor=0 gap=0 site_coordinate_base=1 leaf_rank_base=0 "
      "scope=all_topologies scoring=unit_free_internal_fixed_reference_ua status=bounded incumbent=none "
      "observations_sha256=aa%062d reference_sha256=bb%062d work=10 choice_rows=0 pair_rows=0 group_rows=0 "
      "complement_site_rows=0 trial_rows=0 stage_rows=0 multiblock_rows=0 multiblock_pair_rows=0 "
      "structural_rows=2 structural_rank_rows=0 structural_clause_rows=0 structural_cut_rows=0 "
      "structural_allocation_rows=0 structural_binding_rows=0 weight_rows=3 weight_marker_rows=0 "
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
      "topology_certify_structural_site S block=1 ordinal=1 site=3\n", 0, 0) > 0);
  const unsigned coordinates[][3]{{1, 2}, {1, site}, {1, 2, 3}};
  for (unsigned i = 0; i < 3; ++i) {
    const unsigned n = i == 2 ? 3 : 2;
    CHECK(fprintf(f, "topology_certify_weight_row S ordinal=%u count=%u kind=0 numerator=999 denominator=1\n",
                  i, n) > 0);
    for (unsigned j = 0; j < n; ++j)
      CHECK(fprintf(f, "topology_certify_weight_site S row=%u ordinal=%u site=%u numerator=1 denominator=1\n",
                    i, j, coordinates[i][j]) > 0);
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
} // namespace

int main() {
  char path[] = "/tmp/larch3-transfer-XXXXXX";
  const auto fd = mkstemp(path);
  CHECK(fd >= 0 && !close(fd));
  exercise(path);
  CHECK(!remove(path));
}
