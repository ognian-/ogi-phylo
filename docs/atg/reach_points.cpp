// Offline full-genotype proposals on larger panels. Maintain a partition
// of the terminals, pricing extensions by visiting only nonmodal tips.
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <vector>

namespace {
constexpr int limit = 1024;
struct rare {
  int tip, bit;
};
struct split {
  std::vector<rare> visits;
  double cost{};
};
struct cell {
  int stamp{-1}, representation{}, used{};
};
} // namespace

extern "C" int partition_offers(int tips, int width, const uint8_t *codes,
                                const double *costs, unsigned seed, int starts,
                                int *output) {
  if (tips < 2 || tips > limit || width < 1 || starts < 1)
    return -1;
  std::mt19937 rng(seed);
  std::vector<int> order(width);
  std::vector<split> choices(width);
  for (int j = 0; j < width; ++j) {
    order[j] = j;
    const auto *x = codes + size_t(j) * tips;
    choices[j].cost = costs[j];
    int tally[4]{};
    for (int i = 0; i < tips; ++i) {
      if (x[i] > 3)
        return -1;
      ++tally[x[i]];
    }
    const int major = std::max_element(tally, tally + 4) - tally;
    for (int i = 0; i < tips; ++i)
      if (x[i] != major)
        choices[j].visits.push_back({i, 1 << x[i]});
  }
  std::shuffle(order.begin(), order.end(), rng);
  int issued{};
  for (int r = 0; r < std::min(starts, width); ++r) {
    int group[limit]{}, size[limit]{}, sequence[32]{};
    size[0] = tips;
    double paid = 0., best = 1.e-7;
    int count = 1, keep = 0;
    for (int t = 0; t < 32; ++t) {
      int pick = t ? -1 : order[r];
      double score = -1.05;
      if (t) {
        cell seen[limit];
        for (int j = 0; j < width; ++j) {
          const auto &option = choices[j];
          const double noise = .21 * (rng() / 4294967296.);
          if (option.visits.size() - option.cost + noise <= score)
            continue;
          int inc = 0;
          for (auto v : option.visits) {
            const int g = group[v.tip];
            auto &s = seen[g];
            if (s.stamp != j)
              s = {j, 0, 0};
            inc += !(s.representation & v.bit);
            s.representation |= v.bit;
            // Undo the old group if no modal tip remains in it.
            inc -= ++s.used == size[g];
          }
          if (inc && inc - option.cost + noise > score) {
            pick = j;
            score = inc - option.cost + noise;
          }
        }
      }
      if (pick < 0)
        break;
      const auto *x = codes + size_t(pick) * tips;
      int next[4 * limit]{};
      std::fill_n(size, tips, 0);
      count = 0;
      for (int i = 0; i < tips; ++i) {
        auto &dst = next[4 * group[i] + x[i]];
        if (!dst)
          dst = ++count;
        group[i] = dst - 1;
        ++size[group[i]];
      }
      sequence[t] = pick;
      paid += choices[pick].cost;
      const double gap = count - 1 - paid;
      if (gap > best) {
        keep = t + 1;
        best = gap;
      }
      if (count == tips || (t > 6 && gap < -1.5))
        break;
    }
    if (keep > 1) {
      auto *out = output + size_t(issued++) * 33;
      out[0] = keep;
      std::copy_n(sequence, keep, out + 1);
    }
  }
  return issued;
}
