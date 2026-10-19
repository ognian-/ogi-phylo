#pragma once

#include <ogi_phylo/storage.hpp>

namespace ogi_phylo {

namespace snapshot_detail { class shared_genome_transfer; }

struct genome_entry { int32_t position{}; int32_t base{}; };
enum class genome_mode { copied, shared };
// Handles belong to one store and remain valid until its destruction. Empty
// genomes use the zero handle. Neither handle IDs nor fingerprints are portable
// identifiers; compare entries when crossing store boundaries.
struct genome_handle { uint64_t id{}, count{}; };
struct genome_cursor {
  uint64_t pending[32]{};
  uint64_t copied_index{}, copied_end{};
  uint32_t pending_count{};
};
struct genome_metrics {
  uint64_t updates{}, unchanged_updates{}, intern_hits{};
};
struct genome_work {
  // Expanded branches and inspected leaves count both sides. Skipped entries
  // count one side of an exactly identical pair of shared subtree ranges.
  uint64_t branch_visits{}, leaf_visits{}, shared_subtrees_skipped{}, shared_entries_skipped{};
};
struct genome_difference {
  int32_t position{}, left_base{}, right_base{};
  bool left_present{}, right_present{};
};
class genome_store;
struct genome_difference_cursor {
  genome_cursor left{}, right{};
  const genome_store* owner{};
  const genome_store* other{};
  genome_entry left_entry{}, right_entry{};
  bool shared{}, left_ready{}, right_ready{}, left_done{}, right_done{};
};

// Append-only persistent Patricia tries. Leaves encode a position and base
// directly in their IDs. Internal nodes are hash-consed using exact child-ID
// equality, so fingerprints are never evidence of biological equality.
// There is no per-handle reclamation: versions live with the store. A failed
// update leaves its output untouched but can retain unpublished path nodes.
class genome_store {
  friend class snapshot_detail::shared_genome_transfer;
  struct trie_node {
    uint64_t left{}, right{}, fingerprint{};
    uint32_t representative{}, count{};
    uint8_t split{};
  };
  memory_budget* memory_{};
  genome_mode mode_{genome_mode::copied};
  bool force_collisions_{};
  append_table<genome_entry> entries_{};
  append_table<trie_node> nodes_{};
  buffer<uint64_t> index_{};
  genome_metrics metrics_{};

  bool valid(genome_handle) const noexcept;
  uint32_t representative(uint64_t) const noexcept;
  uint64_t count(uint64_t) const noexcept;
  uint64_t root_fingerprint(uint64_t) const noexcept;
  uint64_t key_hash(uint64_t, uint64_t) const noexcept;
  bool grow_index(error&) noexcept;
  bool intern(uint64_t, uint64_t, uint64_t&, error&) noexcept;
  bool update_root(uint64_t, uint32_t, uint8_t, bool, uint64_t&, error&) noexcept;
  bool build(const genome_entry*, size_t, uint64_t&, error&) noexcept;
  bool import_root(const genome_store&, uint64_t, uint64_t&, error&) noexcept;
 public:
  genome_store() noexcept = default;
  genome_store(const genome_store&) = delete;
  genome_store& operator=(const genome_store&) = delete;
  bool initialize(memory_budget&, storage_pool&, genome_mode, error&,
                  bool force_hash_collisions = false) noexcept;
  bool update(genome_handle parent, int32_t position, int32_t base,
              int32_t reference_base, genome_handle& out, error&) noexcept;
  // Entries must be positive, strictly sorted positions and A/C/G/T codes
  // 0..3, with reference-identical entries already removed by the caller.
  bool from_entries(const genome_entry*, size_t, genome_handle&, error&) noexcept;
  bool import_from(const genome_store&, genome_handle, genome_handle&, error&) noexcept;
  bool materialize(genome_handle, buffer<genome_entry>&, error&) const noexcept;
  genome_cursor begin(genome_handle) const noexcept;
  bool next(genome_cursor&, genome_entry&) const noexcept;
  // The same allocation-free ordered scan with caller-private actual work
  // counters. Every expanded shared branch and returned entry is counted;
  // ordinary scans do not skip shared subtrees.
  bool next(genome_cursor&, genome_entry&, genome_work*) const noexcept;
  bool exact_equal(genome_handle, genome_handle) const noexcept;
  uint64_t fingerprint(genome_handle) const noexcept;
  // Read-only exact point lookup. Absence is explicit (base is zero then),
  // because this store has no reference sequence. Invalid input leaves both
  // output arguments untouched; successful lookup performs no allocation.
  bool lookup(genome_handle, int32_t position, bool& present, int32_t& base,
              error&, genome_work* = nullptr) const noexcept;
  // Compare sparse entry sequences lexicographically by (position,base), with
  // a shorter equal prefix ordered first. Only same-store shared subtree IDs
  // establish exact range equality; copied or foreign stores use ordered scans.
  // Checked operations leave their output untouched on invalid handles.
  bool compare(genome_handle left, const genome_store& other, genome_handle right,
               int& result, error&, genome_work* = nullptr) const noexcept;
  bool compare(genome_handle left, genome_handle right, int& result, error& err,
               genome_work* work = nullptr) const noexcept {
    return compare(left, *this, right, result, err, work);
  }
  // Differences are sorted unique positions. Presence is explicit: the store
  // has no reference sequence, so an omitted entry is not a nucleotide code.
  // After a successful begin, next is allocation-free and cannot fail. Both
  // stores must outlive the cursor and it must be consumed through its owner.
  bool begin_difference(genome_handle left, const genome_store& other, genome_handle right,
                        genome_difference_cursor&, error&) const noexcept;
  bool begin_difference(genome_handle left, genome_handle right,
                        genome_difference_cursor& cursor, error& err) const noexcept {
    return begin_difference(left, *this, right, cursor, err);
  }
  bool next_difference(genome_difference_cursor&, genome_difference&, genome_work* = nullptr) const noexcept;
  genome_mode mode() const noexcept { return mode_; }
  uint64_t stored_nodes() const noexcept { return nodes_.size(); }
  uint64_t stored_entries() const noexcept { return entries_.size(); }
  uint64_t index_bytes() const noexcept { return index_.capacity() * sizeof(uint64_t); }
  uint64_t stored_node_bytes() const noexcept { return nodes_.size() * sizeof(trie_node); }
  uint64_t sharing_hits() const noexcept { return metrics_.intern_hits + metrics_.unchanged_updates; }
  const genome_metrics& metrics() const noexcept { return metrics_; }
};

}  // namespace ogi_phylo
