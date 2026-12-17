#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wreturn-type"
#define main archived_scanner
#include "turns_signal_tbr.cpp"
#undef main
#pragma GCC diagnostic pop
#include <map>

static Mask total(Scanner &s, const std::vector<Slot> &options) {
  Mask z(s.insert[0].size());
  for (const auto &[idx, e] : options)
    for (size_t j = 0; j < z.size(); ++j)
      for (int i = 0; i < 4; i++)
        z[j][i] |= s.insert[idx][j][i];
  return z;
}
static void rank(Scanner &s, int l, int r, const std::vector<Slot> &options,
                 const Mask &opposite, int x) {
  std::vector<std::array<int, 4>> values;
  int row = -1;
  for (const auto &[i, e] : options) {
    const auto &a = s.insert[l], &b = s.insert[r], &p = s.insert[i];
    int keep = 0, lost = 0;
    for (size_t j = 0; j < a.size(); j++) {
      uint64_t start = clash(a[j], b[j]), next = clash(p[j], b[j]);
      keep += std::popcount(start & next);
      lost += std::popcount(next & ~start);
    }
    if (i == x)
      row = int(values.size());
    values.push_back({keep + lost, keep, lost, gap(p, opposite)});
  }
  std::cout << " n=" << options.size() << " idx=" << row;
  const auto &m = values[row];
  for (int f : {0, 1, 2, 3}) {
    int lo = 1, hi = 0;
    for (auto v : values) {
      lo += v[f] < m[f];
      hi += v[f] <= m[f];
    }
    std::cout << " " << m[f] << ":" << lo << "-" << hi;
  }
}
int main() {
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed))
    return 1;
  Scanner s(n, m);
  s.read_tree();
  std::vector<Slot> left, right;
  int target[][2] = {{1722, 1723}, {1731, 1732}};
  for (int step = 0; step < 2; step++) {
    int start = s.price(), best = start;
    Move winning;
    std::map<int, int> sizes;
    for (int u = 0; u <= s.ua; ++u)
      for (int v : s.adj[u])
        if (u < v) {
          s.build(u, v);
          s.build(v, u);
          int budget = start - s.inside[u] - s.inside[v];
          sizes[budget]++;
          if (u != target[step][0] || v != target[step][1])
            continue;
          s.options(u, v, left);
          s.options(v, u, right);
          auto le = total(s, left), ri = total(s, right);
          std::cout << "start=" << start << " cut=" << u << "," << v
                    << " budget=" << budget
                    << " potential=" << budget - gap(le, ri)
                    << " tests=" << left.size() * right.size() << "\n";
          for (const auto &[a, e] : left)
            for (const auto &[b, f] : right) {
              int extra = gap(s.insert[a], s.insert[b], budget);
              if (extra >= budget)
                continue;
              int value = start + extra - budget;
              std::cout << "  win=" << value << " edges=" << e.first << ","
                        << e.second << "+" << f.first << "," << f.second;
              rank(s, u, v, left, ri, a);
              rank(s, v, u, right, le, b);
              std::cout << "\n";
              if (value < best) {
                best = value;
                winning = {u, v, e, f};
              }
            }
        }
    for (auto [b, nc] : sizes)
      std::cout << b << "=" << nc << " ";
    std::cout << "\n" << std::flush;
    if (best >= start)
      break;
    s.replace(winning.u, winning.v, winning.l);
    s.replace(winning.v, winning.u, winning.r);
  }
}
