#include "../../src/topology_certify_structure.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "topology structural proof at line %d: %s\n", line, expression);
  exit(1);
}
#define CHECK(expression) check(bool(expression), #expression, __LINE__)

void incidence() {
  // K3,3 contributes four independent cycles. Duplicating observations
  // and including a duplicate reference edge adds no extra rank.
  constexpr uint64_t left[]{0,0,0,1,1,1,2,2,2,1,0};
  constexpr uint64_t right[]{0,1,2,0,1,2,0,1,2,2,0};
  memory_budget memory{1 << 20};
  topology_bound_meter work{100'000};
  error err{};
  uint64_t rank{};
  CHECK(topology_incidence_rank(left, 3, right, 3, 11, memory, work, rank, err));
  CHECK(rank == 4);
  topology_bound_meter short_work{work.used - 1};
  rank = 9;
  CHECK(!topology_incidence_rank(left, 3, right, 3, 11, memory, short_work, rank, err));
  CHECK(rank == 0 && short_work.stop == topology_bound_stop::work_limit && err.code == errc::none);
}

void wide_component_shells() {
  // Repeat each quaternary symbol three times. The packed words 0..40
  // then give 41 unit-disconnected genomes, including the reference.
  constexpr size_t width = 9, named = 40;
  topology_bound_column columns[width]{};
  topology_bound_deviation deviations[width][named]{};
  topology_projected_block block{};
  block.count = width;
  for (size_t site = 0; site < width; ++site) {
    block.sites[site] = site + 1;
    columns[site] = {deviations[site], 0, 1};
    for (size_t name = 0; name < named; ++name) {
      const auto allele = unsigned((name + 1) >> (2 * (site / 3))) & 3u;
      if (allele) deviations[site][columns[site].size++] = {name, uint8_t(1u << allele)};
    }
  }
  topology_structure_proposals proposals{};
  proposals.blocks = &block;
  proposals.block_count = 1;
  proposals.automatic = false;
  memory_budget memory{2 << 20};
  topology_bound_meter work{10'000'000};
  topology_structure_bank bank{memory};
  error err{};
  CHECK(build_topology_structure({columns, width, named}, proposals, memory, work, bank, err));
  CHECK(bank.available && bank.blocks.size() == 1);
  CHECK(bank.blocks[0].components == 41 && bank.blocks[0].metric_floor > 40);
}

void full_original_cells() {
  // The cut crosses column one. Removing it weakens the separated-cell
  // bound to 11, while the two exact full-coordinate cells require 12.
  constexpr uint8_t states[][4]{
    {1,0,0,1},{1,1,0,2},{0,0,1,0},{0,0,0,0},
    {1,0,0,2},{1,0,2,2},{0,1,2,1},{0,0,1,0}};
  topology_bound_column columns[4]{};
  topology_bound_deviation deviations[4][8]{};
  for (size_t site = 0; site < 4; ++site) {
    columns[site] = {deviations[site], 0, 1};
    for (size_t name = 0; name < 8; ++name)
      if (states[name][site])
        deviations[site][columns[site].size++] = {name, uint8_t(1u << states[name][site])};
  }
  const topology_projected_block block{{1,2,3,4}, 4};
  topology_structure_proposals proposals{};
  proposals.blocks = &block;
  proposals.block_count = 1;
  proposals.automatic = false;
  memory_budget memory{2 << 20};
  topology_bound_meter work{10'000'000};
  topology_structure_bank bank{memory};
  error err{};
  const topology_bound_input input{columns, 4, 8};
  const uint64_t cut[]{0xd2};
  uint64_t lower{};
  CHECK(build_topology_structure(input, proposals, memory, work, bank, err));
  CHECK(bank.available && bank.blocks.size() == 1 && bank.intrinsic == 8);
  CHECK(price_topology_structure_cut(input, bank.blocks[0], cut, true, memory, work, lower, err));
  CHECK(lower == 12);
}

constexpr size_t leaves = 4;
constexpr size_t sites = 3;
constexpr unsigned full = (1u << leaves) - 1;

struct observations {
  topology_bound_column columns[sites]{};
  topology_bound_deviation deviations[sites][leaves]{};
  uint8_t leaf[leaves][sites]{};

  explicit observations(uint64_t seed) {
    for (size_t site = 0; site < sites; ++site) {
      columns[site] = {deviations[site], 0, 1};
      for (size_t i = 0; i < leaves; ++i) {
        seed = seed * UINT64_C(6364136223846793005) + 1;
        const auto allele = uint8_t{1} << unsigned(seed >> 62);
        leaf[i][site] = uint8_t(allele);
        if (allele != 1) deviations[site][columns[site].size++] = {i, uint8_t(allele)};
      }
    }
  }

  topology_bound_input input() const noexcept { return {columns, sites, leaves}; }
};

struct tree_profile {
  uint8_t state[sites]{};
  uint64_t changes{};
  unsigned cuts{};
};

struct all_trees {
  tree_profile rows[full + 1][16]{};
  size_t counts[full + 1]{};

  explicit all_trees(const observations& data) {
    for (unsigned subset = 1; subset <= full; ++subset) {
      const auto first = subset & (~subset + 1);
      if (first == subset) {
        auto& row = rows[subset][counts[subset]++];
        row.cuts = 1u << subset;
        for (size_t site = 0; site < sites; ++site)
          row.state[site] = data.leaf[__builtin_ctz(subset)][site];
        continue;
      }
      for (unsigned left = (subset - 1) & subset; left; left = (left - 1) & subset) {
        if (!(left & first)) continue;
        const auto right = subset ^ left;
        for (size_t i = 0; i < counts[left]; ++i) {
          for (size_t j = 0; j < counts[right]; ++j) {
            CHECK(counts[subset] < 16);
            auto& row = rows[subset][counts[subset]++];
            const auto& a = rows[left][i];
            const auto& b = rows[right][j];
            row.cuts = (1u << subset) | a.cuts | b.cuts;
            row.changes = a.changes + b.changes;
            for (size_t site = 0; site < sites; ++site) {
              const auto common = uint8_t(a.state[site] & b.state[site]);
              row.changes += !common;
              row.state[site] = common ? common : uint8_t(a.state[site] | b.state[site]);
            }
          }
        }
      }
    }
    CHECK(counts[full] == 15);
  }

  uint64_t minimum(unsigned cut = 0, bool proper = false) const {
    uint64_t best = UINT64_MAX;
    for (size_t i = 0; i < counts[full]; ++i) {
      const auto& row = rows[full][i];
      if (cut && bool(row.cuts & (1u << cut)) != proper) continue;
      auto score = row.changes;
      for (const auto mask : row.state) score += !(mask & 1);
      if (score < best) best = score;
    }
    return best;
  }
};

void exhaustive_prices() {
  for (uint64_t seed = 0; seed < 24; ++seed) {
    observations data{seed};
    all_trees exact{data};
    memory_budget memory{2 << 20};
    topology_bound_meter work{20'000'000};
    topology_structure_proposals proposals{};
    const topology_projected_block block{{1, 2, 3}, sites};
    proposals.blocks = &block;
    proposals.block_count = 1;
    proposals.automatic = false;
    topology_structure_bank bank{memory};
    error err{};
    CHECK(build_topology_structure(data.input(), proposals, memory, work, bank, err));
    CHECK(bank.available && bank.blocks.size() == 1 && bank.intrinsic <= exact.minimum());
    for (uint64_t cut = 1; cut < full; ++cut) {
      if (__builtin_popcountll(cut) < 2) continue;
      for (unsigned present = 0; present < 2; ++present) {
        uint64_t lower{};
        CHECK(price_topology_structure_cut(data.input(), bank.blocks[0], &cut, bool(present),
                                           memory, work, lower, err));
        CHECK(lower >= bank.intrinsic && lower <= exact.minimum(unsigned(cut), bool(present)));
      }
    }
    const topology_projected_block overlapping[]{{{1, 2}, 2}, {{2, 3}, 2}};
    proposals.blocks = overlapping;
    proposals.block_count = 2;
    CHECK(!build_topology_structure(data.input(), proposals, memory, work, bank, err));
    CHECK(err.code == errc::invalid_graph && !bank.available);
  }
}

} // namespace

int main() {
  incidence();
  wide_component_shells();
  full_original_cells();
  exhaustive_prices();
}
