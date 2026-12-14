#include "larch3_joint_recover.hpp"
#include "topology_certify_reprice.hpp"
#include "topology_certify_verify_internal.hpp"

namespace matsen::larch3 {
namespace {

using namespace topology_receipt_detail;
using namespace topology_certify_detail;

// Reuse a verified receipt as a search hint only. The original verifier
// checks why these cuts were admitted. Here they just restrict which
// binary trees to try. No quoted cost can establish a literal score.
bool read_scope(topology_bound_input input, uint64_t target, const char* path,
                memory_budget& memory, topology_bound_meter& work,
                buffer<uint64_t>& required, buffer<uint64_t>& forbidden,
                bool& matched, error& err) noexcept {
  buffer<uint8_t> bytes{memory, true};
  frame proof{memory};
  claim expected{};
  if (!load_bytes(path, bytes, work, err) ||
      !proof.read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, "S", memory, work, err) ||
      !expected.decode(proof, err)) return false;
  if (expected.incumbent != topology_incumbent_kind::refinement || expected.upper != target ||
      expected.leaves != input.leaves || expected.sites != input.sites) return true;

  // Only an attained chart in a reprice scope can be the refinement
  // incumbent. A legacy row or a local exclusion supplies no such tree.
  fields row{memory};
  uint64_t attempt{};
  bool found{};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind != row_kind::refinement) continue;
    uint64_t minimum{}, chart{};
    bool complete{}, available{};
    if (!row.parse(item.payload, item.offset, work, err) || !row.flag("complete", complete, err) ||
        !row.flag("minimum_available", available, err) || !row.number("minimum", minimum, err) ||
        !row.number("chart", chart, err, true)) return false;
    if (row.find("scope") != "reprice" || !complete || !available || minimum != target || chart != 1)
      continue;
    if (!row.number("attempt", attempt, err)) return false;
    found = true;
    break;
  }
  if (!found) return true;

  const auto words = size_t(input.leaves / 64 + 1);
  uint64_t cuts{}, cases{}, need{}, ban{};
  buffer<uint64_t> masks{memory, true};
  bool scoped{};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind != row_kind::reprice && item.kind != row_kind::reprice_cut) continue;
    uint64_t owner{};
    if (!row.parse(item.payload, item.offset, work, err) ||
        !row.number(item.kind == row_kind::reprice ? "ordinal" : "attempt", owner, err)) return false;
    if (owner != attempt) continue;
    if (item.kind == row_kind::reprice) {
      if (!row.number("cuts", cuts, err) || !row.number("cases", cases, err) ||
          !row.number("required", need, err) || !row.number("forbidden", ban, err)) return false;
      scoped = true;
      continue;
    }
    uint64_t cut{}, word{}, mask{};
    if (!row.number("cut", cut, err) || !row.number("word", word, err) || !row.number("mask", mask, err))
      return false;
    if (cut != masks.size() / words || word != masks.size() % words)
      return fail(err, errc::malformed, item.offset, "unordered refinement cut masks");
    if (!masks.push(mask, err)) return false;
  }
  if (!scoped || masks.size() % words || cuts != masks.size() / words)
    return fail(err, errc::malformed, attempt, "incomplete refinement cut table");

  size_t seen{};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind != row_kind::reprice_case) continue;
    uint64_t owner{}, index{}, cut{}, decision{};
    if (!row.parse(item.payload, item.offset, work, err) || !row.number("attempt", owner, err)) return false;
    if (owner != attempt) continue;
    if (!row.number("ordinal", index, err) || !row.number("cut", cut, err) ||
        !row.number("admitted", decision, err)) return false;
    if (index != seen++ || cut >= cuts || decision > uint64_t(topology_reprice_admission::forbidden))
      return fail(err, errc::malformed, item.offset, "invalid refinement admission");
    if (decision == uint64_t(topology_reprice_admission::neither)) continue;
    auto& out = decision == uint64_t(topology_reprice_admission::required) ? required : forbidden;
    if (!work.take(words)) return false;
    for (size_t w = 0; w < words; ++w)
      if (!out.push(masks[size_t(cut) * words + w], err)) return false;
  }
  if (cases != seen || need != required.size() / words || ban != forbidden.size() / words)
    return fail(err, errc::malformed, attempt, "incomplete refinement admissions");
  matched = true;
  return true;
}

} // namespace

bool trace_joint_refinement(topology_bound_input input, uint64_t target, const char* receipt,
                            memory_budget& memory, topology_bound_meter& work,
                            buffer<joint_recovery_join>& joins, bool& traced, error& err) noexcept {
  joins.clear();
  traced = false;
  if (!work.take(0)) return false;
  buffer<uint64_t> required{memory, true}, forbidden{memory, true};
  if (receipt && *receipt) {
    bool matched{};
    if (!read_scope(input, target, receipt, memory, work, required, forbidden, matched, err)) return false;
    if (!matched) return true;
  } else if (input.leaves > topology_refinement_chart_arity) {
    return true;
  }
  // Release the receipt and cut catalogue before allocating the chart.
  // Re-solve at the attained score, which can only tighten the cutoff.
  const auto words = size_t(input.leaves / 64 + 1);
  topology_refinement_scope scope{required.data(), required.size() / words,
                                  forbidden.data(), forbidden.size() / words, words};
  topology_refinement_report report{};
  if (!prove_topology_refinements(input, scope, target, memory, work, report, err,
                                  topology_refinement_method::chart, &joins)) return false;
  traced = report.complete && report.minimum_available && report.minimum == target;
  if (!traced) joins.clear();
  return true;
}

} // namespace matsen::larch3
