// Independent audit helper. Collapse the labelled restrictions into
// color-counted rooted hierarchies. Python does all wide arithmetic.
// No Larch3 includes, mark collector, moment DP, or receipt data.
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace {
using U = unsigned long long;
using W = __uint128_t;
constexpr unsigned limit = 1u << 20;
struct record { W key; U three, four; };
record table[limit];
unsigned used[limit], n{};
struct side { U mask; unsigned weight; };
side edges[128];
U forced[6], red{}, blue{}, root{};
unsigned extra{}, ne{};
void check(bool x) { if (!x) std::abort(); }
unsigned count(U x) { return __builtin_popcountll(x); }
void add(W key, U a, U b) {
  U x = U(key>>64)*0x9e3779b97f4a7c15ULL ^ U(key);
  x = (x^(x>>31))*0xbf58476d1ce4e5b9ULL;
  x = (x^(x>>27))*0x94d049bb133111ebULL;
  unsigned pos = unsigned(x^(x>>33))&(limit-1);
  while (table[pos].key && table[pos].key != key) pos = (pos+1)&(limit-1);
  auto& v = table[pos];
  if (!v.key) {
    check(n+1 < limit);
    used[n++] = pos;
    v.key = key;
  }
  v.three += a;
  v.four += b;
}

// Root first. Give the greatest clade the smallest index. This differs
// from Larch3's postorder, and the ordering need only respect nesting.
void emit(unsigned size, U a, U b) {
  U sets[6]{}, free[6]{};
  for (unsigned j = 0; j < size; ++j) {
    unsigned i = j;
    while (i && forced[j] > sets[i-1]) { sets[i] = free[i] = sets[i-1]; --i; }
    sets[i] = free[i] = forced[j];
  }
  check(sets[0] == root);
  unsigned parents[6]{};
  for (unsigned i = 1; i < size; ++i) {
    unsigned p = i;
    do { check(p>0); --p; } while (!(sets[i]&sets[p]));
    check((free[p]&sets[i]) == sets[i]);
    parents[i] = p;
    free[p] ^= sets[i];
  }
  W key = 1;
  for (unsigned i = 0; i < size; ++i) {
    key = (key<<21) | (count(free[i])<<15) | (count(free[i]&red)<<9) |
          (count(free[i]&blue)<<3) | parents[i];
  }
  add(key, a, b);
}

// Direct formula for each multiplicity partition. Enumerate in input
// order and test all pairwise compatibilities from their full bit sets.
void walk(unsigned first, unsigned d, U weight, U pairs, U triples) {
  for (unsigned i = first; i < ne; ++i) {
    const auto [v, w] = edges[i];
    bool good = true;
    for (unsigned j = 0; j < d; ++j) {
      const auto x = forced[extra+j];
      if ((v&x) && (v&x)!=v && (v&x)!=x) { good = false; break; }
    }
    if (!good) continue;
    forced[extra+d] = v;
    const auto p = pairs+w-1;
    const auto t = triples+(w>2 ? (w-1)*(w-2) : 0);
    const auto product = weight*w;
    U a{}, b{};
    switch (d) {
      case 0:
        if (w >= 3) a = product*t/6;
        if (w >= 4) b = product*t*(w-3)/24;
        break;
      case 1:
        a = product*p/2;
        b = product*t/6 + product*pairs*(w-1)/4;
        break;
      case 2:
        a = product;
        b = product*p/2;
        break;
      default: b = product;
    }
    if (a || b) emit(extra+d+1, a, b);
    if (d<3) walk(i+1, d+1, product, p, t);
  }
}
}

int main() {
  while (std::scanf("%u%u%llu%llu", &extra, &ne, &red, &blue) == 4) {
    check(extra && extra<=2 && ne<=128);
    root = 0;
    for (unsigned j = 0; j < extra; ++j) {
      check(std::scanf("%llu", forced+j) == 1);
      root |= forced[j];
    }
    for (unsigned j = 0; j < ne; ++j)
      check(std::scanf("%llu%u", &edges[j].mask, &edges[j].weight) == 2 &&
            edges[j].weight && edges[j].weight<=64);
    n = 0;
    walk(0,0,1,0,0);
    std::printf("%u\n", n);
    for (unsigned j = 0; j < n; ++j) {
      auto& item = table[used[j]];
      std::printf("%llu %llu %llu %llu\n", U(item.key>>64), U(item.key), item.three, item.four);
      item = {};
    }
    std::fflush(stdout);
  }
}
