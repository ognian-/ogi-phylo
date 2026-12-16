// Research-only pricing oracle for binary projections. Each column has a
// bit for every named tip. The reference implicitly supplies the all-zero
// corner after polarizing the split.
#include <cstddef>
#include <cstdint>
#include <vector>

// Return one maximally violated pair or triple per anchor. The input
// contract is shared only with shift_records_cells.py. All resulting
// prices are independently replayed before any proof can be used.
extern "C" void price_cells(std::size_t n, std::size_t words, const std::uint64_t* mask,
                            const double* price, int* picks) {
  std::vector<std::vector<std::size_t>> edge(n);
  std::vector<double> best(2 * n);
  auto offer = [&](std::size_t anchor, int i, int j, int k, int debit, double gap) {
    if (gap <= best[anchor] + 1.e-8) return;
    best[anchor] = gap;
    int* result = picks + 4 * anchor;
    result[0] = i;
    result[1] = j;
    result[2] = k;
    result[3] = debit;
  };
  for (std::size_t i = 0; i < n; ++i) {
    auto x = mask + i * words;
    for (std::size_t j = 0; j < i; ++j) {
      auto y = mask + j * words;
      bool a = false, b = false, c = false;
      for (std::size_t w = 0; w < words && !(a && b && c); ++w) {
        a |= (x[w] & y[w]) != 0;
        b |= (x[w] & ~y[w]) != 0;
        c |= (~x[w] & y[w]) != 0;
      }
      if (!a || !b || !c) continue;
      const auto gap = 1. - price[i] - price[j];
      offer(i, int(j), int(i), -1, 1, gap);
      offer(j, int(j), int(i), -1, 1, gap);
      edge[i].push_back(j);
      edge[j].push_back(i);
    }
  }
  // With at least six occupied corners of a binary cube at least two
  // projections onto pairs occupy all four cells. Pick one site shared
  // by these two pairs. The reference supplies cell 000.
  for (std::size_t i = 0; i < n; ++i) {
    const auto x = mask + i * words;
    for (auto j : edge[i]) {
      const auto y = mask + j * words;
      const double cap = 4. - price[i] - price[j];
      if (cap <= 1.e-8) continue;
      for (auto k : edge[i]) {
        if (k >= j) break;
        const double max_gap = cap - price[k];
        if (max_gap <= 1.e-8 || (max_gap <= best[n + i] && max_gap <= best[n + j] && max_gap <= best[n + k]))
          continue;
        auto z = mask + k * words;
        unsigned occupied = 0;
        for (std::size_t w = 0; w < words && occupied != 127; ++w) {
          const auto both = x[w] & y[w], left = x[w] & ~y[w], right = y[w] & ~x[w];
          occupied |= unsigned((both & z[w]) != 0);
          occupied |= unsigned((both & ~z[w]) != 0) << 1;
          occupied |= unsigned((left & z[w]) != 0) << 2;
          occupied |= unsigned((left & ~z[w]) != 0) << 3;
          occupied |= unsigned((right & z[w]) != 0) << 4;
          occupied |= unsigned((right & ~z[w]) != 0) << 5;
          occupied |= unsigned((~(x[w] | y[w]) & z[w]) != 0) << 6;
        }
        const int debit = __builtin_popcount(occupied) - 3;
        if (debit < 2) continue;
        const double gap = max_gap - (4 - debit);
        offer(n + i, int(i), int(j), int(k), debit, gap);
        offer(n + j, int(i), int(j), int(k), debit, gap);
        offer(n + k, int(i), int(j), int(k), debit, gap);
      }
    }
  }
}
