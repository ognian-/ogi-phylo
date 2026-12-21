#pragma once

#include "topology_family_commands.hpp"

namespace matsen::larch3::family_commands {

// A14. A cache owns the complete split grammar on each small named cut.
// All addresses below are indices, stable across further calls to solve.
// Use one cache per immutable observation basis (including the reference
// and named tip order). Sites are zero-based, masks least word first.
enum class regional_mode {
  palette,    // dominance over singleton states seen outside the cut
  hierarchy,  // dominance over relaxed rerooted exterior Fitch sets
  parent,     // exact common minimizer on arbitrary parent base vectors
  match       // intersect with the winners of a common hierarchy
};

struct regional_cache {
  struct entry {
    size_t chart{}, begin{}, count{}, variable{}, domains{}, common{};
    regional_mode mode{};
    uint64_t total{}, kept{}, cheap_trees{};
    size_t functions{}, winning_functions{}, winning_vectors{};
  };
  struct row {
    uint64_t score{}, trees{};
    size_t node{}, chart{}, rival{SIZE_MAX};
    uint64_t gap{};
    bool keep{};
  };
  // Each node contains all alternatives with one named subset, internal
  // cost and raw response. Clade masks in a node use dense local tip ranks.
  struct node {
    uint64_t score{}, trees{};
    size_t states{};
    uint32_t first{};  // 1-based index into splits, zero for a tip
    uint16_t mask{}, count{}, must[15]{};
  };
  struct split {
    uint32_t left{}, right{}, next{};
  };
  struct chart {
    size_t key{}, length{}, tips{}, columns{}, variable{}, start{}, begin{}, count{};
    size_t ranks[16]{};
    uint64_t total{};
  };
  struct request {
    size_t entry{}, premise{}, offset{}, required{}, banned{};
  };

  run& job;
  const topology_bound_input input;
  const size_t words;
  buffer<entry> entries{job.memory};
  buffer<row> rows{job.memory};
  buffer<chart> charts{job.memory};
  buffer<node> nodes{job.memory};
  buffer<split> splits{job.memory};
  buffer<uint64_t> keys{job.memory};
  buffer<uint8_t> states{job.memory};
  buffer<size_t> columns{job.memory};  // variable site positions
  buffer<uint16_t> domains{job.memory};  // bit k indicates exterior mask k
  buffer<request> requests{job.memory};
  buffer<uint64_t> inputs{job.memory};
  uint64_t joins{}, hits{};

  regional_cache(run& j, topology_bound_input data) noexcept
      : job{j}, input{data}, words{data.leaves ? 1 + (data.leaves - 1) / 64 : 0} {}

  // required must include cut and the full exterior hierarchy when using
  // hierarchy or match. A match must name an earlier hierarchy entry on
  // the same cut with domains containing all box continuations.
  bool solve(symbolic_masks required, symbolic_masks banned, const uint64_t* cut,
             regional_mode mode, size_t& id, size_t common = SIZE_MAX) noexcept;
  uint8_t root_mask(size_t row_id, size_t site) const noexcept;
  bool histogram(size_t id, size_t site, uint64_t (&out)[16]) noexcept;
  // Append global masks (including the cut and excluding tips) for all
  // clades shared by every retained tie or for one concrete root witness.
  bool forced(size_t id, buffer<uint64_t>& out) noexcept;
  bool representative(size_t row_id, buffer<uint64_t>& out) noexcept;
  bool write() noexcept;
};

}  // namespace matsen::larch3::family_commands
