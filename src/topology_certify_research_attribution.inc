  // Collect each family against the same paid supports and dual. In
  // diagnostic mode keep duplicate offers through row reconstruction.
  // Attribution, including any tie, is then independent of merge order.
  // The checked first fit was already saved. None of these trial slates
  // can be promoted or persisted as the production bank.
  bool attribute(const claim& old, hybrid_bank& bank, const hybrid_repack& opt) noexcept {
    auto& run = *job.automatic;
    const auto n = rows.primitives.size(), cuts = rows.cuts.size(), pass = start_pass;
    using gen = attribution_generator;
    attribution_range ranges[size_t(gen::count)]{};
    size_t count{};
    wide_recipe pairs{memory}, direct{memory}, extensions{memory}, targeted{memory}, imported{memory};
    wedge_report wedges_report{};
    growth_report direct_report{}, growth{};
    constexpr uint64_t widths[]{16, 6, 12, 9, 13, 20, 32};
    if (!discover_wedges(input, opt.dual.data(), opt.dual.size(), rows, weights, pass, 150000, 384,
                         memory, work, pairs, wedges_report, err) ||
        !exchange_growth(input, opt.dual.data(), opt.dual.size(), rows, job.exchange_scans, 2048,
                         memory, work, direct, direct_report, err, 256,
                         {256, pass + 1, 1536, &weights, true, 1024, 24, 36'000'000}) ||
        !discover_growth(input, opt.dual.data(), opt.dual.size(), job.growth_scans, widths[pass % 7],
                         192, pass + 1, memory, work, extensions, growth, err, true) ||
        !focus(opt, pass, targeted) || !transfer(old, opt, imported)) return false;
    wide_recipe unions{memory}, anchor{memory};
    const auto lease = compose_lease();
    if (broad && (!compose(opt, pass, compose_mode::unions, unions, lease) ||
                  !compose(opt, pass, compose_mode::single_anchor, anchor, lease))) return false;
    // The network generator appends in place. All other generators have
    // already finished and have yet to append a single row.
    if (!price_networks(opt, pass)) return false;
    size_t last = rows.primitives.size();
    ranges[count++] = {n, last, gen::network};
    const auto append_family = [&](const wide_recipe& batch, gen family) noexcept {
      const auto first = rows.primitives.size();
      if (!work.take(batch.primitives.size() + batch.labels.size())) return false;
      for (auto p : batch.primitives) {
        if (!is_projection(p.kind)) continue;
        if (p.first > batch.labels.size() || p.count > batch.labels.size() - p.first)
          return fail(err, errc::invalid_graph, p.first, "invalid projection nomination");
        const auto offset = p.first;
        p.first = rows.labels.size();
        for (size_t j = 0; j < p.count; ++j)
          if (!rows.labels.push(batch.labels[offset + j], err)) return false;
        if (!rows.primitives.push(p, err)) return false;
      }
      ranges[count++] = {first, rows.primitives.size(), family};
      return true;
    };
    if (!append_family(pairs, gen::wedges) || !append_family(direct, gen::exchange) ||
        !append_family(extensions, gen::growth) || !append_family(targeted, gen::targeted) ||
        (broad && (!append_family(unions, gen::compose) || !append_family(anchor, gen::anchor))) ||
        (run.options.donor && !append_family(imported, gen::transfer)) ||
        !shift(rows.selection, last, rows.primitives.size() - last, work, err) ||
        !extend_bank(bank, n)) return false;
    return attribute_projections(bank, rows.primitives.size(), n, cuts, opt,
        {rows.selection.data(), rows.selection.size()}, carry, keep, ranges, count, 4096,
        work.limit - work.used, run.details.attribution, memory, work, err);
  }
