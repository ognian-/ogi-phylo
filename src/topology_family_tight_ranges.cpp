#include "topology_family_commands.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_block_splits.hpp"
#include "topology_family_math.hpp"

namespace matsen::larch3::family_commands {
namespace {

using mask_type = __uint128_t;
constexpr size_t block_limit = 512, arity_limit = 11;

bool cross(mask_type a, mask_type b) noexcept {
  return (a & b) && (a & ~b) && (b & ~a);
}
bool mask_hex(byte_sink sink, mask_type m) noexcept {
  const uint64_t words[] = {uint64_t(m), uint64_t(m >> 64)};
  return write_mask(sink, words, 2);
}
bool number(byte_sink sink, uint64_t n) noexcept {
  return sink.write("\t") && write_uint(sink, n);
}

struct conflict {
  size_t left{}, right{};
  mask_type x{}, y{};
};

// A block paying at least one unit of excess hits every incident edge.
// Either use the maximum-degree vertex or take all its neighbors.
struct vertex_cover {
  topology_bound_meter& work;
  const buffer<conflict>& edges;
  size_t degree[block_limit]{}, level[block_limit]{};
  bool chosen[block_limit]{};
  size_t size{block_limit + 1};
  uint64_t branches{};

  bool search(size_t depth, size_t cost, size_t n) noexcept {
    if (!work.take()) return false;
    ++branches;
    if (cost >= size) return true;
    if (!work.take(n + edges.size())) return false;
    for (size_t i = 0; i < n; ++i) degree[i] = 0;
    for (const auto& e : edges) {
      if (level[e.left] || level[e.right]) continue;
      ++degree[e.left];
      ++degree[e.right];
    }
    size_t v{};
    for (size_t i = 1; i < n; ++i)
      if (degree[i] > degree[v]) v = i;
    if (!degree[v]) {
      size = cost;
      for (size_t i = 0; i < n; ++i) chosen[i] = level[i] != 0;
      return true;
    }
    const size_t count = degree[v];
    level[v] = depth;
    if (!search(depth + 1, cost + 1, n)) return false;
    level[v] = 0;
    if (cost + count >= size) return true;
    if (!work.take(n + edges.size())) return false;
    for (const auto& e : edges) {
      if (level[e.left] || level[e.right]) continue;
      if (e.left == v || e.right == v) level[e.left ^ e.right ^ v] = depth;
    }
    if (!search(depth + 1, cost + count, n)) return false;
    for (size_t i = 0; i < n; ++i)
      if (level[i] == depth) level[i] = 0;
    return true;
  }
};

struct interval {
  uint64_t lo{}, hi{};
};
struct site {
  size_t owner{SIZE_MAX};
  interval bounds{};
  uint64_t floor{};
};
struct block {
  topology_count_block_receipt receipt{};
  size_t begin{}, end{};
  interval independent{}, joint{};
  uint64_t offset{}, charged{}, if_tight{}, if_loose{};
  natural trees_tight{}, bridge_pass{};
  uint64_t floor() const noexcept { return receipt.distinct - 1; }
  bool connected() const noexcept { return receipt.components == 1; }
};
struct pair { size_t left{}, right{}; };
struct region {
  mask_type mask{};
  size_t arity{}, cell{};
};
// Every child is smaller than its parent. At each multifurcation, subset
// indices enumerate unordered binary partitions with a fixed anchor.
struct cell {
  mask_type mask{};
  size_t begin{}, end{};
};
struct profile {
  uint64_t hash{}, cost{};
  natural count{};
};
struct lane {
  uint16_t lo{}, hi{};
  natural minima{}, passing{};
};
struct span { size_t begin{}, end{}; };
struct state {
  interval values[16]{};
  unsigned present{};
};

struct analysis {
  run& job;
  topology_bound_input input;
  uint64_t upper;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math math{memory, work, job.opts.max_limbs, 1, err};
  buffer<site> sites{memory, true};
  buffer<block> blocks{memory, true};
  topology_block_split_index index{memory};
  buffer<mask_type> bridges{memory, true};
  buffer<conflict> conflicts{memory, true};
  vertex_cover cover{work, conflicts};
  buffer<region> regions{memory, true};
  buffer<cell> cells{memory, true};
  buffer<pair> splits{memory, true};
  buffer<state> single{memory, true};
  buffer<size_t> active{memory, true};
  buffer<uint8_t> observations{memory, true};
  buffer<profile> profiles{memory, true};
  buffer<span> tables{memory, true};
  buffer<lane> costs{memory, true};
  buffer<uint8_t> masks{memory, true}, candidate{memory, true};
  bool allowed[block_limit]{};
  uint8_t changes[block_limit]{};
  natural one{}, trees{};
  size_t max_arity{}, peak{};
  uint64_t singleton{}, projected{}, connectors{}, charts{}, pairs{}, paid{}, guaranteed{}, multiblock{};
  uint64_t conditioned{}, fixed{}, site_min{}, joins{}, stored{}, site_joins{}, joint_work{};

  bool invalid(const char* message, uint64_t at = 0) noexcept {
    return fail(err, errc::invalid_graph, at, message);
  }

  // reprice() replayed check_multiblock, including disjoint coordinates,
  // connector and chart receipts. Bind the second read to those exact bytes.
  bool premises() noexcept {
    using namespace topology_receipt_detail;
    path file{};
    buffer<uint8_t> raw{memory, true};
    ogi::sha256_digest digest{};
    if (!join(file, job.opts.certificate, "/proof.txt", err) ||
        !load_bytes(file, raw, work, err) || !work.take(raw.size())) return false;
    if (!ogi::sha256({raw.data(), raw.size()}, digest)) return invalid("cannot pin range proof");
    hash_text hash{};
    format_hash(digest, hash);
    if (string_view{hash} != string_view{job.proof_pin}) return invalid("range proof changed during replay");
    frame proof{memory};
    fields row{memory};
    if (!proof.read({reinterpret_cast<const char*>(raw.data()), raw.size()}, {}, memory, work, err) ||
        !proof.header.number("multiblock_lower", multiblock, err)) return false;
    const auto count = proof.counts[size_t(row_kind::count_block)][0];
    if (!count || count > block_limit)
      return fail(err, errc::unsupported, count, "range proof needs 1 to 512 disjoint recorded blocks");
    if (!work.take(input.sites) || !sites.resize(input.sites, err)) return false;
    for (const auto& item : proof.rows) {
      if (!work.take()) return false;
      if (item.kind == row_kind::count_pair) ++pairs;
      if (item.kind != row_kind::count_block && item.kind != row_kind::count_site) continue;
      if (!row.parse(item.payload, item.offset, work, err)) return false;
      if (item.kind == row_kind::count_block) {
        topology_count_block_receipt b{};
        uint64_t width{};
        if (!row.number("width", width, err) || !row.number("distinct", b.distinct, err) ||
            !row.number("components", b.components, err) || !row.number("connectors", b.connectors, err) ||
            !row.number("chart_gain", b.chart_gain, err) || !row.number("lower", b.lower, err)) return false;
        if (width < 2 || width > topology_projected_block::capacity || !b.distinct || !b.components)
          return invalid("invalid range block");
        b.block.count = uint8_t(width);
        if (!blocks.push({b}, err)) return false;
        connectors += b.connectors;
        charts += b.chart_gain;
        if (b.connectors || b.chart_gain) ++paid;
      } else {
        uint64_t i{}, j{}, s{};
        if (!row.number("block", i, err) || !row.number("ordinal", j, err) || !row.number("site", s, err))
          return false;
        if (i >= blocks.size() || j >= blocks[i].receipt.block.count ||
            !s || s > input.sites || sites[s - 1].owner != SIZE_MAX) return invalid("invalid range coordinate");
        blocks[i].receipt.block.sites[j] = s;
        sites[s - 1].owner = i;
      }
    }
    return blocks.size() == count || invalid("missing range blocks");
  }

  bool graph() noexcept {
    for (size_t i = 0; i < blocks.size(); ++i) {
      auto& b = blocks[i];
      b.begin = bridges.size();
      if (b.connected()) {
        // Disconnected blocks have no bridge implications. Only adjacent
        // connected blocks can be charged by the cover, never paid extras.
        if (b.receipt.lower != b.floor()) return invalid("connected block already charged", i);
        const auto& coords = b.receipt.block;
        topology_counted_block basis{memory};
        if (!project_topology_components(input, coords.sites, coords.count, memory, work, basis, err) ||
            !append_topology_block_splits(i, coords.count, basis, input.leaves, index, memory, work, err))
          return false;
        for (size_t j = b.begin; j < index.splits.size(); ++j) {
          size_t p = index.splits[j].side_offset;
          mask_type m = index.masks[p];
          if (input.leaves >= 64) m |= mask_type(index.masks[p + 1]) << 64;
          if (!work.take() || !bridges.push(m, err)) return false;
        }
      }
      b.end = bridges.size();
      for (size_t j = 0; j < i; ++j) {
        if (!work.take()) return false;
        const auto& a = blocks[j];
        conflict witness{j, i};
        for (size_t y = b.begin; y < b.end; ++y) {
          if (!work.take(1 + a.end - a.begin)) return false;
          for (size_t x = a.begin; x < a.end; ++x)
            if (cross(bridges[x], bridges[y]) &&
                (!witness.y || bridges[y] < witness.y || (bridges[y] == witness.y && bridges[x] < witness.x)))
              witness = {j, i, bridges[x], bridges[y]};
        }
        if (witness.x && !conflicts.push(witness, err)) return false;
      }
    }
    return cover.search(1, 0, blocks.size());
  }

  bool hierarchy(const buffer<forced_clade>& forced) noexcept {
    const size_t n = input.leaves;
    const mask_type all = (mask_type{1} << n) - 1;
    for (size_t i = 0; i < n; ++i) {
      const auto m = mask_type{1} << i;
      if (!work.take() || !regions.push({m, 0, i}, err) || !cells.push({m}, err)) return false;
    }
    for (auto r : forced) {
      const auto m = (mask_type(r.high) << 64) | r.mask;
      if ((m & ~all) || !(m & (m - 1)) || m == all) return invalid("improper mandatory clade");
      if (!work.take(regions.size())) return false;
      size_t k = n;
      while (k < regions.size() && regions[k].mask < m) ++k;
      if (k < regions.size() && regions[k].mask == m) continue;
      if (!regions.push({}, err)) return false;
      for (size_t j = regions.size() - 1; j > k; --j) regions[j] = regions[j - 1];
      regions[k].mask = m;
    }
    if (!regions.push({all}, err)) return false;
    buffer<size_t> local{memory, true};
    for (size_t i = n; i < regions.size(); ++i) {
      auto& reg = regions[i];
      auto rest = reg.mask;
      size_t children[127]{};
      if (!work.take(i)) return false;
      for (size_t j = i; j-- > 0;) {
        const auto m = regions[j].mask;
        if (cross(reg.mask, m)) return invalid("incompatible mandatory clades");
        if (!(rest & m)) continue;
        if (m & ~rest || reg.arity >= n) return invalid("invalid hierarchy partition");
        children[reg.arity++] = regions[j].cell;
        rest ^= m;
      }
      if (rest || reg.arity < 2) return invalid("incomplete hierarchy partition");
      if (reg.arity > max_arity) max_arity = reg.arity;
      if (max_arity > arity_limit) continue;
      const auto stop = size_t{1} << reg.arity;
      if (!work.take(stop) || !local.resize(stop, err)) return false;
      for (size_t k = 0; k < reg.arity; ++k) local[size_t{1} << k] = children[k];
      for (size_t mask = 1; mask < stop; ++mask) {
        const auto rest_bits = mask & (mask - 1);
        if (!rest_bits) continue;
        const auto clade = cells[local[rest_bits]].mask | cells[local[mask ^ rest_bits]].mask;
        const size_t begin = splits.size();
        for (size_t sub = rest_bits; sub; sub = (sub - 1) & rest_bits)
          if (!work.take() || !splits.push({local[mask ^ sub], local[sub]}, err)) return false;
        local[mask] = cells.size();
        if (!cells.push({clade, begin, splits.size()}, err)) return false;
      }
      reg.cell = local[stop - 1];
    }
    return true;
  }

  bool single_site(const uint8_t* obs, site& s) noexcept {
    const auto n = input.leaves;
    if (!work.take(cells.size())) return false;
    for (size_t i = 0; i < n; ++i) single[i].present = 1u << obs[i];
    for (size_t i = n; i < cells.size(); ++i) {
      auto& table = single[i];
      table.present = 0;
      for (size_t j = cells[i].begin; j < cells[i].end; ++j) {
        const auto& a = single[splits[j].left];
        const auto& b = single[splits[j].right];
        const unsigned steps = unsigned(__builtin_popcount(a.present) * __builtin_popcount(b.present));
        if (!work.take(steps + 1)) return false;
        site_joins += steps;
        for (auto left = a.present; left; left &= left - 1) {
          const auto x = __builtin_ctz(left);
          const auto p = a.values[x];
          for (auto right = b.present; right; right &= right - 1) {
            const auto y = __builtin_ctz(right);
            const auto q = b.values[y];
            const auto z = (x & y) ? (x & y) : (x | y);
            auto& out = table.values[z];
            const auto lo = p.lo + q.lo + !(x & y), hi = p.hi + q.hi + !(x & y);
            if (!(table.present & (1u << z)) || lo < out.lo) out.lo = lo;
            if (!(table.present & (1u << z)) || hi > out.hi) out.hi = hi;
            table.present |= 1u << z;
          }
        }
      }
    }
    const auto& root = single[cells.size() - 1];
    s.bounds = {UINT64_MAX, 0};
    for (auto bits = root.present; bits; bits &= bits - 1) {
      const auto x = __builtin_ctz(bits);
      const auto p = root.values[x];
      const auto d = !(x & obs[n]);
      if (p.lo + d < s.bounds.lo) s.bounds.lo = p.lo + d;
      if (p.hi + d > s.bounds.hi) s.bounds.hi = p.hi + d;
    }
    return true;
  }

  bool independent() noexcept {
    // At most one repeated state (including the fixed UA) makes the
    // distinct-state floor invariant on every binary topology.
    const size_t n = input.leaves;
    if (max_arity <= arity_limit && (!work.take(cells.size()) || !single.resize(cells.size(), err))) return false;
    for (size_t i = 0; i < input.sites; ++i) {
      if (!work.take(2 * (n + 1))) return false;
      const auto& c = input.columns[i];
      uint8_t obs[128]{};
      for (size_t j = 0; j <= n; ++j) obs[j] = c.reference_mask;
      for (size_t j = 0; j < c.size; ++j) obs[c.deviations[j].leaf] = c.deviations[j].mask;
      unsigned seen{}, repeated{};
      for (size_t j = 0; j <= n; ++j) {
        if (!obs[j] || obs[j] > 8 || (obs[j] & (obs[j] - 1)))
          return fail(err, errc::unsupported, i + 1, "range analysis needs concrete DNA observations");
        repeated |= seen & obs[j];
        seen |= obs[j];
      }
      auto& s = sites[i];
      s.floor = uint64_t(__builtin_popcount(seen) - 1);
      singleton += s.floor;
      s.bounds = {s.floor, s.floor};
      if (repeated & (repeated - 1)) {
        if (max_arity > arity_limit) s.bounds.hi = c.size;  // Assign the reference everywhere inside.
        else if (!single_site(obs, s)) return false;
      }
      const auto r = s.bounds;
      if (r.lo < s.floor || r.lo > r.hi || r.hi > n) return invalid("inconsistent site extrema", i + 1);
      if (s.owner == SIZE_MAX) projected += s.floor;
      else {
        auto& b = blocks[s.owner];
        b.independent.lo += r.lo;
        b.independent.hi += r.hi;
        if (r.lo == r.hi) b.offset += r.lo;
      }
      site_min += r.lo;
      if (r.lo == r.hi) fixed += r.lo;
      else {
        if (!active.push(i, err)) return false;
        if (max_arity <= arity_limit) {
          for (size_t j = 0; j <= n; ++j)
            if (!observations.push(obs[j], err)) return false;
        }
      }
    }
    for (auto& b : blocks) {
      projected += b.floor();
      if (b.independent.lo < b.floor()) b.independent.lo = b.floor();
      if (b.independent.hi < b.independent.lo) return invalid("inconsistent independent block extrema");
    }
    const auto base = projected + connectors + charts;
    if (multiblock != base + pairs || pairs > cover.size || base + cover.size > upper || site_min > upper)
      return invalid("inconsistent block lower accounting");
    const auto remaining = upper - base;
    if (blocks.size() > paid + remaining) guaranteed = blocks.size() - paid - remaining;
    return true;
  }

  bool append_profile(profile row) noexcept {
    if (!work.take(1 + blocks.size() + active.size()) || !profiles.push(row, err)) return false;
    for (size_t j = 0; j < blocks.size(); ++j)
      if (!costs.push({}, err)) return false;
    for (size_t j = 0; j < active.size(); ++j)
      if (!masks.push(candidate[j], err)) return false;
    return true;
  }

  // A full binary tree displays a required clade iff no clade crosses it.
  // Multiply compatibility indicators through the same candidate trees.
  bool compatibility(mask_type m) noexcept {
    if (!work.take(blocks.size() + bridges.size())) return false;
    for (size_t j = 0; j < blocks.size(); ++j) {
      const auto& b = blocks[j];
      allowed[j] = b.connected();
      for (size_t k = b.begin; k < b.end; ++k)
        if (cross(m, bridges[k])) allowed[j] = false;
    }
    return true;
  }

  bool tip(size_t rank) noexcept {
    const auto start = profiles.size();
    if (!work.take(active.size())) return false;
    for (size_t j = 0; j < active.size(); ++j)
      candidate[j] = observations[j * (input.leaves + 1) + rank];
    if (!append_profile({0, 0, one})) return false;
    for (size_t j = 0; j < blocks.size(); ++j)
      costs[start * blocks.size() + j] = {0, 0, one, one};
    return true;
  }

  // Equality of handles is only a shortcut. Different handles always
  // take the exact arithmetic path, even if they denote the same count.
  static bool same(natural a, natural b) noexcept { return a.begin == b.begin && a.count == b.count; }

  bool combine(size_t left, size_t right, size_t begin, bool ua) noexcept {
    ++joins;
    const auto width = active.size(), count = blocks.size();
    if (!work.take(1 + width + count)) return false;
    const auto x = profiles[left], y = profiles[right];
    uint64_t cost = x.cost + y.cost;
    if (cost > upper - fixed) return true;
    for (size_t j = 0; j < count; ++j) changes[j] = 0;
    uint64_t hash{};
    for (size_t j = 0; j < width; ++j) {
      const auto a = masks[left * width + j], b = masks[right * width + j];
      candidate[j] = uint8_t((a & b) ? (a & b) : (a | b));
      if (!(a & b)) {
        ++cost;
        const auto owner = sites[active[j]].owner;
        if (owner != SIZE_MAX) ++changes[owner];
      }
      hash = 131 * hash + candidate[j];
    }
    if (cost > upper - fixed) return true;
    size_t dst = begin;
    if (!ua) {
      for (; dst < profiles.size(); ++dst) {
        if (!work.take()) return false;
        if (profiles[dst].hash != hash) continue;
        if (!work.take(width)) return false;
        size_t j{};
        while (j < width && masks[dst * width + j] == candidate[j]) ++j;
        if (j == width) break;
      }
    }
    if (dst == profiles.size() && !append_profile({hash, UINT64_MAX, {}})) return false;
    auto& out = profiles[dst];
    if (cost > out.cost) return true;
    const bool tie = cost == out.cost;
    natural product{}, sum{};
    if (!math.mul(x.count, y.count, product)) return false;
    sum = product;
    if (tie && !math.add(out.count, product, sum)) return false;
    const auto mul = [&](natural a, natural b, natural& dest) noexcept {
      if (same(a, x.count) && same(b, y.count)) { dest = product; return true; }
      return math.mul(a, b, dest);
    };
    const auto add = [&](natural a, natural& dest) noexcept {
      if (same(dest, out.count) && same(a, product)) { dest = sum; return true; }
      return math.add(dest, a, dest);
    };
    if (!work.take(count)) return false;
    for (size_t j = 0; j < count; ++j) {
      const auto& a = costs[left * count + j];
      const auto& b = costs[right * count + j];
      auto& d = costs[dst * count + j];
      // At most 32 coordinates times 127 named leaves per block.
      const auto lo = uint16_t(a.lo + b.lo + changes[j]), hi = uint16_t(a.hi + b.hi + changes[j]);
      if (!tie || lo <= d.lo) {
        natural value{};
        if (!mul(a.minima, b.minima, value)) return false;
        if (tie && lo == d.lo) {
          if (!add(value, d.minima)) return false;
        } else d.minima = value;
        d.lo = lo;
      }
      if (!tie || hi > d.hi) d.hi = hi;
      natural passing{};
      if (allowed[j] && !mul(a.passing, b.passing, passing)) return false;
      if (!tie) d.passing = passing;
      else if (!add(passing, d.passing)) return false;
    }
    out.cost = cost;
    out.count = sum;
    return true;
  }

  bool solve() noexcept {
    const auto before = work.used;
    if (!math.one(one) || !work.take(cells.size() + active.size()) ||
        !candidate.resize(active.size(), err) || !tables.resize(cells.size(), err)) return false;
    for (size_t i = 0; i < cells.size(); ++i) {
      const auto& c = cells[i];
      auto& t = tables[i];
      t.begin = profiles.size();
      if (i < input.leaves) {
        if (!tip(i)) return false;
      } else {
        if (!compatibility(c.mask)) return false;
        for (size_t j = c.begin; j < c.end; ++j) {
          const auto a = tables[splits[j].left], b = tables[splits[j].right];
          if (!work.take(1 + a.end - a.begin)) return false;
          for (size_t x = a.begin; x < a.end; ++x)
            for (size_t y = b.begin; y < b.end; ++y)
              if (!combine(x, y, t.begin, false)) return false;
        }
        const auto width = profiles.size() - t.begin;
        stored += width;
        if (width > peak) peak = width;
      }
      t.end = profiles.size();
    }
    const auto root = tables[tables.size() - 1];
    const auto ua = profiles.size();
    if (!tip(input.leaves) || !compatibility(0)) return false;
    for (size_t j = root.begin; j < root.end; ++j)
      if (!combine(j, ua, ua + 1, true)) return false;
    if (profiles.size() != ua + 2 || profiles[ua + 1].cost != upper - fixed)
      return invalid("joint block chart disagrees with certified score");
    trees = profiles[ua + 1].count;
    if (!trees.count) return invalid("empty joint tree count");
    for (size_t j = 0; j < blocks.size(); ++j) {
      auto& b = blocks[j];
      const auto& r = costs[(ua + 1) * blocks.size() + j];
      b.joint = {b.offset + r.lo, b.offset + r.hi};
      if (b.joint.lo == b.floor()) b.trees_tight = r.minima;
      b.bridge_pass = r.passing;
      int low{}, high{}, complete{};
      if (!math.compare(b.trees_tight, b.bridge_pass, low) || !math.compare(b.bridge_pass, trees, high) ||
          !math.compare(b.trees_tight, trees, complete)) return false;
      if (low > 0 || high > 0 || ((complete == 0) != (b.joint.hi == b.floor())) ||
          (b.if_tight > upper && b.trees_tight.count) || (b.if_loose > upper && complete) ||
          b.joint.lo < b.receipt.lower || b.joint.lo < b.independent.lo ||
          b.joint.hi > b.independent.hi || b.joint.lo > b.joint.hi)
        return invalid("inconsistent joint interval or support", j);
    }
    joint_work = work.used - before;
    return true;
  }

  // Charge the *maximum* of local lower bounds, then cover only edges
  // with neither endpoint already paid. A conditioned tight block forces
  // every neighbor loose. A conditioned loose one hits its incident edges.
  bool price() noexcept {
    uint64_t base{};
    if (!work.take(sites.size())) return false;
    for (const auto& s : sites)
      if (s.owner == SIZE_MAX) base += s.bounds.lo;
    for (auto& b : blocks) {
      auto floor = b.independent.lo;
      if (floor < b.receipt.lower) floor = b.receipt.lower;
      if (!b.connected() && floor == b.floor()) ++floor;
      for (size_t j = b.begin; j < b.end; ++j) {
        if (!work.take(regions.size())) return false;
        for (const auto& r : regions)
          if (cross(r.mask, bridges[j]) && floor == b.floor()) ++floor;
      }
      b.charged = floor;
    }
    if (!work.take(conflicts.size())) return false;
    for (const auto& e : conflicts) {
      auto& a = blocks[e.left];
      auto& b = blocks[e.right];
      if (a.independent.hi == a.floor() && b.charged == b.floor()) ++b.charged;
      if (b.independent.hi == b.floor() && a.charged == a.floor()) ++a.charged;
    }
    for (const auto& b : blocks) {
      if (b.charged > b.independent.hi) return invalid("inconsistent bridge payment");
      base += b.charged;
    }
    const auto price_case = [&](size_t force, bool tight, uint64_t& lower) noexcept {
      vertex_cover rest{work, conflicts};
      if (!work.take(blocks.size() + conflicts.size())) return false;
      for (size_t i = 0; i < blocks.size(); ++i)
        if (blocks[i].charged > blocks[i].floor()) rest.level[i] = 1;
      lower = base;
      if (force < blocks.size()) {
        auto& b = blocks[force];
        const auto charge = [&](size_t i) noexcept {
          if (!rest.level[i]) ++lower;
          rest.level[i] = 1;
        };
        if ((tight && rest.level[force]) || (!tight && b.independent.hi == b.floor())) {
          lower = UINT64_MAX;
          return true;
        }
        if (tight) {
          for (const auto& e : conflicts) {
            if (e.left == force) charge(e.right);
            if (e.right == force) charge(e.left);
          }
        } else charge(force);
      }
      if (!rest.search(2, 0, blocks.size())) return false;
      lower += rest.size;
      return true;
    };
    if (!price_case(blocks.size(), false, conditioned)) return false;
    if (conditioned > upper) return invalid("contradictory conditioned price");
    for (size_t i = 0; i < blocks.size(); ++i) {
      auto& b = blocks[i];
      if (!price_case(i, true, b.if_tight) || !price_case(i, false, b.if_loose)) return false;
      if (b.if_tight > upper && b.if_loose > upper) return invalid("both block labels excluded", i);
    }
    return true;
  }

  bool write(const buffer<uint64_t>& tips, const topology_bound_report& basis) noexcept {
    const auto solved = max_arity <= arity_limit;
    if (!job.artifact("/hierarchy.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("mask\tarity\n")) return false;
          for (const auto& r : regions)
            if (r.arity && (!work.take() || !mask_hex(sink, r.mask) || !number(sink, r.arity) ||
                            !sink.write("\n"))) return false;
          return sink.flush();
        }) ||
        !job.artifact("/site-ranges.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("site\tfloor\tmin\tmax\n")) return false;
          for (size_t i = 0; i < sites.size(); ++i) {
            const auto& s = sites[i];
            if (!work.take() || !write_uint(sink, i + 1) || !number(sink, s.floor) ||
                !number(sink, s.bounds.lo) || !number(sink, s.bounds.hi) || !sink.write("\n")) return false;
          }
          return sink.flush();
        }) ||
        !job.artifact("/bridges.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("block\tfirst\tsecond\tmask\n")) return false;
          for (size_t i = 0; i < bridges.size(); ++i) {
            const auto& r = index.splits[i];
            if (!work.take() || !write_uint(sink, r.block) || !number(sink, r.first) ||
                !number(sink, r.second) || !sink.write("\t") || !mask_hex(sink, bridges[i]) ||
                !sink.write("\n")) return false;
          }
          return sink.flush();
        }) ||
        !job.artifact("/range-conflicts.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("left\tright\tleft_clade_hex\tright_clade_hex\n")) return false;
          for (auto e : conflicts)
            if (!work.take() || !write_uint(sink, e.left) || !number(sink, e.right) ||
                !sink.write("\t") || !mask_hex(sink, e.x) || !sink.write("\t") ||
                !mask_hex(sink, e.y) || !sink.write("\n")) return false;
          return sink.flush();
        })) return false;

    buffer<char> digits{memory, true};
    const auto decimal = [&](byte_sink sink, natural value) noexcept {
      digits.clear();
      return math.decimal(value, digits) && sink.write("\t") && sink.write({digits.data(), digits.size()});
    };
    if (!job.artifact("/ranges.tsv", [&](byte_sink sink) noexcept {
          if (!sink.write("block\tfloor\tindependent_min\tindependent_max\tindependent\tjoint_min\tjoint_max"
                          "\ttight\ttrees_tight\tbridge_survivors\tcomponents\tconnectors\tchart_gain"
                          "\tcharge\tif_tight\tif_loose\tconditioned\tcover\tsites\n")) return false;
          const auto bound = [&](uint64_t x) noexcept {
            return x == UINT64_MAX ? sink.write("\texcluded") : number(sink, x);
          };
          for (size_t i = 0; i < blocks.size(); ++i) {
            const auto& b = blocks[i];
            const auto f = b.floor();
            const auto& r = b.receipt;
            const auto v = b.independent, t = b.joint;
            if (!work.take(1 + r.block.count) || !write_uint(sink, i) || !number(sink, f) ||
                !number(sink, v.lo) || !number(sink, v.hi) ||
                !sink.write(v.hi == f ? "\ttight" : v.lo > f ? "\tloose" : "\tunresolved")) return false;
            if (solved) {
              if (!number(sink, t.lo) || !number(sink, t.hi) ||
                  !sink.write(t.hi == f ? "\tall" : t.lo > f ? "\tnone" : "\tsome") ||
                  !decimal(sink, b.trees_tight) || !decimal(sink, b.bridge_pass)) return false;
            } else if (!sink.write("\t?\t?\tunknown\t?\t?")) return false;
            if (!number(sink, r.components) || !number(sink, r.connectors) || !number(sink, r.chart_gain) ||
                !number(sink, b.charged) || !bound(b.if_tight) || !bound(b.if_loose) ||
                !sink.write(b.if_tight > upper ? "\tloose" : b.if_loose > upper ? "\ttight" : "\tunresolved") ||
                !number(sink, cover.chosen[i])) return false;
            for (size_t k = 0; k < r.block.count; ++k)
              if (!sink.write(k ? "," : "\t") || !write_uint(sink, r.block.sites[k])) return false;
            if (!sink.write("\n")) return false;
          }
          return sink.flush();
        })) return false;

    hash_text reference{}, observation{};
    format_hash(basis.reference_sha256, reference);
    format_hash(basis.observations_sha256, observation);
    digits.clear();
    if (solved && !math.decimal(trees, digits)) return false;
    return job.artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      j.object().field("schema", "larch3.block-ranges.v1")
          .field("complete", solved)
          .field("scope", "named_rooted_binary")
          .field("scoring", "unit_free_internal_fixed_reference_ua")
          .field("status", solved ? "joint_extrema" : "arity_limit_conservative_bounds")
          .field("source_sha256", job.pin)
          .field("proof_sha256", job.proof_pin)
          .field("reference_sha256", reference)
          .field("observations_sha256", observation)
          .field("minimum_changes", upper)
          .field("leaves", input.leaves)
          .field("sites", input.sites)
          .field("slack", job.opts.slack)
          .field("repack", job.opts.repack)
          .field("forced_clades", regions.size() - tips.size() - 1)
          .field("max_arity", max_arity)
          .field("arity_limit", arity_limit)
          .field("blocks", blocks.size())
          .field("bridges", bridges.size())
          .field("conflicts", conflicts.size())
          .field("singleton_floor", singleton)
          .field("plain", projected)
          .field("connectors", connectors)
          .field("chart_gain", charts)
          .field("recorded_pairs", pairs)
          .field("multiblock", multiblock)
          .field("minimum_cover", cover.size)
          .field("cover_branches", cover.branches)
          .field("cover_lower", projected + connectors + charts + cover.size)
          .field("conditioned_lower", conditioned)
          .field("guaranteed_tight", guaranteed)
          .field("site_min", site_min)
          .field("invariant_cost", fixed)
          .field("variable", active.size())
          .field("site_joins", site_joins);
      if (solved)
        j.field("represented_trees", string_view{digits.data(), digits.size()})
            .field("joins", joins)
            .field("states", stored)
            .field("peak", peak)
            .field("joint_work", joint_work);
      return job.ranks(j, tips) && j.end().finish_line();
    });
  }
};

}  // namespace

bool run::block_ranges(topology_bound_input input, uint64_t upper, const buffer<uint64_t>& tips,
                       const topology_bound_report& basis, const buffer<forced_clade>& forced) noexcept {
  if (certificate_lower != upper)
    return fail(err, errc::unsupported, upper, "block ranges require a certified optimum");
  analysis data{*this, input, upper};
  return data.premises() && data.graph() && data.hierarchy(forced) && data.independent() &&
         data.price() && (data.max_arity > arity_limit || data.solve()) && data.write(tips, basis);
}

}  // namespace matsen::larch3::family_commands
