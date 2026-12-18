// Read-only adapter for R12 artifacts produced before HISTORY.tsv existed.
// Reconstruct coefficients and the old payment slate. No new solve and no
// attempt to synthesize historical covers from a later checkpoint.
#include "larch3_certificate_cli.hpp"
#include "topology_certify_dependencies.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_wide.hpp"
#include <larch3/larch3_workspace.hpp>
#include <stdio.h>
#include <sys/resource.h>
using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

static void hex(const ogi::sha256_digest &d) {
  for (auto v : d.bytes)
    printf("%02x", v);
}
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      fprintf(stderr, "archive reconstruction failed on line %d: %s\n",        \
              __LINE__, #x);                                                   \
      return 1;                                                                \
    }                                                                          \
  } while (0)
int main(int argc, char **argv) {
  CHECK(argc == 3 || argc == 4);
  memory_budget memory{4096ULL << 20};
  topology_bound_meter work{240'000'000'000ULL};
  bool witness{}, plan{};
  error err{};
  verified_opening v{memory};
  discovery_state d{memory};
  CHECK(open_refit_input(argv[1], v, witness, plan, memory, work, err));
  auto &r = d.rows;
  auto &b = d.bank;
  if (argc == 4) {
    // Historical BANK1 input. Rebuild every premise, then check the support
    // of the accompanying standalone proof on that same bank.
    auto reconstruct = [&](wide_recipe &rows, hybrid_bank &bank) {
      if (!build_hybrid_rows(v.input, v.structure, v.weights,
                             rows.primitives.data(), rows.primitives.size(),
                             rows.labels.data(), rows.labels.size(), memory,
                             work, bank, err, nullptr, nullptr,
                             rows.primitives.data(), rows.primitives.size()))
        return false;
      for (auto &c : rows.cuts)
        if (!append_hybrid_cut(bank, rows.inputs.data() + c.first, c.count,
                               c.divisor, memory, work, err))
          return false;
      return true;
    };
    wide_job job{memory};
    wide_recipe decoded{memory};
    hybrid_bank packed{memory};
    CHECK(resume_counter(argv[3], r, job, work, err, true));
    CHECK(reconstruct(r, b) && snapshot_counter(b, r, job, work, err));
    CHECK(decoded.decode(v.proof, memory, work, err) &&
          reconstruct(decoded, packed));
    CHECK(restore_selection(packed, decoded, b, r, memory, work, err));
    CHECK(check_hybrid_packing(b, {r.selection.data(), r.selection.size()},
                               memory, work, d.packing, err));
  } else {
    char state[4096];
    int n = snprintf(state, sizeof state, "%s/discovery.bin", argv[1]);
    CHECK(n > 0 && size_t(n) < sizeof state);
    CHECK(load_discovery(state, v.expected, v.input, v.structure, v.weights, d,
                         memory, work, err));
  }
  CHECK(!r.selection.empty() && d.packing.denominator);
  printf("H\t1\tarchive\t");
  hex(v.expected.observation);
  putchar('\t');
  hex(v.expected.reference);
  printf("\t%zu\t%zu\t%lu\t1\n", b.sites, v.input.leaves, b.base);
  const size_t np = r.primitives.size();
  printf("P\t0\t%s\t%zu\t%zu\t%zu\n", argv[2], b.columns, np, r.cuts.size());
  size_t offset = b.sites;
  for (size_t j = 0; j < v.structure.blocks.size(); ++j) {
    auto &a = v.structure.blocks[j];
    printf("B\t0\t%zu\t%zu\t%lu\t", j, offset, a.distinct);
    for (size_t i = 0; i < a.block.count; ++i)
      printf("%s%lu", i ? "," : "", a.block.sites[i]);
    putchar('\n');
    offset += a.distinct;
  }
  CHECK(offset == b.columns);
  for (size_t j = 0; j < b.rows.size(); ++j) {
    const auto &row = b.rows[j];
    printf("R\t-1\t0\t%c%zu\t%u\t%lu\t%lu\t%lu\t", j < np ? 'p' : 'g',
           j < np ? j : j - np, j < np ? unsigned(r.primitives[j].kind) : 14u,
           j < np ? r.primitives[j].index : r.cuts[j - np].divisor, row.rhs,
           row.divisor);
    if (!row.count)
      putchar('-');
    for (size_t i = 0; i < row.count; ++i) {
      auto c = b.coefficients[row.first + i];
      printf("%s%zu:%ld", i ? "," : "", c.column, c.value);
    }
    putchar('\t');
    if (j >= np) {
      auto &cut = r.cuts[j - np];
      for (size_t i = 0; i < cut.count; ++i) {
        auto dep = r.inputs[cut.first + i];
        printf("%sp%zu:%lu", i ? "," : "", dep.row, dep.multiplier);
      }
    } else
      putchar('-');
    puts("\t-");
  }
  for (const auto &a : r.selection)
    printf("M\t-1\t0\t%c%zu\t%lu\t%lu\n", a.row < np ? 'p' : 'g',
           a.row < np ? a.row : a.row - np, a.weight.numerator,
           a.weight.denominator);
  puts("E\t0");
  CHECK(!ferror(stdout) && !fflush(stdout));
  rusage u{};
  CHECK(!getrusage(RUSAGE_SELF, &u));
  fprintf(stderr, "%lu\t%lu\t%ld\t%ld\t%ld\n", work.used, memory.peak(),
          u.ru_maxrss, u.ru_utime.tv_sec * 1000000 + u.ru_utime.tv_usec,
          u.ru_stime.tv_sec * 1000000 + u.ru_stime.tv_usec);
}
