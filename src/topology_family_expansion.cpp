// Named founder expansion. The first two charts minimize over unrestricted
// derivations in their finite split pools. Splicing instead constructs a
// sublanguage at the second chart's price, without a completeness claim.
#include "topology_family_commands.hpp"
#include "topology_family_sample.hpp"
#include "topology_certify_intake.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/fnv1a.hpp>

namespace matsen::larch3::family_commands {
namespace {

constexpr size_t nil = SIZE_MAX;
constexpr uint64_t low = UINT64_MAX / 15;

uint64_t mix(uint64_t h) noexcept {
  h ^= h >> 32;
  h *= 0xd6e8feb86659fd93ULL;
  return h ^ (h >> 32);
}

uint64_t pair_hash(size_t a, size_t b) noexcept {
  return mix(ogi::fnv1a_word_fold(mix(a), b));
}

uint64_t digest(const uint64_t* x, size_t n) noexcept {
  uint64_t h{};
  for (size_t w = 0; w < n; ++w) h = ogi::fnv1a_word_fold(h, x[w]);
  return mix(h);
}

bool equal(const uint64_t* a, const uint64_t* b, size_t n) noexcept {
  for (size_t w = 0; w < n; ++w) if (a[w] != b[w]) return false;
  return true;
}

// Hashes only nominate candidates. Every hit requires exact key equality.
struct lookup {
  struct slot { uint64_t hash{}; size_t key{}; };
  run& job;
  buffer<slot> slots{job.memory, true};
  size_t used{};

  template<class Match>
  bool find(uint64_t hash, Match match, size_t& id) noexcept {
    id = nil;
    if (slots.empty()) return true;
    for (size_t k = hash & (slots.size() - 1);; k = (k + 1) & (slots.size() - 1)) {
      if (!job.work.take()) return false;
      const auto s = slots[k];
      if (!s.key) return true;
      if (s.hash == hash && match(s.key - 1)) {
        id = s.key - 1;
        return true;
      }
    }
  }

  template<class Match>
  bool intern(uint64_t hash, size_t next, Match match, size_t& id) noexcept {
    auto& work = job.work;
    if (used >= slots.size() / 2) {
      if (slots.size() > SIZE_MAX / 2) return fail(job.err, errc::overflow, 0, "expansion index overflow");
      const auto capacity = slots.empty() ? 16 : 2 * slots.size();
      buffer<slot> tmp{job.memory, true};
      if (!work.take(capacity + slots.size()) || !tmp.resize(capacity, job.err)) return false;
      for (auto s : slots) if (s.key) {
        size_t k = s.hash & (capacity - 1);
        while (tmp[k].key) {
          if (!work.take()) return false;
          k = (k + 1) & (capacity - 1);
        }
        tmp[k] = s;
      }
      slots = static_cast<buffer<slot>&&>(tmp);
    }
    for (size_t k = hash & (slots.size() - 1);; k = (k + 1) & (slots.size() - 1)) {
      if (!work.take()) return false;
      auto& s = slots[k];
      if (!s.key) {
        s = {hash, next + 1};
        ++used;
        id = next;
        return true;
      }
      if (s.hash == hash && match(s.key - 1)) {
        id = s.key - 1;
        return true;
      }
    }
  }
};

struct clade { size_t head{nil}; };
struct choice { size_t a, b, next; };
struct contact { size_t parent, a, b, sibling; };
struct observation { size_t label, a, b; uint64_t cost; };

struct stats {
  const char* panel{};
  uint64_t parents{}, splits{}, joins{}, peak{}, dominated{}, score{UINT64_MAX};
  natural count{};
  uint64_t states{}, rules{}, contacts{}, added{}, tested{}, accepted{}, novel{}, roots{};
  uint64_t cache_hits{}, cache_misses{}, oriented{};
};

struct expansion_pool {
  run& job;
  error& err{job.err};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  family_math math{memory, work, job.opts.max_limbs, 0, err};
  buffer<uint64_t> tips{memory, true}, leaves{memory, true}, masks{memory, true}, tmp{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  buffer<clade> clades{memory, true};
  buffer<choice> splits{memory, true};
  lookup names{job};
  hash_text obs{}, reference{}, witness{};
  size_t n{}, words{}, width{}, active{}, root{nil}, founders{}, parents{};
  stats phases[4]{};
  buffer<char> digits{memory, true};

  bool invalid(const char* msg) noexcept { return fail(err, errc::invalid_graph, 0, msg); }

  template<class T>
  bool push(buffer<T>& dst, T item) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(item, err);
  }
  template<class T>
  bool resize(buffer<T>& dst, size_t size) noexcept {
    return work.take(size) && dst.resize(size, err);
  }
  template<class Compare>
  bool sort(buffer<uint64_t>& ids, Compare compare) noexcept {
    const auto cmp = [](void* data, uint64_t a, uint64_t b, int& diff) noexcept {
      return (*static_cast<Compare*>(data))(a, b, diff);
    };
    const auto swap = [](void* p, ogi::u64_sort_swap_kind) noexcept {
      return static_cast<topology_bound_meter*>(p)->take();
    };
    return ids.size() < 2 ||
           ogi::controlled_fallible_sort_u64(ids.data(), ids.size(), cmp, &compare, {&work, swap});
  }

  const uint64_t* mask(size_t i) const noexcept { return masks.data() + i * words; }
  const uint64_t* tip(size_t rank) const noexcept { return leaves.data() + rank * width; }
  int compare(size_t a, size_t b) const noexcept {
    if (a == b) return 0;
    for (size_t w = words; w--;) {
      const auto x = mask(a)[w], y = mask(b)[w];
      if (x != y) return x < y ? -1 : 1;
    }
    return 0;
  }
  bool label(size_t& id) noexcept {
    if (!work.take(words * 2) ||
        !names.intern(digest(tmp.data(), words), clades.size(), [&](size_t i) noexcept {
          return equal(mask(i), tmp.data(), words);
        }, id)) return false;
    if (id < clades.size()) return true;
    if (!push(clades, clade{})) return false;
    for (size_t w = 0; w < words; ++w) if (!push(masks, tmp[w])) return false;
    return true;
  }
  bool unite(size_t a, size_t b, size_t& parent) noexcept {
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w) {
      const auto x = mask(a)[w], y = mask(b)[w];
      if (x & y) return invalid("overlapping expansion children");
      tmp[w] = x | y;
    }
    return label(parent);
  }
  bool insert(size_t parent, size_t a, size_t b) noexcept {
    if (!work.take(words)) return false;
    if (compare(a, b) > 0) { const auto z = a; a = b; b = z; }
    size_t before = nil, item = clades[parent].head;
    while (item != nil) {
      if (!work.take(words)) return false;
      if (splits[item].a == a) return splits[item].b == b || invalid("inconsistent expansion partition");
      if (compare(a, splits[item].a) < 0) break;
      before = item;
      item = splits[item].next;
    }
    const size_t index = splits.size();
    if (!push(splits, choice{a, b, item})) return false;
    if (clades[parent].head == nil) ++parents;
    if (before == nil) clades[parent].head = index;
    else splits[before].next = index;
    return true;
  }
  bool reopen(contact c) noexcept {
    for (size_t i = 0; i < 2; ++i) {
      const size_t x = i ? c.b : c.a, y = i ? c.a : c.b;
      size_t child{};
      if (!unite(x, c.sibling, child) || !insert(child, x, c.sibling) ||
          !insert(c.parent, child, y)) return false;
    }
    return true;
  }

  // Sixteen independent 4-bit sets per word. Padded lanes are constant A.
  static uint64_t empty(uint64_t x) noexcept {
    return ~(x | (x >> 1) | (x >> 2) | (x >> 3)) & low;
  }
  bool fitch(const uint64_t* a, const uint64_t* b, uint64_t* out, uint64_t x,
             uint64_t y, uint64_t& cost) noexcept {
    if (!work.take(width)) return false;
    uint64_t changes{};
    for (size_t w = 0; w < width; ++w) {
      const auto common = a[w] & b[w], different = empty(common);
      changes += __builtin_popcountll(different);
      if (out) out[w] = common | ((a[w] | b[w]) & (15 * different));
    }
    return (checked_add(x, y, cost) && checked_add(cost, changes, cost)) ||
           fail(err, errc::overflow, 0, "expansion Fitch price overflow");
  }
  bool prepare() noexcept {
    topology_bound_report basis{};
    uint64_t deviations{};
    if (!topology_intake::collect_leaves(job.source, true, tips, work, err) ||
        !topology_intake::check_routes(job.source, memory, work, nullptr, nullptr, err) ||
        !topology_intake::census(job.source, tips, columns, deviations, memory, work, basis, err) ||
        !topology_intake::gather_columns(job.source, tips, columns, deviations, memory, entries, work, err))
      return false;
    n = tips.size();
    if (n < 2) return invalid("at least two named tips required");
    format_hash(basis.observations_sha256, obs);
    format_hash(basis.reference_sha256, reference);
    words = (n - 1) / 64 + 1;
    if (!work.take(columns.size())) return false;
    for (const auto& c : columns) active += c.size != 0;
    width = active ? (active - 1) / 16 + 1 : 1;
    uint64_t extent{};
    if (!checked_mul(n + 1, width, extent)) return invalid("founder columns overflow");
    if (!resize(leaves, extent) || !work.take(extent) || !resize(tmp, words)) return false;
    for (auto& x : leaves) x = low;
    size_t site{};
    for (const auto& c : columns) {
      if (!work.take()) return false;
      if (!c.size) continue;
      if (!work.take(n + 1) || !work.take(c.size)) return false;
      const auto put = [&](size_t rank, uint64_t x) noexcept {
        const auto shift = 4 * (site % 16);
        auto& z = leaves[rank * width + site / 16];
        z = (z & ~(uint64_t{15} << shift)) | (x << shift);
      };
      for (size_t i = 0; i <= n; ++i) put(i, c.reference_mask);
      for (size_t j = 0; j < c.size; ++j) put(c.deviations[j].leaf, c.deviations[j].mask);
      ++site;
    }
    for (size_t i = 0; i < n; ++i) {
      tmp[i / 64] = uint64_t{1} << (i % 64);
      size_t id{};
      if (!label(id) || id != i) return false;
      tmp[i / 64] = 0;
    }
    return true;
  }
  bool absorb(const graph& g, const buffer<uint64_t>& ranks, uint64_t& score, uint64_t& nni) noexcept {
    buffer<observation> by_node{memory, true};
    buffer<uint64_t> vectors{memory, true};
    uint64_t extent{};
    if (!checked_mul(g.nodes.size(), width, extent)) return invalid("founder states overflow");
    if (!resize(by_node, g.nodes.size()) || !resize(vectors, extent) || !work.take(n)) return false;
    for (size_t i = 0; i < n; ++i) by_node[ranks[i]] = {i, nil, nil, 0};
    const auto vector = [&](size_t v) noexcept { return vectors.data() + v * width; };
    for (size_t k = g.topological.size(); k-- > 1;) {
      const auto v = g.topological[k];
      const auto& node = g.nodes[v];
      auto& parent = by_node[v];
      if (!work.take()) return false;
      if (!node.outgoing_count) {
        if (!work.take(width)) return false;
        for (size_t w = 0; w < width; ++w) vector(v)[w] = tip(parent.label)[w];
        continue;
      }
      if (node.outgoing_count != 2)
        return fail(err, errc::unsupported, v, "expansion requires binary founder trees");
      const size_t x = g.edges[g.outgoing[node.outgoing_begin]].child;
      const size_t y = g.edges[g.outgoing[node.outgoing_begin + 1]].child;
      const auto a = by_node[x], b = by_node[y];
      parent.a = a.label;
      parent.b = b.label;
      if (!unite(parent.a, parent.b, parent.label) || !insert(parent.label, parent.a, parent.b) ||
          !fitch(vector(x), vector(y), vector(v), a.cost, b.cost, parent.cost)) return false;
      if (a.a != nil) {
        if (!reopen({parent.label, a.a, a.b, b.label})) return false;
        nni += 2;
      }
      if (b.a != nil) {
        if (!reopen({parent.label, b.a, b.b, a.label})) return false;
        nni += 2;
      }
    }
    const auto top = g.topological[1];
    if (root == nil) root = by_node[top].label;
    if (root != by_node[top].label || nni != 2 * (n - 2)) return invalid("different founder root");
    return fitch(vector(top), tip(n), nullptr, by_node[top].cost, 0, score);
  }

  bool manifest(byte_sink out) noexcept {
    buffer<uint8_t> raw{memory, true};
    if (!topology_receipt_detail::load_bytes(job.opts.founders, raw, work, err) ||
        !work.take(raw.size()) || !out.write("founder\tsha256\tscore\tnni\tadded\n")) return false;
    for (size_t i = 0; i < raw.size();) {
      path file{};
      size_t length{};
      while (i < raw.size() && raw[i] != '\n') {
        if (length + 1 >= sizeof(file) || !raw[i] || raw[i] == '\r')
          return invalid("invalid founder path");
        file[length++] = char(raw[i++]);
      }
      if (i < raw.size()) ++i;
      if (!length) return invalid("empty founder path");
      graph tree{};
      hash_text hash{};
      buffer<uint64_t> ranks{memory, true};
      const auto before = splits.size();
      uint64_t score{}, nni{};
      if (!job.load(file, tree, hash) ||
          !topology_intake::collect_leaves(tree, true, ranks, work, err) ||
          !topology_intake::same_observations(job.source, tips, tree, ranks, work, err) ||
          !topology_intake::check_routes(tree, memory, work, nullptr, nullptr, err) ||
          !absorb(tree, ranks, score, nni) ||
          !write_uint(out, ++founders) || !out.write("\t") || !out.write(hash) ||
          !out.write("\t") || !write_uint(out, score) || !out.write("\t") || !write_uint(out, nni) ||
          !out.write("\t") || !write_uint(out, splits.size() - before) || !out.write("\n")) return false;
    }
    return (founders || invalid("empty founder panel")) && out.flush();
  }

  bool execute() noexcept;
};

struct response {
  size_t label{};
  uint64_t cost{};
  size_t head{nil}, frozen{nil}, serial{nil}, best{nil}, novelty{}, witness{nil};
  natural count{};
  bool live{};
};
struct range { size_t begin{}, end{}; };
struct cached { size_t a{nil}, b{nil}; uint64_t cost{}; };

#include "topology_family_restricted_menu.inc"

struct price_chart {
  expansion_pool& p;
  run& job{p.job};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  family_math& math{p.math};
  buffer<response> rows{memory, true};
  buffer<uint64_t> data{memory, true}, tmp{memory, true}, order{memory, true};
  buffer<range> spans{memory, true};
  buffer<size_t> kept{memory, true};
  buffer<choice> draft{memory, true}, links{memory, true};
  buffer<contact> contacts{memory, true};
  size_t winner{nil}, original{};
  lookup menu_rows{job};
  restricted_menu restricted{p};
  bool compressed() const noexcept { return job.opts.menus && job.opts.compact; }
  const uint64_t* profile(size_t i) const noexcept { return data.data() + p.width * i; }

  bool make(size_t m, const uint64_t* vector, uint64_t cost, bool live = false) noexcept {
    response r{m, cost};
    r.live = live;
    if (!p.push(rows, r)) return false;
    for (size_t w = 0; w < p.width; ++w) if (!p.push(data, vector[w])) return false;
    return true;
  }
  bool join(size_t a, size_t b, uint64_t& cost) noexcept {
    return p.fitch(profile(a), profile(b), tmp.data(), rows[a].cost, rows[b].cost, cost);
  }

  // Hash-cons by raw Fitch response or by restricted price. A cheaper occurrence
  // replaces all previous backpointers. Ties remain distinct productions.
  bool price(size_t m, stats& info) noexcept {
    const auto start = rows.size();
    lookup fresh{job};
    auto& local = job.opts.menus ? menu_rows : fresh;
    if (local.used) {
      const auto size = local.slots.size() < 64 ? local.slots.size() : 64;
      local.slots.clear();
      local.used = 0;
      if (!p.resize(local.slots, size)) return false;
    }
    draft.clear();
    auto& span = spans[m];
    span.begin = kept.size();
    for (auto k = p.clades[m].head; k != nil; k = p.splits[k].next) {
      if (!work.take()) return false;
      const auto a = spans[p.splits[k].a], b = spans[p.splits[k].b];
      if (a.begin == a.end || b.begin == b.end) return p.invalid("incomplete expansion pool");
      for (size_t i = a.begin; i < a.end; ++i) {
        const auto x = kept[i];
        for (size_t j = b.begin; j < b.end; ++j) {
          const auto y = kept[j];
          ++info.joins;
          uint64_t cost{};
          size_t id{};
          if (!join(x, y, cost) || !work.take(2 * p.width)) return false;
          uint64_t charge = cost, hash{};
          if (compressed()) {
            if (!restricted.key(m, tmp.data(), cost, charge, hash)) return false;
          } else hash = digest(tmp.data(), p.width);
          if (!local.intern(hash, rows.size(), [&](size_t candidate) noexcept {
                if (compressed()) return restricted.same(m, tmp.data(), profile(candidate));
                return equal(tmp.data(), profile(candidate), p.width);
              }, id)) return false;
          if (id == rows.size() &&
              (!make(m, tmp.data(), cost) || (compressed() && !p.push(restricted.charges, charge)))) return false;
          auto& r = rows[id];
          auto& best = compressed() ? restricted.charges[id] : r.cost;
          if (best < charge) continue;
          if (best > charge) {
            best = charge;
            r.cost = cost;
            r.head = nil;
            if (compressed())
              for (size_t w = 0; w < p.width; ++w) data[id * p.width + w] = tmp[w];
          }
          if (!p.push(draft, choice{x, y, r.head})) return false;
          r.head = draft.size() - 1;
        }
      }
    }
    if (start == rows.size()) return p.invalid("empty expansion clade");
    size_t cheapest = start;
    if (!work.take(rows.size() - start)) return false;
    for (size_t i = start + 1; i < rows.size(); ++i)
      if (rows[i].cost < rows[cheapest].cost) cheapest = i;
    for (size_t i = start; i < rows.size(); ++i) {
      if (!work.take()) return false;
      auto& r = rows[i];
      if (r.cost > rows[cheapest].cost) {
        // For each extra supported site, the row can save at most one
        // change across the stem. Equality can still yield optimal trees.
        if (!work.take(p.width)) return false;
        uint64_t gain{};
        for (size_t w = 0; w < p.width; ++w)
          gain += __builtin_popcountll(low ^ p.empty(profile(i)[w] & ~profile(cheapest)[w]));
        if (r.cost - rows[cheapest].cost > gain) {
          r.head = nil;
          ++info.dominated;
          continue;
        }
      }
      size_t head = nil;
      for (auto k = r.head; k != nil; k = draft[k].next) {
        if (!p.push(links, choice{draft[k].a, draft[k].b, head})) return false;
        head = links.size() - 1;
      }
      r.head = head;
      if (!p.push(kept, i)) return false;
    }
    span.end = kept.size();
    if (span.end - span.begin > info.peak) info.peak = span.end - span.begin;
    return true;
  }

  bool ordered(buffer<uint64_t>& labels) noexcept {
    for (size_t i = p.n; i < p.clades.size(); ++i) {
      // A splice-only child has no production in the unrestricted pool.
      if (!work.take()) return false;
      if (p.clades[i].head != nil && !p.push(labels, uint64_t(i))) return false;
    }
    if (!p.sort(labels, [&](size_t a, size_t b, int& cmp) noexcept {
          if (!work.take(p.words)) return false;
          cmp = p.compare(a, b);
          return true;
        })) return false;
    return true;
  }

  bool choose_roots(stats& info) noexcept {
    const auto full = spans[p.root];
    for (size_t j = full.begin; j < full.end; ++j) {
      const auto id = kept[j];
      uint64_t cost{};
      if (!p.fitch(profile(id), p.tip(p.n), nullptr, rows[id].cost, 0, cost)) return false;
      if (cost < info.score) info.score = cost;
    }
    for (size_t j = full.begin; j < full.end; ++j) {
      const auto id = kept[j];
      uint64_t cost{};
      if (!p.fitch(profile(id), p.tip(p.n), nullptr, rows[id].cost, 0, cost)) return false;
      rows[id].live = cost == info.score;
    }
    return true;
  }

  bool mark_live(size_t i) noexcept {
    if (!rows[i].live) return true;
    rows[i].frozen = rows[i].head;
    for (size_t k = rows[i].head; k != nil; k = links[k].next) {
      if (!work.take()) return false;
      rows[links[k].a].live = rows[links[k].b].live = true;
    }
    return true;
  }

#include "topology_family_reprice_update.inc"

  bool solve(stats& info) noexcept {
    info.parents = p.parents;
    info.splits = p.splits.size();
    buffer<uint64_t> labels{memory, true};
    if (!p.resize(tmp, p.width) || !p.resize(spans, p.clades.size())) return false;
    for (size_t i = 0; i < p.n; ++i) {
      if (!make(i, p.tip(i), 0) || !p.push(kept, i)) return false;
      spans[i] = {i, i + 1};
    }
    if (!ordered(labels)) return false;
    if (compressed() && !restricted.prepare(labels)) return false;
    for (auto m : labels) if (!price(m, info)) return false;
    if (!choose_roots(info)) return false;
    // Trace only tied accepting productions, then freeze this language.
    for (size_t i = rows.size(); i--;)
      if (!work.take() || !mark_live(i)) return false;
    original = links.size();
    return recount(info);
  }

  bool recount(stats& info) noexcept {
    order.clear();
    winner = nil;
    if (!work.take(rows.size())) return false;
    for (size_t i = 0; i < rows.size(); ++i)
      if (rows[i].live && !p.push(order, uint64_t(i))) return false;
    if (!p.sort(order, [&](size_t x, size_t y, int& cmp) noexcept {
          if (!work.take(p.words)) return false;
          cmp = p.compare(rows[x].label, rows[y].label);
          if (!cmp) cmp = x < y ? -1 : x > y;
          return true;
        })) return false;
    info.states = order.size();
    for (size_t id = 0; id < order.size(); ++id) {
      if (!work.take()) return false;
      const auto i = order[id];
      auto& r = rows[i];
      r.serial = id;
      r.count = {};
      r.novelty = 0;
      r.best = nil;
      if (r.label < p.n) {
        if (r.head != nil || r.cost || !work.take(p.width) ||
            !equal(profile(i), p.tip(r.label), p.width) || !math.one(r.count)) return false;
        continue;
      }
      const auto mark = math.checkpoint();
      for (size_t k = r.head; k != nil; k = links[k].next) {
        ++info.rules;
        const auto& link = links[k];
        const auto& a = rows[link.a];
        const auto& b = rows[link.b];
        if (!work.take(2 * p.words)) return false;
        if (!a.live || !b.live || a.serial >= id || b.serial >= id ||
            p.compare(a.label, b.label) >= 0)
          return p.invalid("unordered expansion rule");
        for (size_t w = 0; w < p.words; ++w) {
          const auto x = p.mask(a.label)[w], y = p.mask(b.label)[w];
          if ((x & y) || (x | y) != p.mask(r.label)[w]) return p.invalid("invalid expansion coverage");
        }
        uint64_t cost{};
        if (!join(link.a, link.b, cost) || !work.take(p.width)) return false;
        if (compressed()) {
          uint64_t charge{}, hash{};
          if (!restricted.key(r.label, tmp.data(), cost, charge, hash)) return false;
          if (charge != restricted.charges[i] || !restricted.same(r.label, profile(i), tmp.data()))
            return p.invalid("restricted expansion response differs on replay");
        } else if (cost != r.cost || !equal(profile(i), tmp.data(), p.width))
          return p.invalid("expansion response differs on replay");
        natural count{};
        if (!math.mul(a.count, b.count, count) || !math.add(r.count, count, r.count)) return false;
        const auto novelty = a.novelty + b.novelty + size_t(k >= original);
        if (r.best == nil || r.novelty < novelty) { r.best = k; r.novelty = novelty; }
      }
      if (!r.count.count) return p.invalid("unproductive accepting state");
      if (!math.retain(mark, r.count)) return false;
      if (r.label == p.root) {
        uint64_t cost{};
        if (!p.fitch(profile(i), p.tip(p.n), nullptr, r.cost, 0, cost)) return false;
        if (cost != info.score) return p.invalid("expanded root score differs");
        ++info.roots;
        if (!math.add(info.count, r.count, info.count)) return false;
        if (winner == nil || info.novel < r.novelty) { winner = i; info.novel = r.novelty; }
      }
    }
    return winner != nil || p.invalid("no accepting founder topology");
  }

  template<class Visit>
  bool each_contact(Visit visit) noexcept {
    // Use frozen heads even when the visitor appends new states or rules.
    const auto count = rows.size();
    for (size_t i = 0; i < count; ++i) {
      if (!work.take()) return false;
      if (!rows[i].live) continue;
      for (size_t k = rows[i].frozen; k != nil; k = links[k].next) {
        if (!work.take()) return false;
        const auto rule = links[k];
        for (unsigned side = 0; side < 2; ++side) {
          const auto child = side ? rule.a : rule.b, sibling = side ? rule.b : rule.a;
          for (size_t j = rows[child].frozen; j != nil; j = links[j].next)
            if (!work.take() || !visit(i, links[j].a, links[j].b, sibling)) return false;
        }
      }
    }
    return true;
  }

  bool reopen(stats& info, uint64_t bound) noexcept {
    lookup index{job};
    if (!each_contact([&](size_t i, size_t x, size_t y, size_t s) noexcept {
          contact c{rows[i].label, rows[x].label, rows[y].label, rows[s].label};
          const auto hash = pair_hash(pair_hash(c.a, c.b), c.sibling);
          size_t id{};
          if (!index.intern(hash, contacts.size(), [&](size_t j) noexcept {
                const auto& d = contacts[j];
                return d.parent == c.parent && d.a == c.a && d.b == c.b && d.sibling == c.sibling;
              }, id)) return false;
          return id < contacts.size() || p.push(contacts, c);
        })) return false;
    info.contacts = contacts.size();
    if (!bound) return true;
    buffer<uint64_t> ids{memory, true};
    for (size_t i = 0; i < contacts.size(); ++i) if (!p.push(ids, uint64_t(i))) return false;
    if (bound < contacts.size() && !p.sort(ids, [&](size_t i, size_t j, int& cmp) noexcept {
          if (!work.take(4 * p.words)) return false;
          const auto& a = contacts[i];
          const auto& b = contacts[j];
          cmp = p.compare(a.parent, b.parent);
          if (!cmp) cmp = p.compare(a.a, b.a);
          if (!cmp) cmp = p.compare(a.b, b.b);
          if (!cmp) cmp = p.compare(a.sibling, b.sibling);
          return true;
        })) return false;
    for (size_t i = 0; i < ids.size() && i < bound; ++i)
      if (!p.reopen(contacts[ids[i]])) return false;
    info.added = p.splits.size() - info.splits;
    return true;
  }

  bool splice(stats& info) noexcept {
    // Index precisely the frozen language. The deterministic full response
    // of two children also determines their parent state, so an unordered
    // pair of state IDs is a complete key for a production.
    lookup states{job}, rules{job};
    const auto state = [&](size_t m, const uint64_t* v, uint64_t cost,
                           size_t next, size_t& id) noexcept {
      if (!work.take(2 * p.width)) return false;
      const auto hash = pair_hash(pair_hash(m, cost), digest(v, p.width));
      return states.intern(hash, next, [&](size_t i) noexcept {
        return rows[i].label == m && rows[i].cost == cost && equal(profile(i), v, p.width);
      }, id);
    };
    const auto rule = [&](size_t x, size_t y, size_t next, size_t& id) noexcept {
      return rules.intern(pair_hash(x, y), next, [&](size_t k) noexcept {
        return links[k].a == x && links[k].b == y;
      }, id);
    };
    for (auto i : order) {
      const auto& r = rows[i];
      size_t id{};
      if (!state(r.label, profile(i), r.cost, i, id) || id != i) return p.invalid("duplicate live state");
      for (size_t k = r.head; k != nil; k = links[k].next)
        if (!rule(links[k].a, links[k].b, k, id) || id != k) return p.invalid("duplicate frozen rule");
    }
    const auto add = [&](size_t parent, size_t x, size_t y) noexcept {
      if (!work.take(p.words)) return false;
      if (p.compare(rows[x].label, rows[y].label) > 0) { const auto z = x; x = y; y = z; }
      size_t k{};
      if (!rule(x, y, links.size(), k)) return false;
      if (k < links.size()) return true;
      if (!p.push(links, choice{x, y, rows[parent].head})) return false;
      rows[parent].head = k;
      return true;
    };

    const auto admit = [&](size_t i, size_t x, size_t y, size_t s,
                           const uint64_t* z, uint64_t cost) noexcept {
      size_t m{}, child{};
      if (!p.unite(rows[x].label, rows[s].label, m) || !state(m, z, cost, rows.size(), child))
        return false;
      if (child == rows.size() && !make(m, z, cost, true)) return false;
      return add(child, x, s) && add(i, child, y);
    };
    const auto all = [](size_t, size_t, size_t, bool& skip) noexcept { skip = false; return true; };
    if (!rotations(info, all, admit)) return false;
    info.joins = info.tested + info.cache_misses;
    return recount(info);
  }

  template<class Known, class Admit>
  bool rotations(stats& info, Known known, Admit admit) noexcept {
    // A replacement child's response depends only on the two frozen
    // children. Direct-mapped collisions are harmless cache evictions.
    size_t slots = 1;
    while (slots < 65536 && slots < 1024 * 1024 / p.width && 2 * slots <= order.size() * 4)
      slots *= 2;
    buffer<cached> cache{memory, true};
    buffer<uint64_t> vectors{memory, true};
    if (!p.resize(cache, slots) || !p.resize(vectors, p.width * slots)) return false;
    const auto rotate = [&](size_t i, size_t x, size_t y, size_t s) noexcept {
      ++info.oriented;
      bool skip{};
      if (!known(x, y, s, skip)) return false;
      if (skip) return true;
      ++info.tested;
      const auto a = x < s ? x : s, b = x < s ? s : x;
      const auto slot = pair_hash(a, b) & (slots - 1);
      auto& c = cache[slot];
      auto z = vectors.data() + p.width * slot;
      if (c.a != a || c.b != b) {
        ++info.cache_misses;
        c.a = a;
        c.b = b;
        if (!p.fitch(profile(a), profile(b), z, rows[a].cost, rows[b].cost, c.cost)) return false;
      } else {
        ++info.cache_hits;
      }
      uint64_t cost{};
      if (!p.fitch(z, profile(y), tmp.data(), c.cost, rows[y].cost, cost)) return false;
      if (cost != rows[i].cost) return true;
      if (!work.take(p.width)) return false;
      if (!equal(tmp.data(), profile(i), p.width)) return true;
      ++info.accepted;
      return admit(i, x, y, s, z, c.cost);
    };
    if (!each_contact([&](size_t i, size_t x, size_t y, size_t s) noexcept {
          return rotate(i, x, y, s) && rotate(i, y, x, s);
        })) return false;
    return true;
  }

  // Later rounds need only the projected splits. A successful response
  // test has no further effect when both predicted named splits are
  // already present. Query by the unordered child labels before joining.
  bool repeat(stats& info) noexcept {
    if (!project()) return false;
    const auto before = p.splits.size();
    lookup index{job};
    buffer<choice> named{memory, true};
    const auto add = [&](size_t m, size_t x, size_t y) noexcept {
      if (y < x) { const auto z = x; x = y; y = z; }
      size_t id{};
      if (!index.intern(pair_hash(x, y), named.size(), [&](size_t k) noexcept {
            return named[k].a == x && named[k].b == y;
          }, id)) return false;
      if (id < named.size()) return named[id].next == m || p.invalid("inconsistent named split");
      return p.push(named, choice{x, y, m});
    };
    for (size_t m = p.n; m < p.clades.size(); ++m) {
      if (!work.take()) return false;
      for (size_t k = p.clades[m].head; k != nil; k = p.splits[k].next)
        if (!add(m, p.splits[k].a, p.splits[k].b)) return false;
    }
    const auto find = [&](size_t x, size_t y, size_t& id) noexcept {
      if (y < x) { const auto z = x; x = y; y = z; }
      return index.find(pair_hash(x, y), [&](size_t k) noexcept {
        return named[k].a == x && named[k].b == y;
      }, id);
    };
    const auto known = [&](size_t x, size_t y, size_t s, bool& skip) noexcept {
      size_t a{}, b{};
      if (!find(rows[x].label, rows[s].label, a)) return false;
      if (a == nil) { skip = false; return true; }
      if (!find(named[a].next, rows[y].label, b)) return false;
      skip = b != nil;
      return true;
    };
    const auto admit = [&](size_t i, size_t x, size_t y, size_t s, const uint64_t*, uint64_t) noexcept {
      const auto a = rows[x].label, b = rows[y].label, c = rows[s].label, m = rows[i].label;
      size_t z{};
      return p.unite(a, c, z) && p.insert(z, a, c) && p.insert(m, z, b) &&
             add(z, a, c) && add(m, z, b);
    };
    if (!rotations(info, known, admit)) return false;
    info.added = p.splits.size() - before;
    return true;
  }

  bool save(const char* suffix) noexcept {
    return job.artifact(suffix, [&](byte_sink out) noexcept {
      if (!out.write("state\tmask\tnamed_count\tchildren\n")) return false;
      for (auto i : order) {
        const auto& r = rows[i];
        p.digits.clear();
        if (!work.take(p.words) || !math.decimal(r.count, p.digits) ||
            !write_uint(out, r.serial) || !out.write("\t") || !write_mask(out, p.mask(r.label), p.words) ||
            !out.write("\t") || !out.write({p.digits.data(), p.digits.size()}) || !out.write("\t"))
          return false;
        if (r.head == nil && !out.write("-")) return false;
        for (auto k = r.head; k != nil; k = links[k].next) {
          if (!work.take() || (k != r.head && !out.write(",")) ||
              !write_uint(out, rows[links[k].a].serial) || !out.write("/") ||
              !write_uint(out, rows[links[k].b].serial)) return false;
        }
        if (!out.write("\n")) return false;
      }
      return out.flush();
    });
  }

  bool materialize(const char* suffix, const stats& info, hash_text& pin) noexcept {
    // Select a tree using as many splice-only productions as possible.
    // Mark its unique named occurrences before assigning postorder IDs.
    rows[winner].witness = 0;
    for (size_t k = order.size(); k--;) {
      const auto& r = rows[order[k]];
      if (!work.take()) return false;
      if (r.witness == nil || r.best == nil) continue;
      const auto split = links[r.best];
      if (rows[split.a].witness != nil || rows[split.b].witness != nil)
        return p.invalid("repeated witness clade");
      rows[split.a].witness = rows[split.b].witness = 0;
    }
    sampled_tree t{memory};
    t.score = info.score;
    if (!p.resize(t.children, p.n)) return false;
    for (auto i : order) {
      if (!work.take()) return false;
      auto& r = rows[i];
      if (r.witness == nil) continue;
      if (r.label < p.n) { r.witness = r.label; continue; }
      const auto split = links[r.best];
      r.witness = t.children.size();
      if (!p.push(t.children, dag_pair{rows[split.a].witness, rows[split.b].witness})) return false;
    }
    const topology_bound_input input{p.columns.data(), p.columns.size(), p.n};
    if (!job.artifact(suffix, [&](byte_sink out) noexcept {
          return write_sample(out, job.source, p.tips, input, t, memory, work, err);
        })) return false;
    // Reload the actual protobuf and check literal mutation cost, names
    // and reference. The serializer independently recomputes scalar Fitch.
    graph tree{};
    path file{};
    buffer<uint64_t> ranks{memory, true};
    uint64_t total{}, ua{};
    return join_path(file, suffix) && job.load(file, tree, pin) &&
           topology_intake::collect_leaves(tree, true, ranks, work, err) &&
           topology_intake::same_observations(job.source, p.tips, tree, ranks, work, err) &&
           topology_intake::check_routes(tree, memory, work, &total, &ua, err) &&
           (total == info.score || p.invalid("literal expansion witness score differs"));
  }
  bool join_path(path& file, const char* suffix) noexcept {
    return family_commands::join(file, job.dir, suffix, err);
  }

  // Forget only the response labels on accepted rules. Re-solving this
  // projected grammar can exploit state pairs missed by local splicing.
  bool project() noexcept {
    p.splits.clear();
    p.parents = 0;
    if (!work.take(p.clades.size())) return false;
    for (auto& m : p.clades) m.head = nil;
    for (auto i : order) {
      const auto& r = rows[i];
      if (!work.take()) return false;
      for (auto k = r.head; k != nil; k = links[k].next)
        if (!p.insert(r.label, rows[links[k].a].label, rows[links[k].b].label)) return false;
    }
    return true;
  }
};

#include "topology_family_menu_expansion.inc"

bool expansion_pool::execute() noexcept {
  if (job.opts.menus) return menu_expansion{*this}.execute();
  if (!prepare() || !job.artifact("/founder-inputs.tsv", [&](byte_sink out) noexcept {
        return manifest(out);
      })) return false;
  auto& initial = phases[0];
  auto& wave = phases[1];
  auto& exact = phases[2];
  auto& projected = phases[3];
  initial.panel = "nni";
  wave.panel = "wave-1";
  exact.panel = "splice";
  projected.panel = "reprice";
  stats second{"wave-2"};
  hash_text repriced_pin{}, second_pin{};
  const auto contains = [&](const stats& parent, const stats& child) noexcept {
    if (child.score < parent.score) return true;
    int cmp{};
    if (!math.compare(parent.count, child.count, cmp)) return false;
    return (child.score == parent.score && cmp <= 0) || invalid("lost accepted founder topologies");
  };
  {
    price_chart chart{*this};
    if (!chart.solve(initial) || !chart.reopen(initial, UINT64_MAX)) return false;
  }
  {
    price_chart chart{*this};
    if (!chart.solve(wave) || !contains(initial, wave) || !chart.save("/wave-1.tsv") ||
        !chart.reopen(wave, job.opts.second)) return false;
    if (job.opts.second) {
      price_chart other{*this};
      if (!other.solve(second) || !contains(wave, second) || !other.save("/wave-2.tsv") ||
          !other.materialize("/wave-2.pb", second, second_pin)) return false;
    }
    exact.score = wave.score;
    if (!chart.splice(exact) || !contains(wave, exact) || !chart.save("/splice.tsv") ||
        !chart.materialize("/witness.pb", exact, witness) || !chart.project()) return false;
    exact.parents = parents;
    exact.splits = splits.size();
    exact.added = exact.rules - wave.rules;
  }
  stats final{};
  hash_text final_pin{};
  buffer<stats> iterations{memory, true};
  bool fixed{};
  for (size_t step = 1; step <= job.opts.iterations; ++step) {
    auto& current = step == 1 ? projected : iterations[step - 2];
    const auto& prior = step == 1 ? exact : step == 2 ? projected : iterations[step - 3];
    price_chart chart{*this};
    if (!chart.solve(current) || !contains(prior, current)) return false;
    if (step == 1) {
      if (!chart.save("/reprice.tsv") ||
          !chart.materialize("/reprice.pb", projected, repriced_pin)) return false;
    } else {
      int cmp{};
      if (!math.compare(current.count, prior.count, cmp)) return false;
      // The old language is contained at unchanged score. Equal cardinality
      // thus implies equality of the languages and all their live rules.
      fixed = current.score == prior.score && !cmp;
    }
    if (fixed || step == job.opts.iterations) {
      final = current;
      if (step > 1 && (!chart.save("/closure.tsv") ||
                       !chart.materialize("/closure.pb", final, final_pin))) return false;
      break;
    }
    stats next{};
    if (!chart.repeat(next) || !push(iterations, next)) return false;
  }
  if (!iterations.empty() && !job.artifact("/iterations.tsv", [&](byte_sink out) noexcept {
        if (!out.write("iteration\toriented\ttested\tadmitted\tadded\tcache_hits\tcache_misses"
                       "\tparents\tsplits\tjoins\tpeak\tdominated\tbest\toptimum\tlive_states"
                       "\tlive_rules\troots\n")) return false;
        const auto number = [&](uint64_t x) noexcept { return out.write("\t") && write_uint(out, x); };
        size_t k = 1;
        for (const auto& s : iterations) {
          digits.clear();
          if (!math.decimal(s.count, digits) || !write_uint(out, ++k) || !number(s.oriented) ||
              !number(s.tested) || !number(s.accepted) || !number(s.added) ||
              !number(s.cache_hits) || !number(s.cache_misses) || !number(s.parents) ||
              !number(s.splits) || !number(s.joins) || !number(s.peak) || !number(s.dominated) ||
              !number(s.score) || !out.write("\t") || !out.write({digits.data(), digits.size()}) ||
              !number(s.states) || !number(s.rules) || !number(s.roots) || !out.write("\n")) return false;
        }
        return out.flush();
      })) return false;

  if (!job.artifact("/expansion.tsv", [&](byte_sink out) noexcept {
        if (!out.write("panel\tparents\tsplits\tjoins\tpeak\tdominated\tbest\toptimum\tlive_states"
                       "\tlive_rules\tcontacts\tadded\ttested\taccepted\tnovel\troots\n")) return false;
        const auto emit = [&](const stats& s) noexcept {
          const auto number = [&](uint64_t x) noexcept { return out.write("\t") && write_uint(out, x); };
          digits.clear();
          return math.decimal(s.count, digits) && out.write(s.panel) && number(s.parents) &&
                 number(s.splits) && number(s.joins) && number(s.peak) && number(s.dominated) &&
                 number(s.score) && out.write("\t") && out.write({digits.data(), digits.size()}) &&
                 number(s.states) && number(s.rules) && number(s.contacts) && number(s.added) &&
                 number(s.tested) && number(s.accepted) && number(s.novel) && number(s.roots) &&
                 out.write("\n");
        };
        for (const auto& s : phases) if (!emit(s)) return false;
        return (!job.opts.second || emit(second)) && out.flush();
      })) return false;
  return job.artifact("/RESULT.json", [&](byte_sink out) noexcept {
    json_writer j{out};
    j.object().field("schema", "larch3.founder-expansion.v1")
        .field("scope", "restricted_named_split_repricing")
        .field("global_coverage", false)
        .field("complete", true)
        .field("source_sha256", job.pin)
        .field("reference_sha256", reference)
        .field("observations_sha256", obs)
        .field("leaves", n)
        .field("active_sites", active)
        .field("founders", founders)
        .field("second", job.opts.second)
        .field("cache_hits", exact.cache_hits)
        .field("cache_misses", exact.cache_misses)
        .field("novel", exact.novel)
        .field("splice_score", exact.score)
        .field("splice_witness_sha256", witness)
        .field("reprice_score", projected.score)
        .field("reprice_witness_sha256", repriced_pin)
        .field("iteration_limit", job.opts.iterations)
        .field("iterations", iterations.size() + 1)
        .field("fixed_point", fixed)
        .field("score", final.score)
        .field("witness", iterations.empty() ? "reprice.pb" : "closure.pb")
        .field("witness_sha256", iterations.empty() ? repriced_pin : final_pin);
    const auto count = [&](const char* name, natural value) noexcept {
      digits.clear();
      if (!math.decimal(value, digits)) return false;
      j.key(name).string({digits.data(), digits.size()});
      return true;
    };
    if (!count("splice_count", exact.count) || !count("reprice_count", projected.count) ||
        !count("named_count", final.count)) return false;
    if (job.opts.second) {
      j.field("second_score", second.score).field("second_witness_sha256", second_pin);
      if (!count("second_count", second.count)) return false;
    }
    return job.ranks(j, tips) && j.end().finish_line();
  });
}

}  // namespace

bool run::expansion() noexcept {
  expansion_pool pool{*this};
  return pool.execute();
}

}  // namespace matsen::larch3::family_commands
