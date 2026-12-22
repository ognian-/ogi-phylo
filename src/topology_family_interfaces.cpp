#include "topology_family_interfaces.hpp"
#include "topology_certify_intake.hpp"
#include "topology_family_transfer_projection.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct row {
  size_t states{}, source{};
  uint64_t score{}, ways{};
  uint16_t must_count{}, must[15]{};
};

struct piece {
  size_t begin{}, count{}, view{SIZE_MAX};
  uint64_t total{}, prior{}, kept{};
};

struct slots {
  uint64_t bits[2]{};
  bool has(size_t i) const noexcept { return (bits[i / 64] >> (i % 64)) & 1; }
  void set(size_t i) noexcept { bits[i / 64] |= uint64_t{1} << (i % 64); }
  bool same(slots b) const noexcept { return bits[0] == b.bits[0] && bits[1] == b.bits[1]; }
};

struct branch {
  interface_panel& panel;
  size_t box;
  bool focus;
  const char* sign;
  const symbolic_result& t;
  const profile_report& p;
  const branch* parent{};
  priced_extension& e{panel.e};
  family_math& math{e.totals};
  regional_cache& cache{panel.cache};
  memory_budget& mem{e.memory};
  topology_bound_meter& work{e.work};
  error& err{e.err};
  const size_t words{e.width}, sites{e.input.sites}, ref{t.tips + t.regions.size()};
  buffer<piece> parts{mem, true};
  buffer<row> rows{mem, true};
  buffer<uint8_t> states{mem, true}, kept{mem, true};
  buffer<uint16_t> inside{mem, true};
  buffer<size_t> neighbors{mem, true};
  buffer<uint64_t> needed{mem, true}, banned{mem, true};
  buffer<size_t> varying{mem, true}, differences{mem, true};
  size_t wide{}, outer{}, n{}, raw{}, quotient{}, active{}, types{}, pairs{}, accepts{};
  buffer<slots> excluded{mem, true};
  buffer<uint64_t> extra{mem, true};
  natural inherited{};
  buffer<size_t> representative{mem, true};
  natural prior{}, reduced{}, upper{}, cells{}, peak{}, total{}, least{};
  uint64_t demand{}, full{};
  uint64_t outside{}, survivors{};

  bool invalid(const char* msg) noexcept { return e.invalid(box, msg); }
  template <class T>
  bool push(buffer<T>& dst, T x) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(x, err);
  }

  const uint64_t* mask(size_t i) const noexcept { return t.masks.data() + (i - t.tips) * words; }
  size_t child(size_t j) const noexcept { return t.children[t.regions[wide - t.tips].begin + j]; }
  bool subset(const uint64_t* a, const uint64_t* b) const noexcept {
    for (size_t w = 0; w < words; ++w)
      if (a[w] & ~b[w]) return false;
    return true;
  }
  bool hit(size_t id, const uint64_t* key) const noexcept {
    if (id < t.tips) return (key[id / 64] >> (id % 64)) & 1;
    return id != ref && subset(mask(id), key);
  }
  size_t pop(const uint64_t* a) const noexcept {
    size_t count{};
    for (size_t w = 0; w < words; ++w) count += __builtin_popcountll(a[w]);
    return count;
  }
  uint8_t at(size_t r, size_t s) const noexcept { return states[rows[r].states + s]; }
  bool multiply(natural& x, uint64_t v) noexcept {
    natural temp{};
    return math.literal(v, temp) && math.mul(x, temp, x);
  }
  bool same(natural x, natural y, const char* msg) noexcept {
    int c{};
    return math.compare(x, y, c) && (!c || invalid(msg));
  }

  // Materialize the joint vector once. A projected mask on one site is
  // never counted as an independently selectable response.
  bool append(regional_cache& source, size_t id, uint64_t cost, uint64_t ways) noexcept {
    if (!work.take(130 * sites) || !push(rows, row{states.size(), id, source.rows[id].score + cost, ways}))
      return false;
    const auto& node = source.nodes[source.rows[id].node];
    if (!work.take(node.count)) return false;
    auto& saved = rows[rows.size() - 1];
    saved.must_count = node.count;
    for (size_t j = 0; j < node.count; ++j) saved.must[j] = node.must[j];
    for (size_t s = 0; s < sites; ++s)
      if (!push(states, source.root_mask(id, s))) return false;
    return true;
  }
  bool terminal(size_t id) noexcept {
    parts[id] = piece{rows.size(), 1, SIZE_MAX, 1, 1, 1};
    if (!push(rows, row{states.size(), SIZE_MAX, 0, 1}) || !work.take(sites)) return false;
    for (size_t s = 0; s < sites; ++s) {
      const auto& col = e.input.columns[s];
      auto x = col.reference_mask;
      if (!work.take(col.size)) return false;
      for (size_t j = 0; j < col.size; ++j)
        if (col.deviations[j].leaf == id) x = col.deviations[j].mask;
      if (!push(states, x)) return false;
    }
    return true;
  }

  bool cut(size_t id, size_t common) noexcept {
    size_t view{}, other{};
    if (!cache.solve(e.need(), e.avoid(), mask(id), regional_mode::hierarchy, view)) return false;
    const auto v = cache.entries[view];
    if (common != SIZE_MAX &&
        !cache.solve(e.need(), e.avoid(), mask(id), regional_mode::match, other, common))
      return false;
    auto& local = parts[id];
    local = piece{rows.size(), 0, view, v.total};
    if (common != SIZE_MAX && cache.entries[other].chart != v.chart)
      return invalid("inconsistent interface charts");
    for (size_t i = 0; i < v.count; ++i) {
      if (!work.take()) return false;
      const auto& r = cache.rows[v.begin + i];
      if (common != SIZE_MAX && !cache.rows[cache.entries[other].begin + i].keep) continue;
      local.prior += r.trees;
      if (!r.keep) continue;
      if (!append(cache, v.begin + i, 0, r.trees)) return false;
      local.kept += r.trees;
      ++local.count;
    }
    return local.count || invalid("empty intersection of child interfaces");
  }

  // Maximal affordable cuts, preserving every previously filtered common
  // cut. A containing region cannot multiply a nested cut a second time.
  bool prepare() noexcept {
    if (t.regions.empty() || sites > UINT64_MAX / 512) return invalid("invalid interface dimensions");
    if (!work.take(ref + 1) || !parts.resize(ref + 1, err)) return false;
    wide = t.tips;
    for (size_t i = t.tips; i < ref; ++i)
      if (t.regions[i - t.tips].count > t.regions[wide - t.tips].count) wide = i;
    n = t.regions[wide - t.tips].count;
    if (wide + 1 == ref || n < 3) return invalid("interfaces need a proper wide junction");
    size_t matches{};
    for (auto v : panel.common) matches += cache.entries[v].total == cache.entries[v].kept;
    for (size_t i = ref; i-- > t.tips;) {
      const auto* key = mask(i);
      if (!work.take(words)) return false;
      if (subset(mask(wide), key) || pop(key) > 16) continue;
      size_t common = SIZE_MAX;
      bool use = true;
      for (size_t j = 0; j < panel.common.size(); ++j) {
        const auto& original = cache.entries[panel.common[j]];
        if (original.total == original.kept) continue;
        const auto* prior_key = panel.masks.data() + words * j;
        if (!work.take(words)) return false;
        if (subset(prior_key, key)) {
          if (subset(key, prior_key))
            common = panel.common[j];
          else
            use = false;
        }
      }
      for (size_t j = i + 1; j < ref; ++j) {
        if (!work.take(words)) return false;
        if (parts[j].count && subset(key, mask(j))) use = false;
      }
      for (size_t j = t.tips; j <= i; ++j) {
        if (!work.take(words)) return false;
        if (t.regions[j - t.tips].count > 10 && subset(mask(j), key)) use = false;
      }
      if (!use) continue;
      if (!cut(i, common)) return false;
      matches += common != SIZE_MAX;
    }
    if (matches != panel.common.size()) return invalid("missing prior interface cut");
    if (!terminal(ref) || !push(neighbors, ref)) return false;
    for (size_t i = wide + 1; i < ref; ++i) {
      if (!work.take(words)) return false;
      if (!subset(mask(wide), mask(i))) continue;
      auto [b, k] = t.regions[i - t.tips];
      for (size_t j = b; j < b + k; ++j) {
        const auto id = t.children[j];
        if (!work.take(words)) return false;
        if (id >= t.tips && subset(mask(wide), mask(id))) continue;
        if (id < t.tips && !terminal(id)) return false;
        if (!parts[id].count) return invalid("unresolved off-path interface");
        if (!push(neighbors, id)) return false;
      }
    }
    if (neighbors.size() > 16) return invalid("exterior exceeds sixteen whole children");
    if (focus)
      for (size_t i = 0; i < n; ++i) {
        const auto id = child(i);
        if (!work.take() || (id < t.tips && !terminal(id))) return false;
        if (!parts[id].count) return invalid("unresolved focus child interface");
      }
    if (e.job.opts.coarsen && !parent)
      for (size_t i = 0; i < t.tips; ++i)
        if (!parts[i].count && hit(i, mask(wide)) && !terminal(i)) return false;
    return true;
  }

  // Reroot on the stem of the wide clade. The reference becomes a real
  // terminal. A constraint containing the wide clade reverses direction.
  // Never project a crossing ban to a shorter (and stronger) ban.
  bool project(symbolic_masks list, buffer<uint64_t>& out) noexcept {
    for (size_t i = 0; i < list.count; ++i) {
      const auto* key = list.data + i * words;
      const bool flip = subset(mask(wide), key);
      if (!work.take(words * (neighbors.size() + 1))) return false;
      bool crosses{};
      for (size_t w = 0; w < words; ++w) crosses |= (key[w] & mask(wide)[w]) != 0;
      if (!flip && crosses) continue;
      uint64_t bits{};
      size_t total = flip ? pop(mask(wide)) : 0;
      for (size_t j = 1; j < neighbors.size(); ++j) {
        const auto id = neighbors[j];
        if (hit(id, key)) {
          bits |= uint64_t{1} << j;
          total += id < t.tips ? 1 : pop(mask(id));
        }
      }
      if (total != pop(key)) continue;
      if (flip) bits ^= (uint64_t{1} << neighbors.size()) - 1;
      if (__builtin_popcountll(bits) > 1 && !push(out, bits)) return false;
    }
    return true;
  }

  // Score one coherent tuple of off-path responses by the exact grammar
  // on the contracted exterior. The extra dummy leaf makes this a proper
  // cut. It never contributes to a score or an elimination.
  bool exterior(uint64_t tuple) noexcept {
    const auto k = neighbors.size();
    size_t picks[16]{};
    uint64_t ways{1}, price{};
    for (size_t i = 0; i < k; ++i) {
      const auto& unit = parts[neighbors[i]];
      const auto& r = rows[picks[i] = unit.begin + tuple % unit.count];
      tuple /= unit.count;
      if (__builtin_mul_overflow(ways, r.ways, &ways)) return invalid("exterior multiplicity overflow");
      price += r.score;
    }
    buffer<topology_bound_column> cols{mem, true};
    buffer<topology_bound_deviation> data{mem, true};
    if (!work.take(sites * (k + 1)) || !cols.resize(sites, err) || !data.resize(k * sites, err)) return false;
    for (size_t s = 0; s < sites; ++s) {
      auto* begin = data.data() + s * k;
      for (size_t i = 0; i < k; ++i) begin[i] = {i, at(picks[i], s)};
      cols[s] = {begin, k, 15};
    }
    regional_cache local{e.job, {cols.data(), sites, k + 1}};
    size_t address{};
    const auto full = (uint64_t{1} << k) - 1;
    if (!local.solve({needed.data(), needed.size()}, {banned.data(), banned.size()}, &full,
                     regional_mode::palette, address))
      return false;
    const auto v = local.entries[address];
    for (size_t j = v.begin; j < v.begin + v.count; ++j) {
      uint64_t count{};
      if (__builtin_mul_overflow(ways, local.rows[j].trees, &count) ||
          __builtin_add_overflow(outside, count, &outside))
        return invalid("exterior count overflow");
      if (!append(local, j, price, count)) return false;
    }
    return true;
  }

  // Superset of possible Fitch masks at the junction. On a two-state
  // site a sole copy cannot beat an opposing singleton. Two copies can.
  bool margins() noexcept {
    buffer<uint16_t> allowed{mem, true};
    if (!work.take(sites + ref) || !inside.resize(sites, err) || !allowed.resize(ref, err)) return false;
    for (size_t s = 0; s < sites; ++s) {
      const auto& c = e.input.columns[s];
      if (!work.take(c.size + t.tips)) return false;
      for (size_t j = 0; j < t.tips; ++j) allowed[j] = uint16_t(1u << c.reference_mask);
      for (size_t j = 0; j < c.size; ++j)
        allowed[c.deviations[j].leaf] = uint16_t(1u << c.deviations[j].mask);
      for (size_t i = t.tips; i <= wide; ++i) {
        const auto& part = parts[i];
        if (!work.take(1 + part.count)) return false;
        uint16_t d{};
        if (part.count) {
          for (size_t j = part.begin; j < part.begin + part.count; ++j) d |= uint16_t(1u << at(j, s));
        } else {
          const auto [b, k] = t.regions[i - t.tips];
          if (!work.take(2 * k + 15)) return false;
          unsigned palette{};
          for (size_t j = b; j < b + k; ++j)
            for (unsigned z = allowed[t.children[j]]; z; z &= z - 1) palette |= __builtin_ctz(z);
          if (__builtin_popcount(palette) == 2) {
            const unsigned left = palette & -palette, right = palette ^ left;
            d = uint16_t(1u << palette);  // allow a tie
            for (unsigned x = left; x; x = x == left ? right : 0) {
              size_t possible{};
              bool opposed{};
              for (size_t j = b; j < b + k; ++j) {
                const auto f = allowed[t.children[j]];
                possible += (f >> x) & 1;
                opposed |= f == (1u << (x ^ palette));
              }
              if (possible >= 2 || (possible && !opposed)) d |= uint16_t(1u << x);
            }
          } else {
            for (auto v = palette; v; v = (v - 1) & palette) d |= uint16_t(1u << v);
          }
        }
        allowed[i] = d;
      }
      inside[s] = allowed[wide];
    }
    return true;
  }

  static int penalty(unsigned x, unsigned y, unsigned z) noexcept { return int(!(x & z)) - int(!(y & z)); }

  bool identify() noexcept {
    if (!project(e.need(), needed) || !project(e.avoid(), banned)) return false;
    uint64_t tuples{1};
    for (auto id : neighbors)
      if (__builtin_mul_overflow(tuples, parts[id].count, &tuples))
        return invalid("exterior response product overflow");
    outer = rows.size();
    for (uint64_t i = 0; i < tuples; ++i)
      if (!exterior(i)) return false;
    if (!margins() || !work.take(rows.size()) || !kept.resize(rows.size(), err)) return false;
    for (size_t s = 0; s < sites; ++s) {
      if (!work.take(rows.size() - outer)) return false;
      for (size_t j = outer + 1; j < rows.size(); ++j)
        if (at(j, s) != at(outer, s)) {
          if (!push(varying, s)) return false;
          break;
        }
    }
    size_t first = outer;
    for (size_t i = outer; i < rows.size(); ++i)
      if (rows[i].score < rows[first].score) first = i;
    for (size_t i = outer; i < rows.size(); ++i) {
      auto rival = SIZE_MAX;
      int64_t gap{};
      for (size_t k = outer; k < rows.size(); ++k) {
        const auto j = k == outer ? first : (k == first ? outer : k);
        if (!work.take(1 + 15 * varying.size())) return false;
        int64_t delta = int64_t(rows[i].score) - int64_t(rows[j].score);
        if (delta + int64_t(varying.size()) <= 0) continue;
        for (auto s : varying) {
          if (at(i, s) == at(j, s)) continue;
          int low = 1;
          for (unsigned bits = inside[s]; bits; bits &= bits - 1) {
            const int v = penalty(at(i, s), at(j, s), __builtin_ctz(bits));
            if (v < low) low = v;
          }
          delta += low;
        }
        if (delta > gap) {
          gap = delta;
          rival = j;
          break;
        }
      }
      if (!gap) {
        kept[i] = 1;
        ++accepts;
        survivors += rows[i].ways;
      }
      auto dst = panel.prices;
      if (!write_uint(dst, box) || !dst.write("\t") || !dst.write(sign) || !e.number(dst, i - outer) ||
          !e.number(dst, rows[i].score) || !e.number(dst, rows[i].ways) ||
          (gap ? !e.number(dst, rival - outer) : !dst.write("\t-")) || !e.number(dst, gap) ||
          !dst.write("\n"))
        return false;
    }
    return survivors || invalid("no undominated exterior");
  }

  // Verify exact factorization before replacing a factor. The terminal
  // groups on the path side are already represented by the exterior DP.
  bool count() noexcept {
    natural initial{}, product{};
    if (!math.one(initial) || !math.one(prior) || !math.one(reduced) || !math.one(product)) return false;
    for (size_t i = t.tips; i < ref; ++i) {
      const auto& unit = parts[i];
      if (!work.take(words)) return false;
      const bool inner = subset(mask(i), mask(wide));
      if (unit.count) {
        if (!multiply(initial, unit.total) || !multiply(prior, unit.prior) || !multiply(reduced, unit.kept) ||
            (inner && !multiply(product, unit.kept)))
          return false;
        continue;
      }
      bool covered{};
      for (size_t j = i + 1; j < ref; ++j) {
        if (!work.take(words)) return false;
        if (parts[j].count && subset(mask(i), mask(j))) {
          covered = true;
          break;
        }
      }
      if (covered) continue;
      const auto f = p.rows[i - t.tips].residual;
      if (!math.mul(initial, f, initial) || !math.mul(prior, f, prior) || !math.mul(reduced, f, reduced) ||
          (inner && !math.mul(product, f, product)))
        return false;
    }
    if (!same(initial, p.residual, "whole-child count mismatch")) return false;
    upper = product;
    return multiply(product, outside) && same(product, reduced, "reroot count mismatch") &&
           multiply(upper, survivors);
  }

  // A signed child inherits all strict substitutions proved on its
  // parent, including rivals outside that signed answer. Intersect the
  // mandatory clades over every tie, never a single representative.
  bool implications() noexcept {
    buffer<uint64_t> key{mem, true};
    if (!work.take(words) || !key.resize(words, err)) return false;
    auto collect = [&](size_t a, size_t b, bool flip_side) noexcept {
      while (a < b && flip_side && !kept[a]) ++a;
      if (a == b) return invalid("no retained interface vector");
      for (size_t j = 0; j < rows[a].must_count; ++j) {
        const auto m = rows[a].must[j];
        bool shared = true;
        for (size_t i = a + 1; i < b && shared; ++i) {
          if (!work.take(16)) return false;
          if (flip_side && !kept[i]) continue;
          shared = false;
          for (size_t k = 0; k < rows[i].must_count; ++k) shared |= m == rows[i].must[k];
        }
        if (!shared) continue;
        if (!work.take(16 * words)) return false;
        for (auto& x : key) x = 0;
        if (flip_side) {
          for (size_t k = 1; k < neighbors.size(); ++k)
            if ((m >> k) & 1) {
              const auto v = neighbors[k];
              if (v < t.tips)
                key[v / 64] |= uint64_t{1} << (v % 64);
              else
                for (size_t w = 0; w < words; ++w) key[w] |= mask(v)[w];
            }
          if (m & 1)
            for (size_t w = 0; w < words; ++w) key[w] ^= mask(ref - 1)[w];
        } else {
          const auto& chart = cache.charts[cache.rows[rows[a].source].chart];
          for (size_t k = 0; k < chart.tips; ++k)
            if ((m >> k) & 1) {
              const auto v = chart.ranks[k];
              key[v / 64] |= uint64_t{1} << (v % 64);
            }
        }
        bool known{};
        for (size_t i = t.tips; i < ref; ++i) {
          if (!work.take(words)) return false;
          if (!__builtin_memcmp(key.data(), mask(i), sizeof(uint64_t) * words)) {
            known = true;
            break;
          }
        }
        if (!known && !e.append(extra, key.data())) return false;
      }
      return true;
    };
    for (const auto& unit : parts)
      if (unit.view != SIZE_MAX && !collect(unit.begin, unit.begin + unit.count, false)) return false;
    if (!collect(outer, rows.size(), true)) return false;
    inherited = upper;
    if (!parent) return true;
    const auto m = e.required.size();
    natural mass{};
    for (size_t j = 0; j < parent->extra.size(); j += words)
      if (!e.append(e.required, parent->extra.data() + j)) return false;
    if (!e.intersect(m, mass) || !e.required.resize(m, err)) return false;
    if (!mass.count) inherited = {};
    return true;
  }

  bool write_extra(byte_sink s) noexcept {
    if (!s.write("\t")) return false;
    for (size_t j = 0; j < extra.size(); j += words)
      if ((j && !s.write(",")) || !write_mask(s, extra.data() + j, words)) return false;
    return (extra.size() || s.write("-")) && s.write("\n");
  }

  bool probe() noexcept;
  bool cover() noexcept;
  bool compare() noexcept;
  bool groups() noexcept;

  bool solve() noexcept {
    if (!prepare() || !identify() || !count() || !implications() || (focus && (!compare() || !groups())))
      return false;
    if (focus && e.job.opts.witnesses && !probe()) return false;
    if (!parent && e.job.opts.coarsen && !cover()) return false;
    auto s = panel.ledger;
    return write_uint(s, box) && s.write("\t") && s.write(sign) && e.digits(s, p.residual) &&
           e.digits(s, prior) && e.digits(s, reduced) && e.digits(s, upper) &&
           e.number(s, neighbors.size()) && e.number(s, outside) && e.number(s, survivors) &&
           e.number(s, rows.size() - outer) && e.number(s, accepts) && e.number(s, n) &&
           e.digits(s, p.max_cells) && e.number(s, raw) && e.number(s, quotient) && e.number(s, active) &&
           e.number(s, types) && e.digits(s, cells) && e.number(s, full) && e.number(s, demand) &&
           e.digits(s, least) && e.digits(s, peak) && e.digits(s, total) && e.digits(s, inherited) &&
           write_extra(s);
  }
};

// Relative scores are obtained by rerooting a concrete comb on the
// tested edge. Charge only sites at which the two joint responses differ.
uint8_t merged(uint8_t a, uint8_t b) noexcept {
  return a & b ? a & b : a | b;
}

bool signed_field(byte_sink s, int64_t value) noexcept {
  return s.write(value < 0 ? "\t-" : "\t") && write_uint(s, value < 0 ? -value : value);
}

bool branch::compare() noexcept {
  if (n > 128) return invalid("too many coattached children");
  if (!work.take(outer) || !representative.resize(outer, err)) return false;
  const auto list = e.avoid();
  for (size_t j = 0; j < list.count; ++j) {
    const auto* key = list.data + j * words;
    if (!work.take(words * (1 + n))) return false;
    if (!subset(key, mask(wide))) continue;
    slots a{};
    size_t bits{};
    for (size_t i = 0; i < n; ++i) {
      const auto x = child(i);
      if (!hit(x, key)) continue;
      a.set(i);
      bits += x < t.tips ? 1 : pop(mask(x));
    }
    if (bits == pop(key) && !push(excluded, a)) return false;
  }
  for (size_t j = 0; j < n; ++j) {
    const auto& unit = parts[child(j)];
    raw += unit.count;
    for (size_t i = unit.begin; i < unit.begin + unit.count; ++i) {
      representative[i] = i;
      for (size_t k = unit.begin; k < i; ++k) {
        const auto& entry = cache.entries[unit.view];
        const auto& chart = cache.charts[entry.chart];
        const int64_t cost = int64_t(rows[k].score) - int64_t(rows[i].score);
        int64_t low = cost, high = cost;
        differences.clear();
        for (size_t c = 0; c < chart.variable; ++c) {
          if (!work.take(16)) return false;
          const size_t s = cache.columns[chart.columns + c];
          if (at(k, s) == at(i, s)) continue;
          if (!push(differences, s)) return false;
          int l = 1, h = -1;
          for (unsigned bits = cache.domains[entry.domains + c]; bits; bits &= bits - 1) {
            const int v = penalty(at(k, s), at(i, s), __builtin_ctz(bits));
            if (v < l) l = v;
            if (v > h) h = v;
          }
          low += l;
          high += h;
        }
        auto out = panel.pairs;
        if (!write_uint(out, box) || !out.write("\t") || !out.write(sign) || !e.number(out, j) ||
            !e.number(out, k - unit.begin) || !e.number(out, i - unit.begin) || !signed_field(out, low) ||
            !signed_field(out, high))
          return false;
        ++panel.tests;
        if (!low && !high) {
          ++panel.equal;
          representative[i] = representative[k];
          if (!out.write("\tequal\t-\t-\t-\t-\n")) return false;
          continue;
        }
        bool found{};
        // Use the first retained row in every other unit. Completing its
        // tie grammar by any one representative gives the same price.
        for (size_t x = 0; x < n && !found; ++x)
          for (size_t y = x + 1; y < n && !found; ++y) {
            if (x == j || y == j) continue;
            if (!work.take(n * (1 + excluded.size()))) return false;
            slots prefix{};
            prefix.set(j);
            bool valid = true;
            auto next = [&](size_t q) noexcept {
              prefix.set(q);
              for (auto v : excluded)
                if (v.same(prefix)) valid = false;
            };
            next(x);
            next(y);
            for (size_t q = 0; q < n; ++q)
              if (q != j && q != x && q != y) next(q);
            if (!valid) continue;
            for (size_t z = outer; z < rows.size(); ++z) {
              if (!work.take()) return false;
              if (!kept[z]) continue;
              int64_t delta = cost;
              for (auto s : differences) {
                if (!work.take(n + 2)) return false;
                uint8_t base = at(z, s);
                auto add = [&](size_t q) noexcept { base = merged(base, at(parts[child(q)].begin, s)); };
                for (size_t q = n; q-- > 0;)
                  if (q != j && q != x && q != y) add(q);
                add(y);
                add(x);
                delta += penalty(at(k, s), at(i, s), base);
              }
              if (delta < low || delta > high) return invalid("separation outside domain");
              if (!delta) continue;
              ++panel.separated;
              found = true;
              if (!out.write("\tseparate") || !e.number(out, x) || !e.number(out, y) ||
                  !e.number(out, z - outer) || !signed_field(out, delta) || !out.write("\n"))
                return false;
              break;
            }
          }
        if (!found && !out.write("\tunresolved\t-\t-\t-\t-\n")) return false;
      }
      quotient += representative[i] == i;
    }
  }
  return true;
}

// A site can be dropped from *placement* signatures when every binary
// resolution has the same price for each fixed tuple of actual responses.
// Preserve the offset and its dependence on the tuple in the raw rows.
bool branch::groups() noexcept {
  if (n > 120 || outer > 4096) return invalid("interface quotient dimensions exceeded");
  buffer<size_t> positions{mem, true}, options{mem, true}, colors{mem, true};
  size_t start[129]{}, colors_at[128]{}, flavors[128]{};
  uint64_t tuples{1};
  for (size_t j = 0; j < n; ++j) {
    start[j] = options.size();
    const auto& u = parts[child(j)];
    for (size_t i = u.begin; i < u.begin + u.count; ++i)
      if (representative[i] == i && !push(options, i)) return false;
    flavors[j] = options.size() - start[j];
    if (__builtin_mul_overflow(tuples, flavors[j], &tuples) || tuples > 1000000)
      return invalid("interface response panel too large");
  }
  start[n] = options.size();
  for (size_t s = 0; s < sites; ++s) {
    uint16_t choices[129]{};
    for (size_t j = 0; j < n; ++j)
      for (size_t i = start[j]; i < start[j + 1]; ++i) choices[j] |= uint16_t(1u << at(options[i], s));
    for (size_t j = outer; j < rows.size(); ++j)
      if (kept[j]) choices[n] |= uint16_t(1u << at(j, s));
    uint64_t limit = 1;
    if (!work.take(rows.size() + n)) return false;
    for (size_t j = 0; j <= n && limit <= 1024; ++j) limit *= __builtin_popcount(choices[j]);
    bool matters = limit > 1024;
    for (uint64_t x = 0; x < limit && !matters; ++x) {
      auto code = x;
      if (!work.take((n + 1) * 32)) return false;
      unsigned counts[16]{}, letters{};
      uint8_t selected[129]{};
      for (size_t j = 0; j <= n; ++j) {
        const auto count = __builtin_popcount(choices[j]);
        unsigned bits = choices[j];
        for (auto off = code % count; off; --off) bits &= bits - 1;
        code /= count;
        const auto v = selected[j] = uint8_t(__builtin_ctz(bits));
        ++counts[v];
        letters |= v;
      }
      // A star extends to every refinement. A palette meeting all
      // incoming Fitch minima gives a lower bound of its size minus one.
      size_t lower = 4, upper_star = n + 1;
      for (unsigned palette = 1; palette < 16; ++palette) {
        size_t misses{};
        for (unsigned v = 1; v < 16; ++v)
          if (!(palette & v)) misses += counts[v];
        const size_t k = __builtin_popcount(palette);
        if (!misses && k - 1 < lower) lower = k - 1;
        if (k == 1 && misses < upper_star) upper_star = misses;
      }
      matters = lower != upper_star;
      // Two opposite pure children require their cherry for a one-step
      // explanation. Its explicit ban forces the star price of two.
      const unsigned majority = selected[n], minor = letters ^ majority;
      if (matters && __builtin_popcount(letters) == 2 && __builtin_popcount(majority) == 1 &&
          counts[minor] == 2 && counts[majority] == n - 1) {
        slots cherry{};
        for (size_t j = 0; j < n; ++j)
          if (selected[j] == minor) cherry.set(j);
        if (!work.take(excluded.size())) return false;
        for (auto ban : excluded)
          if (ban.same(cherry)) matters = false;
      }
    }
    if (matters && !push(positions, s)) return false;
  }
  active = positions.size();
  if (!work.take(outer) || !colors.resize(outer, err)) return false;
  size_t palette{};
  for (size_t j = 0; j < n; ++j) {
    for (size_t a = start[j]; a < start[j + 1]; ++a) {
      const auto i = options[a];
      colors[i] = SIZE_MAX;
      for (size_t h = 0; h < j && colors[i] == SIZE_MAX; ++h) {
        if (!work.take(1 + excluded.size())) return false;
        bool legal = true;
        for (auto ban : excluded)
          if (ban.has(h) != ban.has(j)) legal = false;
        if (!legal) continue;
        for (size_t b = start[h]; b < start[h + 1]; ++b) {
          if (!work.take(1 + active)) return false;
          const auto k = options[b];
          bool equal = true;
          for (auto s : positions)
            if (at(i, s) != at(k, s)) {
              equal = false;
              break;
            }
          if (equal) {
            colors[i] = colors[k];
            break;
          }
        }
      }
      if (colors[i] == SIZE_MAX) colors[i] = palette++;
    }
    // A multiple response is still a distinct slot until conditioned.
    colors_at[j] = flavors[j] == 1 ? colors[options[start[j]]] : palette++;
  }
  buffer<size_t> counts{mem, true};
  if (!work.take(palette) || !counts.resize(palette, err)) return false;
  for (size_t i = 0; i < n; ++i) ++counts[colors_at[i]];
  if (!math.one(cells)) return false;
  for (auto v : counts)
    if (v) {
      ++types;
      if (!multiply(cells, v + 1)) return false;
    }
  // Estimate the cost of splitting all price-distinct whole children.
  // Produce the maximum and sum, as well as a genuinely lazy variant
  // splitting only children with a possible exchange partner.
  bool useful[128]{};
  demand = 1;
  for (size_t j = 0; j < n; ++j) {
    if (flavors[j] == 1) continue;
    for (size_t h = 0; h < n; ++h) {
      if (h == j) continue;
      if (!work.take(flavors[j] * flavors[h])) return false;
      for (size_t a = start[j]; a < start[j + 1]; ++a)
        for (size_t b = start[h]; b < start[h + 1]; ++b)
          useful[j] |= colors[options[a]] == colors[options[b]];
    }
    if (useful[j]) demand *= flavors[j];
  }
  __uint128_t biggest{}, smallest{};
  natural sum{};
  for (uint64_t i = 0; i < demand; ++i) {
    if (!work.take(2 * palette + n)) return false;
    for (auto& x : counts) x = 0;
    uint64_t code = i;
    for (size_t j = 0; j < n; ++j) {
      auto col = colors_at[j];
      if (useful[j]) {
        col = colors[options[start[j] + code % flavors[j]]];
        code /= flavors[j];
      }
      ++counts[col];
    }
    __uint128_t size = 1;
    for (auto x : counts)
      if (x) size *= x + 1;
    natural chart{};
    if (!math.one(chart)) return false;
    for (auto x : counts)
      if (x && !multiply(chart, 1 + x)) return false;
    if (!math.add(sum, chart, sum)) return false;
    if (!biggest || size > biggest) {
      biggest = size;
      peak = chart;
    }
    if (!smallest || size < smallest) {
      smallest = size;
      least = chart;
    }
  }
  full = tuples;
  total = sum;
  return true;
}

#include "topology_family_interface_witnesses.hpp"
#include "topology_family_interface_cover.hpp"

}  // namespace

bool interface_panel::add(symbolic_masks hierarchy, const uint64_t* cut) noexcept {
  size_t id{};
  return cache.solve(hierarchy, {}, cut, regional_mode::hierarchy, id) && e.append(masks, cut) &&
         e.work.take(common.size() + 1) && common.push(id, e.err);
}

bool interface_panel::analyze(size_t box, bool focus, const question_set& menu, const symbolic_result& tree,
                              const profile_report& p, natural bound) noexcept {
  if (!focus || !job.opts.witnesses) return analyze_impl(box, focus, menu, tree, p, bound);
  if (witnesses.branches) return e.invalid(box, "pick one box for shared witnesses");
  auto& v = witnesses;
  return job.artifact("/witness-baselines.tsv", [&](byte_sink baselines) noexcept {
    v.baselines = baselines;
    return baselines.write("box\tbranch\tbaseline\tarity\texterior\tscore\tcontexts\tscores\n") &&
        job.artifact("/witness-scores.tsv", [&](byte_sink scores) noexcept {
          v.scores = scores;
          return scores.write("box\tbranch\tbaseline\tslot\trow\tscore\n") &&
              job.artifact("/witness-moments.tsv", [&](byte_sink moments) noexcept {
                v.moments = moments;
                return moments.write(
                    "box\tbranch\tdomain\tslot\tfirst\tsecond\tsigned\tsquare\tfirst_contexts\t"
                    "loss_to_second\tsquare_to_second\tsecond_contexts\tloss_to_first\tsquare_to_first\n") &&
                    job.artifact("/witness-exteriors.tsv", [&](byte_sink exteriors) noexcept {
                      v.exteriors = exteriors;
                      return exteriors.write(
                          "domain\texterior\trequired\tbanned\tarity\tcells\tstates\tpeak\tjoins\tlinks\t"
                          "contexts\tscore\tcount\n") &&
                          analyze_impl(box, focus, menu, tree, p, bound);
                    });
              });
        });
  }) && job.artifact("/witnesses.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    return j.object()
        .field("schema", "larch3.witnesses.v1")
        .field("source_sha256", job.pin)
        .field("premise_sha256", job.opts.extend)
        .field("ceiling", e.ceiling)
        .field("box", box)
        .field("branches", v.branches)
        .field("tests", v.tests)
        .field("equal", v.equal)
        .field("separated", v.separated)
        .field("cancellations", v.cancellations)
        .field("retained", v.retained)
        .field("charts", v.charts)
        .end()
        .finish_line();
  });
}

bool interface_panel::analyze_impl(size_t box, bool focus, const question_set& menu,
                                   const symbolic_result& tree, const profile_report& p,
                                   natural bound) noexcept {
  if (!boxes &&
      (!ledger.write(
           "box\tbranch\tcandidates\tprior\tchildren\tupper\tfringe\texterior\tretained\tvectors\twinners\tarity\tcells\traw\tfunctions\tactive\ttypes\tquotient_cells\ttuples\tdemand\tmin_cells\tpeak_cells\tsum_cells\tinherited\tforced\n") ||
       !prices.write("box\tbranch\tvector\tscore\tways\trival\tgap\n") ||
       !pairs.write("box\tbranch\tslot\tfirst\tsecond\tmin\tmax\tstatus\tx\ty\texterior\tdelta\n")))
    return false;
  branch base{*this, box, focus, "root", tree, p};
  if (!base.solve() || !base.same(bound, base.prior, "prior upper mismatch") ||
      !e.totals.add(prior, bound, prior) || !e.totals.add(upper, base.upper, upper))
    return false;
  ++boxes;
  if (!focus) return e.totals.add(split, base.upper, split);
  ++focused;
  buffer<size_t> open{job.memory};
  for (const auto& q : menu.rows) {
    const auto* key = menu.masks.data() + q.begin;
    const auto k = e.required.size();
    natural mass{};
    int c{};
    if (!e.child(key, true, [&]() noexcept { return e.intersect(k, mass); }) ||
        !e.totals.compare(mass, p.residual, c))
      return false;
    if (mass.count && c < 0 && !open.push(q.begin, e.err)) return false;
  }
  if (open.size() > 5) return e.invalid(box, "more than five open interface questions");
  natural covered{}, sum{};
  for (size_t flags = 0; flags < (size_t{1} << open.size()); ++flags) {
    const auto n = e.required.size(), m = e.forbidden.size();
    char sign[6]{};
    for (size_t j = 0; j < open.size(); ++j) {
      const bool yes = (flags >> j) & 1;
      sign[j] = yes ? '+' : '-';
      if (!e.append(yes ? e.required : e.forbidden, menu.masks.data() + open[j])) return false;
    }
    natural part{};
    if (!e.intersect(n, part)) return false;
    if (part.count) {
      symbolic_result t{job.memory};
      profile_report profile{job.memory};
      const auto need = e.need();
      if (!symbolic(e.input.leaves, &need, 1, {}, e.totals, e.memory, e.work, t, e.err) ||
          !profile_hierarchy(e.input, t, e.avoid(), e.totals, e.memory, e.work, profile, e.err))
        return false;
      branch b{*this, box, true, open.empty() ? "fixed" : sign, t, profile, &base};
      if (!b.same(part, profile.residual, "answer count mismatch") || !b.solve() ||
          !e.totals.add(covered, part, covered) || !e.totals.add(sum, b.inherited, sum))
        return false;
    }
    if (!e.required.resize(n, e.err) || !e.forbidden.resize(m, e.err)) return false;
  }
  int cmp{};
  return base.same(covered, p.residual, "incomplete signed interface partition") &&
         e.totals.compare(sum, base.upper, cmp) && e.totals.add(split, cmp < 0 ? sum : base.upper, split);
}

bool interface_panel::report(byte_sink sink) noexcept {
  buffer<char> a{job.memory}, b{job.memory}, c{job.memory};
  if (!focused) return e.invalid(0, "no surviving focus for interfaces");
  if (job.opts.thresholds) {
    auto digits = [&](byte_sink s, natural v) noexcept {
      buffer<char> d{job.memory, true};
      return threshold_math.decimal(v, d) && s.write("\t") && s.write({d.data(), d.size()});
    };
    if (job.opts.single_credit) {
      const char* arms[]{"native","sites","absent","once"};
      if (!job.artifact("/single-credit-cover.tsv", [&](byte_sink s) noexcept {
            if (singles.size() != boxes ||
                !s.write("box\tA20\tsites\tabsent\tonce\tupper\twork\tjoins\n")) return false;
            for (const auto& r : singles)
              if (!write_uint(s,r.box) || !digits(s,r.prior) || !digits(s,r.arms[1]) ||
                  !digits(s,r.arms[2]) || !digits(s,r.arms[3]) || !digits(s,r.upper) ||
                  !e.number(s,r.work) || !e.number(s,r.joins) || !s.write("\n")) return false;
            return true;
          }) || !job.artifact("/single-credit-paths.tsv", [&](byte_sink s) noexcept {
            if (!s.write("arm\tbox\tprefix\tstage\ttarget\ttail\tone\ttwo\tthree\n")) return false;
            for (const auto& item : single_paths) {
              const auto& r = item.row;
              if (!s.write(arms[item.arm]) || !e.number(s,r.box) || !e.number(s,r.prefix) ||
                  !e.number(s,r.stage) || !e.number(s,r.target)) return false;
              for (auto v : r.count) if (!digits(s,v)) return false;
              if (!s.write("\n")) return false;
            }
            return true;
          }) || !job.artifact("/single-credit-policies.tsv", [&](byte_sink s) noexcept {
            if (!s.write("arm\tbox\torder\thigh_thresholds\tupper\tpeak_sites\twork\tjoins\n")) return false;
            for (const auto& item : policies) {
              const auto& r = item.row;
              if (!s.write(arms[item.arm]) || !e.number(s,r.box) || !e.number(s,r.order) ||
                  !e.number(s,r.thresholds) || !digits(s,r.upper) || !e.number(s,item.peak) ||
                  !e.number(s,item.work) || !e.number(s,item.joins) || !s.write("\n")) return false;
            }
            return true;
          }) || !job.artifact("/single-credit-junctions.tsv", [&](byte_sink s) noexcept {
            if (!s.write("box\tjunction\tslots\tpivot\tfeasible\tevents\trepeated\tshared\tmass\n")) return false;
            for (const auto& r : pivots)
              if (!write_uint(s,r.box) || !e.number(s,r.id) || !e.number(s,r.slots) || !e.number(s,r.pivot) ||
                  !e.number(s,r.feasible) || !e.number(s,r.events) || !e.number(s,r.repeat) ||
                  !e.number(s,r.shared) || !e.number(s,r.mass) || !s.write("\n")) return false;
            return true;
          })) return false;
    }
    if (!job.artifact("/thresholds-cover.tsv", [&](byte_sink s) noexcept {
          if (threshold_bounds.size() != boxes ||
              !s.write("box\tA19\tlow\tfixed\tupper\twork\tjoins\n")) return false;
          for (const auto& r : threshold_bounds)
            if (!write_uint(s,r.box) || !digits(s,r.prior) || !digits(s,r.low) || !digits(s,r.fixed) ||
                !digits(s,r.upper) || !e.number(s,r.work) || !e.number(s,r.joins) || !s.write("\n")) return false;
          return true;
        }) || !job.artifact("/thresholds-low.tsv", [&](byte_sink s) noexcept {
          if (!s.write("box\tstage\tsite\tscore\ttarget\tmaximum\tforced\tfirm\tcuts\tdebit\tprevious\tupper\n"))
            return false;
          for (const auto& item : lows) {
            const auto& r = item.row;
            if (!write_uint(s,r.box) || !e.number(s,r.stage) || !e.number(s,r.site) || !e.number(s,item.score) ||
                !e.number(s,r.target) || !e.number(s,r.maximum) || !e.number(s,r.forced) ||
                !e.number(s,r.firm) || !e.number(s,r.cuts) || !e.number(s,r.debit) ||
                !digits(s,item.previous) || !digits(s,item.upper) || !s.write("\n")) return false;
          }
          return true;
        }) || !job.artifact("/thresholds-paths.tsv", [&](byte_sink s) noexcept {
          if (!s.write("box\tprefix\tstage\ttarget\ttail\tone\ttwo\tthree\n")) return false;
          for (const auto& r : paths) {
            if (!write_uint(s,r.box) || !e.number(s,r.prefix) || !e.number(s,r.stage) ||
                !e.number(s,r.target)) return false;
            for (auto v : r.count) if (!digits(s,v)) return false;
            if (!s.write("\n")) return false;
          }
          return true;
        }) || !job.artifact("/thresholds-schedules.tsv", [&](byte_sink s) noexcept {
          if (!s.write("box\treorder\torder\thigh_thresholds\tupper\n")) return false;
          for (const auto& r : schedules)
            if (!write_uint(s,r.box) || !e.number(s,r.reorder) || !e.number(s,r.order) ||
                !e.number(s,r.thresholds) || !digits(s,r.upper) || !s.write("\n")) return false;
          return true;
        })) return false;
  }
  if (job.opts.compatible) {
    if (!job.artifact("/compatible-cover.tsv", [&](byte_sink s) noexcept {
          if (compatibility.size() != boxes ||
              !s.write("box\tA18\tcompatible\tprojected\tupper\twork\n")) return false;
          for (const auto& r : compatibility)
            if (!write_uint(s, r.box) || !e.digits(s, r.prior) || !e.digits(s, r.compatible) ||
                !e.digits(s, r.projected) || !e.digits(s, r.upper) || !e.number(s, r.work) ||
                !s.write("\n")) return false;
          return true;
        }) || !job.artifact("/compatible-stages.tsv", [&](byte_sink s) noexcept {
          if (!s.write("box\tstage\tsite\ttarget\tmaximum\tforced\tfirm\tcuts\tdebit\tbudget\tgraph\t"
                       "impossible\texact\tjoins\tcover\tupper\n")) return false;
          for (const auto& r : stages)
            if (!write_uint(s, r.box) || !e.number(s, r.stage) || !e.number(s, r.site) ||
                !e.number(s, r.target) || !e.number(s, r.maximum) || !e.number(s, r.forced) ||
                !e.number(s, r.firm) || !e.number(s, r.cuts) || !e.number(s, r.debit) ||
                !e.number(s, r.budget) || !e.number(s, r.graph) || !e.number(s, r.impossible) ||
                !e.number(s, r.exact) || !e.number(s, r.joins) || !e.digits(s, r.cover) ||
                !e.digits(s, r.upper) || !s.write("\n")) return false;
          return true;
        }) || !job.artifact("/compatible-search.tsv", [&](byte_sink s) noexcept {
          if (!s.write("box\tstage\tcut\tweight\tomitted\tincluded\n")) return false;
          for (const auto& r : removals) {
            const uint64_t bits[]{uint64_t(r.cut), uint64_t(r.cut >> 64)};
            if (!write_uint(s, r.box) || !e.number(s, r.stage) || !s.write("\t") ||
                !write_mask(s, bits, 2) || !e.number(s, r.weight) || !e.number(s, r.omitted) ||
                !e.number(s, r.included) || !s.write("\n")) return false;
          }
          return true;
        })) return false;
  }
  if (job.opts.spectrum) {
    const char* arms[]{"pilot", "exact", "adaptive", "conditional"};
    if (!job.artifact("/spectrum-cover.tsv", [&](byte_sink s) noexcept {
          if (bounds.size() != 4 * boxes ||
              !s.write("box\tarm\tprior\tpaid\tlow_limit\traised_target\thigh_limit\tcombined\n"))
            return false;
          for (const auto& r : bounds)
            if (!write_uint(s, r.box) || !s.write("\t") || !s.write(arms[r.arm]) || !e.digits(s, r.prior) ||
                !e.number(s, r.paid) || !e.digits(s, r.low) || !e.number(s, r.threshold) ||
                !e.digits(s, r.high) || !e.digits(s, r.upper) || !s.write("\n"))
              return false;
          return true;
        }) || !job.artifact("/spectrum-sites.tsv", [&](byte_sink s) noexcept {
          auto put = [&](const __uint128_t m) noexcept {
            const uint64_t bits[]{uint64_t(m), uint64_t(m >> 64)};
            return s.write("\t") && write_mask(s, bits, 2);
          };
          if (!s.write("box\tarm\tsite\tcolor\towner\tanchors_left\tanchors_right\tsplit_a\tsplit_b\tlimit\tfirst_low_limit\tstage\n"))
            return false;
          for (const auto& r : anchors)
            if (!write_uint(s, r.box) || !s.write("\t") || !s.write(arms[r.arm]) || !e.number(s, r.site) ||
                !e.number(s, r.color) || !put(r.owner) || !e.number(s, r.a) || !e.number(s, r.b) ||
                !put(r.first) || !put(r.second) || !e.number(s, r.limit) || !e.digits(s, r.mass) || !e.number(s, r.stage) ||
                !s.write("\n"))
              return false;
          return true;
        }))
      return false;
  }
  if (job.opts.coarsen && !job.artifact("/coarsen-cover.tsv", [&](byte_sink s) noexcept {
        if (covers.size() != boxes || !s.write(
              "box\tterminals\tjunctions\texteriors\tbase\tforced\tsites\tevents\ttarget\tprior\testimate\tupper\n"))
          return false;
        for (const auto& r : covers)
          if (!write_uint(s, r.box) || !e.number(s, r.terminals) || !e.number(s, r.junctions) ||
              !e.number(s, r.exteriors) || !e.number(s, r.base) || !e.number(s, r.forced) ||
              !e.number(s, r.sites) || !e.number(s, r.events) || !e.number(s, r.target) ||
              !e.digits(s, r.prior) || !e.digits(s, r.estimate) || !e.digits(s, r.upper) || !s.write("\n"))
            return false;
        return true;
      }))
    return false;
  if (!e.totals.decimal(prior, a) || !e.totals.decimal(upper, b) || !e.totals.decimal(split, c)) return false;
  json_writer j{sink};
  return j.object()
      .field("schema", "larch3.interfaces.v1")
      .field("source_sha256", job.pin)
      .field("premise_sha256", job.opts.extend)
      .field("ceiling", e.ceiling)
      .field("boxes", boxes)
      .field("focus", focused)
      .field("tests", tests)
      .field("equal", equal)
      .field("separated", separated)
      .field("unresolved", tests - equal - separated)
      .field("prior", string_view{a.data(), a.size()})
      .field("upper", string_view{b.data(), b.size()})
      .field("split_upper", string_view{c.data(), c.size()})
      .end()
      .finish_line();
}

}  // namespace matsen::larch3::family_commands
