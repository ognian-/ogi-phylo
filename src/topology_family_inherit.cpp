#include "topology_family_inherit.hpp"
#include "topology_family_premise.hpp"

namespace matsen::larch3::family_commands {
namespace {
using namespace premise;

// Lineage counts can exceed machine integers. Check conservation directly
// on decimal strings. The continuation recomputes its own exact counts.
bool sum(string_view a, string_view b, string_view total) noexcept {
  size_t i = a.size(), j = b.size(), k = total.size();
  unsigned carry{};
  while (k) {
    if (i) carry += unsigned(a[--i] - '0');
    if (j) carry += unsigned(b[--j] - '0');
    if (unsigned(total[--k] - '0') != carry % 10) return false;
    carry /= 10;
  }
  return !i && !j && !carry;
}

struct question {
  string_view yes, no;
  size_t offset;
  unsigned rejected, claimed;
};

struct rejection {
  size_t first, second;
  unsigned bits;
};

struct reader : tables {
  string_view rounds, deductions, cross;
  joint_pairs clauses{job.memory, width};
  buffer<uint64_t> need{job.memory, true}, ban{job.memory, true};
  buffer<uint64_t> masks{job.memory, true};
  buffer<question> menu{job.memory, true};
  buffer<rejection> excluded{job.memory, true};
  uint64_t seed{}, step{}, next_step{}, roots{}, tests{}, pairs{};
  string_view expected{};

  bool lineage(string_view text, buffer<uint64_t>& out) noexcept {
    if (!list(text)) return false;
    if (step == 1) {
      out = static_cast<buffer<uint64_t>&&>(scratch);
      scratch = buffer<uint64_t>{job.memory, true};
      return true;
    }
    if (!work.take(out.size())) return false;
    if (scratch.size() != out.size() ||
        (out.size() && __builtin_memcmp(scratch.data(), out.data(), out.size() * sizeof(uint64_t))))
      return invalid("propagation did not inherit exactly the preceding deductions");
    return true;
  }

  bool singles(bool paired, string_view mass) noexcept {
    menu.clear();
    uint64_t site{}, states{};
    while (!deductions.empty()) {
      uint64_t id{};
      const auto prefix = deductions.substr(0, 21);
      if (!work.take(prefix.size())) return false;
      if (!number(prefix.substr(0, prefix.find('\t')), id) || id < round)
        return invalid("invalid deduction round");
      if (id > round) break;
      string_view f[16];
      if (!row(deductions, f) || !key(f + 2, site, states)) return false;
      if (!equals(f[1], menu.size() + 1) || !decimal(f[6]) || !decimal(f[7]) ||
          !sum(f[6], f[7], mass) || !decimal(f[8]) || !decimal(f[9]) ||
          !flag(f[12]) || !flag(f[13]) || !flag(f[14]) || !flag(f[15]))
        return invalid("invalid propagation deduction");
      const auto bits = [](string_view a, string_view b) noexcept {
        return unsigned(a == "1") + 2 * unsigned(b == "1");
      };
      const auto direct = bits(f[12], f[13]);
      if (paired && direct) return invalid("pair probes before singleton fixed point");
      if (!proof(f[10], direct & 1) || !proof(f[11], direct & 2) ||
          !push(menu, question{f[6], f[7], masks.size(), direct, bits(f[14], f[15])}) ||
          !mask(f[5], masks)) return false;
      ++tests;
    }
    return true;
  }

  bool pair(size_t i, size_t j) noexcept {
    string_view f[12];
    if (!row(cross, f)) return false;
    uint64_t flags{};
    auto& x = menu[i];
    auto& y = menu[j];
    if (!equals(f[0], round) || !equals(f[1], i + 1) || !equals(f[2], j + 1) ||
        !number(f[11], flags) || flags > 15)
      return invalid("invalid propagation pair references");
    unsigned possible{};
    for (unsigned k = 0; k < 4; ++k) {
      const bool reject = flags & (1u << k);
      if (!decimal(f[3 + k], true)) return invalid("invalid propagation pair count");
      if (f[3 + k] == "0") {
        if (f[7 + k] != "0" || reject) return invalid("priced an empty answer");
      } else {
        if (!proof(f[7 + k], reject)) return false;
        if (!reject) possible |= 1u << k;
      }
    }
    if (!sum(f[3], f[4], x.yes) || !sum(f[5], f[6], x.no) ||
        !sum(f[3], f[5], y.yes) || !sum(f[4], f[6], y.no))
      return invalid("inconsistent propagation pair marginals");
    x.rejected |= unsigned(!(possible & 3)) + 2 * unsigned(!(possible & 12));
    y.rejected |= unsigned(!(possible & 5)) + 2 * unsigned(!(possible & 10));
    ++pairs;
    return !flags || push(excluded, rejection{x.offset, y.offset, unsigned(flags)});
  }

  bool retain() noexcept {
    if (!live.save(size_t(seed), width, {need.data(), need.size() / width},
                   {ban.data(), ban.size() / width}, {}, work, err)) return false;
    // The pair is local to this seed. Its rejected conjunction persists
    // through every later restriction of the same family. Only after the
    // final step do we know that the seed itself was not eliminated.
    for (const auto& item : excluded) {
      if (!work.take(4)) return false;
      for (unsigned k = 0; k < 4; ++k)
        if ((item.bits & (1u << k)) &&
            !clauses.add(size_t(seed), masks.data() + item.first, !(k & 2),
                         masks.data() + item.second, !(k & 1), work, err)) return false;
    }
    return true;
  }

  bool trace() noexcept {
    string_view f[17];
    if (!row(rounds, f)) return false;
    const auto previous = seed;
    uint64_t arity{}, types{};
    if (!equals(f[0], ++round) || !number(f[1], seed) || seed > SIZE_MAX || !number(f[2], step) ||
        !decimal(f[5]) || !number(f[6], arity) || arity < 2 || arity > tips ||
        !number(f[7], types) || !types || types > arity || !decimal(f[8]) || !flag(f[10]) ||
        !decimal(f[13], true) || !decimal(f[14], true) || !sum(f[13], f[14], f[5]))
      return invalid("invalid propagation round");

    if (expected.empty()) {
      if (seed <= previous || step != 1) return invalid("invalid propagation seed order");
      ++roots;
      masks.clear();
      excluded.clear();
    } else if (seed != previous || step != next_step || f[5] != expected) {
      return invalid("broken propagation lineage");
    }
    const bool rejected = f[10] == "1", root = f[11] == "root", paired = f[11] == "pair";
    if ((!root && !paired && f[11] != "single") || (rejected && !root) || (root && !rejected && step > 1))
      return invalid("invalid propagation stage");
    if (!lineage(f[3], need) || !lineage(f[4], ban) || !proof(f[9], rejected) || !singles(paired, f[5]))
      return false;
    if ((root && !menu.empty()) || (paired && menu.size() < 2)) return invalid("invalid propagation menu");
    if (paired)
      for (size_t i = 0; i < menu.size(); ++i)
        for (size_t j = i + 1; j < menu.size(); ++j)
          if (!pair(i, j)) return false;

    bool changed{}, conflict{};
    for (const auto& q : menu) {
      if (!work.take()) return false;
      if (q.claimed != q.rejected) return invalid("inconsistent propagation cuts");
      if (!q.rejected) continue;
      changed = true;
      conflict |= q.rejected == 3;
      auto& dest = q.rejected & 1 ? ban : need;
      for (size_t w = 0; w < width; ++w)
        if (!push(dest, masks[q.offset + w])) return false;
    }
    const bool lost = f[14] != "0", kept = f[13] != "0", again = lost && kept;
    if (lost != (rejected || changed) || ((rejected || conflict) && kept) ||
        f[12] != (rejected ? "rejected" : root ? "carried" : !kept ? "closed" : again ? "reduce" : "fixed"))
      return invalid("inconsistent propagation status");
    uint64_t score{};
    if (f[15] == "-") {
      if (f[16] != "-" && (again || f[16] != "0")) return invalid("invalid propagation tree count");
    } else if (!kept || again || !number(f[15], score) || score > ceiling || !decimal(f[16])) {
      return invalid("invalid propagation control score");
    }
    expected = again ? f[13] : string_view{};
    next_step = step + 1;
    return again || !kept || retain();
  }

  bool parse() noexcept {
    if (report.size() > UINT64_MAX / 16 || !work.take(16 * report.size())) return false;
    constexpr string_view prefix = "{\"schema\":\"larch3.propagation.v1\",\"source_sha256\":\"";
    if (!report.starts_with(prefix) || report.substr(prefix.size(), 64) != string_view{job.pin} ||
        !number(field("\"ceiling\":"), ceiling) ||
        field("\"conditional\":") != (job.opts.if_better ? "true" : "false"))
      return invalid("incompatible propagation report");
    if (!header(rounds, "round\tseed\tstep\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells\tproof"
                        "\trejected\tstage\tstatus\tkept\tremoved\tscore\ttrees\n") ||
        !header(deductions, "round\tindex\tsite\tstates\tbinary\tmask\tyes_mass\tno_mass\tyes_cells\tno_cells"
                            "\tyes_proof\tno_proof\tyes_rejected\tno_rejected\tcut_yes\tcut_no\n") ||
        !header(cross, "round\tfirst\tsecond\tyy_mass\tyn_mass\tny_mass\tnn_mass\tyy_proof\tyn_proof"
                       "\tny_proof\tnn_proof\trejected\n") ||
        !header(best, "record\ttarget\tperfect\tpositive\tbase\tdirect_n\tdirect_d\tpacked_n\tpacked_d"
                      "\trejected\twork\tpacking\n") ||
        !header(variants, "proof\twinner\tn0\td0\tn1\td1\tn2\td2\tn3\td3\twork\n") ||
        !header(common, "site\tstates\tbinary\tmask\trequired\tforbidden\n")) return false;
    while (!rounds.empty())
      if (!trace()) return false;
    if (!expected.empty() || !deductions.empty() || !cross.empty())
      return invalid("incomplete propagation or surplus decisions");

    if (!common_proof()) return false;
    if (!best.empty() || !variants.empty() || !equals(field("\"roots\":"), roots) ||
        !equals(field("\"rounds\":"), round) || !equals(field("\"open\":"), live.roots.size()) ||
        !equals(field("\"questions\":"), tests) || !equals(field("\"pairs\":"), pairs) ||
        !equals(field("\"proofs\":"), proofs))
      return invalid("inconsistent propagation totals");
    return work.take(0);
  }
};

}  // namespace

bool read_inherited(run& job, string_view result_json, size_t tips, adaptive_inputs& seeds,
                    joint_pairs& clauses) noexcept {
  if (!job.opts.extend || !job.opts.reuse || result_json.empty() || tips < 2 || tips > SIZE_MAX / 2 ||
      clauses.words != (tips - 1) / 64 + 1)
    return fail(job.err, errc::invalid_graph, 0, "invalid propagation inputs");
  buffer<uint8_t> raw[7];
  string_view data[8]{result_json};
  if (!pinned(job, false, data, raw)) return false;
  reader r{{job, tips, clauses.words, data[1], data[5], data[6], data[7]}, data[2], data[3], data[4]};
  if (!r.parse()) return false;
  seeds = static_cast<adaptive_inputs&&>(r.live);
  clauses = static_cast<joint_pairs&&>(r.clauses);
  return true;
}

}  // namespace matsen::larch3::family_commands
