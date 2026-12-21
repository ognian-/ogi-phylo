#pragma once

#include "topology_family_local.hpp"

namespace matsen::larch3::family_commands {

// A joint Fitch response is an indivisible choice of the entire exterior.
// The relaxed domains below belong to the opposite side of the same cut.
struct cross_panel {
  conditional_cache& cache;
  run& job{cache.job};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  memory_budget& memory{job.memory};
  const topology_bound_input input;
  const uint64_t* cut;
  size_t width;
  static constexpr size_t limit = 64;
  struct key {
    size_t index{}, first_box{}, id{}, rival{SIZE_MAX};
    uint64_t gap{};
  };
  struct pattern {
    size_t site{};
    unsigned palette{};
    uint8_t bases[16]{};  // original mask -> canonical mask
    uint8_t labels[192]{};
    uint16_t domain{};
  };
  struct restriction {
    size_t rival{SIZE_MAX}, left{}, right{};
    int margin{};
  };
  struct verdict {
    restriction individual{}, paired{}, combined{};
    uint16_t required[limit]{};
  };
  buffer<key> unique{memory};
  buffer<size_t> compressed{memory}, order{memory};
  buffer<pattern> patterns{memory};
  struct column { size_t site, group; uint8_t bases[16]; };
  buffer<column> columns{memory};
  struct relation { size_t u{}, v{}; unsigned allowed{}; };
  buffer<relation> relations{memory};
  struct charge { int cost[16]{}; };
  buffer<charge> prices{memory};

  cross_panel(conditional_cache& c, topology_bound_input i, const uint64_t* mask, size_t words) noexcept
      : cache{c}, input{i}, cut{mask}, width{words} {}

  template <class T>
  bool push(buffer<T>& out, T value) noexcept {
    return work.take() && (out.size() < out.capacity() || work.take(out.size())) &&
           out.push(value, err);
  }
  bool invalid(const char* label) noexcept { return fail(err, errc::invalid_graph, 0, label); }
  const uint8_t* masks(size_t i) const noexcept {
    return cache.preferences.data() + i * input.sites;
  }
  uint64_t score(size_t k) const noexcept { return cache.alternatives[unique[order[k]].index].price; }
  uint8_t state(size_t k, size_t s) const noexcept { return masks(unique[order[k]].index)[s]; }
  int penalty(size_t k, size_t g, size_t m) const noexcept {
    return prices[k * patterns.size() + g].cost[m];
  }
  bool collect(size_t context, size_t box, uint64_t kept) noexcept;
  bool prepare() noexcept;
  bool support(size_t target, verdict& answer) noexcept;
  bool write(byte_sink out) noexcept;
};

}  // namespace matsen::larch3::family_commands
