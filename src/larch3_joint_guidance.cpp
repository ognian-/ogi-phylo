#include "larch3_joint_guidance.hpp"

#include "larch3_topology_certify_combined.hpp"
#include "topology_certify_block_witness.hpp"
#include <larch3/graph.hpp>

namespace matsen::larch3 {
namespace {

// Absolute floors and conflict obligations describe one partition at a time.
// A global cutoff, weighted total or optimum in a relaxation is never spread
// over individual coordinates.
enum class partition { singleton, pairs, counted, complement, shells, structure };

partition choose(const topology_certify_certificate& proof, const topology_certify_report& report) noexcept {
  auto selected = partition::singleton;
  __uint128_t best{};
  const auto offer = [&](partition candidate, __uint128_t floor) noexcept {
    if (floor >= best) { selected = candidate; best = floor; }
  };
  if (report.retained.available && report.complement.available && !proof.complement_sites.empty())
    offer(partition::complement, report.partition_lower);
  if (!proof.cheap.pairs.empty() && report.bracket.pair_count == proof.cheap.pairs.size())
    offer(partition::pairs, __uint128_t{report.bracket.distinct_floor} + report.bracket.pair_count);
  if (report.multiblock.available && !proof.multiblock.blocks.empty())
    offer(partition::counted, report.multiblock.lower);
  if (const auto* c = proof.combined) {
    if (c->shell.complete) offer(partition::shells, c->shell.lower);
    if (c->structure_sealed && c->structure.available && !c->structure.blocks.empty())
      offer(partition::structure, c->surplus_sealed && c->surplus.report.available
            ? c->surplus.report.lower : c->structure.intrinsic);
  }
  return selected;
}

// The unmodified reference occurs at the UA, even if every named observation
// deviates from it. Sparse leaf rows contain exactly the nonreference bases.
bool singleton_excess(const graph& tree, buffer<uint8_t>& singleton, buffer<uint64_t>& scores,
                      topology_bound_meter& work, error& err) noexcept {
  if (!work.take(scores.size()) || !singleton.resize(scores.size(), err)) return false;
  for (const auto& node : tree.nodes) {
    if (!work.take()) return false;
    if (node.kind != node_kind::leaf) continue;
    // Every internal node of the shared genome trie has two children. A
    // complete nonempty row of n entries visits at most 2n-1 trie nodes.
    uint64_t allowance{};
    if (!checked_mul(node.genome.count, 3, allowance))
      return fail(err, errc::overflow, node.genome.count, "joint guidance leaf size overflows");
    if (!work.take(allowance)) return false;
    auto cursor = tree.genome_storage.begin(node.genome);
    for (uint64_t j = 0; j < node.genome.count; ++j) {
      if (j && j % 1024 == 0 && !work.take(0)) return false;
      genome_entry entry{};
      if (!tree.genome_storage.next(cursor, entry) || entry.position <= 0 ||
          uint64_t(entry.position) > scores.size() || entry.base < 0 || entry.base > 3)
        return fail(err, errc::invalid_graph, j, "invalid sparse leaf in joint guidance");
      singleton[size_t(entry.position - 1)] |= uint8_t(1u << unsigned(entry.base));
    }
  }
  for (size_t i = 0; i < scores.size(); ++i) {
    if (!work.take()) return false;
    auto& floor = singleton[i];
    floor = uint8_t(__builtin_popcount(floor));
    if (floor > scores[i])
      return fail(err, errc::invalid_graph, i + 1, "joint guidance score below singleton floor");
    scores[i] -= floor;
  }
  return true;
}

struct group {
  uint64_t singleton{}, excess{}, residual{}, pressure{};

  bool finish(uint64_t absolute, uint64_t extra, error& err) noexcept {
    // At least the singleton sum, even for a weak count or connector floor.
    const auto debit = absolute > singleton ? absolute - singleton : extra;
    if (debit > excess)
      return fail(err, errc::invalid_graph, absolute, "joint guidance score below partition floor");
    residual = excess - debit;
    return true;
  }

  bool require(uint64_t amount, error& err) noexcept {
    if (amount > residual)
      return fail(err, errc::invalid_graph, amount, "joint guidance witness misses conflict obligation");
    if (amount > pressure) pressure = amount;
    return true;
  }

  // ceil(1024 e (r - h/2) / D), saturating only the final priority. Divide
  // before scaling so products fit even at the uint64_t input limits.
  uint32_t priority(uint64_t e) const noexcept {
    if (!e || !residual) return 0;
    const auto a = __uint128_t{e} * residual;
    const auto b = __uint128_t{e} * (residual - pressure);
    const auto value = 512 * (a / excess + b / excess) +
                       (512 * (a % excess + b % excess) + excess - 1) / excess;
    return value > UINT32_MAX ? UINT32_MAX : uint32_t(value);
  }
};

struct guide_builder {
  const buffer<uint8_t>& singleton;
  const buffer<uint64_t>& excess;
  topology_bound_meter& work;
  error& err;
  buffer<size_t> owner; // one based, zero for singleton fallback
  buffer<group> groups;

  bool allocate(size_t count) noexcept {
    return work.take(excess.size()) && owner.resize(excess.size(), err) &&
           work.take(count) && groups.resize(count, err);
  }

  bool claim(size_t index, uint64_t site, size_t expected = 0) noexcept {
    if (!work.take()) return false;
    if (!site || site > owner.size() || owner[site - 1] != expected)
      return fail(err, errc::invalid_graph, site, "invalid or overlapping joint guidance coordinates");
    owner[site - 1] = index + 1;
    auto& g = groups[index];
    // Disjoint sums are bounded by the recounted witness total.
    g.singleton += singleton[site - 1];
    g.excess += excess[site - 1];
    return true;
  }

  template<class Block>
  bool blocks(const buffer<Block>& rows) noexcept {
    if (!allocate(rows.size())) return false;
    size_t i{};
    for (const auto& row : rows) {
      if (!work.take()) return false;
      const auto& block = row.block;
      if (!block.count || block.count > topology_projected_block::capacity)
        return fail(err, errc::invalid_graph, i, "invalid joint guidance block width");
      for (size_t j = 0; j < block.count; ++j)
        if (!claim(i, block.sites[j])) return false;
      if (!groups[i++].finish(row.lower, 0, err)) return false;
    }
    return true;
  }

  bool rank(uint64_t left, uint64_t right, uint64_t need) noexcept {
    if (!work.take()) return false;
    if (left >= groups.size() || right >= groups.size() || left == right)
      return fail(err, errc::invalid_graph, left, "invalid joint guidance rank indices");
    auto& a = groups[left];
    auto& b = groups[right];
    return (need <= b.residual || a.require(need - b.residual, err)) &&
           (need <= a.residual || b.require(need - a.residual, err));
  }

  bool structure(const topology_structure_bank& bank) noexcept {
    if (!blocks(bank.blocks)) return false;
    for (const auto& row : bank.ranks)
      if (!rank(row.left, row.right, row.rank)) return false;
    for (const auto& row : bank.clauses) {
      if (!work.take()) return false;
      if (row.left >= groups.size() ||
          (row.right_debit && (row.right >= groups.size() || row.left == row.right)))
        return fail(err, errc::invalid_graph, row.left, "invalid joint guidance clause indices");
      auto& a = groups[row.left];
      if (!row.right_debit || groups[row.right].residual < row.right_debit) {
        if (!a.require(row.left_debit, err)) return false;
      } else if (a.residual < row.left_debit && !groups[row.right].require(row.right_debit, err)) {
        return false;
      }
    }
    return true;
  }

  bool projection(const topology_certify_certificate& proof, const topology_certify_report& report,
                  bool shells) noexcept {
    const auto* c = proof.combined;
    const auto& other = shells ? c->shell_sites : proof.complement_sites;
    const bool retained = other.size() != excess.size();
    if (!allocate(shells ? size_t(retained) + c->shell_groups.size() : 2)) return false;
    for (const auto site : other) {
      if (!work.take()) return false;
      if (!site || site > owner.size() || owner[site - 1])
        return fail(err, errc::invalid_graph, site, "invalid joint guidance complement");
      owner[site - 1] = SIZE_MAX;
    }
    if (shells) {
      size_t i = size_t(retained);
      for (const auto& g : c->shell_groups) {
        if (!claim(i, g.left, SIZE_MAX) || !claim(i, g.right, SIZE_MAX) ||
            (g.third && !claim(i, g.third, SIZE_MAX)) ||
            !groups[i].finish(0, g.third ? 2 : 1, err)) return false;
        ++i;
      }
    }
    for (size_t i = 0; i < owner.size(); ++i) {
      if (!work.take()) return false;
      if (!owner[i]) {
        if (!claim(0, i + 1)) return false;
      } else if (owner[i] == SIZE_MAX) {
        if (shells) owner[i] = 0;
        else if (!claim(1, i + 1, SIZE_MAX)) return false;
      }
    }
    if (shells) {
      if (retained) return groups[0].finish(c->shell.retained_lower, 0, err);
      return !c->shell.retained_lower || fail(err, errc::invalid_graph, 0, "positive empty shell floor");
    }
    const auto floor = c && c->complement_components_sealed
                          ? c->complement_components.lower : report.complement.lower;
    return groups[0].finish(report.retained.lower, 0, err) && groups[1].finish(floor, 0, err);
  }

  bool build(const topology_certify_certificate& proof, const topology_certify_report& report,
             joint_guidance& out, const topology_structure_bank* previous) noexcept {
    switch (previous ? partition::structure : choose(proof, report)) {
      case partition::structure:
        out.method = "structure";
        if (!structure(previous ? *previous : proof.combined->structure)) return false;
        break;
      case partition::counted:
        out.method = "multiblock";
        if (!blocks(proof.multiblock.blocks)) return false;
        for (const auto& pair : proof.multiblock.pairs)
          if (!rank(pair.left, pair.right, 1)) return false;
        break;
      case partition::shells:
        out.method = "shells";
        if (!projection(proof, report, true)) return false;
        break;
      case partition::complement:
        out.method = "complement";
        if (!projection(proof, report, false)) return false;
        break;
      case partition::pairs:
        out.method = "pairs";
        if (!allocate(proof.cheap.pairs.size())) return false;
        for (size_t i = 0; i < groups.size(); ++i) {
          const auto& pair = proof.cheap.pairs[i];
          if (!claim(i, pair.left) || !claim(i, pair.right) ||
              !groups[i].finish(0, 1, err)) return false;
        }
        break;
      case partition::singleton:
        out.method = "singleton";
        break;
    }
    if (!work.take(excess.size()) || !out.priorities.resize(excess.size(), err)) return false;
    out.groups = groups.size();
    for (size_t i = 0; i < excess.size(); ++i) {
      if (!work.take()) return false;
      const auto id = owner.empty() ? 0 : owner[i];
      const group fallback{singleton[i], excess[i], excess[i]};
      const auto value = (id ? groups[id - 1] : fallback).priority(excess[i]);
      out.priorities[i] = value;
      out.positive += value != 0;
      out.groups += !id;
    }
    out.covered = excess.size();
    return work.take(0);
  }
};

} // namespace

bool joint_guide_partition::matches(const topology_bound_report& b) const noexcept {
  if (!bytes || !b.identity_available) return false;
  for (size_t i = 0; i < sizeof(observations.bytes); ++i)
    if (observations.bytes[i] != b.observations_sha256.bytes[i] ||
        reference.bytes[i] != b.reference_sha256.bytes[i]) return false;
  return true;
}

bool joint_guide_partition::capture(const topology_structure_bank& input,
                                    const topology_bound_report& b, topology_bound_meter& work) noexcept {
  constexpr uint64_t cap = 16u << 20;
  if (!b.identity_available || !input.available || input.blocks.empty()) return false;
  const auto size = input.blocks.size()*sizeof(topology_structure_block) +
                    input.ranks.size()*sizeof(topology_structure_rank) +
                    input.clauses.size()*sizeof(topology_structure_clause) + 3*16;
  // An unaffordable optional copy cannot invalidate this pass's guide.
  if (size > cap || size > (memory.limit()-memory.current())/2 ||
      !work.take(input.blocks.size()+input.ranks.size()+input.clauses.size()+64)) return false;
  const auto start = memory.current();
  topology_structure_bank next{memory};
  error skipped{};
  const auto copy = [&](auto& out, const auto& rows) {
    if (!out.reserve(rows.size(), skipped)) return false;
    for (const auto& row : rows) if (!out.push(row, skipped)) return false;
    return true;
  };
  if (!copy(next.blocks, input.blocks) || !copy(next.ranks, input.ranks) ||
      !copy(next.clauses, input.clauses) || !work.take(0)) return false;
  bytes = memory.current()-start;
  bank = static_cast<topology_structure_bank&&>(next);
  observations = b.observations_sha256;
  reference = b.reference_sha256;
  return true;
}

bool build_joint_guidance(const graph& literal, uint64_t total, const topology_certify_certificate& proof,
                          const topology_certify_report& report, memory_budget& scratch,
                          topology_bound_meter& work, joint_guidance& output, error& err,
                          const topology_structure_bank* previous) noexcept {
  output.clear();
  buffer<uint64_t> excess{scratch, true};
  buffer<uint8_t> singleton{scratch, true};
  if (!score_topology_block_literal(literal, total, scratch, work, excess, err) ||
      !singleton_excess(literal, singleton, excess, work, err)) return false;
  guide_builder builder{singleton, excess, work, err, buffer<size_t>{scratch, true}, buffer<group>{scratch, true}};
  if (builder.build(proof, report, output, previous)) return true;
  output.clear();
  return false;
}

bool apply_joint_prices(joint_guidance& guide, const uint64_t* prices, size_t count,
                        uint64_t denominator, topology_bound_meter& work, error& err) noexcept {
  if (!prices || !denominator || !count || count != guide.covered || count != guide.priorities.size())
    return fail(err, errc::malformed, count, "joint prices require matching original sites and a positive scale");
  if (!work.take(count)) return false;
  const __uint128_t scale = denominator;
  for (size_t i = 0; i < count; ++i) {
    const auto price = prices[i] < denominator ? prices[i] : denominator;
    auto& priority = guide.priorities[i];
    // Both sums can need 65 bits. Rounding up preserves every positive
    // priority, even when the residual price is zero.
    priority = uint32_t((priority * (scale + price) + 2 * scale - 1) / (2 * scale));
  }
  return true;
}

} // namespace matsen::larch3
