#include "topology_family.hpp"

#include <ogi/owned_natural.hpp>

namespace matsen::family {
namespace {

// Immutable little-endian base-2^32 values. Pool growth invalidates views
// but preserves offsets, so a multiply by one can reuse its other operand.
struct number {
  size_t begin{}, count{};
};
using words = ogi::span<const uint32_t>;

struct arithmetic {
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  size_t max_limbs;
  ogi::owned_natural_words pool{{&memory, buffer_detail::release}};
  ogi::natural_workspace scratch{{&memory, buffer_detail::release}};
  buffer<uint32_t> quotient{memory, true};

  static bool step(void* context, ogi::natural_step) noexcept {
    return static_cast<topology_bound_meter*>(context)->take();
  }
  static void* allocate(void* context, size_t bytes) noexcept {
    auto& a = *static_cast<arithmetic*>(context);
    return a.memory.allocate(bytes, a.err, true);
  }
  static bool admit(void* context, ogi::natural_storage_event, size_t count) noexcept {
    return static_cast<arithmetic*>(context)->work.take(count);
  }
  static void observe(void* context, ogi::natural_storage_event, size_t count) noexcept {
    static_cast<arithmetic*>(context)->memory.note_copy(count * sizeof(uint32_t));
  }
  ogi::natural_storage_call storage() noexcept { return {this, allocate, admit, observe}; }

  bool accept(ogi::expected<void, ogi::natural_storage_errc> result) noexcept {
    if (result) return true;
    using code = ogi::natural_storage_errc;
    switch (result.error()) {
      case code::result_limit:
        return fail(err, errc::resource_limit, max_limbs, "family count limb limit exceeded");
      case code::storage_limit:
        return fail(err, errc::resource_limit, 0, "family count storage exhausted");
      case code::extent_overflow:
        return fail(err, errc::overflow, 0, "family count extent overflows");
      case code::invalid_argument:
        return fail(err, errc::invalid_graph, 0, "invalid family count arithmetic");
      case code::interrupted:
      case code::allocation_failure:
        return false;  // The meter or memory budget recorded the reason.
    }
    return false;
  }

  words view(number x) const noexcept { return {pool.data() + x.begin, x.count}; }
  bool store(words value, number& target) noexcept {
    size_t begin{};
    if (!accept(pool.append(value, begin, storage()))) return false;
    target = {begin, value.count};
    return true;
  }
  bool sum(number a, words b, number& target) noexcept {
    words result{};
    return accept(scratch.add(view(a), b, max_limbs, ogi::natural_add_limit_order::minimum_before_storage,
                              storage(), {&work, step}, result)) &&
           store(result, target);
  }

  // target += a*b. The workspace holds the intermediate product while
  // its other lane computes the sum. Only the final value enters the pool.
  bool accumulate(number& target, number a, number b) noexcept {
    if (!work.take()) return false;
    if (!a.count || !b.count) return true;
    if (!a.begin || !b.begin) {  // The first pool entry is the literal one.
      const auto term = a.begin ? a : b;
      if (target.count) return sum(target, view(term), target);
      target = term;
      return true;
    }
    words product{};
    if (!accept(scratch.multiply(view(a), view(b), max_limbs, storage(), {&work, step}, product)))
      return false;
    return target.count ? sum(target, product, target) : store(product, target);
  }

  bool decimal(number value, buffer<char>& text, decimal_range& range) noexcept {
    quotient.clear();
    if (!work.take(value.count) || !quotient.reserve(value.count, err)) return false;
    for (size_t i = 0; i < value.count; ++i)
      if (!quotient.push(pool.data()[value.begin + i], err)) return false;
    memory.note_copy(value.count * sizeof(uint32_t));
    const auto first = text.size();
    // Divide most-significant limb first. The remainder is below 10^9
    // so the shifted dividend fits in uint64_t. Write low digits first.
    do {
      uint64_t remainder{};
      for (size_t i = quotient.size(); i; --i) {
        if (!work.take()) return false;
        const auto dividend = (remainder << 32) | quotient[i - 1];
        quotient[i - 1] = uint32_t(dividend / 1'000'000'000);
        remainder = dividend % 1'000'000'000;
      }
      if (!quotient.empty() && !quotient[quotient.size() - 1]) quotient.pop();
      for (unsigned i = 0; i < 9; ++i) {
        if (text.size() == text.capacity() && !work.take(text.size())) return false;
        if (!work.take() || !text.push(char('0' + remainder % 10), err)) return false;
        remainder /= 10;
        if (!remainder && quotient.empty()) break;
      }
    } while (!quotient.empty());
    const auto length = text.size() - first;
    if (!work.take(length / 2)) return false;
    for (size_t i = 0; i < length / 2; ++i) {
      const auto digit = text[first + i];
      text[first + i] = text[text.size() - 1 - i];
      text[text.size() - 1 - i] = digit;
    }
    range = {first, length};
    return true;
  }
};

}  // namespace

bool evaluate(const family_circuit& circuit, size_t clades, size_t max_limbs, memory_budget& memory,
              topology_bound_meter& work, family_totals& output, error& err) noexcept {
  if (!work.take()) return false;
  if (!max_limbs) return fail(err, errc::resource_limit, 0, "family literal needs one limb");
  if (circuit.root > circuit.gates.size())
    return fail(err, errc::invalid_graph, circuit.root, "unknown family root gate");
  const auto n = circuit.gates.size() + 1;
  constexpr uint8_t live = 1, needed = 2;
  buffer<uint8_t> flags{memory, true};
  if (!work.take(n) || !flags.resize(n, err)) return false;
  flags[circuit.root] = live;
  for (size_t k = n - 1; k; --k) {
    if (!work.take()) return false;
    const auto g = circuit.gates[k - 1];
    if (g.left >= k || g.right >= k)
      return fail(err, errc::invalid_graph, k, "family gate operands must precede the gate");
    if (flags[k] & live) flags[g.left] = flags[g.right] = live;
  }
  family_totals result{memory};
  if (clades) {
    if (!work.take(clades) || !result.support.resize(clades, err)) return false;
    for (const auto& m : circuit.marks) {
      if (!work.take()) return false;
      if (m.gate >= n || m.clade >= clades)
        return fail(err, errc::invalid_graph, m.gate, "invalid family clade mark");
      flags[m.gate] |= needed;
      result.support[m.clade].count = 1;  // Also emit a zero for unreachable marks.
    }
  }

  arithmetic ops{memory, work, err, max_limbs};
  buffer<number> inside{memory, true};
  constexpr uint32_t unit = 1;
  if (!work.take(n) || !inside.resize(n, err) || !ops.store({&unit, 1}, inside[0])) return false;
  for (size_t k = 1; k <= circuit.root; ++k) {
    if (!work.take()) return false;
    if (!(flags[k] & live)) continue;
    const auto g = circuit.gates[k - 1];
    flags[k] |= (flags[g.left] | flags[g.right]) & needed;
    if (g.product) {
      if (!ops.accumulate(inside[k], inside[g.left], inside[g.right])) return false;
    } else if (!ops.sum(inside[g.left], ops.view(inside[g.right]), inside[k]))
      return false;
  }
  if (!ops.decimal(inside[circuit.root], result.digits, result.root)) return false;

  if (clades && !circuit.marks.empty()) {
    buffer<number> outside{memory, true}, credit{memory, true};
    if (!work.take(n) || !outside.resize(n, err) || !work.take(clades) || !credit.resize(clades, err))
      return false;
    outside[circuit.root] = inside[0];
    // Only transmit to subcircuits containing marks. In particular,
    // the shared literal's occurrence count can exceed the root count.
    for (size_t k = circuit.root; k; --k) {
      if (!work.take()) return false;
      if (!outside[k].count) continue;
      const auto g = circuit.gates[k - 1];
      if ((flags[g.left] & needed) &&
          !ops.accumulate(outside[g.left], outside[k], inside[g.product ? g.right : 0]))
        return false;
      if ((flags[g.right] & needed) &&
          !ops.accumulate(outside[g.right], outside[k], inside[g.product ? g.left : 0]))
        return false;
    }
    for (const auto& m : circuit.marks)
      if (!ops.accumulate(credit[m.clade], inside[m.gate], outside[m.gate])) return false;
    for (size_t i = 0; i < clades; ++i) {
      if (!work.take()) return false;
      if (result.support[i].count && !ops.decimal(credit[i], result.digits, result.support[i])) return false;
    }
  }
  if (!work.take(0)) return false;
  output = static_cast<family_totals&&>(result);
  return true;
}

}  // namespace matsen::family
