#include "topology_certify_hybrid_rows.hpp"
#include "topology_certify_attachment.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_cycle.hpp"
#include "topology_certify_edit_count.hpp"
#include "topology_certify_hidden.hpp"
#include "topology_certify_paths.hpp"
#include "topology_certify_network.hpp"
#include "topology_certify_shape_prices.hpp"

#include <ogi/fallible_sort_u64.hpp>

namespace matsen {

bool advance_hybrid_network(const topology_counted_block& computed, size_t width, uint64_t goal,
                            memory_budget& memory, topology_bound_meter& work, uint64_t& floor,
                            bool& capped, error& err) noexcept {
  // Match the decision path of the independent weighted verifier. Its
  // additional enumeration fallback can still prove more.
  capped = false;
  topology_network_limits limits{};
  limits.unseen = topology_network_arity;
  limits.vertices = 30000;
  while (floor < goal) {
    topology_network_decision decision{};
    if (!decide_topology_network_floor(computed, width, floor, memory, work, decision, err, limits))
      return false;
    if (!decision.complete || !decision.excluded) {
      capped = !decision.complete;
      // A hard target from a P7 recipe may need the attachment chart.
      // Unbounded speculative probes retain their existing work budget.
      if (capped && goal != UINT64_MAX && computed.components <= 8 && computed.rows.size() <= 512) {
        topology_attachment_result bound{};
        if (!topology_attachment_floor(computed.rows.data(), computed.rows.size(), width,
                                       memory, work, bound, err)) return false;
        if (bound.lower > floor) floor = bound.lower;
        if (floor >= goal) capped = false;
      }
      break;
    }
    ++floor;
  }
  return true;
}

namespace {

// Preserve the *least* common denominator of each row. Clearing a raw,
// unreduced fraction differently would change a subsequent integer cut.
bool common_denominator(topology_weight_fraction value, uint64_t& d,
                        topology_bound_meter& work, error& err) noexcept {
  if (!value.denominator) return fail(err, errc::malformed, 0, "zero hybrid denominator");
  const auto reduce = [&](uint64_t a, uint64_t& b) noexcept {
    auto x = b;
    while (x) {
      if (!work.take()) return false;
      const auto rest = a % x;
      a = x;
      x = rest;
    }
    b /= a;
    return true;
  };
  auto factor = value.denominator;
  if (!reduce(value.numerator, factor) || !reduce(d, factor)) return false;
  return checked_mul(d, factor, d) || fail(err, errc::overflow, 0, "hybrid row denominator overflows");
}

bool scaled(topology_weight_fraction value, uint64_t d, uint64_t& result, error& err) noexcept {
  // common_denominator already checked positivity and exact divisibility.
  const auto n = __uint128_t{value.numerator} * d / value.denominator;
  if (n > UINT64_MAX) return fail(err, errc::overflow, 0, "hybrid integer coefficient overflows");
  result = uint64_t(n);
  return true;
}

} // namespace

// The transpose of the one-hot incidence matrix is stored as packed rows.
// Deduplicate *before* elimination. Repeated observations of one tuple
// supply a single column and cannot create extra dependencies.
bool check_hybrid_nullity(buffer<uint64_t>& matrix, buffer<uint64_t>& order, size_t width,
                    uint64_t debit, memory_budget& memory, topology_bound_meter& work,
                    error& err) noexcept {
  if (order.size() <= debit)
    return fail(err, errc::malformed, debit, "insufficient hybrid incidence tuples");
  const size_t words = (width - 1) / 64 + 1;
  struct compare_rows {
    const uint64_t* matrix;
    size_t words;
    topology_bound_meter& work;
  } ctx{matrix.data(), words, work};
  const auto compare = [](void* raw, uint64_t a, uint64_t b, int& cmp) noexcept {
    auto& c = *static_cast<compare_rows*>(raw);
    for (size_t w = 0; w < c.words; ++w) {
      if (!c.work.take()) return false;
      const auto x = c.matrix[a * c.words + w], y = c.matrix[b * c.words + w];
      if (x != y) { cmp = x < y ? -1 : 1; return true; }
    }
    cmp = 0;
    return true;
  };
  const auto charge = [](void* raw, ogi::u64_sort_swap_kind) noexcept {
    return static_cast<topology_bound_meter*>(raw)->take();
  };
  if (!ogi::controlled_fallible_sort_u64(order.data(), order.size(), compare, &ctx,
                                         {&work, charge})) return false;
  size_t distinct{};
  for (const auto id : order) {
    int cmp{};
    if (distinct && !compare(&ctx, order[distinct - 1], id, cmp)) return false;
    if (!distinct || cmp) order[distinct++] = id;
  }
  buffer<size_t> pivot{memory, true};
  if (!work.take(width) || !pivot.resize(width, err)) return false;
  uint64_t dependent{};
  for (size_t i = 0; i < distinct; ++i) {
    auto* bits = matrix.data() + order[i] * words;
    size_t w{};
    while (w < words) {
      if (!work.take()) return false;
      if (!bits[w]) { ++w; continue; }
      auto& slot = pivot[64 * w + unsigned(__builtin_ctzll(bits[w]))];
      if (!slot) { slot = i + 1; break; }
      const auto* basis = matrix.data() + order[slot - 1] * words;
      if (!work.take(words - w)) return false;
      for (size_t k = w; k < words; ++k) bits[k] ^= basis[k];
    }
    if (w == words && ++dependent >= debit) return true;
  }
  return fail(err, errc::malformed, debit, "hybrid incidence debit exceeds binary nullity");
}

namespace {

struct block_info {
  uint64_t excess{};
  size_t first{}, projection{SIZE_MAX};
  bool touched{};
};
struct genotype {
  size_t column{}, first_tip{};
};

struct row_builder {
  topology_bound_input input;
  const topology_structure_bank& structure;
  const topology_weighted_bank& weights;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  hybrid_bank& out;
  buffer<block_info> blocks{memory, true};
  buffer<genotype> tips{memory, true};

  // Use only the referenced projections from the immutable, checked
  // prefix. This avoids copying an entire weight bank on each extension.
  // Both ordinary and transient operands still go through the same full
  // incidence/nullity check. Independent replay sees ordinary IDs only.
  bool joined(const hybrid_primitive& p, const hybrid_label* labels, size_t count,
              const hybrid_primitive* prior, size_t prefix, uint64_t& rhs,
              const hybrid_primitive* tail, size_t checked) noexcept {
    const bool triple = p.kind == hybrid_kind::triple;
    if (p.count != (triple ? 2u : 1u) || p.first > count || p.count > count - p.first)
      return fail(err, errc::malformed, p.first, "invalid projection combination extent");
    const auto ab = labels[p.first], ac = triple ? labels[p.first + 1] : ab;
    if (ab.block >= ab.tip || (triple && (ac.block != ab.block || ab.tip >= ac.tip)))
      return fail(err, errc::malformed, p.first, "invalid projection combination order");
    const auto combine = [&](const topology_weighted_bank& owner, hybrid_label x, hybrid_label y) noexcept {
      return triple ? append_hybrid_triple(input, owner, x, y, p.index, memory, work,
                                           out.coefficients, rhs, err)
                    : append_hybrid_cycle(input, owner, x, p.index, memory, work,
                                          out.coefficients, rhs, err);
    };
    if (ac.tip < weights.rows.size() || !prior) return combine(weights, ab, ac);
    topology_weighted_bank local{memory};
    const uint64_t ids[]{ab.block, ab.tip, ac.tip};
    for (size_t j = 0; j <= p.count; ++j) {
      const auto id = ids[j];
      topology_weight_row row{};
      const auto start = local.coordinates.size();
      if (id < weights.rows.size()) {
        row = weights.rows[id];
        if (row.first > weights.coordinates.size() || row.count > weights.coordinates.size() - row.first ||
            row.count > topology_block_sites_max)
          return fail(err, errc::malformed, id, "invalid original projection extent");
        if (!work.take(row.count + 1)) return false;
        for (size_t k = 0; k < row.count; ++k)
          if (!local.coordinates.push(weights.coordinates[row.first + k], err)) return false;
      } else {
        const auto i = id - weights.rows.size();
        if (i >= prefix && i - prefix >= checked)
          return fail(err, errc::malformed, id, "unknown earlier projection operand");
        const auto& a = i < prefix ? prior[i] : tail[i - prefix];
        if (!is_projection(a.kind) || !a.count || a.count > topology_block_sites_max ||
            a.first > count || a.count > count - a.first)
          return fail(err, errc::malformed, id, "invalid earlier projection operand");
        row.count = a.count;
        row.excess = {a.index, 1};
        if (!work.take(a.count + 1)) return false;
        for (size_t k = 0; k < a.count; ++k) {
          const auto term = labels[a.first + k];
          if (!local.coordinates.push({term.block, {term.tip, 1}}, err)) return false;
        }
      }
      row.first = start;
      if (!local.rows.push(row, err)) return false;
    }
    return combine(local, {0, 1}, {0, 2});
  }

  bool diversity(const hybrid_label* labels, size_t count, uint64_t debit,
                 hybrid_inequality& row, hybrid_kind kind, uint64_t* upgrade, uint64_t* potential,
                 bool operand_restore) noexcept {
    uint64_t sites[topology_block_sites_max]{}, base{};
    if (!debit || count < 2 || count > topology_block_sites_max)
      return fail(err,errc::malformed,count,"invalid diversity projection");
    for (size_t j=0; j<count; ++j) {
      const auto site=labels[j].block;
      if (!site || site>input.sites || (j && sites[j-1]>=site) || labels[j].tip!=1)
        return fail(err,errc::malformed,j,"invalid diversity coordinate");
      sites[j]=site;
      const auto& c=input.columns[site-1];
      if (!work.take(c.size+1)) return false;
      unsigned states=c.reference_mask;
      for (size_t k=0; k<c.size; ++k) states|=c.deviations[k].mask;
      base+=__builtin_popcount(states)-1;
      if (!out.coefficients.push({size_t(site-1),1},err)) return false;
    }
    topology_counted_block computed{memory};
    // A pure diversity row only claims the distinct-word floor. All
    // coordinate and allele checks still run when forming the words.
    const bool words_only = kind == hybrid_kind::diversity && !upgrade && !potential;
    const auto project = !operand_restore ? count_topology_block :
                         words_only ? project_topology_edit : count_topology_edit;
    if (!project(input, sites, count, memory, work, computed, err)) return false;
    const auto distinct = computed.rows.size() - 1;
    if (kind == hybrid_kind::diversity && (distinct <= base || debit > distinct - base))
      return fail(err, errc::malformed, debit, "diversity debit exceeds distinct tuple count");
    if (kind != hybrid_kind::diversity || upgrade || potential) {
      uint64_t metric{};
      if (!topology_structure_detail::metric_floor(computed, count, memory, work, metric, err)) return false;
      uint64_t floor = metric > computed.lower ? metric : computed.lower;
      if (kind == hybrid_kind::network) {
        uint64_t goal{};
        bool capped{};
        // A saved network row can now be discharged directly by the
        // three-site floor. Keep the original contact and metric checks.
        if (!checked_add(base, debit, goal) || goal <= distinct + computed.connectors || goal <= metric ||
            goal - distinct > topology_network_arity + 1)
          return fail(err, errc::malformed, debit, "invalid network projection target");
        // Fresh edits and restored operands can earn the requested debit
        // directly from the observed words. A shortfall leaves the original
        // floor intact for network enumeration.
        if (floor < goal && computed.components >= 3 && computed.components <= 8 && computed.rows.size() <= 512) {
          topology_attachment_result bound{};
          if (!topology_attachment_floor(computed.rows.data(), computed.rows.size(), count,
                                         memory, work, bound, err)) return false;
          if (bound.lower >= goal) floor = goal;
        }
        if (floor < goal &&
            !advance_hybrid_network(computed, count, goal, memory, work, floor, capped, err)) return false;
        if (floor < goal)
          return fail(err, errc::malformed, debit, "network projection target not established");
      } else if (floor <= base || debit > floor - base)
        return fail(err, errc::malformed, debit, "connector debit exceeds verified projection floor");
      if (upgrade && (kind == hybrid_kind::diversity ||
                      (potential && kind == hybrid_kind::connector && debit < floor - base)))
        *upgrade = floor - base;
      // With two components a shortest path attains the metric floor.
      // A larger latent budget lies outside the verifier's packed domain.
      if (potential && computed.components >= 3 && computed.components <= topology_network_limits{}.components &&
          floor - distinct <= topology_network_arity)
        *potential = floor;
    }
    row.rhs=debit;
    return true;
  }

  bool prepare() noexcept {
    // Reconstruct the baseline even in a structural-only receipt. This
    // also checks the sparse ranks and all concrete alleles before packing.
    topology_weighted_bank basis{memory};
    if (!initialize_topology_weighted(input, basis, memory, work, err)) return false;
    out.sites = out.columns = input.sites;
    out.base = basis.baseline;
    if (!weights.rows.empty() &&
        (!weights.initialized || weights.basis.columns != input.columns ||
         weights.basis.sites != input.sites || weights.basis.leaves != input.leaves ||
         weights.baseline != out.base))
      return fail(err, errc::malformed, 0, "hybrid weighted premise has a different basis");
    if (structure.blocks.empty()) return true;
    if (!structure.available)
      return fail(err, errc::malformed, 0, "hybrid structural premises unavailable");
    buffer<uint8_t> owner{memory, true};
    if (!work.take(input.sites) || !owner.resize(input.sites, err) ||
        !work.take(structure.blocks.size()) || !blocks.resize(structure.blocks.size(), err))
      return false;
    uint64_t total{};
    for (size_t i = 0; i < blocks.size(); ++i) {
      const auto& row = structure.blocks[i];
      const auto& block = row.block;
      if (!block.count || block.count > topology_projected_block::capacity ||
          !row.distinct || row.distinct > input.leaves + 1)
        return fail(err, errc::malformed, i, "invalid hybrid structural block");
      uint64_t baseline{};
      if (!work.take(block.count)) return false;
      for (size_t j = 0; j < block.count; ++j) {
        const auto s = block.sites[j];
        if (!s || s > input.sites || owner[s - 1])
          return fail(err, errc::malformed, s, "invalid or overlapping hybrid structural ownership");
        owner[s - 1] = 1;
        baseline += basis.singleton[s - 1];
      }
      if (row.lower < baseline || !checked_add(total, row.lower, total))
        return fail(err, errc::malformed, i, "invalid hybrid structural floor");
      blocks[i].excess = row.lower - baseline;
      blocks[i].first = out.columns;
      if (row.distinct > SIZE_MAX - out.columns)
        return fail(err, errc::overflow, i, "hybrid occurrence extent overflows");
      out.columns += size_t(row.distinct);
    }
    return total == structure.intrinsic ||
           fail(err, errc::malformed, 0, "hybrid structural aggregate differs");
  }

  // Pack at most 32 concrete states in two bits each. Relabel the
  // reference as zero independently in each lane. The final rank is UA.
  // The lookup always compares the entire word, including on collisions.
  bool project(size_t i) noexcept {
    auto& info = blocks[i];
    if (info.projection != SIZE_MAX) return true;
    const auto& row = structure.blocks[i];
    const auto n = size_t(input.leaves) + 1;
    if (row.distinct > (SIZE_MAX - 1) / 2)
      return fail(err, errc::overflow, i, "hybrid projection extent overflows");
    const auto slots = 2 * size_t(row.distinct) + 1;
    buffer<uint64_t> packed{memory, true};
    buffer<size_t> first{memory, true};
    if (!work.take(n) || !packed.resize(n, err) ||
        !work.take(slots) || !first.resize(slots, err)) return false;
    for (size_t j = 0; j < row.block.count; ++j) {
      if (!work.take()) return false;
      const auto& col = input.columns[row.block.sites[j] - 1];
      const auto ref = __builtin_ctz(unsigned(col.reference_mask));
      for (size_t k = 0; k < col.size; ++k) {
        if (!work.take()) return false;
        const auto [tip, mask] = col.deviations[k];
        packed[tip] |= uint64_t(ref ^ __builtin_ctz(unsigned(mask))) << (2 * j);
      }
    }
    info.projection = tips.size();
    size_t distinct{};
    for (size_t t = 0; t < n; ++t) {
      if (!work.take()) return false;
      const auto key = packed[t];
      auto p = size_t((key ^ (key >> 32)) % slots);
      while (first[p] && packed[first[p] - 1] != key) {
        if (!work.take()) return false;
        if (++p == slots) p = 0;
      }
      if (first[p]) {
        const auto prior = tips[info.projection + first[p] - 1];
        if (!tips.push(prior, err)) return false;
      } else {
        if (distinct >= row.distinct)
          return fail(err, errc::malformed, i, "too many projected hybrid genotypes");
        first[p] = t + 1;
        if (!tips.push({info.first + distinct++, t}, err)) return false;
      }
    }
    return distinct == row.distinct ||
           fail(err, errc::malformed, i, "hybrid genotype census differs");
  }

  bool weight(uint64_t index, hybrid_inequality& row) noexcept {
    // check_weighted retains every independently validated row in its
    // original ordinal, including rows unused in the old winning slate.
    if (index >= weights.rows.size())
      return fail(err, errc::malformed, index, "unknown hybrid weighted premise");
    const auto& w = weights.rows[index];
    if (!w.count || w.first > weights.coordinates.size() ||
        w.count > weights.coordinates.size() - w.first || !w.excess.numerator)
      return fail(err, errc::malformed, index, "invalid hybrid weighted extent or excess");
    if (!common_denominator(w.excess, row.divisor, work, err)) return false;
    uint64_t last{};
    for (size_t i = 0; i < w.count; ++i) {
      const auto& cell = weights.coordinates[w.first + i];
      if (cell.site <= last || cell.site > input.sites || !cell.factor.numerator)
        return fail(err, errc::malformed, index, "invalid hybrid weighted coordinate");
      if (!common_denominator(cell.factor, row.divisor, work, err)) return false;
      last = cell.site;
    }
    if (!scaled(w.excess, row.divisor, row.rhs, err)) return false;
    for (size_t i = 0; i < w.count; ++i) {
      const auto& cell = weights.coordinates[w.first + i];
      uint64_t value{};
      if (!work.take() || !scaled(cell.factor, row.divisor, value, err)) return false;
      if (value > INT64_MAX) return fail(err, errc::overflow, index, "hybrid site coefficient overflows");
      if (!out.coefficients.push({size_t(cell.site - 1), int64_t(value)}, err)) return false;
    }
    return true;
  }

  bool add_sites(size_t i, uint64_t factor, uint64_t& rhs) noexcept {
    uint64_t extra{};
    if (factor > INT64_MAX || !checked_mul(blocks[i].excess, factor, extra) ||
        !checked_add(rhs, extra, rhs))
      return fail(err, errc::overflow, i, "hybrid structural row overflows");
    const auto& block = structure.blocks[i].block;
    for (size_t j = 0; j < block.count; ++j)
      if (!work.take() ||
          !out.coefficients.push({size_t(block.sites[j] - 1), int64_t(factor)}, err)) return false;
    return true;
  }

  bool clause(uint64_t index, hybrid_inequality& row) noexcept {
    if (index >= structure.clauses.size())
      return fail(err, errc::malformed, index, "unknown hybrid clause");
    const auto& c = structure.clauses[index];
    if (c.left >= blocks.size() || c.right >= blocks.size() || c.left == c.right ||
        !c.left_debit || !c.right_debit)
      return fail(err, errc::malformed, index, "invalid hybrid clause");
    // x_A >= a or x_B >= b, with both excesses nonnegative.
    // Charge x_A / a + x_B / b >= 1 with the two distinct denominators.
    row.divisor = c.left_debit;
    if (!common_denominator({1, c.right_debit}, row.divisor, work, err)) return false;
    row.rhs = row.divisor;
    return add_sites(c.left, row.divisor / c.left_debit, row.rhs) &&
           add_sites(c.right, row.divisor / c.right_debit, row.rhs);
  }

  bool bridge(uint64_t index, hybrid_inequality& row) noexcept {
    if (index >= blocks.size())
      return fail(err, errc::malformed, index, "unknown hybrid bridge");
    if (!add_sites(size_t(index), 1, row.rhs)) return false;
    // Identifying repeated observed genotypes in this projection can
    // save one edge per merge. Only use the unconditional block floor.
    for (size_t j = 0; j < structure.blocks[index].distinct; ++j)
      if (!work.take() || !out.coefficients.push({blocks[index].first + j, -1}, err)) return false;
    return true;
  }

  // Restricting a tree cannot increase excess over the distinct-state
  // floor. In the connected graph of states joined by changes, contract
  // a forest rooted at the retained states. Each omitted observed state
  // removes at least one change, even if it occurred on an internal path.
  // Now restrict the tree and suppress unary nodes. All sites see the same
  // topology, so minimize *after* taking the weighted sum of excesses.
  bool shape(const hybrid_label* labels, size_t count, uint64_t n, hybrid_inequality& row) noexcept {
    if (n < 4 || n > 7 || count < n + 2 || count > n + 64)
      return fail(err, errc::malformed, n, "invalid shared shape extent");
    if (!work.take(count)) return false;
    uint64_t ranks[7]{}, sites[64]{};
    for (size_t j = 0; j < n; ++j) {
      if (labels[j].block)
        return fail(err, errc::malformed, j, "expected a shared shape tip");
      ranks[j] = labels[j].tip;
    }
    labels += n;
    count -= n;
    for (size_t j = 0; j < count; ++j) {
      const auto [site, factor] = labels[j];
      if (!factor || factor > 65535)
        return fail(err, errc::malformed, j, "invalid shared shape factor");
      sites[j] = site;
    }
    buffer<uint8_t> prices{memory, true};
    if (!shape_site_prices(input, ranks, n, sites, count, memory, work, prices, err)) return false;
    const auto trees = shape_count(n);
    if (!trees || prices.size() != count * trees)
      return fail(err, errc::invalid_graph, n, "incomplete shared shape prices");
    uint64_t debit = UINT64_MAX;
    for (size_t t = 0; t < trees; ++t) {
      if (!work.take(count)) return false;
      uint64_t cost{};
      // At most 64 factors of 65535 times a byte, including on malformed input.
      for (size_t j = 0; j < count && cost < debit; ++j)
        cost += prices[j * trees + t] * labels[j].tip;
      if (cost < debit) debit = cost;
    }
    if (!debit) return fail(err, errc::malformed, n, "shared shape has no excess");
    row.rhs = debit;
    for (size_t j = 0; j < count; ++j)
      if (!work.take() ||
          !out.coefficients.push({size_t(sites[j] - 1), int64_t(labels[j].tip)}, err)) return false;
    return true;
  }

  bool incidence(const hybrid_label* labels, size_t count, uint64_t debit, hybrid_inequality& row) noexcept {
    if (!debit || count < 2 || count > out.columns - out.sites)
      return fail(err, errc::malformed, debit, "invalid hybrid incidence extent or debit");
    buffer<size_t> owners{memory, true}, local{memory, true};
    const auto occurrences = out.columns - out.sites;
    if (!work.take(occurrences) || !local.resize(occurrences, err)) return false;
    for (size_t j = 0; j < count; ++j) {
      if (!work.take()) return false;
      const auto [i, tip] = labels[j];
      if (i >= blocks.size() || tip > input.leaves)
        return fail(err, errc::malformed, j, "foreign hybrid label");
      if (!project(size_t(i))) return false;
      auto& block = blocks[i];
      const auto g = tips[block.projection + tip];
      if (g.first_tip != tip || local[g.column - out.sites])
        return fail(err, errc::malformed, j, "hybrid label is repeated or not a representative");
      local[g.column - out.sites] = j + 1;
      if (!block.touched && !owners.push(size_t(i), err)) return false;
      block.touched = true;
      if (!out.coefficients.push({g.column, 1}, err)) return false;
    }
    if (owners.size() < 2)
      return fail(err, errc::malformed, 0, "hybrid incidence needs multiple blocks");
    const auto words = (count - 1) / 64 + 1;
    const auto n = size_t(input.leaves) + 1;
    uint64_t cells{};
    if (!checked_mul(n, words, cells) || cells > SIZE_MAX)
      return fail(err, errc::overflow, 0, "hybrid incidence matrix overflows");
    buffer<uint64_t> matrix{memory, true}, order{memory, true};
    if (!work.take(cells) || !matrix.resize(size_t(cells), err) ||
        !order.reserve(n, err)) return false;
    for (size_t t = 0; t < n; ++t) {
      bool keep = true;
      for (const auto i : owners) {
        if (!work.take()) return false;
        const auto g = tips[blocks[i].projection + t];
        const auto slot = local[g.column - out.sites];
        if (!slot) { keep = false; break; }
        const auto bit = slot - 1;
        matrix[t * words + bit / 64] |= uint64_t{1} << (bit % 64);
      }
      if (keep && !order.push(t, err)) return false;
    }
    for (const auto i : owners) {
      if (!work.take()) return false;
      blocks[i].touched = false;
    }
    row.rhs = debit;
    return check_hybrid_nullity(matrix, order, count, debit, memory, work, err);
  }
};

} // namespace

bool build_hybrid_rows(topology_bound_input input, const topology_structure_bank& structure,
                       const topology_weighted_bank& weights, const hybrid_primitive* terms,
                       size_t count, const hybrid_label* labels, size_t label_count,
                       memory_budget& memory, topology_bound_meter& work,
                       hybrid_bank& out, error& err, buffer<uint64_t>* upgrades,
                       buffer<uint64_t>* potential, const hybrid_primitive* prior, size_t prior_count,
                       bool operand_restore) noexcept {
  out = hybrid_bank{memory};
  if (!count || !terms || (label_count && !labels) || input.leaves >= SIZE_MAX)
    return fail(err, errc::malformed, count, "invalid hybrid premise extent");
  hybrid_bank built{memory};
  if (upgrades && (!work.take(count) || !upgrades->resize(count, err))) return false;
  if (potential && (!work.take(count) || !potential->resize(count, err))) return false;
  row_builder builder{input, structure, weights, memory, work, err, built};
  if (!builder.prepare() || !built.rows.reserve(count, err)) return false;
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if (upgrades) (*upgrades)[i] = 0;
    if (potential) (*potential)[i] = 0;
    const auto& term = terms[i];
    if (term.kind != hybrid_kind::incidence && term.kind != hybrid_kind::shape && term.kind != hybrid_kind::cycle &&
        term.kind != hybrid_kind::triple && term.kind != hybrid_kind::center && term.kind != hybrid_kind::fiber &&
        term.kind != hybrid_kind::hidden && term.kind != hybrid_kind::paths && !is_projection(term.kind) && (term.first || term.count))
      return fail(err, errc::malformed, i, "unexpected labels for hybrid premise");
    hybrid_inequality row{};
    row.first = built.coefficients.size();
    switch (term.kind) {
      case hybrid_kind::weight:
        if (!builder.weight(term.index, row)) return false;
        break;
      case hybrid_kind::clause:
        if (!builder.clause(term.index, row)) return false;
        break;
      case hybrid_kind::bridge:
        if (!builder.bridge(term.index, row)) return false;
        break;
      case hybrid_kind::paths:
        if (!term.count || term.first > label_count || term.count > label_count - term.first)
          return fail(err, errc::malformed, i, "invalid path packing extent");
        if (!append_hybrid_paths(input, weights, labels + term.first, term.count, term.index,
                                 memory, work, built.coefficients, row.rhs, err)) return false;
        break;
      case hybrid_kind::hidden:
        if (!term.count || term.first > label_count || term.count > label_count - term.first)
          return fail(err, errc::malformed, i, "invalid hidden projection labels");
        if (!append_hybrid_hidden(input, weights, labels + term.first, term.count, term.index,
                                  memory, work, built.coefficients, row.rhs, err)) return false;
        break;
      case hybrid_kind::fiber:
        if (term.count != 2 || term.first > label_count || label_count - term.first < 2)
          return fail(err, errc::malformed, i, "fiber requires two ordered projection arms");
        if (!append_hybrid_fiber(input, weights, labels[term.first], labels[term.first+1], term.index,
                                 memory, work, built.coefficients, row.rhs, err)) return false;
        break;
      case hybrid_kind::center:
        if (term.count != 2 || term.first > label_count || label_count - term.first < 2)
          return fail(err, errc::malformed, i, "center requires two ordered projection arms");
        if (!append_hybrid_center(input, weights, labels[term.first], labels[term.first+1], term.index,
                                  memory, work, built.coefficients, row.rhs, err)) return false;
        break;
      case hybrid_kind::triple:
      case hybrid_kind::cycle: {
        // A contiguous append can refer to an operand checked earlier in
        // this very batch. Never expose the current row or a future one.
        const auto prefix = prior == terms && i < prior_count ? i : prior_count;
        const auto checked = prior && prior_count && terms == prior + prior_count ? i : 0;
        if (!builder.joined(term, labels, label_count, prior, prefix, row.rhs, terms, checked)) return false;
        if (checked && (upgrades || potential)) {
          // Keep the exact prices just used by this composition. Raising
          // an ingredient afterwards would change its consumer on restart.
          const auto freeze = [&](uint64_t id) {
            if (id < weights.rows.size() || id - weights.rows.size() < prefix) return;
            const auto j = id - weights.rows.size() - prefix;
            if (upgrades) (*upgrades)[j] = 0;
            if (potential) (*potential)[j] = 0;
          };
          if (!work.take(term.count + 1)) return false;
          freeze(labels[term.first].block);
          for (size_t j = 0; j < term.count; ++j) freeze(labels[term.first + j].tip);
        }
        break;
      }
      case hybrid_kind::network:
      case hybrid_kind::connector:
      case hybrid_kind::diversity:
        if (!term.count || term.first > label_count || term.count > label_count - term.first)
          return fail(err, errc::malformed, i, "invalid diversity label range");
        if (!builder.diversity(labels + term.first, term.count, term.index, row, term.kind,
                               upgrades ? &(*upgrades)[i] : nullptr, potential ? &(*potential)[i] : nullptr,
                               operand_restore))
          return false;
        break;
      case hybrid_kind::shape:
        if (!term.count || term.first > label_count || term.count > label_count - term.first)
          return fail(err, errc::malformed, i, "invalid shared shape label range");
        if (!builder.shape(labels + term.first, term.count, term.index, row)) return false;
        break;
      case hybrid_kind::incidence:
        if (!term.count || term.first > label_count || term.count > label_count - term.first)
          return fail(err, errc::malformed, i, "invalid hybrid incidence label range");
        if (!builder.incidence(labels + term.first, term.count, term.index, row)) return false;
        break;
      default:
        return fail(err, errc::malformed, i, "unknown hybrid premise");
    }
    row.count = built.coefficients.size() - row.first;
    if (!built.rows.push(row, err)) return false;
  }
  out = static_cast<hybrid_bank&&>(built);
  return true;
}

} // namespace matsen
