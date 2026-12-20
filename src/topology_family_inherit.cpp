#include "topology_family_inherit.hpp"

#include <ogi/parse_decimal_u64.hpp>
#include <ogi/sha256.hpp>

namespace matsen::larch3::family_commands {
namespace {

// The external pin attests to the preceding search and its proofs. Read
// each file once so that extraction sees exactly the bytes that were pinned.
bool pinned(run& job, string_view (&data)[8], buffer<uint8_t> (&raw)[7]) noexcept {
  const char* names[]{"/propagation.json", "/rounds.tsv", "/deductions.tsv", "/cross.tsv",
                      "/best.tsv", "/variants.tsv", "/common.tsv"};
  size_t total = data[0].size();
  for (size_t i = 0; i < 7; ++i) {
    raw[i] = buffer<uint8_t>{job.memory, true};
    if (!job.premise(names[i], raw[i], data[i + 1])) return false;
    const auto n = data[i + 1].size();
    if (n > SIZE_MAX - total || total + n > UINT64_MAX / 8)
      return fail(job.err, errc::overflow, i, "propagation input size overflows");
    total += n;
  }
  buffer<uint8_t> bytes{job.memory, true};
  if (!job.work.take(total) || !bytes.resize(total, job.err)) return false;
  size_t start{};
  for (const auto text : data) {
    if (!job.work.take(text.size())) return false;
    if (!text.empty()) __builtin_memcpy(bytes.data() + start, text.data(), text.size());
    start += text.size();
  }
  ogi::sha256_digest hash{};
  hash_text computed{};
  if (!job.work.take(total) || !ogi::sha256({bytes.data(), bytes.size()}, hash)) return false;
  format_hash(hash, computed);
  return string_view{computed} == string_view{job.opts.extend} ||
         fail(job.err, errc::invalid_graph, 0, "propagation digest mismatch");
}

bool number(string_view text, uint64_t& n) noexcept {
  return (text.size() == 1 || (!text.empty() && text[0] != '0')) && ogi::parse_decimal_u64(text, n);
}

bool equals(string_view text, uint64_t expected) noexcept {
  uint64_t n{};
  return number(text, n) && n == expected;
}

bool flag(string_view text) noexcept { return text == "0" || text == "1"; }

bool decimal(string_view text, bool allow_zero = false) noexcept {
  if (text.empty() || text[0] == '0') return allow_zero && text == "0";
  for (auto c : text)
    if (c < '0' || c > '9') return false;
  return true;
}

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

struct reader {
  run& job;
  const size_t tips, width;
  string_view report, rounds, deductions, cross, best, variants, common;
  topology_bound_meter& work{job.work};
  error& err{job.err};
  adaptive_inputs live{job.memory};
  joint_pairs clauses{job.memory, width};
  buffer<uint64_t> need{job.memory, true}, ban{job.memory, true}, scratch{job.memory, true};
  buffer<uint64_t> masks{job.memory, true};
  buffer<question> menu{job.memory, true};
  buffer<rejection> excluded{job.memory, true};
  uint64_t seed{}, step{}, next_step{}, round{}, roots{}, proofs{}, tests{}, pairs{}, ceiling{};
  string_view expected{};

  bool invalid(const char* explanation) noexcept {
    return fail(err, errc::invalid_graph, round, explanation);
  }

  template<class T>
  bool push(buffer<T>& dst, const T& x) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(x, err);
  }

  bool header(string_view& table, string_view names) noexcept {
    if (!work.take(table.size())) return false;
    if (!table.starts_with(names)) return invalid("invalid propagation table header");
    table = table.substr(names.size());
    return true;
  }

  template<size_t N>
  bool row(string_view& table, string_view (&fields)[N]) noexcept {
    const auto end = table.find('\n');
    if (end == string_view::npos) return invalid("missing or unterminated propagation row");
    // Charge for field splitting, validation and decimal comparisons.
    if (!work.take(end) || !work.take(end) || !work.take(end)) return false;
    auto line = table.substr(0, end);
    table = table.substr(end + 1);
    for (size_t i = 0; i < N; ++i) {
      const auto tab = line.find('\t');
      if ((tab == string_view::npos) != (i + 1 == N)) return invalid("invalid propagation row width");
      fields[i] = line.substr(0, tab);
      if (i + 1 < N) line = line.substr(tab + 1);
    }
    return true;
  }

  bool mask(string_view text, buffer<uint64_t>& out) noexcept {
    if (text.empty() || text[0] == '0' || text.size() > (tips - 1) / 4 + 1)
      return invalid("invalid inherited mask width");
    const auto start = out.size();
    for (size_t i = 0; i < width; ++i)
      if (!push(out, uint64_t{})) return false;
    for (size_t i = 0; i < text.size(); ++i) {
      const char c = text[text.size() - i - 1];
      unsigned digit{};
      if (c >= '0' && c <= '9') digit = unsigned(c - '0');
      else if (c >= 'a' && c <= 'f') digit = unsigned(c - 'a') + 10;
      else return invalid("invalid inherited mask digit");
      out[start + i / 16] |= uint64_t{digit} << (4 * (i % 16));
    }
    size_t bits{};
    if (!work.take(width)) return false;
    for (size_t w = 0; w < width; ++w) bits += unsigned(__builtin_popcountll(out[start + w]));
    if (bits < 2 || bits >= tips || (tips % 64 && (out[start + width - 1] >> (tips % 64))))
      return invalid("expected a proper inherited clade");
    return true;
  }

  bool list(string_view text, buffer<uint64_t>& out) noexcept {
    scratch.clear();
    if (text != "-") {
      for (;;) {
        const auto comma = text.find(',');
        if (!mask(text.substr(0, comma), scratch)) return false;
        if (comma == string_view::npos) break;
        text = text.substr(comma + 1);
      }
    }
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

  // Every nonempty branch has exactly one price row and one mode row,
  // in the writer's traversal order. The pinned pricing audit supplies
  // the arithmetic justification for each exclusion.
  bool proof(string_view id, bool rejected) noexcept {
    string_view p[12], v[11];
    if (!row(best, p) || !row(variants, v)) return false;
    uint64_t winner{}, cost{};
    if (!equals(id, ++proofs) || v[0] != id || !number(v[1], winner) || winner > 3 ||
        !number(v[10], cost) || !cost || p[0] != "partition" || !equals(p[1], ceiling) ||
        !equals(p[9], rejected)) return invalid("mislinked propagation proof");
    return true;
  }

  bool key(const string_view* f, uint64_t& site, uint64_t& states) noexcept {
    const auto prev = site, old = states;
    return (number(f[0], site) && site && site <= job.source.reference_sequence.size &&
            number(f[1], states) && states && states < 15 && flag(f[2]) &&
            (f[2] == "0" || !(states & (states - 1))) &&
            (site > prev || (site == prev && states > old))) ||
           invalid("invalid propagation question order");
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
    if (!list(f[3], need) || !list(f[4], ban) || !proof(f[9], rejected) || !singles(paired, f[5]))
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

  // Read only the scalar links from the canonical, already pinned report.
  string_view field(string_view label) const noexcept {
    const auto pos = report.find(label);
    if (pos == string_view::npos) return {};
    const auto value = report.substr(pos + label.size());
    const auto end = value.find(',');
    return value.substr(0, end == string_view::npos ? value.find('}') : end);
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

    uint64_t site{}, states{};
    while (!common.empty()) {
      string_view f[6];
      scratch.clear();
      if (!row(common, f) || !key(f, site, states) || !mask(f[3], scratch)) return false;
      if (live.roots.empty() || !flag(f[4]) || !flag(f[5]) || (f[4] == "1" && f[5] == "1"))
        return invalid("invalid common-clade labels");
    }
    if (!live.roots.empty()) {
      const auto final = field("\"common_rejected\":");
      if (final != "true" && final != "false") return invalid("missing common price");
      if (!proof(field("\"proofs\":"), final == "true")) return false;
    }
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
  if (!pinned(job, data, raw)) return false;
  reader r{job, tips, clauses.words, data[1], data[2], data[3], data[4], data[5], data[6], data[7]};
  if (!r.parse()) return false;
  seeds = static_cast<adaptive_inputs&&>(r.live);
  clauses = static_cast<joint_pairs&&>(r.clauses);
  return true;
}

}  // namespace matsen::larch3::family_commands
