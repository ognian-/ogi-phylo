#include "larch3_quartet.hpp"

namespace matsen::larch3 {
namespace {

constexpr size_t max_tips = 7;
constexpr size_t shapes = 15;

// The four retained bits can be compressed in increasing name order.
// This preserves numerical clade order. The full clade is constant, so
// Python's ascending sum(1 << clade) compares the larger proper clade
// first, then the smaller one. Compatible clades are nested or disjoint.
struct shape_order {
  uint8_t rank[16][16]{}; // one-based, zero means incompatible
  uint8_t triple[4][shapes]{};
  unsigned count{};

  constexpr shape_order() noexcept {
    for (unsigned hi = 3; hi < 15; ++hi) {
      if (!(hi & (hi - 1))) continue;
      for (unsigned lo = 3; lo < hi; ++lo) {
        if (!(lo & (lo - 1)) || ((lo & hi) && (lo & hi) != lo)) continue;
        for (unsigned omit = 0; omit < 4; ++omit) {
          const auto rest = 15u ^ (1u << omit);
          const auto pair = __builtin_popcount(hi & rest) == 2 ? hi & rest : lo & rest;
          const auto single = rest ^ pair;
          // ab|c, ac|b, bc|a ordered by decreasing singleton rank.
          triple[omit][count] = uint8_t(2 - __builtin_popcount(rest & (single - 1)));
        }
        rank[lo][hi] = uint8_t(++count);
      }
    }
  }
};
constexpr shape_order order{};
static_assert(order.count == shapes);

struct projection {
  uint8_t clade[1 << max_tips]{};
};

bool prepare_faces(quartet_table& table, buffer<projection>& maps, topology_bound_meter& work,
                   error& err) noexcept {
  const size_t n = table.tips;
  const auto count = n * (n - 1) * (n - 2) * (n - 3) / 24;
  if (!work.take(count * (sizeof(quartet_face) + sizeof(projection))) || !table.faces.resize(count, err) ||
      !maps.resize(count, err))
    return false;
  size_t q = 0;
  for (size_t a = 0; a + 3 < n; ++a)
    for (size_t b = a + 1; b + 2 < n; ++b)
      for (size_t c = b + 1; c + 1 < n; ++c)
        for (size_t d = c + 1; d < n; ++d, ++q) {
          if (!work.take(1 + 4 * (shapes + (1u << n)))) return false;
          const size_t ranks[]{a, b, c, d};
          auto& face = table.faces[q];
          for (size_t i = 0; i < 4; ++i) {
            face.mask |= uint8_t(1u << ranks[i]);
            for (size_t s = 0; s < shapes; ++s) face.restrict_to[ranks[i]][s] = order.triple[i][s];
          }
          for (unsigned m = 0; m < (1u << n); ++m) {
            unsigned compact{};
            for (unsigned i = 0; i < 4; ++i) compact |= ((m >> ranks[i]) & 1u) << i;
            if (compact != 15 && (compact & (compact - 1))) maps[q].clade[m] = uint8_t(compact);
          }
        }
  return true;
}

bool concrete(uint8_t mask) noexcept {
  return mask && mask < 16 && !(mask & (mask - 1));
}

// Each site uses a disjoint four-bit lane. An empty intersection costs
// one and selects the union in that lane. This also handles the fixed
// reference edge by adding a last join with the reference singleton.
unsigned combine(unsigned x, unsigned y, unsigned lanes, unsigned& cost) noexcept {
  const auto m = x & y;
  const auto empty = lanes & ~(m | (m >> 1) | (m >> 2) | (m >> 3));
  cost += unsigned(__builtin_popcount(empty));
  return m | ((x | y) & (15u * empty));
}

struct block_state {
  unsigned states[2 * max_tips - 1]{}, reference{}, lanes{}, floor{};
  uint8_t best{255}, value{};
};

bool prepare_blocks(topology_bound_input input, const shape_panel& panel, buffer<block_state>& blocks,
                    size_t tips, const size_t* ranks, memory_budget& memory, topology_bound_meter& work,
                    error& err) noexcept {
  buffer<uint8_t> floors{memory, true};
  if (!work.take(input.sites) || !floors.resize(input.sites, err)) return false;
  uint64_t singleton{};
  for (size_t i = 0; i < input.sites; ++i) {
    if (!work.take()) return false;
    const auto& col = input.columns[i];
    if (!concrete(col.reference_mask) || col.size > input.leaves || (col.size && !col.deviations))
      return fail(err, errc::invalid_graph, i + 1, "invalid quartet column");
    unsigned masks = col.reference_mask;
    for (size_t j = 0; j < col.size; ++j) {
      if (!work.take()) return false;
      const auto item = col.deviations[j];
      if (!concrete(item.mask) || item.mask == col.reference_mask || item.leaf >= input.leaves ||
          (j && item.leaf <= col.deviations[j - 1].leaf))
        return fail(err, errc::invalid_graph, i + 1, "invalid quartet deviation");
      masks |= item.mask;
    }
    floors[i] = uint8_t(__builtin_popcount(masks) - 1);
    if (!checked_add(singleton, floors[i], singleton))
      return fail(err, errc::overflow, i + 1, "quartet singleton sum overflows");
  }
  if (singleton != panel.singleton) return fail(err, errc::malformed, 0, "quartet singleton total differs");
  if (!work.take(panel.count) || !blocks.resize(size_t(panel.count), err)) return false;
  for (size_t i = 0; i < blocks.size(); ++i) {
    if (!work.take(1 + 3 * (1 + tips))) return false;
    const auto& block = panel.blocks[i];
    auto& p = blocks[i];
    if (!block.count || block.count > 3 || (i && block.sites[0] <= panel.blocks[i - 1].sites[0]))
      return fail(err, errc::malformed, i, "invalid quartet block size or order");
    for (unsigned j = 0; j < 3; ++j) {
      const auto s = block.sites[j];
      if (j >= block.count) {
        if (s) return fail(err, errc::malformed, s, "nonzero quartet block padding");
        continue;
      }
      if (!s || s > input.sites || (j && s <= block.sites[j - 1]) || floors[s - 1] == 255)
        return fail(err, errc::malformed, s, "invalid or repeated quartet coordinate");
      p.floor += floors[s - 1];
      floors[s - 1] = 255;
      const auto& col = input.columns[s - 1];
      p.lanes |= 1u << (4 * j);
      p.reference |= unsigned(col.reference_mask) << (4 * j);
      size_t sequential{};
      for (size_t t = 0; t < tips; ++t) {
        const auto rank = ranks ? ranks[t] : t;
        size_t cursor{};
        // Arbitrary order is allowed. The deviation lists were validated
        // above in the original bytewise rank order.
        if (ranks) {
          size_t end = col.size;
          while (cursor < end) {
            if (!work.take()) return false;
            const size_t mid = cursor + (end - cursor) / 2;
            if (col.deviations[mid].leaf < rank)
              cursor = mid + 1;
            else
              end = mid;
          }
        } else {
          cursor = sequential;
          if (cursor < col.size && col.deviations[cursor].leaf == rank) ++sequential;
        }
        const auto mask = cursor < col.size && col.deviations[cursor].leaf == rank
                              ? col.deviations[cursor].mask
                              : col.reference_mask;
        p.states[t] |= unsigned(mask) << (4 * j);
      }
    }
  }
  return true;
}

struct step {
  uint8_t parent{}, left{}, right{}, clade{};
};

// Slot zero is the reference edge. On inserting named tip i, the new
// parent is 7+i-1 and its two child slots are 2*i-1 and 2*i. Removal of
// the last tip has a unique inverse, even for an insertion at the root.
struct enumeration {
  quartet_table& table;
  buffer<block_state>& blocks;
  const buffer<projection>& maps;
  topology_bound_meter& work;
  error& err;
  uint8_t slot[2 * max_tips - 1]{};
  step steps[max_tips - 1]{};
  size_t visited{};

  uint8_t walk(uint8_t node, size_t& next) noexcept {
    if (node < max_tips) return uint8_t(1u << node);
    const auto first = 1 + 2 * (node - max_tips);
    const auto left = slot[first], right = slot[first + 1];
    const auto x = walk(left, next);
    const auto y = walk(right, next);
    const auto clade = uint8_t(x | y);
    steps[next++] = {node, left, right, clade};
    return clade;
  }

  bool visit() noexcept {
    const auto n = table.tips;
    if (!work.take(2 * n - 1 + blocks.size() * (n + 1))) return false;
    size_t count{};
    walk(slot[0], count);
    ++visited;
    for (auto& block : blocks) {
      unsigned cost{};
      for (size_t j = 0; j < count; ++j) {
        const auto& s = steps[j];
        block.states[s.parent] = combine(block.states[s.left], block.states[s.right], block.lanes, cost);
      }
      combine(block.states[slot[0]], block.reference, block.lanes, cost);
      // A full tree pays at least the singleton sum, even for states
      // visible only outside the first n names. Store excess over that
      // sum. With <=7 tips and <=3 sites this is at most 21 per block.
      block.value = uint8_t(cost > block.floor ? cost - block.floor : 0);
      if (block.value < block.best) block.best = block.value;
    }

    for (size_t q = 0; q < maps.size(); ++q) {
      if (!work.take(n + blocks.size() + table.groups())) return false;
      uint8_t lo = 15, hi{};
      // Suppression of unary vertices can duplicate the same clade.
      // The surviving nontrivial proper clades have two distinct masks.
      for (size_t j = 0; j < count; ++j) {
        const auto mask = maps[q].clade[steps[j].clade];
        if (mask && mask < lo) lo = mask;
        if (mask > hi) hi = mask;
      }
      const auto s = order.rank[lo][hi];
      if (!s) return fail(err, errc::invalid_graph, q, "invalid induced quartet");
      // Pair the block costs BEFORE minimizing over compatible trees.
      for (size_t a = 0; a < blocks.size(); ++a) {
        auto* row = table.prices.data() + table.index(q, a, a, s - 1);
        for (size_t b = a; b < blocks.size(); ++b) {
          const auto price = uint8_t(blocks[a].value + (a == b ? 0 : blocks[b].value));
          auto& cell = row[(b - a) * shapes];
          if (price < cell) cell = price;
        }
      }
    }
    return true;
  }

  bool insert(size_t n) noexcept {
    if (n == table.tips || n >= max_tips) return visit();
    for (size_t edge = 0; edge < 2 * n - 1; ++edge) {
      if (!work.take()) return false;
      const auto old = slot[edge];
      slot[edge] = uint8_t(max_tips + n - 1);
      slot[2 * n - 1] = old;
      slot[2 * n] = uint8_t(n);
      if (!insert(n + 1)) return false;
      slot[edge] = old;
    }
    return true;
  }

  bool finish() noexcept {
    constexpr size_t counts[]{15, 105, 945, 10395};
    if (visited != counts[table.tips - 4])
      return fail(err, errc::invalid_graph, visited, "incomplete quartet tree enumeration");
    for (size_t a = 0; a < blocks.size(); ++a) {
      if (!work.take()) return false;
      if (!checked_add(table.base, blocks[a].best, table.base))
        return fail(err, errc::overflow, a, "quartet base overflows");
      for (size_t b = a; b < blocks.size(); ++b) {
        const auto minimum = blocks[a].best + (a == b ? 0 : blocks[b].best);
        for (size_t q = 0; q < maps.size(); ++q) {
          if (!work.take(1 + shapes)) return false;
          auto* row = table.prices.data() + table.index(q, a, b, 0);
          for (unsigned s = 0; s < shapes; ++s) {
            if (row[s] == 255 || row[s] < minimum)
              return fail(err, errc::invalid_graph, q, "incomplete quartet price");
            row[s] = uint8_t(row[s] - minimum);
          }
        }
      }
    }
    return work.take(0);
  }
};

} // namespace

bool build_quartets(topology_bound_input input, const shape_panel& panel, size_t tips, memory_budget& memory,
                    topology_bound_meter& work, quartet_table& out, error& err,
                    const size_t* ranks) noexcept {
  out = quartet_table{memory};
  err = {};
  if (!work.take(0)) return false;
  if (!input.columns || !input.sites || tips < 4 || tips > max_tips || tips > input.leaves || !panel.count ||
      panel.count > shape_panel::capacity)
    return fail(err, errc::malformed, tips, "invalid quartet panel or tip count");
  if (ranks) {
    for (size_t i = 0; i < tips; ++i) {
      if (!work.take(i + 1)) return false;
      if (ranks[i] >= input.leaves)
        return fail(err, errc::malformed, i, "quartet projection rank outside source");
      for (size_t j = 0; j < i; ++j)
        if (ranks[i] == ranks[j]) return fail(err, errc::malformed, i, "duplicate quartet projection rank");
    }
  }
  quartet_table table{memory};
  table.tips = tips;
  table.blocks = size_t(panel.count);
  table.base = panel.singleton;
  buffer<block_state> blocks{memory, true};
  buffer<projection> maps{memory, true};
  if (!prepare_blocks(input, panel, blocks, tips, ranks, memory, work, err) ||
      !prepare_faces(table, maps, work, err))
    return false;
  const auto cells = table.faces.size() * table.groups() * shapes;
  if (!work.take(2 * cells) || !table.prices.resize(cells, err)) return false;
  __builtin_memset(table.prices.data(), 255, cells);
  enumeration trees{table, blocks, maps, work, err};
  if (!trees.insert(1) || !trees.finish()) return false;
  out = static_cast<quartet_table&&>(table);
  return true;
}

} // namespace matsen::larch3
