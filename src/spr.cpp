#include <ogi/magic/cstddef.hpp>
#include <ogi_phylo/spr.hpp>
#include <ogi_phylo/grammar_production_edit.hpp>
#include "ordinary_zero_traceback_internal.hpp"
#include <ogi_phylo/sampling_view.hpp>
#include <ogi_phylo/anchored.hpp>
#include <ogi/external_id_index.hpp>
#include <ogi/ranges.hpp>
#include "genome_transfer.hpp"
#include "graph_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none = spr_no_id;
void add(uint64_t& value, uint64_t amount = 1) noexcept {
  value = amount > __UINT64_MAX__ - value ? __UINT64_MAX__ : value + amount;
}
void add(genome_work& target, const genome_work& value) noexcept {
  add(target.branch_visits, value.branch_visits); add(target.leaf_visits, value.leaf_visits);
  add(target.shared_subtrees_skipped, value.shared_subtrees_skipped);
  add(target.shared_entries_skipped, value.shared_entries_skipped);
}
struct snapshot_timer {
  uint64_t& total;
  uint64_t start{clock_ns()};
  ~snapshot_timer() { add(total, clock_ns() - start); }
};
struct snapshot_account {
  spr_metrics& target;
  const graph& result;
  uint64_t start{clock_ns()};
  genome_work count{}, write{};
  bool succeeded{};
  snapshot_account(spr_metrics& metrics, const graph& output) noexcept : target{metrics}, result{output} {
    add(target.snapshot_calls);
  }
  ~snapshot_account() {
    add(target.snapshot_attempt_ns, clock_ns() - start);
    add(target.snapshot_mutation_count_work, count); add(target.snapshot_mutation_write_work, write);
    if (!succeeded) { add(target.snapshot_failures); return; }
    // Keep the older combined work and completed/output observations success-only.
    genome_work total{}; add(total, count); add(total, write);
    add(target.genome_branch_visits, total.branch_visits); add(target.genome_leaf_visits, total.leaf_visits);
    add(target.genome_shared_subtrees_skipped, total.shared_subtrees_skipped);
    add(target.genome_shared_entries_skipped, total.shared_entries_skipped);
    add(target.snapshot_genome_ns, result.metrics.genome_ns);
    add(target.snapshot_structure_ns, result.metrics.validation_ns);
    target.snapshot_output_genome_branches = result.genome_storage.stored_nodes();
    target.snapshot_output_genome_branch_bytes = result.genome_storage.stored_node_bytes();
    target.snapshot_output_genome_index_bytes = result.genome_storage.index_bytes();
  }
};
struct snapshot_transfer_account {
  spr_metrics& target;
  const snapshot_detail::shared_genome_transfer& transfer;
  uint64_t retained_plan_bytes{};
  uint64_t start{clock_ns()};
  ~snapshot_transfer_account() {
    add(target.snapshot_transfer_ns, clock_ns() - start);
    const auto& work = transfer.metrics();
    add(target.snapshot_transfer_calls, work.calls); add(target.snapshot_transfer_failures, work.failures);
    add(target.snapshot_transfer_roots, work.roots); add(target.snapshot_transfer_zeroed_bytes, work.zeroed_bytes);
    add(target.snapshot_transfer_branches, work.branches); add(target.snapshot_transfer_memo_hits, work.memo_hits);
    add(target.snapshot_transfer_intern_attempts, work.intern_attempts);
    add(target.snapshot_transfer_intern_hits, work.intern_hits); add(target.snapshot_transfer_new_branches, work.new_branches);
    add(target.snapshot_transfer_plan_ns, work.plan_ns);
    if (work.source_branches > target.snapshot_transfer_source_branches)
      target.snapshot_transfer_source_branches = work.source_branches;
    if (work.map_slots > target.snapshot_transfer_map_slots) target.snapshot_transfer_map_slots = work.map_slots;
    if (work.map_bytes > target.snapshot_transfer_map_bytes) target.snapshot_transfer_map_bytes = work.map_bytes;
    auto payload = retained_plan_bytes; add(payload, work.map_bytes);
    if (payload > target.snapshot_plan_bytes) target.snapshot_plan_bytes = payload;
  }
};
struct snapshot_transfer_cleanup {
  spr_metrics& target;
  snapshot_detail::shared_genome_transfer& transfer;
  ~snapshot_transfer_cleanup() {
    const auto start = clock_ns();
    transfer.release_workspace();
    add(target.snapshot_transfer_ns, clock_ns() - start);
  }
};
int ref_base(uint8_t value) noexcept {
  switch (value) {
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 0;
  }
}
bool same_float(float a, float b) noexcept {
  uint32_t x{}, y{}; ogi::magic::memcpy(&x, &a, sizeof(x)); ogi::magic::memcpy(&y, &b, sizeof(y)); return x == y;
}
bool finite(float value) noexcept {
  uint32_t bits{}; ogi::magic::memcpy(&bits, &value, sizeof(bits)); return (bits & 0x7f800000U) != 0x7f800000U;
}
bool same_text(const graph& a, text_ref x, const graph& b, text_ref y) noexcept {
  if (x.size != y.size || x.offset > a.strings.size() || x.size > a.strings.size() - x.offset ||
      y.offset > b.strings.size() || y.size > b.strings.size() - y.offset) return false;
  if (!x.size) return true;
  const auto left = ogi::range{a.strings.iter_at(x.offset), a.strings.iter_at(x.offset + x.size)};
  const auto right = ogi::range{b.strings.iter_at(y.offset), b.strings.iter_at(y.offset + y.size)};
  return ogi::equal(left, right);
}
uint64_t random_value(uint64_t& state) noexcept {
  if (!state) state = 0x9e3779b97f4a7c15ULL;
  state ^= state >> 12; state ^= state << 25; state ^= state >> 27;
  return state * 2685821657736338717ULL;
}
text_ref sample_name(const graph& g, uint64_t id) noexcept {
  const auto& n = g.nodes[id];
  return n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
}
bool sample_index_failure(ogi::external_id_index_errc reason,error& err) noexcept {
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"SPR sample index overflow":"SPR sample index is invalid");
}
bool unique_samples(const graph& g, memory_budget& memory, bool force_collisions, error& err) noexcept {
  uint64_t leaves = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) leaves += g.nodes[i].kind == node_kind::leaf;
  if (leaves > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "SPR sample index overflow");
  size_t capacity = 1;
  while (capacity < leaves * 2) {
    if (capacity > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "SPR sample index overflow");
    capacity *= 2;
  }
  buffer<uint64_t> index{memory, true};
  if (!index.resize(capacity, err)) return false;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf) {
    const auto text = sample_name(g, i);
    if (!text.size) return fail(err, errc::unsupported, i, "SPR requires nonempty explicit sample names; CG-derived fallback is not used");
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (uint64_t j = 0; j < text.size; ++j) hash = (hash ^ g.strings[text.offset+j]) * 0x100000001b3ULL;
    if (force_collisions) hash = 0;
    struct sample_request {const graph& source;text_ref text;} request{g,text};
    const auto position=ogi::probe_external_ids({index.data(),index.size()},hash,
      {&request,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        const auto& value=*static_cast<sample_request*>(context);
        return id&&same_text(value.source,value.text,value.source,sample_name(value.source,id-1))?action::match:action::next;
      }});
    if(!position)return sample_index_failure(position.error(),err);
    if(position->id)return fail(err,errc::invalid_graph,i,"SPR sample identities must be unique");
    index[position->slot] = i+1;
  }
  return true;
}
bool unique_view_samples(const sampled_tree_view& view, memory_budget& memory,
                         bool force_collisions, error& err) noexcept {
  const auto& g = *view.source();
  uint64_t leaves{};
  for (uint64_t i = 0; i < view.node_count(); ++i) leaves += view.node_payload(i).kind == node_kind::leaf;
  if (leaves > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "SPR sample index overflow");
  size_t capacity = 1;
  while (capacity < leaves * 2) {
    if (capacity > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "SPR sample index overflow");
    capacity *= 2;
  }
  buffer<uint64_t> index{memory, true};
  if (!index.resize(capacity, err)) return false;
  for (uint64_t i = 0; i < view.node_count(); ++i) if (view.node_payload(i).kind == node_kind::leaf) {
    const auto text = sample_name(g, view.source_node_id(i));
    if (!text.size) return fail(err, errc::unsupported, i, "SPR requires nonempty explicit sample names; CG-derived fallback is not used");
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (uint64_t j = 0; j < text.size; ++j) hash = (hash ^ g.strings[text.offset+j]) * 0x100000001b3ULL;
    if (force_collisions) hash = 0;
    struct sample_request {const graph& source;const sampled_tree_view& view;text_ref text;} request{g,view,text};
    const auto position=ogi::probe_external_ids({index.data(),index.size()},hash,
      {&request,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        const auto& value=*static_cast<sample_request*>(context);
        return id&&same_text(value.source,value.text,value.source,sample_name(value.source,value.view.source_node_id(id-1)))?
          action::match:action::next;
      }});
    if(!position)return sample_index_failure(position.error(),err);
    if(position->id)return fail(err,errc::invalid_graph,i,"SPR sample identities must be unique");
    index[position->slot] = i+1;
  }
  return true;
}
}

struct spr_impl {
  const graph& base;
  load_options options;
  storage_pool pool{};
  append_table<spr_node> nodes{};
  append_table<spr_edge> edges{};
  buffer<uint64_t> active_ids{}, active_positions{};
  uint64_t root{}, live_nodes{}, live_edges{};
  root_genome_boundary frozen_boundary{};
  spr_anchor_provenance anchor{};
  bool anchored{};
  bool okay{};
  // One local SPR removes at most four old edges. Each unlink can change its
  // two neighbours; each of the two old parents receiving new edges can also
  // change its old tail. Thus <=14 old edges and <=6 old nodes are touched,
  // independent of total size/fanout. Spare entries keep this bound explicit.
  struct trial_journal {
    struct saved_node { uint64_t id{}; spr_node value{}; } nodes[8]{};
    struct saved_edge { uint64_t id{}; spr_edge value{}; } edges[16]{};
    uint32_t node_count{}, edge_count{};
    spr_result move{};
    uint64_t live_nodes{}, live_edges{}, active_count{};
    uint64_t removed_position{none}, previous_last{none};
  } trial{};
  uint64_t trial_sequence{};
  bool trial_pending{};
  spr_impl(const graph& source, const load_options& requested)
      : base{source}, options{requested}, active_ids{*requested.memory}, active_positions{*requested.memory}, root{source.root} {
    frozen_boundary = {&source.genome_storage, source.nodes[source.root].genome};
    // Initialization validates the caller seed once. Later snapshots borrow
    // only the frozen base, never that external boundary context.
    options.root_boundary = requested.root_boundary.storage
      ? root_genome_boundary{&source.genome_storage, source.nodes[source.root].genome}
      : root_genome_boundary{};
  }
  void refresh(spr_metrics& metrics) const noexcept {
    metrics.live_nodes = live_nodes; metrics.live_edges = live_edges;
    metrics.node_slots = nodes.size(); metrics.edge_slots = edges.size();
    metrics.planned_bytes = pool.metrics.planned_bytes; metrics.reserved_bytes = pool.metrics.reserved_bytes;
    metrics.metadata_bytes = pool.metrics.metadata_bytes; metrics.virtual_bytes = pool.metrics.virtual_bytes;
    metrics.working_index_bytes = (active_ids.capacity()+active_positions.capacity())*sizeof(uint64_t);
  }
  void link(uint64_t id) noexcept {
    auto& e = edges[id]; auto& p = nodes[e.parent];
    e.previous = p.last_child; e.next = none; e.active = true;
    if (p.last_child != none) edges[p.last_child].next = id; else p.first_child = id;
    p.last_child = id; ++p.child_count; nodes[e.child].parent_edge = id; ++live_edges;
  }
  void unlink(uint64_t id) noexcept {
    auto& e = edges[id]; auto& p = nodes[e.parent];
    if (e.previous != none) edges[e.previous].next = e.next; else p.first_child = e.next;
    if (e.next != none) edges[e.next].previous = e.previous; else p.last_child = e.previous;
    --p.child_count; nodes[e.child].parent_edge = none;
    e.active = false; e.previous = e.next = none; --live_edges;
  }
  bool prepare_trial(const spr_result& move, error& err) noexcept {
    auto& j = trial;
    j.node_count = j.edge_count = 0; j.move = move;
    j.live_nodes = live_nodes; j.live_edges = live_edges; j.active_count = active_ids.size();
    j.removed_position = move.suppressed ? active_positions[size_t(move.old_parent)] : none;
    j.previous_last = move.suppressed ? active_ids[active_ids.size()-1] : none;
    const auto old_node_slots = move.new_parent, old_edge_slots = move.new_edges[0];
    auto save_node = [&](uint64_t id) {
      if (id >= old_node_slots) return true;
      for (uint32_t i = 0; i < j.node_count; ++i) if (j.nodes[i].id == id) return true;
      if (j.node_count == 8) return fail(err,errc::overflow,id,"SPR trial node journal bound exceeded");
      auto& saved = j.nodes[j.node_count++]; saved.id = id;
      ogi::magic::memcpy(&saved.value,&nodes[id],sizeof(spr_node)); return true;
    };
    auto save_edge = [&](uint64_t id) {
      if (id >= old_edge_slots) return true;
      for (uint32_t i = 0; i < j.edge_count; ++i) if (j.edges[i].id == id) return true;
      if (j.edge_count == 16) return fail(err,errc::overflow,id,"SPR trial edge journal bound exceeded");
      auto& saved = j.edges[j.edge_count++]; saved.id = id;
      ogi::magic::memcpy(&saved.value,&edges[id],sizeof(spr_edge)); return true;
    };
    for (uint32_t i = 0; i < move.removed_count; ++i) {
      const auto id = move.removed_edges[i]; const auto& edge = edges[id];
      if (!save_edge(id) || !save_edge(edge.previous) || !save_edge(edge.next) ||
          !save_node(edge.parent) || !save_node(edge.child)) return false;
    }
    for (uint32_t i = 0; i < move.new_count; ++i) {
      const auto& edge = edges[move.new_edges[i]];
      if (!save_node(edge.parent) || !save_node(edge.child) ||
          !save_edge(nodes[edge.parent].last_child)) return false;
    }
    return true;
  }
  void undo_trial() noexcept {
    const auto& j = trial; const auto& move = j.move;
    for (uint32_t i = 0; i < j.node_count; ++i)
      ogi::magic::memcpy(&nodes[j.nodes[i].id],&j.nodes[i].value,sizeof(spr_node));
    for (uint32_t i = 0; i < j.edge_count; ++i)
      ogi::magic::memcpy(&edges[j.edges[i].id],&j.edges[i].value,sizeof(spr_edge));
    auto& graft = nodes[move.new_parent];
    graft.parent_edge = graft.first_child = graft.last_child = none;
    graft.child_count = 0; graft.active = false;
    for (uint32_t i = 0; i < move.new_count; ++i) {
      auto& edge = edges[move.new_edges[i]];
      edge.active = false; edge.previous = edge.next = none;
    }
    active_ids.pop(); active_positions[size_t(move.new_parent)] = none;
    if (move.suppressed) {
      // The original slot capacity survives pop and the tentative publication;
      // push therefore cannot allocate. Reverse swap-with-last, including the
      // case where old_parent itself occupied the original final slot.
      error unused{}; (void)active_ids.push(j.previous_last,unused);
      active_ids[size_t(j.removed_position)] = move.old_parent;
      active_positions[size_t(move.old_parent)] = j.removed_position;
      active_positions[size_t(j.previous_last)] = j.active_count - 1;
    }
    live_nodes = j.live_nodes; live_edges = j.live_edges;
  }
  template<class Emit> bool differences(const spr_edge& e, Emit emit, genome_work& work, error& err) const noexcept {
    genome_difference_cursor cursor{};
    if (!base.genome_storage.begin_difference(nodes[e.parent].genome, nodes[e.child].genome, cursor, err)) return false;
    genome_difference difference{};
    while (base.genome_storage.next_difference(cursor, difference, &work)) {
      if (difference.position <= 0 || uint64_t(difference.position) > base.reference_sequence.size)
        return fail(err, errc::invalid_graph, e.child, "SPR genome position exceeds reference");
      const auto reference = ref_base(base.strings[base.reference_sequence.offset + uint64_t(difference.position - 1)]);
      const auto from = difference.left_present ? difference.left_base : reference;
      const auto to = difference.right_present ? difference.right_base : reference;
      if (from != to && !emit(difference.position, from, to)) return false;
    }
    return true;
  }
};

working_tree::~working_tree() {
  if (impl_) { impl_->~spr_impl(); memory_->deallocate(impl_); }
}
bool working_tree::usable() const noexcept { return impl_ && impl_->okay; }
uint64_t working_tree::root() const noexcept { return usable() ? impl_->root : none; }
uint64_t working_tree::tree_root() const noexcept {
  return usable() ? impl_->edges[impl_->nodes[impl_->root].first_child].child : none;
}
uint64_t working_tree::node_slots() const noexcept { return impl_ ? impl_->nodes.size() : 0; }
uint64_t working_tree::edge_slots() const noexcept { return impl_ ? impl_->edges.size() : 0; }
uint64_t working_tree::live_node_count() const noexcept { return usable() ? impl_->live_nodes : 0; }
uint64_t working_tree::live_edge_count() const noexcept { return usable() ? impl_->live_edges : 0; }
const spr_node& working_tree::node_at(uint64_t id) const noexcept { return impl_->nodes[id]; }
const spr_edge& working_tree::edge_at(uint64_t id) const noexcept { return impl_->edges[id]; }

bool working_tree::initialize(const graph& base, const load_options& options, error& err,
                              const spr_capacity_plan& plan) noexcept {
  if (impl_ || !options.memory || !base.finalized || base.root >= base.nodes.size())
    return fail(err, errc::invalid_graph, 0, "SPR requires a fresh owner and finalized source tree");
  uint64_t index_capacity{};
  if (!checked_add(base.nodes.size(), plan.additional_node_slots, index_capacity) ||
      index_capacity > uint64_t(__INT64_MAX__) || index_capacity > __SIZE_MAX__/(2*sizeof(uint64_t)))
    return fail(err, errc::overflow, 0, "SPR planned index capacity overflow");
  if (!validate_semantics(base, options, err)) return false;
  if (base.nodes[base.root].outgoing_count != 1)
    return fail(err, errc::unsupported, base.root, "SPR requires exactly one UA-to-tree-root edge");
  for (uint64_t i = 0; i < base.nodes.size(); ++i) {
    const auto& n = base.nodes[i];
    if (i != base.root && (n.incoming_count != 1 || (n.outgoing_count && n.outgoing_count < 2)))
      return fail(err, errc::unsupported, i, "SPR requires a single-parent tree without unary inner nodes");
  }
  if (base.nodes.size() > options.max_nodes || base.edges.size() > options.max_edges)
    return fail(err, errc::resource_limit, 0, "SPR source exceeds graph limits");
  for (uint64_t i = 0; i < base.edges.size(); ++i)
    if (!finite(base.edges[i].weight)) return fail(err, errc::invalid_graph, i, "SPR requires finite edge weights");
  if (!unique_samples(base,*options.memory,options.force_hash_collisions,err)) return false;
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(spr_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) spr_impl{base, options}; auto& m = *impl_;
  if (!m.pool.initialize(*memory_, options.storage, err) || !m.nodes.initialize(m.pool, *memory_, err) ||
      !m.edges.initialize(m.pool, *memory_, err)) return false;
  if (!m.active_ids.reserve(size_t(index_capacity),err) || !m.active_positions.reserve(size_t(index_capacity),err) ||
      !m.active_ids.resize(size_t(base.nodes.size()),err) || !m.active_positions.resize(size_t(base.nodes.size()),err)) return false;
  for (uint64_t i = 0; i < base.nodes.size(); ++i) {
    uint64_t id{};
    const spr_node n{.source_node = i, .genome = base.nodes[i].genome, .kind = base.nodes[i].kind, .active = true};
    if (!m.nodes.push(n, id, err)) return false;
    m.active_ids[size_t(i)] = m.active_positions[size_t(i)] = i;
  }
  for (uint64_t i = 0; i < base.edges.size(); ++i) {
    uint64_t id{}; const auto& source = base.edges[i];
    if (!m.edges.push({.parent = source.parent, .child = source.child, .weight = source.weight}, id, err)) return false;
  }
  for (uint64_t i = 0; i < base.nodes.size(); ++i) {
    const auto& n = base.nodes[i];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) m.link(base.outgoing[n.outgoing_begin + j]);
  }
  m.live_nodes = base.nodes.size(); m.okay = true;
  metrics.initial_nodes = m.live_nodes; metrics.initial_edges = m.live_edges;
  metrics.planned_additional_node_slots = plan.additional_node_slots; m.refresh(metrics);
  return true;
}

bool working_tree::initialize(const working_tree& source,const load_options& options,error& err,
    const spr_capacity_plan& plan) noexcept {
  if(impl_||this==&source||!source.usable()||source.trial_pending()||!options.memory||
     options.memory==source.memory()||options.memory==source.source()->memory||!options.workers||options.workers>256||
     (options.storage!=storage_backend::chain&&options.storage!=storage_backend::cdra)||
     (options.genomes!=genome_mode::copied&&options.genomes!=genome_mode::shared))
    return fail(err,errc::invalid_graph,0,"SPR fork needs a fresh independent owner and restored WORK");
  const auto& original=*source.impl_;const auto inherited=source.boundary();uint64_t capacity{};
  if(!checked_add(source.node_slots(),plan.additional_node_slots,capacity)||capacity>uint64_t(__INT64_MAX__)||
     capacity>__SIZE_MAX__/(2*sizeof(uint64_t)))return fail(err,errc::overflow,0,"SPR fork stable index capacity overflows");
  if(source.live_node_count()>options.max_nodes||source.live_edge_count()>options.max_edges)
    return fail(err,errc::resource_limit,0,"SPR fork exceeds live topology limits");
  if(!options.root_boundary.storage){
    if(options.root_boundary.genome.id||options.root_boundary.genome.count)
      return fail(err,errc::invalid_graph,0,"SPR fork boundary handle needs its store");
  }else{int order{};if(!options.root_boundary.storage->compare(options.root_boundary.genome,
      *inherited.storage,inherited.genome,order,err))return false;
    if(order)return fail(err,errc::invalid_graph,0,"SPR fork cannot reseed its fixed boundary");}
  memory_=options.memory;auto* allocation=memory_->allocate(sizeof(spr_impl),err);if(!allocation)return false;
  impl_=::new(allocation)spr_impl{original.base,options};auto& m=*impl_;
  m.root=original.root;m.frozen_boundary=inherited;m.options.root_boundary=inherited;
  m.anchored=original.anchored;m.anchor=original.anchor;
  if(!m.pool.initialize(*memory_,options.storage,err)||!m.nodes.initialize(m.pool,*memory_,err)||
     !m.edges.initialize(m.pool,*memory_,err)||!m.active_ids.reserve(size_t(capacity),err)||
     !m.active_positions.reserve(size_t(capacity),err)||!m.active_ids.resize(original.active_ids.size(),err)||
     !m.active_positions.resize(original.active_positions.size(),err))return false;
  for(uint64_t i=0;i<original.nodes.size();++i){uint64_t id{};if(!m.nodes.push(original.nodes[i],id,err))return false;}
  for(uint64_t i=0;i<original.edges.size();++i){uint64_t id{};if(!m.edges.push(original.edges[i],id,err))return false;}
  for(size_t i=0;i<original.active_ids.size();++i)m.active_ids[i]=original.active_ids[i];
  for(size_t i=0;i<original.active_positions.size();++i)m.active_positions[i]=original.active_positions[i];
  memory_->note_copy(original.nodes.size()*sizeof(spr_node)+original.edges.size()*sizeof(spr_edge)+
    (original.active_ids.size()+original.active_positions.size())*sizeof(uint64_t));
  m.live_nodes=original.live_nodes;m.live_edges=original.live_edges;m.okay=true;
  // Validate the COPY: source WORK metrics, budgets and records stay untouched.
  if(!validate(err)){m.okay=false;return false;}
  metrics.initial_nodes=m.live_nodes;metrics.initial_edges=m.live_edges;
  metrics.planned_additional_node_slots=plan.additional_node_slots;m.refresh(metrics);return true;
}

bool working_tree::initialize(const sampled_tree_view& view, const load_options& options, error& err,
                              const spr_capacity_plan& plan) noexcept {
  if (impl_ || !options.memory || !options.workers || options.workers > 256 ||
      (options.storage != storage_backend::chain && options.storage != storage_backend::cdra) ||
      (options.genomes != genome_mode::copied && options.genomes != genome_mode::shared) ||
      !view.usable() || !view.source() || !view.source()->finalized)
    return fail(err, errc::invalid_graph, 0, "SPR requires a fresh owner and usable frozen sampled view");
  const auto& base = *view.source();
  const auto nodes = view.node_count(), edges = view.edge_count();
  if (!nodes || nodes > base.nodes.size() || edges != nodes - 1 || edges > base.edges.size() ||
      base.root >= base.nodes.size() || view.root() != 0 || view.source_node_id(0) != base.root)
    return fail(err, errc::invalid_graph, 0, "SPR sampled view counts or root changed");
  uint64_t index_capacity{};
  if (!checked_add(nodes, plan.additional_node_slots, index_capacity) ||
      index_capacity > uint64_t(__INT64_MAX__) || index_capacity > __SIZE_MAX__/(2*sizeof(uint64_t)))
    return fail(err, errc::overflow, 0, "SPR planned index capacity overflow");
  if (nodes > options.max_nodes || edges > options.max_edges)
    return fail(err, errc::resource_limit, 0, "SPR source exceeds graph limits");
  // The only producer is a sampler whose immutable source was exactly
  // validated once. Check the concrete selected projection, not the entire DAG
  // or its genomes again, and never charge/read-write source query counters.
  for (uint64_t i = 0; i < nodes; ++i)
    if (view.source_node_id(i) >= base.nodes.size())
      return fail(err, errc::invalid_graph, i, "SPR sampled view node is outside its source");
  uint64_t next_edge{};
  for (uint64_t i = 0; i < nodes; ++i) {
    const auto count = view.outgoing_count(i);
    if (view.outgoing_begin(i) != next_edge || count > edges - next_edge)
      return fail(err, errc::invalid_graph, i, "SPR sampled view adjacency changed");
    const auto kind = view.node_payload(i).kind;
    if (!i ? (kind != node_kind::ua || count != 1) :
        (kind == node_kind::leaf ? count != 0 : kind != node_kind::inner || count < 2))
      return fail(err, errc::unsupported, i, "SPR requires one UA edge and no unary inner nodes");
    for (uint64_t j = 0; j < count; ++j, ++next_edge) {
      if (view.source_edge_id(next_edge) >= base.edges.size())
        return fail(err, errc::invalid_graph, next_edge, "SPR sampled view edge is outside its source");
      const auto& edge = view.edge_payload(next_edge);
      if (edge.parent >= base.nodes.size() || edge.child >= base.nodes.size() ||
          view.edge_parent(next_edge) != i || view.edge_child(next_edge) != next_edge + 1 ||
          edge.parent != view.source_node_id(i) || edge.child != view.source_node_id(next_edge + 1))
        return fail(err, errc::invalid_graph, next_edge, "SPR sampled view selected endpoints changed");
      if (!finite(edge.weight)) return fail(err, errc::invalid_graph, next_edge, "SPR requires finite edge weights");
    }
  }
  if (next_edge != edges)
    return fail(err, errc::invalid_graph, 0, "SPR sampled view omits selected edges");
  const auto& boundary = options.root_boundary;
  if (!boundary.storage) {
    if (boundary.genome.id || boundary.genome.count)
      return fail(err, errc::invalid_graph, 0, "root boundary handle needs its owning store");
  } else {
    int order{};
    if (!boundary.storage->compare(boundary.genome, base.genome_storage,
                                    base.nodes[base.root].genome, order, err)) return false;
    if (order) return fail(err, errc::invalid_graph, 0, "SPR boundary cannot reseed a borrowed sampled view");
  }
  if (!unique_view_samples(view,*options.memory,options.force_hash_collisions,err)) return false;
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(spr_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) spr_impl{base, options}; auto& m = *impl_;
  m.root = 0;
  m.options.root_boundary = {&base.genome_storage, base.nodes[base.root].genome};
  if (!m.pool.initialize(*memory_, options.storage, err) || !m.nodes.initialize(m.pool, *memory_, err) ||
      !m.edges.initialize(m.pool, *memory_, err)) return false;
  if (!m.active_ids.reserve(size_t(index_capacity),err) || !m.active_positions.reserve(size_t(index_capacity),err) ||
      !m.active_ids.resize(size_t(nodes),err) || !m.active_positions.resize(size_t(nodes),err)) return false;
  for (uint64_t i = 0; i < nodes; ++i) {
    uint64_t id{}; const auto& payload = view.node_payload(i);
    const spr_node n{.source_node = view.source_node_id(i), .genome = payload.genome,
                     .kind = payload.kind, .active = true};
    if (!m.nodes.push(n, id, err)) return false;
    m.active_ids[size_t(i)] = m.active_positions[size_t(i)] = i;
  }
  for (uint64_t i = 0; i < edges; ++i) {
    uint64_t id{};
    if (!m.edges.push({.parent = view.edge_parent(i), .child = view.edge_child(i),
                       .weight = view.edge_payload(i).weight}, id, err)) return false;
  }
  // View edges already follow selected BFS adjacency order, not source slots.
  for (uint64_t i = 0; i < edges; ++i) m.link(i);
  m.live_nodes = nodes; m.okay = true;
  metrics.initial_nodes = m.live_nodes; metrics.initial_edges = m.live_edges;
  metrics.planned_additional_node_slots = plan.additional_node_slots; m.refresh(metrics);
  return true;
}

bool working_tree::initialize(const anchor_handle& handle, const load_options& options, error& err,
                              const spr_capacity_plan& plan) noexcept {
  const auto* atlas = handle.source();
  if (impl_ || !options.memory || !options.workers || options.workers > 256 ||
      (options.storage != storage_backend::chain && options.storage != storage_backend::cdra) ||
      (options.genomes != genome_mode::copied && options.genomes != genome_mode::shared) ||
      !atlas || !atlas->source() || !atlas->source()->finalized ||
      options.memory == atlas->memory() || options.memory == atlas->source()->memory)
    return fail(err, errc::invalid_graph, 0, "SPR needs a fresh private owner and frozen complete-clade anchor");
  if (!atlas->validate_anchor(handle, err)) return false;
  const auto& base = *atlas->source();
  const auto begin = handle.preorder_begin(), end = handle.preorder_end();
  if (begin >= end || end > base.nodes.size() || handle.source_parent() >= base.nodes.size() ||
      handle.source_edge() >= base.edges.size())
    return fail(err, errc::invalid_graph, 0, "SPR anchor interval or attachment changed");
  const auto count = end - begin;
  uint64_t nodes{}, index_capacity{};
  if (!checked_add(count, 1, nodes) ||
      !checked_add(nodes, plan.additional_node_slots, index_capacity) ||
      index_capacity > uint64_t(__INT64_MAX__) || index_capacity > __SIZE_MAX__/(2*sizeof(uint64_t)))
    return fail(err, errc::overflow, 0, "SPR planned anchored index capacity overflow");
  if (nodes > options.max_nodes || count > options.max_edges)
    return fail(err, errc::resource_limit, 0, "SPR anchored clade exceeds graph limits");
  const root_genome_boundary inherited{&base.genome_storage, base.nodes[handle.source_parent()].genome};
  if (!options.root_boundary.storage) {
    if (options.root_boundary.genome.id || options.root_boundary.genome.count)
      return fail(err, errc::invalid_graph, 0, "root boundary handle needs its owning store");
  } else {
    int order{};
    if (!options.root_boundary.storage->compare(options.root_boundary.genome, *inherited.storage,
                                                inherited.genome, order, err)) return false;
    if (order) return fail(err, errc::invalid_graph, 0, "SPR boundary cannot reseed a borrowed anchored clade");
  }
  // The atlas has already validated the full frozen source, including unique
  // explicit leaf names. Check only this concrete interval/attachment. Parent
  // ranks map directly into local IDs; no whole-source map or genome scan is
  // required. Frozen-source mutation is forbidden, as for sampled views.
  for (uint64_t rank = begin; rank < end; ++rank) {
    const auto id = atlas->preorder_node(rank);
    if (id >= base.nodes.size() || atlas->preorder_rank(id) != rank)
      return fail(err, errc::invalid_graph, rank, "SPR anchored preorder identity changed");
    const auto& node = base.nodes[id];
    if (node.incoming_count != 1 || node.incoming_begin >= base.incoming.size() ||
        (node.kind == node_kind::leaf ? node.outgoing_count != 0 :
          node.kind != node_kind::inner || node.outgoing_count < 2))
      return fail(err, errc::invalid_graph, id, "SPR anchored source degree changed");
    const auto edge_id = base.incoming[node.incoming_begin];
    if (edge_id >= base.edges.size())
      return fail(err, errc::invalid_graph, id, "SPR anchored incoming edge is out of range");
    const auto& edge = base.edges[edge_id];
    if (edge.child != id || edge.parent >= base.nodes.size() || !finite(edge.weight))
      return fail(err, errc::invalid_graph, edge_id, "SPR anchored incoming endpoint or weight changed");
    if (rank == begin) {
      if (id != handle.source_node() || edge_id != handle.source_edge() || edge.parent != handle.source_parent())
        return fail(err, errc::invalid_graph, id, "SPR anchored attachment changed");
    } else {
      const auto parent_rank = atlas->preorder_rank(edge.parent);
      if (parent_rank < begin || parent_rank >= rank)
        return fail(err, errc::invalid_graph, id, "SPR anchored parent is outside its preceding interval");
    }
  }
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(spr_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) spr_impl{base, options}; auto& m = *impl_;
  m.root = 0; m.anchored = true; m.frozen_boundary = inherited;
  m.options.root_boundary = inherited;
  m.anchor = {.generation = handle.generation(), .source_node = handle.source_node(),
    .source_parent = handle.source_parent(), .source_edge = handle.source_edge(),
    .preorder_begin = begin, .preorder_end = end};
  if (!m.pool.initialize(*memory_, options.storage, err) || !m.nodes.initialize(m.pool, *memory_, err) ||
      !m.edges.initialize(m.pool, *memory_, err)) return false;
  if (!m.active_ids.reserve(size_t(index_capacity), err) || !m.active_positions.reserve(size_t(index_capacity), err) ||
      !m.active_ids.resize(size_t(nodes), err) || !m.active_positions.resize(size_t(nodes), err)) return false;
  uint64_t published{};
  if (!m.nodes.push({.genome = inherited.genome, .kind = node_kind::ua, .active = true}, published, err)) return false;
  m.active_ids[0] = m.active_positions[0] = 0;
  for (uint64_t rank = begin; rank < end; ++rank) {
    const auto id = atlas->preorder_node(rank), local = rank - begin + 1;
    const auto& original = base.nodes[id];
    if (!m.nodes.push({.source_node = id, .genome = original.genome, .kind = original.kind, .active = true}, published, err))
      return false;
    m.active_ids[size_t(local)] = m.active_positions[size_t(local)] = local;
    const auto& edge = base.edges[base.incoming[original.incoming_begin]];
    const auto parent = local == 1 ? 0 : atlas->preorder_rank(edge.parent) - begin + 1;
    if (!m.edges.push({.parent = parent, .child = local, .weight = edge.weight}, published, err)) return false;
  }
  // DFS local child IDs preserve each source parent's ordered clade sequence,
  // exactly as extract→initialize does, even with permuted source runtime IDs.
  for (uint64_t edge = 0; edge < count; ++edge) m.link(edge);
  m.live_nodes = nodes; m.okay = true;
  metrics.initial_nodes = nodes; metrics.initial_edges = count;
  metrics.planned_additional_node_slots = plan.additional_node_slots; m.refresh(metrics);
  return true;
}

bool working_tree::apply_impl(uint64_t src, uint64_t dst, spr_result& out,
                              spr_trial_token* token, bool allow_siblings, error& err) noexcept {
  if (!usable()) return fail(err, errc::invalid_graph, 0, "SPR owner is uninitialized");
  if (impl_->trial_pending) return fail(err,errc::invalid_graph,0,"SPR owner has an outstanding trial");
  if (token && impl_->trial_sequence == __UINT64_MAX__)
    return fail(err,errc::overflow,0,"SPR trial token sequence exhausted");
  auto& m = *impl_; const auto start = clock_ns(); add(metrics.attempted);
  auto rejected = [&](const char* message, uint64_t id = 0) {
    add(metrics.rejected); add(metrics.apply_ns, clock_ns() - start);
    return fail(err, errc::invalid_graph, id, message);
  };
  if (src >= m.nodes.size() || dst >= m.nodes.size() || !m.nodes[src].active || !m.nodes[dst].active ||
      src == m.root || dst == m.root || src == dst || src == tree_root())
    return rejected("invalid SPR source or destination", src);
  const auto source_edge = m.nodes[src].parent_edge, destination_edge = m.nodes[dst].parent_edge;
  const auto old_parent = m.edges[source_edge].parent, destination_parent = m.edges[destination_edge].parent;
  const bool suppress = m.nodes[old_parent].child_count == 2;
  const bool siblings = suppress && destination_parent == old_parent;
  if (suppress && (dst == old_parent || (siblings && !allow_siblings)))
    return rejected("SPR binary sibling/removed-parent move is a topology no-op", dst);
  uint64_t current = dst, walked = 0;
  while (current != m.root) {
    add(metrics.ancestor_steps);
    if (current == src) return rejected("SPR destination lies inside the pruned subtree", dst);
    if (++walked > m.nodes.size()) return rejected("SPR topology contains a cycle", current);
    current = m.edges[m.nodes[current].parent_edge].parent;
  }
  add(metrics.local_checks);
  spr_result result{.src = src, .dst = dst, .old_parent = old_parent,
                    .old_destination_parent = destination_parent, .suppressed = suppress};
  result.removed_edges[result.removed_count++] = source_edge;
  uint64_t grandparent = none;
  if (suppress) {
    const auto parent_edge = m.nodes[old_parent].parent_edge;
    const auto sibling_edge = m.nodes[old_parent].first_child == source_edge ?
      m.nodes[old_parent].last_child : m.nodes[old_parent].first_child;
    grandparent = m.edges[parent_edge].parent;
    result.bridge_child = m.edges[sibling_edge].child;
    result.removed_edges[result.removed_count++] = parent_edge;
    result.removed_edges[result.removed_count++] = sibling_edge;
  }
  // For siblings the destination edge is already the removed sibling edge.
  // Suppression and regrafting replace the parent directly, without a bridge.
  if (!siblings) result.removed_edges[result.removed_count++] = destination_edge;
  const auto regraft_parent = siblings ? grandparent : destination_parent;
  grammar_production_arc additions[4]{};
  uint32_t count{};
  if (suppress && !siblings) additions[count++] = {grandparent, result.bridge_child};
  additions[count++] = {regraft_parent, grammar_fresh_production};
  additions[count++] = {grammar_fresh_production, dst};
  additions[count++] = {grammar_fresh_production, src};
  return stage_edit(result,out,regraft_parent,additions,count,token,start,err);
}

bool working_tree::stage_edit(spr_result& result,spr_result& out,uint64_t graft_parent,
    const grammar_production_arc* additions,uint32_t count,spr_trial_token* token,uint64_t start,error& err) noexcept {
  auto& m = *impl_;
  auto failed_allocation = [&] {
    add(metrics.budget_failures); add(metrics.apply_ns, clock_ns() - start); m.refresh(metrics); return false;
  };
  const auto suppress = result.suppressed;
  if ((!suppress && m.live_nodes >= m.options.max_nodes) || (!suppress && m.live_edges >= m.options.max_edges)) {
    fail(err, errc::resource_limit, 0, "SPR live graph limit exceeded"); return failed_allocation();
  }
  if (m.nodes.size() >= uint64_t(__INT64_MAX__) || m.edges.size() > uint64_t(__INT64_MAX__) - count) {
    fail(err, errc::overflow, 0, "SPR stable ID space exhausted"); return failed_allocation();
  }
  // Every fallible allocation happens before touching published adjacency.
  if (m.active_positions.size() == m.active_positions.capacity()) {
    const auto size = m.active_positions.size();
    if (size > __SIZE_MAX__/2) { fail(err,errc::overflow,0,"SPR inverse ID index overflow"); return failed_allocation(); }
    if (!m.active_positions.reserve(size ? size*2 : 16,err)) return failed_allocation();
    add(metrics.inventory_growths); add(metrics.inventory_copied_bytes,size*sizeof(uint64_t));
  }
  if (!suppress && m.active_ids.size() == m.active_ids.capacity()) {
    const auto size = m.active_ids.size();
    if (size > __SIZE_MAX__/2) { fail(err,errc::overflow,0,"SPR live ID index overflow"); return failed_allocation(); }
    if (!m.active_ids.reserve(size ? size*2 : 16,err)) return failed_allocation();
    add(metrics.inventory_growths); add(metrics.inventory_copied_bytes,size*sizeof(uint64_t));
  }
  const spr_node graft{.genome = m.nodes[graft_parent].genome, .kind = node_kind::inner};
  if (!m.nodes.push(graft, result.new_parent, err)) return failed_allocation();
  (void)m.active_positions.push(none,err); // Reserved above; cannot allocate/fail.
  const auto actual = [&](uint64_t id) noexcept {
    return id == grammar_fresh_production ? result.new_parent : id;
  };
  for (uint32_t i = 0; i < count; ++i) {
    uint64_t id{};
    if (!m.edges.push({.parent = actual(additions[i].parent), .child = actual(additions[i].child), .weight = 1.0f}, id, err))
      return failed_allocation();
    result.new_edges[result.new_count++] = id;
  }
  if (token && !m.prepare_trial(result,err)) return failed_allocation();
  for (uint32_t i = 0; i < result.removed_count; ++i) m.unlink(result.removed_edges[i]);
  if (suppress) {
    const auto old_parent = result.old_parent;
    m.nodes[old_parent].active = false; --m.live_nodes;
    const auto position = m.active_positions[size_t(old_parent)], last = m.active_ids[m.active_ids.size()-1];
    m.active_ids[size_t(position)] = last; m.active_positions[size_t(last)] = position;
    m.active_ids.pop(); m.active_positions[size_t(old_parent)] = none;
  }
  m.nodes[result.new_parent].active = true; ++m.live_nodes;
  m.active_positions[size_t(result.new_parent)] = m.active_ids.size();
  (void)m.active_ids.push(result.new_parent,err); // Commit has guaranteed capacity.
  for (uint32_t i = 0; i < result.new_count; ++i) m.link(result.new_edges[i]);
  if (token) {
    ++m.trial_sequence; m.trial_pending = true;
    token->owner_ = this; token->sequence_ = m.trial_sequence;
    add(metrics.trial_started);
  }
  out = result; err = {}; add(metrics.accepted); add(metrics.apply_ns, clock_ns() - start); m.refresh(metrics);
  return true;
}

bool working_tree::apply(uint64_t src, uint64_t dst, spr_result& out, error& err) noexcept {
  return apply_impl(src,dst,out,nullptr,false,err);
}

bool working_tree::apply_regraft(uint64_t src, uint64_t dst, spr_result& out, error& err) noexcept {
  return apply_impl(src,dst,out,nullptr,true,err);
}

bool working_tree::begin_trial(uint64_t src, uint64_t dst, spr_result& out,
                               spr_trial_token& token, error& err) noexcept {
  if (trial_pending()) return fail(err,errc::invalid_graph,0,"SPR owner has an outstanding trial");
  snapshot_timer elapsed{metrics.trial_begin_ns};
  return apply_impl(src,dst,out,&token,false,err);
}

bool working_tree::begin_grammar_trial(uint64_t src,uint64_t dst,spr_result& out,
    spr_trial_token& token,error& err) noexcept {
  if(!usable()||trial_pending())return fail(err,errc::invalid_graph,0,"grammar production trial needs a restored working TREE");
  if(impl_->trial_sequence==__UINT64_MAX__)return fail(err,errc::overflow,0,"SPR trial token sequence exhausted");
  snapshot_timer elapsed{metrics.trial_begin_ns};
  const auto start=clock_ns();add(metrics.attempted);
  grammar_production_edit edit{};
  if(!plan_grammar_production_edit(*this,src,dst,edit,err)){
    add(metrics.rejected);add(metrics.apply_ns,clock_ns()-start);return false;
  }
  add(metrics.ancestor_steps,edit.ancestor_steps);add(metrics.local_checks);
  spr_result result{.src=edit.donor,.dst=edit.receiver,.old_parent=edit.source_parent,
    .old_destination_parent=edit.receiver_parent,.bridge_child=edit.bridge,
    .suppressed=edit.retired!=spr_no_id};
  for(uint32_t i=0;i<edit.before_count;++i)result.removed_edges[result.removed_count++]=edit.before[i].edge;
  return stage_edit(result,out,edit.grown_under,edit.after,edit.after_count,&token,start,err);
}

bool working_tree::contract_internal(uint64_t child,uint64_t max_work,spr_contraction_metrics& out,
    error& err,ogi::stop_token stop) noexcept {
  out={};err={};const auto started=clock_ns();
  struct clocked {spr_contraction_metrics& out;uint64_t started;~clocked(){out.total_ns=clock_ns()-started;}} elapsed{out,started};
  const auto take=[&](uint64_t n=1) noexcept {
    if(stop.stop_requested())return fail(err,errc::unsupported,child,"SPR internal contraction cancelled before mutation");
    if(out.work>max_work||n>max_work-out.work)
      return fail(err,errc::resource_limit,out.work,"SPR internal contraction work limit reached");
    out.work+=n;return true;
  };
  if(!take())return false;
  if(!usable()||impl_->trial_pending||!ordinary_zero_traceback_detail::eligible_zero_internal_child(*this,child))
    return fail(err,errc::invalid_graph,child,"SPR contraction excludes roots/leaves/observed or inactive nodes");
  auto& m=*impl_;auto& node=m.nodes[child];
  if(node.child_count<2)return fail(err,errc::invalid_graph,child,"SPR contraction requires a proper internal node");
  const auto incoming=node.parent_edge;
  if(incoming>=m.edges.size()||!m.edges[incoming].active||m.edges[incoming].child!=child)
    return fail(err,errc::invalid_graph,child,"SPR contraction incoming edge is invalid");
  const auto parent=m.edges[incoming].parent;
  if(parent>=m.nodes.size()||parent==m.root||parent==child||!m.nodes[parent].active||
     !m.nodes[parent].child_count||m.nodes[parent].child_count>__UINT64_MAX__-(node.child_count-1))
    return fail(err,errc::invalid_graph,parent,"SPR contraction parent is invalid");
  if(child>=m.active_positions.size()||m.active_positions[size_t(child)]>=m.active_ids.size()||
     m.active_ids[size_t(m.active_positions[size_t(child)])]!=child)
    return fail(err,errc::invalid_graph,child,"SPR contraction active position is invalid");
  uint64_t count{},previous=none;
  for(auto edge=node.first_child;edge!=none;edge=m.edges[edge].next){
    if(!take())return false;
    if(edge>=m.edges.size()||count++>=node.child_count)return fail(err,errc::invalid_graph,child,"SPR contraction child chain is invalid");
    const auto& link=m.edges[edge];
    if(!link.active||link.parent!=child||link.previous!=previous||link.child>=m.nodes.size()||
       !m.nodes[link.child].active||m.nodes[link.child].parent_edge!=edge)
      return fail(err,errc::invalid_graph,edge,"SPR contraction child edge is invalid");
    previous=edge;
  }
  if(count!=node.child_count||previous!=node.last_child)
    return fail(err,errc::invalid_graph,child,"SPR contraction child coverage is invalid");
  uint64_t mutation_work{};
  if(!checked_mul(count,3,mutation_work)||!checked_add(mutation_work,3,mutation_work))
    return fail(err,errc::overflow,child,"SPR contraction work bound overflows");
  if(!take(mutation_work))return false;
  // No fallible operation/stop fence follows this admitted mutation.
  m.unlink(incoming);
  while(node.first_child!=none){const auto edge=node.first_child;
    m.unlink(edge);m.edges[edge].parent=parent;m.link(edge);++out.child_edges_reparented;
  }
  const auto position=m.active_positions[size_t(child)],last=m.active_ids[m.active_ids.size()-1];
  m.active_ids[size_t(position)]=last;m.active_positions[size_t(last)]=position;
  (void)m.active_ids.pop();m.active_positions[size_t(child)]=none;
  node.active=false;--m.live_nodes;m.refresh(metrics);out.contracted=1;out.completed=true;return true;
}

bool working_tree::trial_pending() const noexcept { return usable() && impl_->trial_pending; }

bool working_tree::commit_trial(const spr_trial_token& token, error& err) noexcept {
  if (!usable() || !impl_->trial_pending || token.owner_ != this ||
      token.sequence_ != impl_->trial_sequence)
    return fail(err,errc::invalid_graph,0,"SPR trial token is foreign or stale");
  const auto start = clock_ns();
  impl_->trial_pending = false; add(metrics.trial_committed);
  add(metrics.trial_commit_ns,clock_ns()-start); err = {}; return true;
}

bool working_tree::rollback_trial(const spr_trial_token& token, error& err) noexcept {
  if (!usable() || !impl_->trial_pending || token.owner_ != this ||
      token.sequence_ != impl_->trial_sequence)
    return fail(err,errc::invalid_graph,0,"SPR trial token is foreign or stale");
  const auto start = clock_ns();
  impl_->undo_trial(); impl_->trial_pending = false;
  add(metrics.trial_rolled_back); impl_->refresh(metrics);
  add(metrics.trial_rollback_ns,clock_ns()-start); err = {}; return true;
}
bool working_tree::rollback_scratch_trial(const spr_trial_token& token,error& err) noexcept {
  if (!usable() || !impl_->trial_pending || token.owner_ != this ||
      token.sequence_ != impl_->trial_sequence)
    return fail(err,errc::invalid_graph,0,"SPR trial token is foreign or stale");
  auto& m=*impl_;const auto move=m.trial.move;
  if ((move.new_count!=3 && move.new_count!=4) || m.nodes.size()!=move.new_parent+1 ||
      m.edges.size()!=move.new_edges[0]+move.new_count || m.active_positions.size()!=m.nodes.size() ||
      !m.active_ids.size() || m.active_ids[m.active_ids.size()-1]!=move.new_parent ||
      m.active_positions[size_t(move.new_parent)]!=m.active_ids.size()-1)
    return fail(err,errc::invalid_graph,0,"SPR scratch trial is not the current append tail");
  const auto start=clock_ns();
  m.undo_trial();
  (void)m.active_positions.pop();(void)m.nodes.pop_back();
  for(uint32_t i=0;i<move.new_count;++i)(void)m.edges.pop_back();
  m.trial_pending=false;add(metrics.trial_rolled_back);m.refresh(metrics);
  add(metrics.trial_rollback_ns,clock_ns()-start);err={};return true;
}

bool working_tree::random_step(uint64_t& state, uint64_t max_attempts, spr_result& out, error& err) noexcept {
  if (trial_pending()) return fail(err,errc::invalid_graph,0,"SPR owner has an outstanding trial");
  if (!usable() || !max_attempts) return fail(err, errc::unsupported, 0, "SPR needs a usable owner and positive attempt bound");
  for (uint64_t attempt = 0; attempt < max_attempts; ++attempt) {
    const auto& active = impl_->active_ids;
    const auto src = active[size_t(random_value(state) % active.size())], dst = active[size_t(random_value(state) % active.size())];
    spr_result result{}; error rejected{};
    if (apply(src, dst, result, rejected)) { out = result; err = {}; return true; }
    if (rejected.code != errc::invalid_graph) { err = rejected; return false; }
  }
  add(metrics.exhausted);
  return fail(err, errc::unsupported, 0, "SPR random proposal attempt bound exhausted");
}

bool working_tree::random_trial(uint64_t& state, uint64_t max_attempts, spr_result& out,
                                spr_trial_token& token, error& err) noexcept {
  if (trial_pending()) return fail(err,errc::invalid_graph,0,"SPR owner has an outstanding trial");
  if (!usable() || !max_attempts)
    return fail(err,errc::unsupported,0,"SPR needs a usable owner and positive attempt bound");
  if (impl_->trial_sequence == __UINT64_MAX__)
    return fail(err,errc::overflow,0,"SPR trial token sequence exhausted");
  for (uint64_t attempt = 0; attempt < max_attempts; ++attempt) {
    const auto& active = impl_->active_ids;
    const auto src = active[size_t(random_value(state) % active.size())];
    const auto dst = active[size_t(random_value(state) % active.size())];
    spr_result result{}; error rejected{};
    if (begin_trial(src,dst,result,token,rejected)) { out = result; err = {}; return true; }
    if (rejected.code != errc::invalid_graph) { err = rejected; return false; }
  }
  add(metrics.exhausted);
  return fail(err,errc::unsupported,0,"SPR random proposal attempt bound exhausted");
}

const graph* working_tree::source() const noexcept { return usable() ? &impl_->base : nullptr; }
memory_budget* working_tree::memory() const noexcept { return memory_; }
root_genome_boundary working_tree::boundary() const noexcept {
  return usable() ? impl_->frozen_boundary : root_genome_boundary{};
}
const spr_anchor_provenance* working_tree::anchor_provenance() const noexcept {
  return usable() && impl_->anchored ? &impl_->anchor : nullptr;
}

bool working_tree::validate(error& err) const noexcept {
  if (!usable()) return fail(err, errc::invalid_graph, 0, "SPR owner is uninitialized");
  const auto start = clock_ns(); const auto& m = *impl_;
  buffer<uint8_t> reached{*memory_, true}, seen_edges{*memory_, true}; buffer<uint64_t> queue{*memory_, true};
  if (m.nodes.size() > __SIZE_MAX__ || m.edges.size() > __SIZE_MAX__ ||
      !reached.resize(size_t(m.nodes.size()), err) || !seen_edges.resize(size_t(m.edges.size()), err)) return false;
  if (!m.nodes[m.root].active || m.nodes[m.root].kind != node_kind::ua ||
      m.nodes[m.root].parent_edge != none || m.nodes[m.root].child_count != 1 ||
      m.nodes[m.root].source_node != (m.anchored ? none : m.base.root) ||
      m.nodes[m.root].genome.id != m.frozen_boundary.genome.id ||
      m.nodes[m.root].genome.count != m.frozen_boundary.genome.count)
    return fail(err, errc::invalid_graph, m.root, "invalid SPR UA");
  reached[size_t(m.root)] = 1; if (!queue.push(m.root, err)) return false;
  uint64_t nodes = 0, edges = 0;
  if (m.active_ids.size() != m.live_nodes || m.active_positions.size() != m.nodes.size())
    return fail(err,errc::invalid_graph,0,"SPR active ID inventory counts disagree");
  for (size_t i=0;i<m.active_ids.size();++i) {
    auto id=m.active_ids[i];
    if (id>=m.nodes.size() || !m.nodes[id].active || m.active_positions[size_t(id)]!=i)
      return fail(err,errc::invalid_graph,id,"SPR active ID inventory differs");
  }
  for (size_t head = 0; head < queue.size(); ++head) {
    auto id = queue[head]; const auto& n = m.nodes[id]; ++nodes;
    if (!n.active || (id != m.root && ((n.kind == node_kind::leaf && n.child_count) ||
        (n.kind == node_kind::inner && n.child_count < 2))))
      return fail(err, errc::invalid_graph, id, "invalid SPR node degree");
    if (n.source_node != none && (n.source_node >= m.base.nodes.size() ||
        n.genome.id != m.base.nodes[n.source_node].genome.id || n.genome.count != m.base.nodes[n.source_node].genome.count))
      return fail(err, errc::invalid_graph, id, "SPR changed an original node genome");
    uint64_t count = 0, previous = none;
    for (auto edge = n.first_child; edge != none;) {
      if (edge >= m.edges.size() || seen_edges[size_t(edge)]) return fail(err, errc::invalid_graph, edge, "invalid SPR child edge chain");
      const auto& e = m.edges[edge];
      if (!e.active || e.parent != id || e.previous != previous || e.child >= m.nodes.size() ||
          !m.nodes[e.child].active || m.nodes[e.child].parent_edge != edge || reached[size_t(e.child)])
        return fail(err, errc::invalid_graph, edge, "invalid SPR adjacency or cycle");
      seen_edges[size_t(edge)] = 1; reached[size_t(e.child)] = 1;
      if (!queue.push(e.child, err)) return false;
      ++count; ++edges; previous = edge; edge = e.next;
    }
    if (count != n.child_count || previous != n.last_child)
      return fail(err, errc::invalid_graph, id, "SPR degree and adjacency disagree");
  }
  for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active != bool(reached[size_t(i)]))
    return fail(err, errc::invalid_graph, i, "unreachable SPR node");
  for (uint64_t i = 0; i < m.edges.size(); ++i) if (m.edges[i].active != bool(seen_edges[size_t(i)]))
    return fail(err, errc::invalid_graph, i, "unreachable SPR edge");
  if (nodes != m.live_nodes || edges != m.live_edges || nodes != edges + 1)
    return fail(err, errc::invalid_graph, 0, "SPR live counts disagree");
  add(metrics.validation_ns, clock_ns() - start); return true;
}

bool working_tree::snapshot(graph& result, const load_options& requested, error& err) const noexcept {
  snapshot_account account{metrics, result};
  if (!usable() || !requested.memory || result.memory || result.finalized || result.nodes.size())
    return fail(err, errc::invalid_graph, 0, "SPR snapshot needs a fresh graph and usable owner");
  const auto start = clock_ns(); const auto& m = *impl_; const auto& base = m.base;
  auto options = requested;
  options.root_boundary = m.options.root_boundary;
  buffer<uint64_t> remap{*options.memory, true};
  uint64_t node_count = 0, mutations = 0;
  {
    snapshot_timer emitted{metrics.snapshot_emit_ns};
    if (m.nodes.size() > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "SPR snapshot remap overflow");
    const auto resized = remap.resize(size_t(m.nodes.size()), err);
    const auto payload = remap.capacity() * sizeof(uint64_t);
    if (payload > metrics.snapshot_plan_bytes) metrics.snapshot_plan_bytes = payload;
    if (!resized) return false;
    for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active) remap[size_t(i)] = node_count++;
  }
  {
    snapshot_timer counted{metrics.snapshot_mutation_count_ns};
    for (uint64_t i = 0; i < m.edges.size(); ++i) if (m.edges[i].active) {
      add(metrics.snapshot_mutation_count_edges);
      if (!m.differences(m.edges[i], [&](int32_t, int32_t, int32_t) {
        if (mutations == __UINT64_MAX__) return fail(err, errc::overflow, i, "SPR snapshot mutation overflow");
        ++mutations; add(metrics.snapshot_mutation_count); return true;
      }, account.count, err)) return false;
    }
  }
  graph_plan plan{.nodes = m.live_nodes, .edges = m.live_edges, .mutations = mutations, .alleles = mutations,
                  .strings = base.strings.size(), .samples = base.samples.size(), .annotations = base.annotations.size()};
  {
    snapshot_timer emitted{metrics.snapshot_emit_ns};
    if (node_count != m.live_nodes) return fail(err, errc::invalid_graph, 0, "SPR snapshot live count mismatch");
    if (!result.initialize(plan, options, err)) return false;
    result.format = base.format; result.reference_id = base.reference_id; result.reference_sequence = base.reference_sequence;
    ogi::copy(base.strings, result.strings.begin());
    ogi::copy(base.samples, result.samples.begin());
    ogi::copy(base.annotations, result.annotations.begin());
    options.memory->note_copy(base.strings.size() + (base.samples.size() + base.annotations.size()) * sizeof(text_ref));
    for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active) {
      const auto& source = m.nodes[i]; auto& target = result.nodes[remap[size_t(i)]];
      if (source.source_node != none) target = base.nodes[source.source_node];
      target.source_id = int64_t(i); target.kind = source.kind; target.genome = {};
      target.incoming_begin = target.incoming_count = target.outgoing_begin = target.outgoing_count = 0;
    }
  }
  uint64_t edge_offset = 0, mutation_offset = 0;
  {
    snapshot_timer written{metrics.snapshot_mutation_write_ns};
    for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active) {
      uint64_t clade = 0;
      for (auto edge = m.nodes[i].first_child; edge != none; edge = m.edges[edge].next) {
        const auto& source = m.edges[edge]; auto& target = result.edges[edge_offset++];
        target = {.source_id = int64_t(edge), .parent = remap[size_t(source.parent)], .child = remap[size_t(source.child)],
                  .clade = clade++, .mutation_begin = mutation_offset, .weight = source.weight};
        add(metrics.snapshot_mutation_write_edges);
        if (!m.differences(source, [&](int32_t position, int32_t parent, int32_t child) {
          if (mutation_offset >= mutations) return fail(err, errc::invalid_graph, edge, "SPR snapshot mutation plan mismatch");
          result.mutations[mutation_offset] = {.position = position, .parent = parent,
            .alleles_begin = mutation_offset, .allele_count = 1};
          result.alleles[mutation_offset++] = child; ++target.mutation_count; add(metrics.snapshot_mutation_write); return true;
        }, account.write, err)) return false;
      }
    }
    if (edge_offset != m.live_edges || mutation_offset != mutations)
      return fail(err, errc::invalid_graph, 0, "SPR snapshot payload plan mismatch");
  }
  if (base.genome_storage.mode() == genome_mode::shared && result.genome_storage.mode() == genome_mode::shared) {
    snapshot_detail::shared_genome_transfer transfer{};
    snapshot_transfer_cleanup cleanup{metrics, transfer};
    {
      snapshot_transfer_account transferred{metrics, transfer, remap.capacity() * sizeof(uint64_t)};
      if (!transfer.prepare(base.genome_storage, result.genome_storage, err)) return false;
      // Runtime IDs are arbitrary (including the UA); every active node owns a
      // base-store handle, and every assignment participates in import coverage.
      for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active)
        if (!transfer.import(m.nodes[i].genome, result.nodes[remap[size_t(i)]].genome, err)) return false;
    }
    {
      snapshot_timer emitted{metrics.snapshot_emit_ns};
      remap = buffer<uint64_t>{*options.memory, true};
    }
    uint64_t seed_checks{};
    bool finalized{};
    {
      snapshot_timer finalization{metrics.snapshot_finalize_ns};
      finalized = snapshot_detail::finalize_shared_snapshot(result, options, transfer, err, &seed_checks);
    }
    add(metrics.snapshot_seed_check_ns, seed_checks);
    if (!finalized) return false;
  } else {
    {
      snapshot_timer emitted{metrics.snapshot_emit_ns};
      remap = buffer<uint64_t>{*options.memory, true};
    }
    snapshot_timer finalization{metrics.snapshot_finalize_ns};
    if (!finalize_graph(result, options, err)) return false;
  }
  account.succeeded = true;
  add(metrics.snapshot_ns, clock_ns() - start); return true;
}

bool working_tree::verify_snapshot(const graph& candidate, error& err) const noexcept {
  if (!usable() || !candidate.finalized) return fail(err, errc::invalid_graph, 0, "SPR verification requires a finalized snapshot");
  const auto start = clock_ns(); const auto& m = *impl_; const auto& base = m.base;
  if (candidate.nodes.size() != m.live_nodes || candidate.edges.size() != m.live_edges ||
      candidate.root >= candidate.nodes.size() || candidate.nodes[candidate.root].source_id != int64_t(m.root) ||
      !same_text(candidate, candidate.reference_id, base, base.reference_id) ||
      !same_text(candidate, candidate.reference_sequence, base, base.reference_sequence))
    return fail(err, errc::invalid_graph, 0, "SPR snapshot counts, root or reference differ");
  buffer<uint8_t> nodes{*memory_, true}, edges{*memory_, true}; buffer<uint64_t> clades{*memory_, true};
  if (!nodes.resize(size_t(m.nodes.size()), err) || !edges.resize(size_t(m.edges.size()), err) ||
      !clades.resize(size_t(m.edges.size()), err)) return false;
  for (uint64_t i = 0; i < m.nodes.size(); ++i) if (m.nodes[i].active) {
    uint64_t clade = 0;
    for (auto e = m.nodes[i].first_child; e != none; e = m.edges[e].next) clades[size_t(e)] = clade++;
  }
  for (uint64_t i = 0; i < candidate.nodes.size(); ++i) {
    const auto& actual = candidate.nodes[i];
    if (actual.source_id < 0 || uint64_t(actual.source_id) >= m.nodes.size())
      return fail(err, errc::invalid_graph, i, "SPR snapshot node ID is not a working ID");
    const auto id = uint64_t(actual.source_id); const auto& expected = m.nodes[id];
    if (!expected.active || nodes[size_t(id)] || actual.kind != expected.kind)
      return fail(err, errc::invalid_graph, i, "SPR snapshot node kind or identity differs");
    nodes[size_t(id)] = 1; int order{};
    if (!base.genome_storage.compare(expected.genome, candidate.genome_storage, actual.genome, order, err)) return false;
    if (order) return fail(err, errc::invalid_graph, id, "SPR snapshot changed a node genome");
    if (expected.source_node != none) {
      const auto& old = base.nodes[expected.source_node];
      if (actual.compat_sample_present != old.compat_sample_present ||
          !same_text(candidate, actual.compat_sample, base, old.compat_sample) ||
          !same_text(candidate, actual.label, base, old.label) || actual.sample_count != old.sample_count ||
          actual.annotation_count != old.annotation_count || actual.samples_begin > candidate.samples.size() ||
          actual.sample_count > candidate.samples.size() - actual.samples_begin ||
          actual.annotations_begin > candidate.annotations.size() || actual.annotation_count > candidate.annotations.size() - actual.annotations_begin)
        return fail(err, errc::invalid_graph, id, "SPR snapshot changed original sample payloads");
      for (uint64_t j = 0; j < old.sample_count; ++j)
        if (!same_text(candidate, candidate.samples[actual.samples_begin + j], base, base.samples[old.samples_begin + j]))
          return fail(err, errc::invalid_graph, id, "SPR snapshot changed a sample name");
      for (uint64_t j = 0; j < old.annotation_count; ++j)
        if (!same_text(candidate, candidate.annotations[actual.annotations_begin + j], base, base.annotations[old.annotations_begin + j]))
          return fail(err, errc::invalid_graph, id, "SPR snapshot changed a node annotation");
    } else if (actual.sample_count || actual.annotation_count || actual.compat_sample_present || actual.label.size)
      return fail(err, errc::invalid_graph, id, "SPR graft has unexpected sample payloads");
  }
  for (uint64_t i = 0; i < candidate.edges.size(); ++i) {
    const auto& actual = candidate.edges[i];
    if (actual.source_id < 0 || uint64_t(actual.source_id) >= m.edges.size() ||
        actual.parent >= candidate.nodes.size() || actual.child >= candidate.nodes.size())
      return fail(err, errc::invalid_graph, i, "SPR snapshot edge identity or endpoints invalid");
    const auto id = uint64_t(actual.source_id); const auto& expected = m.edges[id];
    if (!expected.active || edges[size_t(id)] || candidate.nodes[actual.parent].source_id != int64_t(expected.parent) ||
        candidate.nodes[actual.child].source_id != int64_t(expected.child) || actual.clade != clades[size_t(id)] ||
        !same_float(actual.weight, expected.weight))
      return fail(err, errc::invalid_graph, i, "SPR snapshot topology, clade or weight differs");
    edges[size_t(id)] = 1;
  }
  add(metrics.verification_ns, clock_ns() - start); return true;
}

}  // namespace ogi_phylo
