#include "topology_certify_spread.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

struct site {
  size_t first{}, size{};
  bool informative{}, negative{};
};
struct incidence {
  size_t row{};
  double value{};
};

// Coordinate ascent on sum min(1,price[i]) over informative sites. Moving
// mass from d to r costs no objective. A row can only lose slack when its
// coefficient at d exceeds that at r. Reject receivers with negative entries
// so it suffices to intersect just the two incidence lists.
struct exchange {
  topology_bound_input input;
  const hybrid_bank& bank;
  const double* original;
  double* prices;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<site> sites{memory, true};
  buffer<incidence> items{memory, true};
  buffer<double> slack{memory, true};

  bool prepare() noexcept {
    if (!work.take(input.sites) || !sites.resize(input.sites, err) ||
        !work.take(bank.rows.size()) || !slack.resize(bank.rows.size(), err)) return false;
    size_t entries{};
    for (size_t j = 0; j < bank.rows.size(); ++j) {
      const auto& row = bank.rows[j];
      if (!work.take(1) || !work.take(row.count)) return false;
      double s = -double(row.rhs);
      for (size_t k = 0; k < row.count; ++k) {
        const auto c = bank.coefficients[row.first + k];
        s += double(c.value) * original[c.column];
        if (c.column >= input.sites) continue;
        ++entries;
        ++sites[c.column].size;
        if (c.value < 0) sites[c.column].negative = true;
      }
      slack[j] = s;
    }
    if (!work.take(entries) || !items.resize(entries, err) || !work.take(input.sites)) return false;
    size_t start{};
    for (size_t i = 0; i < input.sites; ++i) {
      auto& a = sites[i];
      a.first = start;
      start += a.size;
      a.size = 0;
      const auto& col = input.columns[i];
      if (col.size < 2) continue;
      if (!work.take(col.size)) return false;
      unsigned seen{}, repeated{};
      if (col.size < input.leaves) repeated = col.reference_mask;
      for (size_t j = 0; j < col.size; ++j) {
        const auto mask = col.deviations[j].mask;
        repeated |= seen & mask;
        seen |= mask;
      }
      a.informative = (repeated & (repeated - 1)) != 0;
    }
    for (size_t j = 0; j < bank.rows.size(); ++j) {
      const auto& row = bank.rows[j];
      if (!work.take(1) || !work.take(row.count)) return false;
      for (size_t k = 0; k < row.count; ++k) {
        const auto c = bank.coefficients[row.first + k];
        if (c.column >= input.sites) continue;
        auto& a = sites[c.column];
        items[a.first + a.size++] = {j, double(c.value)};
      }
    }
    return true;
  }

  bool move(size_t d, size_t r, uint64_t& moves) noexcept {
    const auto& a = sites[d];
    const auto& b = sites[r];
    if (!work.take(a.size + b.size)) return false;
    double amount = prices[d] - 1;
    if (amount > 1 - prices[r]) amount = 1 - prices[r];
    size_t t{};
    for (size_t i = 0; i < a.size; ++i) {
      const auto [row, v] = items[a.first + i];
      if (v <= 0) continue;
      while (t < b.size && items[b.first + t].row < row) ++t;
      const double u = t < b.size && items[b.first + t].row == row ? items[b.first + t].value : 0.;
      if (v > u && slack[row] < (v - u) * amount) amount = slack[row] / (v - u);
      if (!(amount > 1e-7)) return true;
    }
    if (!work.take(a.size + b.size)) return false;
    for (size_t i = 0; i < a.size; ++i) {
      const auto c = items[a.first + i];
      slack[c.row] -= c.value * amount;
    }
    for (size_t i = 0; i < b.size; ++i) {
      const auto c = items[b.first + i];
      slack[c.row] += c.value * amount;
    }
    prices[d] -= amount;
    prices[r] += amount;
    ++moves;
    return true;
  }

  bool run(uint64_t seed, uint64_t& moves) noexcept {
    if (!prepare()) return false;
    const auto start = work.used;
    // Search receivers in the most restrictive donor row. The cap bounds
    // exploration alone. Every operation still charges the outer meter.
    for (size_t i = 0; i < sites.size(); ++i) {
      if (!work.take()) return false;
      const auto d = (i + seed % sites.size()) % sites.size();
      if (prices[d] <= 1.0000001) continue;
      const auto& a = sites[d];
      if (!work.take(a.size)) return false;
      size_t pick = SIZE_MAX;
      double gap{};
      for (size_t j = 0; j < a.size; ++j) {
        const auto c = items[a.first + j];
        if (c.value <= 0) continue;
        const double ratio = slack[c.row] / c.value;
        if (pick == SIZE_MAX || ratio < gap) {
          gap = ratio;
          pick = c.row;
        }
      }
      if (pick == SIZE_MAX) continue;
      const auto& row = bank.rows[pick];
      for (size_t j = 0; j < row.count && prices[d] > 1.0000001; ++j) {
        if (work.used - start >= 16'000'000) return true;
        if (!work.take()) return false;
        const auto r = bank.coefficients[row.first + (j + seed % row.count) % row.count].column;
        if (r >= input.sites || prices[r] >= 0.9999999 || sites[r].negative || !sites[r].informative)
          continue;
        if (!move(d, r, moves)) return false;
      }
    }
    return true;
  }
};

} // namespace

bool spread_bank::begin(topology_bound_input input, const hybrid_bank& bank, const buffer<double>& prices,
                        uint64_t turn, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (!input.sites || !input.columns || input.sites != bank.sites || bank.sites > bank.columns ||
      bank.columns != prices.size() || (sites && sites != input.sites) || input.sites > SIZE_MAX / capacity)
    return fail(err, errc::invalid_graph, 0, "conflict price dimensions disagree");
  sites = input.sites;
  if (!count && (!work.take(sites * capacity) || !points.resize(sites * capacity, err) ||
                 !work.take(sites) || !reply.resize(sites, err))) return false;
  proposals.clear();
  auto* p = points.data() + cursor * sites;
  if (!work.take(2 * sites)) return false;
  for (size_t i = 0; i < sites; ++i) p[i] = p[sites + i] = prices[i];
  exchange step{input, bank, prices.data(), p + sites, memory, work, err};
  if (!step.run(turn, transfers)) return false;
  cursor = (cursor + 2) % capacity;
  if (count < capacity) count += 2;
  return true;
}

bool spread_bank::observe(const wide_recipe& batch, const buffer<unsigned>& debits,
                          topology_bound_meter& work, error& err) noexcept {
  if (!count || debits.size() != batch.primitives.size())
    return fail(err, errc::invalid_graph, 0, "missing conflict prices or shape scores");
  for (size_t j = 0; j < debits.size(); ++j) {
    const auto p = batch.primitives[j];
    if (!work.take()) return false;
    if (p.kind != hybrid_kind::shape || p.count <= p.index || p.count > 71 ||
        p.first > batch.labels.size() || p.count > batch.labels.size() - p.first)
      return fail(err, errc::invalid_graph, j, "invalid conflict shape");
    margins row{};
    if (!work.take((p.count - p.index + 1) * count)) return false;
    for (size_t h = 0; h < count; ++h) {
      double cost{}, scale{1};
      for (size_t i = p.index; i < p.count; ++i) {
        const auto label = batch.labels[p.first + i];
        if (!label.block || label.block > sites)
          return fail(err, errc::invalid_graph, j, "conflict site out of range");
        cost += double(label.tip) * points[h * sites + label.block - 1];
        if (double(label.tip) > scale) scale = double(label.tip);
      }
      row.gap[h] = (double(debits[j]) - cost) / scale;
    }
    if ((proposals.size() == proposals.capacity() && !work.take(proposals.size())) ||
        !proposals.push(row, err)) return false;
  }
  return true;
}

bool spread_bank::respond(topology_bound_meter& work, error& err) noexcept {
  if (!count) return fail(err, errc::invalid_graph, 0, "empty conflict price history");
  // Greedy finite maximin game. At each step add the row maximizing the
  // worst cumulative normalized violation. Repetition represents mass.
  double sum[capacity]{}, best{}, single{};
  size_t worst = (cursor + capacity - 2) % capacity;
  for (size_t k = 0; k < 16 && !proposals.empty(); ++k) {
    size_t pick{}, weak{};
    double gain{};
    for (size_t i = 0; i < proposals.size(); ++i) {
      if (!work.take(count)) return false;
      const auto& row = proposals[i];
      size_t low{};
      for (size_t j = 1; j < count; ++j)
        if (sum[j] + row.gap[j] < sum[low] + row.gap[low]) low = j;
      const auto margin = sum[low] + row.gap[low];
      if (!i || margin > gain) {
        pick = i;
        gain = margin;
        weak = low;
      }
    }
    auto& winner = proposals[pick];
    if (!winner.used) ++votes;
    winner.used = true;
    if (!work.take(count)) return false;
    for (size_t h = 0; h < count; ++h) sum[h] += winner.gap[h];
    if (!k) single = gain;
    if (!k || gain > best * double(k + 1)) {
      best = gain / double(k + 1);
      worst = weak;
    }
  }
  if (best > single + 1e-7) ++complementary;
  // Seek complementary witnesses on the least separated historical point.
  // Include a small mean component to suppress overspecialized responses.
  if (!work.take(sites * count) || !work.take(sites)) return false;
  for (size_t i = 0; i < sites; ++i) {
    double avg{};
    for (size_t h = 0; h < count; ++h) avg += points[h * sites + i] / double(count);
    reply[i] = 0.75 * points[worst * sites + i] + 0.25 * avg;
  }
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
