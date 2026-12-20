#pragma once

#include "topology_family_questions.hpp"
#include "topology_family_seed.hpp"
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::family_commands {

// Shared seed selection, clade buffers and exact scoring for the continuation policies.
struct extension_base {
  run& job;
  topology_bound_input input;
  uint64_t ceiling;
  const hierarchy_plan& plan;
  const plan_prices& price;
  const joint_state& state;
  family_math& totals;
  const multiset_result& optimum;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  const size_t width{plan.words};
  adaptive_inputs seeds{memory};
  buffer<uint64_t> required{memory, true}, forbidden{memory, true};
  byte_sink families{};
  uint64_t pricing_work{}, scoring_work{};
  size_t open{}, rejected{}, proofs{};
  natural residual{}, largest{};
  multiset_result scored{};

  bool invalid(size_t id, const char* text) noexcept { return fail(err, errc::invalid_graph, id, text); }

  // Read IDs in seed order. Unknown or repeated IDs are errors, even
  // if the previous sweep proved every available family impossible.
  bool select(const char* text, buffer<uint8_t>& focus) noexcept {
    if (!work.take(seeds.roots.size()) || !focus.resize(seeds.roots.size(), err)) return false;
    if (!text) return true;
    const string_view ids{text};
    if (!work.take(ids.size())) return false;
    size_t i{}, start{};
    while (true) {
      auto end = start;
      while (end < ids.size() && ids[end] != ',') ++end;
      uint64_t id{};
      if (end == start || ids[start] == '0' || !ogi::parse_decimal_u64(ids.substr(start, end - start), id))
        return invalid(start, "expected positive decimal focus IDs");
      while (i < focus.size() && seeds.roots[i].leaf < id) ++i;
      if (i == focus.size() || seeds.roots[i].leaf != id)
        return invalid(id, "focus IDs must name available seeds in increasing order");
      focus[i++] = 1;
      if (end == ids.size()) return true;
      start = end + 1;
    }
  }

  static bool number(byte_sink sink, uint64_t v) noexcept {
    return sink.write("\t") && write_uint(sink, v);
  }

  bool digits(byte_sink sink, natural value) noexcept {
    buffer<char> text{memory, true};
    return totals.decimal(value, text) && sink.write("\t") && sink.write({text.data(), text.size()});
  }

  bool list(symbolic_masks rows) noexcept {
    if (!families.write("\t")) return false;
    if (!rows.count) return families.write("-");
    for (size_t j = 0; j < rows.count; ++j)
      if (!work.take(width) || (j && !families.write(",")) ||
          !write_mask(families, rows.data + j * width, width)) return false;
    return true;
  }

  symbolic_masks need() const noexcept { return {required.data(), required.size() / width}; }
  symbolic_masks avoid() const noexcept { return {forbidden.data(), forbidden.size() / width}; }

  bool load(adaptive_inputs::root seed) noexcept { return load(seeds, seed); }

  bool load(const adaptive_inputs& source, adaptive_inputs::root seed) noexcept {
    auto offset = seed.begin;
    const auto copy = [&](buffer<uint64_t>& out, size_t count) noexcept {
      const auto n = width * count;
      out.clear();
      if (!work.take(n) || !out.resize(n, err)) return false;
      for (size_t i = 0; i < n; ++i) out[i] = source.masks[offset++];
      return true;
    };
    return copy(required, seed.required) && copy(forbidden, seed.forbidden);
  }

  bool append(buffer<uint64_t>& out, const uint64_t* mask) noexcept {
    if (!work.take(width)) return false;
    for (size_t w = 0; w < width; ++w)
      if ((out.size() == out.capacity() && !work.take(out.size())) || !out.push(mask[w], err)) return false;
    return true;
  }

  template <class Visit>
  bool child(const uint64_t* mask, bool yes, Visit visit) noexcept {
    auto& out = yes ? required : forbidden;
    const auto mark = out.size();
    return append(out, mask) && visit() && out.resize(mark, err);
  }

  bool control(size_t seed, const profile_report& p, family_math& math, bool exclude,
               multiset_result* individual = nullptr) noexcept {
    const auto start = work.used;
    multiset_result local{};
    if (!score_block(input, p, ceiling, need(), avoid(), math, memory, work, local, err)) return false;
    scoring_work += work.used - start;
    natural count{};
    if (local.count.count) {
      if (exclude) return invalid(seed, "wide bound rejected a feasible family");
      if (!totals.import_count(math, local.count, count)) return false;
      if (individual) {
        individual->count = count;
        individual->score = local.score;
      } else if (local.score < scored.score) {
        scored.score = local.score;
        scored.count = count;
      } else if (local.score == scored.score && !totals.add(scored.count, count, scored.count))
        return false;
    }
    return (count.count ? number(families, local.score) : families.write("\t-")) &&
           digits(families, count) && families.write("\n");
  }

  bool check_score() noexcept {
    if (!job.opts.if_better && !open) return invalid(0, "extension excluded the witness");
    if (job.opts.partitioned) {
      if ((!job.opts.if_better && !scored.count.count) || scored.score < job.certificate_lower)
        return invalid(ceiling, "extension disagrees with certified score interval");
      if (job.opts.multiset) {
        int cmp{};
        if (!totals.compare(scored.count, optimum.count, cmp)) return false;
        if (cmp || scored.score != optimum.score)
          return invalid(ceiling, "extension disagrees with original chart");
      }
    }
    return true;
  }
};

}  // namespace matsen::larch3::family_commands
