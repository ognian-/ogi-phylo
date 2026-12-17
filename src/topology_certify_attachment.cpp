#include "topology_certify_attachment.hpp"
#include "topology_certify_network_catalog.hpp"

namespace matsen {
namespace {

using topology_network_detail::hamming;
constexpr unsigned groups = 8, saturation = topology_network_arity + 1;
constexpr uint64_t bits = 0x5555555555555555ULL;

uint64_t differing(uint64_t a, uint64_t b) noexcept {
  const auto x = a ^ b;
  return (x | (x >> 1)) & bits;
}

// On the quartet a,b,c,d, count sites supporting ab|cd.
unsigned split_sites(uint64_t a, uint64_t b, uint64_t c, uint64_t d) noexcept {
  return unsigned(__builtin_popcountll(~differing(a,b) & ~differing(c,d) & differing(a,c)));
}

struct member {
  uint16_t component{}, index{};
};

struct attachment_chart {
  const uint64_t* rows;
  member* members;
  topology_bound_meter& work;
  topology_attachment_result& report;
  size_t limit;
  size_t first[groups + 1]{};
  unsigned distance[groups][groups]{}, cost[1U << groups]{};
  unsigned order[groups]{}, arity{};
  uint64_t placed[groups]{};

  // Flood the observed unit graph without trusting supplied component
  // numbers. The scratch buffer stores both labels and a queue of row IDs.
  bool census(size_t count) noexcept {
    size_t tail{};
    for (size_t seed = 0; seed < count; ++seed) {
      if (!work.take()) return false;
      if (members[seed].component) continue;
      const auto label = ++report.components;
      size_t head = tail;
      members[tail++].index = uint16_t(seed);
      members[seed].component = uint16_t(label);
      while (head < tail) {
        if (!work.take(count + 1)) return false;
        const auto row = rows[members[head++].index];
        for (size_t j = 0; j < count; ++j) {
          if (members[j].component || hamming(row, rows[j]) != 1) continue;
          members[j].component = uint16_t(label);
          members[tail++].index = uint16_t(j);
        }
      }
      if (label <= groups) first[label] = tail;
    }
    return true;
  }

  bool prepare() noexcept {
    for (unsigned i = 0; i < report.components; ++i) {
      if (!work.take(members_count() + 1)) return false;
      // Preserve packed order within each component for reproducible caps.
      auto offset = first[i];
      for (size_t j = 0; j < members_count(); ++j)
        if (members[j].component == i+1) members[offset++].index = uint16_t(j);
      for (unsigned j = 0; j < i; ++j) {
        unsigned best = 33;
        for (auto u = first[i]; u < first[i+1]; ++u) {
          if (!work.take(first[j+1] - first[j] + 1)) return false;
          for (auto v = first[j]; v < first[j+1]; ++v) {
            const auto d = hamming(rows[members[u].index], rows[members[v].index]);
            if (d < best) best = d;
          }
        }
        distance[i][j] = distance[j][i] = best;
      }
    }
    return true;
  }

  size_t members_count() const noexcept { return first[report.components]; }
  size_t extent(unsigned i) const noexcept { return first[i+1] - first[i]; }

  // With exactly one edge incident to each component, the concrete
  // attachment words and h hidden words form a tree with arity+h-1
  // edges. Each site pays states-1. A convex character restricts to a
  // convex character on every quartet, so at most one class of 2+2
  // splits can all meet that site floor. Use just the largest penalty.
  bool leaf_case(unsigned& best) noexcept {
    if (!work.take(arity * arity)) return false;
    unsigned length{}, excess{};
    for (unsigned i = 1; i < arity; ++i) {
      auto novel = bits;
      for (unsigned j = 0; j < i; ++j) novel &= differing(placed[i], placed[j]);
      length += unsigned(__builtin_popcountll(novel));
    }
    for (unsigned i = 3; i < arity; ++i)
      for (unsigned j = 2; j < i; ++j)
        for (unsigned k = 1; k < j; ++k)
          for (unsigned l = 0; l < k; ++l) {
            if (!work.take(3)) return false;
            const auto a = placed[i], b = placed[j], c = placed[k], d = placed[l];
            const unsigned ab = split_sites(a,b,c,d), ac = split_sites(a,c,b,d), ad = split_sites(a,d,b,c);
            auto most = ab > ac ? ab : ac;
            if (ad > most) most = ad;
            const auto penalty = ab + ac + ad - most;
            if (penalty > excess) excess = penalty;
          }
    const unsigned hidden = length + excess >= arity ? length + excess + 1 - arity : 1;
    if (hidden < best) best = hidden;
    return true;
  }

  // Seeking h < best. Between two attachment leaves the path contains
  // hidden vertices only, so their distance cannot exceed best.
  bool choose(unsigned depth, unsigned& best) noexcept {
    if (depth == arity) return leaf_case(best);
    if (depth >= groups) {
      report.capped = true;
      best = 1;
      return true;
    }
    const auto group = order[depth];
    for (auto t = first[group]; t < first[group+1] && best > 1; ++t) {
      if (!work.take(1 + depth)) return false;
      if (report.visits == limit) {
        report.capped = true;
        best = 1; // Distinct components need at least one hidden word.
        return true;
      }
      ++report.visits;
      const auto row = rows[members[t].index];
      unsigned j{};
      while (j < depth && hamming(row, placed[j]) <= best) ++j;
      if (j != depth) continue;
      placed[depth] = row;
      if (!choose(depth + 1, best)) return false;
    }
    return true;
  }

  bool attachments(unsigned& best) noexcept {
    if (!work.take(arity * arity + 1)) return false;
    for (unsigned i = 0; i < arity; ++i) {
      auto id = order[i];
      for (unsigned j = 0; j < i; ++j)
        if (distance[id][order[j]] > best) return true;
      auto pos = i;
      while (pos && extent(order[pos-1]) > extent(id)) {
        order[pos] = order[pos-1];
        --pos;
      }
      order[pos] = id;
    }
    return choose(0, best);
  }

  // Contract a forest spanning each observed component in a unit tree.
  // Either a component is an articulation (split there, hiding disjoint
  // sets of words in each part), or all the components are leaves.
  bool solve() noexcept {
    const auto full = (1U << report.components) - 1;
    for (unsigned mask = 1; mask <= full; ++mask) {
      if (!work.take(groups + 1)) return false;
      arity = 0;
      for (auto t = mask; t; t &= t-1) order[arity++] = unsigned(__builtin_ctz(t));
      if (arity == 1) continue;
      auto best = saturation;
      if (arity == 2) {
        const auto d = distance[order[0]][order[1]] - 1;
        if (d < best) best = d;
      } else {
        for (auto t = mask; t; t &= t-1) {
          const auto pivot = t & (0U - t), rest = mask ^ pivot;
          if (!work.take(1U << (arity-1))) return false;
          for (auto a = (rest - 1) & rest; a; a = (a - 1) & rest) {
            if (a > (rest ^ a)) continue;
            const auto joined = cost[pivot | a] + cost[mask ^ a];
            if (joined < best) best = joined;
          }
        }
        if (!attachments(best)) return false;
      }
      cost[mask] = best;
    }
    report.lower += cost[full];
    return true;
  }
};

} // namespace

bool topology_attachment_floor(const uint64_t* rows, size_t count, size_t width,
                               memory_budget& memory, topology_bound_meter& work,
                               topology_attachment_result& out, error& err, size_t visits) noexcept {
  out = {};
  if (!count || !rows || !width || width > 32)
    return fail(err, errc::invalid_graph, count, "invalid terminal attachment extent");
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    if ((i && rows[i] <= rows[i-1]) || (width < 32 && (rows[i] >> (2 * width))))
      return fail(err, errc::invalid_graph, i, "invalid packed terminal attachment word");
  }
  topology_attachment_result result{};
  result.lower = count - 1;
  if (count > 512) {
    result.capped = true;
  } else {
    buffer<member> members{memory, true};
    if (!work.take(count + (1U << groups)) || !members.resize(count, err)) return false;
    attachment_chart chart{rows, members.data(), work, result, visits};
    if (!chart.census(count)) return false;
    if (result.components > groups) result.capped = true;
    else if (!chart.prepare() || !chart.solve()) return false;
  }
  out = result;
  return true;
}

} // namespace matsen
