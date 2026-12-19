// Optional catalog I/O, history accounting and two-part pricing experiments.
// Included after the checked opening, single proof writer and shared fit state.
bool remove_part(int parent, const char* name) noexcept {
  const auto fd = ::openat(parent, name, O_DIRECTORY | O_NOFOLLOW | O_RDONLY | O_CLOEXEC);
  if (fd < 0) return errno == ENOENT;
  clear_part(fd);
  (void)::close(fd);
  // This also checks that no unexpected or unremovable files remain.
  return !::unlinkat(parent, name, AT_REMOVEDIR);
}

bool transaction::stage_parts(error& err) noexcept {
  if (!filename(a, root, "/part-0", err) || !filename(b, root, "/part-1", err) ||
      ::mkdirat(temp.descriptor(), "part-0", 0700) || ::mkdirat(temp.descriptor(), "part-1", 0700))
    return fail(err, errc::io, 0, "cannot stage joint parts");
  return true;
}

void transaction::clear_extras() noexcept {
  if (*b) {
    (void)remove_part(temp.descriptor(), "part-0");
    (void)remove_part(temp.descriptor(), "part-1");
  }
  (void)io::remove_child(temp.descriptor(), "JOIN.txt");
  (void)io::remove_child(temp.descriptor(), "HISTORY.tsv");
  (void)io::remove_child(temp.descriptor(), "PARENT.tsv");
  (void)io::remove_child(temp.descriptor(), "BANK1");
}

bool opening::read_catalog(const char* catalog, memory_budget& memory, topology_bound_meter& work,
                           error& err) noexcept {
  // The supplied BANK1 coefficients are never trusted. Recalculate
  // every projection, occurrence and cut before a bytewise comparison.
  wide_job import{memory};
  if (!resume_counter(catalog, data.rows, import, work, err, true) ||
      !rebuild(v, data.rows, data.bank, memory, work, err) ||
      !snapshot_counter(data.bank, data.rows, import, work, err))
    return false;
  if (v.expected.version != 5) return true;
  wide_recipe decoded{memory};
  hybrid_bank packed{memory};
  return decoded.decode(v.proof, memory, work, err) && rebuild(v, decoded, packed, memory, work, err) &&
         restore_selection(packed, decoded, data.bank, data.rows, memory, work, err);
}

// Keep the verified recipes in place. The counter decoder reads only
// the suffix of each section. Re-encoding checks every byte, including
// all skipped prefix rows, named premises, cut dependencies and labels.
bool append_catalog(opening& a, const char* file, report& r, memory_budget& memory,
                    topology_bound_meter& work, error& err) noexcept {
  auto& d = a.data;
  const auto start = work.used;
  const auto np = d.rows.primitives.size(), nc = d.rows.cuts.size(), old = d.bank.rows.size();
  wide_job import{memory};
  if (!resume_counter(file, d.rows, import, work, err, true)) return false;
  r.appended = d.rows.primitives.size() - np;
  r.appended_cuts = d.rows.cuts.size() - nc;
  if (!r.appended && !r.appended_cuts)
    return fail(err, errc::malformed, old, "append requires at least one additional row");
  if (!extend_checked_primitives(a.v.input, a.v.structure, a.v.weights, d.rows, np,
                                 memory, work, d.bank, err, nullptr, nullptr)) return false;
  for (size_t i = nc; i < d.rows.cuts.size(); ++i) {
    const auto& cut = d.rows.cuts[i];
    if (!work.take() ||
        !append_hybrid_cut(d.bank, d.rows.inputs.data() + cut.first, cut.count, cut.divisor,
                           memory, work, err)) return false;
  }
  if (!snapshot_counter(d.bank, d.rows, import, work, err) ||
      !work.take(d.binding.size()) || !work.take(d.rows.selection.size())) return false;
  // Primitives precede cuts, so a new primitive shifts every old cut
  // ordinal. Column identities are fixed by the verified opening.
  for (auto& k : d.binding) {
    if (k.row >= old) return fail(err, errc::malformed, k.row, "unknown basis row");
    if (r.appended && k.row >= np) {
      k.row += r.appended;
      ++r.shifted;
    }
  }
  for (auto& p : d.rows.selection) {
    if (p.row >= old) return fail(err, errc::malformed, p.row, "unknown payment row");
    if (p.row >= np) p.row += r.appended;
  }
  if (!d.rows.selection.empty() &&
      !check_hybrid_packing(d.bank, slate(d.rows), memory, work, d.packing, err)) return false;
  d.points = counter_points{memory};
  d.progress.temporal = {};
  r.append_work = work.used - start;
  return true;
}

bool audit_transfer(const opening& b, const options& q, const dependency_transfer& merged,
                    report& r, topology_bound_meter& work, error& err) noexcept {
  if (r.log && !r.log->transfer(merged, work, err)) return false;
  if (q.selective) {
    // Compare the predicted dependency loss with the actual transfer.
    // A transferable row can still be priced out by the child packing.
    const auto& donor = b.data.rows;
    if (!work.take(donor.selection.size())) return false;
    for (auto pick : donor.selection) {
      if (pick.row >= merged.donor_rows.size())
        return fail(err, errc::malformed, pick.row, "missing transfer entry for paid donor row");
      if (merged.donor_rows[pick.row] == SIZE_MAX) {
        ++r.transfer_unpaid;
        r.transfer_unpaid_cuts += pick.row >= donor.primitives.size();
      }
    }
    if (r.transfer_unpaid_cuts != r.rotation.lost_cuts ||
        r.transfer_unpaid - r.transfer_unpaid_cuts != r.rotation.lost_rows)
      return fail(err, errc::malformed, 0, "rotation transfer disagrees with paid dependency audit");
  }
  r.duplicate_primitives = merged.duplicate_primitives;
  r.duplicate_cuts = merged.duplicate_cuts;
  r.retained_aliases = merged.retained_aliases;
  r.dedup_work = merged.dedup_work;
  r.shared = merged.shared_blocks;
  r.connectors = merged.connectors;
  r.dropped_bridges = merged.dropped_bridges;
  r.dropped_incidence = merged.dropped_incidence;
  r.dropped_cuts = merged.dropped_cuts;
  r.dropped_other = merged.dropped_other;
  return true;
}

// Independent occurrence columns may have identical ordinal numbers.
// Concatenate rows without merging any such columns across openings.
bool unite(const hybrid_bank& a, const hybrid_bank& b, hybrid_bank& dst, topology_bound_meter& work,
           error& err) noexcept {
  if (a.sites != b.sites || a.base != b.base || a.columns < a.sites || b.columns < b.sites ||
      b.columns - b.sites > SIZE_MAX - a.columns || a.rows.size() > SIZE_MAX - b.rows.size() ||
      a.coefficients.size() > SIZE_MAX - b.coefficients.size())
    return fail(err, errc::malformed, 0, "incompatible joint bank dimensions");
  dst.sites = a.sites;
  dst.columns = a.columns + (b.columns - b.sites);
  dst.base = a.base;
  const auto nr = a.rows.size() + b.rows.size(), nc = a.coefficients.size() + b.coefficients.size();
  if (!work.take(nr) || !work.take(nc) || !dst.rows.reserve(nr, err) || !dst.coefficients.reserve(nc, err))
    return false;
  const auto append = [&](const hybrid_bank& src, size_t offset) noexcept {
    const auto first = dst.coefficients.size();
    for (auto row : src.rows) {
      row.first += first;
      if (!dst.rows.push(row, err)) return false;
    }
    for (auto entry : src.coefficients) {
      if (entry.column >= src.sites) entry.column += offset;
      if (!dst.coefficients.push(entry, err)) return false;
    }
    return true;
  };
  return append(a, 0) && append(b, a.columns - a.sites);
}

// A feasible packing on either constituent is feasible on the union after
// translation. Use the larger exact rational charge to start full pricing.
bool joint_warm(opening& a, opening& b, report& r, memory_budget& memory, topology_bound_meter& work,
                error& err) noexcept {
  discovery_state* sources[]{&a.data, &b.data};
  for (auto* d : sources) {
    if (!d->rows.selection.empty() &&
        !check_hybrid_packing(d->bank, slate(d->rows), memory, work, d->packing, err))
      return false;
  }
  auto& d = a.data;
  auto& e = b.data;
  if (e.rows.selection.empty() ||
      (!d.rows.selection.empty() && __uint128_t(d.packing.numerator) * e.packing.denominator >=
                                        __uint128_t(e.packing.numerator) * d.packing.denominator))
    return true;
  if (!work.take(e.rows.selection.size()) || !work.take(e.binding.size())) return false;
  r.from_donor = true;
  d.rows.selection = static_cast<buffer<topology_weight_selection>&&>(e.rows.selection);
  for (auto& pick : d.rows.selection)
    pick.row += d.bank.rows.size();
  d.binding = static_cast<buffer<hybrid_basis_index>&&>(e.binding);
  for (auto& k : d.binding) {
    k.row += d.bank.rows.size();
    if (k.column >= e.bank.sites) k.column += d.bank.columns - d.bank.sites;
  }
  return true;
}

bool distribute_joint(opening& a, opening& b, hybrid_repack& opt, topology_bound_meter& work,
                      error& err) noexcept {
  auto& r = a.data.rows;
  r.selection.clear();
  b.data.rows.selection.clear();
  if (!work.take(opt.selected.size())) return false;
  const auto offset = a.data.bank.rows.size();
  for (auto p : opt.selected) {
    if (p.row < offset) {
      if (!r.selection.push(p, err)) return false;
    } else {
      p.row -= offset;
      if (!b.data.rows.selection.push(p, err)) return false;
    }
  }
  return true;
}

bool finish_extras(const options& q, const transaction& tx, discovery_state& d, report& r,
                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  if (r.log && !r.log->finish(r.history, work, err)) return false;
  if (q.catalog) {
    wide_job dump{memory};
    if (!snapshot_counter(d.bank, d.rows, dump, work, err) || !work.take(dump.checkpoint.size()) ||
        !output_file(tx.root, "/BANK1", [&](io::byte_sink sink) noexcept {
          return sink.write({reinterpret_cast<const char*>(dump.checkpoint.data()), dump.checkpoint.size()});
        }, err)) return false;
    r.catalog_bytes = dump.checkpoint.size();
  }
  return true;
}

bool publish_joint(const options& q, const transaction& tx, opening& a, opening& b, report& r,
                   memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  auto& d = a.data;
  r.paid = d.rows.selection.size();
  r.other_paid = b.data.rows.selection.size();
  if (q.allow_single && (bool(r.paid) != bool(r.other_paid))) {
    // A solved joint LP can still select just one partition. Publish
    // exactly that ordinary receipt. Never manufacture a second part.
    auto& winner = r.paid ? a : b;
    const auto* dir = r.paid ? q.target : q.donor;
    r.sole = r.paid ? 1 : 2;
    r.sole_floor = winner.v.expected.lower;
    r.original = r.lower < r.sole_floor;
    if (::unlinkat(tx.temp.descriptor(), "part-0", AT_REMOVEDIR) ||
        ::unlinkat(tx.temp.descriptor(), "part-1", AT_REMOVEDIR))
      return fail(err, errc::io, 0, "cannot close empty joint staging directories");
    return (!winner.plan || copy_input(dir, "/plan.txt", tx.root, memory, work, err)) &&
           part(winner, dir, tx.root, r.original, memory, work, err);
  }
  return part(a, q.target, tx.a, false, memory, work, err) &&
         part(b, q.donor, tx.b, false, memory, work, err);
}

bool replay_joint(const transaction& tx, report& r, memory_budget& memory,
                  topology_bound_meter& work, error& err) noexcept {
  joint_certificate_result proof{};
  if (!write_joint_certificate(tx.root, 2, memory, work, proof, err)) return false;
  r.verification = work.used;
  r.shared_sites = proof.shared;
  r.verified = proof.lower;
  r.upper_known = proof.upper_available;
  r.upper = proof.upper;
  return (proof.lower == r.lower &&
          __uint128_t(proof.numerator) * r.denominator == __uint128_t(r.numerator) * proof.denominator) ||
         fail(err, errc::malformed, 0, "joint proof disagrees with refit");
}
