// Manual substitutions driven by imported points.
namespace {
struct equiv_order {
  topology_bound_meter& work;
  const size_t* classes;
  const uint32_t* point;
  static bool compare(void* ptr, uint64_t i, uint64_t j, int& cmp) noexcept {
    auto& x = *static_cast<equiv_order*>(ptr);
    if (!x.work.take()) return false;
    const auto a = x.classes[i], b = x.classes[j];
    const auto p = x.point[i], q = x.point[j];
    cmp = a != b ? (a < b ? -1 : 1) : p != q ? (p < q ? -1 : 1) : (i < j ? -1 : int(i != j));
    return true;
  }
  static bool swap(void* ptr, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<equiv_order*>(ptr)->work.take();
  }
};
} // namespace

bool substitute_equivalent(topology_bound_input input, const wide_recipe& rows, const counter_points& points,
                           wide_job& job, memory_budget& memory, topology_bound_meter& work,
                           wide_recipe& out, error& err) noexcept {
  if (!points.full) return fail(err, errc::malformed, 0, "equivalent substitution needs POINTS2");
  if (!points.viable) return true;
  const auto n = input.sites;
  if (!input.columns || !n || n > SIZE_MAX / 2 || !input.leaves || input.leaves >= SIZE_MAX ||
      points.sites != n || points.stride < n || &out == &rows)
    return fail(err, errc::invalid_graph, n, "invalid substitution parameters");
  buffer<size_t> classes{memory, true}, first{memory, true}, used{memory, true};
  buffer<uint64_t> order{memory, true};
  if (!work.take(n) || !classes.resize(n, err) || !work.take(n) || !order.resize(n, err)) return false;
  {
    grow g{input, nullptr, work, out, err, buffer<pattern>{memory, true},
           buffer<size_t>{memory, true}, buffer<size_t>{memory, true},
           buffer<uint8_t>{memory, true}, buffer<cell>{memory, true}};
    if (!g.collect(true, classes.data())) return false;
    job.equiv_patterns = g.patterns.size();
  }
  // Constant columns have class zero. A repeated class takes as many
  // distinct representatives as the original support charged.
  const auto slots = job.equiv_patterns + 1;
  if (!work.take(slots) || !first.resize(slots, err) || !work.take(slots) || !used.resize(slots, err))
    return false;
  for (auto mask = points.viable; mask; mask &= mask - 1) {
    const auto* x = points.coordinates.data() + __builtin_ctzll(mask) * points.stride;
    equiv_order sorter{work, classes.data(), x};
    if (!work.take(n)) return false;
    for (size_t i = 0; i < n; ++i) order[i] = i;
    if (!ogi::controlled_fallible_sort_u64(order.data(), n, equiv_order::compare, &sorter,
                                          {&sorter, equiv_order::swap}) || !work.take(n)) return false;
    for (size_t i = n; i; --i) first[classes[order[i - 1]]] = i - 1;
    for (const auto& p : rows.primitives) {
      if (!work.take()) return false;
      if (!is_projection(p.kind)) continue;
      if (!p.count || p.count > max_width || p.first > rows.labels.size() ||
          p.count > rows.labels.size() - p.first)
        return fail(err, errc::invalid_graph, p.first, "invalid substitution support");
      ++job.equiv_scans;
      uint64_t sites[max_width]{}, sum{};
      if (!work.take(p.count * 2)) return false;
      for (size_t j = 0; j < p.count; ++j) {
        const auto label = rows.labels[p.first + j];
        if (!label.block || label.block > n || label.tip != 1)
          return fail(err, errc::invalid_graph, j, "invalid substitution coordinate");
        const auto k = classes[label.block - 1];
        const auto at = first[k] + used[k]++;
        if (at >= n || classes[order[at]] != k)
          return fail(err, errc::invalid_graph, j, "missing disjoint representative");
        sum += x[order[at]];
        sites[j] = order[at] + 1;
      }
      for (size_t j = 0; j < p.count; ++j) used[classes[sites[j] - 1]] = 0;
      if (sum >= p.index) continue;
      if (!work.take(p.count * p.count) || !work.take(p.count)) return false;
      for (size_t j = 1; j < p.count; ++j) {
        const auto v = sites[j];
        size_t k = j;
        while (k && sites[k - 1] > v) {
          sites[k] = sites[k - 1];
          --k;
        }
        sites[k] = v;
      }
      if (!out.primitives.push({p.kind, p.index, out.labels.size(), p.count}, err)) return false;
      for (size_t j = 0; j < p.count; ++j)
        if (!out.labels.push({sites[j], 1}, err)) return false;
      if (++job.equiv_offered == job.equiv_limit) return true;
    }
  }
  return true;
}
