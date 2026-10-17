#pragma once

#include <ogi_phylo/base.hpp>
#include <ogi/chain.hpp>
#include <ogi/experimental/cdra.hpp>

namespace ogi_phylo {

enum class storage_backend { chain, cdra };
struct load_options {
  memory_budget* memory{};
  storage_backend storage{storage_backend::chain};
  uint32_t workers{1};
  uint64_t max_record_bytes{uint64_t{64} << 20};
  uint64_t max_nodes{100000000};
  uint64_t max_edges{400000000};
};
struct text_ref { uint64_t offset{}; uint64_t size{}; };
enum class node_kind : uint8_t { ua, inner, leaf };
enum class source_format : uint8_t { native, usher };
struct node {
  int64_t source_id{};
  node_kind kind{node_kind::inner};
  text_ref label{};
  text_ref compat_sample{};
  bool compat_sample_present{};
  uint64_t samples_begin{}, sample_count{};
  uint64_t annotations_begin{}, annotation_count{};
  uint64_t outgoing_begin{}, outgoing_count{};
  uint64_t incoming_begin{}, incoming_count{};
  uint64_t genome_begin{}, genome_count{};
};
struct edge {
  int64_t source_id{};
  uint64_t parent{}, child{}, clade{};
  uint64_t mutation_begin{}, mutation_count{};
  float weight{};
};
struct mutation {
  int32_t position{}, parent{}, reference{};
  bool has_reference{};
  uint64_t alleles_begin{}, allele_count{};
  text_ref chromosome{};
};
struct genome_entry { int32_t position{}; int32_t base{}; };
struct graph_plan {
  uint64_t nodes{}, edges{}, mutations{}, alleles{}, strings{}, samples{}, annotations{};
};
struct graph_metrics {
  uint32_t workers_used{1};
  uint64_t worker_stack_bytes{};
  uint64_t scan_ns{}, materialize_ns{}, validation_ns{}, genome_ns{};
  uint64_t source_records{}, copied_bytes{}, planned_bytes{}, reserved_bytes{}, metadata_bytes{}, virtual_bytes{};
};
struct storage_block {
  void* data{};
  uint64_t bytes{};
  ogi::experimental::cdra_region token{};
};
class storage_pool {
  using cdra_type = ogi::experimental::cooperative_dyadic_region_allocator<32, 12>;
  memory_budget* memory_{};
  storage_backend backend_{storage_backend::chain};
  cdra_type cdra_{};
  void* arena_{};
  void* metadata_{};
 public:
  graph_metrics metrics{};
  ~storage_pool();
  bool initialize(memory_budget&, storage_backend, error&) noexcept;
  bool acquire(uint64_t bytes, storage_block&, error&) noexcept;
  void release(storage_block&) noexcept;
};

// A planned chain owns its normal internal block layout. CDRA, when selected,
// supplies only its coarse backing reservation; bump allocation inside that
// reservation does not pretend to support arbitrary CDRA subrange returns.
template<class T> class table {
  using allocator_type = ogi::bump_allocator<64>;
  using chain_type = ogi::chain<T, allocator_type>;
  storage_pool* pool_{};
  storage_block block_{};
  alignas(allocator_type) unsigned char allocator_storage_[sizeof(allocator_type)];
  allocator_type* allocator_{};
  chain_type values_{};
 public:
  table() noexcept = default;
  table(const table&) = delete;
  table& operator=(const table&) = delete;
  ~table() {
    values_ = chain_type{};
    if (allocator_) allocator_->~allocator_type();
    if (pool_) pool_->release(block_);
  }
  bool initialize(uint64_t count, storage_pool& pool, error& err) noexcept {
    if (!count) return true;
    if (pool_) return fail(err, errc::invalid_graph, 0, "table initialized twice");
    if (count > __SIZE_MAX__ / sizeof(T)) return fail(err, errc::overflow, 0, "table size overflow");
    auto request = chain_type::requirements_for_append_capacity(size_t(count));
    if (!request) return fail(err, errc::overflow, 0, "chain plan overflow");
    uint64_t arena_bytes{};
    if (!checked_add(request->backing_bytes, 64, arena_bytes))
      return fail(err, errc::overflow, 0, "chain backing overflow");
    if (!pool.acquire(arena_bytes, block_, err)) return false;
    pool.metrics.metadata_bytes += request->metadata_bytes;
    pool_ = &pool;
    allocator_ = ::new (static_cast<void*>(allocator_storage_)) allocator_type{
      ogi::writable_memory<64>{static_cast<ogi::byte*>(block_.data), block_.bytes}};
    values_ = chain_type{*allocator_};
    auto reserved = values_.try_reserve(size_t(count));
    if (!reserved) return fail(err, errc::resource_limit, 0, "chain backing exhausted");
    for (uint64_t i = 0; i < count; ++i) {
      if (!values_.try_emplace_back_no_grow())
        return fail(err, errc::resource_limit, 0, "planned chain construction failed");
    }
    // Build/flush the index before any disjoint worker writes.
    (void)values_.at(0);
    return true;
  }
  uint64_t size() const noexcept { return values_.size(); }
  T& operator[](uint64_t i) noexcept { return values_.at(size_t(i)); }
  const T& operator[](uint64_t i) const noexcept { return values_.at(size_t(i)); }
};

struct graph {
  // Pool precedes tables so every table is destroyed before its backing owner.
  storage_pool pool{};
  table<node> nodes{};
  table<edge> edges{};
  table<mutation> mutations{};
  table<int32_t> alleles{};
  table<uint8_t> strings{};
  table<text_ref> samples{}, annotations{};
  table<uint64_t> outgoing{}, incoming{}, topological{};
  buffer<genome_entry> genomes{};
  text_ref reference_id{}, reference_sequence{}, newick{};
  uint64_t root{__UINT64_MAX__};
  source_format format{source_format::native};
  graph_plan plan{};
  graph_metrics metrics{};
  memory_budget* memory{};
  bool finalized{};
  bool initialize(const graph_plan&, const load_options&, error&) noexcept;
  bool text_equal(text_ref, byte_view) const noexcept;
};

bool load_native(byte_view, const load_options&, graph&, error&) noexcept;
bool load_usher(byte_view, byte_view reference, const load_options&, graph&, error&) noexcept;
bool finalize_graph(graph&, const load_options&, error&) noexcept;
bool validate_semantics(const graph&, const load_options&, error&) noexcept;
bool dump_graph(const graph&, int fd, error&) noexcept;

}  // namespace ogi_phylo
