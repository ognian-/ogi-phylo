#include "larch3_joint_spectral.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3 {

// Across a unit edge a child asks zero inside its optimal mask, one
// otherwise, in addition to its base cost. At a hard fork choose a
// parent state with the most votes, without resolving the fork.
struct joint_panel::votes {
  uint64_t cost{}, degree{};
  uint32_t tally[8][4]{};

  void add(const row& child, size_t count) noexcept {
    ++degree;
    cost += child.cost;
    for (size_t s = 0; s < count; ++s)
      for (unsigned b = 0; b < 4; ++b) tally[s][b] += (child.masks[s] >> b) & 1;
  }

  row finish(size_t count, const row* remove = nullptr) const noexcept {
    row answer{cost - (remove ? remove->cost : 0)};
    const auto branches = degree - (remove != nullptr);
    for (size_t s = 0; s < count; ++s) {
      uint32_t best{};
      for (unsigned b = 0; b < 4; ++b) {
        const auto n = tally[s][b] - (remove ? (remove->masks[s] >> b) & 1u : 0u);
        if (n > best) { best = n; answer.masks[s] = 0; }
        if (n == best) answer.masks[s] |= uint8_t(1u << b);
      }
      answer.cost += branches - best;
    }
    return answer;
  }
};

uint64_t joint_panel::close(const row& a, const row& b) const noexcept {
  auto total = a.cost + b.cost;
  for (size_t s = 0; s < report.pilot_sites; ++s) total += !(a.masks[s] & b.masks[s]);
  return total;
}

bool joint_panel::prepare(uint64_t& base) noexcept {
  const auto count = report.pilot_sites, n = t.order.size();
  if (!t.input || !count || count > 8 || n > UINT32_MAX)
    return fail(err, errc::invalid_graph, n, "invalid pilot geometry");
  if (!work.take(2 * n) || !inside.resize(n, err) || !outside.resize(n, err)) return false;
  auto& reference = outside[t.root];
  for (size_t s = 0; s < count; ++s) {
    const auto site = report.pilot_positions[s];
    if (!site || site > t.input->reference_sequence.size)
      return fail(err, errc::invalid_graph, site, "invalid pilot coordinate");
    for (size_t j = 0; j < s; ++j)
      if (report.pilot_positions[j] == site)
        return fail(err, errc::invalid_graph, site, "pilot coordinate appears twice");
    reference.masks[s] = t.reference(int32_t(site));
  }
  for (auto v : t.order) {
    if (!work.take()) return false;
    if (t.degree(v)) continue;
    inside[v] = reference;
    const auto span = t.leaf_rows[v];
    for (size_t s = 0; s < count; ++s) {
      const auto site = int32_t(report.pilot_positions[s]);
      size_t low{}, high = span.count;
      if (!work.take()) return false;
      while (low < high) {
        if (!work.take()) return false;
        const auto mid = low + (high - low) / 2;
        const auto item = t.leaf_masks[span.begin + mid];
        if (item.site == site) { inside[v].masks[s] = item.mask; break; }
        if (item.site < site) low = mid + 1;
        else high = mid;
      }
    }
  }
  for (size_t i = n; i > 1; --i) {
    const auto v = t.order[i - 1], degree = t.degree(v);
    if (!degree) continue;
    if (!work.take((degree + 1) * count * 4)) return false;
    votes input{};
    for (size_t j = 0; j < degree; ++j) input.add(inside[t.child(v, j)], count);
    inside[v] = input.finish(count);
  }
  // The exterior at v is exactly the component on the opposite end
  // of its incoming edge. Root the reference component at the fixed UA.
  for (size_t i = 1; i < n; ++i) {
    const auto v = t.order[i], degree = t.degree(v);
    if (!degree) continue;
    if (!work.take((2 * degree + 1) * count * 4)) return false;
    votes input{};
    input.add(outside[v], count);
    for (size_t j = 0; j < degree; ++j) input.add(inside[t.child(v, j)], count);
    for (size_t j = 0; j < degree; ++j) {
      const auto child = t.child(v, j);
      outside[child] = input.finish(count, &inside[child]);
    }
  }
  if (!work.take(count)) return false;
  base = close(inside[t.root], reference);
  return true;
}

bool joint_panel::price(const joint_contact_trial& trial, uint64_t& total) noexcept {
  const auto n = trial.layout.size(), count = report.pilot_sites;
  if (trial.connectors.size() != 1 || trial.connectors[0].root >= n ||
      trial.carrier >= outside.size() || trial.carrier == t.ua || n > UINT32_MAX)
    return fail(err, errc::invalid_graph, n, "invalid pilot replacement");
  if (!work.take(n) || !assembled.resize(n, err)) return false;
  for (size_t i = 0; i < n; ++i) {
    const auto item = trial.layout[i];
    if (item.atom != plateau_detail::none) {
      if (item.atom >= inside.size() || item.atom == t.ua || item.count)
        return fail(err, errc::invalid_graph, i, "invalid pilot atom");
      assembled[i] = inside[item.atom];
      continue;
    }
    if (!item.count || item.count > n || item.first > trial.links.size() ||
        item.count > trial.links.size() - item.first)
      return fail(err, errc::invalid_graph, i, "invalid pilot join");
    if (!work.take((item.count + 1) * count * 4)) return false;
    votes input{};
    for (size_t j = 0; j < item.count; ++j) {
      const auto child = trial.links[item.first + j];
      if (child >= i) return fail(err, errc::invalid_graph, i, "pilot expected bottom-up links");
      input.add(assembled[child], count);
    }
    assembled[i] = input.finish(count);
  }
  if (!work.take(count)) return false;
  total = close(assembled[trial.connectors[0].root], outside[trial.carrier]);
  return true;
}

namespace {
constexpr size_t width = 32;
struct spectrum {
  double x[width]{}, pairs[width][width]{};

  static void unpack(uint64_t mask, unsigned (&v)[3]) noexcept {
    for (auto& i : v) { i = __builtin_ctzll(mask); mask &= mask - 1; }
  }

  void normalize() noexcept {
    double high{};
    for (auto f : x) if (f > high) high = f;
    if (high > 0) for (auto& f : x) f /= high;
  }

  // Every unordered triple contributes one entry in each of three
  // unordered pair rows. Store both orders for the anchored decoder.
  void forward(const buffer<joint_cubic_term>& terms) noexcept {
    for (auto& side : pairs) for (auto& v : side) v = 0;
    for (const auto& t : terms) {
      unsigned v[3];
      unpack(t.mask, v);
      for (size_t j = 0; j < 3; ++j) {
        const auto a = v[(j + 1) % 3], b = v[(j + 2) % 3];
        pairs[a][b] += double(t.gain) * x[v[j]];
        pairs[b][a] = pairs[a][b];
      }
    }
  }

  void transpose(const buffer<joint_cubic_term>& terms, bool initial) noexcept {
    for (auto& f : x) f = 0;
    for (const auto& t : terms) {
      unsigned v[3];
      unpack(t.mask, v);
      for (size_t j = 0; j < 3; ++j)
        x[v[j]] += double(t.gain) * (initial ? 1 : pairs[v[(j + 1) % 3]][v[(j + 2) % 3]]);
    }
    normalize();
  }

  void decode(joint_cubic_term& term) const noexcept {
    unsigned v[3];
    unpack(term.mask, v);
    for (size_t i = 1; i < 3; ++i) if (x[v[i]] > x[v[0]]) ogi::swap(v[i], v[0]);
    const auto a = v[0];
    if (pairs[a][v[2]] > pairs[a][v[1]] ||
        (pairs[a][v[2]] == pairs[a][v[1]] && v[2] < v[1])) ogi::swap(v[1], v[2]);
    term.anchor = a;
    term.partner = v[1];
    term.third = v[2];
    term.first = x[a];
    term.second = pairs[a][v[1]];
  }
};
} // namespace

bool order_joint_cubic(buffer<joint_cubic_term>& terms, bool spectral, uint64_t& iterations,
                       topology_bound_meter& work, error& err) noexcept {
  iterations = 0;
  if (terms.empty()) return work.take(0);
  if (terms.size() > 4960) return fail(err, errc::invalid_graph, terms.size(), "pilot tensor too large");
  if (!work.take(terms.size() + width * width)) return false;
  for (const auto& t : terms) {
    if (!t.gain || (t.mask >> width) || __builtin_popcountll(t.mask) != 3)
      return fail(err, errc::invalid_graph, t.mask, "pilot needs three distinct marked contacts");
  }
  // Fixed small domain, exact sparse products. Normalization bounds the
  // direction by one, so even the maximum uint64_t gains stay finite.
  spectrum op{};
  if (!work.take(12 * terms.size() + width * 3)) return false;
  op.transpose(terms, true);
  if (spectral) {
    for (size_t i = 0; i < 12; ++i) {
      if (!work.take(30 * terms.size() + width * (width + 3))) return false;
      op.forward(terms);
      op.transpose(terms, false);
      ++iterations;
    }
  }
  if (!work.take(74 * terms.size() + width * width)) return false;
  op.forward(terms);
  for (auto& term : terms) op.decode(term);
  if (terms.size() > 1) ogi::sort(terms.begin(), terms.end(), [](const auto& a, const auto& b) {
    if (a.first != b.first) return a.first > b.first;
    if (a.second != b.second) return a.second > b.second;
    if (a.gain != b.gain) return a.gain > b.gain;
    return a.mask < b.mask;
  });
  return work.take(0);
}
} // namespace matsen::larch3
