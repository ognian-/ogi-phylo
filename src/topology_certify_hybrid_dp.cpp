#include "topology_certify_hybrid_dp.hpp"

namespace matsen {
namespace {

// All field operations use residues below 251. Each pivot is assigned
// once. In reverse column order, pivots with stamp > k form exactly the
// basis for the columns strictly after position k (one-based).
struct echelon {
  buffer<uint8_t> rows;
  buffer<size_t> stamp;
  size_t width;
  unsigned p;
  topology_bound_meter& work;

  echelon(memory_budget& memory, topology_bound_meter& meter, size_t n, unsigned prime) noexcept
      : rows{memory, true}, stamp{memory, true}, width{n}, p{prime}, work{meter} {}

  bool setup(error& err) noexcept {
    uint64_t extent{};
    if (!checked_mul(width, width, extent) || extent > SIZE_MAX)
      return fail(err, errc::overflow, width, "hybrid field basis extent overflows");
    return work.take(extent) && rows.resize(extent, err) && work.take(width) && stamp.resize(width, err);
  }

  // Full reduction gives a canonical representative in the quotient.
  // Membership and insertion can stop at the first missing pivot.
  bool reduce(uint8_t* value, size_t after, bool full, size_t& leading) const noexcept {
    leading = width;
    for (size_t i = 0; i < width; ++i) {
      if (!work.take()) return false;
      const unsigned factor = value[i];
      if (!factor) continue;
      if (stamp[i] <= after) {
        if (leading == width) leading = i;
        if (!full) break;
        continue;
      }
      if (!work.take(width - i)) return false;
      const auto* pivot = rows.data() + i * width;
      for (size_t j = i; j < width; ++j)
        value[j] = uint8_t((value[j] + (p - factor) * pivot[j]) % p);
    }
    return true;
  }

  bool insert(uint8_t* value, size_t position) noexcept {
    size_t i{};
    if (!reduce(value, 0, false, i)) return false;
    if (i == width) return true;
    unsigned inverse = 1;
    while ((inverse * value[i]) % p != 1) {
      if (!work.take()) return false;
      ++inverse;
    }
    if (!work.take(width - i)) return false;
    auto* pivot = rows.data() + i * width;
    for (size_t j = i; j < width; ++j) pivot[j] = uint8_t((inverse * value[j]) % p);
    stamp[i] = position;
    return true;
  }
};

// Intern exact residue vectors at minimum cost. A hash collision always
// compares all coordinates. This table serves both equal paid columns
// and equal outstanding syndromes in the dynamic program.
struct priced_vectors {
  buffer<uint8_t> entries;
  buffer<uint64_t> costs;
  buffer<size_t> slots;
  size_t width{}, count{};
  topology_bound_meter& work;

  priced_vectors(memory_budget& memory, topology_bound_meter& meter) noexcept
      : entries{memory, true}, costs{memory, true}, slots{memory, true}, work{meter} {}

  bool reset(size_t n, size_t capacity, error& err) noexcept {
    width = n;
    count = 0;
    uint64_t extent{};
    if (!checked_mul(n, capacity, extent) || extent > SIZE_MAX || capacity > SIZE_MAX / 2)
      return fail(err, errc::overflow, capacity, "hybrid priced vector extent overflows");
    slots.clear();
    return work.take(extent) && entries.resize(extent, err) && work.take(capacity) &&
           costs.resize(capacity, err) && work.take(2 * capacity) && slots.resize(2 * capacity, err);
  }

  uint8_t* at(size_t i) noexcept { return entries.data() + width * i; }

  bool offer(const uint8_t* value, uint64_t cost, bool& capped) noexcept {
    if (!work.take(width)) return false;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < width; ++i) hash = (hash ^ value[i]) * UINT64_C(1099511628211);
    auto slot = size_t(hash % slots.size());
    while (slots[slot]) {
      const auto id = slots[slot] - 1;
      if (!work.take(width)) return false;
      size_t i = 0;
      while (i < width && at(id)[i] == value[i]) ++i;
      if (i == width) {
        if (cost < costs[id]) costs[id] = cost;
        return true;
      }
      if (++slot == slots.size()) slot = 0;
    }
    if (count == costs.size()) { capped = true; return true; }
    if (!work.take(width)) return false;
    auto* destination = at(count);
    for (size_t i = 0; i < width; ++i) destination[i] = value[i];
    costs[count] = cost;
    slots[slot] = ++count;
    return true;
  }
};

// Transpose only selected integer rows, in first-use order following
// their -1 slack columns. A row divisor is already reflected in the
// checked slack price. It must not be inverted modulo p.
bool transpose(const hybrid_bank& bank, topology_weight_slate_view slate, const hybrid_packing& packing,
               unsigned p, memory_budget& memory, topology_bound_meter& work,
               priced_vectors& columns, buffer<uint8_t>& target, error& err) noexcept {
  buffer<size_t> positions{memory, true};
  if (!work.take(bank.columns) || !positions.resize(bank.columns, err) ||
      !work.take(slate.size) || !target.resize(slate.size, err)) return false;
  size_t count = slate.size;
  for (size_t i = 0; i < slate.size; ++i) {
    if (!work.take()) return false;
    const auto index = slate.data[i].row;
    if (index >= bank.rows.size())
      return fail(err, errc::invalid_graph, index, "hybrid residue row outside bank");
    const auto& row = bank.rows[index];
    if (!row.divisor || row.first > bank.coefficients.size() || row.count > bank.coefficients.size() - row.first)
      return fail(err, errc::invalid_graph, index, "invalid hybrid residue row extent");
    target[i] = uint8_t(row.rhs % p);
    for (size_t j = 0; j < row.count; ++j) {
      if (!work.take()) return false;
      const auto column = bank.coefficients[row.first + j].column;
      if (column >= bank.columns)
        return fail(err, errc::invalid_graph, column, "hybrid residue column outside bank");
      if (!positions[column]) positions[column] = count++;
    }
  }
  if (!columns.reset(slate.size, count, err)) return false;
  for (size_t i = 0; i < slate.size; ++i) {
    if (!work.take()) return false;
    columns.at(i)[i] = uint8_t(p - 1);
    columns.costs[i] = packing.prices[bank.columns + i];
    const auto& row = bank.rows[slate.data[i].row];
    for (size_t j = 0; j < row.count; ++j) {
      if (!work.take()) return false;
      const auto [column, value] = bank.coefficients[row.first + j];
      const auto id = positions[column];
      auto& entry = columns.at(id)[i];
      entry = uint8_t((entry + p + value % int64_t(p)) % p);
      columns.costs[id] = packing.prices[column];
    }
  }
  columns.count = count;
  return true;
}

bool quotient(priced_vectors& columns, buffer<uint8_t>& target, unsigned p, memory_budget& memory,
              topology_bound_meter& work, bool& zero, error& err) noexcept {
  echelon free{memory, work, target.size(), p};
  if (!free.setup(err)) return false;
  for (size_t i = 0; i < columns.count; ++i) {
    if (!work.take()) return false;
    if (!columns.costs[i] && !free.insert(columns.at(i), 1)) return false;
  }
  size_t leading{};
  if (!free.reduce(target.data(), 0, true, leading)) return false;
  zero = leading == target.size();
  if (zero) return true;

  // Compact in place. The number of interned vectors cannot exceed the
  // number already read. Equal columns may be bought at the lowest price
  // since their total coefficient may be reduced modulo p for free.
  const auto original = columns.count;
  columns.count = 0;
  bool capped = false;
  for (size_t i = 0; i < original; ++i) {
    if (!work.take()) return false;
    if (!columns.costs[i]) continue;
    auto* value = columns.at(i);
    if (!free.reduce(value, 0, true, leading)) return false;
    if (leading != target.size() && !columns.offer(value, columns.costs[i], capped)) return false;
  }
  return !capped || fail(err, errc::invalid_graph, original, "hybrid residue compaction grew");
}

struct trellis {
  priced_vectors& columns;
  const buffer<uint8_t>& target;
  unsigned p;
  size_t cap;
  memory_budget& memory;
  topology_bound_meter& work;
  hybrid_dp_report& report;
  error& err;

  bool component(const buffer<size_t>& rows, const buffer<size_t>& order, bool& capped) noexcept {
    const auto n = rows.size();
    buffer<uint8_t> scratch{memory, true}, need{memory, true};
    echelon suffix{memory, work, n, p};
    if (!work.take(n) || !scratch.resize(n, err) || !work.take(n) ||
        !need.resize(n, err) || !suffix.setup(err)) return false;
    for (size_t k = order.size(); k; --k) {
      if (!work.take(n)) return false;
      const auto* column = columns.at(order[k - 1]);
      for (size_t j = 0; j < n; ++j) scratch[j] = column[rows[j]];
      if (!suffix.insert(scratch.data(), k)) return false;
    }
    priced_vectors first{memory, work}, second{memory, work};
    auto* current = &first;
    auto* next = &second;
    if (!current->reset(n, 1, err) || !work.take(n)) return false;
    for (size_t i = 0; i < n; ++i) current->at(0)[i] = target[rows[i]];
    current->count = 1;
    for (size_t k = 0; k < order.size(); ++k) {
      const auto limit = current->count > cap / p ? cap : current->count * p;
      if (!next->reset(n, limit, err)) return false;
      const auto* column = columns.at(order[k]);
      const auto price = columns.costs[order[k]];
      for (size_t i = 0; i < current->count; ++i) {
        const auto* state = current->at(i);
        for (unsigned a = 0; a < p; ++a) {
          if (!work.take(n)) return false;
          for (size_t j = 0; j < n; ++j)
            scratch[j] = need[j] = uint8_t((state[j] + (p - a) * column[rows[j]]) % p);
          size_t leading{};
          if (!suffix.reduce(scratch.data(), k + 1, false, leading)) return false;
          if (leading != n) continue;
          uint64_t cost{};
          if (!checked_mul(price, a, cost) || !checked_add(current->costs[i], cost, cost))
            return fail(err, errc::overflow, k, "hybrid residue price overflows");
          if (!next->offer(need.data(), cost, capped)) return false;
          if (capped) return true;
          if (report.peak < next->count) report.peak = next->count;
        }
      }
      if (!next->count)
        return fail(err, errc::invalid_graph, k, "hybrid residue system lost its slack solution");
      auto* old = current;
      current = next;
      next = old;
    }
    // The empty suffix admits only the zero outstanding syndrome.
    if (!order.size() || current->count != 1)
      return fail(err, errc::invalid_graph, n, "incomplete hybrid residue component");
    return checked_add(report.extra, current->costs[0], report.extra) ||
           fail(err, errc::overflow, n, "hybrid residue total overflows");
  }

  bool solve(bool& capped) noexcept {
    buffer<size_t> stack{memory, true}, rows{memory, true}, order{memory, true};
    buffer<uint8_t> seen{memory, true}, used{memory, true};
    const auto n = target.size();
    if (!work.take(n) || !seen.resize(n, err) || !work.take(columns.count) ||
        !used.resize(columns.count, err) || !work.take(n) || !stack.reserve(n, err) ||
        !work.take(n) || !rows.reserve(n, err) || !work.take(columns.count) ||
        !order.reserve(columns.count, err)) return false;
    // Traverse the paid column incidence graph only from nonzero target
    // coordinates. Every other component has the zero solution.
    for (size_t start = 0; start < n; ++start) {
      if (!work.take()) return false;
      if (!target[start] || seen[start]) continue;
      rows.clear();
      order.clear();
      seen[start] = 1;
      if (!stack.push(start, err)) return false;
      while (!stack.empty()) {
        const auto row = stack[stack.size() - 1];
        stack.pop();
        if (!work.take() || !rows.push(row, err)) return false;
        for (size_t id = 0; id < columns.count; ++id) {
          if (!work.take()) return false;
          const auto* value = columns.at(id);
          if (used[id] || !value[row]) continue;
          used[id] = 1;
          if (!work.take(n) || !order.push(id, err)) return false;
          for (size_t j = 0; j < n; ++j) {
            if (!value[j] || seen[j]) continue;
            seen[j] = 1;
            if (!stack.push(j, err)) return false;
          }
        }
      }
      if (!component(rows, order, capped)) return false;
      if (capped) return true;
    }
    return true;
  }
};

} // namespace

bool prove_hybrid_dp(const hybrid_bank& bank, topology_weight_slate_view slate, const hybrid_packing& packing,
                     unsigned prime, size_t cap, memory_budget& memory, topology_bound_meter& work,
                     hybrid_dp_report& report, error& err) noexcept {
  report = {};
  if (!work.take()) return false;
  if (prime < 2 || prime > 251)
    return fail(err, errc::invalid_graph, prime, "invalid hybrid residue prime");
  for (unsigned factor = 2; factor * factor <= prime; ++factor)
    if (prime % factor == 0) return fail(err, errc::invalid_graph, prime, "composite hybrid residue modulus");
  if (!packing.denominator || (slate.size && !slate.data) || slate.size > SIZE_MAX - bank.columns ||
      packing.prices.size() != bank.columns + slate.size)
    return fail(err, errc::invalid_graph, slate.size, "invalid hybrid residue packing extent");
  if (!cap) return true;
  hybrid_dp_report candidate{0, 1, false};
  if (slate.size) {
    priced_vectors columns{memory, work};
    buffer<uint8_t> target{memory, true};
    bool zero{};
    if (!transpose(bank, slate, packing, prime, memory, work, columns, target, err) ||
        !quotient(columns, target, prime, memory, work, zero, err)) return false;
    if (!zero) {
      bool capped{};
      trellis dp{columns, target, prime, cap, memory, work, candidate, err};
      if (!dp.solve(capped)) return false;
      if (capped) { report.peak = candidate.peak; return true; }
    }
  }
  candidate.complete = true;
  report = candidate;
  return true;
}

bool hybrid_parity_threshold(const hybrid_bank& bank, topology_weight_slate_view slate,
                             const hybrid_packing& packing, memory_budget& memory,
                             topology_bound_meter& work, uint64_t& extra, error& err) noexcept {
  extra = 0;
  if (!work.take()) return false;
  if (!packing.denominator || (slate.size && !slate.data) || slate.size > SIZE_MAX - bank.columns ||
      packing.prices.size() != bank.columns + slate.size)
    return fail(err, errc::invalid_graph, slate.size, "invalid parity threshold packing");
  if (!slate.size) return true;
  const auto d = packing.denominator;
  const auto gap = (d - packing.numerator % d) % d;
  // Start afresh. A capped traversal may have partially priced a component.
  // The target is the RHS of Az - slack = b, all variables integral and
  // nonnegative. Every solution of residual cost <= gap uses only columns
  // priced <= gap. Span membership relaxes both multiplicities and costs.
  priced_vectors columns{memory, work};
  buffer<uint8_t> target{memory, true};
  echelon cheap{memory, work, slate.size, 2};
  if (!transpose(bank, slate, packing, 2, memory, work, columns, target, err) ||
      !cheap.setup(err)) return false;
  uint64_t smallest{};
  for (size_t i = 0; i < columns.count; ++i) {
    if (!work.take()) return false;
    const auto price = columns.costs[i];
    if (price <= gap) {
      if (!cheap.insert(columns.at(i), 1)) return false;
    } else if (!smallest || price < smallest) smallest = price;
  }
  size_t leading{};
  if (!cheap.reduce(target.data(), 0, false, leading)) return false;
  if (leading < slate.size) extra = smallest;
  return true;
}

} // namespace matsen
