// One immutable bank per process. Open and verify the proof, reconstruct
// its checkpoint or its literal support, then emit the forensic ledger.
// No mutation, discovery, refitting or branch search is invoked.
#include "larch3_certificate_cli.hpp"
#include "topology_certify_attachment.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_discovery_state.hpp"
#include "topology_certify_growth.hpp"
#include "topology_certify_hybrid_rows.hpp"
#include "topology_certify_network.hpp"
#include "topology_certify_verify_internal.hpp"
#include "topology_certify_wide_write.hpp"

#include <stdio.h>
#include <string.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
using namespace matsen::larch3::topology_receipt_detail;

bool append(void *file, ogi::string_view bytes) noexcept {
  return fwrite(bytes.data(), 1, bytes.size(), static_cast<FILE *>(file)) == bytes.size();
}

// Pin the old assignment to rows, changing only proposed projection
// debits. No chart estimate is accepted here without proof reconstruction.
bool fixed_payments(verified_opening &v, bool raise, memory_budget &memory, topology_bound_meter &work,
                    error &err) {
  wide_recipe r{memory};
  hybrid_bank bank{memory};
  size_t rows, paid;
  if (scanf("%zu %zu", &rows, &paid) != 2 || rows != 307 || paid != 164) return false;
  for (size_t j = 0; j < rows; ++j) {
    size_t kind, count;
    uint64_t index, upgrade;
    if (scanf("%zu %lu %zu %lu", &kind, &index, &count, &upgrade) != 4 || kind > 14 || count > rows)
      return false;
    auto tag = hybrid_kind(kind);
    if (raise && upgrade) {
      if (!is_projection(tag) || upgrade <= index) return false;
      tag = hybrid_kind::network;
      index = upgrade;
    }
    if (kind == 14) {
      if (!r.cuts.push({r.inputs.size(), count, index}, err)) return false;
    } else if (!r.cuts.empty() || !r.primitives.push({tag, index, count ? r.labels.size() : 0, count}, err))
      return false;
    for (size_t i = 0; i < count; ++i) {
      uint64_t a, b;
      if (scanf("%lu %lu", &a, &b) != 2) return false;
      if (kind == 14 ? !r.inputs.push({size_t(a), b}, err) : !r.labels.push({a, b}, err)) return false;
    }
  }
  for (size_t i = 0; i < paid; ++i) {
    size_t row;
    uint64_t n, d;
    if (scanf("%zu %lu %lu", &row, &n, &d) != 3 || !r.selection.push({row, {n, d}}, err)) return false;
  }
  if (!build_hybrid_rows(v.input, v.structure, v.weights, r.primitives.data(), r.primitives.size(),
                         r.labels.data(), r.labels.size(), memory, work, bank, err, nullptr, nullptr,
                         r.primitives.data(), r.primitives.size()))
    return false;
  for (const auto &cut : r.cuts)
    if (!append_hybrid_cut(bank, r.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err))
      return false;
  hybrid_packing packing{memory};
  if (!check_hybrid_packing(bank, {r.selection.data(), paid}, memory, work, packing, err) ||
      !write_widened({stdout, append}, v.proof, v.expected, r, packing, 0, 0, memory, work, err))
    return false;
  fprintf(stderr, "fixed=%lu/%lu lower=%lu work=%lu\n", packing.numerator, packing.denominator, packing.lower,
          work.used);
  return !fflush(stdout) && !ferror(stdout);
}

// Price a sealed native menu without reading any historical support,
// historical debit, or target. The chart receives only the terminal words.
bool price_menu(topology_bound_input input, memory_budget &memory, topology_bound_meter &work, error &err) {
  puts("ordinal\tuses\tpaid\tprior\twidth\tcomponents\tcontact\tmetric\tchart\tcap\tcommon_work\tchart_work");
  size_t id, uses, paid, n;
  uint64_t prior;
  int fields;
  while ((fields = scanf("%zu %zu %zu %lu %zu", &id, &uses, &paid, &prior, &n)) == 5) {
    if (n < 2 || n > 32 || !prior) return false;
    uint64_t sites[32]{}, base{}, metric{};
    const auto start = work.used;
    for (size_t j = 0; j < n; ++j) {
      if (scanf("%lu", sites + j) != 1 || !sites[j] || sites[j] > input.sites ||
          (j && sites[j - 1] >= sites[j]))
        return false;
      const auto &c = input.columns[sites[j] - 1];
      if (!work.take(c.size + 1)) return false;
      unsigned states = c.reference_mask;
      for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
      base += __builtin_popcount(states) - 1;
    }
    topology_counted_block computed{memory};
    if (!count_topology_block(input, sites, n, memory, work, computed, err) ||
        !topology_structure_detail::metric_floor(computed, n, memory, work, metric, err))
      return false;
    const auto start_chart = work.used;
    topology_attachment_result bound{};
    if (computed.components <= 8 && computed.rows.size() <= 512 &&
        !topology_attachment_floor(computed.rows.data(), computed.rows.size(), n, memory, work, bound, err))
      return false;
    printf("%zu\t%zu\t%zu\t%lu\t%zu\t%zu\t%ld\t%ld\t%ld\t%u\t%lu\t%lu\n", id, uses, paid, prior, n,
           size_t(computed.components), long(computed.lower) - long(base), long(metric) - long(base),
           long(bound.lower) - long(base), unsigned(bound.capped), start_chart - start,
           work.used - start_chart);
  }
  return fields == EOF && !ferror(stdin) && !fflush(stdout) && !ferror(stdout);
}

bool extract(const char *root, const char *sidecar, topology_bound_meter &work, error &err) noexcept {
  memory_budget memory{4096ULL << 20};
  verified_opening v{memory};
  bool witness{}, plan{};
  if (!open_refit_input(root, v, witness, plan, memory, work, err)) return false;
  if (witness || plan || v.input.sites != 667 || v.input.leaves != 297)
    return fail(err, errc::unsupported, 0, "expected d10 single graph");
  const auto verified = work.used;
  if (sidecar && (!strcmp(sidecar, "--fixed") || !strcmp(sidecar, "--raised")))
    return v.expected.lower == 615 && fixed_payments(v, !strcmp(sidecar, "--raised"), memory, work, err);
  if (sidecar && !strcmp(sidecar, "--chart")) {
    if (v.expected.lower != 615 || !price_menu(v.input, memory, work, err)) return false;
    fprintf(stderr, "checked %lu verified=%lu pricing=%lu peak=%lu\n", v.expected.lower, verified,
            work.used - verified, memory.peak());
    return true;
  }
  discovery_state data{memory};
  auto &r = data.rows;
  auto &b = data.bank;
  if (sidecar) {
    if (!load_discovery(sidecar, v.expected, v.input, v.structure, v.weights, data, memory, work, err))
      return false;
  } else {
    if (v.expected.version != 6 || !r.decode(v.proof, memory, work, err) ||
        !build_hybrid_rows(v.input, v.structure, v.weights, r.primitives.data(), r.primitives.size(),
                           r.labels.data(), r.labels.size(), memory, work, b, err, nullptr, nullptr,
                           r.primitives.data(), r.primitives.size()))
      return false;
    for (const auto &cut : r.cuts)
      if (!append_hybrid_cut(b, r.inputs.data() + cut.first, cut.count, cut.divisor, memory, work, err))
        return false;
  }
  printf("H %zu %zu %zu %zu %zu %zu %lu %lu\n", b.sites, b.columns, b.rows.size(), v.weights.rows.size(),
         v.structure.blocks.size(), r.primitives.size(), v.expected.lower, v.expected.upper);
  for (size_t i = 0; i < b.sites; ++i) {
    const auto &col = v.input.columns[i];
    printf("S %zu %u %zu", i, unsigned(col.reference_mask), col.size);
    for (size_t j = 0; j < col.size; ++j)
      printf(" %lu %u", col.deviations[j].leaf, unsigned(col.deviations[j].mask));
    putchar('\n');
  }
  for (const auto &block : v.structure.blocks) {
    printf("B %lu %zu", block.distinct, size_t(block.block.count));
    for (size_t j = 0; j < block.block.count; ++j) printf(" %lu", block.block.sites[j] - 1);
    putchar('\n');
  }
  for (const auto &w : v.weights.rows) {
    printf("W %u %lu %lu %zu", unsigned(w.kind), w.excess.numerator, w.excess.denominator, w.count);
    for (size_t j = 0; j < w.count; ++j) {
      const auto &x = v.weights.coordinates[w.first + j];
      printf(" %lu %lu %lu", x.site - 1, x.factor.numerator, x.factor.denominator);
    }
    putchar('\n');
  }
  for (size_t i = 0; i < b.rows.size(); ++i) {
    const auto &row = b.rows[i];
    printf("R %zu %lu %lu %zu", i, row.rhs, row.divisor, row.count);
    for (size_t j = 0; j < row.count; ++j) {
      const auto &x = b.coefficients[row.first + j];
      printf(" %zu %ld", x.column, x.value);
    }
    if (i < r.primitives.size()) {
      const auto &p = r.primitives[i];
      printf(" %u %lu %zu", unsigned(p.kind), p.index, p.count);
      for (size_t j = 0; j < p.count; ++j) {
        const auto &x = r.labels[p.first + j];
        printf(" %lu %lu", x.block, x.tip);
      }
    } else {
      const auto &c = r.cuts[i - r.primitives.size()];
      printf(" 14 %lu %zu", c.divisor, c.count);
      for (size_t j = 0; j < c.count; ++j) {
        const auto &x = r.inputs[c.first + j];
        printf(" %zu %lu", x.row, x.multiplier);
      }
    }
    putchar('\n');
  }
  for (const auto &p : r.selection)
    printf("M %zu %lu %lu\n", p.row, p.weight.numerator, p.weight.denominator);
  const auto extracted = work.used;
  if (!sidecar) {
    // Historical diagnostics only. Price each retained operand using the
    // same contacts and metric as mutate_operands, without generating rows.
    buffer<uint8_t> cited{memory, true};
    if (!cited.resize(v.weights.rows.size(), err)) return false;
    for (const auto &p : r.primitives) {
      if (p.kind != hybrid_kind::cycle && p.kind != hybrid_kind::triple) continue;
      for (size_t j = 0; j < p.count; ++j) {
        const auto &x = r.labels[p.first + j];
        if (x.block >= cited.size() || x.tip >= cited.size()) return false;
        cited[x.block] = cited[x.tip] = 1;
      }
    }
    for (size_t i = 0; i < cited.size(); ++i) {
      if (!cited[i]) continue;
      uint64_t sites[topology_block_sites_max]{}, debit{}, base{}, metric{};
      size_t n{};
      topology_counted_block computed{memory};
      if (!projection_anchor(v.weights, i, sites, n, debit, work, err) || !n ||
          !count_topology_block(v.input, sites, n, memory, work, computed, err) ||
          !topology_structure_detail::metric_floor(computed, n, memory, work, metric, err))
        return false;
      for (size_t j = 0; j < n; ++j) {
        const auto &c = v.input.columns[sites[j] - 1];
        if (!work.take(c.size + 1)) return false;
        unsigned states = c.reference_mask;
        for (size_t k = 0; k < c.size; ++k) states |= c.deviations[k].mask;
        base += __builtin_popcount(states) - 1;
      }
      // Conditional rescue. Compare the cheap attachment chart to the
      // decision path for an explicit hybrid network target. Both start
      // at max(contact, metric), and are charged independently.
      uint64_t goal = base + debit, floor = computed.lower > metric ? computed.lower : metric;
      topology_attachment_result bound{};
      const auto chart = work.used;
      if (floor < goal && computed.components <= 8 && computed.rows.size() <= 512 &&
          !topology_attachment_floor(computed.rows.data(), computed.rows.size(), n, memory, work, bound, err))
        return false;
      const auto network = work.used;
      bool capped{};
      if (floor < goal && goal - (computed.rows.size() - 1) <= topology_network_arity + 1 &&
          !advance_hybrid_network(computed, n, goal, memory, work, floor, capped, err))
        return false;
      printf("G %zu %lu %zu %lu %lu %zu %lu %u %lu %lu %u %lu\n", i, base, computed.rows.size(),
             computed.lower, metric, size_t(computed.components), bound.lower, unsigned(bound.capped),
             network - chart, floor, unsigned(capped), work.used - network);
    }
  }
  printf("E %zu\n", r.selection.size());
  fprintf(stderr, "checked %lu rows=%zu verified=%lu reconstruction=%lu prices=%lu peak=%lu\n",
          v.expected.lower, b.rows.size(), verified, extracted - verified, work.used - extracted,
          memory.peak());
  return !fflush(stdout) && !ferror(stdout);
}
} // namespace

int main(int argc, char **argv) {
  if (argc != 2 && argc != 3) return 2;
  topology_bound_meter work{120'000'000'000ULL};
  error err{};
  if (!extract(argv[1], argc == 3 ? argv[2] : nullptr, work, err)) {
    fprintf(stderr, "rejected at %lu units, code %u, %s\n", work.used, unsigned(err.code), err.message);
    return 1;
  }
}
