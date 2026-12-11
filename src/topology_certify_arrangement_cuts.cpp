#include "topology_certify_arrangement_cuts.hpp"

#include "topology_certify_network_catalog.hpp"
#include "topology_certify_structure.hpp"

namespace matsen {
namespace {

using topology_network_detail::push;
using topology_network_detail::words_for;
using topology_structure_detail::cuts_cross;
using topology_structure_detail::valid_cut;

bool compare(const uint64_t* cut, const uint64_t* row, size_t words, topology_bound_meter& work,
             int& order) noexcept {
  if (!work.take(words)) return false;
  for (size_t j = words; j--;) {
    if (cut[j] != row[j]) { order = cut[j] < row[j] ? -1 : 1; return true; }
  }
  order = 0;
  return true;
}

// Cover rows are sorted by numeric mask, comparing the highest lane first.
bool contains(const uint64_t* cut, const uint64_t* rows, size_t count, size_t words,
              topology_bound_meter& work, bool& found) noexcept {
  size_t first{};
  found = false;
  while (first < count) {
    const auto middle = first + (count - first) / 2;
    int order{};
    if (!compare(cut, rows + middle * words, words, work, order)) return false;
    if (!order) { found = true; break; }
    if (order < 0) count = middle;
    else first = middle + 1;
  }
  return true;
}

bool append(buffer<uint64_t>& output, const uint64_t* mask, size_t words,
            topology_bound_meter& work, error& err) noexcept {
  for (size_t i = 0; i < words; ++i)
    if (!push(output, mask[i], work, err)) return false;
  return true;
}

bool common_required(const topology_arrangement_cover& cover, size_t words,
                     topology_bound_meter& work, buffer<uint64_t>& required, error& err) noexcept {
  size_t shortest{};
  for (size_t i = 0; i < cover.cases.size(); ++i) {
    if (!work.take()) return false;
    const auto row = cover.cases[i];
    if (row.offset > cover.masks.size() || row.offset % words ||
        row.count > (cover.masks.size() - row.offset) / words)
      return fail(err, errc::invalid_graph, i, "arrangement cut case is outside its mask table");
    if (row.count < cover.cases[shortest].count) shortest = i;
  }
  const auto smallest = cover.scope(shortest);
  for (size_t i = 0; i < smallest.required_count; ++i) {
    const auto* cut = smallest.required + i * words;
    bool known{};
    if (!contains(cut, cover.required.data(), cover.required.size() / words, words, work, known)) return false;
    if (known) continue;
    bool shared = true;
    for (size_t j = 0; j < cover.cases.size() && shared; ++j) {
      if (!work.take()) return false;
      if (j == shortest) continue;
      const auto row = cover.scope(j);
      if (!contains(cut, row.required, row.required_count, words, work, shared)) return false;
    }
    if (shared && !append(required, cut, words, work, err)) return false;
  }
  return true;
}

bool forbid_candidates(const topology_arrangement_cover& cover, size_t words, const uint64_t* candidates,
                       size_t count, topology_bound_meter& work, buffer<uint64_t>& forbidden,
                       error& err) noexcept {
  for (size_t i = 0; i < count; ++i) {
    const auto* cut = candidates + i * words;
    size_t cardinality{};
    bool known{};
    if (!valid_cut(cut, cover.names - 1, work, cardinality, err) ||
        !contains(cut, cover.forbidden.data(), cover.forbidden.size() / words, words, work, known)) return false;
    if (known) continue;
    for (size_t j = 0; j < forbidden.size() && !known; j += words) {
      int order{};
      if (!compare(cut, forbidden.data() + j, words, work, order)) return false;
      known = !order;
    }
    if (known) continue;
    bool blocked = true;
    for (size_t j = 0; j < cover.cases.size() && blocked; ++j) {
      if (!work.take()) return false;
      const auto row = cover.scope(j);
      blocked = false;
      for (size_t k = 0; k < row.required_count && !blocked; ++k)
        if (!cuts_cross(cut, row.required + k * words, words, work, blocked)) return false;
    }
    if (blocked && !append(forbidden, cut, words, work, err)) return false;
  }
  return true;
}

} // namespace

bool derive_topology_arrangement_cuts(const topology_arrangement_cover& cover, size_t words,
                                      const uint64_t* candidates, size_t count,
                                      topology_bound_meter& work, topology_arrangement_cuts& out,
                                      error& err) noexcept {
  out.required.clear();
  out.forbidden.clear();
  out.complete = out.excluded = false;
  if (!cover.complete || cover.capped) return true;
  if (!words || words != cover.mask_words || words != words_for(cover.names) ||
      cover.required.size() % words || cover.forbidden.size() % words ||
      (count && !candidates) || count > SIZE_MAX / words)
    return fail(err, errc::invalid_graph, words, "arrangement cut derivation has a foreign mask axis");
  if (cover.cases.empty()) { out.complete = out.excluded = true; return true; }
  if (!common_required(cover, words, work, out.required, err) ||
      !forbid_candidates(cover, words, candidates, count, work, out.forbidden, err)) return false;
  out.complete = true;
  return true;
}

} // namespace matsen
