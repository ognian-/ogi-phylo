// Extra diagnostics for explicitly requested certification experiments.
// Included by the certificate serializer in the research build.
void describe_attribution(io::json_writer& json,
                          const topology_receipt_detail::attribution_report& a) noexcept {
  const auto fit = [&](const char* name, const topology_receipt_detail::attribution_fit& f) noexcept {
    json.key(name).object()
        .field("available", f.available).field("converged", f.converged)
        .field("limited", f.limited).field("restored", f.restored)
        .field("numerator", f.numerator).field("denominator", f.denominator)
        .field("lower", f.lower).field("pivots", f.pivots).field("work", f.work).field("paid", f.paid)
        .end();
  };
  json.key("attribution").object().field("complete", a.complete).field("work", a.work)
      .field("reactivated", a.reactivated)
      .field("unique", a.unique).field("shared", a.shared).field("paid", a.paid);
  fit("base", a.base);
  fit("all", a.all);
  constexpr const char* names[]{"network", "wedges", "exchange", "growth", "targeted", "transfer", "compose", "anchor"};
  static_assert(sizeof(names) / sizeof(*names) == size_t(topology_receipt_detail::attribution_generator::count));
  for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i) {
    if (!(a.families & (1ULL << i))) continue;
    const auto& g = a.family[i];
    json.key(names[i]).object().field("offered", g.offered)
        .field("unique", g.unique).field("shared", g.shared).field("violated", g.violated)
        .field("paid", g.paid).field("paid_shared", g.paid_shared);
    fit("without", g.without);
    json.end();
  }
  json.end();
}

void describe_activation(io::json_writer& json, const topology_receipt_detail::activation_audit& a) noexcept {
  using policy = topology_receipt_detail::activation_policy;
  if (a.mode == policy::off) return;
  const auto* name = a.mode == policy::none ? "none" : a.mode == policy::same ? "same" :
                     a.mode == policy::frozen ? "frozen" : a.mode == policy::refit ? "refit" : "integer";
  json.key("activation").object().field("mode", name)
      .field("triggered", a.triggered)
      .field("trigger_pass", a.trigger_pass)
      .field("trigger_work", a.trigger_work)
      .field("trigger_lower", a.trigger_lower)
      .field("trigger_rows", a.trigger_rows)
      .field("trigger_columns", a.trigger_columns)
      .field("intervention_work", a.intervention_work)
      .field("intervention_lower", a.intervention_lower)
      .field("intervention_complete", a.intervention_complete)
      .field("frozen", a.frozen)
      .field("observed", a.observed)
      .field("fingerprint", a.fingerprint)
      .field("dormant", a.dormant)
      .field("checked", a.checked)
      .field("rounded", a.rounded)
      .field("violated", a.violated)
      .field("checked_violated", a.checked_violated)
      .field("rounded_violated", a.rounded_violated)
      .field("top_k", a.top_k)
      .field("overlap", a.overlap)
      .field("direct_mean", a.direct_mean)
      .field("residual_mean", a.residual_mean)
      .field("spectral_share", a.spectral_share)
      .field("evaluated", a.evaluated)
      .field("limited", a.limited)
      .field("work", a.work)
      .field("activated", a.activated)
      .field("activated_mass", a.activated_mass)
      .field("direct_hits", a.direct_hits)
      .field("direct_mass", a.direct_mass)
      .field("residual_hits", a.residual_hits)
      .field("residual_mass", a.residual_mass).end();
}

void describe_profile(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  if (!m.profile_basis) return;
  const auto& p = m.profile;
  using topology_receipt_detail::prefix_policy;
  json.field("basis_reuse", m.paired_basis ? "paired" : m.reuse_growth ? "both" : m.reuse_basis ? "siblings" : "measure")
      .field("prefix", m.prefix == prefix_policy::large ? "large" :
                       m.prefix == prefix_policy::compact ? "compact" : "standard")
      .field("checkpoint_open", m.log_nodes && m.log_nodes + 1 >= 2 * m.log_leaves
                                   ? m.log_nodes + 1 - 2 * m.log_leaves : uint64_t{})
      .field("checkpoint_repeats", m.checkpoint_repeats)
      .field("checkpoint_savings", m.checkpoint_savings)
      .field("checkpoint_write_work", m.checkpoint_write_work)
      .field("repeated_leaves", m.repeated_leaves)
      .field("initial_splits", m.initial_splits)
      .field("initial_leaves", m.initial_leaves)
      .field("survivor_work", m.survivor_work)
      .field("paired_attempts", p.paired_attempts)
      .field("paired_completed", p.paired_completed)
      .field("paired_restored", p.paired_restored)
      .field("paired_equal", p.paired_equal)
      .field("paired_both_closed", p.paired_both_closed)
      .field("paired_parent_only", p.paired_parent_only)
      .field("paired_previous_only", p.paired_previous_only)
      .field("paired_shadow_work", p.paired_shadow_work)
      .field("paired_shadow_pivots", p.paired_shadow_pivots)
      .field("paired_parent_work", p.paired_parent_work)
      .field("paired_previous_work", p.paired_previous_work)
      .field("paired_parent_pivots", p.paired_parent_pivots)
      .field("paired_previous_pivots", p.paired_previous_pivots)
      .field("paired_exclusions", p.paired_exclusions)
      .field("closed_parent_work", p.closed_parent_work)
      .field("closed_previous_work", p.closed_previous_work)
      .field("closed_parent_pivots", p.closed_parent_pivots)
      .field("closed_previous_pivots", p.closed_previous_pivots)
      .field("closed_parent_cheaper", p.closed_parent_cheaper)
      .field("closed_work_ties", p.closed_work_ties)
      .field("sibling_snapshots", p.sibling_snapshots)
      .field("sibling_restores", p.sibling_restores)
      .field("sibling_fallbacks", p.sibling_fallbacks)
      .field("sibling_work", p.sibling_work)
      .field("growth_restores", p.growth_restores)
      .field("growth_fallbacks", p.growth_fallbacks)
      .field("growth_work", p.growth_work)
      .key("depth_profile").array();
  constexpr uint64_t depth[]{0, 1, 2, 3, 4, 8, 16, 32};
  static_assert(sizeof(depth) / sizeof(*depth) == topology_receipt_detail::branch_profile::depth_bins);
  for (size_t i = 0; i < p.depth_bins; ++i) {
    const auto& d = p.profile[i];
    json.object().field("depth", depth[i])
        .field("solves", d.solves)
        .field("pivots", d.pivots)
        .field("restored", d.restored)
        .field("cold", d.cold)
        .field("changes", d.changes)
        .field("replayed", d.replayed)
        .field("truncated", d.truncated)
        .end();
  }
  json.end();
}

void describe_repairs(io::json_writer& json, const topology_receipt_detail::repair_trace& trace,
                      bool admissions = false) noexcept {
  json.field("admitted", trace.admitted).field("selection_work", trace.selection_work)
      .field("mapping_work", trace.mapping_work)
      .field("active_sum", trace.active_sum).field("first_hit_sum", trace.first_sum)
      .field("events_recorded", trace.recorded)
      .key("rejections").array();
  for (size_t i = 0; i < trace.recorded; ++i) {
    const auto& e = trace.events[i];
    json.object().field("active", e.active).field("first_hit", e.first_hit)
        .field("violations", e.violations).field("work", e.work)
        .field("trial_work", e.trial_work).field("leaves", e.leaves)
        .field("replayed", e.replayed);
    if (admissions) json.field("admitted", e.admitted);
    json.end();
  }
  json.end();
}

void describe_splits(io::json_writer& json, const topology_receipt_detail::split_comparison& panel) noexcept {
  if (!panel.requested) return;
  json.key("comparison").object()
      .field("attempted", panel.attempted)
      .field("winner", panel.winner < panel.size() ? panel.name(panel.winner) : "none")
      .field("total_work", panel.total)
      .field("copy_work", panel.copy_work).field("scratch_limit", panel.scratch_limit)
      .field("branch_limit", panel.branch_limit).field("check_limit", panel.check_limit)
      .field("nodes_limit", panel.nodes_limit).field("pivot_limit", panel.pivot_limit)
      .key("arms").object();
  for (size_t i = 0; i < panel.attempted; ++i) {
    const auto& a = panel.arms[i];
    const auto& e = a.experiment;
    hash_text hash{};
    json.key(panel.name(i)).object()
        .field("started", a.started).field("limited", a.limited).field("timed_out", a.timed_out)
        .field("initial_rows", a.initial_rows).field("rows", a.rows)
        .field("work", a.work).field("check_work", a.check_work).field("pin_work", a.pin_work)
        .field("elapsed_ns", a.elapsed_ns).field("peak_bytes", a.peak).field("solves", a.solves)
        .field("tree_solves", a.solves - e.trials)
        .field("tree_nodes", a.solves - e.trials + e.retained_closed)
        .field("leaves", a.leaves).field("pivots", a.pivots)
        .field("root_trials", e.root_trials).field("root_overrides", e.root_overrides)
        .field("candidates", e.candidates).field("trials", e.trials)
        .field("trial_work", e.trial_work).field("trial_pivots", e.trial_pivots)
        .field("trial_closed", e.trial_closed).field("retained_closed", e.retained_closed)
        .field("changed_splits", e.changed_splits)
        .field("separated", a.separated).field("excluded", a.excluded)
        .field("repairs", a.repairs).field("violations", a.violations)
        .field("separation_work", a.separation_work).field("sampled", a.sampled)
        .field("survived", a.survived).field("candidate", a.candidate)
        .field("verified", a.verified).field("lower", a.lower).field("bytes", a.bytes);
    if (panel.repairs) {
      json.field("cumulative_trials", a.cumulative).field("trial_limit", a.trial_limit)
          .field("revalidate", a.revalidate).field("offered", a.offered)
          .field("reused_splits", a.reused_splits).field("reused_leaves", a.reused_leaves)
          .field("revalidated_leaves", a.revalidated).field("discarded_leaves", a.discarded)
          .field("replayed_leaf_work", a.replay_work).field("checkpoint_write_work", a.write_work)
          .field("proof_leaves", a.proof_leaves);
      describe_repairs(json, a.trace, panel.admissions);
    }
    if (e.root_column != UINT64_MAX)
      json.field("root_column", e.root_column).field("root_cut", e.root_cut);
    if (a.started) {
      format_hash(a.initial, hash);
      json.field("initial_sha256", hash);
    }
    if (a.sample_hashed) {
      format_hash(a.sample, hash);
      json.field("excluded_sha256", hash);
    }
    if (a.survivor_hashed) {
      format_hash(a.survivor, hash);
      json.field("survivor_sha256", hash);
    }
    if (a.verified) {
      format_hash(a.proof, hash);
      json.field("proof_sha256", hash);
    }
    json.end();
  }
  json.end().end();
}

void describe_fixed(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  if (m.fixed.requested) {
    const auto& f = m.fixed;
    hash_text hash{};
    json.key("fixed_bank").object()
        .field("mode", m.comparison.admissions ? "comparison" :
                         topology_receipt_detail::admission_name(m.selected_admission))
        .field("ready", f.ready).field("started", f.started)
        .field("target", f.target).field("rows", f.rows).field("columns", f.columns)
        .field("initial_rows", f.initial_rows)
        .field("discarded_prefix_bytes", f.discarded_prefix_bytes)
        .field("separated", f.separated).field("excluded", f.excluded)
        .field("separation_work", f.separation_work).field("pin_work", f.pin_work)
        .field("sampled", f.sampled);
    if (!m.comparison.requested) describe_repairs(json, f.repairs);
    if (f.ready) {
      format_hash(f.full, hash);
      json.field("full_sha256", hash);
    }
    if (f.started) {
      format_hash(f.initial, hash);
      json.field("initial_sha256", hash);
    }
    json.key("excluded_sha256").array();
    for (size_t i = 0; i < f.sampled; ++i) {
      format_hash(f.sample[i], hash);
      json.string(hash);
    }
    json.end().end();
  }
}

void describe_transfer(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  json.field("donor_status", m.donor_status)
      .field("donor_work", m.donor_work)
      .field("donor_supports", m.donor_supports)
      .field("donor_proposed", m.donor_proposed)
      .field("donor_violated", m.donor_violated)
      .field("donor_added", m.donor_added)
      .field("donor_batch", m.donor_batch)
      .field("donor_batches", m.donor_batches)
      .field("donor_refits", m.donor_refits)
      .field("donor_paid", m.donor_paid)
      .field("donor_refit_work", m.donor_refit_work)
      .field("donor_first_work", m.donor_first_work)
      .field("donor_first_lower", m.donor_first_lower)
      .field("donor_last_lower", m.donor_last_lower)
      .field("donor_cached", m.donor_cached);
}

void describe_restart(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  json.field("kept_live", m.kept_live)
      .field("root_attempted", m.root_attempted)
      .field("root_proved", m.root_proved)
      .field("root_target", m.root_target)
      .field("root_work", m.root_work)
      .field("root_pivots", m.root_pivots)
      .field("root_nodes", m.root_nodes)
      .field("root_pass", m.root_pass);
}

void describe_composition(io::json_writer& json, const topology_receipt_detail::campaign_report& m) noexcept {
  json.field("compose_work", m.composed.work)
      .field("compose_scanned", m.composed.scanned)
      .field("compose_refined", m.composed.refined)
      .field("compose_triples", m.composed.triples)
      .field("compose_sixes", m.composed.sixes)
      .field("compose_negative", m.composed.negative)
      .field("compose_offered", m.composed.offered)
      .field("compose_added", m.composed.added)
      .field("compose_limited", m.composed.limited)
      .field("anchor_work", m.anchor.work)
      .field("anchor_scanned", m.anchor.scanned)
      .field("anchor_refined", m.anchor.refined)
      .field("anchor_triples", m.anchor.triples)
      .field("anchor_sixes", m.anchor.sixes)
      .field("anchor_negative", m.anchor.negative)
      .field("anchor_offered", m.anchor.offered)
      .field("anchor_added", m.anchor.added)
      .field("anchor_limited", m.anchor.limited)
      .field("focus_work", m.focus_work)
      .field("focus_checked", m.focus_checked)
      .field("focus_probed", m.focus_probed)
      .field("focus_offered", m.focus_offered)
      .field("focus_added", m.focus_added)
      .field("panel_work", m.panel_work)
      .field("panel_added", m.panel_added);
}
