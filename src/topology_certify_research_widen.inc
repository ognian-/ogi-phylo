// Included inside search for the explicit, file-driven widening controls.
  bool bridge(const hybrid_repack& opt) noexcept {
    buffer<double> point{memory, true};
    const auto* prices = opt.dual.data();
    auto columns = opt.dual.size();
    // Alternate between an exact surviving point and the fractional
    // cover. A discarded or stale point is never reused as a target.
    if (points.full && points.viable && !(job.separated_scans % 2)) {
      if (!challenger(job.separated_scans / 2, point)) return false;
      prices = point.data();
      columns = point.size();
    }
    wide_recipe batch{memory};
    bridge_report report{};
    if (!discover_bridge(input, prices, columns, job.separate_projections, job.separated_scans,
                         memory, work, batch, report, err)) return false;
    ++job.separated_scans;
    job.separated_pairs += report.pairs;
    job.separated_triples += report.triples;
    job.separated_weighted += report.weighted;
    job.separated_four += report.four;
    return merge(batch.primitives, batch.labels, hybrid_kind::shape, job.separated_kept);
  }

  bool refine(hybrid_bank& bank, hybrid_repack& opt, const claim& old) noexcept {
    // Record the initial face even when the incumbent already closes
    // the interval. Reprice the accepted subset before fresh discovery.
    if (job.archive_path) {
      const auto n = rows.primitives.size();
      {
        wide_recipe batch{memory};
        const auto start = work.used;
        const bool ok = separate_archive(input, points, opt, bank, batch, job, memory, work, err) &&
                        merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.archive_kept);
        job.archive_work += work.used - start;
        if (!ok) return false;
      }
      if (n != rows.primitives.size()) {
        if (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err)) return false;
        opt = hybrid_repack{memory};
        if (!refit(bank, opt)) return false;
      }
    }
    while ((job.mod_attempts < job.mod_passes || job.parity_attempts < job.parity_passes ||
            job.separated_scans < job.separation_passes || job.growth_scans < job.growth_passes ||
            job.diversity_scans < job.diversity_passes || job.exchange_scans < job.exchange_passes) &&
           !(old.have_upper && lower >= old.upper)) {
      const auto n = rows.primitives.size(), cuts = rows.cuts.size(), scans = job.separated_scans;
      // Price all families on the same fit. Append cuts first so their
      // ingredient ordinals stay fixed when the new primitives are inserted.
      if (job.mod_attempts < job.mod_passes &&
          !separate_modular(bank, rows, opt, job, memory, work, err)) return false;
      if (job.parity_attempts < job.parity_passes) {
        const auto start = work.used;
        const bool ok = separate_parity(bank, rows, opt, job, memory, work, err);
        job.parity_work += work.used - start;
        if (!ok) return false;
      }
      if (job.exchange_scans < job.exchange_passes) {
        const auto start = work.used;
        const bool ok = exchange(opt);
        job.exchange_work += work.used - start;
        if (!ok) return false;
      }
      if (scans < job.separation_passes && !bridge(opt)) return false;
      if (job.growth_scans < job.growth_passes) {
        const auto start = work.used;
        const bool ok = grow(opt);
        job.growth_work += work.used - start;
        if (!ok) return false;
      }
      if (job.diversity_scans < job.diversity_passes) {
        wide_recipe batch{memory};
        if (!discover_diversity(input, opt.dual.data(), opt.dual.size(), job.diversity_scans,
                                job.diversity_width, job.diversity_starts, memory, work, batch, err) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.diversity_kept)) return false;
        ++job.diversity_scans;
      }
      if (n == rows.primitives.size() && cuts == rows.cuts.size()) {
        if (job.diversity_scans < job.diversity_passes || job.growth_scans < job.growth_passes)
          continue;
        // A surviving integer point can satisfy every nominated row even
        // when there is a separating plane for the fractional assignment.
        if (job.separated_scans < job.separation_passes && points.full && points.viable &&
            !(scans % 2)) continue;
        break;
      }
      if (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err)) return false;
      opt = hybrid_repack{memory};
      if (!refit(bank, opt)) return false;
    }
    return true;
  }

  bool manual(const frame& proof, const claim& old) noexcept {
    if (job.point_path) {
      if (!points.load(job.point_path, input.sites, work, err)) return false;
      job.point_count = points.count;
      job.point_bytes = points.bytes;
    }
    if (!initialize(proof, old)) return false;
    if (job.bank_in) {
      const auto n = rows.primitives.size();
      if (!resume_counter(job.bank_in, rows, job, work, err) ||
          !shift(rows.selection, n, rows.primitives.size() - n, work, err)) return false;
    }
    hybrid_bank bank{memory};
    size_t built{};
    for (uint64_t pass = 0;; ++pass) {
      hybrid_repack opt{memory};
      if (!extend_bank(bank, built)) return false;
      if (!pass && job.bank_in && !snapshot_counter(bank, rows, job, work, err)) return false;
      if (!pass && job.compact_in) {
        const auto start = work.used;
        if (!expand_keep() || !load_retention(job, keep, work, err)) return false;
        job.compact_work += work.used - start;
      }
      if (!pass && job.connectors && !strengthen(bank, 0)) return false;
      if (!pass && job.compact_in) {
        const auto start = work.used;
        if (!restore_rows(bank, rows, points, nullptr, keep, job, memory, work, err)) return false;
        job.compact_work += work.used - start;
      }
      if (!points.filter(bank, job, pass == 0, work, err)) return false;
      if (!pass && job.projection_path) {
        const auto n = rows.primitives.size();
        if (!import_projections(input, structure, weights, bank, points, rows, job, memory, work, err))
          return false;
        if (n != rows.primitives.size() &&
            (!shift(rows.selection, n, rows.primitives.size() - n, work, err) ||
             !extend_bank(bank, n))) return false;
        // Defer retirement until the retained subset is known. A point
        // excluded only by a discarded row remains viable for discovery.
        if (job.target_d && !retain_target(bank, rows, n, job, memory, work, err)) return false;
        if (!points.filter(bank, job, false, work, err)) return false;
      }
      if (!pass && job.round_path) {
        if (!import_rounded(bank, rows, job, memory, work, err) ||
            !points.filter(bank, job, false, work, err)) return false;
      }
      if (!pass && job.equiv_limit) {
        const auto start = work.used, n = rows.primitives.size();
        wide_recipe batch{memory};
        if (!substitute_equivalent(input, rows, points, job, memory, work, batch, err) ||
            !merge(batch.primitives, batch.labels, hybrid_kind::diversity, job.equiv_kept, true) ||
            (job.equiv_kept && (!extend_bank(bank, n) || !points.filter(bank, job, false, work, err))))
          return false;
        job.equiv_work = work.used - start;
      }
      if (!pass && job.warm_path) {
        hybrid_packing checked{memory};
        if (!import_restart(bank, rows, job, memory, work, checked, binding, err)) return false;
        // Retain the checked endpoint even if a subsequent numerical refit
        // has a higher unrounded charge but a weaker modular consequence.
        if (job.warm_used && !consider(bank, checked)) return false;
      }
      if (!refit(bank, opt)) return false;
      if (!pass && job.target_d && opt.available)
        job.target_reached = __uint128_t(job.pack_n) * job.target_d >=
                             __uint128_t(job.target_n) * job.pack_d;
      if (!pass && !refine(bank, opt, old)) return false;
      built = rows.primitives.size();
      if (pass >= job.rounds || (points.full && !points.viable) || (old.have_upper && lower >= old.upper)) break;
      const auto before = rows.cuts.size();
      if (!separate(bank, opt, pass + 1)) return false;
      if (before == rows.cuts.size() && job.primitives == rows.primitives.size()) break;
    }
    if (job.bank_out && !snapshot_counter(bank, rows, job, work, err)) return false;
    if (job.compact_out) {
      const auto start = work.used;
      if (!save_retention(job, keep, work, err) || !work.take(keep.size())) return false;
      for (auto v : keep) job.compact_kept += v;
      job.compact_work += work.used - start;
    }
    // A changed packing on the same integer endpoint buys no certificate
    // gain. Keep the prior file exactly as supplied in conflict mode.
    if (best.empty() || (job.conflicts && lower <= old.lower)) return true;
    rows.selection = static_cast<buffer<topology_weight_selection>&&>(best);
    job.selected = rows.selection.size();
    return write_widened({this, append}, proof, old, rows, objective, unsigned(job.prime), extra, memory,
                         work, err);
  }
