// Simultaneously separate a panel of branch prices from a projected sparse
// bank. The output is only a shortlist. All publication payments use exact
// arithmetic.
#include <algorithm>
#include <cstdint>

extern "C" int screen(int m, int n, int width, int pick, const int *ptr,
                      const int *col, const std::int64_t *val,
                      const std::int64_t *rhs, const double *panel,
                      std::int64_t *count, double *worst, double *sum,
                      std::int64_t *misses, int *choice, double *price) {
  if (m < 1 || n < 1 || width < 1 || width > 1024 || pick < 1 || pick > 512 ||
      ptr[0] != 0)
    return 1;
  alignas(64) double gap[1024];
  for (int i = 0; i < m; ++i) {
    if (ptr[i] > ptr[i + 1])
      return 2;
    bool mixed = false;
    for (int t = ptr[i]; t < ptr[i + 1]; ++t) {
      if (col[t] < 0)
        return 3;
      if (col[t] >= n && val[t] > 0)
        mixed = true;
    }
    // Exactly the site projection of alternatives_branch, except for two
    // additional rectangle sums always present in the starting support.
    if (mixed)
      continue;
    std::fill(gap, gap + width, double(rhs[i]));
    for (int t = ptr[i]; t < ptr[i + 1]; ++t) {
      if (col[t] >= n)
        continue;
      const double *__restrict x = panel + std::int64_t(width) * col[t];
      if (val[t] == 1) {
        for (int j = 0; j < width; ++j)
          gap[j] -= x[j];
      } else {
        const double coeff = double(val[t]);
        for (int j = 0; j < width; ++j)
          gap[j] -= coeff * x[j];
      }
    }
    for (int j = 0; j < width; ++j)
      if (gap[j] > 1e-6) {
        ++count[i];
        ++misses[j];
        sum[i] += gap[j];
        worst[i] = std::max(worst[i], gap[j]);
        int z = (j + 1) * pick - 1;
        if (gap[j] > price[z]) {
          while (z > j * pick && price[z - 1] < gap[j]) {
            price[z] = price[z - 1];
            choice[z] = choice[z - 1];
            --z;
          }
          price[z] = gap[j];
          choice[z] = i;
        }
      }
  }
  return 0;
}
