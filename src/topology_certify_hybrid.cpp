#include "topology_certify_hybrid_dp.hpp"
#include "topology_certify_hybrid_rows.hpp"
#include "topology_certify_verify_internal.hpp"

namespace matsen::larch3::topology_receipt_detail {
namespace {

// A version 5 frame carries a flat list of primitive inequalities followed
// by integer cuts. A cut references only primitive ordinals. Keeping its
// inputs in this same list avoids a second, less constrained row decoder.
struct cut {
  size_t first{}, count{};
  uint64_t divisor{};
};

struct recipe {
  buffer<hybrid_primitive> primitives;
  buffer<hybrid_label> labels;
  buffer<cut> cuts;
  buffer<hybrid_multiplier> inputs;
  buffer<topology_weight_selection> selection;

  explicit recipe(memory_budget& m) noexcept :
      primitives{m,true}, labels{m,true}, cuts{m,true}, inputs{m,true}, selection{m,true} {}

  bool pairs(string_view text, bool rounding, size_t offset, topology_bound_meter& work, error& err) noexcept {
    // Comma-separated block:tip or row:multiplier pairs. Charge a single
    // linear scan, including invalid or excessively long decimal fields.
    if (!work.take(text.size())) return false;
    while (!text.empty()) {
      if (!work.take()) return false;
      const auto end = text.find(',');
      const auto pair = text.substr(0,end);
      const auto colon = pair.find(':');
      uint64_t a{}, b{};
      if (colon == string_view::npos ||
          !ogi::parse_decimal_u64(pair.substr(0,colon),a) ||
          !ogi::parse_decimal_u64(pair.substr(colon+1),b))
        return fail(err,errc::malformed,offset,"invalid mixed capacity pair");
      if (rounding) {
        if (a >= primitives.size())
          return fail(err,errc::malformed,offset,"integer cut requires a primitive ordinal");
        if (!inputs.push({size_t(a),b},err)) return false;
      } else if (!labels.push({a,b},err)) return false;
      if (end == string_view::npos) break;
      text = text.substr(end+1);
      if (text.empty()) return fail(err,errc::malformed,offset,"trailing mixed capacity separator");
    }
    return true;
  }

  bool decode(const frame& proof, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
    fields row{memory};
    for (const auto& item : proof.rows) {
      if (!work.take()) return false;
      if (item.kind != row_kind::hybrid) continue;
      uint64_t index{}, n{}, d{};
      if (!row.parse(item.payload,item.offset,work,err) || !row.number("index",index,err) ||
          !row.number("n",n,err) || !row.number("d",d,err)) return false;
      const auto kind = row.find("kind");
      const auto terms = row.find("terms");
      const bool many = kind == "m" || kind == "g";
      if (row.entries.size() != (many ? 6u : 5u) || many != !terms.empty() ||
          !d || (!n && (d != 1 || kind == "g")))
        return fail(err,errc::malformed,item.offset,"invalid mixed inequality fields");
      const auto ordinal = primitives.size()+cuts.size();
      if (n && !selection.push({ordinal,{n,d}},err)) return false;
      if (kind == "g") {
        const auto start = inputs.size();
        if (!pairs(terms,true,item.offset,work,err) ||
            !cuts.push({start,inputs.size()-start,index},err)) return false;
        continue;
      }
      if (!cuts.empty()) return fail(err,errc::malformed,item.offset,"primitive follows an integer cut");
      hybrid_primitive primitive{};
      primitive.index = index;
      if (kind == "w") primitive.kind = hybrid_kind::weight;
      else if (kind == "c") primitive.kind = hybrid_kind::clause;
      else if (kind == "b") primitive.kind = hybrid_kind::bridge;
      else if (kind == "m") {
        primitive.kind = hybrid_kind::incidence;
        primitive.first = labels.size();
        if (!pairs(terms,false,item.offset,work,err)) return false;
        primitive.count = labels.size()-primitive.first;
      } else return fail(err,errc::malformed,item.offset,"unknown mixed inequality kind");
      if (!primitives.push(primitive,err)) return false;
    }
    return (!primitives.empty() && !selection.empty()) ||
        fail(err,errc::malformed,0,"empty mixed capacity proof");
  }
};

bool matches(uint64_t a, uint64_t b, uint64_t n, uint64_t d) noexcept {
  if (!b || !d) return false;
  uint64_t p=a, q=b;
  while (q) {
    const auto t=p%q;
    p=q;
    q=t;
  }
  return a/p == n && b/p == d;
}
} // namespace

bool check_hybrid(const frame& proof, topology_bound_input input, const structural_check& structure,
                  const weighted_check& weighted, memory_budget& memory, topology_bound_meter& work,
                  uint64_t& lower, bool& complete, error& err, topology_site_prices* prices) noexcept {
  complete = false;
  const auto& h = proof.header;
  uint64_t n{}, d{}, extra_n{}, extra_d{}, prime{}, claimed{}, base{};
  if (!h.number("hybrid_numerator",n,err) || !h.number("hybrid_denominator",d,err) ||
      !h.number("hybrid_extra_numerator",extra_n,err) || !h.number("hybrid_extra_denominator",extra_d,err) ||
      !h.number("hybrid_prime",prime,err) || !h.number("hybrid_lower",claimed,err) ||
      !h.number("distinct_floor",base,err)) return false;
  if (prime && prime != 2 && prime != 3 && prime != 5)
    return fail(err,errc::malformed,h.offset,"unsupported mixed residue prime");
  if (!structure.complete || !weighted.complete)
    return fail(err,errc::malformed,h.offset,"incomplete mixed capacity premises");
  recipe terms{memory};
  hybrid_bank bank{memory};
  if (!terms.decode(proof,memory,work,err) ||
      !build_hybrid_rows(input,structure.bank,weighted.proof.bank,terms.primitives.data(),terms.primitives.size(),
                         terms.labels.data(),terms.labels.size(),memory,work,bank,err)) return false;
  if (bank.base != base || bank.rows.size() != terms.primitives.size())
    return fail(err,errc::malformed,h.offset,"mixed premise basis mismatch");
  for (const auto& group : terms.cuts) {
    if (!append_hybrid_cut(bank,terms.inputs.data()+group.first,group.count,group.divisor,memory,work,err))
      return false;
  }
  const topology_weight_slate_view slate{terms.selection.data(),terms.selection.size()};
  hybrid_packing packing{memory};
  if (!check_hybrid_packing(bank,slate,memory,work,packing,err)) return false;
  if (!matches(packing.numerator,packing.denominator,n,d))
    return fail(err,errc::malformed,h.offset,"mixed capacity objective differs from exact packing");

  uint64_t extra{};
  if (prime) {
    hybrid_dp_report dp{};
    if (!prove_hybrid_dp(bank,slate,packing,unsigned(prime),4096,memory,work,dp,err)) return false;
    // A wide trellis can exhaust the local state cap independently of
    // the outer meters. Keep the prior receipt and leave this claim open.
    if (!dp.complete) return true;
    extra = dp.extra;
  }
  uint64_t total{};
  if (!checked_add(packing.numerator,extra,total))
    return fail(err,errc::overflow,h.offset,"mixed residue endpoint overflows");
  const auto floor = total/packing.denominator + uint64_t(total%packing.denominator != 0);
  if (!matches(extra,packing.denominator,extra_n,extra_d) || floor != claimed)
    return fail(err,errc::malformed,h.offset,"mixed residue or rounded endpoint differs");
  // Expose only original-site columns. Occurrence and slack variables
  // have different meanings. No hint can change a proof or consume its meter.
  if (prices && prices->values && prices->count == bank.sites && prices->extraction &&
      prices->extraction != &work && prices->extraction->take(bank.sites)) {
    for (size_t i = 0; i < bank.sites; ++i) prices->values[i] = packing.prices[i];
    prices->denominator = packing.denominator;
  }
  lower = floor;
  complete = true;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
