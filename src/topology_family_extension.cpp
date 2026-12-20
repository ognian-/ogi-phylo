#include "topology_family_questions.hpp"
#include "topology_family_seed.hpp"
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::family_commands {
namespace {

struct trial {
  size_t proof{};  // 1-based position of the present side, absent side follows.
  bool yes{}, no{};
};

struct choice {
  size_t row{};
  natural key[4]{};  // Larger and smaller live box, then larger and smaller live mass.
};

struct extension {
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
  byte_sink families{}, probes{}, wide{}, triangles{}, pooled{};
  uint64_t pricing_work{}, ranking_work{}, scoring_work{};
  size_t nodes{}, splits{}, open{}, rejected{}, candidates{}, proofs{};
  natural residual{}, largest{};
  multiset_result scored{};

  bool invalid(size_t id, const char* text) noexcept { return fail(err, errc::invalid_graph, id, text); }

  // Read IDs in seed order. Unknown or repeated IDs are errors, even
  // if the previous sweep proved every available family impossible.
  bool select(buffer<uint8_t>& focus) noexcept {
    if (!work.take(seeds.roots.size()) || !focus.resize(seeds.roots.size(), err)) return false;
    if (!job.opts.focus) return true;
    const string_view ids{job.opts.focus};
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

  bool load(adaptive_inputs::root seed) noexcept {
    auto offset = seed.begin;
    const auto copy = [&](buffer<uint64_t>& out, size_t count) noexcept {
      const auto n = width * count;
      out.clear();
      if (!work.take(n) || !out.resize(n, err)) return false;
      for (size_t i = 0; i < n; ++i) out[i] = seeds.masks[offset++];
      return true;
    };
    return copy(required, seed.required) && copy(forbidden, seed.forbidden);
  }

  template <class Visit>
  bool child(const uint64_t* mask, bool yes, Visit visit) noexcept {
    auto& out = yes ? required : forbidden;
    const auto mark = out.size();
    if (!work.take(width)) return false;
    for (size_t w = 0; w < width; ++w)
      if ((out.size() == out.capacity() && !work.take(out.size())) || !out.push(mask[w], err)) return false;
    return visit() && out.resize(mark, err);
  }

  bool bound(bool& exclude, bool root) noexcept {
    const auto begin = work.used;
    if (root) {
      bool unused{};
      if (!price_wide(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                      triangles, unused, err, nullptr, false, true) ||
          !price_wide(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                      pooled, unused, err, nullptr, true, false)) return false;
    }
    if (!price_wide(input, ceiling, plan, price, state, need(), avoid(), memory, work,
                    wide, exclude, err)) return false;
    ++proofs;
    pricing_work += work.used - begin;
    return true;
  }

  // Rows arrive in (site, states) order. Preserve the first tied row.
  bool rank(size_t i, const clade_question& q, trial cuts, choice& best) noexcept {
    choice next{i, {q.yes_cells, q.no_cells, q.yes_mass, q.no_mass}};
    if (cuts.yes) next.key[0] = next.key[2] = {};
    if (cuts.no) next.key[1] = next.key[3] = {};
    for (size_t j = 0; j < 4; j += 2) {
      int order{};
      if (!totals.compare(next.key[j], next.key[j + 1], order)) return false;
      if (order < 0) {
        const auto swap = next.key[j];
        next.key[j] = next.key[j + 1];
        next.key[j + 1] = swap;
      }
    }
    int order{};
    if (i)
      for (size_t j = 0; j < 4 && !order; ++j)
        if (!totals.compare(next.key[j], best.key[j], order)) return false;
    if (!i || order < 0) best = next;
    return true;
  }

  bool compare(size_t seed, natural total, question_set& set, choice& best, trial& selected) noexcept {
    const auto start = work.used, prior = pricing_work;
    if (!questions(input, state, need(), avoid(), total, job.opts.max_limbs, totals, memory, work, set, err))
      return false;
    buffer<trial> tests{memory, true};
    if (!work.take(set.rows.size()) || !tests.resize(set.rows.size(), err)) return false;
    choice chart{};
    for (size_t i = 0; i < set.rows.size(); ++i) {
      const auto& q = set.rows[i];
      auto& t = tests[i];
      t.proof = proofs + 1;
      const auto* key = set.masks.data() + q.begin;
      if (!child(key, true, [&]() noexcept { return bound(t.yes, false); }) ||
          !child(key, false, [&]() noexcept { return bound(t.no, false); }) ||
          !rank(i, q, {}, chart) || !rank(i, q, t, best)) return false;
    }
    ranking_work += (work.used - start) - (pricing_work - prior);
    if (!tests.empty()) selected = tests[best.row];
    for (size_t i = 0; i < set.rows.size(); ++i) {
      const auto& q = set.rows[i];
      const auto t = tests[i];
      if (!work.take(width) || !write_uint(probes, seed) || !number(probes, q.site) ||
          !number(probes, q.states) || !number(probes, q.binary) || !probes.write("\t") ||
          !write_mask(probes, set.masks.data() + q.begin, width) ||
          !digits(probes, q.yes_mass) || !digits(probes, q.no_mass) ||
          !digits(probes, q.yes_cells) || !digits(probes, q.no_cells) ||
          !number(probes, t.proof) || !number(probes, t.proof + 1) ||
          !number(probes, t.yes) || !number(probes, t.no) ||
          !number(probes, i == chart.row) || !number(probes, i == best.row) ||
          !probes.write("\n")) return false;
      ++candidates;
    }
    return true;
  }

  bool control(size_t seed, const profile_report& p, family_math& math, bool exclude) noexcept {
    const auto start = work.used;
    multiset_result local{};
    if (!score_block(input, p, ceiling, need(), avoid(), math, memory, work, local, err)) return false;
    scoring_work += work.used - start;
    natural count{};
    if (local.count.count) {
      if (exclude) return invalid(seed, "wide bound rejected a feasible family");
      if (!totals.import_count(math, local.count, count)) return false;
      if (local.score < scored.score) {
        scored.score = local.score;
        scored.count = count;
      } else if (local.score == scored.score && !totals.add(scored.count, count, scored.count))
        return false;
    }
    return (count.count ? number(families, local.score) : families.write("\t-")) &&
           digits(families, count) && families.write("\n");
  }

  // Rebuild selected children with the full profiler. Their exact counts
  // and chart sizes must match both sides of the cheaper question probe.
  bool visit(size_t seed, bool focus, size_t parent = 0, bool yes = false, size_t proof = 0,
             bool exclude = false, natural expected = {}, natural box = {}) noexcept {
    family_math math{memory, work, job.opts.max_limbs, 0, err};
    symbolic_result tree{memory};
    profile_report p{memory};
    const auto req = need();
    natural mass{}, cells{};
    if (!symbolic(input.leaves, &req, 1, {}, math, memory, work, tree, err) ||
        !profile_hierarchy(input, tree, avoid(), math, memory, work, p, err) ||
        !totals.import_count(math, p.residual, mass) ||
        !totals.import_count(math, p.max_cells, cells)) return false;
    if (!mass.count) return invalid(seed, "empty extension family");
    int cmp{};
    question_set set{memory};
    choice best{};
    trial selected{};
    if (parent) {
      if (!totals.compare(mass, expected, cmp) || (!cmp && !totals.compare(cells, box, cmp))) return false;
      if (cmp) return invalid(seed, "selected child disagrees with lookahead");
    } else {
      if (!bound(exclude, true)) return false;
      proof = proofs;
      // Even if the parent closes, retain the two-sided experiment.
      if (focus && !compare(seed, mass, set, best, selected)) return false;
    }

    const bool split = !exclude && !set.rows.empty();
    const auto id = ++nodes;
    if (!work.take() || !write_uint(families, id) || !number(families, seed) ||
        !number(families, parent) || !families.write(!parent ? "\troot" : yes ? "\tyes" : "\tno") ||
        !list(need()) || !list(avoid()) || !digits(families, mass) || !number(families, p.max_arity) ||
        !number(families, p.max_types) || !digits(families, cells) || !number(families, p.active_sites) ||
        !number(families, p.constant) || !number(families, proof) || !number(families, exclude) ||
        !families.write(split ? "\tsplit" : exclude ? "\trejected" : "\topen")) return false;
    if (split) {
      ++splits;
      const auto q = set.rows[best.row];
      const auto* key = set.masks.data() + q.begin;
      natural sum{};
      if (!totals.add(q.yes_mass, q.no_mass, sum) || !totals.compare(sum, mass, cmp)) return false;
      if (cmp) return invalid(seed, "question split changed total mass");
      return families.write("\t-\t-\n") &&
             child(key, true, [&]() noexcept {
               return visit(seed, false, id, true, selected.proof, selected.yes, q.yes_mass, q.yes_cells);
             }) &&
             child(key, false, [&]() noexcept {
               return visit(seed, false, id, false, selected.proof + 1, selected.no, q.no_mass, q.no_cells);
             });
    }
    if (exclude) {
      ++rejected;
    } else {
      ++open;
      if (!totals.add(residual, mass, residual) || !totals.compare(cells, largest, cmp)) return false;
      if (cmp > 0) largest = cells;
    }
    if (job.opts.partitioned) return control(seed, p, math, exclude);
    return families.write("\t-\t-\n");
  }

  bool solve() noexcept {
    buffer<uint8_t> focus{memory, true};
    if (!select(focus)) return false;
    constexpr string_view header{"record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n"
                                 "\tpacked_d\trejected\twork\tpacking\n"};
    if (!wide.write(header) || !triangles.write(header) || !pooled.write(header) ||
        !families.write("node\tseed\tparent\tbranch\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells"
                        "\tactive\tconstant\tproof\trejected\tstatus\tscore\ttrees\n") ||
        !probes.write("seed\tsite\tstates\tbinary\tmask\tyes_mass\tno_mass\tyes_cells\tno_cells"
                      "\tyes_proof\tno_proof\tyes_rejected\tno_rejected\tchart\tpriced\n")) return false;
    for (size_t i = 0; i < seeds.roots.size(); ++i) {
      const auto seed = seeds.roots[i];
      if (!load(seed) || !visit(seed.leaf, focus[i])) return false;
    }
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
    return wide.flush() && triangles.flush() && pooled.flush() && families.flush() && probes.flush();
  }

  bool report(byte_sink sink) noexcept {
    buffer<char> mass{memory, true}, cells{memory, true}, winners{memory, true};
    if (!totals.decimal(residual, mass) || !totals.decimal(largest, cells)) return false;
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.extension.v1").field("source_sha256", job.pin)
        .field("ceiling", ceiling).field("conditional", job.opts.if_better)
        .field("premise_sha256", job.opts.extend).field("focus", job.opts.focus ? job.opts.focus : "")
        .field("partitioned", job.opts.partitioned).field("roots", seeds.roots.size())
        .field("nodes", nodes).field("open", open).field("rejected", rejected)
        .field("splits", splits).field("candidates", candidates).field("proofs", proofs)
        .field("max_cells", string_view{cells.data(), cells.size()})
        .field("residual", string_view{mass.data(), mass.size()})
        .field("pricing_work", pricing_work).field("ranking_work", ranking_work);
    if (job.opts.partitioned) {
      if (!totals.decimal(scored.count, winners)) return false;
      if (scored.count.count) j.field("score", scored.score);
      j.field("trees", string_view{winners.data(), winners.size()}).field("scoring_work", scoring_work);
    }
    return j.end().finish_line();
  }

  bool tables(size_t i = 0) noexcept {
    const char* names[]{"/families.tsv", "/questions.tsv", "/wide.tsv", "/triangles.tsv", "/pooled.tsv"};
    byte_sink* sinks[]{&families, &probes, &wide, &triangles, &pooled};
    if (i == sizeof(names) / sizeof(*names)) return solve();
    return job.artifact(names[i], [&](byte_sink sink) noexcept {
      *sinks[i] = sink;
      return tables(i + 1);
    });
  }
};

}  // namespace

bool extend_partitions(run& job, topology_bound_input input, uint64_t ceiling, const hierarchy_plan& plan,
                       const plan_prices& price, const joint_state& state, family_math& totals,
                       const multiset_result& optimum) noexcept {
  extension s{job, input, ceiling, plan, price, state, totals, optimum};
  return read_seeds(job, price.reuse, input.leaves, s.seeds) && s.tables() &&
         job.artifact("/extension.json", [&](byte_sink sink) noexcept { return s.report(sink); });
}

}  // namespace matsen::larch3::family_commands
