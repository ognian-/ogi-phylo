#include "larch3_joint_pricing.hpp"

namespace matsen::larch3 {
namespace {
using namespace plateau_detail;

// An ordinary item names the literal. A synthetic item names a branching
// layout row under its original carrier. Children always follow the parent.
struct item {
  uint64_t id{}, carrier{none};
  row_span children{};
  uint64_t key{};
};

struct original {
  size_t begin{}, end{};
  uint64_t replacement{none};
  bool seen{};
};

// Match plateau_detail::publish's physical expansion, including replacements
// nested inside retained atoms. Refuse missing/duplicate tips before a hit can
// stand in for their subtree. The UA has one unchanged edge to the root.
bool expand(const tree& t, const buffer<layout_node>& layouts, const buffer<uint64_t>& links,
            const buffer<connector>& changes, buffer<item>& order, memory_budget& memory,
            topology_bound_meter& work, error& err) noexcept {
  const size_t n = t.order.size();
  const auto invalid = [&](uint64_t id) {
    return fail(err, errc::invalid_graph, id, "joint pricing received an invalid carrier partition");
  };
  if (!t.input || !n || t.input->nodes.size() != n || changes.empty()) return invalid(n);
  buffer<original> nodes{memory, true};
  buffer<uint8_t> seen{memory, true};
  if (!work.take(n) || !work.take(layouts.size()) || !nodes.resize(n, err) ||
      !seen.resize(layouts.size(), err) || !order.reserve(n, err)) return false;
  for (size_t i = 0; i < n; ++i) {
    auto& node = nodes[t.order[i]];
    node.begin = i;
    node.end = i + 1;
  }
  for (size_t i = n; i > 1; --i) {
    const auto id = t.order[i - 1];
    auto& parent = nodes[t.parents[id]];
    if (nodes[id].end > parent.end) parent.end = nodes[id].end;
  }
  for (const auto& c : changes) {
    if (!work.take()) return false;
    if (c.carrier >= n || c.carrier == t.ua || t.degree(c.carrier) < 2 ||
        nodes[c.carrier].replacement != none || c.root >= layouts.size()) return invalid(c.carrier);
    nodes[c.carrier].replacement = c.root;
  }
  if (!order.push({t.root}, err)) return false;
  size_t applied{};
  for (size_t i = 0; i < order.size(); ++i) {
    if (!work.take()) return false;
    const auto id = order[i].id;
    auto carrier = order[i].carrier;
    uint64_t layout = id;
    const auto first = order.size();
    if (carrier == none) {
      if (nodes[id].seen) return invalid(id);
      nodes[id].seen = true;
      layout = nodes[id].replacement;
      if (layout == none) {
        for (size_t j = 0; j < t.degree(id); ++j)
          if (!work.take() || !order.push({t.child(id, j)}, err)) return false;
        order[i].children = {first, order.size() - first};
        continue;
      }
      ++applied;
      carrier = id;
    }
    const auto& group = layouts[layout];
    if (seen[layout] || group.atom != none || group.count < 2 || group.first > links.size() ||
        group.count > links.size() - group.first) return invalid(layout);
    seen[layout] = 1;
    for (size_t j = 0; j < group.count; ++j) {
      if (!work.take()) return false;
      const auto child = links[group.first + j];
      if (child >= layouts.size() || seen[child]) return invalid(child);
      const auto& branch = layouts[child];
      const auto atom = branch.atom;
      if (atom == none) {
        if (!order.push({child, carrier}, err)) return false;
      } else {
        if (branch.count || atom >= n || nodes[atom].begin <= nodes[carrier].begin ||
            nodes[atom].begin >= nodes[carrier].end) return invalid(atom);
        seen[child] = 1;
        if (!order.push({atom}, err)) return false;
      }
    }
    order[i].children = {first, group.count};
  }
  if (applied != changes.size()) return invalid(applied);
  if (!work.take(n)) return false;
  for (size_t i = 0; i < n; ++i)
    if (!t.degree(i) && !nodes[i].seen) return invalid(i);
  return true;
}

struct votes { uint64_t present{}, support[4]{}; };
} // namespace

joint_pricer::joint_pricer(const tree& t, memory_budget& m, topology_bound_meter& w,
                           error& e, joint_bundle_pricing p, uint64_t limit,
                           joint_profile_bank* shared) noexcept
    : initial{t}, memory{m}, work{w}, err{e}, mode{p},
      storage{limit < (m.limit() - m.current()) / 4 ? limit : (m.limit() - m.current()) / 4},
      session{p == joint_bundle_pricing::direct ? nullptr : shared} {
  if (mode == joint_bundle_pricing::direct) reuse_policy = "direct";
  else if (session && !session->adaptive) reuse_policy = "persistent";
  else if (session && session->pending) {
    observation = session->observation;
    observed = true;
    session->pending = false;
  }
}

void joint_pricer::release() noexcept {
  retained = pool{storage};
  memory.uncharge(reserved);
  reserved = 0;
}

void joint_pricer::reset_session() noexcept {
  session->retained = pool{session->storage};
  session->original = joint_profile_bank::basis{session->storage};
  ticket = prior_rows = persistent_bytes = 0;
  ++persistent_resets;
}

bool joint_pricer::schedule() noexcept {
  if (!session || !session->adaptive) return true;
  if (scheduled) {
    // A caller can interleave two live pricers. Never disturb the newer
    // writer's contents when an older request resumes with an expired lease.
    if (!ticket || ticket != session->serial) {
      session = nullptr;
      reuse_policy = "local";
      ticket = prior_rows = persistent_bytes = 0;
      leaf_keys = buffer<uint64_t>{memory, true};
    }
    return true;
  }
  const uint64_t cost = 1 + (observed ? sizeof(observation.bytes) : 0);
  if (!work.take(cost)) return false;
  persistent_work += cost;
  bank_work += cost;
  scheduled = true;
  bool repeat = observed && session->age;
  if (repeat) {
    for (size_t i = 0; i < sizeof(observation.bytes); ++i)
      if (observation.bytes[i] != session->last.bytes[i]) { repeat = false; break; }
  }
  if (repeat) {
    if (session->age != none) ++session->age;
    reuse_policy = session->retained.rows.empty() ? "promote" : "reuse";
  } else {
    // The first observation cannot demonstrate cross-request reuse. Pay
    // only for local pricing. A repeated literal earns a retained bank on
    // the next request, without copying or retaining this local bank.
    session->last = observation;
    session->age = observed ? 1 : 0;
    if (session->bytes()) {
      if (session->serial != none) ++session->serial;
      reset_session();
    }
  }
  reuse_age = session->age;
  if (!repeat) session = nullptr;
  return true;
}

bool joint_pricer::bind() noexcept {
  if (ticket && ticket == session->serial) return true;
  // Sequential requests may interleave. A different writer invalidates our
  // local map even if the old and new graph happen to occupy the same address.
  if (session->serial >= none - 1) {
    session->serial = none;
    return fail(err, errc::overflow, work.used, "joint pricing session counter overflow");
  }
  ++session->serial;
  const bool first = !ticket;
  const auto n = initial.order.size();
  if (!initial.input || !n || initial.input->nodes.size() != n)
    return fail(err, errc::invalid_graph, n, "joint pricing requires a complete literal");
  if (!work.take(n) || !leaf_keys.resize(n, err)) return false;
  const auto& g = *initial.input;
  auto& basis = session->original;
  const auto rid = g.reference_id, ref = g.reference_sequence;
  // Names are deliberately excluded. Under the fixed reference and unit
  // costs a tip's complete numeric message is its sparse absolute genotype.
  // Referencing the message twice in a tuple still casts two separate votes.
  // expand() checks the full named occurrence cover on EVERY price.
  for (;;) {
    const bool populate = basis.head.empty();
    if (!work.take(rid.size) || !work.take(ref.size)) return false;
    if (populate) {
      if (!work.take(n) || !basis.head.resize(n, err)) return false;
      basis.reference_id_bytes = rid.size;
      const text_ref binding[]{rid, ref};
      for (const auto text : binding)
        for (size_t j = 0; j < text.size; ++j)
          if (!basis.text.push(g.strings[text.offset + j], err)) return false;
    } else {
      if (basis.reference_id_bytes != rid.size || basis.text.size() - rid.size != ref.size ||
          !g.text_equal(rid, {basis.text.data(), size_t(rid.size)}) ||
          !g.text_equal(ref, {basis.text.data() + rid.size, size_t(ref.size)})) {
        reset_session();
        continue;
      }
      if (!work.take(basis.leaves.size())) return false;
      for (auto& leaf : basis.leaves) leaf.seen = 0;
    }
    size_t found{};
    bool mismatch{};
    for (const auto id : initial.order) {
      if (!work.take()) return false;
      if (initial.degree(id)) continue;
      const auto row = initial.leaf_rows[id];
      // Sample up to five coordinates to select a bucket. Always compare
      // complete (original position, mask) sequences, even on a unique hit.
      uint64_t hash = (1469598103934665603ULL ^ row.count) * 1099511628211ULL;
      for (size_t j = 0; j < row.count && j < 5; ++j) {
        if (!work.take()) return false;
        const auto i = row.count <= 5 ? j : ((row.count - 1) * j) / 4;
        const auto a = initial.leaf_masks[row.begin + i];
        hash = (hash ^ ((uint64_t(a.site) << 4) | a.mask)) * 1099511628211ULL;
      }
      auto& head = basis.head[hash % basis.head.size()];
      uint64_t key = none;
      for (auto k = head; k; k = basis.leaves[k - 1].next) {
        if (!work.take()) return false;
        const auto old = basis.leaves[k - 1].masks;
        if (old.count != row.count) continue;
        if (!work.take(row.count)) return false;
        size_t i{};
        for (; i < row.count; ++i) {
          const auto a = basis.masks[old.begin + i], b = initial.leaf_masks[row.begin + i];
          if (a.site != b.site || a.mask != b.mask) break;
        }
        if (i == row.count) { key = k - 1; break; }
      }
      if (key == none) {
        if (!populate) { mismatch = true; break; }
        key = basis.leaves.size();
        if (!work.take(row.count) ||
            !basis.leaves.push({{basis.masks.size(), row.count}, head}, err)) return false;
        for (size_t i = 0; i < row.count; ++i)
          if (!basis.masks.push(initial.leaf_masks[row.begin + i], err)) return false;
        head = basis.leaves.size();
      }
      auto& leaf = basis.leaves[key];
      if (populate) ++leaf.multiplicity;
      else if (++leaf.seen > leaf.multiplicity) { mismatch = true; break; }
      leaf_keys[id] = key;
      ++found;
    }
    if (populate) basis.tips = found;
    if (!mismatch && found == basis.tips) break;
    reset_session();
  }
  ticket = session->serial;
  prior_rows = first ? session->retained.rows.size() : 0;
  return work.take(0);
}

bool joint_pricer::evaluate(pool& bank, bool cache, const buffer<layout_node>& layouts,
    const buffer<uint64_t>& links, const buffer<connector>& changes,
    uint64_t& total, uint64_t& actual_ua) noexcept {
  buffer<item> order{memory, true};
  if (!expand(initial, layouts, links, changes, order, memory, work, err)) return false;
  const auto n = initial.order.size();
  const bool persistent = cache && session;
  const size_t base = persistent ? session->original.leaves.size() : n;
  if (cache && bank.head.empty() && (!work.take(n) || !bank.head.resize(n, err))) return false;
  buffer<votes> counts{memory, true};
  buffer<int32_t> touched{memory, true};
  const auto columns = initial.input->reference_sequence.size;
  const auto overflow = [&]() {
    return fail(err, errc::overflow, work.used, "joint profile score overflow");
  };
  // Leaf keys are local or rebound IDs. Larger keys address completed rows
  // of this one pool. Hashes choose buckets only. The entire ordered tuple is
  // compared before any reuse, including arity and every leaf message.
  for (size_t i = order.size(); i; --i) {
    auto& node = order[i - 1];
    const auto [first, degree] = node.children;
    if (!degree) { node.key = persistent ? leaf_keys[node.id] : node.id; continue; }
    if (!work.take(1 + degree)) return false;
    size_t bucket{};
    if (cache) {
      uint64_t hash = 1469598103934665603ULL;
      for (size_t j = 0; j < degree; ++j)
        hash = (hash ^ order[first + j].key) * 1099511628211ULL;
      bucket = hash % bank.head.size();
      bool hit{};
      for (auto k = bank.head[bucket]; k; k = bank.rows[k - 1].next) {
        if (!work.take()) return false;
        const auto tuple = bank.rows[k - 1].children;
        if (tuple.count != degree) continue;
        size_t j{};
        for (; j < degree; ++j) {
          if (!work.take()) return false;
          if (bank.keys[tuple.begin + j] != order[first + j].key) break;
        }
        if (j != degree) continue;
        node.key = base + k - 1;
        if (persistent && k <= prior_rows) ++persistent_hits;
        hit = true;
        break;
      }
      if (hit) { ++bank_hits; continue; }
      ++bank_misses;
    }

    // Child messages store every coordinate whose minimizing set is not
    // exactly the singleton reference. The aggregate baseline includes ALL
    // child costs, including sites where the parent mask returns to reference.
    // The omitted coordinates vote unanimously for reference and add zero.
    profile row{};
    row.children = {bank.keys.size(), degree};
    row.masks.begin = bank.masks.size();
    touched.clear();
    for (size_t j = 0; j < degree; ++j) {
      const auto key = order[first + j].key;
      if (cache && !bank.keys.push(key, err)) return false;
      const auto cells = key < base ? initial.leaf_rows[order[first + j].id] : bank.rows[key - base].masks;
      if (key >= base && !checked_add(row.baseline, bank.rows[key - base].baseline, row.baseline))
        return overflow();
      if (cells.count && counts.empty() &&
          (!work.take(columns) || !counts.resize(size_t(columns), err))) return false;
      const auto& masks = key < base ? initial.leaf_masks : bank.masks;
      for (size_t p = 0; p < cells.count; ++p) {
        if (!work.take()) return false;
        const auto [site, mask] = masks[cells.begin + p];
        auto& dst = counts[size_t(site - 1)];
        if (!dst.present && !touched.push(site, err)) return false;
        ++dst.present;
        for (unsigned b = 0; b < 4; ++b) dst.support[b] += (mask >> b) & 1;
      }
    }
    // Hard k-ary unit Fitch. Binary refinement would change the score.
    for (const auto site : touched) {
      if (!work.take()) return false;
      auto& v = counts[size_t(site - 1)];
      const auto reference = initial.reference(site);
      uint64_t best{};
      uint8_t mask{};
      for (unsigned b = 0; b < 4; ++b) {
        const auto bit = uint8_t(1u << b);
        const auto count = v.support[b] + (bit == reference ? degree - v.present : 0);
        if (count > best) { best = count; mask = 0; }
        if (count == best) mask |= bit;
      }
      if (!checked_add(row.baseline, degree - best, row.baseline)) return overflow();
      if (mask != reference && !bank.masks.push({site, mask}, err)) return false;
      v = {};
    }
    row.masks.count = bank.masks.size() - row.masks.begin;
    if (cache) row.next = bank.head[bucket];
    node.key = base + bank.rows.size();
    if (!bank.rows.push(row, err)) return false;
    if (cache) bank.head[bucket] = bank.rows.size();
  }

  const auto& root = bank.rows[order[0].key - base];
  actual_ua = 0;
  for (size_t i = 0; i < root.masks.count; ++i) {
    if (!work.take()) return false;
    const auto [site, mask] = bank.masks[root.masks.begin + i];
    actual_ua += !(mask & initial.reference(site));
  }
  if (!checked_add(root.baseline, actual_ua, total)) return overflow();
  return work.take(0);
}

bool joint_pricer::price(const buffer<layout_node>& layout, const buffer<uint64_t>& links,
                         const buffer<connector>& changes, uint64_t& total) noexcept {
  total = ua = 0;
  err = {};
  if (!work.take(0) || !schedule()) return false;
  bool cached{};
  uint64_t candidate{}, root_edge{};
  if (mode != joint_bundle_pricing::direct && !disabled) {
    const auto start = work.used;
    if (session) {
      // The controller reserves this provider separately from request memory.
      const auto ready = bind();
      persistent_work += work.used - start;
      if (ready) cached = evaluate(session->retained, true, layout, links, changes,
                                   candidate, root_edge);
      bank_bytes = session->peak_bytes();
      persistent_bytes = session->bytes();
    } else if (memory.charge(storage.limit() - reserved, err)) {
      // Local mode reserves at most a quarter of the initial free bytes.
      // Between calls charge only live bytes.
      reserved = storage.limit();
      cached = evaluate(retained, true, layout, links, changes, candidate, root_edge);
      bank_bytes = storage.peak();
      memory.uncharge(reserved - storage.current());
      reserved = storage.current();
    }
    bank_work += work.used - start;
    if (!cached) {
      // Discard any partial keys or masks. Work and time are never refunded.
      if (session) reset_session();
      else release();
      disabled = true;
      if (err.code != errc::resource_limit || work.stop != topology_bound_stop::none) return false;
      err = {};
    }
  }
  if (!cached || mode == joint_bundle_pricing::check) {
    if (!cached && mode != joint_bundle_pricing::direct) ++bank_fallbacks;
    const auto start = work.used;
    pool cold{memory};
    uint64_t direct{}, direct_ua{};
    const auto ok = evaluate(cold, false, layout, links, changes, direct, direct_ua);
    direct_work += work.used - start;
    if (!ok) {
      if (session && cached) reset_session();
      return false;
    }
    if (cached && (candidate != direct || root_edge != direct_ua)) {
      if (session) reset_session();
      return fail(err, errc::invalid_graph, work.used, "joint bank disagrees with cold TOTAL or UA");
    }
    candidate = direct;
    root_edge = direct_ua;
  }
  total = candidate;
  ua = root_edge;
  return true;
}
} // namespace matsen::larch3
