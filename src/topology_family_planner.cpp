#include "topology_family_commands.hpp"
#include "topology_family_plan.hpp"
#include "topology_family_branch.hpp"
#include "topology_family_target.hpp"
#include "topology_family_residual.hpp"
#include "larch3_certificate_cli.hpp"
#include "topology_family_math.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands {
// Reuse only coordinates from a replayed certificate on the identical
// reference and named observations. The upper endpoint is recounted locally.
bool run::reprice(topology_bound_input input, uint64_t upper, const topology_bound_report& basis,
                  dual_report& evidence, buffer<uint64_t>& prices, slack_rows* rows) noexcept {
  if (!work.take(input.sites) || !prices.resize(input.sites, err)) return false;
  uint64_t allowance{};
  if (!checked_add(input.sites, rows ? 1'000'000 : 0, allowance))
    return fail(err, errc::overflow, input.sites, "certificate copy allowance overflows");
  topology_bound_meter copy{allowance};
  copy.cancellation = work.cancellation;
  copy.deadline_ns = work.deadline_ns;
  topology_site_prices raw{prices.data(), prices.size(), 0, &copy};
  raw.allow_pairs = true;
  raw.rows = rows;
  certificate_options q{};
  q.out = opts.certificate;
  q.prices = &raw;
  q.memory_mib = (memory.limit() - memory.current()) >> 20;
  const auto left = work.limit - work.used;
  const auto now = clock_ns();
  const auto reserve = rows ? (rows->bytes_limit + (1ULL << 20) - 1) >> 20 : 0;
  if (q.memory_mib <= reserve || left <= allowance || !now || now >= work.deadline_ns ||
      work.deadline_ns - now < 1'000'000'000ULL)
    return fail(err, errc::resource_limit, 0, "insufficient resources for certificate replay");
  q.memory_mib -= reserve;
  q.verify_work = left - allowance;
  q.seconds = (work.deadline_ns - now) / 1'000'000'000ULL;
  certificate_result r{};
  const bool verified = verify_certificate(q, r, err);
  raw.extraction = nullptr;
  if (r.verify_work > q.verify_work || copy.used > allowance)
    return fail(err, errc::overflow, 0, "certificate work exceeded allowance");
  work.used += r.verify_work + copy.used;
  receipt_peak = memory.current() + r.peak_bytes;
  if (!verified || !work.take(0)) return false;
  hash_text ref{}, obs{};
  format_hash(basis.reference_sha256, ref);
  format_hash(basis.observations_sha256, obs);
  const auto& v = r.verified;
  if (v.status != topology_receipt_status::verified || !v.lower_available || v.lower_bound > upper ||
      string_view{obs} != string_view{r.observations_sha256} ||
      string_view{ref} != string_view{r.reference_sha256})
    return fail(err, errc::invalid_graph, 0,
                "certificate does not match the witness observations and reference");
  if (!raw.denominator || copy.used < input.sites || (rows && !rows->ready) ||
      (v.proof_version != 5 && v.proof_version != 2))
    return fail(err, errc::unsupported, v.proof_version, "certificate has no reusable verified prices");
  certificate_lower = v.lower_bound;
  for (size_t i = 0; i < 65; ++i) proof_pin[i] = r.proof_sha256[i];
  return dual(input, upper, raw, memory, work, evidence, err);
}

void run::write_dual(json_writer& j, const dual_report& evidence) noexcept {
  j.key("certificate")
      .object()
      .field("proof_sha256", proof_pin)
      .field("lower", certificate_lower)
      .field("numerator", evidence.numerator)
      .field("denominator", evidence.denominator)
      .field("binary", evidence.binary)
      .field("ties_at_upper", evidence.tied)
      .field("forced", evidence.clades.size())
      .key("exclusions")
      .array();
  for (auto row : evidence.clades)
    j.object()
        .field("site", row.site)
        .field("weight", row.weight)
        .field("residual", row.residual)
        .field("omission_floor", row.omission)
        .end();
  j.end().end();
}

bool run::write_repacking(json_writer& j, const hierarchy_plan& plan) noexcept {
  j.key("repacking").array();
  for (auto v : plan.proofs) {
    if (!work.take(v.count + 1)) return false;
    j.object()
        .field("site", v.site)
        .field("round", v.round)
        .field("numerator", v.numerator)
        .field("denominator", v.denominator)
        .field("pivots", v.pivots)
        .key("terms").array();
    for (size_t i = 0; i < v.count; ++i) {
      const auto term = plan.terms[v.begin + i];
      j.array().number(term.row).number(term.mass).end();
    }
    j.end().end();
  }
  j.end();
  return true;
}

bool run::hierarchy() noexcept {
  buffer<uint64_t> tips{memory, true};
  buffer<topology_bound_column> columns{memory, true};
  buffer<topology_bound_deviation> entries{memory, true};
  uint64_t upper{}, deviations{};
  topology_bound_report basis{};
  if (!topology_intake::collect_leaves(source, true, tips, work, err) ||
      !topology_intake::check_routes(source, memory, work, &upper, nullptr, err) ||
      !topology_intake::census(source, tips, columns, deviations, memory, work, basis, err) ||
      !topology_intake::gather_columns(source, tips, columns, deviations, memory, entries, work, err))
    return false;
  hash_text obs{}, ref{};
  format_hash(basis.observations_sha256, obs);
  format_hash(basis.reference_sha256, ref);
  const topology_bound_input input{columns.data(), columns.size(), tips.size()};
  if (opts.direct && (input.leaves < 2 || input.leaves > 127))
    return fail(err, errc::unsupported, input.leaves, "direct frontier needs 2 to 127 named tips");
  buffer<uint8_t> saved_plan{memory, true}, saved_joint{memory, true};
  string_view original{}, trace{};
  if (opts.reuse) {
    if (!premise("/RESULT.json", saved_plan, original) || !premise("/joint.tsv", saved_joint, trace))
      return false;
    if (original.empty() || trace.empty())
      return fail(err, errc::invalid_graph, 0, "empty joint proof input");
  }
  hierarchy_plan p{memory};
  dual_report evidence{memory};
  buffer<uint64_t> prices{memory, true};
  slack_rows rows{memory, 1ULL << 20};
  const plan_prices price{evidence, rows, prices, opts.repack, opts.target, original};
  if (opts.certificate &&
      !reprice(input, upper, basis, evidence, prices, opts.slack || opts.probes ? &rows : nullptr))
    return false;
  // Keep the witness and verified seed prices unchanged. Only the
  // conditional planner assumes that a strictly cheaper tree exists.
  // An unsuccessful plan never certifies infeasibility.
  if (opts.if_better && certificate_lower >= upper)
    return fail(err, errc::unsupported, upper, "the certificate already proves optimality");
  const auto ceiling = opts.if_better ? upper - 1 : upper;
  if (!plan_hierarchy(input, ceiling, memory, work, p, err, &evidence.sites, opts.slack ? &price : nullptr))
    return false;
  if (!p.regions.size()) return fail(err, errc::invalid_graph, 0, "empty inclusion hierarchy");
  family_math math{memory, work, opts.max_limbs, 0, err};
  natural total{};
  buffer<char> digits{memory, true};
  if (!math.one(total)) return false;
  for (auto v : p.regions)
    for (size_t j = 2; j < v.arity; ++j) {
      natural factor{};
      if (!math.literal(2 * j - 1, factor) || !math.mul(total, factor, total)) return false;
    }
  if (!math.decimal(total, digits)) return false;
  // The legacy single-hypothesis comparison is independent of the
  // fixed-point proof. Frontier consumers need only the latter.
  if (opts.target && !opts.frontier && !artifact("/target.tsv", [&](byte_sink sink) noexcept {
        return target(input, ceiling, p, price, memory, work, sink, err) && sink.flush();
      })) return false;
  buffer<uint64_t> fixed{memory, true}, banned{memory, true};
  buffer<char> residual{memory, true};
  joint_state state{memory};
  if (opts.joint && !artifact("/joint.tsv", [&](byte_sink sink) noexcept {
        return joint(input, ceiling, p, price, memory, work, sink, err,
                     opts.residual ? &fixed : nullptr, opts.residual ? &banned : nullptr,
                     (opts.pairs || opts.extend) ? &state : nullptr, trace) && sink.flush();
      })) return false;
  buffer<uint64_t> need{memory, true}, avoid{memory, true};
  symbolic_result tree{memory};
  natural left{};
  if (opts.residual) {
    buffer<uint8_t> status{memory, true};
    if (!work.take(input.sites) || !status.resize(input.sites, err) ||
        !work.take(p.masks.size()) || !need.reserve(p.masks.size(), err)) return false;
    for (size_t j = 0; j < p.masks.size() - p.words; ++j)
      if (!need.push(p.masks[j], err)) return false;
    const auto flag = [&](const buffer<uint64_t>& sites, uint8_t mark) noexcept {
      for (const auto site : sites) {
        if (!work.take()) return false;
        if (!site || site > input.sites || status[site - 1])
          return fail(err, errc::invalid_graph, site, "invalid binary decision");
        status[site - 1] = mark;
      }
      return true;
    };
    if (!flag(fixed, 1) || !flag(banned, 2)) return false;
    if (!plan_file("/binary.tsv", [&](byte_sink sink) noexcept {
          for (size_t i = 0; i < input.sites; ++i) {
            if (!work.take()) return false;
            if (!status[i]) continue;
            const auto& c = input.columns[i];
            auto& dst = status[i] == 1 ? need : avoid;
            const auto start = dst.size();
            if (!work.take(c.size) || !work.take(p.words)) return false;
            for (size_t w = 0; w < p.words; ++w)
              if (!dst.push(0, err)) return false;
            for (size_t j = 0; j < c.size; ++j) {
              const auto d = c.deviations[j];
              if (d.mask != c.deviations[0].mask || d.leaf >= tips.size())
                return fail(err, errc::invalid_graph, i, "expected binary partition");
              dst[start + d.leaf / 64] |= uint64_t{1} << (d.leaf % 64);
            }
            if (!sink.write(status[i] == 1 ? "required\t" : "forbidden\t") ||
                !write_uint(sink, i + 1) || !sink.write("\t") ||
                !write_mask(sink, dst.data() + start, p.words) || !sink.write("\n")) return false;
          }
          return sink.flush();
        })) return false;
    const symbolic_masks required{need.data(), need.size() / p.words};
    if (!symbolic(tips.size(), &required, 1, {}, math, memory, work, tree, err) ||
        !residual_count(tree, {avoid.data(), banned.size()}, math, memory, work, left, err) ||
        !math.decimal(left, residual)) return false;
  }
  if (opts.probes && !artifact("/branches.tsv", [&](byte_sink sink) noexcept {
        return branch(input, upper, certificate_lower, evidence, prices, opts.probes, math, memory, work,
                      sink, err, &rows) && sink.flush();
      }))
    return false;
  if (!plan_file("/hierarchy.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < p.regions.size(); ++i)
          if (!work.take(p.words) || !write_uint(sink, i) || !sink.write("\t") ||
              !write_mask(sink, p.masks.data() + i * p.words, p.words) || !sink.write("\n"))
            return false;
        return sink.flush();
      }))
    return false;
  if (!plan_file("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.topology-plan.v1")
        .field("complete", true)
        .field("scope", opts.if_better ? "necessary_clades_if_strict_improvement_exists"
                                       : "necessary_clades_of_global_minimizers")
        .field("source_sha256", pin)
        .field("observations_sha256", obs)
        .field("reference_sha256", ref)
        .field("upper", upper)
        .field("leaves", tips.size())
        .field("sites", columns.size())
        .field("patterns", p.patterns)
        .field("binary", p.binary)
        .field("constant", p.constant)
        .field("forced_clades", p.regions.size() - 1)
        .field("max_arity", p.max_arity)
        .field("max_local", p.max_local)
        .field("max_boundary", p.max_boundary)
        .field("remaining_refinements", string_view{digits.data(), digits.size()});
    if (opts.if_better) j.field("conditional_upper", ceiling);
    if (opts.certificate) write_dual(j, evidence);
    if (opts.slack) j.field("slack_rows", rows.rows.size());
    if (opts.repack && !write_repacking(j, p)) return false;
    if (opts.target) j.field("target", true);
    if (opts.joint) j.field("joint", true);
    if (opts.residual) j.field("residual_refinements", string_view{residual.data(), residual.size()});
    if (opts.probes) j.field("probes", opts.probes);
    j.key("rounds").array();
    for (auto v : p.rounds) {
      j.object()
          .field("base", v.base)
          .field("cover", v.cover)
          .field("active", v.active)
          .field("exact_components", v.exact_components)
          .field("packed_components", v.packed_components)
          .field("max_arity", v.max_arity)
          .field("added", v.added);
      if (opts.slack) j.field("credit", v.credit).field("priced", v.priced);
      if (opts.repack) j.field("repacked", v.repacked).field("attempted", v.attempted);
      j.end();
    }
    j.end().key("regions").array();
    for (auto v : p.regions) {
      j.object()
          .field("method", !v.site      ? "root"
                           : !v.round   ? "certificate"
                           : v.repacked ? "repack"
                           : v.slack    ? "slack"
                           : v.omission ? "omission"
                                        : "exchange")
          .field("tips", v.tips)
          .field("arity", v.arity)
          .field("local", v.local)
          .field("boundary", v.boundary)
          .field("round", v.round)
          .field("site", v.site)
          .field("weight", v.weight);
      if (v.omission)
        j.field("omission_floor", v.omission);
      else if (v.site && v.round)
        j.field("loss", v.loss)
            .field("inside_anchor", v.inside_anchor)
            .field("outside_anchor", v.outside_anchor);
      j.end();
    }
    j.end();
    return ranks(j, tips) && j.end().finish_line();
  }, original)) return false;
  if (!opts.frontier) return true;
  const symbolic_masks forbidden{avoid.data(), banned.size()};
  if (opts.plan)
    return frontier(input, ceiling, p, price, state, tree, {need.data(), need.size() / p.words},
                    forbidden, left, math);

  // Unlike the historical direct joint mode, include all verified bans
  // and use the exact same hierarchy as the symbolic counter.
  buffer<forced_clade> required{memory};
  for (size_t i = 0; i + 1 < p.regions.size(); ++i) {
    const auto& region = p.regions[i];
    auto omission = region.omission;
    if (!region.round)
      for (const auto& v : evidence.clades) {
        if (!work.take()) return false;
        if (v.site == region.site) omission = v.omission;
      }
    const auto* key = p.masks.data() + i * p.words;
    if (!work.take() || !required.push({key[0], region.site, region.weight, omission, region.round,
                                        p.words == 2 ? key[1] : 0}, err)) return false;
  }
  // The table is sorted by site. The chart uses discovery order for the
  // additional clades, matching the original direct --joint command.
  for (const auto site : fixed) {
    const auto& c = input.columns[site - 1];
    if (!work.take(c.size)) return false;
    __uint128_t key{};
    for (size_t i = 0; i < c.size; ++i) key |= __uint128_t{1} << c.deviations[i].leaf;
    if (!required.push({uint64_t(key), site, 0, 0, 0, uint64_t(key >> 64)}, err)) return false;
  }
  return direct_optimal(input, upper, tips, basis, required, evidence, p, fixed.size(), forbidden);
}
}  // namespace matsen::larch3::family_commands
