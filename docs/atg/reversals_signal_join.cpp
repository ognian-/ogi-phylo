#define REVERSALS_LIBRARY
#include "reversals_signal.cpp"
#undef REVERSALS_LIBRARY
#include <sstream>

struct Contact {
  Edge link;
  Mask state;
};
struct Part {
  int single = -1;
  std::vector<Edge> joins;
  std::vector<Contact> menu;
};
struct Reconnect : Forest {
  using Forest::Forest;
  std::vector<Part> input;
  uint64_t tests = 0, opens = 0, answers = 0;
  int wanted;
  void gather(int x, Part &p) {
    if (leaf(x))
      return;
    for (int z : {first[x], second[x]}) {
      p.joins.emplace_back(x, z);
      gather(z, p);
    }
  }
  void initial(int x, Part &p) {
    if (leaf(x)) {
      p.single = x;
      return;
    }
    p.joins.emplace_back(first[x], second[x]);
    gather(first[x], p);
    gather(second[x], p);
  }
  void display(const Part &p) {
    for (auto &v : adj)
      v.clear();
    for (auto [a, b] : p.joins)
      connect(a, b);
  }
  void emit(int a, int b, const Mask &side, Part &p) {
    join(down[a], side, insert[a]);
    p.menu.push_back({{a, b}, insert[a]});
    if (leaf(a))
      return;
    auto [l, r] = branches(a, b);
    join(side, down[l], up[r]);
    join(side, down[r], up[l]);
    emit(l, a, up[l], p);
    emit(r, a, up[r], p);
  }
  void positions(Part &p) {
    if (p.single >= 0) {
      p.menu.push_back({{p.single, -1}, down[p.single]});
      return;
    }
    display(p);
    for (auto [a, b] : p.joins) {
      if (!leaf(a) && !leaf(b))
        continue;
      if (!leaf(a))
        std::swap(a, b);
      build(b, a);
      emit(b, a, down[a], p);
      assert(p.menu.size() == p.joins.size());
      return;
    }
    std::abort();
  }
  int install(const Part &p, Edge e, int slot, Part &q) {
    if (p.single >= 0)
      return p.single;
    for (auto [x, y] : p.joins) {
      if ((x == e.first && y == e.second) || (x == e.second && y == e.first)) {
        q.joins.emplace_back(x, slot);
        q.joins.emplace_back(y, slot);
      } else
        q.joins.emplace_back(x, y);
    }
    return slot;
  }
  void visit(const Part &base, int todo, const Vector &remaining,
             int synthetic) {
    int steps = std::popcount(unsigned(todo));
    if (!steps) {
      display(base);
      int p = vectorize();
      assert(actual == goals[wanted]);
      answers++;
      if (answers <= 3)
        dump(wanted, p);
      return;
    }
    Marks forbid(words), force(words);
    for (int j = 0; j < m; j++) {
      if (!remaining[j])
        forbid[j / 64] |= uint64_t(1) << (j % 64);
      if (remaining[j] == steps)
        force[j / 64] |= uint64_t(1) << (j % 64);
    }
    for (unsigned subset = todo; subset; subset &= subset - 1) {
      int i = std::countr_zero(subset);
      auto &extra = input[i];
      for (const auto &x : base.menu)
        for (const auto &y : extra.menu) {
          tests++;
          bool ok = true;
          for (int j = 0; j < words; j++) {
            auto z = clash(x.state[j], y.state[j]);
            if ((z & forbid[j]) || (~z & force[j])) {
              ok = false;
              break;
            }
          }
          if (!ok)
            continue;
          ++opens;
          Vector next = remaining;
          for (int j = 0; j < words; j++)
            each(clash(x.state[j], y.state[j]), j,
                 [&](int pos) { --next[pos]; });
          Part q;
          int a = install(base, x.link, synthetic, q);
          int b = install(extra, y.link, synthetic + 1, q);
          q.joins.emplace_back(a, b);
          if (steps > 1)
            positions(q);
          visit(q, todo ^ (1 << i), next, synthetic + 2);
        }
    }
  }
  struct Pair {
    int i, j;
    const Contact *x, *y;
  };
  // An arbitrary anchor has a neighbor through connector edges in any
  // completed tree. Reducing the other components first makes it legal
  // to contract one such pair, then choose a new anchor at the next level.
  void choose(const std::vector<const Part *> &pool, const Vector &remaining,
              int synthetic) {
    int steps = int(pool.size()) - 1;
    if (!steps) {
      visit(*pool[0], 0, remaining, synthetic);
      return;
    }
    Marks forbid(words), force(words);
    for (int j = 0; j < m; j++) {
      if (!remaining[j])
        forbid[j / 64] |= uint64_t(1) << (j % 64);
      if (remaining[j] == steps)
        force[j / 64] |= uint64_t(1) << (j % 64);
    }
    std::vector<Pair> valid;
    Vector counts(steps + 1);
    for (int i = 0; i < steps; i++)
      for (int k = i + 1; k <= steps; k++)
        for (const auto &x : pool[i]->menu)
          for (const auto &y : pool[k]->menu) {
            tests++;
            bool ok = true;
            for (int j = 0; j < words; j++) {
              auto z = clash(x.state[j], y.state[j]);
              if ((z & forbid[j]) || (~z & force[j])) {
                ok = false;
                break;
              }
            }
            if (ok) {
              valid.push_back({i, k, &x, &y});
              ++counts[i];
              ++counts[k];
            }
          }
    int anchor =
        int(std::min_element(counts.begin(), counts.end()) - counts.begin());
    for (const auto &move : valid) {
      if (move.i != anchor && move.j != anchor)
        continue;
      ++opens;
      Vector next = remaining;
      for (int j = 0; j < words; j++)
        each(clash(move.x->state[j], move.y->state[j]), j,
             [&](int pos) { --next[pos]; });
      Part q;
      int a = install(*pool[move.i], move.x->link, synthetic, q);
      int b = install(*pool[move.j], move.y->link, synthetic + 1, q);
      q.joins.emplace_back(a, b);
      if (steps > 1)
        positions(q);
      std::vector<const Part *> after{&q};
      for (int i = 0; i <= steps; i++)
        if (i != move.i && i != move.j)
          after.push_back(pool[i]);
      choose(after, next, synthetic + 2);
    }
  }
  void run(const char *manifest, bool narrow) {
    pack();
    first.push_back(0);
    second.push_back(0);
    down.emplace_back(words);
    int size = ua + 25;
    adj.resize(size);
    inside.resize(size);
    down.resize(size, Mask(words));
    up.resize(size, Mask(words));
    insert.resize(size, Mask(words));
    Graph start = adj;
    std::ifstream in(manifest);
    assert(in);
    std::string line, tag;
    int cases = 0;
    while (std::getline(in, line)) {
      std::istringstream read(line);
      read >> tag;
      if (tag != "open")
        continue;
      int count;
      read >> wanted >> count;
      assert(wanted >= 0 && wanted < int(goals.size()) && count >= 0 &&
             count <= 10);
      Vector cuts(count);
      for (auto &x : cuts)
        read >> x;
      assert(read);
      adj = start;
      assert(check(wanted, cuts) == 3);
      input.clear();
      input.resize(count + 1);
      int largest = 0;
      for (int i = 0; i <= count; i++) {
        initial(roots[i], input[i]);
        positions(input[i]);
        if (input[i].menu.size() > input[largest].menu.size())
          largest = i;
      }
      Vector residual(m);
      for (int i = 0; i < m; i++)
        residual[i] = goals[wanted][i] - costs[i];
      auto t = tests, z = opens, h = answers;
      if (narrow) {
        std::vector<const Part *> pool;
        for (auto &piece : input)
          pool.push_back(&piece);
        choose(pool, residual, ua + 2);
      } else
        visit(input[largest], ((1 << (count + 1)) - 1) ^ (1 << largest),
              residual, ua + 2);
      std::cout << "paid " << wanted << " " << count << " " << tests - t << " "
                << opens - z << " " << answers - h << std::endl;
      ++cases;
    }
    std::cout << "done " << cases << " " << tests << " " << opens << " "
              << answers << "\n";
  }
};
int main(int argc, char **argv) {
  int n, m, w, h, cap, mode, reps, k;
  uint64_t seed;
  if ((argc != 2 && argc != 3) ||
      !(std::cin >> n >> m >> w >> h >> seed >> cap >> mode >> reps >> k))
    return 1;
  Reconnect t(n, m, cap, mode, reps, k, seed);
  t.run(argv[1], argc == 3);
}
