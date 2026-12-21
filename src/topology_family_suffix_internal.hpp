#pragma once

#include "topology_family_suffix_cover.hpp"

namespace matsen::family::suffix_detail {

// For each possible owner i, the continuation is the product of its
// incoming addresses and all remaining slots of accepted child classes.
// The union of these products represents a prefix. Preserve the union
// by folding identical factors and dropping contained products.
struct reducer {
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  suffix_stats stats{};
  cover_plan cover{memory, work, err, stats.cover};
  buffer<size_t> begin{memory, true}, addresses{memory, true}, representatives{memory, true};
  buffer<uint64_t> wider{memory, true}, strict{memory, true}, scratch{memory, true};
  size_t count{}, width{};

  // A validated slot index identifies both its physical parent and the
  // child span. A new compilation rebuilds the index even if only an
  // incoming edge changed. The unary UA is always a singleton partition.
  bool index(const family_graph& graph) noexcept {
    const auto start = work.used;
    const size_t n = graph.nodes.size(), edges = graph.children.size();
    if (!work.take(n + 1) || !begin.resize(n + 1, err) ||
        !work.take(edges) || !addresses.resize(edges, err)) return false;
    for (size_t child : graph.children) {
      if (!work.take()) return false;
      ++begin[child];
    }
    if (!work.take(n)) return false;
    for (size_t v = 1; v <= n; ++v) begin[v] += begin[v - 1];
    for (size_t k = graph.slots.size(); k--;) {
      const auto& slot = graph.slots[k];
      if (!work.take() || !work.take(slot.count)) return false;
      for (size_t j = 0; j < slot.count; ++j) {
        const auto child = graph.children[slot.begin + j];
        addresses[--begin[child]] = k;
      }
    }
    stats.incoming_edges = edges;
    stats.planning_work = work.used - start;
    return true;
  }

  bool contains(size_t larger, size_t smaller, bool& result) noexcept {
    result = false;
    size_t i = begin[smaller], j = begin[larger];
    const size_t m = begin[smaller + 1], n = begin[larger + 1];
    if (m - i > n - j) return true;
    while (i < m && j < n) {
      if (!work.take()) return false;
      if (addresses[i] < addresses[j]) return true;
      if (addresses[i] == addresses[j]) ++i;
      ++j;
    }
    result = i == m;
    return true;
  }

  bool prepare(const buffer<size_t>& members, size_t slots) noexcept {
    count = 0;
    if (members.size() < 2 || !slots) return true;
    width = 1 + (members.size() - 1) / 64;
    // Keep an input-defined cap so result bytes do not depend on the
    // available memory at replay. A skipped partition uses exact ordinary
    // intersections of the projected child classes.
    constexpr uint64_t cap = 8u << 20;
    uint64_t plane{}, rows{}, cells{};
    if (!checked_mul(members.size(), width, plane) ||
        !checked_mul(members.size(), slots, rows) || !checked_mul(rows, width, cells) ||
        cells > cap / sizeof(uint64_t)) {
      ++stats.skipped_partitions;
      return true;
    }
    const auto bytes = (plane + cells + width) * sizeof(uint64_t) + rows * sizeof(size_t);
    if (bytes > cap) {
      ++stats.skipped_partitions;
      return true;
    }
    ++stats.planned_partitions;
    if (stats.peak_plan_bytes < bytes) stats.peak_plan_bytes = bytes;
    count = members.size();
    wider.clear();
    strict.clear();
    if (!work.take(plane) || !wider.resize(plane, err) ||
        !work.take(cells) || !strict.resize(cells, err) ||
        !work.take(rows) || !representatives.resize(rows, err) ||
        !work.take(width) || !scratch.resize(width, err)) return false;
    for (size_t i = 0; i < count; ++i) {
      if (!work.take(count)) return false;
      for (size_t j = 0; j < count; ++j) {
        bool accepts = true;
        if (i != j) {
          ++stats.address_comparisons;
          if (!contains(members[j], members[i], accepts)) return false;
        }
        if (accepts) wider[i * width + j / 64] |= uint64_t{1} << (j % 64);
      }
    }
    return true;
  }

  // Traverse slots backwards. At the point immediately AFTER slot k,
  // wider[i] contains all j accepting everything i can still accept.
  bool save(size_t k) noexcept {
    for (size_t i = 0; i < count; ++i) {
      const size_t row = k * count + i;
      size_t rep = i;
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) {
        auto bits = wider[i * width + w];
        while (bits) {
          if (!work.take()) return false;
          ++stats.relation_entries;
          const auto j = w * 64 + size_t(__builtin_ctzll(bits));
          if (k && i != j) ++stats.suffix_comparisons;
          if (wider[j * width + i / 64] & (uint64_t{1} << (i % 64))) {
            if (j < rep) rep = j;
          } else {
            strict[row * width + w] |= uint64_t{1} << (j % 64);
          }
          bits &= bits - 1;
        }
      }
      representatives[row] = rep;
    }
    return true;
  }

  // An accepted class of child trees distinguishes all its accepting
  // owners from all nonaccepting ones in a single bitset operation.
  bool refine(const uint64_t* owners) noexcept {
    if (!work.take(width)) return false;
    for (size_t w = 0; w < width; ++w) {
      auto bits = owners[w];
      while (bits) {
        if (!work.take(width)) return false;
        const auto i = w * 64 + size_t(__builtin_ctzll(bits));
        for (size_t j = 0; j < width; ++j) wider[i * width + j] &= owners[j];
        bits &= bits - 1;
      }
    }
    return true;
  }

  bool reduce(size_t k, uint64_t* key) noexcept {
    if (!count) return true;
    if (cover.active && !cover.saturate(k, key)) return false;
    if (!work.take(3 * width)) return false;
    for (auto& x : scratch) x = 0;
    bool any{};
    for (size_t w = 0; w < width; ++w) {
      auto bits = key[w];
      while (bits) {
        if (!work.take(width)) return false;
        ++stats.owner_visits;
        const size_t i = w * 64 + size_t(__builtin_ctzll(bits)), row = k * count + i;
        uint64_t covered{};
        for (size_t j = 0; j < width; ++j) covered |= key[j] & strict[row * width + j];
        if (covered) {
          ++stats.strict_drops;
        } else {
          // The representative is canonical across all prefixes, even
          // when that physical owner did not witness the current prefix.
          const size_t rep = representatives[row];
          if (rep != i) ++stats.equivalent_swaps;
          scratch[rep / 64] |= uint64_t{1} << (rep % 64);
          any = true;
        }
        bits &= bits - 1;
      }
    }
    if (!any) return fail(err, errc::invalid_graph, k, "lost all suffix representatives");
    for (size_t w = 0; w < width; ++w) key[w] = scratch[w];
    return true;
  }
};

}  // namespace matsen::family::suffix_detail
