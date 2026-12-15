#pragma once

#include "larch3_joint_g4.hpp"

namespace matsen::larch3 {

struct quartet_face {
  uint8_t mask{};               // bit t marks position t in the projection
  uint8_t restrict_to[7][15]{}; // [omitted position][quartet shape] -> induced triple
};

struct quartet_table {
  size_t tips{}, blocks{};
  uint64_t base{};
  buffer<quartet_face> faces; // lexicographic combinations, shape order by ascending clade code
  buffer<uint8_t> prices;     // excesses indexed by [panel][unordered block pair incl diagonal][shape]
  explicit quartet_table(memory_budget& m) noexcept : faces{m, true}, prices{m, true} {}
  size_t groups() const noexcept { return blocks * (blocks + 1) / 2; }
  size_t index(size_t q, size_t a, size_t b, size_t s) const noexcept {
    // a <= b. A diagonal entry is a singleton.
    return (q * groups() + a * (2 * blocks + 1 - a) / 2 + (b - a)) * 15 + s;
  }
};

// Optional ranks list contains exactly tips distinct zero-based named
// ranks, in panel order. A null list means the first tips ranks.
bool build_quartets(topology_bound_input, const shape_panel&, size_t tips, memory_budget&,
                    topology_bound_meter&, quartet_table&, error&, const size_t* ranks = nullptr) noexcept;

enum class quartet_mode : uint8_t { single, plain, pressure, loose, mixed };
struct quartet_payment {
  size_t panel{}, a{}, b{};
  uint64_t units{};
};
// Add v on the lower numbered panel and subtract it on the other panel.
// Encode one signed message by two nonnegative units, one per orientation.
struct quartet_message {
  size_t left{}, right{}, shape{};
  uint64_t positive{}, negative{};
};
struct quartet_recipe {
  uint64_t denominator{};
  buffer<quartet_payment> pay;
  buffer<quartet_message> messages;
  explicit quartet_recipe(memory_budget& m) noexcept : pay{m, true}, messages{m, true} {}
};

bool search_quartets(const quartet_table&, quartet_mode, memory_budget&, topology_bound_meter&,
                     quartet_recipe&, error&) noexcept;
bool check_quartets(const quartet_table&, const quartet_recipe&, memory_budget&, topology_bound_meter&,
                    uint64_t& lower, error&) noexcept;

// Call only after revalidating the source G4 v1 package. A null mode
// requests replay of an existing recipe. Rebuild the table on either path.
bool run_quartets(const char* source, const g4_result&, size_t tips, const quartet_mode* mode, memory_budget&,
                  topology_bound_meter&, quartet_recipe&, uint64_t& lower, error&,
                  const size_t* ranks = nullptr) noexcept;
bool replay_quartet(const char* source, const char* proof, const char* certificate, memory_budget&,
                    topology_bound_meter&, g4_result&, uint64_t& lower, error&) noexcept;
int quartet_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3
