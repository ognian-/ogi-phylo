// Unit projections on all terminals. Grow genotype partitions in a fixed
// price vector. This is a proposal source only. All claims replay separately.
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>

template <class Mask>
int generate(int tips, int sites, const Mask *masks, const double *prices,
             unsigned seed, int *output, int width = 32) {
  if (width < 1 || width > 32 || tips < 2 || tips >= int(8 * sizeof(Mask)) ||
      sites < 1)
    return -1;
  if (sites > std::numeric_limits<int>::max() / 33 || !masks || !prices ||
      !output)
    return -1;
  for (int j = 0; j < sites; ++j) {
    auto cell = masks + 4 * j;
    Mask seen = 0;
    for (int k = 0; k < 4; ++k) {
      if ((seen & cell[k]) || (k && cell[k] && !cell[k - 1]))
        return -1;
      seen |= cell[k];
    }
    if (seen != (Mask{1} << tips) - 1 || !std::isfinite(prices[j]))
      return -1;
  }
  std::mt19937 rng(seed);
  int issued = 0;
  auto put = [&](const int *path, int length) {
    auto out = output + 33 * issued++;
    out[0] = length;
    for (int j = 0; j < length; ++j)
      out[j + 1] = path[j];
  };
  for (int initial = 0; initial < sites; ++initial) {
    Mask cells[8 * sizeof(Mask)] = {(Mask{1} << tips) - 1};
    int path[32], count = 1, keep = -1;
    double cost = 0, best = 1e-8;
    for (int step = 0; step < width; ++step) {
      int pick = step ? -1 : initial;
      double level = -1.05;
      if (step) {
        for (int j = 0; j < sites; ++j) {
          const auto m = masks + 4 * j;
          int inc = -count;
          if (!m[2]) {
            inc = 0;
            for (int k = 0; k < count; ++k)
              inc += bool(cells[k] & m[1]) && bool(cells[k] & m[0]);
          } else {
            for (int k = 0; k < count; ++k)
              for (int i = 0; i < 4; ++i)
                inc += bool(cells[k] & m[i]);
          }
          if (!inc)
            continue;
          double profit = inc - prices[j] + 0.21 * (rng() / 4294967296.0);
          if (profit > level) {
            pick = j;
            level = profit;
          }
        }
      }
      if (pick < 0)
        break;
      path[step] = pick;
      const auto m = masks + 4 * pick;
      int old = count;
      for (int k = 0; k < old; ++k) {
        bool first = true;
        auto cell = cells[k];
        for (int i = 0; i < 4; ++i) {
          auto next = m[i] & cell;
          if (!next)
            continue;
          cells[first ? k : count++] = next;
          first = false;
        }
      }
      cost += prices[pick];
      if (count - 1 - cost > best) {
        keep = step;
        best = count - 1 - cost;
      }
      if (count == tips || (step > 6 && count - 1 < cost - 1.5))
        break;
    }
    if (keep > 0)
      put(path, keep + 1);
  }
  return issued;
}

extern "C" int grow(int tips, int sites, const uint64_t *masks,
                    const double *prices, unsigned seed, int *output) {
  return generate(tips, sites, masks, prices, seed, output);
}

extern "C" int grow128(int tips, int sites, const __uint128_t *masks,
                       const double *prices, unsigned seed, int *output) {
  return generate(tips, sites, masks, prices, seed, output);
}
extern "C" int grow128_limit(int tips, int sites, const __uint128_t *masks,
                             const double *prices, unsigned seed, int *output,
                             int width) {
  return generate(tips, sites, masks, prices, seed, output, width);
}

// An explicit terminal-to-class array avoids a limit of 127 terminals per
// panel.
extern "C" int wide(int tips, int sites, const uint8_t *patterns,
                    const double *prices, unsigned seed, int *output) {
  if (tips > 512 || tips < 2 || sites <= 0 ||
      sites > std::numeric_limits<int>::max() / tips ||
      sites > std::numeric_limits<int>::max() / 33 || !patterns || !prices ||
      !output)
    return -1;
  for (int j = 0; j < sites * tips; ++j)
    if (patterns[j] > 3)
      return -1;
  std::mt19937 rng(seed);
  int issued = 0;
  for (int first = 0; first < sites; ++first) {
    int ids[512] = {};
    int path[32], count = 1, keep = -1;
    double cost = 0, best = 1e-8;
    for (int t = 0; t < 32; ++t) {
      int pick = t ? -1 : first;
      if (t) {
        double level = -1.05;
        for (int j = 0; j < sites; ++j) {
          uint8_t hits[2048] = {};
          int inc = -count;
          auto letters = patterns + j * tips;
          for (int k = 0; k < tips; ++k) {
            auto &flag = hits[ids[k] * 4 + letters[k]];
            inc += !flag;
            flag = 1;
          }
          if (!inc)
            continue;
          double profit = inc - prices[j] + 0.21 * (rng() / 4294967296.0);
          if (profit > level) {
            level = profit;
            pick = j;
          }
        }
      }
      if (pick < 0)
        break;
      path[t] = pick;
      cost += prices[pick];
      count = 0;
      int next[2048] = {};
      for (int k = 0; k < tips; ++k) {
        int &j = next[ids[k] * 4 + patterns[pick * tips + k]];
        if (!j)
          j = ++count;
        ids[k] = j - 1;
      }
      if (count - 1 - cost > best) {
        keep = t;
        best = count - 1 - cost;
      }
      if (count == tips || (t > 6 && count - 1 < cost - 1.5))
        break;
    }
    if (keep > 0) {
      int *row = output + 33 * issued++;
      row[0] = keep + 1;
      for (int j = 0; j <= keep; ++j)
        row[j + 1] = path[j];
    }
  }
  return issued;
}
