// Research executable. Link only with the archived native reader, GNU --wrap.
// Stop after checked restoration, before a fresh solve alters any payments.
#include "topology_certify_discovery_state.hpp"
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>

namespace matsen::larch3::topology_receipt_detail {
decltype(load_discovery) original asm("__real_" READER);
decltype(load_discovery) capture asm("__wrap_" READER);

bool capture(const char *path, const claim &old, topology_bound_input input,
             const topology_structure_bank &structure,
             const topology_weighted_bank &weights, discovery_state &s,
             memory_budget &memory, topology_bound_meter &work, error &err,
             const char *) noexcept {
  if (!original(path, old, input, structure, weights, s, memory, work, err,
                nullptr))
    _Exit(91);
  const auto &b = s.bank;
  const auto &r = s.rows;
  const auto &h = s.history;
  const auto &p = s.points;
  auto *output = getenv("FORECAST_BANK");
  auto *f = output ? fopen(output, "wx") : nullptr;
  if (!f || r.selection.empty() ||
      b.rows.size() != r.primitives.size() + r.cuts.size())
    _Exit(92);
  fprintf(f, "BANK %zu %zu %zu %zu %zu %zu %llu %zu %zu %zu\n", b.sites,
          b.columns, b.rows.size(), r.primitives.size(), r.selection.size(),
          s.binding.size(), (unsigned long long)s.progress.pass, h.count,
          p.count, p.stride);
  for (size_t j = 0; j < b.rows.size(); ++j) {
    const auto &a = b.rows[j];
    const unsigned kind =
        j < r.primitives.size() ? unsigned(r.primitives[j].kind) : 100;
    fprintf(f, "%u %u %llu %llu %zu", kind,
            unsigned(s.keep.empty() || s.keep[j]), (unsigned long long)a.rhs,
            (unsigned long long)a.divisor, a.count);
    for (size_t k = 0; k < a.count; ++k) {
      auto z = b.coefficients[a.first + k];
      fprintf(f, " %zu %lld", z.column, (long long)z.value);
    }
    fputc('\n', f);
  }
  for (const auto &a : r.selection)
    fprintf(f, "%zu %llu %llu\n", a.row, (unsigned long long)a.weight.numerator,
            (unsigned long long)a.weight.denominator);
  for (const auto &a : s.binding)
    fprintf(f, "%zu\n", a.row);
  for (size_t j = 0; j < h.count; ++j) {
    const size_t start = (h.cursor + h.capacity - h.count + j) % h.capacity;
    for (size_t k = 0; k < h.sites; ++k)
      fprintf(f, "%.17g ", h.points[start * h.sites + k]);
    fputc('\n', f);
  }
  for (const auto x : p.coordinates)
    fprintf(f, "%u ", x);
  fputs("\nEND\n", f);
  if (ferror(f) || fclose(f))
    _Exit(93);
  rusage u{};
  if (getrusage(RUSAGE_SELF, &u))
    _Exit(94);
  fprintf(stderr, "%llu\t%ld\t%ld\t%ld\n", (unsigned long long)work.used,
          u.ru_maxrss, u.ru_utime.tv_sec * 1000000L + u.ru_utime.tv_usec,
          u.ru_stime.tv_sec * 1000000L + u.ru_stime.tv_usec);
  _Exit(0);
}
} // namespace matsen::larch3::topology_receipt_detail
