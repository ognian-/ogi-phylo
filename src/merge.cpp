#include <ogi_phylo/merge.hpp>
#include <ogi_phylo/merge_prepare.hpp>
#include "merge_projection.hpp"
#include "merge_selection.hpp"
#include <ogi_phylo/anchored.hpp>
#include <ogi_phylo/spr.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include <ogi/format.hpp>
#include <ogi/ranges.hpp>
#include <ogi/sort.hpp>
#include "snapshot_keys.hpp"
#include "snapshot_order.hpp"
#include "genome_transfer.hpp"
#include "leaf_set_transfer.hpp"
#include "graph_internal.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t none = merge_no_id;
void accumulate(uint64_t& target, uint64_t value = 1) noexcept {
  target = value > __UINT64_MAX__ - target ? __UINT64_MAX__ : target + value;
}
void accumulate(genome_work& target, const genome_work& value) noexcept {
  accumulate(target.branch_visits, value.branch_visits); accumulate(target.leaf_visits, value.leaf_visits);
  accumulate(target.shared_subtrees_skipped, value.shared_subtrees_skipped);
  accumulate(target.shared_entries_skipped, value.shared_entries_skipped);
}
struct snapshot_timer {
  uint64_t& total;
  uint64_t* observed{};
  uint64_t start{clock_ns()};
  ~snapshot_timer() {
    const auto elapsed = clock_ns() - start;
    accumulate(total, elapsed);
    if (observed) accumulate(*observed, elapsed);
  }
};
struct snapshot_observation_timer {
  uint64_t* total;
  uint64_t start{total ? clock_ns() : 0};
  ~snapshot_observation_timer() { if (total) accumulate(*total, clock_ns() - start); }
};
struct snapshot_plan_account {
  snapshot_plan_report* report;
  error& problem;
  uint64_t start{report ? clock_ns() : 0};
  bool succeeded{};
  ~snapshot_plan_account() {
    if (!report) return;
    report->total_ns = clock_ns() - start;
    if (!succeeded) { report->problem = problem.code; report->problem_offset = problem.offset; }
  }
};
// Fixed ingestion boundaries only. Explicit finish keeps the existing scratch
// owners alive across phases; an early return still observes the entered phase.
struct add_timer {
  uint64_t& total;
  uint64_t start{clock_ns()};
  bool active{true};
  void finish() noexcept {
    if (!active) return;
    accumulate(total, clock_ns() - start); active = false;
  }
  ~add_timer() { finish(); }
};
struct add_account {
  merge_metrics& target;
  uint64_t start{clock_ns()};
  bool succeeded{};
  explicit add_account(merge_metrics& metrics) noexcept : target{metrics} { accumulate(target.add_calls); }
  ~add_account() {
    // Declared before the guard and temporary owners, so attempted elapsed
    // includes rejected calls and cleanup without changing legacy add_ns.
    accumulate(target.add_attempt_ns, clock_ns() - start);
    if (succeeded) accumulate(target.add_successes); else accumulate(target.add_failures);
  }
};
struct anchored_account {
  merge_metrics& target;
  uint64_t start{clock_ns()};
  bool succeeded{};
  explicit anchored_account(merge_metrics& metrics) noexcept : target{metrics} {
    accumulate(target.anchored_calls);
  }
  ~anchored_account() {
    accumulate(target.anchored_attempt_ns, clock_ns() - start);
    if (succeeded) accumulate(target.anchored_successes); else accumulate(target.anchored_failures);
  }
};
struct fragment_account {
  merge_metrics& target;
  uint64_t start{clock_ns()};
  bool succeeded{};
  explicit fragment_account(merge_metrics& metrics) noexcept : target{metrics} {
    accumulate(target.fragment_calls);
  }
  ~fragment_account() {
    accumulate(target.fragment_attempt_ns, clock_ns() - start);
    if (succeeded) accumulate(target.fragment_successes); else accumulate(target.fragment_failures);
  }
};
struct working_account {
  merge_metrics& target;
  uint64_t start{clock_ns()};
  bool succeeded{};
  explicit working_account(merge_metrics& metrics) noexcept : target{metrics} {
    accumulate(target.working_calls);
  }
  ~working_account() {
    accumulate(target.working_attempt_ns, clock_ns() - start);
    if (succeeded) accumulate(target.working_successes); else accumulate(target.working_failures);
  }
};
struct snapshot_account {
  merge_metrics& target;
  const leaf_set_store& sets;
  const graph& result;
  uint64_t start{clock_ns()};
  genome_work key{}, order{}, count{}, write{};
  bool succeeded{};
  ~snapshot_account() {
    if (!succeeded) accumulate(target.snapshot_failures);
    accumulate(target.snapshot_key_work, key); accumulate(target.snapshot_order_work, order);
    accumulate(target.snapshot_mutation_count_work, count); accumulate(target.snapshot_mutation_write_work, write);
    // Preserve the older successful-snapshot aggregate scope. Failed work is
    // observable in the new phase counters without changing these meanings.
    if (!succeeded) return;
    accumulate(target.snapshot_ns, clock_ns() - start);
    genome_work total{};
    accumulate(total, key); accumulate(total, order); accumulate(total, count); accumulate(total, write);
    accumulate(target.genome_branch_visits, total.branch_visits); accumulate(target.genome_leaf_visits, total.leaf_visits);
    accumulate(target.genome_shared_subtrees_skipped, total.shared_subtrees_skipped);
    accumulate(target.genome_shared_entries_skipped, total.shared_entries_skipped);
    accumulate(target.snapshot_genome_ns, result.metrics.genome_ns);
    accumulate(target.snapshot_structure_ns, result.metrics.validation_ns);
    target.snapshot_output_genome_branches = result.genome_storage.stored_nodes();
    target.snapshot_output_genome_branch_bytes = result.genome_storage.stored_node_bytes();
    target.snapshot_output_genome_index_bytes = result.genome_storage.index_bytes();
    target.leaf_comparison_visits = sets.metrics().comparison_node_visits;
    target.leaf_comparison_shared_skips = sets.metrics().comparison_shared_skips;
    target.leaf_members_enumerated = sets.metrics().cursor_members;
  }
};
struct snapshot_transfer_account {
  merge_metrics& target;
  const snapshot_detail::shared_genome_transfer& transfer;
  uint64_t retained_plan_bytes{};
  snapshot_plan_report* report{};
  uint64_t start{clock_ns()};
  ~snapshot_transfer_account() {
    const auto elapsed = clock_ns() - start;
    accumulate(target.snapshot_transfer_ns, elapsed);
    const auto& work = transfer.metrics();
    if (report) {
      accumulate(report->transfer_ns, elapsed);
      accumulate(report->transfer_plan_ns, work.plan_ns);
      accumulate(report->transfer_calls, work.calls);
      accumulate(report->transfer_roots, work.roots);
    }
    accumulate(target.snapshot_transfer_calls, work.calls);
    accumulate(target.snapshot_transfer_failures, work.failures);
    accumulate(target.snapshot_transfer_roots, work.roots);
    accumulate(target.snapshot_transfer_zeroed_bytes, work.zeroed_bytes);
    accumulate(target.snapshot_transfer_branches, work.branches);
    accumulate(target.snapshot_transfer_memo_hits, work.memo_hits);
    accumulate(target.snapshot_transfer_intern_attempts, work.intern_attempts);
    accumulate(target.snapshot_transfer_intern_hits, work.intern_hits);
    accumulate(target.snapshot_transfer_new_branches, work.new_branches);
    accumulate(target.snapshot_transfer_plan_ns, work.plan_ns);
    if (work.source_branches > target.snapshot_transfer_source_branches)
      target.snapshot_transfer_source_branches = work.source_branches;
    if (work.map_slots > target.snapshot_transfer_map_slots) target.snapshot_transfer_map_slots = work.map_slots;
    if (work.map_bytes > target.snapshot_transfer_map_bytes) target.snapshot_transfer_map_bytes = work.map_bytes;
    const auto payload = retained_plan_bytes + work.map_bytes;
    if (payload > target.snapshot_plan_bytes) target.snapshot_plan_bytes = payload;
  }
};
struct snapshot_transfer_cleanup {
  merge_metrics& target;
  snapshot_detail::shared_genome_transfer& transfer;
  snapshot_plan_report* report{};
  ~snapshot_transfer_cleanup() {
    const auto start = clock_ns();
    transfer.release_workspace();
    const auto elapsed = clock_ns() - start;
    accumulate(target.snapshot_transfer_ns, elapsed);
    if (report) accumulate(report->transfer_ns, elapsed);
  }
};
uint64_t mix(uint64_t hash, uint64_t value) noexcept {
  value ^= value >> 30; value *= 0xbf58476d1ce4e5b9ULL;
  value ^= value >> 27; value *= 0x94d049bb133111ebULL;
  value ^= value >> 31;
  return (hash ^ value) * 0x100000001b3ULL;
}

// Indexes are accelerators only. Every caller supplies an exact predicate.
struct hash_index {
  struct slot { uint64_t hash{}, id_plus_one{}; };
  buffer<slot> slots;
  uint64_t count{};
  explicit hash_index(memory_budget& memory) : slots{memory} {}
  template<class Equal> uint64_t find(uint64_t hash, Equal equal) const noexcept {
    if (slots.empty()) return none;
    size_t position = size_t(hash) & (slots.size() - 1);
    for (;;) {
      const auto& slot = slots[position];
      if (!slot.id_plus_one) return none;
      if (slot.hash == hash && equal(slot.id_plus_one - 1)) return slot.id_plus_one - 1;
      position = (position + 1) & (slots.size() - 1);
    }
  }
  bool insert(uint64_t hash, uint64_t id, error& err) noexcept {
    if (slots.empty() || count >= slots.size() / 2) {
      if (slots.size() > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "merge index overflow");
      buffer<slot> grown{*memory};
      if (!grown.resize(slots.empty() ? 32 : slots.size() * 2, err)) return false;
      for (const auto& old : slots) if (old.id_plus_one) {
        size_t position = size_t(old.hash) & (grown.size() - 1);
        while (grown[position].id_plus_one) position = (position + 1) & (grown.size() - 1);
        grown[position] = old;
      }
      slots = static_cast<buffer<slot>&&>(grown);
    }
    size_t position = size_t(hash) & (slots.size() - 1);
    while (slots[position].id_plus_one) position = (position + 1) & (slots.size() - 1);
    slots[position] = {hash, id + 1}; ++count;
    return true;
  }
  memory_budget* memory{};
};
struct text_record { uint64_t begin{}, count{}, hash{}; };
struct sequence_record { uint64_t begin{}, count{}, hash{}; };
struct genome_record { genome_handle value{}; uint64_t hash{}; };
// The recipe is an owner-local canonical leaf ID, never a source handle. Its
// eight-byte retained cost belongs to the existing stable sample-record table.
struct sample_record { uint64_t sample{}, genome{}, canonical{none}; };
struct local_node { uint64_t genome{}, sample{none}, leaves{}, canonical{none}; };
struct snapshot_edge { uint64_t source{}, parent{}, child{}, clade{}; };
// Owner-local canonical IDs only. Buffers are NONscratch MERGE allocations;
// no destination allocator, graph or genome-transfer state is retained here.
struct snapshot_layout {
  memory_budget& memory;
  buffer<uint64_t> order;
  buffer<snapshot_edge> active;
  uint64_t nodes{}, edges{}, mutations{}, internal_count{};
  bool valid{};
  explicit snapshot_layout(memory_budget& budget) noexcept
      : memory{budget}, order{budget}, active{budget} {}
  void clear() noexcept {
    valid = false; nodes = edges = mutations = internal_count = 0;
    order = buffer<uint64_t>{memory}; active = buffer<snapshot_edge>{memory};
  }
  uint64_t payload() const noexcept {
    return order.capacity() * sizeof(uint64_t) + active.capacity() * sizeof(snapshot_edge);
  }
};
struct snapshot_layout_cleanup {
  snapshot_layout& layout;
  snapshot_plan_report* report;
  ~snapshot_layout_cleanup() {
    if (!report) return;
    if (!layout.valid) layout.clear();
    report->valid = layout.valid; report->plan_bytes = layout.payload();
  }
};
struct retained_root {
  uint64_t canonical_root{}, source_root{}, prefix_nodes{};
  float weight{};
  bool matched{};
};

int reference_base(uint8_t ch) noexcept {
  switch (ch) {
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 0;
  }
}
bool finite_weight(float value) noexcept {
  const auto bits = ogi::bit_cast<uint32_t>(value);
  return (bits & 0x7f800000U) != 0x7f800000U;
}

bool append_decimal(buffer<uint8_t>& name, uint64_t value, error& err) noexcept {
  char digits[20];
  const auto count = ogi::try_format_decimal_u64(digits, sizeof(digits), value);
  if (!count) return fail(err, errc::overflow, value, "sample name formatting failed");
  for (size_t i = 0; i < *count; ++i)
    if (!name.push(uint8_t(digits[i]), err)) return false;
  return true;
}
}  // namespace

bool merge_projection_detail::sample_name(const graph& g, uint64_t id,
    const genome_store& genomes, genome_handle genome,
    buffer<uint8_t>& name, error& err) noexcept {
  const auto& n = g.nodes[id];
  const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
  name.clear();
  if (text.size) {
    if (text.size > __SIZE_MAX__ || !name.resize(size_t(text.size), err)) return false;
    const auto input = ogi::range{g.strings.iter_at(text.offset), g.strings.iter_at(text.offset + text.size)};
    ogi::copy(input, name.begin());
    return true;
  }
  if (!name.push('<', err)) return false;
  auto cursor = genomes.begin(genome); genome_entry entry{};
  while (genomes.next(cursor, entry)) {
    const auto position = int64_t(entry.position);
    if (position < 0 && !name.push('-', err)) return false;
    const auto magnitude = uint64_t(position < 0 ? -position : position);
    if (!append_decimal(name, magnitude, err) || !name.push(uint8_t("ACGT"[entry.base]), err) ||
        !name.push(',', err)) return false;
  }
  if (!name.push('>', err)) return false;
  return true;
}
bool merge_projection_detail::sample_name_suffix(uint64_t suffix,
    buffer<uint8_t>& name, error& err) noexcept {
  if (!suffix) return true;
  return name.push('#', err) && append_decimal(name, suffix, err);
}

struct merge_preparation::structure {
  struct label { uint64_t name{none}, begin{}, count{}; leaf_set_handle leaves{}; };
  struct identity { text_ref text{}; genome_handle genome{}; uint64_t rank{}; bool generated{}; };
  const graph& source;
  memory_budget& memory;
  leaf_set_store sets{};
  buffer<label> labels;
  buffer<identity> names;
  buffer<uint8_t> generated;
  buffer<uint64_t> ordered;
  buffer<leaf_set_handle> partitions;
  explicit structure(const graph& g, memory_budget& budget) noexcept
      : source{g}, memory{budget}, labels{budget}, names{budget}, generated{budget},
        ordered{budget}, partitions{budget} {}
  uint8_t byte(const identity& name, uint64_t i) const noexcept {
    return name.generated ? generated[size_t(name.text.offset + i)] : source.strings[name.text.offset + i];
  }
  int compare(uint64_t a, uint64_t b) const noexcept {
    const auto& x = names[size_t(a)]; const auto& y = names[size_t(b)];
    const auto count = x.text.size < y.text.size ? x.text.size : y.text.size;
    for (uint64_t i = 0; i < count; ++i) {
      const auto p = byte(x, i), q = byte(y, i); if (p != q) return p < q ? -1 : 1;
    }
    return x.text.size == y.text.size ? 0 : x.text.size < y.text.size ? -1 : 1;
  }
  bool equal(uint64_t id, const buffer<uint8_t>& spelling) const noexcept {
    const auto& name = names[size_t(id)];
    if (name.text.size != spelling.size()) return false;
    for (size_t i = 0; i < spelling.size(); ++i) if (byte(name, i) != spelling[i]) return false;
    return true;
  }
  uint64_t payload() const noexcept {
    return labels.capacity() * sizeof(label) + names.capacity() * sizeof(identity) +
      generated.capacity() + ordered.capacity() * sizeof(uint64_t) +
      partitions.capacity() * sizeof(leaf_set_handle);
  }
};

merge_preparation::~merge_preparation() {
  if (structure_) { structure_->~structure(); memory_->deallocate(structure_); }
  if (selected_) { selected_->~subdag_selection(); memory_->deallocate(selected_); }
}

bool merge_preparation::prepare_structure(const graph& g, const load_options& options,
    merge_preparation_report& report, error& err, ogi::stop_token stop) noexcept {
  const auto& projected = projected_genomes();
  void* storage = memory_->allocate(sizeof(structure), err);
  if (!storage) return false;
  structure_ = ::new (storage) structure{g, *memory_}; auto& s = *structure_;
  struct observed {
    structure& value; merge_preparation_report& report;
    ~observed() {
      report.structural_payload_bytes = value.payload();
      report.structural_leaf_branches = value.sets.stored_nodes();
      report.structural_leaf_branch_bytes = value.sets.stored_node_bytes();
      report.structural_leaf_index_bytes = value.sets.index_bytes();
    }
  } observe{s, report};
  const auto cancelled = [&]() noexcept {
    if (!stop.stop_requested()) return false;
    report.cancelled = true;
    fail(err, errc::unsupported, 0, "merge preparation cancelled at a synchronous boundary"); return true;
  };
  if (!s.sets.initialize(*memory_, pool_, err, options.force_hash_collisions) ||
      !s.labels.resize(size_t(g.nodes.size()), err)) return false;
  {
    add_timer elapsed{report.names_ns};
    struct generated_group { genome_handle genome{}; uint64_t count{}; };
    buffer<generated_group> groups{*memory_, true};
    buffer<uint8_t> name{*memory_, true};
    hash_index name_index{*memory_}, genome_index{*memory_};
    name_index.memory = genome_index.memory = memory_;
    for (uint64_t i = 0; i < g.nodes.size(); ++i) {
      if (cancelled()) return false;
      const auto& node = g.nodes[i];
      if (i == g.root || node.kind != node_kind::leaf || (selected_ && !selected_->marked[size_t(i)])) continue;
      ++report.structural_names;
      const auto text = node.compat_sample_present ? node.compat_sample : node.sample_count ? g.samples[node.samples_begin] : text_ref{};
      uint64_t suffix{};
      if (!text.size) {
        ++report.structural_generated_names;
        if (g.format == source_format::native) {
          const auto hash = options.force_hash_collisions ? 0 : projected.fingerprint(projected_node(i));
          auto group = genome_index.find(hash, [&](uint64_t id) {
            return projected.exact_equal(groups[size_t(id)].genome, projected_node(i));
          });
          if (group == none) {
            group = groups.size();
            if (!groups.push({projected_node(i), 0}, err) || !genome_index.insert(hash, group, err)) return false;
          }
          suffix = groups[size_t(group)].count++;
        }
      }
      if (!merge_projection_detail::sample_name(g, i, projected, projected_node(i), name, err) ||
          (!text.size && g.format == source_format::native &&
           !merge_projection_detail::sample_name_suffix(suffix, name, err))) return false;
      uint64_t hash = 14695981039346656037ULL;
      for (auto byte : name) hash = (hash ^ byte) * 1099511628211ULL;
      if (options.force_hash_collisions) hash = 0;
      auto identity = name_index.find(hash, [&](uint64_t id) { return s.equal(id, name); });
      if (identity == none) {
        identity = s.names.size();
        structure::identity record{.text = text, .genome = projected_node(i), .generated = !text.size};
        if (record.generated) {
          record.text = {s.generated.size(), name.size()};
          for (auto byte : name) if (!s.generated.push(byte, err)) return false;
          memory_->note_copy(name.size());
        }
        if (!s.names.push(record, err) || !name_index.insert(hash, identity, err)) return false;
        ++report.structural_unique_names;
      } else if (selected_)
        return fail(err,errc::unsupported,i,"selected DAG repeats a sample identity in distinct leaf records");
      else if (!projected.exact_equal(s.names[size_t(identity)].genome, projected_node(i)))
        return fail(err, errc::invalid_graph, i, "sample identity has inconsistent merge genomes");
      s.labels[size_t(i)].name = identity;
    }
  }
  {
    add_timer elapsed{report.ranks_ns};
    if (!s.ordered.resize(s.names.size(), err)) return false;
    for (size_t i = 0; i < s.ordered.size(); ++i) s.ordered[i] = i;
    ogi::heap_sort_in_place(s.ordered.begin(), s.ordered.end(), [&](uint64_t a, uint64_t b) { return s.compare(a, b) < 0; });
    for (size_t i = 0; i < s.ordered.size(); ++i) s.names[size_t(s.ordered[i])].rank = i;
  }
  {
    add_timer elapsed{report.structure_ns};
    uint64_t max_operands{};
    for (uint64_t i = 0; i < g.nodes.size(); ++i) {
      if (selected_ && !selected_->marked[size_t(i)]) continue;
      const auto& node = g.nodes[i]; if (!node.outgoing_count) continue;
      uint64_t count{};
      if (!checked_add(g.edges[g.outgoing[node.outgoing_begin + node.outgoing_count - 1]].clade, 1, count))
        return fail(err, errc::overflow, i, "merge leaf-set operand count overflow");
      if (count > max_operands) max_operands = count;
    }
    if (max_operands > __SIZE_MAX__) return fail(err, errc::overflow, 0, "merge leaf-set workspace overflow");
    buffer<leaf_set_handle> clades{*memory_, true}; leaf_set_workspace workspace{*memory_};
    if (!clades.reserve(size_t(max_operands), err) ||
        (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
    const auto order_count = selected_ ? uint64_t(selected_->order.size()) : g.topological.size();
    for (uint64_t order = order_count; order-- > 0;) {
      if (cancelled()) return false;
      ++report.structural_nodes;
      const auto id = selected_ ? selected_->order[size_t(order)] : g.topological[order];
      const auto& n = g.nodes[id]; auto& value = s.labels[size_t(id)];
      clades.clear();
      if (n.kind == node_kind::leaf) {
        if (!s.sets.singleton(s.names[size_t(value.name)].rank, value.leaves, err) || !clades.push(value.leaves, err)) return false;
      } else {
        uint64_t current_clade = none; leaf_set_handle current{};
        for (uint64_t k = 0; k < n.outgoing_count; ++k) {
          ++report.structural_clade_edges;
          const auto& edge = g.edges[g.outgoing[n.outgoing_begin + k]];
          const auto child = s.labels[size_t(edge.child)].leaves;
          if (edge.clade != current_clade) {
            current_clade = edge.clade; current = child;
            if (!clades.push(child, err)) return false;
          } else if (current.id != child.id)
            return fail(err, errc::invalid_graph, id, "clade alternatives have different sample identity sets");
        }
        if (selected_ && clades.size() < 2)
          return fail(err,errc::unsupported,id,"selected DAG inner nodes require two distinct child clades");
        bool overlap{};
        if (!s.sets.unite_many(clades.data(), clades.size(), workspace, value.leaves, overlap, err)) return false;
        if (overlap) return fail(err, errc::invalid_graph, id, "different clades overlap in sample identities");
        ogi::heap_sort_in_place(clades.begin(), clades.end(), [&](leaf_set_handle a, leaf_set_handle b) { return s.sets.compare(a, b) < 0; });
      }
      value.begin = s.partitions.size(); value.count = clades.size();
      for (const auto child : clades) {
        if (!s.partitions.push(child, err)) return false;
        ++report.structural_partition_entries;
      }
    }
  }
  return true;
}

struct merge_impl {
  memory_budget& memory;
  load_options options;
  bool okay{true};
  uint64_t mutation_revision{};
  // Every dependent owner is destroyed before the pool.
  storage_pool pool{};
  genome_store genome_storage{};
  leaf_set_store leaf_storage{};
  append_table<merge_node> nodes{};
  append_table<merge_edge> edges{};
  append_table<uint8_t, 16384> bytes{};
  append_table<text_record> texts{};
  append_table<uint64_t, 4096> sequence_values{};
  append_table<leaf_set_handle> leaf_sets{};
  append_table<sequence_record> partitions{};
  append_table<genome_record> genomes{};
  append_table<sample_record> samples{};
  append_table<retained_root, 64> retained_roots{};
  uint64_t retained_matched{}, retained_reconciled_intents{}, retained_reconciled_prefix{};
  snapshot_layout prepared_snapshot;
  buffer<uint8_t> reference;
  // Fixed lexical ranks belong to this complete sample universe, not to the
  // source's or interner's arrival-order IDs. No descendant list is flattened.
  buffer<uint64_t> sample_ranks;
  // One frozen source recipe. No per-fragment source-sized map is allocated.
  const anchored_source* bound_source{};
  bool capturing_source{};
  buffer<uint64_t> source_nodes, source_edges;
  hash_index text_index, leaf_index, partition_index, genome_index, sample_index, node_index, edge_index;
  uint64_t universe{none};

  explicit merge_impl(const load_options& requested)
      : memory{*requested.memory}, options{requested}, prepared_snapshot{memory},
        reference{memory}, sample_ranks{memory},
        source_nodes{memory}, source_edges{memory},
        text_index{memory}, leaf_index{memory}, partition_index{memory},
        genome_index{memory}, sample_index{memory}, node_index{memory}, edge_index{memory} {
    text_index.memory = leaf_index.memory = partition_index.memory = genome_index.memory =
      sample_index.memory = node_index.memory = edge_index.memory = &memory;
  }
  uint64_t hashed(uint64_t hash) const noexcept { return options.force_hash_collisions ? 0 : hash; }
  bool check_mutation_revision(error& err) const noexcept {
    return mutation_revision != __UINT64_MAX__ ||
      fail(err, errc::overflow, 0, "merge mutation revision overflow");
  }
  bool begin_mutation(error& err) noexcept {
    if (!check_mutation_revision(err)) return false;
    ++mutation_revision;
    okay = false;
    return true;
  }
  bool initialize(error& err) noexcept {
    if (!pool.initialize(memory, options.storage, err) ||
        !genome_storage.initialize(memory, pool, options.genomes, err, options.force_hash_collisions) ||
        !leaf_storage.initialize(memory, pool, err, options.force_hash_collisions) ||
        !nodes.initialize(pool, memory, err) || !edges.initialize(pool, memory, err) ||
        !bytes.initialize(pool, memory, err) || !texts.initialize(pool, memory, err) ||
        !sequence_values.initialize(pool, memory, err) || !leaf_sets.initialize(pool, memory, err) ||
        !partitions.initialize(pool, memory, err) || !genomes.initialize(pool, memory, err) ||
        !samples.initialize(pool, memory, err) ||
        !retained_roots.initialize(pool, memory, err)) return false;
    uint64_t id{};
    return nodes.push({.kind = node_kind::ua}, id, err);
  }
  bool text_equal(uint64_t id, const uint8_t* data, size_t count) const noexcept {
    const auto& record = texts[id];
    if (record.count != count) return false;
    for (size_t i = 0; i < count; ++i) if (bytes[record.begin + i] != data[i]) return false;
    return true;
  }
  int compare_text(uint64_t a, uint64_t b) const noexcept {
    if (a == b) return 0;
    const auto& x = texts[a]; const auto& y = texts[b];
    auto count = x.count < y.count ? x.count : y.count;
    for (uint64_t i = 0; i < count; ++i) {
      auto p = bytes[x.begin + i], q = bytes[y.begin + i];
      if (p != q) return p < q ? -1 : 1;
    }
    return x.count == y.count ? 0 : x.count < y.count ? -1 : 1;
  }
  bool intern_text(const uint8_t* data, size_t count, uint64_t& id, error& err) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (size_t i = 0; i < count; ++i) hash = (hash ^ data[i]) * 1099511628211ULL;
    hash = hashed(hash);
    id = text_index.find(hash, [&](uint64_t candidate) { return text_equal(candidate, data, count); });
    if (id != none) return true;
    uint64_t begin = bytes.size(), ignored{};
    for (size_t i = 0; i < count; ++i) if (!bytes.push(data[i], ignored, err)) return false;
    if (!texts.push({begin, count, hash}, id, err) || !text_index.insert(hash, id, err)) return false;
    memory.note_copy(count);
    return true;
  }
  bool sequence_equal(const append_table<sequence_record>& records, uint64_t id,
                      const uint64_t* data, size_t count) const noexcept {
    const auto& record = records[id];
    if (record.count != count) return false;
    for (size_t i = 0; i < count; ++i) if (sequence_values[record.begin + i] != data[i]) return false;
    return true;
  }
  bool intern_sequence(append_table<sequence_record>& records, hash_index& index,
                       const uint64_t* data, size_t count, uint64_t& id, error& err) noexcept {
    uint64_t hash = mix(0xcbf29ce484222325ULL, count);
    for (size_t i = 0; i < count; ++i) hash = mix(hash, data[i]);
    hash = hashed(hash);
    id = index.find(hash, [&](uint64_t candidate) { return sequence_equal(records, candidate, data, count); });
    if (id != none) return true;
    uint64_t begin = sequence_values.size(), ignored{};
    for (size_t i = 0; i < count; ++i) if (!sequence_values.push(data[i], ignored, err)) return false;
    if (!records.push({begin, count, hash}, id, err) || !index.insert(hash, id, err)) return false;
    memory.note_copy(count * sizeof(uint64_t));
    return true;
  }
  int compare_leaf_set(uint64_t a, uint64_t b) const noexcept {
    if (a == b) return 0;
    return leaf_storage.compare(leaf_sets[a], leaf_sets[b]);
  }
  bool intern_leaf_set(leaf_set_handle value, uint64_t& id, error& err) noexcept {
    auto hash = hashed(mix(0x13de8c57ULL, value.id));
    id = leaf_index.find(hash, [&](uint64_t candidate) {
      return leaf_sets[candidate].id == value.id;
    });
    if (id != none) return true;
    return leaf_sets.push(value, id, err) && leaf_index.insert(hash, id, err);
  }
  bool rank_samples(merge_metrics& metrics, error& err) noexcept {
    if (universe != none) {
      if (texts.size() != sample_ranks.size())
        return fail(err, errc::unsupported, 0, "complete-DAG merge requires the same sample identity universe; fragment grafting is not implemented");
      return true;
    }
    if (texts.size() > __SIZE_MAX__) return fail(err, errc::overflow, 0, "sample rank overflow");
    buffer<uint64_t> ordered{memory, true};
    if (!sample_ranks.resize(size_t(texts.size()), err) || !ordered.resize(size_t(texts.size()), err)) return false;
    for (size_t i = 0; i < ordered.size(); ++i) ordered[i] = i;
    // These retained rank slots are not published until the inverse fill below.
    // Reuse them as disjoint scratch without changing either array's lifetime,
    // allocation order, scratch tag or memory-budget copy accounting.
    snapshot_detail::order_metrics sort_stats{};
    const auto sorted = snapshot_detail::merge_ids(ordered.data(), ordered.size(),
      sample_ranks.data(), sample_ranks.size(), sort_stats,
      [&](uint64_t a, uint64_t b, int& compared, error&) {
        compared = compare_text(a, b); return true;
      }, err);
    accumulate(metrics.add_rank_sort_calls, sort_stats.calls);
    accumulate(metrics.add_rank_sort_passes, sort_stats.passes);
    accumulate(metrics.add_rank_sort_comparisons, sort_stats.comparisons);
    accumulate(metrics.add_rank_sort_primary_writes, sort_stats.primary_writes);
    accumulate(metrics.add_rank_sort_auxiliary_writes, sort_stats.auxiliary_writes);
    accumulate(metrics.add_rank_sort_copyback_writes, sort_stats.copyback_writes);
    if (sort_stats.workspace_bytes > metrics.add_rank_sort_workspace_bytes)
      metrics.add_rank_sort_workspace_bytes = sort_stats.workspace_bytes;
    if (!sorted) { accumulate(metrics.add_rank_sort_failures); return false; }
    for (size_t i = 0; i < ordered.size(); ++i) sample_ranks[size_t(ordered[i])] = i;
    return true;
  }
  int compare_partition(uint64_t a, uint64_t b) const noexcept {
    if (a == b) return 0;
    const auto& x = partitions[a]; const auto& y = partitions[b];
    auto count = x.count < y.count ? x.count : y.count;
    for (uint64_t i = 0; i < count; ++i) {
      auto compared = compare_leaf_set(sequence_values[x.begin + i], sequence_values[y.begin + i]);
      if (compared) return compared;
    }
    return x.count == y.count ? 0 : x.count < y.count ? -1 : 1;
  }
  bool intern_genome(genome_handle owned, uint64_t& id, error& err) noexcept {
    auto hash = hashed(genome_storage.fingerprint(owned));
    id = genome_index.find(hash, [&](uint64_t candidate) {
      return genome_storage.exact_equal(owned, genomes[candidate].value);
    });
    if (id != none) return true;
    if (!genomes.push({owned, hash}, id, err) || !genome_index.insert(hash, id, err)) return false;
    return true;
  }
  bool project_change(genome_handle& parent, buffer<genome_entry>& copied,
                      int32_t position, int32_t base, int32_t ref,
                      merge_add_projection_work& work, error& err) noexcept {
    return merge_projection_detail::project_change(genome_storage, options.genomes,
      parent, copied, position, base, ref, work, err);
  }
  bool apply_source_edge(const graph& g, const edge& e, genome_handle parent,
                         genome_handle& out, merge_add_projection_work& work, error& err) noexcept {
    return merge_projection_detail::apply_source_edge(memory, genome_storage, options.genomes,
      g, e, parent, out, work, reference.size(),
      [&](uint64_t position) { return reference[size_t(position)]; }, err);
  }
  bool apply_working_edge(const genome_store& source, genome_handle from, genome_handle to,
                          genome_handle parent, genome_handle& out,
                          merge_add_projection_work& work, genome_work& visits,
                          error& err) noexcept {
    accumulate(work.edges);
    genome_difference_cursor cursor{};
    if (!source.begin_difference(from, to, cursor, err)) return false;
    buffer<genome_entry> copied{memory, true};
    bool changed{}; genome_difference difference{};
    while (source.next_difference(cursor, difference, &visits)) {
      if (difference.position <= 0 || uint64_t(difference.position) > reference.size())
        return fail(err, errc::invalid_graph, 0, "working merge genome position exceeds reference");
      const auto ref = reference_base(reference[size_t(difference.position - 1)]);
      const auto from_base = difference.left_present ? difference.left_base : ref;
      const auto to_base = difference.right_present ? difference.right_base : ref;
      if (from_base == to_base) continue;
      // Exactly the singleton records emitted by working_tree::snapshot.
      // Copied mode inherits empty edges without materializing their parent.
      if (!changed && options.genomes == genome_mode::copied) {
        accumulate(work.copied_materializations);
        if (!genome_storage.materialize(parent, copied, err)) return false;
      }
      changed = true;
      accumulate(work.mutation_records); accumulate(work.allele_values);
      if (!project_change(parent, copied, difference.position, to_base, ref, work, err)) return false;
    }
    if (changed && options.genomes == genome_mode::copied) {
      accumulate(work.copied_builds);
      return genome_storage.from_entries(copied.data(), copied.size(), out, err);
    }
    out = parent; return true;
  }
  bool register_sample(uint64_t sample, uint64_t genome, uint64_t& record, error& err) noexcept {
    auto hash = hashed(mix(0x6437caabULL, sample));
    auto found = sample_index.find(hash, [&](uint64_t id) { return samples[id].sample == sample; });
    if (found != none) {
      if (samples[found].genome != genome)
        return fail(err, errc::invalid_graph, sample, "sample identity has conflicting compact genomes");
      record = found; return true;
    }
    uint64_t id{};
    if (!samples.push({sample, genome}, id, err) || !sample_index.insert(hash, id, err)) return false;
    record = id; return true;
  }
  bool intern_node(const merge_node& value, uint64_t& id, bool& duplicate, error& err) noexcept {
    auto hash = hashed(mix(mix(0x7ab522a7ULL, value.partition),
                           value.kind == node_kind::leaf ? value.sample : value.genome));
    id = node_index.find(hash, [&](uint64_t candidate) {
      const auto& old = nodes[candidate];
      return old.kind == value.kind && old.partition == value.partition &&
        (value.kind == node_kind::leaf ? old.sample == value.sample : old.genome == value.genome);
    });
    duplicate = id != none;
    if (duplicate) { ++nodes[id].source_count; return true; }
    if (nodes.size() >= options.max_nodes) return fail(err, errc::resource_limit, 0, "merge node limit exceeded");
    return nodes.push(value, id, err) && node_index.insert(hash, id, err);
  }
  // Both complete input paths supply their exact bottom-up clade operands.
  // Keep leaf recipe publication, partition identity and occurrence accounting
  // in one concrete owner operation rather than a second scientific merger.
  bool reuse_leaf(local_node& value, merge_metrics& metrics) noexcept {
    auto& recipe = samples[value.canonical];
    if (recipe.canonical == none) { accumulate(metrics.add_leaf_reuse_fallbacks); return false; }
    accumulate(metrics.add_leaf_reuse_hits);
    value.canonical = recipe.canonical;
    auto& leaf = nodes[value.canonical]; value.leaves = leaf.leaves;
    ++leaf.source_count; ++metrics.duplicate_nodes; return true;
  }
  bool publish_node(local_node& value, node_kind kind, bool root,
                    uint64_t partition, merge_metrics& metrics, error& err) noexcept {
    if (root) return true;
    const auto recipe = value.canonical;
    bool duplicate{};
    merge_node record{.genome = value.genome, .partition = partition, .sample = value.sample,
                      .leaves = value.leaves, .kind = kind, .source_count = 1};
    if (!intern_node(record, value.canonical, duplicate, err)) return false;
    if (duplicate) ++metrics.duplicate_nodes;
    if (kind == node_kind::leaf) samples[recipe].canonical = value.canonical;
    return true;
  }
  bool canonical_node(local_node& value, node_kind kind, bool root,
                      buffer<uint64_t>& clades, buffer<leaf_set_handle>& operands,
                      leaf_set_workspace& workspace, merge_metrics& metrics,
                      uint64_t source_id, error& err) noexcept {
    uint64_t partition{};
    if (kind == node_kind::leaf) {
      if (reuse_leaf(value, metrics)) return true;
      leaf_set_handle singleton{};
      if (!leaf_storage.singleton(sample_ranks[size_t(value.sample)], singleton, err) ||
          !intern_leaf_set(singleton, value.leaves, err) ||
          !intern_sequence(partitions, partition_index, &value.leaves, 1, partition, err)) return false;
    } else {
      leaf_set_handle combined{}; bool overlap{};
      if (!leaf_storage.unite_many(operands.data(), operands.size(), workspace, combined, overlap, err)) return false;
      if (overlap) return fail(err, errc::invalid_graph, source_id, "different clades overlap in sample identities");
      if (!intern_leaf_set(combined, value.leaves, err)) return false;
      ogi::heap_sort_in_place(clades.begin(), clades.end(), [&](uint64_t a, uint64_t b) { return compare_leaf_set(a, b) < 0; });
      if (!intern_sequence(partitions, partition_index, clades.data(), clades.size(), partition, err)) return false;
    }
    return publish_node(value, kind, root, partition, metrics, err);
  }
  bool finish_graph_add(const graph& g, buffer<local_node>& local,
                        buffer<uint8_t>& name, buffer<uint64_t>& generated,
                        buffer<uint64_t>& clades, buffer<leaf_set_handle>& operands,
                        leaf_set_workspace& workspace, merge_metrics& metrics,
                        uint64_t start, error& err) noexcept {
    auto& m = *this;
    add_timer sample_names{metrics.add_samples_ns};
    for (uint64_t i = 0; i < g.nodes.size(); ++i) {
      if (i == g.root) { local[size_t(i)].canonical = 0; continue; }
      auto& value = local[size_t(i)];
      const auto& n = g.nodes[i];
      if (n.kind != node_kind::leaf) continue;
      accumulate(metrics.add_samples);
      auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (!text.size) accumulate(metrics.add_generated_names);
      if (!merge_projection_detail::sample_name(g, i, m.genome_storage,
            m.genomes[value.genome].value, name, err)) return false;
      if (!text.size && g.format == source_format::native) {
        if (value.genome >= __SIZE_MAX__) return fail(err, errc::overflow, 0, "generated sample index overflow");
        if (generated.size() <= value.genome && !generated.resize(size_t(value.genome + 1), err)) return false;
        const auto suffix = generated[size_t(value.genome)]++;
        if (!merge_projection_detail::sample_name_suffix(suffix, name, err)) return false;
      }
      if (!m.intern_text(name.data(), name.size(), value.sample, err) ||
          !m.register_sample(value.sample, value.genome, value.canonical, err)) return false;
      // Until this leaf's bottom-up visit, canonical carries its sample-record ID.
      // Keep the original text ID in sample for lexical ranks and node identity.
    }
    sample_names.finish();
    add_timer ranks{metrics.add_ranks_ns};
    if (m.universe == none) accumulate(metrics.add_rank_builds); else accumulate(metrics.add_rank_reuses);
    if (!m.rank_samples(metrics, err)) return false;
    ranks.finish();
    add_timer canonical{metrics.add_canonical_ns};
    // Exact persistent bottom-up validation/canonicalization. Shared set roots
    // replace repeated ancestor member arrays, including validation scratch.
    for (uint64_t order = g.topological.size(); order-- > 0;) {
      accumulate(metrics.add_canonical_nodes);
      auto id = g.topological[order];
      const auto& n = g.nodes[id]; auto& value = local[size_t(id)];
      if (n.kind != node_kind::leaf) {
        clades.clear(); operands.clear();
        uint64_t current_clade = none, current_leaves = none;
        for (uint64_t k = 0; k < n.outgoing_count; ++k) {
          accumulate(metrics.add_clade_edges);
          const auto& e = g.edges[g.outgoing[n.outgoing_begin + k]];
          auto child_leaves = local[size_t(e.child)].leaves;
          if (e.clade != current_clade) {
            current_clade = e.clade; current_leaves = child_leaves;
            if (!clades.push(child_leaves, err) || !operands.push(m.leaf_sets[child_leaves], err)) return false;
          } else if (current_leaves != child_leaves)
            return fail(err, errc::invalid_graph, id, "clade alternatives have different sample identity sets");
        }
      }
      if (!m.canonical_node(value, n.kind, id == g.root, clades, operands, workspace, metrics, id, err)) return false;
    }
    canonical.finish();
    return finish_graph_edges(g, local, metrics, start, err);
  }
  bool finish_structural_add(const merge_preparation::structure& s,
      buffer<local_node>& local, merge_metrics& metrics,
      merge_prepared_add_report& report, uint64_t start, error& err) noexcept {
    const auto& g = s.source;
    add_timer structural_time{report.structure_ns};
    buffer<uint8_t> spelling{memory, true};
    buffer<uint64_t> mapped_names{memory, true}, clades{memory, true};
    if (!mapped_names.resize(s.names.size(), err)) return false;
    {
      add_timer elapsed{metrics.add_samples_ns};
      for (uint64_t id = 0; id < g.nodes.size(); ++id) {
        if (id == g.root) { local[size_t(id)].canonical = 0; continue; }
        if (g.nodes[id].kind != node_kind::leaf) continue;
        accumulate(metrics.add_samples);
        auto& value = local[size_t(id)];
        const auto name_id = s.labels[size_t(id)].name; const auto& name = s.names[size_t(name_id)];
        if (name.text.size > __SIZE_MAX__ || !spelling.resize(size_t(name.text.size), err)) return false;
        for (size_t i = 0; i < spelling.size(); ++i) spelling[i] = s.byte(name, i);
        if (!intern_text(spelling.data(), spelling.size(), value.sample, err) ||
            !register_sample(value.sample, value.genome, value.canonical, err)) return false;
        mapped_names[size_t(name_id)] = value.sample;
      }
    }
    {
      add_timer elapsed{metrics.add_ranks_ns};
      if (universe == none) accumulate(metrics.add_rank_builds); else accumulate(metrics.add_rank_reuses);
      // Each mapped identity was interned by exact byte/length equality above.
      // Equal cardinality therefore proves the complete binary-name universe;
      // compare/fill its lexical ranks, never source interner arrival IDs.
      if (texts.size() != s.names.size() || (universe != none && sample_ranks.size() != texts.size()))
        return fail(err, errc::unsupported, 0, "complete-DAG merge requires the same sample identity universe; fragment grafting is not implemented");
      if (universe == none && !sample_ranks.resize(size_t(texts.size()), err)) return false;
      for (size_t rank = 0; rank < s.ordered.size(); ++rank) {
        const auto destination = mapped_names[size_t(s.ordered[rank])];
        if (universe == none) sample_ranks[size_t(destination)] = rank;
        else if (sample_ranks[size_t(destination)] != rank)
          return fail(err, errc::unsupported, 0, "complete-DAG merge requires the same sample identity universe; fragment grafting is not implemented");
      }
    }
    merge_detail::leaf_set_transfer transfer;
    struct observed_transfer {
      const merge_detail::leaf_set_transfer& transfer; merge_prepared_add_report& report;
      ~observed_transfer() {
        report.leaf_transfer_roots = transfer.roots;
        report.leaf_transfer_source_branches = transfer.source_branches();
        report.leaf_transfer_map_bytes = transfer.map_bytes();
        report.leaf_transfer_branches = transfer.branches;
        report.leaf_transfer_memo_hits = transfer.memo_hits;
        report.leaf_transfer_intern_attempts = transfer.intern_attempts;
      }
    } observed{transfer, report};
    {
      snapshot_observation_timer elapsed{&report.leaf_transfer_ns};
      if (!transfer.prepare(s.sets, leaf_storage, err)) return false;
    }
    {
      add_timer elapsed{metrics.add_canonical_ns};
      for (uint64_t order = g.topological.size(); order-- > 0;) {
        const auto id = g.topological[order]; const auto& n = g.nodes[id];
        auto& value = local[size_t(id)]; const auto& label = s.labels[size_t(id)];
        ++report.structural_nodes; accumulate(metrics.add_canonical_nodes);
        if (n.kind == node_kind::leaf && reuse_leaf(value, metrics)) continue;
        clades.clear();
        {
          snapshot_observation_timer elapsed{&report.leaf_transfer_ns};
          leaf_set_handle owned{};
          if (!transfer.import(label.leaves, owned, err) || !intern_leaf_set(owned, value.leaves, err)) return false;
          for (uint64_t i = 0; i < label.count; ++i) {
            uint64_t clade{};
            if (!transfer.import(s.partitions[size_t(label.begin + i)], owned, err) ||
                !intern_leaf_set(owned, clade, err) || !clades.push(clade, err)) return false;
            ++report.structural_partition_entries;
          }
        }
        uint64_t partition{};
        if (!intern_sequence(partitions, partition_index, clades.data(), clades.size(), partition, err) ||
            !publish_node(value, n.kind, id == g.root, partition, metrics, err)) return false;
      }
    }
    structural_time.finish();
    return finish_graph_edges(g, local, metrics, start, err);
  }
  bool finish_graph_edges(const graph& g, buffer<local_node>& local,
                          merge_metrics& metrics, uint64_t start, error& err) noexcept {
    auto& m = *this;
    add_timer edge_interning{metrics.add_edges_ns};
    auto root_leaves = local[size_t(g.root)].leaves;
    if (m.universe != none && m.universe != root_leaves)
      return fail(err, errc::unsupported, g.root, "complete-DAG merge requires the same sample identity universe; fragment grafting is not implemented");
    m.universe = root_leaves;
    if (m.capturing_source) {
      add_timer mapping{metrics.anchored_mapping_ns};
      for (uint64_t i = 0; i < g.nodes.size(); ++i) m.source_nodes[size_t(i)] = local[size_t(i)].canonical;
      m.memory.note_copy(g.nodes.size() * sizeof(uint64_t));
    }
    for (uint64_t i = 0; i < g.edges.size(); ++i) {
      const auto& e = g.edges[i]; bool duplicate{};
      accumulate(metrics.add_edge_intern_attempts);
      if (!m.intern_edge(local[size_t(e.parent)].canonical, local[size_t(e.child)].canonical,
                         e.weight, duplicate, err,
                         m.capturing_source ? &m.source_edges[size_t(i)] : nullptr)) return false;
      if (duplicate) ++metrics.duplicate_edges;
    }
    edge_interning.finish();
    add_timer cycles{metrics.add_cycle_ns};
    accumulate(metrics.add_cycle_checks);
    if (!m.acyclic(err)) return false;
    cycles.finish();
    add_timer statistics{metrics.add_statistics_ns};
    if (!m.publish_statistics(metrics, g.nodes.size(), g.edges.size(), err)) return false;
    metrics.add_ns += clock_ns() - start;
    m.okay = true;
    statistics.finish();
    return true;
  }
  bool import_prepared_genomes(const merge_preparation& prepared,
      buffer<local_node>& local, uint64_t& roots, uint64_t& map_bytes,
      uint64_t& elapsed, error& err, merge_metrics* observed = nullptr,
      snapshot_detail::shared_genome_transfer* reused_transfer = nullptr) noexcept {
    snapshot_observation_timer transfer_timer{&elapsed};
    const auto& g = *prepared.source_;
    const auto& projected = prepared.projected_genomes();
    snapshot_detail::shared_genome_transfer local_transfer{};
    auto& transfer = reused_transfer ? *reused_transfer : local_transfer;
    const bool shared = projected.mode() == genome_mode::shared && options.genomes == genome_mode::shared;
    struct map_observation {
      const snapshot_detail::shared_genome_transfer& transfer; uint64_t& bytes; bool shared;
      ~map_observation() { if (shared) bytes = transfer.metrics().map_bytes; }
    } observe{transfer,map_bytes,shared};
    if (reused_transfer) {
      // The private request-local caller routes only the exact source store
      // used to prepare the session; numeric handles are not a store proof.
      if (!shared || !transfer.bound_to(genome_storage))
        return fail(err,errc::invalid_graph,0,"retained prepared transfer is not bound to this merge owner");
    } else if (shared && !(prepared.borrowed_donor_ ? transfer.prepare_reachable(projected,genome_storage,err)
                                                  : transfer.prepare(projected,genome_storage,err))) return false;
    buffer<genome_entry> copied{memory, true};
    const auto* selected = prepared.selected_;
    const auto order_count = selected ? uint64_t(selected->order.size()) : g.topological.size();
    for (uint64_t order = 0; order < order_count; ++order) {
      const auto id = selected ? selected->order[size_t(order)] : g.topological[order];
      if (id == g.root) { local[size_t(id)].canonical = 0; continue; }
      genome_handle owned{}; ++roots;
      const auto input = prepared.projected_node(id);
      if (shared) {
        if (!transfer.import(input, owned, err)) return false;
      } else {
        if (input.count > __SIZE_MAX__ || !copied.resize(size_t(input.count), err)) return false;
        auto cursor = projected.begin(input); genome_entry entry{}; size_t written{};
        while (projected.next(cursor, entry)) copied[written++] = entry;
        memory.note_copy(written * sizeof(genome_entry));
        if (!genome_storage.from_entries(copied.data(), written, owned, err)) return false;
      }
      if (observed) accumulate(observed->add_genome_intern_attempts);
      if (!intern_genome(owned, local[size_t(id)].genome, err)) return false;
    }
    return true;
  }
  bool stage_prepared_fragment(const merge_preparation& prepared,
      merge_prepared_fragment_report& report, uint64_t& canonical_root,
      uint64_t& source_root, float& weight, merge_metrics& metrics, error& err,
      snapshot_detail::shared_genome_transfer* reused_transfer = nullptr) noexcept {
    const auto& g = *prepared.source_; const auto& s = *prepared.structure_;
    const auto* selected = prepared.selected_;
    auto& work = report.work;
    add_timer setup{work.setup_ns};
    if (!metrics.graphs_added || universe == none)
      return fail(err, errc::invalid_graph, 0, "fragment contexts require a seeded complete merge owner");
    if (g.reference_sequence.size != reference.size())
      return fail(err, errc::invalid_graph, 0, "fragment reference sequences differ");
    for (size_t i = 0; i < reference.size(); ++i)
      if (g.strings[g.reference_sequence.offset + i] != reference[i])
        return fail(err, errc::invalid_graph, i, "fragment reference sequences differ");
    buffer<local_node> local{memory, true};
    buffer<uint64_t> ranks{memory, true}, clades{memory, true};
    buffer<uint8_t> name{memory, true};
    if (!local.resize(size_t(g.nodes.size()), err) || !ranks.resize(s.names.size(), err)) return false;
    report.rank_map_bytes = ranks.capacity() * sizeof(uint64_t);
    report.boundary_entries = prepared.projected_node(selected ? selected->parent : 0).count;
    setup.finish();
    add_timer ingestion{work.local_ns};
    const auto transferred = import_prepared_genomes(prepared, local, report.transfer_roots,
        report.transfer_map_bytes, report.transfer_ns, err, nullptr, reused_transfer);
    work.local_nodes = report.transfer_roots;
    if (!transferred) return false;
    for (uint64_t id = selected ? 0 : 1; id < g.nodes.size(); ++id) {
      if (g.nodes[id].kind != node_kind::leaf || (selected && !selected->marked[size_t(id)])) continue;
      auto& value = local[size_t(id)]; const auto& identity = s.names[size_t(s.labels[size_t(id)].name)];
      if (identity.text.size > __SIZE_MAX__ || !name.resize(size_t(identity.text.size), err)) return false;
      uint64_t hash = 14695981039346656037ULL;
      for (size_t i = 0; i < name.size(); ++i) { name[i] = s.byte(identity, i); hash = (hash ^ name[i]) * 1099511628211ULL; }
      value.sample = text_index.find(hashed(hash), [&](uint64_t candidate) {
        return text_equal(candidate, name.data(), name.size());
      });
      if (value.sample == none) return fail(err, errc::invalid_graph, id, "fragment introduces a sample identity");
      const auto record = sample_index.find(hashed(mix(0x6437caabULL, value.sample)), [&](uint64_t candidate) {
        return samples[candidate].sample == value.sample;
      });
      if (record == none || samples[record].genome != value.genome || samples[record].canonical == none)
        return fail(err, errc::invalid_graph, id, "fragment sample identity has a changed genome");
      value.canonical = samples[record].canonical; value.leaves = nodes[value.canonical].leaves;
      ranks[size_t(identity.rank)] = sample_ranks[size_t(value.sample)];
    }
    merge_detail::leaf_set_transfer transfer;
    struct observed {
      const merge_detail::leaf_set_transfer& transfer; merge_prepared_fragment_report& out;
      ~observed() {
        out.leaf_transfer_roots = transfer.roots; out.leaf_transfer_source_branches = transfer.source_branches();
        out.leaf_transfer_map_bytes = transfer.map_bytes(); out.leaf_transfer_branches = transfer.branches;
        out.leaf_transfer_memo_hits = transfer.memo_hits; out.leaf_transfer_union_calls = transfer.union_calls;
        out.leaf_transfer_union_visits = transfer.union_visits; out.leaf_transfer_new_branches = transfer.new_branches;
      }
    } observe{transfer, report};
    {
      snapshot_observation_timer elapsed{&report.leaf_transfer_ns};
      if (!transfer.prepare_remapped(s.sets, leaf_storage, ranks.data(), ranks.size(), err)) return false;
    }
    const auto order_count = selected ? uint64_t(selected->order.size()) : g.topological.size();
    for (uint64_t order = order_count; order-- > (selected ? 0U : 1U);) {
      const auto id = selected ? selected->order[size_t(order)] : g.topological[order];
      const auto& n = g.nodes[id]; auto& value = local[size_t(id)];
      ++report.structural_nodes;
      if (n.kind == node_kind::leaf) { ++nodes[value.canonical].source_count; ++metrics.duplicate_nodes; continue; }
      const auto& label = s.labels[size_t(id)]; clades.clear();
      {
        snapshot_observation_timer elapsed{&report.leaf_transfer_ns};
        leaf_set_handle owned{};
        if (!transfer.import(label.leaves, owned, err) || !intern_leaf_set(owned, value.leaves, err)) return false;
        for (uint64_t i = 0; i < label.count; ++i) {
          uint64_t clade{};
          if (!transfer.import(s.partitions[size_t(label.begin + i)], owned, err) ||
              !intern_leaf_set(owned, clade, err) || !clades.push(clade, err)) return false;
          ++report.structural_partition_entries;
        }
      }
      // A strictly increasing rank map preserves set-sequence lexical order;
      // prepared partitions need no second sort after exact subset binding.
      uint64_t partition{};
      if (!intern_sequence(partitions, partition_index, clades.data(), clades.size(), partition, err) ||
          !publish_node(value, n.kind, false, partition, metrics, err)) return false;
    }
    const auto root_edge = selected ? selected->edge : g.outgoing[g.nodes[0].outgoing_begin];
    source_root = g.edges[root_edge].child;
    canonical_root = local[size_t(source_root)].canonical; weight = g.edges[root_edge].weight;
    if (leaf_sets[local[size_t(source_root)].leaves].count >= leaf_sets[universe].count)
      return fail(err, errc::unsupported, source_root, "fragment contexts require a proper subset of the complete sample universe");
    const auto edge_count = selected ? uint64_t(selected->edges.size()) : g.edges.size();
    for (uint64_t at = 0; at < edge_count; ++at) {
      const auto i = selected ? selected->edges[size_t(at)] : at;
      const auto& e = g.edges[i]; if (selected ? i == root_edge : !e.parent) continue;
      const auto p = local[size_t(e.parent)].canonical, c = local[size_t(e.child)].canonical;
      if (leaf_sets[nodes[p].leaves].count <= leaf_sets[nodes[c].leaves].count)
        return fail(err, errc::unsupported, i, "fragment edges must strictly decrease the sample set");
      bool duplicate{}; ++work.internal_edges;
      if (!intern_edge(p, c, e.weight, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_edges;
    }
    return true;
  }
  bool intern_edge(uint64_t parent, uint64_t child, float weight,
                   bool& duplicate, error& err, uint64_t* canonical = nullptr) noexcept {
    if (parent == child) return fail(err, errc::unsupported, child, "canonicalization collapses a degenerate unary edge");
    auto hash = hashed(mix(mix(0xc8b72391ULL, parent), child));
    auto found = edge_index.find(hash, [&](uint64_t candidate) {
      return edges[candidate].parent == parent && edges[candidate].child == child;
    });
    duplicate = found != none;
    if (duplicate) {
      auto& old = edges[found];
      if (weight < old.weight) old.weight = weight;
      ++old.source_count;
      if (canonical) *canonical = found;
      return true;
    }
    if (edges.size() >= options.max_edges) return fail(err, errc::resource_limit, 0, "merge edge limit exceeded");
    uint64_t id{};
    if (!edges.push({parent, child, weight, 1}, id, err) || !edge_index.insert(hash, id, err)) return false;
    if (canonical) *canonical = id;
    return true;
  }
  bool acyclic(error& err) const noexcept {
    // Proper clades strictly decrease their leaf universe along an edge and
    // cannot cycle. Only unary/equal-universe histories need this extra pass.
    bool unary = false;
    for (uint64_t i = 0; i < edges.size(); ++i) {
      const auto& e = edges[i];
      if (e.parent && nodes[e.parent].leaves == nodes[e.child].leaves) { unary = true; break; }
    }
    if (!unary) return true;
    if (nodes.size() >= __SIZE_MAX__ || edges.size() > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "canonical cycle workspace overflow");
    buffer<uint64_t> indegree{memory, true}, offsets{memory, true}, cursors{memory, true}, adjacency{memory, true}, queue{memory, true};
    if (!indegree.resize(size_t(nodes.size()), err) || !offsets.resize(size_t(nodes.size() + 1), err) ||
        !cursors.resize(size_t(nodes.size()), err) || !adjacency.resize(size_t(edges.size()), err) ||
        !queue.resize(size_t(nodes.size()), err)) return false;
    for (uint64_t i = 0; i < edges.size(); ++i) {
      const auto& e = edges[i]; ++indegree[size_t(e.child)]; ++offsets[size_t(e.parent + 1)];
    }
    for (size_t i = 1; i < offsets.size(); ++i) offsets[i] += offsets[i - 1];
    for (size_t i = 0; i < cursors.size(); ++i) cursors[i] = offsets[i];
    for (uint64_t i = 0; i < edges.size(); ++i) {
      const auto& e = edges[i]; adjacency[size_t(cursors[size_t(e.parent)]++)] = e.child;
    }
    uint64_t read{}, written{};
    for (uint64_t i = 0; i < nodes.size(); ++i) if (!indegree[size_t(i)]) queue[size_t(written++)] = i;
    while (read < written) {
      auto parent = queue[size_t(read++)];
      for (auto offset = offsets[size_t(parent)]; offset < offsets[size_t(parent + 1)]; ++offset) {
        auto child = adjacency[size_t(offset)];
        if (!--indegree[size_t(child)]) queue[size_t(written++)] = child;
      }
    }
    return written == nodes.size() || fail(err, errc::unsupported, 0,
      "scientific node canonicalization creates a cycle; degenerate unary histories are not supported");
  }
  // Retained-state observations do not imply a complete-input occurrence.
  void refresh_statistics(merge_metrics& metrics) const noexcept {
    metrics.unique_strings = texts.size(); metrics.unique_genomes = genomes.size();
    metrics.unique_leaf_sets = leaf_sets.size(); metrics.unique_partitions = partitions.size();
    metrics.index_bytes = (text_index.slots.capacity() + leaf_index.slots.capacity() +
      partition_index.slots.capacity() + genome_index.slots.capacity() + sample_index.slots.capacity() +
      node_index.slots.capacity() + edge_index.slots.capacity()) * sizeof(hash_index::slot) +
      genome_storage.index_bytes() + leaf_storage.index_bytes() +
      (sample_ranks.capacity() + source_nodes.capacity() + source_edges.capacity()) * sizeof(uint64_t);
    metrics.stored_leaf_set_nodes = leaf_storage.stored_nodes();
    metrics.stored_leaf_set_bytes = leaf_storage.stored_node_bytes();
    metrics.leaf_set_index_bytes = leaf_storage.index_bytes();
    metrics.leaf_union_calls = leaf_storage.metrics().union_calls;
    metrics.leaf_union_visits = leaf_storage.metrics().union_node_visits;
    metrics.leaf_multiway_calls = leaf_storage.metrics().multiway_calls;
    metrics.leaf_multiway_operands = leaf_storage.metrics().multiway_operands;
    metrics.leaf_multiway_node_visits = leaf_storage.metrics().multiway_node_visits;
    metrics.leaf_multiway_new_branches = leaf_storage.metrics().multiway_new_branches;
    metrics.leaf_multiway_workspace_bytes = leaf_storage.metrics().multiway_workspace_bytes;
    metrics.leaf_sharing_hits = leaf_storage.sharing_hits();
    metrics.leaf_comparison_visits = leaf_storage.metrics().comparison_node_visits;
    metrics.leaf_comparison_shared_skips = leaf_storage.metrics().comparison_shared_skips;
    metrics.leaf_members_enumerated = leaf_storage.metrics().cursor_members;
    metrics.stored_genome_nodes = genome_storage.stored_nodes();
    metrics.stored_genome_entries = genome_storage.stored_entries();
    metrics.sharing_hits = genome_storage.sharing_hits();
    metrics.planned_bytes = pool.metrics.planned_bytes; metrics.reserved_bytes = pool.metrics.reserved_bytes;
    metrics.metadata_bytes = pool.metrics.metadata_bytes; metrics.virtual_bytes = pool.metrics.virtual_bytes;
  }
  bool publish_statistics(merge_metrics& metrics, uint64_t source_node_count,
                          uint64_t source_edge_count, error& err) noexcept {
    ++nodes[0].source_count;
    ++metrics.graphs_added; metrics.source_nodes += source_node_count; metrics.source_edges += source_edge_count;
    refresh_statistics(metrics);
    metrics.logical_leaf_memberships = 0;
    for (uint64_t i = 0; i < leaf_sets.size(); ++i) {
      accumulate(metrics.add_statistics_leaf_sets);
      if (!checked_add(metrics.logical_leaf_memberships, leaf_sets[i].count, metrics.logical_leaf_memberships))
        return fail(err, errc::overflow, i, "logical leaf membership count overflow");
    }
    return true;
  }
  int compare_genome(uint64_t a, uint64_t b, genome_work& work, bool& valid_order, error& err) const noexcept {
    if (a == b) return 0;
    int compared{};
    if (!genome_storage.compare(genomes[a].value, genomes[b].value, compared, err, &work)) valid_order = false;
    return compared;
  }
  uint64_t edge_clade(const merge_edge& e, uint64_t& probes) const noexcept {
    if (!e.parent) return 0;
    const auto& partition = partitions[nodes[e.parent].partition];
    auto flat = nodes[e.child].leaves;
    uint64_t lo{}, hi = partition.count;
    while (lo < hi) {
      accumulate(probes);
      auto mid = lo + (hi - lo) / 2;
      if (compare_leaf_set(sequence_values[partition.begin + mid], flat) < 0) lo = mid + 1;
      else hi = mid;
    }
    return lo < partition.count && sequence_values[partition.begin + lo] == flat ? lo : none;
  }
  template<class Emit> bool differences(const merge_edge& e, Emit emit, error& err, genome_work& work) const noexcept {
    const auto parent_handle = e.parent ? genomes[nodes[e.parent].genome].value : genome_handle{};
    const auto child_handle = genomes[nodes[e.child].genome].value;
    if (genome_storage.mode() == genome_mode::copied &&
        parent_handle.id == child_handle.id && parent_handle.count == child_handle.count) return true;
    genome_difference_cursor cursor{};
    if (!genome_storage.begin_difference(parent_handle, child_handle, cursor, err)) return false;
    genome_difference difference{};
    while (genome_storage.next_difference(cursor, difference, &work)) {
      const auto position = difference.position;
      if (position <= 0 || uint64_t(position) > reference.size())
        return fail(err, errc::invalid_graph, 0, "owned genome position exceeds reference");
      auto ref = reference_base(reference[size_t(position - 1)]);
      auto from = difference.left_present ? difference.left_base : ref;
      auto to = difference.right_present ? difference.right_base : ref;
      if (from != to && !emit(position, from, to)) return false;
    }
    return true;
  }
};

merge_dag::~merge_dag() {
  if (impl_) { impl_->~merge_impl(); memory_->deallocate(impl_); }
}
bool merge_dag::initialize(const load_options& options, error& err) noexcept {
  if (impl_ || !options.memory || !options.workers || !options.max_nodes)
    return fail(err, errc::invalid_graph, 0, "invalid merge initialization");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count)
    return fail(err, errc::unsupported, 0, "merge initialization requires an ordinary reference UA");
  memory_ = options.memory;
  auto* allocation = memory_->allocate(sizeof(merge_impl), err);
  if (!allocation) return false;
  impl_ = ::new (allocation) merge_impl{options};
  if (!impl_->initialize(err)) { impl_->okay = false; return false; }
  metrics.planned_bytes = impl_->pool.metrics.planned_bytes;
  metrics.reserved_bytes = impl_->pool.metrics.reserved_bytes;
  metrics.metadata_bytes = impl_->pool.metrics.metadata_bytes;
  metrics.virtual_bytes = impl_->pool.metrics.virtual_bytes;
  return true;
}
bool merge_dag::usable() const noexcept { return impl_ && impl_->okay; }
uint64_t merge_dag::mutation_revision() const noexcept { return impl_ ? impl_->mutation_revision : 0; }
bool merge_dag::capture_partition_view(merge_partition_view& out, error& err) const noexcept {
  if (!usable() || impl_->universe == none)
    return fail(err,errc::invalid_graph,0,"partition view requires a seeded usable merge owner");
  out = {this,impl_->partitions.size()}; return true;
}
bool merge_dag::count_novel_tree_partitions(const merge_partition_view& requested, const graph& g,
    memory_budget& query, merge_partition_novelty_report& report, error& err) const noexcept {
  const auto view = requested;
  if (!usable() || view.owner != this || view.partition_prefix > impl_->partitions.size() || impl_->universe == none)
    return fail(err,errc::invalid_graph,0,"invalid partition novelty owner/view");
  if (&query == memory_ || &query == g.memory)
    return fail(err,errc::invalid_graph,0,"partition novelty needs a distinct private QUERY budget");
  report = {}; report.partition_prefix = view.partition_prefix;
  struct account {
    merge_partition_novelty_report& report; error& err; uint64_t start{clock_ns()};
    ~account() { report.total_ns = clock_ns()-start;
      if (!report.complete) { report.problem = err.code; report.problem_offset = err.offset; } }
  } observed{report,err};
  report.attempted = true; const auto& m = *impl_;
  if (!g.finalized || !g.memory || g.nodes.size() < 2 || g.root >= g.nodes.size() ||
      g.nodes[g.root].kind != node_kind::ua || g.nodes[g.root].incoming_count ||
      g.nodes[g.root].outgoing_count != 1 || g.edges.size() != g.nodes.size()-1 ||
      g.topological.size() != g.nodes.size() || g.nodes.size() > __SIZE_MAX__)
    return fail(err,errc::invalid_graph,0,"partition novelty requires a finalized branching TREE");
  struct local { leaf_set_handle leaves{}; text_ref name{}; bool unknown{}, seen{}; };
  buffer<local> nodes{query,true}; buffer<uint64_t> leaf_ids{query,true}; uint64_t max_children{};
  if (!nodes.resize(size_t(g.nodes.size()),err)) return false;
  for (uint64_t order = 0; order < g.topological.size(); ++order) {
    const auto id = g.topological[order];
    if (id >= g.nodes.size() || nodes[size_t(id)].seen)
      return fail(err,errc::invalid_graph,order,"invalid partition TREE topological order");
    const auto& n = g.nodes[id];
    if (n.outgoing_begin > g.outgoing.size() || n.outgoing_count > g.outgoing.size()-n.outgoing_begin ||
        n.incoming_begin > g.incoming.size() || n.incoming_count > g.incoming.size()-n.incoming_begin ||
        (id != g.root && n.incoming_count != 1) ||
        (id != g.root && n.kind != node_kind::leaf && n.kind != node_kind::inner) ||
        (n.kind == node_kind::leaf ? n.outgoing_count != 0 : id != g.root && n.outgoing_count < 2))
      return fail(err,errc::invalid_graph,id,"partition novelty requires single parents and branching inner nodes");
    if (id != g.root) {
      const auto e = g.incoming[n.incoming_begin];
      if (e >= g.edges.size() || g.edges[e].child != id || g.edges[e].parent >= g.nodes.size() ||
          !nodes[size_t(g.edges[e].parent)].seen)
        return fail(err,errc::invalid_graph,id,"invalid partition TREE incoming edge/order");
    }
    for (uint64_t k = 0; k < n.outgoing_count; ++k) {
      const auto e = g.outgoing[n.outgoing_begin+k];
      if (e >= g.edges.size()) return fail(err,errc::invalid_graph,id,"invalid partition TREE outgoing edge");
      const auto& edge = g.edges[e];
      if (edge.parent != id || edge.child >= g.nodes.size() || edge.clade != k ||
          g.nodes[edge.child].incoming_count != 1 || g.nodes[edge.child].incoming_begin >= g.incoming.size() ||
          g.incoming[g.nodes[edge.child].incoming_begin] != e)
        return fail(err,errc::invalid_graph,id,"partition novelty requires one edge per child clade");
    }
    if (n.outgoing_count > max_children) max_children = n.outgoing_count;
    if (n.kind == node_kind::leaf) {
      if (n.sample_count > 1 || n.samples_begin > g.samples.size() || n.sample_count > g.samples.size()-n.samples_begin)
        return fail(err,errc::invalid_graph,id,"partition TREE leaf needs one explicit identity");
      const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (!text.size || text.offset > g.strings.size() || text.size > g.strings.size()-text.offset)
        return fail(err,errc::invalid_graph,id,"partition TREE leaf needs a nonempty explicit identity");
      if (n.compat_sample_present && n.sample_count) {
        const auto other = g.samples[n.samples_begin];
        if (other.offset > g.strings.size() || other.size > g.strings.size()-other.offset || other.size != text.size)
          return fail(err,errc::invalid_graph,id,"partition TREE leaf identities disagree");
        for (uint64_t k = 0; k < text.size; ++k) if (g.strings[text.offset+k] != g.strings[other.offset+k])
          return fail(err,errc::invalid_graph,id,"partition TREE leaf identities disagree");
      }
      nodes[size_t(id)].name = text; if (!leaf_ids.push(id,err)) return false;
    }
    nodes[size_t(id)].seen = true;
  }
  const auto compare_name = [&](uint64_t a,uint64_t b) noexcept {
    const auto x = nodes[size_t(a)].name, y = nodes[size_t(b)].name;
    const auto length = x.size < y.size ? x.size : y.size;
    for (uint64_t k = 0; k < length; ++k)
      if (g.strings[x.offset+k] != g.strings[y.offset+k]) return g.strings[x.offset+k] < g.strings[y.offset+k] ? -1 : 1;
    return x.size == y.size ? 0 : x.size < y.size ? -1 : 1;
  };
  ogi::heap_sort_in_place(leaf_ids.begin(),leaf_ids.end(),[&](uint64_t a,uint64_t b) { return compare_name(a,b) < 0; });
  for (size_t i = 1; i < leaf_ids.size(); ++i) if (!compare_name(leaf_ids[i-1],leaf_ids[i]))
    return fail(err,errc::invalid_graph,leaf_ids[i],"partition TREE leaf identities must be unique");
  storage_pool pool{}; leaf_set_store sets{};
  if (!pool.initialize(query,m.options.storage,err) || !sets.initialize(query,pool,err,m.options.force_hash_collisions)) return false;
  for (auto id : leaf_ids) {
    auto& value = nodes[size_t(id)]; const auto text = value.name;
    uint64_t hash = 14695981039346656037ULL;
    for (uint64_t k = 0; k < text.size; ++k) hash = (hash ^ g.strings[text.offset+k])*1099511628211ULL;
    const auto sample = m.text_index.find(m.hashed(hash),[&](uint64_t candidate) {
      const auto& known = m.texts[candidate]; if (known.count != text.size) return false;
      for (uint64_t k = 0; k < text.size; ++k) if (m.bytes[known.begin+k] != g.strings[text.offset+k]) return false;
      return true;
    });
    ++report.leaves;
    if (sample == none) { value.unknown = true; ++report.unknown_leaves; }
    else if (sample >= m.sample_ranks.size()) return fail(err,errc::invalid_graph,id,"invalid owner lexical rank");
    else if (!sets.singleton(m.sample_ranks[size_t(sample)],value.leaves,err)) return false;
  }
  buffer<leaf_set_handle> children{query,true}; leaf_set_workspace workspace{query};
  if (max_children > __SIZE_MAX__ || !children.resize(size_t(max_children),err) ||
      !workspace.reserve(size_t(max_children),err)) return false;
  for (uint64_t order = g.topological.size(); order-- > 0;) {
    const auto id = g.topological[order]; const auto& n = g.nodes[id];
    if (n.kind == node_kind::leaf) continue;
    for (uint64_t k = 0; k < n.outgoing_count; ++k) {
      const auto& child = nodes[size_t(g.edges[g.outgoing[n.outgoing_begin+k]].child)];
      children[size_t(k)] = child.leaves; nodes[size_t(id)].unknown = nodes[size_t(id)].unknown || child.unknown;
    }
    bool overlap{};
    if (!sets.unite_many(children.data(),size_t(n.outgoing_count),workspace,nodes[size_t(id)].leaves,overlap,err)) return false;
    if (overlap) return fail(err,errc::invalid_graph,id,"partition TREE child clades overlap");
  }
  report.query_branches = sets.stored_nodes();
  buffer<uint64_t> memo{query,true}, partition{query,true};
  if (sets.stored_nodes() > __SIZE_MAX__ || !memo.resize(size_t(sets.stored_nodes()),err) ||
      !partition.resize(size_t(max_children),err)) return false;
  report.memo_bytes = memo.capacity()*sizeof(uint64_t);
  leaf_set_lookup_metrics lookup{};
  struct lookup_account {
    merge_partition_novelty_report& r; const leaf_set_lookup_metrics& l;
    ~lookup_account() { r.lookup_roots=l.roots; r.lookup_branches=l.branches; r.lookup_memo_hits=l.memo_hits;
      r.lookup_index_probes=l.index_probes; r.lookup_missing_branches=l.missing_branches; }
  } lookup_observed{report,lookup};
  for (uint64_t id = 0; id < g.nodes.size(); ++id) {
    const auto& n = g.nodes[id]; if (n.kind != node_kind::inner) continue;
    ++report.inner_nodes; bool exists = !nodes[size_t(id)].unknown;
    if (exists) {
      for (uint64_t k = 0; k < n.outgoing_count; ++k)
        children[size_t(k)] = nodes[size_t(g.edges[g.outgoing[n.outgoing_begin+k]].child)].leaves;
      if(n.outgoing_count>1)
        ogi::heap_sort_in_place(children.begin(),children.begin()+size_t(n.outgoing_count),[&](leaf_set_handle a,leaf_set_handle b) { return sets.compare(a,b)<0; });
      for (uint64_t k = 0; k < n.outgoing_count && exists; ++k) {
        leaf_set_handle found{}; bool present{};
        if (!m.leaf_storage.find_existing(sets,children[size_t(k)],memo.data(),memo.size(),found,present,lookup,err)) return false;
        if (!present) { exists = false; break; }
        const auto wrapper = m.leaf_index.find(m.hashed(mix(0x13de8c57ULL,found.id)),
          [&](uint64_t candidate) { return m.leaf_sets[candidate].id == found.id; });
        if (wrapper == none) exists = false; else partition[size_t(k)] = wrapper;
      }
      if (exists) {
        auto hash = mix(0xcbf29ce484222325ULL,n.outgoing_count);
        for (uint64_t k = 0; k < n.outgoing_count; ++k) hash = mix(hash,partition[size_t(k)]);
        const auto found = m.partition_index.find(m.hashed(hash),[&](uint64_t candidate) {
          return m.sequence_equal(m.partitions,candidate,partition.data(),size_t(n.outgoing_count));
        });
        exists = found != none && found < view.partition_prefix;
      }
    }
    if (exists) ++report.existing_partitions; else ++report.novel_partitions;
  }
  report.complete = true; return true;
}
bool merge_dag::count_novel_prepared_partitions(const merge_partition_view& requested,
    const merge_preparation& prepared, memory_budget& query,
    merge_prepared_partition_novelty_report& report, error& err) const noexcept {
  const auto view = requested;
  if (!usable() || view.owner != this || view.partition_prefix > impl_->partitions.size() || impl_->universe == none)
    return fail(err,errc::invalid_graph,0,"invalid partition novelty owner/view");
  if (!prepared.ready_ || !prepared.source_ || !prepared.memory_)
    return fail(err,errc::invalid_graph,0,"partition novelty requires a ready preparation");
  if (!prepared.structure_)
    return fail(err,errc::unsupported,0,"partition novelty requires a structural preparation");
  if (&query == memory_ || &query == prepared.memory_ || &query == prepared.source_->memory ||
      &query == prepared.projected_owner().memory_)
    return fail(err,errc::invalid_graph,0,"prepared partition novelty needs a distinct private QUERY budget");
  report = {}; err = {}; report.partition_prefix = view.partition_prefix;
  struct account {
    merge_prepared_partition_novelty_report& report; const memory_budget& query; error& err;
    uint64_t start{clock_ns()};
    ~account() {
      report.total_ns = clock_ns()-start; report.query_current_bytes = query.current();
      report.query_peak_bytes = query.peak();
      if (!report.complete) { report.problem = err.code; report.problem_offset = err.offset; }
    }
  } observed{report,query,err};
  report.attempted = true;
  const auto& m = *impl_; const auto& s = *prepared.structure_;
  const auto& g = *prepared.source_; const auto* selected = prepared.selected_;
  report.source_nodes = g.nodes.size(); report.names = s.names.size();
  report.prepared_nodes = selected ? uint64_t(selected->order.size()) : g.topological.size();
  report.source_branches = s.sets.stored_nodes();
  return [&]() noexcept {
    buffer<uint64_t> ranks{query,true}, unique{query,true}, partition{query,true};
    buffer<uint8_t> unknown{query,true}; buffer<leaf_set_handle> mapped{query,true};
    hash_index labels{query}; labels.memory = &query;
    struct payload_account {
      merge_prepared_partition_novelty_report& report;
      const buffer<uint64_t>& ranks; const buffer<uint64_t>& unique; const buffer<uint64_t>& partition;
      const buffer<uint8_t>& unknown; const buffer<leaf_set_handle>& mapped; const hash_index& labels;
      ~payload_account() {
        report.rank_map_bytes = ranks.capacity()*sizeof(uint64_t);
        // Each term is a live QUERY allocation, bounded by its charged bytes.
        report.payload_bytes = report.rank_map_bytes + unique.capacity()*sizeof(uint64_t) +
          partition.capacity()*sizeof(uint64_t) + unknown.capacity() +
          mapped.capacity()*sizeof(leaf_set_handle) + labels.slots.capacity()*sizeof(hash_index::slot);
      }
    } payload{report,ranks,unique,partition,unknown,mapped,labels};
    if (g.nodes.size() > __SIZE_MAX__)
      return fail(err,errc::overflow,0,"prepared partition novelty node range overflows");
    if (!ranks.resize(s.names.size(),err) || !unknown.resize(size_t(g.nodes.size()),err)) return false;
    for (auto& flag : unknown) flag = 0;
    // Binary names establish a monotone local->global rank map. Unknown
    // identities stay explicit sentinels; neither owner text nor ranks change.
    for (uint64_t rank = 0; rank < s.ordered.size(); ++rank) {
      const auto& name = s.names[size_t(s.ordered[size_t(rank)])];
      uint64_t hash = 14695981039346656037ULL;
      for (uint64_t k = 0; k < name.text.size; ++k) hash = (hash ^ s.byte(name,k))*1099511628211ULL;
      const auto sample = m.text_index.find(m.hashed(hash),[&](uint64_t candidate) {
        const auto& known = m.texts[candidate]; if (known.count != name.text.size) return false;
        for (uint64_t k = 0; k < name.text.size; ++k) if (m.bytes[known.begin+k] != s.byte(name,k)) return false;
        return true;
      });
      if (sample == none) { ranks[size_t(rank)] = none; ++report.unknown_names; }
      else {
        if (sample >= m.sample_ranks.size()) return fail(err,errc::invalid_graph,rank,"invalid owner lexical rank");
        ranks[size_t(rank)] = m.sample_ranks[size_t(sample)];
      }
    }
    const auto node_id = [&](uint64_t order) noexcept {
      return selected ? selected->order[size_t(order)] : g.topological[order];
    };
    uint64_t max_clades{};
    for (uint64_t order = report.prepared_nodes; order-- > 0;) {
      const auto id = node_id(order); const auto& n = g.nodes[id]; const auto& label = s.labels[size_t(id)];
      if (n.kind == node_kind::leaf) {
        unknown[size_t(id)] = ranks[size_t(s.names[size_t(label.name)].rank)] == none;
      } else {
        for (uint64_t k = 0; k < n.outgoing_count; ++k)
          unknown[size_t(id)] = unknown[size_t(id)] || unknown[size_t(g.edges[g.outgoing[n.outgoing_begin+k]].child)];
      }
      if (n.kind != node_kind::inner) continue;
      ++report.physical_inner_nodes;
      if (label.count > max_clades) max_clades = label.count;
    }
    if (report.physical_inner_nodes > __SIZE_MAX__ || max_clades > __SIZE_MAX__)
      return fail(err,errc::overflow,0,"prepared partition novelty workspace overflows");
    if (!unique.reserve(size_t(report.physical_inner_nodes),err) ||
        !partition.resize(size_t(max_clades),err) || !mapped.resize(s.partitions.size(),err)) return false;
    for (uint64_t order = 0; order < report.prepared_nodes; ++order) {
      const auto id = node_id(order); if (g.nodes[id].kind != node_kind::inner) continue;
      const auto& label = s.labels[size_t(id)];
      const auto& projected = prepared.projected_genomes();
      auto hash = mix(projected.fingerprint(prepared.projected_node(id)),label.count);
      for (uint64_t k = 0; k < label.count; ++k) hash = mix(hash,s.partitions[size_t(label.begin+k)].id);
      const auto duplicate = labels.find(m.hashed(hash),[&](uint64_t previous) {
        const auto& other = s.labels[size_t(previous)];
        if (label.count != other.count || !projected.exact_equal(
              prepared.projected_node(id),prepared.projected_node(previous))) return false;
        for (uint64_t k = 0; k < label.count; ++k) {
          const auto a = s.partitions[size_t(label.begin+k)], b = s.partitions[size_t(other.begin+k)];
          if (a.id != b.id || a.count != b.count) return false;
        }
        return true;
      });
      if (duplicate != none) { ++report.duplicate_inner_labels; continue; }
      if (!unique.push(id,err) || !labels.insert(m.hashed(hash),id,err)) return false;
      ++report.unique_inner_labels;
    }
    storage_pool pool{}; leaf_set_store sets{};
    if (!pool.initialize(query,m.options.storage,err) || !sets.initialize(query,pool,err,m.options.force_hash_collisions)) return false;
    merge_detail::leaf_set_transfer transfer;
    leaf_set_lookup_metrics lookup{};
    struct work_account {
      merge_prepared_partition_novelty_report& r; const merge_detail::leaf_set_transfer& transfer;
      const leaf_set_store& sets; const leaf_set_lookup_metrics& lookup;
      ~work_account() {
        r.transfer_map_bytes=transfer.map_bytes(); r.transfer_roots=transfer.roots;
        r.transfer_branches=transfer.branches; r.transfer_memo_hits=transfer.memo_hits;
        r.transfer_union_calls=transfer.union_calls; r.transfer_union_visits=transfer.union_visits;
        r.query_branches=sets.stored_nodes(); r.lookup_roots=lookup.roots; r.lookup_branches=lookup.branches;
        r.lookup_memo_hits=lookup.memo_hits; r.lookup_index_probes=lookup.index_probes;
        r.lookup_missing_branches=lookup.missing_branches;
      }
    } work{report,transfer,sets,lookup};
    if (!transfer.prepare_known_ranks(s.sets,sets,ranks.data(),ranks.size(),err)) return false;
    // Complete all private global-rank remapping BEFORE any const lookup: both
    // lookup stores and the memo binding then remain frozen until return.
    for (const auto id : unique) {
      if (unknown[size_t(id)]) continue;
      const auto& label = s.labels[size_t(id)];
      for (uint64_t k = 0; k < label.count; ++k)
        if (!transfer.import(s.partitions[size_t(label.begin+k)],mapped[size_t(label.begin+k)],err)) return false;
    }
    buffer<uint64_t> memo{query,true};
    if (sets.stored_nodes() > __SIZE_MAX__)
      return fail(err,errc::overflow,0,"prepared partition novelty memo range overflows");
    if (!memo.resize(size_t(sets.stored_nodes()),err)) return false;
    report.lookup_memo_bytes = memo.capacity()*sizeof(uint64_t);
    for (const auto id : unique) {
      const auto& label = s.labels[size_t(id)]; bool exists = !unknown[size_t(id)];
      // A monotone injective binding preserves the prepared sorted partition.
      for (uint64_t k = 0; k < label.count && exists; ++k) {
        leaf_set_handle found{}; bool present{};
        if (!m.leaf_storage.find_existing(sets,mapped[size_t(label.begin+k)],memo.data(),memo.size(),found,present,lookup,err)) return false;
        if (!present) { exists = false; break; }
        const auto wrapper = m.leaf_index.find(m.hashed(mix(0x13de8c57ULL,found.id)),
          [&](uint64_t candidate) { return m.leaf_sets[candidate].id == found.id; });
        if (wrapper == none) exists = false; else partition[size_t(k)] = wrapper;
      }
      if (exists) {
        auto hash = mix(0xcbf29ce484222325ULL,label.count);
        for (uint64_t k = 0; k < label.count; ++k) hash = mix(hash,partition[size_t(k)]);
        const auto found = m.partition_index.find(m.hashed(hash),[&](uint64_t candidate) {
          return m.sequence_equal(m.partitions,candidate,partition.data(),size_t(label.count));
        });
        exists = found != none && found < view.partition_prefix;
      }
      if (exists) ++report.existing_labels; else ++report.novel_labels;
    }
    report.complete = true; return true;
  }();
}
retained_subdag_state merge_dag::retained_subdag_status() const noexcept {
  if (!impl_) return {};
  const auto& m = *impl_;
  const auto count = m.retained_roots.size();
  return {count, m.retained_matched, count ? m.retained_reconciled_prefix : m.nodes.size(),
    count && (count != m.retained_reconciled_intents || m.nodes.size() != m.retained_reconciled_prefix)};
}
uint64_t merge_dag::node_count() const noexcept { return impl_ ? impl_->nodes.size() : 0; }
uint64_t merge_dag::edge_count() const noexcept { return impl_ ? impl_->edges.size() : 0; }
const merge_node& merge_dag::node_at(uint64_t id) const noexcept { return impl_->nodes[id]; }
const merge_edge& merge_dag::edge_at(uint64_t id) const noexcept { return impl_->edges[id]; }

bool merge_dag::add(const graph& g, error& err) noexcept {
  add_account account{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_;
  // Publish successful additions only; a failure retains destructible private
  // allocations but disables use rather than pretending to roll them back.
  if (!m.begin_mutation(err)) return false;
  auto start = clock_ns();
  add_timer setup{metrics.add_setup_ns};
  if (!g.finalized || !g.nodes.size() || g.root >= g.nodes.size() || !g.reference_sequence.size)
    return fail(err, errc::invalid_graph, 0, "merge requires a finalized complete graph");
  if (g.nodes[g.root].genome.id || g.nodes[g.root].genome.count) {
    // Mutation projection historically ignores stale/invalid source caches.
    // Recognize a real fixed-boundary UA only when its nonempty handle is
    // valid in this store; the allocation-free probe neither imports state
    // nor publishes its diagnostic error for an ignored invalid cache.
    genome_difference_cursor probe{}; error ignored{};
    if (g.genome_storage.begin_difference(g.nodes[g.root].genome, g.nodes[g.root].genome, probe, ignored))
      return fail(err, errc::unsupported, g.root, "ordinary merge input requires a reference UA; use anchored ingestion for fixed boundaries");
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) if (!finite_weight(g.edges[i].weight))
    return fail(err, errc::invalid_graph, i, "merge requires finite edge weights");
  if (metrics.graphs_added) {
    if (m.reference.size() != g.reference_sequence.size)
      return fail(err, errc::invalid_graph, 0, "merge reference sequences differ");
    for (size_t i = 0; i < m.reference.size(); ++i)
      if (m.reference[i] != g.strings[g.reference_sequence.offset + i])
        return fail(err, errc::invalid_graph, i, "merge reference sequences differ");
  } else {
    if (g.reference_sequence.size > __SIZE_MAX__ || !m.reference.resize(size_t(g.reference_sequence.size), err)) return false;
    if (!m.reference.empty()) {
      const auto input = ogi::range{g.strings.iter_at(g.reference_sequence.offset),
        g.strings.iter_at(g.reference_sequence.offset + m.reference.size())};
      ogi::copy(input, m.reference.begin());
    }
    m.memory.note_copy(m.reference.size());
  }
  buffer<local_node> local{m.memory, true};
  buffer<uint8_t> name{m.memory, true};
  buffer<uint64_t> generated{m.memory, true}, clades{m.memory, true};
  buffer<leaf_set_handle> operands{m.memory, true};
  leaf_set_workspace workspace{m.memory};
  if (g.nodes.size() > __SIZE_MAX__ || !local.resize(size_t(g.nodes.size()), err)) return false;
  // Finalized adjacency is sorted into contiguous clades. Plan distinct clades,
  // not outgoing edges: arbitrarily many alternatives still need one operand.
  uint64_t max_operands{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (!n.outgoing_count) continue;
    uint64_t distinct{};
    if (!checked_add(g.edges[g.outgoing[n.outgoing_begin + n.outgoing_count - 1]].clade, 1, distinct))
      return fail(err, errc::overflow, i, "merge leaf-set operand count overflow");
    if (distinct > max_operands) max_operands = distinct;
  }
  if (max_operands > __SIZE_MAX__) return fail(err, errc::overflow, 0, "merge leaf-set workspace overflow");
  if (!clades.reserve(size_t(max_operands), err) || !operands.reserve(size_t(max_operands), err) ||
      (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  setup.finish();
  add_timer projection{metrics.add_projection_ns};
  // Build directly from the source projection, sharing inherited state. This
  // avoids visiting/copying every ancestor entry merely to change one site.
  for (uint64_t order = 0; order < g.topological.size(); ++order) {
    auto id = g.topological[order];
    if (id == g.root) { local[size_t(id)].canonical = 0; continue; }
    const auto& n = g.nodes[id];
    if (!n.incoming_count) return fail(err, errc::invalid_graph, id, "merge input has an unattached non-UA node");
    const auto& e = g.edges[g.incoming[n.incoming_begin]];
    auto parent = e.parent == g.root ? genome_handle{} : m.genomes[local[size_t(e.parent)].genome].value;
    genome_handle owned{};
    if (!m.apply_source_edge(g, e, parent, owned, metrics.add_projection_work, err)) return false;
    accumulate(metrics.add_genome_intern_attempts);
    if (!m.intern_genome(owned, local[size_t(id)].genome, err)) return false;
  }
  projection.finish();
  add_timer alternatives{metrics.add_alternative_ns};
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    accumulate(metrics.add_alternative_scanned_edges);
    const auto& e = g.edges[i]; const auto& child = g.nodes[e.child];
    if (g.incoming[child.incoming_begin] == i) continue; // Constructed above.
    auto parent = e.parent == g.root ? genome_handle{} : m.genomes[local[size_t(e.parent)].genome].value;
    genome_handle candidate{};
    if (!m.apply_source_edge(g, e, parent, candidate, metrics.add_alternative_work, err)) return false;
    accumulate(metrics.add_alternative_checks);
    if (!m.genome_storage.exact_equal(candidate, m.genomes[local[size_t(e.child)].genome].value))
      return fail(err, errc::invalid_graph, i, "inconsistent genome across merge input incoming edges");
  }
  alternatives.finish();
  if (!m.finish_graph_add(g, local, name, generated, clades, operands, workspace, metrics, start, err)) return false;
  account.succeeded = true;
  return true;
}

bool merge_dag::add_prepared(const merge_preparation& prepared,
                             merge_prepared_add_report& report, error& err) noexcept {
  report = {};
  struct result_account {
    merge_prepared_add_report& out; error& problem; uint64_t start{clock_ns()};
    ~result_account() {
      out.total_ns = clock_ns() - start;
      if (!out.added) { out.problem = problem.code; out.problem_offset = problem.offset; }
    }
  } observed{report, err};
  add_account account{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false; report.attempted = true;
  if (!prepared.usable() || !prepared.source_ || prepared.kind_ != merge_preparation_kind::complete ||
      prepared.memory_ == &m.memory || prepared.source_->memory == &m.memory)
    return fail(err, errc::invalid_graph, 0, "merge import requires a usable independent preparation and frozen source");
  const auto& g = *prepared.source_;
  report.source_nodes = g.nodes.size(); report.source_edges = g.edges.size();
  report.structural = prepared.structure_ != nullptr;
  const auto start = clock_ns(); add_timer setup{metrics.add_setup_ns};
  if (metrics.graphs_added) {
    if (m.reference.size() != g.reference_sequence.size)
      return fail(err, errc::invalid_graph, 0, "merge reference sequences differ");
    for (size_t i = 0; i < m.reference.size(); ++i)
      if (m.reference[i] != g.strings[g.reference_sequence.offset + i])
        return fail(err, errc::invalid_graph, i, "merge reference sequences differ");
  } else {
    if (g.reference_sequence.size > __SIZE_MAX__ || !m.reference.resize(size_t(g.reference_sequence.size), err)) return false;
    if (!m.reference.empty()) {
      const auto input = ogi::range{g.strings.iter_at(g.reference_sequence.offset),
        g.strings.iter_at(g.reference_sequence.offset + m.reference.size())};
      ogi::copy(input, m.reference.begin());
    }
    m.memory.note_copy(m.reference.size());
  }
  buffer<local_node> local{m.memory, true}; buffer<uint8_t> name{m.memory, true};
  buffer<uint64_t> generated{m.memory, true}, clades{m.memory, true};
  buffer<leaf_set_handle> operands{m.memory, true}; leaf_set_workspace workspace{m.memory};
  if (!local.resize(size_t(g.nodes.size()), err)) return false;
  uint64_t max_operands{};
  for (uint64_t i = 0; !prepared.structure_ && i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i]; if (!n.outgoing_count) continue;
    uint64_t distinct{};
    if (!checked_add(g.edges[g.outgoing[n.outgoing_begin + n.outgoing_count - 1]].clade, 1, distinct))
      return fail(err, errc::overflow, i, "merge leaf-set operand count overflow");
    if (distinct > max_operands) max_operands = distinct;
  }
  if (max_operands > __SIZE_MAX__) return fail(err, errc::overflow, 0, "merge leaf-set workspace overflow");
  if (!clades.reserve(size_t(max_operands), err) || !operands.reserve(size_t(max_operands), err) ||
      (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  setup.finish();
  if (!m.import_prepared_genomes(prepared, local, report.transfer_roots,
        report.transfer_map_bytes, report.transfer_ns, err, &metrics)) return false;
  if (prepared.structure_) {
    if (!m.finish_structural_add(*prepared.structure_, local, metrics, report, start, err)) return false;
  } else if (!m.finish_graph_add(g, local, name, generated, clades, operands, workspace, metrics, start, err)) return false;
  account.succeeded = report.added = true;
  return true;
}

bool merge_dag::add(const working_tree& tree, error& err) noexcept {
  add_account account{metrics}; working_account working{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  const auto start = clock_ns(); add_timer setup{metrics.add_setup_ns};
  const auto* source = tree.source();
  if (!source || !source->finalized || !source->nodes.size() ||
      source->root >= source->nodes.size() || !source->reference_sequence.size ||
      source->reference_sequence.offset > source->strings.size() ||
      source->reference_sequence.size > source->strings.size() - source->reference_sequence.offset)
    return fail(err, errc::invalid_graph, 0, "merge requires a usable complete working tree and frozen source");
  const auto& base = *source;
  {
    add_timer validation{metrics.working_validation_ns};
    if (!tree.validate(err)) return false;
  }
  const auto root = tree.root();
  if (tree.node_at(root).genome.id || tree.node_at(root).genome.count)
    return fail(err, errc::unsupported, root, "ordinary working merge requires a reference UA");
  if (metrics.graphs_added) {
    if (m.reference.size() != base.reference_sequence.size)
      return fail(err, errc::invalid_graph, 0, "merge reference sequences differ");
    for (size_t i = 0; i < m.reference.size(); ++i)
      if (m.reference[i] != base.strings[base.reference_sequence.offset + i])
        return fail(err, errc::invalid_graph, i, "merge reference sequences differ");
  } else {
    if (base.reference_sequence.size > __SIZE_MAX__ ||
        !m.reference.resize(size_t(base.reference_sequence.size), err)) return false;
    if (!m.reference.empty()) {
      const auto input = ogi::range{base.strings.iter_at(base.reference_sequence.offset),
        base.strings.iter_at(base.reference_sequence.offset + m.reference.size())};
      ogi::copy(input, m.reference.begin());
    }
    m.memory.note_copy(m.reference.size());
  }
  buffer<local_node> local{m.memory, true}; buffer<uint64_t> order{m.memory, true};
  buffer<uint8_t> name{m.memory, true}; buffer<uint64_t> clades{m.memory, true};
  buffer<leaf_set_handle> operands{m.memory, true}; leaf_set_workspace workspace{m.memory};
  if (tree.node_slots() > __SIZE_MAX__ || !local.resize(size_t(tree.node_slots()), err) ||
      !order.reserve(size_t(tree.node_slots()), err)) return false;
  uint64_t max_operands{}, active_nodes{}, active_edges{};
  for (uint64_t id = 0; id < tree.node_slots(); ++id) {
    accumulate(metrics.working_node_slot_scans);
    const auto& n = tree.node_at(id);
    if (!n.active) continue;
    ++active_nodes;
    if (n.child_count > max_operands) max_operands = n.child_count;
  }
  for (uint64_t id = 0; id < tree.edge_slots(); ++id) {
    accumulate(metrics.working_edge_slot_scans);
    const auto& e = tree.edge_at(id);
    if (!e.active) continue;
    ++active_edges;
    if (!finite_weight(e.weight)) return fail(err, errc::invalid_graph, id, "merge requires finite edge weights");
  }
  if (max_operands > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "working merge leaf-set workspace overflow");
  if (!clades.reserve(size_t(max_operands), err) || !operands.reserve(size_t(max_operands), err) ||
      (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  // This BFS is exactly snapshot finalization's topological array: each
  // linked child receives a distinct increasing clade in snapshot emission.
  if (!order.push(root, err)) return false;
  for (size_t head = 0; head < order.size(); ++head) {
    const auto& n = tree.node_at(order[head]);
    for (auto edge = n.first_child; edge != spr_no_id; edge = tree.edge_at(edge).next)
      if (!order.push(tree.edge_at(edge).child, err)) return false;
  }
  if (order.size() != active_nodes || active_nodes != active_edges + 1)
    return fail(err, errc::invalid_graph, 0, "working merge live counts disagree");
  setup.finish();
  add_timer projection{metrics.add_projection_ns};
  for (size_t i = 0; i < order.size(); ++i) {
    const auto id = order[i]; const auto& n = tree.node_at(id);
    if (id == root) { local[size_t(id)].canonical = 0; continue; }
    const auto& e = tree.edge_at(n.parent_edge);
    const auto parent = e.parent == root ? genome_handle{} : m.genomes[local[size_t(e.parent)].genome].value;
    genome_handle owned{};
    if (!m.apply_working_edge(base.genome_storage, tree.node_at(e.parent).genome, n.genome,
                              parent, owned, metrics.add_projection_work, metrics.working_projection_work, err)) return false;
    accumulate(metrics.add_genome_intern_attempts);
    if (!m.intern_genome(owned, local[size_t(id)].genome, err)) return false;
  }
  projection.finish();
  // A working tree has one parent per non-UA node; there is no alternative
  // edge projection pass, unlike a complete DAG's ordinary graph ingestion.
  add_timer sample_names{metrics.add_samples_ns};
  for (uint64_t id = 0; id < tree.node_slots(); ++id) {
    const auto& n = tree.node_at(id);
    if (!n.active || n.kind != node_kind::leaf) continue;
    accumulate(metrics.add_samples);
    if (n.source_node == spr_no_id || n.source_node >= base.nodes.size())
      return fail(err, errc::invalid_graph, id, "working merge leaf has no frozen sample payload");
    const auto& payload = base.nodes[n.source_node];
    const auto text = payload.compat_sample_present ? payload.compat_sample :
      payload.sample_count ? base.samples[payload.samples_begin] : text_ref{};
    if (!text.size || text.offset > base.strings.size() || text.size > base.strings.size() - text.offset)
      return fail(err, errc::invalid_graph, id, "working merge requires nonempty explicit sample names");
    if (text.size > __SIZE_MAX__ || !name.resize(size_t(text.size), err)) return false;
    const auto input = ogi::range{base.strings.iter_at(text.offset), base.strings.iter_at(text.offset + text.size)};
    ogi::copy(input, name.begin());
    auto& value = local[size_t(id)];
    if (!m.intern_text(name.data(), name.size(), value.sample, err) ||
        !m.register_sample(value.sample, value.genome, value.canonical, err)) return false;
  }
  sample_names.finish();
  add_timer ranks{metrics.add_ranks_ns};
  if (m.universe == none) accumulate(metrics.add_rank_builds); else accumulate(metrics.add_rank_reuses);
  if (!m.rank_samples(metrics, err)) return false;
  ranks.finish();
  add_timer canonical{metrics.add_canonical_ns};
  for (size_t i = order.size(); i-- > 0;) {
    const auto id = order[i]; const auto& n = tree.node_at(id); auto& value = local[size_t(id)];
    accumulate(metrics.add_canonical_nodes);
    if (n.kind != node_kind::leaf) {
      clades.clear(); operands.clear();
      for (auto edge = n.first_child; edge != spr_no_id; edge = tree.edge_at(edge).next) {
        accumulate(metrics.add_clade_edges);
        const auto child_leaves = local[size_t(tree.edge_at(edge).child)].leaves;
        if (!clades.push(child_leaves, err) || !operands.push(m.leaf_sets[child_leaves], err)) return false;
      }
    }
    if (!m.canonical_node(value, n.kind, id == root, clades, operands, workspace, metrics, id, err)) return false;
  }
  canonical.finish();
  add_timer edge_interning{metrics.add_edges_ns};
  const auto root_leaves = local[size_t(root)].leaves;
  if (m.universe != none && m.universe != root_leaves)
    return fail(err, errc::unsupported, root, "complete-DAG merge requires the same sample identity universe; fragment grafting is not implemented");
  m.universe = root_leaves;
  // Snapshot emits parents by increasing active stable ID, not BFS and not
  // global edge-slot order. First-stored equal-weight zero signs depend on it.
  for (uint64_t id = 0; id < tree.node_slots(); ++id) if (tree.node_at(id).active) {
    for (auto edge = tree.node_at(id).first_child; edge != spr_no_id; edge = tree.edge_at(edge).next) {
      const auto& e = tree.edge_at(edge); bool duplicate{};
      accumulate(metrics.add_edge_intern_attempts);
      if (!m.intern_edge(local[size_t(e.parent)].canonical, local[size_t(e.child)].canonical,
                         e.weight, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_edges;
    }
  }
  edge_interning.finish();
  add_timer cycles{metrics.add_cycle_ns};
  accumulate(metrics.add_cycle_checks);
  if (!m.acyclic(err)) return false;
  cycles.finish();
  add_timer statistics{metrics.add_statistics_ns};
  if (!m.publish_statistics(metrics, active_nodes, active_edges, err)) return false;
  metrics.add_ns += clock_ns() - start; m.okay = true;
  statistics.finish(); account.succeeded = true; working.succeeded = true;
  return true;
}

bool merge_dag::bind_source(const anchored_source& source, error& err) noexcept {
  add_timer binding{metrics.anchored_bind_ns};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "anchored binding requires a usable merge owner");
  auto& m = *impl_;
  // Mapping may allocate before the initial add. Reserve revision capacity
  // first; add itself advances once, and pre-add failures advance when poisoned.
  if (!m.check_mutation_revision(err)) return false;
  const auto* g = source.source();
  if (m.bound_source || metrics.graphs_added || !g || !g->finalized) {
    if (!m.begin_mutation(err)) return false;
    return fail(err, errc::invalid_graph, 0, "anchored binding requires one initialized source and an empty merge owner");
  }
  if (g->root >= g->nodes.size() || g->nodes[g->root].genome.count) {
    if (!m.begin_mutation(err)) return false;
    return fail(err, errc::unsupported, 0, "anchored complete source requires an ordinary reference UA");
  }
  {
    add_timer mapping{metrics.anchored_mapping_ns};
    if (g->nodes.size() > __SIZE_MAX__ || g->edges.size() > __SIZE_MAX__) {
      if (!m.begin_mutation(err)) return false;
      return fail(err, errc::overflow, 0, "anchored source map size overflow");
    }
    if (!m.source_nodes.resize(size_t(g->nodes.size()), err) ||
        !m.source_edges.resize(size_t(g->edges.size()), err)) {
      if (!m.begin_mutation(err)) return false;
      return false;
    }
    metrics.anchored_map_bytes = (m.source_nodes.capacity() + m.source_edges.capacity()) * sizeof(uint64_t);
  }
  m.bound_source = &source;
  m.capturing_source = true;
  const auto added = add(*g, err);
  m.capturing_source = false;
  return added;
}

bool merge_dag::prepare_anchor(uint64_t source_node, anchor_handle& result, error& err) const noexcept {
  if (!usable() || !impl_->bound_source || impl_->capturing_source)
    return fail(err, errc::invalid_graph, source_node, "anchor preparation requires a bound usable merge owner");
  anchor_handle prepared{};
  if (!impl_->bound_source->prepare_anchor(source_node, prepared, err)) return false;
  prepared.merge_owner_ = impl_;
  result = prepared;
  return true;
}

bool merge_dag::add_anchored(const anchor_handle& anchor, const graph& g, error& err) noexcept {
  anchored_account account{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_;
  if (!m.begin_mutation(err)) return false;
  add_timer setup{metrics.anchored_setup_ns};
  if (!m.bound_source || m.capturing_source || anchor.merge_owner_ != impl_ ||
      anchor.source_ != m.bound_source || anchor.generation_ != m.bound_source->generation())
    return fail(err, errc::invalid_graph, 0, "anchored input has a foreign owner or source generation");
  if (!m.bound_source->validate_anchor(anchor, err)) return false;
  const auto& source = *m.bound_source->source();
  if (m.source_nodes.size() != source.nodes.size() || m.source_edges.size() != source.edges.size())
    return fail(err, errc::invalid_graph, 0, "anchored source mapping changed");
  if (!g.finalized || g.root != 0 || g.nodes.size() < 2 || g.edges.size() != g.nodes.size() - 1 ||
      g.nodes.size() > __SIZE_MAX__ || g.edges.size() > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "anchored input requires a compact finalized replacement tree with UA node0");
  const auto parent = m.source_nodes[size_t(anchor.source_parent_)];
  const auto original = m.source_nodes[size_t(anchor.source_node_)];
  const auto boundary = parent ? m.genomes[m.nodes[parent].genome].value : genome_handle{};
  const auto leaf_sets_before = m.leaf_sets.size();
  buffer<local_node> local{m.memory, true};
  buffer<uint8_t> name{m.memory, true};
  buffer<uint64_t> clades{m.memory, true};
  buffer<leaf_set_handle> operands{m.memory, true};
  leaf_set_workspace workspace{m.memory};
  if (!local.resize(size_t(g.nodes.size()), err)) return false;
  setup.finish();
  {
    add_timer validation{metrics.anchored_validation_ns};
    // A finalized bit is not proof of topology, transition or boundary
    // semantics. This exact validation has only fragment-sized workspace.
    auto options = m.options;
    options.root_boundary = m.bound_source->boundary(anchor);
    validation_metrics checked{};
    if (!validate_semantics(g, options, err, &checked)) return false;
    if (!checked.tree_fast_path || g.nodes[0].outgoing_count != 1)
      return fail(err, errc::unsupported, 0, "anchored replacement requires one boundary attachment and no alternatives");
    if (g.reference_sequence.size != m.reference.size())
      return fail(err, errc::invalid_graph, 0, "anchored reference sequences differ");
    for (size_t i = 0; i < m.reference.size(); ++i)
      if (g.strings[g.reference_sequence.offset + i] != m.reference[i])
        return fail(err, errc::invalid_graph, i, "anchored reference sequences differ");
    int compared{};
    if (!m.genome_storage.compare(boundary, g.genome_storage, g.nodes[0].genome, compared, err)) return false;
    if (compared) return fail(err, errc::invalid_graph, 0, "anchored boundary parent genome changed");
    uint64_t max_operands{};
    for (uint64_t i = 1; i < g.nodes.size(); ++i) {
      const auto count = g.nodes[i].outgoing_count;
      if (count == 1) return fail(err, errc::unsupported, i, "anchored replacement has a unary real inner node");
      if (count > max_operands) max_operands = count;
    }
    for (uint64_t i = 0; i < g.edges.size(); ++i)
      if (!finite_weight(g.edges[i].weight))
        return fail(err, errc::invalid_graph, i, "anchored replacement requires finite edge weights");
    if (max_operands > __SIZE_MAX__ || !clades.reserve(size_t(max_operands), err) ||
        !operands.reserve(size_t(max_operands), err) ||
        (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  }
  {
    add_timer ingestion{metrics.anchored_local_ns};
    local[0].canonical = parent;
    for (uint64_t order = 1; order < g.topological.size(); ++order) {
      const auto id = g.topological[order]; const auto& n = g.nodes[id];
      const auto& e = g.edges[g.incoming[n.incoming_begin]];
      const auto seed = e.parent ? m.genomes[local[size_t(e.parent)].genome].value : boundary;
      genome_handle owned{};
      accumulate(metrics.anchored_local_nodes);
      if (!m.apply_source_edge(g, e, seed, owned, metrics.anchored_projection_work, err) ||
          !m.intern_genome(owned, local[size_t(id)].genome, err)) return false;
      if (n.kind != node_kind::leaf) continue;
      const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (!text.size || text.size > __SIZE_MAX__)
        return fail(err, errc::invalid_graph, id, "anchored leaves require explicit source sample identities");
      name.clear();
      if (!name.resize(size_t(text.size), err)) return false;
      uint64_t hash = 14695981039346656037ULL;
      for (size_t j = 0; j < name.size(); ++j) {
        name[j] = g.strings[text.offset + j]; hash = (hash ^ name[j]) * 1099511628211ULL;
      }
      auto& value = local[size_t(id)];
      value.sample = m.text_index.find(m.hashed(hash), [&](uint64_t candidate) {
        return m.text_equal(candidate, name.data(), name.size());
      });
      if (value.sample == none)
        return fail(err, errc::invalid_graph, id, "anchored replacement introduces a sample identity");
      const auto sample_hash = m.hashed(mix(0x6437caabULL, value.sample));
      const auto record = m.sample_index.find(sample_hash, [&](uint64_t candidate) {
        return m.samples[candidate].sample == value.sample;
      });
      if (record == none || m.samples[record].genome != value.genome || m.samples[record].canonical == none)
        return fail(err, errc::invalid_graph, id, "anchored sample identity has a changed genome");
      value.canonical = m.samples[record].canonical;
      value.leaves = m.nodes[value.canonical].leaves;
    }
    for (uint64_t order = g.topological.size(); order-- > 1;) {
      const auto id = g.topological[order]; const auto& n = g.nodes[id]; auto& value = local[size_t(id)];
      if (n.kind == node_kind::leaf) {
        ++m.nodes[value.canonical].source_count; ++metrics.duplicate_nodes;
        continue;
      }
      clades.clear(); operands.clear();
      for (uint64_t k = 0; k < n.outgoing_count; ++k) {
        accumulate(metrics.anchored_clade_edges);
        const auto& e = g.edges[g.outgoing[n.outgoing_begin + k]];
        const auto leaves = local[size_t(e.child)].leaves;
        if (!clades.push(leaves, err) || !operands.push(m.leaf_sets[leaves], err)) return false;
      }
      leaf_set_handle combined{}; bool overlap{};
      if (!m.leaf_storage.unite_many(operands.data(), operands.size(), workspace, combined, overlap, err)) return false;
      if (overlap) return fail(err, errc::invalid_graph, id, "anchored child clades overlap in sample identities");
      uint64_t partition{};
      if (!m.intern_leaf_set(combined, value.leaves, err)) return false;
      ogi::heap_sort_in_place(clades.begin(), clades.end(), [&](uint64_t a, uint64_t b) { return m.compare_leaf_set(a, b) < 0; });
      if (!m.intern_sequence(m.partitions, m.partition_index, clades.data(), clades.size(), partition, err)) return false;
      bool duplicate{};
      const merge_node record{.genome = value.genome, .partition = partition, .sample = none,
                              .leaves = value.leaves, .kind = n.kind, .source_count = 1};
      if (!m.intern_node(record, value.canonical, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_nodes;
    }
    const auto root = g.edges[g.outgoing[g.nodes[0].outgoing_begin]].child;
    if (local[size_t(root)].leaves != m.nodes[original].leaves)
      return fail(err, errc::invalid_graph, root, "anchored replacement does not contain the exact source-clade samples");
    // Every new real-parent edge strictly decreases descendant cardinality.
    // Existing valid canonical edges never increase it, so these edges cannot
    // introduce a cycle. Equal-universe unary histories are outside this API.
    for (uint64_t i = 0; i < g.edges.size(); ++i) {
      const auto& e = g.edges[i];
      const auto p = local[size_t(e.parent)].canonical, c = local[size_t(e.child)].canonical;
      if (p && m.leaf_sets[m.nodes[p].leaves].count <= m.leaf_sets[m.nodes[c].leaves].count)
        return fail(err, errc::unsupported, i, "anchored attachment must strictly decrease the sample set");
      bool duplicate{};
      accumulate(metrics.anchored_local_edges);
      if (!m.intern_edge(p, c, e.weight, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_edges;
    }
  }
  {
    add_timer counts{metrics.anchored_count_ns};
    // This scan is deliberately eager. It preserves public stable references
    // and exact occurrence fields without allocating a whole replacement tree.
    for (uint64_t i = 0; i < source.nodes.size(); ++i) {
      accumulate(metrics.anchored_outside_node_scans);
      const auto rank = m.bound_source->preorder_rank(i);
      if (rank >= anchor.preorder_begin_ && rank < anchor.preorder_end_) continue;
      ++m.nodes[m.source_nodes[size_t(i)]].source_count;
      accumulate(metrics.anchored_outside_nodes);
      if (i != source.root) ++metrics.duplicate_nodes;
    }
    for (uint64_t i = 0; i < source.edges.size(); ++i) {
      accumulate(metrics.anchored_outside_edge_scans);
      const auto rank = m.bound_source->preorder_rank(source.edges[i].child);
      if (rank >= anchor.preorder_begin_ && rank < anchor.preorder_end_) continue;
      ++m.edges[m.source_edges[size_t(i)]].source_count;
      accumulate(metrics.anchored_outside_edges); ++metrics.duplicate_edges;
    }
  }
  {
    add_timer statistics{metrics.anchored_statistics_ns};
    const auto removed = anchor.preorder_end_ - anchor.preorder_begin_;
    uint64_t logical_nodes{}, logical_edges{};
    if (!checked_add(source.nodes.size() - removed, g.nodes.size() - 1, logical_nodes) ||
        !checked_add(source.edges.size() - removed, g.edges.size(), logical_edges))
      return fail(err, errc::overflow, 0, "anchored equivalent-input size overflow");
    ++metrics.graphs_added;
    accumulate(metrics.source_nodes, logical_nodes); accumulate(metrics.source_edges, logical_edges);
    accumulate(metrics.anchored_logical_nodes, logical_nodes); accumulate(metrics.anchored_logical_edges, logical_edges);
    metrics.unique_strings = m.texts.size(); metrics.unique_genomes = m.genomes.size();
    metrics.unique_leaf_sets = m.leaf_sets.size(); metrics.unique_partitions = m.partitions.size();
    metrics.index_bytes = (m.text_index.slots.capacity() + m.leaf_index.slots.capacity() +
      m.partition_index.slots.capacity() + m.genome_index.slots.capacity() + m.sample_index.slots.capacity() +
      m.node_index.slots.capacity() + m.edge_index.slots.capacity()) * sizeof(hash_index::slot) +
      m.genome_storage.index_bytes() + m.leaf_storage.index_bytes() +
      (m.sample_ranks.capacity() + m.source_nodes.capacity() + m.source_edges.capacity()) * sizeof(uint64_t);
    metrics.stored_leaf_set_nodes = m.leaf_storage.stored_nodes();
    metrics.stored_leaf_set_bytes = m.leaf_storage.stored_node_bytes();
    metrics.leaf_set_index_bytes = m.leaf_storage.index_bytes();
    for (uint64_t i = leaf_sets_before; i < m.leaf_sets.size(); ++i) {
      accumulate(metrics.anchored_statistics_leaf_sets);
      if (!checked_add(metrics.logical_leaf_memberships, m.leaf_sets[i].count, metrics.logical_leaf_memberships))
        return fail(err, errc::overflow, i, "logical leaf membership count overflow");
    }
    const auto& work = m.leaf_storage.metrics();
    metrics.leaf_union_calls = work.union_calls; metrics.leaf_union_visits = work.union_node_visits;
    metrics.leaf_multiway_calls = work.multiway_calls; metrics.leaf_multiway_operands = work.multiway_operands;
    metrics.leaf_multiway_node_visits = work.multiway_node_visits; metrics.leaf_multiway_new_branches = work.multiway_new_branches;
    metrics.leaf_multiway_workspace_bytes = work.multiway_workspace_bytes; metrics.leaf_sharing_hits = m.leaf_storage.sharing_hits();
    metrics.leaf_comparison_visits = work.comparison_node_visits; metrics.leaf_comparison_shared_skips = work.comparison_shared_skips;
    metrics.leaf_members_enumerated = work.cursor_members;
    metrics.stored_genome_nodes = m.genome_storage.stored_nodes(); metrics.stored_genome_entries = m.genome_storage.stored_entries();
    metrics.sharing_hits = m.genome_storage.sharing_hits();
    metrics.planned_bytes = m.pool.metrics.planned_bytes; metrics.reserved_bytes = m.pool.metrics.reserved_bytes;
    metrics.metadata_bytes = m.pool.metrics.metadata_bytes; metrics.virtual_bytes = m.pool.metrics.virtual_bytes;
  }
  m.okay = true;
  account.succeeded = true;
  return true;
}

namespace {
struct staged_fragment {
  uint64_t canonical_root{}, source_root{};
  float weight{};
};
} // namespace
bool merge_selection_detail::check_source(const graph& donor, uint64_t source_edge,
    const load_options& options, subdag_selection_report& report, error& err) noexcept {
  report.source_edge = source_edge;
  report.source_nodes = donor.nodes.size(); report.source_edges = donor.edges.size();
  if (!donor.finalized || !donor.memory || donor.root >= donor.nodes.size() ||
      donor.nodes.size() > __SIZE_MAX__ || donor.edges.size() > __SIZE_MAX__)
    return fail(err,errc::invalid_graph,0,"subdag contexts require a finalized ordinary donor");
  if (donor.nodes[donor.root].genome.id || donor.nodes[donor.root].genome.count)
    return fail(err,errc::unsupported,donor.root,"subdag donor requires an ordinary reference UA");
  if (donor.nodes.size() > options.max_nodes || donor.edges.size() > options.max_edges)
    return fail(err,errc::resource_limit,0,"subdag donor exceeds global graph bounds");
  if (source_edge >= donor.edges.size())
    return fail(err,errc::invalid_graph,source_edge,"subdag source edge is outside the donor");
  const auto& edge = donor.edges[source_edge];
  if (edge.parent >= donor.nodes.size() || edge.child >= donor.nodes.size() ||
      edge.parent == donor.root || edge.child == donor.root)
    return fail(err,errc::unsupported,source_edge,"subdag source edge requires a real non-UA parent and child");
  report.source_parent = edge.parent; report.source_root = edge.child; return true;
}
bool merge_selection_detail::select_subdag(const graph& g, uint64_t edge, subdag_selection& selected,
                    subdag_selection_report& report, error& err) noexcept {
  add_timer selection{report.selection_ns};
  struct scratch_observation {
    const subdag_selection& selected; subdag_selection_report& report;
    ~scratch_observation() { report.selection_scratch_bytes = selected.scratch_bytes(); }
  } observation{selected, report};
  selected.edge = edge; selected.parent = g.edges[edge].parent; selected.root = g.edges[edge].child;
  if (!selected.marked.resize(size_t(g.nodes.size()), err) ||
      !selected.incoming.resize(size_t(g.nodes.size()), err) ||
      !selected.order.reserve(size_t(g.nodes.size()), err) ||
      !selected.order.push(selected.root, err) || !selected.edges.push(edge, err)) return false;
  report.selected_edges = 1;
  selected.marked[size_t(selected.root)] = 1;
  for (size_t head = 0; head < selected.order.size(); ++head) {
    const auto id = selected.order[head]; const auto& n = g.nodes[id];
    accumulate(report.selection_node_visits); ++report.selected_nodes;
    if (n.kind == node_kind::leaf) ++report.selected_leaves;
    for (uint64_t k = 0; k < n.outgoing_count; ++k) {
      accumulate(report.selection_edge_visits);
      const auto next_edge = g.outgoing[n.outgoing_begin + k];
      const auto child = g.edges[next_edge].child;
      if (!selected.edges.push(next_edge, err)) return false;
      ++report.selected_edges;
      if (!selected.marked[size_t(child)]) {
        selected.marked[size_t(child)] = 1;
        if (!selected.order.push(child, err)) return false;
      }
    }
  }
  // Restore source topological order after the once-only reachability walk.
  selected.order.clear();
  for (uint64_t k = 0; k < g.topological.size(); ++k) {
    accumulate(report.source_node_scans);
    const auto id = g.topological[k];
    if (selected.marked[size_t(id)] && !selected.order.push(id, err)) return false;
  }
  for (const auto id : selected.order) {
    if (id == selected.root) { selected.incoming[size_t(id)] = edge; continue; }
    const auto& n = g.nodes[id]; bool found{};
    for (uint64_t k = 0; k < n.incoming_count; ++k) {
      accumulate(report.selection_incoming_scans);
      const auto candidate = g.incoming[n.incoming_begin + k];
      if (!selected.marked[size_t(g.edges[candidate].parent)]) continue;
      selected.incoming[size_t(id)] = candidate; found = true; break;
    }
    if (!found) return fail(err, errc::invalid_graph, id, "selected DAG node has no selected incoming path");
  }
  ogi::heap_sort_in_place(selected.edges.begin(), selected.edges.end(), [](uint64_t a, uint64_t b) { return a < b; });
  report.selection_complete = true;
  return true;
}
namespace {
using merge_selection_detail::subdag_selection;
// The same helpers feed either the original cumulative counters or the new
// per-call work report. New final-context calls never reinterpret legacy fields.
struct fragment_work_view {
  uint64_t &setup_ns, &validation_ns, &local_ns, &context_ns, &statistics_ns;
  uint64_t &local_nodes, &internal_edges, &context_attachments;
  uint64_t &context_node_scans, &context_partition_probes, &statistics_leaf_sets;
  merge_add_projection_work& projection;
  explicit fragment_work_view(merge_metrics& m) noexcept
    : setup_ns{m.fragment_setup_ns}, validation_ns{m.fragment_validation_ns}, local_ns{m.fragment_local_ns},
      context_ns{m.fragment_context_ns}, statistics_ns{m.fragment_statistics_ns},
      local_nodes{m.fragment_local_nodes}, internal_edges{m.fragment_internal_edges},
      context_attachments{m.fragment_context_attachments}, context_node_scans{m.fragment_context_node_scans},
      context_partition_probes{m.fragment_context_partition_probes}, statistics_leaf_sets{m.fragment_statistics_leaf_sets},
      projection{m.fragment_projection_work} {}
  explicit fragment_work_view(fragment_context_work& w) noexcept
    : setup_ns{w.setup_ns}, validation_ns{w.validation_ns}, local_ns{w.local_ns}, context_ns{w.context_ns},
      statistics_ns{w.statistics_ns}, local_nodes{w.local_nodes}, internal_edges{w.internal_edges},
      context_attachments{w.context_attachments}, context_node_scans{w.context_node_scans},
      context_partition_probes{w.context_partition_probes}, statistics_leaf_sets{w.statistics_leaf_sets},
      projection{w.projection} {}
};
void add_fragment_work(fragment_context_work& out, const fragment_context_work& value) noexcept {
  accumulate(out.setup_ns, value.setup_ns); accumulate(out.validation_ns, value.validation_ns);
  accumulate(out.local_ns, value.local_ns); accumulate(out.context_ns, value.context_ns);
  accumulate(out.statistics_ns, value.statistics_ns); accumulate(out.local_nodes, value.local_nodes);
  accumulate(out.internal_edges, value.internal_edges); accumulate(out.context_attachments, value.context_attachments);
  accumulate(out.context_node_scans, value.context_node_scans); accumulate(out.context_partition_probes, value.context_partition_probes);
  accumulate(out.statistics_leaf_sets, value.statistics_leaf_sets);
  accumulate(out.projection.edges, value.projection.edges); accumulate(out.projection.mutation_records, value.projection.mutation_records);
  accumulate(out.projection.allele_values, value.projection.allele_values); accumulate(out.projection.shared_updates, value.projection.shared_updates);
  accumulate(out.projection.copied_materializations, value.projection.copied_materializations);
  accumulate(out.projection.copied_builds, value.projection.copied_builds);
}
void copy_prepared_stage(const merge_prepared_fragment_report& from, prepared_fragment_stage_work& to) noexcept {
  to.source_nodes = from.source_nodes; to.source_edges = from.source_edges;
  to.boundary_entries = from.boundary_entries; to.rank_map_bytes = from.rank_map_bytes;
  to.transfer_roots = from.transfer_roots; to.transfer_map_bytes = from.transfer_map_bytes; to.transfer_ns = from.transfer_ns;
  to.structural_nodes = from.structural_nodes; to.structural_partition_entries = from.structural_partition_entries;
  to.leaf_transfer_roots = from.leaf_transfer_roots; to.leaf_transfer_source_branches = from.leaf_transfer_source_branches;
  to.leaf_transfer_map_bytes = from.leaf_transfer_map_bytes; to.leaf_transfer_branches = from.leaf_transfer_branches;
  to.leaf_transfer_memo_hits = from.leaf_transfer_memo_hits; to.leaf_transfer_union_calls = from.leaf_transfer_union_calls;
  to.leaf_transfer_union_visits = from.leaf_transfer_union_visits; to.leaf_transfer_new_branches = from.leaf_transfer_new_branches;
  to.leaf_transfer_ns = from.leaf_transfer_ns; to.work = from.work;
}

bool stage_fragment(merge_impl& m, const graph& g, staged_fragment& staged,
                    merge_metrics& metrics, fragment_work_view work, error& err,
                    const subdag_selection* selected = nullptr,
                    subdag_selection_report* subdag = nullptr) noexcept {
  add_timer setup{work.setup_ns};
  if (!metrics.graphs_added || m.universe == none)
    return fail(err, errc::invalid_graph, 0, "fragment contexts require a seeded complete merge owner");
  if (!selected && (!g.finalized || g.root != 0 || g.nodes.size() < 2 || g.edges.size() != g.nodes.size() - 1 ||
      g.nodes.size() > __SIZE_MAX__ || g.edges.size() > __SIZE_MAX__))
    return fail(err, errc::invalid_graph, 0, "fragment contexts require a compact finalized tree with UA node0");
  buffer<local_node> local{m.memory, true};
  buffer<uint8_t> name{m.memory, true};
  buffer<uint64_t> clades{m.memory, true};
  buffer<uint8_t> seen_samples{m.memory, true};
  buffer<leaf_set_handle> operands{m.memory, true};
  leaf_set_workspace workspace{m.memory};
  if (!local.resize(size_t(g.nodes.size()), err)) return false;
  if (selected && !seen_samples.resize(size_t(m.samples.size()), err)) return false;
  const auto order_begin = selected ? uint64_t{0} : uint64_t{1};
  const auto order_end = selected ? uint64_t(selected->order.size()) : g.topological.size();
  auto ordered_node = [&](uint64_t order) noexcept {
    return selected ? selected->order[size_t(order)] : g.topological[order];
  };
  setup.finish();
  {
    add_timer validation{work.validation_ns};
    if (!selected) {
      auto options = m.options;
      options.root_boundary = {&g.genome_storage, g.nodes[0].genome};
      validation_metrics checked{};
      if (!validate_semantics(g, options, err, &checked)) return false;
      if (!checked.tree_fast_path || g.nodes[0].outgoing_count != 1)
        return fail(err, errc::unsupported, 0, "fragment contexts require one synthetic-UA attachment and no alternatives");
    }
    if (!selected) {
      if (g.reference_sequence.size != m.reference.size())
        return fail(err, errc::invalid_graph, 0, "fragment reference sequences differ");
      for (size_t i = 0; i < m.reference.size(); ++i)
        if (g.strings[g.reference_sequence.offset + i] != m.reference[i])
          return fail(err, errc::invalid_graph, i, "fragment reference sequences differ");
    }
    uint64_t max_operands{};
    for (uint64_t order = order_begin; order < order_end; ++order) {
      const auto i = ordered_node(order);
      const auto& n = g.nodes[i];
      if (n.outgoing_count == 1)
        return fail(err, errc::unsupported, i, "fragment contexts do not support unary real inner nodes");
      auto count = n.outgoing_count;
      if (selected && count &&
          !checked_add(g.edges[g.outgoing[n.outgoing_begin + count - 1]].clade, 1, count))
        return fail(err, errc::overflow, i, "selected DAG leaf-set operand count overflow");
      if (count > max_operands) max_operands = count;
      if (n.kind != node_kind::leaf) continue;
      if (n.sample_count > 1 || (n.compat_sample_present && !n.compat_sample.size))
        return fail(err, errc::unsupported, i, "fragment leaves require one nonempty explicit sample identity");
      if (n.compat_sample_present && n.sample_count) {
        const auto other = g.samples[n.samples_begin];
        if (other.size != n.compat_sample.size)
          return fail(err, errc::invalid_graph, i, "fragment sample identity aliases disagree");
        for (uint64_t j = 0; j < other.size; ++j)
          if (g.strings[other.offset + j] != g.strings[n.compat_sample.offset + j])
            return fail(err, errc::invalid_graph, i, "fragment sample identity aliases disagree");
      }
    }
    if (!selected)
      for (uint64_t i = 0; i < g.edges.size(); ++i)
        if (!finite_weight(g.edges[i].weight))
          return fail(err, errc::invalid_graph, i, "fragment contexts require finite edge weights");
    if (max_operands > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "fragment leaf-set workspace overflow");
    if (!clades.reserve(size_t(max_operands), err) ||
        !operands.reserve(size_t(max_operands), err) ||
        (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  }
  const auto root_edge = selected ? selected->edge : g.outgoing[g.nodes[0].outgoing_begin];
  const auto root = g.edges[root_edge].child;
  {
    add_timer ingestion{work.local_ns};
    // A read-only cursor avoids charging source materialization/copy ledgers.
    // The explicit boundary is imported once; no foreign handle survives return.
    buffer<genome_entry> entries{m.memory, true};
    const auto boundary_source = g.nodes[selected ? selected->parent : 0].genome;
    if (boundary_source.count > __SIZE_MAX__)
      return fail(err, errc::overflow, 0, "fragment boundary import workspace overflow");
    if (!entries.reserve(size_t(boundary_source.count), err)) return false;
    auto cursor = g.genome_storage.begin(boundary_source); genome_entry entry{};
    while (g.genome_storage.next(cursor, entry)) if (!entries.push(entry, err)) return false;
    genome_handle boundary{};
    if (!m.genome_storage.from_entries(entries.data(), entries.size(), boundary, err)) return false;
    for (uint64_t order = order_begin; order < order_end; ++order) {
      const auto id = ordered_node(order); const auto& n = g.nodes[id];
      const auto& e = g.edges[selected ? selected->incoming[size_t(id)] : g.incoming[n.incoming_begin]];
      const auto seed = id == root ? boundary : m.genomes[local[size_t(e.parent)].genome].value;
      genome_handle owned{};
      accumulate(work.local_nodes);
      if (!m.apply_source_edge(g, e, seed, owned, work.projection, err) ||
          !m.intern_genome(owned, local[size_t(id)].genome, err)) return false;
      if (n.kind != node_kind::leaf) continue;
      const auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
      if (!text.size || text.size > __SIZE_MAX__)
        return fail(err, errc::invalid_graph, id, "fragment leaves require explicit sample identities");
      name.clear();
      if (!name.resize(size_t(text.size), err)) return false;
      uint64_t hash = 14695981039346656037ULL;
      for (size_t j = 0; j < name.size(); ++j) {
        name[j] = g.strings[text.offset + j]; hash = (hash ^ name[j]) * 1099511628211ULL;
      }
      auto& value = local[size_t(id)];
      value.sample = m.text_index.find(m.hashed(hash), [&](uint64_t candidate) {
        return m.text_equal(candidate, name.data(), name.size());
      });
      if (value.sample == none)
        return fail(err, errc::invalid_graph, id, "fragment introduces a sample identity");
      const auto sample_hash = m.hashed(mix(0x6437caabULL, value.sample));
      const auto record = m.sample_index.find(sample_hash, [&](uint64_t candidate) {
        return m.samples[candidate].sample == value.sample;
      });
      if (record == none || m.samples[record].genome != value.genome || m.samples[record].canonical == none)
        return fail(err, errc::invalid_graph, id, "fragment sample identity has a changed genome");
      if (selected) {
        if (seen_samples[size_t(record)])
          return fail(err, errc::unsupported, id, "selected DAG repeats a sample identity in distinct leaf records");
        seen_samples[size_t(record)] = 1;
      }
      value.canonical = m.samples[record].canonical;
      value.leaves = m.nodes[value.canonical].leaves;
    }
    if (selected) {
      add_timer alternatives{subdag->alternative_ns};
      for (const auto edge : selected->edges) {
        accumulate(subdag->alternative_scanned_edges);
        const auto& e = g.edges[edge];
        if (selected->incoming[size_t(e.child)] == edge) continue;
        const auto seed = m.genomes[local[size_t(e.parent)].genome].value;
        genome_handle candidate{};
        if (!m.apply_source_edge(g, e, seed, candidate, subdag->alternative_projection, err)) return false;
        accumulate(subdag->alternative_checks);
        if (!m.genome_storage.exact_equal(candidate, m.genomes[local[size_t(e.child)].genome].value))
          return fail(err, errc::invalid_graph, edge, "inconsistent genome across selected DAG incoming paths");
      }
    }
    for (uint64_t order = order_end; order-- > order_begin;) {
      const auto id = ordered_node(order); const auto& n = g.nodes[id]; auto& value = local[size_t(id)];
      if (n.kind == node_kind::leaf) {
        ++m.nodes[value.canonical].source_count; ++metrics.duplicate_nodes;
        continue;
      }
      clades.clear(); operands.clear();
      uint64_t current_clade = none, current_leaves = none;
      for (uint64_t k = 0; k < n.outgoing_count; ++k) {
        const auto& e = g.edges[g.outgoing[n.outgoing_begin + k]];
        const auto leaves = local[size_t(e.child)].leaves;
        if (!selected || e.clade != current_clade) {
          current_clade = e.clade; current_leaves = leaves;
          if (!clades.push(leaves, err) || !operands.push(m.leaf_sets[leaves], err)) return false;
        } else if (leaves != current_leaves)
          return fail(err, errc::invalid_graph, id, "selected DAG clade alternatives have different sample sets");
      }
      if (selected && clades.size() < 2)
        return fail(err, errc::unsupported, id, "selected DAG inner nodes require two distinct child clades");
      leaf_set_handle combined{}; bool overlap{};
      if (!m.leaf_storage.unite_many(operands.data(), operands.size(), workspace, combined, overlap, err)) return false;
      if (overlap) return fail(err, errc::invalid_graph, id, "fragment child clades overlap in sample identities");
      uint64_t partition{};
      if (!m.intern_leaf_set(combined, value.leaves, err)) return false;
      ogi::heap_sort_in_place(clades.begin(), clades.end(), [&](uint64_t a, uint64_t b) { return m.compare_leaf_set(a, b) < 0; });
      if (!m.intern_sequence(m.partitions, m.partition_index, clades.data(), clades.size(), partition, err)) return false;
      bool duplicate{};
      const merge_node record{.genome = value.genome, .partition = partition, .sample = none,
                              .leaves = value.leaves, .kind = n.kind, .source_count = 1};
      if (!m.intern_node(record, value.canonical, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_nodes;
    }
    const auto root_leaves = local[size_t(root)].leaves;
    if (m.leaf_sets[root_leaves].count >= m.leaf_sets[m.universe].count)
      return fail(err, errc::unsupported, root, "fragment contexts require a proper subset of the complete sample universe");
    const auto edge_count = selected ? uint64_t(selected->edges.size()) : g.edges.size();
    for (uint64_t index = 0; index < edge_count; ++index) {
      const auto i = selected ? selected->edges[size_t(index)] : index;
      const auto& e = g.edges[i];
      if (selected ? i == root_edge : !e.parent) continue; // Boundary supplies attachment weight only.
      const auto p = local[size_t(e.parent)].canonical, c = local[size_t(e.child)].canonical;
      if (m.leaf_sets[m.nodes[p].leaves].count <= m.leaf_sets[m.nodes[c].leaves].count)
        return fail(err, errc::unsupported, i, "fragment edges must strictly decrease the sample set");
      bool duplicate{};
      accumulate(work.internal_edges);
      if (!m.intern_edge(p, c, e.weight, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_edges;
    }
  }
  staged = {local[size_t(root)].canonical, root, g.edges[root_edge].weight};
  return true;
}

bool check_subdag_request(merge_impl& m, const graph& donor, uint64_t source_edge,
                          subdag_selection_report& report, error& err) noexcept {
  return merge_selection_detail::check_source(donor,source_edge,m.options,report,err);
}

bool validate_subdag_donor(merge_impl& m, const graph& donor, error& err) noexcept {
  // ALL incoming paths, including NONFIRST paths outside any selected mask,
  // must validate before cached parent genomes can supply fixed boundaries.
  if (!validate_semantics(donor, m.options, err)) return false;
  if (donor.reference_sequence.size != m.reference.size())
    return fail(err, errc::invalid_graph, 0, "subdag reference sequences differ");
  for (size_t i = 0; i < m.reference.size(); ++i)
    if (donor.strings[donor.reference_sequence.offset + i] != m.reference[i])
      return fail(err, errc::invalid_graph, i, "subdag reference sequences differ");
  for (uint64_t i = 0; i < donor.edges.size(); ++i)
    if (!finite_weight(donor.edges[i].weight))
      return fail(err, errc::invalid_graph, i, "subdag contexts require finite donor edge weights");
  return true;
}

bool stage_selected_subdag(merge_impl& m, const graph& donor, uint64_t edge,
                           subdag_selection_report& report, staged_fragment& staged,
                           merge_metrics& metrics, fragment_work_view work, error& err) noexcept {
  report.boundary_entries = donor.nodes[report.source_parent].genome.count;
  subdag_selection selected{m.memory};
  {
    add_timer setup{work.setup_ns};
    if (!select_subdag(donor, edge, selected, report, err)) return false;
  }
  // All selector/local buffers retire before this helper returns. Only staged's
  // owned canonical root/source ID/weight survive to final reconciliation.
  return stage_fragment(m, donor, staged, metrics, work, err, &selected, &report);
}

bool attach_fragment(merge_impl& m, const staged_fragment& staged, uint64_t frozen_nodes,
                     merge_metrics& metrics, fragment_work_view work, error& err,
                     uint64_t first_parent = 1, bool require_match = true) noexcept {
  {
    add_timer contexts{work.context_ns};
    uint64_t matches{};
    const auto canonical_root = staged.canonical_root;
    for (uint64_t parent = first_parent; parent < frozen_nodes; ++parent) {
      accumulate(work.context_node_scans);
      if (m.nodes[parent].kind != node_kind::inner) continue;
      const merge_edge attachment{parent, canonical_root, staged.weight, 1};
      if (m.edge_clade(attachment, work.context_partition_probes) == none) continue;
      if (m.leaf_sets[m.nodes[parent].leaves].count <= m.leaf_sets[m.nodes[canonical_root].leaves].count)
        return fail(err, errc::unsupported, parent, "fragment matching context is unary or does not decrease the sample set");
      bool duplicate{};
      accumulate(work.context_attachments);
      if (!m.intern_edge(parent, canonical_root, attachment.weight, duplicate, err)) return false;
      if (duplicate) ++metrics.duplicate_edges;
      ++matches;
    }
    if (require_match && !matches)
      return fail(err, errc::invalid_graph, staged.source_root, "fragment has no existing child-clade context");
  }
  return true;
}

bool fragment_statistics(merge_impl& m, uint64_t leaf_sets_before, merge_metrics& metrics,
                         fragment_work_view work, error& err) noexcept {
  {
    add_timer statistics{work.statistics_ns};
    m.refresh_statistics(metrics);
    for (uint64_t i = leaf_sets_before; i < m.leaf_sets.size(); ++i) {
      accumulate(work.statistics_leaf_sets);
      if (!checked_add(metrics.logical_leaf_memberships, m.leaf_sets[i].count, metrics.logical_leaf_memberships))
        return fail(err, errc::overflow, i, "logical leaf membership count overflow");
    }
  }
  return true;
}

bool retain_staged_fragment(merge_impl& m, const staged_fragment& staged,
                            uint64_t leaf_sets_before, merge_metrics& metrics,
                            fragment_work_view work, bool& retained,
                            uint64_t& intent_index, uint64_t& intent_count,
                            error& err) noexcept {
  {
    add_timer setup{work.setup_ns};
    if (!m.retained_roots.push({staged.canonical_root, staged.source_root, 0, staged.weight, false},
                                intent_index, err)) return false;
    // This prefix is retained even if final statistics subsequently fail.
    retained = true; intent_count = m.retained_roots.size();
  }
  return fragment_statistics(m, leaf_sets_before, metrics, work, err);
}

struct final_fragment_account {
  fragment_context_batch_report& report;
  error& problem;
  uint64_t start{clock_ns()};
  ~final_fragment_account() {
    report.total_ns = clock_ns() - start;
    if (!report.complete) { report.problem = problem.code; report.problem_offset = problem.offset; }
  }
};
struct retained_stage_account {
  uint64_t& total_ns;
  errc& code;
  uint64_t& offset;
  error& problem;
  uint64_t start{clock_ns()};
  bool succeeded{};
  ~retained_stage_account() {
    total_ns = clock_ns() - start;
    if (!succeeded) { code = problem.code; offset = problem.offset; }
  }
};
struct retained_reconcile_account {
  retained_subdag_reconcile_report& report;
  error& problem;
  uint64_t start{clock_ns()};
  bool succeeded{};
  ~retained_reconcile_account() {
    report.total_ns = clock_ns() - start;
    if (!succeeded) { report.problem = problem.code; report.problem_offset = problem.offset; }
  }
};
} // namespace

bool merge_dag::add_fragment_contexts(const graph& g, error& err) noexcept {
  fragment_account account{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_;
  if (!m.begin_mutation(err)) return false;
  const auto frozen_nodes = m.nodes.size(), leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{metrics};
  staged_fragment staged{};
  if (!stage_fragment(m, g, staged, metrics, work, err) ||
      !attach_fragment(m, staged, frozen_nodes, metrics, work, err) ||
      !fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true;
  account.succeeded = true;
  return true;
}

bool merge_dag::add_fragment_prepared_contexts(const merge_preparation& prepared,
    merge_prepared_fragment_report& report, error& err) noexcept {
  report = {};
  retained_stage_account observed{report.total_ns, report.problem, report.problem_offset, err};
  fragment_account account{metrics};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false; report.attempted = true;
  report.context_prefix_nodes = m.nodes.size();
  struct work_account {
    merge_metrics& metrics; const fragment_context_work& work;
    ~work_account() {
      accumulate(metrics.fragment_setup_ns, work.setup_ns); accumulate(metrics.fragment_validation_ns, work.validation_ns);
      accumulate(metrics.fragment_local_ns, work.local_ns); accumulate(metrics.fragment_context_ns, work.context_ns);
      accumulate(metrics.fragment_statistics_ns, work.statistics_ns); accumulate(metrics.fragment_local_nodes, work.local_nodes);
      accumulate(metrics.fragment_internal_edges, work.internal_edges); accumulate(metrics.fragment_context_attachments, work.context_attachments);
      accumulate(metrics.fragment_context_node_scans, work.context_node_scans); accumulate(metrics.fragment_context_partition_probes, work.context_partition_probes);
      accumulate(metrics.fragment_statistics_leaf_sets, work.statistics_leaf_sets);
      accumulate(metrics.fragment_projection_work.edges, work.projection.edges);
      accumulate(metrics.fragment_projection_work.mutation_records, work.projection.mutation_records);
      accumulate(metrics.fragment_projection_work.allele_values, work.projection.allele_values);
      accumulate(metrics.fragment_projection_work.shared_updates, work.projection.shared_updates);
      accumulate(metrics.fragment_projection_work.copied_materializations, work.projection.copied_materializations);
      accumulate(metrics.fragment_projection_work.copied_builds, work.projection.copied_builds);
    }
  } work_observation{metrics, report.work};
  if (!prepared.usable() || !prepared.source_ || !prepared.structure_ ||
      prepared.kind_ != merge_preparation_kind::anchored_tree || prepared.memory_ == &m.memory ||
      prepared.source_->memory == &m.memory)
    return fail(err, errc::invalid_graph, 0, "fragment import requires an independent anchored TREE preparation");
  report.source_nodes = prepared.source_->nodes.size(); report.source_edges = prepared.source_->edges.size();
  const auto leaf_sets_before = m.leaf_sets.size(); staged_fragment staged{};
  report.local_staged = m.stage_prepared_fragment(prepared, report, staged.canonical_root,
                                                 staged.source_root, staged.weight, metrics, err);
  if (!report.local_staged) return false;
  fragment_work_view work{report.work};
  report.attached = attach_fragment(m, staged, report.context_prefix_nodes, metrics, work, err);
  if (!report.attached || !fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true; account.succeeded = observed.succeeded = true;
  return true;
}

bool merge_dag::add_fragments_final_contexts(const graph* const* requested, size_t count,
                                            fragment_context_batch_report& report,
                                            error& err) noexcept {
  report = {};
  report.attempted = true;
  final_fragment_account account{report, err};
  const bool valid_span = requested && count && count <= 3;
  if (valid_span) report.count = count;
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_;
  if (!m.begin_mutation(err)) return false;
  const graph* sources[3]{};
  {
    add_timer setup{report.work.setup_ns};
    if (!valid_span)
      return fail(err, errc::resource_limit, 0, "final fragment contexts require 1..3 input graph pointers");
    for (size_t i = 0; i < count; ++i) {
      sources[i] = requested[i];
      if (!sources[i]) {
        fail(err, errc::invalid_graph, i, "final fragment contexts require nonnull graph pointers");
        report.inputs[i].problem = err.code; report.inputs[i].problem_offset = err.offset;
        return false;
      }
    }
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "fragment contexts require a seeded complete merge owner");
  }
  const auto leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{report.work};
  staged_fragment staged[3]{};
  for (size_t i = 0; i < count; ++i) {
    auto& row = report.inputs[i]; row.stage_attempted = true; ++report.stage_attempted;
    const auto started = clock_ns();
    row.staged = stage_fragment(m, *sources[i], staged[i], metrics, work, err);
    row.stage_ns = clock_ns() - started;
    if (!row.staged) {
      row.problem = err.code; row.problem_offset = err.offset;
      return false;
    }
    ++report.staged;
  }
  // Edges never add canonical nodes/partitions. This prefix is final for EVERY
  // root in the request; no reconciliation pass can create another context.
  report.final_prefix_nodes = m.nodes.size();
  for (size_t i = 0; i < count; ++i) {
    auto& row = report.inputs[i]; row.attach_attempted = true; ++report.attach_attempted;
    const auto started = clock_ns();
    row.attached = attach_fragment(m, staged[i], report.final_prefix_nodes, metrics, work, err);
    row.attach_ns = clock_ns() - started;
    if (!row.attached) {
      row.problem = err.code; row.problem_offset = err.offset;
      return false;
    }
    ++report.attached;
  }
  if (!fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true;
  report.complete = true;
  return true;
}

bool merge_dag::add_fragments_prepared_final_contexts(const merge_preparation* const* requested,
    size_t count, prepared_fragment_context_batch_report& report, error& err) noexcept {
  const bool valid_span = requested && count && count <= 3;
  const merge_preparation* sources[3]{};
  if (valid_span) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; auto& batch = report.common; batch.attempted = true;
  if (valid_span) batch.count = count;
  final_fragment_account account{batch, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  {
    add_timer setup{batch.work.setup_ns};
    if (!valid_span) return fail(err, errc::resource_limit, 0, "prepared final fragment contexts require 1..3 inputs");
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "fragment contexts require a seeded complete merge owner");
    for (size_t i = 0; i < count; ++i) {
      const auto* source = sources[i];
      if (source && source->usable() && source->source_ && source->structure_ &&
          source->kind_ == merge_preparation_kind::anchored_tree &&
          source->memory_ != &m.memory && source->source_->memory != &m.memory) continue;
      fail(err, errc::invalid_graph, i, "prepared final fragment contexts require independent anchored TREE preparations");
      batch.inputs[i].problem = err.code; batch.inputs[i].problem_offset = err.offset; return false;
    }
  }
  const auto leaf_sets_before = m.leaf_sets.size(); staged_fragment staged[3]{};
  for (size_t i = 0; i < count; ++i) {
    auto& row = batch.inputs[i]; row.stage_attempted = true; ++batch.stage_attempted;
    merge_prepared_fragment_report local{};
    local.source_nodes = sources[i]->source_->nodes.size(); local.source_edges = sources[i]->source_->edges.size();
    const auto started = clock_ns();
    row.staged = m.stage_prepared_fragment(*sources[i], local, staged[i].canonical_root,
                                          staged[i].source_root, staged[i].weight, metrics, err);
    row.stage_ns = clock_ns() - started;
    copy_prepared_stage(local, report.stages[i]); add_fragment_work(batch.work, local.work);
    if (!row.staged) { row.problem = err.code; row.problem_offset = err.offset; return false; }
    ++batch.staged;
  }
  batch.final_prefix_nodes = m.nodes.size();
  fragment_work_view work{batch.work};
  for (size_t i = 0; i < count; ++i) {
    auto& row = batch.inputs[i]; row.attach_attempted = true; ++batch.attach_attempted;
    const auto started = clock_ns();
    row.attached = attach_fragment(m, staged[i], batch.final_prefix_nodes, metrics, work, err);
    row.attach_ns = clock_ns() - started;
    if (!row.attached) { row.problem = err.code; row.problem_offset = err.offset; return false; }
    ++batch.attached;
  }
  if (!fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true; batch.complete = true; return true;
}

bool merge_dag::add_subdags_prepared_final_contexts(const merge_preparation* const* requested,
    size_t count, prepared_subdag_context_batch_report& report, error& err) noexcept {
  const bool valid_span = requested && count && count <= 3;
  const merge_preparation* sources[3]{};
  if (valid_span) for (size_t i = 0; i < count; ++i) sources[i] = requested[i];
  report = {}; auto& batch = report.common; batch.attempted = true;
  if (valid_span) batch.count = count;
  final_fragment_account account{batch,err};
  if (!usable()) return fail(err,errc::invalid_graph,0,"merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  const genome_store* transfer_sources[3]{};
  const genome_store* retained_source{};
  size_t retained_first=count, retained_last=count;
  {
    add_timer setup{batch.work.setup_ns};
    if (!valid_span) return fail(err,errc::resource_limit,0,"prepared final subdag contexts require 1..3 inputs");
    if (!metrics.graphs_added || m.universe == none)
      return fail(err,errc::invalid_graph,0,"subdag contexts require a seeded complete merge owner");
    for (size_t i = 0; i < count; ++i) {
      const auto* source = sources[i];
      if (source && source->usable() && source->source_ && source->structure_ && source->selected_ &&
          source->kind_ == merge_preparation_kind::selected_dag &&
          source->memory_ != &m.memory && source->source_->memory != &m.memory &&
          source->projected_owner().memory_ != &m.memory) continue;
      fail(err,errc::invalid_graph,i,"prepared final subdag contexts require independent selected-DAG preparations");
      batch.inputs[i].problem = err.code; batch.inputs[i].problem_offset = err.offset; return false;
    }
    for (size_t i=0;i<count;++i) {
      const auto& prepared=*sources[i]; const auto& projected=prepared.projected_genomes();
      if (!prepared.borrowed_donor_ || projected.mode()!=genome_mode::shared || m.options.genomes!=genome_mode::shared) continue;
      transfer_sources[i]=&projected; bool first=true;
      for (size_t k=0;k<i;++k) if (transfer_sources[k]==&projected) {
        first=false;
        if (!retained_source) { retained_source=&projected; retained_first=k; }
        if (retained_source==&projected) retained_last=i;
      }
      if (first) ++report.unique_transfer_sources;
    }
    if (retained_source) {
      report.transfer.first_input=retained_first; report.transfer.last_input=retained_last;
    }
  }
  const auto leaf_sets_before = m.leaf_sets.size(); staged_fragment staged[3]{};
  const auto stage_one = [&](size_t i, snapshot_detail::shared_genome_transfer* reused) noexcept {
    const auto& prepared = *sources[i]; const auto& selected = *prepared.selected_;
    auto& row = batch.inputs[i]; auto& observed = report.stages[i];
    observed.source_edge = selected.edge; observed.source_parent = selected.parent; observed.source_root = selected.root;
    observed.selected_nodes = selected.order.size(); observed.selected_edges = selected.edges.size();
    for (const auto id : selected.order) observed.selected_leaves += prepared.source_->nodes[id].kind == node_kind::leaf;
    row.stage_attempted = true; ++batch.stage_attempted;
    merge_prepared_fragment_report local{};
    local.source_nodes = prepared.source_->nodes.size(); local.source_edges = prepared.source_->edges.size();
    snapshot_detail::transfer_metrics before{};
    if (reused) { observed.reused_transfer=true; ++report.transfer.uses; before=reused->metrics(); }
    const auto started = clock_ns();
    row.staged = m.stage_prepared_fragment(prepared,local,staged[i].canonical_root,
                                          staged[i].source_root,staged[i].weight,metrics,err,reused);
    row.stage_ns = clock_ns()-started;
    copy_prepared_stage(local,observed); add_fragment_work(batch.work,local.work);
    if (reused) {
      const auto& after=reused->metrics();
      observed.transfer_branches=after.branches-before.branches;
      observed.transfer_memo_hits=after.memo_hits-before.memo_hits;
      observed.transfer_zeroed_bytes=after.zeroed_bytes-before.zeroed_bytes;
      observed.transfer_memo_copy_bytes=after.memo_copy_bytes-before.memo_copy_bytes;
    }
    if (!row.staged) { row.problem = err.code; row.problem_offset = err.offset; return false; }
    ++batch.staged; return true;
  };
  for (size_t i=0;i<retained_first;++i) if (!stage_one(i,nullptr)) return false;
  if (retained_source) {
    // At most one exact source repeats among N<=3. The lexical interval keeps
    // its memo across an unrelated middle row, without retaining that row's
    // local memo afterward. Both are charged when they coexist.
    snapshot_detail::shared_genome_transfer transfer{};
    struct transfer_cleanup {
      snapshot_detail::shared_genome_transfer& session; prepared_subdag_transfer_work& out;
      ~transfer_cleanup() {
        const auto& work=session.metrics();
        out.poisoned=work.failures!=0; out.source_branches=work.source_branches;
        out.calls=work.calls; out.roots=work.roots; out.branches=work.branches; out.memo_hits=work.memo_hits;
        out.zeroed_bytes=work.zeroed_bytes; out.memo_copy_bytes=work.memo_copy_bytes;
        out.memo_grows=work.memo_grows; out.dense_promotions=work.dense_promotions;
        out.map_slots=work.map_slots; out.map_bytes=work.map_bytes; out.plan_ns=work.plan_ns;
        const auto started=clock_ns(); session.release_workspace();
        out.cleanup_ns=clock_ns()-started; out.released=true;
      }
    } cleanup{transfer,report.transfer};
    report.transfer.attempted=true;
    report.transfer.prepared=transfer.prepare_reachable(*retained_source,m.genome_storage,err);
    if (!report.transfer.prepared) return false;
    for (size_t i=retained_first;i<=retained_last;++i)
      if (!stage_one(i,transfer_sources[i]==retained_source?&transfer:nullptr)) return false;
  } // Retained scratch/bindings retire before suffix stages or attachment.
  if (retained_source) for (size_t i=retained_last+1;i<count;++i)
    if (!stage_one(i,nullptr)) return false;
  batch.final_prefix_nodes = m.nodes.size(); fragment_work_view work{batch.work};
  for (size_t i = 0; i < count; ++i) {
    auto& row = batch.inputs[i]; row.attach_attempted = true; ++batch.attach_attempted;
    const auto started = clock_ns();
    row.attached = attach_fragment(m,staged[i],batch.final_prefix_nodes,metrics,work,err);
    row.attach_ns = clock_ns()-started;
    if (!row.attached) { row.problem = err.code; row.problem_offset = err.offset; return false; }
    ++batch.attached;
  }
  if (!fragment_statistics(m,leaf_sets_before,metrics,work,err)) return false;
  m.okay = true; batch.complete = true; return true;
}
bool merge_dag::add_subdag_contexts(const graph& donor, uint64_t source_edge,
                                    subdag_context_report& report, error& err) noexcept {
  report = {};
  report.source_edge = source_edge;
  report.source_nodes = donor.nodes.size(); report.source_edges = donor.edges.size();
  auto& batch = report.fragment;
  batch.attempted = true; batch.count = 1;
  final_fragment_account account{batch, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  {
    add_timer setup{batch.work.setup_ns};
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "subdag contexts require a seeded complete merge owner");
    if (!check_subdag_request(m, donor, source_edge, report, err)) return false;
  }
  const auto leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{batch.work};
  staged_fragment staged{};
  auto& row = batch.inputs[0];
  row.stage_attempted = true; batch.stage_attempted = 1;
  auto started = clock_ns();
  row.staged = [&]() noexcept {
    {
      add_timer validation{batch.work.validation_ns};
      if (!validate_subdag_donor(m, donor, err)) return false;
      report.source_validated = true;
    }
    return stage_selected_subdag(m, donor, source_edge, report, staged, metrics, work, err);
  }();
  row.stage_ns = clock_ns() - started;
  if (!row.staged) {
    row.problem = err.code; row.problem_offset = err.offset;
    return false;
  }
  batch.staged = 1; batch.final_prefix_nodes = m.nodes.size();
  row.attach_attempted = true; batch.attach_attempted = 1;
  started = clock_ns();
  row.attached = attach_fragment(m, staged, batch.final_prefix_nodes, metrics, work, err);
  row.attach_ns = clock_ns() - started;
  if (!row.attached) {
    row.problem = err.code; row.problem_offset = err.offset;
    return false;
  }
  batch.attached = 1;
  if (!fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true; batch.complete = true;
  return true;
}

bool merge_dag::add_subdags_final_contexts(const subdag_context_request* requested, size_t count,
                                          subdag_context_final_report& report, error& err) noexcept {
  const bool valid_span = requested && count && count <= 3;
  subdag_context_request requests[3]{};
  if (valid_span) for (size_t i = 0; i < count; ++i) requests[i] = requested[i];
  report = {};
  auto& batch = report.fragment; batch.attempted = true;
  if (valid_span) batch.count = count;
  final_fragment_account account{batch, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  {
    add_timer setup{batch.work.setup_ns};
    if (!valid_span)
      return fail(err, errc::resource_limit, 0, "final subdag contexts require 1..3 requests");
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "subdag contexts require a seeded complete merge owner");
    for (size_t i = 0; i < count; ++i) {
      if (!requests[i].donor)
        fail(err, errc::invalid_graph, i, "final subdag contexts require nonnull donor pointers");
      else if (check_subdag_request(m, *requests[i].donor, requests[i].source_edge, report.inputs[i], err))
        continue;
      batch.inputs[i].problem = err.code; batch.inputs[i].problem_offset = err.offset;
      return false;
    }
    // No science or validation has occurred. Complete cheap preflight first,
    // then describe ALL pointer groups, including later not-yet-entered rows.
    for (size_t i = 0; i < count; ++i) {
      auto& selection = report.inputs[i]; selection.validation_input = i;
      for (size_t j = 0; j < i; ++j)
        if (requests[j].donor == requests[i].donor) {
          selection.validation_input = j; break;
        }
      if (selection.validation_input == i) ++report.unique_donors;
    }
  }
  const auto leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{batch.work};
  staged_fragment staged[3]{};
  for (size_t i = 0; i < count; ++i) {
    auto& row = batch.inputs[i]; auto& selection = report.inputs[i];
    row.stage_attempted = true; ++batch.stage_attempted;
    const auto started = clock_ns();
    row.staged = [&]() noexcept {
      if (selection.validation_input == i) {
        selection.validation_attempted = true; ++report.donor_validation_attempts;
        bool validated{};
        {
          add_timer validation{work.validation_ns};
          const auto validation_started = clock_ns();
          validated = validate_subdag_donor(m, *requests[i].donor, err);
          selection.donor_validation_ns = clock_ns() - validation_started;
          accumulate(report.donor_validation_ns, selection.donor_validation_ns);
        }
        if (!validated) return false;
        selection.source_validated = true; ++report.donors_validated;
      } else {
        // The earlier first occurrence completed validation before its stage;
        // a failure there would already have returned. No BASE/prior-call cache.
        selection.validation_reused = true; ++report.donor_validation_reuses;
        selection.source_validated = true;
      }
      return stage_selected_subdag(m, *requests[i].donor, requests[i].source_edge,
                                    selection, staged[i], metrics, work, err);
    }();
    row.stage_ns = clock_ns() - started;
    if (!row.staged) {
      row.problem = err.code; row.problem_offset = err.offset;
      return false;
    }
    ++batch.staged;
  }
  batch.final_prefix_nodes = m.nodes.size();
  for (size_t i = 0; i < count; ++i) {
    auto& row = batch.inputs[i]; row.attach_attempted = true; ++batch.attach_attempted;
    const auto started = clock_ns();
    row.attached = attach_fragment(m, staged[i], batch.final_prefix_nodes, metrics, work, err);
    row.attach_ns = clock_ns() - started;
    if (!row.attached) {
      row.problem = err.code; row.problem_offset = err.offset;
      return false;
    }
    ++batch.attached;
  }
  if (!fragment_statistics(m, leaf_sets_before, metrics, work, err)) return false;
  m.okay = true; batch.complete = true;
  return true;
}

bool merge_dag::stage_fragment_contexts(const graph& fragment,
                                       retained_fragment_stage_report& report, error& err) noexcept {
  report = {};
  report.source_nodes = fragment.nodes.size(); report.source_edges = fragment.edges.size();
  retained_stage_account account{report.total_ns, report.problem, report.problem_offset, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  report.intent_count = m.retained_roots.size();
  {
    add_timer setup{report.work.setup_ns};
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "retained fragment staging requires a seeded complete merge owner");
  }
  const auto leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{report.work};
  staged_fragment staged{};
  report.attempted = true;
  // The exact existing TREE path validates its own fixed UA, reconstructs
  // absolute genomes, and retires ALL local scratch before an intent is appended.
  report.local_staged = stage_fragment(m, fragment, staged, metrics, work, err);
  if (!report.local_staged ||
      !retain_staged_fragment(m, staged, leaf_sets_before, metrics, work, report.retained,
                              report.intent_index, report.intent_count, err)) return false;
  m.okay = true; account.succeeded = true;
  return true;
}

bool merge_dag::stage_subdag_contexts(const graph& donor, uint64_t source_edge,
                                      retained_subdag_stage_report& report, error& err) noexcept {
  report = {};
  report.selection.source_edge = source_edge;
  report.selection.source_nodes = donor.nodes.size(); report.selection.source_edges = donor.edges.size();
  retained_stage_account account{report.total_ns, report.problem, report.problem_offset, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_; if (!m.begin_mutation(err)) return false;
  report.intent_count = m.retained_roots.size();
  {
    add_timer setup{report.work.setup_ns};
    if (!metrics.graphs_added || m.universe == none)
      return fail(err, errc::invalid_graph, 0, "retained subdag staging requires a seeded complete merge owner");
    if (!check_subdag_request(m, donor, source_edge, report.selection, err)) return false;
  }
  report.attempted = true;
  {
    add_timer validation{report.work.validation_ns};
    if (!validate_subdag_donor(m, donor, err)) return false;
    report.selection.source_validated = true;
  }
  const auto leaf_sets_before = m.leaf_sets.size();
  fragment_work_view work{report.work};
  staged_fragment staged{};
  report.local_staged = stage_selected_subdag(m, donor, source_edge, report.selection, staged, metrics, work, err);
  if (!report.local_staged) return false;
  if (!retain_staged_fragment(m, staged, leaf_sets_before, metrics, work, report.retained,
                              report.intent_index, report.intent_count, err)) return false;
  m.okay = true; account.succeeded = true;
  return true;
}

bool merge_dag::try_reconcile_subdag_contexts(retained_subdag_reconcile_report& report, error& err) noexcept {
  report = {};
  retained_reconcile_account account{report, err};
  if (!usable()) return fail(err, errc::invalid_graph, 0, "merge owner is uninitialized or poisoned");
  auto& m = *impl_;
  report.attempted = true;
  report.intent_count = m.retained_roots.size(); report.prefix_nodes = m.nodes.size();
  if (!metrics.graphs_added || m.universe == none) {
    if (!m.begin_mutation(err)) return false;
    return fail(err, errc::invalid_graph, 0, "retained reconciliation requires a seeded complete merge owner");
  }
  if (!retained_subdag_status().dirty) {
    // No new intent or canonical context can add an attachment. This also
    // handles a freshly seeded owner with no retained roots at all.
    report.ready = true; err = {}; account.succeeded = true;
    return true;
  }
  {
    add_timer preflight{report.preflight_ns};
    // No source graph, scratch plan or target mutation is needed to discover
    // contexts. A WAITING result cannot commit another root's ready prefix.
    for (uint64_t i = 0; i < report.intent_count; ++i) {
      const auto& root = m.retained_roots[i];
      if (root.matched && root.prefix_nodes == report.prefix_nodes) continue;
      accumulate(report.preflight_root_visits);
      uint64_t matches{};
      const auto begin = root.matched ? root.prefix_nodes : uint64_t{1};
      for (uint64_t parent = begin; parent < report.prefix_nodes; ++parent) {
        accumulate(report.preflight_node_scans);
        if (m.nodes[parent].kind != node_kind::inner) continue;
        const merge_edge edge{parent, root.canonical_root, root.weight, 1};
        if (m.edge_clade(edge, report.preflight_partition_probes) == none) continue;
        if (m.leaf_sets[m.nodes[parent].leaves].count <= m.leaf_sets[m.nodes[root.canonical_root].leaves].count) {
          if (!m.begin_mutation(err)) return false;
          return fail(err, errc::unsupported, parent, "retained matching context must strictly decrease the sample set");
        }
        accumulate(report.preflight_matches); ++matches;
      }
      if (!root.matched && !matches) {
        if (!report.waiting_intents) report.first_waiting = i;
        ++report.waiting_intents;
      }
    }
  }
  if (report.waiting_intents) {
    report.waiting = true; err = {}; account.succeeded = true;
    return true;
  }
  if (!m.begin_mutation(err)) return false;
  fragment_work_view work{report.work};
  for (uint64_t i = 0; i < report.intent_count; ++i) {
    auto& root = m.retained_roots[i];
    if (root.matched && root.prefix_nodes == report.prefix_nodes) continue;
    const staged_fragment staged{root.canonical_root, root.source_root, root.weight};
    if (!attach_fragment(m, staged, report.prefix_nodes, metrics, work, err,
                          root.matched ? root.prefix_nodes : uint64_t{1}, !root.matched)) return false;
    if (!root.matched) { root.matched = true; ++m.retained_matched; }
    root.prefix_nodes = report.prefix_nodes; ++report.processed_intents;
  }
  if (!fragment_statistics(m, m.leaf_sets.size(), metrics, work, err)) return false;
  m.retained_reconciled_intents = report.intent_count;
  m.retained_reconciled_prefix = report.prefix_nodes;
  report.ready = true; m.okay = true; err = {}; account.succeeded = true;
  return true;
}

bool merge_dag::snapshot(graph& result, const load_options& options, error& err) const noexcept {
  return snapshot_impl(result, options, nullptr, err);
}

bool merge_dag::snapshot_prepared(graph& result, const load_options& options,
                                  snapshot_plan_report& report, error& err) const noexcept {
  report = {};
  return snapshot_impl(result, options, &report, err);
}

bool merge_dag::snapshot_impl(graph& result, const load_options& options,
                              snapshot_plan_report* report, error& err) const noexcept {
  snapshot_plan_account observed{report, err};
  accumulate(metrics.snapshot_calls);
  auto invalid = [&](const char* message) {
    accumulate(metrics.snapshot_failures); return fail(err, errc::invalid_graph, 0, message);
  };
  if (!usable() || !metrics.graphs_added || !options.memory)
    return invalid("snapshot requires a nonempty usable merge owner");
  if (retained_subdag_status().dirty)
    return invalid("snapshot requires retained roots reconciled against the current canonical prefix");
  if (result.memory || result.finalized || result.nodes.size())
    return invalid("snapshot destination must be a fresh graph");
  if (options.root_boundary.storage || options.root_boundary.genome.id || options.root_boundary.genome.count) {
    accumulate(metrics.snapshot_failures);
    return fail(err, errc::unsupported, 0, "merge snapshots require an ordinary reference UA");
  }
  auto& m = *impl_;
  snapshot_account account{metrics, m.leaf_storage, result};
  auto& cached = m.prepared_snapshot;
  snapshot_layout_cleanup layout_cleanup{cached, report};
  // Only the optional path uses MERGE workspace. Legacy snapshots retain their
  // original destination-bound scratch and accounting/lifetime behavior.
  auto& workspace = report ? m.memory : *options.memory;
  buffer<uint64_t> uncached_order{workspace, true};
  buffer<snapshot_edge> uncached_active{workspace, true};
  auto& order = report ? cached.order : uncached_order;
  auto& active = report ? cached.active : uncached_active;
  buffer<uint64_t> remap{workspace, true};
  buffer<uint64_t> genome_ranks{workspace, true}, partition_ranks{workspace, true};
  buffer<uint64_t> sort_workspace{workspace, true};
  buffer<uint8_t> has_parent{workspace, true};
  uint64_t internal_count{}, sample_count{}, base_plan_bytes{}, mutation_count{};
  auto prepare_layout = [&]() noexcept -> bool {
  {
    snapshot_timer timer{metrics.snapshot_order_ns, report ? &report->order_ns : nullptr};
    auto observe_base = [&] {
      base_plan_bytes = ((report ? 0 : order.capacity()) + remap.capacity()) * sizeof(uint64_t) + has_parent.capacity();
      if (base_plan_bytes > metrics.snapshot_plan_bytes) metrics.snapshot_plan_bytes = base_plan_bytes;
    };
    if (m.nodes.size() > __SIZE_MAX__ || m.nodes.size() > uint64_t(__INT64_MAX__))
      return fail(err, errc::overflow, 0, "snapshot node plan size overflow");
    const auto order_ready = order.resize(size_t(m.nodes.size()), err); observe_base();
    if (!order_ready) return false;
    const auto remap_ready = remap.resize(size_t(m.nodes.size()), err); observe_base();
    if (!remap_ready) return false;
    const auto parent_ready = has_parent.resize(size_t(m.nodes.size()), err); observe_base();
    if (!parent_ready) return false;
    if (m.nodes[0].kind != node_kind::ua) return fail(err, errc::invalid_graph, 0, "invalid merged UA ordering key");
    for (uint64_t i = 1; i < m.nodes.size(); ++i) {
      if (m.nodes[i].kind == node_kind::inner) ++internal_count;
      else if (m.nodes[i].kind == node_kind::leaf) ++sample_count;
      else return fail(err, errc::invalid_graph, i, "invalid merged node kind");
    }
    if (sample_count != m.sample_ranks.size() || sample_count != m.samples.size() || sample_count != m.texts.size())
      return fail(err, errc::invalid_graph, 0, "merged leaf ranks do not cover the sample universe");
    for (size_t i = 0; i < order.size(); ++i) order[i] = remap[i] = none;
    order[0] = 0; uint64_t inner{};
    for (uint64_t i = 1; i < m.nodes.size(); ++i) {
      const auto& n = m.nodes[i];
      if (n.genome >= m.genomes.size() || n.partition >= m.partitions.size())
        return fail(err, errc::invalid_graph, i, "invalid merged ordering key");
      if (n.kind == node_kind::inner) {
        order[size_t(inner+1)] = i; remap[size_t(i)] = inner++;
        accumulate(metrics.snapshot_internal_nodes); continue;
      }
      if (n.sample >= m.sample_ranks.size() || n.leaves >= m.leaf_sets.size())
        return fail(err, errc::invalid_graph, i, "invalid merged leaf rank key");
      const auto rank = m.sample_ranks[size_t(n.sample)];
      const auto& partition = m.partitions[n.partition]; leaf_set_handle singleton{};
      if (rank >= sample_count || partition.count != 1 || partition.begin >= m.sequence_values.size() ||
          m.sequence_values[partition.begin] != n.leaves ||
          !m.leaf_storage.singleton(rank, singleton, err) || !m.leaf_storage.exact_equal(m.leaf_sets[n.leaves], singleton))
        return fail(err, errc::invalid_graph, i, "merged leaf does not have its ranked singleton partition");
      const auto destination = internal_count + 1 + rank;
      if (destination >= order.size() || order[size_t(destination)] != none)
        return fail(err, errc::invalid_graph, i, "duplicate or invalid merged leaf placement");
      order[size_t(destination)] = i; accumulate(metrics.snapshot_leaf_placements);
    }
    if (inner != internal_count) return fail(err, errc::invalid_graph, 0, "incomplete merged internal placement");
    for (size_t i = 0; i < order.size(); ++i) if (order[i] == none)
      return fail(err, errc::invalid_graph, i, "incomplete merged canonical placement");
  }
  {
    snapshot_timer timer{metrics.snapshot_key_ns, report ? &report->key_ns : nullptr};
    buffer<uint64_t> refs{workspace, true}; buffer<uint8_t> eligible{workspace, true};
    if (!refs.resize(size_t(internal_count), err)) return false;
    bool one_genome = true;
    for (size_t i = 0; i < refs.size(); ++i) {
      refs[i] = m.nodes[order[i+1]].genome;
      if (i && refs[i] != refs[0]) one_genome = false;
    }
    auto record_keys = [&](const snapshot_detail::rank_metrics& stats, bool genome, uint64_t caller_bytes) {
      auto& references = genome ? metrics.snapshot_genome_key_references : metrics.snapshot_partition_key_references;
      auto& eligible_refs = genome ? metrics.snapshot_genome_key_eligible_references : metrics.snapshot_partition_key_eligible_references;
      auto& candidate_keys = genome ? metrics.snapshot_genome_key_candidate_keys : metrics.snapshot_partition_key_candidate_keys;
      auto& candidate_refs = genome ? metrics.snapshot_genome_key_candidate_references : metrics.snapshot_partition_key_candidate_references;
      auto& coverage_rejections = genome ? metrics.snapshot_genome_key_coverage_rejections : metrics.snapshot_partition_key_coverage_rejections;
      auto& selected = genome ? metrics.snapshot_genome_key_selected_keys : metrics.snapshot_partition_key_selected_keys;
      auto& selected_refs = genome ? metrics.snapshot_genome_key_selected_references : metrics.snapshot_partition_key_selected_references;
      auto& comparisons = genome ? metrics.snapshot_genome_key_comparisons : metrics.snapshot_partition_key_comparisons;
      accumulate(references, stats.references); accumulate(eligible_refs, stats.eligible_references);
      accumulate(candidate_keys, stats.candidate_keys); accumulate(candidate_refs, stats.candidate_references);
      accumulate(coverage_rejections, stats.coverage_rejections);
      accumulate(selected, stats.selected_keys); accumulate(selected_refs, stats.selected_references);
      accumulate(comparisons, stats.key_comparisons);
      const auto payload = caller_bytes + stats.payload_bytes;
      if (payload > metrics.snapshot_key_plan_bytes) metrics.snapshot_key_plan_bytes = payload;
      if (base_plan_bytes + payload > metrics.snapshot_plan_bytes) metrics.snapshot_plan_bytes = base_plan_bytes + payload;
    };
    snapshot_detail::rank_metrics genome_stats{};
    bool ranked_genomes = true;
    if (one_genome) {
      // No key ordering is needed inside a single identity group, and each
      // canonical (genome,partition) pair occurs only once. Do not construct
      // ordinals that neither genome nor partition comparisons can consume.
      genome_stats.references = genome_stats.eligible_references = refs.size();
    } else ranked_genomes = snapshot_detail::rank_reused(refs.data(), nullptr, refs.size(), workspace,
        genome_ranks, genome_stats, [&](uint64_t a, uint64_t b, int& compared, error& failure) {
          bool valid = true; compared = m.compare_genome(a, b, account.key, valid, failure); return valid;
        }, err, true);
    record_keys(genome_stats, true, refs.capacity() * sizeof(uint64_t));
    if (!ranked_genomes) return false;
    if (genome_stats.selected_keys > 1) {
      if (genome_ranks.size() != refs.size())
        return fail(err, errc::invalid_graph, 0, "incomplete snapshot genome ranks");
      if (!eligible.resize(refs.size(), err)) return false;
      for (size_t i = 0; i < refs.size(); ++i) {
        refs[i] = m.nodes[order[i+1]].partition;
        eligible[i] = genome_ranks[i] != snapshot_detail::unranked;
      }
      snapshot_detail::rank_metrics partition_stats{};
      const auto ranked_partitions = snapshot_detail::rank_reused(refs.data(), eligible.data(), refs.size(), workspace,
        partition_ranks, partition_stats, [&](uint64_t a, uint64_t b, int& compared, error&) {
          compared = m.compare_partition(a, b); return true;
        }, err, true);
      record_keys(partition_stats, false, (refs.capacity() + genome_ranks.capacity()) * sizeof(uint64_t) + eligible.capacity());
      if (!ranked_partitions) return false;
      if (!partition_ranks.empty() && partition_ranks.size() != refs.size())
        return fail(err, errc::invalid_graph, 0, "incomplete snapshot partition ranks");
    } else {
      // One repeated genome can only compare with itself (the identity fast
      // path) or an unranked key. Canonical nodes in that one group already
      // have distinct partitions, so partition ranking cannot help either.
      genome_ranks = buffer<uint64_t>{workspace, true};
      accumulate(metrics.snapshot_partition_key_references, internal_count);
    }
    // Rank outputs own their storage; references are no longer borrowed after
    // both builders return. Reuse these exact ID slots without a new allocation.
    if (internal_count > 1) sort_workspace = static_cast<buffer<uint64_t>&&>(refs);
  }
  {
    snapshot_timer timer{metrics.snapshot_order_ns, report ? &report->order_ns : nullptr};
    const auto sort_plan = base_plan_bytes +
      (sort_workspace.capacity() + genome_ranks.capacity() + partition_ranks.capacity()) * sizeof(uint64_t);
    if (sort_plan > metrics.snapshot_plan_bytes) metrics.snapshot_plan_bytes = sort_plan;
    snapshot_detail::order_metrics sort_stats{};
    const auto ordered = snapshot_detail::merge_ids(order.data() + 1, size_t(internal_count),
      sort_workspace.data(), sort_workspace.size(), sort_stats,
      [&](uint64_t a, uint64_t b, int& compared, error& failure) {
      const auto& x = m.nodes[a]; const auto& y = m.nodes[b];
      // This remains the original key-reference map until sorting completes.
      const auto ai = size_t(remap[size_t(a)]), bi = size_t(remap[size_t(b)]);
      compared = 0;
      if (x.genome == y.genome) accumulate(metrics.snapshot_genome_identity_comparisons);
      else if (!genome_ranks.empty() && genome_ranks[ai] != snapshot_detail::unranked && genome_ranks[bi] != snapshot_detail::unranked) {
        accumulate(metrics.snapshot_genome_cached_comparisons);
        compared = genome_ranks[ai] == genome_ranks[bi] ? 0 : genome_ranks[ai] < genome_ranks[bi] ? -1 : 1;
      } else {
        accumulate(metrics.snapshot_genome_direct_comparisons);
        bool valid = true;
        compared = m.compare_genome(x.genome, y.genome, account.order, valid, failure);
        if (!valid) return false;
      }
      if (compared) return true;
      if (x.partition == y.partition) accumulate(metrics.snapshot_partition_identity_comparisons);
      else if (!partition_ranks.empty() && partition_ranks[ai] != snapshot_detail::unranked && partition_ranks[bi] != snapshot_detail::unranked) {
        accumulate(metrics.snapshot_partition_cached_comparisons);
        compared = partition_ranks[ai] == partition_ranks[bi] ? 0 : partition_ranks[ai] < partition_ranks[bi] ? -1 : 1;
      } else {
        accumulate(metrics.snapshot_partition_direct_comparisons); compared = m.compare_partition(x.partition, y.partition);
      }
      return true;
    }, err);
    accumulate(metrics.snapshot_sort_calls, sort_stats.calls);
    if (report) accumulate(report->sort_calls, sort_stats.calls);
    accumulate(metrics.snapshot_sort_passes, sort_stats.passes);
    accumulate(metrics.snapshot_sort_comparisons, sort_stats.comparisons);
    accumulate(metrics.snapshot_sort_primary_writes, sort_stats.primary_writes);
    accumulate(metrics.snapshot_sort_auxiliary_writes, sort_stats.auxiliary_writes);
    accumulate(metrics.snapshot_sort_copyback_writes, sort_stats.copyback_writes);
    if (sort_stats.workspace_bytes > metrics.snapshot_sort_workspace_bytes)
      metrics.snapshot_sort_workspace_bytes = sort_stats.workspace_bytes;
    if (!ordered) return false;
    for (size_t i = 0; i < order.size(); ++i) remap[size_t(order[i])] = i;
  }
  sort_workspace = buffer<uint64_t>{workspace, true};
  genome_ranks = buffer<uint64_t>{workspace, true}; partition_ranks = buffer<uint64_t>{workspace, true};
  {
    snapshot_timer timer{metrics.snapshot_clade_ns, report ? &report->clade_ns : nullptr};
    for (uint64_t i = 0; i < m.edges.size(); ++i) if (m.edges[i].parent) has_parent[size_t(m.edges[i].child)] = 1;
    if (m.edges.size() > __SIZE_MAX__ || !active.reserve(size_t(m.edges.size()), err)) return false;
    const auto plan_bytes = base_plan_bytes + (report ? 0 : active.capacity() * sizeof(snapshot_edge));
    if (plan_bytes > metrics.snapshot_plan_bytes) metrics.snapshot_plan_bytes = plan_bytes;
    for (uint64_t i = 0; i < m.edges.size(); ++i) {
      const auto& e = m.edges[i];
      if (!e.parent && has_parent[size_t(e.child)]) continue;
      accumulate(metrics.snapshot_clade_searches);
      const auto clade = m.edge_clade(e, metrics.snapshot_clade_probes);
      if (clade == none) return fail(err, errc::invalid_graph, i, "merged child does not match a parent clade");
      accumulate(metrics.snapshot_clade_assignments);
      if (report) accumulate(report->clade_assignments);
      if (!active.push({i, remap[size_t(e.parent)], remap[size_t(e.child)], clade}, err)) return false;
    }
  }
  {
    snapshot_timer timer{metrics.snapshot_edge_sort_ns, report ? &report->edge_sort_ns : nullptr};
    ogi::heap_sort_in_place(active.begin(), active.end(), [](const snapshot_edge& x, const snapshot_edge& y) {
      if (x.parent != y.parent) return x.parent < y.parent;
      return x.clade != y.clade ? x.clade < y.clade : x.child < y.child;
    });
  }
  {
    snapshot_timer timer{metrics.snapshot_mutation_count_ns, report ? &report->mutation_count_ns : nullptr};
    for (const auto& e : active) {
      accumulate(metrics.snapshot_mutation_count_edges);
      if (report) accumulate(report->mutation_count_edges);
      if (!m.differences(m.edges[e.source], [&](int32_t, int32_t, int32_t) {
        if (mutation_count == __UINT64_MAX__) return fail(err, errc::overflow, 0, "snapshot mutation count overflow");
        ++mutation_count; accumulate(metrics.snapshot_mutation_count); return true;
      }, err, account.count)) return false;
    }
  }
  if (report) {
    // Publish the complete layout only after all preparation succeeded. Output
    // failures may keep it; partial preparation is discarded by layout_cleanup.
    cached.nodes = m.nodes.size(); cached.edges = m.edges.size();
    cached.mutations = mutation_count; cached.internal_count = internal_count;
    cached.valid = true; report->built = true;
  }
  return true;
  };
  {
    snapshot_observation_timer preparing{report ? &report->prepare_ns : nullptr};
    bool hit{};
    if (report) {
      report->attempted = true;
      report->source_nodes = m.nodes.size(); report->source_edges = m.edges.size();
      hit = cached.valid && cached.nodes == m.nodes.size() && cached.edges == m.edges.size();
      report->hit = hit;
      if (!hit) {
        report->invalidated = cached.valid;
        cached.clear();
      }
    }
    if (hit) {
      internal_count = cached.internal_count; sample_count = m.samples.size();
      mutation_count = cached.mutations;
    } else if (!prepare_layout()) return false;
    if (report) {
      report->active_edges = active.size(); report->mutations = mutation_count;
      // No MERGE build scratch overlaps fresh destination emission/transfer.
      remap = buffer<uint64_t>{workspace, true};
      has_parent = buffer<uint8_t>{workspace, true};
    }
  }
  {
    snapshot_timer timer{metrics.snapshot_emit_ns, report ? &report->emit_ns : nullptr};
    uint64_t string_count = m.reference.size();
    for (uint64_t i = internal_count + 1; i < m.nodes.size(); ++i)
      if (!checked_add(string_count, m.texts[m.nodes[order[size_t(i)]].sample].count, string_count))
        return fail(err, errc::overflow, 0, "snapshot strings overflow");
    const graph_plan plan{.nodes = m.nodes.size(), .edges = active.size(), .mutations = mutation_count,
                          .alleles = mutation_count, .strings = string_count, .samples = sample_count};
    if (!result.initialize(plan, options, err)) return false;
    result.format = source_format::native;
    if (!m.reference.empty())
      ogi::copy(ogi::range{m.reference.begin(), m.reference.end()}, result.strings.iter_at(0));
    result.reference_sequence = {0, m.reference.size()};
    uint64_t string_offset = m.reference.size(), sample_offset{};
    for (size_t i = 0; i < order.size(); ++i) {
      const auto& source = m.nodes[order[i]]; auto& target = result.nodes[i];
      target.source_id = int64_t(i); target.kind = source.kind;
      if (source.kind != node_kind::leaf) continue;
      const auto& text = m.texts[source.sample];
      target.compat_sample_present = true; target.compat_sample = {string_offset, text.count};
      target.samples_begin = sample_offset; target.sample_count = 1;
      result.samples[sample_offset++] = target.compat_sample;
      for (uint64_t j = 0; j < text.count; ++j) result.strings[string_offset++] = m.bytes[text.begin + j];
    }
    options.memory->note_copy(string_count);
  }
  uint64_t mutation_offset{};
  {
    snapshot_timer timer{metrics.snapshot_mutation_write_ns, report ? &report->mutation_write_ns : nullptr};
    for (size_t i = 0; i < active.size(); ++i) {
      const auto& planned = active[i];
      const auto& source = m.edges[planned.source]; auto& target = result.edges[i];
      target = {.source_id = int64_t(i), .parent = planned.parent,
                .child = planned.child, .clade = planned.clade,
                .mutation_begin = mutation_offset, .weight = source.weight};
      accumulate(metrics.snapshot_mutation_write_edges);
      if (report) accumulate(report->mutation_write_edges);
      if (!m.differences(source, [&](int32_t position, int32_t parent, int32_t child) {
        if (mutation_offset >= mutation_count) return fail(err, errc::invalid_graph, i, "snapshot mutation plan changed during emission");
        result.mutations[mutation_offset] = {.position = position, .parent = parent,
                                            .alleles_begin = mutation_offset, .allele_count = 1};
        result.alleles[mutation_offset++] = child; ++target.mutation_count; accumulate(metrics.snapshot_mutation_write); return true;
      }, err, account.write)) return false;
    }
    if (mutation_offset != mutation_count) return fail(err, errc::invalid_graph, 0, "snapshot mutation count/write mismatch");
  }
  if (m.genome_storage.mode() == genome_mode::shared && result.genome_storage.mode() == genome_mode::shared) {
    // Legacy temporary plans retire here. Prepared layouts remain MERGE-owned;
    // neither their IDs nor this fresh destination transfer map may be moved
    // into an output or reused as destination-bound handles for another output.
    if (!report) active = buffer<snapshot_edge>{workspace, true};
    remap = buffer<uint64_t>{workspace, true};
    has_parent = buffer<uint8_t>{workspace, true};
    snapshot_detail::shared_genome_transfer transfer{};
    snapshot_transfer_cleanup cleanup{metrics, transfer, report};
    {
      snapshot_transfer_account transferred{metrics, transfer, report ? 0 : order.capacity() * sizeof(uint64_t), report};
      if (!transfer.prepare(m.genome_storage, result.genome_storage, err)) return false;
      for (size_t i = 0; i < order.size(); ++i) {
        const auto source = order[i];
        const auto handle = source ? m.genomes[m.nodes[source].genome].value : genome_handle{};
        if (!transfer.import(handle, result.nodes[i].genome, err)) return false;
      }
    }
    if (!report) order = buffer<uint64_t>{workspace, true};
    uint64_t seed_checks{};
    bool finalized{};
    {
      snapshot_observation_timer finalizing{report ? &report->finalize_ns : nullptr};
      finalized = snapshot_detail::finalize_shared_snapshot(result, options, transfer, err, &seed_checks);
    }
    accumulate(metrics.snapshot_seed_check_ns, seed_checks);
    if (report) accumulate(report->seed_check_ns, seed_checks);
    if (!finalized) return false;
  } else {
    snapshot_observation_timer finalizing{report ? &report->finalize_ns : nullptr};
    if (!finalize_graph(result, options, err)) return false;
  }
  account.succeeded = true; observed.succeeded = true;
  return true;
}

}  // namespace ogi_phylo
