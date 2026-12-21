#pragma once

#include "topology_family_priced.hpp"

namespace matsen::larch3::family_commands {

// A protected prefix is priced before any visit can draw on the shared
// balance. Retain the winning bytes and all four fractions, then issue
// proof IDs in ordinary visit order without running the pricing LP twice.
struct protected_pool {
  struct receipt {
    best_stats stats{};
    size_t begin{}, bytes{};
    uint64_t cost{};
    bool rejected{};
  };
  struct test {
    receipt yes{}, no{};
    uint64_t cost{};
  };
  struct prefix {
    size_t begin{}, count{}, offset{}, first{};
    uint64_t menu{}, order{}, trials{};
    bool closed{};
  };

  priced_extension& search;
  topology_bound_meter& work{search.work};
  error& err{search.err};
  buffer<prefix> entries{search.memory, true};
  question_set menus{search.memory};
  buffer<test> tests{search.memory, true};
  buffer<char> bytes{search.memory, true};
  size_t pending{};
  uint64_t available{}, deficit{};

  template<class T>
  bool push(buffer<T>& out, const T& value) noexcept {
    return (out.size() < out.capacity() || work.take(out.size())) && out.push(value, err);
  }

  static bool capture(void* ptr, string_view text) noexcept {
    auto& pool = *static_cast<protected_pool*>(ptr);
    for (const char c : text)
      if (!pool.bytes.push(c, pool.err)) return false;
    return true;
  }

  bool price(receipt& r) noexcept {
    const auto start = work.used, capacity = bytes.capacity();
    r.begin = bytes.size();
    if (!price_best(search.input, search.ceiling, search.plan, search.price, search.state,
                    search.need(), search.avoid(), search.memory, work, {this, capture, nullptr},
                    r.rejected, err, r.stats)) return false;
    r.cost = work.used - start;
    r.bytes = bytes.size() - r.begin;
    // The price receipt measures only the solver and its sparse terms.
    // Bill the copy and storage growth to the enclosing protected test.
    return work.take(r.bytes) && work.take(bytes.capacity() - capacity);
  }

  bool issue(const receipt& r, bool& rejected) noexcept {
    rejected = r.rejected;
    return work.take(r.bytes) && search.best.write({bytes.data() + r.begin, r.bytes}) &&
           search.record_price(r.stats, r.cost);
  }

  bool save(prefix& p, const question_set& menu) noexcept {
    p.begin = menus.rows.size();
    p.count = menu.rows.size();
    p.offset = tests.size();
    if (!work.take(p.count) || !work.take(menu.masks.size())) return false;
    for (auto q : menu.rows) {
      q.begin += menus.masks.size();
      if (!push(menus.rows, q)) return false;
    }
    for (auto mask : menu.masks)
      if (!push(menus.masks, mask)) return false;
    return true;
  }

  bool protect(prefix& p, uint64_t quota) noexcept {
    const auto start = work.used;
    while (p.first < p.count && p.first < quota && !p.closed) {
      const auto before = work.used;
      const auto& q = menus.rows[p.begin + p.first];
      const auto* mask = menus.masks.data() + q.begin;
      test t{};
      if (!search.child(mask, true, [&]() noexcept { return price(t.yes); }) ||
          !search.child(mask, false, [&]() noexcept { return price(t.no); }) ||
          !push(tests, t)) return false;
      tests[tests.size() - 1].cost = work.used - before;
      p.closed = t.yes.rejected && t.no.rejected;
      ++p.first;
    }
    p.trials = work.used - start;
    if (!p.closed && p.first < p.count) ++pending;
    return charge(p.menu + p.order + p.trials);
  }

  // Keep the sign separately. No overrun can consume another box's
  // protected prefix, including when setup alone uses the full credit.
  bool charge(uint64_t amount) noexcept {
    if (available >= amount) {
      available -= amount;
      return true;
    }
    const auto rest = amount - available;
    available = 0;
    return checked_add(deficit, rest, deficit) || fail(err, errc::overflow, 0, "protected work overflow");
  }
};

}  // namespace matsen::larch3::family_commands
