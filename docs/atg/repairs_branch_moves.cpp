// Simultaneously enumerate all one-unit moves near a projected integer point.
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
namespace {
constexpr int sites = 667;
constexpr int words = (sites + 63) / 64;
using mask = std::array<uint64_t, words>;
} // namespace
// Site coefficients must be nonnegative and fit in the arithmetic validated
// by the Python caller. A violated seed is allowed. Each cell(i,j) reports
// feasibility of decrementing i by one and incrementing j by one.
extern "C" int moves(int rows, const int *offsets, const int *col,
                     const int64_t *weight, const int64_t *gap,
                     const int64_t *point, uint64_t *out) {
  std::array<mask, sites> allowed{};
  mask live{};
  for (int j = 0; j < sites; ++j)
    live[j / 64] |= uint64_t{1} << (j % 64);
  for (int i = 0; i < sites; ++i)
    if (point[i] > 0)
      allowed[i] = live;
  for (int k = 0; k < rows; ++k) {
    const auto begin = offsets[k], end = offsets[k + 1];
    const auto candidates = [&](int64_t need) {
      mask repair{};
      for (int t = begin; t < end; ++t)
        if (weight[t] >= need) {
          int j = col[t];
          repair[j / 64] |= uint64_t{1} << (j % 64);
        }
      return repair;
    };
    if (gap[k] < 0) {
      const auto need = candidates(-gap[k]);
      for (int i = 0; i < words; ++i)
        live[i] &= need[i];
    }
    mask repair{};
    int64_t previous = 0;
    for (int t = begin; t < end; ++t) {
      const auto deficit = weight[t] - gap[k];
      const int i = col[t];
      if (deficit <= 0 || point[i] == 0)
        continue;
      if (deficit != previous) {
        repair = candidates(deficit);
        previous = deficit;
      }
      for (int w = 0; w < words; ++w)
        allowed[i][w] &= repair[w];
    }
  }
  for (int i = 0; i < sites; ++i)
    for (int w = 0; w < words; ++w)
      out[i * words + w] = allowed[i][w] & live[w];
  return 1;
}
