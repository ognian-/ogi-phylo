#include "topology_certify_diversity.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {
using mask = __uint128_t;
struct character {
  mask groups[4]{};
  uint64_t site{};
  unsigned states{};
  double price{};
};

struct partition {
  mask cells[128]{};
  size_t count{1};

  unsigned gain(const character& c) const noexcept {
    unsigned result{};
    for (size_t j = 0; j < count; ++j) {
      unsigned pieces{};
      for (unsigned v = 0; v < c.states; ++v)
        pieces += (cells[j] & c.groups[v]) != 0;
      result += pieces - 1;
    }
    return result;
  }

  void split(const character& c) noexcept {
    const auto old = count;
    for (size_t j = 0; j < old; ++j) {
      const auto cell = cells[j];
      bool first = true;
      for (unsigned v = 0; v < c.states; ++v) {
        const auto group = cell & c.groups[v];
        if (!group) continue;
        cells[first ? j : count++] = group;
        first = false;
      }
    }
  }
};

struct growth {
  topology_bound_input input;
  const double* prices;
  uint64_t seed;
  topology_bound_meter& work;
  wide_recipe& out;
  error& err;
  buffer<character> columns;
  mask all{};

  uint64_t draw() noexcept {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
  }

  bool scan() noexcept {
    // All tips fit in two words on small problems. On larger inputs use
    // a rotating window plus UA. Charge all original singleton floors.
    const auto n = input.leaves < 127 ? input.leaves : 127;
    const auto offset = input.leaves == n ? 0 : draw() % input.leaves;
    all = (mask{2} << n) - 1;
    for (size_t i = 0; i < input.sites; ++i) {
      const auto& c = input.columns[i];
      if (!work.take()) return false;
      if (c.size < 2) continue;
      if (!c.deviations || c.size > input.leaves || !__builtin_isfinite(prices[i]))
        return fail(err, errc::malformed, i, "invalid diversity character");
      character candidate{.site = i + 1, .states = 1, .price = prices[i] > 0 ? prices[i] : 0};
      candidate.groups[0] = all;
      unsigned index[9]{};
      for (size_t j = 0; j < c.size; ++j) {
        if (!work.take()) return false;
        const auto [tip, allele] = c.deviations[j];
        if (!allele || allele > 8 || (allele & (allele - 1)) || allele == c.reference_mask ||
            tip >= input.leaves || (j && tip <= c.deviations[j - 1].leaf))
          return fail(err, errc::malformed, i, "invalid diversity observation");
        if (!index[allele]) {
          if (candidate.states == 4) return fail(err, errc::malformed, i, "non-DNA diversity column");
          index[allele] = candidate.states++;
        }
        const auto k = tip >= offset ? tip - offset : input.leaves - (offset - tip);
        if (k >= n) continue;
        const auto bit = mask{1} << k;
        candidate.groups[0] &= ~bit;
        candidate.groups[index[allele]] |= bit;
      }
      unsigned repeats{};
      for (auto v : candidate.groups)
        repeats += (v & (v - 1)) != 0;
      if (repeats < 2) continue;
      if ((columns.size() == columns.capacity() && !work.take(columns.size())) ||
          !columns.push(candidate, err))
        return false;
    }
    return true;
  }

  bool path(size_t anchor, size_t width) noexcept {
    partition p;
    p.cells[0] = all;
    uint64_t sites[topology_projected_block::capacity]{};
    size_t chosen{}, base{}, debit{};
    double cost{}, best = 1e-8;
    for (size_t step = 0; step < width; ++step) {
      auto pick = anchor;
      if (step) {
        pick = columns.size();
        double maximum = -1.05;
        for (size_t j = 0; j < columns.size(); ++j) {
          const auto& c = columns[j];
          if (!work.take(1 + p.count * c.states)) return false;
          const auto gain = p.gain(c);
          if (!gain) continue;
          // A small loss can expose a subsequent complementary column.
          const double profit =
              double(gain) - double(c.states - 1) - c.price + 0.21 * (double(draw() >> 32) / 4294967296.0);
          if (profit > maximum) {
            pick = j;
            maximum = profit;
          }
        }
        if (pick == columns.size()) break;
      }
      const auto& c = columns[pick];
      if (!work.take(1 + p.count * c.states)) return false;
      p.split(c);
      sites[step] = c.site;
      cost += c.price;
      base += c.states - 1;
      const auto margin = double(p.count - 1) - double(base) - cost;
      if (margin > best) {
        best = margin;
        chosen = step + 1;
        debit = p.count - 1 - base;
      }
      if (p.count == 128 || p.count > input.leaves || (step > 6 && margin < -1.5)) break;
    }
    if (chosen < 2) return true;
    if (!work.take(chosen * chosen + chosen + 1)) return false;
    const auto first = out.labels.size();
    for (size_t i = 0; i < chosen; ++i) {
      const auto s = sites[i];
      auto j = i;
      while (j && s < sites[j - 1]) {
        sites[j] = sites[j - 1];
        --j;
      }
      sites[j] = s;
    }
    for (size_t i = 0; i < chosen; ++i)
      if ((out.labels.size() == out.labels.capacity() && !work.take(out.labels.size())) ||
          !out.labels.push({sites[i], 1}, err))
        return false;
    return (out.primitives.size() != out.primitives.capacity() || work.take(out.primitives.size())) &&
           out.primitives.push({hybrid_kind::diversity, debit, first, chosen}, err);
  }
};
} // namespace

bool discover_diversity(topology_bound_input input, const double* prices, size_t columns, uint64_t pass,
                        uint64_t width, uint64_t starts, memory_budget& memory, topology_bound_meter& work,
                        wide_recipe& out, error& err) noexcept {
  if (!input.columns || !input.leaves || !prices || columns < input.sites || width < 2 ||
      width > topology_projected_block::capacity || !starts)
    return fail(err, errc::malformed, columns, "invalid diversity search");
  growth g{input, prices, 0x24b8e3c3a5761b83ULL + pass, work, out, err, buffer<character>{memory, true}};
  if (!g.scan()) return false;
  const auto n = g.columns.size();
  if (n < 2) return true;
  const auto offset = g.draw() % n;
  // Bound the number of anchor starts per pass, recycling the slate for
  // a fresh set of tie breaks when there are fewer informative columns.
  for (size_t i = 0; i < starts; ++i)
    if (!g.path((i + offset) % n, width)) return false;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
