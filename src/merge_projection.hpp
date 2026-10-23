#pragma once

#include <ogi_phylo/merge.hpp>

namespace ogi_phylo::merge_projection_detail {
// Shared compiled spelling rules. Keeping suffix append separate preserves
// the legacy generated-index allocation order after spelling the base name.
bool sample_name(const graph&, uint64_t node, const genome_store&, genome_handle,
                 buffer<uint8_t>&, error&) noexcept;
bool sample_name_suffix(uint64_t suffix, buffer<uint8_t>&, error&) noexcept;
inline void count(uint64_t& value) noexcept { if (value != __UINT64_MAX__) ++value; }
inline int reference_base(uint8_t ch) noexcept {
  switch (ch) { case 'C': case 'c': return 1; case 'G': case 'g': return 2;
    case 'T': case 't': return 3; default: return 0; }
}
inline bool project_change(genome_store& store, genome_mode mode,
                            genome_handle& parent, buffer<genome_entry>& copied,
                            int32_t position, int32_t base, int32_t ref,
                            merge_add_projection_work& work, error& err) noexcept {
  if (mode == genome_mode::shared) {
    genome_handle changed{}; count(work.shared_updates);
    if (!store.update(parent, position, base, ref, changed, err)) return false;
    parent = changed; return true;
  }
  size_t lo = 0, hi = copied.size();
  while (lo < hi) { const auto mid = lo + (hi - lo) / 2;
    if (copied[mid].position < position) lo = mid + 1; else hi = mid; }
  const bool present = lo < copied.size() && copied[lo].position == position;
  if (base == ref) {
    if (present) { for (size_t k = lo + 1; k < copied.size(); ++k) copied[k - 1] = copied[k]; copied.pop(); }
  } else if (present) copied[lo].base = base;
  else {
    const auto old_size = copied.size(); if (!copied.push({position, base}, err)) return false;
    for (size_t k = old_size; k > lo; --k) copied[k] = copied[k - 1];
    copied[lo] = {position, base};
  }
  return true;
}
template<class Reference>
bool apply_source_edge(memory_budget& memory, genome_store& store, genome_mode mode,
                       const graph& g, const edge& e, genome_handle parent,
                       genome_handle& out, merge_add_projection_work& work,
                       uint64_t reference_size, Reference reference, error& err) noexcept {
  count(work.edges);
  if (e.mutation_begin > g.mutations.size() || e.mutation_count > g.mutations.size() - e.mutation_begin)
    return fail(err, errc::invalid_graph, 0, "invalid merge mutation range");
  if (!e.mutation_count) { out = parent; return true; }
  buffer<genome_entry> copied{memory, true};
  if (mode == genome_mode::copied) {
    count(work.copied_materializations);
    if (!store.materialize(parent, copied, err)) return false;
  }
  for (uint64_t j = 0; j < e.mutation_count; ++j) {
    count(work.mutation_records); const auto& mutation = g.mutations[e.mutation_begin + j];
    if (mutation.position <= 0 || uint64_t(mutation.position) > reference_size ||
        mutation.parent < 0 || mutation.parent > 3 ||
        mutation.alleles_begin > g.alleles.size() || mutation.allele_count > g.alleles.size() - mutation.alleles_begin)
      return fail(err, errc::invalid_graph, e.mutation_begin + j, "invalid merge mutation payload");
    for (uint64_t k = 0; k < mutation.allele_count; ++k) {
      count(work.allele_values);
      if (g.alleles[mutation.alleles_begin + k] < 0 || g.alleles[mutation.alleles_begin + k] > 3)
        return fail(err, errc::invalid_graph, e.mutation_begin + j, "invalid merge mutation allele");
    }
    const auto base = mutation.allele_count ? g.alleles[mutation.alleles_begin] : 0;
    const auto ref = reference_base(reference(uint64_t(mutation.position - 1)));
    if (!project_change(store, mode, parent, copied, mutation.position, base, ref, work, err)) return false;
  }
  if (mode == genome_mode::copied) { count(work.copied_builds); return store.from_entries(copied.data(), copied.size(), out, err); }
  out = parent; return true;
}
} // namespace ogi_phylo::merge_projection_detail
