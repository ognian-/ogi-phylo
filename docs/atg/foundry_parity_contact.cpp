// Advisory screen for failures of connectivity at the minimum contact cover.
#include "active_parity.cpp"
namespace {
struct network : solver {
  static int bit(unsigned arg) { return std::countr_zero(arg); }
  struct witness {
    unsigned bits;
    uint64_t word;
  };
  bool disconnected(int n, int m, int optimum) {
    std::unordered_map<uint64_t, unsigned> both;
    unsigned near[12]{};
    for (int i = 1; i < n; ++i)
      for (int j = 0; j < i; ++j) {
        const int a = label[i], b = label[j];
        if (a == b)
          continue;
        int d = distance(word[i], word[j]);
        if (d > 3)
          continue;
        near[a] |= 1u << b;
        near[b] |= 1u << a;
        if (d != 2)
          continue;
        auto diff = word[i] ^ word[j];
        auto first = diff & (uint64_t{3} << (bit64(diff) & ~1));
        unsigned mask = (1u << a) | (1u << b);
        both[word[i] ^ first] |= mask;
        both[word[j] ^ first] |= mask;
      }
    const unsigned full = (1u << m) - 1;
    std::vector<unsigned> masks;
    for (auto [key, bits] : both)
      masks.push_back(bits);
    std::sort(masks.begin(), masks.end());
    masks.erase(std::unique(masks.begin(), masks.end()), masks.end());
    uint8_t cost[4096]{};
    for (unsigned i = 1; i <= full; ++i) {
      unsigned pivot = i & (0u - i);
      cost[i] = 1 + cost[i ^ pivot];
      for (auto b : masks)
        if (b & pivot)
          cost[i] = std::min<unsigned>(cost[i], 1 + cost[i & ~b]);
    }
    if (cost[full] != optimum)
      return false;
    unsigned solos = 0, links[12]{};
    for (int i = 0; i < m; ++i)
      if (1 + cost[full ^ (1u << i)] == optimum)
        solos |= 1u << i;
    auto join = [&](unsigned mask) {
      for (auto rem = mask; rem; rem &= rem - 1)
        links[bit(rem)] |= mask;
    };
    for (int i = 0; i < m; ++i)
      if (solos & (1u << i))
        for (unsigned rem = near[i] & solos; rem; rem &= rem - 1)
          join((1u << i) | (rem & (0u - rem)));
    std::vector<witness> candidates;
    for (auto [key, bits] : both)
      if (1 + cost[full & ~bits] == optimum) {
        join(bits);
        for (int i = 0; i < n; ++i)
          if ((solos & (1u << label[i])) && distance(key, word[i]) <= 2)
            join(bits | (1u << label[i]));
        for (auto u : candidates)
          if (distance(u.word, key) == 1)
            join(bits | u.bits);
        candidates.push_back({bits, key});
      }
    unsigned seen = 1, remaining = 1;
    while (remaining) {
      auto added = links[bit(remaining)] & ~seen;
      seen |= added;
      remaining = (remaining & (remaining - 1)) | added;
    }
    return seen != full;
  }
  static int bit64(uint64_t a) { return std::countr_zero(a); }
};
} // namespace
extern "C" int projected_networks(int tips, int columns, const uint8_t *states,
                                  int rows, const int *sites, int *result) {
  if (tips < 2 || tips > limit || columns < 2 || rows < 0 || !states ||
      !sites || !result)
    return 0;
  for (size_t j = 0; j < size_t(tips) * columns; ++j)
    if (states[j] > 3)
      return 0;
  network s;
  for (int i = 0; i < rows; ++i) {
    auto *r = result + size_t(i) * 4;
    if (!s.price(tips, columns, states, sites + size_t(i) * 33, r))
      return 0;
    r[3] = r[1] >= 3 && r[1] <= 12 && r[2] <= 10 &&
           s.disconnected(r[0], r[1], r[2]);
  }
  return 1;
}
