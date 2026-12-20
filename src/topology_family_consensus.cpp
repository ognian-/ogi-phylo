#include "topology_family_consensus.hpp"

#include "topology_family_questions.hpp"
#include "topology_family_residual.hpp"

namespace matsen::larch3::family_commands {
namespace {

struct audit {
  run& job;
  const adaptive_inputs& live;
  family_math& totals;
  size_t tips, words;
  byte_sink sink;
  topology_bound_meter& work{job.work};
  error& err{job.err};
  buffer<uint64_t> required{job.memory}, forbidden{job.memory};

  bool check(natural base) noexcept {
    if (live.roots.empty() || !words || live.masks.size() % words)
      return fail(err, errc::invalid_graph, 0, "missing common-clade families");
    natural sum{};
    for (const auto& r : live.roots) {
      if (!work.take()) return false;
      if (!r.mass.count || r.begin % words || r.begin > live.masks.size() ||
          r.required > (live.masks.size() - r.begin) / words ||
          r.forbidden > (live.masks.size() - r.begin) / words - r.required)
        return fail(err, errc::invalid_graph, r.leaf, "invalid common-clade family");
      if (!totals.add(sum, r.mass, sum)) return false;
    }
    int order{};
    return totals.compare(sum, base, order) &&
           (order <= 0 || fail(err, errc::invalid_graph, 0, "live count exceeds base refinements"));
  }

  bool insert(buffer<uint64_t>& out, const uint64_t* mask) noexcept {
    for (size_t j = 0; j < out.size(); j += words) {
      if (!work.take(words)) return false;
      if (!__builtin_memcmp(out.data() + j, mask, words * sizeof(uint64_t))) return true;
    }
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w)
      if ((out.size() == out.capacity() && !work.take(out.size())) || !out.push(mask[w], err))
        return false;
    return true;
  }

  bool copy(buffer<uint64_t>& out, symbolic_masks base) noexcept {
    for (size_t i = 0; i < base.count; ++i)
      if (!insert(out, base.data + i * words)) return false;
    return true;
  }

  // Test presence and absence in a nonempty family. An exact match or a
  // crossing decides the question without counting. Bans can collectively
  // force a compatible clade, or rule it out without naming it directly.
  bool test(const adaptive_inputs::root& r, const uint64_t* key, bool& yes, bool& no) noexcept {
    const auto* start = live.masks.empty() ? nullptr : live.masks.data() + r.begin;
    const auto* bans = r.forbidden ? start + r.required * words : nullptr;
    for (size_t i = 0; i < r.required; ++i) {
      if (!work.take(words)) return false;
      const auto* other = start + i * words;
      uint64_t both{}, only{}, extra{};
      for (size_t w = 0; w < words; ++w) {
        both |= key[w] & other[w];
        only |= key[w] & ~other[w];
        extra |= other[w] & ~key[w];
      }
      if (!only && !extra) {
        yes = true;
        return true;
      }
      if (both && only && extra) {
        no = true;
        return true;
      }
    }
    if (!r.forbidden) {
      // A new compatible clade is a proper union of two or more children.
      // Joining one inside child to an outside child first avoids the union.
      yes = no = true;
      return true;
    }
    for (size_t i = 0; i < r.forbidden; ++i) {
      if (!work.take(words)) return false;
      if (!__builtin_memcmp(key, bans + i * words, words * sizeof(uint64_t))) {
        no = true;
        return true;
      }
    }

    // One conditional count gives both answers by complementarity. All
    // temporaries follow the caller's live counts in the arithmetic pool.
    const auto mark = totals.checkpoint();
    const symbolic_masks need{start, r.required};
    symbolic_result present{job.memory};
    natural count{};
    int order{};
    if (!symbolic(tips, &need, 1, {key, 1}, totals, job.memory, work, present, err) ||
        (present.total.count &&
         !residual_count(present, {bans, r.forbidden}, totals, job.memory, work, count, err)) ||
        !totals.compare(count, r.mass, order)) return false;
    if (order > 0) return fail(err, errc::invalid_graph, r.leaf, "common clade count exceeds family");
    yes |= count.count != 0;
    no |= order < 0;
    return totals.rewind(mark);
  }

  bool emit(const question_set& menu) noexcept {
    if (!sink.write("site\tstates\tbinary\tmask\trequired\tforbidden\n")) return false;
    for (const auto& q : menu.rows) {
      const auto* key = menu.masks.data() + q.begin;
      bool yes{}, no{};
      for (const auto& row : live.roots) {
        if (!work.take() || !test(row, key, yes, no)) return false;
        if (yes && no) break;
      }
      if ((!no && !insert(required, key)) || (!yes && !insert(forbidden, key))) return false;
      if (!work.take(words) || !write_uint(sink, q.site) || !sink.write("\t") ||
          !write_uint(sink, q.states) || !sink.write(q.binary ? "\t1\t" : "\t0\t") ||
          !write_mask(sink, key, words) || !sink.write(!no ? "\t1\t0\n" : !yes ? "\t0\t1\n" : "\t0\t0\n"))
        return false;
    }
    return sink.flush();
  }
};

}  // namespace

bool common_clades(run& job, topology_bound_input input, const joint_state& state,
                   symbolic_masks required, symbolic_masks forbidden, natural base,
                   const adaptive_inputs& live, family_math& totals, buffer<uint64_t>& out_required,
                   buffer<uint64_t>& out_forbidden, byte_sink sink) noexcept {
  const auto mark = totals.checkpoint();
  question_set menu{job.memory};
  if (!questions(input, state, required, forbidden, base, job.opts.max_limbs, totals,
                 job.memory, job.work, menu, job.err)) return false;
  audit a{job, live, totals, size_t(input.leaves), menu.words, sink};
  if (!a.check(base) || !a.copy(a.required, required) || !a.copy(a.forbidden, forbidden) ||
      !a.emit(menu) || !totals.rewind(mark)) return false;
  out_required = static_cast<buffer<uint64_t>&&>(a.required);
  out_forbidden = static_cast<buffer<uint64_t>&&>(a.forbidden);
  return true;
}

}  // namespace matsen::larch3::family_commands
