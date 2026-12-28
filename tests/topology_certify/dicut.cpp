#include "../../src/topology_certify_dicut.hpp"
#include "../../src/topology_certify_connector.hpp"

#include <stdio.h>
#include <stdlib.h>

namespace {
using namespace matsen;
#define CHECK(v) do { if (!(v)) { fprintf(stderr, "directed cut check at %d: %s\n", __LINE__, #v); exit(1); } } while (0)
constexpr uint64_t full = 1'000'000'000;

void potentials() {
  // At both intermediates the incoming load is two. Flow balance
  // permits this with capacity one. The reference is the last word.
  const uint64_t terminals[]{0, 5};
  dicut_vertex vertices[]{{0,{{1}}}, {1,{{1}},1}, {4,{{1}},1}};
  dicut_block b{};
  b.block.count = 2;
  b.denominator = b.cuts = 1;
  b.mass[0] = 2;
  b.vertices = 3;
  b.observed = true;
  dicut_value v{};
  auto run = [&](uint64_t root = 5) {
    topology_bound_meter work{full};
    error err{};
    return check_dicut(terminals, 2, root, b, vertices, 3, work, v, err);
  };
  CHECK(run() && v.lower == 2 && v.arcs == 8);
  CHECK(!run(1) && !run(0) && !v.lower);
  vertices[1].potential = 0;
  CHECK(!run());
  vertices[1].potential = 1;
  vertices[0].potential = 1;
  CHECK(!run());
  vertices[0].potential = 0;
  vertices[1].word = 2;
  CHECK(!run());
  vertices[1].word = 1;
  b.observed = false;
  CHECK(!run()); // an unlisted G/T predecessor enters a cut
  b.observed = true;
  b.denominator = UINT64_MAX;
  CHECK(!run());
  b.denominator = 1;
  b.mass[0] = UINT64_MAX;
  b.mass[b.cuts++] = 1;
  CHECK(!run());
}

void sparse() {
  // Disjoint parity triples on 30 DNA sites. Each has three singleton
  // cuts of mass two and three overlapping neighborhoods of mass one.
  static dicut_vertex vertices[4096]{};
  uint64_t terminals[31]{};
  dicut_block b{};
  b.block.count = 30;
  b.denominator = 2;
  auto touch = [&](uint64_t word) -> dicut_vertex& {
    for (size_t j = 0; j < b.vertices; ++j) if (vertices[j].word == word) return vertices[j];
    CHECK(b.vertices < 4096);
    vertices[b.vertices] = {word};
    return vertices[b.vertices++];
  };
  size_t n = 1;
  for (unsigned i = 0; i < 10; ++i) {
    const auto offset = 6*i;
    const uint64_t x[]{5ull << offset, 17ull << offset, 20ull << offset};
    for (const auto t : x) {
      terminals[n++] = t;
      b.mass[b.cuts++] = 2;
      const auto bit = uint64_t{1} << b.cuts;
      b.mass[b.cuts++] = 1;
      touch(t).membership.bits[0] |= bit | (bit >> 1);
      for (unsigned j = 0; j < b.block.count; ++j) {
        for (uint64_t k = 1; k < 4; ++k) {
          const auto change = k << (2*j);
          touch(t ^ change).membership.bits[0] |= bit;
          const auto y = (21ull << offset) ^ change;
          if (t == x[0] && y != x[0] && y != x[1] && y != x[2]) touch(y).membership.bits[0] |= bit;
        }
      }
    }
  }
  for (size_t i = 1; i < b.vertices; ++i) {
    const auto x = vertices[i];
    size_t j = i;
    while (j && vertices[j-1].word > x.word) { vertices[j] = vertices[j-1]; --j; }
    vertices[j] = x;
  }
  dicut_value v{};
  uint64_t cost{};
  auto run = [&](uint64_t cap = full) {
    topology_bound_meter work{cap};
    error err{};
    const auto ok = check_dicut(terminals, n, 0, b, vertices, b.vertices, work, v, err);
    cost = work.used;
    return ok;
  };
  CHECK(n == 31 && b.cuts == 60 && b.vertices == 3490);
  CHECK(run() && v.lower == 45 && v.arcs == 314100 && v.memberships == 3610);
  CHECK(!run(cost - 1) && !v.lower);
  auto& isolated = touch((1ull << 60) - 1);
  isolated.potential = 2;
  CHECK(run() && v.arcs == 314190);
  isolated.potential = 3;
  CHECK(!run()); // outside every cut, but overcharges outgoing arcs
}

void boundary() {
  const uint64_t terminals[]{0, UINT64_MAX};
  dicut_block b{};
  b.block.count = 32;
  b.cuts = b.denominator = 64;
  b.vertices = 65;
  dicut_vertex vertices[65]{{0, {{UINT64_MAX}}}};
  for (unsigned i = 0; i < 64; ++i) {
    b.mass[i] = 1;
    vertices[i+1] = {i+1, {{1ull << i}}};
  }
  dicut_value v{};
  auto run = [&]() {
    topology_bound_meter work{full};
    error err{};
    return check_dicut(terminals, 2, UINT64_MAX, b, vertices, 65, work, v, err);
  };
  CHECK(run() && v.arcs == 6240 && v.lower == 1);
  vertices[1].word = 2;
  CHECK(!run());
  vertices[1].word = 1;
  vertices[0].membership.bits[0] = 1;
  CHECK(!run());
  vertices[0].membership.bits[0] = UINT64_MAX;
  b.cuts = 63;
  CHECK(!run());
  b.cuts = 64;
  b.mass[1] = 0;
  CHECK(!run());
  b.mass[1] = 1;
  b.denominator = 0;
  CHECK(!run());
}

void large_support() {
  // All four membership words, with a different cut for every tip.
  constexpr auto n = dicut_block::capacity;
  uint64_t terminals[n+1]{};
  dicut_vertex vertices[n]{};
  dicut_block b{};
  b.block.count = 5;
  b.cuts = b.vertices = n;
  b.denominator = 1;
  for (size_t i = 0; i < n; ++i) {
    terminals[i+1] = vertices[i].word = i+1;
    vertices[i].membership.add(i);
    b.mass[i] = 1;
  }
  dicut_value v{};
  topology_bound_meter work{full};
  error err{};
  CHECK(check_dicut(terminals, n+1, 0, b, vertices, n, work, v, err));
  CHECK(v.memberships == n && v.lower == n);
  vertices[0].membership.add(n-1);
  CHECK(!check_dicut(terminals, n+1, 0, b, vertices, n, work, v, err));
  CHECK(!v.lower);
}

void partition() {
  // Two independent parity triples, a singleton change and a constant.
  // The number of terminals is seven, including the reference.
  const topology_bound_deviation x[]{{0,2},{1,2}}, y[]{{0,2},{2,2}}, z[]{{1,2},{2,2}};
  const topology_bound_deviation a[]{{3,2},{4,2}}, b[]{{3,2},{5,2}}, c[]{{4,2},{5,2}};
  const topology_bound_column cols[]{{x,2,1},{y,2,1},{z,2,1},{a,2,1},{b,2,1},{c,2,1},{c,1,1},{nullptr,0,1}};
  const topology_bound_input input{cols, 8, 6};
  memory_budget memory{1u<<24};
  topology_bound_meter work{full};
  error err{};
  dicut_search_report stats{};
  dicut_certificate proof{memory};
  CHECK(discover_dicut_partition(input, 7, memory, work, proof, stats, err));
  CHECK(stats.components == 2 && proof.blocks.size() == 2 && proof.lower == 11);
  CHECK(proof.blocks[0].denominator == 2 && proof.blocks[1].denominator == 2);
  uint64_t lower{};
  CHECK(check_dicut_partition(input, 7, proof, memory, work, lower, err));
  CHECK(lower == 11); // round 9/2 separately on each block
  auto& r = proof.blocks[1];
  r.block.sites[0] = 3;
  CHECK(!check_dicut_partition(input, 7, proof, memory, work, lower, err) && !lower);
  r.block.sites[0] = 4;
  --r.first;
  err = {};
  CHECK(!check_dicut_partition(input, 7, proof, memory, work, lower, err) && !lower);
  err = {};
  work.limit = work.used + stats.work/2;
  CHECK(!discover_dicut_partition(input, 7, memory, work, proof, stats, err));
  CHECK(work.stop == topology_bound_stop::work_limit && proof.blocks.empty() && !proof.lower);
}

void reductions() {
  // In the five-cube the terminal layers of weight 2 and 3 form
  // one component. After contraction it is the articulation separating
  // the two antipodes. Omit the second pole to expose a leaf instead.
  for (unsigned poles = 1; poles <= 2; ++poles) {
    topology_bound_column cols[5]{};
    topology_bound_deviation changes[5][21]{};
    for (unsigned j = 0; j < 5; ++j) cols[j] = {changes[j],0,1};
    unsigned n{};
    for (unsigned word = 1; word < 32; ++word) {
      const auto weight = __builtin_popcount(word);
      if (weight != 2 && weight != 3 && !(poles == 2 && weight == 5)) continue;
      for (unsigned j = 0; j < 5; ++j)
        if (word & (1u << j)) changes[j][cols[j].size++] = {n,2};
      ++n;
    }
    memory_budget memory{1u<<24};
    topology_bound_meter work{full};
    error err{};
    dicut_search_report stats{};
    dicut_block b{};
    buffer<dicut_vertex> support{memory,true};
    CHECK(discover_dicut_block({cols,5,n}, {{1,2,3,4,5},5}, memory, work, b, support, stats, err));
    CHECK(stats.contracted == 19 && stats.shortcuts == 10 && stats.leaves == 2-poles);
    CHECK(stats.parts == poles && stats.small_parts == poles);
    CHECK(stats.lower == 19 + 2*poles && stats.upper == stats.lower);
  }
}

void partial_ball() {
  // Repeat the parity projection beyond the producer's vertex cap.
  // A directed proof must still pay for arcs from outside the ball.
  constexpr unsigned width = 13;
  topology_bound_column cols[width]{};
  topology_bound_deviation changes[width][2]{};
  topology_projected_block block{};
  uint64_t terminals[4]{};
  for (unsigned j = 0; j < width; ++j) {
    cols[j] = {changes[j],0,1};
    block.sites[block.count++] = j+1;
    for (unsigned i = 0; i < 3; ++i) if (i != j%3) {
      changes[j][cols[j].size++] = {i,2};
      terminals[i+1] |= uint64_t{1} << (2*j);
    }
  }
  for (unsigned i = 1; i < 4; ++i)
    for (unsigned j = i+1; j < 4; ++j) if (terminals[i] > terminals[j]) {
      const auto tmp = terminals[i];
      terminals[i] = terminals[j];
      terminals[j] = tmp;
    }
  memory_budget memory{1u<<24};
  topology_bound_meter work{full};
  error err{};
  dicut_search_report stats{};
  dicut_block b{};
  buffer<dicut_vertex> support{memory,true};
  CHECK(discover_dicut_block({cols,width,3}, block, memory, work, b, support, stats, err));
  CHECK(stats.vertices == 5000 && stats.ascents >= 5 && !stats.solves && !stats.parts);
  CHECK(stats.lower > width && stats.lower <= 21 && stats.upper >= 21);
  dicut_value value{};
  CHECK(check_dicut(terminals, 4, 0, b, support.data(), support.size(), work, value, err));
  CHECK(value.lower == stats.lower && value.singleton == width);
  CHECK(value.arcs == width * support.size());
}

void oracle() {
  uint64_t state = 0x15224a4e;
  size_t exact{}, solved{};
  for (unsigned trial = 0; trial < 96; ++trial) {
    const unsigned size = 3 + trial%6;
    topology_bound_column cols[3]{};
    topology_bound_deviation changes[3][8]{};
    for (unsigned j = 0; j < 3; ++j) {
      auto& c = cols[j];
      c.deviations = changes[j];
      for (unsigned t = 0; t <= size; ++t) {
        state = state * 2862933555777941757ULL + 3037000493;
        const auto mask = uint8_t(1u << (state >> 62));
        if (!t) c.reference_mask = mask;
        else if (mask != c.reference_mask) changes[j][c.size++] = {t-1, mask};
      }
    }
    const topology_bound_input input{cols, 3, size};
    memory_budget memory{1u<<25};
    topology_bound_meter work{full};
    error err{};
    dicut_search_report stats{};
    dicut_block b{};
    buffer<dicut_vertex> support{memory,true};
    CHECK(discover_dicut_block(input, {{1,2,3},3}, memory, work, b, support, stats, err));
    topology_connector_report report{};
    buffer<uint64_t> packing{memory};
    CHECK(topology_certify_detail::evaluate_topology_connectors(input, nullptr, memory, work,
                                                               packing, report, true, err));
    const auto optimum = report.steiner_complete ? report.steiner_floor : report.genomes - 1;
    CHECK(report.steiner_complete || report.forest_edges + 1 == report.genomes);
    CHECK(stats.lower <= optimum && stats.upper == optimum);
    exact += stats.lower == optimum;
    solved += stats.solves != 0;
  }
  CHECK(exact && solved);
}
} // namespace

int main() {
  potentials();
  sparse();
  boundary();
  large_support();
  partition();
  reductions();
  partial_ball();
  oracle();
}
