#include "larch3_exchange_io.hpp"
#include "larch3_root_novelty.hpp"

#include <larch3/input.hpp>
#include <larch3/native_witness.hpp>
#include <larch3/save_native.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::plateau {
namespace {
using plateau_detail::mask_entry;
using plateau_detail::meter;
using plateau_detail::none;
using plateau_detail::row_span;
using plateau_detail::tree;

constexpr uint64_t max_nodes = 200'000, max_edges = 400'000;
constexpr uint64_t max_sites = 1'000'000;
constexpr uint64_t max_input = uint64_t{512} << 20;
constexpr uint8_t bases[]{1, 2, 4, 8};

bool invalid(error& err, const char* message) noexcept {
  return fail(err, errc::invalid_graph, 0, message);
}

} // namespace

namespace exchange_io {
bool read(const char* path, graph& g, memory_budget& memory, meter& work) noexcept {
  auto& err = work.problem;
  input_source file;
  if (!path || !*path) return invalid(err, "empty exchange input path");
  if (!work.take(0) ||
      !file.open(path, {.max_input_bytes = max_input, .max_spool_bytes = max_input,
                        .cancellation = work.cancellation}, memory, err) ||
      !work.take(file.view().size)) return false;
  const load_options limits{.memory = &memory, .max_nodes = max_nodes, .max_edges = max_edges,
      .max_native_clade_work = work.limit - work.spent, .native_clade_cancellation = work.cancellation};
  // The importer's local cap is the unspent part of the one job budget.
  // Debit it even on a failed load before moving to the next donor.
  const bool loaded = load_native(file.view(), limits, g, err);
  if (!work.take(g.metrics.native_clade_repair_work) || !loaded || !work.take(0) ||
      !finalize_graph(g, limits, err) || !work.take(0)) return false;
  validation_metrics stats{};
  const bool valid = validate_semantics(g, limits, err, &stats);
  if (!work.take(stats.nodes_checked) || !work.take(stats.edges_checked) ||
      !work.take(stats.leaf_union_visits) || !work.take(stats.leaf_multiway_node_visits) ||
      !work.take(stats.genome_branch_visits) || !work.take(stats.genome_leaf_visits) ||
      !work.take(stats.genome_shared_subtrees_skipped) || !valid || !work.take(0)) return false;
  if (g.reference_sequence.size > max_sites || g.nodes[g.root].genome.count)
    return fail(err, errc::unsupported, 0, "exchange requires an ordinary bounded reference");
  return true;
}

text_ref primary(const graph& g, const node& n) noexcept {
  return n.compat_sample_present && n.compat_sample.size ? n.compat_sample :
      n.sample_count ? g.samples[n.samples_begin] : text_ref{};
}

bool same_text(const graph& a, text_ref x, const graph& b, text_ref y) noexcept {
  if (x.size != y.size) return false;
  for (uint64_t i = 0; i < x.size; ++i)
    if (a.strings[x.offset + i] != b.strings[y.offset + i]) return false;
  return true;
}

// Primary identities are unique and genome-checked by check_native_observations.
// Also require the exact alias list. A grouped sample cannot change owners.
bool ranked(const graph& g, buffer<uint64_t>& leaves, meter& work) noexcept {
  if (!work.take(g.nodes.size() + g.strings.size())) return false;
  for (size_t i = 0; i < g.nodes.size(); ++i)
    if (g.nodes[i].kind == node_kind::leaf && !leaves.push(i, work.problem)) return false;
  ogi::sort(leaves.begin(), leaves.end(), [&](uint64_t i, uint64_t j) {
    const auto x = primary(g, g.nodes[i]), y = primary(g, g.nodes[j]);
    for (uint64_t k = 0; k < x.size && k < y.size; ++k)
      if (g.strings[x.offset + k] != g.strings[y.offset + k])
        return g.strings[x.offset + k] < g.strings[y.offset + k];
    return x.size < y.size;
  });
  return work.take(0);
}

bool matching(const graph& original, const buffer<uint64_t>& leaves, const graph& donor,
              buffer<uint64_t>& ids, memory_budget& memory, meter& work) noexcept {
  auto& err = work.problem;
  if (!check_native_observations(original, donor, memory, err) || !ranked(donor, ids, work)) return false;
  if (ids.size() != leaves.size()) return invalid(err, "exchange leaf counts differ");
  for (size_t i = 0; i < leaves.size(); ++i) {
    const auto& a = original.nodes[leaves[i]];
    const auto& b = donor.nodes[ids[i]];
    if (!work.take(a.sample_count + a.genome.count + 1)) return false;
    if (a.sample_count != b.sample_count ||
        !same_text(original, primary(original, a), donor, primary(donor, b)))
      return invalid(err, "exchange named leaf or alias count differs");
    for (uint64_t k = 0; k < a.sample_count; ++k)
      if (!same_text(original, original.samples[a.samples_begin + k], donor, donor.samples[b.samples_begin + k]))
        return invalid(err, "exchange leaf aliases differ");
  }
  return true;
}

} // namespace exchange_io

namespace {
using exchange_io::read;
using exchange_io::ranked;
using exchange_io::matching;
struct cover {
  row_span leaves{}, replies{};
  uint64_t hash{}, next{none}, first{none};
};
struct production { row_span parts{}; uint64_t next{none}; };
struct binding { uint64_t rule{none}; bool visible{}; };

// All slots refer to complete named leaf sets. The hash is an index only.
// A distinct production is one entire partition of its parent's names.
struct grammar {
  memory_budget& memory;
  meter& work;
  error& err;
  buffer<cover> sets{memory, true};
  buffer<uint64_t> buckets{memory, true}, members{memory, true}, slots{memory, true};
  buffer<production> rules{memory, true};
  uint64_t root{none};

  bool intern(const buffer<uint64_t>& key, uint64_t& id) noexcept {
    if (!work.take(key.size() + 1)) return false;
    uint64_t hash = 14695981039346656037ULL;
    for (const auto rank : key) hash = (hash ^ rank) * 1099511628211ULL;
    if (sets.size() >= buckets.size()) {
      if (!work.take(sets.size()) || !buckets.resize(sets.empty() ? 1024 : sets.size() * 2, err)) return false;
      for (auto& head : buckets) head = none;
      for (size_t i = 0; i < sets.size(); ++i) {
        auto& head = buckets[sets[i].hash % buckets.size()];
        sets[i].next = head;
        head = i;
      }
    }
    auto& head = buckets[hash % buckets.size()];
    for (auto k = head; k != none; k = sets[k].next) {
      if (!work.take()) return false;
      const auto& prior = sets[k];
      if (prior.hash != hash || prior.leaves.count != key.size()) continue;
      if (!work.take(key.size())) return false;
      size_t i = 0;
      while (i < key.size() && members[prior.leaves.begin + i] == key[i]) ++i;
      if (i == key.size()) { id = k; return true; }
    }
    id = sets.size();
    if (!sets.push({.leaves = {members.size(), key.size()}, .hash = hash, .next = head}, err)) return false;
    head = id;
    for (auto rank : key) if (!members.push(rank, err)) return false;
    return true;
  }

  bool insert(uint64_t id, const buffer<uint64_t>& parts, uint64_t& index) noexcept {
    auto& head = sets[id].first;
    for (auto k = head; k != none; k = rules[k].next) {
      if (!work.take()) return false;
      const auto prior = rules[k].parts;
      if (prior.count != parts.size()) continue;
      if (!work.take(parts.size())) return false;
      size_t i = 0;
      while (i < parts.size() && slots[prior.begin + i] == parts[i]) ++i;
      if (i == parts.size()) { index=k; return true; }
    }
    if (!rules.push({{slots.size(), parts.size()}, head}, err)) return false;
    head = rules.size() - 1;
    index = head;
    for (auto v : parts) if (!slots.push(v, err)) return false;
    return true;
  }

  bool add(const graph& g, const buffer<uint64_t>& leaves,
           buffer<uint64_t>* incidence=nullptr, uint64_t bit=0,
           buffer<uint64_t>* partitions=nullptr, buffer<binding>* trace=nullptr) noexcept {
    if (trace) {
      if (g.edges.size()+1!=g.nodes.size())
        return invalid(err, "partition replacement requires literal TREEs");
      const auto size=sets.size()+g.nodes.size();
      if (!work.take(size) || !trace->resize(size,err)) return false;
    }
    buffer<uint64_t> mapped{memory, true}, parts{memory, true}, key{memory, true};
    if (!mapped.resize(g.nodes.size(), err)) return false;
    for (size_t i = 0; i < leaves.size(); ++i) {
      key.clear();
      if (!key.push(i, err) || !intern(key, mapped[leaves[i]])) return false;
    }
    for (size_t pos = g.topological.size(); pos; --pos) {
      const auto u = g.topological[pos - 1];
      const auto& parent = g.nodes[u];
      if (parent.kind == node_kind::leaf) continue;
      if (!work.take(parent.outgoing_count + 1)) return false;
      parts.clear();
      for (size_t i = 0; i < parent.outgoing_count; ++i) {
        const auto& edge = g.edges[g.outgoing[parent.outgoing_begin + i]];
        const auto child = mapped[edge.child];
        if (edge.clade == parts.size()) {
          if (!parts.push(child, err)) return false;
        } else if (edge.clade >= parts.size() || parts[edge.clade] != child) {
          return invalid(err, "exchange alternatives disagree on the named cover");
        }
      }
      if (u == g.root) {
        if (parts.size() != 1 || sets[parts[0]].leaves.count != leaves.size() ||
            (root != none && root != parts[0])) return invalid(err, "exchange UA does not cover every name");
        root = parts[0];
        continue;
      }
      if (parts.size() < 2) return fail(err, errc::unsupported, u, "unary exchange production");
      key.clear();
      for (auto v : parts) {
        const auto slice = sets[v].leaves;
        if (!work.take(slice.count * 20)) return false;
        for (size_t i = 0; i < slice.count; ++i)
          if (!key.push(members[slice.begin + i], err)) return false;
      }
      ogi::sort(key.begin(), key.end(), [](auto a, auto b) { return a < b; });
      for (size_t i = 1; i < key.size(); ++i)
        if (key[i - 1] == key[i]) return invalid(err, "overlapping exchange child covers");
      ogi::sort(parts.begin(), parts.end(), [](auto a, auto b) { return a < b; });
      uint64_t rule{};
      if (!intern(key, mapped[u]) || !insert(mapped[u], parts, rule)) return false;
      if (trace) {
        const auto above=g.edges[g.incoming[parent.incoming_begin]].parent;
        int cmp{};
        if (above!=g.root && (!work.take(1+parent.genome.count+g.nodes[above].genome.count) ||
            !g.genome_storage.compare(parent.genome,g.nodes[above].genome,cmp,err))) return false;
        (*trace)[mapped[u]]={rule,above==g.root || cmp!=0};
      }
      if (partitions) {
        if (!work.take() || (partitions->size()<rules.size() && !partitions->resize(rules.size(), err)))
          return false;
        (*partitions)[rule] |= bit;
      }
      if (incidence && key.size()<leaves.size()) {
        if (incidence->size()<sets.size() && !incidence->resize(sets.size(), err)) return false;
        (*incidence)[mapped[u]] |= bit;
      }
    }
    return true;
  }
};

// A zero-change edge is invisible only for ranking. Compare the exact
// child covers reached after expanding all neutral descendants. A cover
// that itself disappeared receives no contracted partition.
bool contracted(grammar& lang, const buffer<binding>& trace, uint64_t cover_id,
                buffer<uint64_t>& pending, buffer<uint64_t>& out) noexcept {
  out.clear();
  if (!trace[cover_id].visible) return true;
  pending.clear();
  if (!pending.push(cover_id,lang.err)) return false;
  for (size_t i=0;i<pending.size();++i) {
    const auto parts=lang.rules[trace[pending[i]].rule].parts;
    if (!lang.work.take(parts.count+1)) return false;
    for (size_t j=0;j<parts.count;++j) {
      const auto child=lang.slots[parts.begin+j];
      auto& queue=lang.sets[child].leaves.count==1 || trace[child].visible ? out : pending;
      if (!queue.push(child,lang.err)) return false;
    }
  }
  if (!lang.work.take(20*out.size())) return false;
  ogi::sort(out.begin(),out.end(),[](auto a,auto b) {return a<b;});
  return true;
}

bool replace_partition(grammar& lang, const buffer<binding>& base, const buffer<binding>& donor,
                       uint64_t rank, replacement_report& receipt) noexcept {
  struct choice { uint64_t id{}, a{}, b{}; bool change{}; };
  buffer<choice> options{lang.memory,true};
  buffer<uint64_t> queue{lang.memory,true},a{lang.memory,true},b{lang.memory,true};
  if (!lang.work.take(2*lang.sets.size())) return false;
  for (size_t i=0;i<lang.sets.size() && i<base.size();++i) {
    if (base[i].rule==none || donor[i].rule==none || base[i].rule==donor[i].rule) continue;
    if (!contracted(lang,base,i,queue,a) || !contracted(lang,donor,i,queue,b)) return false;
    bool change=false;
    if (!a.empty() && !b.empty()) {
      change=a.size()!=b.size();
      for (size_t j=0;!change && j<a.size();++j) change=a[j]!=b[j];
    }
    receipt.contracted_changes+=change;
    if (!options.push({i,a.size(),b.size(),change},lang.err)) return false;
  }
  receipt.alternatives=options.size();
  if (rank>options.size())
    return fail(lang.err,errc::unsupported,rank,"no such shared partition alternative");
  if (!lang.work.take(20*options.size())) return false;
  ogi::sort(options.begin(),options.end(),[&](choice x,choice y) {
    if (x.change!=y.change) return x.change;
    const auto& left=lang.sets[x.id];
    const auto& right=lang.sets[y.id];
    if (left.leaves.count!=right.leaves.count) return left.leaves.count<right.leaves.count;
    return left.hash!=right.hash ? left.hash<right.hash : x.id<y.id;
  });
  const auto picked=options[rank-1];
  const auto& parent=lang.sets[picked.id];
  receipt.leaves=parent.leaves.count;
  receipt.cover_hash=parent.hash;
  receipt.original_arity=lang.rules[base[picked.id].rule].parts.count;
  receipt.donor_arity=lang.rules[donor[picked.id].rule].parts.count;
  receipt.original_contracted=picked.a;
  receipt.donor_contracted=picked.b;
  receipt.contracted_change=picked.change;
  // All ancestors keep the base choice, so this cover cannot be bypassed.
  // Donor-only descendants fill gaps until a shared cover is reached.
  for (const auto& option:options) {
    const auto id=option.id;
    const auto rule=id==picked.id ? donor[id].rule : base[id].rule;
    lang.sets[id].first=rule;
    lang.rules[rule].next=none;
  }
  return true;
}

struct row {
  uint64_t cost{}, atom{none};
  row_span masks{}, children{};
};
struct slot { size_t begin{}, count{}, cursor{}; };
struct support {
  // Voting bounds over independent sibling choices. The two arrays coincide
  // for ordinary joins. Untouched sites have unanimous reference votes.
  uint32_t lower[4]{}, upper[4]{}, seen{};
  uint8_t common{}, possible{}, forced{};
  bool active{};
};

struct chart {
  grammar& lang;
  const tree& source;
  const buffer<uint64_t>& leaves;
  const exchange_limits& limits;
  exchange_result& result;
  memory_budget& memory{lang.memory};
  meter& work{lang.work};
  error& err{lang.err};
  buffer<row> table{memory, true}, best{memory, true};
  buffer<mask_entry> masks{memory, true}, response{memory, true};
  buffer<uint64_t> choices{memory, true}, pool{memory, true}, selected{memory, true};
  buffer<slot> pools{memory, true};
  buffer<support> votes{memory, true};
  buffer<int32_t> touched{memory, true}, local{memory, true};
  buffer<int64_t> adjusted{memory, true};

  bool cap(const char* reason) noexcept {
    work.stop = reason;
    return fail(err, errc::resource_limit, work.spent, reason);
  }

  // Supremum over all possible concrete parent assignments of a's excess
  // over b. An absent coordinate is exactly the reference singleton.
  bool dominates(const row& a, const row& b) const noexcept {
    if (a.cost > b.cost) return false;
    auto margin = b.cost - a.cost;
    size_t i = 0, j = 0;
    while (i < a.masks.count || j < b.masks.count) {
      const auto x = i == a.masks.count ? mask_entry{__INT32_MAX__, 0} : masks[a.masks.begin + i];
      const auto y = j == b.masks.count ? mask_entry{__INT32_MAX__, 0} : masks[b.masks.begin + j];
      const auto s = x.site < y.site ? x.site : y.site;
      const auto am = x.site == s ? x.mask : source.reference(s);
      const auto bm = y.site == s ? y.mask : source.reference(s);
      if (bm & ~am) {
        if (!margin) return false;
        --margin;
      }
      i += x.site == s;
      j += y.site == s;
    }
    return true;
  }

  bool keep(uint64_t cost, uint64_t atom = none) noexcept {
    const row proposed{cost, atom, {masks.size(), response.size()}, {choices.size(), selected.size()}};
    for (auto m : response) if (!masks.push(m, err)) return false;
    size_t kept = 0;
    for (size_t i = 0; i < best.size(); ++i) {
      const auto other = best[i];
      if (!work.take(other.masks.count + proposed.masks.count + 1)) return false;
      if (dominates(other, proposed)) {
        // Earlier removals would contradict the minimality of the old frontier.
        if (kept != i) return invalid(err, "inconsistent exchange dominance");
        return masks.resize(proposed.masks.begin, err);
      }
      if (!dominates(proposed, other)) best[kept++] = other;
    }
    if (kept >= limits.max_width) return cap("width_cap");
    if (result.rows >= limits.max_rows) return cap("row_cap");
    ++result.rows;
    for (auto child : selected) if (!choices.push(child, err)) return false;
    if (!best.resize(kept, err) || !best.push(proposed, err)) return false;
    if (best.size() > result.width) result.width = best.size();
    return true;
  }

  bool touch(int32_t site, size_t degree) noexcept {
    auto& v = votes[site];
    if (v.active) return true;
    v.active = true;
    const auto ref = __builtin_ctz(unsigned(source.reference(site)));
    v.lower[ref] = v.upper[ref] = uint32_t(degree);
    return touched.push(site, err);
  }

  bool join() noexcept {
    uint64_t cost = 0;
    selected.clear();
    touched.clear();
    for (const auto& group : pools) {
      const auto id = pool[group.begin + group.cursor];
      const auto& child = table[id];
      if (!work.take(1 + child.masks.count) || !selected.push(id, err)) return false;
      cost += child.cost;
      for (size_t i = 0; i < child.masks.count; ++i) {
        const auto m = masks[child.masks.begin + i];
        if (!touch(m.site, pools.size())) return false;
        auto& v = votes[m.site];
        --v.lower[__builtin_ctz(unsigned(source.reference(m.site)))];
        for (size_t j = 0; j < 4; ++j) v.lower[j] += !!(m.mask & bases[j]);
      }
    }
    if (!work.take(touched.size() * 20)) return false;
    if (touched.size() > 1) ogi::sort(touched.begin(), touched.end(), [](auto a, auto b) { return a < b; });
    response.clear();
    for (auto site : touched) {
      auto& v = votes[site];
      uint32_t max = 0;
      uint8_t mask = 0;
      for (size_t i = 0; i < 4; ++i) {
        if (v.lower[i] > max) { max = v.lower[i]; mask = 0; }
        if (v.lower[i] == max) mask |= bases[i];
      }
      cost += pools.size() - max;
      if (mask != source.reference(site) && !response.push({site, mask}, err)) return false;
      v = {};
    }
    return keep(cost);
  }

  bool equal_remaining(const row& a, const row& b) const noexcept {
    size_t i = 0, j = 0;
    for (;;) {
      while (i < a.masks.count && votes[masks[a.masks.begin + i].site].forced) ++i;
      while (j < b.masks.count && votes[masks[b.masks.begin + j].site].forced) ++j;
      if (i == a.masks.count || j == b.masks.count) return i == a.masks.count && j == b.masks.count;
      const auto x = masks[a.masks.begin + i++], y = masks[b.masks.begin + j++];
      if (x.site != y.site || x.mask != y.mask) return false;
    }
  }

  // A state with more guaranteed votes than any rival's possible votes
  // wins for every legal combination. On such sites the cost separates by
  // slot. Keep the cheapest adjusted row per remaining profile, then run
  // the ordinary join with the original costs to avoid double charging.
  bool stabilize() noexcept {
    touched.clear();
    for (const auto& group : pools) {
      local.clear();
      for (size_t i = 0; i < group.count; ++i) {
        const auto& child = table[pool[group.begin + i]];
        if (!work.take(1 + child.masks.count)) return false;
        for (size_t j = 0; j < child.masks.count; ++j) {
          const auto m = masks[child.masks.begin + j];
          auto& v = votes[m.site];
          if (!v.seen) {
            if (!touch(m.site, pools.size()) || !local.push(m.site, err)) return false;
            v.common = 15;
            v.possible = 0;
          }
          ++v.seen;
          v.common &= m.mask;
          v.possible |= m.mask;
        }
      }
      for (auto site : local) {
        auto& v = votes[site];
        const auto ref = source.reference(site);
        if (v.seen < group.count) { v.common &= ref; v.possible |= ref; }
        v.seen = 0;
        --v.lower[__builtin_ctz(unsigned(ref))];
        --v.upper[__builtin_ctz(unsigned(ref))];
        for (size_t j = 0; j < 4; ++j) {
          v.lower[j] += !!(v.common & bases[j]);
          v.upper[j] += !!(v.possible & bases[j]);
        }
      }
    }
    for (auto site : touched) {
      auto& v = votes[site];
      for (size_t i = 0; i < 4; ++i) {
        bool wins = true;
        for (size_t j = 0; j < 4; ++j) if (j != i && v.upper[j] >= v.lower[i]) wins = false;
        if (wins) v.forced = bases[i];
      }
    }
    for (auto& group : pools) {
      if (group.count == 1) continue;
      adjusted.clear();
      for (size_t i = 0; i < group.count; ++i) {
        const auto id = pool[group.begin + i];
        const auto& child = table[id];
        if (!work.take(1 + child.masks.count)) return false;
        // Subtract the same all-reference cost in every alternative, so
        // absent positions need no visits. Graph and site caps bound this
        // signed quantity by (2 * max_nodes + 1) * max_sites.
        int64_t price = int64_t(child.cost);
        for (size_t j = 0; j < child.masks.count; ++j) {
          const auto m = masks[child.masks.begin + j];
          const auto b = votes[m.site].forced;
          if (b) price += !(b & m.mask) - !(b & source.reference(m.site));
        }
        size_t k = 0;
        for (; k < adjusted.size(); ++k) {
          const auto& prior = table[pool[group.begin + k]];
          if (!work.take(1 + prior.masks.count + child.masks.count)) return false;
          if (equal_remaining(child, prior)) break;
        }
        if (k == adjusted.size()) {
          if (!adjusted.push(price, err)) return false;
        } else if (price >= adjusted[k]) continue;
        adjusted[k] = price;
        pool[group.begin + k] = id;
      }
      group.count = adjusted.size();
    }
    for (auto site : touched) votes[site] = {};
    return true;
  }

  bool apply(const production& rule) noexcept {
    pools.clear();
    pool.clear();
    uint64_t count = 1;
    for (size_t j = 0; j < rule.parts.count; ++j) {
      const auto span = lang.sets[lang.slots[rule.parts.begin + j]].replies;
      if (!span.count) return invalid(err, "empty exchange child frontier");
      if (!work.take(span.count) || !pools.push({pool.size(), span.count}, err)) return false;
      for (size_t i = 0; i < span.count; ++i) if (!pool.push(span.begin + i, err)) return false;
      if (count <= 128) count *= span.count;
    }
    if (count > 128 && !stabilize()) return false;
    uint64_t combinations = 1;
    for (const auto& group : pools) {
      if (group.count > (limits.max_products - result.products) / combinations) return cap("product_cap");
      combinations *= group.count;
    }
    for (uint64_t j = 0; j < combinations; ++j) {
      ++result.products;
      if (!join()) return false;
      for (auto& group : pools) {
        if (++group.cursor < group.count) break;
        group.cursor = 0;
      }
    }
    return true;
  }

  bool solve(uint64_t& winner, uint64_t& value) noexcept {
    buffer<size_t> by_size{memory, true};
    if (!work.take(lang.sets.size() * 32 + source.input->reference_sequence.size) ||
        !votes.resize(source.input->reference_sequence.size + 1, err) ||
        !by_size.resize(lang.sets.size(), err)) return false;
    for (size_t i = 0; i < by_size.size(); ++i) by_size[i] = i;
    ogi::sort(by_size.begin(), by_size.end(), [&](size_t i, size_t j) {
      const auto a = lang.sets[i].leaves.count, b = lang.sets[j].leaves.count;
      return a < b || (a == b && i < j);
    });
    for (auto id : by_size) {
      auto& group = lang.sets[id];
      best.clear();
      if (group.leaves.count == 1) {
        const auto atom = leaves[lang.members[group.leaves.begin]];
        const auto entries = source.leaf_rows[atom];
        if (!work.take(entries.count + 1)) return false;
        selected.clear();
        response.clear();
        for (size_t i = 0; i < entries.count; ++i)
          if (!response.push(source.leaf_masks[entries.begin + i], err)) return false;
        if (!keep(0, atom)) return false;
      } else {
        for (auto k = group.first; k != none; k = lang.rules[k].next)
          if (!apply(lang.rules[k])) return false;
      }
      if (best.empty()) return invalid(err, "empty exchange frontier");
      group.replies = {table.size(), best.size()};
      for (auto r : best) if (!table.push(r, err)) return false;
    }
    const auto top = lang.sets[lang.root].replies;
    value = none;
    for (size_t i = 0; i < top.count; ++i) {
      const auto& r = table[top.begin + i];
      if (!work.take(r.masks.count + 1)) return false;
      uint64_t price = r.cost;
      for (size_t j = 0; j < r.masks.count; ++j) {
        const auto m = masks[r.masks.begin + j];
        price += !(m.mask & source.reference(m.site));
      }
      if (price < value) { value = price; winner = top.begin + i; }
    }
    if (!limits.replace_rule && value > source.total)
      return invalid(err, "exchange lost its incumbent derivation");
    return true;
  }

  bool traceback(uint64_t winner, buffer<plateau_detail::layout_node>& layouts,
                 buffer<uint64_t>& children) noexcept {
    buffer<uint64_t> queue{memory, true};
    if (!queue.push(winner, err)) return false;
    for (size_t i = 0; i < queue.size(); ++i) {
      const auto& r = table[queue[i]];
      if (!work.take(1 + r.children.count) ||
          !layouts.push({r.atom, children.size(), r.children.count}, err)) return false;
      for (size_t j = 0; j < r.children.count; ++j) {
        if (!children.push(queue.size(), err) || !queue.push(choices[r.children.begin + j], err)) return false;
      }
    }
    return true;
  }
};

constexpr uint64_t max_index_bytes = uint64_t{32} << 20;

// Compress the grammar only after the unrestricted witness has passed
// publication. Failure here cannot revoke the exchange or poison its error.
void remember(const grammar& lang, size_t leaves, root_detail::novelty_bank& bank,
              meter& paid) noexcept {
  const auto covers = lang.sets.size(), rules = lang.rules.size();
  const auto names = lang.members.size(), parts = lang.slots.size();
  const auto extent = covers * (sizeof(root_detail::novelty_bank::cover)+sizeof(uint64_t)) +
                      rules * (sizeof(root_detail::novelty_bank::rule)+sizeof(uint64_t)) +
                      (names+parts)*sizeof(uint64_t);
  if (extent > max_index_bytes-128) return;
  const auto before = bank.memory.current();
  error skipped{};
  meter work{paid.limit-paid.spent, 0, paid.deadline, clock_ns(), nullptr, skipped, paid.cancellation};
  const auto copy = [&]() noexcept {
    if (!work.take(2*(covers+rules+names+parts)) ||
        !bank.covers.resize(covers,skipped) || !bank.rules.resize(rules,skipped) ||
        !bank.names.resize(names,skipped) || !bank.parts.resize(parts,skipped)) return false;
    bank.leaves = leaves;
    for (size_t i = 0; i < names; ++i) bank.names[i] = lang.members[i];
    for (size_t i = 0; i < parts; ++i) bank.parts[i] = lang.slots[i];
    for (size_t i = 0; i < covers; ++i) {
      bank.covers[i].names = lang.sets[i].leaves;
      for (auto k = lang.sets[i].first; k != none; k = lang.rules[k].next) {
        bank.rules[k].owner = i;
        bank.rules[k].parts = lang.rules[k].parts;
      }
    }
    return bank.index(work);
  };
  if (copy()) {
    bank.bytes = bank.memory.current()-before;
    bank.valid = true;
  } else bank.reset();
  // The submeter was clipped to unspent work. No additional poll on
  // the primary meter may invalidate an already published witness.
  bank.work = work.spent;
  paid.spent += work.spent;
}

bool run(const char* const* paths, size_t count, const char* output, const exchange_limits& limits,
         exchange_result& result, meter& work, memory_budget& original, memory_budget& scratch,
         memory_budget& staging, memory_budget& destination) noexcept {
  auto& err = work.problem;
  if (!paths || !count || count > 64 || !output || !*output)
    return invalid(err, "exchange requires 1..64 inputs and a new output path");
  if (limits.replace_rule && (count!=2 || limits.novelty))
    return invalid(err, "partition replacement needs two trees and a private chart");
  graph incumbent;
  tree source{original};
  buffer<uint64_t> leaves{scratch, true}, children{scratch, true};
  buffer<plateau_detail::layout_node> layouts{scratch, true};
  if (!read(paths[0], incumbent, original, work) || !source.initialize(incumbent, work) ||
      !ranked(incumbent, leaves, work)) return false;
  if (leaves.size() < 2) return fail(err, errc::unsupported, 0, "exchange requires at least two leaves");
  uint64_t value{};
  const auto save = [&](memory_budget& temporary) {
    return exchange_io::save(source, leaves, layouts, children, output, value, none, result,
                             work, temporary, staging, destination);
  };
  {
    const auto prior = scratch.current();
    grammar lang{scratch, work, err};
    buffer<binding> base{scratch,true}, alternative{scratch,true};
    if (!lang.add(incumbent, leaves,nullptr,0,nullptr,limits.replace_rule ? &base : nullptr)) return false;
    for (size_t i = 1; i < count; ++i) {
      graph donor;
      buffer<uint64_t> ranks{scratch, true};
      if (!read(paths[i], donor, scratch, work) ||
          !matching(incumbent, leaves, donor, ranks, scratch, work) ||
          !lang.add(donor,ranks,nullptr,0,nullptr,limits.replace_rule ? &alternative : nullptr)) return false;
    }
    if (limits.replace_rule &&
        !replace_partition(lang,base,alternative,limits.replace_rule,result.replacement)) return false;
    const auto held = scratch.current()-prior;
    {
      uint64_t winner{};
      chart dp{lang, source, leaves, limits, result};
      if (!dp.solve(winner, value) || !dp.traceback(winner, layouts, children)) return false;
    }
    // Normally the grammar is released before publication. Transfer its
    // charge temporarily to the controller so publication still has the
    // exact same free scratch. Decline the index if that would not fit.
    error unused{};
    if (limits.novelty && held <= max_index_bytes && limits.novelty->memory.charge(held,unused)) {
      const auto live = scratch.current()-held;
      memory_budget publication{scratch.limit()-live};
      const bool saved = save(publication);
      result.peak_bytes = live+publication.peak();
      limits.novelty->memory.uncharge(held);
      if (saved) remember(lang,leaves.size(),*limits.novelty,work);
      return saved;
    }
  }
  return save(scratch);
}
} // namespace

bool exchange_io::save(const tree& source, const buffer<uint64_t>& leaves,
                       const buffer<plateau_detail::layout_node>& layouts, const buffer<uint64_t>& children,
                       const char* output, uint64_t expected, uint64_t expected_ua, exchange_result& result,
                       meter& work, memory_budget& scratch, memory_budget& staging,
                       memory_budget& destination) noexcept {
  auto& err = work.problem;
  buffer<plateau_detail::connector> connectors{scratch, true};
  if (!connectors.push({source.root, 0}, err)) return false;
  const load_options options{.memory = &destination, .max_nodes = 2 * max_nodes, .max_edges = 2 * max_nodes};
  const fitch_options algorithm{.tile_sites = 64, .max_active_sites = max_sites,
      .max_node_site_work = work.limit, .genome_access = fitch_genome_access::stream_bulk,
      .emission = fitch_emission::transition_journal, .max_journal_entries = 10'000'000};
  graph candidate;
  buffer<uint64_t> ranks{scratch, true};
  if (!plateau_detail::publish(source, layouts, children, connectors, candidate, options, scratch,
                               staging, algorithm, work, result.total, result.ua) ||
      !matching(*source.input, leaves, candidate, ranks, scratch, work)) return false;
  if (expected != result.total || (expected_ua != none && expected_ua != result.ua))
    return invalid(err, "exchange chart and verified TREE price differ");
  native_save_metrics metrics{};
  if (!work.take(candidate.nodes.size() + candidate.mutations.size()) || !work.take(0) ||
      !save_native_bounded_atomic(candidate, output, max_input, scratch, err, metrics)) return false;
  result.verified = true;
  result.stop = "verified";
  return true;
}

bool measure_clades(const char* const* paths, size_t count, const uint64_t* totals,
                    size_t anchor, size_t winner, unsigned keep, const exchange_limits& limits,
                    clade_report& result, error& err, bool partitions, bool prune, bool families) noexcept {
  err = {};
  result = {};
  if (!paths || !totals || !count || count>64 || anchor>=count || winner>=count || keep>64 ||
      (prune && !partitions) || (families && (!prune || keep)))
    return invalid(err, "invalid named clade comparison");
  memory_budget memory{limits.memory_bytes};
  meter work{limits.work_limit, 0, limits.deadline_ns, clock_ns(), nullptr, err, limits.cancellation};
  struct receipt {
    meter& paid;
    clade_report& output;
    ~receipt() { output.work=paid.spent; }
  } charge{work, result};
  grammar lang{memory, work, err};
  graph basis{};
  buffer<uint64_t> names{memory,true}, incidence{memory,true}, rules{memory,true};
  if (!read(paths[0], basis, memory, work) || !ranked(basis, names, work)) return false;
  uint64_t paid{};
  const auto bit = [](size_t i) noexcept { return uint64_t{1}<<i; };
  for (size_t i=0; i<count; ++i) {
    graph donor{};
    buffer<uint64_t> ids{memory,true};
    if (i && (!read(paths[i], donor, memory, work) ||
              !matching(basis, names, donor, ids, memory, work))) return false;
    const graph& g = i ? donor : basis;
    if (g.edges.size()+1!=g.nodes.size())
      return invalid(err, "clade comparison requires literal trees");
    if (!lang.add(g, i ? ids : names, &incidence, bit(i), partitions ? &rules : nullptr)) return false;
    if (totals[i]<totals[anchor]) paid |= bit(i);
  }
  // The interning dictionary compares sorted leaf ranks after hash
  // lookup. Leaf aliases and observed genomes have already been matched.
  if (!work.take((count+1)*incidence.size())) return false;
  for (auto mask : incidence) {
    if (!mask || (mask&bit(anchor))) continue;
    ++result.novel;
    if (mask&paid) ++result.productive;
    if ((mask&paid) && (mask&bit(winner))) ++result.retained;
    for (size_t i=0; i<count; ++i) if (mask&bit(i)) {
      ++result.introduced[i];
      if (mask&bit(winner)) ++result.survived[i];
    }
  }
  if (partitions) {
    if (!work.take((count+1)*rules.size())) return false;
    if (prune && !keep) {
      // Exact topology comparisons for subsequent matched continuations.
      // Ignore internal labels, sibling order and serialization differences.
      if (!work.take(count*rules.size())) return false;
      const auto all=count==64 ? UINT64_MAX : bit(count)-1;
      for (auto mask : rules) {
        for (size_t i=0; i<count; ++i)
          result.different[i] |= (mask&bit(i)) ? (all^mask) : mask;
      }
      // Repeated serializations of one topology are one family. A rule
      // stays private when all its owners have the same topology.
      if (families && !work.take((count+1)*rules.size())) return false;
      if (families) for (auto mask : rules)
        if (mask && !(result.different[__builtin_ctzll(mask)]&mask))
          for (size_t i=0; i<count; ++i) if (mask&bit(i)) ++result.private_partitions[i];
    }
    for (auto mask : rules) {
      if (mask&bit(anchor)) continue;
      ++result.novel_partitions;
      if (mask&paid) ++result.productive_partitions;
      if ((mask&paid) && (mask&bit(winner))) ++result.retained_partitions;
      for (size_t i=0; i<count; ++i) if (mask&bit(i)) {
        ++result.introduced_partitions[i];
        if (mask&bit(winner)) ++result.survived_partitions[i];
      }
    }
  }
  // Keep the strongest literal. Partition mode gives priority to a new
  // production at a named leaf set already reached by a selected tree.
  // New subtrees below those contacts break ties. Count the root as a
  // contact even though it is excluded from the proper-clade census.
  if (keep) result.selected=bit(winner);
  size_t order[64]{winner}, used=1;
  for (unsigned n=1; n<keep && n<count; ++n) {
    if (!work.take((count+1)*incidence.size())) return false;
    uint64_t gain[64]{};
    for (auto mask : incidence) if (!(mask&result.selected))
      for (size_t i=0; i<count; ++i) gain[i]+=bool(mask&bit(i));
    uint64_t alternatives[64]{}, added[64]{};
    if (partitions) {
      if (!work.take(lang.sets.size()) || !work.take((count+1)*rules.size())) return false;
      for (size_t j=0; j<lang.sets.size(); ++j) {
        const bool shared=j==lang.root || (j<incidence.size() && (incidence[j]&result.selected));
        for (auto k=lang.sets[j].first; k!=none; k=lang.rules[k].next) {
          if (rules[k]&result.selected) continue;
          for (size_t i=0; i<count; ++i) if (rules[k]&bit(i)) {
            ++added[i];
            if (shared) ++alternatives[i];
          }
        }
      }
    }
    size_t pick=count;
    const auto* coverage=partitions ? added : gain;
    for (size_t i=0; i<count; ++i) {
      if (!coverage[i]) continue;
      if (pick==count || alternatives[i]>alternatives[pick] ||
          (alternatives[i]==alternatives[pick] && (coverage[i]>coverage[pick] ||
           (coverage[i]==coverage[pick] && totals[i]<totals[pick])))) pick=i;
    }
    if (pick==count) break;
    order[used++]=pick;
    result.selected |= bit(pick);
    result.marginal[pick]=gain[pick];
    result.marginal_partitions[pick]=added[pick];
    result.alternatives[pick]=alternatives[pick];
  }
  if (prune && keep) {
    // Drop one parent at a time in reverse order. A simultaneous test
    // could remove every owner of a shared production. Keep the strongest
    // literal even when its topology is reproducible from the others.
    for (size_t n=used; n>1; --n) {
      const auto x=bit(order[n-1]);
      if (!work.take(rules.size())) return false;
      bool redundant=true;
      for (auto mask : rules)
        if ((mask&result.selected)==x) { redundant=false; break; }
      if (redundant) {
        result.selected^=x;
        result.pruned|=x;
      }
    }
    // Reattribute coverage in surviving order. In particular, a contact
    // may now be first reached by a different parent.
    uint64_t covered=bit(winner);
    for (size_t n=0; n<used; ++n) {
      const auto i=order[n];
      const auto x=bit(i);
      result.marginal[i]=result.marginal_partitions[i]=result.alternatives[i]=0;
      if (!(result.selected&x)) continue;
      if (!work.take(incidence.size()) || !work.take(lang.sets.size()) || !work.take(rules.size()))
        return false;
      for (auto mask : incidence) if ((mask&x) && !(mask&covered)) ++result.marginal[i];
      for (size_t j=0; j<lang.sets.size(); ++j) {
        const bool shared=j==lang.root || (j<incidence.size() && (incidence[j]&covered));
        for (auto k=lang.sets[j].first; k!=none; k=lang.rules[k].next) {
          if ((rules[k]&result.selected)==x) ++result.private_partitions[i];
          if ((rules[k]&x) && !(rules[k]&covered)) {
            ++result.marginal_partitions[i];
            if (shared) ++result.alternatives[i];
          }
        }
      }
      covered|=x;
    }
  }
  return work.take(0);
}

bool exchange(const char* const* paths, size_t count, const char* output,
              const exchange_limits& limits, exchange_result& result, error& err) noexcept {
  result = {};
  if (limits.novelty) limits.novelty->reset();
  err = {};
  const auto unit = limits.memory_bytes / 5;
  memory_budget original{unit}, scratch{2 * unit}, staging{unit}, destination{unit};
  meter work{limits.work_limit, 0, limits.deadline_ns, clock_ns(), nullptr, err, limits.cancellation};
  const bool ok = run(paths, count, output, limits, result, work, original, scratch, staging, destination);
  result.work = work.spent;
  const auto peak = result.peak_bytes > scratch.peak() ? result.peak_bytes : scratch.peak();
  result.peak_bytes = original.peak() + peak + staging.peak() + destination.peak();
  if (work.stop) result.stop = work.stop;
  else if (!ok) {
    result.stop = err.code == errc::resource_limit ? "resource_cap" :
                  err.code == errc::io ? "io" : err.code == errc::unsupported ? "unsupported" : "invalid";
  }
  return ok;
}
} // namespace matsen::larch3::plateau
