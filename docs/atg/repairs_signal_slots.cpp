#define ATTACHMENT_LIBRARY
#include "repairs_signal.cpp"
#undef ATTACHMENT_LIBRARY

// Counts for the alternative policy with the larger component left uncapped.
struct Charges : Lab {
  using Lab::Lab;
  void enumerate() {
    reset();
    auto start = vectorize();
    std::vector<Option> left, right;
    uint64_t count[3][4] = {};
    for (int u = 0; u <= ua; u++)
      for (int v : adj[u])
        if (u < v) {
          const auto &a = direction(u, v), &b = direction(v, u);
          int cap = start - a.cost - b.cost - 1;
          if (cap < 0 || gap(a.observed, b.observed, cap) > cap)
            continue;
          insert[u] = a.profile;
          insert[v] = b.profile;
          menu(u, v, cap, left);
          menu(v, u, cap, right);
          if (left.empty() || right.empty())
            continue;
          if (slots(a.size) > slots(b.size))
            left.swap(right);
          int i = 0;
          for (int k : {2, 4, 32, INT32_MAX - 1}) {
            uint64_t x = left.size(), y = right.size();
            uint64_t l = std::min(x, uint64_t(k + (left.front().walk == 0))),
                     r = std::min(y, uint64_t(k + (right.front().walk == 0)));
            uint64_t t = !left.front().walk && !right.front().walk;
            count[0][i] += x * y - t;
            count[1][i] += l * r - t;
            count[2][i] += l * y - t;
            ++i;
          }
        }
    for (auto &row : count)
      for (auto x : row)
        std::cout << " " << x;
    std::cout << "\n";
  }
};
int main() {
  int n, m, k, h;
  uint64_t seed;
  if (!(std::cin >> n >> m >> k >> h >> seed) || n < 2 || m < 1 || k != 1)
    return 1;
  Charges s(n, m);
  s.read_tree();
  s.enumerate();
}
