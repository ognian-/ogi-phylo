#include "topology_certify_attainment.hpp"
#include "dag_fitch_chart_unit.hpp"
#include <larch3/dag_fitch_chart.hpp>

namespace matsen {
namespace {

constexpr uint64_t none = __UINT64_MAX__;

bool same_digest(const ogi::sha256_digest& a, const ogi::sha256_digest& b) noexcept {
  for (size_t i = 0; i < sizeof(a.bytes); ++i) if (a.bytes[i] != b.bytes[i]) return false;
  return true;
}

bool pin_source(const graph& source, topology_bound_input input, const uint64_t* leaves,
                memory_budget& memory, topology_bound_meter& work,
                ogi::sha256_digest& digest, error& err) noexcept {
  if (!source.finalized || !source.memory || source.root >= source.nodes.size() ||
      input.sites != source.reference_sequence.size || !input.leaves || !leaves ||
      (input.sites && !input.columns) || input.leaves >= source.nodes.size())
    return fail(err, errc::invalid_graph, 0, "invalid Source and original basis for score-only attainment");
  // The graph pin covers the ordered production table and the named-rank
  // binding. The companion observation pin covers names and their states.
  // Inner stored genomes are immaterial to the free-label objective.
  constexpr char domain[]{"larch3-topology-certify-source:v1"};
  uint64_t length{}, words{};
  if (!checked_mul(source.edges.size(), 3, words) || !checked_add(words, input.leaves, words) ||
      !checked_add(words, 4, words) || !checked_mul(words, 8, length) ||
      !checked_add(length, sizeof(domain), length) || length > __SIZE_MAX__ || length > none / 8)
    return fail(err, errc::overflow, 0, "Source production pin extent overflows");
  buffer<uint8_t> bytes{memory,true};
  if (!work.take(length) || !bytes.resize(size_t(length),err)) return false;
  size_t at{};
  const auto append = [&](uint64_t value) noexcept {
    for (unsigned byte = 0; byte < 8; ++byte) {
      bytes[at++] = uint8_t(value);
      value >>= 8;
    }
  };
  for (const char byte : domain) bytes[at++] = uint8_t(byte);
  append(source.root);
  append(source.nodes.size());
  append(source.edges.size());
  append(input.leaves);
  for (uint64_t id = 0; id < source.edges.size(); ++id) {
    if (!work.take()) return false;
    const auto& edge = source.edges[id];
    append(edge.parent);
    append(edge.clade);
    append(edge.child);
  }
  for (uint64_t rank = 0; rank < input.leaves; ++rank) {
    if (!work.take()) return false;
    append(leaves[rank]);
  }
  if (!work.take(length)) return false;
  if (!ogi::sha256({bytes.data(),bytes.size()},digest))
    return fail(err,errc::overflow,0,"Source production pin could not be calculated");
  return work.take(0);
}

struct parse_vertex { uint64_t source{}, parent{none}, children{}, leaf_rank{none}; };

// An empty proposal requests the first stored choice in every group.
// Otherwise the proposal must cover exactly one complete rooted parse in
// breadth-first order. Nothing is copied from the original node/edge payload.
bool read_parse(const graph& source, topology_bound_input input, const uint64_t* named,
                const topology_attainment_choice* choices, size_t count, bool proposed,
                memory_budget& memory, topology_bound_meter& work,
                buffer<parse_vertex>& nodes, buffer<uint64_t>& leaf_index,
                buffer<topology_attainment_choice>& selected, error& err) noexcept {
  if (proposed && (!choices || !count || count >= source.nodes.size()))
    return fail(err,errc::invalid_graph,count,"invalid Source derivation choice extent");
  buffer<uint64_t> index{memory,true};
  const auto node_limit = source.nodes.size();
  if (!work.take(node_limit) || !index.resize(node_limit,err)) return false;
  for (auto& value : index) value = none;
  if (!nodes.push({source.root},err)) return false;
  index[source.root] = 0;
  uint64_t seen_leaves{};
  for (size_t head = 0; head < nodes.size(); ++head) {
    if (!work.take()) return false;
    const auto id = nodes[head].source;
    const auto& node = source.nodes[id];
    if (node.outgoing_begin > source.outgoing.size() ||
        node.outgoing_count > source.outgoing.size() - node.outgoing_begin ||
        (id == source.root ? node.kind != node_kind::ua :
         node.kind != (node.outgoing_count ? node_kind::inner : node_kind::leaf)))
      return fail(err,errc::invalid_graph,id,"invalid Source node in selected derivation");
    if (node.kind == node_kind::leaf) ++seen_leaves;
    uint64_t groups{};
    for (uint64_t child_at = 0; child_at < node.outgoing_count; ++groups) {
      const auto first = source.outgoing[node.outgoing_begin + child_at];
      const auto ordinal = selected.size();
      if (proposed && ordinal >= count)
        return fail(err,errc::invalid_graph,ordinal,"selected derivation has a missing child group");
      const auto edge_id = proposed ? choices[ordinal].edge : first;
      if (edge_id >= source.edges.size() || (proposed &&
          (choices[ordinal].parent != id || choices[ordinal].group != groups)))
        return fail(err,errc::invalid_graph,ordinal,"invalid selected Source production identity");
      bool found{};
      while (child_at < node.outgoing_count) {
        if (!work.take()) return false;
        const auto candidate = source.outgoing[node.outgoing_begin + child_at];
        if (candidate >= source.edges.size() || source.edges[candidate].parent != id)
          return fail(err,errc::invalid_graph,id,"Source child-group order does not match its production table");
        if (source.edges[candidate].clade != groups) break;
        found |= candidate == edge_id;
        ++child_at;
      }
      const auto child = source.edges[edge_id].child;
      if (!found || child >= node_limit || index[child] != none)
        return fail(err,errc::invalid_graph,ordinal,"selected Source production is foreign or repeats a node");
      index[child] = nodes.size();
      if (!nodes.push({child,head},err) || !selected.push({id,groups,edge_id},err)) return false;
    }
    if (!head && groups != 1)
      return fail(err,errc::invalid_graph,id,"attainment requires a unary selected reference ancestor");
    nodes[head].children = groups;
  }
  if (seen_leaves != input.leaves || (proposed && selected.size() != count))
    return fail(err,errc::invalid_graph,seen_leaves,"selected Source derivation has different leaf coverage");
  if (!work.take(input.leaves) || !leaf_index.resize(size_t(input.leaves),err)) return false;
  for (uint64_t rank = 0; rank < input.leaves; ++rank) {
    if (!work.take()) return false;
    const auto id = named[rank];
    if (id >= node_limit || index[id] == none || source.nodes[id].kind != node_kind::leaf ||
        nodes[index[id]].leaf_rank != none)
      return fail(err,errc::invalid_graph,rank,"selected Source derivation omits or misidentifies a named leaf");
    leaf_index[rank] = index[id];
    nodes[index[id]].leaf_rank = rank;
  }
  return true;
}

struct score_cell {
  uint64_t mark{}, dirty_children{}, remaining{};
  uint64_t costs[4]{};
};

bool score_parse(topology_bound_input input, const buffer<parse_vertex>& nodes,
                 const buffer<uint64_t>& leaf_index, memory_budget& memory,
                 topology_bound_meter& work, uint64_t& total, uint64_t& ua, error& err,
                 uint64_t* original_scores) noexcept {
  buffer<score_cell> cells{memory,true};
  buffer<uint64_t> ready{memory,true};
  if (!work.take(nodes.size()) || !cells.resize(nodes.size(),err) || !ready.reserve(nodes.size(),err)) return false;
  total = ua = 0;
  for (size_t site = 0; site < input.sites; ++site) {
    if (!work.take()) return false;
    const auto& column = input.columns[site];
    const auto reference_mask = unsigned(column.reference_mask);
    if (!reference_mask || reference_mask > 8 || (reference_mask & (reference_mask - 1)) ||
        column.size > input.leaves || (column.size && !column.deviations))
      return fail(err,errc::invalid_graph,site+1,"invalid original observation column in score-only checker");
    if (!column.size) {
      if (original_scores) original_scores[site] = 0;
      continue;  // All tips and the fixed UA match.
    }
    const auto stamp = site + 1;
    const auto reference = unsigned(__builtin_ctz(reference_mask));
    ready.clear();
    uint64_t previous{};
    for (size_t j = 0; j < column.size; ++j) {
      if (!work.take()) return false;
      const auto& item = column.deviations[j];
      const auto mask = unsigned(item.mask);
      if (item.leaf >= input.leaves || (j && item.leaf <= previous) ||
          !mask || mask > 8 || (mask & (mask - 1)) || mask == reference_mask)
        return fail(err,errc::invalid_graph,site+1,"invalid sparse leaf state in score-only checker");
      previous = item.leaf;
      auto child = leaf_index[item.leaf];
      auto& tip = cells[child];
      tip = {stamp,0,0,{none,none,none,none}};
      tip.costs[__builtin_ctz(mask)] = 0;
      if (!ready.push(child,err)) return false;
      // Mark the union of affected paths up to the biological root. Shared
      // ancestors receive one dependency per affected child, not per tip.
      while (child != 1) {
        if (!work.take()) return false;
        child = nodes[child].parent;
        auto& parent = cells[child];
        if (parent.mark == stamp) {
          ++parent.dirty_children;
          ++parent.remaining;
          break;
        }
        parent = {stamp,1,1,{}};
      }
    }
    for (size_t head = 0; head < ready.size(); ++head) {
      if (!work.take()) return false;
      const auto id = ready[head];
      auto& cell = cells[id];
      const auto& node = nodes[id];
      if (cell.dirty_children > node.children)
        return fail(err,errc::invalid_graph,site+1,"sparse score dependency exceeds its Source child count");
      // A child whose leaves all match the reference closes to zero at
      // reference and one at each other state, regardless of its shape.
      const auto constant_children = node.children - cell.dirty_children;
      for (unsigned state = 0; state < 4; ++state)
        if (state != reference && cell.costs[state] != none &&
            !checked_add(cell.costs[state],constant_children,cell.costs[state]))
          return fail(err,errc::overflow,site+1,"score-only inside cost overflows");
      if (id == 1) {
        uint64_t minimum = none;
        for (const auto cost : cell.costs) if (cost < minimum) minimum = cost;
        // Prefer an inside minimizer when reference closure ties. This is
        // the actual UA convention of Larch3's fixed-tree Fitch assignment.
        const auto change = uint64_t(cell.costs[reference] != minimum);
        uint64_t charged{};
        if (minimum == none || !checked_add(minimum,change,charged) ||
            !checked_add(total,charged,total) || !checked_add(ua,change,ua))
          return fail(err,errc::overflow,site+1,"score-only reference closure overflows");
        if (original_scores) original_scores[site] = charged;
        break;
      }
      uint64_t closed[4]{};
      if (!dag_fitch_chart_unit::close_unit_edge(cell.costs,closed,err)) return false;
      const auto parent_id = node.parent;
      auto& parent = cells[parent_id];
      for (unsigned state = 0; state < 4; ++state)
        if (closed[state] == none || !checked_add(parent.costs[state],closed[state],parent.costs[state]))
          return fail(err,errc::overflow,site+1,"score-only child closure overflows");
      if (!parent.remaining) return fail(err,errc::invalid_graph,id,"missing Source scoring dependency");
      if (!--parent.remaining && !ready.push(parent_id,err)) return false;
    }
  }
  return work.take(0);
}

bool examine_parse(const graph& source, topology_bound_input input, const uint64_t* names,
                   const topology_attainment_choice* proposal, size_t count, bool supplied,
                   memory_budget& memory, topology_bound_meter& work,
                   buffer<topology_attainment_choice>& selected,
                   uint64_t& total, uint64_t& ua, error& err, uint64_t* original_scores = nullptr) noexcept {
  buffer<parse_vertex> nodes{memory,true};
  buffer<uint64_t> leaf_index{memory,true};
  return read_parse(source,input,names,proposal,count,supplied,memory,work,nodes,leaf_index,selected,err) &&
         score_parse(input,nodes,leaf_index,memory,work,total,ua,err,original_scores);
}

bool chart_candidate(const graph& source, memory_budget& memory, topology_bound_meter& work,
                     uint64_t incumbent, buffer<topology_attainment_choice>& proposal,
                     uint64_t& expected_score, topology_attainment& report,
                     uint64_t& chart_peak, error& err) noexcept {
  const auto room = memory.limit() - memory.current();
  const auto remaining = work.limit - work.used;
  const auto slice = remaining - remaining / 3;
  if (!slice || room < 2) {
    report.chart_stop = slice ? topology_bound_stop::memory_limit : topology_bound_stop::work_limit;
    return true;
  }
  const auto root_live = memory.current();
  memory_budget scratch{room / 4};
  memory_budget owner{room - room / 4};
  struct checkpoint { topology_bound_meter& meter; uint32_t checks{}; } poll{work};
  dag_fitch_chart chart;
  dag_fitch_chart_metrics metrics{};
  dag_fitch_chart_limits limits{};
  limits.max_work = slice;
  limits.max_nodes = source.nodes.size();
  limits.max_edges = source.edges.size();
  limits.relaxation = false;
  limits.cancellation = work.cancellation;
  if (work.deadline_ns) {
    limits.interruption_context = &poll;
    limits.interrupted = [](void* opaque) noexcept {
      auto& point = *static_cast<checkpoint*>(opaque);
      return (++point.checks % 4096 == 0) && !point.meter.take(0);
    };
  }
  bool okay = chart.initialize(source,source,owner,scratch,limits,metrics,err);
  if (okay && metrics.initialized) okay = chart.seed_witness(scratch,metrics,err,work.cancellation);
  if (okay && metrics.initialized && !metrics.terminal)
    okay = chart.solve(scratch,metrics,err,work.cancellation);
  if (metrics.work > slice || metrics.work > work.limit - work.used)
    return fail(err,errc::invalid_graph,0,"Source chart exceeded its reserved work slice");
  work.used += metrics.work;
  report.chart_work = metrics.work;
  chart_peak = root_live + owner.peak() + scratch.peak();  // Conservative overlap bound.
  if (!work.take(0)) { report.chart_stop = work.stop; err = {}; return false; }
  if (!okay && err.code != errc::resource_limit) return false;
  if (!metrics.optimal) {
    report.chart_stop = metrics.stop == dag_fitch_chart_stop::memory_limit ||
                        err.code == errc::resource_limit ? topology_bound_stop::memory_limit :
                        topology_bound_stop::work_limit;
  }
  err = {};
  if (metrics.optimal && (!metrics.witness_available || metrics.best_score > incumbent))
    return fail(err,errc::invalid_graph,incumbent,"exact Source chart disagrees with a checked Source derivation");
  if (!metrics.witness_available || metrics.best_score >= incumbent) {
    report.chart_exact = metrics.optimal && metrics.best_score == incumbent;
    return true;
  }

  buffer<uint64_t> edges{scratch,true};
  uint64_t selection_work{};
  const auto selection_cap = work.limit - work.used;
  if (!selection_cap) {
    report.chart_stop = topology_bound_stop::work_limit;
    return true;
  }
  const bool selected = chart.select_source_witness(source,scratch,selection_cap,edges,selection_work,err,work.cancellation);
  if (selection_work > work.limit - work.used)
    return fail(err,errc::invalid_graph,0,"Source derivation walk exceeded its work slice");
  work.used += selection_work;
  report.chart_work += selection_work;
  chart_peak = root_live + owner.peak() + scratch.peak();
  if (!work.take(0)) { report.chart_stop = work.stop; err = {}; return false; }
  if (!selected) {
    if (err.code != errc::resource_limit) return false;
    report.chart_stop = selection_work == selection_cap ? topology_bound_stop::work_limit : topology_bound_stop::memory_limit;
    err = {};
    return true;
  }
  chart.reset();
  uint64_t capacity{};
  // Only the compact edge stream remains outside the root byte provider.
  if (!checked_mul(edges.size(),sizeof(topology_attainment_choice),capacity) ||
      !checked_add(capacity,64,capacity))
    return fail(err,errc::overflow,0,"Source choice receipt capacity overflows");
  if (capacity > room - scratch.current()) {
    report.chart_stop = topology_bound_stop::memory_limit;
    return true;
  }
  if (!work.take(edges.size()) || !proposal.resize(edges.size(),err)) {
    report.chart_stop = work.stop == topology_bound_stop::none ? topology_bound_stop::memory_limit : work.stop;
    return false;
  }
  for (size_t i = 0; i < edges.size(); ++i) {
    const auto id = edges[i];
    const auto& edge = source.edges[id];
    proposal[i] = {edge.parent,edge.clade,id};
  }
  const auto transfer_peak = memory.current() + scratch.current();
  if (transfer_peak > chart_peak) chart_peak = transfer_peak;
  expected_score = metrics.best_score;
  report.chart_exact = metrics.optimal;
  return true;
}

} // namespace

bool pin_topology_source(const graph& source, topology_bound_input input, const uint64_t* named,
                         memory_budget& memory, topology_bound_meter& work,
                         ogi::sha256_digest& digest, error& err) noexcept {
  return pin_source(source, input, named, memory, work, digest, err);
}

bool replay_topology_attainment(const graph& source, topology_bound_input input, const uint64_t* names,
                                const topology_attainment_choice* choices, size_t count,
                                const ogi::sha256_digest& expected, memory_budget& memory,
                                topology_bound_meter& work, uint64_t& total, uint64_t& ua, error& err,
                                uint64_t* original_scores) noexcept {
  ogi::sha256_digest pin{};
  if (!pin_source(source,input,names,memory,work,pin,err)) return false;
  if (!same_digest(pin,expected)) return fail(err,errc::invalid_graph,0,"Source production pin differs during attainment replay");
  buffer<topology_attainment_choice> selected{memory,true};
  uint64_t verified{}, actual_ua{};
  if (!examine_parse(source,input,names,choices,count,true,memory,work,selected,verified,actual_ua,err,
                     original_scores)) return false;
  total = verified;
  ua = actual_ua;
  return true;
}

bool attain_topology_score(const graph& source, topology_bound_input input, const uint64_t* named,
                           memory_budget& memory, topology_bound_meter& work,
                           buffer<topology_attainment_choice>& choices,
                           topology_attainment& report, uint64_t& chart_peak, error& err) noexcept {
  err = {};
  if (!choices.empty()) return fail(err,errc::invalid_graph,0,"attainment expects an empty choice receipt");
  report = {};
  chart_peak = 0;
  if (!pin_source(source,input,named,memory,work,report.source_sha256,err)) return false;
  report.source_pin_available = true;

  buffer<topology_attainment_choice> seed{memory};
  uint64_t total{}, ua{};
  if (!examine_parse(source,input,named,nullptr,0,false,memory,work,seed,total,ua,err)) return false;
  choices = static_cast<buffer<topology_attainment_choice>&&>(seed);
  report.total = total;
  report.actual_ua = ua;
  report.available = report.ua_available = true;
  if (!total || choices.size() == source.edges.size()) return true;

  buffer<topology_attainment_choice> proposal{memory,true};
  uint64_t expected{};
  if (!chart_candidate(source,memory,work,total,proposal,expected,report,chart_peak,err)) return false;
  if (proposal.empty()) return true;
  const bool exact = report.chart_exact;
  report.chart_exact = false;
  buffer<topology_attainment_choice> checked{memory};
  if (!examine_parse(source,input,named,proposal.data(),proposal.size(),true,memory,work,checked,total,ua,err)) {
    report.chart_stop = work.stop == topology_bound_stop::none ? topology_bound_stop::memory_limit : work.stop;
    return false;
  }
  if (total != expected || total >= report.total)
    return fail(err,errc::invalid_graph,total,"improved Source chart score disagrees with independent attainment");
  choices = static_cast<buffer<topology_attainment_choice>&&>(checked);
  report.total = total;
  report.actual_ua = ua;
  report.chart_exact = exact;
  return true;
}

} // namespace matsen
