#include "larch3_topology_certify_combined.hpp"
#include "larch3_topology_certify_response.hpp"

namespace matsen::larch3 {
namespace {
struct field { const char* name; uint64_t value; };

template<size_t N>
bool emit(ogi::io::byte_sink output, const char* tag, const char* name, const field (&fields)[N]) noexcept {
  topology_receipt_row row{output};
  if (!row.begin(tag, name)) return false;
  for (const auto& entry : fields)
    if (!row.u64(entry.name, entry.value)) return false;
  return row.finish();
}

bool write_structure(ogi::io::byte_sink output, const char* name, size_t words,
                     const topology_certify_combined& proof) noexcept {
  const auto& structure = proof.structure;
  const auto cuts = structure.cuts.size() / words;
  for (size_t i = 0; i < structure.blocks.size(); ++i) {
    const auto& b = structure.blocks[i];
    if (!emit(output, "topology_certify_structural_block", name, {
          {"ordinal",i},{"width",b.block.count},{"lower",b.lower},{"distinct",b.distinct},
          {"components",b.components},{"count_floor",b.count_floor},{"metric_floor",b.metric_floor},
          {"network_exclusions",b.network_exclusions}})) return false;
    for (size_t j = 0; j < b.block.count; ++j)
      if (!emit(output, "topology_certify_structural_site", name,
                {{"block",i},{"ordinal",j},{"site",b.block.sites[j]}})) return false;
  }
  for (size_t i = 0; i < structure.ranks.size(); ++i) {
    const auto& row = structure.ranks[i];
    if (!emit(output, "topology_certify_structural_rank", name,
              {{"ordinal",i},{"left",row.left},{"right",row.right},{"rank",row.rank}})) return false;
  }
  for (size_t i = 0; i < structure.clauses.size(); ++i) {
    const auto& row = structure.clauses[i];
    if (!emit(output, "topology_certify_structural_clause", name, {
          {"ordinal",i},{"rule",uint64_t(row.rule)},{"left",row.left},{"right",row.right},
          {"left_debit",row.left_debit},{"right_debit",row.right_debit},
          {"left_cut",row.left_cut == SIZE_MAX ? cuts : row.left_cut},
          {"right_cut",row.right_cut == SIZE_MAX ? cuts : row.right_cut}})) return false;
  }
  for (size_t i = 0; i < cuts; ++i)
    for (size_t j = 0; j < words; ++j)
      if (!emit(output, "topology_certify_structural_cut", name,
                {{"cut",i},{"word",j},{"mask",structure.cuts[i*words+j]}})) return false;
  if (!proof.surplus_sealed) return true;
  const auto& result = proof.surplus;
  for (size_t i = 0; i < result.allocation.size(); ++i)
    if (!emit(output, "topology_certify_structural_allocation", name,
              {{"block",i},{"value",result.allocation[i]}})) return false;
  if (!result.report.bindings_complete) return true;
  for (size_t i = 0; i < result.ranges.size(); ++i) {
    const auto& interval = result.ranges[i];
    for (size_t j = 0; j < interval.count; ++j)
      if (!emit(output, "topology_certify_structural_binding", name,
                {{"block",i},{"ordinal",j},{"value",result.binding_values[interval.offset+j]}})) return false;
  }
  return true;
}

bool write_weighted(ogi::io::byte_sink output, const char* name, const topology_weighted_certificate& proof) noexcept {
  const auto& bank = proof.bank;
  for (size_t i = 0; i < bank.rows.size(); ++i) {
    const auto& row = bank.rows[i];
    if (!emit(output, "topology_certify_weight_row", name, {
          {"ordinal",i},{"count",row.count},{"kind",uint64_t(row.kind)},{"left",row.left},{"right",row.right},
          {"witness",row.witness},{"numerator",row.excess.numerator},{"denominator",row.excess.denominator}})) return false;
    for (size_t j = 0; j < row.count; ++j) {
      const auto& entry = bank.coordinates[row.first+j];
      if (!emit(output, "topology_certify_weight_site", name, {
            {"row",i},{"ordinal",j},{"site",entry.site},{"numerator",entry.factor.numerator},
            {"denominator",entry.factor.denominator}})) return false;
    }
    if (row.kind == topology_weight_kind::markers) {
      for (size_t j = 0; j < row.witness; ++j)
        if (!emit(output, "topology_certify_weight_marker", name,
                  {{"row",i},{"ordinal",j},{"site",bank.marker_sites[row.right+j]}})) return false;
    }
    if (row.kind == topology_weight_kind::component) {
      for (size_t j = 0; j < row.right; ++j)
        if (!emit(output, "topology_certify_weight_component", name,
                  {{"row",i},{"ordinal",j},{"block",bank.component_blocks[row.left+j]}})) return false;
    }
  }
  for (size_t i = 0; i < proof.selected.size(); ++i) {
    const auto& pick = proof.selected[i];
    if (!emit(output, "topology_certify_weight_selection", name, {
          {"ordinal",i},{"row",pick.row},{"numerator",pick.weight.numerator},
          {"denominator",pick.weight.denominator}})) return false;
  }
  for (size_t i = 0; i < proof.dual_prices.size(); ++i) {
    const auto& price = proof.dual_prices[i];
    if (!emit(output, "topology_certify_weight_dual", name, {
          {"ordinal",i},{"site",i+1},{"numerator",price.numerator},{"denominator",price.denominator}})) return false;
  }
  for (size_t i = 0; i < proof.parity_slates.size(); ++i) {
    const auto& slate = proof.parity_slates[i];
    for (size_t j = 0; j < slate.size; ++j) {
      const auto& pick = proof.parity_picks[slate.first+j];
      if (!emit(output, "topology_certify_weight_bank", name, {
            {"bank",i},{"ordinal",j},{"row",pick.row},{"numerator",pick.weight.numerator},
            {"denominator",pick.weight.denominator}})) return false;
    }
  }
  for (size_t i = 0; i < proof.parity_equations.size(); ++i) {
    const auto& part = proof.parity_equations[i];
    topology_receipt_row row{output};
    if (!row.begin("topology_certify_weight_congruence",name) || !row.u64("ordinal",i) ||
        !row.u64("row",part.row) || !row.i64("multiplier",part.multiplier) ||
        !row.finish()) return false;
  }
  return true;
}

bool write_cutoff(ogi::io::byte_sink output, const char* name, size_t attempt,
                  const topology_certify_detail::topology_reprice_result& result) noexcept {
  const size_t words = result.words;
  if (!words) return false;
  // A cutoff receipt certifies which arms exclude the cutoff. Higher
  // conditional prices add no authority to that decision.
  const auto certified_price = [&](uint64_t price) noexcept {
    return price > result.cutoff ? result.cutoff + 1 : price;
  };
  if (!emit(output, "topology_certify_reprice", name, {
        {"ordinal",attempt},{"target",result.cutoff},{"lower",result.lower},
        {"scope_lower",certified_price(result.scope_lower)},
        {"cases",result.cases.size()},{"cuts",result.cuts.size()/words},{"checks",result.checks},
        {"required",result.required.size()/words},{"forbidden",result.forbidden.size()/words},
        {"rounds",result.rounds},{"complete",result.complete},{"excluded",result.excluded},
        {"partition_prices",result.partition_prices},{"weighted_prices",result.weighted_prices},
        {"palette_prices",result.palette_prices},{"network_checks",result.network_checks},
        {"network_revisits",result.network_revisits},
        {"catalogues",result.catalogues.size()}})) return false;
  for (size_t i = 0; i < result.cases.size(); ++i) {
    const auto& row = result.cases[i];
    if (!emit(output, "topology_certify_reprice_case", name, {
          {"attempt",attempt},{"ordinal",i},{"site",row.site},{"cut",row.cut_offset/words},
          {"present_lower",certified_price(row.present_lower)},{"omitted_lower",certified_price(row.omitted_lower)},
          {"prior_required",row.prior_required},{"prior_forbidden",row.prior_forbidden},
          {"palettes",row.palettes},{"prior_catalogues",row.prior_catalogues},
          {"admitted",uint64_t(row.admitted)}})) return false;
  }
  for (size_t i = 0; i < result.cuts.size()/words; ++i)
    for (size_t j = 0; j < words; ++j)
      if (!emit(output, "topology_certify_reprice_cut", name,
                {{"attempt",attempt},{"cut",i},{"word",j},{"mask",result.cuts[i*words+j]}})) return false;
  for (size_t i = 0; i < result.catalogues.size(); ++i) {
    const auto& row = result.catalogues[i];
    const bool weighted = row.weighted_row != SIZE_MAX;
    if (!emit(output, "topology_certify_reprice_catalogue", name, {
          {"attempt",attempt},{"ordinal",i},
          {weighted ? "weighted_row" : "block",weighted ? row.weighted_row : row.block},
          {"prior_required",row.prior_required},
          {"prior_forbidden",row.prior_forbidden},{"lower",row.lower},
          {"exact_graphs",row.exact_graphs},{"next_graphs",row.next_graphs},
          {"coherent",row.coherent}})) return false;
  }
  return true;
}

bool write_complement_components(ogi::io::byte_sink output,const char* name,
                                 const topology_certify_combined& proof) noexcept {
  if (!proof.complement_components_sealed) return true;
  const auto& report=proof.complement_components;
  const auto& rows=proof.complement_component_rows;
  if (!report.complete||!emit(output,"topology_certify_complement_components",name,{
      {"singleton_floor",report.singleton_floor},{"cover_floor",report.cover_floor},
      {"surplus",report.surplus},{"lower",report.lower},{"groups",report.groups},
      {"conflict_edges",report.conflict_edges},{"components",report.components},
      {"checked_projections",report.checked_projections},{"rows",rows.size()},{"complete",report.complete}
    })) return false;
  static_assert(topology_certify_detail::topology_complement_component::capacity==6);
  for (size_t i=0;i<rows.size();++i) {
    const auto& row=rows[i];
    if (!emit(output,"topology_certify_complement_component",name,{
        {"ordinal",i},{"count",row.count},{"site1",row.sites[0]},{"site2",row.sites[1]},
        {"site3",row.sites[2]},{"site4",row.sites[3]},{"site5",row.sites[4]},{"site6",row.sites[5]},
        {"genotypes",row.genotypes},{"hamming_components",row.hamming_components},
        {"singleton_floor",row.singleton_floor},{"local_cover",row.local_cover},
        {"connector_floor",row.connector_floor},{"surplus",row.surplus},{"one_connector",row.one_connector}
      })) return false;
  }
  return true;
}

bool write_continuations(ogi::io::byte_sink output,const char* name,
                         const topology_certify_combined& proof) noexcept {
  for (const auto& row : proof.continuations) {
    if (!emit(output,"topology_certify_continuation",name,{
        {"ordinal",row.ordinal},{"target",row.target},{"method",uint64_t(row.method)},
        {"lower",row.lower},{"pivot",row.pivot},{"score_arms",row.score_arms},
        {"split_arms",row.split_arms},{"cover_groups",row.cover_groups},
        {"cover_cases",row.cover_cases},{"symbolic_cases",row.symbolic_cases}
      })) return false;
  }
  return true;
}

} // namespace

bool write_topology_combined_header(topology_receipt_row& row, const topology_certify_combined& proof,
                                    size_t words,uint64_t version) noexcept {
  const auto& bank = proof.structure;
  const auto& surplus = proof.surplus.report;
  const auto& weighted = proof.weighted_report;
  const auto& weight = proof.weighted;
  const bool s = proof.structure_sealed, t = proof.surplus_sealed, w = proof.weighted_sealed;
  const field values[]{
    {"structural_rows",s ? bank.blocks.size() : 0},{"structural_rank_rows",s ? bank.ranks.size() : 0},
    {"structural_clause_rows",s ? bank.clauses.size() : 0},{"structural_cut_rows",s ? bank.cuts.size()/words : 0},
    {"structural_intrinsic",s ? bank.intrinsic : 0},{"structural_lower",t ? surplus.lower : s ? bank.intrinsic : 0},
    {"structural_complete",s && bank.complete},{"structural_exact",t && surplus.exact},
    {"structural_rank_complete",s && bank.rank_screen_complete},
    {"structural_split_complete",s && bank.split_screen_complete},
    {"structural_network_complete",s && bank.network_screen_complete},
    {"structure_pairs",bank.pairs_examined},{"structure_split_cases",bank.split_cases_examined},
    {"structure_catalogues",bank.catalogues_examined},
    {"structural_allocation_available",t && surplus.allocation_available},
    {"structural_allocation_rows",t ? proof.surplus.allocation.size() : 0},
    {"structural_allocation_score",t && surplus.allocation_available ? surplus.allocation_score : 0},
    {"structural_binding_complete",t && surplus.bindings_complete},
    {"structural_binding_rows",t && surplus.bindings_complete ? proof.surplus.binding_values.size() : 0},
    {"structural_relaxation_twice",t ? surplus.root_relaxation_twice : 0},
    {"surplus_nodes",surplus.nodes},{"surplus_flow_calls",surplus.flow_calls},
    {"repartition_screened",proof.partition.screened},{"repartition_scored",proof.partition.scored},
    {"repartition_swaps",proof.partition.swaps},{"repartition_merges",proof.partition.merges},
    {"repartition_cycles",proof.partition.cycles},{"repartition_complete",proof.partition.complete},
    {"weight_rows",w ? weight.bank.rows.size() : 0},{"weight_selection_rows",w ? weight.selected.size() : 0},
    {"weight_marker_rows",w ? weight.bank.marker_sites.size() : 0},
    {"weight_component_rows",w ? weight.bank.component_blocks.size() : 0},
    {"weight_dual_rows",w ? weight.dual_prices.size() : 0},{"weight_bank_rows",w ? weight.parity_picks.size() : 0},
    {"weight_congruence_rows",w ? weight.parity_equations.size() : 0},
    {"weighted_lower",w ? weighted.lower : 0},{"weighted_numerator",w ? weighted.rational.numerator : 0},
    {"weighted_denominator",w ? weighted.rational.denominator : 1},{"weighted_complete",w && weighted.complete},
    {"weighted_optimal",w && weighted.portfolio_optimal},
    {"weighted_dual_numerator",w && weighted.dual_available ? weighted.dual.numerator : 0},
    {"weighted_dual_denominator",w && weighted.dual_available ? weighted.dual.denominator : 1},
    {"weight_modulus",w ? weight.parity_modulus : 0},{"weight_excluded_score",w ? weight.parity_target : 0},
    {"reprice_rows",proof.cutoffs.size()},{"refinement_rows",proof.refinement_sealed}
  };
  for (const auto& entry : values)
    if (!row.u64(entry.name, entry.value)) return false;
  if (version == 7 && (!row.u64("dicut_rows", proof.directed.rows()) ||
                       !row.u64("dicut_prior", proof.directed.prior))) return false;
  if (version == 4) {
    const auto& s = proof.shell;
    if (!s.complete || !row.u64("shell_radius", proof.shell_radius) ||
        !row.u64("shell_site_rows", proof.shell_sites.size()) ||
        !row.u64("shell_group_rows", proof.shell_groups.size()) ||
        !row.u64("shell_distinct", s.distinct) || !row.u64("shell_charges", s.shells) ||
        !row.u64("shell_retained", s.retained_lower) || !row.u64("shell_singleton", s.singleton_floor) ||
        !row.u64("shell_complement", s.complement_lower) || !row.u64("shell_lower", s.lower)) return false;
  }
  return version<3 ||
      (row.u64("complement_components_rows",proof.complement_components_sealed) &&
       row.u64("complement_component_rows",proof.complement_components_sealed?proof.complement_component_rows.size():0) &&
       row.u64("continuation_rows",proof.continuations.size()));
}

bool write_topology_combined_rows(ogi::io::byte_sink output, const char* source, const topology_certify_combined& proof,
                                  size_t words) noexcept {
  if (proof.structure_sealed && !write_structure(output, source, words, proof)) return false;
  if (proof.weighted_sealed && !write_weighted(output, source, proof.weighted)) return false;
  for (size_t attempt = 0; attempt < proof.cutoffs.size(); ++attempt)
    if (!write_cutoff(output, source, attempt, proof.cutoffs[attempt])) return false;
  if (proof.refinement_sealed) {
    const auto& r = proof.refinement;
    topology_receipt_row row{output};
    if (!row.begin("topology_certify_refinement",source) ||
        !row.text("scope",proof.refinement_legacy ? "legacy" : "reprice") ||
        !row.u64("ordinal",0) || !row.u64("attempt",proof.refinement_attempt) ||
        !row.u64("target",proof.refinement_target) || !row.u64("minimum",r.minimum) ||
        !row.u64("possible",r.possible) || !row.u64("tested",r.tested) || !row.u64("feasible",r.feasible) ||
        !row.u64("maximum_arity",r.maximum_arity) || !row.u64("active_columns",r.active_columns) ||
        !row.u64("complete",r.complete) || !row.u64("minimum_available",r.minimum_available) ||
        !row.u64("possible_available",r.possible_available) || !row.u64("target_excluded",r.target_excluded) ||
        (r.chart && (!row.u64("chart",1) || !row.u64("subsets",r.subsets) ||
                     !row.u64("joins",r.joins) || !row.u64("profiles",r.profiles) ||
                     !row.u64("skipped_regions",r.skipped_regions) || !row.u64("local_exclusion",r.local_exclusion))) ||
        !row.finish()) return false;
  }
  if (!write_complement_components(output,source,proof) || !write_continuations(output,source,proof)) return false;
  size_t ordinal{};
  const auto begin = [&](topology_receipt_row& row, const char* kind) noexcept {
    return row.begin("topology_certify_dicut", source) && row.u64("ordinal", ordinal++) &&
           row.text("kind", kind);
  };
  for (const auto& b : proof.directed.blocks) {
    topology_receipt_row row{output};
    if (!begin(row, "block") || !row.u64("width", b.block.count) || !row.u64("cuts", b.cuts) ||
        !row.u64("vertices", b.vertices) || !row.u64("denominator", b.denominator) ||
        !row.u64("observed", b.observed) || !row.finish()) return false;
    for (unsigned j = 0; j < b.block.count; ++j)
      if (!begin(row, "site") || !row.u64("site", b.block.sites[j]) || !row.finish()) return false;
    for (size_t j = 0; j < b.cuts; ++j)
      if (!begin(row, "cut") || !row.u64("mass", b.mass[j]) || !row.finish()) return false;
    if (b.first > proof.directed.vertices.size() || b.vertices > proof.directed.vertices.size() - b.first)
      return false;
    for (size_t j = 0; j < b.vertices; ++j) {
      const auto v = proof.directed.vertices[b.first + j];
      if (!begin(row, "vertex") || !row.u64("word", v.word)) return false;
      for (size_t j = 0; j < b.chunks(); ++j)
        if (!row.u64(dicut_mask::fields[j], v.membership.bits[j])) return false;
      if (!row.u64("potential", v.potential) || !row.finish()) return false;
    }
  }
  if (proof.shell.complete) {
    for (size_t i = 0; i < proof.shell_sites.size(); ++i)
      if (!emit(output,"topology_certify_shell_site",source,{{"ordinal",i},{"site",proof.shell_sites[i]}}))
        return false;
    for (size_t i = 0; i < proof.shell_groups.size(); ++i) {
      const auto& g = proof.shell_groups[i];
      if (!emit(output,"topology_certify_shell_group",source,
                {{"ordinal",i},{"left",g.left},{"right",g.right},{"third",g.third}})) return false;
    }
  }
  return true;
}

} // namespace matsen::larch3
