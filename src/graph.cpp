#include <ogi_phylo/graph.hpp>
#include <ogi_phylo/leaf_set.hpp>
#include "graph_internal.hpp"
#include "genome_transfer.hpp"
#include <sys/mman.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>

namespace ogi_phylo {

storage_pool::~storage_pool() {
  if (arena_) munmap(arena_, cdra_type::arena_size);
  if (memory_) memory_->deallocate(metadata_);
}
bool storage_pool::initialize(memory_budget& memory, storage_backend backend, error& err) noexcept {
  if (memory_) return fail(err, errc::invalid_graph, 0, "storage pool initialized twice");
  memory_ = &memory; backend_ = backend;
  if (backend == storage_backend::chain) return true;
  metadata_ = memory.allocate(cdra_type::metadata_size, err);
  if (!metadata_) return false;
  arena_ = mmap(nullptr, cdra_type::arena_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (arena_ == MAP_FAILED) {
    arena_ = nullptr;
    return fail(err, errc::resource_limit, 0, "CDRA virtual arena mapping failed");
  }
  if (!cdra_.initialize(static_cast<ogi::byte*>(arena_), cdra_type::arena_size, metadata_, cdra_type::metadata_size))
    return fail(err, errc::invalid_graph, 0, "CDRA initialization failed");
  metrics.metadata_bytes = cdra_type::metadata_size;
  metrics.virtual_bytes = cdra_type::arena_size;
  return true;
}
bool storage_pool::acquire(uint64_t bytes, storage_block& block, error& err) noexcept {
  if (!bytes || !memory_) return fail(err, errc::invalid_graph, 0, "invalid backing request");
  if (backend_ == storage_backend::chain) {
    if (bytes > __SIZE_MAX__) return fail(err, errc::overflow, 0, "backing size overflow");
    block.data = memory_->allocate(size_t(bytes), err);
    if (!block.data) return false;
    block.bytes = bytes;
  } else {
    unsigned order = 0;
    uint64_t capacity = cdra_type::leaf_size;
    while (capacity < bytes && order < cdra_type::height) { capacity *= 2; ++order; }
    if (capacity < bytes) return fail(err, errc::resource_limit, 0, "CDRA table exceeds arena capacity");
    if (!memory_->charge(capacity, err)) return false;
    auto acquired = cdra_.try_acquire({order, order, order});
    if (!acquired) {
      memory_->uncharge(capacity);
      return fail(err, errc::resource_limit, 0, "CDRA backing exhausted");
    }
    block.token = *acquired; block.data = acquired->data; block.bytes = acquired->size;
  }
  metrics.planned_bytes += bytes;
  metrics.reserved_bytes += block.bytes;
  return true;
}
void storage_pool::release(storage_block& block) noexcept {
  if (!block.data) return;
  if (backend_ == storage_backend::chain) memory_->deallocate(block.data);
  else {
    (void)cdra_.release(block.token);
    memory_->uncharge(block.bytes);
  }
  block = {};
}
bool graph::initialize(const graph_plan& requested, const load_options& options, error& err) noexcept {
  if (!options.memory || !options.workers || options.workers > 256)
    return fail(err, errc::resource_limit, 0, "invalid memory or worker budget");
  if (!requested.nodes || requested.nodes > options.max_nodes || requested.edges > options.max_edges)
    return fail(err, errc::resource_limit, 0, "node or edge limit exceeded");
  if (!pool.initialize(*options.memory, options.storage, err)) return false;
  plan = requested;
  memory = options.memory;
  if (!genome_storage.initialize(*options.memory, pool, options.genomes, err, options.force_hash_collisions)) return false;
  if (!nodes.initialize(plan.nodes, pool, err) || !edges.initialize(plan.edges, pool, err) ||
      !mutations.initialize(plan.mutations, pool, err) || !alleles.initialize(plan.alleles, pool, err) ||
      !strings.initialize(plan.strings, pool, err) || !samples.initialize(plan.samples, pool, err) ||
      !annotations.initialize(plan.annotations, pool, err) || !outgoing.initialize(plan.edges, pool, err) ||
      !incoming.initialize(plan.edges, pool, err) || !topological.initialize(plan.nodes, pool, err)) return false;
  metrics.planned_bytes = pool.metrics.planned_bytes;
  metrics.reserved_bytes = pool.metrics.reserved_bytes;
  metrics.metadata_bytes = pool.metrics.metadata_bytes;
  metrics.virtual_bytes = pool.metrics.virtual_bytes;
  return true;
}
bool graph::text_equal(text_ref text, byte_view bytes) const noexcept {
  if (text.size != bytes.size || text.offset > strings.size() || text.size > strings.size() - text.offset) return false;
  for (uint64_t i = 0; i < text.size; ++i) if (strings[text.offset + i] != bytes.data[i]) return false;
  return true;
}

namespace {
bool valid_text(const graph& g, text_ref text) noexcept {
  return text.offset <= g.strings.size() && text.size <= g.strings.size() - text.offset;
}
struct adjacency_item { uint64_t clade, edge; };
bool adjacency_less(adjacency_item a, adjacency_item b) {
  return a.clade < b.clade || (a.clade == b.clade && a.edge < b.edge);
}
void sort_adjacency(adjacency_item* values, size_t count) {
  auto sift = [&](size_t start, size_t end) {
    size_t root = start;
    while (root < end / 2) {
      size_t child = root * 2 + 1;
      if (child + 1 < end && adjacency_less(values[child], values[child + 1])) ++child;
      if (!adjacency_less(values[root], values[child])) break;
      auto tmp = values[root]; values[root] = values[child]; values[child] = tmp;
      root = child;
    }
  };
  for (size_t i = count / 2; i-- > 0;) sift(i, count);
  for (size_t end = count; end > 1; --end) {
    auto tmp = values[0]; values[0] = values[end - 1]; values[end - 1] = tmp;
    sift(0, end - 1);
  }
}
int reference_base(uint8_t ch) {
  switch (ch) {
    case 'A': case 'a': return 0;
    case 'C': case 'c': return 1;
    case 'G': case 'g': return 2;
    case 'T': case 't': return 3;
    default: return 0; // Explicit larch-compatible projection; raw reference is retained.
  }
}
bool validate_boundary(const graph& g, const root_genome_boundary& boundary,
                       genome_work* work, error& err) noexcept {
  if (!boundary.storage) {
    if (boundary.genome.id || boundary.genome.count)
      return fail(err, errc::invalid_graph, 0, "root boundary handle needs its owning store");
    return true;
  }
  genome_difference_cursor cursor{};
  if (!boundary.storage->begin_difference({}, boundary.genome, cursor, err)) return false;
  genome_difference entry{};
  int32_t previous{}; uint64_t count{};
  while (boundary.storage->next_difference(cursor, entry, work)) {
    if (entry.position <= previous || uint64_t(entry.position) > g.reference_sequence.size ||
        !entry.right_present || entry.right_base < 0 || entry.right_base > 3 ||
        entry.right_base == reference_base(g.strings[g.reference_sequence.offset + uint64_t(entry.position - 1)]))
      return fail(err, errc::invalid_graph, count, "root boundary must use canonical original-reference states");
    previous = entry.position; ++count;
  }
  if (count != boundary.genome.count)
    return fail(err, errc::invalid_graph, 0, "root boundary entry count changed");
  return true;
}
bool validate_root_genome(const graph& g, const load_options& options,
                          genome_work* work, error& err) noexcept {
  const auto& boundary = options.root_boundary;
  if (!validate_boundary(g, boundary, work, err)) return false;
  int order{};
  const auto* storage = boundary.storage ? boundary.storage : &g.genome_storage;
  if (!storage->compare(boundary.genome, g.genome_storage,
                        g.nodes[g.root].genome, order, err, work)) return false;
  if (order) return fail(err, errc::invalid_graph, g.root, boundary.storage
    ? "universal ancestor genome differs from the fixed boundary"
    : "universal ancestor genome must be the reference");
  return true;
}
bool import_boundary(graph& g, const load_options& options,
                     genome_handle& root, error& err) noexcept {
  const auto& boundary = options.root_boundary;
  if (!validate_boundary(g, boundary, nullptr, err)) return false;
  if (!boundary.storage) { root = {}; return true; }
  // materialize()/mixed-mode import_from() charge the SOURCE copy ledger.
  // Boundary queries instead use a read-only cursor and destination scratch.
  if (boundary.genome.count > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "root boundary import workspace overflow");
  buffer<genome_entry> entries{*options.memory, true};
  if (!entries.reserve(size_t(boundary.genome.count), err)) return false;
  auto cursor = boundary.storage->begin(boundary.genome); genome_entry entry{};
  while (boundary.storage->next(cursor, entry)) if (!entries.push(entry, err)) return false;
  return g.genome_storage.from_entries(entries.data(), entries.size(), root, err);
}
bool apply_edge(const graph& g, const edge& e, buffer<genome_entry>& genome, error& err) {
  const auto& parent = g.nodes[e.parent];
  if (!g.genome_storage.materialize(parent.genome, genome, err)) return false;
  for (uint64_t j = 0; j < e.mutation_count; ++j) {
    const auto& mut = g.mutations[e.mutation_begin + j];
    if (mut.position <= 0 || uint64_t(mut.position) > g.reference_sequence.size || mut.parent < 0 || mut.parent > 3)
      return fail(err, errc::invalid_graph, e.mutation_begin + j, "mutation position or nucleotide out of range");
    for (uint64_t k = 0; k < mut.allele_count; ++k)
      if (g.alleles[mut.alleles_begin + k] < 0 || g.alleles[mut.alleles_begin + k] > 3)
        return fail(err, errc::invalid_graph, e.mutation_begin + j, "mutant nucleotide out of range");
    int32_t base = mut.allele_count ? g.alleles[mut.alleles_begin] : 0;
    size_t lo = 0, hi = genome.size();
    while (lo < hi) { size_t mid = lo + (hi - lo) / 2; if (genome[mid].position < mut.position) lo = mid + 1; else hi = mid; }
    bool present = lo < genome.size() && genome[lo].position == mut.position;
    auto ref = reference_base(g.strings[g.reference_sequence.offset + uint64_t(mut.position - 1)]);
    if (base == ref) {
      if (present) {
        for (size_t k = lo + 1; k < genome.size(); ++k) genome[k - 1] = genome[k];
        genome.pop();
      }
    } else if (present) genome[lo].base = base;
    else {
      auto old_size = genome.size();
      if (!genome.push({mut.position, base}, err)) return false;
      for (size_t k = old_size; k > lo; --k) genome[k] = genome[k - 1];
      genome[lo] = {mut.position, base};
    }
  }
  return true;
}
}

namespace {
bool finalize_graph_impl(graph& g, const load_options& options, error& err,
                         const snapshot_detail::shared_genome_transfer* seeds,
                         uint64_t* seed_check_ns) noexcept {
  auto start = clock_ns();
  if (g.finalized) return fail(err, errc::invalid_graph, 0, "graph finalized twice");
  if (!options.memory || !g.nodes.size() || !valid_text(g, g.reference_sequence) || !g.reference_sequence.size)
    return fail(err, errc::invalid_graph, 0, "graph requires a nonempty reference sequence");
  if (!valid_text(g, g.reference_id) || !valid_text(g, g.newick))
    return fail(err, errc::invalid_graph, 0, "invalid reference text range");
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    auto& n = g.nodes[i];
    if (!valid_text(g, n.label) || !valid_text(g, n.compat_sample) || n.samples_begin > g.samples.size() || n.sample_count > g.samples.size() - n.samples_begin ||
        n.annotations_begin > g.annotations.size() || n.annotation_count > g.annotations.size() - n.annotations_begin)
      return fail(err, errc::invalid_graph, i, "invalid node payload range");
    n.incoming_count = n.outgoing_count = 0;
  }
  for (uint64_t i = 0; i < g.samples.size(); ++i) if (!valid_text(g, g.samples[i])) return fail(err, errc::invalid_graph, i, "invalid sample text range");
  for (uint64_t i = 0; i < g.annotations.size(); ++i) if (!valid_text(g, g.annotations[i])) return fail(err, errc::invalid_graph, i, "invalid annotation text range");
  for (uint64_t i = 0; i < g.mutations.size(); ++i) {
    const auto& m = g.mutations[i];
    if (!valid_text(g, m.chromosome) || m.alleles_begin > g.alleles.size() || m.allele_count > g.alleles.size() - m.alleles_begin)
      return fail(err, errc::invalid_graph, i, "invalid mutation payload range");
    if (m.position <= 0 || uint64_t(m.position) > g.reference_sequence.size || m.parent < 0 || m.parent > 3 ||
        (m.has_reference && (m.reference < 0 || m.reference > 3)))
      return fail(err, errc::invalid_graph, i, "mutation position or nucleotide out of range");
    for (uint64_t k = 0; k < m.allele_count; ++k)
      if (g.alleles[m.alleles_begin + k] < 0 || g.alleles[m.alleles_begin + k] > 3)
        return fail(err, errc::invalid_graph, i, "mutant nucleotide out of range");
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i];
    if (e.parent >= g.nodes.size() || e.child >= g.nodes.size() || e.parent == e.child ||
        e.mutation_begin > g.mutations.size() || e.mutation_count > g.mutations.size() - e.mutation_begin)
      return fail(err, errc::invalid_graph, i, "invalid edge endpoint or mutation range");
    ++g.nodes[e.parent].outgoing_count; ++g.nodes[e.child].incoming_count;
  }
  uint64_t out = 0, in = 0, roots = 0;
  buffer<uint64_t> out_cursor{*options.memory, true}, in_cursor{*options.memory, true}, degree{*options.memory, true};
  if (!out_cursor.resize(size_t(g.nodes.size()), err) || !in_cursor.resize(size_t(g.nodes.size()), err) || !degree.resize(size_t(g.nodes.size()), err)) return false;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    auto& n = g.nodes[i];
    n.outgoing_begin = out; n.incoming_begin = in;
    out_cursor[size_t(i)] = out; in_cursor[size_t(i)] = in; degree[size_t(i)] = n.incoming_count;
    out += n.outgoing_count; in += n.incoming_count;
    if (!n.incoming_count) { ++roots; g.root = i; n.kind = node_kind::ua; }
    else n.kind = n.outgoing_count ? node_kind::inner : node_kind::leaf;
    if (n.outgoing_count && n.sample_count) return fail(err, errc::invalid_graph, i, "sample annotation on non-leaf node");
  }
  if (roots != 1) return fail(err, errc::invalid_graph, 0, "graph must have exactly one root");
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i];
    g.outgoing[out_cursor[size_t(e.parent)]++] = i;
    g.incoming[in_cursor[size_t(e.child)]++] = i;
  }
  buffer<adjacency_item> sort_scratch{*options.memory, true};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (!sort_scratch.resize(size_t(n.outgoing_count), err)) return false;
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto e = g.outgoing[n.outgoing_begin + j];
      sort_scratch[size_t(j)] = {g.edges[e].clade, e};
    }
    if (sort_scratch.size() > 1) sort_adjacency(sort_scratch.data(), sort_scratch.size());
    uint64_t clade = 0;
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      if (sort_scratch[size_t(j)].clade != clade) {
        if (sort_scratch[size_t(j)].clade != clade + 1) return fail(err, errc::invalid_graph, i, "noncontiguous clade indices");
        ++clade;
      }
      if (!j && sort_scratch[0].clade != 0) return fail(err, errc::invalid_graph, i, "clades must begin at zero");
      g.outgoing[n.outgoing_begin + j] = sort_scratch[size_t(j)].edge;
    }
  }
  uint64_t head = 0, tail = 0;
  g.topological[tail++] = g.root;
  while (head < tail) {
    auto index = g.topological[head++];
    const auto& n = g.nodes[index];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto child = g.edges[g.outgoing[n.outgoing_begin + j]].child;
      if (!--degree[size_t(child)]) g.topological[tail++] = child;
    }
  }
  if (tail != g.nodes.size()) return fail(err, errc::invalid_graph, 0, "cycle or disconnected component");
  // Kahn's counters are all zero now; reuse them as per-parent child stamps.
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto child = g.edges[g.outgoing[n.outgoing_begin + j]].child;
      if (degree[size_t(child)] == i + 1)
        return fail(err, errc::invalid_graph, i, "duplicate child under one parent");
      degree[size_t(child)] = i + 1;
    }
  }
  g.metrics.validation_ns = clock_ns() - start;
  start = clock_ns();
  if (seeds) {
    struct seed_clock {
      uint64_t* elapsed;
      uint64_t started{clock_ns()};
      ~seed_clock() { if (elapsed) *elapsed = clock_ns() - started; }
    } timer{seed_check_ns};
    g.metrics.genome_ns = 0; // Transfer is measured separately, not reconstruction.
    if (!seeds->prepared() || !seeds->bound_to(g.genome_storage))
      return fail(err, errc::invalid_graph, 0, "snapshot genomes require a successful destination-bound transfer");
    if (seeds->imported_roots() != g.nodes.size())
      return fail(err, errc::invalid_graph, 0, "snapshot genome transfer does not cover every node");
    for (uint64_t i = 0; i < g.nodes.size(); ++i)
      if (!seeds->valid_destination(g.nodes[i].genome))
        return fail(err, errc::invalid_graph, i, "invalid transferred snapshot genome");
    if (!validate_root_genome(g, options, nullptr, err)) return false;
  } else {
    genome_handle root_genome{};
    if (!import_boundary(g, options, root_genome, err)) return false;
    buffer<genome_entry> current{*options.memory, true};
    for (uint64_t i = 0; i < g.nodes.size(); ++i) {
      auto index = g.topological[i]; auto& n = g.nodes[index];
      n.genome = {};
      if (index == g.root) { n.genome = root_genome; continue; }
      const auto& e = g.edges[g.incoming[n.incoming_begin]];
      if (g.genome_storage.mode() == genome_mode::copied) {
        if (!apply_edge(g, e, current, err) ||
            !g.genome_storage.from_entries(current.data(), current.size(), n.genome, err)) return false;
      } else {
        auto result = g.nodes[e.parent].genome;
        for (uint64_t j = 0; j < e.mutation_count; ++j) {
          const auto& m = g.mutations[e.mutation_begin + j];
          auto ref = reference_base(g.strings[g.reference_sequence.offset + uint64_t(m.position - 1)]);
          auto base = m.allele_count ? g.alleles[m.alleles_begin] : 0;
          if (!g.genome_storage.update(result, m.position, base, ref, result, err)) return false;
        }
        n.genome = result;
      }
    }
    g.metrics.genome_ns = clock_ns() - start;
  }
  g.metrics.planned_bytes = g.pool.metrics.planned_bytes;
  g.metrics.reserved_bytes = g.pool.metrics.reserved_bytes;
  g.metrics.metadata_bytes = g.pool.metrics.metadata_bytes;
  g.finalized = true;
  return true;
}
}  // namespace

bool finalize_graph(graph& g, const load_options& options, error& err) noexcept {
  return finalize_graph_impl(g, options, err, nullptr, nullptr);
}

bool snapshot_detail::finalize_shared_snapshot(graph& g, const load_options& options,
    const shared_genome_transfer& seeds, error& err, uint64_t* seed_check_ns) noexcept {
  if (seed_check_ns) *seed_check_ns = 0;
  return finalize_graph_impl(g, options, err, &seeds, seed_check_ns);
}

bool materialize_genome(const graph& g, uint64_t node_id, buffer<genome_entry>& result, error& err) noexcept {
  if (!g.finalized || node_id >= g.nodes.size())
    return fail(err, errc::invalid_graph, node_id, "genome access requires a finalized node");
  return g.genome_storage.materialize(g.nodes[node_id].genome, result, err);
}

namespace {
bool validation_structure(const graph& g, const load_options& options,
                           validation_metrics& metrics, error& err) noexcept {
  if (!g.finalized || !g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "semantic validation requires a finalized graph");
  if (!options.memory) return fail(err, errc::resource_limit, 0, "missing validation budget");
  if (g.nodes.size() >= __SIZE_MAX__ || g.edges.size() > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "validation workspace size overflow");
  if (g.root >= g.nodes.size() || !valid_text(g, g.reference_sequence) || !g.reference_sequence.size ||
      !valid_text(g, g.reference_id) || !valid_text(g, g.newick) ||
      g.outgoing.size() != g.edges.size() || g.incoming.size() != g.edges.size() ||
      g.topological.size() != g.nodes.size())
    return fail(err, errc::invalid_graph, 0, "invalid finalized graph metadata");
  for (uint64_t i = 0; i < g.samples.size(); ++i) if (!valid_text(g, g.samples[i]))
    return fail(err, errc::invalid_graph, i, "invalid sample text range");
  for (uint64_t i = 0; i < g.annotations.size(); ++i) if (!valid_text(g, g.annotations[i]))
    return fail(err, errc::invalid_graph, i, "invalid annotation text range");
  for (uint64_t i = 0; i < g.mutations.size(); ++i) {
    const auto& m = g.mutations[i];
    if (!valid_text(g, m.chromosome) || m.alleles_begin > g.alleles.size() ||
        m.allele_count > g.alleles.size() - m.alleles_begin || m.position <= 0 ||
        uint64_t(m.position) > g.reference_sequence.size || m.parent < 0 || m.parent > 3 ||
        (m.has_reference && (m.reference < 0 || m.reference > 3)))
      return fail(err, errc::invalid_graph, i, "invalid mutation payload");
    for (uint64_t j = 0; j < m.allele_count; ++j)
      if (g.alleles[m.alleles_begin + j] < 0 || g.alleles[m.alleles_begin + j] > 3)
        return fail(err, errc::invalid_graph, i, "invalid mutation allele");
  }
  buffer<uint64_t> degree{*options.memory, true};
  buffer<uint8_t> seen{*options.memory, true};
  if (!degree.resize(size_t(g.nodes.size()), err) || !seen.resize(size_t(g.edges.size()), err)) return false;
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i];
    if (e.parent >= g.nodes.size() || e.child >= g.nodes.size() || e.parent == e.child ||
        e.mutation_begin > g.mutations.size() || e.mutation_count > g.mutations.size() - e.mutation_begin)
      return fail(err, errc::invalid_graph, i, "invalid edge endpoint or mutation range");
    ++degree[size_t(e.child)];
  }
  bool tree = true; uint64_t outgoing{}, incoming{}, roots{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (!valid_text(g, n.label) || !valid_text(g, n.compat_sample) ||
        n.samples_begin > g.samples.size() || n.sample_count > g.samples.size() - n.samples_begin ||
        n.annotations_begin > g.annotations.size() || n.annotation_count > g.annotations.size() - n.annotations_begin ||
        n.outgoing_begin != outgoing || n.incoming_begin != incoming ||
        n.outgoing_count > g.edges.size() - outgoing || n.incoming_count > g.edges.size() - incoming ||
        n.incoming_count != degree[size_t(i)] || (n.outgoing_count && n.sample_count))
      return fail(err, errc::invalid_graph, i, "invalid node payload or adjacency range");
    if (!degree[size_t(i)]) {
      ++roots;
      if (i != g.root || n.kind != node_kind::ua)
        return fail(err, errc::invalid_graph, i, "invalid universal ancestor metadata");
    } else {
      if (n.kind != (n.outgoing_count ? node_kind::inner : node_kind::leaf))
        return fail(err, errc::invalid_graph, i, "node kind disagrees with its adjacency");
      if (degree[size_t(i)] != 1) tree = false;
    }
    uint64_t previous_clade{};
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto id = g.outgoing[outgoing + j];
      if (id >= g.edges.size() || (seen[size_t(id)] & 1) || g.edges[id].parent != i)
        return fail(err, errc::invalid_graph, i, "outgoing adjacency does not match edge records");
      seen[size_t(id)] |= 1;
      auto clade = g.edges[id].clade;
      if ((!j && clade) || (j && clade != previous_clade &&
          (previous_clade == __UINT64_MAX__ || clade != previous_clade + 1)))
        return fail(err, errc::invalid_graph, i, "invalid finalized clade ordering");
      if (j && clade == previous_clade) tree = false;
      previous_clade = clade;
    }
    for (uint64_t j = 0; j < n.incoming_count; ++j) {
      auto id = g.incoming[incoming + j];
      if (id >= g.edges.size() || (seen[size_t(id)] & 2) || g.edges[id].child != i)
        return fail(err, errc::invalid_graph, i, "incoming adjacency does not match edge records");
      seen[size_t(id)] |= 2;
    }
    outgoing += n.outgoing_count; incoming += n.incoming_count;
  }
  if (roots != 1 || outgoing != g.edges.size() || incoming != g.edges.size())
    return fail(err, errc::invalid_graph, 0, "invalid finalized graph roots or edge coverage");
  for (uint64_t i = 0; i < g.edges.size(); ++i) if (seen[size_t(i)] != 3)
    return fail(err, errc::invalid_graph, i, "edge missing from adjacency");
  // Verify the supplied topological array against actual indegrees; do not
  // trust finalized=true or edge/node counts as proof of a tree or a DAG.
  for (uint64_t ti = 0; ti < g.nodes.size(); ++ti) {
    auto id = g.topological[ti];
    if (id >= g.nodes.size() || degree[size_t(id)] || (!ti && id != g.root))
      return fail(err, errc::invalid_graph, ti, "invalid topological order, cycle or disconnected component");
    degree[size_t(id)] = __UINT64_MAX__;
    const auto& n = g.nodes[id];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto child = g.edges[g.outgoing[n.outgoing_begin + j]].child;
      if (!degree[size_t(child)] || degree[size_t(child)] == __UINT64_MAX__)
        return fail(err, errc::invalid_graph, child, "cycle or invalid topological order");
      --degree[size_t(child)];
    }
  }
  for (auto& value : degree) value = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      auto child = g.edges[g.outgoing[n.outgoing_begin + j]].child;
      if (degree[size_t(child)] == i + 1)
        return fail(err, errc::invalid_graph, i, "duplicate child under one parent");
      degree[size_t(child)] = i + 1;
    }
  }
  metrics.tree_fast_path = tree;
  metrics.nodes_checked = g.nodes.size(); metrics.edges_checked = g.edges.size();
  return true;
}
void validation_genome_metrics(validation_metrics& metrics, const genome_work& work) noexcept {
  metrics.genome_branch_visits = work.branch_visits; metrics.genome_leaf_visits = work.leaf_visits;
  metrics.genome_shared_subtrees_skipped = work.shared_subtrees_skipped;
  metrics.genome_shared_entries_skipped = work.shared_entries_skipped;
}
bool validation_genomes(const graph& g, const load_options& options, genome_work& work, error& err) noexcept {
  if (!validate_root_genome(g, options, &work, err)) return false;
  buffer<adjacency_item> writes{*options.memory, true};
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i]; writes.clear(); bool ordered = true;
    if (e.mutation_count > __SIZE_MAX__)
      return fail(err, errc::overflow, i, "mutation validation workspace overflow");
    if (!writes.reserve(size_t(e.mutation_count), err)) return false;
    uint64_t previous_position{};
    for (uint64_t j = 0; j < e.mutation_count; ++j) {
      auto id = e.mutation_begin + j; auto position = uint64_t(g.mutations[id].position);
      if (j && position <= previous_position) ordered = false;
      if (!writes.push({position, id}, err)) return false;
      previous_position = position;
    }
    if (!ordered) sort_adjacency(writes.data(), writes.size());
    size_t unique{};
    for (size_t j = 0; j < writes.size();) {
      auto last = j;
      while (last + 1 < writes.size() && writes[last + 1].clade == writes[j].clade) ++last;
      writes[unique++] = writes[last]; j = last + 1;
    }
    if (!writes.resize(unique, err)) return false;
    const auto child = g.nodes[e.child].genome;
    for (const auto& write : writes) {
      const auto& mutation = g.mutations[write.edge];
      auto expected = mutation.allele_count ? g.alleles[mutation.alleles_begin] : 0;
      auto ref = reference_base(g.strings[g.reference_sequence.offset + write.clade - 1]);
      bool present{}; int32_t actual{};
      if (!g.genome_storage.lookup(child, mutation.position, present, actual, err, &work)) return false;
      if (present != (expected != ref) || (present && actual != expected))
        return fail(err, errc::invalid_graph, i, "inconsistent genome across incoming edges");
    }
    genome_difference_cursor cursor{};
    if (!g.genome_storage.begin_difference(g.nodes[e.parent].genome, child, cursor, err)) return false;
    genome_difference difference{}; size_t at{};
    while (g.genome_storage.next_difference(cursor, difference, &work)) {
      while (at < writes.size() && writes[at].clade < uint64_t(difference.position)) ++at;
      if (at == writes.size() || writes[at].clade != uint64_t(difference.position))
        return fail(err, errc::invalid_graph, i, "inconsistent genome across incoming edges");
    }
  }
  return true;
}
bool validation_genomes_dense(const graph& g, const load_options& options, error& err) noexcept {
  if (!validate_root_genome(g, options, nullptr, err)) return false;
  buffer<genome_entry> candidate{*options.memory, true};
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i];
    if (!apply_edge(g, e, candidate, err)) return false;
    const auto& child = g.nodes[e.child];
    int same{};
    if (!g.genome_storage.compare(child.genome, child.genome, same, err)) return false;
    if (child.genome.count != candidate.size()) return fail(err, errc::invalid_graph, i, "inconsistent genome across incoming edges");
    auto cursor = g.genome_storage.begin(child.genome);
    genome_entry b{};
    for (const auto& a : candidate) {
      if (!g.genome_storage.next(cursor, b) || a.position != b.position || a.base != b.base)
        return fail(err, errc::invalid_graph, i, "inconsistent genome across incoming edges");
    }
  }
  return true;
}
} // namespace

bool validate_genome_consistency(const graph& g, const load_options& options, error& err) noexcept {
  validation_metrics metrics{}; genome_work work{};
  return validation_structure(g, options, metrics, err) && validation_genomes(g, options, work, err);
}
bool validate_semantics(const graph& g, const load_options& options, error& err, validation_metrics* statistics) noexcept {
  validation_metrics local{};
  if (statistics) *statistics = {};
  auto& metrics = statistics ? *statistics : local;
  genome_work work{};
  if (!validation_structure(g, options, metrics, err)) return false;
  bool genomes_okay = validation_genomes(g, options, work, err);
  validation_genome_metrics(metrics, work);
  if (!genomes_okay) return false;
  if (metrics.tree_fast_path) return true;
  // Validation is transient scratch, so a malloc-backed pool avoids reserving
  // another CDRA arena simply to validate a graph backed by either policy.
  storage_pool pool{}; leaf_set_store sets{};
  if (!pool.initialize(*options.memory, storage_backend::chain, err) ||
      !sets.initialize(*options.memory, pool, err, options.force_hash_collisions)) return false;
  buffer<leaf_set_handle> descendants{*options.memory, true};
  buffer<leaf_set_handle> operands{*options.memory, true};
  leaf_set_workspace workspace{*options.memory};
  if (!descendants.resize(size_t(g.nodes.size()), err)) return false;
  uint64_t max_operands{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    if (!n.outgoing_count) continue;
    uint64_t distinct{};
    if (!checked_add(g.edges[g.outgoing[n.outgoing_begin + n.outgoing_count - 1]].clade, 1, distinct))
      return fail(err, errc::overflow, i, "validation leaf-set operand count overflow");
    if (distinct > max_operands) max_operands = distinct;
  }
  if (max_operands > __SIZE_MAX__) return fail(err, errc::overflow, 0, "validation leaf-set workspace overflow");
  if (!operands.reserve(size_t(max_operands), err) ||
      (max_operands > 1 && !workspace.reserve(size_t(max_operands), err))) return false;
  uint64_t rank{};
  for (uint64_t i = 0; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf)
    if (!sets.singleton(rank++, descendants[size_t(i)], err)) return false;
  for (uint64_t ti = g.nodes.size(); ti-- > 0;) {
    auto id = g.topological[ti]; const auto& n = g.nodes[id];
    if (!n.outgoing_count) continue;
    operands.clear();
    leaf_set_handle clade_set{}; uint64_t previous = __UINT64_MAX__;
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      const auto& e = g.edges[g.outgoing[n.outgoing_begin + j]];
      auto child = descendants[size_t(e.child)];
      if (e.clade == previous) {
        if (!sets.exact_equal(clade_set, child))
          return fail(err, errc::invalid_graph, id, "clade alternatives have different leaf sets");
      } else {
        if (!operands.push(child, err)) return false;
        clade_set = child;
      }
      previous = e.clade;
    }
    leaf_set_handle combined{}; bool overlap{};
    if (!sets.unite_many(operands.data(), operands.size(), workspace, combined, overlap, err)) return false;
    if (overlap) return fail(err, errc::invalid_graph, id, "different clades overlap in leaf identities");
    descendants[size_t(id)] = combined;
  }
  metrics.leaf_set_nodes = sets.stored_nodes(); metrics.leaf_set_index_bytes = sets.index_bytes();
  metrics.leaf_union_visits = sets.metrics().union_node_visits;
  metrics.leaf_multiway_calls = sets.metrics().multiway_calls;
  metrics.leaf_multiway_operands = sets.metrics().multiway_operands;
  metrics.leaf_multiway_node_visits = sets.metrics().multiway_node_visits;
  metrics.leaf_multiway_new_branches = sets.metrics().multiway_new_branches;
  metrics.leaf_multiway_workspace_bytes = sets.metrics().multiway_workspace_bytes;
  return true;
}

bool validate_semantics_dense(const graph& g, const load_options& options, error& err, uint64_t max_matrix_bytes) noexcept {
  validation_metrics metrics{};
  if (!validation_structure(g, options, metrics, err) || !validation_genomes_dense(g, options, err)) return false;
  uint64_t leaf_count = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf) ++leaf_count;
  uint64_t words = (leaf_count + 63) / 64, cells{};
  if (!checked_mul(words, g.nodes.size(), cells) || cells > __SIZE_MAX__ / sizeof(uint64_t))
    return fail(err, errc::overflow, 0, "leaf-set validation workspace overflow");
  if (cells > max_matrix_bytes / sizeof(uint64_t))
    return fail(err, errc::resource_limit, 0, "dense validation oracle matrix exceeds its explicit bound");
  buffer<uint64_t> sets{*options.memory, true};
  if (!sets.resize(size_t(cells), err)) return false;
  uint64_t leaf_index = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) if (g.nodes[i].kind == node_kind::leaf) {
    if (words) sets[size_t(i * words + leaf_index / 64)] |= uint64_t{1} << (leaf_index % 64);
    ++leaf_index;
  }
  for (uint64_t ti = g.nodes.size(); ti-- > 0;) {
    auto ni = g.topological[ti]; const auto& n = g.nodes[ni];
    if (!n.outgoing_count) continue;
    uint64_t previous_child = __UINT64_MAX__, previous_clade = __UINT64_MAX__;
    for (uint64_t j = 0; j < n.outgoing_count; ++j) {
      const auto& e = g.edges[g.outgoing[n.outgoing_begin + j]];
      if (e.clade == previous_clade) {
        for (uint64_t w = 0; w < words; ++w)
          if (sets[size_t(previous_child * words + w)] != sets[size_t(e.child * words + w)])
            return fail(err, errc::invalid_graph, ni, "clade alternatives have different leaf sets");
      } else {
        for (uint64_t w = 0; w < words; ++w) {
          auto bits = sets[size_t(e.child * words + w)];
          if (sets[size_t(ni * words + w)] & bits) return fail(err, errc::invalid_graph, ni, "different clades overlap in leaf identities");
          sets[size_t(ni * words + w)] |= bits;
        }
      }
      previous_child = e.child; previous_clade = e.clade;
    }
  }
  return true;
}

namespace {
bool write_all(int fd, const char* data, size_t size, error& err) {
  while (size) {
    auto n = write(fd, data, size);
    if (n < 0) { if (errno == EINTR) continue; return fail(err, errc::io, 0, "dump write failed"); }
    if (!n) return fail(err, errc::io, 0, "dump write made no progress");
    data += n; size -= size_t(n);
  }
  return true;
}
bool emit_text(const graph& g, text_ref text, int fd, error& err) {
  static constexpr char hex[] = "0123456789abcdef";
  char out[4096]; size_t used = 0;
  for (uint64_t i = 0; i < text.size; ++i) {
    auto ch = g.strings[text.offset + i]; out[used++] = hex[ch >> 4]; out[used++] = hex[ch & 15];
    if (used == sizeof(out)) { if (!write_all(fd, out, used, err)) return false; used = 0; }
  }
  return write_all(fd, out, used, err);
}
}
bool dump_graph(const graph& g, int fd, error& err) noexcept {
  if (!g.finalized || !g.memory) return fail(err, errc::invalid_graph, 0, "dump requires a finalized graph");
  struct name_slot { uint64_t representative{}, count{}; bool occupied{}; };
  buffer<name_slot> generated_names{*g.memory, true};
  uint64_t unnamed = 0;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    auto text = n.compat_sample_present ? n.compat_sample : n.sample_count ? g.samples[n.samples_begin] : text_ref{};
    if (n.kind == node_kind::leaf && !text.size) ++unnamed;
  }
  if (unnamed && g.format == source_format::native) {
    size_t capacity = 1;
    if (unnamed > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "generated sample index overflow");
    while (capacity < unnamed * 2) {
      if (capacity > __SIZE_MAX__ / 2) return fail(err, errc::overflow, 0, "generated sample index overflow");
      capacity *= 2;
    }
    if (!generated_names.resize(capacity, err)) return false;
  }
  char line[256];
  if (!write_all(fd, "R\t", 2, err) || !emit_text(g, g.reference_sequence, fd, err) || !write_all(fd, "\n", 1, err)) return false;
  for (uint64_t i = 0; i < g.nodes.size(); ++i) {
    const auto& n = g.nodes[i];
    auto kind = n.kind == node_kind::ua ? "ua" : n.kind == node_kind::inner ? "inner" : "leaf";
    auto length = snprintf(line, sizeof(line), "N\t%llu\t%s\t", (unsigned long long)i, kind);
    if (!write_all(fd, line, size_t(length), err)) return false;
    auto sample = n.compat_sample_present ? n.compat_sample :
      n.sample_count ? g.samples[n.samples_begin] : text_ref{};
    if (sample.size && !emit_text(g, sample, fd, err)) return false;
    if (!sample.size && n.kind == node_kind::leaf) {
      // Missing labels follow larch's explicit compact-genome string fallback.
      // A suffix distinguishes identical unlabeled sequences in native input.
      if (!write_all(fd, "3c", 2, err)) return false;
      auto genome_cursor = g.genome_storage.begin(n.genome);
      genome_entry v{};
      while (g.genome_storage.next(genome_cursor, v)) {
        char raw[64];
        int count = snprintf(raw, sizeof(raw), "%d%c,", v.position, "ACGT"[v.base]);
        for (int k = 0; k < count; ++k) {
          static constexpr char hex[] = "0123456789abcdef";
          char pair[] = {hex[uint8_t(raw[k]) >> 4], hex[uint8_t(raw[k]) & 15]};
          if (!write_all(fd, pair, 2, err)) return false;
        }
      }
      if (!write_all(fd, "3e", 2, err)) return false;
      if (generated_names.size()) {
        uint64_t hash = g.genome_storage.fingerprint(n.genome);
        auto index = size_t(hash) & (generated_names.size() - 1);
        for (;;) {
          auto& slot = generated_names[index];
          if (!slot.occupied) { slot = {i, 1, true}; break; }
          const auto& previous = g.nodes[slot.representative];
          bool equal = g.genome_storage.exact_equal(previous.genome, n.genome);
          if (equal) {
            char suffix[64]; int count = snprintf(suffix, sizeof(suffix), "#%llu", (unsigned long long)slot.count++);
            static constexpr char hex[] = "0123456789abcdef";
            for (int k = 0; k < count; ++k) {
              char pair[] = {hex[uint8_t(suffix[k]) >> 4], hex[uint8_t(suffix[k]) & 15]};
              if (!write_all(fd, pair, 2, err)) return false;
            }
            break;
          }
          index = (index + 1) & (generated_names.size() - 1);
        }
      }
    }
    if (!write_all(fd, "\t", 1, err)) return false;
    auto genome_cursor = g.genome_storage.begin(n.genome);
    genome_entry v{};
    bool first_genome_entry = true;
    while (g.genome_storage.next(genome_cursor, v)) {
      length = snprintf(line, sizeof(line), "%s%d:%d", first_genome_entry ? "" : ",", v.position, v.base);
      if (!write_all(fd, line, size_t(length), err)) return false;
      first_genome_entry = false;
    }
    if (!write_all(fd, "\n", 1, err)) return false;
  }
  for (uint64_t i = 0; i < g.edges.size(); ++i) {
    const auto& e = g.edges[i]; uint32_t bits{}; memcpy(&bits, &e.weight, sizeof(bits));
    auto length = snprintf(line, sizeof(line), "E\t%llu\t%llu\t%llu\t%08x\t", (unsigned long long)e.parent,
      (unsigned long long)e.clade, (unsigned long long)e.child, bits);
    if (!write_all(fd, line, size_t(length), err)) return false;
    // Compatibility projection: repeated positions are emitted in source order;
    // the differential adapter normalizes last-write-wins mutation maps.
    int64_t last_position = -1;
    bool first = true;
    for (;;) {
      uint64_t chosen = __UINT64_MAX__;
      int64_t position = __INT64_MAX__;
      for (uint64_t j = 0; j < e.mutation_count; ++j) {
        const auto& value = g.mutations[e.mutation_begin + j];
        if (value.position > last_position && value.position <= position) {
          chosen = j; position = value.position;
        }
      }
      if (chosen == __UINT64_MAX__) break;
      const auto& m = g.mutations[e.mutation_begin + chosen];
      int32_t allele = m.allele_count ? g.alleles[m.alleles_begin] : 0;
      length = snprintf(line, sizeof(line), "%s%d:%d:%d", first ? "" : ",", m.position, m.parent, allele);
      if (!write_all(fd, line, size_t(length), err)) return false;
      first = false; last_position = position;
    }
    if (!write_all(fd, "\n", 1, err)) return false;
  }
  return true;
}

}  // namespace ogi_phylo
