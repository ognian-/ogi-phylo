// The inner certification transaction produces the premises of the new
// partition. Keep it private. Only the outer transaction publishes a proof.
struct rotation_stage {
  const transaction& tx;
  path pathname{};
  bool cleanup() noexcept {
    if (!*pathname) return true;
    const auto fd = tx.temp.descriptor();
    const auto status = io::remove_child(fd, "proposal.txt");
    if (!remove_part(fd, "premise") || (status && status != ENOENT)) return false;
    *pathname = 0;
    return true;
  }
  ~rotation_stage() { (void)cleanup(); }
};

// Both the generator and the nested checker draw from the outer work
// allowance. First price the original bank before selecting any moved sites.
bool acquire(rotation_stage& stage, const options& q, opening& parent, opening& rotated,
             report& r, memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& v = parent.v;
  auto& d = parent.data;
  path plan{}, source{}, witness{};
  if (!filename(stage.pathname, stage.tx.root, "/premise", err) ||
      !filename(plan, stage.tx.root, "/proposal.txt", err) ||
      !filename(source, q.target, "/source.pb", err) ||
      (parent.witness && !filename(witness, q.target, "/witness.pb", err))) return false;
  {
    hybrid_repack opt{memory};
    hybrid_carry carry{memory};
    completion_stats stats{};
    topology_structure_bank proposed{memory};
    const auto* binding = q.cold || d.binding.empty() ? nullptr : &d.binding;
    if (!complete_refit(d.bank, q.cold ? topology_weight_slate_view{} : slate(d.rows), binding,
                        d.rows.primitives.size(), memory, work, opt, stats, err,
                        q.selective ? &carry : nullptr, q.fast))
      return false;
    if (!opt.available || !opt.packing.denominator)
      return fail(err, errc::malformed, 0, "cannot rotate without a checked parent packing");
    refit_history log{memory};
    const history_part original{v, d.rows, d.bank};
    if ((q.history && !log.start(stage.tx.root, "full", original, nullptr, work, err)) ||
        !distribute(parent, rotated, opt, false, work, err)) return false;
    const rotation_costs costs{v.weights, d.rows, q.directional, q.portable};
    if (!rotate_structure(v.input, v.structure, d.bank, opt.dual, size_t(q.rotations), q.seed,
                          memory, work, proposed, r.rotation, err, q.selective ? &costs : nullptr))
      return false;
    if (!r.rotation.rotated) {
      if (!q.selective)
        return fail(err, errc::malformed, 0, "no eligible site exchange for rotation");
      r.acquisition_work = work.used;
      r.before = v.expected.lower;
      r.target_rows = d.bank.rows.size();
      r.fit = stats;
      hybrid_bank unused{memory};
      // Continue with the checked parent basis when no swap qualifies.
      auto* original_log = r.log;
      if (q.history) r.log = &log;
      const auto ok = finish_fit(stage.tx, q, q.target, parent, rotated, unused, opt, carry,
                                 r, memory, work, err);
      r.log = original_log;
      return ok;
    }
    if (q.history) {
      // The parent and child have different occurrence coordinates. Seal
      // the parent independently before the second history starts.
      if (!log.record(original, nullptr, opt, stats, work, err) ||
          !log.finish(r.parent_history, work, err)) return false;
      const auto root = stage.tx.temp.descriptor();
      if (::syscall(SYS_renameat2, root, "HISTORY.tsv", root, "PARENT.tsv", RENAME_NOREPLACE))
        return fail(err, errc::io, 0, "cannot preserve rotation parent history");
    }
    if (!output_file(stage.tx.root, "/proposal.txt", [&](io::byte_sink sink) noexcept {
          return write_rotation_plan(sink, proposed, work, err);
        }, err)) return false;
  }
  const auto now = clock_ns();
  if (!now || now >= work.deadline_ns || !work.take(0)) return false;
  certificate_options options{};
  options.out = stage.pathname;
  options.source = source;
  options.witness = parent.witness ? witness : nullptr;
  options.plan = plan;
  options.improve = false;
  options.memory_mib = (memory.limit() - memory.current()) >> 20;
  options.seconds = (work.deadline_ns - now) / 1'000'000'000;
  options.work = (work.limit - work.used) / 2;
  // Avoid asking an optional exact subproblem on a small input to
  // consume the allowance intended for the subsequent row search.
  constexpr uint64_t per_site = 50'000'000;
  if (v.input.sites < options.work / per_site)
    options.work = v.input.sites * per_site;
  options.verify_work = options.work;
  certificate_result result{};
  if (!options.seconds || !options.work || !options.memory_mib)
    return fail(err, errc::resource_limit, work.used, "insufficient rotation budget");
  if (!certify_directory(options, result, err) ||
      !work.take(result.certify_work) || !work.take(result.verify_work)) return false;
  r.opening_work = result.certify_work;
  r.opening_check = result.verify_work;
  r.peak = result.peak_bytes + memory.current();
  auto& fresh = rotated.v;
  if (!open_refit_input(stage.pathname, fresh, rotated.witness, rotated.plan, memory, work, err))
    return false;
  if (!rotated.plan || fresh.structure.blocks.size() != v.structure.blocks.size())
    return fail(err, errc::malformed, 0, "incomplete rotated frame");
  if (q.selective) {
    // PLAN2 floors are targets. A constrained opening can produce a
    // valid certificate without reaching them. Recheck the assumptions
    // of the winning comparison before transferring its dependencies.
    if (!work.take(fresh.structure.blocks.size())) return false;
    for (size_t i = 0; i < fresh.structure.blocks.size(); ++i)
      if (fresh.structure.blocks[i].lower < v.structure.blocks[i].lower)
        return fail(err, errc::resource_limit, i, "rotated opening lost a protected block floor");
    if (fresh.structure.intrinsic < r.rotation.after)
      return fail(err, errc::resource_limit, 0, "rotated opening missed the selected floor");
  }
  // The target has no saved search. Provide one independently checked
  // bridge per new block, then transfer compatible rows by original sites.
  auto& terms = rotated.data.rows.primitives;
  const auto size = fresh.structure.blocks.size() + fresh.structure.clauses.size() +
                    fresh.weights.rows.size();
  if (!work.take(size) || !terms.reserve(size, err)) return false;
  for (size_t i = 0; i < fresh.structure.blocks.size(); ++i)
    if (!terms.push({hybrid_kind::bridge, i}, err)) return false;
  for (size_t i = 0; i < fresh.structure.clauses.size(); ++i)
    if (!terms.push({hybrid_kind::clause, i}, err)) return false;
  for (size_t i = 0; i < fresh.weights.rows.size(); ++i)
    if (fresh.weights.rows[i].excess.numerator && !terms.push({hybrid_kind::weight, i}, err)) return false;
  if (q.directional &&
      !append_rotation_connectors(v.input, v.structure, fresh.structure, rotated.data.rows,
                                  memory, work, err, q.portable)) return false;
  return rebuild(fresh, rotated.data.rows, rotated.data.bank, memory, work, err);
}
