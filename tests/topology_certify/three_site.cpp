#include "../../src/topology_certify_connector.hpp"
#include "../../src/topology_certify_edit_count.hpp"
#include "../../src/topology_certify_hybrid_rows.hpp"
#include "../../src/topology_certify_multiblock.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
using namespace matsen::topology_certify_detail;

#define CHECK(v) do { if (!(v)) { fprintf(stderr, "three-site check at %d: %s\n", __LINE__, #v); exit(1); } } while (0)
constexpr uint64_t sites[]{1, 2, 3};

struct projection {
  topology_bound_column cols[3]{};
  topology_bound_deviation changes[3][64]{};
  topology_bound_input input{};

  projection(const uint64_t* rows, size_t n) {
    // Use the last word as the fixed reference. It need not be AAA.
    for (unsigned j = 0; j < 3; ++j) {
      auto& c = cols[j];
      c.deviations = changes[j];
      const auto mask = [&](size_t i) { return uint8_t(1u << ((rows[i] >> (2*j)) & 3)); };
      c.reference_mask = mask(n-1);
      for (size_t i = 0; i+1 < n; ++i)
        if (mask(i) != c.reference_mask) changes[j][c.size++] = {i, mask(i)};
    }
    input = {cols, 3, n-1};
  }
};

void latin_square() {
  constexpr uint64_t rows[]{0,7,10,13,17,20,27,30,34,37,40,47,51,54,57,60};
  projection p{rows, 16};
  memory_budget memory{1u << 24};
  topology_bound_meter work{100'000'000};
  error err{};
  topology_counted_block counted{memory};
  CHECK(count_topology_block(p.input, sites, 3, memory, work, counted, err));
  CHECK(counted.components == 16 && counted.cover_exact && counted.connectors == 6);
  CHECK(counted.lower == 23 && counted.connectivity_floor == 23);
  topology_multiblock_report report{};
  topology_multiblock_certificate proof{memory};
  buffer<topology_projected_block> blocks{memory};
  CHECK(blocks.push({{1,2,3},3}, err));
  CHECK(prove_topology_multiblock(p.input, 9, blocks, nullptr, topology_incumbent_kind::none,
                                  memory, work, proof, report, err));
  CHECK(report.lower == 23 && !report.chart_attempts && !report.chart_exclusions);
  CHECK(proof.blocks.size() == 1 && proof.blocks[0].connectors == 6 && !proof.blocks[0].chart_gain);

  // The old starting floor was 21. A network goal of 22 now follows
  // immediately, even when the previous search would exceed the graph cap.
  topology_structure_bank structure{memory};
  topology_weighted_bank weights{memory};
  hybrid_bank bank{memory};
  const hybrid_label labels[]{{1,1},{2,1},{3,1}};
  const hybrid_primitive network{hybrid_kind::network,13,0,3};
  CHECK(build_hybrid_rows(p.input, structure, weights, &network, 1, labels, 3, memory, work, bank, err));
  CHECK(bank.rows[0].rhs == 13);
  const hybrid_primitive invalid{hybrid_kind::connector,15,0,3};
  CHECK(!build_hybrid_rows(p.input, structure, weights, &invalid, 1, labels, 3, memory, work, bank, err));
  CHECK(err.code == errc::malformed && bank.rows.empty());
}

uint64_t optimum(const uint64_t* rows, unsigned n, memory_budget& memory, topology_bound_meter& work) {
  if (n == 1) return 0;
  const projection p{rows,n};
  topology_connector_report report{};
  buffer<uint64_t> packing{memory};
  error err{};
  CHECK(evaluate_topology_connectors(p.input, nullptr, memory, work, packing, report, true, err));
  CHECK(report.genomes == n);
  CHECK(report.steiner_complete || report.forest_edges + 1 == report.genomes);
  return report.steiner_complete ? report.steiner_floor : n - 1;
}

void compare_steiner() {
  uint64_t state = 0x98c044391aULL;
  unsigned exact = 0, gains = 0, separated = 0;
  for (unsigned rep = 0; rep < 512; ++rep) {
    uint64_t rows[9]{}, mask = 0;
    const unsigned n = 2 + rep % 8;
    while (unsigned(__builtin_popcountll(mask)) < n) {
      state = state * 6364136223846793005ULL + 1;
      mask |= uint64_t{1} << (state >> 58);
    }
    for (unsigned i = 0; i < n; ++i) {
      rows[i] = __builtin_ctzll(mask);
      mask &= mask - 1;
    }
    projection p{rows, n};
    memory_budget memory{1u << 23};
    topology_bound_meter work{100'000'000};
    error err{};
    topology_counted_block regular{memory}, edit{memory}, packed{memory};
    CHECK(count_topology_block(p.input, sites, 3, memory, work, regular, err));
    CHECK(count_topology_edit(p.input, sites, 3, memory, work, edit, err));
    CHECK(count_topology_packed_rows(rows, n, 3, memory, work, packed, err));
    CHECK(regular.lower == edit.lower && regular.lower == packed.lower);
    CHECK(regular.connectors == edit.connectors && regular.cover_exact && edit.cover_exact);
    CHECK(regular.connectivity_floor == edit.connectivity_floor && regular.components <= 16);
    gains += regular.lower > n-1 + regular.connectors;
    const auto cost = optimum(rows, n, memory, work);
    CHECK(regular.lower <= cost);
    exact += regular.components > 1;
    // Independently form the distance-two components on words and
    // solve each one exactly, including its own choice of reference.
    unsigned labels[9]{};
    for (unsigned i = 0; i < n; ++i) {
      labels[i] = i;
      for (unsigned j = 0; j < i; ++j) {
        const auto d = rows[i] ^ rows[j];
        if ((d & 3) && (d & 12) && (d & 48)) continue;
        const auto from = labels[i], to = labels[j];
        for (unsigned k = 0; k <= i; ++k) if (labels[k] == from) labels[k] = to;
      }
    }
    unsigned groups = 0;
    uint64_t sum = 0;
    for (unsigned i = 0; i < n; ++i) {
      if (labels[i] != i) continue;
      uint64_t words[9]{};
      unsigned count = 0;
      for (unsigned j = 0; j < n; ++j) if (labels[j] == i) words[count++] = rows[j];
      ++groups;
      sum += count == n ? cost : optimum(words, count, memory, work);
    }
    CHECK(sum + 3 * (groups - 1) == cost);
    separated += groups > 1;
  }
  CHECK(gains && separated && exact >= 350);
}

void separated() {
  // Three distance-two groups, with unit component counts 2, 1 and 1.
  constexpr uint64_t rows[]{4,9,18,36,40,63};
  memory_budget memory{1u << 20};
  topology_bound_meter work{1'000'000};
  error err{};
  topology_counted_block counted{memory};
  CHECK(count_topology_packed_rows(rows, 6, 3, memory, work, counted, err));
  CHECK(counted.connectivity_floor == 10 && counted.connectors == 3 && counted.lower == 10);
  // Reusing a counted block for a different width must clear the extra floor.
  const projection p{rows, 6};
  CHECK(count_topology_block(p.input, sites, 2, memory, work, counted, err));
  CHECK(!counted.connectivity_floor && counted.lower == counted.rows.size()-1 + counted.connectors);
}
} // namespace

int main() {
  latin_square();
  separated();
  compare_steiner();
}
