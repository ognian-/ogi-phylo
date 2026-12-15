#include "larch3_root_novelty.hpp"
#include "larch3_exchange_io.hpp"

#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
namespace {
using plateau_detail::meter;
using plateau_detail::none;
using plateau_detail::row_span;
namespace io = plateau::exchange_io;

uint64_t hash(const uint64_t* values, size_t count) noexcept {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0; i < count; ++i) h = (h ^ values[i])*1099511628211ULL;
  return h;
}

struct mapped { uint64_t cover{none}, rule{none}; };
struct counts { uint64_t parents{}, choices{}; };
struct contact { uint64_t parent{}, child{}; };

struct comparison {
  const novelty_bank& old;
  novelty_result& stats;
  memory_budget& memory;
  meter& work;
  error& err{work.problem};
  novelty_bank extra{memory};
  buffer<mapped> nodes{memory,true};
  buffer<counts> added{memory,true};
  buffer<contact> installed{memory,true};
  buffer<uint64_t> parts{memory,true}, names{memory,true};

  bool invalid(const char* reason) noexcept {
    return fail(err,errc::invalid_graph,0,reason);
  }

  template<class T, class Compare>
  bool sort(buffer<T>& data, Compare less) noexcept {
    if (data.size() < 2) return true;
    for (size_t n = data.size(); n; n >>= 1)
      if (!work.take(4*data.size())) return false;
    ogi::heap_sort_in_place(data.begin(),data.end(),less);
    return work.take(0);
  }

  // Both dictionaries use the same cover numbers. Hashes choose buckets
  // only. A hit always compares the complete, canonical vector of ranks
  // for a cover or child-cover numbers for a production.
  bool find(const novelty_bank& b, bool rule, const buffer<uint64_t>& key,
            uint64_t h, uint64_t& found) noexcept {
    const auto& buckets = rule ? b.by_rule : b.by_cover;
    const auto& values = rule ? b.parts : b.names;
    auto k = buckets[h % buckets.size()];
    found = none;
    while (k) {
      if (!work.take()) return false;
      const auto i = k-1;
      const auto r = rule ? b.rules[i].parts : b.covers[i].names;
      const auto fingerprint = rule ? b.rules[i].hash : b.covers[i].hash;
      k = rule ? b.rules[i].next : b.covers[i].next;
      if (fingerprint != h || r.count != key.size()) continue;
      if (!work.take(r.count)) return false;
      size_t j{};
      while (j < r.count && values[r.begin+j] == key[j]) ++j;
      if (j == r.count) { found = i; break; }
    }
    return true;
  }

  bool append(buffer<uint64_t>& values, const buffer<uint64_t>& key) noexcept {
    if (!work.take(key.size())) return false;
    for (auto v : key) {
      if (values.size() == values.capacity() && !work.take(values.size())) return false;
      if (!values.push(v,err)) return false;
    }
    return true;
  }

  // Only previously unseen productions need a materialized leaf union.
  // Known subtrees reduce immediately to a single ID, including when a
  // different production has been chosen lower down the same cover.
  bool cover(uint64_t& id) noexcept {
    names.clear();
    for (auto child : parts) {
      const bool known = child < old.covers.size();
      const auto& dict = known ? old : extra;
      const auto span = dict.covers[known ? child : child-old.covers.size()].names;
      if (!work.take(1+span.count)) return false;
      for (size_t j = 0; j < span.count; ++j)
        if (!names.push(dict.names[span.begin+j],err)) return false;
    }
    if (!sort(names,[](auto a, auto b) { return a < b; }) || !work.take(names.size())) return false;
    const auto h = hash(names.data(),names.size());
    if (!find(old,false,names,h,id)) return false;
    if (id != none) return true;
    if (!find(extra,false,names,h,id)) return false;
    if (id == none) {
      auto& head = extra.by_cover[h % extra.by_cover.size()];
      id = extra.covers.size();
      if (!extra.covers.push({{extra.names.size(),names.size()},h,head},err) ||
          !append(extra.names,names)) return false;
      head = id+1;
    }
    id += old.covers.size();
    return true;
  }

  bool production(mapped& result) noexcept {
    if (!sort(parts,[](auto a, auto b) { return a < b; }) || !work.take(parts.size())) return false;
    const auto h = hash(parts.data(),parts.size());
    auto& id = result.rule;
    if (!find(old,true,parts,h,id)) return false;
    if (id != none) {
      result.cover = old.rules[id].owner;
      return true;
    }
    if (!find(extra,true,parts,h,id)) return false;
    if (id == none) {
      auto& head = extra.by_rule[h % extra.by_rule.size()];
      id = extra.rules.size();
      if (!cover(result.cover) ||
          !extra.rules.push({{extra.parts.size(),parts.size()},result.cover,h,head},err) ||
          !append(extra.parts,parts) || !work.take(parts.size()+1)) return false;
      head = id+1;
      ++stats.new_rules;
      stats.new_roots += names.size() == old.leaves;
      // For each internal cover C the full language contains one contact
      // per (parent referencing C, production for C). Count the increment
      // to this product as each new production is inserted exactly once.
      const auto owner = result.cover;
      stats.opportunities += added[owner].parents;
      if (owner < old.covers.size()) stats.opportunities += old.covers[owner].parents;
      ++added[owner].choices;
      for (auto child : parts) {
        stats.opportunities += added[child].choices;
        if (child < old.covers.size()) stats.opportunities += old.covers[child].choices;
        ++added[child].parents;
      }
    } else result.cover = extra.rules[id].owner;
    id += old.rules.size();
    return true;
  }

  bool run(const char* path) noexcept {
    graph source;
    buffer<uint64_t> leaves{memory,true};
    if (!io::read(path,source,memory,work) || !io::ranked(source,leaves,work)) return false;
    const auto n = source.nodes.size(), m = source.edges.size();
    if (leaves.size() != old.leaves) return invalid("exchange terminal count changed");
    if (!work.take(6*n+2*m+old.covers.size()+2*old.leaves) || !nodes.resize(n,err) ||
        !added.resize(old.covers.size()+n,err) || !extra.covers.reserve(n,err) ||
        !extra.rules.reserve(n,err) || !extra.by_cover.resize(n,err) ||
        !extra.by_rule.resize(n,err) || !parts.reserve(m,err) ||
        !names.reserve(old.leaves,err) || !installed.reserve(m,err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) nodes[leaves[i]].cover = i;
    for (size_t pos = source.topological.size(); pos; --pos) {
      const auto v = source.topological[pos-1];
      const auto& node = source.nodes[v];
      if (!work.take(1+2*node.outgoing_count)) return false;
      if (node.kind == node_kind::leaf || v == source.root) continue;
      const auto edge = [&](size_t i) -> const auto& {
        return source.edges[source.outgoing[node.outgoing_begin+i]];
      };
      parts.clear();
      for (size_t i = 0; i < node.outgoing_count; ++i) {
        const auto& e = edge(i);
        const auto child = nodes[e.child].cover;
        if (child == none || e.clade > parts.size()) return invalid("invalid novelty slot");
        if (e.clade == parts.size()) {
          if (!parts.push(child,err)) return false;
        } else if (parts[e.clade] != child) return invalid("inconsistent novelty slot");
      }
      if (parts.size() < 2) return fail(err,errc::unsupported,v,"unary novelty production");
      if (!production(nodes[v])) return false;
      for (size_t i = 0; i < node.outgoing_count; ++i) {
        const auto parent = nodes[v].rule, child = nodes[edge(i).child].rule;
        if (child == none || (parent < old.rules.size() && child < old.rules.size())) continue;
        if (!installed.push({parent,child},err)) return false;
      }
    }
    // Neither endpoint could have used a new production before. A pair
    // physically installed in the new Source is no longer missing. Count
    // it once even when many graph nodes realize the same named partition.
    if (!sort(installed,[](contact a, contact b) {
          return a.parent != b.parent ? a.parent < b.parent : a.child < b.child;
        }) || !work.take(installed.size())) return false;
    for (size_t i = 0; i < installed.size(); ++i) {
      if (i && installed[i-1].parent == installed[i].parent &&
          installed[i-1].child == installed[i].child) continue;
      if (!stats.opportunities) return invalid("novelty contact count underflow");
      --stats.opportunities;
    }
    return work.take(0);
  }
};
} // namespace

void novelty_bank::reset() noexcept {
  covers = buffer<cover>{memory};
  rules = buffer<rule>{memory};
  names = buffer<uint64_t>{memory};
  parts = buffer<uint64_t>{memory};
  by_cover = buffer<uint64_t>{memory};
  by_rule = buffer<uint64_t>{memory};
  work = bytes = leaves = 0;
  valid = false;
}

bool novelty_bank::index(meter& paid) noexcept {
  if (covers.size() < leaves || !leaves || rules.empty() ||
      !paid.take(covers.size()+rules.size()) ||
      !by_cover.resize(covers.size(),paid.problem) || !by_rule.resize(rules.size(),paid.problem)) return false;
  for (size_t i = 0; i < covers.size(); ++i) {
    auto& c = covers[i];
    if (!paid.take(c.names.count+1)) return false;
    if (i < leaves && (c.names.count != 1 || names[c.names.begin] != i)) return false;
    c.hash = hash(names.data()+c.names.begin,c.names.count);
    auto& head = by_cover[c.hash % by_cover.size()];
    c.next = head;
    head = i+1;
  }
  for (size_t i = 0; i < rules.size(); ++i) {
    auto& r = rules[i];
    if (!paid.take(2*r.parts.count+1)) return false;
    r.hash = hash(parts.data()+r.parts.begin,r.parts.count);
    auto& head = by_rule[r.hash % by_rule.size()];
    r.next = head;
    head = i+1;
    ++covers[r.owner].choices;
    for (size_t j = 0; j < r.parts.count; ++j) ++covers[parts[r.parts.begin+j]].parents;
  }
  return paid.take(0);
}

bool novelty(const char* source, const plateau::exchange_limits& cap, const novelty_bank& bank,
             novelty_result& result, error& err) noexcept {
  result = {};
  err = {};
  if (!bank.valid) return true;
  memory_budget memory{cap.memory_bytes};
  meter work{cap.work_limit,0,cap.deadline_ns,clock_ns(),nullptr,err,cap.cancellation};
  const bool ok = comparison{bank,result,memory,work}.run(source);
  if (!ok) result = {};
  result.complete = ok;
  result.novel = result.new_rules != 0;
  result.new_root = result.new_roots != 0;
  result.work = work.spent;
  result.peak_bytes = memory.peak();
  result.stop = ok ? "complete" : work.stop ? work.stop :
                err.code == errc::resource_limit ? "resource_cap" :
                err.code == errc::unsupported ? "unsupported" : "invalid";
  return ok;
}
} // namespace matsen::larch3::root_detail
