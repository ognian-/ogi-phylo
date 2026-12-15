#include "larch3_root_access.hpp"

#include <ogi/io/json_writer.hpp>

namespace matsen::larch3::root_detail {
namespace {

// Version 1 is advisory within a fixed, checked named observation basis.
// Terminal ranks are stable there. Node numbers, alternative offsets and
// marks are local to a single grammar. No fingerprint authorizes an edge.
uint64_t mix(uint64_t x) noexcept {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

lineage_id sum(lineage_id a, lineage_id b) noexcept {
  return {a.hi + b.hi, a.lo + b.lo}; // Two independent sums modulo 2^64.
}

lineage_id tagged(lineage_id value, uint64_t tag) noexcept {
  return {mix(value.hi ^ tag), mix(value.lo ^ tag)};
}

constexpr uint64_t leaf_tag = 0x4c45414600000000ULL, slot_tag = 0x534c4f5400000000ULL;
constexpr uint64_t rule_tag = 0x52554c4500000000ULL, port_tag = 0x504f525400000000ULL;
constexpr uint64_t edge_tag = 0x4544474500000000ULL;

struct signature {
  lineage_id cover{}, rule{};
  size_t tips{}; // Zero until this partition has been processed.
};

bool fits(row_span span, size_t size) noexcept {
  return span.count && span.begin <= size && span.count <= size - span.begin;
}

} // namespace

bool lineage(problem& p) noexcept { return lineage(p, nullptr); }

bool lineage(problem& p, buffer<lineage_id>* rules) noexcept {
  p.lineage.clear();
  const auto n = p.nodes.size(), m = p.alternatives.size();
  if (!n || !m || p.order.size() != n) return p.invalid("incomplete root lineage grammar");
  buffer<signature> nodes{p.memory,true};
  buffer<lineage_id> ids{p.memory,true};
  buffer<uint8_t> assigned{p.memory,true};
  if (!p.work.take(n) || !nodes.resize(n, p.err) ||
      !p.work.take(2*m) || !ids.resize(m, p.err) || !assigned.resize(m, p.err)) return false;
  size_t used{};
  for (auto v : p.order) {
    if (!p.work.take()) return false;
    if (v >= n || nodes[v].tips) return p.invalid("invalid root lineage order");
    const auto& node = p.nodes[v];
    const auto slots = node.slots;
    signature parent{};
    if (node.rank != none) {
      if (slots.count || node.rank >= p.leaves.size()) return p.invalid("invalid root lineage terminal");
      parent.cover = {mix(node.rank ^ 0x243f6a8885a308d3ULL), mix(node.rank ^ 0xa4093822299f31d0ULL)};
      parent.rule = tagged(parent.cover, leaf_tag);
      parent.tips = 1;
      nodes[v] = parent;
      continue;
    }

    // Add each disjoint cover once. Nonlinear mixing BEFORE adding the
    // parts distinguishes partitions of the same cover. Neither alternate
    // resolutions below a slot nor sibling permutations change the rule.
    if (slots.count < 2 || !fits(slots, p.slots.size())) return p.invalid("invalid root lineage rule");
    for (size_t j = 0; j < slots.count; ++j) {
      if (!p.work.take()) return false;
      const auto slot = p.slots[slots.begin+j];
      if (!fits(slot, m)) return p.invalid("invalid root lineage slot");
      const auto child = p.alternatives[slot.begin].child;
      if (child >= n || !nodes[child].tips || nodes[child].tips > p.leaves.size() - parent.tips)
        return p.invalid("invalid root lineage cover");
      const auto& part = nodes[child];
      parent.cover = sum(parent.cover, part.cover);
      parent.tips += part.tips;
      parent.rule = sum(parent.rule, tagged(part.cover, slot_tag));
    }
    parent.rule = tagged(parent.rule, rule_tag ^ slots.count);

    // The slot cover identifies exactly one port of this parent. A
    // formerly missing edge keeps its identity when it becomes historical.
    for (size_t j = 0; j < slots.count; ++j) {
      if (!p.work.take()) return false;
      const auto slot = p.slots[slots.begin+j];
      const auto& part = nodes[p.alternatives[slot.begin].child];
      const auto port = tagged(sum(parent.rule, tagged(part.cover, slot_tag)), port_tag);
      for (size_t k = 0; k < slot.count; ++k) {
        if (!p.work.take()) return false;
        const auto index = slot.begin+k;
        const auto a = p.alternatives[index];
        if (assigned[index] || a.child >= n || (a.mark != none && a.mark >= p.stats.marks))
          return p.invalid("invalid root lineage alternative");
        const auto& child = nodes[a.child];
        if (part.tips != child.tips || part.cover.hi != child.cover.hi || part.cover.lo != child.cover.lo)
          return p.invalid("root lineage slot changes cover");
        ids[index] = tagged(sum(port, child.rule), edge_tag);
        assigned[index] = 1;
        ++used;
      }
    }
    nodes[v] = parent;
  }
  if (used != m) return p.invalid("incomplete root lineage catalog");
  if (rules) {
    if (!p.work.take(n) || !rules->resize(n, p.err)) return false;
    for (size_t i = 0; i < n; ++i) (*rules)[i] = nodes[i].rule;
  }
  if (!p.work.take(0)) return false;
  ogi::swap(p.lineage, ids);
  return true;
}

bool lineage_trace(problem& p, ogi::io::json_writer& j) noexcept {
  if (p.lineage.size() != p.alternatives.size()) return p.invalid("missing root lineage catalog");
  if (!p.work.take(2)) return false;
  j.key("lineage").object().field("version", 1u).key("edges").array();
  for (size_t i = 0; i < p.lineage.size(); ++i) {
    if (!p.work.take(3)) return false;
    const auto mark = p.alternatives[i].mark;
    j.array();
    if (mark == none) j.null();
    else j.number(mark);
    j.number(p.lineage[i].hi).number(p.lineage[i].lo).end();
  }
  j.end().end();
  return p.work.take(0);
}

} // namespace matsen::larch3::root_detail
