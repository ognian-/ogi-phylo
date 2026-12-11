#include "topology_certify_verify_internal.hpp"
#include "topology_certify_weighted_plan.hpp"

namespace matsen::larch3::topology_receipt_detail {

bool check_structure(const frame& proof, topology_bound_input input, memory_budget& memory,
                     topology_bound_meter& work, structural_check& checked, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto count = size_t(proof.counts[size_t(row_kind::structure)][0]);
  const auto words = size_t(input.leaves / 64 + 1);
  const auto cuts = proof.counts[size_t(row_kind::cut)][0] / words;
  uint64_t wanted{}, intrinsic{}, allocation_score{};
  bool allocation_available{}, bindings{}, exact{};
  if (!proof.header.number("structural_lower",wanted,err,true) ||
      !proof.header.number("structural_intrinsic",intrinsic,err,true) ||
      !proof.header.number("structural_allocation_score",allocation_score,err,true)) return false;
  if (!count) {
    for (size_t kind = size_t(row_kind::structure_site); kind <= size_t(row_kind::binding); ++kind)
      if (proof.counts[kind][0]) return fail(err,errc::malformed,kind,"orphan topology structural evidence");
    if (wanted || intrinsic || allocation_score)
      return fail(err,errc::malformed,0,"topology structural endpoint has no original blocks");
    checked.complete = true;
    return true;
  }
  if (!proof.header.flag("structural_allocation_available",allocation_available,err) ||
      !proof.header.flag("structural_binding_complete",bindings,err) ||
      !proof.header.flag("structural_exact",exact,err)) return false;
  buffer<topology_projected_block> blocks{memory,true};
  buffer<topology_structure_block> descriptions{memory,true};
  buffer<topology_structure_rank> ranks{memory,true};
  buffer<topology_structure_clause> clauses{memory,true};
  buffer<uint64_t> masks{memory,true}, goals{memory,true}, allocations{memory,true};
  fields row{memory};
  size_t next_site{};
  for (const auto& item : proof.rows) {
    if (item.kind < row_kind::structure || item.kind > row_kind::binding) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    switch (item.kind) {
      case row_kind::structure: {
        topology_structure_block block{};
        uint64_t width{};
        if (!row.number("width",width,err) || !row.number("lower",block.lower,err) ||
            !row.number("distinct",block.distinct,err) || !row.number("components",block.components,err) ||
            !row.number("count_floor",block.count_floor,err) || !row.number("metric_floor",block.metric_floor,err) ||
            !row.number("network_exclusions",block.network_exclusions,err)) return false;
        if ((!descriptions.empty() && next_site != descriptions[descriptions.size()-1].block.count) ||
            !width || width > topology_projected_block::capacity || !block.distinct)
          return fail(err,errc::malformed,item.offset,"invalid or incomplete original structural block");
        block.block.count = uint8_t(width);
        next_site = 0;
        if (!descriptions.push(block,err) || !goals.push(block.lower,err)) return false;
        break;
      }
      case row_kind::structure_site: {
        uint64_t block{}, ordinal{}, site{};
        if (!row.number("block",block,err) || !row.number("ordinal",ordinal,err) ||
            !row.number("site",site,err)) return false;
        if (descriptions.empty() || block != descriptions.size()-1 || next_site != ordinal ||
            next_site >= descriptions[block].block.count || !site || site > input.sites)
          return fail(err,errc::malformed,item.offset,"unordered or foreign original structural coordinate");
        for (size_t i = 0; i < next_site; ++i)
          if (site == descriptions[block].block.sites[i])
            return fail(err,errc::malformed,item.offset,"repeated original structural coordinate");
        descriptions[block].block.sites[next_site++] = site;
        break;
      }
      case row_kind::rank: {
        uint64_t a{}, b{}, rank{};
        if (!row.number("left",a,err) || !row.number("right",b,err) || !row.number("rank",rank,err)) return false;
        if (a >= b || b >= count || !rank)
          return fail(err,errc::malformed,item.offset,"invalid topology structural rank");
        if (!ranks.push({size_t(a),size_t(b),rank},err)) return false;
        break;
      }
      case row_kind::clause: {
        uint64_t rule{}, a{}, b{}, left{}, right{}, x{}, y{};
        if (!row.number("rule",rule,err) || !row.number("left",a,err) || !row.number("right",b,err) ||
            !row.number("left_debit",left,err) || !row.number("right_debit",right,err) ||
            !row.number("left_cut",x,err) || !row.number("right_cut",y,err)) return false;
        if (rule > uint64_t(topology_structure_rule::network_pair) || a >= count || b >= count ||
            a == b || !left || !right || x > cuts || y > cuts || (x == cuts) != (y == cuts))
          return fail(err,errc::malformed,item.offset,"invalid topology structural clause");
        if (!clauses.push({topology_structure_rule(rule),size_t(a),size_t(b),left,right,
                            x == cuts ? SIZE_MAX : size_t(x),y == cuts ? SIZE_MAX : size_t(y)},err)) return false;
        break;
      }
      case row_kind::cut: {
        uint64_t idx{}, word{}, mask{};
        if (!row.number("cut",idx,err) || !row.number("word",word,err) || !row.number("mask",mask,err)) return false;
        if (idx != masks.size()/words || word != masks.size()%words)
          return fail(err,errc::malformed,item.offset,"unordered topology structural cut mask");
        if (!masks.push(mask,err)) return false;
        break;
      }
      case row_kind::allocation: {
        uint64_t block{}, value{};
        if (!row.number("block",block,err) || !row.number("value",value,err)) return false;
        if (block != allocations.size() || block >= count)
          return fail(err,errc::malformed,item.offset,"unordered topology structural allocation");
        if (!allocations.push(value,err)) return false;
        break;
      }
      default:
        break;
    }
  }
  if (descriptions.size() != count || next_site != descriptions[count-1].block.count ||
      allocation_available != (allocations.size() == count) || (!allocation_available && !allocations.empty()) ||
      (!allocation_available && allocation_score) || (exact && (!allocation_available || allocation_score != wanted)) ||
      (bindings && !exact) || (!bindings && proof.counts[size_t(row_kind::binding)][0]))
    return fail(err,errc::malformed,0,"torn topology structural evidence");
  for (size_t i = 0; i < cuts; ++i) {
    size_t cardinality{};
    if (!topology_structure_detail::valid_cut(masks.data()+i*words,size_t(input.leaves),work,cardinality,err))
      return false;
  }
  uint64_t summed{};
  for (const auto& block : descriptions) {
    if (!work.take(block.block.count) || !blocks.push(block.block,err)) return false;
    uint64_t singleton{};
    for (size_t i = 0; i < block.block.count; ++i) {
      const auto& column = input.columns[block.block.sites[i]-1];
      unsigned states = column.reference_mask;
      if (!work.take(column.size)) return false;
      for (size_t d = 0; d < column.size; ++d) states |= column.deviations[d].mask;
      singleton += uint64_t(__builtin_popcount(states) - 1);
    }
    const auto count_base = singleton > block.count_floor ? singleton : block.count_floor;
    const auto floor = count_base > block.metric_floor ? count_base : block.metric_floor;
    uint64_t absolute{};
    if (!checked_add(floor,block.network_exclusions,absolute) || absolute != block.lower ||
        !checked_add(summed,block.lower,summed))
      return fail(err,errc::malformed,block.block.sites[0],"topology structural block price differs from its charges");
  }
  if (summed != intrinsic || wanted < intrinsic)
    return fail(err,errc::malformed,0,"topology structural aggregate differs from disjoint ownership");
  topology_structure_proposals hints{};
  hints.blocks = blocks.data(); hints.block_count = blocks.size();
  hints.ranks = ranks.data(); hints.rank_count = ranks.size();
  hints.clauses = clauses.data(); hints.clause_count = clauses.size();
  hints.cut_words = masks.data(); hints.cut_count = cuts;
  hints.floor_goals = goals.data(); hints.floor_count = goals.size();
  hints.automatic = false;
  if (!build_topology_structure(input,hints,memory,work,checked.bank,err)) return false;
  if (!checked.bank.available) return true;
  if (checked.bank.blocks.size() != count)
    return fail(err,errc::malformed,0,"topology structural proof does not cover its original partition");
  for (size_t i = 0; i < count; ++i) {
    if (!work.take()) return false;
    const auto& got = checked.bank.blocks[i];
    const auto& claim = descriptions[i];
    if (got.distinct != claim.distinct || got.components != claim.components)
      return fail(err,errc::malformed,i,"topology structural genotype census differs");
    if (got.lower < claim.lower || got.count_floor < claim.count_floor || got.metric_floor < claim.metric_floor) {
      if (!checked.bank.complete) return true;
      return fail(err,errc::malformed,i,"topology structural floor exceeds its checked projection");
    }
  }
  if (checked.bank.ranks.size() != ranks.size() || checked.bank.clauses.size() < clauses.size()) {
    if (!checked.bank.complete) return true;
    return fail(err,errc::malformed,0,"topology structural obligation did not replay");
  }
  for (size_t i = 0; i < ranks.size(); ++i) {
    if (!work.take()) return false;
    const auto& a = ranks[i];
    const auto& b = checked.bank.ranks[i];
    if (a.left != b.left || a.right != b.right || a.rank != b.rank)
      return fail(err,errc::malformed,i,"topology structural rank differs from checked projected labels");
  }
  for (size_t i = 0; i < clauses.size(); ++i) {
    if (!work.take(1 + 2 * words)) return false;
    const auto& a = clauses[i];
    const auto& b = checked.bank.clauses[i];
    if (a.rule != b.rule || a.left != b.left || a.right != b.right || a.left_debit > b.left_debit ||
        a.right_debit > b.right_debit || (a.left_cut == SIZE_MAX) != (b.left_cut == SIZE_MAX))
      return fail(err,errc::malformed,i,"topology structural clause differs from checked requirements");
    if (a.left_cut != SIZE_MAX) {
      for (size_t w = 0; w < words; ++w)
        if (masks[a.left_cut*words+w] != checked.bank.cuts[b.left_cut*words+w] ||
            masks[a.right_cut*words+w] != checked.bank.cuts[b.right_cut*words+w])
          return fail(err,errc::malformed,i,"topology structural clause changes its named cut");
    }
  }
  // Retain the claimed, individually checked obligations and original lower
  // payments. A replay kernel can establish stronger local facts as scratch.
  checked.bank.blocks = static_cast<buffer<topology_structure_block>&&>(descriptions);
  checked.bank.ranks = static_cast<buffer<topology_structure_rank>&&>(ranks);
  checked.bank.clauses = static_cast<buffer<topology_structure_clause>&&>(clauses);
  checked.bank.cuts = static_cast<buffer<uint64_t>&&>(masks);
  checked.bank.intrinsic = intrinsic;
  checked.lower = intrinsic;
  buffer<topology_surplus_rank> rank_model{memory,true};
  buffer<topology_surplus_clause> clause_model{memory,true};
  for (const auto& r : checked.bank.ranks)
    if (!work.take() || !rank_model.push({r.left,r.right,r.rank},err)) return false;
  for (const auto& c : checked.bank.clauses)
    if (!work.take() || !clause_model.push({c.left,c.left_debit,c.right,c.right_debit},err)) return false;
  if (allocation_available) {
    uint64_t paid = intrinsic;
    for (const auto value : allocations)
      if (!checked_add(paid,value,paid))
        return fail(err,errc::overflow,0,"topology structural allocation score overflows");
    if (paid != allocation_score)
      return fail(err,errc::malformed,0,"structural allocation sum differs from its score");
  }
  if (wanted > intrinsic || allocation_available || bindings) {
    const topology_surplus_input model{goals.data(),goals.size(),rank_model.data(),rank_model.size(),
                                       clause_model.data(),clause_model.size(),allocations.data()};
    if (!solve_topology_surplus(model,{8192,bindings},memory,work,checked.surplus,err)) return false;
    const auto& outcome = checked.surplus.report;
    if (outcome.lower < wanted || (bindings && !outcome.bindings_complete)) {
      if (outcome.node_cap || bindings) return true;
      return fail(err,errc::malformed,0,"structural surplus endpoint exceeds its checked integer relaxation");
    }
    if (bindings) {
      if (checked.surplus.binding_values.size() != proof.counts[size_t(row_kind::binding)][0])
        return fail(err,errc::malformed,0,"structural binding does not cover its checked values");
      size_t previous{}, next{}, seen{};
      for (const auto& item : proof.rows) if (item.kind == row_kind::binding) {
        uint64_t block{}, ordinal{}, value{};
        if (!row.parse(item.payload,item.offset,work,err) || !row.number("block",block,err) ||
            !row.number("ordinal",ordinal,err) || !row.number("value",value,err)) return false;
        if (block != previous) { next = 0; previous = size_t(block); }
        if (block >= checked.surplus.ranges.size() || ordinal != next)
          return fail(err,errc::malformed,item.offset,"structural binding is unordered or foreign");
        const auto& range = checked.surplus.ranges[block];
        if (ordinal >= range.count || checked.surplus.binding_values[range.offset+ordinal] != value)
          return fail(err,errc::malformed,item.offset,"structural binding differs from checked allocation range");
        ++next; ++seen;
      }
      if (seen != checked.surplus.binding_values.size())
        return fail(err,errc::malformed,0,"incomplete structural binding values");
    }
    checked.lower = wanted;
  }
  checked.complete = true;
  return true;
}

bool fraction(const fields& row, topology_weight_fraction& value, error& err) noexcept {
  if (!row.number("numerator",value.numerator,err) || !row.number("denominator",value.denominator,err)) return false;
  return value.denominator || fail(err,errc::malformed,row.offset,"zero denominator in topology weighted proof");
}

bool same_fraction(topology_weight_fraction a, topology_weight_fraction b) noexcept {
  return static_cast<unsigned __int128>(a.numerator) * b.denominator ==
         static_cast<unsigned __int128>(b.numerator) * a.denominator;
}

bool fraction_at_least(topology_weight_fraction a, topology_weight_fraction b) noexcept {
  return static_cast<unsigned __int128>(a.numerator) * b.denominator >=
         static_cast<unsigned __int128>(b.numerator) * a.denominator;
}

struct weighted_term {
  topology_weight_row claim{};
  topology_projected_block members{};
  size_t support_begin{};
};

bool check_weighted(const frame& receipt, topology_bound_input input, const structural_check& structure,
                    memory_budget& memory, topology_bound_meter& work, weighted_check& checked, error& err) noexcept {
  auto& proof = checked.proof;
  const auto count = size_t(receipt.counts[size_t(row_kind::weight)][0]);
  uint64_t wanted{};
  if (!receipt.header.number("weighted_lower",wanted,err,true)) return false;
  if (!count) {
    for (size_t kind = size_t(row_kind::weight_site); kind <= size_t(row_kind::congruence); ++kind)
      if (receipt.counts[kind][0]) return fail(err,errc::malformed,kind,"orphan topology weighted evidence");
    if (wanted) return fail(err,errc::malformed,0,"topology weighted lower has no checked rows");
    checked.complete = true;
    return true;
  }
  if (!structure.complete) return true;
  if (!initialize_topology_weighted(input,proof.bank,memory,work,err)) return false;
  buffer<weighted_term> terms{memory,true};
  buffer<topology_weight_coordinate> coordinates{memory,true};
  buffer<uint8_t> selected{memory,true};
  if (!work.take(count) || !selected.resize(count,err)) return false;
  const auto& original = structure.bank;
  fields row{memory};
  size_t current{};
  for (const auto& item : receipt.rows) {
    if (item.kind < row_kind::weight || item.kind > row_kind::congruence) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    switch (item.kind) {
      case row_kind::weight: {
        weighted_term term{};
        uint64_t width{}, kind{};
        auto& claim = term.claim;
        if (!row.number("count",width,err) || !row.number("kind",kind,err) ||
            !row.number("left",claim.left,err) || !row.number("right",claim.right,err) ||
            !row.number("witness",claim.witness,err) || !fraction(row,claim.excess,err)) return false;
        if (!width || width > input.sites || kind > uint64_t(topology_weight_kind::component) ||
            (!terms.empty() && current != terms[terms.size()-1].claim.count))
          return fail(err,errc::malformed,item.offset,"invalid or incomplete weighted topology support");
        term.support_begin = coordinates.size();
        claim.count = size_t(width);
        claim.kind = topology_weight_kind(kind);
        current = 0;
        if (!terms.push(term,err)) return false;
        break;
      }
      case row_kind::weight_site: {
        uint64_t owner{}, ordinal{};
        topology_weight_coordinate coordinate{};
        if (!row.number("row",owner,err) || !row.number("ordinal",ordinal,err) ||
            !row.number("site",coordinate.site,err) || !fraction(row,coordinate.factor,err)) return false;
        if (terms.empty() || owner != terms.size()-1 || ordinal != current || current >= terms[owner].claim.count ||
            !coordinate.site || coordinate.site > input.sites || !coordinate.factor.numerator ||
            (current && coordinate.site <= coordinates[coordinates.size()-1].site))
          return fail(err,errc::malformed,item.offset,"invalid weighted original coordinate support");
        if (!coordinates.push(coordinate,err)) return false;
        ++current;
        break;
      }
      case row_kind::marker:
      case row_kind::component: {
        uint64_t owner{}, ordinal{}, value{};
        const bool marker = item.kind == row_kind::marker;
        if (!row.number("row",owner,err) || !row.number("ordinal",ordinal,err) ||
            !row.number(marker ? "site" : "block",value,err)) return false;
        if (terms.empty() || owner != terms.size()-1)
          return fail(err,errc::malformed,item.offset,"orphan marker or component membership");
        auto& term = terms[owner];
        if (term.claim.kind != (marker ? topology_weight_kind::markers : topology_weight_kind::component) ||
            ordinal != term.members.count || ordinal >= topology_projected_block::capacity ||
            (marker ? !value || value > input.sites : value >= original.blocks.size()))
          return fail(err,errc::malformed,item.offset,"invalid weighted proof member");
        term.members.sites[term.members.count++] = value;
        break;
      }
      case row_kind::selection: {
        uint64_t owner{};
        topology_weight_fraction weight{};
        if (!row.number("row",owner,err) || !fraction(row,weight,err)) return false;
        if (owner >= count || selected[owner])
          return fail(err,errc::malformed,item.offset,"weighted selection is foreign or repeats its row");
        selected[owner] = 1;
        if (!proof.selected.push({size_t(owner),weight},err)) return false;
        break;
      }
      case row_kind::dual: {
        uint64_t site{};
        topology_weight_fraction price{};
        if (!row.number("site",site,err) || !fraction(row,price,err)) return false;
        if (site != proof.dual_prices.size()+1 || site > input.sites)
          return fail(err,errc::malformed,item.offset,"foreign or unordered weighted coordinate dual");
        if (!proof.dual_prices.push(price,err)) return false;
        break;
      }
      case row_kind::bank: {
        uint64_t slate{}, ordinal{}, owner{};
        topology_weight_fraction weight{};
        if (!row.number("bank",slate,err) || !row.number("ordinal",ordinal,err) ||
            !row.number("row",owner,err) || !fraction(row,weight,err)) return false;
        if (owner >= count || slate > proof.parity_slates.size())
          return fail(err,errc::malformed,item.offset,"foreign weighted parity row");
        if (slate == proof.parity_slates.size() && !proof.parity_slates.push({proof.parity_picks.size(),0},err))
          return false;
        auto& range = proof.parity_slates[slate];
        if (slate + 1 != proof.parity_slates.size() || ordinal != range.size)
          return fail(err,errc::malformed,item.offset,"invalid weighted parity slate order");
        if (!work.take(range.size)) return false;
        for (size_t i = 0; i < range.size; ++i)
          if (proof.parity_picks[range.first+i].row == owner)
            return fail(err,errc::malformed,item.offset,"weighted parity slate repeats a row");
        if (!proof.parity_picks.push({size_t(owner),weight},err)) return false;
        ++range.size;
        break;
      }
      case row_kind::congruence: {
        uint64_t owner{}, magnitude{};
        if (!row.number("row",owner,err)) return false;
        const auto text = row.find("multiplier");
        const bool negative = !text.empty() && text[0] == '-';
        if (owner >= count || !ogi::parse_decimal_u64(negative ? text.substr(1) : text,magnitude) ||
            !magnitude || magnitude > uint64_t(INT64_MAX) + uint64_t(negative))
          return fail(err,errc::malformed,item.offset,"invalid weighted congruence multiplier");
        const auto coefficient = magnitude > uint64_t(INT64_MAX) ? INT64_MIN :
                                 negative ? -int64_t(magnitude) : int64_t(magnitude);
        if (!proof.parity_equations.push({size_t(owner),coefficient},err)) return false;
        break;
      }
      default:
        break;
    }
  }
  if (terms.size() != count || current != terms[count-1].claim.count ||
      (!proof.dual_prices.empty() && proof.dual_prices.size() != input.sites))
    return fail(err,errc::malformed,0,"torn weighted topology receipt terms or dual");

  for (const auto& term : terms) {
    const auto& claim = term.claim;
    auto* cells = coordinates.data()+term.support_begin;
    topology_weight_term_proposal proposal{};
    proposal.kind = claim.kind;
    proposal.members = term.members;
    proposal.blocks[0] = claim.left;
    proposal.blocks[1] = claim.right;
    const auto blocks = original.blocks.size();
    if (claim.kind == topology_weight_kind::projection || claim.kind == topology_weight_kind::integral_triangle) {
      if (claim.count > topology_projected_block::capacity ||
          (claim.kind == topology_weight_kind::integral_triangle && claim.count != 3))
        return fail(err,errc::malformed,0,"invalid bounded weighted projection width");
      proposal.members.count = uint8_t(claim.count);
      for (size_t i = 0; i < claim.count; ++i) proposal.members.sites[i] = cells[i].site;
    }
    if (claim.kind == topology_weight_kind::projection || claim.kind == topology_weight_kind::markers ||
        claim.kind == topology_weight_kind::component) {
      if (claim.excess.numerator % claim.excess.denominator)
        return fail(err,errc::malformed,0,"projected weighted price must be integral");
      proposal.value = claim.excess.numerator / claim.excess.denominator;
      if (claim.kind != topology_weight_kind::component) {
        for (size_t i = 0; i < claim.count; ++i)
          if (!checked_add(proposal.value,proof.bank.singleton[cells[i].site-1],proposal.value))
            return fail(err,errc::overflow,cells[i].site,"weighted projection floor overflows");
      }
    }
    if (claim.kind == topology_weight_kind::intrinsic || claim.kind == topology_weight_kind::incidence ||
        claim.kind == topology_weight_kind::markers || claim.kind == topology_weight_kind::threshold) {
      if (claim.left >= blocks)
        return fail(err,errc::malformed,claim.left,"weighted term refers beyond original block ownership");
      proposal.floors[0] = original.blocks[claim.left].lower;
    }
    if (claim.kind == topology_weight_kind::incidence || claim.kind == topology_weight_kind::threshold) {
      if (claim.right >= blocks || claim.left == claim.right)
        return fail(err,errc::malformed,claim.right,"weighted term uses a foreign second original owner");
      proposal.floors[1] = original.blocks[claim.right].lower;
      proposal.value = claim.witness;
    }
    if (claim.kind == topology_weight_kind::markers &&
        (!term.members.count || term.members.count != claim.witness))
      return fail(err,errc::malformed,claim.left,"weighted marker row omits its named coordinates");
    if (claim.kind == topology_weight_kind::component &&
        (!term.members.count || term.members.count != claim.right))
      return fail(err,errc::malformed,claim.left,"weighted component row omits its original owners");

    if (claim.kind == topology_weight_kind::threshold) {
      if (claim.witness >= original.clauses.size())
        return fail(err,errc::malformed,claim.witness,"weighted threshold has no verified clause");
      const auto& rule = original.clauses[claim.witness];
      const bool direct = rule.left == claim.left && rule.right == claim.right;
      if (!direct && (rule.left != claim.right || rule.right != claim.left))
        return fail(err,errc::malformed,claim.witness,"weighted threshold changes its clause owners");
      uint64_t maxima[]{direct ? rule.left_debit : rule.right_debit,direct ? rule.right_debit : rule.left_debit};
      for (size_t p = 0; p < 2; ++p) {
        const auto& block = original.blocks[proposal.blocks[p]].block;
        for (size_t i = 0; i < claim.count; ++i) if (cells[i].site == block.sites[0]) {
          const auto f = cells[i].factor;
          if (f.denominator % f.numerator == 0) proposal.thresholds[p] = f.denominator / f.numerator;
          break;
        }
        if (!proposal.thresholds[p] || proposal.thresholds[p] > maxima[p])
          return fail(err,errc::malformed,claim.witness,"weighted threshold coefficient exceeds its clause debit");
      }
    }
    const auto before = proof.bank.rows.size();
    if (claim.kind == topology_weight_kind::threshold) {
      const auto& a = original.blocks[claim.left];
      const auto& b = original.blocks[claim.right];
      if (!append_topology_weighted_threshold(proof.bank,a.block,a.lower,proposal.thresholds[0],&b.block,b.lower,
                                             proposal.thresholds[1],claim.left,claim.right,work,err,claim.witness))
        return false;
    } else if (!replay_topology_weighted_term(input,original,proposal,proof.bank,memory,work,err)) return false;
    if (proof.bank.rows.size() != before+1)
      return fail(err,errc::malformed,before,"weighted price did not establish its claimed term");
    auto& admitted = proof.bank.rows[before];
    if (admitted.count != claim.count || !fraction_at_least(admitted.excess,claim.excess))
      return fail(err,errc::malformed,before,"weighted topology price exceeds its checked term");
    for (size_t i = 0; i < claim.count; ++i) {
      if (!work.take()) return false;
      const auto& actual = proof.bank.coordinates[admitted.first+i];
      if (actual.site != cells[i].site || !same_fraction(actual.factor,cells[i].factor))
        return fail(err,errc::malformed,before,"weighted topology price changes its original coordinates or coefficients");
    }
    admitted.excess = claim.excess;
  }

  topology_weighted_report checked_report{};
  if (!check_topology_weighted(proof.bank,{proof.selected.data(),proof.selected.size()},proof.dual_prices.data(),
                               memory,work,checked_report,err)) return false;
  topology_weight_fraction claimed_fraction{}, claimed_dual{};
  bool optimum{};
  if (!receipt.header.number("weighted_numerator",claimed_fraction.numerator,err) ||
      !receipt.header.number("weighted_denominator",claimed_fraction.denominator,err) ||
      !receipt.header.number("weighted_dual_numerator",claimed_dual.numerator,err) ||
      !receipt.header.number("weighted_dual_denominator",claimed_dual.denominator,err) ||
      !receipt.header.flag("weighted_optimal",optimum,err) ||
      !receipt.header.number("weight_modulus",proof.parity_modulus,err) ||
      !receipt.header.number("weight_excluded_score",proof.parity_target,err)) return false;
  if (!checked_report.available || !claimed_fraction.denominator || !claimed_dual.denominator ||
      !same_fraction(checked_report.rational,claimed_fraction) ||
      optimum != checked_report.portfolio_optimal ||
      (checked_report.dual_available ? !same_fraction(checked_report.dual,claimed_dual) : claimed_dual.numerator != 0))
    return fail(err,errc::malformed,0,"weighted packing aggregate or dual differs from replay");
  auto floor = checked_report.lower;
  checked.lower = floor < wanted ? floor : wanted;
  if (proof.parity_modulus) {
    buffer<topology_weight_slate_view> slates{memory,true};
    for (const auto& range : proof.parity_slates)
      if (!work.take() || !slates.push({proof.parity_picks.data()+range.first,range.size},err)) return false;
    uint64_t excluded{};
    if (!check_topology_weighted_parity(proof.bank,slates.data(),slates.size(),proof.parity_equations.data(),
                                       proof.parity_equations.size(),proof.parity_modulus,memory,work,excluded,err))
      return false;
    if (excluded != proof.parity_target || !checked_add(excluded,1,floor))
      return fail(err,errc::malformed,0,"weighted congruence excludes a different score");
  } else if (proof.parity_target || !proof.parity_equations.empty() || !proof.parity_slates.empty()) {
    return fail(err,errc::malformed,0,"weighted congruence lacks a modulus");
  }
  if (floor != wanted)
    return fail(err,errc::malformed,0,"weighted lower differs from its checked exact packing");
  checked.lower = floor;
  checked.complete = true;
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
