// Line-oriented driver for the S32 research operation. A family command
// installs a new immutable alignment. Subsequent queries are independent.
#include "../../src/topology_family_insertion.hpp"
#include <charconv>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace matsen::family::insertion;
using std::string;
using std::vector;

namespace {
bool decimal(const string &s, number &result) {
  result = {};
  if (s.empty() || s.size() > 306)
    return false;
  for (auto c : s)
    if (c < '0' || c > '9' || !result.push(10, unsigned(c - '0')))
      return false;
  return true;
}
bool small(const string &s, unsigned &result) {
  auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), result);
  return ec == std::errc{} && end == s.data() + s.size();
}
string text(const number &x) {
  string s;
  for (size_t j = 34; j--;) {
    if (!x.digit[j] && s.empty())
      continue;
    auto d = std::to_string(x.digit[j]);
    if (!s.empty())
      s.append(9 - d.size(), '0');
    s += d;
  }
  return s.empty() ? "0" : s;
}
string hex(mask m) {
  string s;
  for (; m; m >>= 4)
    s = "0123456789abcdef"[m & 15] + s;
  return s;
}
bool parse(const string &s, mask &m) {
  m = 0;
  if (s.empty() || s.size() > 32)
    return false;
  for (auto c : s) {
    if (c >= '0' && c <= '9')
      m = m * 16 + unsigned(c - '0');
    else if (c >= 'a' && c <= 'f')
      m = m * 16 + unsigned(c - 'a' + 10);
    else
      return false;
  }
  return m != 0;
}
string render(const tree &t) {
  string s;
  for (unsigned j = 0; j < t.n; ++j)
    if (!singleton(t.edges[j])) {
      if (!s.empty())
        s += ',';
      s += hex(t.edges[j]);
    }
  return s;
}
struct site {
  mask color[4]{};
  unsigned ua{};
};
struct input {
  unsigned n{}, tip{};
  vector<site> sites;
  program original{};

  bool build(unsigned leaf, program &p) const {
    hierarchy h;
    if (!h.init(n, leaf))
      return false;
    for (auto &s : sites)
      if (!h.site(s.ua, s.color))
        return false;
    return p.prepare(h);
  }
  string family(const vector<string> &args) {
    *this = {};
    if (args.size() < 5 || args.size() > maximum + 3 || args[2].empty() ||
        args[2].size() > 65536)
      return "invalid";
    n = unsigned(args.size()) - 3;
    sites.resize(args[2].size());
    for (unsigned i = 0; i <= n; ++i) {
      auto &seq = args[i + 2];
      if (seq.size() != sites.size())
        return "invalid";
      for (unsigned j = 0; j < seq.size(); ++j) {
        auto k = string("ACGT").find(seq[j]);
        if (k >= 4)
          return "invalid";
        if (!i)
          sites[j].ua = unsigned(k);
        else
          sites[j].color[k] |= mask{1} << (i - 1);
      }
    }
    const bool any = args[1] == "auto";
    if (!any && (!small(args[1], tip) || tip >= n))
      return "invalid";
    do {
      program p{};
      if (build(tip, p)) {
        original = p;
        return "family " + std::to_string(tip) + " " +
               std::to_string(p.h.floor) + " " + text(p.count) + " " +
               std::to_string(p.place) + " " + std::to_string(p.h.length);
      }
    } while (any && ++tip < n);
    return "unsupported";
  }

  // Check the actual binary score. The fixed ancestor is charged at the
  // final edge. Do not rely on the projected sites during this replay.
  unsigned replay(const tree &t) const {
    unsigned child[capacity][2]{}, degree[capacity]{};
    for (unsigned i = 0; i + 1 < t.n; ++i) {
      unsigned j = i + 1;
      while (j < t.n && !inside(t.edges[i], t.edges[j]))
        ++j;
      if (j == t.n || degree[j] == 2)
        return UINT32_MAX;
      child[j][degree[j]++] = i;
    }
    unsigned cost = 0;
    for (const auto &z : sites) {
      unsigned states[capacity]{};
      for (unsigned i = 0; i < t.n; ++i) {
        if (singleton(t.edges[i])) {
          for (unsigned k = 0; k < 4; ++k)
            if (t.edges[i] & z.color[k])
              states[i] = 1u << k;
        } else {
          if (degree[i] != 2)
            return UINT32_MAX;
          auto x = states[child[i][0]], y = states[child[i][1]];
          states[i] = x & y;
          if (!states[i]) {
            states[i] = x | y;
            ++cost;
          }
        }
      }
      cost += !(states[t.n - 1] & (1u << z.ua));
    }
    return cost;
  }

  string benchmark(const vector<string> &args) const {
    unsigned trials{};
    if (args.size() != 2 || !small(args[1], trials) || !trials ||
        trials > 10000)
      return "invalid";
    using clock = std::chrono::steady_clock;
    auto start = clock::now();
    uint64_t checksum = 0;
    auto elapsed = [&]() {
      auto now = clock::now();
      auto ns =
          std::chrono::duration_cast<std::chrono::nanoseconds>(now - start)
              .count();
      start = now;
      return " " + std::to_string(ns);
    };
    number rank{};
    tree t{};
    for (unsigned j = 0; j < trials; ++j) {
      program p{};
      if (!build(tip, p) || !(p.count == original.count))
        return "invalid";
      checksum += p.place;
    }
    auto compile = elapsed();
    vector<tree> trees(trials);
    for (unsigned j = 0; j < trials; ++j) {
      if (!original.unrank(rank, t))
        return "invalid";
      trees[j] = t;
      if (!rank.push(1, 1))
        return "invalid";
      if (rank == original.count)
        rank = {};
    }
    auto unrank = elapsed();
    for (const auto &chosen : trees) {
      auto f = replay(chosen);
      if (f != original.h.floor)
        return "invalid";
      checksum += f;
    }
    auto price = elapsed();
    for (const auto &chosen : trees) {
      if (!original.rank(chosen, rank))
        return "invalid";
      checksum += rank.digit[0];
    }
    auto inverse = elapsed();
    return "timing " + std::to_string(trials) + compile + unrank + price +
           inverse + " " + std::to_string(checksum);
  }

  string query(const vector<string> &args) {
    if (args.empty())
      return "invalid";
    const auto &op = args[0];
    if (op == "family")
      return family(args);
    if (!original.place)
      return "invalid";
    if (op == "time")
      return benchmark(args);
    bool numeric = op == "support" || op == "rule";
    if (!numeric && op != "rank" && op != "unrank")
      return "invalid";
    hierarchy h = original.h;
    program changed{};
    const program *p = &original;
    unsigned first = op == "support" ? 1 : 2;
    if (args.size() < first)
      return "invalid";
    number k{};
    tree t{};
    if (op == "rank") {
      for (unsigned j = 0; j < n; ++j)
        if (!t.add(mask{1} << j))
          return "invalid";
      if (args[1].empty() || args[1].back() == ',')
        return "invalid";
      std::istringstream input(args[1]);
      string part;
      while (std::getline(input, part, ',')) {
        mask m;
        if (!parse(part, m) || !inside(m, h.all) || !t.add(m))
          return "invalid";
      }
    } else if (op == "unrank" && !decimal(args[1], k)) {
      return "invalid";
    }
    if (op == "rule") {
      mask left{}, right{};
      if (args.size() != 3 || !parse(args[1], left) || !parse(args[2], right) ||
          (left & right) || !inside(left | right, h.all))
        return "invalid";
      if (!h.rule(left, right))
        return "0";
    } else {
      bool possible = true;
      for (unsigned i = first; i < args.size(); ++i) {
        mask m;
        if (!parse(args[i], m) || !inside(m, h.all))
          return "invalid";
        if (possible)
          possible = h.require(m);
      }
      if (!possible)
        return numeric ? "0" : "none";
    }
    if (args.size() > first) {
      if (!changed.prepare(h))
        return numeric ? "0" : "none";
      p = &changed;
    }
    if (numeric)
      return text(p->count);
    if (op == "rank")
      return p->rank(t, k) ? text(k) : "none";
    if (!p->unrank(k, t))
      return "none";
    number inverse{};
    auto score = replay(t);
    if (score != h.floor || !p->rank(t, inverse) || !(inverse == k))
      return "invalid";
    return render(t) + " " + std::to_string(score);
  }
};
} // namespace

int main() {
  std::ios::sync_with_stdio(false);
  input current;
  string line;
  while (std::getline(std::cin, line)) {
    std::istringstream stream(line);
    vector<string> args;
    for (string arg; stream >> arg;)
      args.push_back(arg);
    std::cout << current.query(args) << '\n';
  }
  return !std::cin.eof();
}
