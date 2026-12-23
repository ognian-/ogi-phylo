// Cover the high-credit part of a d6 menu by compatible clade witnesses.
// All masks are indexed by the Python driver. No topology counts use C++
// arithmetic. This stage only emits necessary conditions for survival.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Bits = __uint128_t;
using Side = std::uint64_t;
struct Forces {
  Bits red = 0, blue = 0;
  void add(Forces x) { red |= x.red; blue |= x.blue; }
};
int count(Bits x) {
  return __builtin_popcountll(Side(x)) + __builtin_popcountll(Side(x >> 64));
}
int low(Bits x) {
  return Side(x) ? __builtin_ctzll(Side(x)) : 64 + __builtin_ctzll(Side(x >> 64));
}
void require(bool ok) {
  if (!ok) throw std::runtime_error("invalid witness input");
}
Bits mask() {
  Side a, b;
  std::cin >> a >> b;
  return (Bits(a) << 64) | b;
}
struct Price { int gain; Bits paid; };
struct Edge { Side side; Bits credits; };
struct Row { Bits cuts; int slack; };
struct Search {
  int n, m, q, k, limit;
  Forces leaf[64], inside[64];
  Side sub[64];
  std::vector<Price> fees;
  std::vector<Edge> all;
  Bits neighbors[128]{}, required = 0;
  std::vector<Row> keep;
  std::uint64_t inspected = 0, minimal = 0, priced = 0;
  bool reverse;

  explicit Search(bool backwards) : reverse(backwards) {
    int t;
    std::cin >> n >> m >> q >> k >> t >> limit;
    require(n >= 2 && n <= 62 && m >= 0 && q >= 0 && m+q <= 126 &&
            t >= 1 && t <= 128 && limit > 0);
    for (int i = 0; i <= n; ++i) leaf[i] = {mask(), mask()};
    for (int i = 0; i < m+q; ++i) {
      Side side;
      std::cin >> side;
      auto credits = mask();
      require(side && side < (Side(1)<<n)-1 && count(side)>1);
      if (!credits) required |= Bits(1)<<i;
      all.push_back({side, credits});
      for (int j = 0; j < i; ++j) {
        const auto other = all[j].side;
        require(other < side);
        if (!(side & other) || (side & other) == other) {
          neighbors[j] |= Bits(1)<<i;
          neighbors[i] |= Bits(1)<<j;
        }
      }
    }
    require(count(required)==m);
    for (int j = 0; j < m+q; ++j)
      require(!(required & ~neighbors[j] & ~(Bits(1)<<j)));
    for (int j = 0; j < t; ++j) {
      int gain;
      std::cin >> gain;
      fees.push_back({gain, mask()});
      require(gain <= fees.front().gain);
    }
    require(bool(std::cin));
  }

  void price(Bits chosen, Bits credit, Bits repeated, int c) {
    ++inspected;
    // Inclusion minimality is equivalent to one private site per cut.
    for (auto z=chosen; z; z&=z-1)
      if (!(all[low(z)].credits & ~repeated)) return;
    ++minimal;
    for (auto p : fees)
      if (p.gain + count(credit & p.paid) > c-k) return;
    ++priced;

    // Merge in increasing clade order. Each finished subtree is a port
    // of its least strict superset. The top adds a free exterior port.
    Bits once = 0, twice = 0, over[64];
    int e = 0, d = 0;
    for (auto z=chosen|required; ; z&=z-1) {
      const auto side = z ? all[low(z)].side : (Side(2)<<n)-1;
      Side rest = side;
      Forces a;
      for (int j=0; j<d; ++j) if (sub[j]&side) {
        rest ^= sub[j];
        sub[j] = 0;
        a.add(inside[j]);
      }
      while (rest) {
        a.add(leaf[__builtin_ctzll(rest)]);
        rest &= rest-1;
      }
      // Opposite forced child colours cost one change on a soft
      // polytomy. Its parent can receive either colour in this case.
      const auto step = a.red & a.blue;
      if (step & twice) over[e++] = step & twice;
      twice |= once & step;
      once |= step;
      if (!z) break;
      sub[d] = side;
      inside[d++] = {a.red ^ step, a.blue ^ step};
    }
    int slack = std::numeric_limits<int>::max();
    for (auto p : fees) {
      int left = c-k-p.gain-count(credit & p.paid);
      for (int j=0; j<e; ++j) left -= count(over[j] & ~p.paid);
      if (left<0) return;
      slack = std::min(slack,left);
    }
    keep.push_back({chosen,slack});
  }

  void visit(Bits options, Bits chosen=0, Bits credit=0, Bits repeated=0) {
    const int c = count(credit);
    if (c >= k+fees.front().gain) price(chosen,credit,repeated,c);
    while (options && keep.size() <= std::size_t(limit)) {
      const int i = reverse ? (Side(options >> 64)
        ? 127-__builtin_clzll(Side(options >> 64))
        : 63-__builtin_clzll(Side(options))) : low(options);
      const auto bit = Bits(1)<<i;
      options ^= bit;
      const auto add = all[i].credits;
      if (add & ~credit)
        visit(options & neighbors[i],chosen|bit, credit|add, repeated|(credit&add));
    }
  }
  void run() {
    visit(((Bits(1)<<(m+q))-1)^required);
    if (keep.size() > std::size_t(limit)) {
      std::cout << "fallback\n";
      return;
    }
    std::cout << inspected << ' ' << minimal << ' ' << priced << ' ' << keep.size() << '\n';
    std::sort(keep.begin(),keep.end(),[](auto a,auto b){return a.cuts<b.cuts;});
    for (const auto& r:keep)
      std::cout << Side(r.cuts>>64) << ' ' << Side(r.cuts) << ' ' << r.slack << '\n';
  }
};
}
int main(int argc, char **argv) {
  Search(argc==2 && std::string(argv[1])=="reverse").run();
}
