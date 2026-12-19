// Manual refit arguments, diagnostics and entry point for the research executable.
namespace {
bool parse(int argc, char** argv, options& q) noexcept {
  bool units{}, verification{}, memory{}, time{};
  for (int i = 2; i < argc; ++i) {
    const string_view k{argv[i]};
    bool* flag = k == "--cold" ? &q.cold : k == "--fast" ? &q.fast :
                 k == "--history" ? &q.history : k == "--deduplicate" ? &q.deduplicate :
                 k == "--projections" ? &q.projections : k == "--allow-single" ? &q.allow_single :
                 k == "--incremental" ? &q.incremental : k == "--contacts" ? &q.contacts :
                 k == "--selective" ? &q.selective : k == "--catalog" ? &q.catalog :
                 k == "--mixed" ? &q.mixed : k == "--complements" ? &q.complements :
                 k == "--directional" ? &q.directional : k == "--portable" ? &q.portable :
                 k == "--dual-shapes" ? &q.dual_shapes :
                 k == "--star-shapes" ? &q.star_shapes :
                 k == "--compact" ? &q.compact :
                 k == "--repeated" ? &q.repeated :
                 k == "--weighted" ? &q.weighted :
                 k == "--round-cuts" ? &q.round_cuts :
                 k == "--proof-only" ? &q.proof_only :
                 k == "--fresh-feedback" ? &q.fresh_feedback :
                 k == "--propose-only" ? &q.propose_only :
                 k == "--rescan" ? &q.rescan : nullptr;
    if (flag) {
      if (*flag) return false;
      *flag = true;
      continue;
    }
    if (++i == argc || !*argv[i]) return false;
    auto v = argv[i];
    if (k == "--resume" && !q.target)
      q.target = v;
    else if (k == "--out" && !q.out)
      q.out = v;
    else if (k == "--bank" && !q.bank)
      q.bank = v;
    else if (k == "--append" && !q.append)
      q.append = v;
    else if (k == "--donor" && !q.donor)
      q.donor = v;
    else if (k == "--donor-bank" && !q.other_bank)
      q.other_bank = v;
    else if (k == "--mode" && q.mode.empty())
      q.mode = v;
    else if (k == "--nominate" && q.nominate.empty())
      q.nominate = v;
    else {
      uint64_t n{};
      if (!ogi::parse_decimal_u64(v, n) || !n || n == UINT64_MAX) return false;
      if (k == "--work" && !units) {
        units = true;
        q.units = n;
      } else if (k == "--rounds" && !q.rounds)
        q.rounds = n;
      else if (k == "--sweeps" && !q.sweeps && (n == 1 || n == 2 || n == 4))
        q.sweeps = uint8_t(n);
      else if (k == "--rotate" && !q.rotations && n <= SIZE_MAX)
        q.rotations = n;
      else if (k == "--seed" && !q.seed)
        q.seed = n;
      else if (k == "--verify-work" && !verification) {
        verification = true;
        q.verification = n;
      } else if (k == "--seconds" && !time) {
        time = true;
        q.seconds = n;
      } else if (k == "--memory-mib" && !memory) {
        memory = true;
        q.mib = n;
      } else
        return false;
    }
  }
  if (q.allow_single && q.mode != "joint") return false;
  if (q.custom_menu() && (!q.rounds || q.rounds > UINT64_MAX - 2 ||
      q.sweeps || q.rotations || q.projections || q.donor ||
      (q.dual_shapes && (q.star_shapes || q.compact || q.repeated || q.weighted)))) return false;
  if (q.proof_only && (q.rotations || q.bank || q.append || q.donor)) return false;
  if ((q.round_cuts || q.fresh_feedback || q.propose_only) && !q.custom_menu()) return false;
  if (q.propose_only && (q.rounds != 1 || q.dual_shapes || q.history || q.round_cuts || q.fresh_feedback))
    return false;
  if (q.portable && (q.donor || q.directional == q.complements)) return false;
  if (q.sweeps) {
    if (!q.rounds || q.donor || q.rotations || q.projections) return false;
    if (q.nominate.empty()) q.nominate = "all";
    if (q.nominate != "all" && q.nominate != "first" && q.nominate != "direct") return false;
    q.incremental = true;
  } else if (!q.nominate.empty()) return false;
  if (q.rescan && (!q.sweeps || q.nominate == "all" || q.rounds > UINT64_MAX / 2)) return false;
  if ((q.append && q.bank) || ((q.append || q.catalog) && (q.donor || q.rotations))) return false;
  if ((q.mixed && (!q.projections || q.contacts)) || (q.complements && !q.mixed) ||
      (q.directional && !q.selective)) return false;
  if ((q.contacts && !q.projections) || (q.incremental && !q.rounds) ||
      (q.selective && q.rotations != 1)) return false;
  if (q.rotations) {
    if (!q.mode.empty() || q.donor || q.other_bank || q.projections) return false;
    q.mode = "rotate";
    return q.target && q.out;
  }
  if (q.seed || (q.projections && (q.donor || !q.rounds))) return false;
  if (q.mode.empty()) q.mode = q.donor ? "transfer" : "full";
  if (q.deduplicate && (!q.donor || q.mode == "joint")) return false;
  return q.target && q.out && (!q.other_bank || q.donor) &&
         (q.donor ? q.mode == "shapes" || q.mode == "transfer" || q.mode == "joint" : q.mode == "full");
}

bool report::write(const options& q, io::byte_sink sink) const noexcept {
  io::json_writer j{sink};
  j.object()
      .field("status", "verified")
      .field("mode", q.mode)
      .field("verified", true)
      .field("lower_available", true)
      .field("upper_available", upper_known)
      .field("globally_optimal", upper_known && verified == upper);
  if (version)
    j.field("proof_version", version);
  else
    j.field("joint_version", uint64_t{1});
  if (q.append)
    j.field("appended", appended).field("appended_cuts", appended_cuts)
        .field("shifted_keys", shifted).field("append_work", append_work);
  if (q.catalog) j.field("catalog_bytes", catalog_bytes);
  if (q.mode == "joint") {
    j.field("allow_single", q.allow_single);
    if (sole) j.field("sole_part", sole - 1);
  }
  if (upper_known)
    j.field("upper_bound", upper).field("gap", upper - verified);
  else
    j.key("upper_bound").null().key("gap").null();
  if (q.history)
    j.field("history_frames", history.frames).field("history_bytes", history.bytes)
        .field("history_work", history.work).field("history_sha256", history.sha256);
  if (q.history && rotation.rotated)
    j.field("parent_history_frames", parent_history.frames).field("parent_history_bytes", parent_history.bytes)
        .field("parent_history_work", parent_history.work).field("parent_history_sha256", parent_history.sha256);
  if (q.rotations)
    j.field("rotations", q.rotations).field("seed", q.seed)
        .field("disputed", rotation.disputed).field("screened", rotation.screened)
        .field("scored", rotation.scored).field("rotated", rotation.rotated)
        .field("changed", rotation.changed).field("peak_sites", rotation.peak_sites)
        .field("intrinsic_before", rotation.before).field("intrinsic_after", rotation.after)
        .field("acquisition_work", acquisition_work).field("opening_work", opening_work)
        .field("opening_check", opening_check);
  if (q.selective)
    j.field("selective", true).field("no_change", !rotation.rotated)
        .field("evaluated", rotation.evaluated).field("rejected_floor", rotation.rejected_floor)
        .field("rejected_loss", rotation.rejected_loss).field("lost_rows", rotation.lost_rows)
        .field("lost_cuts", rotation.lost_cuts).field("lost_n", rotation.lost_n)
        .field("lost_d", rotation.lost_d).field("split_ppm", rotation.split_ppm)
        .field("left", rotation.left).field("right", rotation.right)
        .field("unmapped_paid", transfer_unpaid).field("unmapped_paid_cuts", transfer_unpaid_cuts);
  if (q.star_shapes)
    j.field("star_shapes", true).field("five", proposals.five).field("six", proposals.six);
  if (q.proof_only) j.field("proof_only", true);
  if (q.custom_menu())
    j.field("compact", q.compact).field("repeated", q.repeated).field("weighted_menu", q.weighted)
        .field("fresh_feedback", q.fresh_feedback).field("propose_only", q.propose_only)
        .field("compact_groups", proposals.compact_groups).field("compact_added", proposals.compact_added)
        .field("dual_shapes", q.dual_shapes).field("dual_candidates", proposals.dual_candidates)
        .field("dual_guards", proposals.dual_guards).field("dual_scans", proposals.dual_scans)
        .field("shape_rounds", proposals.rounds).field("shape_work", proposals.shape_work)
        .field("shape_offered", proposals.shape_offered).field("shape_added", proposals.shape_added)
        .field("shape_paid", proposals.shape_paid).field("triples", proposals.triples)
        .field("weighted", proposals.weighted).field("four", proposals.four).field("near", proposals.near)
        .field("hint_vectors", proposals.hint_vectors).field("contrasts", proposals.contrasts)
        .field("shape_limited", proposals.limited).field("incidence_added", proposals.incidence_added)
        .field("cut_passes", cut_passes).field("cut_candidates", cut_candidates)
        .field("cut_added", cut_added).field("cut_refits", cut_refits);
  if (q.incremental)
    j.field("incremental", true).field("reuse_attempts", attempts).field("reused", reused)
        .field("reuse_fallbacks", fallback).field("reuse_work", reuse_work)
        .field("reuse_basics", reuse_basics).field("reuse_zero", reuse_zero)
        .field("reuse_slots", reuse_slots);
  if (q.sweeps)
    j.field("sweeps", uint64_t(q.sweeps)).field("nominate", q.nominate)
        .field("depth_calls", proposals.rounds).field("depth_batches", proposals.depth_batches)
        .field("depth_empty", proposals.depth_empty).field("depth_limited", proposals.limited)
        .field("depth_work", proposals.incidence_work).field("depth_groups", proposals.groups)
        .field("depth_parents", proposals.parents).field("depth_offered", proposals.incidence_offered)
        .field("depth_pool", proposals.depth_pool).field("depth_selected", proposals.incidence_added)
        .field("depth_nomination_work", proposals.depth_nomination_work);
  if (q.rescan)
    j.field("rescan", true).field("rescan_calls", rescans).field("rescan_rows", scanned)
        .field("rescan_added", supplemented).field("rescan_work", scan_work)
        .field("rescan_pricing_work", scan_pricing).field("rescan_pivots", scan_pivots)
        .field("rescan_reused", scan_reused);
  if (q.portable) {
    const auto write_panel = [&](const auto& p) noexcept {
      j.field("portable", true).field("portable_tested", p.portable_tested)
          .field("portable_offered", p.portable_offered).field("portable_width", p.portable_width)
          .field("portable_work", p.portable_work).field("portable_limited", p.portable_limited)
          .field("portable_violations", p.portable_violations).field("portable_paid", p.portable_paid);
    };
    if (q.directional) write_panel(rotation);
    else write_panel(proposals);
  }
  if (q.directional)
    j.field("directional", true)
        .field("directional_rows", rotation.directional_rows)
        .field("return_rows", rotation.return_rows)
        .field("return_pivots", rotation.return_pivots)
        .field("return_work", rotation.return_work)
        .field("return_n", rotation.return_n)
        .field("return_d", rotation.return_d)
        .field("return_hits", rotation.return_hits)
        .field("return_ties", rotation.return_ties)
        .field("return_paid", rotation.return_paid)
        .field("return_limited", rotation.return_limited)
        .field("rejected_return", rotation.rejected_return)
        .field("rescue_attempts", rotation.rescue_attempts)
        .field("rescue_hits", rotation.rescue_hits)
        .field("rescue_work", rotation.rescue_work)
        .field("rescue_n", rotation.rescue_n)
        .field("rescue_d", rotation.rescue_d)
        .field("rescue_limited", rotation.rescue_limited);
  if (q.mixed)
    j.field("mixed", true).field("complements", q.complements)
        .field("mixed_pair_slots", proposals.mixed_pair_slots)
        .field("mixed_triple_slots", proposals.mixed_triple_slots)
        .field("mixed_pool", proposals.mixed_pool)
        .field("mixed_vectors", proposals.mixed_vectors)
        .field("mixed_selected", proposals.mixed_selected)
        .field("mixed_work", proposals.mixed_work)
        .field("mixed_moves", proposals.mixed_moves)
        .field("mixed_repairs", proposals.mixed_repairs)
        .field("mixed_changed", proposals.mixed_changed)
        .field("mixed_cover_n", proposals.mixed_cover_n)
        .field("mixed_cover_d", proposals.mixed_cover_d);
  if (q.contacts || q.mixed)
    j.field("contacts", q.contacts).field("contact_edges", proposals.contact_edges)
        .field("contact_rare", proposals.contact_rare).field("contact_anchors", proposals.contact_anchors)
        .field("contact_wedges", proposals.contact_wedges).field("contact_facets", proposals.contact_facets)
        .field("contact_alternate", proposals.contact_alternate)
        .field("contact_consensus", proposals.contact_consensus)
        .field("contact_finalists", proposals.contact_finalists)
        .field("contact_emitted", proposals.contact_emitted).field("contact_work", proposals.contact_work);
  if (q.projections)
    j.field("hint_vectors", proposals.hint_vectors).field("hint_work", proposals.hint_work)
        .field("hint_scans", proposals.hint_scans).field("hint_offered", proposals.hint_offered)
        .field("hint_triples", proposals.hint_triples).field("hint_weighted", proposals.hint_weighted)
        .field("hint_pairs", proposals.hint_pairs).field("hint_novel", proposals.hint_novel)
        .field("hint_limited", proposals.hint_limited).field("hint_paid", proposals.hint_paid);
  return j.field("initial_packing_lower", initial)
      .field("fast", q.fast).field("full_scans", fit.full_scans)
      .field("partial_scans", fit.partial_scans).field("priced_rows", fit.priced_rows)
      .field("projections", q.projections).field("history", q.history)
      .field("deduplicate", q.deduplicate).field("duplicate_primitives", duplicate_primitives)
      .field("duplicate_cuts", duplicate_cuts).field("retained_aliases", retained_aliases)
      .field("dedup_work", dedup_work)
      .field("rounds", rounds)
      .field("final_rows", final_rows)
      .field("added", added_a)
      .field("other_added", added_b)
      .field("new_paid", payments)
      .field("generation_work", generated)
      .field("round_pivots", extra_pivots)
      .field("round_pricing_work", extra_pricing)
      .field("round_restarts", round_restarts).field("round_full_scans", round_full)
      .field("round_partial_scans", round_partial).field("round_priced_rows", round_priced)
      .field("lower_bound", verified)
      .field("prior", before)
      .field("donor_prior", donor_lower)
      .field("retained_prior", original)
      .field("saved_state", checkpoint)
      .field("target_rows", target_rows)
      .field("donor_rows", donor_rows)
      .field("shared_blocks", shared)
      .field("connectors", connectors)
      .field("dropped_bridges", dropped_bridges)
      .field("dropped_incidence", dropped_incidence)
      .field("dropped_cuts", dropped_cuts)
      .field("dropped_other", dropped_other)
      .field("rows", fit.rows)
      .field("columns", fit.columns)
      .field("cold", q.cold)
      .field("donor_warm", from_donor)
      .field("warm", fit.warm_rows)
      .field("basis", fit.basis_rows)
      .field("basis_used", fit.basis_used)
      .field("zero_basics", fit.zero_basics)
      .field("active", fit.active)
      .field("dormant", fit.dormant)
      .field("awakened", fit.awakened)
      .field("scans", fit.scans)
      .field("pivots", fit.pivots)
      .field("pricing_work", fit.work)
      .field("converged", fit.converged)
      .field("limited", fit.limited)
      .field("violations", fit.violations)
      .field("paid", paid)
      .field("other_paid", other_paid)
      .field("shared_sites", shared_sites)
      .field("numerator", numerator)
      .field("denominator", denominator)
      .field("packing_lower", lower)
      .field("work", used)
      .field("verify_work", verification)
      .field("peak_bytes", peak)
      .field("elapsed_ns", elapsed)
      .end()
      .finish_line();
}
} // namespace

int certificate_refit_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  constexpr char usage[] =
      "usage: larch3 refit --resume DIR --out NEW [--bank BANK1 | --append BANK1] [--catalog]\n"
      "                    [--cold] [--rounds N]\n"
      "                    [--sweeps 1|2|4 [--nominate all|first|direct [--rescan]]] [--portable]\n"
      "                    [--donor DIR [--donor-bank BANK1] [--mode shapes|transfer|joint] [--allow-single]]\n"
      "                    [--fast] [--incremental] [--history] [--deduplicate]\n"
      "                    [--projections [--contacts | --mixed [--complements]] | --dual-shapes | --star-shapes]\n"
      "                    [--proof-only] [--compact] [--repeated] [--weighted] [--round-cuts]\n"
      "                    [--propose-only | --fresh-feedback]\n"
      "                    [--rotate N [--seed S] [--selective [--directional]]]\n"
      "                    [--work N] [--verify-work N] [--seconds N] [--memory-mib N]\n"
      "Price the complete checkpoint or receipt. With a donor, transfer checked rows by default.\n"
      "Use --catalog to save BANK1. Use --append to check an expanded catalog against a single parent.\n"
      "Use --rounds N to feed common prices back to each local separator and refit.\n"
      "Use --sweeps with --rounds for incidence-only batches on one bank, implying --incremental.\n"
      "Keep all by default, or nominate the first 64 or 64 largest checked price deficits per batch.\n"
      "With first or direct, --rescan checks omitted rows once at the smaller fit and adds violations.\n"
      "Use --fast for partial pricing with full checks and --history for HISTORY.tsv.\n"
      "Use --incremental with --rounds to try carrying the numerical basis across additions.\n"
      "Use --deduplicate during transfer. --rotate N creates a new partition from one input.\n"
      "Use --rotate 1 --selective to keep the current partition if no swap qualifies.\n"
      "Add --directional to probe the value of rows returning to the original partition.\n"
      "Add --portable for larger supports from alternating block partitions (--directional or --complements).\n"
      "Use --projections with --rounds on one bank to explore saved site hints.\n"
      "Use --dual-shapes with --rounds on one bank for contrast and four-site searches, then two cut passes.\n"
      "Use --star-shapes with --rounds on one bank for triples and up to six conflicting splits.\n"
      "Use --proof-only to reconstruct the parent from its checked receipt, ignoring discovery.bin.\n"
      "Use --compact for short incidences, --repeated for triples and --weighted for weighted projections.\n"
      "Use --round-cuts for two cut passes and --fresh-feedback to discard hints after generation.\n"
      "Use --propose-only for one generation round without a subsequent refit.\n"
      "Add --contacts to explore rare pairs and complete them to triples.\n"
      "Use --mixed to keep pairs alongside contact triples and --complements to diversify over prices.\n"
      "Use --allow-single in joint mode to issue an ordinary proof if just one part pays.\n"
      "Use --cold to discard basis and payment hints. Replay joint output with verify --joint NEW.\n";
  const auto problem = [&](const char* msg) noexcept {
    if (diagnostics.write("larch3: ") && diagnostics.write(msg) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  if (argc == 3 && string_view{argv[2]} == "--help") return output.write(usage) && output.flush() ? 0 : 2;
  options q{};
  if (!parse(argc, argv, q)) return problem(usage);
  topology_bound_meter work{q.units}, verify{q.verification};
  const auto start = clock_ns();
  uint64_t bytes{}, duration{};
  if (!start || !checked_mul(q.mib, 1ULL << 20, bytes) || bytes > SIZE_MAX || bytes > UINT64_MAX / 2 ||
      !checked_mul(q.seconds, 1'000'000'000, duration) || !checked_add(start, duration, work.deadline_ns))
    return problem("invalid refit limits");
  verify.deadline_ns = work.deadline_ns;
  error err{};
  memory_budget memory{bytes};
  transaction tx{};
  refit_history log{memory};
  report r{};
  if (q.history) r.log = &log;
  if (!tx.start(q, err) || !price(q, tx, r, memory, work, err) || !work.take(0) ||
      !replay(q, tx, r, memory, verify, err))
    return problem(err.code == errc::none ? "refit or verification limit reached" : err.message);
  r.used = work.used;
  if (memory.peak() > r.peak) r.peak = memory.peak();
  const auto end = clock_ns();
  if (!end || end >= work.deadline_ns) return problem("refit deadline reached");
  r.elapsed = end - start;
  if (!output_file(
          tx.root, "/RESULT.json", [&](io::byte_sink sink) noexcept { return r.write(q, sink); }, err) ||
      !tx.publish(q.out, err))
    return problem(err.message);
  return r.write(q, output) ? 0 : problem("cannot write refit report");
}
