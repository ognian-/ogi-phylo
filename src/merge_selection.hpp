#pragma once
#include <ogi_phylo/merge.hpp>

namespace ogi_phylo::merge_selection_detail {
// Closed descendant recipe with original source IDs. Incoming is a selected
// parent, not necessarily the donor's first parent. Indexed metadata is linear
// in donor geometry; edges/order preserve physical-edge/topological order.
struct subdag_selection {
  buffer<uint8_t> marked;
  buffer<uint64_t> order, edges, incoming;
  uint64_t edge{}, parent{}, root{};
  explicit subdag_selection(memory_budget& memory, bool scratch = true) noexcept
    : marked{memory,scratch}, order{memory,scratch}, edges{memory,scratch}, incoming{memory,scratch} {}
  uint64_t scratch_bytes() const noexcept {
    return marked.capacity()+uint64_t(order.capacity()+edges.capacity()+incoming.capacity())*sizeof(uint64_t);
  }
};
bool check_source(const graph&, uint64_t edge, const load_options&,
                  subdag_selection_report&, error&) noexcept;
bool select_subdag(const graph&, uint64_t edge, subdag_selection&,
                   subdag_selection_report&, error&) noexcept;
}
