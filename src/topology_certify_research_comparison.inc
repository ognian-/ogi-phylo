  // The verifier receives only immutable graphs and serialized bytes. It
  // reconstructs the premises of the issued proof without the discovery
  // checkpoint. The winning bytes are additionally replayed by the CLI.
  bool check_split(const claim& old, const branch_report& branch, const branch_fixed_audit& audit,
                   split_observation& arm, memory_budget& scratch, topology_bound_meter& check,
                   error& reason) noexcept {
    const auto& run = *job.automatic;
    const auto hash = [&](const void* ptr, size_t n, ogi::sha256_digest& dst) noexcept {
      return !n || (check.take(n) && ogi::sha256({static_cast<const uint8_t*>(ptr), n}, dst));
    };
    if (!hash(audit.sample, audit.sampled * sizeof(*audit.sample), arm.sample)) return false;
    arm.sample_hashed = audit.sampled != 0;
    if (arm.survived) {
      if (branch.survivor.empty() ||
          !hash(branch.survivor.data(), branch.survivor.size() * sizeof(uint32_t), arm.survivor))
        return false;
      arm.survivor_hashed = true;
    }
    if (!branch.proved) return true;
    arm.bytes = branch.candidate.size();
    if (!hash(branch.candidate.data(), arm.bytes, arm.proof)) return false;
    topology_receipt_verification verified{};
    if (!run.source || !arm.bytes ||
        !verify_topology_receipt(*run.source, run.witness, {branch.candidate.data(), arm.bytes}, "S",
                                 nullptr, scratch, check, verified, reason)) return false;
    arm.verified = verified.status == topology_receipt_status::verified && verified.lower_available &&
        verified.lower_bound == branch.lower && verified.lower_bound == old.lower + 1 &&
        (!old.have_upper || (verified.upper_available && verified.upper_bound <= old.upper));
    return arm.verified;
  }

  bool compare_splits(const frame& proof, const claim& old, const hybrid_bank& bank,
                      const hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    auto& details = run.details;
    auto& panel = details.comparison;
    const auto& options = run.options;
    panel.admissions = options.compare_admission;
    panel.repairs = options.compare_repairs || panel.admissions;
    const bool slim = options.branch_bank == branch_bank_policy::compact;
    const auto room = work.limit - work.used;
    // Equal, nontransferable leases. Spare budget from an inexpensive
    // first policy cannot influence the later policies' trial decisions.
    // At most one extra copy per checked byte when retaining an improved
    // winner. Its cost cannot consume any later arm's lease.
    const auto share = (room - room / 4) / panel.size();
    panel.scratch_limit = (memory.limit() - memory.current()) / 2;
    panel.check_limit = share / 4;
    panel.branch_limit = share - panel.check_limit;
    if (options.split_work && options.split_work < panel.branch_limit)
      panel.branch_limit = options.split_work;
    panel.nodes_limit = (room >= 8'000'000'000ULL ? 1023 : 127) * options.branch_scale;
    panel.pivot_limit = (room >= 8'000'000'000ULL ? 65536 : 8192) * options.branch_scale;
    const auto begin = clock_ns();
    if (!begin || (work.deadline_ns && begin >= work.deadline_ns)) return work.take(0);
    const auto slice = work.deadline_ns ? (work.deadline_ns - begin) / (panel.size() + 1) : 0;
    if (!panel.branch_limit || !panel.check_limit || (work.deadline_ns && slice < 8)) {
      run.branch.limited = true;
      return true;
    }
    const auto start = work.used;
    const auto common = details.fixed;
    for (size_t i = 0; i < panel.size(); ++i) {
      if (!work.take(0)) return false;
      const auto began = clock_ns(), before = work.used;
      if (!began || (work.deadline_ns && (began >= work.deadline_ns ||
                                        slice > work.deadline_ns - began))) break;
      auto& arm = panel.arms[i];
      ++panel.attempted;
      // No previous LP, prefix, inverse cache or compact membership map
      // crosses this boundary. The root advice and row bank are read-only.
      // One half of the remaining memory can retain the current winner.
      // The other half is a fresh, identical scratch ceiling for each
      // solver and verifier, including memory-sensitive trial decisions.
      memory_budget scratch{panel.scratch_limit};
      branch_report branch{scratch};
      branch.nodes_limit = panel.nodes_limit;
      branch.pivot_limit = panel.pivot_limit;
      branch.work_limit = panel.branch_limit;
      branch.deadline_ns = slice ? began + slice - slice / 8 : 0;
      branch.seed = broad ? &carry : nullptr;
      branch.strong = panel.admissions || i != 0;
      if (panel.admissions) {
        // Hold the trial and replay policy constant across admission rules.
        branch.admission = panel.modes[i];
        arm.cumulative = arm.revalidate = branch.revalidate = true;
        arm.trial_limit = branch.trial_limit = panel.branch_limit / 3;
      } else if (panel.repairs) {
        // Ordinary control followed by a 2 x 2 comparison on the same
        // compact bank. Prior receipts supply no reusable exclusions.
        arm.cumulative = i == 2 || i == 4;
        arm.revalidate = branch.revalidate = i == 3 || i == 4;
        if (arm.cumulative) arm.trial_limit = branch.trial_limit = panel.branch_limit / 3;
      } else {
        branch.root_only = i == 1 || i == 2;
        branch.resolve_children = i == 1 || i == 3;
      }
      branch.compact = slim;
      auto audit = common;
      branch_bank_report subset{};
      if (slim) subset.fixed = &audit;
      else {
        audit.started = true;
        audit.initial = common.full;
        audit.initial_rows = common.rows;
      }
      const bool ok = slim
          ? compact_branch_hybrid(proof, old, rows, bank, weights.rows.size(), opt, old.lower,
                                  input.sites <= 32 && bank.rows.size() <= 2048 ? bank.rows.size() : 128,
                                  scratch, work, branch, subset, err)
          : branch_hybrid(proof, old, rows, bank, old.lower, scratch, work, branch, err);
      if (!ok) {
        if (memory.charge(scratch.peak(), err)) memory.uncharge(scratch.peak());
        return false;
      }
      arm.work = work.used - before;
      arm.initial_rows = audit.initial_rows;
      arm.initial = audit.initial;
      arm.started = audit.started;
      if (i && arm.started && panel.arms[0].started &&
          (arm.initial_rows != panel.arms[0].initial_rows ||
           __builtin_memcmp(arm.initial.bytes, panel.arms[0].initial.bytes, sizeof(arm.initial.bytes))))
        return fail(err, errc::invalid_graph, i, "fixed search changed the initial branch matrix");
      arm.rows = slim ? subset.rows : common.rows;
      arm.repairs = subset.repairs;
      arm.violations = subset.violated;
      arm.separated = audit.separated;
      arm.excluded = audit.excluded;
      arm.sampled = audit.sampled;
      arm.trace = audit.repairs;
      arm.proof_leaves = branch.proof_leaves;
      arm.reused_splits = branch.reused_splits;
      arm.reused_leaves = branch.reused_leaves;
      arm.revalidated = branch.revalidated_leaves;
      arm.discarded = branch.discarded_leaves;
      arm.replay_work = branch.replayed_leaf_work;
      arm.write_work = branch.checkpoint_write_work;
      arm.offered = subset.repair_leaves;
      arm.separation_work = audit.separation_work;
      arm.pin_work = audit.pin_work - common.pin_work;
      arm.experiment = branch.experiments;
      arm.solves = branch.nodes;
      arm.pivots = branch.pivots;
      arm.leaves = branch.leaves;
      arm.survived = branch.survived;
      arm.candidate = branch.proved;
      arm.limited = branch.limited;
      arm.timed_out = branch.timed_out;
      topology_bound_meter check{panel.check_limit};
      check.deadline_ns = slice ? began + slice : 0;
      check.cancellation = work.cancellation;
      error reason{};
      const auto checked = check_split(old, branch, audit, arm, scratch, check, reason);
      arm.peak = scratch.peak();
      if (!memory.charge(arm.peak, err)) return false;
      memory.uncharge(arm.peak);
      arm.check_work = check.used;
      work.used += check.used;
      panel.total = work.used - start;
      if (!work.take(0)) return false;
      if (!checked) {
        if (check.stop == topology_bound_stop::none && reason.code != errc::resource_limit)
          return fail(err, errc::invalid_graph, i, "split comparison produced an invalid certificate");
        arm.limited = true;
        arm.timed_out |= check.stop == topology_bound_stop::deadline;
      }
      arm.lower = arm.verified ? branch.lower : old.lower;
      const auto ended = clock_ns();
      if (ended >= began) arm.elapsed_ns = ended - began;
      const bool wins = arm.verified && (panel.winner == panel.count ||
          arm.work + arm.check_work < panel.arms[panel.winner].work + panel.arms[panel.winner].check_work);
      // Conventional discovery details describe the winning search, or
      // ordinary search if no fresh receipt verified. The panel charges all.
      if (!i || wins) {
        if (wins) {
          panel.winner = i;
          if (!work.take(arm.bytes)) return false;
          panel.copy_work += arm.bytes;
          panel.total = work.used - start;
          run.saved = buffer<uint8_t>{memory, true};
          if (!memory.charge(scratch.current(), err)) return false;
          const bool allocated = run.saved.resize(arm.bytes, err);
          memory.uncharge(scratch.current());
          if (!allocated) return false;
          __builtin_memcpy(run.saved.data(), branch.candidate.data(), arm.bytes);
          memory.note_copy(arm.bytes);
          job.best_lower = run.saved_lower = branch.lower;
        }
        details.fixed = audit;
        details.experiments = arm.experiment;
        details.compact_branch = slim;
        details.branch_pivots = arm.pivots;
        details.branch_rows = arm.rows;
        details.branch_repairs = arm.repairs;
        details.branch_violations = arm.violations;
        details.branch_neighbors = subset.neighbors;
        details.branch_dependencies = subset.dependencies;
        details.revalidated_leaves = arm.revalidated;
        details.discarded_leaves = arm.discarded;
        details.replayed_leaf_work = arm.replay_work;
        details.checkpoint_write_work = arm.write_work;
        details.duplicate_leaves = subset.duplicate_leaves;
        details.duplicate_work = subset.duplicate_work;
        details.repair_leaves = arm.offered;
        details.leaf_checks = branch.leaf_checks;
        details.leaf_check_work = branch.leaf_check_work;
        details.distinct_leaves = slim ? subset.distinct_leaves : branch.leaves;
        run.branch_work = arm.work;
        run.branch_ns = arm.elapsed_ns;
        run.survivors = arm.survived;
        run.seeded = branch.seeded;
        run.branch_timeout = arm.timed_out;
        branch.proved = arm.verified;
        branch.limited = arm.limited;
        // Only scalar observations survive the private allocator.
        branch.candidate = buffer<uint8_t>{memory, true};
        branch.survivor = buffer<uint32_t>{memory, true};
        branch.checkpoint = buffer<uint8_t>{memory, true};
        run.branch = static_cast<branch_report&&>(branch);
      }
    }
    return true;
  }

  // Compare split policies against the very same checkpoint. Rebuilding
  // the root basis supplies numerical advice only. Neither its objective,
  // the checkpoint's prefix nor a subsequent pricing round can certify a
  // gain here. A compact search may restore rows of this immutable matrix.
  bool fixed_search(const frame& proof, const claim& old, hybrid_bank& bank,
                    hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    auto& details = run.details;
    auto& audit = details.fixed;
    if (!run.restored)
      return fail(err, errc::malformed, 0, "fixed search needs a valid discovery checkpoint");
    audit.target = old.lower;
    audit.rows = bank.rows.size();
    audit.columns = bank.columns;
    audit.discarded_prefix_bytes = prior_branch.size();
    prior_branch.clear();
    const auto start = work.used;
    if (!bank_pin(bank, audit.full, work, err)) return false;
    audit.pin_work = work.used - start;
    run.compact = broad;
    const auto began = work.used;
    if ((compact() && !prepare_active()) || !fit_once(bank, opt)) return false;
    details.restore_fit_work = work.used - began;
    details.startup_rows = bank.rows.size();
    details.startup_columns = bank.columns;
    details.startup_pivots = job.pivots;
    details.startup_work = work.used;
    job.best_lower = lower = old.lower;
    run.branch_percent = 100;
    run.reserved_work = work.limit - work.used;
    audit.ready = true;
    if (run.options.compare_splits || run.options.compare_repairs || run.options.compare_admission)
      return compare_splits(proof, old, bank, opt);
    return split_or_repair(proof, old, bank, opt);
  }
