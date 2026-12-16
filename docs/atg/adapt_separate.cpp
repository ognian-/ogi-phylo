// Research driver for the production separator. Read a sparse observation
// matrix and one advisory LP point, then reconstruct the proposed rows on the
// original site basis. No objective claim or weights are accepted here.
#include <stdio.h>

#include "topology_certify_shape_search.hpp"

using namespace matsen;
using namespace matsen::larch3::topology_receipt_detail;

static bool generate() {
  size_t sites{}, leaves{}, deviations{}, denominator{}, turn{}, panels[4]{};
  if (scanf("%zu %zu %zu %zu %zu", &sites, &leaves, &deviations, &denominator, &turn) != 5 || !sites ||
      !leaves || !denominator || !turn)
    return false;
  for (auto& cap : panels)
    if (scanf("%zu", &cap) != 1 || cap > 1000000) return false;
  memory_budget memory{1ull << 30};
  buffer<topology_bound_column> cols{memory, true};
  buffer<topology_bound_deviation> data{memory, true};
  buffer<double> prices{memory, true};
  hybrid_packing hints{memory};
  error err{};
  hints.denominator = denominator;
  if (!cols.resize(sites, err) || !prices.resize(sites, err) || !data.resize(deviations, err) ||
      !hints.prices.resize(sites, err))
    return false;
  size_t next{};
  for (size_t s = 0; s < sites; ++s) {
    unsigned ref{};
    size_t u{}, count{};
    double price{};
    if (scanf("%u %zu %lf %zu", &ref, &count, &price, &u) != 4 || count > deviations - next ||
        u > denominator || ref > 8 || !ref || (ref & (ref - 1)) || !__builtin_isfinite(price) || price < 0)
      return false;
    prices[s] = price;
    hints.prices[s] = u;
    cols[s] = {count ? data.data() + next : nullptr, count, uint8_t(ref)};
    size_t last{};
    for (size_t j = 0; j < count; ++j) {
      size_t id{};
      unsigned mask{};
      if (scanf("%zu %u", &id, &mask) != 2 || id >= leaves || (j && id <= last) || mask == ref || !mask ||
          mask > 8 || (mask & (mask - 1)))
        return false;
      data[next++] = {id, uint8_t(mask)};
      last = id;
    }
  }
  if (next != deviations) return false;
  topology_bound_input input{cols.data(), sites, leaves};
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  for (size_t n = 4; n <= 7; ++n) {
    memory_budget meter{1ull << 28};
    wide_recipe batch{meter};
    shape_report report{};
    topology_bound_meter work{10'000'000'000ull};
    if (!discover_shapes(input, prices.data(), sites, n, panels[n - 4], turn, meter, work, batch, report, err,
                         &hints))
      return false;
    const auto charged = work.used;
    hybrid_bank bank{meter};
    if (report.emitted &&
        !build_hybrid_rows(input, structure, weights, batch.primitives.data(), batch.primitives.size(),
                           batch.labels.data(), batch.labels.size(), meter, work, bank, err))
      return false;
    if (bank.rows.size() != report.emitted || batch.primitives.size() != report.emitted) return false;
    printf("stats %zu %zu %zu %zu %zu %zu %zu %zu\n", n, report.panels, report.candidates, report.emitted,
           report.widest, charged, work.used - charged, meter.peak());
    for (size_t j = 0; j < batch.primitives.size(); ++j) {
      const auto& p = batch.primitives[j];
      printf("row %zu %zu", n, bank.rows[j].rhs);
      for (size_t i = p.first; i < p.first + n; ++i) printf(" %zu", batch.labels[i].tip);
      for (size_t i = p.first + n; i < p.first + p.count; ++i)
        printf(" %zu:%zu", batch.labels[i].block, batch.labels[i].tip);
      printf("\n");
    }
  }
  return !fflush(stdout) && !ferror(stdout);
}

int main() {
  if (generate()) return 0;
  fprintf(stderr, "shape proposal driver rejected its input or exhausted resources\n");
  return 1;
}
