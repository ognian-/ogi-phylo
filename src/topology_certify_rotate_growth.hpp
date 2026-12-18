#pragma once

#include "topology_certify_weighted.hpp"

namespace matsen::larch3::topology_receipt_detail {

// The partition is the equality relation on named terminal words,
// including the fixed reference. For each present class, a new column
// creates one part per observed nonreference state and retains the
// reference part iff some class member has no deviation. Thus the
// change in class count can be evaluated on sparse deviations alone.
// Callers initialize the weighted basis first to check the sparse input.
// This predicts diversity. Publication always recounts the full block.
struct portable_growth {
  topology_bound_input input;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  struct group {
    size_t size{}, deviations{}, next[4]{};
    unsigned mask{};
  };
  buffer<group> groups{memory, true};
  buffer<size_t> owner{memory, true};
  buffer<uint8_t> states{memory, true};
  size_t classes{};

  bool reset() noexcept {
    if (!input.leaves || input.leaves >= SIZE_MAX || !input.columns)
      return fail(err, errc::invalid_graph, 0, "missing projection terminals");
    const auto n = size_t(input.leaves) + 1;
    if (!work.take(n) || !groups.resize(n, err) || !work.take(n) || !owner.resize(n, err) ||
        !work.take(n) || !states.resize(n, err)) return false;
    for (auto& i : owner) i = 0;
    groups[0] = {n};
    classes = 1;
    return true;
  }

  bool score(size_t id, size_t& delta) noexcept {
    const auto& c = input.columns[id - 1];
    if (!work.take(c.size) || !work.take(c.size)) return false;
    delta = 0;
    for (size_t j = 0; j < c.size; ++j) {
      const auto& d = c.deviations[j];
      auto& g = groups[owner[d.leaf]];
      delta += !(g.mask & d.mask);
      g.mask |= d.mask;
      if (++g.deviations == g.size) --delta;
    }
    for (size_t j = 0; j < c.size; ++j) {
      auto& g = groups[owner[c.deviations[j].leaf]];
      g.mask = g.deviations = 0;
    }
    return true;
  }

  bool refine(size_t id) noexcept {
    const auto& c = input.columns[id - 1];
    if (!work.take(c.size) || !work.take(owner.size()) || !work.take(owner.size()) ||
        !work.take(owner.size()) || !work.take(classes)) return false;
    for (auto& x : states) x = c.reference_mask;
    for (size_t j = 0; j < c.size; ++j) states[c.deviations[j].leaf] = c.deviations[j].mask;
    for (size_t i = 0; i < classes; ++i) groups[i] = {};
    classes = 0;
    for (size_t i = 0; i < owner.size(); ++i) {
      auto& to = groups[owner[i]].next[__builtin_ctz(unsigned(states[i]))];
      if (!to) to = ++classes;
      owner[i] = to - 1;
    }
    // New groups are numbered by first visit in this very order. Fold
    // their initialization into the charged terminal census.
    size_t visited{};
    for (auto i : owner) {
      if (i == visited) groups[visited++] = {};
      ++groups[i].size;
    }
    return true;
  }

  // At most two full blocks of proposals plus an independent seed.
  // Stable ties allow disjoint starts to produce different chains.
  template<class Cost, class Visit>
  bool grow(topology_projected_block seed, const uint64_t* choices, size_t n, size_t limit,
            Cost cost, Visit visit) noexcept {
    if (limit > topology_projected_block::capacity || !seed.count || seed.count > limit ||
        n > 64 || !choices)
      return fail(err, errc::invalid_graph, n, "invalid projection growth request");
    if (!reset() || !work.take(n + seed.count)) return false;
    for (size_t j = 0; j < seed.count + n; ++j) {
      const auto id = j < seed.count ? seed.sites[j] : choices[j - seed.count];
      if (!id || id > input.sites)
        return fail(err, errc::invalid_graph, id, "unknown projection coordinate");
    }
    for (size_t j = 0; j < seed.count; ++j)
      if (!refine(seed.sites[j])) return false;
    bool used[64]{};
    while (seed.count < limit) {
      if (!work.take(n * (seed.count + 1))) return false;
      size_t pick = n;
      double best{};
      for (size_t j = 0; j < n; ++j) {
        if (used[j]) continue;
        const auto id = choices[j];
        for (size_t k = 0; k < seed.count; ++k)
          if (id == seed.sites[k]) used[j] = true;
        if (used[j]) continue;
        size_t delta{};
        if (!score(id, delta)) return false;
        const auto x = double(delta) - cost(id);
        if (pick == n || x > best) { pick = j; best = x; }
      }
      if (pick == n) break;
      seed.sites[seed.count++] = choices[pick];
      if (!refine(choices[pick]) || !visit(seed, classes)) return false;
    }
    return true;
  }
};

} // namespace matsen::larch3::topology_receipt_detail
