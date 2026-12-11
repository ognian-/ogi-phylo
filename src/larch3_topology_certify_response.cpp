#include "larch3_topology_certify_response.hpp"
#include "larch3_topology_certify_combined.hpp"

#include <ogi/io/stdio_row.hpp>

namespace matsen::larch3 {
bool write_topology_combined_header(ogi::io::stdio_row&, const topology_certify_combined&, size_t) noexcept;
bool write_topology_combined_rows(FILE*, const char*, const topology_certify_combined&, size_t) noexcept;

namespace {

const char* phase_name(topology_certify_phase phase) noexcept {
  switch (phase) {
    case topology_certify_phase::intake: return "intake";
    case topology_certify_phase::witness: return "witness";
    case topology_certify_phase::chart: return "chart";
    case topology_certify_phase::connectors: return "connectors";
    case topology_certify_phase::cheap: return "cheap";
    case topology_certify_phase::blocks: return "blocks";
    case topology_certify_phase::partition: return "partition";
    case topology_certify_phase::multiblock: return "multiblock";
    case topology_certify_phase::complete: return "complete";
    case topology_certify_phase::repartition: return "repartition";
    case topology_certify_phase::structure: return "structure";
    case topology_certify_phase::surplus: return "surplus";
    case topology_certify_phase::weighted: return "weighted";
    case topology_certify_phase::cutoff: return "cutoff";
    case topology_certify_phase::refinement: return "refinement";
  }
  return "invalid";
}

const char* stop_name(topology_bound_stop stop) noexcept {
  switch (stop) {
    case topology_bound_stop::none: return "none";
    case topology_bound_stop::work_limit: return "work_limit";
    case topology_bound_stop::memory_limit: return "memory_limit";
    case topology_bound_stop::deadline: return "deadline";
    case topology_bound_stop::cancelled: return "cancelled";
    case topology_bound_stop::optimum: return "optimum";
  }
  return "invalid";
}

const char* kind_name(topology_incumbent_kind kind) noexcept {
  switch (kind) {
    case topology_incumbent_kind::none: return "none";
    case topology_incumbent_kind::source: return "source";
    case topology_incumbent_kind::witness: return "witness";
    case topology_incumbent_kind::connector: return "connector";
    case topology_incumbent_kind::refinement: return "refinement";
  }
  return "invalid";
}

bool write_digest(FILE* file,const char* key,const ogi::sha256_digest& digest) noexcept {
  constexpr char digits[] = "0123456789abcdef";
  char text[65]{};
  static_assert(sizeof(digest.bytes) * 2 + 1 == sizeof(text));
  for (size_t i = 0; i < sizeof(digest.bytes); ++i) {
    text[2*i] = digits[digest.bytes[i] >> 4];
    text[2*i+1] = digits[digest.bytes[i] & 15];
  }
  return fprintf(file," %s=%s",key,text) >= 0;
}

struct field { const char* name; uint64_t value; };

template<size_t N>
bool finish_fields(ogi::io::stdio_row& row,const field (&values)[N]) noexcept {
  for (const auto& value : values)
    if (!row.u64(value.name,value.value)) return false;
  return row.finish();
}

bool begin_domain(ogi::io::stdio_row& row,FILE* output,const char* tag,const char* source,const char* domain) noexcept {
  return row.begin(tag,source) && fprintf(output," domain=%s",domain) >= 0;
}

bool write_connector(FILE* output,const char* source,const char* domain,
    const topology_connector_report& report,const buffer<uint64_t>& packing) noexcept {
  ogi::io::stdio_row row{output};
  const field values[]{
    {"available",report.available},{"genomes",report.genomes},{"components",report.components},
    {"forest_edges",report.forest_edges},{"isolates",report.isolates},{"packed",report.packed},
    {"lower",report.lower},{"components_complete",report.components_complete},
    {"packing_complete",report.packing_complete},{"packing_rows",packing.size()},
    {"steiner_vertices",report.steiner_vertices},{"steiner_floor",report.steiner_floor},
    {"steiner_complete",report.steiner_complete}
  };
  if (!begin_domain(row,output,"topology_certify_connector",source,domain) || !finish_fields(row,values)) return false;
  for (size_t i = 0; i < packing.size(); ++i) {
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"rank",packing[i]}};
    if (!begin_domain(item,output,"topology_certify_packing",source,domain) || !finish_fields(item,entry)) return false;
  }
  return true;
}

bool write_mixed(FILE* output,const char* source,const char* domain,
    const topology_mixed_report& report,const topology_mixed_certificate& certificate) noexcept {
  ogi::io::stdio_row row{output};
  const field values[]{
    {"available",report.available},{"lower",report.lower},{"initial_lower",report.initial_lower},
    {"conditional_lower",report.conditional_lower},{"residual_floor",report.residual_floor},
    {"block_floor",report.block_floor},{"cover_floor",report.cover_floor},{"partitions",report.partitions},
    {"conflicts",report.conflicts},{"cover_branches",report.cover_branches},{"force_tests",report.force_tests},
    {"conflicts_complete",report.conflicts_complete},{"cover_complete",report.cover_complete},
    {"target_excluded",report.target_excluded},{"completed",report.completed},
    {"block_rows",certificate.blocks.size()},{"split_rows",certificate.splits.size()},{"round_rows",certificate.rounds.size()},
    {"case_rows",certificate.cases.size()}
  };
  if (!begin_domain(row,output,"topology_certify_mixed",source,domain) || !finish_fields(row,values)) return false;
  for (size_t i = 0; i < certificate.blocks.size(); ++i) {
    const auto& block = certificate.blocks[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"count",block.block.count},{"site1",block.block.sites[0]},
      {"site2",block.block.sites[1]},{"site3",block.block.sites[2]},{"site4",block.block.sites[3]},
      {"distinct",block.distinct},{"floor",block.floor}};
    if (!begin_domain(item,output,"topology_certify_block",source,domain) || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < certificate.splits.size(); ++i) {
    const auto& split = certificate.splits[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"site",split.site},{"round",split.round},{"weight",split.weight},
      {"omission_floor",split.omission_floor},{"target",split.target}};
    if (!begin_domain(item,output,"topology_certify_split",source,domain) || !finish_fields(item,entry)) return false;
  }
  for (const auto& round : certificate.rounds) {
    ogi::io::stdio_row item{output};
    const field entry[]{{"round",round.round},{"required",round.required},{"residual_floor",round.residual_floor},
      {"block_floor",round.block_floor},{"cover_floor",round.cover_floor},{"conditional_floor",round.conditional_floor}};
    if (!begin_domain(item,output,"topology_certify_round",source,domain) || !finish_fields(item,entry)) return false;
  }
  for (const auto& branch : certificate.cases) {
    ogi::io::stdio_row item{output};
    const field entry[]{{"site",branch.site},{"required",branch.required},{"target",branch.target},
      {"omission_floor",branch.omission_floor},{"presence_floor",branch.presence_floor},{"lower",branch.lower}};
    if (!begin_domain(item,output,"topology_certify_case",source,domain) || !finish_fields(item,entry)) return false;
  }
  return true;
}

} // namespace

bool write_topology_certify_response(FILE* output,const char* source,const char* witness,
    const topology_certify_report& report,const topology_certify_certificate& certificate,
    bool accepted,const error& problem) noexcept {
  const auto& bracket = report.bracket;
  const bool lower_available = accepted && bracket.lower_available;
  const bool upper_available = accepted && bracket.upper_available;
  const bool gap_available = lower_available && upper_available;
  const bool optimal = gap_available && bracket.globally_optimal;
  if (gap_available && (bracket.lower_bound > bracket.upper_bound ||
      (optimal && bracket.lower_bound != bracket.upper_bound))) return false;
  const char* status = !accepted ? "invalid" : optimal ? "optimal" :
    lower_available || upper_available ? "bounded" : "unavailable";
  const auto* combined = accepted && certificate.combined && certificate.combined->enabled
                       ? certificate.combined : nullptr;
  const size_t words = size_t(bracket.leaves / 64 + 1);
  ogi::io::stdio_row row{output};
  if (!row.begin("topology_certify",source) ||
      fprintf(output," scope=all_topologies scoring=unit_free_internal_fixed_reference_ua"
        " proof_version=%u status=%s phase=%s stop=%s stage_stop=%s limited_phase=%s incumbent=%s",
        combined ? 2u : 1u,status,phase_name(report.phase),accepted ? stop_name(bracket.stop) : "invalid",stop_name(report.stage_stop),
        report.stage_stop == topology_bound_stop::none ? "none" : phase_name(report.limited_phase),
        kind_name(accepted ? report.incumbent : topology_incumbent_kind::none)) < 0 ||
      (witness && fprintf(output," witness=%s",witness) < 0)) return false;

  const bool identity_available = accepted && bracket.identity_available;
  const bool source_pin_available = accepted && report.attained.source_pin_available;
  const bool plan_available = accepted && report.plan_available;
  const bool witness_pin = accepted && report.witness_pin_available;
  const bool ua_available = upper_available && report.ua_available;
  const auto choice_rows = accepted ? certificate.choices.size() : 0;
  const auto pair_rows = accepted ? certificate.cheap.pairs.size() : 0;
  const auto group_rows = accepted ? certificate.cheap.groups.size() : 0;
  const auto site_rows = accepted ? certificate.complement_sites.size() : 0;
  const auto trial_rows = accepted ? certificate.trials.size() : 0;
  const auto stage_rows = accepted ? certificate.stages.size() : 0;
  const auto multiblock_rows = accepted ? certificate.multiblock.blocks.size() : 0;
  const auto multiblock_pair_rows = accepted ? certificate.multiblock.pairs.size() : 0;
  if (identity_available && (!write_digest(output,"observations_sha256",bracket.observations_sha256) ||
      !write_digest(output,"reference_sha256",bracket.reference_sha256))) return false;
  if (source_pin_available && !write_digest(output,"source_sha256",report.attained.source_sha256)) return false;
  if (plan_available && !write_digest(output,"plan_sha256",report.plan_sha256)) return false;
  if (witness_pin && !write_digest(output,"witness_sha256",report.witness_sha256)) return false;
  if (accepted && report.incumbent == topology_incumbent_kind::refinement &&
      (!row.u64("pre_refinement_target_available",report.pre_refinement_target_available) ||
       !row.u64("pre_refinement_target",report.pre_refinement_target))) return false;

  const field values[]{
    {"accepted",accepted},{"code",uint64_t(problem.code)},{"offset",problem.offset},
    {"identity_available",identity_available},{"source_pin_available",source_pin_available},
    {"plan_available",plan_available},{"plan_bytes",plan_available ? report.plan_bytes : 0},
    {"source_generation",report.source_generation},{"witness_pin_available",witness_pin},
    {"witness_generation",witness_pin ? report.witness_generation : 0},{"site_coordinate_base",1},{"leaf_rank_base",0},
    {"leaves",bracket.leaves},{"sites",bracket.sites},{"active_sites",bracket.active_sites},
    {"lower_available",lower_available},{"upper_available",upper_available},{"gap_available",gap_available},
    {"lower_bound",lower_available ? bracket.lower_bound : 0},{"upper_bound",upper_available ? bracket.upper_bound : 0},
    {"gap",gap_available ? bracket.upper_bound-bracket.lower_bound : 0},
    {"ua_available",ua_available},{"actual_ua",ua_available ? bracket.actual_ua : 0},
    {"globally_optimal",optimal},{"completed",accepted && report.completed},
    {"target_available",accepted && report.target_available},{"target",accepted && report.target_available ? report.target : 0},
    {"partition_trials",report.partition_trials},{"partition_lower",accepted ? report.partition_lower : 0},
    {"multiblock_rows",multiblock_rows},{"multiblock_pair_rows",multiblock_pair_rows},
    {"multiblock_lower",accepted ? report.multiblock.lower : 0},
    {"multiblock_connector_lower",accepted ? report.multiblock.connector_lower : 0},
    {"multiblock_split_lower",accepted ? report.multiblock.split_lower : 0},
    {"multiblock_complete",accepted && report.multiblock.complete},
    {"multiblock_trials",report.multiblock.trials},{"multiblock_elapsed_ns",report.multiblock.elapsed_ns},
    {"multiblock_witness",accepted ? uint64_t(report.multiblock.witness) : 0},
    {"multiblock_chart_attempts",report.multiblock.chart_attempts},
    {"multiblock_chart_exclusions",accepted ? report.multiblock.chart_exclusions : 0},
    {"chart_exact",accepted && report.attained.chart_exact},{"chart_work",report.attained.chart_work},
    {"source_total_available",accepted && report.attained.available},
    {"source_total",accepted && report.attained.available ? report.attained.total : 0},
    {"source_ua_available",accepted && report.attained.ua_available},
    {"source_actual_ua",accepted && report.attained.ua_available ? report.attained.actual_ua : 0},
    {"chart_peak_bytes",report.chart_peak_bytes},{"elapsed_ns",report.elapsed_ns},{"millis_limit",report.millis_limit},
    {"stage_work_stops",report.stage_work_stops},{"stage_memory_stops",report.stage_memory_stops},
    {"work",bracket.work},{"work_limit",bracket.work_limit},{"peak_bytes",bracket.peak_bytes},{"bytes_limit",bracket.bytes_limit},
    {"distinct_floor",lower_available ? bracket.distinct_floor : 0},{"pair_count",pair_rows},
    {"pair_tests",bracket.pair_tests},{"pairs_complete",accepted && bracket.pairs_complete},
    {"grouping_complete",accepted && bracket.grouping_complete},{"partition_count",bracket.partition_count},
    {"cover_floor",lower_available ? bracket.cover_floor : 0},
    {"conflicts_complete",accepted && bracket.conflicts_complete},{"cover_complete",accepted && bracket.cover_complete},
    {"conflict_pairs",bracket.conflict_pairs},{"conflict_tests",bracket.conflict_tests},{"conflict_edges",bracket.conflict_edges},
    {"cover_branches",bracket.cover_branches},{"cover_upper_available",accepted && bracket.cover_upper_available},
    {"compatible_weight_upper",accepted && bracket.cover_upper_available ? bracket.compatible_weight_upper : 0},
    {"choice_rows",choice_rows},{"pair_rows",pair_rows},{"group_rows",group_rows},
    {"complement_site_rows",site_rows},{"trial_rows",trial_rows},{"stage_rows",stage_rows}
  };
  if (combined && (!write_topology_combined_header(row,*combined,words) ||
      !row.u64("first_floor_ns",report.first_floor_ns) || !row.u64("intake_peak_bytes",report.intake_peak_bytes) ||
      fprintf(output," lower_phase=%s",phase_name(report.lower_phase)) < 0)) return false;
  if (!finish_fields(row,values)) return false;
  if (!accepted) return true;

  for (size_t i = 0; i < choice_rows; ++i) {
    const auto& choice = certificate.choices[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"parent",choice.parent},{"group",choice.group},{"edge",choice.edge}};
    if (!item.begin("topology_certify_choice",source) || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < pair_rows; ++i) {
    const auto& pair = certificate.cheap.pairs[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"first_site",pair.left},{"second_site",pair.right}};
    if (!item.begin("topology_certify_pair",source) || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < group_rows; ++i) {
    const auto& group = certificate.cheap.groups[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"representative_site",group.representative_site},{"weight",group.weight}};
    if (!item.begin("topology_certify_group",source) || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < site_rows; ++i) {
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"site",certificate.complement_sites[i]}};
    if (!begin_domain(item,output,"topology_certify_site",source,"complement") || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < trial_rows; ++i) {
    const auto& trial = certificate.trials[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"id",trial.id},{"complement_sites",trial.complement_sites},
      {"retained_lower",trial.retained_lower},{"complement_lower",trial.complement_lower},
      {"lower",trial.lower},{"work",trial.work},{"available",trial.available},{"complete",trial.complete}};
    if (!item.begin("topology_certify_trial",source) || !finish_fields(item,entry)) return false;
  }
  for (size_t i = 0; i < stage_rows; ++i) {
    const auto& stage = certificate.stages[i];
    ogi::io::stdio_row item{output};
    if (!item.begin("topology_certify_stage",source) ||
        fprintf(output," phase=%s stop=%s",phase_name(stage.phase),stop_name(stage.stop)) < 0) return false;
    if (combined && (!item.u64("elapsed_ns",stage.elapsed_ns) || !item.u64("peak_bytes",stage.peak_bytes) ||
                     !item.u64("lower_available",stage.lower_available) ||
                     !item.u64("lower",stage.lower_available ? stage.lower : 0))) return false;
    const field entry[]{{"ordinal",i},{"before",stage.before},{"limit",stage.limit},{"after",stage.after}};
    if (!finish_fields(item,entry)) return false;
  }
  if (!write_connector(output,source,"full",report.connector,certificate.packing) ||
      !write_connector(output,source,"retained",report.retained,certificate.retained_packing) ||
      !write_mixed(output,source,"full",report.mixed,certificate.mixed) ||
      !write_mixed(output,source,"complement",report.complement,certificate.complement)) return false;
  for (size_t i = 0; i < multiblock_rows; ++i) {
    const auto& block = certificate.multiblock.blocks[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"width",block.block.count},{"distinct",block.distinct},
      {"components",block.components},{"connectors",block.connectors},{"chart_gain",block.chart_gain},
      {"lower",block.lower}};
    if (!item.begin("topology_certify_count_block",source) || !finish_fields(item,entry)) return false;
    for (size_t j = 0; j < block.block.count; ++j) {
      ogi::io::stdio_row site{output};
      const field coordinate[]{{"block",i},{"ordinal",j},{"site",block.block.sites[j]}};
      if (!site.begin("topology_certify_count_site",source) || !finish_fields(site,coordinate)) return false;
    }
  }
  for (size_t i = 0; i < multiblock_pair_rows; ++i) {
    const auto& pair = certificate.multiblock.pairs[i];
    ogi::io::stdio_row item{output};
    const field entry[]{{"ordinal",i},{"left",pair.left},{"right",pair.right},
      {"left_first",pair.left_first},{"left_second",pair.left_second},
      {"right_first",pair.right_first},{"right_second",pair.right_second}};
    if (!item.begin("topology_certify_count_pair",source) || !finish_fields(item,entry)) return false;
  }
  if (combined && !write_topology_combined_rows(output,source,*combined,words)) return false;
  ogi::io::stdio_row end{output};
  return end.begin("topology_certify_end",source) && end.u64("work",bracket.work) && end.finish();
}

} // namespace matsen::larch3
