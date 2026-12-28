#pragma once

#include "topology_certify_refinement.hpp"
#include "topology_certify_structure.hpp"
#include "topology_certify_surplus.hpp"
#include "topology_certify_verify.hpp"
#include "topology_certify_weighted.hpp"

#include <ogi/parse_decimal_u64.hpp>

namespace matsen::topology_certify_detail { struct topology_reprice_result; }

namespace matsen::larch3::topology_receipt_detail {

using ogi::string_view;

bool load_bytes(const char* path, buffer<uint8_t>&, topology_bound_meter&, error&) noexcept;

inline bool blank(char c) noexcept { return c == ' ' || c == '\t' || c == '\r'; }

inline string_view token(string_view& line) noexcept {
  size_t from{};
  while (from < line.size() && blank(line[from])) ++from;
  size_t end = from;
  while (end < line.size() && !blank(line[end])) ++end;
  const auto word = line.substr(from, end - from);
  line = line.substr(end);
  return word;
}

struct field { string_view key, value; };

struct fields {
  buffer<field> entries;
  size_t offset{};
  explicit fields(memory_budget& m) noexcept : entries{m, true} {}

  string_view find(string_view key) const noexcept {
    for (const auto& entry : entries) if (entry.key == key) return entry.value;
    return {};
  }

  bool parse(string_view line, size_t position, topology_bound_meter& work, error& err) noexcept {
    entries.clear();
    offset = position;
    for (auto item = token(line); !item.empty(); item = token(line)) {
      const auto at = item.find('=');
      if (at == string_view::npos || !at || at + 1 == item.size())
        return fail(err, errc::malformed, offset, "invalid topology receipt field");
      const auto key = item.substr(0, at);
      if (!work.take(entries.size() + 1)) return false;
      if (!find(key).empty())
        return fail(err, errc::malformed, offset, "duplicate topology receipt field");
      if (!entries.push({key, item.substr(at + 1)}, err)) return false;
    }
    return true;
  }

  bool number(string_view key, uint64_t& number, error& err, bool optional = false) const noexcept {
    const auto text = find(key);
    if (text.empty() && optional) { number = 0; return true; }
    if (!ogi::parse_decimal_u64(text, number))
      return fail(err, errc::malformed, offset, "missing or invalid numeric topology receipt field");
    return true;
  }

  bool flag(string_view key, bool& value, error& err) const noexcept {
    uint64_t number_value{};
    if (!number(key, number_value, err)) return false;
    if (number_value > 1)
      return fail(err, errc::malformed, offset, "topology receipt flag must be binary");
    value = number_value != 0;
    return true;
  }

  bool digest(string_view key, ogi::sha256_digest& value, error& err) const noexcept {
    const auto text = find(key);
    if (text.size() != 2 * sizeof(value.bytes))
      return fail(err, errc::malformed, offset, "missing topology receipt SHA-256");
    const auto digit = [](char c) noexcept -> int {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      return -1;
    };
    for (size_t i = 0; i < sizeof(value.bytes); ++i) {
      const auto hi = digit(text[2*i]), lo = digit(text[2*i+1]);
      if (hi < 0 || lo < 0)
        return fail(err, errc::malformed, offset, "invalid topology receipt SHA-256 digit");
      value.bytes[i] = uint8_t(16 * hi + lo);
    }
    return true;
  }
};

inline bool same_digest(const ogi::sha256_digest& left, const ogi::sha256_digest& right) noexcept {
  for (size_t i = 0; i < sizeof(left.bytes); ++i) if (left.bytes[i] != right.bytes[i]) return false;
  return true;
}

enum class row_kind : uint8_t {
  choice, pair, group, site, trial, stage, connector, packing, mixed, block, split, round, split_case,
  count_block, count_site, count_pair,
  structure, structure_site, rank, clause, cut, allocation, binding,
  weight, weight_site, marker, component, selection, dual, bank, congruence,
  reprice, reprice_case, reprice_cut, catalogue, refinement,
  complement_components, complement_component, continuation,
  shell_site, shell_group, hybrid, dicut,
  count
};

struct row_rule { const char* suffix; const char* count; bool ordinal; };
inline constexpr row_rule rules[]{
  {"choice","choice_rows",true},{"pair","pair_rows",true},{"group","group_rows",true},
  {"site","complement_site_rows",true},{"trial","trial_rows",true},{"stage","stage_rows",true},
  {"connector","",false},{"packing","",true},{"mixed","",false},{"block","",true},
  {"split","",true},{"round","",false},{"case","",false},
  {"count_block","multiblock_rows",true},{"count_site","",false},{"count_pair","multiblock_pair_rows",true},
  {"structural_block","structural_rows",true},{"structural_site","",false},
  {"structural_rank","structural_rank_rows",true},{"structural_clause","structural_clause_rows",true},
  {"structural_cut","structural_cut_rows",false},{"structural_allocation","structural_allocation_rows",false},
  {"structural_binding","structural_binding_rows",false},
  {"weight_row","weight_rows",true},{"weight_site","",false},{"weight_marker","weight_marker_rows",false},
  {"weight_component","weight_component_rows",false},{"weight_selection","weight_selection_rows",true},
  {"weight_dual","weight_dual_rows",true},{"weight_bank","weight_bank_rows",false},
  {"weight_congruence","weight_congruence_rows",true},{"reprice","reprice_rows",true},{"reprice_case","",false},
  {"reprice_cut","",false},{"reprice_catalogue","",false},{"refinement","refinement_rows",true},
  {"complement_components","complement_components_rows",false},
  {"complement_component","complement_component_rows",true},{"continuation","continuation_rows",false},
  {"shell_site","shell_site_rows",true},{"shell_group","shell_group_rows",true},
  {"hybrid","hybrid_rows",true},{"dicut","dicut_rows",true}
};
inline constexpr auto row_kinds = size_t(row_kind::count);
static_assert(sizeof(rules) / sizeof(*rules) == row_kinds);

inline bool hybrid_version(uint64_t version) noexcept { return version == 5 || version == 6; }

struct record {
  row_kind kind{};
  uint8_t domain{};
  size_t offset{};
  string_view payload;
};

struct frame {
  fields header;
  buffer<record> rows;
  // 0 is unscoped, 1 is full, and 2 is complement or retained.
  uint64_t counts[row_kinds][3]{};
  explicit frame(memory_budget& m) noexcept : header{m}, rows{m, true} {}

  bool shape(const fields& body, row_kind kind, size_t& domain, error& err) const noexcept {
    const auto value = body.find("domain");
    if (kind == row_kind::site) {
      domain = 2;
      if (value == "complement") return true;
    } else if (kind == row_kind::connector || kind == row_kind::packing) {
      domain = value == "full" ? 1 : 2;
      if (value == "full" || value == "retained") return true;
    } else if (kind >= row_kind::mixed && kind <= row_kind::split_case) {
      domain = value == "full" ? 1 : 2;
      if (value == "full" || value == "complement") return true;
    } else if (value.empty()) return true;
    return fail(err, errc::malformed, body.offset, "wrong topology receipt row domain");
  }

  bool read(string_view text, string_view name, memory_budget& memory, topology_bound_meter& work,
            error& err) noexcept {
    constexpr string_view prefix{"topology_certify_"};
    fields body{memory};
    bool begun{}, ended{};
    size_t cursor{};
    while (cursor < text.size()) {
      if (!work.take(0)) return false;
      const auto offset = cursor;
      while (cursor < text.size() && text[cursor] != '\n') {
        if ((cursor % 4096) == 0 && !work.take(0)) return false;
        ++cursor;
      }
      auto line = text.substr(offset, cursor - offset);
      if (cursor < text.size()) ++cursor;
      if (!work.take(line.size() + 1)) return false;
      const auto tag = token(line);
      if (tag != "topology_certify" && !tag.starts_with(prefix)) continue;
      const auto label = token(line);
      if (name.empty() && tag == "topology_certify") name = label;
      if (label.empty() || name.empty())
        return fail(err, errc::malformed, offset, "topology receipt row has no frame name");
      if (label != name) continue;
      if (ended)
        return fail(err, errc::malformed, offset, "repeated or trailing topology receipt frame data");
      if (tag == "topology_certify") {
        if (begun) return fail(err, errc::malformed, offset, "repeated topology receipt frame header");
        if (!header.parse(line, offset, work, err)) return false;
        begun = true;
        continue;
      }
      if (!begun) return fail(err, errc::malformed, offset, "topology receipt body precedes its header");
      if (!body.parse(line, offset, work, err)) return false;
      if (tag == "topology_certify_end") {
        uint64_t producer_work{}, final_work{};
        if (!body.number("work", final_work, err) || !header.number("work", producer_work, err)) return false;
        if (body.entries.size() != 1 || producer_work != final_work || text[cursor-1] != '\n')
          return fail(err, errc::malformed, offset, "torn topology receipt frame seal");
        ended = true;
        continue;
      }
      const auto suffix = tag.substr(prefix.size());
      size_t index{};
      while (index < row_kinds && suffix != rules[index].suffix) ++index;
      if (index == row_kinds)
        return fail(err, errc::malformed, offset, "unknown topology receipt row kind");
      const auto kind = row_kind(index);
      size_t domain{};
      if (!shape(body, kind, domain, err)) return false;
      auto& count = counts[index][domain];
      if (rules[index].ordinal) {
        uint64_t ordinal{};
        if (!body.number("ordinal", ordinal, err)) return false;
        if (ordinal != count)
          return fail(err, errc::malformed, offset, "missing or unordered topology receipt ordinal");
      }
      ++count;
      if (!rows.push({kind,uint8_t(domain),offset,line}, err)) return false;
    }
    if (!ended)
      return fail(err, errc::malformed, cursor, "unsealed topology receipt frame");
    return true;
  }

  bool check_counts(uint64_t version, uint64_t leaves, error& err) const noexcept {
    for (size_t i = 0; i < row_kinds; ++i) {
      const auto actual = counts[i][0] + counts[i][1] + counts[i][2];
      if (i == size_t(row_kind::dicut) && version != 7) {
        if (actual) return fail(err, errc::malformed, i, "directed cuts require a version 7 receipt");
        continue;
      }
      if (i == size_t(row_kind::hybrid) && !hybrid_version(version)) {
        if (actual) return fail(err, errc::malformed, i, "mixed capacity rows require a version 5 or 6 receipt");
        continue;
      }
      if (i >= size_t(row_kind::shell_site) && i < size_t(row_kind::hybrid) && version != 4) {
        if (actual) return fail(err, errc::malformed, i, "shell evidence requires a version 4 receipt");
        continue;
      }
      if (i >= size_t(row_kind::structure) && version == 1) {
        if (actual) return fail(err, errc::malformed, i, "combined proof row in legacy topology receipt");
        continue;
      }
      if (i >= size_t(row_kind::complement_components) && version < 3) {
        if (actual) return fail(err, errc::malformed, i, "extension row in an older topology receipt");
        continue;
      }
      if (!rules[i].count[0]) continue;
      uint64_t promised{};
      if (!header.number(rules[i].count, promised, err)) return false;
      if (i == size_t(row_kind::cut) && !checked_mul(promised, leaves / 64 + 1, promised))
        return fail(err, errc::overflow, i, "topology proof cut extent overflows");
      if (promised != actual) return fail(err, errc::malformed, i, "topology proof row count differs");
    }
    for (size_t domain = 1; domain <= 2; ++domain)
      if (counts[size_t(row_kind::connector)][domain] != 1 || counts[size_t(row_kind::mixed)][domain] != 1)
        return fail(err, errc::malformed, domain, "topology proof domain is missing or repeated");
    return true;
  }
};

struct claim {
  uint64_t version{}, lower{}, upper{}, ua{}, target{}, leaves{}, sites{}, active{}, base{}, cover{};
  uint64_t source_total{}, source_ua{};
  bool identity{}, source_pin{}, witness_pin{}, plan_pin{}, source_score{}, source_ua_available{};
  bool have_lower{}, have_upper{}, have_ua{}, have_target{};
  topology_incumbent_kind incumbent{};
  ogi::sha256_digest observation{}, reference{}, source{}, witness{}, plan{};

  bool decode(const frame& f, error& err) noexcept {
    const auto& h = f.header;
    bool accepted{}, exact{}, gap_available{};
    uint64_t gap{}, site_base{}, rank_base{};
    if (!h.number("proof_version",version,err) || !h.flag("accepted",accepted,err) ||
        !h.flag("lower_available",have_lower,err) || !h.flag("upper_available",have_upper,err) ||
        !h.flag("ua_available",have_ua,err) || !h.flag("target_available",have_target,err) ||
        !h.flag("globally_optimal",exact,err) || !h.flag("gap_available",gap_available,err) ||
        !h.flag("identity_available",identity,err) || !h.flag("source_pin_available",source_pin,err) ||
        !h.flag("witness_pin_available",witness_pin,err) || !h.flag("plan_available",plan_pin,err) ||
        !h.flag("source_total_available",source_score,err) || !h.flag("source_ua_available",source_ua_available,err) ||
        !h.number("source_total",source_total,err) || !h.number("source_actual_ua",source_ua,err) ||
        !h.number("lower_bound",lower,err) || !h.number("upper_bound",upper,err) ||
        !h.number("actual_ua",ua,err) || !h.number("target",target,err) ||
        !h.number("leaves",leaves,err) || !h.number("sites",sites,err) ||
        !h.number("active_sites",active,err) || !h.number("distinct_floor",base,err) ||
        !h.number("cover_floor",cover,err) || !h.number("gap",gap,err) ||
        !h.number("site_coordinate_base",site_base,err) || !h.number("leaf_rank_base",rank_base,err))
      return false;
    if (version < 1 || version > 7)
      return fail(err, errc::unsupported, version, "unsupported topology receipt version");
    if (version == 4 && !have_lower)
      return fail(err, errc::malformed, h.offset, "shell proof requires a lower endpoint");
    if (version == 7 && (!have_lower || !f.counts[size_t(row_kind::dicut)][0]))
      return fail(err, errc::malformed, h.offset, "directed cut receipt requires a bound and rows");
    if (hybrid_version(version) && (!have_lower || !f.counts[size_t(row_kind::hybrid)][0] ||
                         !f.counts[size_t(row_kind::structure)][0]))
      return fail(err,errc::malformed,h.offset,"mixed capacity proof requires a structural partition and rows");
    for (const auto& entry : h.entries) {
      if (version != 4 && entry.key.starts_with("shell_"))
        return fail(err,errc::malformed,h.offset,"shell fields require a version 4 receipt");
      if (version != 6 && entry.key == "hybrid_nodes")
        return fail(err,errc::malformed,h.offset,"split proofs require version 6");
      if (version == 6 && entry.key.starts_with("hybrid_") && entry.key != "hybrid_prior" &&
          entry.key != "hybrid_lower" && entry.key != "hybrid_rows" && entry.key != "hybrid_nodes")
        return fail(err,errc::malformed,h.offset,"unexpected split proof field");
      if (entry.key.starts_with("dicut_") &&
          (version != 7 || (entry.key != "dicut_rows" && entry.key != "dicut_prior")))
        return fail(err,errc::malformed,h.offset,"unexpected directed cut proof field");
      if (!hybrid_version(version) && entry.key.starts_with("hybrid_"))
        return fail(err,errc::malformed,h.offset,"mixed capacity fields require a version 5 or 6 receipt");
    }
    if (!accepted || h.find("scope") != "all_topologies" ||
        h.find("scoring") != "unit_free_internal_fixed_reference_ua" || site_base != 1 || rank_base != 0 ||
        active > sites || ((have_lower || have_upper) && !identity) ||
        (!have_lower && (lower || base || cover)) || (!have_upper && (upper || have_ua || have_target)) ||
        (!have_ua && ua) || ua > upper || (!source_ua_available && source_ua) ||
        (!source_score && (source_total || source_ua_available)) || source_ua > source_total ||
        (have_target != (have_upper && upper != 0)) || (have_target ? target != upper - 1 : target != 0) ||
        (have_lower && have_upper && lower > upper) ||
        gap_available != (have_lower && have_upper) || (gap_available ? gap != upper - lower : gap != 0) ||
        exact != (gap_available && lower == upper) ||
        h.find("status") != (exact ? "optimal" : (have_lower || have_upper) ? "bounded" : "unavailable"))
      return fail(err, errc::malformed, h.offset, "inconsistent topology receipt scope or endpoint flags");

    const auto kind = h.find("incumbent");
    if (kind == "source") incumbent = topology_incumbent_kind::source;
    else if (kind == "witness") incumbent = topology_incumbent_kind::witness;
    else if (kind == "connector") incumbent = topology_incumbent_kind::connector;
    else if (kind == "refinement") incumbent = topology_incumbent_kind::refinement;
    else if (kind != "none") return fail(err, errc::malformed, h.offset, "unknown topology receipt attainment kind");
    if (have_upper != (incumbent != topology_incumbent_kind::none) || (source_score && !source_pin) ||
        (incumbent == topology_incumbent_kind::source && !source_score) ||
        (incumbent == topology_incumbent_kind::witness && (!witness_pin || !have_ua)) ||
        (incumbent >= topology_incumbent_kind::connector && have_ua) ||
        (incumbent == topology_incumbent_kind::refinement && version < 2))
      return fail(err, errc::malformed, h.offset, "topology receipt has invalid attainment evidence");
    return (!identity || (h.digest("observations_sha256",observation,err) && h.digest("reference_sha256",reference,err))) &&
           (!source_pin || h.digest("source_sha256",source,err)) &&
           (!witness_pin || h.digest("witness_sha256",witness,err)) &&
           (!plan_pin || h.digest("plan_sha256",plan,err)) && f.check_counts(version,leaves,err);
  }
};

struct structural_check {
  topology_structure_bank bank;
  topology_certify_detail::topology_surplus_result surplus;
  uint64_t lower{};
  bool complete{};
  explicit structural_check(memory_budget& m) noexcept : bank{m}, surplus{m} {}
};

struct weighted_check {
  topology_weighted_certificate proof;
  uint64_t lower{};
  bool complete{};
  explicit weighted_check(memory_budget& m) noexcept : proof{m} {}
};

// A refit owns every byte backing the parsed frame and observation views.
// The verifier moves these buffers out only after a complete replay.
struct verified_opening {
  buffer<uint8_t> receipt;
  frame proof;
  claim expected{};
  buffer<topology_bound_column> columns;
  buffer<topology_bound_deviation> deviations;
  topology_structure_bank structure;
  topology_weighted_bank weights;
  topology_bound_input input{};
  explicit verified_opening(memory_budget& m) noexcept
      : receipt{m, true}, proof{m}, columns{m, true}, deviations{m, true}, structure{m}, weights{m} {}
};

bool capture_opening(const graph&, const graph*, const char*, memory_budget&, topology_bound_meter&,
                     verified_opening&, error&) noexcept;

struct legacy_scope {
  buffer<uint64_t> required;
  uint64_t lower{}, target{};
  bool target_available{}, complete{};
  explicit legacy_scope(memory_budget& m) noexcept : required{m,true} {}
};

struct refinement_check {
  uint64_t lower{}, upper{};
  bool upper_available{}, unresolved{};
};

bool check_structure(const frame& proof, topology_bound_input input, memory_budget& memory,
                     topology_bound_meter& work, structural_check& checked, error& err) noexcept;
bool check_weighted(const frame& receipt, topology_bound_input input, const structural_check& structure,
                    memory_budget& memory, topology_bound_meter& work, weighted_check& checked, error& err) noexcept;
bool check_hybrid(const frame&, topology_bound_input, const structural_check&, const weighted_check&,
                  memory_budget&, topology_bound_meter&, uint64_t& lower, bool& complete, error&,
                  topology_site_prices*) noexcept;
bool check_legacy(const frame& receipt, topology_bound_input input, const uint8_t* included, size_t domain,
                   bool target_available, uint64_t target, uint64_t known_floor,
                   memory_budget& memory, topology_bound_meter& work,
                   legacy_scope& verified, error& err) noexcept;
bool check_multiblock(const frame& receipt, topology_bound_input input, uint64_t base,
                      memory_budget& memory, topology_bound_meter& work, uint64_t& lower, error& err) noexcept;
bool check_refinements(const frame& receipt, topology_bound_input input, const legacy_scope* legacy,
                        const topology_certify_detail::topology_reprice_result* cutoff, size_t attempt,
                        memory_budget& memory, topology_bound_meter& work, refinement_check& result,
                        error& err) noexcept;
bool check_reprices(const frame& receipt, const claim& expected, topology_bound_input input,
                     const structural_check& structure, const weighted_check& weighted,
                     memory_budget& memory, topology_bound_meter& work, uint64_t& lower,
                     refinement_check& refinement, bool& unresolved, error& err) noexcept;

} // namespace matsen::larch3::topology_receipt_detail
