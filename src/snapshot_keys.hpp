#pragma once

#include <ogi_phylo/base.hpp>

namespace ogi_phylo::snapshot_detail {

inline constexpr uint64_t unranked = __UINT64_MAX__;
struct rank_metrics {
  uint64_t references{}, eligible_references{}, selected_keys{}, selected_references{};
  uint64_t candidate_keys{}, candidate_references{}, coverage_rejections{};
  uint64_t key_comparisons{}, payload_bytes{};
};

namespace rank_detail {
struct reference { uint64_t identity{}, position{}; };
struct selected_key { uint64_t identity{}, original{}; };

template<class T, class Less> void sort(T* values, size_t count, Less less) noexcept {
  auto sift = [&](size_t begin, size_t end) {
    while (begin < end / 2) {
      size_t child = begin * 2 + 1;
      if (child + 1 < end && less(values[child], values[child + 1])) ++child;
      if (!less(values[begin], values[child])) break;
      auto temporary = values[begin]; values[begin] = values[child]; values[child] = temporary;
      begin = child;
    }
  };
  for (size_t i = count / 2; i-- > 0;) sift(i, count);
  for (size_t end = count; end > 1; --end) {
    auto temporary = values[0]; values[0] = values[end - 1]; values[end - 1] = temporary;
    sift(0, end - 1);
  }
}
}  // namespace rank_detail

// Snapshot-local ordinals for IDs referenced at least twice by eligible input
// positions. IDs are used only for grouping; compare establishes exact semantic
// order. Distinct IDs comparing equal receive the same ordinal. eligible==null
// means every position is eligible. If selected_keys==0, successful output is
// empty and means every position uses direct comparison. Otherwise the result
// has count elements and unselected/ineligible positions are unranked;
// even UINT64_MAX is supported as an opaque input ID, not an input sentinel.
// require_complete_coverage optionally rejects partial eligible reuse: every
// eligible reference must belong to an ID repeated at least twice. A rejected
// batch succeeds with empty ranks and zero selected counts, before any semantic
// comparisons or result allocation. Candidate counts retain the grouped repeat
// counts, and coverage_rejections reports that bypass. Ineligible positions do
// not participate in the coverage requirement. The default permits partial
// reuse and retains unranked markers for its unselected positions.
//
// compare(a,b,compared,err) must return an exact, consistent total preorder and
// report failure with false. Results are meaningful only for this reference
// batch/comparator: a consumer may compare ordinals only when BOTH are ranked,
// and must otherwise use its exact direct comparator.
//
// All helper allocations, including any returned count-element array, use the
// supplied budget and are scratch-tagged. No borrowed pointers survive return.
// ranks is replaced only on success; its existing contents/storage remain
// unchanged on any failure, including when references/eligible alias ranks.
// Metrics reset for each invocation and may describe attempted work on failure.
// payload_bytes is peak simultaneously live helper payload, INCLUDING staged/
// returned ranks but EXCLUDING caller inputs, old published ranks and headers.
template<class Compare>
bool rank_reused(const uint64_t* references, const uint8_t* eligible, size_t count,
                 memory_budget& memory, buffer<uint64_t>& ranks,
                 rank_metrics& metrics, Compare compare, error& err,
                 bool require_complete_coverage = false) noexcept {
  metrics = {}; metrics.references = uint64_t(count);
  uint64_t maximum_payload{};
  // At most count*8 result bytes, count*16 references and count/2*16
  // selected-key bytes overlap. Check this conservative bound before reads.
  if (!checked_mul(uint64_t(count), 32, maximum_payload) || maximum_payload > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "snapshot key rank workspace overflow");
  if (count && !references)
    return fail(err, errc::invalid_graph, 0, "missing snapshot key references");
  for (size_t i = 0; i < count; ++i) metrics.eligible_references += !eligible || eligible[i];
  if (metrics.eligible_references < 2) {
    ranks = buffer<uint64_t>{memory, true}; return true;
  }

  buffer<rank_detail::reference> grouped{memory, true};
  if (!grouped.resize(size_t(metrics.eligible_references), err)) return false;
  const auto grouped_payload = uint64_t(grouped.capacity()) * sizeof(rank_detail::reference);
  metrics.payload_bytes = grouped_payload;
  size_t written{};
  for (size_t i = 0; i < count; ++i)
    if (!eligible || eligible[i]) grouped[written++] = {references[i], uint64_t(i)};
  rank_detail::sort(grouped.data(), grouped.size(), [](const auto& a, const auto& b) { return a.identity < b.identity; });
  for (size_t begin = 0; begin < grouped.size();) {
    auto end = begin + 1;
    while (end < grouped.size() && grouped[end].identity == grouped[begin].identity) ++end;
    if (end - begin >= 2) { ++metrics.selected_keys; metrics.selected_references += end - begin; }
    begin = end;
  }
  metrics.candidate_keys = metrics.selected_keys;
  metrics.candidate_references = metrics.selected_references;
  if (!metrics.selected_keys) {
    ranks = buffer<uint64_t>{memory, true}; return true;
  }
  if (require_complete_coverage && metrics.selected_references != metrics.eligible_references) {
    metrics.coverage_rejections = 1;
    metrics.selected_keys = metrics.selected_references = 0;
    ranks = buffer<uint64_t>{memory, true}; return true;
  }

  buffer<uint64_t> staged{memory, true};
  if (!staged.resize(count, err)) return false;
  for (size_t i = 0; i < count; ++i) staged[i] = unranked;
  metrics.payload_bytes += uint64_t(staged.capacity()) * sizeof(uint64_t);
  buffer<rank_detail::selected_key> keys{memory, true};
  if (!keys.resize(size_t(metrics.selected_keys), err)) return false;
  metrics.payload_bytes += uint64_t(keys.capacity()) * sizeof(rank_detail::selected_key);
  size_t selected{};
  for (size_t begin = 0; begin < grouped.size();) {
    auto end = begin + 1;
    while (end < grouped.size() && grouped[end].identity == grouped[begin].identity) ++end;
    if (end - begin >= 2) {
      keys[selected] = {grouped[begin].identity, uint64_t(selected)};
      for (auto at = begin; at < end; ++at) staged[size_t(grouped[at].position)] = uint64_t(selected);
      ++selected;
    }
    begin = end;
  }
  // Only ordinal assignment still needs these records; release the reference
  // grouping payload before allocating the selected-ID-to-ordinal map.
  grouped = buffer<rank_detail::reference>{memory, true};
  bool valid = true;
  auto exact = [&](uint64_t a, uint64_t b, int& compared) {
    ++metrics.key_comparisons;
    return compare(a, b, compared, err);
  };
  rank_detail::sort(keys.data(), keys.size(), [&](const auto& a, const auto& b) {
    if (!valid) return false;
    int compared{};
    if (!exact(a.identity, b.identity, compared)) { valid = false; return false; }
    return compared < 0;
  });
  if (!valid) return false;
  buffer<uint64_t> ordinals{memory, true};
  if (!ordinals.resize(keys.size(), err)) return false;
  const auto ordinal_payload = uint64_t(staged.capacity()) * sizeof(uint64_t) +
    uint64_t(keys.capacity()) * sizeof(rank_detail::selected_key) + uint64_t(ordinals.capacity()) * sizeof(uint64_t);
  if (ordinal_payload > metrics.payload_bytes) metrics.payload_bytes = ordinal_payload;
  uint64_t ordinal{};
  for (size_t i = 0; i < keys.size(); ++i) {
    if (i) {
      int compared{};
      if (!exact(keys[i - 1].identity, keys[i].identity, compared)) return false;
      if (compared > 0) return fail(err, errc::invalid_graph, i, "inconsistent snapshot key comparison");
      if (compared < 0) ++ordinal;
    }
    ordinals[size_t(keys[i].original)] = ordinal;
  }
  for (size_t i = 0; i < count; ++i) if (staged[i] != unranked) staged[i] = ordinals[size_t(staged[i])];
  ranks = static_cast<buffer<uint64_t>&&>(staged);
  return true;
}

}  // namespace ogi_phylo::snapshot_detail
