#define ATTACHMENT_LIBRARY
#include "repairs_signal.cpp"
#undef ATTACHMENT_LIBRARY
#include <limits>
#include <random>
#include <set>

// Search buckets use exact sparse deltas within each tree and complete
// per-site labels across trees. Equality of either never implies a topology
// tie.
struct Choice {
  int previous;
  Move move;
};
struct Reservoir {
  uint64_t count = 0;
  std::vector<Choice> entries;
  void observe(Choice next, std::mt19937_64 &rng) {
    ++count;
    if (entries.size() < 16)
      entries.push_back(next);
    else if (auto i = rng() % count; i < entries.size())
      entries[i] = next;
  }
};
struct Bucket {
  int id, score = 0, err = 0, hard = 0, downhill = 0, weight = 0;
  uint64_t sampled = 0;
  const std::vector<int> *cost = nullptr;
  std::vector<Choice> entries;
  std::vector<int> residual;
  int pick = 0;
};
struct Parent {
  Graph graph;
  int id;
};
using Vector = std::vector<int>;

struct Search : Lab {
  std::mt19937_64 rng;
  int ceiling, mode, limit;
  std::vector<Vector> goals;
  Vector lower, upper, home, hits;
  std::map<Vector, int> history;
  std::set<Vector> seen;
  std::vector<Bucket> bank;
  std::map<Vector, int> labels;
  int counter = 0;
  uint64_t count = 0, checked = 0, profiles = 0, reachable = 0;
  std::vector<Parent> beam;

  Search(int leaves, int sites, int maxcost, int style, int reps, int targets,
         uint64_t seed)
      : Lab(leaves, sites), rng(seed), ceiling(maxcost), mode(style),
        limit(reps), goals(targets, Vector(sites)), lower(m, INT32_MAX),
        upper(m, 0), hits(targets, INT32_MAX) {
    read_tree();
    for (auto &q : goals)
      for (int j = 0; j < m; ++j) {
        std::cin >> q[j];
        assert(std::cin && q[j] >= 0);
        lower[j] = std::min(q[j], lower[j]);
        upper[j] = std::max(q[j], upper[j]);
      }
    vectorize();
    home = actual;
    beam.push_back({adj, -1});
    seen.insert(ordered());
    history[home] = 1;
  }
  Vector ordered() {
    // Canonical labeled rooted binary tree as postorder with lower-numbered
    // minimum leaf first. The fixed reference has a unique edge.
    Vector minima(ua + 1);
    auto smallest = [&](auto &&self, int x, int p) -> int {
      if (leaf(x))
        return minima[x] = x;
      auto [a, b] = branches(x, p);
      return minima[x] = std::min(self(self, a, x), self(self, b, x));
    };
    smallest(smallest, adj[ua][0], ua);
    Vector out;
    out.reserve(ua);
    auto visit = [&](auto &&self, int x, int p) -> void {
      if (!leaf(x)) {
        auto [a, b] = branches(x, p);
        if (minima[a] > minima[b])
          std::swap(a, b);
        self(self, a, x);
        self(self, b, x);
        out.push_back(-1);
      } else
        out.push_back(x);
    };
    visit(visit, adj[ua][0], ua);
    return out;
  }
  void add(const Vector &value, Reservoir &r) {
    auto [lookup, new_value] = labels.try_emplace(value, int(bank.size()));
    if (new_value) {
      Bucket b;
      b.id = int(bank.size());
      b.cost = &lookup->first;
      b.score = std::accumulate(value.begin(), value.end(), 0);
      b.err = INT32_MAX;
      for (const auto &q : goals) {
        int e = 0;
        for (int j = 0; j < m; ++j)
          e += std::max(0, value[j] - q[j]);
        b.err = std::min(b.err, e);
        b.residual.push_back(e);
      }
      for (int j = 0; j < m; ++j) {
        // Count mismatches only on coordinates every target must change.
        if (home[j] > upper[j]) {
          b.hard += std::max(0, value[j] - upper[j]);
          b.downhill += int(value[j] > upper[j]);
        }
        if (home[j] < lower[j])
          b.hard += std::max(0, lower[j] - value[j]);
      }
      bank.push_back(std::move(b));
    }
    auto &b = bank[lookup->second];
    for (const auto &candidate : r.entries) {
      ++b.sampled;
      if (b.entries.size() < 64)
        b.entries.push_back(candidate);
      else if (auto i = rng() % b.sampled; i < b.entries.size())
        b.entries[i] = candidate;
    }
  }
  void open(int source) {
    reset();
    adj = beam[source].graph;
    vectorize();
    std::map<Vector, Reservoir> local;
    std::vector<Option> left, right;
    Vector delta;
    for (int u = 0; u <= ua; u++)
      for (int v : adj[u])
        if (u < v) {
          const auto &a = direction(u, v), &b = direction(v, u);
          int cap = ceiling - a.cost - b.cost;
          count += uint64_t(slots(a.size)) * slots(b.size) - 1;
          if (cap < 0 || gap(a.observed, b.observed, cap) > cap)
            continue;
          insert[u] = a.profile;
          insert[v] = b.profile;
          menu(u, v, cap, left);
          menu(v, u, cap, right);
          for (const auto &l : left)
            for (const auto &r : right) {
              if (!l.walk && !r.walk)
                continue;
              ++checked;
              if (gap(insert[l.index], insert[r.index], cap) > cap)
                continue;
              ++reachable;
              delta.clear();
              for (int j = 0; j < words; ++j) {
                auto old = clash(a.profile[j], b.profile[j]);
                auto now = clash(insert[l.index][j], insert[r.index][j]);
                each(old & ~now, j, [&](int i) { delta.push_back(-1 - i); });
                each(now & ~old, j, [&](int i) { delta.push_back(i + 1); });
              }
              local[delta].observe({source, {u, v, l.e, r.e}}, rng);
            }
        }
    profiles += profiled;
    auto predicted = actual;
    for (auto &[key, entries] : local) {
      predicted = actual;
      for (int d : key)
        predicted[std::abs(d) - 1] += (d > 0 ? 1 : -1);
      add(predicted, entries);
    }
  }
  int priority(const Bucket &b, int round) {
    // Reward robust decreases over all targets and first visits.
    int seen_count = 0;
    if (auto p = history.find(*b.cost); p != history.end())
      seen_count = p->second;
    int seen_penalty = std::min(5, seen_count) * 3;
    int d = b.score - ceiling;
    if (mode == 0)
      return 24 * d + seen_penalty;
    if (mode == 1)
      return 24 * b.err + 3 * b.hard + 3 * d + seen_penalty;
    if (mode == 2)
      return 8 * b.err + 26 * b.downhill + 2 * b.hard + 3 * d + seen_penalty;
    if (mode == 3)
      return 8 * b.err + 10 * b.hard + 1 * d + seen_penalty;
    if (mode == 4)
      return (round % 4 == 0 ? 7 : 22) * b.err + 5 * b.downhill + 2 * d +
             seen_penalty * 2;
    if (mode == 5)
      return 22 * b.residual[(round / 4) % goals.size()] + b.hard + 3 * d +
             seen_penalty;
    return 16 * b.err + 2 * d + seen_penalty;
  }
  bool advance(int width, int round, int opening) {
    labels.clear();
    bank.clear();
    count = checked = profiles = reachable = 0;
    for (int i = 0; i < int(beam.size()); i++)
      open(i);
    using Key = std::tuple<int, uint64_t, int>;
    std::set<Key> order;
    int close = INT32_MAX, down = INT32_MAX, record = INT32_MAX;
    for (auto &b : bank) {
      record = std::min(record, b.score);
      close = std::min(close, b.err);
      down = std::min(down, b.downhill);
      for (size_t t = 0; t < hits.size(); t++)
        hits[t] = std::min(hits[t], b.residual[t]);
      std::shuffle(b.entries.begin(), b.entries.end(), rng);
      b.weight =
          (b.score < opening ? -1000000 + 1000 * b.score : priority(b, round));
      order.emplace(b.weight, rng(), b.id);
    }
    std::vector<Parent> children;
    int used = 0, extra = 0;
    while (int(children.size()) < width && !order.empty()) {
      int index = std::get<2>(*order.begin());
      order.erase(order.begin());
      auto &b = bank[index];
      while (!b.entries.empty()) {
        auto choice = b.entries.back();
        b.entries.pop_back();
        auto z = choice.move;
        adj = beam[choice.previous].graph;
        replace(z.u, z.v, z.l);
        replace(z.v, z.u, z.r);
        if (!seen.insert(ordered()).second)
          continue;
        int total = vectorize();
        assert(total == b.score && actual == *b.cost);
        if (!b.pick)
          used++;
        else
          extra++;
        b.pick++;
        ++history[actual];
        int id = counter++;
        std::cout << "take " << round << " " << id << " "
                  << beam[choice.previous].id << " " << total << " " << b.err
                  << " " << b.hard << " " << b.downhill << " " << b.id << " "
                  << b.pick << " " << z.u << " " << z.v << " " << z.l.first
                  << " " << z.l.second << " " << z.r.first << " " << z.r.second
                  << "\n";
        dump(id, total);
        children.push_back({adj, id});
        if (b.pick < limit && !b.entries.empty())
          order.emplace(b.weight + 6 * b.pick, rng(), b.id);
        break;
      }
    }
    std::cout << "bank " << round << " " << beam.size() << " " << count << " "
              << checked << " " << profiles << " " << reachable << " "
              << bank.size() << " " << record << " " << close << " " << down
              << " " << used << " " << extra << " " << seen.size() << "\n";
    std::cout << "hits " << round;
    for (int t : hits)
      std::cout << " " << t;
    std::cout << std::endl;
    beam = std::move(children);
    return !beam.empty() && record >= opening;
  }
};
#ifndef BEAM_LIBRARY
int main() {
  int n, m, w, h, ceiling, mode, limit, targets;
  uint64_t seed;
  if (!(std::cin >> n >> m >> w >> h >> seed >> ceiling >> mode >> limit >>
        targets) ||
      n < 2 || m < 1 || w < 1 || h < 1 || targets < 1 || limit < 1)
    return 1;
  Search s(n, m, ceiling, mode, limit, targets, seed);
  int opening = s.price();
  for (int i = 1; i <= h; i++)
    if (!s.advance(w, i, opening))
      break;
}
#endif
