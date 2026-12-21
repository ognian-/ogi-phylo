#pragma once

#include "topology_family_adaptive.hpp"

#include <ogi/parse_decimal_u64.hpp>
#include <ogi/sha256.hpp>

namespace matsen::larch3::family_commands::premise {

constexpr string_view continuation_v2 = "{\"schema\":\"larch3.continuation.v2\",\"source_sha256\":\"";

// The external pin attests to the preceding search and its proofs. Read
// each file once so that extraction sees exactly the bytes that were pinned.
template<size_t N>
bool pinned(run& job, bool disjoint, string_view (&data)[N + 1], buffer<uint8_t> (&raw)[N]) noexcept {
  static_assert(N == 7 || N == 12);
  const char* names[]{disjoint ? "/disjoint.json" : "/propagation.json",
                      disjoint ? "/boxes.tsv" : "/rounds.tsv",
                      disjoint ? "/trials.tsv" : "/deductions.tsv",
                      disjoint ? "/visits.tsv" : "/cross.tsv",
                      "/best.tsv", "/variants.tsv", "/common.tsv", "/schedule.tsv", "/local.tsv",
                      "/passes.tsv", "/conditional.tsv", "/inside.tsv"};
  size_t total = data[0].size();
  for (size_t i = 0; i < N; ++i) {
    // Choose the manifest from the exact bytes included in the hash.
    // Retain the ten-file v1 digest for established continuations.
    if (i == 9 && !data[1].starts_with(continuation_v2)) break;
    raw[i] = buffer<uint8_t>{job.memory, true};
    if (!job.premise(names[i], raw[i], data[i + 1])) return false;
    const auto n = data[i + 1].size();
    if (n > SIZE_MAX - total || total + n > UINT64_MAX / 8)
      return fail(job.err, errc::overflow, i,
                  disjoint ? "disjoint input size overflows" : "propagation input size overflows");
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
         fail(job.err, errc::invalid_graph, 0,
              disjoint ? "disjoint digest mismatch" : "propagation digest mismatch");
}

inline bool number(string_view text, uint64_t& n) noexcept {
  return (text.size() == 1 || (!text.empty() && text[0] != '0')) && ogi::parse_decimal_u64(text, n);
}

inline bool equals(string_view text, uint64_t expected) noexcept {
  uint64_t n{};
  return number(text, n) && n == expected;
}

inline bool flag(string_view text) noexcept { return text == "0" || text == "1"; }

inline bool decimal(string_view text, bool allow_zero = false) noexcept {
  if (text.empty() || text[0] == '0') return allow_zero && text == "0";
  for (auto c : text)
    if (c < '0' || c > '9') return false;
  return true;
}

struct tables {
  run& job;
  const size_t tips, width;
  string_view report, best, variants, common;
  bool disjoint{};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  adaptive_inputs live{job.memory};
  buffer<uint64_t> scratch{job.memory, true};
  uint64_t round{}, proofs{}, ceiling{};
  bool check_modes{};
  uint64_t price_work{};

  bool invalid(const char* explanation) noexcept {
    return fail(err, errc::invalid_graph, round, explanation);
  }

  template<class T>
  bool push(buffer<T>& dst, const T& x) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(x, err);
  }

  bool header(string_view& table, string_view names) noexcept {
    if (!work.take(table.size())) return false;
    if (!table.starts_with(names))
      return invalid(disjoint ? "invalid disjoint table header" : "invalid propagation table header");
    table = table.substr(names.size());
    return true;
  }

  template<size_t N>
  bool row(string_view& table, string_view (&fields)[N]) noexcept {
    const auto end = table.find('\n');
    if (end == string_view::npos)
      return invalid(disjoint ? "missing or unterminated disjoint row" : "missing or unterminated propagation row");
    // Charge for field splitting, validation and decimal comparisons.
    if (!work.take(end) || !work.take(end) || !work.take(end)) return false;
    auto line = table.substr(0, end);
    table = table.substr(end + 1);
    for (size_t i = 0; i < N; ++i) {
      const auto tab = line.find('\t');
      if ((tab == string_view::npos) != (i + 1 == N))
        return invalid(disjoint ? "invalid disjoint row width" : "invalid propagation row width");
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

  bool list(string_view text, bool reset = true) noexcept {
    if (reset) scratch.clear();
    if (text != "-") {
      for (;;) {
        const auto comma = text.find(',');
        if (!mask(text.substr(0, comma), scratch)) return false;
        if (comma == string_view::npos) break;
        text = text.substr(comma + 1);
      }
    }
    return true;
  }

  // The verifier that established the pin replayed the packing witnesses.
  // Here check the exact mode comparison and its link to the winning
  // fraction, including ties on the original (unreduced) direct price.
  bool mode(const string_view* p, const string_view* v, uint64_t winner,
            uint64_t cost, bool rejected) noexcept {
    uint64_t direct{}, den{}, packed{}, divisor{}, effort{};
    if (!number(p[5], direct) || !number(p[6], den) || !number(p[7], packed) ||
        !number(p[8], divisor) || !number(p[10], effort) ||
        !checked_add(price_work, cost, price_work)) return invalid("invalid continuation price");
    if (!work.take(p[11].size())) return false;
    for (char c : p[11])
      if (c == '=' && !checked_add(effort, 1, effort)) return invalid("price work overflow");
    if (effort != cost) return invalid("incorrect continuation price work");
    const bool impossible = p[11].starts_with("!");
    if (!impossible && (!den || !divisor)) return invalid("missing continuation denominator");
    using wide = __uint128_t;
    uint64_t best_n{}, best_d{}, selected{};
    for (size_t i = 0; i < 4; ++i) {
      uint64_t n{}, d{};
      if (!number(v[2 + 2*i], n) || !number(v[3 + 2*i], d) ||
          (impossible ? bool(n || d) :
           !d || ((n != direct || d != den) && wide(n) * den <= wide(direct) * d)))
        return invalid("invalid continuation mode");
      if (!i || wide(n) * best_d > wide(best_n) * d) {
        best_n = n;
        best_d = d;
        selected = i;
      }
    }
    const bool use_pack = wide(packed) * den > wide(direct) * divisor;
    return (selected == winner && rejected == (impossible || best_n > wide(ceiling) * best_d) &&
            (impossible || (best_n == (use_pack ? packed : direct) &&
                            best_d == (use_pack ? divisor : den)))) ||
           invalid("incorrect continuation mode winner");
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
        !equals(p[9], rejected))
      return invalid(disjoint ? "mislinked disjoint proof" : "mislinked propagation proof");
    return !check_modes || mode(p, v, winner, cost, rejected);
  }

  bool key(const string_view* f, uint64_t& site, uint64_t& states) noexcept {
    const auto prev = site, old = states;
    return (number(f[0], site) && site && site <= job.source.reference_sequence.size &&
            number(f[1], states) && states && states < 15 && flag(f[2]) &&
            (f[2] == "0" || !(states & (states - 1))) &&
            (site > prev || (site == prev && states > old))) ||
           invalid(disjoint ? "invalid disjoint question order" : "invalid propagation question order");
  }

  // Read only the scalar links from the canonical, already pinned report.
  string_view field(string_view label) const noexcept {
    const auto pos = report.find(label);
    if (pos == string_view::npos) return {};
    const auto value = report.substr(pos + label.size());
    const auto end = value.find(',');
    return value.substr(0, end == string_view::npos ? value.find('}') : end);
  }

  bool common_proof() noexcept {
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
    return true;
  }
};

}  // namespace matsen::larch3::family_commands::premise
