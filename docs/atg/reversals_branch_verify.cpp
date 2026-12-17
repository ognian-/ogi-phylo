// Verify a parent-ordered forest of one-unit transfers in the full signed
// matrix. The caller checks int32 bounds and a small maximum tree depth.
#include <cstdint>
#include <vector>
extern "C" uint64_t forest(int n, int m, int count, const int32_t *offset,
                           const int32_t *row, const int16_t *value,
                           const int32_t *rhs, const int16_t *X,
                           const int32_t *parent, int32_t *first) {
  std::vector<std::vector<int>> children(count + 1);
  std::vector<int32_t> gap(m);
  for (int i = 0; i < m; ++i)
    gap[i] = -rhs[i];
  for (int i = 0; i < count; ++i) {
    if (parent[i] < -1 || parent[i] >= i)
      return 0;
    children[parent[i] + 1].push_back(i);
  }
  uint64_t terms = 0;
  auto visit = [&](auto &self, int p) -> void {
    for (auto i : children[p + 1]) {
      auto shift = [&](int factor) {
        for (int j = 0; j < n; ++j) {
          int d = factor * (X[i * n + j] - (p < 0 ? 0 : X[p * n + j]));
          if (!d)
            continue;
          terms += offset[j + 1] - offset[j];
          for (int k = offset[j]; k < offset[j + 1]; ++k)
            gap[row[k]] += value[k] * d;
        }
      };
      shift(1);
      int k = 0;
      while (k < m && gap[k] >= 0)
        ++k;
      first[i] = k;
      self(self, i);
      shift(-1);
    }
  };
  visit(visit, -1);
  return terms;
}
