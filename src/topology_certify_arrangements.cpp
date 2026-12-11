#include "topology_certify_arrangements.hpp"

#include "topology_certify_structure.hpp"

namespace matsen {
namespace {

using topology_structure_detail::cuts_cross;
using topology_structure_detail::valid_cut;

bool compare(const uint64_t* a, const uint64_t* b, size_t words,
             topology_bound_meter& work, int& order) noexcept {
  if (!work.take(words)) return false;
  for (size_t j = words; j--;) {
    if (a[j] != b[j]) {
      order = a[j] < b[j] ? -1 : 1;
      return true;
    }
  }
  order = 0;
  return true;
}

bool locate(const uint64_t* rows, size_t count, const uint64_t* cut, size_t words,
            topology_bound_meter& work, size_t& pos, bool& seen) noexcept {
  size_t end = count;
  pos = 0;
  while (pos < end) {
    const auto mid = pos + (end - pos) / 2;
    int order{};
    if (!compare(rows + mid * words, cut, words, work, order)) return false;
    if (!order) { pos = mid; seen = true; return true; }
    if (order < 0) pos = mid + 1;
    else end = mid;
  }
  seen = false;
  return true;
}

bool insert(buffer<uint64_t>& rows, const uint64_t* cut, size_t words,
            topology_bound_meter& work, error& err) noexcept {
  size_t pos{};
  bool seen{};
  if (!locate(rows.data(), rows.size() / words, cut, words, work, pos, seen)) return false;
  if (seen) return true;
  const auto old = rows.size(), place = pos * words;
  if (old > SIZE_MAX - words) return fail(err, errc::overflow, old, "arrangement masks overflow");
  if (!work.take(old - place + words)) return false;
  if (old + words > rows.capacity()) {
    if (!work.take(old) || !rows.reserve(old <= (SIZE_MAX - words) / 2 ? old * 2 + words : old + words, err))
      return false;
  }
  if (!rows.resize(old + words, err)) return false;
  for (size_t j = old; j-- > place;) rows[j + words] = rows[j];
  for (size_t j = 0; j < words; ++j) rows[place + j] = cut[j];
  return true;
}

bool copy_words(buffer<uint64_t>& out, const buffer<uint64_t>& in, topology_bound_meter& work,
                error& err) noexcept {
  out.clear();
  if (!work.take(in.size()) || !out.resize(in.size(), err)) return false;
  for (size_t j = 0; j < in.size(); ++j) out[j] = in[j];
  return true;
}

void reset(topology_arrangement_cover& out, size_t names) noexcept {
  out.cases.clear();
  out.masks.clear();
  out.required.clear();
  out.forbidden.clear();
  out.names = names;
  out.mask_words = names ? (names - 1) / 64 + 1 : 0;
  out.crossed = 0;
  out.complete = out.relaxed = out.capped = false;
}

bool allowed(const uint64_t* cut, const topology_arrangement_cover& out,
             topology_bound_meter& work, bool& admitted) noexcept {
  const auto words = out.mask_words;
  size_t pos{};
  bool forbidden{};
  if (!locate(out.forbidden.data(), out.forbidden.size() / words, cut, words, work, pos, forbidden))
    return false;
  if (forbidden) { admitted = false; return true; }
  for (size_t i = 0; i < out.required.size(); i += words) {
    bool crossing{};
    if (!cuts_cross(out.required.data() + i, cut, words, work, crossing)) return false;
    if (crossing) { admitted = false; return true; }
  }
  admitted = true;
  return true;
}

bool initialize(topology_arrangement_cover& out, topology_network_scope scope,
                topology_bound_meter& work, error& err) noexcept {
  if (!out.names) return fail(err, errc::invalid_graph, 0, "missing arrangement name axis");
  const auto words = out.mask_words;
  const auto add = [&](buffer<uint64_t>& rows, const uint64_t* source, size_t count) noexcept {
    if ((count && !source) || count > SIZE_MAX / words)
      return fail(err, errc::invalid_graph, count, "invalid arrangement scope extent");
    for (size_t i = 0; i < count; ++i) {
      size_t cardinality{};
      const auto* cut = source + i * words;
      if (!valid_cut(cut, out.names - 1, work, cardinality, err) || !insert(rows, cut, words, work, err))
        return false;
    }
    return true;
  };
  if (!add(out.required, scope.required, scope.required_count) ||
      !add(out.forbidden, scope.forbidden, scope.forbidden_count)) return false;
  for (size_t i = 0; i < out.required.size(); i += words) {
    bool admitted{};
    if (!allowed(out.required.data() + i, out, work, admitted)) return false;
    if (!admitted) { out.complete = true; break; }
  }
  return true;
}

// Sorted case A is a subset of sorted case B. Keeping only A still covers
// every topology covered by B under the same score and parent assumptions.
bool subset(const uint64_t* a, size_t na, const uint64_t* b, size_t nb, size_t words,
            topology_bound_meter& work, bool& contained) noexcept {
  size_t i{}, j{};
  while (i < na && j < nb) {
    int order{};
    if (!compare(a + i * words, b + j * words, words, work, order)) return false;
    if (order < 0) break;
    if (!order) ++i;
    ++j;
  }
  contained = i == na;
  return true;
}

bool keep(topology_arrangement_cover& out, const buffer<uint64_t>& cuts, buffer<uint8_t>& remove,
          topology_bound_meter& work, error& err, const topology_arrangement_limits& limits) noexcept {
  const auto words = out.mask_words, count = cuts.size() / words;
  remove.clear();
  if (!work.take(out.cases.size()) || !remove.resize(out.cases.size(), err)) return false;
  size_t surviving{}, extent{};
  for (size_t i = 0; i < out.cases.size(); ++i) {
    const auto current = out.scope(i);
    bool contained{};
    if (current.required_count <= count) {
      if (!subset(current.required, current.required_count, cuts.data(), count, words, work, contained))
        return false;
      if (contained) return true;
    }
    if (count < current.required_count &&
        !subset(cuts.data(), count, current.required, current.required_count, words, work, contained))
      return false;
    remove[i] = uint8_t(contained);
    if (!contained) { ++surviving; extent += current.required_count * words; }
  }
  if (surviving >= limits.cases || extent > limits.mask_words || cuts.size() > limits.mask_words - extent) {
    out.capped = true;
    return true;
  }
  if (!work.take(cuts.size())) return false;
  if (surviving != out.cases.size()) {
    if (!work.take(extent) || !work.take(out.cases.size())) return false;
    size_t slot{}, offset{};
    for (size_t i = 0; i < out.cases.size(); ++i) {
      if (remove[i]) continue;
      const auto row = out.cases[i];
      const auto width = row.count * words;
      if (offset != row.offset)
        for (size_t j = 0; j < width; ++j) out.masks[offset + j] = out.masks[row.offset + j];
      out.cases[slot++] = {offset, row.count};
      offset += width;
    }
  }
  if (!out.masks.resize(extent, err) || !out.cases.resize(surviving, err)) return false;
  if (extent + cuts.size() > out.masks.capacity()) {
    const auto retained = out.masks.size(), capacity = out.masks.capacity();
    const auto growth = capacity <= limits.mask_words / 2 ? capacity * 2 : limits.mask_words;
    if (!work.take(retained) || !out.masks.reserve(growth > extent + cuts.size() ? growth : extent + cuts.size(), err))
      return false;
  }
  if (!out.masks.resize(extent + cuts.size(), err)) return false;
  for (size_t j = 0; j < cuts.size(); ++j) out.masks[extent + j] = cuts[j];
  if (out.cases.size() == out.cases.capacity() && !work.take(out.cases.size())) return false;
  return out.cases.push({extent, count}, err);
}

bool emit_cut_index(buffer<size_t>& indices, size_t i, topology_bound_meter& work, error& err) noexcept {
  if (!work.take()) return false;
  if (indices.size() == indices.capacity() && !work.take(indices.size())) return false;
  return indices.push(i, err);
}

bool differing_cuts(topology_network_scope first, topology_network_scope second, size_t words,
                    buffer<size_t>& left, buffer<size_t>& right, topology_bound_meter& work,
                    error& err) noexcept {
  left.clear();
  right.clear();
  size_t a{}, b{};
  while (a < first.required_count && b < second.required_count) {
    int order{};
    if (!compare(first.required + a * words, second.required + b * words, words, work, order)) return false;
    if (order < 0 && !emit_cut_index(left, a, work, err)) return false;
    if (order > 0 && !emit_cut_index(right, b, work, err)) return false;
    a += order <= 0;
    b += order >= 0;
  }
  for (; a < first.required_count; ++a) if (!emit_cut_index(left, a, work, err)) return false;
  for (; b < second.required_count; ++b) if (!emit_cut_index(right, b, work, err)) return false;
  return true;
}

struct shape_collector {
  topology_arrangement_cover& out;
  topology_bound_meter& work;
  const topology_arrangement_limits& limits;
  buffer<uint64_t> cuts, side, picked;
  buffer<uint8_t> remove;

  bool arrangement(const topology_near_floor_shape& shape, bool use_variables, error& err) noexcept {
    if (!copy_words(cuts, out.required, work, err)) return false;
    const auto words = out.mask_words;
    for (size_t i = 0; i < shape.vertices; ++i) {
      if (i == shape.root) continue;
      const auto tag = shape.tags[i];
      if (!work.take(words)) return false;
      if (!use_variables && (tag == 1 || tag == 2)) continue;
      size_t cardinality{};
      for (size_t j = 0; j < words; ++j) {
        auto value = shape.sides[i * words + j];
        if (tag == 1) value |= picked[j];
        if (tag == 2) value |= shape.free_names[j] & ~picked[j];
        if (tag == 3) value |= shape.free_names[j];
        side[j] = value;
        cardinality += size_t(__builtin_popcountll(value));
      }
      if (cardinality < 2 || cardinality >= out.names - 1) continue;
      bool admitted{};
      if (!allowed(side.data(), out, work, admitted)) return false;
      if (!admitted) { ++out.crossed; return true; }
      if (!insert(cuts, side.data(), words, work, err)) return false;
    }
    // At a zero-cost junction every child positive port is indivisible.
    // An oriented cut can group whole ports and local leaves precisely when
    // it is laminar with the hierarchy of positive cuts. A laminar union of
    // required cuts can refine all junctions simultaneously. Unrequired
    // zero cuts need not be introduced to realize this necessary scaffold.
    return keep(out, cuts, remove, work, err, limits);
  }

  static bool visit(void* data, const topology_near_floor_shape& shape, bool& stop, error& err) noexcept {
    auto& self = *static_cast<shape_collector*>(data);
    const auto words = self.out.mask_words;
    if (shape.names != self.out.names || shape.mask_words != words)
      return fail(err, errc::invalid_graph, shape.names, "foreign arrangement shape name axis");
    if (!self.work.take(words) || !self.side.resize(words, err) || !self.picked.resize(words, err)) return false;
    constexpr size_t bits = sizeof(size_t) * 8;
    size_t positions[bits]{}, count{};
    if (shape.second_clone != SIZE_MAX) {
      for (size_t j = 0; j < words; ++j) {
        if (!self.work.take()) return false;
        for (auto mask = shape.free_names[j]; mask; mask &= mask - 1) {
          if (!self.work.take()) return false;
          if (count < bits) positions[count++] = j * 64 + size_t(__builtin_ctzll(mask));
        }
      }
    }
    const bool expand = !count || (count < bits && (size_t{1} << count) <= self.limits.clone_assignments);
    const auto assignments = expand ? size_t{1} << count : 1;
    self.out.relaxed |= !expand;
    for (size_t set = 0; set < assignments; ++set) {
      if (!self.work.take(words)) return false;
      for (size_t j = 0; j < words; ++j) self.picked[j] = 0;
      for (auto pending = set; pending; pending &= pending - 1) {
        if (!self.work.take()) return false;
        const auto rank = positions[size_t(__builtin_ctzll(pending))];
        self.picked[rank / 64] |= uint64_t{1} << (rank % 64);
      }
      if (!self.arrangement(shape, expand, err)) return false;
      if (self.out.capped) { stop = true; break; }
    }
    return true;
  }
};

} // namespace

bool cover_topology_arrangements(const topology_counted_block& block, size_t width, uint64_t checked_floor,
                                 uint64_t score, topology_network_scope scope, memory_budget& memory,
                                 topology_bound_meter& work, topology_arrangement_cover& out,
                                 topology_near_floor_report& report, error& err,
                                 topology_arrangement_limits limits) noexcept {
  report = {};
  reset(out, block.names_to_row.size());
  if (!initialize(out, scope, work, err)) return false;
  if (out.complete) return true;
  shape_collector collector{out, work, limits, buffer<uint64_t>{memory, true},
                            buffer<uint64_t>{memory, true}, buffer<uint64_t>{memory, true},
                            buffer<uint8_t>{memory, true}};
  if (!visit_topology_near_floor(block, width, checked_floor, score, memory, work, report,
                                 shape_collector::visit, &collector, err, limits.connector)) return false;
  out.complete = report.complete && !out.capped;
  out.capped |= report.cap != topology_near_floor_cap::none;
  return true;
}

bool join_topology_arrangements(const topology_arrangement_cover& left, const topology_arrangement_cover& right,
                                 memory_budget& memory, topology_bound_meter& work, topology_arrangement_cover& out,
                                 error& err, topology_arrangement_limits limits) noexcept {
  if (&left == &out || &right == &out)
    return fail(err, errc::invalid_graph, left.names, "arrangement join output aliases its input");
  reset(out, left.names);
  if (!left.names || left.names != right.names ||
      left.required.size() != right.required.size() || left.forbidden.size() != right.forbidden.size())
    return fail(err, errc::invalid_graph, left.names, "arrangement cover name axis or scope differs");
  int required{}, forbidden{};
  if (!compare(left.required.data(), right.required.data(), left.required.size(), work, required) ||
      !compare(left.forbidden.data(), right.forbidden.data(), left.forbidden.size(), work, forbidden)) return false;
  if (required || forbidden) return fail(err, errc::invalid_graph, left.names, "arrangement parent scope differs");
  if (!copy_words(out.required, left.required, work, err) || !copy_words(out.forbidden, left.forbidden, work, err))
    return false;
  out.relaxed = left.relaxed || right.relaxed;
  if (!left.complete || !right.complete) { out.capped = left.capped || right.capped; return true; }
  const auto words = out.mask_words;
  buffer<uint64_t> cuts{memory, true};
  buffer<uint8_t> remove{memory, true};
  buffer<size_t> first_only{memory, true}, second_only{memory, true};
  for (size_t a = 0; a < left.cases.size(); ++a) {
    const auto first = left.scope(a);
    for (size_t b = 0; b < right.cases.size(); ++b) {
      if (!work.take()) return false;
      const auto second = right.scope(b);
      if (!differing_cuts(first, second, words, first_only, second_only, work, err)) return false;
      bool crossing{};
      for (const auto x : first_only) {
        for (const auto y : second_only) {
          if (!cuts_cross(first.required + x * words, second.required + y * words, words, work, crossing)) return false;
          if (crossing) break;
        }
        if (crossing) break;
      }
      if (crossing) { ++out.crossed; continue; }
      cuts.clear();
      const auto first_words = first.required_count * words;
      if (!work.take(first_words) || !cuts.resize(first_words, err)) return false;
      for (size_t j = 0; j < first_words; ++j) cuts[j] = first.required[j];
      for (const auto y : second_only)
        if (!insert(cuts, second.required + y * words, words, work, err)) return false;
      if (!keep(out, cuts, remove, work, err, limits)) return false;
      if (out.capped) return true;
    }
  }
  out.complete = true;
  return true;
}

} // namespace matsen
