#include "larch3_joint_proof.hpp"
#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3 {
namespace {

// A cut is the exact set of descendants in sorted-name coordinates. A hash
// only indexes the dictionary and breaks scheduling ties. The old graph and
// all auxiliary storage are released before the regular proof cycle starts.
uint64_t mix(uint64_t x) noexcept {
  x = (x^(x>>30))*0xbf58476d1ce4e5b9ULL;
  x = (x^(x>>27))*0x94d049bb133111ebULL;
  return x^(x>>31);
}

struct candidate {
  uint64_t balance{}, key{}, node{};
  bool added{};
};

struct prefix {
  candidate list[32]{};
  size_t count{};

  bool insert(candidate c, size_t limit, topology_bound_meter& work) noexcept {
    size_t i = count;
    if (!work.take(1+count)) return false;
    while (i) {
      const auto& above = list[i-1];
      if (above.balance > c.balance ||
          (above.balance == c.balance && above.key <= c.key)) break;
      if (i < limit) list[i] = above;
      --i;
    }
    if (i < limit) list[i] = c;
    if (count < limit) ++count;
    return true;
  }
};

// On large grammars the full node-by-tip matrix can dominate the proof
// scratch budget. Keep only nonzero 64-tip chunks per node. Insertion order
// of the chunks is arbitrary. The hash and proposal comparison still visit
// all words of a single materialized mask in canonical rank order.
struct sparse_covers {
  struct span { size_t first{}, count{}; };
  struct chunk { size_t word{}; uint64_t bits{}; };
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<span> ranges{memory,true};
  buffer<chunk> data{memory,true};
  buffer<uint64_t> row{memory,true};
  buffer<size_t> dirty{memory,true};

  bool prepare(size_t nodes, size_t words) noexcept {
    return work.take(nodes) && work.take(words) && work.take(words) &&
           ranges.resize(nodes,err) && data.reserve(nodes,err) &&
           row.resize(words,err) && dirty.resize(words,err);
  }

  bool append(chunk c) noexcept {
    if (data.size() == data.capacity() && !work.take(data.size())) return false;
    return data.push(c,err);
  }

  bool build(const graph& g, const buffer<uint64_t>& names, size_t base) noexcept {
    if (!work.take(names.size())) return false;
    for (size_t i = 0; i < names.size(); ++i) {
      ranges[base+names[i]] = {data.size(),1};
      if (!append({i/64,uint64_t{1} << (i%64)})) return false;
    }
    for (size_t i = g.topological.size(); i; --i) {
      if (!work.take()) return false;
      const auto id = g.topological[i-1];
      const auto& node = g.nodes[id];
      if (node.kind != node_kind::inner) continue;
      size_t count{};
      for (size_t j = 0; j < node.outgoing_count; ++j) {
        if (!work.take()) return false;
        const auto child = g.edges[g.outgoing[node.outgoing_begin+j]].child;
        const auto part = ranges[base+child];
        if (!work.take(part.count)) return false;
        for (size_t k = 0; k < part.count; ++k) {
          const auto c = data[part.first+k];
          if (!row[c.word]) dirty[count++] = c.word;
          row[c.word] |= c.bits;
        }
      }
      if (!work.take(count)) return false;
      ranges[base+id] = {data.size(),count};
      for (size_t j = 0; j < count; ++j) {
        const auto w = dirty[j];
        if (!append({w,row[w]})) return false;
        row[w] = 0;
      }
    }
    return true;
  }

  bool materialize(size_t id) noexcept {
    const auto part = ranges[id];
    if (!work.take(row.size()+part.count)) return false;
    for (auto& word : row) word = 0;
    for (size_t k = 0; k < part.count; ++k) {
      const auto c = data[part.first+k];
      row[c.word] = c.bits;
    }
    return true;
  }

  bool compare(size_t id, size_t other, bool& equal) noexcept {
    const auto part = ranges[other];
    equal = ranges[id].count == part.count;
    if (!work.take() || (equal && !work.take(part.count))) return false;
    for (size_t k = 0; equal && k < part.count; ++k) {
      const auto c = data[part.first+k];
      equal = row[c.word] == c.bits;
    }
    return true;
  }
};

struct scheduler {
  const joint_proof_request& req;
  proof_priority_stats& stats;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  buffer<uint64_t> masks{memory,true}, slots{memory,true};
  sparse_covers sparse{memory,work,err};
  size_t words{}, leaves{}, limit{};
  prefix changed{}, placebo{};

  bool covers(const graph& g, const buffer<uint64_t>& names, size_t base) noexcept {
    if (!work.take(names.size())) return false;
    for (size_t i = 0; i < names.size(); ++i)
      masks[(base+names[i])*words+i/64] = uint64_t{1} << (i%64);
    // All choices in a physical child slot have the same cover. Unioning
    // all children includes every stored alias and counts each tip once.
    for (size_t i = g.topological.size(); i; --i) {
      if (!work.take()) return false;
      const auto id = g.topological[i-1];
      const auto& node = g.nodes[id];
      if (node.kind != node_kind::inner) continue;
      auto* out = masks.data() + (base+id)*words;
      for (size_t j = 0; j < node.outgoing_count; ++j) {
        if (!work.take(1+words)) return false;
        const auto child = g.edges[g.outgoing[node.outgoing_begin+j]].child;
        const auto* in = masks.data() + (base+child)*words;
        for (size_t k = 0; k < words; ++k) out[k] |= in[k];
      }
    }
    return true;
  }

  bool index(const graph& g, size_t base) noexcept {
    // Visit ascending local IDs only to choose a representative of aliases.
    for (size_t id = 0; id < g.nodes.size(); ++id) {
      if (!work.take()) return false;
      if (g.nodes[id].kind != node_kind::inner) continue;
      if (masks.empty() && !sparse.materialize(base+id)) return false;
      const auto* row = masks.empty() ? sparse.row.data() : masks.data() + (base+id)*words;
      if (!work.take(words)) return false;
      uint64_t bits{}, hash{0x9e3779b97f4a7c15ULL};
      bool proposal = req.cut || req.cut_mask;
      for (size_t k = 0; k < words; ++k) {
        bits += unsigned(__builtin_popcountll(row[k]));
        hash = mix(hash ^ row[k]);
        if (proposal && row[k] != (req.cut_mask ? req.cut_mask[k] : k ? 0 : req.cut)) proposal = false;
      }
      if (bits < 2 || bits >= leaves) continue;
      size_t at = hash % slots.size();
      while (slots[at]) {
        if (masks.empty()) {
          bool equal{};
          if (!sparse.compare(base+id,slots[at]-1,equal)) return false;
          if (equal) break;
        } else {
          if (!work.take(1+words)) return false;
          const auto* other = masks.data() + (slots[at]-1)*words;
          size_t k{};
          while (k < words && row[k] == other[k]) ++k;
          if (k == words) break;
        }
        if (++at == slots.size()) at = 0;
      }
      if (slots[at] > base) continue; // Already counted in this graph.
      const bool born = !slots[at];
      slots[at] = base+id+1;
      if (!base) { ++stats.previous_covers; continue; }
      ++stats.current_covers;
      stats.added += born;
      // The explicit named request takes precedence in both schedules.
      if (proposal) continue;
      stats.eligible += born;
      const auto balance = bits < leaves-bits ? bits : leaves-bits;
      // Evaluate both prefixes in both arms. Equal discovery cost and
      // cardinality, without conditioning the blind sample on novelty.
      if ((born && !changed.insert({balance,hash,id,true},limit,work)) ||
          !placebo.insert({0,mix(hash^req.priority_seed),id,born},limit,work)) return false;
    }
    return true;
  }

  bool run(const graph& current) noexcept {
    graph previous;
    buffer<uint64_t> before{memory,true}, after{memory,true};
    if (!load_joint_graph(req.previous_source,previous,memory,work,err) ||
        !topology_intake::collect_leaves(previous,false,before,work,err) ||
        !topology_intake::collect_leaves(current,false,after,work,err) ||
        !topology_intake::same_observations(previous,before,current,after,work,err)) return false;
    leaves = before.size();
    words = leaves/64+1; // The reserved UA bit stays clear.
    if ((req.cut && (leaves > 64 || req.cut_mask)) || (req.cut_mask ? req.cut_words != words : req.cut_words != 0))
      return fail(err,errc::invalid_graph,leaves,"priority cut has an invalid stride");
    limit = (leaves > 4096 ? 12 : 32) - (req.cut || req.cut_mask);
    const auto old = previous.nodes.size(), now = current.nodes.size();
    if (now > SIZE_MAX-old || old+now > SIZE_MAX/2)
      return fail(err,errc::resource_limit,now,"priority covers exceed discovery scratch");
    const auto nodes = old+now;
    if (words > 64 || nodes > (memory.limit()-memory.current())/sizeof(uint64_t)/(words+2)) {
      if (!work.take(2*nodes) || !slots.resize(2*nodes,err) || !sparse.prepare(nodes,words) ||
          !sparse.build(previous,before,0) || !sparse.build(current,after,old)) return false;
    } else {
      if (!work.take(nodes*(words+2)) || !masks.resize(nodes*words,err) ||
          !slots.resize(2*nodes,err) || !covers(previous,before,0) || !covers(current,after,old)) return false;
    }
    if (!index(previous,0) || !index(current,old) || !work.take(2*changed.count)) return false;
    stats.removed = stats.previous_covers - (stats.current_covers-stats.added);
    stats.count = changed.count;
    for (size_t i = 0; i < changed.count; ++i) {
      stats.changed_nodes[i] = changed.list[i].node;
      const auto& c = (req.priority == proof_priority::shuffle ? placebo : changed).list[i];
      stats.selected_nodes[i] = c.node;
      stats.selected_changed[i] = c.added;
    }
    return work.take(0);
  }
};
} // namespace

bool select_proof_priority(const graph& source, const joint_proof_request& req,
                           proof_priority_stats& stats, error& err) noexcept {
  stats = {};
  if (!req.previous_source) { stats.status = "initial"; return true; }
  constexpr uint64_t max_bytes = uint64_t{256} << 20;
  memory_budget memory{req.bytes < max_bytes ? req.bytes : max_bytes};
  topology_bound_meter work{req.work/32};
  work.deadline_ns = req.produce_end;
  const bool complete = scheduler{req,stats,memory,work,err}.run(source);
  if (!complete) {
    // A clipped comparison never publishes a partial sample of covers.
    stats = {};
    if (work.stop == topology_bound_stop::work_limit) stats.status = "work_cap";
    else if (work.stop == topology_bound_stop::deadline) stats.status = "deadline";
    else if (err.code == errc::resource_limit) stats.status = "memory_cap";
    else return false;
    err = {};
  } else stats.status = "complete";
  stats.allowance = work.limit;
  stats.work = work.used;
  stats.peak_bytes = memory.peak();
  return true;
}

const char* proof_priority_name(proof_priority mode) noexcept {
  switch (mode) {
    case proof_priority::normal: return "normal";
    case proof_priority::changed: return "changed";
    case proof_priority::shuffle: return "shuffle";
    case proof_priority::obligation: return "obligation";
    case proof_priority::obligation_shuffle: return "obligation-shuffle";
  }
  return "unknown";
}

void proof_priority_fields(ogi::io::json_writer& j, const joint_proof_request& req,
                           const joint_proof_result& result) noexcept {
  if (req.priority == proof_priority::normal || !req.grammar || req.receipt) return;
  const auto& s = result.priority;
  j.key("proof_priority").object().field("mode",proof_priority_name(req.priority))
   .field("status",s.status).field("seed",req.priority_seed).field("previous_generation",req.previous_generation)
   .field("allowance",s.allowance).field("work",s.work).field("peak_bytes",s.peak_bytes)
   .field("previous_covers",s.previous_covers).field("current_covers",s.current_covers)
   .field("added",s.added).field("removed",s.removed).field("eligible",s.eligible)
   .field("count",s.count).field("nominated",s.nominated).field("changed_nominated",s.changed_nominated)
   .field("probe_cases",s.probe_cases).field("receipt_cases",s.receipt_cases).key("changed_nodes").array();
  for (size_t i = 0; i < s.count; ++i) j.number(s.changed_nodes[i]);
  j.end().key("selected_nodes").array();
  for (size_t i = 0; i < s.count; ++i) j.number(s.selected_nodes[i]);
  j.end();
  if (req.priority == proof_priority::obligation || req.priority == proof_priority::obligation_shuffle) {
    const auto& a = s.obligation;
    j.key("obligation").object().field("work",a.work).field("probe_updates",a.probe_updates)
     .field("receipt_updates",a.receipt_updates).field("rounds",a.rounds).field("ranked",a.ranked)
     .field("feedback",a.feedback).field("moved",a.moved).field("competitive",a.competitive)
     .field("reordered",a.reordered).field("first_target",a.first_target);
    const auto list = [&](const char* name, const uint64_t* values) noexcept {
      j.key(name).array();
      for (size_t i = 0; i < a.first_count; ++i) j.number(values[i]);
      j.end();
    };
    list("first_before",a.first_before);
    list("first_order",a.first_order);
    list("first_tiers",a.first_tiers);
    list("first_scores",a.first_scores);
    list("first_costs",a.first_costs);
    list("first_present",a.first_present);
    list("first_omitted",a.first_omitted);
    j.end();
  }
  j.end();
}
} // namespace matsen::larch3
