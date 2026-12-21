#pragma once

#include "topology_family.hpp"

namespace matsen::family {

// Immutable base-2^32 values. {} is zero. Keep a handle only in the
// family_math that issued it, and only while its words remain live.
struct natural {
  size_t begin{}, count{};
};

class family_math {
  memory_budget& memory_;
  topology_bound_meter& work_;
  size_t max_limbs_;
  uint64_t state_;
  error& err_;
  buffer<uint32_t> pool_, scratch_;
  natural one_{};

  bool valid(natural) noexcept;
  bool prepare(size_t) noexcept;
  bool store(const uint32_t*, size_t, natural&) noexcept;
  bool calculate(bool product, natural, natural, natural&) noexcept;
  uint64_t next() noexcept;

 public:
  family_math(memory_budget&, topology_bound_meter&, size_t max_limbs, uint64_t seed, error&) noexcept;
  bool literal(uint64_t, natural&) noexcept;
  bool one(natural& result) noexcept { return literal(1, result); }
  bool add(natural, natural, natural&) noexcept;
  bool sub(natural, natural, natural&) noexcept;
  bool mul(natural, natural, natural&) noexcept;
  bool floor_divide(natural, uint64_t, natural&) noexcept;
  bool compare(natural, natural, int&) noexcept;  // -1, 0, +1
  bool decimal(natural, buffer<char>&) noexcept;  // Append digits without separators.

  // Both methods use the same SplitMix64 stream starting at seed, even
  // for seed zero. A bound of one consumes no words. Otherwise take
  // bit_width(bound) low bits of consecutive words, low word first,
  // discarding spare high bits. Retry on candidates >= bound. This maps
  // uniform input bits to [0,bound) without modulo bias.
  bool random_below(natural bound, natural& result) noexcept;
  bool pick_index(size_t n, size_t& result) noexcept;

  // A checkpoint is a pool prefix. Rewinding invalidates all later
  // allocations, retaining capacity, spent work and the current PRNG state.
  size_t checkpoint() const noexcept { return pool_.size(); }
  bool rewind(size_t) noexcept;
  // Roll back intermediate arithmetic while keeping one result alive.
  bool retain(size_t mark, natural& result) noexcept;
  bool import_count(family_math& from, natural value, natural& out) noexcept;
};

}  // namespace matsen::family
