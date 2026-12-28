#include "topology_certify_dicut.hpp"

namespace matsen {
namespace {

struct sparse_dual {
  const dicut_block& proof;
  const dicut_vertex* support;
  size_t size;
  topology_bound_meter& work;
  dicut_value& value;
  error& err;

  bool lookup(uint64_t word, dicut_vertex& result) noexcept {
    size_t i{}, end = size;
    while (i < end) {
      if (!work.take()) return false;
      const auto mid = i + (end - i) / 2;
      if (support[mid].word == word) { result = support[mid]; return true; }
      if (support[mid].word < word) i = mid + 1;
      else end = mid;
    }
    result = {word};
    return true;
  }

  // Every root-to-terminal arborescence enters each of these cuts.
  // Prune unused Steiner leaves. At every remaining Steiner vertex,
  // outdegree - indegree is nonnegative, so potentials cannot decrease
  // the total price paid by the arborescence.
  bool arc(const dicut_vertex& u, const dicut_vertex& v) noexcept {
    if (!work.take(proof.chunks())) return false;
    ++value.arcs;
    uint64_t load = u.potential, available{};
    if (!checked_add(proof.denominator, v.potential, available))
      return fail(err, errc::overflow, 0, "directed cut arc capacity overflows");
    for (size_t j = 0; j < proof.chunks(); ++j) {
      for (auto m = v.membership.bits[j] & ~u.membership.bits[j]; m; m &= m - 1) {
        if (!work.take()) return false;
        if (!checked_add(load, proof.mass[64*j + __builtin_ctzll(m)], load))
          return fail(err, errc::overflow, 0, "directed cut arc load overflows");
      }
    }
    return load <= available || fail(err, errc::malformed, 0, "directed cut exceeds an arc capacity");
  }

  bool check(const uint64_t* terminals, size_t count, uint64_t root) noexcept {
    const auto width = proof.block.count;
    if (!width || width > topology_block_sites_max || !count || !terminals || !proof.denominator ||
        !proof.cuts || proof.cuts > dicut_block::capacity || !support || !size || size != proof.vertices)
      return fail(err, errc::malformed, size, "invalid directed cut dimensions");
    const auto mask = UINT64_MAX >> (64 - 2 * width);
    dicut_mask all{};
    for (size_t i = 0; i < proof.cuts; ++i) all.add(i);
    unsigned alphabet[topology_block_sites_max]{};
    bool reference{};
    for (size_t t = 0; t < count; ++t) {
      if (!work.take(width)) return false;
      const auto x = terminals[t];
      if ((x & ~mask) || (t && terminals[t-1] >= x))
        return fail(err, errc::malformed, t, "invalid directed cut terminals");
      reference |= x == root;
      for (unsigned j = 0; j < width; ++j) alphabet[j] |= 1u << ((x >> (2*j)) & 3);
    }
    if (!reference) return fail(err, errc::malformed, 0, "directed cut reference missing");
    // Map each unobserved letter at a site to the reference letter.
    // This fixes every terminal and maps an arc to an arc or a point.
    // Pulling the cuts and potentials back through that map gives a
    // feasible dual on the entire four-letter graph, even at width 32.
    for (unsigned j = 0; j < width; ++j) {
      value.singleton += __builtin_popcount(alphabet[j]) - 1;
      if (!proof.observed) alphabet[j] = 15;
    }
    dicut_mask common[dicut_block::capacity]{};
    if (!work.take(proof.cuts)) return false;
    for (size_t i = 0; i < proof.cuts; ++i) {
      common[i] = all;
      if (!proof.mass[i]) return fail(err, errc::malformed, i, "empty directed cut payment");
      if (!checked_add(value.numerator, proof.mass[i], value.numerator))
        return fail(err, errc::overflow, i, "directed cut objective overflows");
    }
    dicut_mask hit{};
    size_t t{};
    for (size_t i = 0; i < size; ++i) {
      if (!work.take(width + 1)) return false;
      const auto& v = support[i];
      if ((v.word & ~mask) || (i && support[i-1].word >= v.word) || v.word == root ||
          (!v.potential && !v.membership.any()))
        return fail(err, errc::malformed, i, "invalid or unordered directed cut support");
      for (unsigned j = 0; j < width; ++j)
        if (!(alphabet[j] & (1u << ((v.word >> (2*j)) & 3))))
          return fail(err, errc::malformed, i, "directed cut word outside the projected alphabet");
      while (t < count && terminals[t] < v.word) {
        if (!work.take()) return false;
        ++t;
      }
      const auto terminal = t < count && terminals[t] == v.word;
      if (terminal && v.potential)
        return fail(err, errc::malformed, i, "directed cut potential on a terminal");
      for (size_t j = 0; j < dicut_mask::chunks; ++j) {
        const auto bits = v.membership.bits[j];
        if (bits & ~all.bits[j]) return fail(err, errc::malformed, i, "unknown directed cut membership");
        if (terminal) hit.bits[j] |= bits;
        for (auto m = bits; m; m &= m - 1) {
          if (!work.take(proof.chunks())) return false;
          ++value.memberships;
          auto& same = common[64*j + __builtin_ctzll(m)];
          for (size_t k = 0; k < proof.chunks(); ++k) same.bits[k] &= v.membership.bits[k];
        }
      }
    }
    for (size_t i = 0; i < proof.cuts; ++i) {
      if (!hit.has(i)) return fail(err, errc::malformed, i, "directed cut contains no non-root terminal");
      if (!work.take(i)) return false;
      for (size_t j = 0; j < i; ++j) {
        if (common[i].has(j) && common[j].has(i))
          return fail(err, errc::malformed, i, "duplicate directed cut");
      }
    }
    // Visit incoming arcs of cut members once. Also visit remaining
    // outgoing arcs of positive potentials, including support-free heads.
    // Every other directed arc has nonpositive left hand side.
    for (size_t i = 0; i < size; ++i) {
      const auto& v = support[i];
      for (unsigned j = 0; j < width; ++j) {
        if (!work.take()) return false;
        const auto shift = 2 * j;
        const auto a = unsigned((v.word >> shift) & 3);
        for (auto letters = alphabet[j] & ~(1u << a); letters; letters &= letters - 1) {
          const auto b = unsigned(__builtin_ctz(letters));
          dicut_vertex u{};
          if (!lookup(v.word ^ (uint64_t(a ^ b) << shift), u)) return false;
          if (v.membership.any() && !arc(u, v)) return false;
          if (v.potential && !u.membership.any() && !arc(v, u)) return false;
        }
      }
    }
    value.lower = value.numerator / proof.denominator + (value.numerator % proof.denominator != 0);
    return true;
  }
};

} // namespace

bool check_dicut(const uint64_t* terminals, size_t count, uint64_t root, const dicut_block& proof,
                 const dicut_vertex* support, size_t vertices, topology_bound_meter& work,
                 dicut_value& value, error& err) noexcept {
  value = {};
  dicut_value checked{};
  if (!sparse_dual{proof, support, vertices, work, checked, err}.check(terminals, count, root)) return false;
  value = checked;
  return true;
}

bool check_dicut_partition(topology_bound_input input, uint64_t singleton, const dicut_certificate& proof,
                           memory_budget& memory, topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  lower = 0;
  if (proof.blocks.empty()) return fail(err, errc::malformed, 0, "empty directed cut partition");
  buffer<uint8_t> used{memory, true};
  if (!work.take(input.sites) || !used.resize(input.sites, err)) return false;
  size_t next{};
  uint64_t total = singleton;
  for (const auto& b : proof.blocks) {
    const auto& block = b.block;
    if (!block.count || block.count > topology_block_sites_max || b.first != next ||
        !b.vertices || b.vertices > proof.vertices.size() - next)
      return fail(err, errc::malformed, next, "invalid directed cut block extent");
    if (!work.take(block.count)) return false;
    for (unsigned j = 0; j < block.count; ++j) {
      const auto s = block.sites[j];
      if (!s || s > input.sites || (j && s <= block.sites[j-1]) || used[s-1])
        return fail(err, errc::malformed, j, "overlapping or invalid directed cut sites");
      used[s-1] = 1;
    }
    topology_counted_block p{memory};
    if (!project_topology_block(input, block.sites, block.count, memory, work, p, err)) return false;
    const auto root = p.rows[p.names_to_row[input.leaves]];
    dicut_value value{};
    if (!check_dicut(p.rows.data(), p.rows.size(), root, b, proof.vertices.data() + next,
                     b.vertices, work, value, err)) return false;
    if (value.lower <= value.singleton)
      return fail(err, errc::malformed, next, "directed cut does not improve the singleton floor");
    if (!checked_add(total, value.lower - value.singleton, total))
      return fail(err, errc::overflow, next, "directed cut partition overflows");
    next += b.vertices;
  }
  if (next != proof.vertices.size())
    return fail(err, errc::malformed, next, "unused directed cut support");
  lower = total;
  return true;
}

} // namespace matsen
