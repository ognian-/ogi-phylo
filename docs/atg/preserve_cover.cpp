// Small exhaustive transfers around an integer assignment. All non-site
// coordinates stay fixed. Python checks every returned assignment separately.
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace {
constexpr int sites = 667;
constexpr int words = (sites + 63) / 64;
using mask = std::array<uint64_t, words>;
struct cached {
  int id{-2};
  mask bits{};
};

struct search {
  const uint8_t* coeff;
  const int32_t* slack;
  const int32_t* index;
  int count, need, drops, limit;
  int32_t* output;
  int64_t* stats;
  int removed[2]{}, added[3]{}, found{};
  uint8_t banned[sites]{};
  std::array<std::vector<int>, 4> priority{};
  std::vector<cached> cache{};

  const mask& support(int id) {
    auto& c = cache[(id + 1) % cache.size()];
    if (c.id != id) {
      c.id = id;
      c.bits.fill(0);
      for (int j = 0; j < sites; ++j)
        if (id < 0 || coeff[size_t(index[id]) * sites + j])
          c.bits[j / 64] |= uint64_t{1} << (j % 64);
    }
    return c.bits;
  }

  int gap(int id, int depth) const {
    const auto* r = coeff + size_t(index[id]) * sites;
    int v = -slack[index[id]];
    for (int i = 0; i < drops; ++i) v += r[removed[i]];
    for (int i = 0; i < depth; ++i) v -= r[added[i]];
    return v;
  }

  // Every completion must pay this entire remaining deficit. Branch on
  // the first chosen positive coefficient in this row, allowing repeats.
  int visit(int depth) {
    if (depth > 3) return -1;
    ++stats[depth];
    auto& order = priority[depth];
    int id = -1, deficit = 0;
    for (int j = 0; j < count; ++j) {
      const auto missing = gap(order[j], depth);
      if (missing <= 0) continue;
      id = order[j];
      deficit = missing;
      std::swap(order[j], order[j / 2]);
      break;
    }
    if (depth == need || depth == 3) {
      if (id >= 0) return id;
      auto* out = output + size_t(found++) * 5;
      for (int i = 0; i < drops; ++i) out[i] = removed[i];
      for (int i = 0; i < need; ++i) out[2 + i] = added[i];
      return -1;
    }
    const auto* r = id < 0 ? nullptr : coeff + size_t(index[id]) * sites;
    int touched[sites], used = 0;
    mask choices = support(id);
    for (int w = 0; w < words && found < limit; ++w) {
      while (choices[w] && found < limit) {
        int c = w * 64 + __builtin_ctzll(choices[w]);
        choices[w] &= choices[w] - 1;
        if (banned[c] || (r && depth + 1 == need && r[c] < deficit)) continue;
        added[depth] = c;
        int blocked = visit(depth + 1);
        if (blocked >= 0) {
          // A failed final unit identifies another mandatory support.
          // Eliminate every remaining choice that cannot pay that row.
          const auto& needed = support(blocked);
          for (int j = w; j < words; ++j) choices[j] &= needed[j];
        }
        banned[c] = 1;
        touched[used++] = c;
      }
    }
    while (used) banned[touched[--used]] = 0;
    return -1;
  }
};
}

// index addresses rows whose slacks might be exhausted by the deletions.
extern "C" int transfers(const uint8_t* coeff, const int32_t* slack,
                         const int32_t* index, int count,
                         const int64_t* point, int drops, int need, int limit,
                         int32_t* output, int64_t* stats) {
  if (count < 0 || need < 0 || need > 3 || drops < 0 || drops > 2 || limit < 1)
    return -1;
  search s{coeff,slack,index,count,need,drops,limit,output,stats};
  s.cache.resize(8192);
  for (auto& order : s.priority) {
    order.resize(count);
    for (int j = 0; j < count; ++j) order[j] = j;
  }
  for (int a = 0; a < (drops ? sites : 1); ++a) {
    if (drops && !point[a]) continue;
    if (drops) s.banned[a] = 1;
    s.removed[0] = a;
    for (int b = a; b < (drops == 2 ? sites : a + 1); ++b) {
      if (drops == 2 && point[b] <= int(a == b)) continue;
      if (drops == 2) s.banned[b] = 1;
      s.removed[1] = b;
      s.visit(0);
      if (s.found >= limit) return s.found;
      if (drops == 2 && b != a) s.banned[b] = 0;
    }
    if (drops) s.banned[a] = 0;
  }
  return s.found;
}
