#pragma once

// Private duplicate run for retrospective diagnostics only. No linked
// production target includes this file. Costs and proof bytes are taken
// from a separate run without this observer.
#include "topology_certify_branch_bank.hpp"
#include <stdio.h>
#include <stdlib.h>

namespace matsen::larch3::topology_receipt_detail {

struct repair_probe {
  const char* path{getenv("LARCH3_REPAIR_EXPOSURE")};
  uint8_t* active{};

  explicit repair_probe(const buffer<size_t>& map) noexcept {
    if (!path) return;
    active = static_cast<uint8_t*>(malloc(map.size()));
    if (!active) abort();
    for (size_t i = 0; i < map.size(); ++i) active[i] = map[i] != 0;
  }
  ~repair_probe() { free(active); }

  void record(admission_policy mode, uint64_t event, const hybrid_bank& bank,
              const buffer<uint32_t>& point, uint64_t violations) const noexcept {
    if (!path) return;
    auto* out = fopen(path, "a");
    if (!out || point.size() != bank.columns || fseek(out, 0, SEEK_END)) abort();
    if (!ftell(out))
      fputs("arm\tevent\trow\tactive\trhs\tdivisor\tdeficit_signed\n", out);
    uint64_t hits{};
    for (size_t i = 0; i < bank.rows.size(); ++i) {
      const auto& row = bank.rows[i];
      __int128_t delta = row.rhs;
      for (size_t j = 0; j < row.count; ++j) {
        const auto a = bank.coefficients[row.first + j];
        if (__builtin_sub_overflow(delta, __int128_t(a.value) * point[a.column], &delta)) abort();
      }
      if (delta > 0) {
        if (active[i]) abort();
        ++hits;
      }
      auto u = delta < 0 ? 0 - __uint128_t(delta) : __uint128_t(delta);
      char digits[48]{};
      char* pos = digits + sizeof(digits) - 1;
      do {
        *--pos = char('0' + u % 10);
        u /= 10;
      } while (u);
      if (delta < 0) *--pos = '-';
      if (fprintf(out, "%s\t%llu\t%zu\t%u\t%llu\t%llu\t%s\n", admission_name(mode),
                  (unsigned long long)event, i, unsigned(active[i]),
                  (unsigned long long)row.rhs, (unsigned long long)row.divisor, pos) < 0)
        abort();
    }
    if (violations != hits || fclose(out)) abort();
  }
};

} // namespace matsen::larch3::topology_receipt_detail
