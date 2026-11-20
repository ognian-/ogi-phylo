#pragma once
#include <ogi_phylo/graph.hpp>
namespace ogi_phylo {
// Literal mutation-record counts, not score authority. They equal TOTAL/UA
// only for an already established canonical transition-only TREE. Ordinary
// productive endpoints can also retain unscored terminal observation tapes.
bool native_tree_records(const graph&,uint64_t& total,uint64_t& ua,error&) noexcept;
bool check_native_observations(const graph&,const graph&,memory_budget&,error&) noexcept;
// Checked ordered TREE bijection after whole assignment, not payload-ID matching.
// Distinct map buffers; admitted failure may leave partially written outputs.
bool compose_native_witness_map(const graph& raw,const graph& fresh,const buffer<uint64_t>& raw_to_source,
    memory_budget&,buffer<uint64_t>& fresh_to_raw,buffer<uint64_t>& fresh_to_source,
    uint64_t max_work,uint64_t& work,error&) noexcept;
// Fresh owned ordinary reference-UA graph. Raw tables are copied, cached
// genome handles cleared and finalization rebuilt; no Source borrow remains.
bool clone_native_graph(const graph&,graph&,const load_options&,error&) noexcept;
// Normal scientific merge omits the reference ID. Before publishing an owned
// snapshot, restore the exact original ID without changing existing text offsets
// or topology. Sequence must already match. QUERY differs from both providers.
// Admitted failure can leave the unpublished snapshot destroy-only.
bool restore_native_reference_id(graph& unpublished,const graph& original,
    memory_budget& query,error&) noexcept;
// Same restoration with caller-owned provenance bytes. Views remain valid for
// this call only; the destination retains its own copy. QUERY is private and
// differs from destination provider; sequence is checked before any mutation.
bool restore_native_reference_id(graph& unpublished,byte_view expected_id,
    byte_view expected_sequence,memory_budget& query,error&) noexcept;
} // namespace ogi_phylo
