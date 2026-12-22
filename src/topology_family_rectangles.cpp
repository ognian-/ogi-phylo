#include "topology_family_commands.hpp"
#include "topology_family_sample.hpp"
#include "topology_certify_intake.hpp"

#include <errno.h>

namespace matsen::larch3::family_commands {
namespace {

using id = uint32_t;
using word = uint64_t;
constexpr word low = UINT64_MAX / 15;

// State numbers in the files start at zero. Links in the per-state
// incidence lists and hash indices start at one, with zero meaning absent.
struct response {
  size_t start{};
  word cost{};
  id first{}, input[2]{}, member[2]{}, split{};
  natural inside{}, outside{};
  decimal_range support{};
};
struct edge {
  id x[2], next[2];
  bool visited;
};
struct rectangle {
  word hash;
  id key, degree, count, next;
};
struct plan {
  word entries{};
  id head{}, count{};
};
struct split {
  id left{};
  plan options[2]{};
};
struct sum {
  word hash{};
  size_t offset{};
  id length{}, next{};
  natural inside{}, outside{};
};
struct view {
  const id* ids;
  size_t count;
};
struct counters {
  word rules{}, splits{}, rectangles{}, members{}, transposed{}, checked{}, support{}, copies{};
  word counts[2]{}, entries[2]{};
  word inside_work{}, outside_work{}, emit_work{};
};

word mix(word x) noexcept {
  x ^= x >> 32;
  x *= 0xd6e8feb86659fd93ULL;
  x ^= x >> 32;
  x *= 0xd6e8feb86659fd93ULL;
  return x ^ (x >> 32);
}

struct split_delta {
  size_t start{}, end{};
  word total{}, previous{}, matched{};
  bool reuse{};
};
struct intersection_value {
  natural value{};
  bool ready{};
};
struct choice {
  id a{}, b{};
  bool descend_left{}, descend_right{};
};
struct change {
  id prior{};  // 1-based old ID
  bool all_before{}, all_after{};
  natural common{};
  choice agree{}, gain{}, loss{};
};
enum class want : uint8_t { skip, any, retained, exclusive };
struct request {
  want kind{};
  id a{}, b{};
  word serial{};
};

struct compiler {
  run& job;
  error& err{job.err};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  family_math primary{memory, work, job.opts.max_limbs, 0, err};
  family_math secondary{memory, work, job.opts.max_limbs, 0, err};
  family_math* math{&primary};
  buffer<word> tips{memory, true}, leaves{memory, true}, masks{memory, true}, profiles{memory, true};
  buffer<response> states{memory, true};
  buffer<char> digits{memory, true}, total_digits{memory, true}, supports{memory, true};
  buffer<id> data{memory, true}, pairs{memory, true}, groups{memory, true};
  buffer<edge> incoming{memory, true};
  buffer<rectangle> blocks{memory, true};
  buffer<split> partitions{memory, true};
  buffer<sum> sums{memory, true};
  buffer<id> index{memory, true}, members{memory, true}, heads{memory, true};
  buffer<word> seen{memory, true};
  word stamp{};
  hash_text basis{}, reference{}, grammar{};
  size_t n{}, words{}, width{}, active{}, roots{}, terminals{}, input_bytes{};
  word score{};
  natural total{};
  counters stats{};

  // Optional update. The two compilers share one meter and memory budget.
  compiler* old{};
  buffer<change> changed{memory, true};
  buffer<id> forward{memory, true}, forward_span{memory, true}, remapped{memory, true};
  buffer<split_delta> deltas{memory, true};
  buffer<intersection_value> intersections{memory, true};
  word intersection_saved{}, intersection_products{}, intersection_direct{}, intersection_factors{};
  buffer<uint8_t> referenced{memory, true};
  buffer<char> retained{memory, true}, gained{memory, true}, lost{memory, true};
  word base_work{}, update_work{}, mapped{}, reused{}, imported{}, reused_pairs{}, reused_products{};
  word matched_pairs{}, mixed_rows{}, reused_splits{};
  id base_cursor{};
  hash_text witness_pin{}, gain_pin{}, loss_pin{};

  bool invalid(const char* why) noexcept { return fail(err, errc::invalid_graph, 0, why); }
  template<class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }
  template<class T>
  bool resize(buffer<T>& values, size_t count) noexcept {
    return work.take(count) && values.resize(count, err);
  }
  word* mask(size_t i) noexcept { return masks.data() + i * words; }
  word* profile(size_t i) noexcept { return profiles.data() + i * width; }
  word* tip(size_t i) noexcept { return leaves.data() + i * width; }

  // Reconstruct packed Fitch responses directly from the named source.
  // Padded lanes are constant A. Row n represents the fixed reference.
  bool prepare() noexcept {
    buffer<topology_bound_column> columns{memory, true};
    buffer<topology_bound_deviation> entries{memory, true};
    topology_bound_report report{};
    word deviations{};
    if (!topology_intake::collect_leaves(job.source, true, tips, work, err) ||
        !topology_intake::check_routes(job.source, memory, work, nullptr, nullptr, err) ||
        !topology_intake::census(job.source, tips, columns, deviations, memory, work, report, err) ||
        !topology_intake::gather_columns(job.source, tips, columns, deviations, memory, entries, work, err))
      return false;
    format_hash(report.observations_sha256, basis);
    format_hash(report.reference_sha256, reference);
    n = tips.size();
    if (n < 2) return invalid("rectangles require at least two tips");
    words = (n - 1) / 64 + 1;
    if (!work.take(columns.size())) return false;
    for (const auto& c : columns) active += c.size != 0;
    width = active ? (active - 1) / 16 + 1 : 1;
    word extent{};
    if (!checked_mul(n + 1, width, extent)) return invalid("rectangle response extent overflows");
    if (!resize(leaves, extent) || !work.take(extent)) return false;
    for (auto& x : leaves) x = low;
    size_t site{};
    for (const auto& c : columns) {
      if (!work.take()) return false;
      if (!c.size) continue;
      if (!work.take(n + 1) || !work.take(c.size)) return false;
      const auto set = [&](size_t i, word value) noexcept {
        const auto shift = 4 * (site % 16);
        auto& dst = tip(i)[site / 16];
        dst = (dst & ~(word{15} << shift)) | (value << shift);
      };
      for (size_t i = 0; i <= n; ++i) set(i, c.reference_mask);
      for (size_t i = 0; i < c.size; ++i) set(c.deviations[i].leaf, c.deviations[i].mask);
      ++site;
    }
    return true;
  }

  static word absent(word x) noexcept {
    return ~(x | (x >> 1) | (x >> 2) | (x >> 3)) & low;
  }
  bool validate_pair(id a, id b, id parent) noexcept {
    if (a >= b || b >= parent || states[a].first == states[b].first)
      return invalid("expected earlier children with increasing disjoint masks");
    if (!work.take(words + width)) return false;
    for (size_t w = 0; w < words; ++w) {
      const auto x = mask(a)[w], y = mask(b)[w];
      if ((x & y) || (x | y) != mask(parent)[w]) return invalid("inconsistent child coverage");
    }
    const bool first = incoming.empty();
    word changes{}, cost{};
    for (size_t w = 0; w < width; ++w) {
      const auto x = profile(a)[w], y = profile(b)[w];
      const word common = x & y, different = absent(common);
      const word z = common | ((x | y) & (15 * different));
      if (first) profile(parent)[w] = z;
      else if (profile(parent)[w] != z) return invalid("mixed Fitch responses in one grammar state");
      changes += __builtin_popcountll(different);
    }
    if (!checked_add(states[a].cost, states[b].cost, cost) || !checked_add(cost, changes, cost))
      return invalid("rectangle price overflows");
    if (first) states[parent].cost = cost;
    return states[parent].cost == cost || invalid("mixed prices in one grammar state");
  }

  bool unique(id parent) noexcept {
    // A named subtree determines its response and price. Distinct states
    // of one span must therefore have distinct keys for disjoint counting.
    for (id i = states[parent].first; i < parent; ++i) {
      if (!work.take()) return false;
      if (states[i].cost != states[parent].cost) continue;
      if (!work.take(width)) return false;
      size_t w = 0;
      while (w < width && profile(i)[w] == profile(parent)[w]) ++w;
      if (w == width) return invalid("duplicate grammar response");
    }
    return true;
  }

  bool find(id a, id b, size_t& slot) noexcept {
    slot = mix((word(a) << 32) | b) & (pairs.size() - 1);
    while (pairs[slot]) {
      if (!work.take()) return false;
      const auto& e = incoming[pairs[slot] - 1];
      if (e.x[0] == a && e.x[1] == b) return true;
      slot = (slot + 1) & (pairs.size() - 1);
    }
    return work.take();
  }

  bool link(id a, id b, id parent) noexcept {
    // A matched pair inherits its checked response. Check the first
    // pair now to establish the key, all remaining novel pairs in update.
    if (!old || incoming.empty()) {
      if (!validate_pair(a, b, parent)) return false;
    } else if (a >= b || b >= parent || states[a].first == states[b].first)
      return invalid("expected earlier children with increasing disjoint masks");
    if (!referenced.empty()) referenced[a] = referenced[b] = 1;
    size_t slot{};
    if (!find(a, b, slot)) return false;
    if (pairs[slot]) return invalid("repeated child pair");
    if (!push(incoming, {{a, b}, {states[a].input[0], states[b].input[1]}, false})) return false;
    pairs[slot] = states[a].input[0] = states[b].input[1] = id(incoming.size());
    const auto left = states[a].first;
    if (!states[left].split) {
      if (!push(partitions, {left, {}})) return false;
      states[left].split = id(partitions.size());
    }
    return true;
  }

  // Group twins on one shore of the bipartite graph. An order-independent
  // hash nominates a neighborhood. Compare every member and cardinality
  // against the original relation before sharing the other shore.
  bool group(size_t side) noexcept {
    const auto other = 1 - side;
    groups.clear();
    if (!resize(groups, pairs.size())) return false;
    for (size_t i = 0; i < incoming.size(); ++i) {
      if (!work.take()) return false;
      const auto& e = incoming[i];
      const id key = e.x[side];
      if (states[key].input[side] != i + 1) continue;
      const id part = states[states[e.x[0]].first].split;
      if (old && deltas[part - 1].reuse) continue;
      auto& candidate = partitions[part - 1].options[side];
      word hash{};
      id degree{};
      for (id j = id(i + 1); j; j = incoming[j - 1].next[side]) {
        if (!work.take()) return false;
        hash += mix(incoming[j - 1].x[other] + word{1});
        ++degree;
      }
      size_t slot = hash & (groups.size() - 1);
      while (groups[slot]) {
        if (!work.take()) return false;
        auto& r = blocks[groups[slot] - 1];
        if (r.hash == hash && r.degree == degree) {
          bool equal = true;
          for (id j = id(i + 1); j; j = incoming[j - 1].next[side]) {
            const id neighbor = incoming[j - 1].x[other];
            size_t k{};
            if (!find(side ? neighbor : r.key, side ? r.key : neighbor, k)) return false;
            if (!pairs[k]) { equal = false; break; }
          }
          if (equal) {
            states[key].member[side] = r.key + 1;
            r.key = key;
            ++r.count;
            break;
          }
        }
        slot = (slot + 1) & (groups.size() - 1);
      }
      ++candidate.entries;
      if (!groups[slot]) {
        states[key].member[side] = 0;
        if (!push(blocks, {hash, key, degree, 1, candidate.head})) return false;
        groups[slot] = candidate.head = id(blocks.size());
        candidate.entries += degree;
        ++candidate.count;
      }
    }
    return true;
  }

  // The same set of child responses can occur in many different named
  // splits. A factor is a sum on one span. Singletons use state IDs.
  // The stamp test proves exact unordered equality on every hash hit.
  bool intern(size_t start, id count, id& result) noexcept {
    if (count == 1) {
      result = data[start];
      return true;
    }
    if (sums.size() >= index.size() / 2) {
      const auto capacity = index.empty() ? 16 : index.size() * 2;
      index.clear();
      if (!resize(index, capacity) || !work.take(sums.size())) return false;
      for (size_t j = 0; j < sums.size(); ++j) {
        size_t k = sums[j].hash & (capacity - 1);
        while (index[k]) {
          if (!work.take()) return false;
          k = (k + 1) & (capacity - 1);
        }
        index[k] = id(j + 1);
      }
    }
    if (!work.take(count)) return false;
    ++stamp;
    word hash{};
    const auto first = states[data[start]].first;
    for (size_t j = start; j < start + count; ++j) {
      const auto x = data[j];
      if (seen[x] == stamp || states[x].first != first) return invalid("invalid child factor");
      seen[x] = stamp;
      hash += mix(x + word{1});
    }
    size_t k = hash & (index.size() - 1);
    const size_t base = states.size() - 1;
    while (index[k]) {
      if (!work.take()) return false;
      const auto& s = sums[index[k] - 1];
      if (s.hash == hash && s.length == count) {
        if (!work.take(count)) return false;
        size_t j = 0;
        while (j < count && seen[members[s.offset + j]] == stamp) ++j;
        if (j == count) {
          result = id(base + index[k] - 1);
          return true;
        }
      }
      k = (k + 1) & (index.size() - 1);
    }
    if (sums.size() >= UINT32_MAX - base) return invalid("too many shared factors");
    sum value{hash, members.size(), count, heads[first]};
    for (size_t j = start; j < start + count; ++j)
      if (!push(members, data[j])) return false;
    const auto before = work.used, mark = math->checkpoint();
    for (size_t j = start; j < start + count; ++j)
      if (!math->add(value.inside, states[data[j]].inside, value.inside)) return false;
    if (!math->retain(mark, value.inside)) return false;
    stats.inside_work += work.used - before;
    result = id(base + sums.size());
    if (!push(sums, value)) return false;
    index[k] = heads[first] = id(sums.size());
    return true;
  }

  view expand(size_t pos) const noexcept {
    const auto x = data[pos];
    if (x < states.size() - 1) return {data.data() + pos, 1};
    const auto& s = sums[x - (states.size() - 1)];
    return {members.data() + s.offset, s.length};
  }

  bool prove(size_t start) noexcept {
    // Replay the actual factor data both ways. Marking each pair exactly
    // once and exhausting the original keys proves no loss or crossing.
    const size_t a = start + 2, b = a + data[start];
    view left{data.data() + a, data[start]}, right{data.data() + b, data[start + 1]};
    if (job.opts.shared_sides) {
      id x{}, y{};
      if (!intern(a, data[start], x) || !intern(b, data[start + 1], y) ||
          !data.resize(start + 2, err)) return false;
      data[start] = x;
      data[start + 1] = y;
      left = expand(start);
      right = expand(start + 1);
    }
    for (size_t i = 0; i < left.count; ++i) {
      for (size_t j = 0; j < right.count; ++j) {
        size_t slot{};
        if (!find(left.ids[i], right.ids[j], slot)) return false;
        if (!pairs[slot]) return invalid("rectangle admits a crossed pair");
        auto& e = incoming[pairs[slot] - 1];
        if (e.visited) return invalid("overlapping child rectangles");
        e.visited = true;
        ++stats.checked;
      }
    }
    ++stats.rectangles;
    stats.members += left.count + right.count;
    return true;
  }

  bool emit(const rectangle& r, size_t side) noexcept {
    const auto start = data.size();
    if (!push(data, side ? r.degree : r.count) || !push(data, side ? r.count : r.degree)) return false;
    for (size_t k = 0; k < 2; ++k) {
      const auto begin = data.size();
      if (k == side) {
        for (id i = r.key + 1; i; i = states[i - 1].member[side])
          if (!push(data, i - 1)) return false;
      } else {
        for (id j = states[r.key].input[side]; j; j = incoming[j - 1].next[side])
          if (!push(data, incoming[j - 1].x[k])) return false;
      }
      if (data.size() - begin != data[start + k]) return invalid("incomplete rectangle shore");
    }
    return prove(start);
  }

  bool factor(bool unchanged = false) noexcept {
    stats.rules += incoming.size();
    stats.splits += partitions.size();
    if (job.opts.singleton_boxes) {
      for (const auto& e : incoming) {
        const auto start = data.size();
        if (!push(data, 1u) || !push(data, 1u) || !push(data, e.x[0]) || !push(data, e.x[1]) ||
            !prove(start)) return false;
      }
    } else {
      if (!unchanged && (!group(0) || !group(1))) return false;
      for (const auto& s : partitions) {
        if (old) {
          const auto& d = deltas[states[s.left].split - 1];
          if (d.reuse) {
            if (!copy_products(d)) return false;
            continue;
          }
        }
        const auto& a = s.options[0];
        const auto& b = s.options[1];
        // Explicit lists pay per member. With shared sums, prefer
        // fewer product references and break ties by list length.
        const size_t side = job.opts.shared_sides
                                ? b.count < a.count || (b.count == a.count && b.entries < a.entries)
                                : b.entries < a.entries || (b.entries == a.entries && b.count < a.count);
        stats.transposed += side;
        for (size_t k = 0; k < 2; ++k) {
          stats.entries[k] += s.options[k].entries;
          stats.counts[k] += s.options[k].count;
        }
        for (id j = s.options[side].head; j; j = blocks[j - 1].next)
          if (!emit(blocks[j - 1], side)) return false;
      }
    }
    return clear_links();
  }

  bool clear_links() noexcept {
    if (stats.checked != stats.rules) return invalid("incomplete child-pair cover");
    if (!work.take(incoming.size() + partitions.size())) return false;
    for (const auto& e : incoming) states[e.x[0]].input[0] = states[e.x[1]].input[1] = 0;
    for (const auto& s : partitions) states[s.left].split = 0;
    return true;
  }

  natural& side(id x, bool reverse) noexcept {
    if (x < states.size() - 1) return reverse ? states[x].outside : states[x].inside;
    auto& s = sums[x - (states.size() - 1)];
    return reverse ? s.outside : s.inside;
  }

  // [left count, right count, left IDs..., right IDs...] per rectangle.
  // With shared sides the tape has only [left factor, right factor].
  // Products distribute over both sums. The reverse pass sends the same
  // exterior multiplicity to every member on a shore.
  bool evaluate(size_t i, bool reverse) noexcept {
    auto& r = states[i];
    size_t cursor = r.start;
    const auto end = states[i + 1].start;
    if (cursor == end) return reverse || math->one(r.inside);
    const auto mark = math->checkpoint(), before = work.used;
    while (cursor < end) {
      const bool shared = job.opts.shared_sides;
      const auto a = shared ? cursor : cursor + 2;
      const auto b = a + (shared ? 1 : data[cursor]);
      const auto stop = b + (shared ? 1 : data[cursor + 1]);
      if (!work.take() || stop > end) return false;
      natural x{}, y{};
      if (shared) {
        x = side(data[a], false);
        y = side(data[b], false);
      } else {
        for (size_t j = a; j < b; ++j)
          if (!math->add(x, states[data[j]].inside, x)) return false;
        for (size_t j = b; j < stop; ++j)
          if (!math->add(y, states[data[j]].inside, y)) return false;
      }
      if (reverse) {
        if (!math->mul(r.outside, x, x) || !math->mul(r.outside, y, y)) return false;
        for (size_t j = a; j < stop; ++j) {
          auto& child = side(data[j], true);
          if (!math->add(child, j < b ? y : x, child)) return false;
        }
      } else {
        natural value{};
        if (!math->mul(x, y, value) || !math->add(r.inside, value, r.inside)) return false;
      }
      cursor = stop;
    }
    if (!reverse) {
      if (!math->retain(mark, r.inside)) return false;
      stats.inside_work += work.used - before;
    }
    return true;
  }

  static bool number(const char*& p, const char* end, id& result) noexcept {
    if (p == end || *p < '0' || *p > '9') return false;
    const auto* start = p;
    word x{};
    do {
      x = x * 10 + word(*p++ - '0');
      if (x > UINT32_MAX) return false;
    } while (p < end && *p >= '0' && *p <= '9');
    result = id(x);
    return p == start + 1 || *start != '0';
  }

  bool parse_mask(id i, const char*& p, const char* end, size_t& bit, bool& full) noexcept {
    const auto* start = p;
    while (p < end && *p != '\t') ++p;
    const auto length = size_t(p - start);
    if (!length || p == end || *start == '0' || length > (n + 3) / 4) return invalid("bad grammar mask");
    for (size_t j = 0; j < length; ++j) {
      const auto c = *(p - 1 - j);
      const auto d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
      if (d == 16) return invalid("invalid mask digit");
      mask(i)[j / 16] |= word(d) << (4 * (j % 16));
    }
    ++p;
    if (!work.take(words)) return false;
    int order = i ? 0 : 1;
    full = true;
    bit = n;
    size_t leaves_in_mask{};
    for (size_t w = words; w--;) {
      const word expected = n - 64 * w >= 64 ? UINT64_MAX : (word{1} << (n - 64 * w)) - 1;
      const auto value = mask(i)[w];
      if (value & ~expected) return invalid("grammar mask outside named universe");
      if (!order && value != mask(i - 1)[w]) order = value < mask(i - 1)[w] ? -1 : 1;
      full = full && value == expected;
      if (value) bit = w * 64 + size_t(__builtin_ctzll(value));
      leaves_in_mask += __builtin_popcountll(value);
    }
    if (order < 0) return invalid("grammar masks out of order");
    states[i].first = order ? i : states[i - 1].first;
    if (leaves_in_mask != 1) bit = n;
    return true;
  }

  // Update methods are kept alongside the shared tape compiler.
#include "topology_family_rectangle_update.inc"

  bool parse_row(id i, const char* p, const char* end) noexcept {
    id serial{};
    if (!number(p, end, serial) || serial != i || p == end || *p++ != '\t')
      return invalid("unexpected grammar serial");
    size_t bit{};
    bool full{};
    if (!parse_mask(i, p, end, bit, full)) return false;
    const auto* start = p;
    while (p < end && *p != '\t') ++p;
    if (p == start || p == end) return invalid("missing grammar count");
    const string_view count{start, size_t(p - start)};
    ++p;
    auto& r = states[i];
    r.start = data.size();
    if (bit < n) {
      if (p + 1 != end || *p != '-' || bit != terminals++) return invalid("bad grammar terminal");
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) profile(i)[w] = tip(bit)[w];
      if (old && !align(i)) return false;
    } else {
      size_t entries = 1;
      for (auto* q = p; q != end; ++q) entries += *q == ',';
      if (entries > UINT32_MAX / 2) return invalid("too many rules in one state");
      size_t capacity = 2;
      while (capacity < 2 * entries) capacity *= 2;
      pairs.clear();
      blocks.clear();
      partitions.clear();
      incoming.clear();
      if (!resize(pairs, capacity)) return false;
      for (;;) {
        id a{}, b{};
        if (!number(p, end, a) || p == end || *p++ != '/' || !number(p, end, b))
          return invalid("bad child pair in grammar");
        if (!link(a, b, i)) return false;
        if (p == end) break;
        if (*p++ != ',') return invalid("bad grammar separator");
      }
      if (!(old ? update(i) : factor())) return false;
    }
    states[i + 1].start = data.size();
    digits.clear();
    if (!unique(i) || !(old ? updated_count(i) : evaluate(i, false)) ||
        !math->decimal(r.inside, digits)) return false;
    if (count != string_view{digits.data(), digits.size()}) return invalid("grammar count differs");
    if (full) {
      word extra{}, price{};
      if (!work.take(width)) return false;
      for (size_t w = 0; w < width; ++w) extra += __builtin_popcountll(absent(profile(i)[w] & tip(n)[w]));
      if (!checked_add(r.cost, extra, price) || (roots && price != score))
        return invalid("inconsistent rooted grammar prices");
      score = price;
      ++roots;
      if (!math->one(r.outside) || !math->add(total, r.inside, total)) return false;
    }
    return true;
  }

  bool read(const char* file) noexcept {
    buffer<uint8_t> bytes{memory, true};
    if (!topology_receipt_detail::load_bytes(file, bytes, work, err) ||
        !work.take(bytes.size())) return false;
    input_bytes = bytes.size();
    ogi::sha256_digest hash{};
    if (!ogi::sha256({bytes.data(), bytes.size()}, hash)) return invalid("grammar hash overflow");
    format_hash(hash, grammar);
    constexpr string_view header{"state\tmask\tnamed_count\tchildren\n"};
    const auto* base = reinterpret_cast<const char*>(bytes.data());
    if (input_bytes <= header.size() || string_view{base, header.size()} != header ||
        base[input_bytes - 1] != '\n') return invalid("expected canonical expansion grammar");
    const auto* p = base + header.size();
    const auto* end = base + input_bytes;
    size_t count{};
    if (!work.take(input_bytes)) return false;
    for (auto* q = p; q != end; ++q) count += *q == '\n';
    word m{}, f{};
    if (count >= UINT32_MAX || !checked_mul(words, count, m) || !checked_mul(width, count, f))
      return invalid("rectangle state dimensions overflow");
    if (!resize(states, count + 1) || !resize(masks, m) || !resize(profiles, f)) return false;
    if (job.opts.shared_sides && (!resize(heads, count) || !resize(seen, count))) return false;
    if (old) {
      if (!resize(changed, count) || !resize(forward, old->states.size() - 1) ||
          !resize(forward_span, forward.size()) || !resize(remapped, old->sums.size())) return false;
      if (job.opts.intersection_sums && !resize(intersections, old->sums.size())) return false;
    } else if (job.opts.rectangle_base && !resize(referenced, count)) return false;
    for (id i = 0; i < count; ++i) {
      const auto* line = p;
      while (p != end && *p != '\n') ++p;
      if (!work.take(1 + 3 * word(p - line)) || !parse_row(i, line, p)) return false;
      ++p;
    }
    if (terminals != n || !roots || !total.count) return invalid("incomplete named grammar");
    // Acyclic, all nonterminals productive. Reachability in the base
    // follows by reverse induction from the (possibly multiple) roots.
    if (!referenced.empty()) {
      if (!work.take(count)) return false;
      for (size_t i = 0; i < count - roots; ++i)
        if (!referenced[i]) return invalid("unreachable base grammar state");
    }
    return math->decimal(total, total_digits);
  }

  bool emit_factors(byte_sink out) noexcept {
    const auto before = work.used;
    if (!out.write("factor\tstates\n")) return false;
    for (size_t i = 0; i < sums.size(); ++i) {
      const auto& s = sums[i];
      if (!work.take(s.length) || !write_uint(out, i + states.size() - 1) || !out.write("\t")) return false;
      for (size_t j = 0; j < s.length; ++j)
        if ((j && !out.write(",")) || !write_uint(out, members[s.offset + j])) return false;
      if (!out.write("\n")) return false;
    }
    stats.emit_work += work.used - before;
    return out.flush();
  }

  bool emit_grammar(byte_sink out) noexcept {
    const auto before = work.used;
    if (!out.write(job.opts.shared_sides ? "state\tmask\tnamed_count\tfactor_pairs\n" :
                   "state\tmask\tnamed_count\trectangles\n")) return false;
    for (size_t i = 0; i + 1 < states.size(); ++i) {
      digits.clear();
      const auto& r = states[i];
      if (!work.take(words) || !math->decimal(r.inside, digits) ||
          !write_uint(out, i) || !out.write("\t") || !write_mask(out, mask(i), words) ||
          !out.write("\t") || !out.write({digits.data(), digits.size()}) || !out.write("\t")) return false;
      const auto end = states[i + 1].start;
      if (end == r.start && !out.write("-")) return false;
      for (size_t k = r.start; k < end;) {
        if (k != r.start && !out.write(";")) return false;
        if (job.opts.shared_sides) {
          if (!work.take(2) || !write_uint(out, data[k]) || !out.write("/") ||
              !write_uint(out, data[k + 1])) return false;
          k += 2;
          continue;
        }
        const auto start = k;
        k += 2;
        for (size_t side = 0; side < 2; ++side) {
          if (side && !out.write("/")) return false;
          const size_t count = data[start + side];
          if (!work.take(count)) return false;
          for (size_t j = 0; j < count; ++j)
            if ((j && !out.write(",")) || !write_uint(out, data[k++])) return false;
        }
      }
      if (!out.write("\n")) return false;
    }
    stats.emit_work += work.used - before;
    return out.flush();
  }

  // Arbitrary-precision handles are immutable. Reclaim dead additions
  // between clades by moving just the live frontier to the other arena.
  bool collect(size_t remaining) noexcept {
    auto* next = math == &primary ? &secondary : &primary;
    if (!next->rewind(0) || !next->import_count(*math, total, total)) return false;
    for (size_t i = 0; i < remaining; ++i) {
      auto& r = states[i];
      if (!work.take() || !next->import_count(*math, r.inside, r.inside) ||
          !next->import_count(*math, r.outside, r.outside)) return false;
    }
    for (auto& s : sums) {
      if (!work.take()) return false;
      if (members[s.offset] >= remaining) continue;
      if (!next->import_count(*math, s.inside, s.inside) ||
          !next->import_count(*math, s.outside, s.outside)) return false;
    }
    math = next;
    ++stats.copies;
    return true;
  }

  bool reverse() noexcept {
    const auto before = work.used;
    auto floor = math->checkpoint();
    for (size_t end = states.size() - 1; end;) {
      const size_t start = states[end - 1].first;
      // All references to a factor come from strictly larger spans.
      // Broadcast its accumulated exterior once when its own span opens.
      if (job.opts.shared_sides) {
        for (id k = heads[start]; k; k = sums[k - 1].next) {
          const auto& s = sums[k - 1];
          for (size_t j = 0; j < s.length; ++j) {
            auto& target = states[members[s.offset + j]].outside;
            if (!math->add(target, s.outside, target)) return false;
          }
        }
      }
      natural support{};
      for (size_t i = start; i < end; ++i) {
        if (!states[i].outside.count) return invalid("unreachable grammar state");
        natural occ{};
        if (!evaluate(i, true) || !math->mul(states[i].inside, states[i].outside, occ) ||
            !math->add(support, occ, support)) return false;
      }
      int relation{};
      if (!math->compare(support, total, relation)) return false;
      const bool proper = end <= states.size() - 1 - roots && states[start].start != states[start + 1].start;
      if (!support.count || relation > 0 || (!proper && relation))
        return invalid("invalid clade support");
      if (proper) {
        const auto pos = supports.size();
        if (!math->decimal(support, supports)) return false;
        states[start].support = {pos, supports.size() - pos};
        ++stats.support;
      }
      end = start;
      if (end && math->checkpoint() - floor >= (word{24} << 20)) {
        if (!collect(end)) return false;
        floor = math->checkpoint();
      }
    }
    stats.outside_work = work.used - before;
    return true;
  }

#include "topology_family_separators.inc"

  bool execute() noexcept {
    const auto before = work.used;
    if (!prepare() || !read(job.opts.rectangles)) return false;
    update_work = work.used - before;
    if (old && !finish_update()) return false;
    if (job.opts.separators && !separate()) return false;
    // The compressed tape is self-contained for all arithmetic below.
    profiles = buffer<word>{};
    leaves = buffer<word>{};
    pairs = buffer<id>{};
    groups = buffer<id>{};
    incoming = buffer<edge>{};
    blocks = buffer<rectangle>{};
    partitions = buffer<split>{};
    index = buffer<id>{};
    seen = buffer<word>{};
    if (job.opts.shared_sides && !job.artifact("/rectangle-factors.tsv", [&](byte_sink sink) noexcept {
          return emit_factors(sink);
        })) return false;
    if (!job.artifact("/rectangles.tsv", [&](byte_sink sink) noexcept { return emit_grammar(sink); }) ||
        !reverse()) return false;
    if (!job.artifact("/rectangles-support.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i + 1 < states.size(); ++i) {
            if (!work.take()) return false;
            const auto v = states[i].support;
            if (v.count && (!work.take(words + v.count) || !write_mask(sink, mask(i), words) ||
                            !sink.write("\t") || !sink.write({supports.data() + v.begin, v.count}) ||
                            !sink.write("\n"))) return false;
          }
          return sink.flush();
        })) return false;

    const auto subtract = states.size() - 1 - terminals - (roots - 1);
    const auto entries = job.opts.shared_sides ? 2 * stats.rectangles + members.size() - sums.size()
                                               : stats.members;
    return job.artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      j.object().field("schema", "larch3.disjoint-rectangles.v1")
          .field("scope", "supplied_named_binary_grammar").field("global_coverage", false)
          .field("complete", true).field("source_sha256", job.pin).field("grammar_sha256", grammar)
          .field("reference_sha256", reference).field("observations_sha256", basis)
          .field("singleton_boxes", job.opts.singleton_boxes).field("leaves", n)
          .field("active_sites", active).field("states", states.size() - 1).field("roots", roots)
          .field("score", score).key("named_count").string({total_digits.data(), total_digits.size()})
          .field("source_bytes", input_bytes).field("rules", stats.rules).field("verified_pairs", stats.checked)
          .field("state_splits", stats.splits).field("rectangles", stats.rectangles)
          .field("child_entries", stats.members).field("raw_gates", 2 * stats.rules - subtract)
          .field("gates", entries - subtract).field("tape_bytes", (data.size() + members.size()) * sizeof(id))
          .field("support_rows", stats.support).field("inside_work", stats.inside_work)
          .field("emit_work", stats.emit_work).field("outside_work", stats.outside_work)
          .field("collections", stats.copies);
      if (job.opts.shared_sides)
        j.field("shared_sides", true).field("factors", sums.size()).field("factor_members", members.size());
      if (job.opts.separators)
        j.field("classes", classes).field("class_products", products).field("uniform_transitions", shortcut)
            .field("class_pairs", separated).field("prefix_joins", steps).field("complete_joins", complete_steps)
            .field("separator_work", separator_work);
      if (old) update_report(j);
      if (!job.opts.singleton_boxes && !old)
        j.field("row_rectangles", stats.counts[0]).field("column_rectangles", stats.counts[1])
            .field("row_entries", stats.entries[0]).field("column_entries", stats.entries[1])
            .field("column_choices", stats.transposed);
      return job.ranks(j, tips) && j.end().finish_line();
    });
  }
};

}  // namespace

bool run::rectangles() noexcept {
  compiler c{*this}, base{*this};
  if (opts.rectangle_base) {
    const auto before = work.used;
    if (!base.prepare() || !base.read(opts.rectangle_base)) return false;
    c.old = &base;
    c.base_work = work.used - before;
  }
  return c.execute();
}

}  // namespace matsen::larch3::family_commands
