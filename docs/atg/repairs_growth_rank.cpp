// Use the independently checked rank kernels from the previous paired study.
#include "cursors_branch.cpp"

extern "C" int evaluate(const uint8_t *raw, const int *sites, int n,
                        const int *terms, int count, int *result) {
  if (n <= 0 || count < 0)
    return 0;
  std::vector<Group> groups(n);
  for (int i = 0; i < n; ++i)
    if (!groups[i].init(raw, sites + i * (Max + 1)))
      return 0;
  for (int j = 0; j < count; ++j) {
    auto u = terms[2 * j], v = terms[2 * j + 1];
    if (u < 0 || u >= n || v < 0 || v >= n || u == v)
      return 0;
    int r = fast_rank(groups[u], groups[v]);
    if (r > 0 && r != reference_rank(groups[u], groups[v]))
      return 0;
    result[j] = r;
  }
  return 1;
}
