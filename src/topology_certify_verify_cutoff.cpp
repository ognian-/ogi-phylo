#include "topology_certify_verify_internal.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_block_splits.hpp"
#include "topology_certify_continuation.hpp"

namespace matsen::larch3::topology_receipt_detail {

bool check_legacy(const frame& receipt, topology_bound_input input, const uint8_t* included, size_t domain,
                   bool target_available, uint64_t target, uint64_t known_floor,
                   memory_budget& memory, topology_bound_meter& work,
                   legacy_scope& verified, error& err) noexcept {
  using namespace topology_certify_detail;
  fields row{memory};
  buffer<topology_block_receipt> blocks{memory,true};
  buffer<topology_joint_block> proposals{memory,true};
  buffer<topology_forced_split> splits{memory,true};
  buffer<topology_split_request> requests{memory,true};
  buffer<topology_backbone_round> rounds{memory,true};
  buffer<topology_split_case> cases{memory,true};
  uint64_t wanted{};
  bool available{};
  for (const auto& item : receipt.rows) {
    if (item.domain != domain || item.kind < row_kind::mixed || item.kind > row_kind::split_case) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    if (item.kind == row_kind::mixed) {
      if (!row.flag("available",available,err) || !row.number("lower",wanted,err)) return false;
    } else if (item.kind == row_kind::block) {
      uint64_t width{};
      topology_block_receipt one{};
      if (!row.number("count",width,err) || !row.number("distinct",one.distinct,err) ||
          !row.number("floor",one.floor,err)) return false;
      if (width < 2 || width > 4)
        return fail(err,errc::malformed,item.offset,"invalid legacy topology block width");
      if (!one.distinct || one.floor < one.distinct-1)
        return fail(err,errc::malformed,item.offset,"invalid legacy projected genotype charge");
      one.block.count = uint8_t(width);
      constexpr const char* keys[]{"site1","site2","site3","site4"};
      for (size_t i = 0; i < 4; ++i) {
        auto& site = one.block.sites[i];
        if (!row.number(keys[i],site,err)) return false;
        if (i < width ? !site || site > input.sites || (included && !included[site-1]) :
                        site != 0)
          return fail(err,errc::malformed,item.offset,"legacy topology block leaves original coordinate scope");
        for (size_t j = 0; i < width && j < i; ++j)
          if (site == one.block.sites[j])
            return fail(err,errc::malformed,item.offset,"legacy topology block repeats an original coordinate");
      }
      if (!blocks.push(one,err) || !proposals.push(one.block,err)) return false;
    } else if (item.kind == row_kind::split) {
      topology_forced_split one{};
      if (!row.number("site",one.site,err) || !row.number("round",one.round,err) ||
          !row.number("weight",one.weight,err) || !row.number("omission_floor",one.omission_floor,err) ||
          !row.number("target",one.target,err)) return false;
      if (!target_available || one.target != target || one.omission_floor <= target)
        return fail(err,errc::malformed,item.offset,"legacy forced topology split uses an unproved cutoff");
      if (!splits.push(one,err) || !requests.push({one.site,one.round},err)) return false;
    } else if (item.kind == row_kind::round) {
      topology_backbone_round one{};
      if (!row.number("round",one.round,err) || !row.number("required",one.required,err) ||
          !row.number("residual_floor",one.residual_floor,err) || !row.number("block_floor",one.block_floor,err) ||
          !row.number("cover_floor",one.cover_floor,err) || !row.number("conditional_floor",one.conditional_floor,err))
        return false;
      uint64_t sum{};
      if (one.round != rounds.size() || !checked_add(one.residual_floor,one.block_floor,sum) ||
          !checked_add(sum,one.cover_floor,sum) || sum != one.conditional_floor)
        return fail(err,errc::malformed,item.offset,"legacy topology round accounting differs");
      if (!rounds.push(one,err)) return false;
    } else {
      topology_split_case one{};
      if (!row.number("site",one.site,err) || !row.number("required",one.required,err) ||
          !row.number("target",one.target,err) || !row.number("omission_floor",one.omission_floor,err) ||
          !row.number("presence_floor",one.presence_floor,err) || !row.number("lower",one.lower,err)) return false;
      if (!target_available || one.target != target || one.required > splits.size() ||
          !one.site || one.site > input.sites || (included && !included[one.site-1]) ||
          one.omission_floor > target ||
          one.lower != (one.presence_floor < one.omission_floor ? one.presence_floor : one.omission_floor))
        return fail(err,errc::malformed,item.offset,"legacy topology case has unmatched arms");
      if (!cases.push(one,err)) return false;
    }
  }
  verified.target = target;
  verified.target_available = target_available;
  if (!available) {
    if (!blocks.empty() || !splits.empty() || !rounds.empty() || !cases.empty() || wanted)
      return fail(err,errc::malformed,domain,"unavailable legacy topology proof has asserted contributions");
    verified.complete = true;
    return true;
  }
  if (!included && wanted <= known_floor && blocks.empty() && splits.empty() && cases.empty()) {
    // The full-basis cheap proof already discharged this scalar claim.
    // No original-coordinate partition or conditional cut is being reused.
    verified.lower = wanted;
    verified.complete = true;
    return true;
  }
  if (domain == 2 && wanted <= known_floor) {
    // The global bracket already certifies a stronger floor than this
    // retained/complement claim. Keep no separate complement charge.
    verified.complete = true;
    return true;
  }
  const topology_certify_proposals candidates{proposals.data(),proposals.size(),requests.data(),requests.size(),true};
  topology_mixed_certificate recomputed{memory};
  topology_mixed_report report{};
  if (!prove_topology_mixed(input,included,candidates,target_available,target,memory,work,recomputed,report,err))
    return false;
  if (!report.available || recomputed.blocks.size() != blocks.size())
    return fail(err,errc::malformed,domain,"legacy topology proof did not recheck original blocks");
  for (size_t i = 0; i < blocks.size(); ++i)
    if (blocks[i].distinct != recomputed.blocks[i].distinct || blocks[i].floor > recomputed.blocks[i].floor)
      return fail(err,errc::malformed,i,"legacy topology block exceeds its checked intrinsic floor");
  const auto pinned = recomputed.splits.size();
  if (pinned > splits.size() || (pinned < splits.size() && !report.target_excluded))
    return fail(err,errc::malformed,domain,"legacy topology proof omits a claimed forced cut");
  buffer<uint64_t> sites{memory,true};
  for (size_t i = 0; i < pinned; ++i) {
    const auto& claim = splits[i];
    const auto& got = recomputed.splits[i];
    if (got.site != claim.site || got.target != claim.target || got.round != claim.round ||
        got.weight != claim.weight || got.omission_floor < claim.omission_floor)
      return fail(err,errc::malformed,i,"legacy topology split lacks its claimed omitted-side price");
    if (!sites.push(got.site,err)) return false;
  }
  if (!topology_refinement_site_masks(input,sites.data(),sites.size(),memory,work,verified.required,err))
    return false;
  const auto checked_rounds = recomputed.rounds.size() < rounds.size() ? recomputed.rounds.size() : rounds.size();
  for (size_t i = 0; i < checked_rounds; ++i) {
    const auto& claim = rounds[i];
    const auto& got = recomputed.rounds[i];
    if (got.round != claim.round || got.required != claim.required || got.residual_floor != claim.residual_floor ||
        got.block_floor < claim.block_floor || got.conditional_floor < claim.conditional_floor)
      return fail(err,errc::malformed,i,"legacy topology round exceeds its checked floor");
  }
  verified.lower = report.lower;
  if (verified.lower < wanted && !cases.empty()) {
    // The branch repricer charges every active column. Make retained
    // coordinates constant at the UA state so their cost is zero on both
    // arms, preserving the original site numbers of all blocks and cuts.
    buffer<topology_bound_column> projected{memory,true};
    if (included) {
      if (!work.take(input.sites) || !projected.resize(input.sites,err)) return false;
      for (size_t i = 0; i < input.sites; ++i)
        projected[i] = included[i] ? input.columns[i] :
            topology_bound_column{nullptr,0,input.columns[i].reference_mask};
      input.columns = projected.data();
    }
    for (const auto& c : cases) {
      if (c.lower > wanted || c.required > pinned) continue;
      buffer<uint64_t> one{memory,true}, present{memory,true};
      if (!topology_refinement_site_masks(input,&c.site,1,memory,work,one,err)) return false;
      const auto words = size_t(input.leaves/64+1);
      const auto length = size_t(c.required)*words;
      if (!work.take(length+words) || !present.resize(length+words,err)) return false;
      for (size_t w = 0; w < length; ++w) present[w] = verified.required[w];
      for (size_t w = 0; w < words; ++w) present[length+w] = one[w];
      buffer<topology_reprice_block> terms{memory,true};
      for (const auto& b : recomputed.blocks) {
        topology_projected_block block{};
        block.count = b.block.count;
        for (size_t i = 0; i < block.count; ++i) block.sites[i] = b.block.sites[i];
        if (!terms.push({block,b.floor},err)) return false;
      }
      const topology_reprice_input request{input,target,terms.data(),terms.size()};
      uint64_t off{}, on{};
      if (!price_topology_cutoff_scope(request,{verified.required.data(),size_t(c.required),one.data(),1},
                                       nullptr,0,memory,work,off,err) ||
          !price_topology_cutoff_scope(request,{present.data(),size_t(c.required)+1},
                                       nullptr,0,memory,work,on,err)) return false;
      if (off >= c.omission_floor && on >= c.presence_floor && c.lower > verified.lower) verified.lower = c.lower;
    }
  }
  verified.complete = pinned == splits.size() && verified.lower >= wanted;
  if (verified.lower > wanted) verified.lower = wanted;
  return true;
}

bool check_multiblock(const frame& receipt, topology_bound_input input, uint64_t base,
                      memory_budget& memory, topology_bound_meter& work, uint64_t& lower, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto count = receipt.counts[size_t(row_kind::count_block)][0];
  uint64_t wanted{}, projected{}, split_price{};
  if (!receipt.header.number("multiblock_lower",wanted,err) ||
      !receipt.header.number("multiblock_connector_lower",projected,err) ||
      !receipt.header.number("multiblock_split_lower",split_price,err)) return false;
  if (!count) {
    if (wanted || projected || split_price || receipt.counts[size_t(row_kind::count_site)][0] ||
        receipt.counts[size_t(row_kind::count_pair)][0])
      return fail(err,errc::malformed,0,"multiblock topology proof lacks original blocks");
    return true;
  }
  buffer<topology_count_block_receipt> blocks{memory,true};
  buffer<topology_count_pair_receipt> pairs{memory,true};
  fields row{memory};
  size_t next{};
  for (const auto& item : receipt.rows) {
    if (item.kind < row_kind::count_block || item.kind > row_kind::count_pair) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    if (item.kind == row_kind::count_block) {
      topology_count_block_receipt block{};
      uint64_t width{};
      if (!row.number("width",width,err) || !row.number("distinct",block.distinct,err) ||
          !row.number("components",block.components,err) || !row.number("connectors",block.connectors,err) ||
          !row.number("chart_gain",block.chart_gain,err) || !row.number("lower",block.lower,err)) return false;
      if (width < 2 || width > topology_projected_block::capacity || !block.distinct || block.chart_gain > 1 ||
          (!blocks.empty() && next != blocks[blocks.size()-1].block.count))
        return fail(err,errc::malformed,item.offset,"invalid or incomplete counted topology block");
      block.block.count = uint8_t(width);
      next = 0;
      if (!blocks.push(block,err)) return false;
    } else if (item.kind == row_kind::count_site) {
      uint64_t block{}, ordinal{}, site{};
      if (!row.number("block",block,err) || !row.number("ordinal",ordinal,err) || !row.number("site",site,err))
        return false;
      if (blocks.empty() || block != blocks.size()-1 || ordinal != next || next >= blocks[block].block.count ||
          !site || site > input.sites)
        return fail(err,errc::malformed,item.offset,"counted topology block has an invalid coordinate");
      blocks[block].block.sites[next++] = site;
    } else {
      topology_count_pair_receipt pair{};
      if (!row.number("left",pair.left,err) || !row.number("right",pair.right,err) ||
          !row.number("left_first",pair.left_first,err) || !row.number("left_second",pair.left_second,err) ||
          !row.number("right_first",pair.right_first,err) || !row.number("right_second",pair.right_second,err) ||
          !pairs.push(pair,err)) return false;
    }
  }
  if (blocks.size() != count || next != blocks[blocks.size()-1].block.count)
    return fail(err,errc::malformed,0,"torn counted topology partition");
  topology_block_split_index bridges{memory};
  buffer<uint8_t> paid{memory,true}, used{memory,true};
  if (!work.take(input.sites) || !paid.resize(input.sites,err) ||
      !work.take(blocks.size()) || !used.resize(blocks.size(),err)) return false;
  uint64_t chart_gain{}, floor = base;
  for (size_t i = 0; i < blocks.size(); ++i) {
    const auto& claim = blocks[i];
    uint64_t removed{};
    for (size_t j = 0; j < claim.block.count; ++j) {
      const auto site = claim.block.sites[j]-1;
      if (paid[site]) return fail(err,errc::malformed,site+1,"counted topology coordinates are paid twice");
      paid[site] = 1;
      const auto& column = input.columns[site];
      if (!work.take(1+column.size)) return false;
      unsigned states = column.reference_mask;
      for (size_t k = 0; k < column.size; ++k) states |= column.deviations[k].mask;
      removed += uint64_t(__builtin_popcount(states) - 1);
    }
    topology_counted_block computed{memory};
    if (!count_topology_block(input,claim.block.sites,claim.block.count,memory,work,computed,err)) return false;
    uint64_t base_score{}, claimed_score{};
    if (claim.distinct != computed.rows.size() || claim.components != computed.components ||
        claim.connectors > computed.connectors || !checked_add(claim.distinct-1,claim.connectors,base_score))
      return fail(err,errc::malformed,i,"counted topology block census differs from the projection");
    // Older rows can quote just the contact floor. A connectivity credit
    // replaces that floor and never stacks with its chart exclusion.
    if (!claim.chart_gain && claim.lower == computed.connectivity_floor && claim.lower > base_score)
      base_score = claim.lower;
    if (!checked_add(base_score,claim.chart_gain,claimed_score) || claim.lower != claimed_score)
      return fail(err,errc::malformed,i,"counted topology block does not match the projected genotype proof");
    if (claim.chart_gain) {
      if (computed.lower < claimed_score) {
        if (!computed.cover_exact || computed.components < 2 || computed.components > 64)
          return fail(err,errc::malformed,i,"connector chart gain lacks its complete projected base");
        topology_connector_chart_report chart{};
        buffer<topology_connector_candidate> contacts{memory,true};
        const auto all = computed.components == 64 ? UINT64_MAX : (uint64_t{1} << computed.components)-1;
        if (!collect_topology_block_contacts(computed,claim.block.count,memory,work,contacts,err) ||
            !prove_topology_connector_chart(contacts.data(),contacts.size(),all,claim.connectors,memory,work,chart,err))
          return false;
        if (!chart.complete || !chart.excluded)
          return fail(err,errc::malformed,i,"counted topology chart leaves the claimed score open");
      }
      ++chart_gain;
    }
    if (!pairs.empty() && computed.components == 1 &&
        !append_topology_block_splits(i,claim.block.count,computed,size_t(input.leaves),bridges,memory,work,err))
      return false;
    if (floor < removed || !checked_add(floor-removed,base_score,floor))
      return fail(err,errc::overflow,i,"counted topology original-column accounting overflows");
  }
  const auto words = size_t(input.leaves / 64 + 1);
  const auto find = [&](uint64_t block, uint64_t first, uint64_t second, size_t& mask) noexcept {
    mask = SIZE_MAX;
    for (const auto& cut : bridges.splits) {
      if (!work.take()) return false;
      if (cut.block == block && cut.first == first && cut.second == second) {
        mask = cut.side_offset;
        break;
      }
    }
    return true;
  };
  if (floor != projected)
    return fail(err,errc::malformed,0,"counted topology lower differs from original block payments");
  for (const auto& pair : pairs) {
    if (pair.left >= blocks.size() || pair.right >= blocks.size() || pair.left == pair.right ||
        used[pair.left] || used[pair.right])
      return fail(err,errc::malformed,pair.left,"counted split incompatibility repeats an original block");
    size_t left{}, right{};
    if (!find(pair.left,pair.left_first,pair.left_second,left) ||
        !find(pair.right,pair.right_first,pair.right_second,right)) return false;
    bool crossing{};
    if (left == SIZE_MAX || right == SIZE_MAX)
      return fail(err,errc::malformed,pair.left,"counted split does not match a necessary projected bridge");
    if (!topology_structure_detail::cuts_cross(bridges.masks.data()+left,bridges.masks.data()+right,words,work,crossing))
      return false;
    if (!crossing)
      return fail(err,errc::malformed,pair.left,"counted projected bridge pair is compatible on a named tree");
    used[pair.left] = used[pair.right] = 1;
    if (!checked_add(floor,1,floor))
      return fail(err,errc::overflow,pair.left,"counted projected bridge floor overflows");
  }
  uint64_t total{};
  if (!checked_add(floor,chart_gain,total) || floor != split_price || total != wanted)
    return fail(err,errc::malformed,0,"counted topology proof aggregate differs");
  lower = total;
  return true;
}

bool check_refinements(const frame& receipt, topology_bound_input input, const legacy_scope* legacy,
                        const topology_certify_detail::topology_reprice_result* cutoff, size_t attempt,
                        memory_budget& memory, topology_bound_meter& work, refinement_check& result,
                        error& err) noexcept {
  using namespace topology_certify_detail;
  const auto words = size_t(input.leaves/64+1);
  fields row{memory};
  for (const auto& item : receipt.rows) {
    if (item.kind != row_kind::refinement) continue;
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    const auto kind = row.find("scope");
    if (kind != "reprice" && kind != "legacy")
      return fail(err,errc::malformed,item.offset,"refinement receipt has an unknown checked scope");
    if (bool(legacy) != (kind == "legacy")) continue;
    uint64_t prior{}, target{}, minimum{}, possible{}, tested{}, feasible{}, active{}, arity{}, chart{}, local{};
    bool complete{}, minimum_available{}, possible_available{}, target_excluded{};
    if (!row.number("attempt",prior,err) || !row.number("target",target,err) ||
        !row.number("minimum",minimum,err) || !row.number("possible",possible,err) ||
        !row.number("tested",tested,err) || !row.number("feasible",feasible,err) ||
        !row.number("active_columns",active,err) || !row.number("maximum_arity",arity,err) ||
        !row.number("chart",chart,err,true) || !row.number("local_exclusion",local,err,true) ||
        !row.flag("complete",complete,err) || !row.flag("minimum_available",minimum_available,err) ||
        !row.flag("possible_available",possible_available,err) || !row.flag("target_excluded",target_excluded,err))
      return false;
    if (!legacy && prior != attempt) continue;
    const topology_refinement_scope scope = legacy ?
      topology_refinement_scope{legacy->required.data(),legacy->required.size()/words,nullptr,0,words} :
      topology_refinement_scope{cutoff->required.data(),cutoff->required.size()/words,
                                cutoff->forbidden.data(),cutoff->forbidden.size()/words,words};
    if (chart > 1 || target == UINT64_MAX || ((minimum_available || target_excluded) && !complete) ||
        (!minimum_available && minimum) || (!possible_available && possible) ||
        (local && (!chart || !complete || !target_excluded || minimum_available || local > scope.required_count)) ||
        (chart && (tested || feasible)) || (legacy ? !legacy->target_available || target != legacy->target ||
         !scope.required_count : target != cutoff->cutoff))
      return fail(err,errc::malformed,item.offset,"refinement receipt exceeds its cutoff, scope, or coverage");
    if (!complete) continue;
    topology_refinement_report measured{};
    if (!prove_topology_refinements(input,scope,target,memory,work,measured,err,
                                    chart ? topology_refinement_method::chart : topology_refinement_method::automatic))
      return false;
    if (!measured.complete) {
      result.unresolved = true;
      continue;
    }
    if (measured.minimum_available != minimum_available || (minimum_available && measured.minimum != minimum) ||
        measured.maximum_arity != arity || measured.active_columns != active ||
        measured.target_excluded != target_excluded || measured.local_exclusion != local ||
        (!chart && (!measured.possible_available || !possible_available || measured.possible != possible ||
                    measured.tested != tested || measured.feasible != feasible)))
      return fail(err,errc::malformed,item.offset,"refinement result differs from the original-column check");
    if (target_excluded && target+1 > result.lower) result.lower = target+1;
    if (chart && !legacy && minimum_available &&
        (!result.upper_available || minimum < result.upper)) {
      result.upper = minimum;
      result.upper_available = true;
    }
  }
  return true;
}

bool check_open_attempt(const topology_certify_detail::topology_reprice_result& offered,
                        topology_bound_input input, size_t required, size_t forbidden,
                        memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto words = offered.words;
  size_t need{}, ban{}, catalogues{};
  buffer<size_t> admitted{memory,true};
  for (size_t i = 0; i < offered.cuts.size(); i += words) {
    size_t cardinality{};
    if (!topology_structure_detail::valid_cut(offered.cuts.data()+i,size_t(input.leaves),work,cardinality,err))
      return false;
  }
  const auto same_cut = [&](const uint64_t* a, const uint64_t* b) noexcept {
    for (size_t i = 0; i < words; ++i) if (a[i] != b[i]) return false;
    return true;
  };
  const auto prior_catalogues = [&](size_t upto) noexcept {
    if (upto < catalogues || upto > offered.catalogues.size())
      return fail(err,errc::malformed,upto,"open cutoff catalogue prefix is unordered");
    for (; catalogues < upto; ++catalogues) {
      if (!work.take()) return false;
      const auto& c = offered.catalogues[catalogues];
      if (c.prior_required != need || c.prior_forbidden != ban)
        return fail(err,errc::malformed,catalogues,"open cutoff catalogue scope is foreign");
    }
    return true;
  };
  for (const auto& row : offered.cases) {
    if (!work.take() || !prior_catalogues(row.prior_catalogues)) return false;
    if (row.prior_required != need || row.prior_forbidden != ban)
      return fail(err,errc::malformed,row.cut_offset,"open cutoff split scope is foreign");
    const auto* cut = offered.cuts.data()+row.cut_offset;
    for (const auto seen : admitted) {
      if (!work.take(words)) return false;
      if (same_cut(cut,offered.cuts.data()+seen))
        return fail(err,errc::malformed,row.cut_offset,"open cutoff repeats a previously admitted split");
    }
    if (row.site) {
      buffer<uint64_t> binary{memory,true};
      if (!topology_refinement_site_masks(input,&row.site,1,memory,work,binary,err)) return false;
      if (!work.take(words)) return false;
      if (!same_cut(cut,binary.data()))
        return fail(err,errc::malformed,row.site,"open cutoff binary split differs from its original column");
    }
    const bool present = row.present_lower > offered.cutoff, omitted = row.omitted_lower > offered.cutoff;
    const auto decision = omitted ? topology_reprice_admission::required :
                          present ? topology_reprice_admission::forbidden : topology_reprice_admission::neither;
    if ((present && omitted) || row.admitted != decision)
      return fail(err,errc::malformed,row.cut_offset,"open cutoff reports an inconsistent split outcome");
    if (decision != topology_reprice_admission::neither) {
      if (!admitted.push(row.cut_offset,err)) return false;
      need += omitted;
      ban += present;
    }
  }
  if (!prior_catalogues(offered.catalogues.size())) return false;
  return (need == required && ban == forbidden && offered.lower <= offered.cutoff &&
          offered.scope_lower <= offered.cutoff) ||
      fail(err,errc::malformed,offered.cutoff,"open cutoff scope or endpoint flags differ");
}

bool check_reprices(const frame& receipt, const claim& expected, topology_bound_input input,
                     const structural_check& structure, const weighted_check& weighted,
                     memory_budget& memory, topology_bound_meter& work, uint64_t& lower,
                     refinement_check& refinement, bool& unresolved, error& err) noexcept {
  using namespace topology_certify_detail;
  const auto total = size_t(receipt.counts[size_t(row_kind::reprice)][0]);
  uint64_t last_continuation{};
  bool have_continuation{};
  for (const auto& item : receipt.rows) {
    if (item.kind != row_kind::reprice_case && item.kind != row_kind::reprice_cut &&
        item.kind != row_kind::catalogue && item.kind != row_kind::refinement &&
        item.kind != row_kind::continuation) continue;
    fields row{memory};
    uint64_t attempt{};
    if (!row.parse(item.payload,item.offset,work,err)) return false;
    if (item.kind == row_kind::refinement && row.find("scope") == "legacy") continue;
    if (!row.number(item.kind == row_kind::continuation ? "ordinal" : "attempt",attempt,err)) return false;
    if (attempt >= total)
      return fail(err,errc::malformed,item.offset,"orphan topology cutoff evidence");
    if (item.kind == row_kind::continuation) {
      if (have_continuation && attempt <= last_continuation)
        return fail(err,errc::malformed,item.offset,"unordered or repeated cutoff continuation");
      last_continuation = attempt;
      have_continuation = true;
    }
  }
  if (!total) return true;
  if (!structure.complete || !weighted.complete) { unresolved = true; return true; }
  const auto words = size_t(input.leaves/64+1);
  buffer<topology_reprice_block> blocks{memory,true};
  for (const auto& block : structure.bank.blocks)
    if (!work.take() || !blocks.push({block.block,block.lower},err)) return false;
  topology_reprice_result previous{memory};
  size_t ordinal{};
  fields row{memory};
  for (const auto& header : receipt.rows) {
    if (header.kind != row_kind::reprice) continue;
    topology_reprice_result offered{memory}, measured{memory};
    offered.words = words;
    uint64_t cases{}, cuts{}, required{}, forbidden{}, catalogues{};
    if (!row.parse(header.payload,header.offset,work,err) ||
        !row.number("target",offered.cutoff,err) || !row.number("lower",offered.lower,err) ||
        !row.number("scope_lower",offered.scope_lower,err) || !row.number("cases",cases,err) ||
        !row.number("cuts",cuts,err) || !row.number("required",required,err) ||
        !row.number("forbidden",forbidden,err) || !row.number("catalogues",catalogues,err,true) ||
        !row.flag("complete",offered.complete,err) || !row.flag("excluded",offered.excluded,err)) return false;
    if (offered.cutoff == UINT64_MAX || (expected.have_upper &&
        (offered.cutoff > expected.upper ||
         (offered.cutoff == expected.upper && expected.incumbent != topology_incumbent_kind::refinement))))
      return fail(err,errc::malformed,header.offset,"reprice receipt uses a stale improving cutoff");
    const auto target = offered.cutoff;
    const auto& slate = weighted.proof;
    topology_reprice_input request{input,target,blocks.data(),blocks.size()};
    request.bank = slate.bank.initialized ? &slate.bank : nullptr;
    request.selection = slate.selected.data();
    request.selection_count = slate.selected.size();
    request.structure = structure.bank.available ? &structure.bank : nullptr;
    const auto& model = structure.surplus;
    if (request.structure && model.report.bindings_complete &&
        model.report.allocation_score == target && model.ranges.size() == blocks.size())
      request.binding_ranges = model.ranges.data();

    topology_cutoff_continuation continuation{};
    bool has_refinement{};
    for (const auto& item : receipt.rows) {
      if (item.kind != row_kind::reprice_cut && item.kind != row_kind::reprice_case &&
          item.kind != row_kind::catalogue && item.kind != row_kind::continuation && item.kind != row_kind::refinement)
        continue;
      uint64_t attempt{};
      if (!row.parse(item.payload,item.offset,work,err)) return false;
      if (item.kind == row_kind::refinement && row.find("scope") == "legacy") continue;
      if (!row.number(item.kind == row_kind::continuation ? "ordinal" : "attempt",attempt,err)) return false;
      if (attempt != ordinal) continue;
      if (item.kind == row_kind::refinement) {
        has_refinement = true;
      } else if (item.kind == row_kind::reprice_cut) {
        uint64_t cut{}, word{}, mask{};
        if (!row.number("cut",cut,err) || !row.number("word",word,err) || !row.number("mask",mask,err)) return false;
        if (cut != offered.cuts.size()/words || word != offered.cuts.size()%words || cut >= cuts)
          return fail(err,errc::malformed,item.offset,"reprice named mask rows are unordered");
        if (!offered.cuts.push(mask,err)) return false;
      } else if (item.kind == row_kind::reprice_case) {
        topology_reprice_case one{};
        uint64_t index{}, cut{}, parent_required{}, parent_forbidden{}, earlier_catalogues{}, decision{};
        if (!row.number("ordinal",index,err) || !row.number("site",one.site,err) ||
            !row.number("cut",cut,err) || !row.number("prior_required",parent_required,err) ||
            !row.number("prior_forbidden",parent_forbidden,err) ||
            !row.number("prior_catalogues",earlier_catalogues,err,true) ||
            !row.number("present_lower",one.present_lower,err) || !row.number("omitted_lower",one.omitted_lower,err) ||
            !row.number("admitted",decision,err) || !row.flag("palettes",one.palettes,err)) return false;
        if (index != offered.cases.size() || cut >= cuts || cut > SIZE_MAX/words || parent_required > index ||
            parent_forbidden > index || earlier_catalogues > catalogues ||
            decision > uint64_t(topology_reprice_admission::excluded))
          return fail(err,errc::malformed,item.offset,"reprice case leaves its parent scope or mask table");
        one.cut_offset = size_t(cut)*words;
        one.prior_required = size_t(parent_required);
        one.prior_forbidden = size_t(parent_forbidden);
        one.prior_catalogues = size_t(earlier_catalogues);
        one.admitted = topology_reprice_admission(decision);
        if (!offered.cases.push(one,err)) return false;
      } else if (item.kind == row_kind::catalogue) {
        topology_reprice_network one{};
        uint64_t index{}, block{}, selected{}, parent_required{}, parent_forbidden{}, coherent{};
        const bool weighted_row = !row.find("weighted_row").empty();
        if (!row.number("ordinal",index,err) ||
            !row.number(weighted_row ? "weighted_row" : "block",weighted_row ? selected : block,err) ||
            !row.number("prior_required",parent_required,err) ||
            !row.number("prior_forbidden",parent_forbidden,err) ||
            !row.number("lower",one.lower,err) || !row.number("exact_graphs",one.exact_graphs,err) ||
            !row.number("next_graphs",one.next_graphs,err) || !row.number("coherent",coherent,err,true)) return false;
        if (index != offered.catalogues.size() || coherent > 1 || parent_required > cases || parent_forbidden > cases ||
            (weighted_row ? selected >= slate.bank.rows.size() || !row.find("block").empty() : block >= blocks.size()))
          return fail(err,errc::malformed,item.offset,"reprice catalogue has a foreign owner or scope");
        one.block = weighted_row ? SIZE_MAX : size_t(block);
        one.weighted_row = weighted_row ? size_t(selected) : SIZE_MAX;
        one.prior_required = size_t(parent_required);
        one.prior_forbidden = size_t(parent_forbidden);
        one.coherent = bool(coherent);
        if (!offered.catalogues.push(one,err)) return false;
      } else {
        uint64_t method{}, pivot{};
        if (!row.number("method",method,err) || !row.number("pivot",pivot,err) ||
            !row.number("target",continuation.target,err) || !row.number("lower",continuation.lower,err)) return false;
        if (continuation.method != topology_continuation_method::none ||
            method < uint64_t(topology_continuation_method::one_spend) ||
            method > uint64_t(topology_continuation_method::scope) ||
            (method == uint64_t(topology_continuation_method::pivot) ?
             !pivot || pivot > blocks.size() : pivot != 0) ||
            continuation.target != target || continuation.lower != target+1 || offered.excluded)
          return fail(err,errc::malformed,item.offset,"continuation receipt does not exhaust this cutoff");
        continuation.ordinal = ordinal;
        continuation.pivot = size_t(pivot);
        continuation.method = topology_continuation_method(method);
      }
    }
    uint64_t mask_count{};
    if (!checked_mul(cuts,words,mask_count) || offered.cuts.size() != mask_count ||
        offered.cases.size() != cases || offered.catalogues.size() != catalogues)
      return fail(err,errc::malformed,ordinal,"torn topology cutoff transcript");
    if (ordinal+1 == total && !offered.excluded && continuation.method == topology_continuation_method::none &&
        !has_refinement && lower >= expected.lower) {
      // This last open attempt supplies no lower endpoint or consumed scope.
      // Validate its shape without admitting any quoted numerical price.
      return check_open_attempt(offered,input,size_t(required),size_t(forbidden),memory,work,err);
    }
    if (!replay_topology_reprice(request,offered,lower,memory,work,measured,err)) {
      if (err.code != errc::unsupported || work.stop != topology_bound_stop::none) return false;
      err = {};
      unresolved = true;
      return true;
    }
    measured.catalogues = static_cast<buffer<topology_reprice_network>&&>(offered.catalogues);
    if (measured.required.size()/words != required || measured.forbidden.size()/words != forbidden)
      return fail(err,errc::malformed,ordinal,"replayed cutoff named scope differs");
    if (measured.excluded && target+1 > lower) lower = target+1;
    if (continuation.method != topology_continuation_method::none) {
      topology_cutoff_continuation proof{};
      // The pivot tests all validated candidates against its arrangements,
      // including splits that repricing neither required nor forbade.
      measured.cuts = static_cast<buffer<uint64_t>&&>(offered.cuts);
      if (!prove_topology_cutoff_continuation(request,measured,ordinal ? &previous : nullptr,
                                              lower,memory,work,proof,err)) return false;
      measured.cuts = buffer<uint64_t>{memory,true}; // Not part of the next attempt's scope.
      if (proof.method == topology_continuation_method::none) { unresolved = true; return true; }
      if (proof.method != continuation.method || proof.pivot != continuation.pivot || proof.lower != continuation.lower)
        return fail(err,errc::malformed,ordinal,"continuation receipt differs from the checked cutoff proof");
      lower = continuation.lower > lower ? continuation.lower : lower;
    }
    if (!check_refinements(receipt,input,nullptr,&measured,ordinal,memory,work,refinement,err)) return false;
    if (refinement.unresolved) { unresolved = true; return true; }
    if (refinement.lower > lower) lower = refinement.lower;
    previous = static_cast<topology_reprice_result&&>(measured);
    ++ordinal;
  }
  return true;
}

} // namespace matsen::larch3::topology_receipt_detail
