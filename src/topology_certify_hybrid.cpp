#include "topology_certify_hybrid_dp.hpp"
#include "topology_certify_wide_recipe.hpp"
#include "topology_certify_verify_internal.hpp"
#ifdef LARCH3_RESEARCH_CONTROLS
#include "topology_family_slack.hpp"
#endif

namespace matsen::larch3::topology_receipt_detail {

bool wide_recipe::pairs(string_view text, bool rounding, size_t offset, topology_bound_meter& work, error& err) noexcept {
  // Comma-separated labels, shape terms or row:multiplier pairs. Charge a single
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

bool wide_recipe::decode(const frame& proof, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  uint64_t version{};
  if (!proof.header.number("proof_version",version,err)) return false;
  const bool split = version == 6;
  bool tail{};
  fields row{memory};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind != row_kind::hybrid) continue;
    uint64_t index{}, n{}, d{};
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    if (split && (row.find("kind") == "split" || row.find("kind") == "leaf")) {
      tail = true;
      continue;
    }
    if (tail) return fail(err,errc::malformed,item.offset,"premise follows split proof");
    if (!row.number("index",index,err) ||
        !row.number("n",n,err) || !row.number("d",d,err)) return false;
    const auto kind = row.find("kind");
    const auto terms = row.find("terms");
    const bool many = kind == "m" || kind == "g" || kind == "q" || kind == "r" || kind == "t" || kind == "u" || kind == "f" || kind == "h" || kind == "p";
    if (row.entries.size() != (many ? 6u : 5u) || many != !terms.empty() ||
        !d || (split ? (n || d != 1) : (!n && (d != 1 || kind == "g"))))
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
    else if (kind == "m" || kind == "q" || kind == "r" || kind == "t" || kind == "u" || kind == "f" || kind == "h" || kind == "p") {
      primitive.kind = kind == "q" ? hybrid_kind::shape :
                       kind == "r" ? hybrid_kind::cycle :
                       kind == "t" ? hybrid_kind::triple :
                       kind == "u" ? hybrid_kind::center :
                       kind == "f" ? hybrid_kind::fiber :
                       kind == "h" ? hybrid_kind::hidden :
                       kind == "p" ? hybrid_kind::paths : hybrid_kind::incidence;
      primitive.first = labels.size();
      if (!pairs(terms,false,item.offset,work,err)) return false;
      primitive.count = labels.size()-primitive.first;
    } else return fail(err,errc::malformed,item.offset,"unknown mixed inequality kind");
    if (!primitives.push(primitive,err)) return false;
  }
  return (!primitives.empty() && (split ? tail : !selection.empty())) ||
      fail(err,errc::malformed,0,"empty mixed capacity proof");
}

namespace {

// Read an exhaustive binary partition in preorder. Recompute the boxes
// and every leaf bound. The proof never supplies its own variable bounds.
bool check_split_tree(const frame& proof, const hybrid_bank& bank, uint64_t claimed,
                      memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  uint64_t nodes{};
  if (!proof.header.number("hybrid_nodes",nodes,err)) return false;
  if (!nodes || !(nodes & 1) || nodes > proof.counts[size_t(row_kind::hybrid)][0] ||
      claimed <= bank.base)
    return fail(err,errc::malformed,0,"invalid split proof extent or target");
  const auto budget = claimed - 1 - bank.base;
  // Each site excess is bounded by the total excess. For each structural
  // block the unconditional bridge bounds the sum of its nonnegative
  // occurrence variables by that block's site excess, even when the
  // particular bridge row is not used in a leaf combination.
  buffer<hybrid_range> box{memory,true};
  if (!work.take(bank.columns) || !box.resize(bank.columns,err)) return false;
  for (auto& range : box) range = {0,budget};
  struct branch { size_t column; uint64_t cut; hybrid_range saved; bool right; };
  buffer<branch> path{memory,true};
  buffer<hybrid_multiplier> terms{memory,true};
  fields row{memory};
  bool done{};
  for (const auto& item : proof.rows) {
    if (!work.take()) return false;
    if (item.kind != row_kind::hybrid) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    const auto kind = row.find("kind");
    if (kind != "split" && kind != "leaf") continue;
    if (!nodes || done || row.entries.size() != 4)
      return fail(err,errc::malformed,item.offset,"extraneous split proof data");
    --nodes;
    if (kind == "split") {
      uint64_t index{}, cut{};
      if (!row.number("index",index,err) || !row.number("k",cut,err)) return false;
      if (index >= box.size() || cut < box[index].low || cut >= box[index].high)
        return fail(err,errc::malformed,item.offset,"split leaves an empty child");
      if (!path.push({size_t(index),cut,box[index],false},err)) return false;
      box[index].high = cut;
      continue;
    }
    uint64_t denominator{};
    if (!row.number("d",denominator,err)) return false;
    auto text = row.find("terms");
    if (!work.take(text.size())) return false;
    terms.clear();
    while (!text.empty()) {
      if (!work.take()) return false;
      const auto end = text.find(',');
      const auto pair = text.substr(0,end);
      const auto colon = pair.find(':');
      uint64_t id{}, mass{};
      if (colon == string_view::npos || !ogi::parse_decimal_u64(pair.substr(0,colon),id) ||
          id >= bank.rows.size() || !ogi::parse_decimal_u64(pair.substr(colon+1),mass))
        return fail(err,errc::malformed,item.offset,"invalid split leaf terms");
      if (!terms.push({size_t(id),mass},err)) return false;
      if (end == string_view::npos) break;
      text = text.substr(end+1);
      if (text.empty()) return fail(err,errc::malformed,item.offset,"trailing split leaf separator");
    }
    if (!exclude_hybrid_box(bank,terms.data(),terms.size(),denominator,box,budget,memory,work,err))
      return false;
    while (!path.empty()) {
      if (!work.take()) return false;
      auto& top = path[path.size()-1];
      box[top.column] = top.saved;
      if (!top.right) {
        top.right = true;
        box[top.column].low = top.cut + 1;
        break;
      }
      path.pop();
    }
    done = path.empty();
  }
  return (done && !nodes) || fail(err,errc::malformed,0,"unfinished split proof");
}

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
  uint64_t version{};
  if (!h.number("proof_version",version,err) || !h.number("hybrid_lower",claimed,err) ||
      !h.number("distinct_floor",base,err)) return false;
  if (version == 5 && (!h.number("hybrid_numerator",n,err) || !h.number("hybrid_denominator",d,err) ||
      !h.number("hybrid_extra_numerator",extra_n,err) || !h.number("hybrid_extra_denominator",extra_d,err) ||
      !h.number("hybrid_prime",prime,err))) return false;
  if (prime && prime != 2 && prime != 3 && prime != 5)
    return fail(err,errc::malformed,h.offset,"unsupported mixed residue prime");
  if (!structure.complete || !weighted.complete)
    return fail(err,errc::malformed,h.offset,"incomplete mixed capacity premises");
  wide_recipe terms{memory};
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
  if (version == 6) {
    if (!check_split_tree(proof,bank,claimed,memory,work,err)) return false;
    lower = claimed;
    complete = true;
    return true;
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
    if (dp.complete) extra = dp.extra;
    else {
      // Only a separate, successful threshold proof can earn a charge
      // after a local state cap. Ignore all partial trellis arithmetic.
      if (prime != 2 || !extra_n) return true;
      if (!hybrid_parity_threshold(bank,slate,packing,memory,work,extra,err)) return false;
      if (!extra) return true;
    }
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
    prices->numerator = packing.numerator;
    prices->denominator = packing.denominator;
#ifdef LARCH3_RESEARCH_CONTROLS
    if (prices->rows && !family::copy_slack(bank, slate, packing, *prices->extraction, *prices->rows))
      prices->numerator = prices->denominator = 0;
#endif
  }
  lower = floor;
  complete = true;
  return true;
}
} // namespace matsen::larch3::topology_receipt_detail
