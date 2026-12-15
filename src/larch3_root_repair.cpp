#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {
namespace {
using plateau_detail::layout_node;
using plateau_detail::mask_entry;

bool fits(row_span span, size_t size) noexcept {
  return span.begin <= size && span.count <= size - span.begin;
}

// A changed join may temporarily need more than two marks. It is never a
// chart reply. Only its original-coordinate message is exposed to join().
// Keep the effective support separately for the entire reconstructed trace.
struct checkpoint {
  problem& p;
  const size_t rows{p.rows.size()}, masks{p.masks.size()}, children{p.children.size()};
  ~checkpoint() {
    p.rows.resize(rows, p.err);
    p.masks.resize(masks, p.err);
    p.children.resize(children, p.err);
  }
};

struct binding { uint64_t trial{none}, replacement{}; bool used{}; };
struct frame { uint64_t row{}; size_t first{}, next{}; bool changed{}; };

struct builder {
  problem& p;
  buffer<layout_node>& layouts;
  buffer<uint64_t>& links;
  memory_budget& memory{p.memory};
  plateau_detail::meter& work{p.work};
  error& err{p.err};
  join_table table{p};
  buffer<uint64_t> bit{memory,true}, reach{memory,true}, order{memory,true};
  buffer<binding> updates{memory,true};
  buffer<frame> stack{memory,true};
  buffer<uint64_t> branch{memory,true}, selected{memory,true}, queue{memory,true};
  buffer<mask_entry> message{memory,true};
  buffer<uint8_t> seen{memory,true};

  // The slot's alternatives have identical terminal cover, in increasing
  // child-partition order. A contact is a particular edge *of that slot*.
  bool edge(size_t slot, uint64_t child, uint64_t& mark) noexcept {
    const auto choices = p.slots[slot];
    size_t lo{}, hi = choices.count;
    while (lo < hi) {
      if (!work.take()) return false;
      const auto mid = lo + (hi - lo) / 2;
      const auto& a = p.alternatives[choices.begin + mid];
      if (child == a.child) { mark = a.mark; return true; }
      if (child < a.child) hi = mid;
      else lo = mid + 1;
    }
    return p.invalid("repair child is not an alternative of the named slot");
  }

  bool validate() noexcept {
    if (!p.source.input || p.leaves.empty() || p.nodes.size() != p.order.size() ||
        p.roots.empty() || p.rows.empty())
      return p.invalid("repair requires a complete named chart");
    if (!work.take(p.nodes.size() * 2 + p.slots.size() + p.rows.size()) ||
        !bit.resize(p.nodes.size(), err) || !order.resize(p.nodes.size(), err) ||
        !updates.resize(p.slots.size(), err) || !reach.resize(p.rows.size(), err)) return false;
    for (size_t i = 0; i < p.order.size(); ++i) {
      const auto v = p.order[i];
      if (v >= order.size() || order[v]) return p.invalid("invalid repair partition order");
      order[v] = i + 1;
    }
    for (size_t v = 0; v < p.nodes.size(); ++v) {
      const auto& node = p.nodes[v];
      const auto slots = node.slots;
      if (!fits(slots, p.slots.size())) return p.invalid("invalid repair slot range");
      if (node.rank != none) {
        if (slots.count || node.rank >= p.leaves.size() ||
            p.leaves[node.rank] >= p.source.order.size() || p.source.degree(p.leaves[node.rank]))
          return p.invalid("invalid repair terminal");
        continue;
      }
      if (slots.count < 2) return p.invalid("repair partition does not split its cover");
      for (size_t s = 0; s < slots.count; ++s) {
        const auto choices = p.slots[slots.begin + s];
        if (!choices.count || !fits(choices, p.alternatives.size()))
          return p.invalid("invalid repair alternative range");
        if (!work.take(choices.count)) return false;
        uint64_t previous{};
        for (size_t i = 0; i < choices.count; ++i) {
          const auto& a = p.alternatives[choices.begin + i];
          if (a.child >= order.size() || order[a.child] >= order[v] ||
              (i && previous >= a.child) || (a.mark != none && a.mark >= p.stats.marks))
            return p.invalid("invalid repair alternative");
          previous = a.child;
        }
      }
    }
    // A bit is an index only. Collisions past 64 distinct patch parents
    // cause extra descents, never acceptance of a different parent.
    size_t assigned{};
    for (const auto& change : p.patches) {
      if (!work.take()) return false;
      if (change.parent >= p.nodes.size() || change.slot >= p.nodes[change.parent].slots.count ||
          change.replacement >= p.rows.size()) return p.invalid("invalid repair patch index");
      if (!bit[change.parent]) bit[change.parent] = uint64_t{1} << (assigned++ % 64);
    }
    // Check the cached support bottom up. During trials an untouched
    // subtree then contributes its complete support and exact message once.
    for (size_t i = 0; i < p.rows.size(); ++i) {
      const auto& row = p.rows[i];
      if (row.node >= p.nodes.size() || !fits(row.children, p.children.size()) ||
          !fits(row.masks, p.masks.size())) return p.invalid("invalid repair trace");
      const auto slots = p.nodes[row.node].slots;
      if (slots.count != row.children.count) return p.invalid("repair trace has wrong arity");
      if (!work.take(1 + row.children.count + row.masks.count)) return false;
      int32_t previous{};
      for (size_t j = 0; j < row.masks.count; ++j) {
        const auto [site, mask] = p.masks[row.masks.begin + j];
        if (site <= previous || uint64_t(site) > p.source.input->reference_sequence.size ||
            !mask || mask > 15) return p.invalid("invalid repair sparse profile");
        previous = site;
      }
      reach[i] = bit[row.node];
      uint64_t support[2]{none,none};
      auto add = [&](uint64_t mark) {
        if (mark == none) return true;
        if (support[1] != none || support[0] == mark) return false;
        if (support[0] < mark) support[1] = mark;
        else { support[1] = support[0]; support[0] = mark; }
        return true;
      };
      for (size_t j = 0; j < slots.count; ++j) {
        const auto child = p.children[row.children.begin + j];
        if (child >= i) return p.invalid("repair child does not precede its trace");
        reach[i] |= reach[child];
        const auto& r = p.rows[child];
        uint64_t mark{};
        if (!edge(slots.begin + j, r.node, mark)) return false;
        if (!add(mark) || !add(r.marks[0]) || !add(r.marks[1]))
          return p.invalid("invalid contacts in cached repair trace");
      }
      if (row.marks[0] != support[0] || row.marks[1] != support[1])
        return p.invalid("repair support disagrees with cached edges");
    }
    return work.take(0);
  }

  bool price(uint64_t row, uint64_t& total, uint64_t& ua) noexcept {
    const auto& root = p.rows[row];
    if (!work.take(1 + root.masks.count)) return false;
    ua = 0;
    for (size_t i = 0; i < root.masks.count; ++i) {
      const auto [site, mask] = p.masks[root.masks.begin + i];
      ua += !(mask & p.source.reference(site));
    }
    if (!checked_add(root.cost, ua, total))
      return fail(err, errc::overflow, work.spent, "repair price overflow");
    return true;
  }

  bool baseline(uint64_t id, uint64_t& total, uint64_t& ua) noexcept {
    if (id >= reach.size() || p.rows[id].marks[0] != none)
      return p.invalid("repair needs an unmarked root response");
    if (!work.take(p.roots.size())) return false;
    bool found{};
    for (auto v : p.roots) found |= p.rows[id].node == v;
    if (!found) return p.invalid("repair starts below root");
    if (!price(id, total, ua)) return false;
    return total == p.rows[id].total || p.invalid("repair baseline disagrees with root price");
  }

  // Materialize the exact priced responses, before releasing trial scratch.
  // Root first, with literal leaf IDs. A grouped terminal remains one atom.
  bool emit(uint64_t root, bool check_marks = false) noexcept {
    queue.clear();
    seen.clear();
    layouts.clear();
    links.clear();
    if (!work.take(p.leaves.size()) || !seen.resize(p.leaves.size(), err) ||
        !queue.push(root, err)) return false;
    size_t tips{};
    unsigned used{};
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto& r = p.rows[queue[i]];
      const auto rank = p.nodes[r.node].rank;
      if (!work.take(1 + r.children.count)) return false;
      if (rank != none) {
        if (seen[rank]++) return p.invalid("repeated terminal in repair");
        ++tips;
      }
      if (!layouts.push({rank == none ? none : p.leaves[rank], links.size(), r.children.count}, err))
        return false;
      for (size_t j = 0; j < r.children.count; ++j) {
        const auto child = p.children[r.children.begin + j];
        if (check_marks) {
          uint64_t mark{};
          if (!edge(p.nodes[r.node].slots.begin + j, p.rows[child].node, mark)) return false;
          if (mark != none) {
            const auto& expected = p.rows[root].marks;
            const auto flag = mark == expected[0] ? 1u : mark == expected[1] ? 2u : 0u;
            if (!flag || (used & flag)) return p.invalid("unexpected contact in exact root trace");
            used |= flag;
          }
        }
        if (!links.push(queue.size(), err) || !queue.push(child, err)) return false;
      }
    }
    if (check_marks) {
      const auto& expected = p.rows[root].marks;
      if (used != ((expected[0] != none ? 1u : 0u) | (expected[1] != none ? 2u : 0u)))
        return p.invalid("missing contact in exact root trace");
    }
    return tips == p.leaves.size() || p.invalid("missing terminal in repair");
  }

  bool rejoin(const frame& f, uint64_t& id) noexcept {
    response row{};
    row.node = p.rows[f.row].node;
    row.children = {p.children.size(), branch.size() - f.first};
    if (!work.take(1 + row.children.count)) return false;
    selected.clear();
    for (size_t i = f.first; i < branch.size(); ++i)
      if (!selected.push(branch[i], err) || !p.children.push(branch[i], err)) return false;
    if (!table.join(selected, message, row.cost) || !work.take(message.size())) return false;
    row.masks = {p.masks.size(), message.size()};
    for (auto m : message) if (!p.masks.push(m, err)) return false;
    id = p.rows.size();
    return p.rows.push(row, err);
  }

  bool attempt(size_t trial, bool& accepted) noexcept {
    checkpoint reset{p};
    auto& q = p.offers[trial];
    q.total = q.ua = none;
    if (!q.count || q.count > 4 || q.count > p.cap.contacts || !fits(q.patches, p.patches.size()))
      return p.invalid("invalid repair recipe");
    for (size_t i = 0; i < q.count; ++i)
      if (q.marks[i] >= p.stats.marks || (i && q.marks[i] <= q.marks[i-1]))
        return p.invalid("invalid repair support indices");
    uint64_t before{}, exterior{};
    if (!baseline(q.baseline, before, exterior)) return false;
    size_t pending = q.patches.count;
    uint64_t active{};
    for (size_t j = 0; j < q.patches.count; ++j) {
      if (!work.take()) return false;
      const auto& patch = p.patches[q.patches.begin + j];
      auto& slot = updates[p.nodes[patch.parent].slots.begin + patch.slot];
      if (slot.trial == trial) return true; // competing replacements
      slot = {trial, patch.replacement};
      active |= bit[patch.parent];
    }
    uint64_t used{};
    const auto use = [&](uint64_t mark) {
      if (mark == none) return true;
      for (size_t i = 0; i < q.count; ++i) {
        if (q.marks[i] != mark) continue;
        const auto flag = uint64_t{1} << i;
        if (used & flag) return false;
        used |= flag;
        return true;
      }
      return false;
    };
    // Visit the actual replacement, so a descendant patch follows its
    // parent partition even when the path to that partition has changed.
    branch.clear();
    stack.clear();
    if (!stack.push({q.baseline}, err)) return false;
    while (!stack.empty()) {
      if (!work.take()) return false;
      auto& f = stack[stack.size() - 1];
      const auto& row = p.rows[f.row];
      if (f.next < row.children.count) {
        const auto j = f.next++;
        const auto slot = p.nodes[row.node].slots.begin + j;
        auto& patch = updates[slot];
        auto child = p.children[row.children.begin + j];
        if (patch.trial == trial) {
          if (patch.used) return true;
          patch.used = f.changed = true;
          --pending;
          child = patch.replacement;
        }
        const auto& r = p.rows[child];
        uint64_t mark{};
        if (!edge(slot, r.node, mark)) return false;
        if (!use(mark)) return true;
        if (reach[child] & active) {
          if (!stack.push({child, branch.size()}, err)) return false;
        } else {
          if (!use(r.marks[0]) || !use(r.marks[1])) return true;
          if (!branch.push(child, err)) return false;
        }
        continue;
      }
      uint64_t id = f.row;
      if (f.changed && !rejoin(f, id)) return false;
      if (!branch.resize(f.first, err) || !branch.push(id, err)) return false;
      const bool changed = f.changed;
      stack.pop();
      if (changed && !stack.empty()) stack[stack.size() - 1].changed = true;
    }
    if (pending || used != (uint64_t{1} << q.count) - 1) return true;
    if (branch.size() != 1) return p.invalid("repair has no unique root");
    if (!price(branch[0], q.total, q.ua)) return false;
    if (q.total < p.stats.total) {
      if (!emit(branch[0])) return false;
      p.stats.winner = trial;
      p.stats.total = q.total;
      p.stats.ua = q.ua;
    }
    accepted = true;
    return true;
  }

  // A bounded or filtered repair menu can omit a better trace already
  // paid for by the chart. Retain the incumbent on equal exact prices.
  bool finish() noexcept {
    auto& stats = p.stats;
    uint64_t best = none, value = stats.total;
    for (auto v : p.roots) {
      if (!work.take()) return false;
      if (v >= p.nodes.size()) return p.invalid("invalid repair root partition");
      const auto replies = p.nodes[v].replies;
      if (!fits(replies, p.rows.size())) return p.invalid("invalid repair root replies");
      for (size_t j = 0; j < replies.count; ++j) {
        if (!work.take()) return false;
        const auto id = replies.begin + j;
        const auto& r = p.rows[id];
        if (r.node != v || r.total == none) return p.invalid("invalid exact root price");
        const auto degree = uint64_t(r.marks[0] != none) + (r.marks[1] != none);
        if (degree <= p.cap.contacts && r.total < value) {
          best = id;
          value = r.total;
        }
      }
    }
    if (best == none) return stats.winner != none || emit(stats.baseline_row);
    uint64_t total{}, ua{};
    if (!price(best, total, ua)) return false;
    if (total != value) return p.invalid("exact trace disagrees with root price");
    if (!emit(best, true)) return false;
    stats.exact_row = best;
    stats.winner = none;
    stats.total = total;
    stats.ua = ua;
    return true;
  }

  bool run() noexcept {
    auto& stats = p.stats;
    stats.winner = stats.exact_row = none;
    stats.priced = stats.rejected = 0;
    if (!work.take(0) || !validate() || !baseline(stats.baseline_row, stats.total, stats.ua))
      return false;
    if (stats.total != stats.baseline) return p.invalid("incorrect no-contact repair baseline");
    if (!p.offers.empty() && !table.init()) return false;
    for (size_t i = 0; i < p.offers.size(); ++i) {
      bool accepted{};
      if (!attempt(i, accepted)) return false;
      if (accepted) ++stats.priced;
      else ++stats.rejected;
    }
    return finish() && work.take(0);
  }
};
} // namespace

bool repair(problem& p, buffer<layout_node>& layouts, buffer<uint64_t>& links) noexcept {
  builder b{p, layouts, links};
  if (b.run()) return true;
  layouts.clear();
  links.clear();
  return false;
}
} // namespace matsen::larch3::root_detail
