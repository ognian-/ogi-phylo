#include <larch3/topology_certify.hpp>

#include "../../src/topology_certify_projection.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {

using namespace matsen;

void check(bool passed, const char* expression, int line) {
  if (passed) return;
  fprintf(stderr, "connector oracle at line %d: %s\n", line, expression);
  exit(1);
}

#define CHECK(expression) check(bool(expression), #expression, __LINE__)

struct cube {
  static constexpr unsigned max_vertices = 9, max_sites = 3;
  unsigned vertices, sites, reference;
  uint8_t states[max_vertices][max_sites]{};

  cube(unsigned states_per_site, unsigned dimensions, unsigned ua) noexcept
      : vertices{1}, sites{dimensions}, reference{ua} {
    for (unsigned i = 0; i < dimensions; ++i) vertices *= states_per_site;
    CHECK(vertices <= max_vertices);
    for (unsigned vertex = 0; vertex < vertices; ++vertex) {
      auto digits = vertex;
      for (unsigned site = 0; site < sites; ++site) {
        states[vertex][site] = uint8_t(1u << (digits % states_per_site));
        digits /= states_per_site;
      }
    }
  }

  unsigned distance(unsigned a, unsigned b, const uint8_t* included) const noexcept {
    unsigned count{};
    for (unsigned site = 0; site < sites; ++site)
      if (included[site] && states[a][site] != states[b][site]) ++count;
    return count;
  }

  unsigned canonical(unsigned vertex, const uint8_t* included) const noexcept {
    for (unsigned other = 0; other < vertex; ++other)
      if (!distance(vertex, other, included)) return other;
    return vertex;
  }

  unsigned flood(unsigned seeds, unsigned allowed, const uint8_t* included) const noexcept {
    for (;;) {
      auto next = seeds;
      for (unsigned a = 0; a < vertices; ++a) {
        if (!(seeds & (1u << a))) continue;
        for (unsigned b = 0; b < vertices; ++b)
          if ((allowed & (1u << b)) && distance(a, b, included) == 1) next |= 1u << b;
      }
      if (next == seeds) return seeds;
      seeds = next;
    }
  }
};

struct fixture {
  const cube& space;
  topology_bound_column columns[cube::max_sites]{};
  topology_bound_deviation deviations[cube::max_sites][cube::max_vertices]{};
  unsigned leaves[cube::max_vertices + 1]{}, count{};
  uint8_t included[cube::max_sites]{};
  unsigned terminals{}, components{}, isolates{}, optimum{};

  fixture(const cube& data, unsigned selected, unsigned projection) noexcept : space{data} {
    for (unsigned vertex = 0; vertex < space.vertices; ++vertex)
      if (selected & (1u << vertex)) leaves[count++] = vertex;
    CHECK(count > 0);
    leaves[count] = space.reference;
    for (unsigned site = 0; site < space.sites; ++site) {
      included[site] = uint8_t((projection >> site) & 1);
      auto& column = columns[site];
      column.deviations = deviations[site];
      column.reference_mask = space.states[space.reference][site];
      for (unsigned leaf = 0; leaf < count; ++leaf) {
        const auto state = space.states[leaves[leaf]][site];
        if (state != column.reference_mask) deviations[site][column.size++] = {leaf, state};
      }
    }
    for (unsigned i = 0; i <= count; ++i) terminals |= 1u << space.canonical(leaves[i], included);
    for (auto unseen = terminals; unseen;) {
      const auto component = space.flood(unseen & (0u - unseen), terminals, included);
      unseen &= ~component;
      ++components;
      isolates += !(component & (component - 1));
    }
    unsigned spare{};
    for (unsigned vertex = 0; vertex < space.vertices; ++vertex)
      spare |= 1u << space.canonical(vertex, included);
    spare &= ~terminals;
    optimum = space.vertices - 1;
    // Enumerate which unobserved genotypes to use. A connected vertex set
    // admits a unit-edge spanning tree, so this avoids the implementation's
    // subset-of-terminal recurrence entirely.
    for (auto extra = spare;; extra = (extra - 1) & spare) {
      const auto candidate = terminals | extra;
      const auto cost = unsigned(__builtin_popcount(candidate) - 1);
      if (cost < optimum && space.flood(terminals & (0u - terminals), candidate, included) == candidate)
        optimum = cost;
      if (!extra) break;
    }
  }

  bool run(uint64_t cap, bool full, uint64_t& used, uint64_t bytes = uint64_t{1} << 20) const noexcept {
    memory_budget memory{bytes};
    topology_bound_meter work{cap};
    topology_connector_report report{};
    buffer<uint64_t> packing{memory};
    error err{};
    const topology_bound_input input{columns, space.sites, count};
    const bool success = prove_topology_connectors(input, included, memory, work, packing, report, err);
    CHECK((err.code == errc::none || err.code == errc::resource_limit) && work.used <= cap);
    CHECK(success || work.stop == topology_bound_stop::work_limit || err.code == errc::resource_limit);
    CHECK(memory.peak() <= bytes);
    used = work.used;
    if (report.available) {
      CHECK(report.genomes == uint64_t(__builtin_popcount(terminals)));
      CHECK(report.lower >= report.genomes - 1 && report.lower <= optimum);
    }
    if (report.components_complete) {
      CHECK(report.components == components);
      CHECK(report.forest_edges == report.genomes - report.components);
      CHECK(report.isolates == isolates);
      if (components > 1) CHECK(report.lower >= report.genomes);
    }
    CHECK(report.packed == packing.size());
    for (size_t i = 0; i < packing.size(); ++i) {
      CHECK(packing[i] <= count);
      const auto vertex = leaves[packing[i]];
      for (unsigned j = 0; j <= count; ++j)
        CHECK(space.distance(vertex, leaves[j], included) != 1);
      for (size_t j = 0; j < i; ++j)
        CHECK(space.distance(vertex, leaves[packing[j]], included) >= 3);
    }
    if (full) {
      CHECK(success && report.packing_complete && report.components_complete);
      CHECK(report.lower == optimum);
      if (components > 1) CHECK(report.steiner_complete && report.steiner_floor == optimum);
    }
    return report.steiner_complete && report.steiner_floor > report.genomes - 1 + report.packed;
  }
};

void projection_proposals(const cube& binary) {
  const fixture separated{binary, (1u << 7) | (1u << 2), 7};
  const topology_bound_input input{separated.columns, binary.sites, separated.count};
  memory_budget memory{uint64_t{1} << 20};
  buffer<uint8_t> complement{memory};
  error err{};
  constexpr bool directions[]{false, true};
  for (const bool reverse : directions) {
    topology_bound_meter work{1000000};
    bool usable{};
    CHECK(propose_topology_complement(input, reverse, memory, work, complement, usable, err));
    CHECK(err.code == errc::none && usable && complement.size() == binary.sites);
    const unsigned chosen = reverse ? 2 : 0;
    unsigned retained = 0;
    for (unsigned site = 0; site < binary.sites; ++site) {
      CHECK(bool(complement[site]) == (site == chosen));
      if (!complement[site]) retained |= 1u << site;
    }
    const fixture projected{binary, (1u << 7) | (1u << 2), retained};
    CHECK(projected.terminals && __builtin_popcount(projected.terminals) == 3);
  }
  const fixture duplicate{binary, (1u << 7) | 1, 7};
  const topology_bound_input repeated{duplicate.columns, binary.sites, duplicate.count};
  topology_bound_meter work{1000000};
  bool usable = true;
  CHECK(propose_topology_complement(repeated, false, memory, work, complement, usable, err));
  CHECK(err.code == errc::none && !usable && complement.empty());

  topology_bound_meter capped_work{100};
  CHECK(propose_topology_complement(input, false, memory, capped_work, complement, usable, err));
  CHECK(err.code == errc::none && !usable && complement.empty());
  CHECK(capped_work.stop == topology_bound_stop::none && capped_work.used <= 100);
  CHECK(capped_work.limit == 100);

  memory_budget capped_memory{32};
  buffer<uint8_t> refused{capped_memory};
  CHECK(propose_topology_complement(input, false, capped_memory, work, refused, usable, err));
  CHECK(err.code == errc::none && !usable && refused.empty() && capped_memory.current() == 0);

  const topology_bound_deviation private_site[]{{0, 2}};
  const topology_bound_deviation shared_site[]{{0, 2}, {1, 2}};
  const topology_bound_column columns[]{{private_site, 1, 1}, {private_site, 1, 1},
                                        {private_site, 1, 1}, {shared_site, 2, 1}};
  const topology_bound_input wider{columns, 4, 2};
  topology_bound_meter quick{1000000};
  CHECK(propose_topology_complement(wider, false, memory, quick, complement, usable, err));
  CHECK(usable && complement.size() == 4 && complement[0] && !complement[1] && !complement[2] && !complement[3]);
  for (const bool reverse : directions) {
    topology_bound_meter wide_work{1000000};
    CHECK(propose_topology_complement_full(wider, reverse, memory, wide_work, complement, usable, err));
    CHECK(usable && complement.size() == 4 && complement[1] && !complement[3]);
    CHECK(bool(complement[0]) == !reverse && bool(complement[2]) == reverse);
    topology_bound_meter prefix{(wide_work.used - 1) * 8};
    uint8_t retained[4]{};
    for (size_t site = 0; site < complement.size(); ++site) retained[site] = uint8_t(!complement[site]);
    topology_connector_report report{};
    buffer<uint64_t> packing{memory};
    CHECK(prove_topology_connectors(wider, retained, memory, wide_work, packing, report, err));
    CHECK(report.genomes == 3 && report.lower == 2 && err.code == errc::none);
    CHECK(propose_topology_complement_full(wider, reverse, memory, prefix, complement, usable, err));
    CHECK(usable && complement.size() == 4 && prefix.stop == topology_bound_stop::none);
    for (size_t site = 0; site < complement.size(); ++site) CHECK(!complement[site] || !retained[site]);
  }
}

} // namespace

int main() {
  const cube binary{2, 3, 0};
  const cube ternary{3, 2, 4};
  const cube* spaces[]{&binary, &ternary};
  constexpr uint64_t enough = 1000000;
  uint64_t work{};
  for (const auto* space : spaces) {
    for (unsigned subset = 1; subset < (1u << space->vertices); ++subset)
      for (unsigned projection = 0; projection < (1u << space->sites); ++projection)
        fixture(*space, subset, projection).run(enough, true, work);
  }
  const fixture parity{binary, (1u << 3) | (1u << 5) | (1u << 6), 7};
  CHECK(parity.run(enough, true, work));
  const auto full_work = work;
  for (uint64_t cap = 0; cap < full_work; ++cap) parity.run(cap, false, work);
  for (uint64_t bytes = 0; bytes < 4096; bytes += 31) parity.run(enough, false, work, bytes);
  projection_proposals(binary);
  return 0;
}
