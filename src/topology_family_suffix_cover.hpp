#pragma once

#include "topology_family_suffix.hpp"

namespace matsen::family::suffix_detail {

// Each remaining child tuple and incoming address has a witness set W of
// owners accepting that entire continuation. A prefix P can realize the
// continuation iff P intersects W. The largest equivalent prefix is all
// owners minus the union of W disjoint from P. It includes owners covered
// by several other products together even when no individual one suffices.
struct cover_plan {
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  cover_stats& stats;

  // The number of different W can be exponential. The fixed local caps
  // abandon the whole auxiliary plan, leaving B14's exact intersections
  // and single-product reductions intact. Hard command limits still stop
  // the computation. No partial witness list ever reaches the forward pass.
  static constexpr size_t word_limit = 65536;
  static constexpr uint64_t plan_limit = 3u << 18;
  buffer<uint64_t> rows{memory, true}, key{memory, true}, missing{memory, true};
  buffer<size_t> boundary{memory, true}, cursor{memory, true};
  size_t width{}, owners{}, first_part{};
  uint64_t available{};
  bool active{};

  bool cap() noexcept {
    ++stats.capped;
    active = false;
    return false;
  }

  bool take(size_t amount) noexcept {
    if (amount > available) return cap();
    available -= amount;
    stats.planning_work += amount;
    return work.take(amount);
  }

  // If W is a union of other rows, its hit bit is their OR. Intersection
  // with the next child mask distributes over that union too. Remove these
  // redundant rows before constructing the preceding layer.
  bool redundant(size_t start, size_t skip, bool& result) noexcept {
    if (!take(width)) return false;
    for (size_t w = 0; w < width; ++w) missing[w] = key[w];
    for (size_t pos = start; pos < rows.size(); pos += width) {
      if (pos == skip) continue;
      if (!take(width)) return false;
      uint64_t outside{};
      for (size_t w = 0; w < width; ++w) outside |= rows[pos + w] & ~key[w];
      if (outside) continue;
      if (!take(width)) return false;
      uint64_t rest{};
      for (size_t w = 0; w < width; ++w) {
        missing[w] &= ~rows[pos + w];
        rest |= missing[w];
      }
      if (!rest) {
        result = true;
        return true;
      }
    }
    result = false;
    return true;
  }

  bool offer(size_t start) noexcept {
    bool covered{};
    if (!redundant(start, SIZE_MAX, covered)) return false;
    if (covered) {
      ++stats.redundant_rows;
      return true;
    }
    if (width > word_limit - rows.size()) return cap();
    if (!take(width)) return false;
    for (uint64_t word : key) {
      if (rows.size() == rows.capacity() && !take(rows.size())) return false;
      if (!rows.push(word, err)) return false;
    }
    return true;
  }

  bool save(size_t part) noexcept {
    // A row admitted early can be covered by later arrivals. Retest each
    // row against the other surviving rows before publishing this layer.
    const size_t start = boundary[part + 1];
    for (size_t pos = start; pos < rows.size();) {
      if (!take(width)) return false;
      for (size_t w = 0; w < width; ++w) key[w] = rows[pos + w];
      bool covered{};
      if (!redundant(start, pos, covered)) return false;
      if (covered) {
        ++stats.redundant_rows;
        if (!take(width)) return false;
        const auto last = rows.size() - width;
        for (size_t w = 0; w < width; ++w) rows[pos + w] = rows[last + w];
        if (!rows.resize(last, err)) return false;
      } else {
        pos += width;
      }
    }
    const size_t n = (rows.size() - start) / width;
    if (!n) return fail(err, errc::invalid_graph, part, "no suffix witnesses");
    boundary[part] = rows.size();
    ++stats.layers;
    stats.witness_rows += n;
    if (stats.max_rows < n) stats.max_rows = n;
    // A private witness for each owner distinguishes every owner set.
    // Extend those witnesses by any allowed earlier child of that owner.
    // Earlier layers cannot admit a union reduction either.
    if (n == owners) {
      if (!take(n * width)) return false;
      size_t bits{};
      for (size_t i = start; i < rows.size(); ++i)
        bits += size_t(__builtin_popcountll(rows[i]));
      // Rows are nonempty and pairwise distinct.
      if (bits == owners) first_part = part + 1;
    }
    return true;
  }

  bool addresses(const buffer<size_t>& members, const buffer<size_t>& begin,
                 const buffer<size_t>& slots, size_t arity) noexcept {
    if (arity > word_limit) return cap();
    if (!take(owners + arity + 1 + width * 2) || !cursor.resize(owners, err) ||
        !boundary.resize(arity + 1, err) || !key.resize(width, err) || !missing.resize(width, err))
      return false;
    rows.clear();
    boundary[arity] = 0;
    for (size_t i = 0; i < owners; ++i) cursor[i] = begin[members[i]];
    // Each globally unique slot index encodes its physical ancestor and
    // child span. Merge the sorted address lists without mixing ancestors.
    for (;;) {
      if (!take(2 * owners + width)) return false;
      size_t low = SIZE_MAX;
      for (size_t i = 0; i < owners; ++i)
        if (cursor[i] < begin[members[i] + 1] && slots[cursor[i]] < low) low = slots[cursor[i]];
      if (low == SIZE_MAX) break;
      for (auto& x : key) x = 0;
      for (size_t i = 0; i < owners; ++i) {
        if (cursor[i] < begin[members[i] + 1] && slots[cursor[i]] == low) {
          key[i / 64] |= uint64_t{1} << (i % 64);
          ++cursor[i];
        }
      }
      if (!offer(0)) return false;
    }
    return save(arity - 1);
  }

  bool start(const buffer<size_t>& members, const buffer<size_t>& begin,
             const buffer<size_t>& slots, size_t arity) noexcept {
    owners = members.size();
    active = owners >= 3;  // A genuinely collective cover needs three owners.
    if (!active) return true;
    ++stats.partitions;
    width = 1 + (owners - 1) / 64;
    first_part = 0;
    available = plan_limit;
    return addresses(members, begin, slots, arity) || !active;
  }

  bool prepend(size_t part, const buffer<uint64_t>& column) noexcept {
    if (part <= first_part) return true;
    const auto start = boundary[part];
    for (size_t pos = boundary[part + 1]; pos < start; pos += width) {
      for (size_t i = 0; i < column.size(); i += width) {
        if (!take(width)) return !active;
        uint64_t any{};
        for (size_t w = 0; w < width; ++w) {
          key[w] = rows[pos + w] & column[i + w];
          any |= key[w];
        }
        if (any && !offer(start)) return !active;
      }
    }
    return save(part - 1) || !active;
  }

  bool saturate(size_t part, uint64_t* prefix) noexcept {
    if (part < first_part) return true;
    const auto initial = work.used;
    if (!work.take(width)) return false;
    // A singleton's closure will reduce to the same representative under
    // B14. A full owner mask already equals its closure.
    size_t bits{};
    for (size_t w = 0; w < width; ++w) bits += size_t(__builtin_popcountll(prefix[w]));
    if (bits >= 2 && bits < owners) {
      ++stats.queries;
      if (!work.take(2 * width)) return false;
      for (auto& x : missing) x = 0;
      for (size_t pos = boundary[part + 1]; pos < boundary[part]; pos += width) {
        if (!work.take(width)) return false;
        uint64_t hit{};
        for (size_t w = 0; w < width; ++w) hit |= rows[pos + w] & prefix[w];
        if (hit) continue;
        if (!work.take(width)) return false;
        for (size_t w = 0; w < width; ++w) missing[w] |= rows[pos + w];
      }
      bool changed = false;
      for (size_t w = 0; w < width; ++w) {
        uint64_t saturated = ~missing[w];
        if (w + 1 == width && owners % 64) saturated &= (uint64_t{1} << (owners % 64)) - 1;
        if (prefix[w] != saturated) changed = true;
        prefix[w] = saturated;
      }
      if (changed) ++stats.expanded;
    }
    stats.query_work += work.used - initial;
    return true;
  }
};

}  // namespace matsen::family::suffix_detail
