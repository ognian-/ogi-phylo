#include "topology_family_math.hpp"

#include <ogi/bounded_natural.hpp>

namespace matsen::family {
namespace {

bool step(void* meter, ogi::natural_step) noexcept {
  return static_cast<topology_bound_meter*>(meter)->take();
}

}  // namespace

family_math::family_math(memory_budget& memory, topology_bound_meter& work, size_t max_limbs, uint64_t seed,
                         error& err) noexcept
    : memory_{memory},
      work_{work},
      max_limbs_{max_limbs},
      state_{seed},
      err_{err},
      pool_{memory, true},
      scratch_{memory, true} {}

bool family_math::valid(natural x) noexcept {
  if (!x.count && !x.begin) return true;
  return (x.count && x.count <= max_limbs_ && x.begin < pool_.size() && x.count <= pool_.size() - x.begin &&
          pool_[x.begin + x.count - 1]) ||
         fail(err_, errc::invalid_graph, x.begin, "invalid family integer handle");
}

bool family_math::rewind(size_t mark) noexcept {
  if (!work_.take()) return false;
  if (mark > pool_.size()) return fail(err_, errc::invalid_graph, mark, "invalid family integer checkpoint");
  if (one_.begin >= mark) one_ = {};
  return pool_.resize(mark, err_);
}

bool family_math::retain(size_t mark, natural& value) noexcept {
  if (!valid(value)) return false;
  if (!value.count || value.begin + value.count <= mark) return rewind(mark);
  if (!work_.take(value.count) || !prepare(value.count)) return false;
  const auto count = value.count;
  for (size_t i = 0; i < count; ++i) scratch_[i] = pool_[value.begin + i];
  return rewind(mark) && store(scratch_.data(), count, value);
}

bool family_math::import_count(family_math& from, natural value, natural& out) noexcept {
  if (!from.valid(value)) return false;
  if (this == &from || !value.count) {
    out = value;
    return true;
  }
  return store(from.pool_.data() + value.begin, value.count, out);
}

// Every operation initializes the whole prefix it reads. Do not copy
// the previous operation's temporary limbs when growing this buffer.
bool family_math::prepare(size_t count) noexcept {
  if (count <= scratch_.size()) return true;
  scratch_.clear();
  return work_.take(count) && scratch_.resize(count, err_);
}

// Source is a local literal or the arithmetic scratch, never the pool.
bool family_math::store(const uint32_t* words, size_t count, natural& out) noexcept {
  if (!count) {
    out = {};
    return true;
  }
  if (count > max_limbs_)
    return fail(err_, errc::resource_limit, max_limbs_, "family count limb limit exceeded");
  if (count == 1 && words[0] == 1 && one_.count) {
    out = one_;
    return true;
  }
  const auto begin = pool_.size();
  constexpr auto limit = SIZE_MAX / sizeof(uint32_t);
  if (count > limit - begin) return fail(err_, errc::overflow, begin, "family integer pool extent overflows");
  if (!work_.take(count)) return false;
  const auto required = begin + count;
  if (required > pool_.capacity()) {
    const auto doubled = pool_.capacity() <= limit / 2 ? 2 * pool_.capacity() : required;
    if (!work_.take(begin) || !pool_.reserve(doubled > required ? doubled : required, err_)) return false;
  }
  for (size_t i = 0; i < count; ++i)
    if (!pool_.push(words[i], err_)) return false;
  memory_.note_copy(count * sizeof(uint32_t));
  out = {begin, count};
  if (count == 1 && words[0] == 1) one_ = out;
  return true;
}

bool family_math::literal(uint64_t value, natural& out) noexcept {
  const uint32_t words[]{uint32_t(value), uint32_t(value >> 32)};
  return work_.take() && store(words, words[1] ? 2 : words[0] ? 1 : 0, out);
}

bool family_math::calculate(bool product, natural a, natural b, natural& out) noexcept {
  if (!work_.take() || !valid(a) || !valid(b)) return false;
  if (!a.count || !b.count) {
    out = product ? natural{} : a.count ? a : b;
    return true;
  }
  if (product && a.count == 1 && pool_[a.begin] == 1) {
    out = b;
    return true;
  }
  if (product && b.count == 1 && pool_[b.begin] == 1) {
    out = a;
    return true;
  }
  const auto plan = product ? ogi::natural_multiply_size_plan(a.count, b.count)
                            : ogi::natural_add_size_plan(a.count, b.count);
  if (!plan) return fail(err_, errc::overflow, 0, "family count arithmetic extent overflows");
  if (plan->minimum_result_limbs > max_limbs_)
    return fail(err_, errc::resource_limit, max_limbs_, "family count limb limit exceeded");
  if (!prepare(plan->scratch_limbs)) return false;
  const ogi::span<const uint32_t> x{pool_.data() + a.begin, a.count}, y{pool_.data() + b.begin, b.count};
  const ogi::span<uint32_t> scratch{scratch_.data(), plan->scratch_limbs};
  const ogi::natural_control control{&work_, step};
  const auto result = product ? ogi::natural_multiply(x, y, scratch, max_limbs_, control)
                              : ogi::natural_add(x, y, scratch, max_limbs_, control);
  if (result) return store(scratch_.data(), *result, out);
  if (result.error() == ogi::natural_errc::interrupted) return false;
  if (result.error() == ogi::natural_errc::result_limit)
    return fail(err_, errc::resource_limit, max_limbs_, "family count limb limit exceeded");
  return fail(err_, errc::invalid_graph, 0, "invalid family count arithmetic");
}

bool family_math::add(natural a, natural b, natural& out) noexcept { return calculate(false, a, b, out); }

bool family_math::mul(natural a, natural b, natural& out) noexcept { return calculate(true, a, b, out); }

bool family_math::floor_divide(natural a, uint64_t divisor, natural& out) noexcept {
  if (!divisor) return fail(err_, errc::invalid_graph, 0, "zero family count divisor");
  if (!valid(a) || !work_.take(a.count + 1) || !prepare(a.count)) return false;
  uint64_t remainder{};
  size_t used{};
  for (size_t j = a.count; j; --j) {
    const auto x = (__uint128_t(remainder) << 32) + pool_[a.begin + j - 1];
    scratch_[j - 1] = uint32_t(x / divisor);
    remainder = uint64_t(x % divisor);
    if (!used && scratch_[j - 1]) used = j;
  }
  return store(scratch_.data(), used, out);
}

bool family_math::compare(natural a, natural b, int& order) noexcept {
  if (!work_.take() || !valid(a) || !valid(b)) return false;
  if (a.count != b.count) {
    order = a.count < b.count ? -1 : 1;
    return true;
  }
  if (a.begin != b.begin) {
    for (size_t i = a.count; i; --i) {
      if (!work_.take()) return false;
      const auto x = pool_[a.begin + i - 1], y = pool_[b.begin + i - 1];
      if (x != y) {
        order = x < y ? -1 : 1;
        return true;
      }
    }
  }
  order = 0;
  return true;
}

bool family_math::sub(natural a, natural b, natural& out) noexcept {
  if (!work_.take() || !valid(a) || !valid(b)) return false;
  if (!b.count) {
    out = a;
    return true;
  }
  if (a.count < b.count) return fail(err_, errc::invalid_graph, 0, "negative family count difference");
  if (!prepare(a.count)) return false;
  uint64_t borrow{};
  size_t used{};
  for (size_t i = 0; i < a.count; ++i) {
    if (!work_.take()) return false;
    const auto x = uint64_t(pool_[a.begin + i]);
    const auto y = borrow + (i < b.count ? pool_[b.begin + i] : 0);
    scratch_[i] = uint32_t(x - y);
    borrow = x < y;
    if (scratch_[i]) used = i + 1;
  }
  if (borrow) return fail(err_, errc::invalid_graph, 0, "negative family count difference");
  return store(scratch_.data(), used, out);
}

bool family_math::decimal(natural x, buffer<char>& text) noexcept {
  if (!work_.take() || !valid(x) || !prepare(x.count) || !work_.take(x.count)) return false;
  for (size_t i = 0; i < x.count; ++i) scratch_[i] = pool_[x.begin + i];
  memory_.note_copy(x.count * sizeof(uint32_t));
  const auto first = text.size();
  const auto emit = [&]() noexcept {
    // Divide by 10^9, writing low digits first. Remainder < 10^9,
    // so the dividend fits in 64 bits and at most one limb drops.
    size_t width = x.count;
    do {
      uint64_t remainder{};
      for (size_t i = width; i; --i) {
        if (!work_.take()) return false;
        const auto dividend = (remainder << 32) | scratch_[i - 1];
        scratch_[i - 1] = uint32_t(dividend / 1'000'000'000);
        remainder = dividend % 1'000'000'000;
      }
      if (width && !scratch_[width - 1]) --width;
      for (unsigned i = 0; i < 9; ++i) {
        if (text.size() == text.capacity() && !work_.take(text.size())) return false;
        if (!work_.take() || !text.push(char('0' + remainder % 10), err_)) return false;
        remainder /= 10;
        if (!width && !remainder) break;
      }
    } while (width);
    const auto length = text.size() - first;
    if (!work_.take(length / 2)) return false;
    for (size_t i = 0; i < length / 2; ++i) {
      const auto digit = text[first + i];
      text[first + i] = text[text.size() - i - 1];
      text[text.size() - i - 1] = digit;
    }
    return true;
  };
  if (emit()) return true;
  text.resize(first, err_);
  return false;
}

// SplitMix64. Define the increment and mixing constants here so saved
// seeds are independent of changes to hash implementations.
uint64_t family_math::next() noexcept {
  uint64_t x = (state_ += 0x9e3779b97f4a7c15ULL);
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

bool family_math::pick_index(size_t n, size_t& out) noexcept {
  if (!work_.take()) return false;
  if (!n) return fail(err_, errc::invalid_graph, 0, "empty family choice");
  if (n == 1) {
    out = 0;
    return true;
  }
  const auto mask = UINT64_MAX >> __builtin_clzll(n);
  for (;;) {
    if (!work_.take()) return false;
    const auto candidate = next() & mask;
    if (candidate < n) {
      out = size_t(candidate);
      return true;
    }
  }
}

bool family_math::random_below(natural bound, natural& out) noexcept {
  if (!work_.take() || !valid(bound)) return false;
  if (!bound.count) return fail(err_, errc::invalid_graph, 0, "zero family sampling bound");
  const auto high = pool_[bound.begin + bound.count - 1];
  if (bound.count == 1 && high == 1) {
    out = {};
    return true;
  }
  if (!prepare(bound.count)) return false;
  // Take bit_width(bound) bits from consecutive words, least significant
  // word first. Reject the entire trial on overflow of the half-open range.
  const auto mask = UINT32_MAX >> __builtin_clz(high);
  for (;;) {
    size_t used{};
    int order{};
    uint64_t bits{};
    for (size_t i = 0; i < bound.count; ++i) {
      if (!work_.take()) return false;
      if (!(i & 1)) bits = next();
      const auto digit = uint32_t(bits) & (i + 1 == bound.count ? mask : UINT32_MAX);
      bits >>= 32;
      scratch_[i] = digit;
      if (digit) used = i + 1;
      const auto limit = pool_[bound.begin + i];
      // The highest differing limb determines the final comparison.
      if (digit != limit) order = digit < limit ? -1 : 1;
    }
    if (order < 0) return store(scratch_.data(), used, out);
  }
}

}  // namespace matsen::family
