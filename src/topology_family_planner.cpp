#include "topology_family_commands.hpp"
#include "topology_family_plan.hpp"
#include "larch3_certificate_cli.hpp"
#include "topology_family_math.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands {
// Reuse only coordinates from a replayed certificate on the identical
// reference and named observations. The upper endpoint is recounted locally.
bool run::reprice(topology_bound_input input, uint64_t upper, const topology_bound_report& basis,
                  dual_report& evidence, buffer<uint64_t>& prices) noexcept {
  if (!work.take(input.sites) || !prices.resize(input.sites, err)) return false;
  topology_bound_meter copy{input.sites};
  copy.cancellation = work.cancellation;
  copy.deadline_ns = work.deadline_ns;
  topology_site_prices raw{prices.data(), prices.size(), 0, &copy};
  raw.allow_pairs = true;
  certificate_options q{};
  q.out = opts.certificate;
  q.prices = &raw;
  q.memory_mib = (memory.limit() - memory.current()) >> 20;
  const auto left = work.limit - work.used;
  const auto now = clock_ns();
  if (!q.memory_mib || left <= input.sites || !now || now >= work.deadline_ns ||
      work.deadline_ns - now < 1'000'000'000ULL)
    return fail(err, errc::resource_limit, 0, "insufficient resources for certificate replay");
  q.verify_work = left - input.sites;
  q.seconds = (work.deadline_ns - now) / 1'000'000'000ULL;
  certificate_result r{};
  const bool verified = verify_certificate(q, r, err);
  raw.extraction = nullptr;
  if (r.verify_work > q.verify_work || copy.used > input.sites)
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
  if (!raw.denominator || copy.used != input.sites || (v.proof_version != 5 && v.proof_version != 2))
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
  hierarchy_plan p{memory};
  dual_report evidence{memory};
  buffer<uint64_t> prices{memory, true};
  if (opts.certificate && !reprice(input, upper, basis, evidence, prices)) return false;
  if (!plan_hierarchy(input, upper, memory, work, p, err, &evidence.sites)) return false;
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
  if (!artifact("/hierarchy.tsv", [&](byte_sink sink) noexcept {
        for (size_t i = 0; i < p.regions.size(); ++i)
          if (!work.take(p.words) || !write_uint(sink, i) || !sink.write("\t") ||
              !write_mask(sink, p.masks.data() + i * p.words, p.words) || !sink.write("\n"))
            return false;
        return sink.flush();
      }))
    return false;
  return artifact("/RESULT.json", [&](byte_sink sink) noexcept {
    json_writer j{sink};
    j.object()
        .field("schema", "larch3.topology-plan.v1")
        .field("complete", true)
        .field("scope", "necessary_clades_of_global_minimizers")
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
    if (opts.certificate) write_dual(j, evidence);
    j.key("rounds").array();
    for (auto v : p.rounds)
      j.object()
          .field("base", v.base)
          .field("cover", v.cover)
          .field("active", v.active)
          .field("exact_components", v.exact_components)
          .field("packed_components", v.packed_components)
          .field("max_arity", v.max_arity)
          .field("added", v.added)
          .end();
    j.end().key("regions").array();
    for (auto v : p.regions) {
      j.object()
          .field("method", !v.site      ? "root"
                           : !v.round   ? "certificate"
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
  });
}
}  // namespace matsen::larch3::family_commands
